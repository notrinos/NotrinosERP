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
$page_security = 'SA_SALESPAYMNT';
$path_to_root = '..';
include_once($path_to_root.'/includes/ui/allocation_cart.inc');
$help_context = 'Sales'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/banking.inc');
include_once($path_to_root.'/includes/data_checks.inc');
include_once($path_to_root.'/sales/includes/db/debtors_master_entity.inc');
include_once($path_to_root.'/sales/includes/sales_db.inc');
include_once($path_to_root.'/reporting/includes/reporting.inc');

use Notrinos\Navigation\SessionEntryDraft;

$payment_draft_fields = array('customer_id', 'BranchID', 'bank_account', 'DateBanked', 'ref', 'bank_amount',
	'charge', 'dimension_id', 'dimension2_id', 'discount', 'amount', 'memo_');
$payment_draft = $_SESSION['customer_payment_draft'] ?? null;
$resume_payment = SessionEntryDraft::isResume($payment_draft);
if (isset($_SERVER['HTTP_X_ENTRY_DRAFT'])) {
	$payment_record = (int)get_post('customer_id').':'.(int)get_post('bank_account');
	SessionEntryDraft::requireSave($payment_draft, $page_security, $payment_record);
	$allocation = $_SESSION['alloc'] ?? null;
	if (!$allocation || $allocation->type != ST_CUSTPAYMENT || $allocation->trans_no
		|| (int)$allocation->person_id !== (int)get_post('customer_id')) {
		SessionEntryDraft::finish(409);
	}
	$values = SessionEntryDraft::capture($payment_draft_fields);
	if (!isset($values['customer_id'], $values['bank_account'], $values['BranchID'])
		|| !branch_in_foreign_table($values['customer_id'], $values['BranchID'], 'cust_branch')) {
		SessionEntryDraft::finish(422);
	}
	$allocations = array();
	foreach ($allocation->allocs as $index => $transaction) {
		if (!isset($_POST['amount'.$index]) || $_POST['amount'.$index] === '')
			continue;
		if (!is_string($_POST['amount'.$index]) || strlen($_POST['amount'.$index]) > 40 || !check_num('amount'.$index, 0))
			SessionEntryDraft::finish(422);
		$amount = input_num('amount'.$index);
		if ($amount > 0)
			$allocations[$transaction->type.':'.$transaction->type_no] = $amount;
	}
	$payment_draft['values'] = $values;
	$payment_draft['allocations'] = $allocations;
	++$payment_draft['revision'];
	$_SESSION['customer_payment_draft'] = $payment_draft;
	SessionEntryDraft::finish(204, $payment_draft['revision']);
}

$payment_editor = !isset($_GET['trans_no']) && !isset($_GET['AddedID']) && !isset($_GET['UpdatedID'])
	&& !(int)get_post('trans_no');
$stale_payment = false;
if ($payment_editor) {
	SessionEntryDraft::loadAssets($path_to_root);
	$stale_payment = get_post('AddPaymentItem') && isset($_POST['_entry_draft_key'])
		&& (!SessionEntryDraft::isCurrent($payment_draft) || ($_SESSION['alloc']->type ?? null) != ST_CUSTPAYMENT
			|| (int)($_SESSION['alloc']->person_id ?? 0) !== (int)get_post('customer_id'));
}

$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(900, 500);
if (user_use_date_picker())
	$js .= get_js_date_picker();

add_js_file('payalloc.js');

page(_($help_context = 'Customer Payment Entry'), false, false, '', $js);
if ($stale_payment) {
	display_error(_('This payment draft is no longer open. Reopen Customer Payment Entry before posting.'));
	hyperlink_no_params($path_to_root.'/sales/customer_payments.php', _('Customer Payment Entry'));
	display_footer_exit();
}

//----------------------------------------------------------------------------------------------

check_db_has_customers(_('There are no customers defined in the system.'));
check_db_has_bank_accounts(_('There are no bank accounts defined in the system.'));

//----------------------------------------------------------------------------------------

