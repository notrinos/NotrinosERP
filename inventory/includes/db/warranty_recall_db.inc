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
require_once __DIR__ . '/quality_tracking_db.inc';

/**
 * Warranty Claims & Recall Campaigns Database Layer.
 *
 * Tables: 0_warranty_claims, 0_warranty_claim_parts, 0_recall_campaigns, 0_recall_items
 * Dependencies: serial_numbers_db.inc, stock_batches_db.inc
 *
 * @package NotrinosERP
 * @subpackage Inventory/WarrantyRecall
 */

// =====================================================================
// WARRANTY CLAIM STATUS / TYPE HELPERS
// =====================================================================

/**
 * Get valid warranty claim statuses.
 *
 * @return array Associative array of status_code => display_label
 */
function get_warranty_claim_statuses()
{
	return array(
		'open'         => _('Open'),
		'acknowledged' => _('Acknowledged'),
		'in_repair'    => _('In Repair'),
		'replaced'     => _('Replaced'),
		'resolved'     => _('Resolved'),
		'rejected'     => _('Rejected'),
		'closed'       => _('Closed'),
	);
}

/**
 * Get display label for a warranty claim status.
 *
 * @param string $status Status code
 * @return string Translated label
 */
function get_warranty_claim_status_label($status)
{
	$statuses = get_warranty_claim_statuses();
	return isset($statuses[$status]) ? $statuses[$status] : $status;
}

/**
 * Get CSS color for a warranty claim status badge.
 *
 * @param string $status Status code
 * @return string CSS color
 */
function get_warranty_claim_status_color($status)
{
	$colors = array(
		'open'         => '#dc3545',
		'acknowledged' => '#fd7e14',
		'in_repair'    => '#ffc107',
		'replaced'     => '#17a2b8',
		'resolved'     => '#28a745',
		'rejected'     => '#6c757d',
		'closed'       => '#343a40',
	);
	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Get valid warranty issue types.
 *
 * @return array Associative array of type_code => display_label
 */
function get_warranty_issue_types()
{
	return array(
		'defective'     => _('Defective'),
		'damaged'       => _('Damaged'),
		'malfunction'   => _('Malfunction'),
		'missing_parts' => _('Missing Parts'),
		'other'         => _('Other'),
	);
}

/**
 * Get display label for a warranty issue type.
 *
 * @param string $type Issue type code
 * @return string Translated label
 */
function get_warranty_issue_type_label($type)
{
	$types = get_warranty_issue_types();
	return isset($types[$type]) ? $types[$type] : $type;
}

// =====================================================================
// WARRANTY CLAIM CRUD
// =====================================================================

/**
 * Generate the next warranty claim reference number.
 *
 * Format: WC-{YYYY}-{5-digit-sequence}
 *
 * @return string Next reference
 */
function get_next_warranty_claim_reference()
{
	$year = date('Y');
	$sql = "SELECT reference FROM " . TB_PREF . "warranty_claims
		WHERE reference LIKE " . db_escape('WC-' . $year . '-%')
		. " ORDER BY id DESC LIMIT 1";
	$result = db_query($sql, 'could not get last warranty claim reference');
	$row = db_fetch_row($result);
	if ($row) {
		$parts = explode('-', $row[0]);
		$seq = (int)end($parts) + 1;
	} else {
		$seq = 1;
	}
	return 'WC-' . $year . '-' . str_pad($seq, 5, '0', STR_PAD_LEFT);
}

/**
 * Add a new warranty claim.
 *
 * @param string $reference      Claim reference
 * @param string $stock_id       Item code
 * @param int    $customer_id    Customer debtor_no
 * @param string $claim_date     Claim date
 * @param string $issue_type     Issue type code
 * @param string $issue_description Issue description text
 * @param int    $serial_id      Serial number id (nullable)
 * @param int    $batch_id       Batch id (nullable)
 * @param int    $warranty_valid Whether claim is within warranty period
 * @param int    $is_chargeable  Whether to bill customer
 * @param int    $assigned_to    Technician user id (nullable)
 * @param string $notes          Additional notes
 * @return int   Inserted claim id
 */
function add_warranty_claim($reference, $stock_id, $customer_id, $claim_date,
	$issue_type, $issue_description, $serial_id = null, $batch_id = null,
	$warranty_valid = 1, $is_chargeable = 0, $assigned_to = null, $notes = null)
{
	$sql = "INSERT INTO " . TB_PREF . "warranty_claims (
		reference, stock_id, customer_id, claim_date, issue_type, issue_description,
		serial_id, batch_id, warranty_valid, is_chargeable, assigned_to, notes,
		status, created_by, created_at
	) VALUES ("
		. db_escape($reference) . ","
		. db_escape($stock_id) . ","
		. (int)$customer_id . ","
		. db_escape(date2sql($claim_date)) . ","
		. db_escape($issue_type) . ","
		. db_escape($issue_description) . ","
		. ($serial_id ? (int)$serial_id : 'NULL') . ","
		. ($batch_id ? (int)$batch_id : 'NULL') . ","
		. (int)$warranty_valid . ","
		. (int)$is_chargeable . ","
		. ($assigned_to ? (int)$assigned_to : 'NULL') . ","
		. db_escape($notes) . ","
		. "'open',"
		. (int)$_SESSION['wa_current_user']->user . ","
		. "NOW()"
		. ")";
		return quality_dimension_write('warranty_claims', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'could not add warranty claim') ? db_insert_id() : false;
	});
}

/**
 * Update an existing warranty claim.
 *
 * @param int    $id                Claim id
 * @param string $stock_id          Item code
 * @param int    $customer_id       Customer debtor_no
 * @param string $claim_date        Claim date
 * @param string $issue_type        Issue type code
 * @param string $issue_description Issue description
 * @param int    $serial_id         Serial number id (nullable)
 * @param int    $batch_id          Batch id (nullable)
 * @param int    $warranty_valid    Within warranty period
 * @param int    $is_chargeable     Bill customer
 * @param int    $assigned_to       Technician user id (nullable)
 * @param string $notes             Additional notes
 */
function update_warranty_claim($id, $stock_id, $customer_id, $claim_date,
	$issue_type, $issue_description, $serial_id = null, $batch_id = null,
	$warranty_valid = 1, $is_chargeable = 0, $assigned_to = null, $notes = null)
{
	$sql = "UPDATE " . TB_PREF . "warranty_claims SET "
		. "stock_id=" . db_escape($stock_id) . ","
		. "customer_id=" . (int)$customer_id . ","
		. "claim_date=" . db_escape(date2sql($claim_date)) . ","
		. "issue_type=" . db_escape($issue_type) . ","
		. "issue_description=" . db_escape($issue_description) . ","
		. "serial_id=" . ($serial_id ? (int)$serial_id : 'NULL') . ","
		. "batch_id=" . ($batch_id ? (int)$batch_id : 'NULL') . ","
		. "warranty_valid=" . (int)$warranty_valid . ","
		. "is_chargeable=" . (int)$is_chargeable . ","
		. "assigned_to=" . ($assigned_to ? (int)$assigned_to : 'NULL') . ","
		. "notes=" . db_escape($notes)
		. " WHERE id=" . (int)$id;
		return quality_dimension_write('warranty_claims', (int)$id, array(), function() use ($sql) {
		return db_query($sql, 'could not update warranty claim') ? true : false;
	}) ? true : false;
}

/**
 * Update warranty claim status with optional resolution fields.
 *
 * @param int    $id                    Claim id
 * @param string $new_status            New status code
 * @param string $resolution_description Resolution description (nullable)
 * @param string $resolution_date       Resolution date (nullable)
 * @param float  $repair_cost           Total repair cost
 * @param int    $replacement_serial_id  Replacement serial id (nullable)
 */
