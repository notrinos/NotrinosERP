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

/** Database reads for the Hrm reports. */
final class HrmReportQueries
{
	/**
	 * Fetch attendance summary rows for report.
	 *
	 * @param int $year
	 * @param int $month
	 * @param int $department_id
	 * @param string $employee_id
	 * @return resource
	 */
	public static function get_report_attendance_rows($year, $month, $department_id=0, $employee_id='') {
	    $where = array(
	        "YEAR(a.date) = ".db_escape((int)$year),
	        "MONTH(a.date) = ".db_escape((int)$month)
	    );

	    if ((int)$department_id > 0)
	        $where[] = "e.department_id = ".db_escape((int)$department_id);

	    if ($employee_id !== '' && $employee_id !== ALL_TEXT)
	        $where[] = "a.employee_id = ".db_escape($employee_id);

	    $sql = "SELECT
	            a.employee_id,
	            TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name,
	            COALESCE(d.department_name, '') department_name,
	            SUM(CASE WHEN a.status = 0 THEN 1 ELSE 0 END) worked_days,
	            SUM(CASE WHEN a.status = 1 THEN 1 ELSE 0 END) absent_days,
	            SUM(IFNULL(a.overtime_hours, 0)) overtime_hours,
	            SUM(IFNULL(a.regular_hours, 0)) regular_hours
	        FROM ".TB_PREF."attendance a
	        LEFT JOIN ".TB_PREF."employees e ON e.employee_id = a.employee_id
	        LEFT JOIN ".TB_PREF."departments d ON d.department_id = e.department_id
	        WHERE ".implode(' AND ', $where)."
	        GROUP BY a.employee_id, employee_name, department_name
	        ORDER BY a.employee_id";

	    return db_query($sql, 'could not get attendance report rows');
	}

	/**
	 * Fetch leave balance rows by report parameters.
	 *
	 * @param int $year
	 * @param string $employee_id
	 * @param int $leave_id
	 * @return resource
	 */
	public static function get_report_leave_balance_rows($year, $employee_id='', $leave_id=0) {
	    $where = array('lb.fiscal_year = '.db_escape((int)$year));

	    if ($employee_id !== '' && $employee_id !== ALL_TEXT)
	        $where[] = 'lb.employee_id = '.db_escape($employee_id);

	    if ((int)$leave_id > 0)
	        $where[] = 'lb.leave_id = '.db_escape((int)$leave_id);

	    $sql = "SELECT lb.*, lt.leave_name,
	        TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name
	        FROM ".TB_PREF."leave_balances lb
	        LEFT JOIN ".TB_PREF."leave_types lt ON lt.leave_id = lb.leave_id
	        LEFT JOIN ".TB_PREF."employees e ON e.employee_id = lb.employee_id
	        WHERE ".implode(' AND ', $where)."
	        ORDER BY lb.employee_id, lt.leave_name";

	    return db_query($sql, 'could not get leave balance report rows');
	}

	/**
	 * Build payslip report row source by selected filters.
	 *
	 * @param int $year
	 * @param int $month
	 * @param int $department_id
	 * @param string $employee_id
	 * @return resource|false
	 */
	public static function get_report_payslips($year, $month, $department_id=0, $employee_id='') {
	    $table_name = payslip_header_table();
	    if (!$table_name)
	        return false;

	    $year = (int)$year > 0 ? (int)$year : (int)date('Y');
	    $month = max(1, min(12, (int)$month));
		$month_start = sprintf('%04d-%02d-01', $year, $month);
		$month_end = date('Y-m-t', strtotime($month_start));

	    $id_col = payslip_has_column($table_name, 'payslip_id') ? 'payslip_id' : 'payslip_no';
	    $emp_col = payslip_has_column($table_name, 'employee_id') ? 'employee_id' : 'emp_id';
	    $date_col = payslip_has_column($table_name, 'from_date') ? 'from_date' : (payslip_has_column($table_name, 'tran_date') ? 'tran_date' : 'to_date');

	    $employee_join = db_table_exists('employees')
	        ? " LEFT JOIN ".TB_PREF."employees e ON e.employee_id = p.$emp_col "
	        : '';
	    $department_join = db_table_exists('employees')
	        ? " LEFT JOIN ".TB_PREF."departments d ON d.department_id = e.department_id "
	        : '';

	    $select_name = db_table_exists('employees')
	        ? "TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name"
	        : "'' employee_name";

	    $where = array(
	        payslip_non_voided_condition($table_name, 'p'),
			payslip_period_overlap_condition($table_name, $month_start, $month_end, 'p')
	    );

	    if ($employee_id !== '' && $employee_id !== ALL_TEXT)
	        $where[] = "p.$emp_col = ".db_escape($employee_id);

	    if ((int)$department_id > 0 && db_table_exists('employees'))
	        $where[] = "e.department_id = ".db_escape((int)$department_id);

	    $sql = "SELECT p.*, p.".$id_col." payslip_row_id, p.".$emp_col." employee_code,
	        ".$select_name.",
	        COALESCE(d.department_name, '') department_name
	        FROM ".TB_PREF.$table_name." p
	        ".$employee_join."
	        ".$department_join."
	        WHERE ".implode(' AND ', $where)."
	        ORDER BY p.".$emp_col.", p.".$id_col;

	    return db_query($sql, 'could not retrieve payslip report data');
	}

