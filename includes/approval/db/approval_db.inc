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

/**********************************************************************
	NotrinosERP-1.0 Approval Workflow System
	Core Draft CRUD Operations

	Provides create, read, update functions for approval_drafts table.
	All queries use db_escape() for SQL injection prevention.
***********************************************************************/

/** Draft status constants */
define('APPROVAL_STATUS_PENDING',   0);
define('APPROVAL_STATUS_APPROVED',  1);
define('APPROVAL_STATUS_REJECTED',  2);
define('APPROVAL_STATUS_CANCELLED', 3);
define('APPROVAL_STATUS_EXPIRED',   4);
define('APPROVAL_STATUS_DELEGATED', 5);

/** Draft status labels */
$approval_status_labels = array(
	APPROVAL_STATUS_PENDING   => _('Pending'),
	APPROVAL_STATUS_APPROVED  => _('Approved'),
	APPROVAL_STATUS_REJECTED  => _('Rejected'),
	APPROVAL_STATUS_CANCELLED => _('Cancelled'),
	APPROVAL_STATUS_EXPIRED   => _('Expired'),
	APPROVAL_STATUS_DELEGATED => _('Delegated'),
);

/**
 * Insert a new draft record into approval_drafts
 *
 * @param int    $workflow_id       Workflow ID
 * @param int    $trans_type        Transaction type constant (ST_*)
 * @param int    $reserved_trans_no Reserved transaction number
 * @param string $draft_data        JSON-encoded transaction data
 * @param float  $amount            Transaction amount
 * @param string $currency          Currency code (e.g., 'USD')
 * @param int    $person_type_id    Person type (customer/supplier/employee)
 * @param string $person_id         Person identifier
 * @param int    $submitted_by      User ID who submitted
 * @param int    $workflow_version  Snapshot of workflow version at submission
 * @param string $reference         Generated reference string
 * @param string $summary           Human-readable summary
 * @param string $loc_code          Location code (optional)
 * @return int   Inserted draft ID
 */
