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
require_once(__DIR__.'/../../includes/value_helpers.inc');
$page_security = 'SA_EMPLOYEETRANSVIEW';
$path_to_root = "../..";
include_once($path_to_root . '/includes/db_pager.inc');
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root . "/includes/session.inc");
include_once($path_to_root.'/hrm/includes/db/employee_projection_control_db.inc');
hrm_employee_projection_require_readable();
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/hrm/includes/hrm_ui.inc');
include_once($path_to_root . '/hrm/includes/db/payslip_db.inc');
include_once($path_to_root . '/hrm/includes/db/loan_db.inc');
include_once($path_to_root . '/hrm/includes/hrm_security.inc');
include_once($path_to_root . '/hrm/includes/db/employee_person_worker_db.inc');

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page(_($help_context = "Employee Transactions"), false, false, '', $js);

/**
 * Resolve one Employee Transactions selector label at the page-level instant.
 *
 * Employee Transactions remains authorized by SA_EMPLOYEETRANSVIEW, which does
 * not grant Person/Worker identity-read access. Canonical naming is additive
 * only when the same principal independently holds an approved identity-read
 * capability. The submitted employee_id and every inquiry filter remain exact
 * legacy values; this helper changes presentation only.
 *
 * @param array $row
 * @return string
 */
function employee_trans_authoritative_employee_list($row) {
    global $employee_trans_selector_as_of;
    global $employee_trans_selector_name_batch;

    $legacy_label = _format_employee_list($row);
    if (!is_array($row) || !isset($row[0]) || trim((string)$row[0]) === ''
        || $employee_trans_selector_as_of === false)
        return $legacy_label;

    $identity = get_hrm_person_worker_report_name_as_of(
        $row[0], $employee_trans_selector_as_of, $employee_trans_selector_name_batch
    );
    if (!is_array($identity) || empty($identity['canonical_linked']))
        return $legacy_label;

    $first_name = isset($identity['first_name']) ? trim((string)$identity['first_name']) : '';
    $middle_name = isset($identity['middle_name']) ? trim((string)$identity['middle_name']) : '';
    $last_name = isset($identity['last_name']) ? trim((string)$identity['last_name']) : '';
    $canonical_name = trim($first_name.' '.($middle_name !== '' ? $middle_name.' ' : '').$last_name);
    if ($canonical_name === '')
        return $legacy_label;

    return (user_show_codes() ? ((string)$row[0].' - ') : '').$canonical_name;
}

/**
 * Format a payslip number column for pager output.
 *
 * @param array $row
 * @param string $cell
 * @return string
 */
function employee_trans_payslip_number($row, $cell) {
    return $cell === null ? '' : $cell;
}

/**
 * Format loan status labels for pager output.
 *
 * @param array $row
 * @param string $cell
 * @return string
 */
function employee_trans_loan_status($row, $cell) {
    $status_labels = array(0 => _('Pending'), 1 => _('Active'), 2 => _('Completed'), 3 => _('Cancelled'));
    $status = (int)$cell;

    return isset($status_labels[$status]) ? $status_labels[$status] : $cell;
}

/**
 * Format loan repayment status labels for pager output.
 *
 * @param array $row
 * @param string $cell
 * @return string
 */
function employee_trans_repayment_status($row, $cell) {
    $status_labels = array(0 => _('Scheduled'), 1 => _('Paid'), 2 => _('Overdue'));
    $status = (int)$cell;

    return isset($status_labels[$status]) ? $status_labels[$status] : $cell;
}

/**
 * Render a bank payment number for pager output: a link only for a user who may open the payment.
 *
 * @param array $row
 * @param string $cell
 * @return string
 */
function employee_trans_payment_view($row, $cell) {
    $label = $cell !== '' ? $cell : $row['trans_no'];
    return user_check_access('SA_BANKTRANSVIEW') ? get_trans_view_str(ST_BANKPAYMENT, $row['trans_no'], $label) : $label;
}

/**
 * Render a GL view link for pager output, only for a user who may see GL postings.
 *
 * @param array $row
 * @param string $cell
 * @return string
 */
function employee_trans_payment_gl_view($row, $cell) {
    return user_check_access('SA_GLTRANSVIEW') ? get_gl_view_str(ST_BANKPAYMENT, $row['trans_no'], _('GL')) : '';
}

/**
 * Render the payslip transactions pager.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return void
 */
function display_employee_payslip_transactions($employee_id, $from_date, $to_date) {
    $sql = get_employee_payslip_inquiry_sql($employee_id, $from_date, $to_date);
    if ($sql === false) {
        display_warning(_('Payslip header table is not available.'));
        return;
    }

    $cols = array(
        _('Payslip') => array('name' => 'payslip_no', 'fun' => 'employee_trans_payslip_number', 'ord' => 'desc'),
        _('From') => array('name' => 'from_date', 'type' => 'date', 'ord' => ''),
        _('To') => array('name' => 'to_date', 'type' => 'date', 'ord' => ''),
        _('Gross') => array('name' => 'gross_amount', 'type' => 'amount'),
        _('Deductions') => array('name' => 'deduction_amount', 'type' => 'amount'),
        _('Net') => array('name' => 'net_amount', 'type' => 'amount')
    );

    $table =& new_db_pager('employee_payslip_tbl', $sql, $cols);
    $table->width = '95%';
    display_db_pager($table);
}