	/**
	 * Get payslip line details for report output.
	 *
	 * @param int $payslip_id
	 * @return resource|false
	 */
	public static function get_report_payslip_lines($payslip_id) {
	    if (!db_table_exists('payslip_details'))
	        return false;

	    $sql = "SELECT * FROM ".TB_PREF."payslip_details
	        WHERE payslip_id = ".db_escape((int)$payslip_id)."
	        ORDER BY display_order, detail_id";

	    return db_query($sql, 'could not retrieve payslip report lines');
	}

	/**
	 * Read departmental payslip totals for the requested period.
	 *
	 * @return mysqli_result|false
	 */
	public static function get_department_cost_report_rows($month_start, $month_end, $department_id)
	{
	    $table = payslip_header_table();
	    if (!$table)
	        return false;

	    $emp_col = payslip_has_column($table, 'employee_id') ? 'employee_id' : 'emp_id';
	    $gross_col = payslip_has_column($table, 'gross_salary') ? 'gross_salary' : 'salary_amount';
	    $ded_col = payslip_has_column($table, 'total_deductions') ? 'total_deductions' : null;
	    $net_col = payslip_has_column($table, 'net_salary') ? 'net_salary' : 'payable_amount';

	    // A payslip counts for the department it was made for, also after a transfer.
	    $department = payslip_has_column($table, 'department_id') ? 'IFNULL(p.department_id, e.department_id)' : 'e.department_id';

	    $where = array(
	        payslip_non_voided_condition($table, 'p'),
			payslip_period_overlap_condition($table, $month_start, $month_end, 'p')
	    );

	    if ($department_id > 0)
	        $where[] = $department." = ".db_escape($department_id);

	    $sql = "SELECT COALESCE(d.department_name, 'Unassigned') department_name,
	        SUM(IFNULL(p.".$gross_col.",0)) gross_total,
	        SUM(IFNULL(".($ded_col ? 'p.'.$ded_col : '0').",0)) ded_total,
	        SUM(IFNULL(p.".$net_col.",0)) net_total
	        FROM ".TB_PREF.$table." p
	        JOIN ".TB_PREF."employees e ON e.employee_id = p.$emp_col
	        LEFT JOIN ".TB_PREF."departments d ON d.department_id = ".$department."
	        WHERE ".implode(' AND ', $where)."
	        GROUP BY d.department_name
	        ORDER BY d.department_name";

	    return db_query($sql, 'could not get department cost report rows');
	}