function update_warranty_claim_status($id, $new_status, $resolution_description = null,
	$resolution_date = null, $repair_cost = null, $replacement_serial_id = null)
{
	$sets = array("status=" . db_escape($new_status));

	if ($resolution_description !== null)
		$sets[] = "resolution_description=" . db_escape($resolution_description);
	if ($resolution_date !== null && $resolution_date !== '')
		$sets[] = "resolution_date=" . db_escape(date2sql($resolution_date));
	elseif ($resolution_date === '')
		$sets[] = "resolution_date=NULL";
	if ($repair_cost !== null)
		$sets[] = "repair_cost=" . db_escape($repair_cost);
	if ($replacement_serial_id !== null)
		$sets[] = "replacement_serial_id=" . ($replacement_serial_id ? (int)$replacement_serial_id : 'NULL');

	$sql = "UPDATE " . TB_PREF . "warranty_claims SET "
		. implode(',', $sets) . " WHERE id=" . (int)$id;
		return quality_dimension_write('warranty_claims', (int)$id, array(), function() use ($sql) {
		return db_query($sql, 'could not update warranty claim status') ? true : false;
	}) ? true : false;
}

/**
 * Get a single warranty claim by id.
 *
 * @param int $id Claim id
 * @return array|false Claim row with joins or false
 */
function get_warranty_claim($id)
{
	$sql = "SELECT wc.*,
		sm.description AS item_description,
		dm.name AS customer_name,
		sn.serial_no,
		sb.batch_no,
		rsn.serial_no AS replacement_serial_no,
		CONCAT(u.real_name) AS assigned_to_name,
		CONCAT(uc.real_name) AS created_by_name
		FROM " . TB_PREF . "warranty_claims wc
		LEFT JOIN " . TB_PREF . "stock_master sm ON wc.stock_id = sm.stock_id
		LEFT JOIN " . TB_PREF . "debtors_master dm ON wc.customer_id = dm.debtor_no
		LEFT JOIN " . TB_PREF . "serial_numbers sn ON wc.serial_id = sn.id
		LEFT JOIN " . TB_PREF . "stock_batches sb ON wc.batch_id = sb.id
		LEFT JOIN " . TB_PREF . "serial_numbers rsn ON wc.replacement_serial_id = rsn.id
		LEFT JOIN " . TB_PREF . "users u ON wc.assigned_to = u.id
		LEFT JOIN " . TB_PREF . "users uc ON wc.created_by = uc.id
		WHERE wc.id=" . (int)$id;
	$result = db_query($sql, 'could not get warranty claim');
	return db_fetch($result);
}

/**
 * Get warranty claims list with filters and pagination.
 *
 * @param string $stock_id      Filter by item code
 * @param int    $customer_id   Filter by customer
 * @param string $status        Filter by status
 * @param string $date_from     Filter from date
 * @param string $date_to       Filter to date
 * @param int    $limit         Rows per page (0 = all)
 * @param int    $offset        Pagination offset
 * @param string $serial_no     Filter by printed serial number
 * @return resource DB result set
 */
function get_warranty_claims($stock_id = '', $customer_id = 0, $status = '',
	$date_from = '', $date_to = '', $limit = 0, $offset = 0, $serial_no = '')
{
	$sql = "SELECT wc.*, sm.description AS item_description,
		dm.name AS customer_name,
		sn.serial_no, sb.batch_no,
		CONCAT(u.real_name) AS assigned_to_name
		FROM " . TB_PREF . "warranty_claims wc
		LEFT JOIN " . TB_PREF . "stock_master sm ON wc.stock_id = sm.stock_id
		LEFT JOIN " . TB_PREF . "debtors_master dm ON wc.customer_id = dm.debtor_no
		LEFT JOIN " . TB_PREF . "serial_numbers sn ON wc.serial_id = sn.id
		LEFT JOIN " . TB_PREF . "stock_batches sb ON wc.batch_id = sb.id
		LEFT JOIN " . TB_PREF . "users u ON wc.assigned_to = u.id
		WHERE 1=1";

	if ($stock_id != '')
		$sql .= " AND wc.stock_id=" . db_escape($stock_id);
	if ($customer_id > 0)
		$sql .= " AND wc.customer_id=" . (int)$customer_id;
	if ($status != '')
		$sql .= " AND wc.status=" . db_escape($status);
	if ($date_from != '')
		$sql .= " AND wc.claim_date >= " . db_escape(date2sql($date_from));
	if ($date_to != '')
		$sql .= " AND wc.claim_date <= " . db_escape(date2sql($date_to));
	if ($serial_no != '')
		$sql .= " AND sn.serial_no=" . db_escape($serial_no);

	$sql .= " ORDER BY wc.id DESC";

	if ($limit > 0)
		$sql .= " LIMIT " . (int)$offset . "," . (int)$limit;

	return db_query($sql, 'could not get warranty claims');
}

/**
 * Count warranty claims matching filters.
 *
 * @param string $stock_id    Filter by item
 * @param int    $customer_id Filter by customer
 * @param string $status      Filter by status
 * @return int Count
 */
function count_warranty_claims($stock_id = '', $customer_id = 0, $status = '')
{
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "warranty_claims WHERE 1=1";
	if ($stock_id != '')
		$sql .= " AND stock_id=" . db_escape($stock_id);
	if ($customer_id > 0)
		$sql .= " AND customer_id=" . (int)$customer_id;
	if ($status != '')
		$sql .= " AND status=" . db_escape($status);
	$result = db_query($sql, 'could not count warranty claims');
	$row = db_fetch_row($result);
	return (int)$row[0];
}

/**
 * Get warranty claim status summary counts.
 *
 * @return array Associative array of status => count
 */
function get_warranty_claim_summary()
{
	$sql = "SELECT status, COUNT(*) AS cnt FROM " . TB_PREF . "warranty_claims GROUP BY status";
	$result = db_query($sql, 'could not get warranty claim summary');
	$summary = array();
	while ($row = db_fetch($result))
		$summary[$row['status']] = (int)$row['cnt'];
	return $summary;
}

/**
 * Check if a warranty claim can be deleted (only open claims with no parts).
 *
 * @param int $id Claim id
 * @return bool|string True if deletable, error message if not
 */
function can_delete_warranty_claim($id)
{
	$claim = get_warranty_claim($id);
	if (!$claim)
		return _('Warranty claim not found.');

	if ($claim['status'] !== 'open' && $claim['status'] !== 'acknowledged')
		return _('Only open or acknowledged claims can be deleted.');

	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "warranty_claim_parts WHERE claim_id=" . (int)$id;
	$result = db_query($sql, 'could not check warranty claim parts');
	$row = db_fetch_row($result);
	if ($row[0] > 0)
		return _('Cannot delete a claim that has repair parts recorded.');

	return true;
}

/**
 * Delete a warranty claim and its parts.
 *
 * @param int $id Claim id
 */
function delete_warranty_claim($id)
{
		// Refused (and the parts removal rolled back) while the claim retains a Dimension reference.
	return quality_dimension_remove_with_children('warranty_claims', $id,
		"DELETE FROM " . TB_PREF . "warranty_claim_parts WHERE claim_id=" . (int)$id,
		"DELETE FROM " . TB_PREF . "warranty_claims WHERE id=" . (int)$id);
}

/**
 * Check whether the warranty of a serial number covers a date. Both the first and the last day are covered.
 *
 * @param int    $serial_id Serial number id
 * @param string $date      Date in user format, today when empty
 * @return array valid, warranty_start and warranty_end in user format or null, days_remaining until the end or null, and
 *               not_started when the date is before the first day
 */
function check_warranty_validity($serial_id, $date = '')
{
	$row = db_fetch(db_query("SELECT warranty_start, warranty_end FROM " . TB_PREF . "serial_numbers WHERE id=" . (int)$serial_id,
		'could not check warranty'));
	$answer = array('valid' => false, 'warranty_start' => null, 'warranty_end' => null, 'days_remaining' => null, 'not_started' => false);
	if (!$row || !$row['warranty_end'])
		return $answer;

	$day = date2sql($date === '' ? Today() : $date);
	$answer['warranty_start'] = $row['warranty_start'] ? sql2date($row['warranty_start']) : null;
	$answer['warranty_end'] = sql2date($row['warranty_end']);
	$answer['days_remaining'] = (int)(new DateTime($day))->diff(new DateTime($row['warranty_end']))->format('%r%a');
	$answer['not_started'] = $row['warranty_start'] && $day < $row['warranty_start'];
	$answer['valid'] = !$answer['not_started'] && $answer['days_remaining'] >= 0;
	return $answer;
}

