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
//---------------------------------------------------------------------------
//
//	Entry/Modify Credit Note for selected Sales Invoice
//

$page_security = 'SA_SALESCREDITINV';
$path_to_root = '..';

include_once($path_to_root . '/sales/includes/cart_class.inc');
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/data_checks.inc');
include_once($path_to_root . '/sales/includes/sales_db.inc');
include_once($path_to_root . '/sales/includes/sales_ui.inc');
include_once($path_to_root . '/sales/includes/ui/sales_credit_ui.inc');
include_once($path_to_root . '/reporting/includes/reporting.inc');
include_once($path_to_root . '/inventory/includes/db/serial_batch_db.inc');

$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(900, 500);

if (user_use_date_picker())
	$js .= get_js_date_picker();

if (isset($_GET['ModifyCredit'])) {
	$_SESSION['page_title'] = sprintf(_('Modifying Credit Invoice # %d.'), $_GET['ModifyCredit']);
	$help_context = 'Modifying Credit Invoice';
}
elseif (isset($_GET['InvoiceNumber']) || !(isset($_GET['UpdatedID']) || isset($_GET['AddedID']) || processing_active()))
	$_SESSION['page_title'] = _($help_context = 'Credit all or part of an Invoice');
else {
	$help_context = isset($_GET['UpdatedID']) || (!isset($_GET['AddedID']) && !empty($_SESSION['Items']->trans_no))
		? 'Modifying Credit Invoice' : 'Credit all or part of an Invoice';
}
page($_SESSION['page_title'], false, false, '', $js);

//-----------------------------------------------------------------------------

if (isset($_GET['AddedID'])) {
	$credit_no = $_GET['AddedID'];
	$trans_type = ST_CUSTCREDIT;

	display_notification_centered(_('Credit Note has been processed'));

	display_note(get_customer_trans_view_str($trans_type, $credit_no, _('&View This Credit Note')), 0, 0);

	display_note(print_document_link($credit_no.'-'.$trans_type, _('&Print This Credit Note'), $trans_type),1);
	display_note(print_document_link($credit_no.'-'.$trans_type, _('&Email This Credit Note'), $trans_type, false, 'printlink', '', 1),1);

	display_note(get_gl_view_str($trans_type, $credit_no, _('View the GL &Journal Entries for this Credit Note')),1);

	hyperlink_params($path_to_root.'/admin/attachments.php', _('Add an Attachment'), 'filterType='.$trans_type.'&trans_no='.$credit_no);

	display_footer_exit();
}
elseif (isset($_GET['UpdatedID'])) {
	$credit_no = $_GET['UpdatedID'];
	$trans_type = ST_CUSTCREDIT;

	display_notification_centered(_('Credit Note has been updated'));

	display_note(get_customer_trans_view_str($trans_type, $credit_no, _('&View This Credit Note')), 0, 0);

	display_note(print_document_link($credit_no.'-'.$trans_type, _('&Print This Credit Note'), $trans_type),1);
	display_note(print_document_link($credit_no.'-'.$trans_type, _('&Email This Credit Note'), $trans_type, false, 'printlink', '', 1),1);

	display_note(get_gl_view_str($trans_type, $credit_no, _('View the GL &Journal Entries for this Credit Note')),1);

	display_footer_exit();
}
else
	check_edit_conflicts(get_post('cart_id'));

//-----------------------------------------------------------------------------

function can_process() {
	global $Refs;

	if (!is_date($_POST['CreditDate'])) {
		display_error(_('The entered date is invalid.'));
		set_focus('CreditDate');
		return false;
	}
	elseif (!is_date_in_fiscalyear($_POST['CreditDate']))	{
		display_error(_('The entered date is out of fiscal year or is closed for further data entry.'));
		set_focus('CreditDate');
		return false;
	}
	if ($_SESSION['Items']->trans_no==0) {
		if (!$Refs->is_valid($_POST['ref'], ST_CUSTCREDIT)) {
			display_error(_('You must enter a reference.'));
			set_focus('ref');
			return false;
		}

	}
	if (!check_num('ChargeFreightCost', 0)) {
		display_error(_('The entered shipping cost is invalid or less than zero.'));
		set_focus('ChargeFreightCost');
		return false;
	}
	if (!check_quantities()) {
		display_error(_('Selected quantity cannot be less than zero nor more than quantity not credited yet.'));
		return false;
	}
	return true;
}

//-----------------------------------------------------------------------------

