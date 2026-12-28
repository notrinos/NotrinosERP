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
require_once __DIR__ . '/warehouse_config_tracking_db.inc';
require_once __DIR__ . '/../../../includes/db/inventory_event_classification_db.inc';

/**
 * DIM-INV-002: the pair that the original delivery or receipt of a returned item actually posted.
 *
 * @param array  $order    Return order header (source_doc_type / source_doc_no)
 * @param string $stock_id Returned item
 * @return array|null Original pair with its source reference, or null when the return has no source
 */
function warehouse_return_original_pair($order, $stock_id)
{
	if (empty($order['source_doc_type']) || empty($order['source_doc_no']))
		return null;
	return inventory_event_classification_source_pair($order['source_doc_type'], $order['source_doc_no'], $stock_id);
}

/**
 * DIM-INV-002: capture the classification of one return posting before its first ledger row.
 *
 * @param array  $order  Return order header
 * @param array  $rows   Return order line rows being posted
 * @param int    $adj_id Adjustment number the return posts under
 * @param string $date_  Posting date (display format)
 * @param string $event  Evidence event name
 * @return array|null Capture result, or null on a legacy install
 * @throws DimensionFinancialReferenceWriteException
 */
function warehouse_return_capture_classification($order, $rows, $adj_id, $date_, $event)
{
	if (!inventory_event_classification_ready())
		return null;
	$lines = array();
	foreach ($rows as $row)
		$lines[] = inventory_event_classification_line($row['stock_id'], $row['qty_expected'],
			warehouse_return_original_pair($order, $row['stock_id']),
			array('return_id' => (int)$order['return_id'], 'return_line' => (int)$row['line_id'],
				'return_no' => (int)$order['return_no']));
	try {
		return inventory_event_classification_capture(ST_INVADJUST, $adj_id, $date_, $lines, $event,
			array('return_id' => (int)$order['return_id'], 'location' => (string)$order['warehouse_loc_code']));
	} catch (DimensionFinancialReferenceWriteException $exception) {
		// The whole posting (stock moves, ledger rows and revisions) is rolled back together.
		cancel_transaction();
		throw $exception;
	}
}

/**
 * Warehouse Returns — CRUD, lifecycle management, inspection, disposition routing.
 *
 * Return order lifecycle: Draft → Received → Inspected → Completed (or Cancelled)
 *
 * Supports both Customer Returns and Supplier Returns with disposition codes:
 *   restock  — Return to available inventory
 *   refurbish — Send to refurbishment area
 *   scrap    — Write off as scrap (creates scrap entry)
 *   return_to_vendor — Ship back to supplier
 *
 * Tables: 0_wh_return_orders, 0_wh_return_order_lines, 0_stock_moves, 0_gl_trans
 *
 * @package NotrinosERP
 * @subpackage Inventory/Warehouse
 */

/**
 * Get valid return order types.
 *
 * @return array type_code => label
 */
function get_return_order_types() {
	return array(
		'customer'  => _('Customer Return'),
		'supplier'  => _('Supplier Return'),
	);
}

/**
 * Get valid return order statuses.
 *
 * @return array status_code => label
 */
function get_return_order_statuses() {
	return array(
		'draft'     => _('Draft'),
		'received'  => _('Received'),
		'inspected' => _('Inspected'),
		'completed' => _('Completed'),
		'cancelled' => _('Cancelled'),
	);
}

/**
 * Get CSS color for a return order status.
 *
 * @param string $status Status code
 * @return string Hex color
 */
function get_return_status_color($status) {
	$colors = array(
		'draft'     => '#6c757d',
		'received'  => '#007bff',
		'inspected' => '#ffc107',
		'completed' => '#28a745',
		'cancelled' => '#dc3545',
	);
	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Get valid disposition codes.
 *
 * @return array code => label
 */
function get_return_disposition_codes() {
	return array(
		'restock'          => _('Restock'),
		'refurbish'        => _('Refurbish'),
		'scrap'            => _('Scrap'),
		'return_to_vendor' => _('Return to Vendor'),
	);
}

/**
 * Get CSS color for a disposition code.
 *
 * @param string $code Disposition code
 * @return string Hex color
 */
function get_disposition_color($code) {
	$colors = array(
		'restock'          => '#28a745',
		'refurbish'        => '#17a2b8',
		'scrap'            => '#dc3545',
		'return_to_vendor' => '#fd7e14',
	);
	return isset($colors[$code]) ? $colors[$code] : '#6c757d';
}

/**
 * Get the next sequential return order number.
 *
 * @return int Next return_no
 */
function get_next_return_order_no() {
	$sql = "SELECT COALESCE(MAX(return_no), 0) + 1 AS next_no FROM " . TB_PREF . "wh_return_orders";
	$result = db_query($sql, 'Could not get next return order number');
	$row = db_fetch($result);
	return (int)$row['next_no'];
}

/**
 * Create a new return order header.
 *
 * @param string      $return_type       'customer' or 'supplier'
 * @param string      $warehouse_loc_code Warehouse location code (0_locations.loc_code)
 * @param string      $return_date       Return date (display format)
 * @param int|null    $customer_id       Customer ID (for customer returns)
 * @param int|null    $supplier_id       Supplier ID (for supplier returns)
 * @param int|null    $source_doc_type   Source document type (ST_ constant)
 * @param int|null    $source_doc_no     Source document number
 * @param string|null $reference         External reference
 * @param string|null $memo              Notes
 * @return int return_id
 */
function add_return_order($return_type, $warehouse_loc_code, $return_date,
	$customer_id = null, $supplier_id = null,
	$source_doc_type = null, $source_doc_no = null,
	$reference = null, $memo = null) {

	$return_no = get_next_return_order_no();

	$sql = "INSERT INTO " . TB_PREF . "wh_return_orders (
		return_no, return_type, status, warehouse_loc_code, return_date,
		customer_id, supplier_id, source_doc_type, source_doc_no,
		reference, memo
	) VALUES ("
		. (int)$return_no . ", "
		. db_escape($return_type) . ", "
		. "'draft', "
		. db_escape($warehouse_loc_code) . ", "
		. "'" . date2sql($return_date) . "', "
		. ($customer_id ? (int)$customer_id : 'NULL') . ", "
		. ($supplier_id ? (int)$supplier_id : 'NULL') . ", "
		. ($source_doc_type !== null ? (int)$source_doc_type : 'NULL') . ", "
		. ($source_doc_no !== null ? (int)$source_doc_no : 'NULL') . ", "
		. ($reference ? db_escape($reference) : 'NULL') . ", "
		. ($memo ? db_escape($memo) : 'NULL')
		. ")";
		// The native birth writes no metadata: the stored default must stay NULL.
	return warehouse_config_dimension_write('wh_return_orders', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'Could not create return order') ? db_insert_id() : false;
	});
}

