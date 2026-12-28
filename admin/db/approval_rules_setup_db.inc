<?php
/**********************************************************************
	NotrinosERP-1.0 Approval Workflow System
	Admin Setup DB Helper Functions

	Provides additional DB helpers used by the approval rules admin pages
	that are not needed by the core approval service.
***********************************************************************/

/**
 * Get all transaction types that can have approval workflows.
 *
 * Returns array of trans_type => label pairs from $systypes_array,
 * filtered to only include transaction types that are typically
 * user-initiated (excludes system-generated types).
 *
 * @return array Associative array of trans_type => label
 */
function get_approvable_transaction_types()
{
	global $systypes_array;

	// Transaction types that support approval workflows
	$approvable_types = array(
		ST_JOURNAL,
		ST_BANKPAYMENT,
		ST_BANKDEPOSIT,
		ST_SALESINVOICE,
		ST_SALES_COMMISSION,
		ST_SALESRETURN,
		ST_CUSTCREDIT,
		ST_CUSTPAYMENT,
		ST_CUSTDELIVERY,
		ST_LOCTRANSFER,
		ST_INVADJUST,
		ST_PURCHORDER,
		ST_PURCHREQUISITION,
		ST_PURCHAGREEMENT,
		ST_SUPPINVOICE,
		ST_SUPPCREDIT,
		ST_SUPPAYMENT,
		ST_SUPPRECEIVE,
		ST_WORKORDER,
		ST_MANUISSUE,
		ST_MANURECEIVE,
		ST_SALESORDER,
		ST_SALESQUOTE,
		ST_SALESAGREEMENT,
		ST_PAYSLIP,
		// HRM core approval transactions
		ST_LEAVE_REQUEST,
		ST_OVERTIME_REQUEST,
		ST_PAYROLL_PERIOD,
		ST_EMPLOYEE_APPRAISAL,
		ST_WH_TRANSFER_ORDER,
		ST_WH_SCRAP,
		ST_WH_CYCLE_COUNT,
		ST_WH_MATERIAL_REQUEST,
		ST_RECALL_OUTCOME,
		ST_PROCUREMENTPLAN,
		ST_PURCHMATCHEXCEPTION,
		ST_VENDOR_EVALUATION,
		ST_LOAN_REQUEST,
		// Employee changes that are refused without a workflow for independent approval
		ST_HRM_LIFECYCLE_HIRE,
		ST_HRM_LIFECYCLE_REHIRE,
		ST_HRM_LIFECYCLE_CONFIRMATION,
		ST_HRM_LIFECYCLE_PROBATION_SCHEDULE,
		ST_HRM_LIFECYCLE_TRANSFER,
		ST_HRM_LIFECYCLE_PROMOTION,
		ST_HRM_LIFECYCLE_SALARY_REVISION,
		ST_HRM_LIFECYCLE_TRAINING_ASSIGNMENT,
		ST_HRM_LIFECYCLE_SUSPENSION,
		ST_HRM_LIFECYCLE_REINSTATEMENT,
		ST_HRM_LIFECYCLE_SEPARATION,
		ST_HRM_IDENTIFIER_VERIFICATION,
		ST_HRM_BANK_ACCOUNT_VERIFICATION,
		ST_HRM_BANK_PAYMENT_ELECTION,
		// Compensation awards and go-live decisions
		ST_HRM_COMPENSATION_AWARD,
		ST_HRM_COMPENSATION_OPENING_REVIEW,
		ST_HRM_COMPENSATION_GO_LIVE,
		// Benefit life events whose type needs approval
		ST_HRM_BENEFIT_LIFE_EVENT,
		// Payroll retro correction plans
		ST_HRM_PAYROLL_RETRO_PLAN,
		// Finance review of reconciled payroll journals
		ST_HRM_PAYROLL_GL_REVIEW,
	);

	$result = array();
	foreach ($approvable_types as $type) {
		if (isset($systypes_array[$type])) {
			$result[$type] = $systypes_array[$type];
		}
	}

	return $result;
}

/**
 * Get transaction types that do NOT yet have a workflow defined.
 *
 * Used to populate the "Add New Workflow" dropdown so that each
 * transaction type can only have one workflow.
 *
 * @return array Associative array of trans_type => label
 */
function get_available_transaction_types_for_workflow()
{
	$all_types = get_approvable_transaction_types();

	$sql = "SELECT trans_type FROM " . TB_PREF . "approval_workflows";
	$result = db_query($sql, 'could not get existing workflow types');

	$used_types = array();
	while ($row = db_fetch($result)) {
		$used_types[] = (int)$row['trans_type'];
	}

	$available = array();
	foreach ($all_types as $type => $label) {
		if (!in_array($type, $used_types)) {
			$available[$type] = $label;
		}
	}

	return $available;
}

