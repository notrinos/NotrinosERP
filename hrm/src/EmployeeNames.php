<?php
namespace Notrinos\Hrm;

/** Names of employees for people who take part in a decision about them. */
final class EmployeeNames
{
	/**
	 * Code and name of an employee, as leave and overtime requests keep them for their approver.
	 *
	 * @param string $employee_id Employee code
	 * @return string
	 */
	public static function withCode($employee_id)
	{
		global $path_to_root;
		include_once $path_to_root.'/hrm/includes/hrm_db.inc';
		return trim($employee_id.' '.get_employee_name($employee_id));
	}
}
