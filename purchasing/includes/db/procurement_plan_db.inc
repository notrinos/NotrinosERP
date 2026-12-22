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

include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/hooks.inc');
include_once($path_to_root . '/purchasing/includes/po_class.inc');
include_once($path_to_root . '/purchasing/includes/db/po_db.inc');
require_once __DIR__ . '/purch_policy_tracking_db.inc';
require_once __DIR__ . '/purchasing_custom_data.inc';
require_once __DIR__ . '/suppliers_db.inc';
require_once __DIR__ . '/../../../gl/includes/db/gl_db_rates.inc';

/** Keep PO prices in supplier currency and snapshot the dated conversion for review. */
function procurement_plan_quote($stock, $quantity, $supplier, $date)
{
	$home = get_company_pref('curr_default');
	$currency = $supplier > 0 ? get_supplier_currency($supplier) : '';
	$price = get_best_vendor_price($stock, $quantity, $currency, $date, $supplier);
	$rate = $currency === $home ? 1.0 : 0.0;
	if ($currency !== '' && $currency !== $home) {
		$row = get_last_exchange_rate($currency, sql2date($date));
		$rate = (float)($row['rate_buy'] ?? 0);
	}
	return array(
		'price' => (float)($price['price'] ?? 0),
		'lead_time_days' => (int)($price['lead_time_days'] ?? 0),
		'price_source' => $price['source'] ?? '',
		'price_currency' => $currency,
		'home_currency' => $home,
		'home_rate' => is_finite($rate) && $rate > 0 ? $rate : 0,
	);
}

/** Never show a partial sum when even one non-skipped estimate lacks a conversion. */
function procurement_plan_total_sql()
{
	$rate = "JSON_EXTRACT(line.custom_data, '$.home_rate')";
	$home = db_escape(get_company_pref('curr_default'));
	return "CASE WHEN SUM(CASE WHEN line.status <> 'skipped' AND
		(COALESCE($rate,0) <= 0 OR COALESCE(JSON_UNQUOTE(JSON_EXTRACT(line.custom_data, '$.home_currency')), '') <> $home)
		THEN 1 ELSE 0 END) > 0 THEN NULL ELSE
		SUM(CASE WHEN line.status = 'skipped' THEN 0 ELSE line.suggested_order_qty * line.estimated_price * $rate END) END";
}

/**
 * Generate the next procurement plan reference.
 *
 * @param int $plan_id
 * @return string
 */
function format_procurement_plan_reference($plan_id)
{
	return 'PPLAN-' . str_pad((int)$plan_id, 5, '0', STR_PAD_LEFT);
}

/**
 * Return the procurement plan status label map.
 *
 * @return array
 */
function get_procurement_plan_statuses()
{
	return array(
		'draft' => _('Draft'),
		'submitted' => _('Submitted'),
		'confirmed' => _('Confirmed'),
		'in_progress' => _('In Progress'),
		'completed' => _('Completed'),
		'cancelled' => _('Cancelled'),
	);
}

/**
 * Return the procurement line status label map.
 *
 * @return array
 */
function get_procurement_plan_line_statuses()
{
	return array(
		'pending' => _('Pending'),
		'approved' => _('Included in Plan'),
		'ordered' => _('Ordered'),
		'skipped' => _('Skipped'),
	);
}

/**
 * Generate one procurement plan from current replenishment suggestions.
 *
 * @param string $plan_type
 * @param string $location
 * @param mixed  $date_range
 * @return int|false
 */
