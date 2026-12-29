<?php
/**********************************************************************
	NotrinosERP-1.0 Approval Workflow System
	HRM Module Registration & Executors

	Registers Leave Request, Overtime Request, and Payroll Period
	transaction types for the approval workflow. Provides executor
	callbacks that process approved HRM drafts.

	PHP 5.6+ compatible.
***********************************************************************/

include_once($path_to_root . '/includes/approval/ui/approval_ui.inc');
include_once(dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_rehire_approval_db.inc');
$hrm_identifier_verification_request_source = $path_to_root . '/hrm/includes/db/person_identifier_verification_request_db.inc';
if (!is_file($hrm_identifier_verification_request_source))
	$hrm_identifier_verification_request_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/person_identifier_verification_request_db.inc';
if (is_file($hrm_identifier_verification_request_source))
	include_once($hrm_identifier_verification_request_source);
$hrm_bank_account_verification_request_source = $path_to_root . '/hrm/includes/db/person_bank_account_verification_request_db.inc';
if (!is_file($hrm_bank_account_verification_request_source))
	$hrm_bank_account_verification_request_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/person_bank_account_verification_request_db.inc';
if (is_file($hrm_bank_account_verification_request_source))
	include_once($hrm_bank_account_verification_request_source);
$hrm_bank_payment_election_source = $path_to_root . '/hrm/includes/db/person_bank_account_payment_election_db.inc';
if (!is_file($hrm_bank_payment_election_source))
	$hrm_bank_payment_election_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/person_bank_account_payment_election_db.inc';
if (is_file($hrm_bank_payment_election_source))
	include_once($hrm_bank_payment_election_source);
$hrm_lifecycle_transfer_source = $path_to_root . '/hrm/includes/db/lifecycle_transfer_command_db.inc';
if (!is_file($hrm_lifecycle_transfer_source))
	$hrm_lifecycle_transfer_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_transfer_command_db.inc';
if (is_file($hrm_lifecycle_transfer_source))
	include_once($hrm_lifecycle_transfer_source);
$hrm_lifecycle_separation_source = $path_to_root . '/hrm/includes/db/lifecycle_separation_command_db.inc';
if (!is_file($hrm_lifecycle_separation_source))
	$hrm_lifecycle_separation_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_separation_command_db.inc';
if (is_file($hrm_lifecycle_separation_source))
	include_once($hrm_lifecycle_separation_source);
$hrm_lifecycle_salary_revision_source = $path_to_root . '/hrm/includes/db/lifecycle_salary_revision_command_db.inc';
if (!is_file($hrm_lifecycle_salary_revision_source))
	$hrm_lifecycle_salary_revision_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_salary_revision_command_db.inc';
if (is_file($hrm_lifecycle_salary_revision_source))
	include_once($hrm_lifecycle_salary_revision_source);
$hrm_cmp_001_source = $path_to_root . '/hrm/includes/db/hrm_compensation_governance_db.inc';
if (!is_file($hrm_cmp_001_source))
	$hrm_cmp_001_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/hrm_compensation_governance_db.inc';
if (is_file($hrm_cmp_001_source))
	include_once($hrm_cmp_001_source);
$hrm_ben_001_enrollment_source = $path_to_root . '/hrm/includes/db/hrm_benefit_enrollment_db.inc';
if (!is_file($hrm_ben_001_enrollment_source))
	$hrm_ben_001_enrollment_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/hrm_benefit_enrollment_db.inc';
if (is_file($hrm_ben_001_enrollment_source))
	include_once($hrm_ben_001_enrollment_source);
$hrm_lifecycle_training_assignment_source = $path_to_root . '/hrm/includes/db/lifecycle_training_assignment_command_db.inc';
if (!is_file($hrm_lifecycle_training_assignment_source))
	$hrm_lifecycle_training_assignment_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_training_assignment_command_db.inc';
if (is_file($hrm_lifecycle_training_assignment_source))
	include_once($hrm_lifecycle_training_assignment_source);
$hrm_lifecycle_confirmation_source = $path_to_root . '/hrm/includes/db/lifecycle_confirmation_command_db.inc';
if (!is_file($hrm_lifecycle_confirmation_source))
	$hrm_lifecycle_confirmation_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_confirmation_command_db.inc';
if (is_file($hrm_lifecycle_confirmation_source))
	include_once($hrm_lifecycle_confirmation_source);
$hrm_lifecycle_probation_schedule_source = $path_to_root . '/hrm/includes/db/lifecycle_probation_schedule_command_db.inc';
if (!is_file($hrm_lifecycle_probation_schedule_source))
	$hrm_lifecycle_probation_schedule_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_probation_schedule_command_db.inc';
if (is_file($hrm_lifecycle_probation_schedule_source))
	include_once($hrm_lifecycle_probation_schedule_source);
$hrm_lifecycle_promotion_source = $path_to_root . '/hrm/includes/db/lifecycle_promotion_command_db.inc';
if (!is_file($hrm_lifecycle_promotion_source))
	$hrm_lifecycle_promotion_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_promotion_command_db.inc';
if (is_file($hrm_lifecycle_promotion_source))
	include_once($hrm_lifecycle_promotion_source);
$hrm_lifecycle_suspension_source = $path_to_root . '/hrm/includes/db/lifecycle_suspension_command_db.inc';
if (!is_file($hrm_lifecycle_suspension_source))
	$hrm_lifecycle_suspension_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_suspension_command_db.inc';
if (is_file($hrm_lifecycle_suspension_source))
	include_once($hrm_lifecycle_suspension_source);
$hrm_lifecycle_reinstatement_source = $path_to_root . '/hrm/includes/db/lifecycle_reinstatement_command_db.inc';
if (!is_file($hrm_lifecycle_reinstatement_source))
	$hrm_lifecycle_reinstatement_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_reinstatement_command_db.inc';
if (is_file($hrm_lifecycle_reinstatement_source))
	include_once($hrm_lifecycle_reinstatement_source);
$hrm_lifecycle_hire_source = $path_to_root . '/hrm/includes/db/lifecycle_hire_approval_db.inc';
if (!is_file($hrm_lifecycle_hire_source))
	$hrm_lifecycle_hire_source = dirname(dirname(dirname(dirname(__FILE__)))) . '/hrm/includes/db/lifecycle_hire_approval_db.inc';
if (is_file($hrm_lifecycle_hire_source))
	include_once($hrm_lifecycle_hire_source);

/**
 * Ensure HRM core approval transaction types have numbering metadata.
 *
 * @return void
 */
function ensure_hrm_approval_transaction_registration()
{
	static $is_registered = false;

	if ($is_registered || !function_exists('register_systype_db_info'))
		return;

	register_systype_db_info(ST_OVERTIME_REQUEST, array(
		TB_PREF . 'overtime_requests',
		null,
		'request_id',
		'request_id',
		'request_date'
	));

	register_systype_db_info(ST_PAYROLL_PERIOD, array(
		TB_PREF . 'payroll_periods',
		null,
		'period_id',
		'period_name',
		'created_date'
	));

	if (defined('ST_HRM_IDENTIFIER_VERIFICATION')) {
		register_systype_db_info(ST_HRM_IDENTIFIER_VERIFICATION, array(
			TB_PREF . 'hrm_person_identifier_verification_requests',
			null,
			'verification_request_id',
			'verification_request_id',
			'requested_at'
		));
	}

	if (defined('ST_HRM_BANK_ACCOUNT_VERIFICATION')) {
		register_systype_db_info(ST_HRM_BANK_ACCOUNT_VERIFICATION, array(
			TB_PREF . 'hrm_person_bank_account_verification_requests',
			null,
			'verification_request_id',
			'verification_request_id',
			'requested_at'
		));
	}

	if (defined('ST_HRM_BANK_PAYMENT_ELECTION')) {
		register_systype_db_info(ST_HRM_BANK_PAYMENT_ELECTION, array(
			TB_PREF . 'hrm_person_bank_payment_elections',
			null,
			'payment_election_id',
			'payment_election_id',
			'created_at'
		));
	}

	if (defined('ST_HRM_LIFECYCLE_TRANSFER')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_TRANSFER, array(
			TB_PREF . 'hrm_lifecycle_commands',
			null,
			'lifecycle_command_id',
			'lifecycle_command_id',
			'requested_at'
		));
	}

	if (defined('ST_HRM_LIFECYCLE_SEPARATION')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_SEPARATION, array(
			TB_PREF . 'hrm_lifecycle_commands',
			null,
			'lifecycle_command_id',
			'lifecycle_command_id',
			'requested_at'
		));
	}

	if (defined('ST_HRM_LIFECYCLE_SALARY_REVISION')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_SALARY_REVISION, array(
			TB_PREF . 'hrm_lifecycle_commands',
			null,
			'lifecycle_command_id',
			'lifecycle_command_id',
			'requested_at'
		));
	}

	// Compensation awards and go-live decisions reserve their approval numbers from their own source tables.
	if (defined('ST_HRM_COMPENSATION_AWARD')) {
		register_systype_db_info(ST_HRM_COMPENSATION_AWARD, array(
			TB_PREF . 'hrm_comp_award_commands', null, 'award_command_id', 'award_command_id', 'created_at'
		));
		ApprovalWorkflow::registerTransactionType(ST_HRM_COMPENSATION_AWARD, array(
			'label'          => _('Base Compensation Award'),
			'application'    => 'HRM',
			'executor'       => 'execute_approved_hrm_cmp_001_award',
			'rejector'       => 'reject_hrm_cmp_001_award_draft',
			'canceler'       => 'cancel_hrm_cmp_001_award_draft',
			'amount_getter'  => null,
			'draft_renderer' => null,
			'edit_url'       => '',
		));
	}
	if (defined('ST_HRM_COMPENSATION_OPENING_REVIEW')) {
		register_systype_db_info(ST_HRM_COMPENSATION_OPENING_REVIEW, array(
			TB_PREF . 'hrm_comp_opening_inventory', null, 'opening_inventory_id', 'opening_inventory_id', 'created_at'
		));
		ApprovalWorkflow::registerTransactionType(ST_HRM_COMPENSATION_OPENING_REVIEW, array(
			'label'          => _('Compensation Opening Review'),
			'application'    => 'HRM',
			'executor'       => 'execute_approved_compensation_opening_review',
			'amount_getter'  => null,
			'draft_renderer' => null,
			'edit_url'       => '',
			'independent_approval' => true,
		));
	}
	if (defined('ST_HRM_COMPENSATION_GO_LIVE')) {
		register_systype_db_info(ST_HRM_COMPENSATION_GO_LIVE, array(
			TB_PREF . 'hrm_comp_cutover_plans', null, 'cutover_plan_id', 'cutover_plan_id', 'created_at'
		));
		ApprovalWorkflow::registerTransactionType(ST_HRM_COMPENSATION_GO_LIVE, array(
			'label'          => _('Compensation Go-Live Approval'),
			'application'    => 'HRM',
			'executor'       => 'execute_approved_compensation_go_live',
			'amount_getter'  => null,
			'draft_renderer' => null,
			'edit_url'       => '',
			'independent_approval' => true,
		));
	}
	// Benefit life events whose type needs approval; approval numbers come from the requests.
	if (defined('ST_HRM_BENEFIT_LIFE_EVENT')) {
		register_systype_db_info(ST_HRM_BENEFIT_LIFE_EVENT, array(
			TB_PREF . 'hrm_ben_life_event_requests', null, 'life_event_request_id', 'life_event_request_id', 'created_at'
		));
		ApprovalWorkflow::registerTransactionType(ST_HRM_BENEFIT_LIFE_EVENT, array(
			'label'          => _('Benefit Life Event'),
			'application'    => 'HRM',
			'executor'       => 'execute_approved_benefit_life_event',
			'amount_getter'  => null,
			'draft_renderer' => null,
			'edit_url'       => '',
			'independent_approval' => true,
		));
	}
	// Payroll retro correction plans; approval numbers come from the plans.
	if (defined('ST_HRM_PAYROLL_RETRO_PLAN')) {
		register_systype_db_info(ST_HRM_PAYROLL_RETRO_PLAN, array(
			TB_PREF . 'hrm_pay_retro_plans', null, 'retro_plan_id', 'retro_plan_id', 'created_at'
		));
		ApprovalWorkflow::registerTransactionType(ST_HRM_PAYROLL_RETRO_PLAN, array(
			'label'          => _('Payroll Retro Correction Plan'),
			'application'    => 'HRM',
			'executor'       => 'execute_approved_payroll_retro_plan',
			'amount_getter'  => null,
			'draft_renderer' => null,
			'edit_url'       => '',
			'independent_approval' => true,
		));
	}
	// Finance review of reconciled payroll journals; approval numbers come from the reconciliations.
	if (defined('ST_HRM_PAYROLL_GL_REVIEW')) {
		register_systype_db_info(ST_HRM_PAYROLL_GL_REVIEW, array(
			TB_PREF . 'hrm_pay_gl_001_reconciliations', null, 'reconciliation_id', 'reconciliation_id', 'created_at'
		));
		ApprovalWorkflow::registerTransactionType(ST_HRM_PAYROLL_GL_REVIEW, array(
			'label'          => _('Payroll Journal Finance Review'),
			'application'    => 'HRM',
			'executor'       => 'execute_approved_payroll_gl_review',
			'amount_getter'  => null,
			'draft_renderer' => null,
			'edit_url'       => '',
			'independent_approval' => true,
		));
	}