/**
 * Get customer's delivered serials for warranty claim selection.
 *
 * Returns serials where customer_id matches and status is 'delivered'.
 *
 * @param int    $customer_id Customer debtor_no
 * @param string $stock_id    Optional item filter
 * @return resource DB result
 */
function get_customer_delivered_serials($customer_id, $stock_id = '')
{
	$sql = "SELECT sn.id, sn.serial_no, sn.stock_id, sm.description,
		sn.warranty_end, sn.warranty_start, sn.warranty_type
		FROM " . TB_PREF . "serial_numbers sn
		LEFT JOIN " . TB_PREF . "stock_master sm ON sn.stock_id = sm.stock_id
		WHERE sn.customer_id=" . (int)$customer_id
		. " AND sn.status IN ('delivered', 'in_repair', 'returned')";
	if ($stock_id != '')
		$sql .= " AND sn.stock_id=" . db_escape($stock_id);
	$sql .= " ORDER BY sn.serial_no";
	return db_query($sql, 'could not get customer delivered serials');
}

// =====================================================================
// WARRANTY CLAIM PARTS
// =====================================================================

/**
 * Add a part used in warranty repair.
 *
 * @param int    $claim_id  Claim id
 * @param string $stock_id  Part item code
 * @param float  $quantity  Quantity used
 * @param float  $unit_cost Unit cost
 * @param int    $serial_id Part serial id (nullable)
 * @return int Inserted part id
 */
function add_warranty_claim_part($claim_id, $stock_id, $quantity, $unit_cost, $serial_id = null)
{
	$sql = "INSERT INTO " . TB_PREF . "warranty_claim_parts (
		claim_id, stock_id, quantity, unit_cost, serial_id
	) VALUES ("
		. (int)$claim_id . ","
		. db_escape($stock_id) . ","
		. db_escape($quantity) . ","
		. db_escape($unit_cost) . ","
		. ($serial_id ? (int)$serial_id : 'NULL')
		. ")";
	db_query($sql, 'could not add warranty claim part');
	return db_insert_id();
}

/**
 * Delete a warranty claim part.
 *
 * @param int $id Part record id
 */
function delete_warranty_claim_part($id)
{
	$sql = "DELETE FROM " . TB_PREF . "warranty_claim_parts WHERE id=" . (int)$id;
	db_query($sql, 'could not delete warranty claim part');
}

/**
 * Get all parts for a warranty claim.
 *
 * @param int $claim_id Claim id
 * @return resource DB result
 */
function get_warranty_claim_parts($claim_id)
{
	$sql = "SELECT wcp.*, sm.description AS part_description,
		sn.serial_no AS part_serial_no
		FROM " . TB_PREF . "warranty_claim_parts wcp
		LEFT JOIN " . TB_PREF . "stock_master sm ON wcp.stock_id = sm.stock_id
		LEFT JOIN " . TB_PREF . "serial_numbers sn ON wcp.serial_id = sn.id
		WHERE wcp.claim_id=" . (int)$claim_id
		. " ORDER BY wcp.id";
	return db_query($sql, 'could not get warranty claim parts');
}

/**
 * Get total repair cost for a warranty claim (sum of parts cost).
 *
 * @param int $claim_id Claim id
 * @return float Total cost
 */
function get_warranty_claim_parts_cost($claim_id)
{
	$sql = "SELECT COALESCE(SUM(quantity * unit_cost), 0) FROM "
		. TB_PREF . "warranty_claim_parts WHERE claim_id=" . (int)$claim_id;
	$result = db_query($sql, 'could not get warranty claim parts cost');
	$row = db_fetch_row($result);
	return (float)$row[0];
}

/**
 * Update the repair_cost on a warranty claim from its parts.
 *
 * @param int $claim_id Claim id
 */
function recalculate_warranty_claim_cost($claim_id)
{
	$cost = get_warranty_claim_parts_cost($claim_id);
	$sql = "UPDATE " . TB_PREF . "warranty_claims SET repair_cost=" . db_escape($cost)
		. " WHERE id=" . (int)$claim_id;
		return quality_dimension_write('warranty_claims', (int)$claim_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update warranty claim cost') ? true : false;
	}) ? true : false;
}

// =====================================================================
// RECALL CAMPAIGN STATUS / TYPE HELPERS
// =====================================================================

/**
 * Get valid recall campaign statuses.
 *
 * @return array
 */
function get_recall_campaign_statuses()
{
	return array(
		'draft'       => _('Draft'),
		'active'      => _('Active'),
		'in_progress' => _('In Progress'),
		'completed'   => _('Completed'),
		'cancelled'   => _('Cancelled'),
	);
}

/**
 * Get allowed status transitions for a recall campaign status.
 *
 * @param string $status Current campaign status
 * @return array List of allowed target status codes
 */
function get_recall_campaign_status_transitions($status)
{
	$transitions = array(
		'draft'       => array('active', 'in_progress', 'cancelled'),
		'active'      => array('in_progress', 'cancelled'),
		'in_progress' => array('completed', 'cancelled'),
		'completed'   => array(),
		'cancelled'   => array(),
	);
	return isset($transitions[$status]) ? $transitions[$status] : array();
}

/**
 * Check whether a recall campaign can move to a target status.
 *
 * @param int    $id     Campaign id
 * @param string $status Target status code
 * @return bool|string True when allowed, otherwise translated error text
 */
function can_update_recall_campaign_status($id, $status)
{
	$statuses = get_recall_campaign_statuses();
	if (!isset($statuses[$status]))
		return _('Invalid recall campaign status.');

	$campaign = get_recall_campaign($id);
	if (!$campaign)
		return _('Recall campaign not found.');

	if ($campaign['status'] === $status)
		return true;

	$allowed = get_recall_campaign_status_transitions($campaign['status']);
	if (!in_array($status, $allowed))
		return sprintf(_('Cannot change recall campaign status from %s to %s.'),
			get_recall_campaign_status_label($campaign['status']),
			get_recall_campaign_status_label($status));

	if (in_array($status, array('completed', 'cancelled'))) {
		$summary = get_recall_item_status_summary($id);
		$undecided = 0;
		foreach (recall_undecided_statuses() as $item_status)
			$undecided += isset($summary[$item_status]) ? $summary[$item_status] : 0;
		if ($undecided)
			return sprintf(_('Items without an approved outcome: %d. Open the campaign and request their outcomes first.'), $undecided);
		if (!$summary && $status === 'completed')
			return _('This recall has no items. Execute it first, or cancel it.');
	}

	return true;
}

/**
 * Check whether a recall campaign is eligible for execution.
 *
 * @param int $id Campaign id
 * @return bool|string True when executable, otherwise translated error text
 */
function can_execute_recall_campaign($id)
{
	$campaign = get_recall_campaign($id);
	if (!$campaign)
		return _('Recall campaign not found.');
	// A campaign moved on by hand without execution has no items yet and can still be executed.
	if (!in_array($campaign['status'], array('draft', 'active'))
		&& !($campaign['status'] === 'in_progress' && !get_recall_item_status_summary($id)))
		return _('Only draft or active recall campaigns can be executed.');
	return true;
}

/**
 * Get display label for a recall campaign status.
 *
 * @param string $status Status code
 * @return string
 */
function get_recall_campaign_status_label($status)
{
	$statuses = get_recall_campaign_statuses();
	return isset($statuses[$status]) ? $statuses[$status] : $status;
}

/**
 * Get CSS color for recall campaign status.
 *
 * @param string $status Status code
 * @return string
 */
