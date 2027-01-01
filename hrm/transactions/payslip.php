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

$page_security = 'SA_PAYSLIP';
$path_to_root = '../..';

include_once($path_to_root.'/hrm/includes/hrm_class.inc');
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');

$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(900, 500);
if (user_use_date_picker())
	$js .= get_js_date_picker();

include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/ui/payslip_ui.inc');
include_once($path_to_root.'/hrm/includes/db/payslip_db.inc');
include_once($path_to_root.'/hrm/includes/db/employee_db.inc');
include_once($path_to_root.'/hrm/includes/db/employee_projection_control_db.inc');
hrm_employee_projection_require_readable();
include_once($path_to_root.'/hrm/includes/payroll_engine.inc');

if (isset($_GET['ModifyPaySlip'])) {
	$_SESSION['page_title'] = sprintf(_('Modifying Payslip #%d.'), $_GET['trans_no']);
	$help_context = 'Modifying Payslip';
}
else
	$_SESSION['page_title'] = _($help_context = 'Payslip Entry');

page($_SESSION['page_title'], false, false, '', $js);

//--------------------------------------------------------------------------

function line_start_focus() {
	global $Ajax;
	$Ajax->activate('items_table');
	set_focus('_code_id_edit');
}

//--------------------------------------------------------------------------

if (isset($_GET['AddedID'])) {
	
	$trans_no = (int)$_GET['AddedID'];
	$trans_type = ST_PAYSLIP;

	if($trans_no) {
		display_notification_centered( sprintf(_('Payslip #%d has been entered'), $trans_no));
		display_note(get_gl_view_str($trans_type, $trans_no, _('&View this Transaction')));

		reset_focus();
		// A payslip that is entered here belongs to no payroll period, and only approved payroll periods are paid.
		display_note(_('It is posted to the general ledger. Payment Advice and Payment Batch do not pay it, because it does not belong to an approved payroll period. Ask Finance to record its payment.'), 0, 1);
		hyperlink_params($_SERVER['PHP_SELF'], _('Enter &New Payslip'), 'NewPayslip=Yes');

		hyperlink_params($path_to_root.'/admin/attachments.php', _('Add an Attachment'), 'filterType='.$trans_type.'&trans_no='.$trans_no);
	}
	else
		display_error(_('Payslip number does not exist'));
	
	display_footer_exit();
} 
elseif(isset($_GET['UpdatedID'])) {
	
	$trans_no = (int)$_GET['UpdatedID'];
	$trans_type = ST_PAYSLIP;

	display_notification_centered( _('Employee Payslip has been updated #') . $trans_no);
	display_note(get_gl_view_str($trans_type, $trans_no, _('&View this Journal Entry')));

	hyperlink_no_params($path_to_root.'/hrm/inquiry/payslip_inquiry.php', _('Return to Payslip &Inquiry'));

	display_footer_exit();
}

//--------------------------------------------------------------------------

if(isset($_GET['NewPayslip']))
	create_cart(ST_PAYSLIP, 0);
elseif(isset($_GET['ModifyPaySlip'])) {
	check_is_editable($_GET['trans_type'], $_GET['trans_no']);
	
	if(!isset($_GET['trans_type']) || $_GET['trans_type'] != 0) {
		
	}
	create_cart($_GET['trans_type'], $_GET['trans_no']);
}

//--------------------------------------------------------------------------

function create_cart($type=80, $trans_no=0) {
	global $Refs;

	if (isset($_SESSION['hrm_items']))
		unset($_SESSION['hrm_items']);

	check_is_closed($type, $trans_no);
	$cart = new hrm_cart($type);
	$cart->trans_no = $trans_no;

	if($trans_no != 0) {

	}
	else {
		$cart->tran_date = new_doc_date();
		if (!is_date_in_fiscalyear($cart->tran_date))
			$cart->tran_date = end_fiscalyear();
		$cart->reference = $Refs->get_next(ST_PAYSLIP, null, $cart->tran_date);
	}

	$_POST['Comments'] = $cart->Comments;
	$_POST['reference'] = $cart->reference;
	$_POST['tran_date'] = $cart->tran_date;

	$_SESSION['hrm_items'] = &$cart;
}

//--------------------------------------------------------------------------

if (!isset($_SESSION['hrm_items']) || !is_object($_SESSION['hrm_items']) || !($_SESSION['hrm_items'] instanceof hrm_cart))
	create_cart(ST_PAYSLIP, 0);

$previous_month_anchor = add_months(Today(), -1);
if (!isset($_POST['from_date']) || $_POST['from_date'] == '')
	$_POST['from_date'] = begin_month($previous_month_anchor);
if (!isset($_POST['to_date']) || $_POST['to_date'] == '')
	$_POST['to_date'] = end_month($previous_month_anchor);
if (!isset($_POST['due_date']) || $_POST['due_date'] == '')
	$_POST['due_date'] = Today();

