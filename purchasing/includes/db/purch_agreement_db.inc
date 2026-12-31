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

require_once(__DIR__.'/../../../includes/db/query_rows.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/hooks.inc');
require_once(__DIR__.'/../../../includes/agreement_rules.inc');
include_once($path_to_root . '/purchasing/includes/po_class.inc');
include_once($path_to_root . '/purchasing/includes/db/po_db.inc');
include_once($path_to_root . '/purchasing/includes/db/suppliers_db.inc');
include_once(__DIR__.'/purch_agreement_po_approval_db.inc');
require_once __DIR__.'/purch_agreement_tracking_db.inc';
require_once __DIR__.'/purch_agreement_lifecycle_db.inc';
require_once __DIR__ . '/purchasing_custom_data.inc';

/**
 * Format a purchase agreement reference.
 *
 * @param int $agreement_id
 * @return string
 */
function format_purch_agreement_reference($agreement_id)
{
	return 'AGR-' . str_pad((int)$agreement_id, 4, '0', STR_PAD_LEFT);
}

/**
 * Get statuses that can still be edited.
 *
 * @return array
 */
function get_purch_agreement_editable_statuses()
{
	return array('draft');
}

/** Check the optional source in this company, locking it through the agreement write. */
function purchase_agreement_rfq_exists($value, $lock = false)
{
	$id = dimension_writer_reference_id($value);
	if ($id === false)
		return false;
	if (!$id)
		return true;
	$rows = db_query('SELECT id FROM ' . TB_PREF . 'purch_rfq WHERE id=' . $id . ($lock ? ' FOR UPDATE' : ''));
	return $rows && db_num_rows($rows) === 1;
}

/**
 * Get the current editable agreement row.
 *
 * @param int $agreement_id
 * @return array|false
 */
function get_editable_purch_agreement($agreement_id)
{
	$agreement = get_purch_agreement($agreement_id);
	if (!$agreement)
		return false;

	return in_array($agreement['status'], get_purch_agreement_editable_statuses())
		? $agreement
		: false;
}

/**
 * Check whether the agreement already contains the stock id on another line.
 *
 * @param int    $agreement_id
 * @param string $stock_id
 * @param int    $exclude_line_id
 * @return bool
 */
function purch_agreement_has_duplicate_stock($agreement_id, $stock_id, $exclude_line_id = 0)
{
	$sql = "SELECT COUNT(*) AS duplicate_count
		FROM " . TB_PREF . "purch_agreement_lines
		WHERE agreement_id = " . db_escape($agreement_id) . "
			AND stock_id = " . db_escape($stock_id);

	if ($exclude_line_id > 0)
		$sql .= " AND id <> " . db_escape($exclude_line_id);

	$result = db_query($sql, 'could not check duplicate purchase agreement line');
	$row = db_fetch($result);

	return $row && (int)$row['duplicate_count'] > 0;
}

/**
 * Ensure a draft agreement contains at least one valid line before submission.
 *
 * @param int $agreement_id
 * @return bool
 */
function can_submit_purch_agreement_draft($agreement_id)
{
	$agreement = get_purch_agreement($agreement_id);
	if (!$agreement || $agreement['status'] !== 'draft' || (int)$agreement['line_count'] <= 0)
		return false;

	$lines = get_agreement_lines($agreement_id);
	while ($line = db_fetch($lines)) {
		if (trim($line['stock_id']) === ''
			|| !agreement_line_data_is_valid(
				$line['committed_qty'],
				$line['unit_price'],
				$line['discount_percent'],
				$line['min_qty_per_order'],
				$line['price_valid_until']
			))
			return false;
	}

	return true;
}

/**
 * Calculate and persist the total committed value for one agreement.
 *
 * @param int $agreement_id
 * @return void
 */
function update_purch_agreement_total_committed($agreement_id)
{
	$sql = "SELECT COALESCE(SUM(committed_qty * (unit_price * (1 - (discount_percent / 100)))), 0) AS total_committed
		FROM " . TB_PREF . "purch_agreement_lines
		WHERE agreement_id = " . (int)$agreement_id;
	$result = db_query($sql, 'could not calculate purchase agreement committed total');
	$row = db_fetch($result);

	$sql = "UPDATE " . TB_PREF . "purch_agreements SET
		total_committed = " . db_escape($row ? (float)$row['total_committed'] : 0) . "
		WHERE id = " . (int)$agreement_id;
	db_query($sql, 'could not update purchase agreement committed total');
}

/**
 * Get one purchase agreement line.
 *
 * @param int $line_id
 * @return array|false
 */
function get_purch_agreement_line($line_id)
{
	$sql = "SELECT agreement_line.*,
		agreement.reference AS agreement_reference,
		COALESCE(agreement_line.description, stock.description) AS line_description,
		stock.description AS stock_description,
		stock.units AS stock_units
		FROM " . TB_PREF . "purch_agreement_lines agreement_line
		INNER JOIN " . TB_PREF . "purch_agreements agreement ON agreement.id = agreement_line.agreement_id
		LEFT JOIN " . TB_PREF . "stock_master stock ON stock.stock_id = agreement_line.stock_id
		WHERE agreement_line.id = " . (int)$line_id;
	$result = db_query($sql, 'could not get purchase agreement line');
	$row = db_fetch($result);

	if ($row) {
		$row['custom_data_array'] = decode_purchasing_custom_data($row['custom_data']);
		$row['remaining_qty'] = max(0, (float)$row['committed_qty'] - (float)$row['ordered_qty']);
		$row['effective_unit_price'] = round((float)$row['unit_price'] * (1 - ((float)$row['discount_percent'] / 100)), user_price_dec());
	}

	return $row;
}

/**
 * Get one purchase agreement header.
 *
 * @param int $agreement_id
 * @return array|false
 */