$payment_restored = false;
if ($payment_editor && $resume_payment && $payment_draft['values']) {
	$values = $payment_draft['values'];
	if (!branch_in_foreign_table($values['customer_id'], $values['BranchID'], 'cust_branch')
		|| !get_bank_account($values['bank_account'])) {
		display_warning(_('The saved customer or bank account is no longer available.'));
	} else {
		$_POST = $values;
		$payment_restored = true;
		$_SESSION['alloc'] = new allocation(ST_CUSTPAYMENT, 0, $values['customer_id'], PT_CUSTOMER);
		$remaining_allocations = $payment_draft['allocations'];
		foreach ($_SESSION['alloc']->allocs as $transaction) {
			$key = $transaction->type.':'.$transaction->type_no;
			$amount = $remaining_allocations[$key] ?? 0;
			if ($amount > 0 && $amount <= abs($transaction->amount) - $transaction->amount_allocated) {
				$transaction->current_allocated = $amount;
				unset($remaining_allocations[$key]);
			}
		}
		if ($remaining_allocations)
			display_warning(_('An outstanding balance changed. Review the allocations before posting.'));
	}
}

if (isset($_GET['customer_id']) && !$payment_restored)
	$_POST['customer_id'] = $_GET['customer_id'];

if (!isset($_POST['bank_account'])) { // first page call
	$_SESSION['alloc'] = new allocation(ST_CUSTPAYMENT, 0, get_post('customer_id'));

	if (isset($_GET['SInvoice'])) {
		//  get date and customer
		$type = !isset($_GET['Type']) ? ST_SALESINVOICE : $_GET['Type'];
		$cust = !isset($_GET['customer_id']) ? null : $_GET['customer_id'];
		$inv = get_customer_trans($_GET['SInvoice'], $type,  $cust);
		$dflt_act = get_default_bank_account($inv['curr_code']);
		$_POST['bank_account'] = $dflt_act['id'];
		if ($inv) {
			$_POST['customer_id'] = $inv['debtor_no'];
			$_SESSION['alloc']->set_person($inv['debtor_no'], PT_CUSTOMER);
			$_SESSION['alloc']->read();
			$_POST['BranchID'] = $inv['branch_code'];
			$_POST['DateBanked'] = sql2date($inv['tran_date']);
			foreach($_SESSION['alloc']->allocs as $line => $trans) {
				if ($trans->type == $type && $trans->type_no == $_GET['SInvoice']) {
					$un_allocated = $trans->amount - $trans->amount_allocated;
					if ($un_allocated){
						$_SESSION['alloc']->allocs[$line]->current_allocated = $un_allocated;
						$_POST['amount'] = $_POST['amount'.$line] = price_format($un_allocated);
					}
					break;
				}
			}
			unset($inv);
		}
		else
			display_error(_('Invalid sales invoice number.'));
	}
}

if (list_updated('BranchID')) {
	// when branch is selected via external editor also customer can change
	$br = get_branch(get_post('BranchID'));
	$_POST['customer_id'] = $br['debtor_no'];
	$_SESSION['alloc']->person_id = $br['debtor_no'];
	$Ajax->activate('customer_id');
}
if (!isset($_POST['customer_id'])) {
	$_POST['customer_id'] = get_global_customer(false);
	$_SESSION['alloc']->set_person($_POST['customer_id'], PT_CUSTOMER);
	$_SESSION['alloc']->read();
	$dflt_act = get_default_bank_account($_SESSION['alloc']->person_curr);
	$_POST['bank_account'] = $dflt_act['id'];
}
if (!isset($_POST['DateBanked'])) {
	$_POST['DateBanked'] = new_doc_date();
	if (!is_date_in_fiscalyear($_POST['DateBanked']))
		$_POST['DateBanked'] = end_fiscalyear();
}

if (isset($_GET['AddedID'])) {
	$payment_no = $_GET['AddedID'];

	display_notification_centered(_('The customer payment has been successfully entered.'));

	submenu_print(_('&Print This Receipt'), ST_CUSTPAYMENT, $payment_no.'-'.ST_CUSTPAYMENT, 'prtopt');
	submenu_print(_('&Email This Receipt'), ST_CUSTPAYMENT, $payment_no.'-'.ST_CUSTPAYMENT, null, 1);

	submenu_view(_('&View this Customer Payment'), ST_CUSTPAYMENT, $payment_no);
	display_note(get_gl_view_str(ST_CUSTPAYMENT, $payment_no, _("&View the GL Journal Entries for this Customer Payment")), 0, 1);

	submenu_option(_('Enter Another &Customer Payment'), '/sales/customer_payments.php');
	submenu_option(_('Enter Other &Deposit'), '/gl/gl_bank.php?NewDeposit=Yes');
	submenu_option(_('Enter Payment to &Supplier'), '/purchasing/supplier_payment.php');
	submenu_option(_('Enter Other &Payment'), '/gl/gl_bank.php?NewPayment=Yes');
	submenu_option(_('Bank Account &Transfer'), '/gl/bank_transfer.php');

	submenu_option(_("Add an Attachment"), '/admin/attachments.php?filterType='.ST_CUSTPAYMENT.'&trans_no='.$payment_no);

	display_footer_exit();
}
elseif (isset($_GET['UpdatedID'])) {
	$payment_no = $_GET['UpdatedID'];

	display_notification_centered(_('The customer payment has been successfully updated.'));

	submenu_print(_('&Print This Receipt'), ST_CUSTPAYMENT, $payment_no.'-'.ST_CUSTPAYMENT, 'prtopt');

	display_note(get_gl_view_str(ST_CUSTPAYMENT, $payment_no, _('&View the GL Journal Entries for this Customer Payment')));

	// hyperlink_params($path_to_root . '/sales/allocations/customer_allocate.php', _('&Allocate this Customer Payment'), 'trans_no='.$payment_no.'&trans_type=12');

	hyperlink_no_params($path_to_root.'/sales/inquiry/customer_inquiry.php?', _('Select Another Customer Payment for &Edition'));

	hyperlink_no_params($path_to_root.'/sales/customer_payments.php', _('Enter Another &Customer Payment'));

	display_footer_exit();
}

