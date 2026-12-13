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
				_('Find an employee by name or department.')],
			[_('Employee Self Service'), 'hrm/ess/dashboard.php', 'SA_HRM_ESS_VIEW_SELF',
				_('Open your own employee workspace to see the requests and records available to you.')],
		]];
		if (isset($_SESSION['wa_current_user']->company) && \Notrinos\Core\CompanyWorkflows::pending('people'))
			array_pop($guide[2]);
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
