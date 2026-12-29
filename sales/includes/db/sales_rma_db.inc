<?php
/**********************************************************************
	Copyright (C) NotrinosERP.
	Released under the terms of the GNU General Public License, GPL,
	as published by the Free Software Foundation, either version 3
	of the License, or (at your option) any later version.
	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
	See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/
require_once(__DIR__.'/../../../includes/value_helpers.inc');
require_once __DIR__ . '/sales_tracking_custody_db.inc';
require_once __DIR__ . '/sales_credit_classification_db.inc';

/**
 * Sales RMA (Returns Management) — Database Functions
 *
 * Implements the customer-facing RMA authorization layer that delegates
 * physical goods processing to the existing WH Return Order system
 * (ST_WH_RETURN_ORDER = 53).
 *
 * RMA lifecycle:
 *   pending → authorized → wh_processing → refunded/closed
 *             ↘ rejected
 *
 * @package NotrinosERP
 * @subpackage Sales
 */

// ============================================================================
// RMA STATUS / REASON HELPERS
// ============================================================================

/**
 * Return all valid RMA status codes with translated labels.
 *
 * @return array status_code => label
 */
function get_rma_statuses()
{
	return array(
		'pending'       => _('Pending'),
		'authorized'    => _('Authorized'),
		'wh_processing' => _('WH Processing'),
		'refunded'      => _('Refunded'),
		'rejected'      => _('Rejected'),
		'closed'        => _('Closed'),
	);
}

/**
 * Label the status of one RMA. When the warehouse has received the goods, the label says so, because the RMA
 * itself keeps its status until the credit note or the replacement order.
 *
 * @param array $rma Row of get_sales_rma() or get_sales_rmas()
 * @return string
 */
function get_rma_status_label($rma)
{
	if ($rma['status'] === 'wh_processing' && $rma['wh_return_order_id']) {
		$result = db_query("SELECT status FROM " . TB_PREF . "wh_return_orders WHERE return_id = " . (int)$rma['wh_return_order_id'],
			'Could not get the warehouse return of the RMA');
		$return_order = db_fetch($result);
		if ($return_order && in_array($return_order['status'], array('received', 'inspected', 'completed'), true))
			return _('Received by Warehouse');
	}
	$statuses = get_rma_statuses();
	return isset($statuses[$rma['status']]) ? $statuses[$rma['status']] : $rma['status'];
}

/**
 * Return valid RMA return methods with translated labels.
 *
 * @return array method_code => label
 */
function get_rma_return_methods()
{
	return array(
		'credit_note'  => _('Credit Note'),
		'refund'       => _('Refund'),
		'replacement'  => _('Replacement'),
		'repair'       => _('Repair'),
	);
}

/**
 * Return CSS colour for an RMA status badge.
 *
 * @param string $status
 * @return string Hex colour
 */
function get_rma_status_color($status)
{
	$colors = array(
		'pending'       => '#fd7e14',
		'authorized'    => '#007bff',
		'wh_processing' => '#17a2b8',
		'refunded'      => '#28a745',
		'rejected'      => '#dc3545',
		'closed'        => '#6c757d',
	);
	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Fetch all active return reasons.
 *
 * @param bool $include_inactive
 * @return resource DB result set
 */
function get_rma_reasons($include_inactive = false)
{
	$sql = "SELECT * FROM " . TB_PREF . "sales_rma_reasons";
	if (!$include_inactive)
		$sql .= " WHERE inactive = 0";
	$sql .= " ORDER BY description";
	return db_query($sql, 'Could not get RMA reasons');
}

/**
 * Get a single return reason by ID.
 *
 * @param int $id
 * @return array|false
 */
function get_rma_reason($id)
{
	$sql = "SELECT * FROM " . TB_PREF . "sales_rma_reasons WHERE id = " . (int)$id;
	$result = db_query($sql, 'Could not get RMA reason');
	return db_fetch($result);
}

/**
 * Add a return reason.
 *
 * @param string $description
 * @param int    $requires_inspection
 * @param string $default_disposition
 * @return int  New reason ID
 */
function add_rma_reason($description, $requires_inspection, $default_disposition)
{
	$sql = "INSERT INTO " . TB_PREF . "sales_rma_reasons (description, requires_inspection, default_disposition)
		VALUES (" . db_escape($description) . ", " . (int)$requires_inspection . ", " . db_escape($default_disposition) . ")";
	db_query($sql, 'Could not add RMA reason');
	return db_insert_id();
}

/**
 * Update a return reason.
 *
 * @param int    $id
 * @param string $description
 * @param int    $requires_inspection
 * @param string $default_disposition
 * @param int    $inactive
 * @return void
 */
function update_rma_reason($id, $description, $requires_inspection, $default_disposition, $inactive = 0)
{
	$sql = "UPDATE " . TB_PREF . "sales_rma_reasons SET
		description = " . db_escape($description) . ",
		requires_inspection = " . (int)$requires_inspection . ",
		default_disposition = " . db_escape($default_disposition) . ",
		inactive = " . (int)$inactive . "
		WHERE id = " . (int)$id;
	db_query($sql, 'Could not update RMA reason');
}

// ============================================================================
// RMA HEADER CRUD
// ============================================================================

/**
 * Ensure ST_SALESRETURN is registered for reference/transaction numbering.
 *
 * @return void
 */
function ensure_sales_rma_transaction_registration()
{
	static $is_registered = false;

	if ($is_registered || !function_exists('register_systype_db_info'))
		return;

	register_systype_db_info(ST_SALESRETURN, array(
		TB_PREF . 'sales_rma',
		null,
		'id',
		'reference',
		'request_date'
	));

	$is_registered = true;
}

/**
 * Create a new RMA header.
 *
 * @param int    $debtor_no         Customer ID
 * @param int    $branch_code       Branch code
 * @param string $request_date      Request date (display format)
 * @param int    $source_type       Source transaction type (ST_ constant)
 * @param int    $source_no         Source transaction number
 * @param int    $return_reason_id  Reason FK
 * @param string $return_method     Return method code
 * @param string $customer_notes    Customer-visible notes
 * @param string $internal_notes    Internal notes
 * @param float  $restocking_fee_pct Restocking fee percentage
 * @return int  New RMA ID
 */
function add_sales_rma($debtor_no, $branch_code, $request_date, $source_type, $source_no,
	$return_reason_id, $return_method = 'credit_note',
	$customer_notes = '', $internal_notes = '', $restocking_fee_pct = 0)
{
	global $SysPrefs;
	$hook_data = array('debtor_no' => $debtor_no, 'branch_code' => $branch_code, 'source_type' => $source_type,
		'source_no' => $source_no);
	hook_invoke_all('sales_rma_before_save', $hook_data);
	ensure_sales_rma_transaction_registration();

	$reference = get_next_trans_no(ST_SALESRETURN);

	$sql = "INSERT INTO " . TB_PREF . "sales_rma
		(reference, debtor_no, branch_code, request_date, status,
		 source_type, source_no, return_reason_id, return_method,
		 customer_notes, internal_notes, restocking_fee_percent, created_by)
		VALUES ("
		. db_escape($reference) . ", "
		. (int)$debtor_no . ", "
		. (int)$branch_code . ", "
		. "'" . date2sql($request_date) . "', "
		. "'pending', "
		. (int)$source_type . ", "
		. (int)$source_no . ", "
		. (int)$return_reason_id . ", "
		. db_escape($return_method) . ", "
		. db_escape($customer_notes) . ", "
		. db_escape($internal_notes) . ", "
		. (float)$restocking_fee_pct . ", "
		. (int)$_SESSION['wa_current_user']->user
		. ")";
		// The native birth writes no metadata: the stored default must stay NULL.
	return sales_dimension_custody_write('sales_rma', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'Could not create RMA') ? db_insert_id() : false;
	});
}