/**
 * Render the loan transactions pager.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return void
 */
function display_employee_loan_transactions($employee_id, $from_date, $to_date) {
    $cols = array(
        _('Loan ID') => array('name' => 'loan_id', 'ord' => 'desc'),
        _('Loan Type') => array('name' => 'loan_type_name', 'ord' => ''),
        _('Loan Date') => array('name' => 'loan_date', 'type' => 'date', 'ord' => ''),
        _('Amount') => array('name' => 'loan_amount', 'type' => 'amount'),
        _('Outstanding') => array('name' => 'outstanding_amount', 'type' => 'amount'),
        _('Status') => array('name' => 'status', 'fun' => 'employee_trans_loan_status', 'ord' => '')
    );

    $table =& new_db_pager('employee_loan_tbl', get_employee_loan_inquiry_sql($employee_id, $from_date, $to_date), $cols);
    $table->width = '95%';
    display_db_pager($table);
}

/**
 * Render the loan repayment transactions pager.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return void
 */
function display_employee_repayment_transactions($employee_id, $from_date, $to_date) {
    $cols = array(
        _('Repayment ID') => array('name' => 'repayment_id', 'ord' => 'desc'),
        _('Loan ID') => array('name' => 'loan_id', 'ord' => ''),
        _('Loan Type') => array('name' => 'loan_type_name', 'ord' => ''),
        _('Installment #') => array('name' => 'installment_no', 'ord' => ''),
        _('Due Date') => array('name' => 'due_date', 'type' => 'date', 'ord' => 'desc'),
        _('Total Amount') => array('name' => 'total_amount', 'type' => 'amount'),
        _('Paid Amount') => array('name' => 'paid_amount', 'type' => 'amount'),
        _('Outstanding') => array('name' => 'outstanding_amount', 'type' => 'amount'),
        _('Status') => array('name' => 'status', 'fun' => 'employee_trans_repayment_status', 'ord' => '')
    );

    $table =& new_db_pager('employee_repayment_tbl', get_employee_repayment_inquiry_sql($employee_id, $from_date, $to_date), $cols);
    $table->width = '95%';
    display_db_pager($table);
}

/**
 * Render the payment transactions pager.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return void
 */
function display_employee_payment_transactions($employee_id, $from_date, $to_date) {
    $cols = array(
        _('#') => array('name' => 'trans_no', 'fun' => 'employee_trans_payment_view', 'ord' => '', 'align' => 'center'),
        _('Date') => array('name' => 'trans_date', 'type' => 'date', 'ord' => 'desc'),
        _('Reference') => array('name' => 'reference', 'ord' => ''),
        _('Bank Account') => array('name' => 'bank_account_name', 'ord' => ''),
        _('Amount') => array('name' => 'payment_amount', 'type' => 'amount'),
        _('Memo') => array('name' => 'memo_'),
        array('insert' => true, 'fun' => 'employee_trans_payment_gl_view', 'align' => 'center')
    );

    $table =& new_db_pager('employee_payment_tbl', get_employee_payment_inquiry_sql($employee_id, $from_date, $to_date), $cols);
    $table->width = '95%';
    display_db_pager($table);
}

if (!isset($_POST['from_date']))
    $_POST['from_date'] = begin_month(Today());
if (!isset($_POST['to_date']))
    $_POST['to_date'] = end_month(Today());

$employee_trans_selector_as_of = hrm_person_worker_utc_now();
$employee_trans_selector_name_batch = false;
hrm_log_restricted_employee_projection('employee_transactions_selector');

start_form(true);
start_table(TABLESTYLE_NOBORDER);
start_row();
employees_list_cells(_('Employee:'), 'employee_id', null, false, false, false, false, array(
    'format' => 'employee_trans_authoritative_employee_list',
    'employee_name_batch' => array('as_of' => $employee_trans_selector_as_of, 'target' => 'employee_trans_selector_name_batch')
));
date_cells(_('From Date:'), 'from_date');
date_cells(_('To Date:'), 'to_date');
submit_cells('Search', _('Apply Filter'));
end_row();
end_table(1);

$employee_id = get_post('employee_id', '');
if ($employee_id != '' && $employee_id != ALL_TEXT) {
    $tabs = array(
        'payslips' => array(_('Payslip Transactions'), true),
        'loans' => array(_('Loan Transactions'), true),
        'repayments' => array(_('Loan Repayment Transactions'), true),
        'payments' => array(_('Payment Transactions'), true)
    );

    tabbed_content_start('employee_trans_tabs', $tabs);

    switch (get_post('_employee_trans_tabs_sel')) {
        case 'loans':
            display_employee_loan_transactions($employee_id, get_post('from_date'), get_post('to_date'));
            break;

        case 'repayments':
            display_employee_repayment_transactions($employee_id, get_post('from_date'), get_post('to_date'));
            break;

        case 'payments':
            display_employee_payment_transactions($employee_id, get_post('from_date'), get_post('to_date'));
            break;

        case 'payslips':
        default:
            display_employee_payslip_transactions($employee_id, get_post('from_date'), get_post('to_date'));
            break;
    }

    tabbed_content_end();
}

end_form();

end_page();