/**
 * Update a return order header (only when in Draft status).
 *
 * @param int         $return_id         Return order ID
 * @param string      $return_type       'customer' or 'supplier'
 * @param string      $warehouse_loc_code Warehouse location code
 * @param string      $return_date       Return date (display format)
 * @param int|null    $customer_id       Customer ID
 * @param int|null    $supplier_id       Supplier ID
 * @param int|null    $source_doc_type   Source document type
 * @param int|null    $source_doc_no     Source document number
 * @param string|null $reference         External reference
 * @param string|null $memo              Notes
 * @return bool Success
 */
function update_return_order($return_id, $return_type, $warehouse_loc_code, $return_date,
	$customer_id = null, $supplier_id = null,
	$source_doc_type = null, $source_doc_no = null,
	$reference = null, $memo = null) {

	$sql = "UPDATE " . TB_PREF . "wh_return_orders SET "
		. "return_type = " . db_escape($return_type) . ", "
		. "warehouse_loc_code = " . db_escape($warehouse_loc_code) . ", "
		. "return_date = '" . date2sql($return_date) . "', "
		. "customer_id = " . ($customer_id ? (int)$customer_id : 'NULL') . ", "
		. "supplier_id = " . ($supplier_id ? (int)$supplier_id : 'NULL') . ", "
		. "source_doc_type = " . ($source_doc_type !== null ? (int)$source_doc_type : 'source_doc_type') . ", "
		. "source_doc_no = " . ($source_doc_no !== null ? (int)$source_doc_no : 'source_doc_no') . ", "
		. "reference = " . ($reference ? db_escape($reference) : 'NULL') . ", "
		. "memo = " . ($memo ? db_escape($memo) : 'NULL')
		. " WHERE return_id = " . (int)$return_id
		. " AND status = 'draft'";
		return warehouse_config_dimension_status_write('wh_return_orders', (int)$return_id, $sql, 'Could not update return order');
}

/**
 * Find an open return order line for a serial number.
 *
 * @param int $serial_id Serial number id
 * @return array|false Matching open return line row or false
 */
function find_open_return_line_by_serial($serial_id)
{
	$sql = "SELECT rl.line_id, ro.return_id, ro.return_no, ro.status
		FROM " . TB_PREF . "wh_return_order_lines rl
		INNER JOIN " . TB_PREF . "wh_return_orders ro ON ro.return_id = rl.return_id
		WHERE rl.serial_id = " . (int)$serial_id
		. " AND ro.status IN ('draft', 'received', 'inspected')
		ORDER BY rl.line_id DESC LIMIT 1";
	$result = db_query($sql, 'Could not find open return line by serial');
	return db_fetch($result);
}

/**
 * Normalize and validate optional return-order line text input.
 *
 * @param mixed  $value         Submitted value
 * @param int    $max_length    Maximum allowed length
 * @param string $field_label   Translated field label
 * @param string $error_message Output error text
 * @return string|null|false Normalized value, null for blank input, false on validation failure
 */
function normalize_return_order_line_text($value, $max_length, $field_label, &$error_message)
{
	if ($value === null || $value === '')
		return null;

	if (!is_scalar($value)) {
		$error_message = sprintf(_('%s must be plain text.'), $field_label);
		return false;
	}

	$value = trim((string)$value);
	if ($value === '')
		return null;

	$length = function_exists('mb_strlen') ? mb_strlen($value, 'UTF-8') : strlen($value);
	if ($length > $max_length) {
		$error_message = sprintf(_('%s cannot exceed %s characters.'), $field_label, $max_length);
		return false;
	}

	return $value;
}

/**
 * Validate a tracked return line before it is inserted.
 *
 * @param int         $return_id    Return order id
 * @param string      $stock_id     Item code
 * @param float       $qty_expected Expected quantity
 * @param int|null    $serial_id    Serial id
 * @param int|null    $batch_id     Batch id
 * @param string|null $error_message Output error text
 * @return bool
 */
function validate_return_order_line_request($return_id, $stock_id, $qty_expected,
	$serial_id = null, $batch_id = null, &$error_message = '')
{
	$error_message = '';
	$order = get_return_order($return_id);
	if (!$order || $order['status'] !== 'draft') {
		$error_message = _('Only draft return orders can accept new line items.');
		return false;
	}

	if (!is_scalar($qty_expected) || (float)$qty_expected <= 0) {
		$error_message = _('Return quantity must be greater than zero.');
		return false;
	}

	$tracking_mode = function_exists('get_item_tracking_mode')
		? get_item_tracking_mode($stock_id)
		: 'none';
	$requires_serial = in_array($tracking_mode, array('serial', 'serial_batch'));
	$requires_batch = in_array($tracking_mode, array('batch', 'serial_batch'));
	$qty_expected = (float)$qty_expected;

	if ($requires_serial && !$serial_id) {
		$error_message = _('A serial number is required for this tracked item.');
		return false;
	}

	if ($requires_batch && !$batch_id) {
		$error_message = _('A batch number is required for this tracked item.');
		return false;
	}

	if ($requires_serial && abs($qty_expected - 1.0) > 0.000001) {
		$error_message = _('Serial-tracked returns must use a quantity of exactly 1.');
		return false;
	}

	if ($serial_id) {
		$serial = function_exists('get_serial_number') ? get_serial_number($serial_id) : false;
		if (!$serial) {
			$error_message = _('The selected serial number was not found.');
			return false;
		}

		if ($serial['stock_id'] !== $stock_id) {
			$error_message = _('The selected serial number does not belong to the chosen item.');
			return false;
		}

		if ($order['return_type'] === 'customer') {
			$allowed_statuses = array('delivered', 'in_repair', 'recalled');
			if (!$order['customer_id'] || (int)$serial['customer_id'] !== (int)$order['customer_id']) {
				$error_message = _('The selected serial number is not assigned to this customer.');
				return false;
			}
			if (!in_array($serial['status'], $allowed_statuses)) {
				$error_message = sprintf(
					_('The selected serial number cannot be returned while its status is %s.'),
					$serial['status']
				);
				return false;
			}
		}

		$existing_line = find_open_return_line_by_serial($serial_id);
		if ($existing_line) {
			$error_message = sprintf(
				_('This serial number is already assigned to open return order RO#%s.'),
				$existing_line['return_no']
			);
			return false;
		}

		if ($requires_batch && (int)$serial['batch_id'] !== (int)$batch_id) {
			$error_message = _('The selected serial number does not belong to the chosen batch.');
			return false;
		}
	}

	if ($batch_id) {
		$batch = function_exists('get_stock_batch') ? get_stock_batch($batch_id) : false;
		if (!$batch) {
			$error_message = _('The selected batch number was not found.');
			return false;
		}

		if ($batch['stock_id'] !== $stock_id) {
			$error_message = _('The selected batch number does not belong to the chosen item.');
			return false;
		}
	}

	return true;
}