if (isset($_GET['InvoiceNumber'])) {
	$invoice_no = (int)$_GET['InvoiceNumber'];
	if (is_voided_display(ST_SALESINVOICE, $invoice_no, _('This invoice has been voided.')))
		display_footer_exit();
	if (!exists_customer_trans(ST_SALESINVOICE, $invoice_no))
		refuse_credit_without_invoice();
	processing_start();
	$_SESSION['Items'] = new Cart(ST_SALESINVOICE, $invoice_no, true);
	copy_from_cart();
}
elseif (isset($_GET['ModifyCredit'])) {
	$credit_no = (int)$_GET['ModifyCredit'];
	if (is_voided_display(ST_CUSTCREDIT, $credit_no, _('This credit note has been voided.')))
		display_footer_exit();
	if (!exists_customer_trans(ST_CUSTCREDIT, $credit_no)) {
		display_error(_('This credit note does not exist.'));
		display_footer_exit();
	}
	if (!is_invoice_credit_note($credit_no))
		meta_forward($path_to_root.'/sales/credit_note_entry.php', 'ModifyCredit='.$credit_no);
	check_invoice_credit_edit_access($credit_no);
	processing_start();
	$_SESSION['Items'] = new Cart(ST_CUSTCREDIT, $credit_no);
	restore_sales_credit_options($credit_no);
	copy_from_cart();
}
elseif (!processing_active())
	refuse_credit_without_invoice();
elseif (!check_quantities())
	display_error(_('Selected quantity cannot be less than zero nor more than quantity not credited yet.'));

/**
 * This page works on one invoice. Say so and lead to the invoices instead of showing an empty page.
 *
 * @return void
 */
function refuse_credit_without_invoice() {
	global $path_to_root;

	display_error(_('This page can only be opened if an invoice has been selected for crediting.'));
	hyperlink_no_params($path_to_root.'/sales/inquiry/customer_inquiry.php', _('Select an Invoice to Credit'));
	display_footer_exit();
}

/** Check ownership and the posting period on opening and submitting an edit. */
function check_invoice_credit_edit_access($credit_no) {
	if (!can_edit_invoice_credit($credit_no)) {
		display_note('<b>'._('You have no edit access to transactions created by other users.').'</b>');
		display_footer_exit();
	}
	check_is_closed(ST_CUSTCREDIT, $credit_no);
}

function check_quantities() {
	$ok =1;
	foreach ($_SESSION['Items']->line_items as $line_no=>$itm) {
		if ($itm->quantity == $itm->qty_done)
			continue; // this line was fully credited/removed
		
		if (isset($_POST['Line'.$line_no])) {
			if (check_num('Line'.$line_no, 0, $itm->quantity)) {
				$_SESSION['Items']->line_items[$line_no]->qty_dispatched =
				  input_num('Line'.$line_no);
			}
			else
				$ok = 0;
		}

		if (isset($_POST['Line'.$line_no.'Desc'])) {
			$line_desc = $_POST['Line'.$line_no.'Desc'];
			if (strlen($line_desc) > 0)
				$_SESSION['Items']->line_items[$line_no]->item_description = $line_desc;
		}
	}
	return $ok;
}

//-----------------------------------------------------------------------------

function copy_to_cart() {
	$cart = &$_SESSION['Items'];
	$cart->ship_via = $_POST['ShipperID'];
	$cart->freight_cost = input_num('ChargeFreightCost');
	$cart->document_date =  $_POST['CreditDate'];
	$cart->Location = (isset($_POST['Location']) ? $_POST['Location'] : '');
	$cart->Comments = $_POST['CreditText'];
	if ($_SESSION['Items']->trans_no == 0)
		$cart->reference = $_POST['ref'];
}

//-----------------------------------------------------------------------------

function copy_from_cart() {
	$cart = &$_SESSION['Items'];
	$_POST['ShipperID'] = $cart->ship_via;
	$_POST['ChargeFreightCost'] = price_format($cart->freight_cost);
	$_POST['CreditDate']= $cart->document_date;
	$_POST['Location']= $cart->Location;
	$_POST['CreditText']= $cart->Comments;
	$_POST['cart_id'] = $cart->cart_id;
	$_POST['ref'] = $cart->reference;
}

//-----------------------------------------------------------------------------

if (isset($_POST['ProcessCredit']) && can_process() && sales_credit_options_valid()) {
	$new_credit = ($_SESSION['Items']->trans_no == 0);
	if (!$new_credit) {
		$number = $_SESSION['Items']->trans_no;
		$credit_no = is_array($number) ? key($number) : $number;
		if (is_voided_display(ST_CUSTCREDIT, $credit_no, _('This credit note has been voided.'))) {
			// Replace the stale editor with the void notice on an AJAX submission.
			$Ajax->activate('_page_body');
			display_footer_exit();
		}
		check_invoice_credit_edit_access($credit_no);
	}

	copy_to_cart();
	if ($new_credit) 
		new_doc_date($_SESSION['Items']->document_date);
	$approval_result = $new_credit ? customer_credit_approval($_SESSION['Items'], $_POST['WriteOffGLCode']) : false;
	if ($approval_result === false)
		$credit_no = $_SESSION['Items']->write($_POST['WriteOffGLCode']);
	else
		$credit_no = $approval_result['status'] === 'auto_approved' ? $approval_result['trans_no'] : null;
	if ($credit_no === null) {
		// Not posted. The reason is on the page.
	}
	elseif ($credit_no == -1) {
		display_error(_('The entered reference is already in use.'));
		set_focus('ref');
	}
	elseif($credit_no > 0) {
		processing_end();
		if ($new_credit)
			meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$credit_no);
		else
			meta_forward($_SERVER['PHP_SELF'], 'UpdatedID='.$credit_no);
	}
	else
		display_error($new_credit ? _('The credit note was not saved. The invoice may have changed, please open it again.')
			: _('The credit note was not saved. The credit type cannot be changed, and credits for received warehouse returns cannot be edited here.'));
}