/**
 * Update an existing RMA header (only while status = 'pending').
 *
 * @param int    $rma_id
 * @param int    $return_reason_id
 * @param string $return_method
 * @param string $customer_notes
 * @param string $internal_notes
 * @param float  $restocking_fee_pct
 * @return void
 */
function update_sales_rma($rma_id, $return_reason_id, $return_method,
	$customer_notes, $internal_notes, $restocking_fee_pct)
{
	$sql = "UPDATE " . TB_PREF . "sales_rma SET
		return_reason_id = " . (int)$return_reason_id . ",
		return_method = " . db_escape($return_method) . ",
		customer_notes = " . db_escape($customer_notes) . ",
		internal_notes = " . db_escape($internal_notes) . ",
		restocking_fee_percent = " . (float)$restocking_fee_pct . "
				WHERE id = " . (int)$rma_id . " AND status = 'pending'";
	return sales_dimension_custody_write('sales_rma', (int)$rma_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not update RMA') ? true : false;
	}) ? true : false;
}

/**
 * Fetch a single RMA header by ID (joined with customer name and reason).
 *
 * @param int $rma_id
 * @return array|false
 */
function get_sales_rma($rma_id)
{
	$sql = "SELECT r.*,
		d.name AS customer_name,
		b.br_name AS branch_name,
		rs.description AS reason_description
		FROM " . TB_PREF . "sales_rma r
		LEFT JOIN " . TB_PREF . "debtors_master d ON d.debtor_no = r.debtor_no
		LEFT JOIN " . TB_PREF . "cust_branch b ON b.branch_code = r.branch_code AND b.debtor_no = r.debtor_no
		LEFT JOIN " . TB_PREF . "sales_rma_reasons rs ON rs.id = r.return_reason_id
		WHERE r.id = " . (int)$rma_id;
	$result = db_query($sql, 'Could not get RMA');
	return db_fetch($result);
}

/**
 * Fetch RMAs with optional filters.
 *
 * @param int    $debtor_no   0 = all customers
 * @param string $status      '' = all statuses
 * @param string $date_from   SQL format date or ''
 * @param string $date_to     SQL format date or ''
 * @return resource DB result
 */
function get_sales_rmas($debtor_no = 0, $status = '', $date_from = '', $date_to = '')
{
	$sql = "SELECT r.*,
		d.name AS customer_name,
		rs.description AS reason_description
		FROM " . TB_PREF . "sales_rma r
		LEFT JOIN " . TB_PREF . "debtors_master d ON d.debtor_no = r.debtor_no
		LEFT JOIN " . TB_PREF . "sales_rma_reasons rs ON rs.id = r.return_reason_id
		WHERE 1=1";

	if ($debtor_no)
		$sql .= " AND r.debtor_no = " . (int)$debtor_no;
	if ($status !== '')
		$sql .= " AND r.status = " . db_escape($status);
	if ($date_from !== '')
		$sql .= " AND r.request_date >= '" . $date_from . "'";
	if ($date_to !== '')
		$sql .= " AND r.request_date <= '" . $date_to . "'";

	$sql .= " ORDER BY r.id DESC";
	return db_query($sql, 'Could not get RMAs');
}

// ============================================================================
// RMA LINE CRUD
// ============================================================================

/**
 * Add a line item to an RMA.
 *
 * @param int    $rma_id
 * @param string $stock_id
 * @param string $description
 * @param float  $quantity_requested
 * @param float  $unit_price
 * @param string $return_condition  new|good|damaged|defective
 * @param string $serial_number
 * @param string $batch_number
 * @param string $notes
 * @return int  New line ID
 */