if (defined('ST_HRM_LIFECYCLE_TRAINING_ASSIGNMENT')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_TRAINING_ASSIGNMENT, array(
			TB_PREF . 'hrm_lifecycle_commands',
			null,
			'lifecycle_command_id',
			'lifecycle_command_id',
			'requested_at'
		));
	}

	if (defined('ST_HRM_LIFECYCLE_CONFIRMATION')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_CONFIRMATION, array(
			TB_PREF . 'hrm_lifecycle_commands',
			null,
			'lifecycle_command_id',
			'lifecycle_command_id',
			'requested_at'
		));
	}

	if (defined('ST_HRM_LIFECYCLE_PROBATION_SCHEDULE')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_PROBATION_SCHEDULE, array(
			TB_PREF . 'hrm_lifecycle_commands',
			null,
			'lifecycle_command_id',
			'lifecycle_command_id',
			'requested_at'
		));
	}

	if (defined('ST_HRM_LIFECYCLE_PROMOTION')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_PROMOTION, array(
			TB_PREF . 'hrm_lifecycle_commands',
			null,
			'lifecycle_command_id',
			'lifecycle_command_id',
			'requested_at'
		));
	}

	if (defined('ST_HRM_LIFECYCLE_SUSPENSION')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_SUSPENSION, array(
			TB_PREF . 'hrm_lifecycle_commands', null, 'lifecycle_command_id',
			'lifecycle_command_id', 'requested_at'
		));
	}

	if (defined('ST_HRM_LIFECYCLE_REINSTATEMENT')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_REINSTATEMENT, array(
			TB_PREF . 'hrm_lifecycle_commands', null, 'lifecycle_command_id',
			'lifecycle_command_id', 'requested_at'
		));
	}

	if (defined('ST_HRM_LIFECYCLE_HIRE')) {
		register_systype_db_info(ST_HRM_LIFECYCLE_HIRE, array(
			TB_PREF . 'hrm_lifecycle_hire_commands', null, 'hire_command_id',
			'hire_command_id', 'requested_at'
		));
	}

    if (defined('ST_HRM_LIFECYCLE_REHIRE')) {
        register_systype_db_info(ST_HRM_LIFECYCLE_REHIRE, array(
            TB_PREF . 'hrm_lifecycle_commands', null, 'lifecycle_command_id',
            'lifecycle_command_id', 'requested_at'
        ));
    }

		register_systype_db_info(ST_EMPLOYEE_APPRAISAL, array(
			TB_PREF . 'employee_appraisals',
			null,
			'appraisal_id',
			null,
			'appraisal_date'
		));

	$is_registered = true;
}

ensure_hrm_approval_transaction_registration();

// =====================================================
// HELPER: Find approval draft linked to an HRM request
// =====================================================

/**
 * Find the active approval draft for an HRM request.
 *
 * HRM requests (leave, overtime) store the request_id inside the
 * draft_data JSON. This function searches for a pending approval
 * draft that references the given request_id for a specific type.
 *
 * @param int $trans_type  Transaction type (ST_LEAVE_REQUEST, ST_OVERTIME_REQUEST, ST_PAYROLL_PERIOD)
 * @param int $request_id  The HRM request/period ID
 * @return array|false     Draft row or false if not found
 */
function find_approval_draft_for_hrm_request($trans_type, $request_id)
{
	$key = ($trans_type == ST_PAYROLL_PERIOD) ? 'period_id' : 'request_id';

	$sql = "SELECT d.*, d.id AS draft_id FROM " . TB_PREF . "approval_drafts d
		WHERE d.trans_type = " . db_escape((int)$trans_type) . "
			AND d.status = " . APPROVAL_STATUS_PENDING . "
		ORDER BY d.id DESC";

	$result = db_query($sql, 'could not find approval draft for HRM request');
	while ($row = db_fetch($result)) {
		$draft_source = html_entity_decode(
			(string)$row['draft_data'],
			ENT_QUOTES,
			isset($_SESSION['language']->encoding)
				? $_SESSION['language']->encoding
				: 'UTF-8'
		);
		$draft_data = json_decode($draft_source, true);
		if (is_array($draft_data)
			&& isset($draft_data[$key])
			&& (int)$draft_data[$key] === (int)$request_id
		) {
			return $row;
		}
	}

	return false;
}

/**
 * Recover one pending leave request that has no approval draft.
 *
 * The existing leave row is locked before exact draft lookup and submission,
 * so retries return the same pending draft and concurrent recovery cannot
 * create a duplicate. The recovery actor is recorded in approval history.
 *
 * @param int $request_id Leave request ID
 * @return array Recovery result with status and message
 */
function reconcile_pending_leave_request_approval($request_id)
{
	if (!user_check_access('SA_LEAVEAPPROVE')) {
		return array(
			'status' => 'error',
			'message' => _('You do not have permission to recover leave approvals.'),
		);
	}

	$request_id = (int)$request_id;
	if ($request_id <= 0) {
		return array(
			'status' => 'error',
			'message' => _('Leave request was not found.'),
		);
	}

	global $path_to_root;
	include_once($path_to_root . '/hrm/includes/db/leave_request_db.inc');

	begin_transaction();
	$request = get_leave_request_for_update($request_id);
	if (!$request || (int)$request['status'] !== 0) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Only pending leave requests can be recovered.'),
		);
	}

	$existing = find_approval_draft_for_hrm_request(
		ST_LEAVE_REQUEST,
		$request_id
	);
	if ($existing) {
		commit_transaction();
		return array(
			'status' => 'already_pending',
			'draft_id' => (int)$existing['draft_id'],
			'message' => _('The leave request already has a pending approval draft.'),
		);
	}

	if (trim((string)$request['employee_id']) === ''
		|| (int)$request['leave_id'] <= 0
		|| (float)$request['days'] <= 0
		|| ((int)$request['half_day'] > 0
			&& $request['from_date'] !== $request['to_date'])
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The pending leave request must be corrected before recovery.'),
		);
	}

	$display_request = get_leave_request($request_id);
	if (!$display_request) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Leave request was not found.'),
		);
	}

	// Reserve the days now, so that a request nobody could approve is not sent to an approver.
	include_once($path_to_root . '/hrm/includes/db/leave_balance_db.inc');
	include_once($path_to_root . '/hrm/includes/db/hrm_leave_governance_db.inc');
	$reservation_error = null;
	if (hrm_lve_001_tables_ready()
		&& (user_check_access('SA_LEAVEREQUEST') || user_check_access('SA_HRM_EXECUTE_LEAVE_LEDGER'))
		&& hrm_lve_001_reserve_request($request_id, $reservation_error) === false
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => $reservation_error === 'legacy_request_units_do_not_match_governed_schedule'
				? _('The days of this request do not match the work schedule. Edit the request and update it, then recover it.')
				: sprintf(_('The leave approval could not be recovered because the leave check failed: %s'), $reservation_error),
		);
	}

	$draft_data = array(
		'request_id' => $request_id,
		'employee_id' => $request['employee_id'],
		'leave_id' => (int)$request['leave_id'],
		'from_date' => sql2date($request['from_date']),
		'to_date' => sql2date($request['to_date']),
		'days' => (float)$request['days'],
		'half_day' => (int)$request['half_day'],
		'reason' => $request['reason'],
		'employee_name' => $display_request['employee_name'],
		'leave_name' => $display_request['leave_name'],
	);
	$approval = get_approval_workflow_service();
	$result = $approval->submit(
		ST_LEAVE_REQUEST,
		$draft_data,
		(float)$request['days'],
		array(
			'summary' => sprintf(
				_('Recovered leave request #%d: %s days'),
				$request_id,
				(float)$request['days']
			),
		)
	);

	if (!isset($result['status'])
		|| !in_array($result['status'], array('pending', 'auto_approved'), true)
		|| empty($result['draft_id'])
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => approval_recovery_refusal_text(ST_LEAVE_REQUEST, _('The leave approval could not be recovered. No changes were committed.'), $result),
		);
	}

	$action_id = add_approval_action(
		(int)$result['draft_id'],
		'resubmit',
		null,
		0,
		_('Recovered pending leave request without an approval draft.')
	);
	if (!$action_id) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The leave approval recovery audit could not be recorded. No changes were committed.'),
		);
	}

	commit_transaction();
	$result['message'] = ($result['status'] === 'auto_approved')
		? _('The leave request was recovered and automatically approved.')
		: _('The leave request was recovered and submitted for approval.');
	return $result;
}

// ==============================================
// TRANSACTION TYPE REGISTRATIONS
// =====================================================

ApprovalWorkflow::registerTransactionType(ST_LEAVE_REQUEST, array(
	'approver_areas' => array('SA_HRM_EXECUTE_LEAVE_LEDGER'),
	'date_fields'    => array('from_date', 'to_date'),
	'label'          => _('Leave Request'),
	'application'    => 'HRM',
	'executor'       => 'execute_approved_leave_request',
	'rejector'       => 'reject_leave_request_draft',
	'canceler'       => 'cancel_leave_request_draft',
	'amount_getter'  => 'get_leave_request_draft_amount',
	'draft_renderer' => 'render_leave_request_draft',
	'edit_url'       => 'hrm/transactions/leave_request.php',
));

ApprovalWorkflow::registerTransactionType(ST_OVERTIME_REQUEST, array(
	'label'          => _('Overtime Request'),
	'application'    => 'HRM',
	'executor'       => 'execute_approved_overtime_request',
	'rejector'       => 'reject_overtime_request_draft',
	'canceler'       => 'cancel_overtime_request_draft',
	'amount_getter'  => 'get_overtime_request_draft_amount',
	'draft_renderer' => 'render_overtime_request_draft',
	'edit_url'       => 'hrm/transactions/overtime_request.php',
));

ApprovalWorkflow::registerTransactionType(ST_PAYROLL_PERIOD, array(
	'label'          => _('Payroll Period'),
	'application'    => 'HRM',
	'executor'       => 'execute_approved_payroll_period',
	'rejector'       => 'reject_payroll_period_draft',
	'canceler'       => 'cancel_payroll_period_draft',
	'action_validator' => 'validate_payroll_period_registered_action',
	'submitted'      => 'record_payroll_period_registered_submission',
	'amount_getter'  => 'get_payroll_period_draft_amount',
	'draft_renderer' => 'render_payroll_period_draft',
	'edit_url'       => 'hrm/transactions/payroll_approval.php',
));

// A payslip entered by hand. Payslips of a payroll period are covered by the approval of the period.
if (defined('ST_PAYSLIP'))
	ApprovalWorkflow::registerTransactionType(ST_PAYSLIP, array(
		'label'          => _('Payslip'),
		'application'    => 'HRM',
		'executor'       => 'Notrinos\Payroll\ManualPayslip::post',
		'amount_getter'  => 'Notrinos\Payroll\ManualPayslip::amount',
		'draft_renderer' => 'Notrinos\Payroll\ManualPayslip::show',
		'edit_url'       => 'hrm/transactions/payslip.php?NewPayslip=Yes',
	));

ApprovalWorkflow::registerTransactionType(ST_LOAN_REQUEST, array(
	'label'          => _('Loan Request'),
	'application'    => 'HRM',
	'executor'       => 'execute_approved_loan_request',
	'rejector'       => 'reject_loan_request_draft',
	'canceler'       => 'cancel_loan_request_draft',
	'amount_getter'  => 'get_loan_request_draft_amount',
	'draft_renderer' => 'render_loan_request_draft',
	'edit_url'       => 'hrm/transactions/loan_request.php',
));

ApprovalWorkflow::registerTransactionType(ST_EMPLOYEE_APPRAISAL, array(
	'label'          => _('Employee Appraisal'),
	'application'    => 'HRM',
	'executor'       => 'execute_approved_employee_appraisal',
	'rejector'       => 'reject_employee_appraisal_draft',
	'canceler'       => 'cancel_employee_appraisal_draft',
	'amount_getter'  => 'get_employee_appraisal_draft_amount',
	'draft_renderer' => 'render_employee_appraisal_draft',
	'edit_url'       => 'hrm/manage/appraisals.php',
));