function get_recall_campaign_status_color($status)
{
	$colors = array(
		'draft'       => '#6c757d',
		'active'      => '#dc3545',
		'in_progress' => '#fd7e14',
		'completed'   => '#28a745',
		'cancelled'   => '#343a40',
	);
	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Get valid recall types.
 *
 * @return array
 */
function get_recall_types()
{
	return array(
		'voluntary'         => _('Voluntary'),
		'mandatory'         => _('Mandatory'),
		'market_withdrawal' => _('Market Withdrawal'),
	);
}

/**
 * Get valid recall severity levels.
 *
 * @return array
 */
function get_recall_severity_levels()
{
	return array(
		'critical' => _('Critical'),
		'high'     => _('High'),
		'medium'   => _('Medium'),
		'low'      => _('Low'),
	);
}

/**
 * Get CSS color for recall severity.
 *
 * @param string $severity
 * @return string
 */
function get_recall_severity_color($severity)
{
	$colors = array(
		'critical' => '#dc3545',
		'high'     => '#fd7e14',
		'medium'   => '#ffc107',
		'low'      => '#28a745',
	);
	return isset($colors[$severity]) ? $colors[$severity] : '#6c757d';
}

/**
 * Get valid recall item statuses.
 *
 * @return array
 */
function get_recall_item_statuses()
{
	return array(
		'identified'  => _('Identified'),
		'notified'    => _('Notified'),
		'returned'    => _('Returned'),
		'repaired'    => _('Repaired'),
		'replaced'    => _('Replaced'),
		'refunded'    => _('Refunded'),
		'unreachable' => _('Unreachable'),
		'released'    => _('Released'),
		'scrapped'    => _('Scrapped'),
		'supplier_return' => _('Return to supplier'),
	);
}

/**
 * Item statuses that still wait for an outcome. Every other status is an approved outcome.
 *
 * @return string[]
 */
function recall_undecided_statuses()
{
	return array('identified', 'notified', 'returned');
}

/**
 * Get allowed status transitions for a recall item status. Outcomes are not among them: they need an
 * approved request (Notrinos\Inventory\RecallOutcomes).
 *
 * @param string $status Current item status
 * @return array List of allowed target status codes
 */
function get_recall_item_status_transitions($status)
{
	$transitions = array(
		'identified'  => array('notified'),
		'notified'    => array('returned'),
		'returned'    => array(),
		'repaired'    => array(),
		'replaced'    => array(),
		'refunded'    => array(),
		'unreachable' => array(),
		'released'    => array(),
		'scrapped'    => array(),
		'supplier_return' => array(),
	);
	return isset($transitions[$status]) ? $transitions[$status] : array();
}

/**
 * Get a single recall item.
 *
 * @param int $id Recall item id
 * @return array|false
 */
function get_recall_item($id)
{
	$sql = "SELECT * FROM " . TB_PREF . "recall_items WHERE id=" . (int)$id;
	$result = db_query($sql, 'could not get recall item');
	return db_fetch($result);
}

/**
 * Check whether a recall item can move to a target status.
 *
 * @param int    $id          Recall item id
 * @param string $status      Target status code
 * @param int    $campaign_id Optional campaign id ownership check
 * @return bool|string True when allowed, otherwise translated error text
 */
function can_update_recall_item_status($id, $status, $campaign_id = 0)
{
	$statuses = get_recall_item_statuses();
	if (!isset($statuses[$status]))
		return _('Invalid recall item status.');

	$item = get_recall_item($id);
	if (!$item)
		return _('Recall item not found.');

	if ($campaign_id && (int)$item['recall_id'] !== (int)$campaign_id)
		return _('Recall item does not belong to this campaign.');

	$campaign = get_recall_campaign($item['recall_id']);
	if (!$campaign)
		return _('Recall campaign not found.');
	if (in_array($campaign['status'], array('completed', 'cancelled')))
		return _('Recall items cannot be updated after the campaign is completed or cancelled.');

	if ($item['status'] === $status)
		return true;

	if ($status === 'notified' && !$item['customer_id'])
		return _('This item has no customer to notify.');

	if (!in_array($status, recall_undecided_statuses()))
		return _('Request this outcome on the campaign. It takes effect after approval.');

	$allowed = get_recall_item_status_transitions($item['status']);
	if (!in_array($status, $allowed))
		return sprintf(_('Cannot change recall item status from %s to %s.'),
			get_recall_item_status_label($item['status']),
			get_recall_item_status_label($status));

	return true;
}

/**
 * Get display label for a recall item status.
 *
 * @param string $status Status code
 * @return string
 */
function get_recall_item_status_label($status)
{
	$statuses = get_recall_item_statuses();
	return isset($statuses[$status]) ? $statuses[$status] : $status;
}

/**
 * Get CSS color for recall item status.
 *
 * @param string $status
 * @return string
 */
function get_recall_item_status_color($status)
{
	$colors = array(
		'identified'  => '#6c757d',
		'notified'    => '#17a2b8',
		'returned'    => '#ffc107',
		'repaired'    => '#28a745',
		'replaced'    => '#28a745',
		'refunded'    => '#28a745',
		'unreachable' => '#dc3545',
		'released'    => '#28a745',
		'scrapped'    => '#343a40',
		'supplier_return' => '#6610f2',
	);
	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

// =====================================================================
// RECALL CAMPAIGN CRUD
// =====================================================================

/**
 * Generate the next recall campaign reference number.
 *
 * Format: RC-{YYYY}-{5-digit-sequence}
 *
 * @return string
 */
function get_next_recall_campaign_reference()
{
	$year = date('Y');
	$sql = "SELECT reference FROM " . TB_PREF . "recall_campaigns
		WHERE reference LIKE " . db_escape('RC-' . $year . '-%')
		. " ORDER BY id DESC LIMIT 1";
	$result = db_query($sql, 'could not get last recall reference');
	$row = db_fetch_row($result);
	if ($row) {
		$parts = explode('-', $row[0]);
		$seq = (int)end($parts) + 1;
	} else {
		$seq = 1;
	}
	return 'RC-' . $year . '-' . str_pad($seq, 5, '0', STR_PAD_LEFT);
}

/**
 * Normalize and validate a comma-separated recall batch id list.
 *
 * @param string $batch_ids User-entered CSV list
 * @return array Tuple of normalized CSV string and error text
 */
function normalize_recall_batch_id_list($batch_ids)
{
	$batch_ids = trim((string)$batch_ids);
	if ($batch_ids === '')
		return array('', '');

	$normalized = array();
	$parts = explode(',', $batch_ids);
	foreach ($parts as $part) {
		$part = trim($part);
		if ($part === '')
			continue;
		if (!ctype_digit($part) || (int)$part <= 0)
			return array('', _('Affected Batch IDs must be a comma-separated list of positive numbers.'));
		$normalized[(int)$part] = (string)(int)$part;
	}

	return array(implode(',', $normalized), '');
}

/**
 * Check that the scope of a recall fits its item: known lots of that item, and serial numbers only for an item that has them.
 *
 * @param string $stock_id    Affected item code
 * @param string $batch_ids   Normalized comma-separated lot ids
 * @param string $serial_from Serial range start
 * @return string Reason to refuse, or ''
 */
function get_recall_scope_error($stock_id, $batch_ids, $serial_from)
{
	$item = db_fetch(db_query("SELECT track_by FROM ".TB_PREF."stock_master WHERE stock_id=".db_escape($stock_id), 'could not read recalled item'));
	if (!$item)
		return _('Please select an affected item.');
	if ((string)$serial_from !== '' && !in_array($item['track_by'], array('serial', 'serial_batch'), true))
		return sprintf(_('Item %s has no serial numbers. Leave the serial range empty.'), $stock_id);
	if ((string)$batch_ids === '')
		return '';
	$ids = array_map('intval', explode(',', $batch_ids));
	$known = array();
	$rows = db_query("SELECT id FROM ".TB_PREF."stock_batches WHERE stock_id=".db_escape($stock_id)." AND id IN (".implode(',', $ids).")",
		'could not check recalled lots');
	while ($row = db_fetch($rows))
		$known[] = (int)$row['id'];
	$unknown = array_diff($ids, $known);
	return $unknown ? sprintf(_('These batch IDs do not exist for item %s: %s.'), $stock_id, implode(', ', $unknown)) : '';
}

/**
 * Add a new recall campaign.
 *
 * @param string $reference         Campaign reference
 * @param string $title             Campaign title
 * @param string $description       Description of the recall
 * @param string $stock_id          Affected item code
 * @param string $recall_type       Type code (voluntary/mandatory/market_withdrawal)
 * @param string $severity          Severity code (critical/high/medium/low)
 * @param string $start_date        Start date
 * @param string $end_date          End date (nullable)
 * @param string $affected_batch_ids     CSV batch IDs
 * @param string $affected_serial_from   Serial range start
 * @param string $affected_serial_to     Serial range end
 * @param string $affected_date_from     Manufacturing date from
 * @param string $affected_date_to       Manufacturing date to
 * @param string $regulatory_reference   Regulatory reference
 * @param string $resolution             Resolution approach
 * @param string $notes                  Notes
 * @return int Inserted campaign id
 */
function add_recall_campaign($reference, $title, $description, $stock_id,
	$recall_type, $severity, $start_date, $end_date = null,
	$affected_batch_ids = null, $affected_serial_from = null, $affected_serial_to = null,
	$affected_date_from = null, $affected_date_to = null,
	$regulatory_reference = null, $resolution = null, $notes = null)
{
	$sql = "INSERT INTO " . TB_PREF . "recall_campaigns (
		reference, title, description, stock_id, recall_type, severity,
		status, start_date, end_date, affected_batch_ids,
		affected_serial_from, affected_serial_to,
		affected_date_from, affected_date_to,
		regulatory_reference, resolution, notes, created_by, created_at
	) VALUES ("
		. db_escape($reference) . ","
		. db_escape($title) . ","
		. db_escape($description) . ","
		. db_escape($stock_id) . ","
		. db_escape($recall_type) . ","
		. db_escape($severity) . ","
		. "'draft',"
		. db_escape(date2sql($start_date)) . ","
		. ($end_date ? db_escape(date2sql($end_date)) : 'NULL') . ","
		. db_escape($affected_batch_ids) . ","
		. db_escape($affected_serial_from) . ","
		. db_escape($affected_serial_to) . ","
		. ($affected_date_from ? db_escape(date2sql($affected_date_from)) : 'NULL') . ","
		. ($affected_date_to ? db_escape(date2sql($affected_date_to)) : 'NULL') . ","
		. db_escape($regulatory_reference) . ","
		. db_escape($resolution) . ","
		. db_escape($notes) . ","
		. (int)$_SESSION['wa_current_user']->user . ","
		. "NOW()"
		. ")";
		return quality_dimension_write('recall_campaigns', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'could not add recall campaign') ? db_insert_id() : false;
	});
}