function generate_procurement_plan($plan_type, $location = '', $date_range = null)
{
	$valid_plan_types = array('auto_reorder', 'demand_based', 'manual');
	if (!in_array($plan_type, $valid_plan_types))
		$plan_type = 'auto_reorder';

	$suggestions = evaluate_replenishment_rules($location !== '' ? $location : null, null);
	if (empty($suggestions))
		return false;

	$header_metadata = encode_purchasing_custom_data($date_range);
	if ($header_metadata === null && $date_range !== null && $date_range !== '' && $date_range !== array())
		return false;

	if (!begin_transaction())
		return false;

	$sql = "INSERT INTO " . TB_PREF . "procurement_plan
		(reference, plan_date, plan_type, status, created_by, notes, custom_data)
		VALUES ('', " . db_escape(date2sql(Today())) . ", " . db_escape($plan_type) . ", 'draft', "
		. (int)$_SESSION['wa_current_user']->user . ", '', " . sql_purchasing_custom_data($header_metadata) . ")";
	// A fresh reference must be open on its axis; a refusal unwinds this whole transaction.
	$plan_id = purch_policy_dimension_write('procurement_plan', null, array('custom_data' => $header_metadata), function() use ($sql) {
		return db_query($sql, 'could not create procurement plan header') ? db_insert_id() : false;
	});
	if (!$plan_id) {
		cancel_transaction();
		return false;
	}

	$reference = format_procurement_plan_reference($plan_id);
	$sql = "UPDATE " . TB_PREF . "procurement_plan SET reference=" . db_escape($reference)
		. " WHERE id=" . (int)$plan_id;
	if (!purch_policy_dimension_write('procurement_plan', $plan_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update procurement plan reference') ? true : false;
	})) {
		cancel_transaction();
		return false;
	}

	// The warehouse engine and the purchase plan use different names for two priorities.
	$priorities = array('critical'=>'urgent', 'high'=>'high', 'medium'=>'normal',
		'low'=>'low', 'normal'=>'normal', 'urgent'=>'urgent');
	$line_count = 0;
	foreach ($suggestions as $suggestion) {
		if ((float)$suggestion['suggested_qty'] <= 0)
			continue;

		$priority = $suggestion['priority'] ?? 'normal';
		if (!isset($priorities[$priority])) {
			cancel_transaction();
			return false;
		}
		$supplier_id = resolve_reorder_suggestion_supplier_id($suggestion);
		$pricing_context = procurement_plan_quote($suggestion['stock_id'], (float)$suggestion['suggested_qty'],
			$supplier_id, date2sql(Today()));

		$estimated_price = isset($pricing_context['price']) ? (float)$pricing_context['price'] : 0;
		$estimated_lead_time = isset($pricing_context['lead_time_days']) ? (int)$pricing_context['lead_time_days'] : 0;

		$line_custom_data = array(
			'rule_id' => isset($suggestion['rule_id']) ? (int)$suggestion['rule_id'] : 0,
			'rule_name' => isset($suggestion['rule_name']) ? $suggestion['rule_name'] : '',
			'reason' => isset($suggestion['reason']) ? $suggestion['reason'] : '',
			'priority' => isset($suggestion['priority']) ? $suggestion['priority'] : 'normal',
			'price_source' => $pricing_context['price_source'],
			'price_currency' => $pricing_context['price_currency'],
			'home_currency' => $pricing_context['home_currency'],
			'home_rate' => $pricing_context['home_rate'],
		);

		$sql = "INSERT INTO " . TB_PREF . "procurement_plan_lines
			(plan_id, stock_id, location, replenishment_rule_id, current_stock, required_qty,
			 suggested_order_qty, supplier_id, estimated_price, estimated_lead_time, priority, status, po_number, custom_data)
			VALUES ("
			. (int)$plan_id . ","
			. db_escape($suggestion['stock_id']) . ","
			. db_escape($suggestion['warehouse_loc_code']) . ","
			. (int)$line_custom_data['rule_id'] . ","
			. db_escape(isset($suggestion['current_qty']) ? (float)$suggestion['current_qty'] : 0) . ","
			. db_escape(isset($suggestion['outgoing_qty']) ? (float)$suggestion['outgoing_qty'] : 0) . ","
			. db_escape((float)$suggestion['suggested_qty']) . ","
			. db_escape((int)$supplier_id) . ","
			. db_escape($estimated_price) . ","
			. db_escape($estimated_lead_time) . ","
			. db_escape($priorities[$priority]) . ","
			. "'pending',0,"
			. sql_purchasing_custom_data($line_custom_data)
			. ")";
		if (!purch_policy_dimension_write('procurement_plan_lines', null, array('custom_data' => encode_purchasing_custom_data($line_custom_data)), function() use ($sql) {
			return db_query($sql, 'could not insert procurement plan line') ? db_insert_id() : false;
		})) {
			cancel_transaction();
			return false;
		}
		$line_count++;
	}

	if ($line_count === 0) {
		// The whole transaction is cancelled: the freshly born header never persists.
		cancel_transaction();
		return false;
	}

	if (!commit_transaction())
		return false;
	hook_invoke_all('procurement_plan_generated', $plan_id);
	return $plan_id;
}

/**
 * Retrieve one procurement plan header.
 *
 * @param int $id
 * @return array|false
 */
function get_procurement_plan($id)
{
	$sql = "SELECT plan.*,
		user.real_name AS created_by_name,
		COUNT(line.id) AS line_count,
		SUM(CASE WHEN line.status = 'pending' THEN 1 ELSE 0 END) AS pending_count,
		SUM(CASE WHEN line.status = 'approved' THEN 1 ELSE 0 END) AS approved_count,
		SUM(CASE WHEN line.status = 'ordered' THEN 1 ELSE 0 END) AS ordered_count,
		SUM(CASE WHEN line.status = 'skipped' THEN 1 ELSE 0 END) AS skipped_count,
		" . procurement_plan_total_sql() . " AS estimated_total
	FROM " . TB_PREF . "procurement_plan plan
	LEFT JOIN " . TB_PREF . "users user ON user.id = plan.created_by
	LEFT JOIN " . TB_PREF . "procurement_plan_lines line ON line.plan_id = plan.id
	WHERE plan.id = " . (int)$id . "
	GROUP BY plan.id";
	$result = db_query($sql, 'could not retrieve procurement plan');
	return db_fetch($result);
}

/**
 * Retrieve procurement plan headers by filter.
 *
 * @param string $status
 * @param string $date_from
 * @param string $date_to
 * @return resource
 */
function get_procurement_plans($status = '', $date_from = '', $date_to = '')
{
	$sql = "SELECT plan.*,
		COUNT(line.id) AS line_count,
		" . procurement_plan_total_sql() . " AS estimated_total
	FROM " . TB_PREF . "procurement_plan plan
	LEFT JOIN " . TB_PREF . "procurement_plan_lines line ON line.plan_id = plan.id
	WHERE 1=1";

	if ($status !== '' && $status !== ALL_TEXT)
		$sql .= " AND plan.status = " . db_escape($status);
	if ($date_from !== '')
		$sql .= " AND plan.plan_date >= " . db_escape($date_from);
	if ($date_to !== '')
		$sql .= " AND plan.plan_date <= " . db_escape($date_to);

	$sql .= " GROUP BY plan.id ORDER BY plan.id DESC";
	return db_query($sql, 'could not retrieve procurement plans');
}

/**
 * Retrieve detail lines for one procurement plan.
 *
 * @param int $plan_id
 * @return resource
 */
function get_plan_lines($plan_id)
{
	$sql = "SELECT line.*,
		stock.description AS stock_description,
		stock.units AS stock_units,
		supplier.supp_name AS supplier_name, supplier.curr_code AS supplier_currency, supplier.inactive AS supplier_inactive,
		location.location_name AS location_name
	FROM " . TB_PREF . "procurement_plan_lines line
	LEFT JOIN " . TB_PREF . "stock_master stock ON stock.stock_id = line.stock_id
	LEFT JOIN " . TB_PREF . "suppliers supplier ON supplier.supplier_id = line.supplier_id
	LEFT JOIN " . TB_PREF . "locations location ON location.loc_code = line.location
	WHERE line.plan_id = " . (int)$plan_id . "
	ORDER BY line.priority DESC, line.id";
	return db_query($sql, 'could not retrieve procurement plan lines');
}

/**
 * Build procurement plan draft data for core approval submission.
 *
 * @param int $plan_id
 * @return array|false
 */
function get_procurement_plan_submission_data($plan_id)
{
	$plan = get_procurement_plan($plan_id);
	if (!$plan)
		return false;

	$statuses = get_procurement_plan_statuses();
	$line_statuses = get_procurement_plan_line_statuses();
	$data = array(
		'plan_id' => (int)$plan['id'],
		'reference' => $plan['reference'],
		'plan_date' => $plan['plan_date'],
		'plan_type' => $plan['plan_type'],
		'status' => $plan['status'],
		'status_label' => isset($statuses[$plan['status']]) ? $statuses[$plan['status']] : $plan['status'],
		'line_count' => (int)$plan['line_count'],
		'pending_count' => (int)$plan['pending_count'],
		'approved_count' => (int)$plan['approved_count'],
		'ordered_count' => (int)$plan['ordered_count'],
		'skipped_count' => (int)$plan['skipped_count'],
		'estimated_total' => $plan['estimated_total'] === null ? null : (float)$plan['estimated_total'],
		'currency' => get_company_pref('curr_default'),
		'created_by' => (int)$plan['created_by'],
		'created_by_name' => isset($plan['created_by_name']) ? $plan['created_by_name'] : '',
		'lines' => array(),
	);

	$lines = get_plan_lines($plan_id);
	while ($line = db_fetch($lines)) {
		$metadata = decode_purchasing_custom_data($line['custom_data']);
		if ($line['status'] === 'approved' && (!$line['supplier_currency'] || $line['supplier_inactive']
			|| ($metadata['price_currency'] ?? '') !== $line['supplier_currency']
			|| (float)$line['estimated_price'] <= 0 || (float)$line['suggested_order_qty'] <= 0))
			$data['estimated_total'] = null;
		$data['lines'][] = array(
			'currency' => $metadata['price_currency'] ?? '',
			'home_rate' => (float)($metadata['home_rate'] ?? 0),
			'id' => (int)$line['id'],
			'stock_id' => $line['stock_id'],
			'stock_description' => isset($line['stock_description']) ? $line['stock_description'] : '',
			'location' => $line['location'],
			'location_name' => isset($line['location_name']) ? $line['location_name'] : '',
			'supplier_id' => (int)$line['supplier_id'],
			'supplier_name' => isset($line['supplier_name']) ? $line['supplier_name'] : '',
			'current_stock' => (float)$line['current_stock'],
			'required_qty' => (float)$line['required_qty'],
			'suggested_order_qty' => (float)$line['suggested_order_qty'],
			'estimated_price' => (float)$line['estimated_price'],
			'priority' => $line['priority'],
			'status' => $line['status'],
			'status_label' => isset($line_statuses[$line['status']]) ? $line_statuses[$line['status']] : $line['status'],
			'po_number' => (int)$line['po_number'],
		);
	}

	return $data;
}

/** Bind a review to the exact persisted plan without translated display labels. */
function procurement_plan_revision($plan_id, $lock = false)
{
	$rows = array();
	foreach (array('procurement_plan' => 'id', 'procurement_plan_lines' => 'plan_id') as $table => $key) {
		$result = db_query('SELECT * FROM ' . TB_PREF . $table . ' WHERE ' . $key . '=' . (int)$plan_id
			. ' ORDER BY id' . ($lock ? ' FOR UPDATE' : ''), 'could not check procurement plan revision');
		if (!$result || !db_num_rows($result))
			return false;
		while ($row = db_fetch_assoc($result))
			$rows[] = $row;
	}
	return hash('sha256', serialize($rows));
}

/** The core draft owns pending status. The install schema leaves the plan in draft until confirmation. */
function procurement_plan_review_matches($data, $confirm)
{
	$id = (int)($data['plan_id'] ?? 0);
	if (!$id || empty($GLOBALS['transaction_level']))
		return false;
	$current = procurement_plan_revision($id, true);
	if (!$current)
		return false;
	if (isset($data['plan_revision'])) {
		if (!hash_equals($current, (string)$data['plan_revision']))
			return false;
	} elseif ($confirm) {
		// Earlier unpriced submissions need a fresh review before any order can be created.
		return false;
	}
	$plan = get_procurement_plan($id);
	if (!$plan || $plan['status'] !== 'draft' || $plan['reference'] !== ($data['reference'] ?? null))
		return false;
	if (!$confirm)
		return true;
	$live = get_procurement_plan_submission_data($id);
	return $live && $live['estimated_total'] !== null && $live['currency'] === ($data['currency'] ?? null)
		&& $live['estimated_total'] === (float)($data['estimated_total'] ?? -1)
		&& $live['approved_count'] > 0 && $live['approved_count'] + $live['skipped_count'] === $live['line_count'];
}

/**
 * Check whether a procurement plan already has a pending core approval draft.
 *
 * @param int $plan_id
 * @return bool
 */
function has_pending_procurement_plan_approval($plan_id)
{
	if (!function_exists('approval_draft_current_json_sql'))
		return true;
	$json = approval_draft_current_json_sql();
	$sql = "SELECT id FROM " . TB_PREF . "approval_drafts
		WHERE trans_type = " . ST_PROCUREMENTPLAN . " AND status = " . APPROVAL_STATUS_PENDING . "
		AND CASE WHEN JSON_VALID($json) THEN JSON_UNQUOTE(JSON_EXTRACT($json, '$.plan_id')) = "
		. db_escape((string)(int)$plan_id) . " ELSE 1 END LIMIT 1";
	$result = db_query($sql, 'could not check pending procurement plan approval draft');
	return !$result || (bool)db_fetch($result);
}

/** Serialize line decisions and submission against the same saved plan. */
function lock_editable_procurement_plan($plan_id)
{
	$result = db_query("SELECT status FROM " . TB_PREF . "procurement_plan WHERE id="
		. (int)$plan_id . " FOR UPDATE", 'could not lock procurement plan');
	$plan = $result ? db_fetch($result) : false;
	return $plan && $plan['status'] === 'draft' && !has_pending_procurement_plan_approval($plan_id);
}

/** Compare the editable facts the planner actually saw, including the owning plan. */
function procurement_line_revision($line)
{
	return hash('sha256', serialize(array($line['plan_id'], $line['id'], $line['status'],
		$line['stock_id'], $line['location'], $line['supplier_id'], $line['suggested_order_qty'],
		$line['estimated_price'], $line['custom_data'], $line['po_number'])));
}

/** Apply one displayed line decision only while the plan is still available for editing. */
function decide_procurement_plan_line($plan_id, $line_id, $revision, $quantity, $supplier, $reason = null)
{
	if (!begin_transaction())
		return false;
	if (!lock_editable_procurement_plan($plan_id)) {
		cancel_transaction();
		return false;
	}
	$result = db_query("SELECT * FROM " . TB_PREF . "procurement_plan_lines WHERE plan_id="
		. (int)$plan_id . " AND id=" . (int)$line_id . " FOR UPDATE", 'could not lock plan line');
	$line = $result ? db_fetch($result) : false;
	if (!$line || !in_array($line['status'], array('pending', 'approved'), true)
		|| (int)$line['po_number'] || !hash_equals(procurement_line_revision($line), $revision)) {
		cancel_transaction();
		return false;
	}
	$saved = $reason !== null ? skip_plan_line($line_id, $reason)
		: ($supplier > 0 && $quantity > 0 && is_finite($quantity) && approve_plan_line($line_id, $quantity, $supplier, true));
	if (!$saved || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return true;
}

/**
 * Mark a procurement plan as confirmed.
 *
 * @param int $plan_id
 * @return bool
 */
function confirm_procurement_plan($plan_id)
{
	$sql = "UPDATE " . TB_PREF . "procurement_plan SET
		status = 'confirmed'
		WHERE id = " . (int)$plan_id . "
		AND status IN ('draft', 'submitted', 'confirmed')";

	return purch_plan_status_write('procurement_plan', $plan_id, $sql, 'could not confirm procurement plan');
}

/**
 * Revert a procurement plan to draft after core approval rejection/cancellation.
 *
 * @param int $plan_id
 * @return bool
 */
function reopen_procurement_plan($plan_id)
{
	$sql = "UPDATE " . TB_PREF . "procurement_plan SET
		status = 'draft'
		WHERE id = " . (int)$plan_id . "
		AND status IN ('submitted', 'draft')";

	return purch_plan_status_write('procurement_plan', $plan_id, $sql, 'could not reopen procurement plan');
}

/**
 * Submit a procurement plan to the core approval workflow.
 *
 * @param int $plan_id
 * @return array|bool
 */
function submit_procurement_plan_for_core_approval($plan_id, $revision)
{
	if (!class_exists('ApprovalWorkflow') || !ApprovalWorkflow::isRegistered(ST_PROCUREMENTPLAN)
		|| !begin_transaction())
		return false;
	if (!lock_editable_procurement_plan($plan_id)) {
		cancel_transaction();
		return false;
	}
	$current = procurement_plan_revision($plan_id, true);
	if (!$current || !hash_equals($current, $revision)) {
		cancel_transaction();
		return false;
	}
	$data = get_procurement_plan_submission_data($plan_id);
	if (!$data || !$data['approved_count'] || $data['approved_count'] + $data['skipped_count'] !== $data['line_count']) {
		cancel_transaction();
		return array('status' => 'incomplete_lines');
	}

	if ($data['estimated_total'] === null || !is_finite($data['estimated_total']) || $data['estimated_total'] <= 0) {
		cancel_transaction();
		return array('status' => 'unpriced');
	}
	$data['plan_revision'] = $current;
	$approval = get_approval_workflow_service();
	$amount = $data['estimated_total'];
	if ($approval->isApprovalRequired(ST_PROCUREMENTPLAN, $amount, true)) {
		$result = $approval->submit(ST_PROCUREMENTPLAN, $data, $amount, array(
			'summary' => sprintf(_('Procurement Plan %s'), $data['reference']),
			'currency' => get_company_pref('curr_default'),
			'person_type' => PT_MISC,
			'person_id' => $data['created_by'],
			'loc_code' => '',
		), true);
	} else {
		$result = confirm_procurement_plan($plan_id)
			? array('status' => 'auto_approved', 'plan_id' => (int)$plan_id) : false;
	}
	if (!in_array($result['status'] ?? '', array('pending', 'auto_approved'), true)) {
		cancel_transaction();
		return $result;
	}
	if (!commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return $result;
}

/**
 * Approve a procurement plan line.
 *
 * @param int   $line_id
 * @param float $approved_qty
 * @param int   $supplier_id
 * @return bool
 */
function approve_plan_line($line_id, $approved_qty = 0, $supplier_id = 0, $refresh_quote = false)
{
	$line_id = (int)$line_id;
	if (!begin_transaction())
		return false;
	// The line is locked before its current values are read so a concurrent edit cannot be overwritten.
	$sql = "SELECT * FROM " . TB_PREF . "procurement_plan_lines WHERE id = " . $line_id . " FOR UPDATE";
	$result = db_query($sql, 'could not retrieve procurement plan line');
	$line = db_fetch($result);
	if (!$line) {
		cancel_transaction();
		return false;
	}

	$effective_qty = (float)$approved_qty > 0 ? (float)$approved_qty : (float)$line['suggested_order_qty'];
	$effective_supplier = (int)$supplier_id > 0 ? (int)$supplier_id : (int)$line['supplier_id'];

	$changes = array();
	$pricing = '';
	if ($refresh_quote) {
		$plan = get_procurement_plan($line['plan_id']);
		$quote = procurement_plan_quote($line['stock_id'], $effective_qty, $effective_supplier, $plan['plan_date']);
		$metadata = decode_purchasing_custom_data($line['custom_data']);
		if ((!$metadata && !empty($line['custom_data'])) || !$quote['home_rate'] || $quote['price'] <= 0) {
			cancel_transaction();
			return false;
		}
		$pricing = 'estimated_price=' . db_escape($quote['price']) . ', estimated_lead_time=' . $quote['lead_time_days'] . ', ';
		unset($quote['price'], $quote['lead_time_days']);
		$changes['custom_data'] = encode_purchasing_custom_data(array_replace($metadata, $quote));
		if (!$changes['custom_data']) {
			cancel_transaction();
			return false;
		}
		$pricing .= 'custom_data=' . sql_purchasing_custom_data($changes['custom_data']) . ', ';
	}
	$sql = "UPDATE " . TB_PREF . "procurement_plan_lines SET " . $pricing . "
		suggested_order_qty = " . db_escape($effective_qty) . ",
		supplier_id = " . db_escape($effective_supplier) . ",
		status = 'approved'
	WHERE id = " . $line_id;
	if (!purch_policy_dimension_write('procurement_plan_lines', $line_id, $changes, function() use ($sql) {
		return db_query($sql, 'could not approve procurement plan line') ? true : false;
	}) || !commit_transaction()) {
		cancel_transaction();
		return false;
	}

	return true;
}

/**
 * Mark one procurement plan line as skipped.
 *
 * @param int    $line_id
 * @param string $reason
 * @return bool
 */
function skip_plan_line($line_id, $reason = '')
{
	$line_id = (int)$line_id;
	if (!begin_transaction())
		return false;
	// Read-modify-write of retained metadata happens on the locked row.
	$sql = "SELECT custom_data FROM " . TB_PREF . "procurement_plan_lines WHERE id = " . $line_id . " FOR UPDATE";
	$result = db_query($sql, 'could not retrieve procurement plan line custom data');
	$row = db_fetch($result);
	if (!$row) {
		cancel_transaction();
		return false;
	}
	$custom_data = array();

	if (!empty($row['custom_data'])) {
		$decoded = json_decode($row['custom_data'], true);
		if (is_array($decoded))
			$custom_data = $decoded;
	}

	$custom_data['skip_reason'] = $reason;
	$custom_data['skipped_by'] = (int)$_SESSION['wa_current_user']->user;
	$custom_data['skipped_date'] = date2sql(Today());

	$sql = "UPDATE " . TB_PREF . "procurement_plan_lines SET
		status = 'skipped',
		custom_data = " . sql_purchasing_custom_data($custom_data) . "
	WHERE id = " . $line_id;
	// Existing keys (including retained references) are carried over; only the skip keys are added.
	if (!purch_policy_dimension_write('procurement_plan_lines', $line_id, array('custom_data' => encode_purchasing_custom_data($custom_data)), function() use ($sql) {
		return db_query($sql, 'could not skip procurement plan line') ? true : false;
	}) || !commit_transaction()) {
		cancel_transaction();
		return false;
	}

	return true;
}

/**
 * Create supplier-grouped purchase orders from approved plan lines.
 *
 * @param int $plan_id
 * @return array
 */
function create_pos_from_plan($plan_id)
{
	global $path_to_root;
	include_once($path_to_root.'/purchasing/includes/db/procurement_plan_po_approval_db.inc');
	$results = submit_plan_purchase_orders($plan_id, true);
	$numbers = array();
	if (is_array($results)) foreach ($results as $result) $numbers[] = (int)$result['trans_no'];
	return $numbers;
}

/**
 * Build a simple demand forecast from open demand and historical outbound usage.
 *
 * @param string $stock_id
 * @param string $location
 * @param int    $months_ahead
 * @return array
 */
function get_demand_forecast($stock_id, $location, $months_ahead = 3)
{
	$months_ahead = max(1, (int)$months_ahead);

	$sql = "SELECT COALESCE(SUM(sod.quantity - sod.qty_sent), 0) AS open_sales_demand
		FROM " . TB_PREF . "sales_order_details sod
		INNER JOIN " . TB_PREF . "sales_orders so ON so.order_no = sod.order_no AND so.trans_type = sod.trans_type
		WHERE sod.stk_code = " . db_escape($stock_id) . "
		AND so.from_stk_loc = " . db_escape($location) . "
		AND so.trans_type = " . ST_SALESORDER . "
		AND (sod.quantity - sod.qty_sent) > 0";
	$result = db_query($sql, 'could not get open sales demand for forecast');
	$open_demand_row = db_fetch($result);
	$open_sales_demand = $open_demand_row ? (float)$open_demand_row['open_sales_demand'] : 0;

	$history_days = 180;
	$sql = "SELECT COALESCE(SUM(ABS(qty)), 0) AS outbound_qty
		FROM " . TB_PREF . "stock_moves
		WHERE stock_id = " . db_escape($stock_id) . "
		AND loc_code = " . db_escape($location) . "
		AND qty < 0
		AND tran_date >= DATE_SUB(CURDATE(), INTERVAL " . (int)$history_days . " DAY)";
	$result = db_query($sql, 'could not calculate historical outbound quantity for forecast');
	$history_row = db_fetch($result);
	$avg_monthly_usage = $history_row ? ((float)$history_row['outbound_qty'] / 6) : 0;

	$forecast_quantity = round(($avg_monthly_usage * $months_ahead) + $open_sales_demand, 2);
	$forecast = array(
		'stock_id' => $stock_id,
		'location' => $location,
		'months_ahead' => $months_ahead,
		'open_sales_demand' => round($open_sales_demand, 2),
		'average_monthly_usage' => round($avg_monthly_usage, 2),
		'forecast_quantity' => $forecast_quantity,
	);

	hook_invoke_all('demand_forecast_calculated', $forecast);
	return $forecast;
}