//----------------------------------------------------------------------------------------------

function can_process() {
	global $Refs;

	if (!get_post('customer_id')) {
		display_field_error('customer_id', _('There is no customer selected.'));
		return false;
	}
	if (!get_post('BranchID')) {
		display_field_error('BranchID', _('This customer has no branch defined.'));
		return false;
	}
	if(!branch_in_foreign_table(get_post('customer_id'), get_post('BranchID'), 'cust_branch')) {
        display_field_error('BranchID', _('The selected branch is not a branch of the selected customer.'));
        return false;
    }
	if (!isset($_POST['DateBanked']) || !is_date($_POST['DateBanked'])) {
		display_field_error('DateBanked', _('The entered date is invalid. Please enter a valid date for the payment.'));
		return false;
	}
	elseif (!is_date_in_fiscalyear($_POST['DateBanked'])) {
		display_field_error('DateBanked', _('The entered date is out of fiscal year or is closed for further data entry.'));
		return false;
	}
	if (!check_reference($_POST['ref'], ST_CUSTPAYMENT, @$_POST['trans_no'])) {
		set_focus('ref');
		return false;
	}
	if (get_post('discount', '') === '')
		$_POST['discount'] = 0;
	if (!check_num('discount', 0)) {
		display_field_error('discount', _('Enter a discount of zero or more.'));
		return false;
	}
	if (!check_num('amount', 0)) {
		display_field_error('amount', _('The entered amount is invalid or negative and cannot be processed.'));
		return false;
	}
	if (isset($_POST['charge']) && (!check_num('charge', 0) || $_POST['charge'] == $_POST['amount'])) {
		display_field_error('charge', _('The entered amount is invalid or negative and cannot be processed.'));
		return false;
	}
	if (isset($_POST['charge']) && input_num('charge') > 0) {
		$charge_acct = get_bank_charge_account($_POST['bank_account']);
		if (chart_master_entity::find($charge_acct) === null) {
			display_field_error('charge', _('The Bank Charge Account has not been set in System and General GL Setup.'));
			return false;
		}
	}
	if (input_num('amount') <= 0) {
		display_field_error('discount', _('The balance of the amount and discount is zero or negative. Please enter valid amounts.'));
		return false;
	}
	if (isset($_POST['bank_amount']) && input_num('bank_amount')<=0) {
		display_field_error('bank_amount', _('The entered payment amount is zero or negative.'));
		return false;
	}
	if (!db_has_currency_rates(get_customer_currency($_POST['customer_id']), $_POST['DateBanked'], true))
		return false;

	$_SESSION['alloc']->amount = input_num('amount');

	if (isset($_POST['TotalNumberOfAllocs']))
		return check_allocations();
	
	return true;
}

//----------------------------------------------------------------------------------------------

if (isset($_POST['_customer_id_button']))
	$Ajax->activate('BranchID');

//----------------------------------------------------------------------------------------------