if (defined('ST_HRM_IDENTIFIER_VERIFICATION')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_IDENTIFIER_VERIFICATION, array(
		'label'          => _('Identifier Verification Request'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_identifier_verification_request',
		'rejector'       => 'reject_identifier_verification_request_draft',
		'canceler'       => 'cancel_identifier_verification_request_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_BANK_ACCOUNT_VERIFICATION')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_BANK_ACCOUNT_VERIFICATION, array(
		'label'          => _('Bank Account Verification Request'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_bank_account_verification_request',
		'rejector'       => 'reject_bank_account_verification_request_draft',
		'canceler'       => 'cancel_bank_account_verification_request_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_BANK_PAYMENT_ELECTION')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_BANK_PAYMENT_ELECTION, array(
		'label'          => _('Bank Payment Election'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_bank_payment_election',
		'rejector'       => 'reject_bank_payment_election_draft',
		'canceler'       => 'cancel_bank_payment_election_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_TRANSFER')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_TRANSFER, array(
		'label'          => _('Employee Transfer Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_transfer',
		'rejector'       => 'reject_hrm_lifecycle_transfer_draft',
		'canceler'       => 'cancel_hrm_lifecycle_transfer_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_SEPARATION')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_SEPARATION, array(
		'label'          => _('Employee Separation Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_separation',
		'rejector'       => 'reject_hrm_lifecycle_separation_draft',
		'canceler'       => 'cancel_hrm_lifecycle_separation_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_SALARY_REVISION')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_SALARY_REVISION, array(
		'label'          => _('Employee Salary Revision Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_salary_revision',
		'rejector'       => 'reject_hrm_lifecycle_salary_revision_draft',
		'canceler'       => 'cancel_hrm_lifecycle_salary_revision_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_TRAINING_ASSIGNMENT')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_TRAINING_ASSIGNMENT, array(
		'label'          => _('Employee Training Assignment Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_training_assignment',
		'rejector'       => 'reject_hrm_lifecycle_training_assignment_draft',
		'canceler'       => 'cancel_hrm_lifecycle_training_assignment_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_CONFIRMATION')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_CONFIRMATION, array(
		'label'          => _('Employee Confirmation Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_confirmation',
		'rejector'       => 'reject_hrm_lifecycle_confirmation_draft',
		'canceler'       => 'cancel_hrm_lifecycle_confirmation_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_PROBATION_SCHEDULE')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_PROBATION_SCHEDULE, array(
		'label'          => _('Employee Probation Schedule Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_probation_schedule',
		'rejector'       => 'reject_hrm_lifecycle_probation_schedule_draft',
		'canceler'       => 'cancel_hrm_lifecycle_probation_schedule_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_PROMOTION')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_PROMOTION, array(
		'label'          => _('Employee Promotion Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_promotion',
		'rejector'       => 'reject_hrm_lifecycle_promotion_draft',
		'canceler'       => 'cancel_hrm_lifecycle_promotion_draft',
		'amount_getter'  => null,
		'draft_renderer' => null,
		'edit_url'       => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_SUSPENSION')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_SUSPENSION, array(
		'label'          => _('Employee Suspension Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_suspension',
		'rejector'       => 'reject_hrm_lifecycle_suspension_draft',
		'canceler'       => 'cancel_hrm_lifecycle_suspension_draft',
		'amount_getter'  => null, 'draft_renderer' => null, 'edit_url' => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_REINSTATEMENT')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_REINSTATEMENT, array(
		'label'          => _('Employee Reinstatement Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_reinstatement',
		'rejector'       => 'reject_hrm_lifecycle_reinstatement_draft',
		'canceler'       => 'cancel_hrm_lifecycle_reinstatement_draft',
		'amount_getter'  => null, 'draft_renderer' => null, 'edit_url' => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_HIRE')) {
	ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_HIRE, array(
		'label'          => _('Employee Hire Lifecycle Command'),
		'application'    => 'HRM',
		'executor'       => 'execute_approved_hrm_lifecycle_hire',
		'rejector'       => 'reject_hrm_lifecycle_hire_draft',
		'canceler'       => 'cancel_hrm_lifecycle_hire_draft',
		'amount_getter'  => null, 'draft_renderer' => null, 'edit_url' => '',
	));
}

if (defined('ST_HRM_LIFECYCLE_REHIRE')) {
    ApprovalWorkflow::registerTransactionType(ST_HRM_LIFECYCLE_REHIRE, array(
        'label' => _('Employee Rehire Lifecycle Command'),
        'application' => 'HRM',
        'executor' => 'execute_approved_hrm_lifecycle_rehire',
        'rejector' => 'reject_hrm_lifecycle_rehire_draft',
        'canceler' => 'cancel_hrm_lifecycle_rehire_draft',
        'amount_getter' => null, 'draft_renderer' => null, 'edit_url' => '',
    ));
}

// =====================================================
// EXECUTOR CALLBACKS
// =====================================================

/**
 * Execute an approved Leave Request draft.
 *
 * Approves the leave_request record, updates leave balance,
 * and syncs to leave_details table.
 *
 * @param array $draft_data         Decoded JSON draft data
 * @param int   $reserved_trans_no  Reserved transaction number
 * @param int   $draft_id           Approval draft ID
 * @return int|false Request ID or false on failure
 */
function execute_approved_leave_request($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;

	include_once($path_to_root . '/hrm/includes/db/leave_request_db.inc');
	include_once($path_to_root . '/hrm/includes/db/leave_balance_db.inc');
	include_once($path_to_root . '/hrm/includes/db/hrm_leave_governance_db.inc');
	include_once($path_to_root . '/hrm/includes/db/lifecycle_leave_request_suspension_consumer_db.inc');
	include_once($path_to_root . '/includes/db/domain_audit_db.inc');

	$request_id = isset($draft_data['request_id']) ? (int)$draft_data['request_id'] : 0;
	if ($request_id <= 0)
		return false;

	begin_transaction();

	$request = get_leave_request_for_update($request_id);
	if (!$request
		|| (int)$request['status'] !== 0
		|| trim((string)$request['employee_id']) === ''
		|| (int)$request['leave_id'] <= 0
		|| (float)$request['days'] <= 0
	) {
		cancel_transaction();
		return false;
	}

	if (!hrm_fnd_005_guard_leave_request_approval_range_for_update(
		$request['employee_id'],
		$request['from_date'],
		$request['to_date']
	)) {
		cancel_transaction();
		return false;
	}

	// Get the final approver remarks from approval actions
	$remarks = isset($draft_data['approval_remarks']) ? $draft_data['approval_remarks'] : '';

	if (hrm_lve_001_tables_ready() && !user_check_access('SA_HRM_EXECUTE_LEAVE_LEDGER')) {
		cancel_transaction();
		return \Notrinos\Core\WaitingDocument::refuse(\Notrinos\Core\ApprovalGuidance::decisionRefusal(array('trans_type' => ST_LEAVE_REQUEST)));
	}
	$lve_error = null;
	$lve_receipt = hrm_lve_001_reserve_request($request_id, $lve_error);
	if ($lve_receipt === false
		|| !hrm_lve_001_approve_request($request_id, (int)$draft_id, 'approval_system', $lve_error)
		|| !hrm_lve_001_with_terminal_status_write(function() use ($request_id, $remarks) {
			return approve_leave_request($request_id, 'approval_system', $remarks);
		})
	) {
		cancel_transaction();
		// Reasons in words have spaces, codes have none.
		return strpos((string)$lve_error, ' ') === false ? false : \Notrinos\Core\WaitingDocument::refuse($lve_error);
	}
	$request_after = get_leave_request($request_id);
	if (!$request_after || (int)$request_after['status'] !== 1) {
		cancel_transaction();
		return false;
	}
	$fiscal_year = get_leave_balance_fiscal_year_for_date($request['from_date']);
	if (!hrm_lve_001_sync_legacy_projection($request['employee_id'], (int)$request['leave_id'], $fiscal_year, $request['to_date'], $lve_error)) {
		cancel_transaction();
		return false;
	}

	// Record the verified terminal state before the same outer transaction commits.
	$audit_result = append_domain_audit_event(array(
		'legal_entity_id' => (int)$lve_receipt['legal_entity_id'],
		'entity_type'     => 'leave_request',
		'entity_key'      => array('request_id' => $request_id),
		'action'          => 'leave_request.approved',
		'reason_code'     => (int)$draft_id > 0
			? 'approval_workflow_terminal'
			: 'approval_direct_policy_terminal',
		'legacy_source'   => (int)$draft_id > 0 ? 'approval_drafts' : null,
		'legacy_id'       => (int)$draft_id > 0 ? (int)$draft_id : null,
		'before'          => $request,
		'after'           => $request_after,
		'restricted_diff' => array(
			'approval_draft_id' => (int)$draft_id,
			'changed_fields' => array(
				'approval_date',
				'approval_remarks',
				'approved_by',
				'hrm_leave_movements.consumption',
				'leave_balances.compatibility_projection',
				'status',
			),
			'mutation_kind' => 'approved',
			'restricted_values_stored' => false,
		),
	));

	if ($audit_result === false) {
		error_log(sprintf(
			'PAY-AUD-001: Leave request %d approval audit append failed: %s',
			$request_id,
			isset($GLOBALS['domain_audit_append_result'])
				? $GLOBALS['domain_audit_append_result']
				: 'unknown'
		));
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return $request_id;
}

/**
 * Apply one guarded leave rejection or cancellation with PAY-AUD evidence.
 *
 * @param array  $draft_data Decoded approval draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Terminal-action comments
 * @param int    $target_status Leave request status
 * @param string $action Domain-audit action
 * @param string $reason_code Domain-audit reason code
 * @param string $mutation_kind Restricted mutation classification
 * @return bool
 */
function transition_leave_request_approval_terminal(
	$draft_data,
	$draft_id,
	$comments,
	$target_status,
	$action,
	$reason_code,
	$mutation_kind
) {
	global $path_to_root;

	include_once($path_to_root . '/hrm/includes/db/leave_request_db.inc');
	include_once($path_to_root . '/hrm/includes/db/hrm_leave_governance_db.inc');
	include_once($path_to_root . '/includes/db/domain_audit_db.inc');

	$request_id = isset($draft_data['request_id']) ? (int)$draft_data['request_id'] : 0;
	if ($request_id <= 0
		|| (int)$draft_id <= 0
		|| !in_array((int)$target_status, array(2, 3), true)
	) {
		return false;
	}

	begin_transaction();

	$request = get_leave_request_for_update($request_id);
	if (!$request || (int)$request['status'] !== 0) {
		cancel_transaction();
		return false;
	}

	$lve_error = null;
	if (!hrm_lve_001_release_request_if_reserved($request_id, (int)$target_status === 2 ? 'approval_rejected' : 'approval_cancelled', $lve_error)) {
		cancel_transaction();
		return false;
	}
	$approved_by = isset($_SESSION['wa_current_user'])
		&& !empty($_SESSION['wa_current_user']->loginname)
			? $_SESSION['wa_current_user']->loginname
			: 'approval_system';
	$transitioned = hrm_lve_001_with_terminal_status_write(function() use ($target_status, $request_id, $approved_by, $comments) {
		return ((int)$target_status === 2)
			? reject_leave_request($request_id, $approved_by, $comments)
			: cancel_leave_request($request_id, $approved_by, $comments);
	});
	if (!$transitioned) {
		cancel_transaction();
		return false;
	}

	$request_after = get_leave_request_for_update($request_id);
	if (!$request_after || (int)$request_after['status'] !== (int)$target_status) {
		cancel_transaction();
		return false;
	}

	$audit_result = append_domain_audit_event(array(
		'legal_entity_id' => 0,
		'entity_type'     => 'leave_request',
		'entity_key'      => array('request_id' => $request_id),
		'action'          => $action,
		'reason_code'     => $reason_code,
		'legacy_source'   => 'approval_drafts',
		'legacy_id'       => (int)$draft_id,
		'before'          => $request,
		'after'           => $request_after,
		'restricted_diff' => array(
			'approval_draft_id' => (int)$draft_id,
			'changed_fields' => array(
				'approval_date',
				'approval_remarks',
				'approved_by',
				'leave_details.approval_status',
				'status',
			),
			'mutation_kind' => $mutation_kind,
			'restricted_values_stored' => false,
		),
	));
	if ($audit_result === false) {
		error_log(sprintf(
			'PAY-AUD-001: Leave request %d %s audit append failed: %s',
			$request_id,
			$mutation_kind,
			isset($GLOBALS['domain_audit_append_result'])
				? $GLOBALS['domain_audit_append_result']
				: 'unknown'
		));
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return true;
}

/**
 * Reject one pending leave request through its approval draft.
 *
 * @param array  $draft_data Decoded approval draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Rejection comments
 * @return bool
 */
function reject_leave_request_draft($draft_data, $draft_id, $comments)
{
	return transition_leave_request_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		2,
		'leave_request.rejected',
		'approval_workflow_rejection_terminal',
		'rejected'
	);
}

/**
 * Cancel one pending leave request through its approval draft.
 *
 * @param array  $draft_data Decoded approval draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Cancellation comments
 * @return bool
 */
function cancel_leave_request_draft($draft_data, $draft_id, $comments)
{
	return transition_leave_request_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		3,
		'leave_request.cancelled',
		'approval_submitter_cancellation_terminal',
		'cancelled'
	);
}

/**
 * SQL date of an overtime approval draft. The maker and the approver can use different date formats, and older drafts
 * hold only the date as the maker saw it.
 *
 * @param array $draft_data
 * @return string
 */
function overtime_draft_sql_date($draft_data) {
    if (isset($draft_data['date_sql']))
        return (string)$draft_data['date_sql'];

    return isset($draft_data['date']) ? date2sql($draft_data['date']) : '';
}

/**
 * Whether the reason of an overtime approval is that of the request. The request stores quotes and ampersands as HTML
 * entities, the approval holds plain text.
 *
 * @param array $draft_data Approval draft
 * @param array $request Stored request
 * @return bool
 */
function overtime_draft_reason_matches($draft_data, $request) {
    return isset($draft_data['reason']) && html_entity_decode((string)$draft_data['reason'], ENT_QUOTES, 'UTF-8')
        === html_entity_decode((string)$request['reason'], ENT_QUOTES, 'UTF-8');
}

/**
 * Execute an approved Overtime Request draft.
 *
 * HRM-TIM-002 records immutable request-approval custody. Request approval
 * does not write attendance.
 */
function execute_approved_overtime_request($draft_data, $reserved_trans_no, $draft_id)
{
    global $path_to_root;
    include_once($path_to_root . '/hrm/includes/db/overtime_request_db.inc');
    include_once($path_to_root . '/hrm/includes/db/hrm_overtime_governance_db.inc');
    include_once($path_to_root . '/includes/db/domain_audit_db.inc');
    $request_id = isset($draft_data['request_id']) ? (int)$draft_data['request_id'] : 0;
    if ($request_id <= 0) return false;
    begin_transaction();
    $request = get_overtime_request_for_update($request_id);
    $draft_date = overtime_draft_sql_date($draft_data);
    if (!$request || (int)$request['status'] !== 0 || trim((string)$request['employee_id']) === ''
        || (int)$request['overtime_id'] <= 0 || (float)$request['hours'] <= 0 || (float)$request['hours'] > 24
        || !isset($draft_data['employee_id']) || (string)$draft_data['employee_id'] !== (string)$request['employee_id']
        || !isset($draft_data['overtime_id']) || (int)$draft_data['overtime_id'] !== (int)$request['overtime_id']
        || $draft_date !== (string)$request['date'] || !isset($draft_data['hours'])
        || abs((float)$draft_data['hours'] - (float)$request['hours']) > 0.000001
        || !overtime_draft_reason_matches($draft_data, $request)) {
        cancel_transaction(); return false;
    }
    $GLOBALS['hrm_tim_002_overtime_approval_draft_id'] = (int)$draft_id;
    $refusal = '';
    $ok = approve_overtime_request($request_id, 'approval_system', $refusal);
    unset($GLOBALS['hrm_tim_002_overtime_approval_draft_id']);
    if (!$ok) {
        cancel_transaction();
        if ($refusal !== '')
            display_error($refusal);
        return false;
    }
    $request_after = get_overtime_request_for_update($request_id);
    $receipt_after = hrm_tim_002_get_overtime_request_receipt($request_id, true);
    if (!$request_after || (int)$request_after['status'] !== 1 || !$receipt_after
        || (int)$receipt_after['request_id'] !== $request_id
        || (int)$receipt_after['approval_draft_id'] !== (int)$draft_id) {
        cancel_transaction(); return false;
    }
    $audit_result = append_domain_audit_event(array(
        'legal_entity_id' => (int)$receipt_after['legal_entity_id'],
        'entity_type' => 'overtime_request', 'entity_key' => array('request_id' => $request_id),
        'action' => 'overtime_request.approved',
        'reason_code' => (int)$draft_id > 0 ? 'approval_workflow_terminal' : 'approval_direct_policy_terminal',
        'legacy_source' => (int)$draft_id > 0 ? 'approval_drafts' : null,
        'legacy_id' => (int)$draft_id > 0 ? (int)$draft_id : null,
        'before' => $request, 'after' => $request_after,
        'restricted_diff' => array(
            'approval_draft_id' => (int)$draft_id,
            'changed_fields' => array('approval_date','approved_by','hrm_time_overtime_request_receipt','status'),
            'mutation_kind' => 'approved', 'restricted_values_stored' => false,
        ),
    ));
    if ($audit_result === false) {
        error_log(sprintf('PAY-AUD-001: Overtime request %d approval audit append failed: %s',
            $request_id, isset($GLOBALS['domain_audit_append_result']) ? $GLOBALS['domain_audit_append_result'] : 'unknown'));
        cancel_transaction(); return false;
    }
    commit_transaction(); return $request_id;
}

/**
 * Apply one guarded overtime rejection or cancellation with PAY-AUD evidence.
 *
 * @param array  $draft_data Decoded approval draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Terminal-action comments
 * @param int    $target_status Overtime request status
 * @param string $action Domain-audit action
 * @param string $reason_code Domain-audit reason code
 * @param string $mutation_kind Restricted mutation classification
 * @return bool
 */
function transition_overtime_request_approval_terminal(
	$draft_data,
	$draft_id,
	$comments,
	$target_status,
	$action,
	$reason_code,
	$mutation_kind
) {
	global $path_to_root;

	include_once($path_to_root . '/hrm/includes/db/overtime_request_db.inc');
	include_once($path_to_root . '/includes/db/domain_audit_db.inc');

	$request_id = isset($draft_data['request_id'])
		? (int)$draft_data['request_id']
		: 0;
	if ($request_id <= 0
		|| (int)$draft_id <= 0
		|| !in_array((int)$target_status, array(2, 3), true)
	) {
		return false;
	}

	begin_transaction();

	$request = get_overtime_request_for_update($request_id);
	$draft_date = overtime_draft_sql_date($draft_data);
	if (!$request
		|| (int)$request['status'] !== 0
		|| trim((string)$request['employee_id']) === ''
		|| (int)$request['overtime_id'] <= 0
		|| trim((string)$request['date']) === ''
		|| (float)$request['hours'] <= 0
		|| (float)$request['hours'] > 24
		|| !isset($draft_data['employee_id'])
		|| (string)$draft_data['employee_id']
			!== (string)$request['employee_id']
		|| !isset($draft_data['overtime_id'])
		|| (int)$draft_data['overtime_id']
			!== (int)$request['overtime_id']
		|| $draft_date !== (string)$request['date']
		|| !isset($draft_data['hours'])
		|| abs(
			(float)$draft_data['hours'] - (float)$request['hours']
		) > 0.000001
		|| !overtime_draft_reason_matches($draft_data, $request)
	) {
		cancel_transaction();
		return false;
	}

	$terminal_actor = isset($_SESSION['wa_current_user'])
		&& !empty($_SESSION['wa_current_user']->loginname)
			? $_SESSION['wa_current_user']->loginname
			: 'approval_system';
	$transitioned = ((int)$target_status === 2)
		? reject_overtime_request(
			$request_id,
			$terminal_actor,
			0
		)
		: cancel_overtime_request(
			$request_id,
			$terminal_actor,
			0
		);
	if (!$transitioned) {
		cancel_transaction();
		return false;
	}

	$request_after = get_overtime_request_for_update($request_id);
	if (!$request_after
		|| (int)$request_after['status'] !== (int)$target_status
	) {
		cancel_transaction();
		return false;
	}

	$audit_result = append_domain_audit_event(array(
		'legal_entity_id' => 0,
		'entity_type'     => 'overtime_request',
		'entity_key'      => array('request_id' => $request_id),
		'action'          => $action,
		'reason_code'     => $reason_code,
		'legacy_source'   => 'approval_drafts',
		'legacy_id'       => (int)$draft_id,
		'before'          => $request,
		'after'           => $request_after,
		'restricted_diff' => array(
			'approval_draft_id' => (int)$draft_id,
			'changed_fields' => array(
				'approval_date',
				'approved_by',
				'status',
			),
			'mutation_kind' => $mutation_kind,
			'restricted_values_stored' => false,
		),
	));
	if ($audit_result === false) {
		error_log(sprintf(
			'PAY-AUD-001: Overtime request %d %s audit append failed: %s',
			$request_id,
			$mutation_kind,
			isset($GLOBALS['domain_audit_append_result'])
				? $GLOBALS['domain_audit_append_result']
				: 'unknown'
		));
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return true;
}

/**
 * Reject one pending overtime request through its approval draft.
 *
 * @param array  $draft_data Decoded approval draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Rejection comments
 * @return bool
 */
function reject_overtime_request_draft($draft_data, $draft_id, $comments)
{
	return transition_overtime_request_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		2,
		'overtime_request.rejected',
		'approval_workflow_rejection_terminal',
		'rejected'
	);
}

/**
 * Cancel one pending overtime request through its approval draft.
 *
 * @param array  $draft_data Decoded approval draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Cancellation comments
 * @return bool
 */
function cancel_overtime_request_draft($draft_data, $draft_id, $comments)
{
	return transition_overtime_request_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		3,
		'overtime_request.cancelled',
		'approval_submitter_cancellation_terminal',
		'cancelled'
	);
}

/**
 * Why a request that waits without an approval request could not be sent again: the missing rule or approver, in words.
 *
 * @param int $trans_type Document type
 * @param string $text What happened
 * @param array $result Answer of the approval workflow
 * @return string
 */
function approval_recovery_refusal_text($trans_type, $text, $result) {
	$reason = \Notrinos\Core\ApprovalGuidance::submissionRefusal($trans_type);
	if ($reason === '' && isset($result['status']) && $result['status'] === 'no_approvers')
		$reason = \Notrinos\Core\ApprovalGuidance::submissionFailure('no_approvers', $trans_type);
	return $reason === '' ? $text : $text.' '.$reason;
}

/**
 * What to set up before an overtime request can be sent for approval.
 *
 * @param array $result Answer of the approval workflow
 * @return string Starts with a space, or is empty when the user cannot correct it
 */
function overtime_submission_refusal_text($result) {
	return isset($result['status']) && $result['status'] === 'no_approvers'
		? ' '._('Nobody can approve it. Check the approver role in Approval Workflow Rules and the users of that role.') : '';
}

/**
 * Create an overtime request and send it for approval, or approve it at once when no approval is required.
 *
 * The caller owns the transaction, commits it when 'ok' is true and cancels it otherwise.
 *
 * @param string $employee_id Employee
 * @param int $overtime_id Overtime type
 * @param string $date Date (user date format)
 * @param float $hours Requested hours
 * @param string $reason Reason, as plain text
 * @return array 'ok' (bool), 'message' (string) and 'request_id' (int); 'reason' when a setting is missing
 */
function submit_new_overtime_request($employee_id, $overtime_id, $date, $hours, $reason) {
	$type = get_overtime_type($overtime_id, true);
	if (!$type || $type['inactive'])
		return array('ok' => false, 'message' => _('Choose an active overtime type. No request was created.'), 'request_id' => 0);
	$request_id = add_overtime_request($employee_id, $overtime_id, $date, $hours, $reason);
	$request = get_overtime_request($request_id);
	if (!$request)
		return array('ok' => false, 'message' => _('Overtime approval submission failed. No overtime request was created.'), 'request_id' => 0);

	$draft_data = array(
		'request_id'    => $request_id,
		'employee_id'   => $employee_id,
		'overtime_id'   => (int)$overtime_id,
		'date'          => $date,
		'date_sql'      => date2sql($date),
		'hours'         => $hours,
		'reason'        => $reason,
		'employee_name' => $request['employee_name'],
		'overtime_name' => $request['overtime_name'],
	);
	$approval = get_approval_workflow_service();
	if (!$approval->isApprovalRequired(ST_OVERTIME_REQUEST, $hours)) {
		$approved = execute_approved_overtime_request($draft_data, 0, 0) !== false;
		return array('ok' => $approved, 'request_id' => $request_id, 'message' => $approved
			? _('Overtime request has been created and auto-approved under the direct policy.')
			: _('Overtime approval failed. No overtime request was created.'));
	}

	$result = $approval->submit(ST_OVERTIME_REQUEST, $draft_data, $hours,
		array('summary' => sprintf(_('Overtime: %s, %.1f hours'), $date, $hours)));
	if ($result['status'] === 'auto_approved')
		return array('ok' => true, 'request_id' => $request_id, 'message' => _('Overtime request has been created and automatically approved.'));
	if ($result['status'] === 'pending')
		return array('ok' => true, 'request_id' => $request_id, 'message' => sprintf(
			_('Overtime request has been submitted for approval. Draft #%d, Reference: %s'), $result['draft_id'], $result['reference']));

	return array('ok' => false, 'request_id' => 0, 'message' => _('Overtime approval submission failed. No overtime request was created.')
		.overtime_submission_refusal_text($result), 'reason' => overtime_submission_refusal_text($result));
}

/**
 * Change a pending overtime request.
 *
 * The approver decides about the values that were sent. A request that waits for approval is therefore cancelled and
 * sent again with the new values. An old request that was never sent is only corrected.
 *
 * @param int $request_id Pending request
 * @param int $overtime_id Overtime type
 * @param string $date Date (user date format)
 * @param float $hours Requested hours
 * @param string $reason Reason, as plain text
 * @return array 'ok' (bool) and 'message' (string)
 */
function revise_pending_overtime_request($request_id, $overtime_id, $date, $hours, $reason) {
	$refused = array('ok' => false, 'message' => _('Only pending overtime requests can be changed.'));
	$request = get_overtime_request($request_id);
	if (!$request || (int)$request['status'] !== 0)
		return $refused;

	$draft = find_approval_draft_for_hrm_request(ST_OVERTIME_REQUEST, (int)$request_id);
	begin_transaction();
	$type = get_overtime_type($overtime_id, true);
	if (!$type || $type['inactive']) {
		cancel_transaction();
		return array('ok' => false, 'message' => _('Choose an active overtime type. The original request was not changed.'));
	}
	if (!$draft) {
		$request = get_overtime_request_for_update($request_id);
		if (!$request || (int)$request['status'] !== 0
			|| find_approval_draft_for_hrm_request(ST_OVERTIME_REQUEST, (int)$request_id)) {
			cancel_transaction();
			return $refused;
		}
		update_overtime_request($request_id, $overtime_id, $date, $hours, $reason);
		commit_transaction();
		return array('ok' => true, 'message' => _('Overtime request has been updated.'));
	}
	if ((int)$request['overtime_id'] === (int)$overtime_id && (string)$request['date'] === date2sql($date)
		&& abs((float)$request['hours'] - (float)$hours) < 0.000001
		&& html_entity_decode((string)$request['reason'], ENT_QUOTES, 'UTF-8') === $reason) {
		cancel_transaction();
		return array('ok' => true, 'message' => _('The overtime request was not changed. It still waits for approval.'));
	}

	// The workflow locks the approval before the request, as an approver does, and checks that both are still pending.
	$cancelled = get_approval_workflow_service()->cancel((int)$draft['draft_id'], _('Replaced by a changed overtime request.'));
	if (!isset($cancelled['status']) || $cancelled['status'] !== 'cancelled') {
		cancel_transaction();
		return array('ok' => false, 'message' => isset($cancelled['message']) ? $cancelled['message']
			: _('The overtime request could not be changed.'));
	}
	$result = submit_new_overtime_request($request['employee_id'], $overtime_id, $date, $hours, $reason);
	if (!$result['ok']) {
		cancel_transaction();
		return array('ok' => false, 'message' => _('The changed overtime request could not be sent for approval. The original request still waits for approval.')
			.(isset($result['reason']) ? $result['reason'] : ''));
	}
	commit_transaction();
	return array('ok' => true, 'message' => sprintf(_('Overtime request #%d was cancelled and replaced by #%d.'), $request_id, $result['request_id'])
		.' '.$result['message']);
}

/**
 * Recover one pending overtime request that has no approval draft.
 *
 * The existing overtime row is locked before exact draft lookup and
 * submission, so retries return the same pending draft and concurrent
 * recovery cannot create a duplicate. The recovery actor is recorded
 * in approval history.
 *
 * @param int $request_id Overtime request ID
 * @return array Recovery result with status and message
 */
function reconcile_pending_overtime_request_approval($request_id)
{
	if (!user_check_access('SA_OVERTIMEAPPROVE')) {
		return array(
			'status' => 'error',
			'message' => _('You do not have permission to recover overtime approvals.'),
		);
	}

	$request_id = (int)$request_id;
	if ($request_id <= 0) {
		return array(
			'status' => 'error',
			'message' => _('Overtime request was not found.'),
		);
	}

	global $path_to_root;
	include_once($path_to_root . '/hrm/includes/db/overtime_request_db.inc');

	begin_transaction();
	$request = get_overtime_request_for_update($request_id);
	if (!$request || (int)$request['status'] !== 0) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Only pending overtime requests can be recovered.'),
		);
	}

	$existing = find_approval_draft_for_hrm_request(
		ST_OVERTIME_REQUEST,
		$request_id
	);
	if ($existing) {
		commit_transaction();
		return array(
			'status' => 'already_pending',
			'draft_id' => (int)$existing['draft_id'],
			'message' => _('The overtime request already has a pending approval draft.'),
		);
	}

	if (trim((string)$request['employee_id']) === ''
		|| (int)$request['overtime_id'] <= 0
		|| (float)$request['hours'] <= 0
		|| (float)$request['hours'] > 24
		|| trim((string)$request['date']) === ''
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The pending overtime request must be corrected before recovery.'),
		);
	}

	$display_request = get_overtime_request($request_id);
	if (!$display_request) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Overtime request was not found.'),
		);
	}

	$draft_data = array(
		'request_id'    => $request_id,
		'employee_id'   => $request['employee_id'],
		'overtime_id'   => (int)$request['overtime_id'],
		'date'          => sql2date($request['date']),
		'date_sql'      => $request['date'],
		'hours'         => (float)$request['hours'],
		'reason'        => $request['reason'],
		'employee_name' => $display_request['employee_name'],
		'overtime_name' => $display_request['overtime_name'],
	);
	$approval = get_approval_workflow_service();
	$result = $approval->submit(
		ST_OVERTIME_REQUEST,
		$draft_data,
		(float)$request['hours'],
		array(
			'summary' => sprintf(
				_('Recovered overtime request #%d: %.1f hours'),
				$request_id,
				(float)$request['hours']
			),
		)
	);

	if (!isset($result['status'])
		|| !in_array($result['status'], array('pending', 'auto_approved'), true)
		|| empty($result['draft_id'])
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The overtime approval could not be recovered. No changes were committed.')
				.overtime_submission_refusal_text($result),
		);
	}

	$action_id = add_approval_action(
		(int)$result['draft_id'],
		'resubmit',
		null,
		0,
		_('Recovered pending overtime request without an approval draft.')
	);
	if (!$action_id) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The overtime approval recovery audit could not be recorded. No changes were committed.'),
		);
	}

	commit_transaction();
	$result['message'] = ($result['status'] === 'auto_approved')
		? _('The overtime request was recovered and automatically approved.')
		: _('The overtime request was recovered and submitted for approval.');
	return $result;
}

/**
 * Return true when a payroll-period draft exactly matches the locked source row.
 *
 * Rejection and submitter cancellation intentionally retain the period in
 * Calculated status. Exact matching prevents a stale approval draft from
 * terminating against a materially changed payroll period.
 *
 * @param array $draft_data
 * @param array $period
 * @return bool
 */
function payroll_period_draft_matches_row($draft_data, $period)
{
	$required = array(
		'period_id',
		'period_name',
		'from_date',
		'to_date',
		'total_gross',
		'total_deductions',
		'total_net',
		'department_id',
	);
	foreach ($required as $field) {
		if (!array_key_exists($field, $draft_data))
			return false;
	}

	$period_id_value = $draft_data['period_id'];
	if (!is_int($period_id_value)
		&& (!is_string($period_id_value)
			|| preg_match('/^[0-9]+$/D', $period_id_value) !== 1)
	) {
		return false;
	}
	foreach (array('period_name', 'from_date', 'to_date') as $text_field) {
		if (!is_string($draft_data[$text_field]))
			return false;
	}

	foreach (array(
		'total_gross',
		'total_deductions',
		'total_net',
	) as $amount_field) {
		$amount_value = $draft_data[$amount_field];
		if ((!is_int($amount_value)
				&& !is_float($amount_value)
				&& (!is_string($amount_value)
					|| trim($amount_value) !== $amount_value
					|| !is_numeric($amount_value)))
			|| is_nan((float)$amount_value)
			|| is_infinite((float)$amount_value)
		) {
			return false;
		}
	}

	$department_value = $draft_data['department_id'];
	if ($department_value !== null
		&& $department_value !== ''
		&& !is_int($department_value)
		&& (!is_string($department_value)
			|| preg_match('/^[0-9]+$/D', $department_value) !== 1)
	) {
		return false;
	}

	$draft_department = $draft_data['department_id'] === null
		|| $draft_data['department_id'] === ''
			? null : (int)$draft_data['department_id'];
	$row_department = !isset($period['department_id'])
		|| $period['department_id'] === ''
			? null : (int)$period['department_id'];

	return (int)$draft_data['period_id'] === (int)$period['period_id']
		&& trim((string)$period['period_name']) !== ''
		&& (string)$period['from_date'] !== ''
		&& (string)$period['to_date'] !== ''
		&& (string)$period['from_date'] <= (string)$period['to_date']
		&& (string)$draft_data['period_name'] === (string)$period['period_name']
		&& (string)$draft_data['from_date'] === (string)$period['from_date']
		&& (string)$draft_data['to_date'] === (string)$period['to_date']
		&& abs(
			(float)$draft_data['total_gross']
			- (float)$period['total_gross']
		) <= 0.000001
		&& abs(
			(float)$draft_data['total_deductions']
			- (float)$period['total_deductions']
		) <= 0.000001
		&& abs(
			(float)$draft_data['total_net']
			- (float)$period['total_net']
		) <= 0.000001
		&& $draft_department === $row_department;
}

/**
 * Return true when immutable payroll-period draft identity matches the row.
 *
 * Bound drafts may be rejected/cancelled after result/control drift so an
 * authorized actor can close the stale workflow item and resubmit. This helper
 * deliberately ignores monetary totals but retains strict period identity,
 * dates, and nullable department validation.
 *
 * @param array $draft_data
 * @param array $period
 * @return bool
 */
function payroll_period_draft_identity_matches_row($draft_data, $period)
{
	if (!is_array($draft_data) || !is_array($period))
		return false;

	$identity_draft = $draft_data;
	foreach (array('total_gross', 'total_deductions', 'total_net') as $field)
		$identity_draft[$field] = isset($period[$field]) ? $period[$field] : 0;

	return payroll_period_draft_matches_row($identity_draft, $period);
}

/**
 * Execute an approved Payroll Period draft with PAY-AUD evidence.
 *
 * Locks the payroll period row, validates draft/period agreement,
 * approves, reconciles totals, and appends a minimized audit event
 * through the existing PAY-AUD gateway in one transaction.
 * Failure rolls back approval, status, totals, audit, reserved-
 * number, and notification work.
 *
 * @param array $draft_data         Decoded JSON draft data
 * @param int   $reserved_trans_no  Reserved transaction number
 * @param int   $draft_id           Approval draft ID
 * @return int|false Period ID or false on failure
 */
/** Detect any native version marker so a partial native payload cannot fall through to legacy authority. */
function payroll_period_is_native_approval_draft($data)
{
    return is_array($data) && (array_key_exists('pay_glb_001_native_approval_schema',$data)
        || (isset($data['pay_core_010_projection_contract_version']) && $data['pay_core_010_projection_contract_version']==='native-result-v2'));
}

/** Delegate only native payloads to fresh source-purpose checks; keep legacy action rules. */
function validate_payroll_period_registered_action($action,$data,$draft,$service,$comments='')
{
    if (!payroll_period_is_native_approval_draft($data)) return true;
    global $path_to_root;
    require_once $path_to_root.'/hrm/includes/db/payroll_native_approval_db.inc';
    return pay_glb_001_native_approval_validate($action,$data,$draft,$service,$comments);
}

/** Add native source custody only after actual central submission has succeeded in its transaction. */
function record_payroll_period_registered_submission($data,$draft_id)
{
    if (!payroll_period_is_native_approval_draft($data)) return true;
    global $path_to_root;
    require_once $path_to_root.'/hrm/includes/db/payroll_native_approval_db.inc';
    return pay_glb_001_native_approval_submitted($data,$draft_id);
}

/**
 * Shared-workflow executor of a payroll retro correction plan. On final approval it records the plan approval with the
 * final approver as checker; the retro writers are loaded only when a plan is decided.
 *
 * @param array $draft_data Draft payload: retro_plan_id and plan_sha256
 * @param int $reserved_trans_no Reserved approval number (not used)
 * @param int $draft_id Shared approval draft id
 * @return int|false Retro approval id, or false to refuse the approval
 */
function execute_approved_payroll_retro_plan($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;
	require_once $path_to_root.'/hrm/includes/db/payroll_retro_governance_db.inc';
	return payroll_retro_plan_record_approval($draft_data, $draft_id);
}

/**
 * Shared-workflow executor of the finance review of a reconciled payroll journal. On final approval it records the
 * review with the final approver as reviewer; the payroll GL writers are loaded only when a review is decided.
 *
 * @param array $draft_data Draft payload: reconciliation_id and reconciliation_sha256
 * @param int $reserved_trans_no Reserved approval number (not used)
 * @param int $draft_id Shared approval draft id
 * @return int|false Review id, or false to refuse the approval
 */
function execute_approved_payroll_gl_review($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;
	require_once $path_to_root.'/hrm/includes/db/payroll_journal_runtime_db.inc';
	return payroll_gl_review_record_approval($draft_data, $draft_id);
}

/** Execute the explicit native terminal or preserve the original legacy payroll terminal. */
function execute_approved_payroll_period($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;
	if (payroll_period_is_native_approval_draft($draft_data)) {
		require_once $path_to_root.'/hrm/includes/db/payroll_native_approval_db.inc';
		return pay_glb_001_native_approval_terminal($draft_data,$reserved_trans_no,$draft_id);
	}

	include_once($path_to_root . '/hrm/includes/db/payroll_db.inc');
	include_once($path_to_root . '/hrm/includes/db/payroll_result_approval_governance_db.inc');
	include_once($path_to_root . '/includes/db/domain_audit_db.inc');

	$period_id = isset($draft_data['period_id']) ? (int)$draft_data['period_id'] : 0;
	if ($period_id <= 0)
		return false;

	begin_transaction();

	$period = get_payroll_period_for_update($period_id);
	if (!$period
		|| (int)$period['status'] !== 1
	) {
		cancel_transaction();
		return false;
	}

	if ((int)$draft_id > 0
		&& (
			!isset($draft_data['period_name'])
			|| (string)$draft_data['period_name'] !== (string)$period['period_name']
			|| !isset($draft_data['from_date'])
			|| (string)$draft_data['from_date'] !== (string)$period['from_date']
			|| !isset($draft_data['to_date'])
			|| (string)$draft_data['to_date'] !== (string)$period['to_date']
			|| !isset($draft_data['total_gross'])
			|| !isset($draft_data['total_deductions'])
			|| !isset($draft_data['total_net'])
		)
	) {
		cancel_transaction();
		return false;
	}

	if (!update_payroll_period_totals($period_id)) {
		cancel_transaction();
		return false;
	}

	$period_reconciled = get_payroll_period_for_update($period_id);
	if (!$period_reconciled
		|| (int)$period_reconciled['status'] !== 1
		|| ((int)$draft_id > 0
			&& (
				abs(
					(float)$draft_data['total_gross']
					- (float)$period_reconciled['total_gross']
				) > 0.000001
				|| abs(
					(float)$draft_data['total_deductions']
					- (float)$period_reconciled['total_deductions']
				) > 0.000001
				|| abs(
					(float)$draft_data['total_net']
					- (float)$period_reconciled['total_net']
				) > 0.000001
			)
		)
	) {
		cancel_transaction();
		return false;
	}

	$binding_version = isset($draft_data['approval_binding_version'])
		? (string)$draft_data['approval_binding_version'] : '';
	if (!payroll_period_approval_binding_version_supported($binding_version)) {
		cancel_transaction();
		return false;
	}

	$approval_binding = build_payroll_period_approval_binding(
		$period_reconciled,
		true,
		$binding_version
	);
	if (!payroll_period_approval_binding_matches_draft(
		$draft_data,
		$approval_binding
	)) {
		cancel_transaction();
		return false;
	}

	$pay_core_010_approval = hrm_pay_core_010_verify_and_record_approval(
		$period_id,
		$draft_data,
		$draft_id,
		$pay_core_010_approval_error
	);
	if ($pay_core_010_approval === false) {
		error_log('PAY-CORE-010 approval verification failed: ' . (string)$pay_core_010_approval_error);
		if ($pay_core_010_approval_error === 'pay_core_010_approval_access_denied' && class_exists('ApprovalWorkflow', false))
			ApprovalWorkflow::explainRefusal(sprintf(_('Your access role needs "%s" to approve this payroll. Nothing was changed.'),
				$GLOBALS['security_areas']['SA_HRM_APPROVE_PAY_CORE_RESULT'][1]));
		cancel_transaction();
		return false;
	}

	if (!update_payroll_period_status($period_id, 2, 1)) {
		cancel_transaction();
		return false;
	}

	$period_after = get_payroll_period_for_update($period_id);
	if (!$period_after || (int)$period_after['status'] !== 2) {
		cancel_transaction();
		return false;
	}

	$audit_result = append_domain_audit_event(array(
		'legal_entity_id' => 0,
		'entity_type'     => 'payroll_period',
		'entity_key'      => array('period_id' => $period_id),
		'action'          => 'payroll_period.approved',
		'reason_code'     => (int)$draft_id > 0
			? 'approval_workflow_terminal'
			: 'approval_direct_policy_terminal',
		'legacy_source'   => (int)$draft_id > 0 ? 'approval_drafts' : null,
		'legacy_id'       => (int)$draft_id > 0 ? (int)$draft_id : null,
		'before'          => $period,
		'after'           => $period_after,
		'restricted_diff' => array(
			'approval_draft_id' => (int)$draft_id,
			'changed_fields' => array(
				'approval_date',
				'approved_by',
				'status',
				'total_gross',
				'total_deductions',
				'total_net',
				'total_employer_cost',
			),
			'mutation_kind' => 'approved',
			'approval_binding_contract' => $approval_binding['contract'],
			'approval_binding_version' => $approval_binding['version'],
			'approval_hash_verified' => true,
			'restricted_values_stored' => false,
		),
	));

	if ($audit_result === false) {
		error_log(sprintf(
			'PAY-AUD-001: Payroll period %d approval audit append failed: %s',
			$period_id,
			isset($GLOBALS['domain_audit_append_result'])
				? $GLOBALS['domain_audit_append_result']
				: 'unknown'
		));
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return $period_id;
}

/**
 * Record a rejected or submitter-cancelled payroll-period approval terminal.
 *
 * The source period remains Calculated (status 1). Rejection/cancellation is
 * an approval-draft outcome, not a payroll void or recalculation command. The
 * immutable source identity must agree. Legacy unbound drafts still require an
 * exact payload match; bound drafts may terminate after drift or malformed
 * binding evidence so they can never be approved yet do not become stranded.
 * PAY-AUD evidence is appended in the same transaction as the workflow terminal.
 *
 * @param array  $draft_data Decoded approval draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Terminal comments (kept in approval history)
 * @param string $action Domain-audit action
 * @param string $reason_code Domain-audit reason code
 * @param string $mutation_kind Restricted mutation classification
 * @return bool
 */
function transition_payroll_period_approval_terminal(
	$draft_data,
	$draft_id,
	$comments,
	$action,
	$reason_code,
	$mutation_kind
) {
	global $path_to_root;

	include_once($path_to_root . '/hrm/includes/db/payroll_db.inc');
	include_once($path_to_root . '/includes/db/domain_audit_db.inc');

	$period_id = isset($draft_data['period_id'])
		? (int)$draft_data['period_id'] : 0;
	if ($period_id <= 0 || (int)$draft_id <= 0)
		return false;

	begin_transaction();

	$period = get_payroll_period_for_update($period_id);
	if (!$period || (int)$period['status'] !== 1) {
		cancel_transaction();
		return false;
	}

	$source_totals_match = payroll_period_draft_matches_row(
		$draft_data,
		$period
	);
	$identity_matches = payroll_period_draft_identity_matches_row(
		$draft_data,
		$period
	);
	$binding_draft_state = payroll_period_approval_binding_draft_state(
		$draft_data
	);

	if ($binding_draft_state === 'absent') {
		if (!$source_totals_match) {
			cancel_transaction();
			return false;
		}
		$approval_binding_state = 'legacy_unbound_terminal_recovery';
	} else {
		if (!$identity_matches) {
			cancel_transaction();
			return false;
		}

		$approval_binding = build_payroll_period_approval_binding($period, true);
		if ($binding_draft_state === 'well_formed'
			&& $source_totals_match
			&& payroll_period_approval_binding_matches_draft(
				$draft_data,
				$approval_binding
			)
		) {
			$approval_binding_state = 'verified';
		} elseif ($binding_draft_state === 'well_formed') {
			$approval_binding_state = 'drifted_bound_terminal_recovery';
		} else {
			$approval_binding_state = 'malformed_bound_terminal_recovery';
		}
	}

	$audit_result = append_domain_audit_event(array(
		'legal_entity_id' => 0,
		'entity_type'     => 'payroll_period',
		'entity_key'      => array('period_id' => $period_id),
		'action'          => $action,
		'reason_code'     => $reason_code,
		'legacy_source'   => 'approval_drafts',
		'legacy_id'       => (int)$draft_id,
		'before'          => $period,
		'after'           => $period,
		'restricted_diff' => array(
			'approval_draft_id' => (int)$draft_id,
			'changed_fields' => array(),
			'mutation_kind' => $mutation_kind,
			'source_status_retained' => 1,
			'source_totals_match' => (bool)$source_totals_match,
			'approval_binding_state' => $approval_binding_state,
			'restricted_values_stored' => false,
		),
	));
	if ($audit_result === false) {
		error_log(sprintf(
			'PAY-AUD-001: Payroll period %d %s audit append failed: %s',
			$period_id,
			$mutation_kind,
			isset($GLOBALS['domain_audit_append_result'])
				? $GLOBALS['domain_audit_append_result']
				: 'unknown'
		));
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return true;
}

/**
 * Reject one calculated payroll period through its pending approval draft.
 *
 * @param array  $draft_data
 * @param int    $draft_id
 * @param string $comments
 * @return bool
 */
function reject_payroll_period_draft($draft_data, $draft_id, $comments)
{
	if (payroll_period_is_native_approval_draft($draft_data)) {
		global $path_to_root;
		require_once $path_to_root.'/hrm/includes/db/payroll_native_approval_db.inc';
		return pay_glb_001_native_approval_negative_terminal($draft_data,$draft_id,'reject',$comments);
	}
	return transition_payroll_period_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		'payroll_period.rejected',
		'approval_workflow_rejection_terminal',
		'rejected'
	);
}

/**
 * Cancel one calculated payroll period through its submitter-owned draft.
 *
 * @param array  $draft_data
 * @param int    $draft_id
 * @param string $comments
 * @return bool
 */
function cancel_payroll_period_draft($draft_data, $draft_id, $comments)
{
	if (payroll_period_is_native_approval_draft($draft_data)) {
		global $path_to_root;
		require_once $path_to_root.'/hrm/includes/db/payroll_native_approval_db.inc';
		return pay_glb_001_native_approval_negative_terminal($draft_data,$draft_id,'cancel',$comments);
	}
	return transition_payroll_period_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		'payroll_period.cancelled',
		'approval_submitter_cancellation_terminal',
		'cancelled'
	);
}

/**
 * Recover one calculated payroll period that has no approval draft.
 *
 * The existing period row is locked before exact draft lookup and
 * submission, so retries return the same pending draft and concurrent
 * recovery cannot create a duplicate. The recovery actor is recorded
 * in approval history.
 *
 * @param int $period_id Payroll period ID
 * @return array Recovery result with status and message
 */
function reconcile_pending_payroll_period_approval($period_id)
{
	if (!user_check_access('SA_PAYROLLAPPROVE')) {
		return array(
			'status' => 'error',
			'message' => _('You do not have permission to recover payroll period approvals.'),
		);
	}

	$period_id = (int)$period_id;
	if ($period_id <= 0) {
		return array(
			'status' => 'error',
			'message' => _('Payroll period was not found.'),
		);
	}

	global $path_to_root;
	include_once($path_to_root . '/hrm/includes/db/payroll_db.inc');
	include_once($path_to_root . '/hrm/includes/db/payroll_result_approval_governance_db.inc');

	begin_transaction();
	$period = get_payroll_period_for_update($period_id);
	if (!$period || (int)$period['status'] !== 1) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Only calculated payroll periods can be recovered.'),
		);
	}

	$existing = find_approval_draft_for_hrm_request(
		ST_PAYROLL_PERIOD,
		$period_id
	);
	if ($existing) {
		commit_transaction();
		return array(
			'status' => 'already_pending',
			'draft_id' => (int)$existing['draft_id'],
			'message' => _('The payroll period already has a pending approval draft.'),
		);
	}

	if (trim((string)$period['period_name']) === ''
		|| trim((string)$period['from_date']) === ''
		|| trim((string)$period['to_date']) === ''
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The calculated payroll period must be corrected before recovery.'),
		);
	}

	if (!update_payroll_period_totals($period_id)) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The payroll period totals could not be reconciled. No changes were committed.'),
		);
	}

	$period = get_payroll_period_for_update($period_id);
	if (!$period || (int)$period['status'] !== 1) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Only calculated payroll periods can be recovered.'),
		);
	}

	$approval_binding = build_payroll_period_approval_binding($period, true);
	$binding_fields = payroll_period_approval_binding_draft_fields(
		$approval_binding
	);
	if ($binding_fields === false) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The payroll result/control evidence could not be reconciled. No changes were committed.'),
		);
	}

	$payroll_amount = (float)$period['total_net'];
	$draft_data = array_merge(array(
		'period_id'        => $period_id,
		'period_name'      => $period['period_name'],
		'from_date'        => $period['from_date'],
		'to_date'          => $period['to_date'],
		'total_gross'      => (float)$period['total_gross'],
		'total_deductions' => (float)$period['total_deductions'],
		'total_net'        => $payroll_amount,
		'department_id'    => isset($period['department_id']) ? $period['department_id'] : null,
	), $binding_fields);
	$pay_core_010_state = hrm_pay_core_010_state_for_period($period_id, true, $pay_core_010_state_error);
	if ($pay_core_010_state === false) {
		cancel_transaction();
		return array('status'=>'error','message'=>sprintf(_('The payroll result approval scope could not be verified (%s).'), $pay_core_010_state_error));
	}
	if ($pay_core_010_state['state'] === 'active_new') {
		$intent_key = 'approval-recovery-' . $period_id . '-' . substr($pay_core_010_state['transition_sha256'], 0, 24);
		$pay_core_010_intent = hrm_pay_core_010_prepare_approval_intent($period_id, $intent_key, $pay_core_010_intent_error);
		if ($pay_core_010_intent === false) {
			cancel_transaction();
			return array('status'=>'error','message'=>sprintf(_('The payroll result approval could not be recovered (%s).'), $pay_core_010_intent_error));
		}
		$draft_data = array_merge($draft_data, hrm_pay_core_010_approval_draft_fields($pay_core_010_intent));
	}

	$approval = get_approval_workflow_service();
	$result = $approval->submit(
		ST_PAYROLL_PERIOD,
		$draft_data,
		$payroll_amount,
		array(
			'summary' => sprintf(
				_('Recovered payroll period #%d: %s, Net: %s'),
				$period_id,
				$period['period_name'],
				number_format($payroll_amount, 2)
			),
		)
	);

	if (!isset($result['status'])
		|| !in_array($result['status'], array('pending', 'auto_approved'), true)
		|| empty($result['draft_id'])
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => approval_recovery_refusal_text(ST_PAYROLL_PERIOD, _('The payroll period approval could not be recovered. No changes were committed.'), $result),
		);
	}

	$action_id = add_approval_action(
		(int)$result['draft_id'],
		'resubmit',
		null,
		0,
		_('Recovered calculated payroll period without an approval draft.')
	);
	if (!$action_id) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The payroll period approval recovery audit could not be recorded. No changes were committed.'),
		);
	}

	commit_transaction();
	$result['message'] = ($result['status'] === 'auto_approved')
		? _('The payroll period was recovered and automatically approved.')
		: _('The payroll period was recovered and submitted for approval.');
	return $result;
}