//-----------------------------------------------------------------------------

if (isset($_POST['Location']))
	$_SESSION['Items']->Location = $_POST['Location'];

//-----------------------------------------------------------------------------

function display_credit_invoice_items() {
	start_form();
	hidden('cart_id');

	start_outer_table(TABLESTYLE2, "data-order-header='1'");

	table_section(1);

	label_row(_('Customer:'), $_SESSION['Items']->customer_name);
	label_row(_('Branch:'), get_branch_name($_SESSION['Items']->Branch));
	label_row(_('Currency:'), $_SESSION['Items']->customer_currency);

	if ($_SESSION['Items']->trans_no==0) {
		ref_row(_('Reference:'), 'ref', '', null, '', ST_CUSTCREDIT,
		array('customer' => $_SESSION['Items']->customer_id,
			'branch' => $_SESSION['Items']->Branch,
			'date' => get_post('CreditDate')));
	}
	else
		label_row(_('Reference:'), $_SESSION['Items']->reference);

	if (!isset($_POST['ShipperID']))
		$_POST['ShipperID'] = $_SESSION['Items']->ship_via;

	table_section(2);

	label_row(_('Crediting Invoice:'), get_customer_trans_view_str(ST_SALESINVOICE, array_keys($_SESSION['Items']->src_docs)));

	shippers_list_row(_('Shipping Company:'), 'ShipperID', $_POST['ShipperID']);

	label_row(_('Invoice Date:'), $_SESSION['Items']->src_date);

	date_row(_('Credit Note Date:'), 'CreditDate', '', $_SESSION['Items']->trans_no==0, 0, 0, 0);

	end_outer_table(1);

	div_start('items_table');
	start_table(TABLESTYLE, "width='80%'");
	$th = array(_('Item Code'), _('Item Description'), _('Invoiced Quantity'), _('Units'), _('Credit Quantity'), _('Price'), _('Discount %'), _('Total'));
	table_header($th);

	$k = 0; //row colour counter

	foreach ($_SESSION['Items']->line_items as $line_no=>$ln_itm) {
		if ($ln_itm->quantity == $ln_itm->qty_done)
			continue; // this line was fully credited/removed
		
		alt_table_row_color($k);

		//	view_stock_status_cell($ln_itm->stock_id); alternative view
		label_cell($ln_itm->stock_id);

		text_cells(null, 'Line'.$line_no.'Desc', $ln_itm->item_description, 30, 50);
		$dec = get_qty_dec($ln_itm->stock_id);
		qty_cell($ln_itm->quantity, false, $dec);
		label_cell($ln_itm->units);
		amount_cells(null, 'Line'.$line_no, number_format2($ln_itm->qty_dispatched, $dec), null, null, $dec);
		$line_total =($ln_itm->qty_dispatched * $ln_itm->price * (1 - $ln_itm->discount_percent));

		amount_cell($ln_itm->price);
		percent_cell($ln_itm->discount_percent*100);
		amount_cell($line_total);
		end_row();
	}

	if (!check_num('ChargeFreightCost'))
		$_POST['ChargeFreightCost'] = price_format($_SESSION['Items']->freight_cost);
	
	$colspan = 7;
	start_row();
	label_cell(_('Credit Shipping Cost'), "colspan=$colspan align=right");
	small_amount_cells(null, 'ChargeFreightCost', price_format(get_post('ChargeFreightCost',0)));
	end_row();

	$inv_items_total = $_SESSION['Items']->get_items_total_dispatch();

	$display_sub_total = price_format($inv_items_total + input_num($_POST['ChargeFreightCost']));
	label_row(_('Sub-total'), $display_sub_total, "colspan=$colspan align=right", "align=right");

	$promotion = $_SESSION['Items']->fulfillment_discount(); // first, the tax follows it
	$taxes = $_SESSION['Items']->get_taxes(input_num($_POST['ChargeFreightCost']));

	$tax_total = display_edit_tax_items($taxes, $colspan, $_SESSION['Items']->tax_included);

	if ($promotion)
		label_row(_('Promotion discount'), price_format(-$promotion), "colspan=$colspan align=right", "align=right");
	$display_total = price_format(($inv_items_total + input_num('ChargeFreightCost') + $tax_total - $promotion));

	label_row(_('Credit Note Total'), $display_total, "colspan=$colspan align=right", "align=right");

	end_table();
	div_end();
}

//-----------------------------------------------------------------------------

if (get_post('Update')) {
	copy_to_cart();
	$Ajax->activate('items_table');
}

//-----------------------------------------------------------------------------

display_credit_invoice_items();
credit_options_controls($_SESSION['Items']);

echo '<br><center>';
submit('Update', _('Update'), true, _('Update credit value for quantities entered'), true);
echo '&nbsp';
submit('ProcessCredit', _('Process Credit Note'), true, '', 'default');
echo '</center>';

end_form();

end_page();