if (get_post('AddPaymentItem') && can_process()) {

	new_doc_date($_POST['DateBanked']);

	$new_pmt = !$_SESSION['alloc']->trans_no;
	$approval_result = false;
	if ($new_pmt) {
		include_once($path_to_root.'/includes/approval/ui/approval_ui.inc');
		$approval_result = approval_check_before_save(ST_CUSTPAYMENT, \Notrinos\Core\WaitingPayment::fromForm(ST_CUSTPAYMENT, $_SESSION['alloc']),
			input_num('amount'), array(
				'summary' => sprintf(_('Payment from %s'), payment_person_name(PT_CUSTOMER, $_POST['customer_id'], false)),
				'date' => $_POST['DateBanked'],
				'currency' => get_customer_currency($_POST['customer_id']),
				'person_type' => PT_CUSTOMER,
				'person_id' => $_POST['customer_id'],
				'once' => true,
			));
		if ($approval_result !== false && $approval_result['status'] === 'auto_approved') {
			unset($_SESSION['alloc'], $_SESSION['customer_payment_draft']);
			meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$approval_result['trans_no']);
		}
	}
	// To support Edit feature
	try {
		$payment_no = $approval_result !== false ? false : write_customer_payment($_SESSION['alloc']->trans_no, $_POST['customer_id'], $_POST['BranchID'], $_POST['bank_account'], $_POST['DateBanked'], $_POST['ref'], input_num('amount'), input_num('discount'), $_POST['memo_'], input_num('charge'), input_num('bank_amount', input_num('amount')), $_POST['dimension_id'], $_POST['dimension2_id']);
	}
	catch (DimensionFinancialReferenceWriteException $exception) {
		// DIM-SAL-003: a refused classification saves nothing and keeps the page for correction.
		cancel_transaction();
		display_error($exception->getMessage());
		$payment_no = false;
	}

	if ($payment_no !== false) {
		$_SESSION['alloc']->trans_no = $payment_no;
		$_SESSION['alloc']->date_ = $_POST['DateBanked'];
		$_SESSION['alloc']->write();

		unset($_SESSION['alloc']);
		unset($_SESSION['customer_payment_draft']);
		meta_forward($_SERVER['PHP_SELF'], $new_pmt ? 'AddedID='.$payment_no : 'UpdatedID='.$payment_no);
	}
}

//----------------------------------------------------------------------------------------------

function read_customer_data() {
	global $Refs;

	$myrow = get_customer_habit($_POST['customer_id']);

	$_POST['HoldAccount'] = isset($myrow['dissallow_invoices']) ? $myrow['dissallow_invoices'] : false;
	$_POST['pymt_discount'] = isset($myrow['pymt_discount']) ? $myrow['pymt_discount'] : 0;
	// To support Edit feature
	// If page is called first time and New entry fetch the nex reference number
	if (!$_SESSION['alloc']->trans_no && !isset($_POST['charge'])) 
		$_POST['ref'] = $Refs->get_next(ST_CUSTPAYMENT, null, array('customer' => get_post('customer_id'), 'date' => get_post('DateBanked')));
}

//----------------------------------------------------------------------------------------------

$new = 1;

// To support Edit feature
if (isset($_GET['trans_no']) && $_GET['trans_no'] > 0 ) {
	$_POST['trans_no'] = $_GET['trans_no'];

	$new = 0;
	$myrow = get_customer_trans($_POST['trans_no'], ST_CUSTPAYMENT);
	$_POST['customer_id'] = $myrow['debtor_no'];
	$_POST['customer_name'] = $myrow['DebtorName'];
	$_POST['BranchID'] = $myrow['branch_code'];
	$_POST['bank_account'] = $myrow['bank_act'];
	$_POST['ref'] =  $myrow['reference'];
	$charge = get_cust_bank_charge(ST_CUSTPAYMENT, $_POST['trans_no']);
	$_POST['charge'] =  price_format($charge);
	$_POST['DateBanked'] =  sql2date($myrow['tran_date']);
	$_POST['amount'] = price_format($myrow['Total'] - $myrow['ov_discount']);
	$_POST['bank_amount'] = price_format($myrow['bank_amount']+$charge);
	$_POST['discount'] = price_format($myrow['ov_discount']);
	$_POST['memo_'] = get_comments_string(ST_CUSTPAYMENT,$_POST['trans_no']);

	//Prepare allocation cart 
	if (isset($_POST['trans_no']) && $_POST['trans_no'] > 0 )
		$_SESSION['alloc'] = new allocation(ST_CUSTPAYMENT, $_POST['trans_no']);
	else {
		$_SESSION['alloc'] = new allocation(ST_CUSTPAYMENT, $_POST['trans_no']);
		$Ajax->activate('alloc_tbl');
	}
}

//----------------------------------------------------------------------------------------------

$new = !$_SESSION['alloc']->trans_no;
if ($payment_editor) {
	$payment_draft = SessionEntryDraft::open($payment_draft, $resume_payment);
	SessionEntryDraft::start($payment_draft, array_merge($payment_draft_fields, array('amount*')),
		array('ref', 'bank_amount', 'charge', 'discount', 'amount'));
}
start_form();