/**
 * Apply one guarded loan rejection or cancellation with PAY-AUD evidence.
 *
 * Both rejection and cancellation set the loan to status 3 (Cancelled),
 * matching the existing loan lifecycle where only the pending→cancelled
 * path is supported.
 *
 * @param array  $draft_data Decoded approval draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Terminal-action comments
 * @param string $action Domain-audit action
 * @param string $reason_code Domain-audit reason code
 * @param string $mutation_kind Restricted mutation classification
 * @return bool
 */
function transition_loan_request_approval_terminal(
	$draft_data,
	$draft_id,
	$comments,
	$action,
	$reason_code,
	$mutation_kind
) {
	global $path_to_root;

	include_once($path_to_root . '/hrm/includes/db/loan_db.inc');
	include_once($path_to_root . '/includes/db/domain_audit_db.inc');

	$loan_id = isset($draft_data['loan_id']) ? (int)$draft_data['loan_id'] : 0;
	if ($loan_id <= 0
		|| (int)$draft_id <= 0
	) {
		return false;
	}

	begin_transaction();

	$loan = get_employee_loan_for_update($loan_id);
	if (!$loan
		|| (int)$loan['status'] !== 0
		|| trim((string)$loan['employee_id']) === ''
		|| (int)$loan['loan_type_id'] <= 0
		|| (float)$loan['loan_amount'] <= 0
		|| (int)$loan['installments'] <= 0
		|| !isset($draft_data['employee_id'])
		|| (string)$draft_data['employee_id'] !== (string)$loan['employee_id']
		|| !isset($draft_data['loan_type_id'])
		|| (int)$draft_data['loan_type_id'] !== (int)$loan['loan_type_id']
		|| !isset($draft_data['loan_amount'])
		|| abs((float)$draft_data['loan_amount'] - (float)$loan['loan_amount']) > 0.000001
		|| !isset($draft_data['interest_rate'])
		|| abs((float)$draft_data['interest_rate'] - (float)$loan['interest_rate']) > 0.000001
		|| !isset($draft_data['installments'])
		|| (int)$draft_data['installments'] !== (int)$loan['installments']
		|| !isset($draft_data['installment_amount'])
		|| abs(
			(float)$draft_data['installment_amount']
			- (float)$loan['installment_amount']
		) > 0.000001
		|| !isset($draft_data['loan_date'])
		|| (string)$draft_data['loan_date'] !== (string)$loan['loan_date']
		|| !isset($draft_data['first_repayment'])
		|| (string)$draft_data['first_repayment']
			!== (string)$loan['first_repayment']
		|| !isset($draft_data['notes'])
		|| (string)$draft_data['notes'] !== (string)$loan['notes']
	) {
		cancel_transaction();
		return false;
	}

	if (!mark_employee_loan_cancelled_by_approval($loan_id)) {
		cancel_transaction();
		return false;
	}

	$loan_after = get_employee_loan_for_update($loan_id);
	if (!$loan_after || (int)$loan_after['status'] !== 3) {
		cancel_transaction();
		return false;
	}

	$audit_result = append_domain_audit_event(array(
		'legal_entity_id' => 0,
		'entity_type'     => 'loan_request',
		'entity_key'      => array('loan_id' => $loan_id),
		'action'          => $action,
		'reason_code'     => $reason_code,
		'legacy_source'   => 'approval_drafts',
		'legacy_id'       => (int)$draft_id,
		'before'          => $loan,
		'after'           => $loan_after,
		'restricted_diff' => array(
			'approval_draft_id' => (int)$draft_id,
			'changed_fields' => array(
				'status',
			),
			'mutation_kind' => $mutation_kind,
			'restricted_values_stored' => false,
		),
	));
	if ($audit_result === false) {
		error_log(sprintf(
			'PAY-AUD-001: Loan request %d %s audit append failed: %s',
			$loan_id,
			$mutation_kind,
			isset($GLOBALS['domain_audit_append_result'])
				? $GLOBALS['domain_audit_append_result']
				: 'unknown'
		));
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return true;
}

/**
 * Execute an approved Loan Request draft with PAY-AUD evidence.
 *
 * Locks the loan row, validates draft/loan agreement, approves,
 * generates repayment schedule, reconciles outstanding amount,
 * and appends a minimized audit event through the existing
 * PAY-AUD gateway in one transaction. Failure rolls back
 * approval, schedule, totals, and audit work.
 *
 * @param array $draft_data         Decoded JSON draft data
 * @param int   $reserved_trans_no  Reserved transaction number
 * @param int   $draft_id           Approval draft ID
 * @return int|false Loan ID or false on failure
 */
function execute_approved_loan_request($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;

	include_once($path_to_root . '/hrm/includes/db/loan_db.inc');
	include_once($path_to_root . '/includes/db/domain_audit_db.inc');

	$loan_id = isset($draft_data['loan_id']) ? (int)$draft_data['loan_id'] : 0;
	if ($loan_id <= 0)
		return false;

	begin_transaction();

	// Lock the type before the loan, in the order of a new request.
	lock_loan_type_for_limit(isset($draft_data['loan_type_id']) ? $draft_data['loan_type_id'] : 0);
	$loan = get_employee_loan_for_update($loan_id);
	if (!$loan
		|| (int)$loan['status'] !== 0
		|| trim((string)$loan['employee_id']) === ''
		|| (int)$loan['loan_type_id'] <= 0
		|| (float)$loan['loan_amount'] <= 0
		|| (float)$loan['installments'] <= 0
	) {
		cancel_transaction();
		return false;
	}

	// Another loan may have become active while this request was waiting.
	$limit_refusal = loan_limit_refusal($loan['employee_id'], $loan['loan_type_id'], $loan_id, false);
	if ($limit_refusal !== '') {
		cancel_transaction();
		display_error($limit_refusal);
		return false;
	}

	if ((int)$draft_id > 0
		&& (
			!isset($draft_data['employee_id'])
			|| (string)$draft_data['employee_id'] !== (string)$loan['employee_id']
			|| !isset($draft_data['loan_type_id'])
			|| (int)$draft_data['loan_type_id'] !== (int)$loan['loan_type_id']
			|| !isset($draft_data['loan_amount'])
			|| abs((float)$draft_data['loan_amount'] - (float)$loan['loan_amount']) > 0.000001
			|| !isset($draft_data['installments'])
			|| (int)$draft_data['installments'] !== (int)$loan['installments']
			|| !isset($draft_data['interest_rate'])
			|| abs((float)$draft_data['interest_rate'] - (float)$loan['interest_rate']) > 0.000001
			|| !isset($draft_data['loan_date'])
			|| (string)$draft_data['loan_date'] !== (string)$loan['loan_date']
			|| !isset($draft_data['first_repayment'])
			|| (string)$draft_data['first_repayment']
				!== (string)$loan['first_repayment']
			|| !isset($draft_data['installment_amount'])
			|| abs(
				(float)$draft_data['installment_amount']
				- (float)$loan['installment_amount']
			) > 0.000001
			|| !isset($draft_data['notes'])
			|| (string)$draft_data['notes'] !== (string)$loan['notes']
		)
	) {
		cancel_transaction();
		return false;
	}

	$approved_by = isset($_SESSION['wa_current_user'])
		&& !empty($_SESSION['wa_current_user']->loginname)
			? $_SESSION['wa_current_user']->loginname
			: 'approval_system';

	if (!approve_employee_loan($loan_id, $approved_by)) {
		cancel_transaction();
		return false;
	}

	$loan_after = get_employee_loan_for_update($loan_id);
	if (!$loan_after || (int)$loan_after['status'] !== 1) {
		cancel_transaction();
		return false;
	}

	// Verify repayment schedule was created
	$repayments = get_loan_repayments($loan_id);
	$schedule_count = 0;
	$schedule_total = 0.0;
	while ($row = db_fetch_assoc($repayments)) {
		$schedule_count++;
		$schedule_total += (float)$row['total_amount'];
	}
	if ($schedule_count !== (int)$loan['installments']
		|| abs($schedule_total - (float)$loan_after['outstanding_amount']) > 0.000001
	) {
		cancel_transaction();
		return false;
	}

	$audit_result = append_domain_audit_event(array(
		'legal_entity_id' => 0,
		'entity_type'     => 'loan_request',
		'entity_key'      => array('loan_id' => $loan_id),
		'action'          => 'loan_request.approved',
		'reason_code'     => (int)$draft_id > 0
			? 'approval_workflow_terminal'
			: 'approval_direct_policy_terminal',
		'legacy_source'   => (int)$draft_id > 0 ? 'approval_drafts' : null,
		'legacy_id'       => (int)$draft_id > 0 ? (int)$draft_id : null,
		'before'          => $loan,
		'after'           => $loan_after,
		'restricted_diff' => array(
			'approval_draft_id' => (int)$draft_id,
			'changed_fields' => array(
				'approval_date',
				'approved_by',
				'outstanding_amount',
				'status',
			),
			'mutation_kind' => 'approved',
			'restricted_values_stored' => false,
		),
	));
	if ($audit_result === false) {
		error_log(sprintf(
			'PAY-AUD-001: Loan request %d approval audit append failed: %s',
			$loan_id,
			isset($GLOBALS['domain_audit_append_result'])
				? $GLOBALS['domain_audit_append_result']
				: 'unknown'
		));
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return $loan_id;
}

/**
 * Sync a rejected loan approval draft back to the loan status.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Rejection comments
 * @return bool
 */
function reject_loan_request_draft($draft_data, $draft_id, $comments)
{
	return transition_loan_request_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		'loan_request.rejected',
		'approval_workflow_rejection_terminal',
		'rejected'
	);
}

/**
 * Sync a cancelled loan approval draft back to the loan status.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Cancellation comments
 * @return bool
 */
function cancel_loan_request_draft($draft_data, $draft_id, $comments)
{
	return transition_loan_request_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		'loan_request.cancelled',
		'approval_submitter_cancellation_terminal',
		'cancelled'
	);
}

