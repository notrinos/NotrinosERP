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
$page_security = 'SA_PAYSLIPINQUIRY';
$path_to_root = "../..";
include($path_to_root . "/includes/session.inc");
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/hrm_db.inc');
include_once($path_to_root.'/hrm/includes/hrm_security.inc');
include_once($path_to_root.'/hrm/includes/db/employee_person_worker_db.inc');

page(_("Payslip View"));

/**
 * Get payslip id column for active payslip header table.
 *
 * @return string
 */
function payslip_view_id_column() {
    $table_name = payslip_header_table();
    if ($table_name && payslip_has_column($table_name, 'payslip_id'))
        return 'payslip_id';

    return 'payslip_no';
}

/**
 * Build a dropdown list of recent payslips.
 *
 * @param int $limit
 * @return array
 */
function get_payslip_view_list($limit=200) {
    $table_name = payslip_header_table();
    if (!$table_name)
        return array();

    $id_col = payslip_view_id_column();
    $emp_col = payslip_has_column($table_name, 'employee_id') ? 'employee_id' : 'emp_id';
    $date_col = payslip_has_column($table_name, 'tran_date') ? 'tran_date' : (payslip_has_column($table_name, 'from_date') ? 'from_date' : $id_col);

    $sql = "SELECT p.".$id_col." id, p.".$emp_col." employee_code, p.from_date, p.to_date
        FROM ".TB_PREF.$table_name." p
        ORDER BY p.".$date_col." DESC, p.".$id_col." DESC
        LIMIT ".(int)$limit;
    $result = db_query($sql, 'could not get payslip list');

    $list = array('' => _('Select a payslip'));
    while ($row = db_fetch($result)) {
        $label = '#'.$row['id'].' - '.$row['employee_code'];
        if (!empty($row['from_date']) || !empty($row['to_date']))
            $label .= ' ('.sql2date($row['from_date']).' - '.sql2date($row['to_date']).')';
        $list[$row['id']] = $label;
    }

    return $list;
}

/**
 * Get the selected payslip's display employee name at one fixed as-of instant.
 *
 * The existing payslip-history employee-name projection remains the exact
 * fallback. Canonical Person/Worker identity may replace only that visible
 * name after accepted link evidence and existing identity-read authorization.
 *
 * @param string $employee_code
 * @param string|false $as_of
 * @return string
 */
function get_payslip_view_employee_name($employee_code, $as_of=false) {
    if ($employee_code === '' || !employee_table_exists('employees'))
        return '';

    // Preserve the pre-adoption wrapper contract for existing one-argument use.
    if ($as_of === false)
        return get_payslip_history_employee_name($employee_code);

    $legacy_name = get_payslip_history_employee_name($employee_code);
    if ($legacy_name === '')
        return '';

    $identity = get_hrm_person_worker_report_name_as_of($employee_code, $as_of);
    if (!is_array($identity) || empty($identity['canonical_linked']))
        return $legacy_name;

    // A retained link snapshot exists before its linked_at boundary too. Only
    // adopt its canonical name when the as-of Person is the Worker's current
    // canonical Person; pre-link snapshots must keep the exact legacy name.
    $as_of_identity = get_hrm_person_worker_as_of($employee_code, $as_of);
    $current_binding = get_hrm_person_worker_binding($employee_code);
    if (!is_array($as_of_identity) || !is_array($current_binding)
        || !isset($as_of_identity['person_id'], $current_binding['person_id'])
        || (int)$as_of_identity['person_id'] <= 0
        || (int)$as_of_identity['person_id'] !== (int)$current_binding['person_id'])
        return $legacy_name;

    $first_name = isset($identity['first_name']) ? trim((string)$identity['first_name']) : '';
    $middle_name = isset($identity['middle_name']) ? trim((string)$identity['middle_name']) : '';
    $last_name = isset($identity['last_name']) ? trim((string)$identity['last_name']) : '';
    $canonical_name = trim($first_name.' '.($middle_name !== '' ? $middle_name.' ' : '').$last_name);

    return $canonical_name !== '' ? $canonical_name : $legacy_name;
}

if (isset($_GET['payslip_id']))
    $_POST['payslip_id'] = (int)$_GET['payslip_id'];
elseif (isset($_GET['trans_no']))
    $_POST['payslip_id'] = (int)$_GET['trans_no'];

if (!isset($_POST['payslip_id']))
    $_POST['payslip_id'] = '';

if(list_updated('payslip_id') || get_post('show'))
    $Ajax->activate('_page_body');