/**
 * Update a recall campaign.
 *
 * @param int    $id                     Campaign id
 * @param string $title                  Title
 * @param string $description            Description
 * @param string $stock_id               Item code
 * @param string $recall_type            Type
 * @param string $severity               Severity
 * @param string $start_date             Start date
 * @param string $end_date               End date (nullable)
 * @param string $affected_batch_ids     CSV batch IDs
 * @param string $affected_serial_from   Serial range start
 * @param string $affected_serial_to     Serial range end
 * @param string $affected_date_from     Mfg date from
 * @param string $affected_date_to       Mfg date to
 * @param string $regulatory_reference   Regulatory ref
 * @param string $resolution             Resolution approach
 * @param string $notes                  Notes
 */
function update_recall_campaign($id, $title, $description, $stock_id,
	$recall_type, $severity, $start_date, $end_date = null,
	$affected_batch_ids = null, $affected_serial_from = null, $affected_serial_to = null,
	$affected_date_from = null, $affected_date_to = null,
	$regulatory_reference = null, $resolution = null, $notes = null)
{
	$sql = "UPDATE " . TB_PREF . "recall_campaigns SET "
		. "title=" . db_escape($title) . ","
		. "description=" . db_escape($description) . ","
		. "stock_id=" . db_escape($stock_id) . ","
		. "recall_type=" . db_escape($recall_type) . ","
		. "severity=" . db_escape($severity) . ","
		. "start_date=" . db_escape(date2sql($start_date)) . ","
		. "end_date=" . ($end_date ? db_escape(date2sql($end_date)) : 'NULL') . ","
		. "affected_batch_ids=" . db_escape($affected_batch_ids) . ","
		. "affected_serial_from=" . db_escape($affected_serial_from) . ","
		. "affected_serial_to=" . db_escape($affected_serial_to) . ","
		. "affected_date_from=" . ($affected_date_from ? db_escape(date2sql($affected_date_from)) : 'NULL') . ","
		. "affected_date_to=" . ($affected_date_to ? db_escape(date2sql($affected_date_to)) : 'NULL') . ","
		. "regulatory_reference=" . db_escape($regulatory_reference) . ","
		. "resolution=" . db_escape($resolution) . ","
		. "notes=" . db_escape($notes)
		. " WHERE id=" . (int)$id;
		return quality_dimension_write('recall_campaigns', (int)$id, array(), function() use ($sql) {
		return db_query($sql, 'could not update recall campaign') ? true : false;
	}) ? true : false;
}

/**
 * Update recall campaign status.
 *
 * @param int    $id     Campaign id
 * @param string $status New status code
 */
function update_recall_campaign_status($id, $status)
{
	if (!begin_transaction())
		return _('Could not change the recall campaign status.');
	// Outcomes and execution lock the same row, so no item can change while the campaign closes.
	db_query("SELECT id FROM ".TB_PREF."recall_campaigns WHERE id=".(int)$id." FOR UPDATE", 'could not lock recall campaign');
	if (in_array($status, array('completed', 'cancelled'))) {
		if (\Notrinos\Inventory\RecallOutcomes::addMissingSiteItems($id)) {
			update_recall_campaign_totals($id);
			commit_transaction();
			return _('Stock of a recalled lot is still on site. It was added to the affected items and needs an outcome first.');
		}
	}
	$can = can_update_recall_campaign_status($id, $status);
	if ($can !== true) {
		cancel_transaction();
		return $can;
	}

	$sql = "UPDATE " . TB_PREF . "recall_campaigns SET status=" . db_escape($status)
		. " WHERE id=" . (int)$id;
		// Callers treat anything but true as the refusal message to display.
	if (!quality_dimension_write('recall_campaigns', (int)$id, array(), function() use ($sql) {
		return db_query($sql, 'could not update recall campaign status') ? true : false;
	})) {
		cancel_transaction();
		return _('The recall campaign status could not be changed: its retained tracking metadata could not be certified.');
	}
	if (commit_transaction())
		return true;
	cancel_transaction();
	return _('Could not change the recall campaign status.');
}

/**
 * Get a single recall campaign.
 *
 * @param int $id Campaign id
 * @return array|false
 */
function get_recall_campaign($id)
{
	$sql = "SELECT rc.*,
		sm.description AS item_description,
		CONCAT(u.real_name) AS created_by_name
		FROM " . TB_PREF . "recall_campaigns rc
		LEFT JOIN " . TB_PREF . "stock_master sm ON rc.stock_id = sm.stock_id
		LEFT JOIN " . TB_PREF . "users u ON rc.created_by = u.id
		WHERE rc.id=" . (int)$id;
	$result = db_query($sql, 'could not get recall campaign');
	return db_fetch($result);
}

/**
 * Get recall campaigns list with filters.
 *
 * @param string $stock_id Filter by item
 * @param string $status   Filter by status
 * @param int    $limit    Limit (0=all)
 * @param int    $offset   Offset
 * @return resource DB result
 */