/**
 * Recover one pending loan request that has no approval draft.
 *
 * The existing loan row is locked before exact draft lookup and
 * submission, so retries return the same pending draft and concurrent
 * recovery cannot create a duplicate. The recovery actor is recorded
 * in approval history.
 *
 * @param int $loan_id Loan ID
 * @return array Recovery result with status and message
 */
function reconcile_pending_loan_request_approval($loan_id)
{
	if (!user_check_access('SA_LOAN')) {
		return array(
			'status' => 'error',
			'message' => _('You do not have permission to recover loan approvals.'),
		);
	}

	$loan_id = (int)$loan_id;
	if ($loan_id <= 0) {
		return array(
			'status' => 'error',
			'message' => _('Loan request was not found.'),
		);
	}

	global $path_to_root;
	include_once($path_to_root . '/hrm/includes/db/loan_db.inc');

	begin_transaction();
	$requested = get_employee_loan($loan_id);
	$limit_refusal = $requested && (int)$requested['status'] === 0
		? loan_limit_refusal($requested['employee_id'], $requested['loan_type_id'], $loan_id) : '';
	$loan = get_employee_loan_for_update($loan_id);
	if (!$loan || (int)$loan['status'] !== 0) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Only pending loan requests can be recovered.'),
		);
	}

	$existing = find_approval_draft_for_hrm_request(
		ST_LOAN_REQUEST,
		$loan_id
	);
	if ($existing) {
		commit_transaction();
		return array(
			'status' => 'already_pending',
			'draft_id' => (int)$existing['draft_id'],
			'message' => _('The loan request already has a pending approval draft.'),
		);
	}
	if ($limit_refusal !== '') {
		cancel_transaction();
		return array('status' => 'error', 'message' => $limit_refusal);
	}

	if (trim((string)$loan['employee_id']) === ''
		|| (int)$loan['loan_type_id'] <= 0
		|| (float)$loan['loan_amount'] <= 0
		|| (int)$loan['installments'] <= 0
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The pending loan request must be corrected before recovery.'),
		);
	}

	$display_loan = get_employee_loan($loan_id);
	if (!$display_loan) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Loan request was not found.'),
		);
	}

	$draft_data = array(
		'loan_id' => $loan_id,
		'employee_id' => $loan['employee_id'],
		'employee_name' => $display_loan['employee_name'],
		'loan_type_id' => (int)$loan['loan_type_id'],
		'loan_type_name' => isset($display_loan['loan_type_name']) ? $display_loan['loan_type_name'] : '',
		'loan_amount' => (float)$loan['loan_amount'],
		'interest_rate' => (float)$loan['interest_rate'],
		'installments' => (int)$loan['installments'],
		'installment_amount' => (float)$loan['installment_amount'],
		'loan_date' => $loan['loan_date'],
		'first_repayment' => $loan['first_repayment'],
		'notes' => isset($loan['notes']) ? $loan['notes'] : '',
	);
	$approval = get_approval_workflow_service();
	$result = $approval->submit(
		ST_LOAN_REQUEST,
		$draft_data,
		(float)$loan['loan_amount'],
		array(
			'summary' => sprintf(
				_('Recovered loan request #%d: %s'),
				$loan_id,
				number_format((float)$loan['loan_amount'], 2)
			),
		)
	);

	if (!isset($result['status'])
		|| !in_array($result['status'], array('pending', 'auto_approved'), true)
		|| empty($result['draft_id'])
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => approval_recovery_refusal_text(ST_LOAN_REQUEST, _('The loan approval could not be recovered. No changes were committed.'), $result),
		);
	}

	$action_id = add_approval_action(
		(int)$result['draft_id'],
		'resubmit',
		null,
		0,
		_('Recovered pending loan request without an approval draft.')
	);
	if (!$action_id) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The loan approval recovery audit could not be recorded. No changes were committed.'),
		);
	}

	commit_transaction();
	$result['message'] = ($result['status'] === 'auto_approved')
		? _('The loan request was recovered and automatically approved.')
		: _('The loan request was recovered and submitted for approval.');
	return $result;
}

