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

namespace Notrinos\Hrm;

/**
 * The HRM part of the Report Center: the Human Resources report class, its reports and their parameter controls.
 *
 * hrm/module.json names this class as the module's report center. The core asks it through the module registry:
 * module_reports_add(), module_report_control() and module_analytical_inquiries(). The report files themselves are
 * hrm/reporting/rep880.php to rep893.php, which find_custom_file() finds in the module folder through module_file().
 */
final class HrmReportCenter implements \Notrinos\Core\Module\ModuleReportCenter
{
	/**
	 * Adds the Human Resources report class and its reports to the Report Center, for a user with HRM report access.
	 *
	 * @param \BoxReports $reports The Report Center being built.
	 * @return void
	 */
	public function addReports($reports)
	{
		global $path_to_root;

		if (module_enabled('hrm') && user_check_access('SA_HRMREPORTS')) {
			include_once($path_to_root.'/hrm/includes/hrm_constants.inc');

			$reports->addReportClass(_('Human Resources'), RC_HRM);

			// 880 — Payslip Print
			$reports->addReport(RC_HRM, 880, _('&Payslip Print'),
				array(
					_('Year')        => 'YEAR',
					_('Month')       => 'MONTH',
					_('Department')  => 'HRM_DEPARTMENTS',
					_('Employee')    => 'HRM_EMPLOYEES',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));

			// 881 — Payroll Summary
			$reports->addReport(RC_HRM, 881, _('Payroll &Summary'),
				array(
					_('Payroll Period') => 'HRM_PAYROLL_PERIOD',
					_('Department')     => 'HRM_DEPARTMENTS',
					_('Comments')       => 'TEXTBOX',
					_('Orientation')    => 'ORIENTATION',
					_('Destination')    => 'DESTINATION'));

			// 882 — Salary Sheet
			$reports->addReport(RC_HRM, 882, _('Salary &Sheet'),
				array(
					_('Year')        => 'YEAR',
					_('Month')       => 'MONTH',
					_('Department')  => 'HRM_DEPARTMENTS',
					_('Employee')    => 'HRM_EMPLOYEES',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));

			// 883 — Attendance Report
			$reports->addReport(RC_HRM, 883, _('&Attendance Report'),
				array(
					_('Year')        => 'YEAR',
					_('Month')       => 'MONTH',
					_('Department')  => 'HRM_DEPARTMENTS',
					_('Employee')    => 'HRM_EMPLOYEES',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));

			// 884 — Leave Balance
			$reports->addReport(RC_HRM, 884, _('Leave &Balance'),
				array(
					_('Year')        => 'YEAR',
					_('Employee')    => 'HRM_EMPLOYEES',
					_('Leave Type')  => 'HRM_LEAVE_TYPES',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));

			// 885 — Leave Computation
			$reports->addReport(RC_HRM, 885, _('Leave &Computation'),
				array(
					_('From Date')   => 'DATEBEGIN',
					_('To Date')     => 'DATEENDM',
					_('Employee')    => 'HRM_EMPLOYEES',
					_('Leave Type')  => 'HRM_LEAVE_TYPES',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));

			// 886 — Employee List
			$reports->addReport(RC_HRM, 886, _('Employee &List'),
				array(
					_('Department')     => 'HRM_DEPARTMENTS',
					_('Position')       => 'HRM_POSITIONS',
					_('Pay Grade')      => 'HRM_PAY_GRADES',
					_('Status')         => 'HRM_EMP_STATUS',
					_('Show Inactive')  => 'YES_NO',
					_('Comments')       => 'TEXTBOX',
					_('Orientation')    => 'ORIENTATION',
					_('Destination')    => 'DESTINATION'));

			// 887 — Employee Profile
			$reports->addReport(RC_HRM, 887, _('Employee &Profile'),
				array(
					_('Employee')    => 'HRM_EMPLOYEES',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));

			// 888 — Document Expiration
			$reports->addReport(RC_HRM, 888, _('&Document Expiration'),
				array(
					_('From Date')      => 'DATEBEGIN',
					_('To Date')        => 'DATEENDM',
					_('Document Type')  => 'HRM_DOC_TYPES',
					_('Department')     => 'HRM_DEPARTMENTS',
					_('Comments')       => 'TEXTBOX',
					_('Orientation')    => 'ORIENTATION',
					_('Destination')    => 'DESTINATION'));

			// 889 — Overtime Summary
			$reports->addReport(RC_HRM, 889, _('&Overtime Summary'),
				array(
					_('Year')        => 'YEAR',
					_('From Month')  => 'MONTH',
					_('To Month')    => 'MONTH',
					_('Employee')    => 'HRM_EMPLOYEES',
					_('Department')  => 'HRM_DEPARTMENTS',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));

			// 890 — Department Cost
			$reports->addReport(RC_HRM, 890, _('Depart&ment Cost'),
				array(
					_('Year')        => 'YEAR',
					_('Month')       => 'MONTH',
					_('Department')  => 'HRM_DEPARTMENTS',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));

			// 891 — Loan Outstanding
			$reports->addReport(RC_HRM, 891, _('Loan &Outstanding'),
				array(
					_('Employee')    => 'HRM_EMPLOYEES',
					_('Loan Type')   => 'HRM_LOAN_TYPES',
					_('Status')      => 'HRM_LOAN_STATUS',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));

			// 892 — Headcount Analysis
			$reports->addReport(RC_HRM, 892, _('&Headcount Analysis'),
				array(
					_('Department')      => 'HRM_DEPARTMENTS',
					_('Employment Type') => 'HRM_EMP_TYPE',
					_('As at Date')      => 'DATE',
					_('Show Inactive')   => 'YES_NO',
					_('Comments')        => 'TEXTBOX',
					_('Orientation')     => 'ORIENTATION',
					_('Destination')     => 'DESTINATION'));

			// 893 — Email Payslip
			$reports->addReport(RC_HRM, 893, _('&Email Payslip'),
				array(
					_('Year')        => 'YEAR',
					_('Month')       => 'MONTH',
					_('Department')  => 'HRM_DEPARTMENTS',
					_('Employee')    => 'HRM_EMPLOYEES',
					_('Comments')    => 'TEXTBOX',
					_('Orientation') => 'ORIENTATION',
					_('Destination') => 'DESTINATION'));
		}
	}