/**
 * Add a line item to a return order.
 *
 * @param int         $return_id       Return order ID
 * @param string      $stock_id        Item code
 * @param float       $qty_expected    Expected return quantity
 * @param int|null    $to_bin_id       Quarantine / destination bin
 * @param int|null    $serial_id       Serial number FK
 * @param int|null    $batch_id        Batch FK
 * @param string|null $reason_code     Reason for return
 * @param string|null $memo            Line memo
 * @return int|false line_id on success, false on validation failure
 */
function add_return_order_line($return_id, $stock_id, $qty_expected,
	$to_bin_id = null, $serial_id = null, $batch_id = null, $reason_code = null, $memo = null) {
	$error_message = '';
	$reason_code = normalize_return_order_line_text($reason_code, 20, _('Return reason'), $error_message);
	if ($reason_code === false) {
		display_error($error_message);
		return false;
	}
	$memo = normalize_return_order_line_text($memo, 255, _('Return memo'), $error_message);
	if ($memo === false) {
		display_error($error_message);
		return false;
	}

	if (!validate_return_order_line_request($return_id, $stock_id, $qty_expected,
		$serial_id, $batch_id, $error_message)) {
		if ($error_message !== '')
			display_error($error_message);
		return false;
	}

	$sql = "INSERT INTO " . TB_PREF . "wh_return_order_lines (
		return_id, stock_id, qty_expected, to_bin_id, serial_id, batch_id,
		reason_code, memo
	) VALUES ("
		. (int)$return_id . ", "
		. db_escape($stock_id) . ", "
		. db_escape($qty_expected) . ", "
		. ($to_bin_id ? (int)$to_bin_id : 'NULL') . ", "
		. ($serial_id ? (int)$serial_id : 'NULL') . ", "
		. ($batch_id ? (int)$batch_id : 'NULL') . ", "
		. ($reason_code ? db_escape($reason_code) : 'NULL') . ", "
		. ($memo ? db_escape($memo) : 'NULL')
		. ")";
		return warehouse_config_dimension_write('wh_return_order_lines', null, array('custom_data' => null), function() use ($sql, $return_id) {
		// The parent is held for the birth; a line cannot be born under an absent return order.
		$rows = db_query('SELECT return_id FROM ' . TB_PREF . 'wh_return_orders WHERE return_id=' . (int)$return_id . ' FOR UPDATE');
		if (!$rows || db_num_rows($rows) !== 1)
			return false;
		return db_query($sql, 'Could not add return order line') ? db_insert_id() : false;
	});
}

/**
 * Update a return order line (only when return is in Draft status).
 *
 * @param int         $line_id         Line ID
 * @param string      $stock_id        Item code
 * @param float       $qty_expected    Expected quantity
 * @param int|null    $to_bin_id       Quarantine / destination bin
 * @param int|null    $serial_id       Serial number FK
 * @param int|null    $batch_id        Batch FK
 * @param string|null $reason_code     Reason code
 * @param string|null $memo            Line memo
 * @return bool Success
 */
function update_return_order_line($line_id, $stock_id, $qty_expected,
	$to_bin_id = null, $serial_id = null, $batch_id = null, $reason_code = null, $memo = null) {
	$error_message = '';
	$reason_code = normalize_return_order_line_text($reason_code, 20, _('Return reason'), $error_message);
	if ($reason_code === false) {
		display_error($error_message);
		return false;
	}
	$memo = normalize_return_order_line_text($memo, 255, _('Return memo'), $error_message);
	if ($memo === false) {
		display_error($error_message);
		return false;
	}

	$sql = "UPDATE " . TB_PREF . "wh_return_order_lines SET "
		. "stock_id = " . db_escape($stock_id) . ", "
		. "qty_expected = " . db_escape($qty_expected) . ", "
		. "to_bin_id = " . ($to_bin_id ? (int)$to_bin_id : 'NULL') . ", "
		. "serial_id = " . ($serial_id ? (int)$serial_id : 'NULL') . ", "
		. "batch_id = " . ($batch_id ? (int)$batch_id : 'NULL') . ", "
		. "reason_code = " . ($reason_code ? db_escape($reason_code) : 'NULL') . ", "
		. "memo = " . ($memo ? db_escape($memo) : 'NULL')
		. " WHERE line_id = " . (int)$line_id;
		return warehouse_config_dimension_status_write('wh_return_order_lines', (int)$line_id, $sql, 'Could not update return order line');
}

/**
 * Delete one line of the open return order, only while that order is a draft.
 *
 * @param int $line_id   Line ID
 * @param int $return_id Return order the line must belong to
 * @return bool|null true when deleted, false when a tracking reference keeps the line, null when it is not a line of that draft
 */
function delete_draft_return_order_line($line_id, $return_id) {
	if (!begin_transaction())
		return false;

	// The order first, then its line: the same lock order as the receipt.
	$order = db_fetch(db_query("SELECT status FROM " . TB_PREF . "wh_return_orders WHERE return_id = " . (int)$return_id . " FOR UPDATE",
		'Could not lock return order'));
	$line = db_fetch(db_query("SELECT line_id FROM " . TB_PREF . "wh_return_order_lines WHERE line_id = " . (int)$line_id
		. " AND return_id = " . (int)$return_id . " FOR UPDATE", 'Could not lock return order line'));
	$deleted = $order && $order['status'] === 'draft' && $line ? delete_return_order_line($line_id) : null;
	if ($deleted !== true) {
		cancel_transaction();
		return $deleted;
	}

	return commit_transaction() !== false;
}