/**
 * Return true when an appraisal draft exactly matches the locked source row.
 *
 * Older pending drafts may contain localized dates; appraisal_to_sql_date()
 * normalizes those without weakening the remaining exact field comparisons.
 *
 * @param array $draft_data
 * @param array $appraisal
 * @return bool
 */
function employee_appraisal_draft_matches_row($draft_data, $appraisal)
{
	$required = array(
		'appraisal_id',
		'employee_id',
		'reviewer_id',
		'period_from',
		'period_to',
		'appraisal_date',
		'overall_score',
		'rating_scale',
		'strengths',
		'improvements',
		'recommendation',
	);
	foreach ($required as $field) {
		if (!array_key_exists($field, $draft_data))
			return false;
	}

	$draft_reviewer = $draft_data['reviewer_id'] === null
		? '' : (string)$draft_data['reviewer_id'];
	$row_reviewer = !isset($appraisal['reviewer_id'])
		|| $appraisal['reviewer_id'] === null
		? '' : (string)$appraisal['reviewer_id'];

	return (int)$draft_data['appraisal_id'] === (int)$appraisal['appraisal_id']
		&& (string)$draft_data['employee_id'] === (string)$appraisal['employee_id']
		&& $draft_reviewer === $row_reviewer
		&& appraisal_to_sql_date($draft_data['period_from'])
			=== (string)$appraisal['period_from']
		&& appraisal_to_sql_date($draft_data['period_to'])
			=== (string)$appraisal['period_to']
		&& appraisal_to_sql_date($draft_data['appraisal_date'])
			=== (string)$appraisal['appraisal_date']
		&& abs(
			(float)$draft_data['overall_score']
			- (float)$appraisal['overall_score']
		) <= 0.000001
		&& (int)$draft_data['rating_scale'] === (int)$appraisal['rating_scale']
		&& (string)$draft_data['strengths'] === (string)$appraisal['strengths']
		&& (string)$draft_data['improvements']
			=== (string)$appraisal['improvements']
		&& (string)$draft_data['recommendation']
			=== (string)$appraisal['recommendation'];
}