function add_rma_line($rma_id, $stock_id, $description, $quantity_requested,
	$unit_price, $return_condition = 'good',
	$serial_number = '', $batch_number = '', $notes = '')
{
	$sql = "INSERT INTO " . TB_PREF . "sales_rma_lines
		(rma_id, stock_id, description, quantity_requested, quantity_authorized,
		 unit_price, return_condition, serial_number, batch_number, notes)
		VALUES ("
		. (int)$rma_id . ", "
		. db_escape($stock_id) . ", "
		. db_escape($description) . ", "
		. (float)$quantity_requested . ", "
		. (float)$quantity_requested . ", "  // pre-fill authorized = requested
		. (float)$unit_price . ", "
		. db_escape($return_condition) . ", "
		. db_escape($serial_number) . ", "
		. db_escape($batch_number) . ", "
		. db_escape($notes)
		. ")";
		if (!begin_transaction())
		return false;
	$line_id = sales_dimension_custody_write('sales_rma_lines', null, array('custom_data' => null), function() use ($sql, $rma_id) {
		// The parent is held for the birth; a line cannot be born under an absent RMA.
		$rows = db_query('SELECT id FROM ' . TB_PREF . 'sales_rma WHERE id=' . (int)$rma_id . ' FOR UPDATE');
		if (!$rows || db_num_rows($rows) !== 1)
			return false;
		return db_query($sql, 'Could not add RMA line') ? db_insert_id() : false;
	});
	if (!$line_id || !_recalc_rma_totals($rma_id) || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return $line_id;
}

/**
 * Update an existing RMA line.
 *
 * @param int    $line_id
 * @param float  $quantity_requested
 * @param float  $quantity_authorized
 * @param string $return_condition
 * @param string $notes
 * @return void
 */
function update_rma_line($line_id, $quantity_requested, $quantity_authorized,
	$return_condition, $notes)
{
	$sql = "UPDATE " . TB_PREF . "sales_rma_lines SET
		quantity_requested = " . (float)$quantity_requested . ",
		quantity_authorized = " . (float)$quantity_authorized . ",
		return_condition = " . db_escape($return_condition) . ",
		notes = " . db_escape($notes) . "
				WHERE id = " . (int)$line_id;
	if (!begin_transaction())
		return false;
	if (!sales_dimension_custody_write('sales_rma_lines', (int)$line_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not update RMA line') ? true : false;
	})) {
		cancel_transaction();
		return false;
	}

	// Recalculate totals on the parent RMA
	$row = db_fetch(db_query("SELECT rma_id FROM " . TB_PREF . "sales_rma_lines WHERE id = " . (int)$line_id, 'get rma_id'));
	if (($row && !_recalc_rma_totals($row['rma_id'])) || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return true;
}

/**
 * Delete an RMA line.
 *
 * @param int $line_id
 * @return void
 */
function delete_rma_line($line_id)
{
		if (!begin_transaction())
		return false;
	$row = db_fetch(db_query("SELECT rma_id FROM " . TB_PREF . "sales_rma_lines WHERE id = " . (int)$line_id . " FOR UPDATE", 'get rma_id'));
	$sql = "DELETE FROM " . TB_PREF . "sales_rma_lines WHERE id = " . (int)$line_id;
	// Refused while the line retains a Dimension reference (closed/orphan included).
	if (!sales_dimension_custody_write('sales_rma_lines', (int)$line_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not delete RMA line') ? true : false;
	}, true)) {
		cancel_transaction();
		return false;
	}
	if (($row && !_recalc_rma_totals($row['rma_id'])) || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return true;
}

/**
 * Fetch all lines for an RMA.
 *
 * @param int $rma_id
 * @return resource DB result
 */
function get_rma_lines($rma_id)
{
	$sql = "SELECT l.*, m.description AS item_name, m.units AS unit
		FROM " . TB_PREF . "sales_rma_lines l
		LEFT JOIN " . TB_PREF . "stock_master m
			ON CONVERT(m.stock_id USING utf8mb4) COLLATE utf8mb4_general_ci = CONVERT(l.stock_id USING utf8mb4) COLLATE utf8mb4_general_ci
		WHERE l.rma_id = " . (int)$rma_id . "
		ORDER BY l.id";
	return db_query($sql, 'Could not get RMA lines');
}

/**
 * Resolve persisted RMA tracking fields to runtime serial or batch ids.
 *
 * @param array $line RMA line row.
 * @return array
 */
function resolve_rma_line_tracking_payload($line)
{
	global $path_to_root;

	$payload = array(
		'serial_id' => null,
		'batch_id' => null,
		'serial_input' => '',
		'batch_input' => '',
	);

	if (!is_array($line) || empty($line['stock_id']))
		return $payload;

	$stock_id = $line['stock_id'];
	$qty = isset($line['quantity_authorized']) ? (float)$line['quantity_authorized'] : 0;

	if (!empty($line['serial_number'])) {
		include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
		$serial_number = trim((string)$line['serial_number']);
		if ($serial_number !== '') {
			$payload['serial_input'] = $serial_number;
			if (function_exists('get_serial_number_by_code')) {
				$serial = get_serial_number_by_code($serial_number, $stock_id);
				if ($serial) {
					$payload['serial_id'] = (int)$serial['id'];
					if (!empty($serial['batch_id']))
						$payload['batch_id'] = (int)$serial['batch_id'];
				}
			}
		}
	}

	if (!empty($line['batch_number']) || !empty($payload['batch_id'])) {
		include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');
		$batch_number = !empty($line['batch_number']) ? trim((string)$line['batch_number']) : '';

		if ($batch_number !== '') {
			// The number of the lot counts. Older lines can hold the record number instead.
			$batch = get_stock_batch_by_code($batch_number, $stock_id);
			if (!$batch && preg_match('/^\d+$/', $batch_number)) {
				$batch = get_stock_batch((int)$batch_number);
				if ($batch && isset($batch['stock_id']) && $batch['stock_id'] !== $stock_id)
					$batch = false;
			}

			if ($batch)
				$payload['batch_id'] = (int)$batch['id'];
		}

		if ($payload['batch_id'] && $qty > 0)
			$payload['batch_input'] = $payload['batch_id'] . ':' . $qty;
	}

	return $payload;
}

/**
 * Recalculate and persist total_amount and refund_amount on an RMA.
 *
 * @param int $rma_id
 * @return void
 */
function _recalc_rma_totals($rma_id)
{
	$sql = "SELECT SUM(quantity_authorized * unit_price) AS total
		FROM " . TB_PREF . "sales_rma_lines WHERE rma_id = " . (int)$rma_id;
	$row = db_fetch(db_query($sql, 'recalc totals'));
	$total = $row ? (float)$row['total'] : 0;

	$rma = get_sales_rma($rma_id);
	$fee_pct = $rma ? (float)$rma['restocking_fee_percent'] : 0;
	$fee_amount = round($total * $fee_pct / 100, 2);
	$refund_amount = round($total - $fee_amount, 2);

	$sql = "UPDATE " . TB_PREF . "sales_rma SET
		total_amount = " . $total . ",
		restocking_fee_amount = " . $fee_amount . ",
		refund_amount = " . $refund_amount . "
				WHERE id = " . (int)$rma_id;
	return sales_dimension_custody_write('sales_rma', (int)$rma_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not recalculate RMA totals') ? true : false;
	}) ? true : false;
}

// ============================================================================
// LIFECYCLE ACTIONS
// ============================================================================

/**
 * Fetch customer and branch defaults for downstream RMA documents.
 *
 * When the RMA was created without an explicit branch, the first active
 * customer branch is used as the downstream document context.
 *
 * @param int $debtor_no
 * @param int $branch_code
 * @return array
 */
function get_sales_rma_document_defaults($debtor_no, $branch_code)
{
	global $path_to_root;

	include_once($path_to_root . '/sales/includes/db/customers_db.inc');
	include_once($path_to_root . '/sales/includes/db/branches_db.inc');

	$customer_row = debtors_master_entity::find($debtor_no);
	$branch = false;

	if ($branch_code > 0)
		$branch = get_cust_branch($debtor_no, $branch_code);

	if (!$branch) {
		$sql = "SELECT * FROM " . TB_PREF . "cust_branch
			WHERE debtor_no = " . (int)$debtor_no . "
			ORDER BY branch_code
			LIMIT 1";
		$branch = db_fetch(db_query($sql, 'Could not get default customer branch for RMA'));
	}

	return array(
		'customer' => $customer_row,
		'branch' => $branch,
	);
}

/**
 * Price list of a return, with the choice whether its prices include tax.
 *
 * The return lines keep the price of the source document, so that document decides. The price list of the customer counts
 * only for a return without a source document.
 *
 * @param array $rma          Return header
 * @param array $customer_row Customer of the return
 * @return array id, name and tax_included
 */
function get_sales_rma_price_list($rma, $customer_row)
{
	$document = false;
	if (in_array((int)$rma['source_type'], array(ST_SALESINVOICE, ST_CUSTDELIVERY), true) && (int)$rma['source_no'] > 0)
		$document = db_fetch(db_query("SELECT tpe, tax_included FROM " . TB_PREF . "debtor_trans
			WHERE type = " . (int)$rma['source_type'] . " AND trans_no = " . (int)$rma['source_no'] . "
			AND debtor_no = " . (int)$rma['debtor_no'], 'Could not read the price list of the source document'));
	$id = $document ? (int)$document['tpe'] : (int)($customer_row['sales_type'] ?? 0);
	$list = db_fetch(db_query("SELECT sales_type, tax_included FROM " . TB_PREF . "sales_types WHERE id = " . $id,
		'Could not read the price list of the return'));
	return array('id' => $id, 'name' => $list ? $list['sales_type'] : '',
		'tax_included' => (int)($document ? $document['tax_included'] : ($list ? $list['tax_included'] : 0)));
}

/**
 * Build approval draft payload for a sales RMA.
 *
 * @param int $rma_id
 * @return array|false
 */
function get_sales_rma_approval_draft_data($rma_id)
{
	$rma = get_sales_rma($rma_id);
	if (!$rma)
		return false;

	$lines = array();
	$source_lines = array();
	$lines_result = get_rma_lines($rma_id);
	while ($line = db_fetch($lines_result)) {
		$source_lines[] = $line;
		$lines[] = array(
			'stock_id' => $line['stock_id'],
			'description' => $line['description'] ? $line['description'] : $line['item_name'],
			'quantity_authorized' => (float)$line['quantity_authorized'],
			'unit_price' => (float)$line['unit_price'],
			'return_condition' => $line['return_condition'],
		);
	}

	// DIM-SAL-003: the source classification an approver reviews is the one the credit will reverse.
	try {
		$classification_sources = sales_credit_rma_approval_evidence($rma, $source_lines);
	}
	catch (DimensionFinancialReferenceWriteException $exception) {
		display_error($exception->getMessage());
		return false;
	}

	return array(
		'classification_sources' => $classification_sources,
		'rma_id' => (int)$rma['id'],
		'reference' => $rma['reference'],
		'request_date' => sql2date($rma['request_date']),
		'debtor_no' => (int)$rma['debtor_no'],
		'customer_name' => $rma['customer_name'],
		'branch_code' => (int)$rma['branch_code'],
		'branch_name' => $rma['branch_name'],
		'return_reason_id' => (int)$rma['return_reason_id'],
		'reason_description' => $rma['reason_description'],
		'return_method' => $rma['return_method'],
		'customer_notes' => $rma['customer_notes'],
		'internal_notes' => $rma['internal_notes'],
		'restocking_fee_percent' => (float)$rma['restocking_fee_percent'],
		'refund_amount' => (float)$rma['refund_amount'],
		'lines' => $lines,
	);
}

/**
 * Find a pending core approval draft for a sales RMA.
 *
 * @param int $rma_id
 * @return array|false
 */
function find_pending_sales_rma_approval_draft($rma_id)
{
	$json = approval_draft_current_json_sql();
	$sql = "SELECT d.*, d.id AS draft_id
		FROM " . TB_PREF . "approval_drafts d
		WHERE d.trans_type = " . db_escape((int)ST_SALESRETURN) . "
			AND d.status = 0
			AND CASE WHEN JSON_VALID(".$json.") THEN JSON_UNQUOTE(JSON_EXTRACT(".$json.", '$.rma_id'))
				= ".db_escape((string)(int)$rma_id)." ELSE 1 END
		ORDER BY d.id DESC
		LIMIT 1";

	$res = db_query($sql, 'Could not get pending Sales RMA approval draft');
	$row = db_fetch($res);

	return $row ? $row : false;
}

/**
 * Check whether a sales RMA has a pending core approval draft.
 *
 * @param int $rma_id
 * @return bool
 */
function has_pending_sales_rma_approval($rma_id)
{
	return find_pending_sales_rma_approval_draft($rma_id) !== false;
}

/**
 * Authorize an RMA (pending → authorized).
 *
 * @param int    $rma_id
 * @param string $notes  Optional internal note
 * @return bool  True on success
 */
function authorize_rma($rma_id, $notes = '')
{
	$auth_notes_sql = '';
	if ($notes !== '')
		$auth_notes_sql = ", internal_notes = CONCAT(IFNULL(internal_notes,''), "
			. db_escape("\n[Auth] " . $notes) . ")";

	$sql = "UPDATE " . TB_PREF . "sales_rma SET
		status = 'authorized',
		authorized_by = " . (int)$_SESSION['wa_current_user']->user . ",
		authorized_date = NOW()"
		. $auth_notes_sql
		. " WHERE id = " . (int)$rma_id . " AND status = 'pending'";
		$success = sales_dimension_status_write('sales_rma', (int)$rma_id, $sql, 'Could not authorize RMA');
	if ($success)
		hook_invoke_all('sales_rma_authorized', $rma_id);
	return $success;
}

/**
 * Reject an RMA (pending → rejected).
 *
 * @param int    $rma_id
 * @param string $rejection_reason
 * @return bool
 */
function reject_rma($rma_id, $rejection_reason)
{
	$sql = "UPDATE " . TB_PREF . "sales_rma SET
		status = 'rejected',
		rejected_by = " . (int)$_SESSION['wa_current_user']->user . ",
		rejected_date = NOW(),
		rejection_reason = " . db_escape($rejection_reason) . "
		WHERE id = " . (int)$rma_id . " AND status = 'pending'";
		$success = sales_dimension_status_write('sales_rma', (int)$rma_id, $sql, 'Could not reject RMA');
	if ($success)
		hook_invoke_all('sales_rma_rejected', $rma_id, $rejection_reason);
	return $success;
}

/**
 * Sync a rejected core draft to the Sales RMA record.
 *
 * @param array  $draft_data
 * @param int    $draft_id
 * @param string $comments
 * @return bool
 */
function reject_sales_rma_draft($draft_data, $draft_id, $comments)
{
	$rma_id = isset($draft_data['rma_id']) ? (int)$draft_data['rma_id'] : 0;
	if ($rma_id <= 0)
		return false;

	$rma = get_sales_rma($rma_id);
	if (!$rma)
		return false;

	if ($rma['status'] !== 'pending')
		return true;

	$reason = trim((string)$comments);
	if ($reason === '')
		$reason = _('Rejected in core approval workflow');

	return reject_rma($rma_id, $reason);
}

/**
 * Sync a cancelled core draft to the Sales RMA record.
 *
 * @param array  $draft_data
 * @param int    $draft_id
 * @param string $comments
 * @return bool
 */
function cancel_sales_rma_draft($draft_data, $draft_id, $comments)
{
	$rma_id = isset($draft_data['rma_id']) ? (int)$draft_data['rma_id'] : 0;
	if ($rma_id <= 0)
		return false;

	$rma = get_sales_rma($rma_id);
	if (!$rma)
		return false;

	if ($rma['status'] !== 'pending')
		return true;

	$reason = trim((string)$comments);
	if ($reason === '')
		$reason = _('Core approval draft cancelled');

	return reject_rma($rma_id, $reason);
}

/** Read the current RMA inside the transaction that will link the downstream document. */
function lock_sales_rma_for_posting($rma_id)
{
	$result = db_query("SELECT * FROM " . TB_PREF . "sales_rma WHERE id = " . (int)$rma_id . " FOR UPDATE",
		'Could not lock RMA for posting');
	return $result ? db_fetch($result) : false;
}

/**
 * Create a WH Return Order from an authorized RMA.
 *
 * Delegates physical goods receipt/inspection/disposition to the existing
 * WH Return Order system (ST_WH_RETURN_ORDER = 53).
 *
 * @param int    $rma_id
 * @param string $warehouse_loc_code  Warehouse location code for the return
 * @return int|false  WH return_id on success, false on failure
 */
function create_wh_return_from_rma($rma_id, $warehouse_loc_code)
{
	global $path_to_root;
	include_once($path_to_root . '/inventory/warehouse/includes/db/warehouse_returns_db.inc');

	// Serialize warehouse creation with a competing direct credit or a second warehouse request.
	if (!begin_transaction())
		return false;
	$rma = lock_sales_rma_for_posting($rma_id);
	if (!$rma || $rma['status'] !== 'authorized' || $rma['wh_return_order_id'] || $rma['credit_note_no']) {
		cancel_transaction();
		return false;
	}
	$lines_result = get_rma_lines($rma_id);
	$lines = array();
	while ($lines_result && $line = db_fetch($lines_result))
		$lines[] = $line;
	// The warehouse cannot receive goods with serial numbers or lots without knowing which ones come back, nor half a piece.
	if (!$lines || \Notrinos\Sales\ReturnNumbers::missing($lines) || \Notrinos\Sales\ReturnNumbers::partRefusal($rma, $lines) !== '') {
		cancel_transaction();
		return false;
	}
	$wh_return_id = add_return_order(
		'customer',
		$warehouse_loc_code,
		today(),
		(int)$rma['debtor_no'],
		null,
		ST_SALESRETURN,
		$rma_id,
		'RMA#' . $rma['id'],
				'Created from RMA ' . $rma['reference']
	);
	if (!$wh_return_id) {
		cancel_transaction();
		return false;
	}

	foreach ($lines as $line) {
		$tracking = resolve_rma_line_tracking_payload($line);
				if (add_return_order_line(
			$wh_return_id,
			$line['stock_id'],
			(float)$line['quantity_authorized'],
			null,
			$tracking['serial_id'],
			$tracking['batch_id'],
			null,
			$line['notes']
		) === false) {
			cancel_transaction();
			return false;
		}
	}

	// Link WH return back to RMA and advance status
	$sql = "UPDATE " . TB_PREF . "sales_rma SET
		wh_return_order_id = " . (int)$wh_return_id . ",
		status = 'wh_processing'
		WHERE id = " . (int)$rma_id;
		sales_dimension_custody_write('sales_rma', (int)$rma_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not link WH return to RMA') ? true : false;
	}) or dimension_financial_reference_failure();


		if (!commit_transaction()) {
		cancel_transaction();
		return false;
	}

	hook_invoke_all('sales_rma_wh_return_created', $rma_id, $wh_return_id);
	return $wh_return_id;
}

/**
 * Release a return from the credit note that is being voided, so that one new credit can replace it.
 * The return goes back to where it was before the credit, and its internal notes keep the voided number.
 *
 * @param int $credit_no Credit note number
 * @return bool
 */
function reopen_rma_credit($credit_no)
{
	$rows = db_query("SELECT id, wh_return_order_id FROM " . TB_PREF . "sales_rma
		WHERE credit_note_no = " . (int)$credit_no . " AND status = 'refunded'
		FOR UPDATE", 'Could not verify the RMA credit being voided');
	if (!$rows || db_num_rows($rows) > 1)
		return false;
	$rma = db_fetch($rows);
	if (!$rma)
		return true;
	$id = (int)$rma['id'];
	$note = "\n" . sprintf(_('Credit note #%d was voided on %s.'), (int)$credit_no, Today());
	$status = (int)$rma['wh_return_order_id'] > 0 ? 'wh_processing' : 'authorized';
	return sales_dimension_custody_write('sales_rma', $id, array(), function() use ($id, $note, $status) {
		return db_query("UPDATE " . TB_PREF . "sales_rma SET credit_note_no = 0, status = '" . $status . "',
			internal_notes = CONCAT(IFNULL(internal_notes,''), " . db_escape($note) . ")
			WHERE id = " . $id, 'Could not reopen the return') ? true : false;
	});
}

/**
 * Match a warehouse credit to the locked receipt, including every tracking identity.
 * The RMA writer creates one warehouse line per authorized line. A missing, split
 * or amended line needs review before the full authorization can be credited.
 */
function sales_rma_receipt_matches($rma, $lines)
{
	$id = (int)$rma['wh_return_order_id'];
	$result = db_query("SELECT return_id FROM " . TB_PREF . "wh_return_orders
		WHERE return_id = " . $id . " AND return_type = 'customer'
		AND source_doc_type = " . ST_SALESRETURN . " AND source_doc_no = " . (int)$rma['id'] . "
		AND customer_id = " . (int)$rma['debtor_no'] . "
		AND status IN ('received', 'inspected', 'completed') FOR UPDATE", 'Could not lock RMA receipt');
	if (!$result || !db_num_rows($result) || !$lines)
		return false;

	$result = db_query("SELECT stock_id, qty_expected, qty_received, serial_id, batch_id
		FROM " . TB_PREF . "wh_return_order_lines WHERE return_id = " . $id . " ORDER BY line_id FOR UPDATE",
		'Could not lock RMA receipt lines');
	if (!$result || db_num_rows($result) != count($lines))
		return false;

	foreach ($lines as $line) {
		$received = db_fetch($result);
		$tracking = resolve_rma_line_tracking_payload($line);
		if (!$received || $received['stock_id'] !== $line['stock_id'] || $received['qty_received'] <= 0
			|| $received['qty_received'] != $received['qty_expected']
			|| (float)$received['qty_received'] !== (float)$line['quantity_authorized']
			|| (!empty($line['serial_number']) && !$tracking['serial_id'])
			|| (!empty($line['batch_number']) && !$tracking['batch_id'])
			// Tracked goods from before the return asked for their numbers take them from the receipt.
			|| (((int)$received['serial_id'] !== (int)$tracking['serial_id'] || (int)$received['batch_id'] !== (int)$tracking['batch_id'])
				&& !(empty($line['serial_number']) && empty($line['batch_number']) && \Notrinos\Sales\ReturnNumbers::needed($line['stock_id']))))
			return false;
	}
	return true;
}

/**
 * Reserve invoice quantities under the same transaction as the resulting credit.
 * Classification evidence alone cannot consume a line. Keep the actual invoice detail as its parent.
 */
function sales_rma_invoice_sources($rma, $lines, $links, &$cart) {
	$number = (int)$rma['source_no'];
	$invoice = db_fetch(db_query("SELECT version FROM ".TB_PREF."debtor_trans
		WHERE type=".ST_SALESINVOICE." AND trans_no=".$number." AND debtor_no=".(int)$rma['debtor_no']."
		AND branch_code=".(int)$rma['branch_code']." FOR UPDATE", 'Could not lock RMA invoice'));
	if (!$invoice)
		return false;
	$cart->src_docs = array($number => (int)$invoice['version']);
	$rows = db_query("SELECT id,stock_id,quantity-qty_done AS remaining FROM ".TB_PREF."debtor_trans_details
		WHERE debtor_trans_type=".ST_SALESINVOICE." AND debtor_trans_no=".$number." ORDER BY id FOR UPDATE",
		'Could not lock RMA invoice lines');
	$available = array();
	while ($row = db_fetch($rows))
		$available[$row['stock_id']][$row['id']] = (float)$row['remaining'];

	// Older RMA credits have no parent detail. Do not assume those units are still free.
	$prior = db_query("SELECT r.id FROM ".TB_PREF."sales_rma r JOIN ".TB_PREF."debtor_trans_details d
		ON d.debtor_trans_type=".ST_CUSTCREDIT." AND d.debtor_trans_no=r.credit_note_no
		WHERE r.source_type=".ST_SALESINVOICE." AND r.source_no=".$number."
		AND r.credit_note_no>0 AND d.quantity>0 AND COALESCE(d.src_id,0)=0 LIMIT 1 FOR UPDATE",
		'Could not verify earlier return credits');
	if (!$prior || db_num_rows($prior))
		return false;

	$sources = array();
	foreach ($lines as $index => $line) {
		$stock = $line['stock_id'];
		$qty = (float)$line['quantity_authorized'];
		if ($qty <= 0 || empty($available[$stock]))
			return false;
		foreach ($available[$stock] as $id => $balance) {
			if (isset($links[$index]) && $id != $links[$index]['id'])
				continue;
			if (round($balance - $qty, 8) < 0)
				continue;
			$available[$stock][$id] -= $qty;
			$sources[$index] = $id;
			break;
		}
		if (!isset($sources[$index]))
			return false;
	}
	return $sources;
}

/**
 * Create a credit note from an RMA (after WH processing or upon authorization).
 *
 * Uses existing write_credit_note() via Cart.  The credit note amount is
 * the refund_amount (total minus any restocking fee).
 *
 * @param int $rma_id
 * @return int|false  Credit note trans_no or false on failure
 */
function create_credit_from_rma($rma_id)
{
	global $path_to_root;
	if (!current_user_has_access('SA_SALESRETURN') || !current_user_has_access('SA_SALESCREDIT'))
		return false;
	include_once($path_to_root . '/sales/includes/cart_class.inc');
	include_once($path_to_root . '/sales/includes/sales_db.inc');
	include_once($path_to_root . '/sales/includes/db/sales_credit_db.inc');

	if (!begin_transaction())
		return false;
	$rma = lock_sales_rma_for_posting($rma_id);
	$warehouse = !empty($rma['wh_return_order_id']);
	if (!$rma || $rma['credit_note_no'] || $rma['status'] !== ($warehouse ? 'wh_processing' : 'authorized')) {
		cancel_transaction();
		return false;
	}

	$lines_result = get_rma_lines($rma_id);
	$lines = array();
	while ($lines_result && $line = db_fetch($lines_result))
		$lines[] = $line;

	if (!$lines || ($warehouse ? !sales_rma_receipt_matches($rma, $lines) : \Notrinos\Sales\ReturnNumbers::partRefusal($rma, $lines) !== '')) {
		cancel_transaction();
		return false;
	}

	// Only the linked receipt owns stock, tracking and the cost reversal.
	$cart = new Cart(ST_CUSTCREDIT);
	$cart->warehouse_return_id = (int)$rma['wh_return_order_id'];
	$defaults = get_sales_rma_document_defaults($rma['debtor_no'], $rma['branch_code']);
	$customer_row = $defaults['customer'];
	$branch = $defaults['branch'];
	if (!$customer_row) {
		cancel_transaction();
		return false;
	}

	$branch_code = $branch ? (int)$branch['branch_code'] : (int)$rma['branch_code'];
	list($site, $site_refusal) = \Notrinos\Sales\ReturnSite::ofCredit($rma, $lines,
		isset($branch['default_location']) ? (string)$branch['default_location'] : '');
	if ($site_refusal !== '') {
		cancel_transaction();
		return false;
	}

	$cart->set_customer(
		$rma['debtor_no'],
		$customer_row['name'],
		$customer_row['curr_code'],
		isset($customer_row['discount']) ? (float)$customer_row['discount'] : 0,
		isset($customer_row['payment_terms']) ? (int)$customer_row['payment_terms'] : 0
	);
	$cart->set_branch($branch_code, $branch ? (int)$branch['tax_group_id'] : 0,
		'', '', '');
	$price_list = get_sales_rma_price_list($rma, $customer_row);
	$cart->set_sales_type($price_list['id'], $price_list['name'], $price_list['tax_included'], 1);
	$cart->set_location($site, '');
	$cart->Branch = $branch_code;
	$cart->ship_via = isset($branch['default_ship_via']) ? (int)$branch['default_ship_via'] : 0;
	$cart->deliver_to = isset($branch['br_name']) ? $branch['br_name'] : '';
	$cart->delivery_address = isset($branch['br_post_address']) && $branch['br_post_address'] !== ''
		? $branch['br_post_address']
		: (isset($branch['br_address']) ? $branch['br_address'] : '');
	$cart->cust_ref = isset($branch['branch_ref']) ? $branch['branch_ref'] : '';
	$cart->phone = isset($branch['phone']) ? $branch['phone'] : '';
	$cart->document_date = today();
	$cart->reference = $rma['reference'] . '-CN';
	$cart->Comments = _('Credit note for RMA ') . $rma['reference'];

	// Apply restocking fee as a discount so net amount = refund_amount
	$fee_pct = (float)$rma['restocking_fee_percent'];
	$tracking_post_keys = array();

	// DIM-SAL-003: link each returned line to the source line whose classification it reverses. The links
	// are classification carriers only. Invoice quantities use the locked parent details below.
	// An ambiguous or unclassifiable link refuses the credit before anything is written.
	try {
		$source_links = sales_credit_rma_source_links($rma, $lines);
	}
	catch (DimensionFinancialReferenceWriteException $exception) {
		cancel_transaction();
		return false;
	}
	if ($source_links !== null || $warehouse)
		$cart->classification_rma = array('rma_id' => (int)$rma['id'], 'reference' => (string)$rma['reference'],
			'source_type' => (int)$rma['source_type'], 'source_no' => (int)$rma['source_no']);

	$parents = array();
	if ((int)$rma['source_type'] === ST_SALESINVOICE) {
		$parents = sales_rma_invoice_sources($rma, $lines, $source_links, $cart);
		if ($parents === false) {
			cancel_transaction();
			return false;
		}
	}

	foreach ($lines as $line_index => $line) {
		$cart_line_no = count($cart->line_items);
		$cart->add_to_cart(
			$cart_line_no,
			$line['stock_id'],
			(float)$line['quantity_authorized'],
			(float)$line['unit_price'],
			$fee_pct / 100,
			0,
			0,
			$line['description']
		);
		if (isset($parents[$line_index]))
			$cart->line_items[$cart_line_no]->src_id = $parents[$line_index];
		if ($source_links !== null && isset($source_links[$line_index]))
			$cart->line_items[$cart_line_no]->classification_source_line = array(
				'trans_type' => $source_links[$line_index]['trans_type'], 'id' => $source_links[$line_index]['id']);

		if ($warehouse)
			continue;
		$tracking = resolve_rma_line_tracking_payload($line);
		if ($tracking['serial_input'] !== '') {
			$serial_key = 'credit_serial_' . $cart_line_no;
			$_POST[$serial_key] = $tracking['serial_input'];
			$tracking_post_keys[] = $serial_key;
		}
		if ($tracking['batch_input'] !== '') {
			$batch_key = 'credit_batch_' . $cart_line_no;
			$_POST[$batch_key] = $tracking['batch_input'];
			$tracking_post_keys[] = $batch_key;
		}
	}

	$credit_no = $cart->write(0);
	foreach ($tracking_post_keys as $tracking_post_key)
		unset($_POST[$tracking_post_key]);
	// Cart::write() reports a refusal (including a refused classification) as a negative number.
	if (!$credit_no || $credit_no <= 0) {
		cancel_transaction();
		return false;
	}

	// Link credit note back to RMA and close it
	$sql = "UPDATE " . TB_PREF . "sales_rma SET
		credit_note_no = " . (int)$credit_no . ",
		status = 'refunded'
		WHERE id = " . (int)$rma_id;
	if (!sales_dimension_custody_write('sales_rma', (int)$rma_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not link credit note to RMA') ? true : false;
	}) || !commit_transaction()) {
		cancel_transaction();
		return false;
	}

	hook_invoke_all('sales_rma_credit_created', $rma_id, $credit_no);
	return $credit_no;
}

/**
 * Create a replacement sales order from an RMA.
 *
 * @param int $rma_id
 * @return int|false  Sales order number or false on failure
 */
function create_replacement_from_rma($rma_id)
{
	global $path_to_root;
	include_once($path_to_root . '/sales/includes/cart_class.inc');
	include_once($path_to_root . '/sales/includes/sales_db.inc');

	$rma = get_sales_rma($rma_id);
	if (!$rma || !in_array($rma['status'], array('authorized', 'wh_processing')))
		return false;

	$lines_result = get_rma_lines($rma_id);
	$lines = array();
	while ($line = db_fetch($lines_result))
		$lines[] = $line;

	if (empty($lines))
		return false;

	$cart = new Cart(ST_SALESORDER);
	$defaults = get_sales_rma_document_defaults($rma['debtor_no'], $rma['branch_code']);
	$customer_row = $defaults['customer'];
	$branch = $defaults['branch'];
	if (!$customer_row)
		return false;

	$branch_code = $branch ? (int)$branch['branch_code'] : (int)$rma['branch_code'];

	$cart->set_customer(
		$rma['debtor_no'],
		$customer_row['name'],
		$customer_row['curr_code'],
		isset($customer_row['discount']) ? (float)$customer_row['discount'] : 0,
		isset($customer_row['payment_terms']) ? (int)$customer_row['payment_terms'] : 0
	);
	$cart->set_branch($branch_code, $branch ? (int)$branch['tax_group_id'] : 0,
		'', '', '');
	$price_list = get_sales_rma_price_list($rma, $customer_row);
	$cart->set_sales_type($price_list['id'], $price_list['name'], $price_list['tax_included'], 1);
	$cart->set_location(isset($branch['default_location']) ? $branch['default_location'] : '', '');
	$cart->Branch = $branch_code;
	$cart->ship_via = isset($branch['default_ship_via']) ? (int)$branch['default_ship_via'] : 0;
	$cart->deliver_to = isset($branch['br_name']) ? $branch['br_name'] : '';
	$cart->delivery_address = isset($branch['br_post_address']) && $branch['br_post_address'] !== ''
		? $branch['br_post_address']
		: (isset($branch['br_address']) ? $branch['br_address'] : '');
	$cart->cust_ref = isset($branch['branch_ref']) ? $branch['branch_ref'] : '';
	$cart->phone = isset($branch['phone']) ? $branch['phone'] : '';
	$cart->document_date = today();
	$cart->salesman = isset($branch['salesman']) ? (int)$branch['salesman'] : 0;
	$cart->reference = 'Replacement-' . $rma['reference'];
	$cart->Comments = _('Replacement order for RMA ') . $rma['reference'];

	foreach ($lines as $line) {
		$cart->add_to_cart(
			count($cart->line_items),
			$line['stock_id'],
			(float)$line['quantity_authorized'],
			(float)$line['unit_price'],
			0,
			0,
			0,
			$line['description']
		);
	}

	$order_no = $cart->write(1);
	if ($order_no == -1)
		return false;
	$order_no = key($cart->trans_no);

	$sql = "UPDATE " . TB_PREF . "sales_rma SET
		replacement_order_no = " . (int)$order_no . "
		WHERE id = " . (int)$rma_id;
		sales_dimension_custody_write('sales_rma', (int)$rma_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not link replacement order to RMA') ? true : false;
	}) or dimension_financial_reference_failure();


	hook_invoke_all('sales_rma_replacement_created', $rma_id, $order_no);
	return $order_no;
}

// ============================================================================
// PRE-POPULATE FROM SOURCE DOCUMENT
// ============================================================================

/**
 * Fetch items from an original customer invoice suitable for pre-populating
 * RMA line items.
 *
 * @param int $trans_no  ST_SALESINVOICE transaction number
 * @return resource|false DB result or false if not found
 */
function get_invoice_items_for_rma($trans_no)
{
	$sql = "SELECT d.id, d.stock_id, d.description, d.quantity, d.unit_price, d.discount_percent,
		m.description AS item_name
		FROM " . TB_PREF . "debtor_trans_details d
		LEFT JOIN " . TB_PREF . "stock_master m
			ON CONVERT(m.stock_id USING utf8mb4) COLLATE utf8mb4_general_ci = CONVERT(d.stock_id USING utf8mb4) COLLATE utf8mb4_general_ci
		WHERE d.debtor_trans_type = " . ST_SALESINVOICE . "
		AND d.debtor_trans_no = " . (int)$trans_no . "
		AND d.quantity > 0
		ORDER BY d.id";
	return db_query($sql, 'Could not get invoice items for RMA');
}

/** Resolve an active branch from the original customer document in this company. */
function get_sales_rma_source($type, $number)
{
	if (!in_array($type, array(ST_SALESINVOICE, ST_CUSTDELIVERY), true) || $number <= 0)
		return false;
	$sql = "SELECT t.debtor_no, t.branch_code FROM ".TB_PREF."debtor_trans t
		JOIN ".TB_PREF."cust_branch b ON b.debtor_no=t.debtor_no AND b.branch_code=t.branch_code
		WHERE t.type=".(int)$type." AND t.trans_no=".(int)$number." AND b.inactive=0";
	return db_fetch(db_query($sql, 'Could not read return source'));
}

/** Verify the selected branch still belongs to the customer. */
function sales_rma_branch_available($customer, $branch)
{
	$sql = "SELECT branch_code FROM ".TB_PREF."cust_branch WHERE debtor_no=".(int)$customer."
		AND branch_code=".(int)$branch." AND inactive=0";
	return db_num_rows(db_query($sql, 'Could not verify return branch')) === 1;
}

/**
 * Fetch items from an original customer delivery suitable for RMA line items.
 *
 * @param int $trans_no  ST_CUSTDELIVERY transaction number
 * @return resource|false
 */
function get_delivery_items_for_rma($trans_no)
{
	$sql = "SELECT d.id, d.stock_id, d.description, d.quantity, d.unit_price, d.discount_percent,
		m.description AS item_name
		FROM " . TB_PREF . "debtor_trans_details d
		LEFT JOIN " . TB_PREF . "stock_master m
			ON CONVERT(m.stock_id USING utf8mb4) COLLATE utf8mb4_general_ci = CONVERT(d.stock_id USING utf8mb4) COLLATE utf8mb4_general_ci
		WHERE d.debtor_trans_type = " . ST_CUSTDELIVERY . "
		AND d.debtor_trans_no = " . (int)$trans_no . "
		AND d.quantity > 0
		ORDER BY d.id";
	return db_query($sql, 'Could not get delivery items for RMA');
}

// ============================================================================
// ANALYTICS
// ============================================================================

/**
 * Summarise RMA data for analytics display.
 *
 * Returns an associative array with keys:
 *   total_rmas, pending, authorized, wh_processing, refunded, rejected,
 *   total_refund_amount (credited RMAs only), avg_processing_days
 *
 * @param string $date_from  SQL date or ''
 * @param string $date_to    SQL date or ''
 * @param int    $debtor_no  0 = all customers
 * @return array
 */
function get_rma_analytics($date_from = '', $date_to = '', $debtor_no = 0)
{
	$where = " WHERE 1=1";
	if ($debtor_no)
		$where .= " AND debtor_no = " . (int)$debtor_no;
	if ($date_from !== '')
		$where .= " AND request_date >= '" . $date_from . "'";
	if ($date_to !== '')
		$where .= " AND request_date <= '" . $date_to . "'";

	$sql = "SELECT
		COUNT(*) AS total_rmas,
		SUM(status = 'pending') AS pending,
		SUM(status = 'authorized') AS authorized,
		SUM(status = 'wh_processing') AS wh_processing,
		SUM(status = 'refunded') AS refunded,
		SUM(status = 'rejected') AS rejected,
		SUM(CASE WHEN status = 'refunded' THEN refund_amount ELSE 0 END) AS total_refund_amount,
		AVG(CASE WHEN authorized_date IS NOT NULL
			THEN DATEDIFF(authorized_date, request_date) END) AS avg_processing_days
		FROM " . TB_PREF . "sales_rma" . $where;

	$result = db_query($sql, 'Could not get RMA analytics');
	$row = db_fetch($result);
	if (!$row)
		return array(
			'total_rmas' => 0, 'pending' => 0, 'authorized' => 0,
			'wh_processing' => 0, 'refunded' => 0, 'rejected' => 0,
			'total_refund_amount' => 0, 'avg_processing_days' => 0,
		);

	// Ensure numeric types
	foreach ($row as $k => $v)
		$row[$k] = $v !== null ? (float)$v : 0;

	return $row;
}

/**
 * Fetch top return reasons by frequency.
 *
 * @param int    $limit
 * @param string $date_from SQL date or ''
 * @param string $date_to   SQL date or ''
 * @return resource DB result
 */
function get_rma_reasons_breakdown($limit = 5, $date_from = '', $date_to = '')
{
	$where = " WHERE 1=1";
	if ($date_from !== '')
		$where .= " AND r.request_date >= '" . $date_from . "'";
	if ($date_to !== '')
		$where .= " AND r.request_date <= '" . $date_to . "'";

	$sql = "SELECT rs.description AS reason, COUNT(*) AS count
		FROM " . TB_PREF . "sales_rma r
		LEFT JOIN " . TB_PREF . "sales_rma_reasons rs ON rs.id = r.return_reason_id"
		. $where . "
		GROUP BY r.return_reason_id
		ORDER BY count DESC
		LIMIT " . (int)$limit;
	return db_query($sql, 'Could not get RMA reasons breakdown');
}

/**
 * The description an RMA line copies from its item.
 *
 * @param string $stock_id Item code
 * @return array|false Row with description, or false when there is no such item
 */
function get_rma_item_description_row($stock_id)
{
	return db_fetch(db_query("SELECT description FROM " . TB_PREF . "stock_master WHERE stock_id = " . db_escape($stock_id), 'get item'));
}