start_form();
start_table(TABLESTYLE_NOBORDER);
start_row();
label_cell(_('Payslip:'));
$payslip_list = get_payslip_view_list();
echo '<td>'.array_selector('payslip_id', null, $payslip_list, array('select_submit' => true)).'</td>';
submit_cells('show', _('Show'), '', _('Show selected payslip'), 'default');
end_row();
end_table(1);

$selected_id = (int)$_POST['payslip_id'];
if ($selected_id > 0) {
    $header = get_payslip($selected_id);
    if (!$header) {
        display_error(_('Selected payslip was not found.'));
    } else {
        $id_col = payslip_view_id_column();
        $emp_col = isset($header['employee_id']) ? 'employee_id' : 'emp_id';
        $employee_code = isset($header[$emp_col]) ? $header[$emp_col] : '';
        $payslip_view_as_of = hrm_person_worker_utc_now();
        $employee_name = get_payslip_view_employee_name((string)$employee_code, $payslip_view_as_of);
        if ($employee_name !== '')
            hrm_log_restricted_employee_projection('payslip_history_employee_name');
        $gross_amount = isset($header['gross_salary']) ? $header['gross_salary'] : (isset($header['salary_amount']) ? $header['salary_amount'] : null);
        $net_amount = payslip_payable_amount($header);

        start_outer_table(TABLESTYLE2);

        table_section(1);

        label_row(_('Payslip #:'), $header[$id_col]);
        if (isset($header['reference']) && $header['reference'] !== '')
            label_row(_('Reference:'), $header['reference']);
        if (isset($header['payroll_period_id']))
            label_row(_('Payroll Period:'), (int)$header['payroll_period_id'] > 0 ? $header['payroll_period_id'] : _('Manual Entry'));
        if (isset($header['trans_no']) && (int)$header['trans_no'] > 0)
            label_row(_('GL Transaction #:'), $header['trans_no']);
        label_row(_('Employee ID:'), $employee_code);
        if ($employee_name !== '')
            label_row(_('Employee Name:'), $employee_name);
        if (isset($header['from_date']))
            label_row(_('From Date:'), sql2date($header['from_date']));
        if (isset($header['to_date']))
            label_row(_('To Date:'), sql2date($header['to_date']));
        if (isset($header['tran_date']))
            label_row(_('Transaction Date:'), sql2date($header['tran_date']));

        table_section(2);

        if ($gross_amount !== null)
            label_row(_('Gross Salary:'), price_format($gross_amount));
        if (isset($header['total_deductions']))
            label_row(_('Total Deductions:'), price_format($header['total_deductions']));
        if (isset($header['net_salary']) || isset($header['payable_amount']))
            label_row(_('Net Salary:'), price_format($net_amount));
        if (isset($header['working_days']))
            label_row(_('Working Days:'), price_format($header['working_days']));
        if (isset($header['worked_days']))
            label_row(_('Worked Days:'), price_format($header['worked_days']));
        if (isset($header['leave_days']))
            label_row(_('Leave Days:'), price_format($header['leave_days']));
        if (isset($header['absent_days']))
            label_row(_('Absent Days:'), price_format($header['absent_days']));
        if (isset($header['overtime_hours']))
            label_row(_('Overtime Hours:'), price_format($header['overtime_hours']));
        if (isset($header['loan_deduction']))
            label_row(_('Loan Deduction:'), price_format($header['loan_deduction']));

        end_outer_table(1);

        $details = get_payslip_details($selected_id);
        if ($details && db_num_rows($details) > 0) {
            start_table(TABLESTYLE);
            table_header(array(_('Element'), _('Category'), _('Amount Type'), _('Earnings'), _('Deductions')));

            while ($line = db_fetch($details)) {
                $line_name = isset($line['element_name']) && $line['element_name'] !== ''
                    ? $line['element_name']
                    : (isset($line['element_id']) ? '#'.$line['element_id'] : '');
                $category = isset($line['element_category']) ? (int)$line['element_category'] : 0;
                $amount_type = isset($line['amount_type']) ? (int)$line['amount_type'] : 0;
                $final_amount = isset($line['final_amount']) ? (float)$line['final_amount'] : 0;
                $is_deduction = !empty($line['is_deduction']);

                label_cell($line_name);
                label_cell((string)$category);
                label_cell((string)$amount_type);
                if ($is_deduction) {
                    label_cell('');
                    amount_cell($final_amount);
                } else {
                    amount_cell($final_amount);
                    label_cell('');
                }
                end_row();
            }

            end_table(1);
        } else {
            display_note(_('No payslip line details found for this payslip.'), 0, 1);
        }
    }
}

end_form();

end_page();