function get_purch_agreement($agreement_id)
{
	$sql = "SELECT agreement.*,
		supplier.supp_name,
		supplier.curr_code AS supplier_currency,
		creator.real_name AS created_by_name,
		buyer.real_name AS buyer_name,
		location.location_name AS delivery_location_name,
		payment_terms.terms AS payment_terms_name,
		rfq.reference AS rfq_reference,
		COUNT(DISTINCT agreement_line.id) AS line_count,
		COALESCE(SUM(GREATEST(agreement_line.committed_qty - agreement_line.ordered_qty, 0)), 0) AS remaining_qty
		FROM " . TB_PREF . "purch_agreements agreement
		INNER JOIN " . TB_PREF . "suppliers supplier ON supplier.supplier_id = agreement.supplier_id
		LEFT JOIN " . TB_PREF . "users creator ON creator.id = agreement.created_by
		LEFT JOIN " . TB_PREF . "users buyer ON buyer.id = agreement.buyer_id
		LEFT JOIN " . TB_PREF . "locations location ON location.loc_code = agreement.delivery_location
		LEFT JOIN " . TB_PREF . "payment_terms payment_terms ON payment_terms.terms_indicator = agreement.payment_terms
		LEFT JOIN " . TB_PREF . "purch_rfq rfq ON rfq.id = agreement.rfq_id
		LEFT JOIN " . TB_PREF . "purch_agreement_lines agreement_line ON agreement_line.agreement_id = agreement.id
		WHERE agreement.id = " . (int)$agreement_id . "
		GROUP BY agreement.id";
	$result = db_query($sql, 'could not get purchase agreement');
	$row = db_fetch($result);

	if ($row) {
		$row['custom_data_array'] = decode_purchasing_custom_data($row['custom_data']);
		$row['ordered_progress_pct'] = (float)$row['total_committed'] > 0
			? min(100, round(((float)$row['total_ordered'] / (float)$row['total_committed']) * 100, 2))
			: 0;
		$row['received_progress_pct'] = (float)$row['total_committed'] > 0
			? min(100, round(((float)$row['total_received'] / (float)$row['total_committed']) * 100, 2))
			: 0;
		$row['invoiced_progress_pct'] = (float)$row['total_committed'] > 0
			? min(100, round(((float)$row['total_invoiced'] / (float)$row['total_committed']) * 100, 2))
			: 0;
	}

	return $row;
}

/**
 * Get purchase agreements by filter.
 *
 * @param int    $supplier_id
 * @param string $status
 * @param bool   $active_only
 * @param string $agreement_type
 * @param string $date_from
 * @param string $date_to
 * @return resource
 */
function get_purch_agreements($supplier_id = 0, $status = '', $active_only = true,
	$agreement_type = '', $date_from = '', $date_to = '')
{
	$sql = "SELECT agreement.*,
		supplier.supp_name,
		location.location_name AS delivery_location_name,
		COUNT(DISTINCT agreement_line.id) AS line_count,
		COALESCE(SUM(GREATEST(agreement_line.committed_qty - agreement_line.ordered_qty, 0)), 0) AS remaining_qty
		FROM " . TB_PREF . "purch_agreements agreement
		INNER JOIN " . TB_PREF . "suppliers supplier ON supplier.supplier_id = agreement.supplier_id
		LEFT JOIN " . TB_PREF . "locations location ON location.loc_code = agreement.delivery_location
		LEFT JOIN " . TB_PREF . "purch_agreement_lines agreement_line ON agreement_line.agreement_id = agreement.id
		WHERE 1 = 1";

	if ((int)$supplier_id > 0)
		$sql .= " AND agreement.supplier_id = " . (int)$supplier_id;
	if ($status !== '')
		$sql .= " AND agreement.status = " . db_escape($status);
	if ($agreement_type !== '')
		$sql .= " AND agreement.agreement_type = " . db_escape($agreement_type);
	if ($date_from !== '')
		$sql .= " AND agreement.date_start >= " . db_escape($date_from);
	if ($date_to !== '')
		$sql .= " AND agreement.date_start <= " . db_escape($date_to);
	if ($active_only) {
		$sql .= " AND agreement.status = 'active'";
		$sql .= " AND agreement.inactive = 0";
		$sql .= " AND agreement.date_start <= " . db_escape(date2sql(Today()));
		$sql .= " AND (agreement.date_end IS NULL OR agreement.date_end = '0000-00-00' OR agreement.date_end >= " . db_escape(date2sql(Today())) . ")";
	}

	$sql .= " GROUP BY agreement.id ORDER BY agreement.date_start DESC, agreement.id DESC";
	return db_query($sql, 'could not get purchase agreements');
}

/**
 * Build agreement draft data for the approval workflow.
 *
 * @param int $agreement_id
 * @return array
 */
function get_purchase_agreement_submission_data($agreement_id)
{
	$agreement = get_purch_agreement($agreement_id);
	if (!$agreement)
		return array();

	$data = array(
		'agreement_id' => (int)$agreement['id'],
		'reference' => $agreement['reference'],
		'agreement_type' => $agreement['agreement_type'],
		'supplier_id' => (int)$agreement['supplier_id'],
		'supplier_name' => $agreement['supp_name'],
		'buyer_id' => (int)$agreement['buyer_id'],
		'buyer_name' => isset($agreement['buyer_name']) ? $agreement['buyer_name'] : '',
		'status' => $agreement['status'],
		'date_start' => $agreement['date_start'],
		'date_end' => $agreement['date_end'],
		'currency' => $agreement['currency'],
		'payment_terms' => (int)$agreement['payment_terms'],
		'payment_terms_name' => isset($agreement['payment_terms_name']) ? $agreement['payment_terms_name'] : '',
		'total_committed' => (float)$agreement['total_committed'],
		'delivery_location' => $agreement['delivery_location'],
		'delivery_location_name' => isset($agreement['delivery_location_name']) ? $agreement['delivery_location_name'] : '',
		'auto_renew' => (int)$agreement['auto_renew'],
		'renewal_period_months' => (int)$agreement['renewal_period_months'],
		'notes' => $agreement['notes'],
		'terms_and_conditions' => $agreement['terms_and_conditions'],
		'rfq_id' => (int)$agreement['rfq_id'],
		'rfq_reference' => isset($agreement['rfq_reference']) ? $agreement['rfq_reference'] : '',
		'dimension_id' => (int)$agreement['dimension_id'],
		'dimension2_id' => (int)$agreement['dimension2_id'],
		'custom_data' => decode_purchasing_custom_data($agreement['custom_data']),
		'line_items' => array(),
	);

	$lines = get_agreement_lines($agreement_id);
	while ($line = db_fetch($lines)) {
		$data['line_items'][] = array(
			'id' => (int)$line['id'],
			'stock_id' => $line['stock_id'],
			'description' => $line['line_description'],
			'committed_qty' => (float)$line['committed_qty'],
			'min_qty_per_order' => (float)$line['min_qty_per_order'],
			'ordered_qty' => (float)$line['ordered_qty'],
			'received_qty' => (float)$line['received_qty'],
			'invoiced_qty' => (float)$line['invoiced_qty'],
			'unit_price' => (float)$line['unit_price'],
			'discount_percent' => (float)$line['discount_percent'],
			'price_valid_until' => $line['price_valid_until'],
		);
	}

	return $data;
}

