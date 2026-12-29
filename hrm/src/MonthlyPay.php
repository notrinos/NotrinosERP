<?php
namespace Notrinos\Hrm;

use Notrinos\Payroll\PartMonth;

/**
 * Regular monthly pay of an employee on one day, for the end of service.
 *
 * Own salary, or the Salary Structure of the position and grade that the payroll of that month follows. Both are
 * calculated line by line as on a payslip, so a percentage is a part of the pay and not an amount.
 */
final class MonthlyPay
{
	/**
	 * Earnings less deductions of a full month.
	 *
	 * @param string $employee_id Employee code
	 * @param string $date Day in the date format of the user, or year-month-day
	 * @return float
	 */
	public static function of($employee_id, $date)
	{
		global $path_to_root;
		require_once(__DIR__.'/../../includes/value_helpers.inc');
		include_once($path_to_root.'/hrm/includes/db/employee_db.inc');
		$employee = get_employee_salary_context_projection($employee_id);
		if (!$employee)
			return 0.0;
		return self::fromComponents($employee, input_date_to_sql_date($date));
	}

	/** Pay from the salary lines in force, calculated line by line as on a payslip of a whole month. */
	private static function fromComponents(array $employee, $day)
	{
		global $path_to_root;
		include_once($path_to_root.'/hrm/includes/hrm_constants.inc');
		include_once($path_to_root.'/hrm/includes/db/employee_db.inc');
		include_once($path_to_root.'/hrm/includes/payroll_engine.inc');
		$month_start = substr($day, 0, 8).'01';
		$position = PartMonth::position($employee, $month_start);
		$components = get_employee_salary_components($employee['employee_id'], $day, $position);
		$month = new \payslip_doc();
		$month->working_days = $month->worked_days = $month->payable_days
			= max((float)get_working_days_in_period(sql2date($month_start), end_month(sql2date($day))), 1.0);
		$month->basic_salary = $basic = _payroll_get_basic_salary($components, $position);
		$variables = array('BASIC' => $basic, 'GROSS' => $basic, 'DAYS_WORKED' => $month->working_days, 'PAYABLE_DAYS' => $month->working_days,
			'WORKING_DAYS' => $month->working_days, 'DAYS_IN_MONTH' => $month->working_days, 'LEAVE_DAYS' => 0.0, 'PAID_LEAVE_DAYS' => 0.0,
			'ABSENT_DAYS' => 0.0, 'OVERTIME_HOURS' => 0.0, 'UNPAID_LEAVE_DAYS' => 0.0, 'HOURLY_RATE' => $basic / $month->working_days / 8);

		$pay = $basic;
		foreach ($components as $component) {
			$category = (int)$component['element_category'];
			// The basic salary is counted already. What the employer pays to others is not pay of the employee.
			if ($category === HRM_ELEM_BASIC || $category === HRM_ELEM_EMPLOYER_CONTRIB)
				continue;
			$amount = _payroll_calculate_component_amount($component, $variables, $basic, $month);
			$is_deduction = !empty($component['is_deduction']) ? 1 : 0;
			$pay += $is_deduction ? -$amount : $amount;
			$month->add_line($component['element_id'], $component['element_name'], $category, $is_deduction, $component['amount_type'],
				$component['amount'], 0, $amount, $amount, '', null, 0, 0);
			$variables['GROSS'] = $basic + _payroll_doc_total_earnings($month);
		}
		return (float)$pay;
	}
}