hidden('trans_no');

start_outer_table(TABLESTYLE2, "data-order-header='1'");

table_section(1);

if ($new)
	customer_list_row(_('From Customer:'), 'customer_id', null, false, true);
else {
	label_row(_('From Customer:'), $_SESSION['alloc']->person_name);
	hidden('customer_id', $_POST['customer_id']);
}

if (db_customer_has_branches($_POST['customer_id']))
	customer_branches_list_row(_('Branch:'), $_POST['customer_id'], 'BranchID', null, false, true, true);
else
	hidden('BranchID', ANY_NUMERIC);

// The selector can choose the first active customer after the initial cart read.
$customer_changed = $new && (int)$_SESSION['alloc']->person_id !== (int)get_post('customer_id');
if ($customer_changed || list_updated('customer_id') || ($new && list_updated('bank_account'))) {
	$_SESSION['alloc']->set_person($_POST['customer_id'], PT_CUSTOMER);
	$_SESSION['alloc']->read();
	$_POST['memo_'] = $_POST['amount'] = $_POST['discount'] = '';
	if ($customer_changed || list_updated('customer_id')) {
		$dflt_act = get_default_bank_account($_SESSION['alloc']->person_curr);
		$_POST['bank_account'] = $dflt_act['id'];
	}
	$Ajax->activate('_page_body');
}

bank_accounts_list_row(_('Into Bank Account:'), 'bank_account', null, true);

read_customer_data();

set_global_customer($_POST['customer_id']);
if (isset($_POST['HoldAccount']) && $_POST['HoldAccount'] != 0)	
	display_warning(_('This customer account is on hold.'));
$display_discount_percent = percent_format($_POST['pymt_discount']*100).'%';

table_section(2);

date_row(_('Date of Deposit:'), 'DateBanked', '', true, 0, 0, 0, null, true);

ref_row(_('Reference:'), 'ref', '' , null, '', ST_CUSTPAYMENT);

$comp_currency = get_company_currency();
$cust_currency = $_SESSION['alloc']->set_person($_POST['customer_id'], PT_CUSTOMER);
if (!$cust_currency)
	$cust_currency = $comp_currency;
$_SESSION['alloc']->currency = $bank_currency = get_bank_account_currency($_POST['bank_account']);

if ($cust_currency != $bank_currency)
	amount_row(_('Payment Amount:'), 'bank_amount', null, '', $bank_currency);

amount_row(_('Bank Charge:'), 'charge', null, '', $bank_currency);

$row = debtors_master_entity::find((int)$_POST['customer_id']);
if (!$payment_restored || !isset($_POST['dimension_id'], $_POST['dimension2_id'])) {
	$_POST['dimension_id'] = $row['dimension_id'] ?? 0;
	$_POST['dimension2_id'] = $row['dimension2_id'] ?? 0;
}
$dim = get_company_pref('use_dimension');
if ($dim > 0)
	dimensions_list_row(dimension_axis_label_html(1, ':'), 'dimension_id', null, true, ' ', false, 1, false);
else
	hidden('dimension_id', 0);
if ($dim > 1)
	dimensions_list_row(dimension_axis_label_html(2, ':'), 'dimension2_id', null, true, ' ', false, 2, false);
else
	hidden('dimension2_id', 0);

end_outer_table(1);

div_start('alloc_tbl');
show_allocatable(false);
div_end();

start_table(TABLESTYLE, "width='60%'");

label_row(_('Customer prompt payment discount :'), $display_discount_percent);
amount_row(_('Amount of Discount:'), 'discount', null, '', $cust_currency);
// A restored, edited or previously entered receipt amount is authoritative.
hidden('receipt_amount_entered', get_post('amount', '') !== '' ? '1' : '0');
amount_row(_('Amount:'), 'amount', null, '', $cust_currency);
textarea_row(_('Memo:'), 'memo_', null, 22, 4);

end_table(1);

submit_center('AddPaymentItem', $new ? _('Add Payment') : _('Update Payment'), true, '', 'default');

br();

if ($payment_editor) {
	$record = (int)get_post('customer_id').':'.(int)get_post('bank_account');
	if ($record !== $payment_draft['record']) {
		$payment_draft['record'] = $record;
		$payment_draft['values'] = array();
		$payment_draft['allocations'] = array();
	}
	$_SESSION['customer_payment_draft'] = $payment_draft;
	hidden('_entry_draft_key', $payment_draft['key']);
}
end_form();
if ($payment_editor)
	echo '</div>';
end_page();
