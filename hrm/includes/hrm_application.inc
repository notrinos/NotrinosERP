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
class HrmApp extends application {
	/** Return the read-only guide to employee management and self service. */
	function module_user_guide() {
		$guide = [_('Human Resources'), _('Maintain employee records and use the authorized HR and payroll workflows.'), [
			[_('Manage Employees'), 'hrm/manage/employees.php', 'SA_EMPLOYEE',
				_('On the Personal tab, press Enter to move through the name fields. Reload the same browser tab to recover the saved employee ID, names and work email. Use Update Employee or Submit Employee Hire for Approval to finish.')],
			[_('Employee Directory'), 'hrm/inquiry/employee_directory.php', 'SA_EMPLOYEEREP',
				_('Search by employee ID, first or last name, or email. Choose Apply Filter. Select Show Inactive to include inactive records and check the Inactive column.')],
			[_('Import/Export Employees'), 'hrm/manage/import_employees.php', 'SA_IMPORTEMP',
				_('Check every employee ID before uploading. Existing IDs can change profiles. New hires need separate approval. Read the skipped and pending counts before retrying.')],
			[_('Employee Transfer'), 'hrm/transactions/employee_transfer.php', 'SA_EMPTRANSFER',
				_('Confirm the new department and work authorization jurisdiction with HR. Check the effective date and submit for independent approval. Verify the move in Employee History after approval.')],
			[_('Employee Promotion'), 'hrm/transactions/employee_promotion.php', 'SA_EMPTRANSFER',
				_('Check the employee, target position, grade and effective date. Submit once for independent approval. If a request is pending, wait for the decision before making another request.')],
			[_('Employee Suspension'), 'hrm/transactions/employee_suspension.php', 'SA_EMPSEPARATION',
				_('Check the active employee and agreed effective date. Submit once for independent approval. Check Employee History for the suspension before requesting reinstatement.')],
			[_('Employee Reinstatement'), 'hrm/transactions/employee_reinstatement.php', 'SA_EMPSEPARATION',
				_('Confirm the suspension took effect before requesting a return to active service. Check the date and wait for independent approval, then verify the reinstatement in Employee History.')],
			[_('Employee Separation'), 'hrm/transactions/employee_separation.php', 'SA_EMPSEPARATION',
				_('Check the last day of service and whether the employee resigned. Calculate the end-of-service preview, then submit once for independent approval. A preview does not end employment or pay the employee.')],
			[_('Employee Offboarding'), 'hrm/transactions/employee_offboarding.php', 'SA_EMPSEPARATION',
				_('After independent approval of your separation request, select the employee and the review you performed. Record each review separately. Arrange asset return, access removal, payroll and document handling with the responsible teams.')],
			[_('Employee Rehire'), 'hrm/transactions/employee_rehire.php', 'SA_EMPLOYEE',
				_('Confirm the previous separation is complete. Select the existing employee code, check the rehire date and submit for independent approval. For a return from suspension, use Employee Reinstatement.')],
			[_('Employee History'), 'hrm/inquiry/employee_history.php', 'SA_EMPHISTORY',
				_('Select one employee and a change type, then choose Refresh. Check the effective date and compare the old and new values. Ask HR to review any mismatch.')],
			[_('Employee Transactions'), 'hrm/inquiry/employee_trans_inquiry.php', 'SA_EMPLOYEETRANSVIEW',
				_('Select an employee and choose Apply Filter. Check the pay period, loan date, installment due date or bank payment date on the matching tab. Ask Payroll to review any difference.')],
			[_('Payroll Processing'), 'hrm/transactions/payroll_process.php', 'SA_PAYROLL',
				_('Check the dates and employee selection before using Process Payroll. Keep the run and period numbers. If the run failed, review the checkpoint with Payroll before starting another run.')],
			[_('Payroll Summary'), 'hrm/inquiry/payroll_summary.php', 'SA_PAYROLLSUMMARY',
				_('Choose a status and use Apply Filter. Match the period ID and dates to the run. Check the figures against the payslips before relying on the totals.')],
			[_('Payroll Approval'), 'hrm/transactions/payroll_approval.php', 'SA_PAYROLLAPPROVE',
				_('Check the period and totals. Pending Approval means a reviewer still needs to decide. Use Recover only for a missing approval request. Check the Approval Dashboard before trying again.')],
			[_('Payroll Posting'), 'hrm/transactions/payroll_post.php', 'SA_PAYROLLPOST',
				_('Match the period and Net to the approved results. Post records payroll in the ledger. For a Posted row, use Verify to check the existing posting. Payment is a separate step.')],
			[_('Payroll Reversal'), 'hrm/transactions/payroll_reversal.php', 'SA_PAYROLLREVERSE',
				_('Confirm the correction with Payroll and Finance. Check the unpaid Posted period and choose the Controlled reason before using Reverse. For a Reversed row, Verify checks the earlier reversal.')],
			[_('Loan Outstanding'), 'hrm/inquiry/loan_report.php', 'SA_LOANREPORT',
				_('Choose an employee and Apply Filter. Check each loan status and outstanding balance. Use the loan ID in Employee Transactions to match individual installments.')],
			[_('Department Tracking Check'), 'hrm/inquiry/tracking_compatibility.php', 'SA_DEPARTMENT',
				_('Compare Tracking value state with Alignment. Ask HR and Finance to review missing or mismatched values. This inquiry does not change the mapping.')],
			[_('Department Costs'), 'hrm/inquiry/department_cost.php', 'SA_DEPTCOST',
				_('Apply Filter to the pay period. Even one day can include a whole payslip. Check transfers with Payroll before comparing department totals.')],
			[_('Establishments'), 'hrm/manage/establishments.php', 'SA_ESTABLISHMENT',
				_('Check for the code before adding an establishment. Confirm it is Active before linking a work location. Review linked locations with HR before making it inactive.')],
			[_('Jobs'), 'hrm/manage/jobs.php', 'SA_JOB',
				_('Check the code and job name before you choose Add new. New jobs start active. Use Edit to change the name or status, then check the saved row.')],
			[_('Work Locations'), 'hrm/manage/work_locations.php', 'SA_WORKLOCATION',
				_('Choose the agreed establishment or leave the location Unassigned. After saving, check both Establishment and Status on the location row.')],
			[_('HR Data Check'), 'hrm/manage/migration_validation.php', 'SA_HRSETTINGS',
				_('Check the summary for errors, skipped checks and findings. Resolve blocking problems with the listed owner before importing or going live. Choose Re-run Validation after corrections.')],
			[_('Attendance Sheet'), 'hrm/transactions/attendance_sheet.php', 'SA_ATTENDANCE',
				_('Choose the month and employee, then open one working day. Check the date and hours. Save or Discard before changing filters. Reopen the day to verify the entry.')],
			[_('Attendance Entry'), 'hrm/transactions/attendance.php', 'SA_ATTENDANCE',
				_('Use this separate form only when the same hours apply to every date in the range. Check all selected rows before Save Attendance. Verify each day in Attendance Sheet.')],
			[_('Import/Export Attendance'), 'hrm/manage/import_attendance.php', 'SA_IMPORTATT',
				_('Use Download Template for raw clock events. Ask HR to check any events held for review before retrying. Export Attendance downloads daily records in a different format.')],
			[_('Attendance Report'), 'hrm/inquiry/attendance_inquiry.php', 'SA_ATTINQUIRY',
				_('Filter by employee and date. Totals can appear under the wrong headings. Compare one day with the attendance record and ask HR to resolve any difference before payroll.')],
			[_('Leave Request'), 'hrm/transactions/leave_request.php', 'SA_LEAVEREQUEST',
				_('Check the employee and existing requests before adding leave. Use the same date twice for a half day. Check the row and its status before trying again.')],
			[_('Leave Approval'), 'hrm/transactions/leave_approval.php', 'SA_LEAVEAPPROVE',
				_('Match the request ID, employee and dates. Process opens the decision form. Recover is for a missing approval draft and does not approve leave.')],
			[_('Leave Balance'), 'hrm/inquiry/leave_balance_inquiry.php', 'SA_LEAVEINQUIRY',
				_('Choose the fiscal year, employee and leave type. Apply Filter and check how Taken and Pending reduce the available balance.')],
			[_('Overtime Entry'), 'hrm/transactions/overtime_request.php', 'SA_OVERTIMEREQUEST',
				_('Check for an existing request for the employee, date and overtime type. Enter hours and a reason, then check the status in the list.')],
			[_('Overtime Approval'), 'hrm/transactions/overtime_approval.php', 'SA_OVERTIMEAPPROVE',
				_('Check the reason and status on the row. Use Process to match the request ID, employee, date and hours before you approve or reject it.')],
		]];
		if (isset($_SESSION['wa_current_user']->company) && \Notrinos\Core\CompanyWorkflows::pending('people'))
			return $guide;
		$guide[2][] = [_('Employee Custom Fields'), 'hrm/manage/typed_attribute_values.php', ['SA_EMPLOYEE', 'SA_HRM_VIEW_TYPED_ATTRIBUTE_VALUE'],
			_('Confirm the subject type and ID with HR, then choose Show Values. Ask HR before saving. If a saved value cannot be shown, do not submit it again.')];
		$guide[2][] = [_('Headcount'), 'hrm/inquiry/headcount.php', 'SA_HRMREPORTS',
			_('Choose As at date and Show by, then select Show Headcount. Suppressed means a count is hidden for privacy. Ask HR to check catalog coverage if the query is refused.')];
		$guide[2][] = [_('Headcount Analytics Catalog'), 'hrm/manage/analytics_headcount_catalog.php', 'SA_HRMREPORTS',
			_('Check the UTC dates before recording a review. A different authorized person must verify the review and approve it before HR can run Headcount.')];
		$guide[2][] = [_('Employee Self Service'), 'hrm/ess/dashboard.php', 'SA_HRM_ESS_VIEW_SELF',
			_('Open your own workspace. Choose Profile change to request a correction if that option is available.')];
		$guide[2][] = [_('My Profile Change'), 'hrm/ess/self_profile_change.php', 'SA_HRM_ESS_REQUEST_SELF_PROFILE_CHANGE',
			_('Request a change to your contact or emergency details. Check for an open request before submitting again.')];
		$guide[2][] = [_('Review Profile Changes'), 'hrm/ess/self_profile_change_review.php', ['SA_EMPLOYEE', 'SA_HRM_APPROVE_ESS_SELF_PROFILE_CHANGE'],
			_('Open a request and check each requested value. Approval sends it to a different person to apply the change.')];
		$guide[2][] = [_('Apply Profile Changes'), 'hrm/ess/self_profile_change_apply.php', ['SA_EMPLOYEE', 'SA_HRM_EXECUTE_ESS_SELF_PROFILE_CHANGE'],
			_('Match the approved request number and values before applying the change. Check for an execution receipt.')];
		$guide[2][] = [_('My Time'), 'hrm/ess/time.php', 'SA_HRM_ESS_VIEW_SELF',
			_('Check overtime requests in hours and reviewed time in minutes. If you can request overtime, check the date and status before submitting again.')];
		$guide[2][] = [_('My Leave'), 'hrm/ess/leave.php', 'SA_HRM_ESS_VIEW_SELF',
			_('Check your balance and existing requests. For a half day, use the same date in From and To.')];
		$guide[2][] = [_('Action Inbox'), 'hrm/ess/action_inbox.php', 'SA_HRM_ESS_VIEW_SELF',
			_('Match the notification reference and date. Open the original request or Team Approvals to check whether a decision is still due.')];
		$guide[2][] = [_('Manager Self Service (My Team)'), 'hrm/ess/team.php', 'SA_HRM_ESS_VIEW_TEAM',
			_('Check which assignments you can see today. Open scoped team approvals to review requests if you have access.')];
		$guide[2][] = [_('Team Approvals'), 'hrm/ess/team_approvals.php', ['SA_HRM_ESS_VIEW_TEAM', 'SA_HRM_ESS_APPROVE_TEAM'],
			_('Match the employee and request number to the full leave or overtime request before you approve or reject it.')];
		$guide[2][] = [_('ESS Delegation'), 'hrm/ess/delegation.php', ['SA_HRM_ESS_VIEW_SELF', 'SA_HRM_ESS_MANAGE_PROXY'],
			_('Limit an approved delegation to one task, legal entity and date range. Use the capability ID to revoke that permission.')];
		return $guide;
	}
	function __construct() {
		parent::__construct('hrm', _($this->help_context = '&Human Resources'));

		// ═══════════════════════════════════════════════════════════
		// Module 0: Transactions
		// ═══════════════════════════════════════════════════════════
		$this->add_module(_('Transactions'));
		$people = !isset($_SESSION['wa_current_user']->company) || !\Notrinos\Core\CompanyWorkflows::pending('people');
		if ($people) {
			$this->add_lapp_function(0, _('Employee Self &Service'), 'hrm/ess/dashboard.php?', 'SA_HRM_ESS_VIEW_SELF', MENU_TRANSACTION);
			$this->add_lapp_function(0, _('Manager Self Ser&vice'), 'hrm/ess/team.php?', 'SA_HRM_ESS_VIEW_TEAM', MENU_TRANSACTION, MENU_PROFILE_STANDARD);
			$this->add_lapp_function(0, _('Team &Approvals'), 'hrm/ess/team_approvals.php?', 'SA_HRM_ESS_APPROVE_TEAM', MENU_TRANSACTION, MENU_PROFILE_STANDARD);
			$this->add_lapp_function(0, _('ESS Dele&gation'), 'hrm/ess/delegation.php?', 'SA_HRM_ESS_MANAGE_PROXY', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(0, _('My &Profile Change'),      'hrm/ess/self_profile_change.php?',                 'SA_HRM_ESS_REQUEST_SELF_PROFILE_CHANGE', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(0, _('Review Profile &Changes'), 'hrm/ess/self_profile_change_review.php?',          'SA_HRM_APPROVE_ESS_SELF_PROFILE_CHANGE', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(0, _('Apply Profile C&hanges'),  'hrm/ess/self_profile_change_apply.php?',           'SA_HRM_EXECUTE_ESS_SELF_PROFILE_CHANGE', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		}
		$this->add_lapp_function(0, _('Attendance S&heet'),         'hrm/transactions/attendance_sheet.php?',              'SA_ATTENDANCE',       MENU_TRANSACTION);
		$this->add_lapp_function(0, _('&Leave Request'),            'hrm/transactions/leave_request.php?',                 'SA_LEAVEREQUEST',     MENU_TRANSACTION);
		$this->add_lapp_function(0, _('Leave A&pproval'),           'hrm/transactions/leave_approval.php?',                'SA_LEAVEAPPROVE',     MENU_TRANSACTION);
		$this->add_lapp_function(0, _('O&vertime Entry'),           'hrm/transactions/overtime_request.php?',              'SA_OVERTIMEREQUEST',  MENU_TRANSACTION, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(0, _('Overtime App&roval'),        'hrm/transactions/overtime_approval.php?',             'SA_OVERTIMEAPPROVE',  MENU_TRANSACTION, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(0, _('Employee &Transfer'),        'hrm/transactions/employee_transfer.php?',             'SA_EMPTRANSFER',      MENU_TRANSACTION, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(0, _('Employee Pro&motion'),       'hrm/transactions/employee_promotion.php?',            'SA_EMPTRANSFER',      MENU_TRANSACTION, MENU_PROFILE_STANDARD);
        $this->add_lapp_function(0, _('Employee Rehire'), 'hrm/transactions/employee_rehire.php?', 'SA_EMPLOYEE', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
        $this->add_lapp_function(0, _('Employee Offboarding'), 'hrm/transactions/employee_offboarding.php?', 'SA_EMPSEPARATION', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(0, _('Sa&lary Revision'),          'hrm/transactions/salary_revision.php?',               'SA_SALARYREVISION',   MENU_TRANSACTION, MENU_PROFILE_STANDARD);
		if ($people) {
			$this->add_lapp_function(0, _('Compensation &Award'),       'hrm/transactions/compensation_award.php?',             'SA_HRM_MANAGE_COMPENSATION', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(0, _('Execute Compensation A&ward'),'hrm/transactions/compensation_award_execute.php?',     'SA_HRM_EXECUTE_COMPENSATION', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
			$this->add_rapp_function(0, _('Compensation Payroll &Handoff'),'hrm/transactions/compensation_payroll_handoff.php?', 'SA_HRM_EXECUTE_COMPENSATION_PAYROLL', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(0, _('Benefit &Enrollment'),          'hrm/transactions/benefit_enrollment.php?',             'SA_HRM_ENROLL_BENEFITS', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(0, _('Benefit Life E&vent'),          'hrm/transactions/benefit_life_event.php?',             'SA_HRM_ENROLL_BENEFITS', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(0, _('Execute Benefit Life E&vent'),  'hrm/transactions/benefit_life_event_execute.php?',     'SA_HRM_EXECUTE_BENEFITS', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
			$this->add_rapp_function(0, _('Benefit Payroll &Handoff'),     'hrm/transactions/benefit_payroll_handoff.php?',        'SA_HRM_EXECUTE_BENEFIT_PAYROLL', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		}

		$this->add_rapp_function(0, _('Pay&slip Entry'),            'hrm/transactions/payslip.php?NewPayslip=Yes',         'SA_PAYSLIP',          MENU_TRANSACTION);
		$this->add_rapp_function(0, _('Pa&yroll Processing'),       'hrm/transactions/payroll_process.php?',               'SA_PAYROLL',          MENU_TRANSACTION);
		$this->add_rapp_function(0, _('Payroll Appr&oval'),         'hrm/transactions/payroll_approval.php?',              'SA_PAYROLLAPPROVE',   MENU_TRANSACTION);
		$this->add_rapp_function(0, _('Payroll P&osting'),          'hrm/transactions/payroll_post.php?',                  'SA_PAYROLLPOST',      MENU_TRANSACTION);
		$this->add_rapp_function(0, _('Payroll Re&versal'),         'hrm/transactions/payroll_reversal.php?',              'SA_PAYROLLREVERSE',   MENU_TRANSACTION, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(0, _('&Payment Advice'),           'hrm/transactions/employee_bank_entry.php?NewPayment=Yes', 'SA_EMPLOYEEPAYMENT', MENU_TRANSACTION);
		$this->add_rapp_function(0, _('Payment &Batch'),            'hrm/transactions/payment_batch.php?',                 'SA_PAYMENTBATCH',     MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(0, _('Loa&n Request'),             'hrm/transactions/loan_request.php?',                  'SA_LOAN',             MENU_TRANSACTION, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(0, _('Loan Repa&yment'),           'hrm/transactions/loan_repayment.php?',                'SA_LOAN',             MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(0, _('Employee &Separation'),      'hrm/transactions/employee_separation.php?',           'SA_EMPSEPARATION',    MENU_TRANSACTION);
		$this->add_rapp_function(0, _('Employee S&uspension'),      'hrm/transactions/employee_suspension.php?',           'SA_EMPSEPARATION',    MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(0, _('Employee &Reinstatement'),   'hrm/transactions/employee_reinstatement.php?',        'SA_EMPSEPARATION',    MENU_TRANSACTION, MENU_PROFILE_ADVANCED);

		// ═══════════════════════════════════════════════════════════
		// Module 1: Inquiries and Reports
		// ═══════════════════════════════════════════════════════════
		$this->add_module(_('Inquiries and Reports'));
		$this->add_lapp_function(1, _('Attendance &Report'),        'hrm/inquiry/attendance_inquiry.php?',                 'SA_ATTINQUIRY',       MENU_INQUIRY);
		$this->add_lapp_function(1, _('Leave &Balance'),            'hrm/inquiry/leave_balance_inquiry.php?',              'SA_LEAVEINQUIRY',     MENU_INQUIRY);
		$this->add_lapp_function(1, _('Department &Tracking Check'), 'hrm/inquiry/tracking_compatibility.php?',               'SA_DEPARTMENT',       MENU_INQUIRY, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(1, _('Pa&yslip History'),         'hrm/inquiry/payslip_inquiry.php?',                    'SA_PAYSLIPINQUIRY',   MENU_INQUIRY);
		$this->add_lapp_function(1, _('Payroll &Summary'),          'hrm/inquiry/payroll_summary.php?',                    'SA_PAYROLLSUMMARY',   MENU_INQUIRY);
		if ($people) {
			$this->add_lapp_function(1, _('Head&count'),               'hrm/inquiry/headcount.php?',                           'SA_HRMREPORTS',       MENU_INQUIRY, MENU_PROFILE_ADVANCED);
		}
		if (isset($_SESSION['wa_current_user']->company) && \Notrinos\Payroll\PayrollPro::nativePayrollEnabled())
			$this->add_lapp_function(1, _('Payroll &Operations'),       'hrm/inquiry/payroll_operations.php?',                  'SA_HRMREPORTS',       MENU_INQUIRY, MENU_PROFILE_ADVANCED);
		if ($people && \Notrinos\Core\AssistiveFeatures::enabled()) {
			require_once __DIR__.'/payroll/payroll_assistant_operational_contract.inc';
			if (!pay_ai_001_force_disabled() && !pay_ai_001_company_opted_out())
				$this->add_lapp_function(1, _('Assistive Headcount &Review'), 'hrm/inquiry/pay_ai_assistant.php?', 'SA_HRMREPORTS', MENU_INQUIRY, MENU_PROFILE_ADVANCED);
		}

		$this->add_rapp_function(1, _('Employee &Directory'),       'hrm/inquiry/employee_directory.php?',                 'SA_EMPLOYEEREP',      MENU_INQUIRY);
		$this->add_rapp_function(1, _('Employee &History'),         'hrm/inquiry/employee_history.php?',                   'SA_EMPHISTORY',       MENU_INQUIRY, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(1, _('&Department Costs'),         'hrm/inquiry/department_cost.php?',                    'SA_DEPTCOST',         MENU_INQUIRY, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(1, _('Loan &Outstanding'),         'hrm/inquiry/loan_report.php?',                        'SA_LOANREPORT',       MENU_INQUIRY, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(1, _('Employee Trans&actions'),    'hrm/inquiry/employee_trans_inquiry.php?',             'SA_EMPLOYEETRANSVIEW', MENU_INQUIRY, MENU_PROFILE_STANDARD);

		// ═══════════════════════════════════════════════════════════
		// Module 2: Maintenance
		// ═══════════════════════════════════════════════════════════
		$this->add_module(_('Maintenance'));
		$this->add_lapp_function(2, _('Manage &Employees'),         'hrm/manage/employees.php?',                           'SA_EMPLOYEE',         MENU_ENTRY);
		if ($people) {
			$this->add_lapp_function(2, _('Talent Skills & Certifications'), 'hrm/manage/talent_skills_certifications.php?', 'SA_HRSETTINGS', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Confidential HR &Cases'), 'hrm/manage/talent_confidential_cases.php?', 'SA_HRSETTINGS', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Headcount Analytics &Catalog'),'hrm/manage/analytics_headcount_catalog.php?',          'SA_HRMREPORTS',       MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		}
		$this->add_lapp_function(2, _('&Departments'),              'hrm/manage/departments.php?',                         'SA_DEPARTMENT',        MENU_MAINTENANCE);
		$this->add_lapp_function(2, _('Job &Classification'),       'hrm/manage/job_classes.php?',                         'SA_JOBCLASS',          MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(2, _('Job &Positions'),            'hrm/manage/job_positions.php?',                       'SA_POSITION',          MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(2, _('&Jobs'),                     'hrm/manage/jobs.php?',                                'SA_JOB',               MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(2, _('&Establishments'),            'hrm/manage/establishments.php?',                        'SA_ESTABLISHMENT',     MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(2, _('Work &Locations'),           'hrm/manage/work_locations.php?',                       'SA_WORKLOCATION',      MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(2, _('Pay &Grades'),               'hrm/manage/pay_grades.php?',                          'SA_PAYGRADE',          MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(2, _('Document T&ypes'),           'hrm/manage/doc_types.php?',                           'SA_DOCTYPE',           MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(2, _('&Overtime Types'),           'hrm/manage/overtime_types.php?',                      'SA_OVERTIME',          MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(2, _('Lea&ve Types'),              'hrm/manage/leave_types.php?',                         'SA_LEAVETYPE',         MENU_MAINTENANCE);
		$this->add_lapp_function(2, _('Leave P&olicies'),           'hrm/manage/leave_policies.php?',                      'SA_HRM_MANAGE_LEAVE_POLICY',       MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		if ($people) {
			$this->add_lapp_function(2, _('Compensation &Governance'),'hrm/manage/compensation_governance.php?',             'SA_HRM_MANAGE_COMPENSATION', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Compensation Go-Live &Plan'),'hrm/manage/compensation_cutover.php?',                 'SA_HRM_MIGRATE_COMPENSATION', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Compensation Go-Live E&xecute'),'hrm/manage/compensation_cutover_execute.php?',      'SA_HRM_EXECUTE_COMPENSATION', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Compensation Payroll &Mapping'),'hrm/manage/compensation_payroll_mapping.php?',      'SA_HRM_MAP_COMPENSATION_PAYROLL', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Compensation &Recovery'),'hrm/manage/compensation_recovery.php?',                    'SA_HRM_RECOVER_COMPENSATION', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Benefit &Governance'),       'hrm/manage/benefit_governance.php?',                   'SA_HRM_MANAGE_BENEFITS', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Benefit &Adapters'),           'hrm/manage/benefit_adapters.php?',                     'SA_HRM_MANAGE_BENEFIT_PACK', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Benefit &Contributions'),      'hrm/manage/benefit_contributions.php?',                'SA_HRM_EXECUTE_BENEFIT_COSTING', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Benefit Payroll &Mapping'),    'hrm/manage/benefit_payroll_mapping.php?',              'SA_HRM_MAP_BENEFIT_PAYROLL', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
			$this->add_lapp_function(2, _('Benefit Provider &Recovery'),  'hrm/manage/benefit_provider_reconciliation.php?',      'SA_HRM_RECONCILE_BENEFIT_PROVIDER', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		}
		$this->add_lapp_function(2, _('Deduction Co&des'),          'hrm/manage/deduction_codes.php?',                     'SA_DEDUCTIONCODE',     MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(2, _('Attendance Deduction R&ules'),'hrm/manage/attendance_deduction_rules.php?',          'SA_ATTDEDUCTRULE',     MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(2, _('R&ecruitment'),              'hrm/manage/recruitment.php?',                         'SA_HRSETTINGS',        MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(2, _('&Training'),                 'hrm/manage/training.php?',                            'SA_HRSETTINGS',        MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);

		if ($people) {
			$this->add_rapp_function(2, _('Employee Custom &Fields'),     'hrm/manage/typed_attribute_values.php?',                 'SA_HRM_VIEW_TYPED_ATTRIBUTE_VALUE', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		}
		$this->add_rapp_function(2, _('&Holiday Calendar'),         'hrm/manage/holidays.php?',                            'SA_HOLIDAY',           MENU_MAINTENANCE);
		$this->add_rapp_function(2, _('Wor&k Shifts'),              'hrm/manage/work_shifts.php?',                         'SA_WORKSHIFT',         MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(2, _('End of Ser&vice Tiers'),     'hrm/manage/eos_calculation.php?',                     'SA_EOSCALC',           MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(2, _('Pay Ele&ments'),             'hrm/manage/pay_elements.php?',                        'SA_PAYELEMENT',        MENU_SETTINGS);
		$this->add_rapp_function(2, _('Sa&lary Structure'),         'hrm/manage/salary_structure.php?',                    'SA_SALARYSTRUCTURE',   MENU_SETTINGS);
		$this->add_rapp_function(2, _('&Tax Brackets'),             'hrm/manage/tax_brackets.php?',                        'SA_TAXBRACKET',        MENU_SETTINGS);
		$this->add_rapp_function(2, _('Statutory &Deductions'),     'hrm/manage/statutory_deductions.php?',                'SA_STATUTORY',         MENU_SETTINGS);
		$this->add_rapp_function(2, _('L&oan Types'),               'hrm/manage/loan_types.php?',                          'SA_LOANTYPE',          MENU_SETTINGS, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(2, _('Import/Export &Employees'),  'hrm/manage/import_employees.php?',                    'SA_IMPORTEMP',         MENU_UPDATE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(2, _('Import/Export Atte&ndance'), 'hrm/manage/import_attendance.php?',                   'SA_IMPORTATT',         MENU_UPDATE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(2, _('HR Data &Check'),     'hrm/manage/migration_validation.php?',                'SA_HRSETTINGS',        MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(2, _('Appraisa&ls'),               'hrm/manage/appraisals.php?',                          'SA_EMPLOYEE',          MENU_ENTRY, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(2, _('Asset Allo&cation'),         'hrm/manage/asset_allocation.php?',                    'SA_EMPLOYEE',          MENU_ENTRY, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(2, _('HR Settin&gs'),              'hrm/manage/hr_settings.php?',                         'SA_HRSETTINGS',        MENU_SETTINGS);
		$this->add_rapp_function(2, _('Employee Record &Sync'), 'hrm/manage/employee_compatibility.php?', 'SA_HRSETTINGS', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);

		$this->add_extensions();
	}
}