	/**
	 * Read employee documents with expiry dates matching the report filters.
	 *
	 * @return mysqli_result|false
	 */
	public static function get_document_expiry_report_rows($from_date, $to_date, $doc_type_id, $department_id)
	{
	    $where = array('d.expiry_date IS NOT NULL');

	    if (is_date($from_date))
	        $where[] = 'd.expiry_date >= '.db_escape(date2sql($from_date));

	    if (is_date($to_date))
	        $where[] = 'd.expiry_date <= '.db_escape(date2sql($to_date));

	    if ($doc_type_id > 0)
	        $where[] = 'd.doc_type_id = '.db_escape($doc_type_id);

	    if ($department_id > 0)
	        $where[] = 'e.department_id = '.db_escape($department_id);

	    $sql = "SELECT d.*, t.type_name, e.first_name, e.last_name, e.employee_id,
	        TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name
	        FROM ".TB_PREF."employee_documents d
	        LEFT JOIN ".TB_PREF."document_types t ON t.doc_type_id = d.doc_type_id
	        LEFT JOIN ".TB_PREF."employees e ON e.employee_id = d.employee_id
	        WHERE ".implode(' AND ', $where)."
	        ORDER BY d.expiry_date ASC, e.employee_id";

	    return db_query($sql, 'could not get document expiry report rows');
	}

	/**
	 * Read the employee list and its job and department labels.
	 *
	 * @return mysqli_result|false
	 */
	public static function get_employee_list_report_rows($department_id, $position_id, $grade_id, $status_filter, $show_inactive)
	{
	    $where = array('1=1');

	    if ($department_id > 0)
	        $where[] = "e.department_id = ".db_escape($department_id);

	    if ($position_id > 0)
	        $where[] = "e.position_id = ".db_escape($position_id);

	    if ($grade_id > 0)
	        $where[] = "e.grade_id = ".db_escape($grade_id);

	    if ($status_filter === 'active')
	        $where[] = "e.inactive = 0";
	    elseif ($status_filter === 'inactive')
	        $where[] = "e.inactive = 1";
	    elseif (!$show_inactive)
	        $where[] = "e.inactive = 0";

	    $sql = "SELECT e.employee_id,
	        TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name,
	        COALESCE(d.department_name, '') department_name,
	        COALESCE(p.position_name, '') position_name,
	        COALESCE(g.grade_name, '') grade_name,
	        e.inactive
	        FROM ".TB_PREF."employees e
	        LEFT JOIN ".TB_PREF."departments d ON d.department_id = e.department_id
	        LEFT JOIN ".TB_PREF."positions p ON p.position_id = e.position_id
	        LEFT JOIN ".TB_PREF."pay_grades g ON g.grade_id = e.grade_id
	        WHERE ".implode(' AND ', $where)."
	        ORDER BY e.employee_id";

	    return db_query($sql, 'could not get employee list report rows');
	}

	/**
	 * Read active and inactive headcounts by department at the selected date.
	 *
	 * @return mysqli_result|false
	 */
	public static function get_headcount_report_rows($department_id, $employment_type, $as_at_date, $show_inactive)
	{
	    $where = array('1=1');

	    if ($department_id > 0)
	        $where[] = 'e.department_id = '.db_escape($department_id);

	    if ($employment_type !== '' && $employment_type !== ALL_TEXT)
	        $where[] = 'e.employment_type = '.db_escape((int)$employment_type);

	    if (is_date($as_at_date)) {
	        $as_at_sql = date2sql($as_at_date);
	        $where[] = "(e.hire_date IS NULL OR e.hire_date = '0000-00-00' OR e.hire_date <= ".db_escape($as_at_sql).")";
	        $where[] = "(e.released_date IS NULL OR e.released_date = '0000-00-00' OR e.released_date = '' OR e.released_date > ".db_escape($as_at_sql).")";
	    }

	    if (!$show_inactive)
	        $where[] = 'e.inactive = 0';

	    $sql = "SELECT COALESCE(d.department_name, 'Unassigned') department_name,
	        SUM(CASE WHEN e.inactive = 0 THEN 1 ELSE 0 END) active_count,
	        SUM(CASE WHEN e.inactive = 1 THEN 1 ELSE 0 END) inactive_count
	        FROM ".TB_PREF."employees e
	        LEFT JOIN ".TB_PREF."departments d ON d.department_id = e.department_id
	        WHERE ".implode(' AND ', $where)."
	        GROUP BY d.department_name
	        ORDER BY d.department_name";

	    return db_query($sql, 'could not get headcount report rows');
	}