/**
 * Submit current agreement intent through the registered shared-core policy.
 *
 * @param int $agreement_id
 * @return array|false
 */
function submit_purchase_agreement($agreement_id)
{
    return submit_purchase_agreement_lifecycle($agreement_id);

}

/**
 * Add a purchase agreement.
 *
 * @param string $agreement_type
 * @param int    $supplier_id
 * @param string $date_start
 * @param string $date_end
 * @param string $currency
 * @param int    $payment_terms
 * @param string $delivery_location
 * @param int    $auto_renew
 * @param int    $renewal_period_months
 * @param string $terms_and_conditions
 * @param string $notes
 * @param int    $rfq_id
 * @param int    $dimension_id
 * @param int    $dimension2_id
 * @param string $reference
 * @param int    $buyer_id
 * @param mixed  $custom_data
 * @param array|null $classification_intents DIM-PUR-002 explicit header intent
 * @return int|false
 */
function add_purch_agreement($agreement_type, $supplier_id, $date_start, $date_end, $currency,
	$payment_terms = 0, $delivery_location = '', $auto_renew = 0, $renewal_period_months = 12,
	$terms_and_conditions = '', $notes = '', $rfq_id = 0, $dimension_id = 0, $dimension2_id = 0,
	$reference = '', $buyer_id = 0, $custom_data = array(), $classification_intents = null)
{
	if (dimension_writer_reference_id($rfq_id) === false)
		return false;
	if (!agreement_renewal_months_are_valid($renewal_period_months))
		return false;
	$context = purch_agreement_dimension_context();
	if (!$context) return false;
	if ((int)$supplier_id <= 0 || !suppliers_entity::find((int)$supplier_id))
		return false;

	$hook_data = array(
		'agreement_type' => $agreement_type,
		'supplier_id' => (int)$supplier_id,
		'buyer_id' => (int)$buyer_id,
		'date_start' => $date_start,
		'date_end' => $date_end,
		'currency' => $currency,
		'payment_terms' => (int)$payment_terms,
		'delivery_location' => $delivery_location,
		'auto_renew' => (int)$auto_renew,
		'renewal_period_months' => (int)$renewal_period_months,
		'terms_and_conditions' => $terms_and_conditions,
		'notes' => $notes,
		'rfq_id' => (int)$rfq_id,
		'dimension_id' => $dimension_id,
		'dimension2_id' => $dimension2_id,
		'reference' => $reference,
		'created_by' => (int)$_SESSION['wa_current_user']->user,
		'custom_data' => $custom_data,
	);
	hook_invoke_all('purch_agreement_before_save', $hook_data);
	if (!agreement_renewal_months_are_valid($hook_data['renewal_period_months']))
		return false;
	if (purch_agreement_dimension_context() !== $context) return false;

	$next = array('dimension_id'=>$hook_data['dimension_id'], 'dimension2_id'=>$hook_data['dimension2_id'],
		'custom_data'=>encode_purchasing_custom_data($hook_data['custom_data']));
	$next['currency'] = $hook_data['currency'];
	return purch_agreement_dimension_write('purch_agreements', null, $next, function($admitted) use ($hook_data, $classification_intents) {
		require_once $GLOBALS['path_to_root'].'/admin/db/payment_terms_entity.inc';
		if (!payment_terms_entity::lockReference($hook_data['payment_terms']))
			return false;
		if (!purchase_agreement_rfq_exists($hook_data['rfq_id'], true))
			return false;
		$sql = "INSERT INTO " . TB_PREF . "purch_agreements (
			reference,
			agreement_type,
			supplier_id,
			buyer_id,
			status,
			date_start,
			date_end,
			currency,
			payment_terms,
			delivery_location,
			auto_renew,
			renewal_period_months,
			terms_and_conditions,
			notes,
			rfq_id,
			dimension_id,
			dimension2_id,
			created_by,
			created_date,
			custom_data
		) VALUES (
			'',
			" . db_escape($hook_data['agreement_type']) . ",
			" . (int)$hook_data['supplier_id'] . ",
			" . (int)$hook_data['buyer_id'] . ",
			'draft',
			" . db_escape($hook_data['date_start']) . ",
			" . ($hook_data['date_end'] ? db_escape($hook_data['date_end']) : 'NULL') . ",
			" . db_escape($hook_data['currency']) . ",
			" . (int)$hook_data['payment_terms'] . ",
			" . db_escape($hook_data['delivery_location']) . ",
			" . (int)$hook_data['auto_renew'] . ",
			" . (int)$hook_data['renewal_period_months'] . ",
			" . ($hook_data['terms_and_conditions'] !== '' ? db_escape($hook_data['terms_and_conditions']) : 'NULL') . ",
			" . ($hook_data['notes'] !== '' ? db_escape($hook_data['notes']) : 'NULL') . ",
			" . (int)$hook_data['rfq_id'] . ",
			" . (int)$hook_data['dimension_id'] . ",
			" . (int)$hook_data['dimension2_id'] . ",
			" . (int)$hook_data['created_by'] . ",
			NOW(),
			" . sql_purchasing_custom_data($hook_data['custom_data']) . "
		)";
		if (!db_query($sql, 'could not insert purchase agreement')) return false;

		$agreement_id = db_insert_id();
		$generated_reference = $hook_data['reference'] !== '' ? $hook_data['reference'] : format_purch_agreement_reference($agreement_id);

		$sql = "UPDATE " . TB_PREF . "purch_agreements SET
			reference = " . db_escape($generated_reference) . "
			WHERE id = " . (int)$agreement_id;
		if (!db_query($sql, 'could not update purchase agreement reference')) return false;

		// DIM-PUR-002: the exact header decision belongs to this writer transaction.
		if (function_exists('purchasing_classification_schema_ready') && purchasing_classification_schema_ready())
			purchasing_classification_capture_document(ST_PURCHAGREEMENT, $agreement_id,
				$classification_intents);

		return $agreement_id;

	});
}