/**
 * Delete a return order line.
 *
 * @param int $line_id Line ID
 * @return bool Success
 */
function delete_return_order_line($line_id) {
	$sql = "DELETE FROM " . TB_PREF . "wh_return_order_lines WHERE line_id = " . (int)$line_id;
		// Refused while the line retains a Dimension reference (closed/orphan included).
	return warehouse_config_dimension_write('wh_return_order_lines', (int)$line_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not delete return order line') ? true : false;
	}, true) ? true : false;
}

/**
 * Get a single return order with joined data.
 *
 * @param int $return_id Return order ID
 * @return array|false Row data or false
 */
function get_return_order($return_id) {
	$sql = "SELECT ro.*,
		c.name AS customer_name,
		sup.supp_name AS supplier_name,
		loc.location_name AS warehouse_name, loc.wh_enabled
		FROM " . TB_PREF . "wh_return_orders ro
		LEFT JOIN " . TB_PREF . "debtors_master c ON c.debtor_no = ro.customer_id
		LEFT JOIN " . TB_PREF . "suppliers sup ON sup.supplier_id = ro.supplier_id
		LEFT JOIN " . TB_PREF . "locations loc ON loc.loc_code = ro.warehouse_loc_code
		WHERE ro.return_id = " . (int)$return_id;
	$result = db_query($sql, 'Could not get return order');
	return db_fetch($result);
}

/**
 * Get return order lines with joined item data.
 *
 * @param int $return_id Return order ID
 * @return resource DB result
 */
function get_return_order_lines($return_id) {
	$sql = "SELECT rl.*,
		sm.description, sm.units, sm.material_cost,
		sn.serial_no, sb.batch_no,
		bl.loc_name AS bin_name
		FROM " . TB_PREF . "wh_return_order_lines rl
		LEFT JOIN " . TB_PREF . "stock_master sm ON sm.stock_id = rl.stock_id
		LEFT JOIN " . TB_PREF . "serial_numbers sn ON sn.id = rl.serial_id
		LEFT JOIN " . TB_PREF . "stock_batches sb ON sb.id = rl.batch_id
		LEFT JOIN " . TB_PREF . "wh_locations bl ON bl.loc_id = rl.to_bin_id
		WHERE rl.return_id = " . (int)$return_id
		. " ORDER BY rl.line_id";
	return db_query($sql, 'Could not get return order lines');
}

/**
 * Get return orders with optional filters.
 *
 * @param array $filters Associative array:
 *   'return_type'  => string  'customer' or 'supplier'
 *   'status'       => string  Status code
 *   'customer_id'  => int     Customer filter
 *   'supplier_id'  => int     Supplier filter
 *   'date_from'    => string  Start date (display format)
 *   'date_to'      => string  End date (display format)
 *   'loc_code'     => string  Warehouse location code
 * @return resource DB result
 */
function get_return_orders($filters = array()) {
	$sql = "SELECT ro.*,
		c.name AS customer_name,
		sup.supp_name AS supplier_name,
		loc.location_name AS warehouse_name,
		(SELECT COUNT(*) FROM " . TB_PREF . "wh_return_order_lines rl WHERE rl.return_id = ro.return_id) AS line_count,
		(SELECT COALESCE(SUM(rl.qty_expected), 0) FROM " . TB_PREF . "wh_return_order_lines rl WHERE rl.return_id = ro.return_id) AS total_expected,
		(SELECT COALESCE(SUM(rl.qty_received), 0) FROM " . TB_PREF . "wh_return_order_lines rl WHERE rl.return_id = ro.return_id) AS total_received
		FROM " . TB_PREF . "wh_return_orders ro
		LEFT JOIN " . TB_PREF . "debtors_master c ON c.debtor_no = ro.customer_id
		LEFT JOIN " . TB_PREF . "suppliers sup ON sup.supplier_id = ro.supplier_id
		LEFT JOIN " . TB_PREF . "locations loc ON loc.loc_code = ro.warehouse_loc_code
		WHERE 1=1";

	if (!empty($filters['return_type']))
		$sql .= " AND ro.return_type = " . db_escape($filters['return_type']);
	if (!empty($filters['status']))
		$sql .= " AND ro.status = " . db_escape($filters['status']);
	if (!empty($filters['customer_id']))
		$sql .= " AND ro.customer_id = " . (int)$filters['customer_id'];
	if (!empty($filters['supplier_id']))
		$sql .= " AND ro.supplier_id = " . (int)$filters['supplier_id'];
	if (!empty($filters['date_from']))
		$sql .= " AND ro.return_date >= '" . date2sql($filters['date_from']) . "'";
	if (!empty($filters['date_to']))
		$sql .= " AND ro.return_date <= '" . date2sql($filters['date_to']) . "'";
	if (!empty($filters['loc_code']))
		$sql .= " AND ro.warehouse_loc_code = " . db_escape($filters['loc_code']);

	$sql .= " ORDER BY ro.return_date DESC, ro.return_id DESC";

	return db_query($sql, 'Could not get return orders');
}

/**
 * Update return order status.
 *
 * @param int    $return_id Return order ID
 * @param string $status    New status code
 * @return bool Success
 */
function update_return_order_status($return_id, $status) {
	$updates = "status = " . db_escape($status);
	if ($status === 'received') {
		$updates .= ", received_date = '" . date2sql(Today()) . "'";
	}

	$sql = "UPDATE " . TB_PREF . "wh_return_orders SET "
		. $updates
		. " WHERE return_id = " . (int)$return_id;
		return warehouse_config_dimension_status_write('wh_return_orders', (int)$return_id, $sql, 'Could not update return order status');
}

/**
 * Lock an active storage bin at the receiving site. The bin writer changes status
 * for the entire matching balance, so never quarantine existing saleable stock.
 */