function get_recall_campaigns($stock_id = '', $status = '', $limit = 0, $offset = 0)
{
	$sql = "SELECT rc.*, sm.description AS item_description
		FROM " . TB_PREF . "recall_campaigns rc
		LEFT JOIN " . TB_PREF . "stock_master sm ON rc.stock_id = sm.stock_id
		WHERE 1=1";
	if ($stock_id != '')
		$sql .= " AND rc.stock_id=" . db_escape($stock_id);
	if ($status != '')
		$sql .= " AND rc.status=" . db_escape($status);
	$sql .= " ORDER BY rc.id DESC";
	if ($limit > 0)
		$sql .= " LIMIT " . (int)$offset . "," . (int)$limit;
	return db_query($sql, 'could not get recall campaigns');
}

/**
 * Count recall campaigns matching filters.
 *
 * @param string $stock_id Filter by item
 * @param string $status   Filter by status
 * @return int
 */
function count_recall_campaigns($stock_id = '', $status = '')
{
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "recall_campaigns WHERE 1=1";
	if ($stock_id != '')
		$sql .= " AND stock_id=" . db_escape($stock_id);
	if ($status != '')
		$sql .= " AND status=" . db_escape($status);
	$result = db_query($sql, 'could not count recall campaigns');
	$row = db_fetch_row($result);
	return (int)$row[0];
}

/**
 * Check if a recall campaign can be deleted (only draft status).
 *
 * @param int $id Campaign id
 * @return bool|string True or error message
 */
function can_delete_recall_campaign($id)
{
	$campaign = get_recall_campaign($id);
	if (!$campaign)
		return _('Recall campaign not found.');
	if ($campaign['status'] !== 'draft')
		return _('Only draft recall campaigns can be deleted.');
	return true;
}

/**
 * Delete a recall campaign and all its items.
 *
 * @param int $id Campaign id
 */
function delete_recall_campaign($id)
{
		// Refused (and the items removal rolled back) while the campaign retains a Dimension reference.
	return quality_dimension_remove_with_children('recall_campaigns', $id,
		"DELETE FROM " . TB_PREF . "recall_items WHERE recall_id=" . (int)$id,
		"DELETE FROM " . TB_PREF . "recall_campaigns WHERE id=" . (int)$id);
}

/**
 * Get recall campaign status summary counts.
 *
 * @return array
 */
function get_recall_campaign_summary()
{
	$sql = "SELECT status, COUNT(*) AS cnt FROM " . TB_PREF . "recall_campaigns GROUP BY status";
	$result = db_query($sql, 'could not get recall campaign summary');
	$summary = array();
	while ($row = db_fetch($result))
		$summary[$row['status']] = (int)$row['cnt'];
	return $summary;
}

// =====================================================================
// RECALL ITEMS (affected serials/batches per campaign)
// =====================================================================

/**
 * Add a recall item (affected serial or batch).
 *
 * @param int    $recall_id   Campaign id
 * @param int    $serial_id   Serial id (nullable)
 * @param int    $batch_id    Batch id (nullable)
 * @param int    $customer_id Customer who has the item (nullable)
 * @param string $notes       Notes
 * @return int Inserted id
 */
function add_recall_item($recall_id, $serial_id = null, $batch_id = null,
	$customer_id = null, $notes = null)
{
	$sql = "INSERT INTO " . TB_PREF . "recall_items (
		recall_id, serial_id, batch_id, customer_id, status, notes
	) VALUES ("
		. (int)$recall_id . ","
		. ($serial_id ? (int)$serial_id : 'NULL') . ","
		. ($batch_id ? (int)$batch_id : 'NULL') . ","
		. ($customer_id ? (int)$customer_id : 'NULL') . ","
		. "'identified',"
		. db_escape($notes)
		. ")";
	db_query($sql, 'could not add recall item');
	return db_insert_id();
}

/**
 * Update a recall item's status.
 *
 * @param int    $id     Recall item id
 * @param string $status New status
 * @param string $notes  Optional notes
 */
function update_recall_item_status($id, $status, $notes = null)
{
	$can = can_update_recall_item_status($id, $status);
	if ($can !== true)
		return $can;

	$sets = array("status=" . db_escape($status));

	if ($status === 'notified')
		$sets[] = "notification_date=CURDATE()";
	elseif ($status === 'returned')
		$sets[] = "return_date=CURDATE()";
	elseif (in_array($status, array('repaired', 'replaced', 'refunded')))
		$sets[] = "resolution_date=CURDATE()";

	if ($notes !== null)
		$sets[] = "notes=" . db_escape($notes);

	$sql = "UPDATE " . TB_PREF . "recall_items SET " . implode(',', $sets)
		. " WHERE id=" . (int)$id;
	db_query($sql, 'could not update recall item status');
	return true;
}

/**
 * Delete a recall item.
 *
 * @param int $id Recall item id
 */
function delete_recall_item($id)
{
	$sql = "DELETE FROM " . TB_PREF . "recall_items WHERE id=" . (int)$id;
	db_query($sql, 'could not delete recall item');
}

/**
 * Get all recall items for a campaign with joins.
 *
 * @param int    $recall_id Campaign id
 * @param string $status    Filter by status (optional)
 * @return resource DB result
 */
function get_recall_items($recall_id, $status = '')
{
	$sql = "SELECT ri.*,
		sn.serial_no, sn.stock_id AS serial_stock_id, sn.status AS serial_status,
		sb.batch_no, sb.stock_id AS batch_stock_id,
		dm.name AS customer_name
		FROM " . TB_PREF . "recall_items ri
		LEFT JOIN " . TB_PREF . "serial_numbers sn ON ri.serial_id = sn.id
		LEFT JOIN " . TB_PREF . "stock_batches sb ON ri.batch_id = sb.id
		LEFT JOIN " . TB_PREF . "debtors_master dm ON ri.customer_id = dm.debtor_no
		WHERE ri.recall_id=" . (int)$recall_id;
	if ($status != '')
		$sql .= " AND ri.status=" . db_escape($status);
	$sql .= " ORDER BY ri.id";
	return db_query($sql, 'could not get recall items');
}

/**
 * Count recall items by status for a campaign.
 *
 * @param int $recall_id Campaign id
 * @return array Associative status => count
 */
function get_recall_item_status_summary($recall_id)
{
	$sql = "SELECT status, COUNT(*) AS cnt FROM " . TB_PREF . "recall_items
		WHERE recall_id=" . (int)$recall_id . " GROUP BY status";
	$result = db_query($sql, 'could not get recall item status summary');
	$summary = array();
	while ($row = db_fetch($result))
		$summary[$row['status']] = (int)$row['cnt'];
	return $summary;
}

/**
 * What executing a campaign would recall now, and what its dates cannot decide.
 *
 * @param int $campaign_id Recall campaign id
 * @return array serials and batches that match, undated_serials and undated_batches left out because they have no manufacturing
 *               date, error when the scope does not fit the item, and signature of the matching goods
 */
function preview_recall_campaign($campaign_id)
{
	$campaign = get_recall_campaign($campaign_id);
	$preview = array('serials' => identify_recall_affected_serials($campaign_id), 'batches' => identify_recall_affected_batches($campaign_id),
		'undated_serials' => 0, 'undated_batches' => 0,
		'error' => $campaign ? get_recall_scope_error($campaign['stock_id'], $campaign['affected_batch_ids'], $campaign['affected_serial_from']) : '');
	if ($campaign && ($campaign['affected_date_from'] || $campaign['affected_date_to'])) {
		$preview['undated_serials'] = count(identify_recall_affected_serials($campaign_id, true));
		$preview['undated_batches'] = count(identify_recall_affected_batches($campaign_id, true));
	}
	$preview['signature'] = md5(json_encode(array(array_map('intval', array_column($preview['serials'], 'id')),
		array_map('intval', array_column($preview['batches'], 'id')))));
	return $preview;
}

/**
 * Identify affected serial numbers for a recall campaign.
 *
 * Searches by: serial range, batch association, manufacturing date range.
 * Returns list of serial ids that match the criteria.
 *
 * @param int  $campaign_id Recall campaign id
 * @param bool $undated     Find those that only lack a manufacturing date instead
 * @return array Array of serial rows with id, serial_no, status, customer_id, etc.
 */