/**
 * Update a purchase agreement.
 *
 * @param int    $agreement_id
 * @param string $agreement_type
 * @param int    $supplier_id
 * @param string $date_start
 * @param string $date_end
 * @param string $currency
 * @param int    $payment_terms
 * @param string $delivery_location
 * @param int    $auto_renew
 * @param int    $renewal_period_months
 * @param string $terms_and_conditions
 * @param string $notes
 * @param int    $rfq_id
 * @param int    $dimension_id
 * @param int    $dimension2_id
 * @param string $reference
 * @param int    $buyer_id
 * @param mixed  $custom_data
 * @param array|null $classification_intents DIM-PUR-002 explicit header intent
 * @return bool
 */
function update_purch_agreement($agreement_id, $agreement_type, $supplier_id, $date_start, $date_end, $currency,
	$payment_terms = 0, $delivery_location = '', $auto_renew = 0, $renewal_period_months = 12,
	$terms_and_conditions = '', $notes = '', $rfq_id = 0, $dimension_id = 0, $dimension2_id = 0,
	$reference = '', $buyer_id = 0, $custom_data = array(), $classification_intents = null, $revision = null)
{
	if (dimension_writer_reference_id($rfq_id) === false)
		return false;
	if (!agreement_renewal_months_are_valid($renewal_period_months))
		return false;
	$context = purch_agreement_dimension_context();
	if (!$context || !dimension_writer_reference_id($agreement_id)) return false;
	$agreement = get_editable_purch_agreement($agreement_id);
	if (!$agreement || (int)$supplier_id <= 0 || !suppliers_entity::find((int)$supplier_id))
		return false;
	// Existing forms omit metadata. Preserve its original bytes rather than
	// interpreting that omission as an instruction to erase retained bindings.
	if (func_num_args() < 18) $custom_data = $agreement['custom_data'];

	$hook_data = array(
		'id' => (int)$agreement_id,
		'agreement_type' => $agreement_type,
		'supplier_id' => (int)$supplier_id,
		'buyer_id' => (int)$buyer_id,
		'date_start' => $date_start,
		'date_end' => $date_end,
		'currency' => $currency,
		'payment_terms' => (int)$payment_terms,
		'delivery_location' => $delivery_location,
		'auto_renew' => (int)$auto_renew,
		'renewal_period_months' => (int)$renewal_period_months,
		'terms_and_conditions' => $terms_and_conditions,
		'notes' => $notes,
		'rfq_id' => (int)$rfq_id,
		'dimension_id' => $dimension_id,
		'dimension2_id' => $dimension2_id,
		'reference' => $reference !== '' ? $reference : $agreement['reference'],
		'custom_data' => $custom_data,
	);
	hook_invoke_all('purch_agreement_before_save', $hook_data);
	if (!agreement_renewal_months_are_valid($hook_data['renewal_period_months']))
		return false;
	if (purch_agreement_dimension_context() !== $context) return false;

	$next = array('dimension_id'=>$hook_data['dimension_id'], 'dimension2_id'=>$hook_data['dimension2_id'],
		'custom_data'=>encode_purchasing_custom_data($hook_data['custom_data']));
	$next['currency'] = $hook_data['currency'];
	return purch_agreement_dimension_write('purch_agreements', $agreement_id, $next, function($admitted) use ($hook_data, $agreement_id, $classification_intents) {
		require_once $GLOBALS['path_to_root'].'/admin/db/payment_terms_entity.inc';
		if (!payment_terms_entity::lockReference($hook_data['payment_terms']))
			return false;
		if (!purchase_agreement_rfq_exists($hook_data['rfq_id'], true))
			return false;
		$sql = "UPDATE " . TB_PREF . "purch_agreements SET
			agreement_type = " . db_escape($hook_data['agreement_type']) . ",
			supplier_id = " . (int)$hook_data['supplier_id'] . ",
			buyer_id = " . (int)$hook_data['buyer_id'] . ",
			date_start = " . db_escape($hook_data['date_start']) . ",
			date_end = " . ($hook_data['date_end'] ? db_escape($hook_data['date_end']) : 'NULL') . ",
			currency = " . db_escape($hook_data['currency']) . ",
			payment_terms = " . (int)$hook_data['payment_terms'] . ",
			delivery_location = " . db_escape($hook_data['delivery_location']) . ",
			auto_renew = " . (int)$hook_data['auto_renew'] . ",
			renewal_period_months = " . (int)$hook_data['renewal_period_months'] . ",
			terms_and_conditions = " . ($hook_data['terms_and_conditions'] !== '' ? db_escape($hook_data['terms_and_conditions']) : 'NULL') . ",
			notes = " . ($hook_data['notes'] !== '' ? db_escape($hook_data['notes']) : 'NULL') . ",
			rfq_id = " . (int)$hook_data['rfq_id'] . ",
			dimension_id = " . (int)$hook_data['dimension_id'] . ",
			dimension2_id = " . (int)$hook_data['dimension2_id'] . ",
			reference = " . db_escape($hook_data['reference']) . ",
			custom_data = " . sql_purchasing_custom_data($hook_data['custom_data']) . "
			WHERE id = " . (int)$agreement_id;
		if (!db_query($sql, 'could not update purchase agreement')) return false;

		update_purch_agreement_total_committed($agreement_id);
		update_agreement_fulfillment($agreement_id);

		// DIM-PUR-002: capture only an explicit decision or the first decision of a legacy agreement.
		if (function_exists('purchasing_classification_schema_ready') && purchasing_classification_schema_ready()
			&& ($classification_intents !== null
				|| !purchasing_classification_current_header_revision_id(ST_PURCHAGREEMENT, $agreement_id)))
			purchasing_classification_capture_document(ST_PURCHAGREEMENT, $agreement_id,
				$classification_intents);

		return true;

	}, false, $revision);
}