//--------------------------------------------------------------------------

function validate_payslip_generation() {

	if(!$_POST['employee_id']) {
		display_error(_('Employee not selected'));
		set_focus('employee_id');
		return false;
	} 
	if(!is_date($_POST['from_date'])) {
		display_error(_('The entered date is invalid.'));
		set_focus('from_date');
		return false;
	}
	if(!is_date($_POST['to_date'])) {
		display_error(_('The entered date is invalid.'));
		set_focus('to_date');
		return false;
	}
	if(date_comp($_POST['from_date'], $_POST['to_date']) > 0) {
		display_error(_('End date cannot be before the start date'));
		set_focus('from_date');
		return false;
	}
	$existing = get_overlapping_payslip($_POST['employee_id'], $_POST['from_date'], $_POST['to_date']);
	if($existing) {
		display_error(sprintf(_('This employee already has payslip #%d for %s to %s. Payment status: %s. Choose a period that does not include these days.'),
			$existing['payslip_id'], sql2date($existing['from_date']), sql2date($existing['to_date']), payslip_payment_status_label($existing)));
		// The start date is wrong when that payslip already covers it, otherwise the end date reaches into it.
		set_focus($existing['from_date'] <= date2sql($_POST['from_date']) ? 'from_date' : 'to_date');
		return false;
	}
	if(date_comp($_POST['from_date'], Today()) > 0) {
		display_error(_('Cannot pay for the date in the future.'));
		set_focus('from_date');
		return false;
	}
	if(date_comp($_POST['to_date'], Today()) > 0) {
		display_error(_('Cannot pay for the date in the future.'));
		set_focus('to_date');
		return false;
	}
	if(!check_employee_hired($_POST['employee_id'], $_POST['from_date'], $_POST['to_date'])) {
		display_error(_('This employee was not employed in the period.'));
		set_focus('from_date');
		return false;
	}
	if (!\Notrinos\Payroll\PartMonth::hasWorkingDay(array('employee_id' => $_POST['employee_id']), $_POST['from_date'], $_POST['to_date'])) {
		display_error(_('This employee has no working day in the period.'));
		set_focus('to_date');
		return false;
	}
	// The following two cases need to be set in correct order
	if(!employee_has_position($_POST['employee_id'])) {
		display_error(_('Selected Employee does not have a Job Position, please define it first.'));
		set_focus('employee_id');
		return false;
	}
	elseif (function_exists('get_employee_salary_components') && empty(\Notrinos\Payroll\PartMonth::salaryComponents(get_employee_by_code($_POST['employee_id']), date2sql($_POST['from_date']), date2sql($_POST['to_date'])))) {
		display_error(_('No salary components were found for the selected employee and period. Configure salary structure or personal salary first.'));
		set_focus('employee_id');
		return false;
	}
	return true;
}

//--------------------------------------------------------------------------

if(isset($_POST['GeneratePayslip']) && validate_payslip_generation())
	generate_gl_items($_SESSION['hrm_items']);
if(isset($_POST['refresh']))
	$Ajax->activate('payslip_details');
	
//--------------------------------------------------------------------------



if(isset($_POST['Process'])) {
	if (validate_payslip_generation()) {
		$employee = get_employee_by_code(get_post('employee_id'));
		if (!$employee) {
			display_error(_('Selected employee was not found.'));
		} else {
			$preview_context = array(
				'salary_components' => array(
					get_post('employee_id') => \Notrinos\Payroll\PartMonth::salaryComponents($employee, date2sql(get_post('from_date')), date2sql(get_post('to_date')))
				)
			);
			$payslip_doc = calculate_employee_payslip_read_only($employee, get_post('from_date'), get_post('to_date'), 0, $preview_context);
			if (!$payslip_doc) {
				$readiness_error = function_exists('payroll_suspension_readiness_denial_message')
					? payroll_suspension_readiness_denial_message() : '';
				display_error($readiness_error !== '' ? $readiness_error : _('Could not calculate payslip.'));
			} else {
				$payslip_doc->tran_date = get_post('tran_date');
				$payslip_doc->reference = trim((string)get_post('reference'));
				$payslip_doc->comments = trim((string)get_post('Comments'));

				include_once($path_to_root.'/includes/approval/ui/approval_ui.inc');
				$draft_data = \Notrinos\Payroll\ManualPayslip::fromPayslip($payslip_doc);
				$approval_result = approval_check_before_save(ST_PAYSLIP, $draft_data, \Notrinos\Payroll\ManualPayslip::amount($draft_data), array(
					'summary' => sprintf(_('Payslip of %s, %s to %s'), $draft_data['employee_name'], $payslip_doc->from_date, $payslip_doc->to_date),
					'date' => $payslip_doc->tran_date,
					'currency' => get_company_currency(),
					'once' => true,
				));
				if ($approval_result === false)
					$trans_no = post_payslip_to_gl($payslip_doc);
				else
					$trans_no = $approval_result['status'] === 'auto_approved' ? $approval_result['trans_no'] : null;
				if ($trans_no === null) {
					// Not posted. The reason is on the page.
				}
				elseif ($trans_no)
					meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$trans_no);
				else
					display_error(_('Could not post payslip to the general ledger.'));
			}
		}
	}
}