function identify_recall_affected_serials($campaign_id, $undated = false)
{
	$campaign = get_recall_campaign($campaign_id);
	if (!$campaign)
		return array();

	$conditions = array("sn.stock_id=" . db_escape($campaign['stock_id']));

	// Serial range filter
	if ($campaign['affected_serial_from'] && $campaign['affected_serial_to']) {
		$conditions[] = "sn.serial_no >= " . db_escape($campaign['affected_serial_from']);
		$conditions[] = "sn.serial_no <= " . db_escape($campaign['affected_serial_to']);
	}

	// Batch filter
	if ($campaign['affected_batch_ids']) {
		$batch_ids = array_map('intval', explode(',', $campaign['affected_batch_ids']));
		if (!empty($batch_ids))
			$conditions[] = "sn.batch_id IN (" . implode(',', $batch_ids) . ")";
	}

	// Manufacturing date range filter. A serial number without its own date has the one of its lot.
	$made = "COALESCE(sn.manufacturing_date, sb.manufacturing_date)";
	if ($undated)
		$conditions[] = $made . " IS NULL";
	else {
		if ($campaign['affected_date_from'])
			$conditions[] = $made . " >= " . db_escape($campaign['affected_date_from']);
		if ($campaign['affected_date_to'])
			$conditions[] = $made . " <= " . db_escape($campaign['affected_date_to']);
	}

	$sql = "SELECT sn.id, sn.serial_no, sn.stock_id, sn.status, sn.loc_code,
		sn.customer_id, sn.batch_id, sn.manufacturing_date,
		dm.name AS customer_name
		FROM " . TB_PREF . "serial_numbers sn
		LEFT JOIN " . TB_PREF . "debtors_master dm ON sn.customer_id = dm.debtor_no
		LEFT JOIN " . TB_PREF . "stock_batches sb ON sb.id = sn.batch_id
		WHERE " . implode(' AND ', $conditions)
		. " AND sn.status NOT IN ('scrapped')
		ORDER BY sn.serial_no FOR UPDATE";

	$result = db_query($sql, 'could not identify recall affected serials');
	$serials = array();
	while ($row = db_fetch($result))
		$serials[] = $row;
	return $serials;
}

/**
 * Identify affected batches for a recall campaign.
 *
 * @param int  $campaign_id
 * @param bool $undated     Find those that only lack a manufacturing date instead
 * @return array Array of batch rows
 */
function identify_recall_affected_batches($campaign_id, $undated = false)
{
	$campaign = get_recall_campaign($campaign_id);
	if (!$campaign)
		return array();

	// A serial range does not recall unrelated lots of the same product.
	if ($campaign['affected_serial_from'] || $campaign['affected_serial_to'])
		return array();

	$conditions = array("sb.stock_id=" . db_escape($campaign['stock_id']));

	if ($campaign['affected_batch_ids']) {
		$batch_ids = array_map('intval', explode(',', $campaign['affected_batch_ids']));
		if (!empty($batch_ids))
			$conditions[] = "sb.id IN (" . implode(',', $batch_ids) . ")";
	}

	if ($undated)
		$conditions[] = "sb.manufacturing_date IS NULL";
	else {
		if ($campaign['affected_date_from'])
			$conditions[] = "sb.manufacturing_date >= " . db_escape($campaign['affected_date_from']);
		if ($campaign['affected_date_to'])
			$conditions[] = "sb.manufacturing_date <= " . db_escape($campaign['affected_date_to']);
	}

	$sql = "SELECT sb.id, sb.batch_no, sb.stock_id, sb.status,
		sb.initial_qty, sb.manufacturing_date, sb.expiry_date
		FROM " . TB_PREF . "stock_batches sb
		WHERE " . implode(' AND ', $conditions)
		. " AND sb.status NOT IN ('scrapped', 'consumed')
		ORDER BY sb.batch_no FOR UPDATE";

	$result = db_query($sql, 'could not identify recall affected batches');
	$batches = array();
	while ($row = db_fetch($result))
		$batches[] = $row;
	return $batches;
}

/**
 * Execute recall: identify all affected items, add them to recall_items, quarantine in-stock serials.
 *
 * @param int         $campaign_id
 * @param string|null $signature   Signature of the preview that the user confirmed, null without a preview
 * @return array ['serials_added' => int, 'serials_quarantined' => int, 'batches_added' => int], with 'error' when nothing was changed
 */
function execute_recall_campaign($campaign_id, $signature = null)
{
	$result = array('serials_added' => 0, 'serials_quarantined' => 0, 'batches_added' => 0);
	$covered_batch_ids = array();

	if (!begin_transaction())
		return array_merge($result, array('error' => _('Could not start recall.')));
	db_query("SELECT id FROM ".TB_PREF."recall_campaigns WHERE id=".(int)$campaign_id." FOR UPDATE", 'could not lock recall');
	$can = can_execute_recall_campaign($campaign_id);
	if ($can !== true) {
		cancel_transaction();
		return array_merge($result, array('error' => $can));
	}

	require_once $GLOBALS['path_to_root'].'/inventory/warehouse/includes/db/warehouse_config_tracking_db.inc';
	require_once $GLOBALS['path_to_root'].'/inventory/includes/db/stock_batches_db.inc';
	$scope = preview_recall_campaign($campaign_id);
	$error = $scope['error'];
	if ($error === '' && !$scope['serials'] && !$scope['batches'])
		$error = _('No serial or batch numbers match the scope of this recall. Nothing was changed. Correct the scope first.');
	elseif ($error === '' && $signature !== null && $signature !== $scope['signature'])
		$error = _('The affected goods changed since the preview. Check them again.');
	if ($error !== '') {
		cancel_transaction();
		return array_merge($result, array('error' => $error));
	}

	// Find affected serials
	$serials = $scope['serials'];
	foreach ($serials as $serial) {
		if (!empty($serial['batch_id']))
			$covered_batch_ids[(int)$serial['batch_id']] = true;

		hold_recalled_bin_stock($serial['stock_id'], $serial['id'], null);
		// Check if already in recall items
		$check = "SELECT COUNT(*) FROM " . TB_PREF . "recall_items
			WHERE recall_id=" . (int)$campaign_id . " AND serial_id=" . (int)$serial['id'];
		$chk = db_query($check, 'check existing recall item');
		$row = db_fetch_row($chk);
		if ($row[0] > 0) continue;

		add_recall_item($campaign_id, $serial['id'], $serial['batch_id'],
			$serial['customer_id'], _('Auto-identified by recall campaign'));
		$result['serials_added']++;

		// Move active customer/in-stock serials into the recalled state.
		if (in_array($serial['status'], array('available', 'delivered', 'in_repair'))) {
			include_once(dirname(__FILE__) . '/serial_numbers_db.inc');
			update_serial_status($serial['id'], 'recalled', 0, 0,
				$serial['loc_code'], $serial['loc_code'], null,
				'RC-' . $campaign_id, _('Auto-quarantined by recall campaign'));
			$result['serials_quarantined']++;
		} else {
			// Record who ran the recall for units that another hold or document already keeps.
			require_once $GLOBALS['path_to_root'].'/inventory/includes/db/serial_numbers_db.inc';
			add_serial_movement($serial['id'], 0, 0, $serial['loc_code'], $serial['loc_code'], $serial['status'], $serial['status'],
				Today(), 'RC-' . $campaign_id, _('Identified by recall campaign'));
		}
	}

	// Find affected batches
	$batches = $scope['batches'];
	foreach ($batches as $batch) {
		if ($batch['status'] === 'active')
			update_batch_status($batch['id'], 'recalled');
		add_batch_movement($batch['id'], 0, 0, '', null, 0, null, 'RC-' . $campaign_id, _('Recalled by recall campaign'));
		hold_recalled_bin_stock($batch['stock_id'], null, $batch['id']);
		if (isset($covered_batch_ids[(int)$batch['id']]))
			continue;

		require_once __DIR__.'/serial_audit_db.inc';
		$recipients = array();
		foreach (trace_batch_forward_to_customers($batch['id']) as $shipment)
			$recipients[(int)$shipment['customer_id']] = true;
		// Stock on site needs its own outcome, whoever received the rest of the lot.
		if (!$recipients || round(get_batch_quantity_on_hand($batch['id']), 4) > 0)
			$recipients[0] = true;

		$existing = db_query("SELECT customer_id FROM ".TB_PREF."recall_items
			WHERE recall_id=".(int)$campaign_id." AND batch_id=".(int)$batch['id']."
			AND serial_id IS NULL FOR UPDATE", 'check existing recall batch items');
		while ($row = db_fetch_assoc($existing))
			unset($recipients[(int)$row['customer_id']]);

		foreach ($recipients as $customer_id => $unused) {
			add_recall_item($campaign_id, null, $batch['id'], $customer_id ?: null,
				_('Auto-identified batch by recall campaign'));
			$result['batches_added']++;
		}
	}

	// Update campaign totals
	$total_affected = $result['serials_added'] + $result['batches_added'];
	$sql = "UPDATE " . TB_PREF . "recall_campaigns SET total_affected_units="
		. "(SELECT COUNT(*) FROM " . TB_PREF . "recall_items WHERE recall_id=" . (int)$campaign_id . ")"
		. " WHERE id=" . (int)$campaign_id;
		quality_dimension_guard('recall_campaigns', (int)$campaign_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update recall totals') ? true : false;
	});


	// Transition to active/in_progress
	update_recall_campaign_status($campaign_id, 'in_progress');

	commit_transaction();

	return $result;
}