/**
 * Delete a purchase agreement.
 *
 * @param int $agreement_id
 * @return bool
 */
function delete_purch_agreement($agreement_id, $revision = null)
{
	return purch_agreement_dimension_write('purch_agreements', $agreement_id, array(), function($admitted) use ($agreement_id) {
		$agreement = get_purch_agreement($agreement_id);
		if (!$agreement || $agreement['status'] !== 'draft')
			return false;


		$sql = "DELETE FROM " . TB_PREF . "purch_agreement_lines WHERE agreement_id = " . (int)$agreement_id;
		if (!db_query($sql, 'could not delete purchase agreement lines')) return false;

		$sql = "DELETE FROM " . TB_PREF . "purch_agreements WHERE id = " . (int)$agreement_id;
		if (!db_query($sql, 'could not delete purchase agreement')) return false;

		return true;

	}, true, $revision);
}

/**
 * Set a purchase agreement status.
 *
 * @param int    $agreement_id
 * @param string $status
 * @param string $reason
 * @return bool
 */
function set_purch_agreement_status($agreement_id, $status, $reason = '')
{
    return purch_agreement_lifecycle_transition($agreement_id,$status,$reason);

}

/**
 * Confirm a draft purchase agreement.
 *
 * @param int $agreement_id
 * @return bool
 */
function confirm_agreement($agreement_id)
{
    return purch_agreement_lifecycle_transition($agreement_id,'confirmed');

}

/**
 * Activate a confirmed purchase agreement.
 *
 * @param int $agreement_id
 * @return bool
 */
function activate_agreement($agreement_id)
{
    return purch_agreement_lifecycle_transition($agreement_id,'active');

}

/**
 * Expire an active or confirmed purchase agreement.
 *
 * @param int $agreement_id
 * @return bool
 */
function expire_agreement($agreement_id)
{
    return purch_agreement_lifecycle_transition($agreement_id,'expired');

}

/**
 * Cancel a purchase agreement.
 *
 * @param int    $agreement_id
 * @param string $reason
 * @return bool
 */
function cancel_agreement($agreement_id, $reason)
{
    return purch_agreement_lifecycle_transition($agreement_id,'cancelled',$reason);

}

/**
 * Get agreement lines.
 *
 * @param int $agreement_id
 * @return resource
 */
function get_agreement_lines($agreement_id)
{
	$sql = "SELECT agreement_line.*,
		COALESCE(agreement_line.description, stock.description) AS line_description,
		stock.description AS stock_description,
		stock.units AS stock_units
		FROM " . TB_PREF . "purch_agreement_lines agreement_line
		LEFT JOIN " . TB_PREF . "stock_master stock ON stock.stock_id = agreement_line.stock_id
		WHERE agreement_line.agreement_id = " . (int)$agreement_id . "
		ORDER BY agreement_line.id";

	return db_query($sql, 'could not get purchase agreement lines');
}

/**
 * Get a stock item row for agreement lines without depending on tax-type joins.
 *
 * @param string $stock_id
 * @return array|false
 */
function get_purchase_agreement_item($stock_id)
{
	$item = stock_master_entity::find($stock_id);
	if ($item)
		return $item;

	$sql = "SELECT stock_id, description, units
		FROM " . TB_PREF . "stock_master
		WHERE stock_id = " . db_escape($stock_id);
	$result = db_query($sql, 'could not get purchase agreement item');

	return db_fetch_assoc($result);
}

/**
 * Add an agreement line.
 *
 * @param int    $agreement_id
 * @param string $stock_id
 * @param float  $committed_qty
 * @param float  $unit_price
 * @param float  $discount
 * @param string $description
 * @param float  $min_qty_per_order
 * @param string $price_valid_until
 * @param mixed  $custom_data
 * @param array|null $classification_intents DIM-PUR-002 explicit line intent
 * @return int|false
 */
function add_agreement_line($agreement_id, $stock_id, $committed_qty, $unit_price, $discount = 0,
	$description = '', $min_qty_per_order = 0, $price_valid_until = null, $custom_data = array(),
	$classification_intents = null, $revision = null)
{
	return purch_agreement_dimension_write('purch_agreement_lines', null, array('agreement_id'=>$agreement_id, 'custom_data'=>encode_purchasing_custom_data($custom_data)), function($admitted) use ($agreement_id, $stock_id, $committed_qty, $unit_price, $discount, $description, $min_qty_per_order, $price_valid_until, $custom_data, $classification_intents) {
		$agreement = get_editable_purch_agreement($agreement_id);
		$item = get_purchase_agreement_item($stock_id);
		if (!$agreement
			|| trim($stock_id) === ''
			|| !$item
			|| purch_agreement_has_duplicate_stock($agreement_id, $stock_id)
			|| !agreement_line_data_is_valid(
				$committed_qty,
				$unit_price,
				$discount,
				$min_qty_per_order,
				$price_valid_until
			))
			return false;

		$line_description = $description !== '' ? $description : $item['description'];

		$sql = "INSERT INTO " . TB_PREF . "purch_agreement_lines (
			agreement_id,
			stock_id,
			description,
			committed_qty,
			min_qty_per_order,
			unit_price,
			discount_percent,
			price_valid_until,
			custom_data
		) VALUES (
			" . (int)$agreement_id . ",
			" . db_escape($stock_id) . ",
			" . db_escape($line_description) . ",
			" . db_escape($committed_qty) . ",
			" . db_escape($min_qty_per_order) . ",
			" . db_escape($unit_price) . ",
			" . db_escape($discount) . ",
			" . ($price_valid_until ? db_escape($price_valid_until) : 'NULL') . ",
			" . sql_purchasing_custom_data($custom_data) . "
		)";
		if (!db_query($sql, 'could not insert purchase agreement line')) return false;
		$line_id = db_insert_id();

		update_purch_agreement_total_committed($agreement_id);
		update_agreement_fulfillment($agreement_id);

		// DIM-PUR-002: the line decision is part of the same writer transaction.
		if (function_exists('purchasing_classification_schema_ready') && purchasing_classification_schema_ready())
			purchasing_classification_capture_document_line(ST_PURCHAGREEMENT, (int)$agreement_id,
				array('id' => $line_id, 'stock_id' => $stock_id, 'quantity' => $committed_qty),
				$classification_intents);

		return $line_id;

	}, false, $revision);
}