/**
 * Apply one guarded appraisal rejection or cancellation with PAY-AUD evidence.
 *
 * Both terminal outcomes use legacy status 3. The central approval action and
 * distinct PAY-AUD action preserve whether the outcome was rejection or
 * submitter cancellation without inventing another business status.
 *
 * @param array  $draft_data
 * @param int    $draft_id
 * @param string $comments
 * @param string $action
 * @param string $reason_code
 * @param string $mutation_kind
 * @return bool
 */
function transition_employee_appraisal_approval_terminal(
	$draft_data,
	$draft_id,
	$comments,
	$action,
	$reason_code,
	$mutation_kind
) {
	global $path_to_root;

	include_once($path_to_root . '/hrm/includes/db/appraisal_db.inc');
	include_once($path_to_root . '/includes/db/domain_audit_db.inc');

	$appraisal_id = isset($draft_data['appraisal_id'])
		? (int)$draft_data['appraisal_id'] : 0;
	if ($appraisal_id <= 0 || (int)$draft_id <= 0)
		return false;

	begin_transaction();

	$appraisal = get_employee_appraisal_for_update($appraisal_id);
	if (!$appraisal
		|| !in_array((int)$appraisal['status'], array(0, 1), true)
		|| !employee_appraisal_row_is_valid($appraisal)
		|| !employee_appraisal_draft_matches_row($draft_data, $appraisal)
	) {
		cancel_transaction();
		return false;
	}

	if (!transition_employee_appraisal_status(
		$appraisal_id,
		array(0, 1),
		3
	)) {
		cancel_transaction();
		return false;
	}

	$appraisal_after = get_employee_appraisal_for_update($appraisal_id);
	if (!$appraisal_after || (int)$appraisal_after['status'] !== 3) {
		cancel_transaction();
		return false;
	}

	$audit_result = append_domain_audit_event(array(
		'legal_entity_id' => 0,
		'entity_type'     => 'employee_appraisal',
		'entity_key'      => array('appraisal_id' => $appraisal_id),
		'action'          => $action,
		'reason_code'     => $reason_code,
		'legacy_source'   => 'approval_drafts',
		'legacy_id'       => (int)$draft_id,
		'before'          => $appraisal,
		'after'           => $appraisal_after,
		'restricted_diff' => array(
			'approval_draft_id' => (int)$draft_id,
			'changed_fields' => array('status'),
			'mutation_kind' => $mutation_kind,
			'restricted_values_stored' => false,
		),
	));
	if ($audit_result === false) {
		error_log(sprintf(
			'PAY-AUD-001: Employee appraisal %d %s audit append failed: %s',
			$appraisal_id,
			$mutation_kind,
			isset($GLOBALS['domain_audit_append_result'])
				? $GLOBALS['domain_audit_append_result']
				: 'unknown'
		));
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return true;
}

/**
 * Execute an approved Employee Appraisal draft with PAY-AUD evidence.
 *
 * @param array $draft_data
 * @param int   $reserved_trans_no
 * @param int   $draft_id
 * @return int|false
 */
function execute_approved_employee_appraisal($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;

	include_once($path_to_root . '/hrm/includes/db/appraisal_db.inc');
	include_once($path_to_root . '/includes/db/domain_audit_db.inc');

	$appraisal_id = isset($draft_data['appraisal_id'])
		? (int)$draft_data['appraisal_id'] : 0;
	if ($appraisal_id <= 0)
		return false;

	begin_transaction();

	$appraisal = get_employee_appraisal_for_update($appraisal_id);
	if (!$appraisal
		|| !in_array((int)$appraisal['status'], array(0, 1), true)
		|| !employee_appraisal_row_is_valid($appraisal)
		|| !employee_appraisal_draft_matches_row($draft_data, $appraisal)
	) {
		cancel_transaction();
		return false;
	}

	if (!transition_employee_appraisal_status(
		$appraisal_id,
		array(0, 1),
		2
	)) {
		cancel_transaction();
		return false;
	}

	$appraisal_after = get_employee_appraisal_for_update($appraisal_id);
	if (!$appraisal_after || (int)$appraisal_after['status'] !== 2) {
		cancel_transaction();
		return false;
	}

	$audit_result = append_domain_audit_event(array(
		'legal_entity_id' => 0,
		'entity_type'     => 'employee_appraisal',
		'entity_key'      => array('appraisal_id' => $appraisal_id),
		'action'          => 'employee_appraisal.approved',
		'reason_code'     => (int)$draft_id > 0
			? 'approval_workflow_terminal'
			: 'approval_direct_policy_terminal',
		'legacy_source'   => (int)$draft_id > 0 ? 'approval_drafts' : null,
		'legacy_id'       => (int)$draft_id > 0 ? (int)$draft_id : null,
		'before'          => $appraisal,
		'after'           => $appraisal_after,
		'restricted_diff' => array(
			'approval_draft_id' => (int)$draft_id,
			'changed_fields' => array('status'),
			'mutation_kind' => 'approved',
			'restricted_values_stored' => false,
		),
	));
	if ($audit_result === false) {
		error_log(sprintf(
			'PAY-AUD-001: Employee appraisal %d approval audit append failed: %s',
			$appraisal_id,
			isset($GLOBALS['domain_audit_append_result'])
				? $GLOBALS['domain_audit_append_result']
				: 'unknown'
		));
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return $appraisal_id;
}

/**
 * Sync a rejected appraisal draft back to business status.
 *
 * @param array  $draft_data
 * @param int    $draft_id
 * @param string $comments
 * @return bool
 */
function reject_employee_appraisal_draft($draft_data, $draft_id, $comments)
{
	return transition_employee_appraisal_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		'employee_appraisal.rejected',
		'approval_workflow_rejection_terminal',
		'rejected'
	);
}

/**
 * Sync a cancelled appraisal draft back to business status.
 *
 * @param array  $draft_data
 * @param int    $draft_id
 * @param string $comments
 * @return bool
 */
function cancel_employee_appraisal_draft($draft_data, $draft_id, $comments)
{
	return transition_employee_appraisal_approval_terminal(
		$draft_data,
		$draft_id,
		$comments,
		'employee_appraisal.cancelled',
		'approval_submitter_cancellation_terminal',
		'cancelled'
	);
}

/**
 * Recover one submitted appraisal that has no approval draft.
 *
 * @param int $appraisal_id
 * @return array
 */
function reconcile_pending_employee_appraisal_approval($appraisal_id)
{
	if (!user_check_access('SA_EMPLOYEE')) {
		return array(
			'status' => 'error',
			'message' => _('You do not have permission to recover appraisal approvals.'),
		);
	}

	$appraisal_id = (int)$appraisal_id;
	if ($appraisal_id <= 0) {
		return array(
			'status' => 'error',
			'message' => _('Employee appraisal was not found.'),
		);
	}

	global $path_to_root;
	include_once($path_to_root . '/hrm/includes/db/appraisal_db.inc');

	begin_transaction();
	$appraisal = get_employee_appraisal_for_update($appraisal_id);
	if (!$appraisal || (int)$appraisal['status'] !== 1) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Only submitted appraisals can be recovered.'),
		);
	}

	$existing = find_approval_draft_for_employee_appraisal($appraisal_id);
	if ($existing) {
		commit_transaction();
		return array(
			'status' => 'already_pending',
			'draft_id' => (int)$existing['draft_id'],
			'message' => _('The appraisal already has a pending approval draft.'),
		);
	}

	if (!employee_appraisal_row_is_valid($appraisal)) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The submitted appraisal must be corrected before recovery.'),
		);
	}

	$draft_data = get_employee_appraisal_approval_data($appraisal_id);
	if ($draft_data === false) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('Employee appraisal was not found.'),
		);
	}

	$approval = get_approval_workflow_service();
	$result = $approval->submit(
		ST_EMPLOYEE_APPRAISAL,
		$draft_data,
		(float)$appraisal['overall_score'],
		array(
			'summary' => sprintf(
				_('Recovered employee appraisal #%d: %s'),
				$appraisal_id,
				$appraisal['employee_id']
			),
			'person_type' => PT_EMPLOYEE,
			'person_id' => $appraisal['employee_id'],
			'loc_code' => '',
		)
	);

	if (!isset($result['status'])
		|| !in_array($result['status'], array('pending', 'auto_approved'), true)
		|| empty($result['draft_id'])
	) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => approval_recovery_refusal_text(ST_EMPLOYEE_APPRAISAL, _('The appraisal approval could not be recovered. No changes were committed.'), $result),
		);
	}

	$action_id = add_approval_action(
		(int)$result['draft_id'],
		'resubmit',
		null,
		0,
		_('Recovered submitted appraisal without an approval draft.')
	);
	if (!$action_id) {
		cancel_transaction();
		return array(
			'status' => 'error',
			'message' => _('The appraisal recovery audit could not be recorded. No changes were committed.'),
		);
	}

	commit_transaction();
	$result['message'] = ($result['status'] === 'auto_approved')
		? _('The appraisal was recovered and automatically approved.')
		: _('The appraisal was recovered and submitted for approval.');
	return $result;
}