	/**
	 * Read employee loan balances matching the report filters.
	 *
	 * @return mysqli_result|false
	 */
	public static function get_loan_outstanding_report_rows($employee_id, $loan_type_id, $loan_status)
	{
	    $where = array('1=1');

	    if ($employee_id !== '' && $employee_id !== ALL_TEXT)
	        $where[] = 'l.employee_id = '.db_escape($employee_id);

	    if ($loan_type_id > 0)
	        $where[] = 'l.loan_type_id = '.db_escape($loan_type_id);

	    if ($loan_status !== '' && $loan_status !== null)
	        $where[] = 'l.status = '.db_escape((int)$loan_status);

	    $sql = "SELECT l.*, lt.loan_type_name,
	        TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name
	        FROM ".TB_PREF."employee_loans l
	        LEFT JOIN ".TB_PREF."loan_types lt ON lt.loan_type_id = l.loan_type_id
	        LEFT JOIN ".TB_PREF."employees e ON e.employee_id = l.employee_id
	        WHERE ".implode(' AND ', $where)."
	        ORDER BY l.loan_date DESC, l.loan_id DESC";

	    return db_query($sql, 'could not get loan outstanding report rows');
	}

	/**
	 * Read attendance rows with positive overtime in the requested months.
	 *
	 * @return mysqli_result|false
	 */
	public static function get_overtime_report_rows($year, $from_month, $to_month, $employee_id, $department_id)
	{
	    global $path_to_root;
	    include_once $path_to_root.'/hrm/includes/db/overtime_type_db.inc';
	    $overtime_join = "LEFT JOIN ".TB_PREF.\overtime_type_table()." ot ON ot.overtime_id = a.overtime_type_id";

	    $where = array(
	        'YEAR(a.date) = '.db_escape($year),
	        'MONTH(a.date) >= '.db_escape($from_month),
	        'MONTH(a.date) <= '.db_escape($to_month),
	        'IFNULL(a.overtime_hours,0) > 0'
	    );

	    if ($employee_id !== '' && $employee_id !== ALL_TEXT)
	        $where[] = 'a.employee_id = '.db_escape($employee_id);

	    if ($department_id > 0)
	        $where[] = 'e.department_id = '.db_escape($department_id);

	    $sql = "SELECT a.employee_id,
	        TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name,
	        a.date, a.regular_hours, a.overtime_hours, COALESCE(ot.overtime_name, '') overtime_name
	        FROM ".TB_PREF."attendance a
	        LEFT JOIN ".TB_PREF."employees e ON e.employee_id = a.employee_id
	        ".$overtime_join."
	        WHERE ".implode(' AND ', $where)."
	        ORDER BY a.employee_id, a.date";

	    return db_query($sql, 'could not get overtime report rows');
	}

	/**
	 * Read the amounts and employee labels for a salary-sheet period.
	 *
	 * @return mysqli_result|false
	 */
	public static function get_salary_sheet_report_rows($month_start, $month_end, $employee_id, $department_id)
	{
	    $table = payslip_header_table();
	    if (!$table)
	        return false;

	    $emp_col = payslip_has_column($table, 'employee_id') ? 'employee_id' : 'emp_id';
	    $gross_col = payslip_has_column($table, 'gross_salary') ? 'gross_salary' : 'salary_amount';
	    $ded_col = payslip_has_column($table, 'total_deductions') ? 'total_deductions' : null;
	    $net_col = payslip_has_column($table, 'net_salary') ? 'net_salary' : 'payable_amount';

	    $where = array(
	        payslip_non_voided_condition($table, 'p'),
			payslip_period_overlap_condition($table, $month_start, $month_end, 'p')
	    );

	    if ($employee_id !== '' && $employee_id !== ALL_TEXT)
	        $where[] = "p.$emp_col = ".db_escape($employee_id);

	    if ($department_id > 0)
	        $where[] = "e.department_id = ".db_escape($department_id);

	    $sql = "SELECT p.".$emp_col." employee_id,
	        TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name,
	        p.".$gross_col." gross_salary,
	        ".($ded_col ? 'p.'.$ded_col : '0')." total_deductions,
	        p.$net_col net_salary,
	        p.reference
	        FROM ".TB_PREF.$table." p
	        LEFT JOIN ".TB_PREF."employees e ON e.employee_id = p.".$emp_col."
	        WHERE ".implode(' AND ', $where)."
	        ORDER BY p.".$emp_col;

	    return db_query($sql, 'could not get salary sheet report rows');
	}
}