/**
 * Update recall campaign recovered count from recall_items.
 *
 * @param int $campaign_id
 */
function update_recall_campaign_totals($campaign_id)
{
	$resolved_statuses = "('returned','repaired','replaced','refunded','released','scrapped','supplier_return')";

	$sql = "UPDATE " . TB_PREF . "recall_campaigns SET
		total_affected_units = (SELECT COUNT(*) FROM " . TB_PREF . "recall_items WHERE recall_id=" . (int)$campaign_id . "),
		total_recovered_units = (SELECT COUNT(*) FROM " . TB_PREF . "recall_items
			WHERE recall_id=" . (int)$campaign_id . " AND status IN " . $resolved_statuses . ")
		WHERE id=" . (int)$campaign_id;
		// Item flows ignore the result: a refusal throws so the item change unwinds with it.
	quality_dimension_guard('recall_campaigns', (int)$campaign_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update recall campaign totals') ? true : false;
	});
}

// =====================================================================
// UI HELPER FUNCTIONS
// =====================================================================

/**
 * Render a warranty claim status badge.
 *
 * @param string $status Status code
 * @return string HTML
 */
function warranty_claim_status_badge($status)
{
	$label = get_warranty_claim_status_label($status);
	$color = get_warranty_claim_status_color($status);
	return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;font-size:11px;'
		. 'color:#fff;background-color:' . $color . ';">' . $label . '</span>';
}

/**
 * Render a recall campaign status badge.
 *
 * @param string $status Status code
 * @return string HTML
 */
function recall_campaign_status_badge($status)
{
	$label = get_recall_campaign_status_label($status);
	$color = get_recall_campaign_status_color($status);
	return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;font-size:11px;'
		. 'color:#fff;background-color:' . $color . ';">' . htmlspecialchars($label) . '</span>';
}

/**
 * Render a recall severity badge.
 *
 * @param string $severity Severity code
 * @return string HTML
 */
function recall_severity_badge($severity)
{
	$levels = get_recall_severity_levels();
	$label = isset($levels[$severity]) ? $levels[$severity] : $severity;
	$color = get_recall_severity_color($severity);
	return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;font-size:11px;'
		. 'color:#fff;background-color:' . $color . ';">' . htmlspecialchars($label) . '</span>';
}

/**
 * Render a recall item status badge.
 *
 * @param string $status Status code
 * @return string HTML
 */
function recall_item_status_badge($status)
{
	$statuses = get_recall_item_statuses();
	$label = isset($statuses[$status]) ? $statuses[$status] : $status;
	$color = get_recall_item_status_color($status);
	return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;font-size:11px;'
		. 'color:#fff;background-color:' . $color . ';">' . htmlspecialchars($label) . '</span>';
}

/** Retain prior quarantine and reservations while removing the affected stock from picking. */
function hold_recalled_bin_stock($stock_id, $serial_id, $batch_id)
{
	$where = "stock_id=".db_escape($stock_id)." AND qty_on_hand>0 AND "
		.($serial_id ? "serial_id=".(int)$serial_id : "batch_id=".(int)$batch_id);
	warehouse_config_dimension_update_where('wh_bin_stock', $where,
		"qty_available=0,stock_status=IF(stock_status='available','on_hold',stock_status)", 'could not hold recalled bins');
}

/** Status choices shared by the claim form and its locked submission. */
function warranty_claim_transitions()
{
	return array(
		'open'         => array('acknowledged', 'rejected', 'closed'),
		'acknowledged' => array('in_repair', 'rejected', 'closed'),
		'in_repair'    => array('resolved', 'replaced', 'rejected', 'closed'),
		'replaced'     => array('closed'),
		'resolved'     => array('closed'),
		'rejected'     => array('closed'),
	);
}

/** Apply the claim and serial decision together. Acknowledgement does not move stock. */
function transition_warranty_claim($id, $status, $description, $date, $cost)
{
	if (!begin_transaction())
		return false;
	$claim = db_fetch(db_query("SELECT * FROM ".TB_PREF."warranty_claims WHERE id=".(int)$id." FOR UPDATE",
		'could not lock warranty claim'));
	if (!$claim || !in_array($status, warranty_claim_transitions()[$claim['status']] ?? array(), true)) {
		cancel_transaction();
		return false;
	}
	$serial_id = $claim['serial_id'];
	$batch_id = $claim['batch_id'];
	$next = null;
	if (in_array($status, array('in_repair','resolved','replaced','closed'), true)) {
		require_once $GLOBALS['path_to_root'].'/inventory/includes/db/serial_batch_db.inc';
		if ($serial_id) {
			$serial = db_fetch(db_query("SELECT status,batch_id FROM ".TB_PREF."serial_numbers
				WHERE id=".(int)$serial_id." AND stock_id=".db_escape($claim['stock_id'])." FOR UPDATE",
				'could not lock warranty serial'));
			if (!$serial || ($batch_id && $batch_id != $serial['batch_id'])
				|| in_array($serial['status'], array('recalled','quarantine'), true)) {
				cancel_transaction();
				return false;
			}
			$batch_id = $serial['batch_id'];
			if ($status === 'in_repair')
				$next = 'in_repair';
			elseif ($status === 'replaced')
				$next = 'scrapped';
			elseif ($claim['status'] === 'in_repair')
				$next = 'delivered';
		}
		if (tracking_has_open_recall($serial_id, $batch_id)) {
			cancel_transaction();
			return false;
		}
	}
	elseif ($status === 'rejected' && $claim['status'] === 'in_repair' && $serial_id) {
		// The refused unit leaves the workshop. A hold placed during the repair stays in force.
		$serial = db_fetch(db_query("SELECT status FROM ".TB_PREF."serial_numbers WHERE id=".(int)$serial_id
			." AND stock_id=".db_escape($claim['stock_id'])." FOR UPDATE", 'could not lock warranty serial'));
		if ($serial && $serial['status'] === 'in_repair')
			$next = 'delivered';
	}
	if (!update_warranty_claim_status($id, $status, $description === '' ? null : $description,
		$date === '' ? null : $date, $cost)) {
		cancel_transaction();
		return false;
	}
	if ($next !== null) {
		require_once $GLOBALS['path_to_root'].'/inventory/includes/db/serial_numbers_db.inc';
		update_serial_status($serial_id, $next, 0, 0, null, null, null, $claim['reference'],
			get_warranty_claim_status_label($status));
	}
	if (commit_transaction())
		return true;
	cancel_transaction();
	return false;
}
