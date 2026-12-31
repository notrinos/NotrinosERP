<?php
/**********************************************************************
	NotrinosERP-1.0 Approval Workflow System
	Approval History DB Functions

	Provides functions for recording and querying approval actions,
	delegations, and notification records.
***********************************************************************/

// =====================================================
// Approval Actions (Audit Trail)
// =====================================================

/**
 * Record an approval action in the audit trail
 *
 * @param int    $draft_id           Draft ID
 * @param string $action_type        Action type: submit, approve, reject, delegate, escalate, cancel, edit, resubmit
 * @param int    $user_id            User performing the action
 * @param int    $level              Approval level at which action occurred
 * @param string $comments           Action comments/reason
 * @param string $draft_data_snapshot JSON edit snapshot or registered source receipt (null otherwise)
 * @param string|null $error_message Error context; null lets the owning command handle failure.
 * @return int|false Inserted action ID, or false on a caller-handled query failure
 */
function add_approval_action($draft_id, $action_type, $user_id = null, $level = 0,
	$comments = null, $draft_data_snapshot = null, $error_message = 'could not record approval action')
{
	if ($user_id === null)
		$user_id = $_SESSION['wa_current_user']->user;

	$ip_address = isset($_SERVER['REMOTE_ADDR']) ? $_SERVER['REMOTE_ADDR'] : '';

	$sql = "INSERT INTO " . TB_PREF . "approval_actions
		(draft_id, action_type, user_id, level, comments,
		 draft_data_snapshot, action_date, ip_address)
		VALUES ("
		. db_escape($draft_id) . ", "
		. db_escape($action_type) . ", "
		. db_escape($user_id) . ", "
		. db_escape($level) . ", "
		. db_escape($comments, true) . ", "
		. db_escape($draft_data_snapshot, true) . ", "
		. "NOW(), "
		. db_escape($ip_address) . ")";

	if (!db_query($sql, $error_message))
		return false;

	return db_insert_id();
}

/**
 * Get all approval actions (history) for a draft
 *
 * @param int  $draft_id Draft ID
 * @param bool $reverse  If true, return oldest first; default is newest first
 * @return resource       DB result set
 */
function get_approval_history($draft_id, $reverse = false)
{
	$order = $reverse ? 'ASC' : 'DESC';

	$sql = "SELECT a.*, u.real_name AS user_name
		FROM " . TB_PREF . "approval_actions a
		LEFT JOIN " . TB_PREF . "users u ON u.id = a.user_id
		WHERE a.draft_id = " . db_escape($draft_id) . "
		ORDER BY a.action_date ".$order.", a.id ".$order;

	return db_query($sql, 'could not retrieve approval history');
}

/**
 * Get the last action for a draft of a specific type
 *
 * @param int    $draft_id    Draft ID
 * @param string $action_type Action type to filter by (optional)
 * @return array|false        Action row or false
 */
function get_last_approval_action($draft_id, $action_type = null)
{
	$sql = "SELECT a.*, u.real_name AS user_name
		FROM " . TB_PREF . "approval_actions a
		LEFT JOIN " . TB_PREF . "users u ON u.id = a.user_id
		WHERE a.draft_id = " . db_escape($draft_id);

	if ($action_type !== null)
		$sql .= " AND a.action_type = " . db_escape($action_type);

	$sql .= " ORDER BY a.action_date DESC, a.id DESC LIMIT 1";

	$result = db_query($sql, 'could not retrieve last approval action');

	return db_fetch($result);
}

/**
 * Get all actions performed by a specific user
 *
 * @param int   $user_id User ID
 * @param array $filters Optional: from_date, to_date, action_type
 * @return resource       DB result set
 */
function get_approval_actions_by_user($user_id, $filters = array())
{
	$sql = "SELECT a.*, d.trans_type, d.reserved_trans_no, d.summary,
			d.reference, w.name AS workflow_name
		FROM " . TB_PREF . "approval_actions a
		LEFT JOIN " . TB_PREF . "approval_drafts d ON d.id = a.draft_id
		LEFT JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
		WHERE a.user_id = " . db_escape($user_id);

	if (!empty($filters['from_date']))
		$sql .= " AND a.action_date >= " . db_escape($filters['from_date']);

	if (!empty($filters['to_date']))
		$sql .= " AND a.action_date <= " . db_escape($filters['to_date']);

	if (!empty($filters['action_type']))
		$sql .= " AND a.action_type = " . db_escape($filters['action_type']);

	$sql .= " ORDER BY a.action_date DESC";

	return db_query($sql, 'could not retrieve user approval actions');
}

// =====================================================
// Approval Delegations
// =====================================================

/**
 * Add a new delegation record
 *
 * @param int    $from_user_id User delegating approval authority
 * @param int    $to_user_id   User receiving delegation
 * @param int    $trans_type   Transaction type (null = all types)
 * @param string $from_date    Delegation start date (SQL format)
 * @param string $to_date      Delegation end date (SQL format, null = indefinite)
 * @param string $reason       Reason for delegation
 * @return int   Inserted delegation ID
 */
function add_approval_delegation($from_user_id, $to_user_id, $trans_type = null,
	$from_date = null, $to_date = null, $reason = null)
{
	if ($from_date === null)
		$from_date = date('Y-m-d');

	$sql = "INSERT INTO " . TB_PREF . "approval_delegations
		(from_user_id, to_user_id, trans_type, from_date, `to_date`, reason,
		 is_active, created_date)
		VALUES ("
		. db_escape($from_user_id) . ", "
		. db_escape($to_user_id) . ", "
		. db_escape($trans_type, true) . ", "
		. db_escape($from_date) . ", "
		. db_escape($to_date, true) . ", "
		. db_escape($reason, true) . ", "
		. "1, NOW())";

	return db_query($sql, 'could not add approval delegation') ? db_insert_id() : false;
}

/**
 * SQL condition for delegations (alias d) that are valid today.
 *
 * Today is the date of the application, which the delegation page offers and stores. The database server can be in another
 * time zone and would start or end a delegation hours too early or too late.
 *
 * @return string
 */
function approval_delegation_valid_today_sql()
{
	$today = "'" . date('Y-m-d') . "'";
	return "d.from_date <= " . $today . " AND (d.to_date IS NULL OR d.to_date >= " . $today . ")";
}

/**
 * Deactivate a delegation
 *
 * @param int $delegation_id Delegation record ID
 * @return bool Whether this exact revision was still active
 */
function deactivate_approval_delegation($delegation_id)
{
	$sql = "UPDATE " . TB_PREF . "approval_delegations
		SET is_active = 0
		WHERE is_active = 1 AND id = " . db_escape($delegation_id);

	// Replacements always get a new id. The conditional write locks and consumes the old revision once.
	return db_query($sql, 'could not deactivate approval delegation') && db_num_affected_rows() == 1;
}

/**
 * Get active delegations TO a specific user
 *
 * @param int $to_user_id User ID receiving delegations
 * @param int $trans_type  Optional transaction type filter
 * @param bool $lock_policy Lock current delegation rows in an owning transaction
 * @return resource         DB result set
 */
function get_active_delegations_to_user($to_user_id, $trans_type = null, $lock_policy = false)
{
	if ($lock_policy && empty($GLOBALS['transaction_level']))
		throw new RuntimeException('Current approval delegation requires an owning transaction.');
	$sql = "SELECT d.*, u.real_name AS from_user_name
		FROM " . TB_PREF . "approval_delegations d
		LEFT JOIN " . TB_PREF . "users u ON u.id = d.from_user_id
		WHERE d.to_user_id = " . db_escape($to_user_id) . "
		AND d.is_active = 1
		AND " . approval_delegation_valid_today_sql();

	if ($trans_type !== null)
		$sql .= " AND (d.trans_type IS NULL OR d.trans_type = " . db_escape($trans_type) . ")";
	if ($lock_policy) $sql .= ' ORDER BY d.id FOR UPDATE';

	return db_query($sql, 'could not retrieve active delegations');
}

/**
 * Get active delegations FROM a specific user
 *
 * @param int $from_user_id User ID who delegated
 * @return resource          DB result set
 */
function get_active_delegations_from_user($from_user_id)
{
	$sql = "SELECT d.*, u.real_name AS to_user_name
		FROM " . TB_PREF . "approval_delegations d
		LEFT JOIN " . TB_PREF . "users u ON u.id = d.to_user_id
		WHERE d.from_user_id = " . db_escape($from_user_id) . "
		AND d.is_active = 1
		AND " . approval_delegation_valid_today_sql();

	return db_query($sql, 'could not retrieve delegations from user');
}

/**
 * Users whose approval authority a user holds now through delegations.
 *
 * Follows the active delegations back to the users who gave them, also over several steps: when A delegates to B and B to C,
 * C holds the authority of A and of B. A delegation for one transaction type passes on that type only. With a draft, the
 * delegations of that single request at its current level count as well.
 *
 * @param int        $user_id     User who acts
 * @param int|null   $trans_type  Transaction type, or null for all types
 * @param array|null $draft       Draft row, to include the delegations of this request
 * @param bool       $lock_policy Lock current delegation rows in an owning transaction
 * @return array     List of user_id and trans_type (null = all types)
 */
function get_delegated_approval_authorities($user_id, $trans_type = null, $draft = null, $lock_policy = false)
{
	$authorities = array();
	$queue = array(array((int)$user_id, $trans_type === null ? null : (int)$trans_type));
	$seen = array((int)$user_id.':*' => true);
	while ($queue) {
		list($holder, $type) = array_shift($queue);
		$sources = array();
		$delegations = get_active_delegations_to_user($holder, $type, $lock_policy);
		while ($row = db_fetch($delegations))
			$sources[] = array((int)$row['from_user_id'], $type === null && $row['trans_type'] !== null ? (int)$row['trans_type'] : $type);
		if ($draft)
			foreach (get_single_draft_delegators($draft, $holder) as $from_user_id)
				$sources[] = array($from_user_id, $type);
		foreach ($sources as $source) {
			$key = $source[0].':'.($source[1] === null ? '*' : $source[1]);
			if (isset($seen[$source[0].':*']) || isset($seen[$key]))
				continue;
			$seen[$key] = true;
			$authorities[] = array('user_id' => $source[0], 'trans_type' => $source[1]);
			$queue[] = $source;
		}
	}
	return $authorities;
}

/**
 * Audit text that names the user a single request was delegated to.
 *
 * @param int $user_id Delegate
 * @return string JSON
 */
function approval_draft_delegate_snapshot($user_id)
{
	return '{"delegate_to":'.(int)$user_id.'}';
}

/**
 * Users who delegated one request to a user while it was at its current level.
 *
 * @param array $draft   Draft row
 * @param int   $user_id Delegate
 * @return int[]
 */
function get_single_draft_delegators($draft, $user_id)
{
	$sql = "SELECT DISTINCT user_id FROM " . TB_PREF . "approval_actions
		WHERE draft_id = " . db_escape($draft['id']) . "
		AND level = " . db_escape($draft['current_level']) . "
		AND action_type = 'delegate'
		AND draft_data_snapshot = " . db_escape(approval_draft_delegate_snapshot($user_id));
	$result = db_query($sql, 'could not retrieve the delegations of a request');
	$users = array();
	while ($row = db_fetch($result))
		$users[] = (int)$row['user_id'];
	return $users;
}

/**
 * Security role of a user.
 *
 * @param int  $user_id     User ID
 * @param bool $lock_policy Lock the current role in an owning transaction
 * @return int Role ID, 0 when the user does not exist
 */
function get_approval_user_role($user_id, $lock_policy = false)
{
	$sql = "SELECT role_id FROM " . TB_PREF . "users WHERE id = " . db_escape($user_id);
	if ($lock_policy) $sql .= ' FOR UPDATE';
	$row = db_fetch(db_query($sql, 'could not get delegator role'));
	return $row ? (int)$row['role_id'] : 0;
}

/**
 * May a user decide a request with the authority of somebody who delegated to them?
 *
 * This is authority only. The maker-checker rule stays with the decision: a backup never approves their own request.
 *
 * @param int   $user_id        User who acts
 * @param array $draft          Draft row with trans_type, id and current_level
 * @param int[] $approver_roles Roles that decide the current level
 * @param bool  $lock_policy    Read current delegations and roles inside an owning transaction
 * @return bool
 */
function user_holds_delegated_approval($user_id, $draft, $approver_roles, $lock_policy = false)
{
	foreach (get_delegated_approval_authorities($user_id, (int)$draft['trans_type'], $draft, $lock_policy) as $authority)
		if (in_array(get_approval_user_role($authority['user_id'], $lock_policy), $approver_roles))
			return true;
	return false;
}

/**
 * Names of the approvers for whom a backup approved or rejected a request.
 *
 * The answer comes from the delegations that covered the day of the decision and from today's roles. A delegation that is
 * switched off counts only when no active one explains the decision, because the day it was switched off is not recorded.
 *
 * @param array $draft  Draft row
 * @param array $action Row of approval_actions
 * @return string[]     Empty when the user decided with their own role
 */
function get_represented_approvers($draft, $action)
{
	$level = (int)$action['level'];
	if (!in_array($action['action_type'], array('approve', 'reject'), true) || (int)$action['user_id'] <= 0 || $level <= 0)
		return array();
	$roles = get_approver_roles_at_level($draft['workflow_id'], $level, $draft['loc_code']);
	if (!$roles || in_array(get_approval_user_role($action['user_id']), $roles))
		return array();

	$time = db_escape($action['action_date']);
	$day = db_escape(substr($action['action_date'], 0, 10));
	foreach (array(' AND d.is_active = 1', '') as $active_sql) {
		$names = array();
		$queue = array((int)$action['user_id']);
		$seen = $queue;
		while ($queue) {
			$holder = array_shift($queue);
			$result = db_query("SELECT u.id, u.real_name, u.role_id FROM " . TB_PREF . "users u WHERE u.id IN (
					SELECT d.from_user_id FROM " . TB_PREF . "approval_delegations d
					WHERE d.to_user_id = " . $holder . " AND (d.trans_type IS NULL OR d.trans_type = " . (int)$draft['trans_type'] . ")
					AND d.created_date <= " . $time . " AND d.from_date <= " . $day . "
					AND (d.to_date IS NULL OR d.to_date >= " . $day . ")" . $active_sql . ")
				OR u.id IN (SELECT a.user_id FROM " . TB_PREF . "approval_actions a
					WHERE a.draft_id = " . (int)$draft['id'] . " AND a.level = " . $level . " AND a.action_type = 'delegate'
					AND a.action_date <= " . $time . "
					AND a.draft_data_snapshot = " . db_escape(approval_draft_delegate_snapshot($holder)) . ")
				ORDER BY u.id", 'could not retrieve who a backup acted for');
			while ($user = db_fetch($result)) {
				if (in_array((int)$user['id'], $seen, true))
					continue;
				$seen[] = $queue[] = (int)$user['id'];
				if (in_array($user['role_id'], $roles))
					$names[] = $user['real_name'];
			}
		}
		if ($names)
			return $names;
	}

	return array();
}

/**
 * SQL condition for the pending requests that a user can decide by role or by delegation.
 *
 * A delegation never lists the own request of the user, unless the workflow allows self approval.
 *
 * The query must name approval_drafts d and approval_workflows w.
 *
 * @param int $user_id User ID
 * @param int $role_id Role ID of the user
 * @return string
 */
function approval_actionable_drafts_sql($user_id, $role_id)
{
	$user_id = (int)$user_id;
	$authorities = $user_id > 0 ? get_delegated_approval_authorities($user_id) : array();
	$roles = array('al.role_id = ' . (int)$role_id);
	$holders = array($user_id);
	foreach ($authorities as $authority) {
		$holders[] = $authority['user_id'];
		$roles[] = '(al.role_id = ' . get_approval_user_role($authority['user_id'])
			. ($authority['trans_type'] === null ? '' : ' AND d.trans_type = ' . $authority['trans_type'])
			. ' AND (w.allow_self_approve = 1 OR d.submitted_by <> ' . $user_id . '))';
	}
	$sql = "EXISTS (SELECT 1 FROM " . TB_PREF . "approval_levels al
			WHERE al.workflow_id = d.workflow_id
			AND al.level = d.current_level
			AND al.is_active = 1
			AND (d.loc_code IS NULL OR al.loc_code IS NULL OR al.loc_code = d.loc_code)
			AND (" . implode(' OR ', $roles) . "))";
	$single = $user_id > 0 ? get_single_delegated_draft_ids($user_id, array_unique($holders)) : array();
	return $single ? '(' . $sql . ' OR d.id IN (' . implode(',', $single) . '))' : $sql;
}

/**
 * Pending requests that a user can decide because the request itself was delegated.
 *
 * @param int   $user_id User ID
 * @param int[] $holders The user and everybody who delegated to them
 * @return int[] Draft IDs
 */
function get_single_delegated_draft_ids($user_id, $holders)
{
	$snapshots = array();
	foreach ($holders as $holder)
		$snapshots[] = db_escape(approval_draft_delegate_snapshot($holder));
	$sql = "SELECT DISTINCT d.id, d.workflow_id, d.trans_type, d.submitted_by, d.current_level, d.loc_code, w.allow_self_approve
		FROM " . TB_PREF . "approval_drafts d
		INNER JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
		INNER JOIN " . TB_PREF . "approval_actions a ON a.draft_id = d.id AND a.level = d.current_level
			AND a.action_type = 'delegate' AND a.draft_data_snapshot IN (" . implode(', ', $snapshots) . ")
		WHERE d.status = 0";
	$result = db_query($sql, 'could not retrieve delegated requests');
	$ids = array();
	while ($draft = db_fetch($result))
		if (($draft['allow_self_approve'] || (int)$draft['submitted_by'] !== (int)$user_id)
			&& user_holds_delegated_approval($user_id, $draft, get_approver_roles_at_level($draft['workflow_id'],
				$draft['current_level'], $draft['loc_code'])))
			$ids[] = (int)$draft['id'];
	return $ids;
}

/**
 * Active users who received a standing delegation, directly or over several steps, from a user in one of the given roles.
 *
 * @param array $draft       Draft row with trans_type, submitted_by and allow_self_approve
 * @param int[] $roles       Roles that decide the level
 * @param bool  $lock_policy Lock current delegation rows in an owning transaction
 * @return int[]
 */
function get_approval_delegates_of_roles($draft, $roles, $lock_policy = false)
{
	if (!$roles)
		return array();
	$submitter = empty($draft['allow_self_approve']) ? (int)$draft['submitted_by'] : 0;
	$sql = "SELECT d.from_user_id, d.to_user_id, u.inactive FROM " . TB_PREF . "approval_delegations d
		INNER JOIN " . TB_PREF . "users f ON f.id = d.from_user_id
		INNER JOIN " . TB_PREF . "users u ON u.id = d.to_user_id
		WHERE d.is_active = 1 AND " . approval_delegation_valid_today_sql() . "
		AND (d.trans_type IS NULL OR d.trans_type = " . db_escape($draft['trans_type']) . ")";
	$tail = ' ORDER BY d.id' . ($lock_policy ? ' FOR UPDATE' : '');
	$condition = ' AND f.role_id IN (' . implode(',', array_map('intval', $roles)) . ')';
	$delegates = $seen = array();
	do {
		$result = db_query($sql . $condition . $tail, 'could not retrieve the delegates of approvers');
		$next = array();
		while ($row = db_fetch($result)) {
			$to_user_id = (int)$row['to_user_id'];
			if (isset($seen[$to_user_id]))
				continue;
			$seen[$to_user_id] = true;
			$next[] = $to_user_id;
			if (!$row['inactive'] && $to_user_id !== $submitter)
				$delegates[] = $to_user_id;
		}
		$condition = ' AND d.from_user_id IN (' . implode(',', $next) . ')';
	} while ($next);
	return $delegates;
}

// =====================================================
// Approval Notifications
// =====================================================

/**
 * Add a notification record
 *
 * @param int    $draft_id          Draft ID
 * @param int    $user_id           Target user ID
 * @param string $notification_type Type: pending, approved, rejected, escalated, delegated
 * @return int   Inserted notification ID
 */
function add_approval_notification($draft_id, $user_id, $notification_type)
{
	$sql = "INSERT INTO " . TB_PREF . "approval_notifications
		(draft_id, user_id, notification_type, is_read, is_sent, created_date)
		VALUES ("
		. db_escape($draft_id) . ", "
		. db_escape($user_id) . ", "
		. db_escape($notification_type) . ", "
		. "0, 0, NOW())";

	$result = db_query($sql, 'could not add approval notification');
	if ($result === false)
		return 0;

	$notification_id = (int)db_insert_id();
	return $notification_id > 0 ? $notification_id : 0;
}

/**
 * Mark a notification as read
 *
 * @param int $notification_id Notification record ID
 * @return void
 */
function mark_approval_notification_read($notification_id)
{
	$sql = "UPDATE " . TB_PREF . "approval_notifications
		SET is_read = 1, read_date = NOW()
		WHERE id = " . db_escape($notification_id);

	db_query($sql, 'could not mark notification as read');
}

/**
 * Mark one pending notification as email-sent.
 *
 * The conditional predicate prevents a stale worker from treating an already
 * completed row as its own successful state transition.
 *
 * @param int $notification_id Notification record ID
 * @return bool True only when exactly one pending row becomes sent
 */
function mark_approval_notification_sent($notification_id)
{
	$notification_id = (int)$notification_id;
	if ($notification_id <= 0)
		return false;

	$sql = "UPDATE " . TB_PREF . "approval_notifications
		SET is_sent = 1
		WHERE id = " . db_escape($notification_id) . "
		AND is_sent = 0";

	$result = db_query($sql, 'could not mark notification as sent');
	if ($result === false)
		return false;

	return function_exists('db_num_affected_rows')
		&& (int)db_num_affected_rows() === 1;
}

/**
 * Generate a cryptographically strong notification lease token.
 *
 * @return string Lowercase 64-character token, or an empty string on failure
 */
function create_approval_notification_lease_token()
{
	$bytes = false;
	if (function_exists('random_bytes')) {
		try {
			$bytes = random_bytes(32);
		} catch (Exception $exception) {
			$bytes = false;
		}
	} elseif (function_exists('openssl_random_pseudo_bytes')) {
		$strong = false;
		$bytes = openssl_random_pseudo_bytes(32, $strong);
		if (!$strong)
			$bytes = false;
	}

	return is_string($bytes) && strlen($bytes) === 32
		? bin2hex($bytes) : '';
}

/**
 * Atomically claim the next due approval email notification.
 *
 * Claims are company-scoped through TB_PREF. Expired leases are eligible for
 * recovery. The update increments the cumulative attempt count before any
 * external delivery, and the unique token prevents another worker from using
 * the same claim concurrently.
 *
 * @param int $lease_seconds Bounded lease duration
 * @return array status=claimed|empty|storage_failed, token and optional row
 */
function claim_next_approval_email_notification($lease_seconds = 300)
{
	$lease_seconds = max(30, min(900, (int)$lease_seconds));
	$lease_token = create_approval_notification_lease_token();
	if ($lease_token === '')
		return array('status' => 'storage_failed', 'token' => '', 'row' => null);

	$sql = "UPDATE " . TB_PREF . "approval_notifications
		SET lease_token = " . db_escape($lease_token) . ",
			lease_expires_at = DATE_ADD(NOW(), INTERVAL " . $lease_seconds . " SECOND),
			delivery_attempts = delivery_attempts + 1,
			last_attempt_at = NOW()
		WHERE is_sent = 0
		AND dead_lettered_at IS NULL
		AND (next_attempt_at IS NULL OR next_attempt_at <= NOW())
		AND (lease_token IS NULL OR lease_expires_at IS NULL OR lease_expires_at <= NOW())
		ORDER BY created_date ASC, id ASC
		LIMIT 1";

	$result = db_query($sql, 'could not claim approval notification');
	if ($result === false || !function_exists('db_num_affected_rows'))
		return array('status' => 'storage_failed', 'token' => '', 'row' => null);
	if ((int)db_num_affected_rows() === 0)
		return array('status' => 'empty', 'token' => '', 'row' => null);
	if ((int)db_num_affected_rows() !== 1)
		return array('status' => 'storage_failed', 'token' => '', 'row' => null);

	$sql = "SELECT n.*, d.trans_type, d.reserved_trans_no, d.summary,
			d.reference, d.amount, d.status AS draft_status,
			w.name AS workflow_name,
			u.real_name AS user_name, u.email AS user_email
		FROM " . TB_PREF . "approval_notifications n
		LEFT JOIN " . TB_PREF . "approval_drafts d ON d.id = n.draft_id
		LEFT JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
		LEFT JOIN " . TB_PREF . "users u ON u.id = n.user_id
		WHERE n.lease_token = " . db_escape($lease_token) . "
		AND n.is_sent = 0
		AND n.dead_lettered_at IS NULL";

	$claimed = db_query($sql, 'could not retrieve claimed approval notification');
	$row = $claimed ? db_fetch($claimed) : false;
	if (!$row)
		return array('status' => 'storage_failed', 'token' => $lease_token, 'row' => null);

	return array('status' => 'claimed', 'token' => $lease_token, 'row' => $row);
}

/**
 * Complete one claimed notification after successful external delivery.
 *
 * @param int    $notification_id
 * @param string $lease_token
 * @return bool True only when the current lease owns the exact transition
 */
function complete_approval_notification_delivery($notification_id, $lease_token)
{
	$notification_id = (int)$notification_id;
	$lease_token = trim((string)$lease_token);
	if ($notification_id <= 0 || !preg_match('/^[a-f0-9]{64}$/', $lease_token))
		return false;

	$sql = "UPDATE " . TB_PREF . "approval_notifications
		SET is_sent = 1,
			sent_date = NOW(),
			lease_token = NULL,
			lease_expires_at = NULL,
			next_attempt_at = NULL,
			last_error_code = ''
		WHERE id = " . db_escape($notification_id) . "
		AND lease_token = " . db_escape($lease_token) . "
		AND is_sent = 0
		AND dead_lettered_at IS NULL";

	$result = db_query($sql, 'could not complete approval notification delivery');
	return $result !== false && function_exists('db_num_affected_rows')
		&& (int)db_num_affected_rows() === 1;
}

/**
 * Persist a bounded retry or terminal dead-letter outcome for one claim.
 *
 * @param int    $notification_id
 * @param string $lease_token
 * @param string $error_code PII-free allow-listed code
 * @param int    $delay_seconds Retry delay, ignored for dead-letter outcome
 * @param bool   $dead_letter
 * @return bool
 */
function fail_approval_notification_delivery($notification_id, $lease_token,
	$error_code, $delay_seconds, $dead_letter = false)
{
	$allowed_errors = array(
		'delivery_failed', 'missing_email', 'invalid_email', 'missing_sender', 'invalid_sender', 'invalid_bcc', 'transport_unavailable',
			'transport_executable_unavailable', 'transport_encoding_unavailable', 'transport_arg_escape_unavailable', 'transport_forced_params_override',
			'transport_args_incompatible', 'transport_smtp_config_invalid', 'transport_smtp_connect_failed', 'transport_smtp_start_failed',
			'transport_smtp_response_failed', 'transport_smtp_receive_failed', 'transport_smtp_send_failed', 'invalid_notification',
		'state_failed', 'operator_repair_required'
	);
	$notification_id = (int)$notification_id;
	$lease_token = trim((string)$lease_token);
	$error_code = (string)$error_code;
	$delay_seconds = max(60, min(86400, (int)$delay_seconds));
	if ($notification_id <= 0
		|| !preg_match('/^[a-f0-9]{64}$/', $lease_token)
		|| !in_array($error_code, $allowed_errors, true)
	) {
		return false;
	}

	if ($dead_letter) {
		$retry_sql = "next_attempt_at = NULL, dead_lettered_at = NOW()";
	} else {
		$retry_sql = "next_attempt_at = DATE_ADD(NOW(), INTERVAL "
			. $delay_seconds . " SECOND), dead_lettered_at = NULL";
	}

	$sql = "UPDATE " . TB_PREF . "approval_notifications
		SET " . $retry_sql . ",
			lease_token = NULL,
			lease_expires_at = NULL,
			last_error_code = " . db_escape($error_code) . "
		WHERE id = " . db_escape($notification_id) . "
		AND lease_token = " . db_escape($lease_token) . "
		AND is_sent = 0";

	$result = db_query($sql, 'could not record approval notification delivery failure');
	return $result !== false && function_exists('db_num_affected_rows')
		&& (int)db_num_affected_rows() === 1;
}

/**
 * Requeue one dead-lettered notification after authorized operator repair.
 *
 * Cumulative attempts remain intact. The attempt limit is extended by one
 * bounded five-attempt window and repair_count records the intervention.
 *
 * @param int $notification_id
 * @param int $operator_user_id Authorized operator user ID for durable audit
 * @return bool
 */
function repair_approval_notification_delivery($notification_id, $operator_user_id)
{
	$notification_id = (int)$notification_id;
	$operator_user_id = (int)$operator_user_id;
	if ($notification_id <= 0 || $operator_user_id <= 0)
		return false;

	$sql = "UPDATE " . TB_PREF . "approval_notifications
		SET attempt_limit = GREATEST(attempt_limit, delivery_attempts) + 5,
			repair_count = repair_count + 1,
			last_repaired_by = " . db_escape($operator_user_id) . ",
			last_repaired_at = NOW(),
			dead_lettered_at = NULL,
			next_attempt_at = NOW(),
			lease_token = NULL,
			lease_expires_at = NULL,
			last_error_code = ''
		WHERE id = " . db_escape($notification_id) . "
		AND is_sent = 0
		AND dead_lettered_at IS NOT NULL";

	$result = db_query($sql, 'could not repair approval notification delivery');
	return $result !== false && function_exists('db_num_affected_rows')
		&& (int)db_num_affected_rows() === 1;
}

/**
 * Return PII-free queue-state counts for authorized operators.
 *
 * @return array ready, leased, deferred, dead_lettered and sent counts
 */
function get_approval_notification_delivery_status_counts()
{
	$sql = "SELECT
		SUM(CASE WHEN is_sent = 0 AND dead_lettered_at IS NULL
			AND (next_attempt_at IS NULL OR next_attempt_at <= NOW())
			AND (lease_token IS NULL OR lease_expires_at IS NULL OR lease_expires_at <= NOW())
			THEN 1 ELSE 0 END) AS ready_count,
		SUM(CASE WHEN is_sent = 0 AND dead_lettered_at IS NULL
			AND lease_token IS NOT NULL AND lease_expires_at > NOW()
			THEN 1 ELSE 0 END) AS leased_count,
		SUM(CASE WHEN is_sent = 0 AND dead_lettered_at IS NULL
			AND next_attempt_at > NOW() THEN 1 ELSE 0 END) AS deferred_count,
		SUM(CASE WHEN is_sent = 0 AND dead_lettered_at IS NOT NULL
			THEN 1 ELSE 0 END) AS dead_lettered_count,
		SUM(CASE WHEN is_sent = 1 THEN 1 ELSE 0 END) AS sent_count
		FROM " . TB_PREF . "approval_notifications";
	$result = db_query($sql, 'could not summarize approval notification delivery state');
	$row = $result ? db_fetch($result) : false;
	return array(
		'ready' => $row ? (int)$row['ready_count'] : 0,
		'leased' => $row ? (int)$row['leased_count'] : 0,
		'deferred' => $row ? (int)$row['deferred_count'] : 0,
		'dead_lettered' => $row ? (int)$row['dead_lettered_count'] : 0,
		'sent' => $row ? (int)$row['sent_count'] : 0,
	);
}

/**
 * Get bounded PII-free dead-letter rows for authorized repair UI.
 *
 * @param int $limit
 * @return resource
 */
function get_dead_lettered_approval_notifications($limit = 50)
{
	$limit = max(1, min(100, (int)$limit));
	$sql = "SELECT id, notification_type, delivery_attempts, attempt_limit,
			repair_count, last_error_code, last_attempt_at, dead_lettered_at
		FROM " . TB_PREF . "approval_notifications
		WHERE is_sent = 0
		AND dead_lettered_at IS NOT NULL
		ORDER BY dead_lettered_at ASC, id ASC
		LIMIT " . $limit;
	return db_query($sql, 'could not retrieve dead-lettered approval notifications');
}

/**
 * Get unread notifications for a user
 *
 * @param int $user_id User ID
 * @return resource     DB result set
 */
function get_unread_approval_notifications($user_id)
{
	$sql = "SELECT n.*, d.trans_type, d.reserved_trans_no, d.summary,
			d.reference, d.amount, w.name AS workflow_name
		FROM " . TB_PREF . "approval_notifications n
		LEFT JOIN " . TB_PREF . "approval_drafts d ON d.id = n.draft_id
		LEFT JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
		WHERE n.user_id = " . db_escape($user_id) . "
		AND n.is_read = 0
		ORDER BY n.created_date DESC";

	return db_query($sql, 'could not retrieve unread notifications');
}

/**
 * Count unread notifications for a user
 *
 * @param int $user_id User ID
 * @return int         Count of unread notifications
 */
function count_unread_approval_notifications($user_id)
{
	$sql = "SELECT COUNT(*) AS cnt
		FROM " . TB_PREF . "approval_notifications
		WHERE user_id = " . db_escape($user_id) . "
		AND is_read = 0";

	$result = db_query($sql, 'could not count unread notifications');
	$row = db_fetch_row($result);

	return (int)$row[0];
}

/**
 * Get unsent email notifications (for batch email sending)
 *
 * @param int $limit Maximum number to return
 * @return resource   DB result set
 */
function get_unsent_approval_notifications($limit = 50)
{
	$sql = "SELECT n.*, d.trans_type, d.reserved_trans_no, d.summary,
			d.reference, d.amount, d.status AS draft_status,
			w.name AS workflow_name,
			u.real_name AS user_name, u.email AS user_email
		FROM " . TB_PREF . "approval_notifications n
		LEFT JOIN " . TB_PREF . "approval_drafts d ON d.id = n.draft_id
		LEFT JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
		LEFT JOIN " . TB_PREF . "users u ON u.id = n.user_id
		WHERE n.is_sent = 0
		AND n.dead_lettered_at IS NULL
		AND (n.next_attempt_at IS NULL OR n.next_attempt_at <= NOW())
		AND (n.lease_token IS NULL OR n.lease_expires_at IS NULL OR n.lease_expires_at <= NOW())
		ORDER BY n.created_date ASC, n.id ASC
		LIMIT " . max(0, (int)$limit);

	return db_query($sql, 'could not retrieve unsent notifications');
}

/**
 * Mark all notifications for a draft as read (used when draft is completed)
 *
 * @param int $draft_id Draft ID
 * @return void
 */
function mark_all_draft_notifications_read($draft_id)
{
	$sql = "UPDATE " . TB_PREF . "approval_notifications
		SET is_read = 1, read_date = NOW()
		WHERE draft_id = " . db_escape($draft_id) . "
		AND is_read = 0";

	db_query($sql, 'could not mark all draft notifications as read');
}