/**
 * Update an agreement line.
 *
 * @param int    $line_id
 * @param string $stock_id
 * @param float  $committed_qty
 * @param float  $unit_price
 * @param float  $discount
 * @param string $description
 * @param float  $min_qty_per_order
 * @param string $price_valid_until
 * @param mixed  $custom_data
 * @param array|null $classification_intents DIM-PUR-002 explicit line intent
 * @return bool
 */
function update_agreement_line($line_id, $stock_id, $committed_qty, $unit_price, $discount = 0,
	$description = '', $min_qty_per_order = 0, $price_valid_until = null, $custom_data = array(),
	$classification_intents = null, $revision = null)
{
	if (!purch_agreement_dimension_context() || !dimension_writer_reference_id($line_id)) return false;
	if (func_num_args() < 9 || $custom_data === null) {
		$current = get_purch_agreement_line($line_id);
		if (!$current) return false;
		$custom_data = $current['custom_data'];
	}
	return purch_agreement_dimension_write('purch_agreement_lines', $line_id, array('custom_data'=>encode_purchasing_custom_data($custom_data)), function($admitted) use ($line_id, $stock_id, $committed_qty, $unit_price, $discount, $description, $min_qty_per_order, $price_valid_until, $custom_data, $classification_intents) {
		$line = get_purch_agreement_line($line_id);
		if (!$line)
			return false;

		$agreement = get_editable_purch_agreement((int)$line['agreement_id']);
		$item = get_purchase_agreement_item($stock_id);
		if (!$agreement
			|| trim($stock_id) === ''
			|| !$item
			|| purch_agreement_has_duplicate_stock((int)$line['agreement_id'], $stock_id, $line_id)
			|| !agreement_line_data_is_valid(
				$committed_qty,
				$unit_price,
				$discount,
				$min_qty_per_order,
				$price_valid_until
			))
			return false;

		$line_description = $description !== '' ? $description : $item['description'];

		$sql = "UPDATE " . TB_PREF . "purch_agreement_lines SET
			stock_id = " . db_escape($stock_id) . ",
			description = " . db_escape($line_description) . ",
			committed_qty = " . db_escape($committed_qty) . ",
			min_qty_per_order = " . db_escape($min_qty_per_order) . ",
			unit_price = " . db_escape($unit_price) . ",
			discount_percent = " . db_escape($discount) . ",
			price_valid_until = " . ($price_valid_until ? db_escape($price_valid_until) : 'NULL') . ",
			custom_data = " . sql_purchasing_custom_data($custom_data) . "
			WHERE id = " . (int)$line_id;
		if (!db_query($sql, 'could not update purchase agreement line')) return false;

		update_purch_agreement_total_committed((int)$line['agreement_id']);
		update_agreement_fulfillment((int)$line['agreement_id']);

		// DIM-PUR-002: capture an explicit decision, or the first decision of a legacy line.
		if (function_exists('purchasing_classification_schema_ready') && purchasing_classification_schema_ready()
			&& ($classification_intents !== null
				|| !purchasing_classification_current_line_revision_id(ST_PURCHAGREEMENT,
					(int)$line['agreement_id'], $line_id)))
			purchasing_classification_capture_document_line(ST_PURCHAGREEMENT,
				(int)$line['agreement_id'],
				array('id' => $line_id, 'stock_id' => $stock_id, 'quantity' => $committed_qty),
				$classification_intents);

		return true;

	}, false, $revision);
}

/**
 * Delete an agreement line.
 *
 * @param int $line_id
 * @return bool
 */
function delete_agreement_line($line_id, $revision = null)
{
	return purch_agreement_dimension_write('purch_agreement_lines', $line_id, array(), function($admitted) use ($line_id) {
		$line = get_purch_agreement_line($line_id);
		if (!$line)
			return false;

		$agreement = get_editable_purch_agreement((int)$line['agreement_id']);
		if (!$agreement)
			return false;

		$sql = "DELETE FROM " . TB_PREF . "purch_agreement_lines WHERE id = " . (int)$line_id;
		if (!db_query($sql, 'could not delete purchase agreement line')) return false;

		update_purch_agreement_total_committed((int)$line['agreement_id']);
		update_agreement_fulfillment((int)$line['agreement_id']);

		return true;

	}, true, $revision);
}

/**
 * Recalculate line and header fulfillment totals from linked purchase orders.
 *
 * @param int $agreement_id
 * @return void
 */
function update_agreement_fulfillment($agreement_id)
{
	$sql = "SELECT agreement_line.id,
		COALESCE(SUM(po_line.quantity_ordered), 0) AS ordered_qty,
		COALESCE(SUM(po_line.quantity_received), 0) AS received_qty,
		COALESCE(SUM(po_line.qty_invoiced), 0) AS invoiced_qty
		FROM " . TB_PREF . "purch_agreement_lines agreement_line
		LEFT JOIN " . TB_PREF . "purch_orders purchase_order
			ON purchase_order.agreement_id = agreement_line.agreement_id
		LEFT JOIN " . TB_PREF . "purch_order_details po_line
			ON po_line.order_no = purchase_order.order_no
			AND po_line.item_code = agreement_line.stock_id
		WHERE agreement_line.agreement_id = " . (int)$agreement_id . "
		GROUP BY agreement_line.id";
	$result = db_query($sql, 'could not calculate purchase agreement line fulfillment');

	while ($row = db_fetch($result)) {
		$sql = "UPDATE " . TB_PREF . "purch_agreement_lines SET
			ordered_qty = " . db_escape((float)$row['ordered_qty']) . ",
			received_qty = " . db_escape((float)$row['received_qty']) . ",
			invoiced_qty = " . db_escape((float)$row['invoiced_qty']) . "
			WHERE id = " . (int)$row['id'];
		db_query($sql, 'could not update purchase agreement line fulfillment');
	}

	update_purch_agreement_total_committed($agreement_id);

	$sql = "SELECT
		COALESCE(SUM(po_line.quantity_ordered * po_line.unit_price), 0) AS total_ordered,
		COALESCE(SUM(po_line.quantity_received * po_line.unit_price), 0) AS total_received,
		COALESCE(SUM(po_line.qty_invoiced * po_line.unit_price), 0) AS total_invoiced
		FROM " . TB_PREF . "purch_orders purchase_order
		INNER JOIN " . TB_PREF . "purch_order_details po_line ON po_line.order_no = purchase_order.order_no
		WHERE purchase_order.agreement_id = " . (int)$agreement_id;
	$result = db_query($sql, 'could not calculate purchase agreement totals');
	$row = db_fetch($result);

	$sql = "UPDATE " . TB_PREF . "purch_agreements SET
		total_ordered = " . db_escape($row ? (float)$row['total_ordered'] : 0) . ",
		total_received = " . db_escape($row ? (float)$row['total_received'] : 0) . ",
		total_invoiced = " . db_escape($row ? (float)$row['total_invoiced'] : 0) . "
		WHERE id = " . (int)$agreement_id;
	db_query($sql, 'could not update purchase agreement totals');
}