// =====================================================
// AMOUNT GETTER CALLBACKS
// =====================================================

/**
 * Get the amount for a leave request draft (days as amount).
 *
 * Leave requests don't have a monetary value. Use the number
 * of leave days as the amount for threshold comparisons.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float Number of leave days
 */
function get_leave_request_draft_amount($draft_data)
{
	return isset($draft_data['days']) ? (float)$draft_data['days'] : 0;
}

/**
 * Get the amount for an overtime request draft (hours as amount).
 *
 * Overtime requests don't have a monetary value. Use the number
 * of overtime hours as the amount for threshold comparisons.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float Number of overtime hours
 */
function get_overtime_request_draft_amount($draft_data)
{
	return isset($draft_data['hours']) ? (float)$draft_data['hours'] : 0;
}

/**
 * Get the amount for a payroll period draft (total net salary).
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float Total net salary amount
 */
function get_payroll_period_draft_amount($draft_data)
{
	return isset($draft_data['total_net']) ? (float)$draft_data['total_net'] : 0;
}

/**
 * Get the amount for a loan request draft (loan amount).
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float
 */
function get_loan_request_draft_amount($draft_data)
{
	return isset($draft_data['loan_amount']) ? (float)$draft_data['loan_amount'] : 0;
}

/**
 * Get amount for employee appraisal draft.
 *
 * @param array $draft_data
 * @return float
 */
function get_employee_appraisal_draft_amount($draft_data)
{
	return isset($draft_data['overall_score']) ? (float)$draft_data['overall_score'] : 0;
}

// =====================================================
// DRAFT RENDERER CALLBACKS
// =====================================================

/**
 * Render a leave request draft for the approval viewer.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string HTML content
 */
function render_leave_request_draft($draft_data)
{
	$html = '<table class="tablestyle2">';
	$html .= '<tr><td class="label">' . _('Employee') . ':</td><td>'
		. \Notrinos\Core\WaitingDocument::text(isset($draft_data['employee_name']) ? $draft_data['employee_name'] : $draft_data['employee_id'])
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Leave Type') . ':</td><td>'
		. \Notrinos\Core\WaitingDocument::text(isset($draft_data['leave_name']) ? $draft_data['leave_name'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('From Date') . ':</td><td>'
		. htmlspecialchars($draft_data['from_date'])
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('To Date') . ':</td><td>'
		. htmlspecialchars($draft_data['to_date'])
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Days') . ':</td><td>'
		. number_format((float)$draft_data['days'], 1)
		. '</td></tr>';

	$half_day_labels = array(0 => _('Full Day(s)'), 1 => _('First Half'), 2 => _('Second Half'));
	$half_day = isset($draft_data['half_day']) ? (int)$draft_data['half_day'] : 0;
	$html .= '<tr><td class="label">' . _('Half Day') . ':</td><td>'
		. (isset($half_day_labels[$half_day]) ? $half_day_labels[$half_day] : _('Full Day(s)'))
		. '</td></tr>';

	if (!empty($draft_data['reason'])) {
		$html .= '<tr><td class="label">' . _('Reason') . ':</td><td>'
			. nl2br(htmlspecialchars($draft_data['reason']))
			. '</td></tr>';
	}
	$html .= '</table>';

	return $html;
}

/**
 * Render an overtime request draft for the approval viewer.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string HTML content
 */
function render_overtime_request_draft($draft_data)
{
	$html = '<table class="tablestyle2">';
	$html .= '<tr><td class="label">' . _('Employee') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['employee_name']) ? $draft_data['employee_name'] : $draft_data['employee_id'])
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Overtime Type') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['overtime_name']) ? $draft_data['overtime_name'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Date') . ':</td><td>'
		. htmlspecialchars($draft_data['date'])
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Hours') . ':</td><td>'
		. number_format((float)$draft_data['hours'], 2)
		. '</td></tr>';

	if (!empty($draft_data['reason'])) {
		$html .= '<tr><td class="label">' . _('Reason') . ':</td><td>'
			. nl2br(htmlspecialchars($draft_data['reason']))
			. '</td></tr>';
	}
	$html .= '</table>';

	return $html;
}

/**
 * Render an employee appraisal draft for approval review.
 *
 * @param array $draft_data
 * @return string
 */
function render_employee_appraisal_draft($draft_data)
{
	$html = '<table class="tablestyle2">';
	$html .= '<tr><td class="label">' . _('Employee') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['employee_name']) ? $draft_data['employee_name'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Reviewer') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['reviewer_name']) ? $draft_data['reviewer_name'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Period') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['period_from']) ? $draft_data['period_from'] : '')
		. ' - '
		. htmlspecialchars(isset($draft_data['period_to']) ? $draft_data['period_to'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Appraisal Date') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['appraisal_date']) ? $draft_data['appraisal_date'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Overall Score') . ':</td><td>'
		. number_format((float)(isset($draft_data['overall_score']) ? $draft_data['overall_score'] : 0), 2)
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Rating Scale') . ':</td><td>'
		. (int)(isset($draft_data['rating_scale']) ? $draft_data['rating_scale'] : 0)
		. '</td></tr>';

	if (!empty($draft_data['strengths'])) {
		$html .= '<tr><td class="label">' . _('Strengths') . ':</td><td>'
			. nl2br(htmlspecialchars($draft_data['strengths']))
			. '</td></tr>';
	}

	if (!empty($draft_data['improvements'])) {
		$html .= '<tr><td class="label">' . _('Improvements') . ':</td><td>'
			. nl2br(htmlspecialchars($draft_data['improvements']))
			. '</td></tr>';
	}

	if (!empty($draft_data['recommendation'])) {
		$html .= '<tr><td class="label">' . _('Recommendation') . ':</td><td>'
			. nl2br(htmlspecialchars($draft_data['recommendation']))
			. '</td></tr>';
	}

	$html .= '</table>';

	return $html;
}

/**
 * Render a payroll period draft for the approval viewer.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string HTML content
 */
function render_payroll_period_draft($draft_data)
{
	if (payroll_period_is_native_approval_draft($draft_data)) {
		global $path_to_root;
		require_once $path_to_root.'/hrm/includes/db/payroll_native_reader_db.inc';
		$review_error=null;$review=pay_glb_001_native_reader_review($draft_data,$review_error);
		if($review===false){
			error_log('S39 native review unavailable: '.substr(preg_replace('/[^A-Za-z0-9_.-]/','_',($review_error===null?'unavailable':$review_error)),0,160));
			display_notification(_('Payroll review is unavailable.'));return;
		}
		$html='<table class="tablestyle2">';
		foreach(array('period_start'=>_('From Date'),'period_end'=>_('To Date'),'currency'=>_('Currency'),
			'gross'=>_('Gross'),'deductions'=>_('Deductions'),'net'=>_('Net')) as $field=>$label)
			$html.='<tr><td class="label">'.htmlspecialchars($label,ENT_QUOTES,'UTF-8').'</td><td>'
				.htmlspecialchars((string)$review[$field],ENT_QUOTES,'UTF-8').'</td></tr>';
		echo $html.'</table>';
		return;
	}
	$html = '<table class="tablestyle2">';
	$html .= '<tr><td class="label">' . _('Period Name') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['period_name']) ? $draft_data['period_name'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('From Date') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['from_date']) ? $draft_data['from_date'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('To Date') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['to_date']) ? $draft_data['to_date'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Gross') . ':</td><td>'
		. number_format((float)(isset($draft_data['total_gross']) ? $draft_data['total_gross'] : 0), 2)
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Deductions') . ':</td><td>'
		. number_format((float)(isset($draft_data['total_deductions']) ? $draft_data['total_deductions'] : 0), 2)
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Net') . ':</td><td>'
		. number_format((float)(isset($draft_data['total_net']) ? $draft_data['total_net'] : 0), 2)
		. '</td></tr>';

	if (isset($draft_data['approval_binding_version'])) {
		$html .= '<tr><td class="label">' . _('Approval Evidence Contract') . ':</td><td>'
			. htmlspecialchars((string)$draft_data['approval_binding_version'])
			. '</td></tr>';
		$evidence_counts = array(
			'approval_payslip_count' => _('Payslips'),
			'approval_detail_count' => _('Payslip Details'),
			'approval_gl_line_count' => _('GL Lines'),
			'approval_loan_repayment_count' => _('Loan Repayments'),
			'approval_leave_balance_count' => _('Leave Balances'),
			'approval_reference_count' => _('Reference Identities'),
			'approval_leave_request_count' => _('Leave Requests'),
		);
		foreach ($evidence_counts as $field => $label) {
			if (array_key_exists($field, $draft_data)
				&& is_int($draft_data[$field])
				&& $draft_data[$field] >= 0
			) {
				$html .= '<tr><td class="label">' . $label . ':</td><td>'
					. $draft_data[$field] . '</td></tr>';
			}
		}
	}

	if (isset($draft_data['department_name']) && $draft_data['department_name'] !== '') {
		$html .= '<tr><td class="label">' . _('Department') . ':</td><td>'
			. htmlspecialchars($draft_data['department_name'])
			. '</td></tr>';
	}
	$html .= '</table>';

	return $html;
}

/**
 * Render a loan request draft for the approval viewer.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string HTML content
 */
function render_loan_request_draft($draft_data)
{
	$html = '<table class="tablestyle2">';
	$html .= '<tr><td class="label">' . _('Employee') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['employee_name']) ? $draft_data['employee_name'] : (isset($draft_data['employee_id']) ? $draft_data['employee_id'] : ''))
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Loan Type') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['loan_type_name']) ? $draft_data['loan_type_name'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Loan Amount') . ':</td><td>'
		. number_format((float)(isset($draft_data['loan_amount']) ? $draft_data['loan_amount'] : 0), 2)
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Interest Rate') . ':</td><td>'
		. number_format((float)(isset($draft_data['interest_rate']) ? $draft_data['interest_rate'] : 0), 2) . '%'
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Installments') . ':</td><td>'
		. (int)(isset($draft_data['installments']) ? $draft_data['installments'] : 0)
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Loan Date') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['loan_date']) ? $draft_data['loan_date'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('First Repayment') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['first_repayment']) ? $draft_data['first_repayment'] : '')
		. '</td></tr>';

	if (!empty($draft_data['notes'])) {
		$html .= '<tr><td class="label">' . _('Notes') . ':</td><td>'
			. nl2br(htmlspecialchars($draft_data['notes']))
			. '</td></tr>';
	}
	$html .= '</table>';

	return $html;
}