//--------------------------------------------------------------------------



//--------------------------------------------------------------------------

function check_item_data() {
	// DIM-PAY-002: a manually entered payslip line uses the shared new-event classification contract (axis, enabled, open, policy).
	$classification_errors = pay_native_classification_manual_line_errors(get_post('code_id'),
		isset($_POST['dimension_id']) ? $_POST['dimension_id'] : 0, isset($_POST['dimension2_id']) ? $_POST['dimension2_id'] : 0);
	if(count($classification_errors)) {
		foreach($classification_errors as $classification_error)
			display_error($classification_error);
		set_focus('dimension_id');
		return false;
	}
	if(!(input_num('AmountDebit')!=0 ^ input_num('AmountCredit')!=0) ) {
		display_error(_('You must enter either a debit amount or a credit amount.'));
		set_focus('AmountDebit');
			return false;
	}
	if(strlen($_POST['AmountDebit']) && !check_num('AmountDebit', 0)) {
		display_error(_('The debit amount entered is not a valid number or is less than zero.'));
		set_focus('AmountDebit');
		return false;
	}
	elseif(strlen($_POST['AmountCredit']) && !check_num('AmountCredit', 0)) {
		display_error(_('The credit amount entered is not a valid number or is less than zero.'));
		set_focus('AmountCredit');
		return false;
	}
	if(!is_tax_gl_unique(get_post('code_id'))) {
		display_error(_('Cannot post to GL account used by more than one tax type.'));
		set_focus('code_id');
		return false;
	}
	if(!$_SESSION['wa_current_user']->can_access('SA_BANKJOURNAL') && is_bank_account($_POST['code_id'])) {
		display_error(_('Cannot make a journal entry for a bank account. Use banking functions for bank transactions.'));
		set_focus('code_id');
		return false;
	}
	return true;
}

//--------------------------------------------------------------------------

function handle_update_item() {
	
	if($_POST['UpdateItem'] != '' && check_item_data()) {
		if (input_num('AmountDebit') > 0)
			$amount = input_num('AmountDebit');
		else
			$amount = -input_num('AmountCredit');

		$_SESSION['hrm_items']->update_gl_item($_POST['Index'], $_POST['code_id'], $_POST['dimension_id'], $_POST['dimension2_id'], $amount, $_POST['LineMemo'], '', get_post('employee_id'));
	}
	line_start_focus();
}

function handle_delete_item($id) {
	$_SESSION['hrm_items']->remove_gl_item($id);
	line_start_focus();
}

function handle_new_item() {

	if(!check_item_data())
		return;

	if(input_num('AmountDebit') > 0)
		$amount = input_num('AmountDebit');
	else
		$amount = -input_num('AmountCredit');
	
	$_SESSION['hrm_items']->add_gl_item($_POST['code_id'], $_POST['dimension_id'], $_POST['dimension2_id'], $amount, $_POST['LineMemo'], '', get_post('employee_id'));
	line_start_focus();
}

//--------------------------------------------------------------------------



//--------------------------------------------------------------------------

$payslip_entry_selector_as_of = hrm_person_worker_utc_now();
$payslip_entry_name_batch = $_SESSION['hrm_items']->trans_no == 0 ? false : null;
hrm_log_restricted_employee_projection('payslip_entry_selector');

start_form();

echo "<div class='payslip-entry-page'>";
render_payslip_entry_styles();

$emp_error = display_payslip_header($_SESSION['hrm_items']);

submit_center('refresh', _('Generate Payslip Details'), true, '', '');

if(empty($emp_error)) {
	display_order_summary(_('Payslip Details'), $_SESSION['hrm_items']);
}
else
	display_error($emp_error);

echo "<section class='payslip-entry-panel'>";
echo "<div class='payslip-entry-panel-head'><div><h3>".payslip_escape(_('Notes'))."</h3><p>".payslip_escape(_('Comments saved with the posted payslip for audit and payment follow-up.'))."</p></div></div>";
start_table();
textarea_row(_('Comments:'), 'Comments', null, 50, 5);
end_table();
echo "</section>";

display_note(_('Generate Payslip Details shows a preview. Process Payslip waits for approval if a rule requires it. Otherwise, it posts to the general ledger immediately. Payment Batch does not pay manual payslips. Ask Finance to record the payment.'), 0, 1);
submit_center('Process', _('Process Payslip'), true, '', 'default');

// var_dump($_SESSION['hrm_items']);
echo "</div>";
end_form();
end_page();