function add_approval_draft($workflow_id, $trans_type, $reserved_trans_no, $draft_data,
	$amount = 0, $currency = null, $person_type_id = null, $person_id = null,
	$submitted_by = null, $workflow_version = 1, $reference = null, $summary = null, $loc_code = null)
{
	if ($submitted_by === null)
		$submitted_by = $_SESSION['wa_current_user']->user;

	// db_escape() decodes HTML entities before applying the platform output
	// encoding. Pre-encode JSON once so literal entity-like business text (for
	// example, "&quot;") survives that legacy boundary byte-for-byte.
	$draft_data = html_specials_encode((string)$draft_data);

	$sql = "INSERT INTO " . TB_PREF . "approval_drafts
		(workflow_id, trans_type, reserved_trans_no, draft_data, amount, currency,
		 person_type_id, person_id, current_level, status, submitted_by, submitted_date,
		 workflow_version, reference, summary, loc_code)
		VALUES ("
		. db_escape($workflow_id) . ", "
		. db_escape($trans_type) . ", "
		. db_escape($reserved_trans_no) . ", "
		. db_escape($draft_data) . ", "
		. db_escape($amount) . ", "
		. db_escape($currency, true) . ", "
		. db_escape($person_type_id, true) . ", "
		. db_escape($person_id, true) . ", "
		. "1, "
		. APPROVAL_STATUS_PENDING . ", "
		. db_escape($submitted_by) . ", "
		. "NOW(), "
		. db_escape($workflow_version) . ", "
		. db_escape($reference, true) . ", "
		. db_escape($summary, true) . ", "
		. db_escape($loc_code, true) . ")";

	db_query($sql, 'could not insert approval draft');

	return db_insert_id();
}

/**
 * Retrieve a single draft record by ID
 *
 * @param int $draft_id Draft ID
 * @return array|false  Draft row or false if not found
 */
function get_approval_draft($draft_id)
{
	$sql = "SELECT d.*, w.name AS workflow_name, w.require_comments_on_reject,
			w.require_comments_on_approve, w.allow_edit_on_approve, w.allow_self_approve
		FROM " . TB_PREF . "approval_drafts d
		LEFT JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
		WHERE d.id = " . db_escape($draft_id);

	$result = db_query($sql, 'could not retrieve approval draft');

	return db_fetch($result);
}

/**
 * Retrieve and lock one approval draft for a guarded state transition.
 *
 * The draft row is locked separately from its workflow definition so terminal
 * actions on unrelated drafts that share a workflow are not serialized.
 *
 * @param int $draft_id Draft ID
 * @return array|false Draft row with workflow settings, or false
 */
function get_approval_draft_for_update($draft_id)
{
	$sql = "SELECT * FROM " . TB_PREF . "approval_drafts
		WHERE id = " . db_escape($draft_id) . " FOR UPDATE";
	$result = db_query($sql, 'could not lock approval draft');
	$draft = db_fetch($result);
	if (!$draft)
		return false;

	$workflow_sql = "SELECT name AS workflow_name, require_comments_on_reject,
			require_comments_on_approve, allow_edit_on_approve, allow_self_approve
		FROM " . TB_PREF . "approval_workflows
		WHERE id = " . db_escape($draft['workflow_id']);
	$workflow_result = db_query(
		$workflow_sql,
		'could not retrieve approval workflow settings'
	);
	$workflow = db_fetch($workflow_result);

	$workflow_defaults = array(
		'workflow_name' => null,
		'require_comments_on_reject' => 0,
		'require_comments_on_approve' => 0,
		'allow_edit_on_approve' => 0,
		'allow_self_approve' => 0,
	);

	return array_merge(
		$workflow_defaults,
		$draft,
		$workflow ? $workflow : array()
	);
}

/**
 * Retrieve a draft by its reserved transaction number and type
 *
 * @param int $trans_type Transaction type
 * @param int $trans_no   Reserved transaction number
 * @return array|false    Draft row or false
 */
function get_approval_draft_by_trans($trans_type, $trans_no)
{
	$sql = "SELECT d.*, w.name AS workflow_name
		FROM " . TB_PREF . "approval_drafts d
		LEFT JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
		WHERE d.trans_type = " . db_escape($trans_type) . "
		AND d.reserved_trans_no = " . db_escape($trans_no);

	$result = db_query($sql, 'could not retrieve approval draft by trans');

	return db_fetch($result);
}

/**
 * Update draft status
 *
 * @param int      $draft_id       Draft ID
 * @param int      $status         New status (use APPROVAL_STATUS_* constants)
 * @param int|null $expected_status Optional current status required for update
 * @return bool True when the update succeeded and matched the expected status
 */
function update_approval_draft_status(
	$draft_id,
	$status,
	$expected_status = null
)
{
	$completed_date = in_array($status, array(
		APPROVAL_STATUS_APPROVED, APPROVAL_STATUS_REJECTED,
		APPROVAL_STATUS_CANCELLED, APPROVAL_STATUS_EXPIRED
	)) ? ", completed_date = NOW()" : "";

	$sql = "UPDATE " . TB_PREF . "approval_drafts
		SET status = " . db_escape($status) . $completed_date . "
		WHERE id = " . db_escape($draft_id);
	if ($expected_status !== null)
		$sql .= " AND status = " . db_escape($expected_status);

	$result = db_query($sql, 'could not update approval draft status');
	if (!$result)
		return false;

	return $expected_status === null || db_num_affected_rows() === 1;
}

/**
 * Update the current approval level of a draft
 *
 * @param int $draft_id Draft ID
 * @param int $level    New current level
 * @return void
 */
function update_approval_draft_level($draft_id, $level)
{
	$sql = "UPDATE " . TB_PREF . "approval_drafts
		SET current_level = " . db_escape($level) . "
		WHERE id = " . db_escape($draft_id);

	db_query($sql, 'could not update approval draft level');
}

/**
 * Update approved_trans_no after successful execution
 *
 * @param int $draft_id Draft ID
 * @param int $trans_no The actual posted transaction number
 * @return void
 */
function update_approval_draft_trans_no($draft_id, $trans_no)
{
	$sql = "UPDATE " . TB_PREF . "approval_drafts
		SET approved_trans_no = " . db_escape($trans_no) . "
		WHERE id = " . db_escape($draft_id);

	db_query($sql, 'could not update approval draft trans_no');
}

/**
 * Update draft data (when draft is edited during approval)
 *
 * @param int    $draft_id   Draft ID
 * @param string $draft_data New JSON-encoded data
 * @param float  $amount     Updated amount
 * @param string $summary    Updated summary
 * @return bool Whether a mutable draft row was changed
 */
function update_approval_draft_data($draft_id, $draft_data, $amount = null, $summary = null)
{
	$sql = "UPDATE " . TB_PREF . "approval_drafts SET "
		. "draft_data = " . db_escape($draft_data);

	if ($amount !== null)
		$sql .= ", amount = " . db_escape($amount);
	if ($summary !== null)
		$sql .= ", summary = " . db_escape($summary);

	$sql .= " WHERE id = " . db_escape($draft_id);
	// Source conversion envelopes are immutable, including their source marker.
	// Apply the guard in the UPDATE so another writer cannot strip the marker
	// between a separate read and this write. Legacy drafts retain their behavior.
	$json = approval_draft_current_json_sql();
	// Core draft helpers also serve minimal non-Purchasing bootstraps. The
	// persisted PO type is 18 (includes/types.inc), even before module constants load.
	$purchase_order_type = defined('ST_PURCHORDER') ? ST_PURCHORDER : 18;
	$sql .= " AND CASE WHEN trans_type=".$purchase_order_type." THEN CASE WHEN JSON_VALID(".$json.") THEN"
		. " JSON_CONTAINS_PATH(".$json.", 'one', '$.material_request_conversion', '$.agreement_conversion', '$.rfq_conversion', '$.requisition_conversion', '$.plan_conversion', '$.drop_ship_line')=0 ELSE 0 END ELSE 1 END";

	return db_query($sql, 'could not update approval draft data') && db_num_affected_rows() > 0;
}

/**
 * Address JSON structure in current raw/HTML-encoded drafts without transferring payloads.
 * Only structural quotes are decoded here; content remains opaque. This is not
 * a historical payload decoder or an absence certificate for legacy formats.
 * New immutable material envelopes are created only by the current JSON writer.
 */
function approval_draft_current_json_sql() {
	return "(CASE WHEN JSON_VALID(draft_data) THEN draft_data ELSE REPLACE(draft_data, '&quot;', CHAR(34)) END)";
}

/**
 * Get pending drafts for a specific user based on their role
 *
 * @param int   $user_id   User ID
 * @param int   $role_id   Role ID of the user
 * @param array $filters   Optional filters: trans_type, from_date, to_date, status
 * @return resource         DB result set
 */
function get_pending_approval_drafts_for_user($user_id, $role_id, $filters = array())
{
	$sql = "SELECT d.*, w.name AS workflow_name,
			u.real_name AS submitted_by_name
		FROM " . TB_PREF . "approval_drafts d
		LEFT JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
		LEFT JOIN " . TB_PREF . "users u ON u.id = d.submitted_by
		INNER JOIN " . TB_PREF . "approval_levels al
			ON al.workflow_id = d.workflow_id
			AND al.level = d.current_level
			AND al.role_id = " . db_escape($role_id) . "
			AND al.is_active = 1
		WHERE d.status = " . APPROVAL_STATUS_PENDING;
	// Native metadata and amounts require the admitted native reader, including notification consumers.
	$sql .= " AND COALESCE(d.draft_data,'') NOT LIKE '%pay_glb_001_native_approval_schema%' AND COALESCE(d.draft_data,'') NOT LIKE '%native-result-v2%'";

	if (!empty($filters['trans_type']))
		$sql .= " AND d.trans_type = " . db_escape($filters['trans_type']);

	if (!empty($filters['from_date']))
		$sql .= " AND d.submitted_date >= " . db_escape($filters['from_date']);

	if (!empty($filters['to_date']))
		$sql .= " AND d.submitted_date <= " . db_escape($filters['to_date']);

	$sql .= " ORDER BY d.submitted_date DESC";

	return db_query($sql, 'could not retrieve pending approval drafts');
}

/**
 * Get all drafts submitted by a specific user
 *
 * @param int   $user_id User ID
 * @param array $filters Optional filters: status, trans_type, from_date, to_date
 * @return resource       DB result set
 */
function get_approval_drafts_by_submitter($user_id, $filters = array())
{
	$sql = "SELECT d.*, w.name AS workflow_name
		FROM " . TB_PREF . "approval_drafts d
		LEFT JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
		WHERE d.submitted_by = " . db_escape($user_id);
	$sql .= " AND COALESCE(d.draft_data,'') NOT LIKE '%pay_glb_001_native_approval_schema%' AND COALESCE(d.draft_data,'') NOT LIKE '%native-result-v2%'";

	if (isset($filters['status']) && $filters['status'] !== '')
		$sql .= " AND d.status = " . db_escape($filters['status']);

	if (!empty($filters['trans_type']))
		$sql .= " AND d.trans_type = " . db_escape($filters['trans_type']);

	if (!empty($filters['from_date']))
		$sql .= " AND d.submitted_date >= " . db_escape($filters['from_date']);

	if (!empty($filters['to_date']))
		$sql .= " AND d.submitted_date <= " . db_escape($filters['to_date']);

	$sql .= " ORDER BY d.submitted_date DESC";

	return db_query($sql, 'could not retrieve user approval drafts');
}

/**
 * Count pending drafts for a user's role (for dashboard badge)
 *
 * @param int $role_id Role ID
 * @return int         Count of pending drafts
 */
function count_pending_approval_drafts($role_id)
{
	$sql = "SELECT COUNT(DISTINCT d.id) AS cnt
		FROM " . TB_PREF . "approval_drafts d
		INNER JOIN " . TB_PREF . "approval_levels al
			ON al.workflow_id = d.workflow_id
			AND al.level = d.current_level
			AND al.role_id = " . db_escape($role_id) . "
			AND al.is_active = 1
		WHERE d.status = " . APPROVAL_STATUS_PENDING;
	$sql .= " AND COALESCE(d.draft_data,'') NOT LIKE '%pay_glb_001_native_approval_schema%' AND COALESCE(d.draft_data,'') NOT LIKE '%native-result-v2%'";

	$result = db_query($sql, 'could not count pending approval drafts');
	$row = db_fetch_row($result);

	return (int)$row[0];
}

/**
 * Count approvals already collected at a given level for a draft
 *
 * @param int $draft_id Draft ID
 * @param int $level    Approval level
 * @return int          Number of approvals at this level
 */
function count_approval_actions_at_level($draft_id, $level)
{
	$sql = "SELECT COUNT(*) AS cnt
		FROM " . TB_PREF . "approval_actions
		WHERE draft_id = " . db_escape($draft_id) . "
		AND level = " . db_escape($level) . "
		AND action_type = 'approve'";

	$result = db_query($sql, 'could not count approval actions at level');
	$row = db_fetch_row($result);

	return (int)$row[0];
}

/**
 * Check if a specific user has already approved a draft at a given level
 *
 * @param int $draft_id Draft ID
 * @param int $user_id  User ID
 * @param int $level    Approval level
 * @return bool         True if already approved
 */
function has_user_approved_draft($draft_id, $user_id, $level)
{
	$sql = "SELECT COUNT(*) AS cnt
		FROM " . TB_PREF . "approval_actions
		WHERE draft_id = " . db_escape($draft_id) . "
		AND user_id = " . db_escape($user_id) . "
		AND level = " . db_escape($level) . "
		AND action_type = 'approve'";

	$result = db_query($sql, 'could not check user approval status');
	$row = db_fetch_row($result);

	return $row[0] > 0;
}