/**
 * Resolve distinct agreement ids for purchase order detail rows.
 *
 * @param array $po_detail_item_ids
 * @return array
 */
function get_purch_agreement_ids_for_po_detail_items($po_detail_item_ids)
{
	$normalized_ids = array();
	foreach ((array)$po_detail_item_ids as $po_detail_item_id) {
		$po_detail_item_id = (int)$po_detail_item_id;
		if ($po_detail_item_id > 0)
			$normalized_ids[$po_detail_item_id] = $po_detail_item_id;
	}

	if (empty($normalized_ids))
		return array();

	$sql = "SELECT DISTINCT purchase_order.agreement_id
		FROM " . TB_PREF . "purch_order_details po_line
		INNER JOIN " . TB_PREF . "purch_orders purchase_order ON purchase_order.order_no = po_line.order_no
		WHERE po_line.po_detail_item IN (" . implode(',', $normalized_ids) . ")
		AND purchase_order.agreement_id > 0";
	$result = db_query($sql, 'could not get purchase agreement ids for purchase order details');

	$agreement_ids = array();
	while ($row = db_fetch($result)) {
		$agreement_id = (int)$row['agreement_id'];
		if ($agreement_id > 0)
			$agreement_ids[$agreement_id] = $agreement_id;
	}

	return array_values($agreement_ids);
}

/**
 * Check remaining agreement quantity for one stock item.
 *
 * @param int    $agreement_id
 * @param string $stock_id
 * @param float  $qty
 * @return array
 */
function check_agreement_availability($agreement_id, $stock_id, $qty)
{
	$sql = "SELECT * FROM " . TB_PREF . "purch_agreement_lines
		WHERE agreement_id = " . (int)$agreement_id . "
		AND stock_id = " . db_escape($stock_id);
	$result = db_query($sql, 'could not get purchase agreement availability');
	$line = db_fetch($result);

	if (!$line)
		return array('available' => false, 'remaining_qty' => 0, 'line' => false);

	$remaining_qty = max(0, (float)$line['committed_qty'] - (float)$line['ordered_qty']);
	$requested_qty = (float)$qty;

	return array(
		'available' => $requested_qty <= 0 || $remaining_qty >= $requested_qty,
		'remaining_qty' => $remaining_qty,
		'line' => $line,
	);
}

/**
 * Get the most relevant agreement price row for a supplier and item.
 *
 * @param int    $supplier_id
 * @param string $stock_id
 * @param float  $quantity
 * @param string $date
 * @param int    $agreement_id
 * @return array|false
 */
function get_purch_agreement_price_row($supplier_id, $stock_id, $quantity, $date, $agreement_id = 0)
{
	$effective_date = $date !== '' ? $date : date2sql(Today());

	$sql = "SELECT agreement.id AS agreement_id,
		agreement.reference AS agreement_reference,
		agreement.currency AS agreement_currency,
		agreement.date_start,
		agreement.date_end,
		agreement.delivery_location,
		agreement_line.id AS agreement_line_id,
		agreement_line.committed_qty,
		agreement_line.ordered_qty,
		agreement_line.min_qty_per_order,
		agreement_line.unit_price,
		agreement_line.discount_percent,
		agreement_line.price_valid_until
		FROM " . TB_PREF . "purch_agreements agreement
		INNER JOIN " . TB_PREF . "purch_agreement_lines agreement_line ON agreement_line.agreement_id = agreement.id
		WHERE agreement.supplier_id = " . (int)$supplier_id . "
		AND agreement_line.stock_id = " . db_escape($stock_id) . "
		AND agreement.status = 'active'
		AND agreement.inactive = 0
		AND agreement.date_start <= " . db_escape($effective_date) . "
		AND (agreement.date_end IS NULL OR agreement.date_end = '0000-00-00' OR agreement.date_end >= " . db_escape($effective_date) . ")
		AND (agreement_line.price_valid_until IS NULL OR agreement_line.price_valid_until = '0000-00-00' OR agreement_line.price_valid_until >= " . db_escape($effective_date) . ")";

	if ((int)$agreement_id > 0)
		$sql .= " AND agreement.id = " . (int)$agreement_id;

	$sql .= " ORDER BY
		CASE WHEN agreement.id = " . (int)$agreement_id . " THEN 0 ELSE 1 END,
		COALESCE(agreement.date_end, '9999-12-31'),
		agreement.id";

	$result = db_query($sql, 'could not get purchase agreement price');
	while ($row = db_fetch($result)) {
		if (!agreement_line_data_is_valid(
			$row['committed_qty'],
			$row['unit_price'],
			$row['discount_percent'],
			$row['min_qty_per_order'],
			$row['price_valid_until']
		))
			continue;

		$row['remaining_qty'] = max(0, (float)$row['committed_qty'] - (float)$row['ordered_qty']);
		$row['effective_unit_price'] = round((float)$row['unit_price'] * (1 - ((float)$row['discount_percent'] / 100)), user_price_dec());
		if ($row['remaining_qty'] > 0 || (int)$agreement_id > 0)
			return $row;
	}

	return false;
}

/**
 * Get agreement price for one supplier item combination.
 *
 * @param int    $supplier_id
 * @param string $stock_id
 * @param float  $quantity
 * @param string $date
 * @param int    $agreement_id
 * @return float
 */
