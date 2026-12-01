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
*******************************************************************************/
$page_security = 'SA_HRMREPORTS';
if (!isset($path_to_root) || $path_to_root == '')
    $path_to_root  = '../..';
include_once($path_to_root.'/hrm/reporting/report_controller_security.inc');
hrm_require_report_controller(889);
// NOTE: This file is included by reporting/rep889.php
// $path_to_root and session are already initialized when called via report framework.
// Direct access uses the above declarations.
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/data_checks.inc');
include_once($path_to_root.'/hrm/includes/hrm_constants.inc');
include_once($path_to_root.'/hrm/includes/hrm_db.inc');
include_once($path_to_root.'/hrm/includes/hrm_security.inc');
include_once($path_to_root.'/hrm/includes/db/employee_person_worker_db.inc');

/**
 * Resolve one Overtime Report display name at the report's fixed as-of instant.
 *
 * The overtime SQL remains authoritative for cohort, filters, hours, overtime
 * type and ordering and supplies the exact legacy employee_name fallback. Only
 * an accepted canonical link may replace that display value with the canonical
 * Person name.
 *
 * @param array $row
 * @param string|false $as_of
 * @param array|false|null $batch Completed chunk names; null retains singleton compatibility.
 * @return string
 */
function overtime_report_authoritative_name($row, $as_of, $batch=null) {
    $legacy_name = is_array($row) && isset($row['employee_name'])
        ? (string)$row['employee_name'] : '';
    if (!is_array($row) || !isset($row['employee_id'])
        || trim((string)$row['employee_id']) === '' || $as_of === false)
        return $legacy_name;

    $identity = get_hrm_person_worker_report_name_as_of($row['employee_id'], $as_of, $batch);
    if (!is_array($identity) || empty($identity['canonical_linked']))
        return $legacy_name;

    $first_name = isset($identity['first_name']) ? trim((string)$identity['first_name']) : '';
    $middle_name = isset($identity['middle_name']) ? trim((string)$identity['middle_name']) : '';
    $last_name = isset($identity['last_name']) ? trim((string)$identity['last_name']) : '';
    $canonical_name = trim($first_name.' '.($middle_name !== '' ? $middle_name.' ' : '').$last_name);

    return $canonical_name !== '' ? $canonical_name : $legacy_name;
}

/**
 * Print overtime report.
 *
 * @return void
 */
function print_overtime_report() {
    global $path_to_root;

    $year = isset($_POST['PARAM_0']) ? (int)$_POST['PARAM_0'] : (int)date('Y');
    $from_month = isset($_POST['PARAM_1']) ? (int)$_POST['PARAM_1'] : (int)date('n');
    $to_month = isset($_POST['PARAM_2']) ? (int)$_POST['PARAM_2'] : (int)date('n');
    $employee_id = isset($_POST['PARAM_3']) ? $_POST['PARAM_3'] : '';
    $department_id = isset($_POST['PARAM_4']) ? (int)$_POST['PARAM_4'] : 0;
    $comments = isset($_POST['PARAM_5']) ? $_POST['PARAM_5'] : '';
    $orientation = !empty($_POST['PARAM_6']) ? 1 : 0;
    $destination = isset($_POST['PARAM_7']) ? (int)$_POST['PARAM_7'] : 0;

    $from_month = max(1, min(12, $from_month));
    $to_month = max(1, min(12, $to_month));
    if ($from_month > $to_month) {
        $tmp = $from_month;
        $from_month = $to_month;
        $to_month = $tmp;
    }

    if ($destination)
        include_once($path_to_root.'/reporting/includes/excel_report.inc');
    else
        include_once($path_to_root.'/reporting/includes/pdf_report.inc');

    $rep = new FrontReport(_('Overtime Report'), 'OvertimeReport', user_pagesize(), 9, $orientation ? 'L' : 'P');
    $cols = array(0, 80, 230, 290, 340, 420, 520);
    $headers = array(_('Emp ID'), _('Employee'), _('Date'), _('Regular Hrs'), _('OT Hrs'), _('OT Type'));
    $aligns = array('left', 'left', 'left', 'right', 'right', 'right');

    if ($orientation)
        recalculate_cols($cols);

    $rep->Info(
        array(
            0 => $comments,
            1 => array('text' => _('Year'), 'from' => $year, 'to' => ''),
            2 => array('text' => _('Months'), 'from' => $from_month, 'to' => $to_month)
        ),
        $cols,
        $headers,
        $aligns
    );
    $rep->NewPage();

    $overtime_join = "LEFT JOIN ".TB_PREF."overtime ot ON ot.overtime_id = a.overtime_type_id";
    if (function_exists('employee_table_exists') && employee_table_exists('overtime_types'))
        $overtime_join = "LEFT JOIN ".TB_PREF."overtime_types ot ON ot.overtime_id = a.overtime_type_id";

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

    $dec = user_qty_dec();
    $res = db_query($sql, 'could not get overtime report rows');

    if (!$res || db_num_rows($res) == 0) {
        $rep->TextCol(0, 3, _('No overtime rows found for selected criteria.'));
        $rep->End();
        return;
    }

    hrm_log_restricted_employee_projection('overtime_report');
    $as_of = hrm_person_worker_utc_now();

    foreach (hrm_person_worker_name_batch_rows($res, array('employee_id'), $as_of, 'overtime_report_authoritative_name_batch') as $row) {
        $rep->TextCol(0, 1, $row['employee_id']);
        $rep->TextCol(1, 2, overtime_report_authoritative_name($row, $as_of, $GLOBALS['overtime_report_authoritative_name_batch']));
        $rep->TextCol(2, 3, sql2date($row['date']));
        $rep->AmountCol(3, 4, $row['regular_hours'], $dec);
        $rep->AmountCol(4, 5, $row['overtime_hours'], $dec);
        $rep->TextCol(5, 6, $row['overtime_name']);
        $rep->NewLine();
    }

    $rep->End();
}

print_overtime_report();