	/**
	 * The parameter control of an HRM report parameter type.
	 *
	 * @param string $name Control name.
	 * @param string $type Parameter type, such as HRM_EMPLOYEES.
	 * @return string|null The control HTML, or null when the type is not an HRM type.
	 */
	public function parameterControl($name, $type)
	{
		global $path_to_root;

		switch ($type) {
			case 'HRM_DEPARTMENTS':
				return departments_list($name, null, false, _('All Departments'));

			case 'HRM_EMPLOYEES':
				return employees_list($name, null, _('All Employees'), false, array('show_inactive' => true,
					'employee_selector_security' => 'SA_HRMREPORTS'));

			case 'HRM_PAYROLL_PERIOD':
				$sql = "SELECT period_id, period_name FROM ".TB_PREF."payroll_periods ORDER BY from_date DESC, period_id DESC";
				return combo_input($name, null, $sql, 'period_id', 'period_name',
					array(
						'spec_option' => _('All Payroll Periods'),
						'spec_id' => 0,
						'order' => false,
						'async' => false
					));

			case 'HRM_LEAVE_TYPES':
				include_once($path_to_root.'/hrm/includes/ui/hrm_selectors.inc');
				return leave_types_list($name, null, true);

			case 'HRM_POSITIONS':
				return positions_list($name, null, false, _('All Positions'));

			case 'HRM_PAY_GRADES':
				$sql = "SELECT grade_id, grade_name FROM ".TB_PREF."pay_grades";
				return combo_input($name, null, $sql, 'grade_id', 'grade_name',
					array(
						'spec_option' => _('All Grades'),
						'spec_id' => 0,
						'order' => 'grade_name',
						'async' => false
					));

			case 'HRM_EMP_STATUS':
				$statuses = array(
					'' => _('All Statuses'),
					'active' => _('Active'),
					'inactive' => _('Inactive'),
					'terminated' => _('Terminated'),
					'resigned' => _('Resigned'),
					'retired' => _('Retired'),
					'suspended' => _('Suspended')
				);
				return array_selector($name, null, $statuses, array('async' => false));

			case 'HRM_DOC_TYPES':
				include_once($path_to_root.'/hrm/includes/ui/hrm_selectors.inc');
				return document_types_list($name, null, true);

			case 'HRM_LOAN_TYPES':
				include_once($path_to_root.'/hrm/includes/ui/hrm_selectors.inc');
				return loan_types_list($name, null, true);

			case 'HRM_LOAN_STATUS':
				$statuses = array(
					'' => _('All Statuses'),
					0 => _('Pending'),
					1 => _('Active'),
					2 => _('Completed'),
					3 => _('Cancelled')
				);
				return array_selector($name, null, $statuses, array('async' => false));

			case 'HRM_EMP_TYPE':
				include_once($path_to_root.'/hrm/includes/hrm_constants.inc');
				$types = hrm_get_employment_types();
				return array_selector($name, null, $types,
					array(
						'spec_option' => _('All Employment Types'),
						'spec_id' => '',
						'async' => false
					));
		}
		return null;
	}

	/**
	 * HRM inquiry pages the report catalog lists with the reports, by path (no shared access aggregate).
	 *
	 * @return array<string,string|null> Aggregate key by page path.
	 */
	public function analyticalInquiries()
	{
		return array(
			'hrm/inquiry/attendance_inquiry.php' => null,
			'hrm/inquiry/leave_balance_inquiry.php' => null,
			'hrm/inquiry/payroll_summary.php' => null,
			'hrm/inquiry/headcount.php' => null,
			'hrm/inquiry/department_cost.php' => null,
			'hrm/inquiry/loan_report.php' => null,
		);
	}
}