function warehouse_return_bin_accepts_quarantine($order, $line) {
	$bin = (int)$line['to_bin_id'];
	$result = db_query("SELECT b.loc_id FROM " . TB_PREF . "wh_locations b
		JOIN " . TB_PREF . "wh_location_types t ON t.id = b.location_type_id
		WHERE b.loc_id = " . $bin . " AND b.is_active = 1 AND t.can_store = 1
		AND b.warehouse_loc_code = " . db_escape($order['warehouse_loc_code']) . " FOR UPDATE");
	if (!$result || !db_num_rows($result))
		return false;

	$result = db_query("SELECT id FROM " . TB_PREF . "wh_bin_stock
		WHERE wh_loc_id = " . $bin . " AND stock_id = " . db_escape($line['stock_id']) . "
		AND (qty_on_hand <> 0 OR qty_reserved <> 0) AND stock_status <> 'quarantine' FOR UPDATE");
	return $result && !db_num_rows($result);
}

/**
 * Receive a return order — mark as received, create inbound stock moves.
 *
 * For customer returns: creates positive stock moves (goods coming back in).
 * For supplier returns: no stock move at this stage (items already in stock, will be removed at ship).
 *
 * @param int    $return_id Return order ID
 * @param string $date_     Receive date (display format)
 * @param int $quarantine_bin Destination for customer lines created without a bin.
 * @return bool Success
 */
function receive_return_order($return_id, $date_ = null, $quarantine_bin = 0) {
	global $Refs, $path_to_root;

	if (!$date_) $date_ = Today();

	if (!begin_transaction())
		return false;

	// Read the current draft under lock, even if the caller already read an older snapshot.
	$result = db_query("SELECT * FROM " . TB_PREF . "wh_return_orders
		WHERE return_id = " . (int)$return_id . " FOR UPDATE", 'Could not lock return order');
	$order = $result ? db_fetch($result) : false;
	if (!$order || $order['status'] !== 'draft') {
		cancel_transaction();
		return false;
	}

	// An older RMA may already have posted a stock credit before the warehouse received it.
	if (!empty($order['source_doc_type']) && $order['source_doc_type'] == ST_SALESRETURN) {
		$link = db_query("SELECT id FROM " . TB_PREF . "sales_rma
			WHERE id = " . (int)$order['source_doc_no'] . " AND wh_return_order_id = " . (int)$return_id . "
			AND debtor_no = " . (int)$order['customer_id'] . " AND credit_note_no = 0 AND status = 'wh_processing'");
		if ($order['return_type'] !== 'customer' || !$link || !db_num_rows($link)) {
			cancel_transaction();
			return false;
		}
	}

	// For customer returns, create positive stock moves (receiving items back)
	if ($order['return_type'] === 'customer') {
		$lines = db_query("SELECT * FROM " . TB_PREF . "wh_return_order_lines
			WHERE return_id = " . (int)$return_id . " ORDER BY line_id FOR UPDATE", 'Could not lock receipt lines');
		if (!$lines || !db_num_rows($lines)) {
			cancel_transaction();
			return false;
		}
		$return_rows = array();
		$location = null;
		while ($row = db_fetch($lines)) {
			if ($row['qty_expected'] <= 0 || $row['qty_received'] != 0) {
				cancel_transaction();
				return false;
			}
			require_once $path_to_root.'/inventory/includes/db/serial_batch_db.inc';
			if ((item_has_serial_tracking($row['stock_id']) && !$row['serial_id']) || (item_has_batch_tracking($row['stock_id']) && !$row['batch_id'])) {
				cancel_transaction();
				display_error(sprintf(_('The line of item %s names no serial number or lot. Remove it and add it again with the number.'), $row['stock_id']));
				return false;
			}
			// RMA lines have no destination until the warehouse clerk receives them.
			if (!$row['to_bin_id']) {
				if ($location === null)
					$location = db_fetch(db_query("SELECT wh_enabled FROM " . TB_PREF . "locations
						WHERE loc_code = " . db_escape($order['warehouse_loc_code'])));
				if (!$location || ($location['wh_enabled'] && !(int)$quarantine_bin)) {
					cancel_transaction();
					return false;
				}
				if ($location['wh_enabled'])
					$row['to_bin_id'] = (int)$quarantine_bin;
			}
			if ($row['to_bin_id'] && !warehouse_return_bin_accepts_quarantine($order, $row)) {
				cancel_transaction();
				return false;
			}
			$return_rows[] = $row;
		}
		$adj_id = get_next_trans_no(ST_INVADJUST);
		$ref = $Refs->get_next(ST_INVADJUST, null, $date_);
		$captured = warehouse_return_capture_classification($order, $return_rows, $adj_id, $date_, 'customer_return_receipt');
		foreach ($return_rows as $line_index => $line) {
			$qty = $line['qty_expected'];
			$cost = get_unit_cost($line['stock_id']);

			update_average_material_cost(null, $line['stock_id'], $cost, $qty, $date_);

			$extended = array();
			if ($line['serial_id']) $extended['serial_id'] = $line['serial_id'];
			if ($line['batch_id']) $extended['batch_id'] = $line['batch_id'];
			if ($line['to_bin_id']) $extended['to_bin_id'] = $line['to_bin_id'];
			$extended['stock_status'] = 'quarantine';

			add_stock_move_extended(ST_INVADJUST, $line['stock_id'], $adj_id,
				$order['warehouse_loc_code'], $date_, $ref, $qty, $cost, 0, $extended);

			// Update serial status to 'returned'
			if ($line['serial_id']) {
				include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
				if (function_exists('update_serial_status')) {
					update_serial_status($line['serial_id'], 'returned', ST_INVADJUST, $adj_id,
						null, $order['warehouse_loc_code'], $date_, $ref, _('Customer return received'));
				}
				// Record the quarantine bin so that the unit can be moved or scrapped from it.
				if ($line['to_bin_id'] && function_exists('update_serial_bin'))
					update_serial_bin($line['serial_id'], $line['to_bin_id']);
			}

			// Log batch movement
			if ($line['batch_id']) {
				include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');
				if (function_exists('add_batch_movement')) {
					add_batch_movement($line['batch_id'], ST_INVADJUST, $adj_id, $order['warehouse_loc_code'],
						$line['to_bin_id'] ?: null, $qty, $date_, $ref, _('Customer return received'));
				}
			}

			// Update bin stock
			if ($line['to_bin_id']) {
				$wh_ops_path = $path_to_root . '/inventory/warehouse/includes/warehouse_operations.inc';
				if (file_exists($wh_ops_path)) {
					include_once($wh_ops_path);
				}
				if (function_exists('update_bin_stock')) {
					update_bin_stock($line['to_bin_id'], $line['stock_id'], $qty,
						$line['batch_id'], $line['serial_id'], null, 'quarantine');
				}
			}

			// Update line qty_received
			$sql = "UPDATE " . TB_PREF . "wh_return_order_lines SET qty_received = "
				. db_escape($qty) . ", to_bin_id = " . ($line['to_bin_id'] ? (int)$line['to_bin_id'] : 'NULL')
				. " WHERE line_id = " . (int)$line['line_id'];
			if (!warehouse_config_dimension_write('wh_return_order_lines', (int)$line['line_id'], array(), function() use ($sql) {
				return db_query($sql, 'Could not update return line received qty') ? true : false;
			})) {
				// A refusal has already rolled the whole receipt back (stock move, GL and bins included).
				cancel_transaction();
				return false;
			}


			// GL: debit inventory, credit COGS (reverse of delivery)
			$stock_gl_codes = inventory_event_classification_apply_pair(get_stock_gl_code($line['stock_id']), $captured, $line_index);
			$value = round2($cost * $qty, user_price_dec());
			if ($value > 0) {
				$gl_memo = sprintf(_('Customer return RO#%s — %s'), $order['return_no'], $line['stock_id']);
				add_gl_trans_std_cost(ST_INVADJUST, $adj_id, $date_,
					$stock_gl_codes['inventory_account'],
					$stock_gl_codes['dimension_id'], $stock_gl_codes['dimension2_id'],
					$gl_memo, $value);
				add_gl_trans_std_cost(ST_INVADJUST, $adj_id, $date_,
					$stock_gl_codes['cogs_account'],
					$stock_gl_codes['dimension_id'], $stock_gl_codes['dimension2_id'],
					$gl_memo, -$value);
			}
		}

		$Refs->save(ST_INVADJUST, $adj_id, $ref);
		add_comments(ST_INVADJUST, $adj_id, $date_, sprintf(_('Customer return RO#%s received'), $order['return_no']));
		add_audit_trail(ST_INVADJUST, $adj_id, $date_);
	}

	if (!update_return_order_status($return_id, 'received')) {
		cancel_transaction();
		return false;
	}

	// Create warehouse operation
	include_once(dirname(__FILE__) . '/warehouse_operations_db.inc');
	if (function_exists('add_wh_operation')) {
		$op_id = add_wh_operation('return', 'done', null, $return_id,
			null, null, null, null, null, 5, null,
			sprintf(_('Return order RO#%s received'), $order['return_no']));
	}

	return commit_transaction();
}

/**
 * Inspect a return order line — classify received quantities into good/damaged/scrap.
 *
 * @param int   $line_id       Line ID
 * @param float $qty_good      Quantity in good condition
 * @param float $qty_damaged   Quantity damaged (for refurbish)
 * @param float $qty_scrap     Quantity to scrap
 * @param string|null $disposition_code Overall disposition for the line
 * @return bool Success
 */

/**
 * Validate inspection quantities for a return line.
 *
 * @param int   $line_id           Return line ID
 * @param float $qty_good          Good quantity
 * @param float $qty_damaged        Damaged quantity
 * @param float $qty_scrap          Scrap quantity
 * @param bool  $require_exact_total Whether totals must match the received quantity exactly
 * @param string $error_message     Output error message
 * @return bool
 */
function validate_return_line_quantities($line_id, $qty_good, $qty_damaged, $qty_scrap, $require_exact_total, &$error_message) {
	$error_message = '';

	if (!is_scalar($qty_good) || !is_scalar($qty_damaged) || !is_scalar($qty_scrap)) {
		$error_message = _('Inspection quantities must be plain numeric values.');
		return false;
	}

	$qty_good = (float)$qty_good;
	$qty_damaged = (float)$qty_damaged;
	$qty_scrap = (float)$qty_scrap;

	if (is_nan($qty_good) || is_infinite($qty_good)
		|| is_nan($qty_damaged) || is_infinite($qty_damaged)
		|| is_nan($qty_scrap) || is_infinite($qty_scrap)) {
		$error_message = _('Inspection quantities must be finite numbers.');
		return false;
	}

	if ($qty_good < 0 || $qty_damaged < 0 || $qty_scrap < 0) {
		$error_message = _('Inspection quantities cannot be negative.');
		return false;
	}

	$sql = "SELECT qty_received FROM " . TB_PREF . "wh_return_order_lines WHERE line_id = " . (int)$line_id;
	$result = db_query($sql, 'Could not validate return order line quantities');
	$line = db_fetch($result);
	if (!$line) {
		$error_message = _('Return order line was not found.');
		return false;
	}

	$qty_received = (float)$line['qty_received'];
	$qty_total = round2($qty_good + $qty_damaged + $qty_scrap, user_qty_dec());

	if ($qty_total - $qty_received > 0.000001) {
		$error_message = sprintf(_('Inspection quantities must not exceed the received quantity of %s.'), number_format2($qty_received, user_qty_dec()));
		return false;
	}

	if ($require_exact_total && abs($qty_total - $qty_received) > 0.000001) {
		$error_message = sprintf(_('Inspection quantities must total %s before completion.'), number_format2($qty_received, user_qty_dec()));
		return false;
	}

	return true;
}

function inspect_return_line($line_id, $qty_good, $qty_damaged, $qty_scrap, $disposition_code = null) {
	$error_message = '';
	if (!validate_return_line_quantities($line_id, $qty_good, $qty_damaged, $qty_scrap, false, $error_message)) {
		return false;
	}
	$sql = "UPDATE " . TB_PREF . "wh_return_order_lines SET "
		. "qty_good = " . db_escape($qty_good) . ", "
		. "qty_damaged = " . db_escape($qty_damaged) . ", "
		. "qty_scrap = " . db_escape($qty_scrap) . ", "
		. "disposition_code = " . ($disposition_code ? db_escape($disposition_code) : 'NULL')
		. " WHERE line_id = " . (int)$line_id;
		return warehouse_config_dimension_write('wh_return_order_lines', (int)$line_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not inspect return line') ? true : false;
	}) ? true : false;
}

/**
 * Mark a return order as inspected (all lines have been inspected).
 *
 * @param int $return_id Return order ID
 * @return bool Success
 */
function mark_return_inspected($return_id) {
	return update_return_order_status($return_id, 'inspected');
}

/**
 * Complete a return order — execute disposition routing for all lines.
 *
 * For each line:
 *   - qty_good: restock (move to available bin, update serial to 'available')
 *   - qty_damaged: keep in quarantine for refurbishment
 *   - qty_scrap: create scrap entry (negative stock move + GL)
 * The lines of a supplier return leave stock, bin, serial and lot, and their value leaves inventory.
 *
 * @param int    $return_id Return order ID
 * @param string $date_     Completion date (display format)
 * @return bool Success
 */
function complete_return_order($return_id, $date_ = null) {
	global $Refs, $path_to_root;

	if (!$date_) $date_ = Today();

	if (!begin_transaction())
		return false;
	$result = db_query("SELECT * FROM ".TB_PREF."wh_return_orders WHERE return_id=".(int)$return_id." FOR UPDATE",
		'Could not lock return for completion');
	$order = $result ? db_fetch($result) : false;
	if (!$order || !in_array($order['status'], array('received', 'inspected'), true)) {
		cancel_transaction();
		return false;
	}

	$lines = db_query("SELECT * FROM ".TB_PREF."wh_return_order_lines WHERE return_id=".(int)$return_id
		." ORDER BY line_id FOR UPDATE", 'Could not lock return lines for completion');
	if (!$lines || !db_num_rows($lines)) {
		cancel_transaction();
		return false;
	}
	if (!function_exists('add_scrap_entry'))
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_scrap_db.inc';
	while ($line = db_fetch($lines)) {
		$error_message = '';
		if (!validate_return_line_quantities($line['line_id'], $line['qty_good'], $line['qty_damaged'], $line['qty_scrap'], true, $error_message)) {
			cancel_transaction();
			return false;
		}

		if ($line['serial_id'] || $line['batch_id']) {
			require_once $path_to_root.'/inventory/includes/db/serial_batch_db.inc';
			if ($order['return_type'] === 'customer' && $line['qty_good'] > 0 && recall_blocks_restock($line['serial_id'], $line['batch_id'], $order['customer_id'])) {
				cancel_transaction();
				display_error(_('These goods are recalled and cannot go back into stock. Record them as damaged so that they stay in quarantine until the recall decides.'));
				return false;
			}
			if ($order['return_type'] !== 'customer' && tracking_has_open_recall($line['serial_id'], $line['batch_id'])) {
				cancel_transaction();
				display_error(_('These goods are recalled. Request the outcome Return to supplier on the recall first.'));
				return false;
			}
		}
		// Goods for the supplier are not received or routed here. They leave below, as a whole line.
		if ($order['return_type'] !== 'customer')
			continue;

		// Dispose of the inspected share before making any remaining goods available.
		if ($line['qty_scrap'] > 0) {
			if ($order['return_type'] === 'customer' && $order['status'] !== 'inspected') {
				cancel_transaction();
				return false;
			}
			// A refused scrap entry has already rolled the whole processing back; throw so
			// the remaining steps never run outside a transaction.
			add_scrap_entry(
				$line['stock_id'],
				$line['qty_scrap'],
				$order['warehouse_loc_code'],
				$date_,
				'customer_return',
				sprintf(_('From return order RO#%s'), $order['return_no']),
				$line['to_bin_id'],
				null,
				$line['serial_id'],
				$line['batch_id'],
				sprintf(_('Scrap from return order RO#%s'), $order['return_no']),
				null,
				array('original' => warehouse_return_original_pair($order, $line['stock_id']),
					'evidence' => array('return_id' => (int)$return_id, 'return_line' => (int)$line['line_id'])),
				$order['return_type'] === 'customer'
			) or dimension_financial_reference_failure();
		}

		// Handle qty_good — restock: update serial/batch status
		if ($line['qty_good'] > 0) {
			if ($line['serial_id']) {
				include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
				if (function_exists('update_serial_status')) {
					update_serial_status($line['serial_id'], 'available', 0, 0,
						$order['warehouse_loc_code'], $order['warehouse_loc_code'],
						$date_, '', _('Restocked from return order RO#') . $order['return_no']);
				}
			}
			if ($line['batch_id']) {
				include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');
				if (function_exists('add_batch_movement')) {
					// The receipt already added the goods to the lot. Record the release without a second quantity.
					add_batch_movement($line['batch_id'], 0, 0, $order['warehouse_loc_code'], $line['to_bin_id'] ?: null, 0,
						$date_, '', _('Restocked from return order RO#') . $order['return_no']);
				}
			}
			// Update bin stock status to available
			// The status update below is plain SQL; the operations include is only needed so the guard below does not skip the restock
			// (it is not loaded by the returns page, so completed customer returns never marked their bin stock available).
			$wh_ops_restock_path = $path_to_root . '/inventory/warehouse/includes/warehouse_operations.inc';
			if ($line['to_bin_id'] && file_exists($wh_ops_restock_path))
				include_once($wh_ops_restock_path);
			if ($order['return_type'] === 'customer' && $line['qty_damaged'] == 0 && $line['to_bin_id'] && function_exists('update_bin_stock')) {
				// A bin shared with other quarantined units cannot be released as a whole.
				$sql = "UPDATE " . TB_PREF . "wh_bin_stock SET stock_status = 'available', qty_available = qty_on_hand"
					. " WHERE wh_loc_id = " . (int)$line['to_bin_id']
					. " AND stock_id = " . db_escape($line['stock_id'])
					. " AND serial_id ".($line['serial_id'] ? "=".(int)$line['serial_id'] : "IS NULL")
					. " AND batch_id ".($line['batch_id'] ? "=".(int)$line['batch_id'] : "IS NULL")
					. " AND stock_status='quarantine' AND qty_reserved=0 AND qty_on_hand=".db_escape($line['qty_good']);
				warehouse_config_dimension_update_statement('wh_bin_stock', $sql, 'Could not update bin stock status');
			}
		}

		// Damaged units stay in quarantine. The completed return offers Scrap and Restock After Repair for them
		// (Notrinos\Warehouse\DamagedReturns).
	}

	// For supplier returns, create negative stock moves (shipping items back)
	if ($order['return_type'] === 'supplier') {
		$adj_id = get_next_trans_no(ST_INVADJUST);
		$ref = $Refs->get_next(ST_INVADJUST, null, $date_);

		$return_rows = array();
		$lines2 = get_return_order_lines($return_id);
		while ($row = db_fetch($lines2))
			$return_rows[] = $row;
		$captured = warehouse_return_capture_classification($order, $return_rows, $adj_id, $date_, 'supplier_return_completion');
		foreach ($return_rows as $line_index => $line) {
			$qty = $line['qty_expected'];
			$cost = get_unit_cost($line['stock_id']);
			$source = \Notrinos\Warehouse\SupplierReturns::lockSource($order, $line);
			if (!$source || !scrap_stock_is_available($line['stock_id'], $order['warehouse_loc_code'], $date_, $qty)) {
				cancel_transaction();
				if ($source)
					display_error(_('Insufficient stock at this warehouse for the return date and quantity.'));
				return false;
			}

			update_average_material_cost(null, $line['stock_id'], $cost, -$qty, $date_);

			$extended = array();
			if ($line['serial_id']) $extended['serial_id'] = $line['serial_id'];
			if ($line['batch_id']) $extended['batch_id'] = $line['batch_id'];
			if ($line['to_bin_id']) $extended['from_bin_id'] = $line['to_bin_id'];

			$stock_move_id = add_stock_move_extended(ST_INVADJUST, $line['stock_id'], $adj_id,
				$order['warehouse_loc_code'], $date_, $ref, -$qty, $cost, 0, $extended);
			\Notrinos\Warehouse\SupplierReturns::record($order, $line, $source, $adj_id, $date_, $ref, $stock_move_id);

			// GL: debit adjustment account, credit inventory
			$stock_gl_codes = inventory_event_classification_apply_pair(get_stock_gl_code($line['stock_id']), $captured, $line_index);
			$value = round2($cost * $qty, user_price_dec());
			if ($value > 0) {
				$gl_memo = sprintf(_('Supplier return RO#%s — %s'), $order['return_no'], $line['stock_id']);
				add_gl_trans_std_cost(ST_INVADJUST, $adj_id, $date_,
					$stock_gl_codes['adjustment_account'],
					$stock_gl_codes['dimension_id'], $stock_gl_codes['dimension2_id'],
					$gl_memo, $value);
				add_gl_trans_std_cost(ST_INVADJUST, $adj_id, $date_,
					$stock_gl_codes['inventory_account'],
					$stock_gl_codes['dimension_id'], $stock_gl_codes['dimension2_id'],
					$gl_memo, -$value);
			}
		}

		\Notrinos\Inventory\RegulatedCorrections::returnToSupplier(ST_INVADJUST, $adj_id);
		$Refs->save(ST_INVADJUST, $adj_id, $ref);
		add_comments(ST_INVADJUST, $adj_id, $date_,
			sprintf(_('Supplier return RO#%s completed'), $order['return_no']));
		add_audit_trail(ST_INVADJUST, $adj_id, $date_);
	}

		if (!update_return_order_status($return_id, 'completed')) {
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return true;
}

/**
 * Cancel a return order (any status except completed).
 *
 * @param int $return_id Return order ID
 * @return bool Success
 */
function cancel_return_order($return_id) {
	$order = get_return_order($return_id);
	if (!$order || $order['status'] === 'completed') return false;

	// A status change cannot undo the physical receipt, its tracking and its ledger entries.
	if (!empty($order['source_doc_type']) && $order['source_doc_type'] == ST_SALESRETURN)
		return false;

	return update_return_order_status($return_id, 'cancelled');
}

/**
 * Delete a return order and its lines (only when in Draft status).
 *
 * @param int $return_id Return order ID
 * @return bool Success
 */
function delete_return_order($return_id) {
	$order = get_return_order($return_id);
	if (!$order || $order['status'] !== 'draft') return false;

		// Refused while the order or any of its lines retains a Dimension reference.
	return warehouse_return_order_dimension_remove($return_id);
}

/**
 * Get return order summary statistics.
 *
 * @param string|null $loc_code Warehouse location code filter
 * @return array Summary with counts by status and type
 */
function get_return_order_summary($loc_code = null) {
	$where = "1=1";
	if ($loc_code) {
		$where = "ro.warehouse_loc_code = " . db_escape($loc_code);
	}

	$sql = "SELECT status, COUNT(*) AS cnt
		FROM " . TB_PREF . "wh_return_orders ro
		WHERE " . $where
		. " GROUP BY status";
	$result = db_query($sql, 'Could not get return order summary');
	$by_status = array();
	while ($row = db_fetch($result)) {
		$by_status[$row['status']] = (int)$row['cnt'];
	}

	$sql = "SELECT return_type, COUNT(*) AS cnt
		FROM " . TB_PREF . "wh_return_orders ro
		WHERE " . $where
		. " GROUP BY return_type";
	$result = db_query($sql, 'Could not get return type summary');
	$by_type = array();
	while ($row = db_fetch($result)) {
		$by_type[$row['return_type']] = (int)$row['cnt'];
	}

	return array(
		'by_status' => $by_status,
		'by_type'   => $by_type,
	);
}

/**
 * Choice query for the serial number of a return line (combo_input source). A customer return offers the customer's
 * delivered, in-repair or recalled serials; a supplier return offers serials in stock.
 *
 * @param string $stock_id Item code
 * @param string $return_type Return type ('customer' or another type)
 * @param int $customer_id Customer of a customer return
 * @return string SELECT of id and serial_no, by serial number
 */
function get_return_line_serial_choice_sql($stock_id, $return_type, $customer_id)
{
	return "SELECT id, serial_no FROM " . TB_PREF . "serial_numbers"
		. " WHERE stock_id = " . db_escape($stock_id)
		. ($return_type === 'customer'
			? " AND customer_id = " . (int)$customer_id
			. " AND status IN ('delivered', 'in_repair', 'recalled')"
			: " AND status IN ('available', 'quarantine', 'returned', 'recalled')")
		. " ORDER BY serial_no";
}

/**
 * Choice query for the batch of a return line: batches of the item not scrapped or consumed (combo_input source).
 *
 * @param string $stock_id Item code
 * @return string SELECT of id and batch_no, by batch number
 */
function get_return_line_batch_choice_sql($stock_id)
{
	return "SELECT id, batch_no FROM " . TB_PREF . "stock_batches"
		. " WHERE stock_id = " . db_escape($stock_id)
		. " AND status NOT IN ('scrapped', 'consumed')"
		. " ORDER BY batch_no";
}