function get_agreement_price($supplier_id, $stock_id, $quantity, $date, $agreement_id = 0)
{
	$price_row = get_purch_agreement_price_row($supplier_id, $stock_id, $quantity, $date, $agreement_id);
	return $price_row ? (float)$price_row['effective_unit_price'] : 0;
}

/**
 * Get currently active agreement options for one supplier.
 *
 * @param int    $supplier_id
 * @param string $date
 * @return array
 */
function get_active_purch_agreement_options($supplier_id, $date = '')
{
	$options = array();
	$result = get_purch_agreements((int)$supplier_id, '', true, '', '', '');
	while ($agreement = db_fetch($result))
		$options[(int)$agreement['id']] = $agreement['reference'];

	return $options;
}

/**
 * Resolve a valid stock location row for an agreement-created purchase order.
 *
 * @param array $agreement
 * @return array|false
 */
function get_purch_agreement_order_location($agreement)
{
	$delivery_location = isset($agreement['delivery_location']) ? trim($agreement['delivery_location']) : '';
	if ($delivery_location !== '') {
		$location = get_item_location($delivery_location);
		if ($location)
			return $location;
	}

	$locations = get_item_locations(false);
	$location = db_fetch($locations);

	return $location ? $location : false;
}

/**
 * Create a purchase order from a purchase agreement.
 *
 * @param int   $agreement_id
 * @param array $line_selections
 * @return int|false
 */
function create_po_from_agreement($agreement_id, $line_selections = array())
{
	global $Refs;
	if (!isset($_SESSION['wa_current_user'])
		|| !$_SESSION['wa_current_user']->can_access('SA_PURCHASEORDER')
		|| !$_SESSION['wa_current_user']->can_access('SA_PURCHAGREEMENT'))
		return false;
	if (!begin_transaction())
		return false;
	try {
		include_once($GLOBALS['path_to_root'].'/purchasing/includes/db/purch_agreement_po_approval_db.inc');
		$snapshot = prepare_agreement_purchase_order($agreement_id, $line_selections);
		$agreement = $snapshot['header'];
		$purchase_order = $snapshot['cart'];
		if (agreement_purchase_order_has_pending($agreement_id))
			throw new RuntimeException('Agreement purchase approval is pending.');

		if (!purchase_order_conversion_direct_authorized($purchase_order))
			throw new RuntimeException('Purchase order conversion requires approval.');
		$po_number = write_agreement_purchase_order($snapshot);
		if (!purchase_order_conversion_direct_authorized($purchase_order))
			throw new RuntimeException('Agreement purchase policy changed.');

		if (!commit_transaction()) {
			if (!empty($GLOBALS['transaction_level']))
				throw new RuntimeException('Purchase order conversion commit failed.');
			// SQL is committed: publish its identities so callers cannot mistake
			// resource cleanup failure for a rolled-back conversion and retry.
			display_error(_('The purchase order conversion was committed, but resource cleanup needs recovery. Reload the source before continuing.'));
		}
		return (int)$po_number;
	} catch (Exception $exception) {
		cancel_transaction();
		return false;
	} catch (Throwable $exception) {
		cancel_transaction();
		throw $exception;
	}
}

/**
 * Get agreements expiring within the configured lead time.
 *
 * @param int $days_ahead
 * @return resource
 */
function get_expiring_agreements($days_ahead = 30)
{
	$target_date = date('Y-m-d', strtotime(date2sql(Today()) . ' +' . max(0, (int)$days_ahead) . ' days'));
	$sql = "SELECT agreement.*,
		supplier.supp_name
		FROM " . TB_PREF . "purch_agreements agreement
		INNER JOIN " . TB_PREF . "suppliers supplier ON supplier.supplier_id = agreement.supplier_id
		WHERE agreement.status IN ('confirmed', 'active')
		AND agreement.date_end IS NOT NULL
		AND agreement.date_end <> '0000-00-00'
		AND agreement.date_end BETWEEN " . db_escape(date2sql(Today())) . " AND " . db_escape($target_date) . "
		ORDER BY agreement.date_end, agreement.id";

	return db_query($sql, 'could not get expiring purchase agreements');
}

/**
 * Auto-renew eligible purchase agreements.
 *
 * @return array
 */
function auto_renew_agreements()
{
    if (!purch_agreement_lifecycle_context()) return array();
    $outer = !empty($GLOBALS['transaction_level']);
    $result = db_query_rows('SELECT id FROM '.TB_PREF."purch_agreements WHERE auto_renew=1 AND status IN ('confirmed','active') AND date_end IS NOT NULL AND date_end<".db_escape(date2sql(Today())).' ORDER BY id');
    if ($result === false) return array();
    $renewed = array();
    foreach ($result as $row) {
        $id = renew_purchase_agreement($row['id']);
        if ($id) $renewed[] = (int)$id;
        elseif ($outer) return array(); // A failed command rolled back the caller's entire transaction.
    }
    return $renewed;

}

/**
 * Resolve the buyer selector value to one internal user id.
 *
 * @param string $buyer_selector_value
 * @return int
 */
function get_purchase_agreement_buyer_user_id($buyer_selector_value)
{
	$buyer_selector_value = trim((string)$buyer_selector_value);
	if ($buyer_selector_value === '' || $buyer_selector_value == ALL_TEXT)
		return 0;

	if (ctype_digit($buyer_selector_value))
		return (int)$buyer_selector_value;

	$sql = "SELECT id
		FROM " . TB_PREF . "users
		WHERE login_id = " . db_escape($buyer_selector_value) . "
		LIMIT 1";
	$result = db_query($sql, 'could not get purchase agreement buyer id');
	$row = db_fetch($result);

	return $row ? (int)$row['id'] : 0;
}

/**
 * Resolve one stored buyer id to the selector value expected by users_list_row.
 *
 * @param int $buyer_id
 * @return string
 */
function get_purchase_agreement_buyer_selector_value($buyer_id)
{
	if ((int)$buyer_id <= 0)
		return '';

	$sql = "SELECT login_id
		FROM " . TB_PREF . "users
		WHERE id = " . (int)$buyer_id . "
		LIMIT 1";
	$result = db_query($sql, 'could not get purchase agreement buyer login');
	$row = db_fetch($result);

	return $row ? $row['login_id'] : '';
}