/**
 * Get a formatted label for a transaction type constant.
 *
 * @param int $trans_type Transaction type constant
 * @return string         Human-readable label
 */
function get_trans_type_label($trans_type)
{
	global $systypes_array;

	return isset($systypes_array[$trans_type]) ? $systypes_array[$trans_type] : _('Unknown');
}

/**
 * Check if a workflow has any pending (unresolved) drafts.
 *
 * @param int $workflow_id Workflow ID
 * @return int             Number of pending drafts
 */
function count_workflow_pending_drafts($workflow_id)
{
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "approval_drafts
		WHERE workflow_id = " . db_escape($workflow_id) . "
		AND status = 0";

	$result = db_query($sql, 'could not count pending drafts');
	$row = db_fetch_row($result);

	return (int)$row[0];
}

/**
 * Get all security roles for the approval level dropdown.
 *
 * @param bool $active_only Only return active roles
 * @return array            Array of id => role name
 */
function get_security_roles_for_approval($active_only = true)
{
	$sql = "SELECT id, role, description FROM " . TB_PREF . "security_roles";
	if ($active_only) {
		$sql .= " WHERE inactive = 0";
	}
	$sql .= " ORDER BY role";

	$result = db_query($sql, 'could not get security roles');

	$roles = array();
	while ($row = db_fetch($result)) {
		$roles[$row['id']] = $row['role'] . ' - ' . $row['description'];
	}

	return $roles;
}

/**
 * Get all active delegations with user names.
 *
 * @param bool $active_only Only show active delegations
 * @return resource          DB result set
 */
function get_all_approval_delegations($active_only = true)
{
	$sql = "SELECT d.*,
		u_from.real_name AS from_user_name,
		u_to.real_name AS to_user_name
		FROM " . TB_PREF . "approval_delegations d
		LEFT JOIN " . TB_PREF . "users u_from ON u_from.id = d.from_user_id
		LEFT JOIN " . TB_PREF . "users u_to ON u_to.id = d.to_user_id";

	if ($active_only) {
		$sql .= " WHERE d.is_active = 1";
	}

	$sql .= " ORDER BY d.from_date DESC";

	return db_query($sql, 'could not get approval delegations');
}

/**
 * Get a single delegation record by ID.
 *
 * @param int $delegation_id Delegation ID
 * @return array|false       Delegation row or false
 */
function get_approval_delegation($delegation_id)
{
	$sql = "SELECT d.*,
		u_from.real_name AS from_user_name,
		u_to.real_name AS to_user_name
		FROM " . TB_PREF . "approval_delegations d
		LEFT JOIN " . TB_PREF . "users u_from ON u_from.id = d.from_user_id
		LEFT JOIN " . TB_PREF . "users u_to ON u_to.id = d.to_user_id
		WHERE d.id = " . db_escape($delegation_id);

	$result = db_query($sql, 'could not get delegation');

	return db_fetch($result);
}

/**
 * Delete a delegation record.
 *
 * @param int $delegation_id Delegation ID
 * @return void
 */
function delete_approval_delegation_record($delegation_id)
{
	$sql = "DELETE FROM " . TB_PREF . "approval_delegations
		WHERE id = " . db_escape($delegation_id);

	db_query($sql, 'could not delete delegation');
}

/**
 * Get all users for delegation dropdowns.
 *
 * @param bool $active_only Only return active users
 * @param bool $can_decide  Only return users who can open the Approval Dashboard, where requests are decided
 * @return array            Array of user_id => real_name
 */
function get_users_for_delegation($active_only = true, $can_decide = false)
{
	global $path_to_root;

	include_once($path_to_root . '/includes/approval/approval_delegation.inc');

	$sql = "SELECT u.id, u.real_name, u.login_id FROM " . TB_PREF . "users u
		LEFT JOIN " . TB_PREF . "security_roles sr ON sr.id = u.role_id
		WHERE " . ($can_decide ? approval_dashboard_users_sql() : ($active_only ? 'u.inactive = 0' : '1 = 1')) . "
		ORDER BY u.real_name";

	$result = db_query($sql, 'could not get users');

	$users = array();
	while ($row = db_fetch($result)) {
		$users[$row['id']] = $row['real_name'] . ' (' . $row['login_id'] . ')';
	}

	return $users;
}
