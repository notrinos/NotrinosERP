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

/*
*	Entry/Modify Sales Quotations
*	Entry/Modify Sales Order
*	Entry Direct Delivery
*	Entry Direct Invoice
*/

$path_to_root = '..';
$page_security = 'SA_SALESORDER';

include_once($path_to_root . '/sales/includes/cart_class.inc');
$help_context = 'Sales'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
unset($help_context); // The page chooses its own topic below.
include_once($path_to_root . '/sales/includes/sales_ui.inc');
include_once($path_to_root . '/sales/includes/ui/sales_order_ui.inc');
include_once($path_to_root . '/sales/includes/sales_db.inc');
include_once($path_to_root . '/admin/db/payment_terms_entity.inc');
include_once($path_to_root . '/sales/includes/db/sales_points_entity.inc');
include_once($path_to_root . '/reporting/includes/reporting.inc');
// Phase 2: Quotation Templates & CRM Pipeline Integration
include_once($path_to_root . '/sales/includes/db/sales_quotation_template_db.inc');
include_once($path_to_root . '/sales/includes/db/sales_crm_bridge_db.inc');
// Phase 3: Sales Agreements & Contracts
include_once($path_to_root . '/sales/includes/db/sales_agreement_db.inc');
// Phase 4: Advanced Discount & Promotion Engine
include_once($path_to_root . '/sales/includes/db/sales_discount_db.inc');
// Phase 8: Advanced Credit Control
include_once($path_to_root . '/sales/includes/db/sales_credit_control_db.inc');
include_once($path_to_root . '/sales/includes/ui/sales_order_entry_cart.inc');

use Notrinos\Sales\SalesOrderEditor;

set_page_security( @$_SESSION['Items']->trans_type,
	array(	ST_SALESORDER=>'SA_SALESORDER',
			ST_SALESQUOTE => 'SA_SALESQUOTE',
			ST_CUSTDELIVERY => 'SA_SALESDELIVERY',
			ST_SALESINVOICE => 'SA_SALESINVOICE'),
	array(	'NewOrder' => 'SA_SALESORDER',
			'ModifyOrderNumber' => 'SA_SALESORDER',
			'AddedID' => 'SA_SALESORDER',
			'UpdatedID' => 'SA_SALESORDER',
			'NewQuotation' => 'SA_SALESQUOTE',
			'ModifyQuotationNumber' => 'SA_SALESQUOTE',
			'NewQuoteToSalesOrder' => 'SA_SALESQUOTE',
			'AddedQU' => 'SA_SALESQUOTE',
			'UpdatedQU' => 'SA_SALESQUOTE',
			'NewDelivery' => 'SA_SALESDELIVERY',
			'AddedDN' => 'SA_SALESDELIVERY', 
			'NewInvoice' => 'SA_SALESINVOICE',
			'AddedDI' => 'SA_SALESINVOICE'
			)
);

SalesOrderEditor::prepareRequest();

$start_checkout = isset($_GET['PointOfSale']);
$checkout_receipt = isset($_GET['AddedDI'], $_GET['PointOfSaleReceipt']);
$checkout_post = $_SERVER['REQUEST_METHOD'] === 'POST' && !empty($_SESSION['Items']->point_of_sale);
if ($start_checkout || $checkout_receipt || $checkout_post) {
	$page_security = user_check_access('SA_SALESINVOICE') ? 'SA_POSSALE' : 'SA_DENIED';
}
$help_context = 'Sales'; // Help on access denial by the final area check.
enforce_declared_page_security($page_security, true);
unset($help_context);

add_js_file('order_line_entry.js');
$js = '';

if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(900, 500);

if (user_use_date_picker())
	$js .= get_js_date_picker();

// Don't recreate cart if we're processing POST actions
$is_post_action = isset($_POST['ApplyCoupon']) || isset($_POST['RemoveCoupon']) 
	|| isset($_POST['apply_template']) || isset($_POST['AcceptOptional']) 
	|| isset($_POST['MarkQuoteWon']) || isset($_POST['MarkQuoteLost']);

// Set page_title if not already set (for POST actions)
if (empty($_SESSION['page_title'])) {
	$_SESSION['page_title'] = isset($_SESSION['Items']) ? '' : 'Sales Entry';
}

if (!$is_post_action) {
	if ($start_checkout) {
		$_SESSION['page_title'] = _($help_context = 'Point of Sale');
		create_cart(ST_SALESINVOICE, 0);
		$_SESSION['Items']->point_of_sale = true;
	}
	elseif (isset($_GET['NewDelivery']) && is_numeric($_GET['NewDelivery'])) {

		$_SESSION['page_title'] = _($help_context = 'Direct Sales Delivery');
		create_cart(ST_CUSTDELIVERY, $_GET['NewDelivery']);
	}
	elseif (isset($_GET['NewInvoice']) && is_numeric($_GET['NewInvoice'])) {

		create_cart(ST_SALESINVOICE, $_GET['NewInvoice']);

		if (isset($_GET['FixedAsset'])) {
			$_SESSION['page_title'] = _($help_context = 'Fixed Assets Sale');
			$_SESSION['Items']->fixed_asset = true;
		}
		else
			$_SESSION['page_title'] = _($help_context = 'Direct Sales Invoice');
	}
	elseif (isset($_GET['ModifyOrderNumber']) && is_numeric($_GET['ModifyOrderNumber'])) {
		$help_context = 'Modifying Sales Order';
		$_SESSION['page_title'] = sprintf( _('Modifying Sales Order # %d'), $_GET['ModifyOrderNumber']);
		create_cart(ST_SALESORDER, $_GET['ModifyOrderNumber']);
	}
	elseif (isset($_GET['ModifyQuotationNumber']) && is_numeric($_GET['ModifyQuotationNumber'])) {
		$help_context = 'Modifying Sales Quotation';
		$_SESSION['page_title'] = sprintf( _('Modifying Sales Quotation # %d'), $_GET['ModifyQuotationNumber']);
		create_cart(ST_SALESQUOTE, $_GET['ModifyQuotationNumber']);
	}
	elseif (isset($_GET['NewOrder'])) {
		$_SESSION['page_title'] = _($help_context = 'New Sales Order Entry');
		create_cart(ST_SALESORDER, 0);
	}
	elseif (isset($_GET['ResumeOrder'])) {
		$help_context = 'New Sales Order Entry';
		$_SESSION['page_title'] = _('Sales Order Entry');
		if (!is_string($_GET['ResumeOrder']) || !SalesOrderEditor::active()
			|| $_GET['ResumeOrder'] !== (string) $_SESSION['Items']->cart_id
			|| page_security_request_is_refused('SA_SALESORDER')) {
			http_response_code(409);
			page(_('Sales Order Entry'));
			display_error(_('This Sales order draft is no longer open in your session.'));
			submenu_option(_('Enter a New Sales Order'), '/sales/sales_order_entry.php?NewOrder=Yes');
			display_footer_exit();
		}
		header('Cache-Control: no-store');
		if ($_SESSION['Items']->trans_no)
			$help_context = 'Modifying Sales Order';
		copy_from_cart();
	}
	elseif (isset($_GET['NewQuotation'])) {
		$_SESSION['page_title'] = _($help_context = 'New Sales Quotation Entry');
		create_cart(ST_SALESQUOTE, 0);
	}
	elseif (isset($_GET['NewQuoteToSalesOrder'])) {
		$_SESSION['page_title'] = _($help_context = 'Sales Order Entry');
		create_cart(ST_SALESQUOTE, $_GET['NewQuoteToSalesOrder']);
	}
}

$sales_order_editor = SalesOrderEditor::active() && !$checkout_receipt
	&& !isset($_GET['AddedID']) && !isset($_GET['UpdatedID']);
if ($sales_order_editor)
	SalesOrderEditor::loadAssets($path_to_root);

if ($checkout_receipt)
	$_SESSION['page_title'] = _($help_context = 'Point of Sale');
elseif (isset($_GET['AddedID']))
	$help_context = 'New Sales Order Entry';
elseif (isset($_GET['UpdatedID']))
	$help_context = 'Modifying Sales Order';
elseif (isset($_GET['AddedQU']))
	$help_context = 'New Sales Quotation Entry';
elseif (isset($_GET['UpdatedQU']))
	$help_context = 'Modifying Sales Quotation';
elseif (isset($_GET['AddedDN']))
	$help_context = 'Direct Sales Delivery';
elseif (isset($_GET['AddedDI']))
	$help_context = isset($_GET['FixedAsset']) ? 'Fixed Assets Sale' : 'Direct Sales Invoice';
elseif (!isset($help_context) && processing_active()) {
	// Postbacks omit the entry query. Use the cart mode, never the numbered page title.
	$cart = $_SESSION['Items'];
	$help_context = match ($cart->trans_type) {
		ST_SALESQUOTE => $cart->trans_no ? 'Modifying Sales Quotation' : 'New Sales Quotation Entry',
		ST_SALESORDER => $cart->trans_no ? 'Modifying Sales Order'
			: ($cart->src_docs ? 'Sales Order Entry' : 'New Sales Order Entry'),
		ST_CUSTDELIVERY => 'Direct Sales Delivery',
		ST_SALESINVOICE => $cart->point_of_sale ? 'Point of Sale'
			: ($cart->fixed_asset ? 'Fixed Assets Sale' : 'Direct Sales Invoice'),
		default => 'Sales',
	};
}
page($_SESSION['page_title'], false, false, '', $js);

if ($start_checkout || $checkout_post) {
	if ($checkout_post && (string) get_post('cart_id') !== (string) $_SESSION['Items']->cart_id) {
		display_error(_('This checkout is no longer open. Start a new sale.'));
		display_footer_exit();
	}
	$current_point = sales_points_entity::find_with_details(user_pos());
	if (empty($current_point['cash_sale']) || !empty($current_point['inactive'])
		|| empty($current_point['pos_account']) || empty($current_point['bank_account_name'])
		|| empty($current_point['location_name'])
		|| $current_point['id'] !== $_SESSION['Items']->pos['id']
		|| $current_point['pos_account'] !== $_SESSION['Items']->pos['pos_account']
		|| $current_point['pos_location'] !== $_SESSION['Items']->pos['pos_location']) {
		display_error(_('Open a new sale from an active cash sales point with a stock location and cash account.'));
		display_footer_exit();
	}
	$_SESSION['Items']->set_location($current_point['pos_location'], $current_point['location_name']);
	$_POST['Location'] = $current_point['pos_location'];
	$_POST['freight_cost'] = price_format(0);
	if ($start_checkout)
		set_focus('checkout_scan');
}

// Phase 2: Accept optional item from template
$accept_opt = find_submit('AcceptOptional');
if ($accept_opt !== -1 && isset($_SESSION['Items'])) {
	$_SESSION['Items']->accept_optional_item($accept_opt);
	$Ajax->activate('items_table');
	$Ajax->activate('optional_items_table');
}

// Phase 2: Mark Quote Won (convert to SO via CRM)
if (isset($_POST['MarkQuoteWon']) && isset($_SESSION['Items'])
	&& $_SESSION['Items']->trans_type == ST_SALESQUOTE
	&& $_SESSION['Items']->trans_no != 0)
{
	$order_no = key($_SESSION['Items']->trans_no);
	sync_quote_won_to_crm($order_no, $_SESSION['Items']->customer_id);
	display_notification(_('Quote has been marked as Won in CRM.'));
}

// Phase 2: Mark Quote Lost
if (isset($_POST['MarkQuoteLost']) && isset($_SESSION['Items'])
	&& $_SESSION['Items']->trans_type == ST_SALESQUOTE
	&& $_SESSION['Items']->trans_no != 0)
{
	$order_no = key($_SESSION['Items']->trans_no);
	sync_quote_lost_to_crm($order_no, 0, get_post('lost_notes', ''));
	display_notification(_('Quote has been marked as Lost in CRM.'));
}

// Phase 4: Apply coupon to cart
if (isset($_POST['ApplyCoupon']) && isset($_SESSION['Items'])
	&& !empty(get_company_pref('use_discount_programs')))
{
	$code = trim(get_post('coupon_code', ''));
	if (!empty($code)) {
		$result = $_SESSION['Items']->apply_coupon($code);
		if ($result['success']) {
			// Persist coupon code in cart (will be propagated to POST via copy_from_cart)
			$_SESSION['Items']->coupon_code = $code;
			display_notification(sprintf(_('Coupon applied: %s discount of %s.'), $result['message'], price_format($result['discount_amount'])));
		} else {
			display_error($result['message']);
		}
	} else {
		display_error(_('Please enter a coupon code.'));
	}
	$Ajax->activate('_page_body');
}

// Phase 4: Remove coupon from cart
if (isset($_POST['RemoveCoupon']) && isset($_SESSION['Items'])
	&& !empty(get_company_pref('use_discount_programs')))
{
	$_SESSION['Items']->remove_coupon();
	$_POST['coupon_code'] = '';
	display_notification(_('Coupon has been removed.'));
	$Ajax->activate('_page_body');
}

if (isset($_GET['ModifyOrderNumber']) && is_prepaid_order_open($_GET['ModifyOrderNumber'])) {
	display_error(_('This order cannot be edited because there are invoices or payments related to it, and prepayment terms were used.'));
	end_page(); exit;
}
if (isset($_GET['ModifyOrderNumber']))
	check_is_editable(ST_SALESORDER, $_GET['ModifyOrderNumber']);
elseif (isset($_GET['ModifyQuotationNumber']))
	check_is_editable(ST_SALESQUOTE, $_GET['ModifyQuotationNumber']);

//-----------------------------------------------------------------------------

if (list_updated('branch_id')) {
	// when branch is selected via external editor also customer can change
	$br = get_branch(get_post('branch_id'));
	$_POST['customer_id'] = $br['debtor_no'];
	$Ajax->activate('customer_id');
}

if (isset($_GET['AddedID'])) {
	$order_no = $_GET['AddedID'];

	display_notification_centered(sprintf( _('Order # %d has been entered.'), $order_no));

	submenu_view(_('&View This Order'), ST_SALESORDER, $order_no);

	submenu_print(_('&Print This Order'), ST_SALESORDER, $order_no, 'prtopt');
	submenu_print(_('&Email This Order'), ST_SALESORDER, $order_no, null, 1);
	set_focus('prtopt');
	
	submenu_option(_('Make &Delivery Against This Order'), '/sales/customer_delivery.php?OrderNumber='.$order_no);

	submenu_option(_('Work &Order Entry'), '/manufacturing/work_order_entry.php?');

	submenu_option(_('Enter a &New Order'),	'/sales/sales_order_entry.php?NewOrder=0');

	$order = get_sales_order_header($order_no, ST_SALESORDER);
	$customer_id = $order['debtor_no'];
	if ($order['prep_amount'] > 0) {
		$row = get_first_allocatable_sales_order($customer_id, $order_no, ST_SALESORDER);
		if ($row === false)
			submenu_option(_('Receive Customer Payment'), "/sales/customer_payments.php?customer_id=$customer_id");
	}

	submenu_option(_('Add an Attachment'), "/admin/attachments.php?filterType=".ST_SALESORDER."&trans_no=$order_no");

	display_footer_exit();
}
elseif (isset($_GET['UpdatedID'])) {
	$order_no = $_GET['UpdatedID'];

	display_notification_centered(sprintf( _('Order # %d has been updated.'), $order_no));

	submenu_view(_('&View This Order'), ST_SALESORDER, $order_no);

	submenu_print(_('&Print This Order'), ST_SALESORDER, $order_no, 'prtopt');
	submenu_print(_('&Email This Order'), ST_SALESORDER, $order_no, null, 1);
	set_focus('prtopt');

	submenu_option(_('Confirm Order Quantities and Make &Delivery'), '/sales/customer_delivery.php?OrderNumber='.$order_no);

	submenu_option(_('Select A Different &Order'), '/sales/inquiry/sales_orders_view.php?OutstandingOnly=1');

	display_footer_exit();
}
elseif (isset($_GET['AddedQU'])) {
	$order_no = $_GET['AddedQU'];
	display_notification_centered(sprintf( _('Quotation # %d has been entered.'), $order_no));

	submenu_view(_('&View This Quotation'), ST_SALESQUOTE, $order_no);

	submenu_print(_('&Print This Quotation'), ST_SALESQUOTE, $order_no, 'prtopt');
	submenu_print(_('&Email This Quotation'), ST_SALESQUOTE, $order_no, null, 1);
	set_focus('prtopt');
	
	submenu_option(_('Make &Sales Order Against This Quotation'), '/sales/sales_order_entry.php?NewQuoteToSalesOrder='.$order_no);

	submenu_option(_('Enter a New &Quotation'),	'/sales/sales_order_entry.php?NewQuotation=0');

	submenu_option(_('Add an Attachment'), "/admin/attachments.php?filterType=".ST_SALESQUOTE."&trans_no=$order_no");

	display_footer_exit();
}
elseif (isset($_GET['UpdatedQU'])) {
	$order_no = $_GET['UpdatedQU'];

	display_notification_centered(sprintf( _('Quotation # %d has been updated.'), $order_no));

	submenu_view(_('&View This Quotation'), ST_SALESQUOTE, $order_no);

	submenu_print(_('&Print This Quotation'), ST_SALESQUOTE, $order_no, 'prtopt');
	submenu_print(_('&Email This Quotation'), ST_SALESQUOTE, $order_no, null, 1);
	set_focus('prtopt');

	submenu_option(_('Make &Sales Order Against This Quotation'), '/sales/sales_order_entry.php?NewQuoteToSalesOrder='.$order_no);

	submenu_option(_('Select A Different &Quotation'), '/sales/inquiry/sales_orders_view.php?type='.ST_SALESQUOTE);

	display_footer_exit();
}
elseif (isset($_GET['AddedDN'])) {
	$delivery = $_GET['AddedDN'];

	display_notification_centered(sprintf(_('Delivery # %d has been entered.'), $delivery));

	submenu_view(_('&View This Delivery'), ST_CUSTDELIVERY, $delivery);

	submenu_print(_('&Print Delivery Note'), ST_CUSTDELIVERY, $delivery, 'prtopt');
	submenu_print(_('&Email Delivery Note'), ST_CUSTDELIVERY, $delivery, null, 1);
	submenu_print(_('P&rint as Packing Slip'), ST_CUSTDELIVERY, $delivery, 'prtopt', null, 1);
	submenu_print(_('E&mail as Packing Slip'), ST_CUSTDELIVERY, $delivery, null, 1, 1);
	set_focus('prtopt');

	display_note(get_gl_view_str(ST_CUSTDELIVERY, $delivery, _('View the GL Journal Entries for this Dispatch')),0, 1);

	submenu_option(_('Make &Invoice Against This Delivery'), '/sales/customer_invoice.php?DeliveryNumber='.$delivery);

	if ((isset($_GET['Type']) && $_GET['Type'] == 1))
		submenu_option(_('Enter a New Template &Delivery'), '/sales/inquiry/sales_orders_view.php?DeliveryTemplates=Yes');
	else
		submenu_option(_('Enter a &New Delivery'), '/sales/sales_order_entry.php?NewDelivery=0');

	submenu_option(_('Add an Attachment'), '/admin/attachments.php?filterType='.ST_CUSTDELIVERY."&trans_no=$delivery");

	display_footer_exit();
}
elseif (isset($_GET['AddedDI'])) {
	$invoice = $_GET['AddedDI'];

	display_notification_centered(sprintf(_('Invoice # %d has been entered.'), $invoice));

	submenu_view(_('&View This Invoice'), ST_SALESINVOICE, $invoice);

	submenu_print(_('&Print Sales Invoice'), ST_SALESINVOICE, $invoice.'-'.ST_SALESINVOICE, 'prtopt');
	submenu_print(_('&Email Sales Invoice'), ST_SALESINVOICE, $invoice.'-'.ST_SALESINVOICE, null, 1);
	set_focus('prtopt');

	$row = db_fetch(get_allocatable_from_cust_transactions(null, $invoice, ST_SALESINVOICE));
	if ($row !== false)
		submenu_print(_('Print &Receipt'), $row['type'], $row['trans_no'].'-'.$row['type'], 'prtopt');

	display_note(get_gl_view_str(ST_SALESINVOICE, $invoice, _('View the GL &Journal Entries for this Invoice')), 0, 1);

	if ($checkout_receipt)
		submenu_option(_('Start &Next Sale'), '/sales/sales_order_entry.php?PointOfSale=1');
	elseif ((isset($_GET['Type']) && $_GET['Type'] == 1))
		submenu_option(_('Enter a &New Template Invoice'), '/sales/inquiry/sales_orders_view.php?InvoiceTemplates=Yes');
	else
		submenu_option(_('Enter a &New Direct Invoice'), '/sales/sales_order_entry.php?NewInvoice=0');

	if ($row === false)
		submenu_option(_('Entry &customer payment for this invoice'), '/sales/customer_payments.php?SInvoice='.$invoice);

	submenu_option(_('Add an Attachment'), '/admin/attachments.php?filterType='.ST_SALESINVOICE.'&trans_no='.$invoice);

	display_footer_exit();
}
else {
	if (empty($_SESSION['Items'])) {
		display_error(_('This sales document is no longer open. Start a new document.'));
		display_footer_exit();
	}
	check_edit_conflicts(get_post('cart_id'));
}

// Phase 2: Apply quotation template if requested
if (isset($_POST['apply_template']) && (int)get_post('quote_template_id') > 0
	&& isset($_SESSION['Items'])
	&& $_SESSION['Items']->trans_type == ST_SALESQUOTE && !$_SESSION['Items']->trans_no
	&& get_company_pref('use_quotation_templates'))
{
	$template_id = (int)get_post('quote_template_id');
	if ($_SESSION['Items']->template_id == $template_id) {
		display_warning(_('This template has already been applied.'));
	} elseif ($_SESSION['Items']->load_template($template_id)) {
		$template = get_quotation_template($template_id);
		if ($template['default_payment_terms'] > 0) {
			$term = payment_terms_entity::find($template['default_payment_terms']);
			if ($term) {
				$_POST['payment'] = $_SESSION['Items']->payment = $term['terms_indicator'];
				$_SESSION['Items']->payment_terms = $term;
			}
		}
		$quote_date = get_post('OrderDate', $_SESSION['Items']->document_date);
		if (is_date($quote_date) && $template['validity_days'] > 0) {
			$_POST['delivery_date'] = add_days($quote_date, $template['validity_days']);
			$_SESSION['Items']->due_date = $_SESSION['Items']->validity_date = $_POST['delivery_date'];
		}
		$_POST['terms_and_conditions'] = $_SESSION['Items']->terms_and_conditions;
		$Ajax->activate('_page_body');
	} else {
		display_error(_('This quotation template is no longer available.'));
	}
}

//-----------------------------------------------------------------------------

function line_start_focus() {
	global 	$Ajax;

	$Ajax->activate('items_table');
	set_focus('_stock_id_edit');
}

//--------------------------------------------------------------------------------

function can_process() {

	global $Refs, $SysPrefs;

	if (!empty($_SESSION['Items']->point_of_sale)) {
		$order = $_SESSION['Items'];
		if ((int) get_post('customer_id') !== (int) $order->customer_id
			|| (int) get_post('branch_id') !== (int) $order->Branch
			|| (int) get_post('sales_type') !== (int) $order->sales_type) {
			display_error(_('Review the customer, branch, and price list before completing the sale.'));
			return false;
		}
		$customer = get_customer_to_order($order->customer_id);
		if (!$customer || !empty($customer['inactive']) || !empty($customer['dissallow_invoices'])) {
			display_error(_('Select an active customer whose account permits invoices.'));
			return false;
		}
		$term = payment_terms_entity::find(get_post('payment'));
		if (empty($term['cash_sale']) || !empty($term['inactive'])) {
			display_field_error('payment', _('Choose an active cash payment term to complete this sale.'));
			return false;
		}
		$order->payment_terms = $term;
	}

	copy_to_cart();

	if (!get_post('customer_id')) {
		display_field_error('customer_id', _('There is no customer selected.'));
		return false;
	} 
	if (!get_post('branch_id')) {
		display_field_error('branch_id', _('This customer has no branch defined.'));
		return false;
	}
	if(!branch_in_foreign_table(get_post('customer_id'), get_post('branch_id'), 'cust_branch')) {
        display_field_error('branch_id', _('The selected branch is not a branch of the selected customer.'));
        return false;
    }
	if (!is_date($_POST['OrderDate'])) {
		display_field_error('OrderDate', _('The entered date is invalid.'));
		return false;
	}
	if ($_SESSION['Items']->trans_type!=ST_SALESORDER && $_SESSION['Items']->trans_type!=ST_SALESQUOTE && !is_date_in_fiscalyear($_POST['OrderDate'])) {
		display_field_error('OrderDate', _('The entered date is out of fiscal year or is closed for further data entry.'));
		return false;
	}
	if (count($_SESSION['Items']->line_items) == 0)	{
		display_error(_('You must enter at least one non empty item line.'));
		set_focus('AddItem');
		return false;
	}
	if (!$SysPrefs->allow_negative_stock() && ($low_stock = $_SESSION['Items']->check_qoh())) {
		display_error(_('This document cannot be processed because there is insufficient quantity for items marked.'));
		return false;
	}
	if ($_SESSION['Items']->payment_terms['cash_sale'] == 0) {
		if (!$_SESSION['Items']->is_started() && ($_SESSION['Items']->payment_terms['days_before_due'] == -1) && ((input_num('prep_amount')<=0) || input_num('prep_amount')>$_SESSION['Items']->get_trans_total())) {
			display_field_error('prep_amount', _('The required pre-payment must be greater than zero and not more than the order total.'));
			return false;
		}
		if (strlen($_POST['deliver_to']) <= 1) {
			display_field_error('deliver_to', _('You must enter the person or company to whom delivery should be made to.'));
			return false;
		}
		if ($_SESSION['Items']->trans_type != ST_SALESQUOTE && strlen($_POST['delivery_address']) <= 1) {
			display_field_error('delivery_address', _('You should enter the street address in the box provided. Orders cannot be accepted without a valid street address.'));
			return false;
		}
		if ($_POST['freight_cost'] == '')
			$_POST['freight_cost'] = price_format(0);

		if (!check_num('freight_cost',0)) {
			display_field_error('freight_cost', _('The shipping cost entered is expected to be numeric.'));
			return false;
		}
		if (!is_date($_POST['delivery_date'])) {
			display_field_error('delivery_date', $_SESSION['Items']->trans_type == ST_SALESQUOTE
				? _('The Valid date is invalid.') : _('The delivery date is invalid.'));
			return false;
		}
		if (date1_greater_date2($_POST['OrderDate'], $_POST['delivery_date'])) {
			display_field_error('delivery_date', $_SESSION['Items']->trans_type == ST_SALESQUOTE
				? _('The requested valid date is before the date of the quotation.')
				: _('The requested delivery date is before the date of the order.'));
			return false;
		}
	}
	else {
		if (!db_has_cash_accounts()) {
			display_error(_('You need to define a cash account for your Sales Point.'));
			return false;
		}	
	}	
	if (!$Refs->is_valid($_POST['ref'], $_SESSION['Items']->trans_type)) {
		display_field_error('ref', _('You must enter a reference.'));
		return false;
	}
	if (!db_has_currency_rates($_SESSION['Items']->customer_currency, $_POST['OrderDate']))
		return false;
	
	if (!$_SESSION['Items']->trans_no && !sales_cart_coupons_are_current($_SESSION['Items'])) {
		display_error(_('The coupon no longer qualifies. Remove it or apply a valid coupon before saving.'));
		return false;
	}
	if ($_SESSION['Items']->get_items_total() < 0) {
		display_error('Invoice total amount cannot be less than zero.');
		return false;
	}

	if ($_SESSION['Items']->payment_terms['cash_sale'] && ($_SESSION['Items']->trans_type == ST_CUSTDELIVERY || $_SESSION['Items']->trans_type == ST_SALESINVOICE)) 
		$_SESSION['Items']->due_date = $_SESSION['Items']->document_date;

	// Phase 8: Advanced Credit Control check (order/invoice entry)
	if (get_company_pref('use_advanced_credit_control') && get_company_pref('credit_check_on_order')) {
		$check_type = ($_SESSION['Items']->trans_type == ST_CUSTDELIVERY
			|| $_SESSION['Items']->trans_type == ST_SALESINVOICE) ? 'delivery' : 'order';
		$order_amount = $_SESSION['Items']->get_items_total();
		$credit = check_customer_credit($_SESSION['Items']->customer_id, $order_amount, $check_type);
		if (!$credit['allowed']) {
			// Users with SA_CREDITOVERRIDE may bypass the block with a warning
			if (user_check_access('SA_CREDITOVERRIDE')) {
				display_warning($credit['reason'] . ' ' . _('(Credit override applied)'));
			} else {
				display_error($credit['reason']);
				return false;
			}
		}
	}

	return true;
}

/** Whether a new quotation, direct delivery or direct invoice goes through the approval check. Point of sale and asset sales post at once. */
function direct_document_can_wait($cart) {
	return !$cart->trans_no && ($cart->trans_type == ST_CUSTDELIVERY || $cart->trans_type == ST_SALESQUOTE
		|| ($cart->trans_type == ST_SALESINVOICE && !$cart->point_of_sale && !$cart->fixed_asset));
}

/** Check lots, serial numbers and expired stock before a document waits for approval, because it is posted without this form. */
function waiting_document_has_its_goods($cart) {
	global $path_to_root, $Ajax;

	if (!direct_document_can_wait($cart) || $cart->trans_type == ST_SALESQUOTE || !get_approval_workflow_service()->isApprovalRequired($cart->trans_type, $cart->get_items_total()))
		return true;
	include_once($path_to_root.'/inventory/warehouse/includes/warehouse_operations.inc');
	if (delivery_tracking_is_accepted($cart))
		return true;
	$Ajax->activate('items_table'); // The lines can now offer their expired stock.
	display_error(_('The document was not submitted for approval. Check the available bin stock and any serial or batch numbers, then try again.'));
	return false;
}

/**
 * Post a new sales order or send it for approval, and leave the page.
 *
 * @param object $cart Open document
 * @return bool True when the order was refused. The page then shows the reason and keeps the entry. False for another document
 */
function new_sales_order_is_refused($cart) {
	global $path_to_root;

	if ($cart->trans_no != 0 || $cart->trans_type != ST_SALESORDER)
		return false;
	// A refusal takes back what the submission stored, so it works on a copy.
	$copy = clone $cart;
	foreach ($cart->line_items as $line_no => $line)
		$copy->line_items[$line_no] = clone $line;
	$result = submit_native_sales_order($copy);
	if (!$result) {
		display_error(native_sales_order_refusal() ?: _('The current company, order source or approval could not be verified. No order was saved. Reopen this document and review its source before retrying.'));
		return true;
	}
	if ($result['status'] === 'pending') {
		display_notification_centered(_('Sales order submitted for approval.'));
		hyperlink_no_params($path_to_root.'/admin/approval_view_draft.php?draft_id='.(int)$result['draft_id'], _('Review Sales order draft'));
		processing_end();
		display_footer_exit();
	}
	new_doc_date($cart->document_date);
	processing_end();
	meta_forward($_SERVER['PHP_SELF'], 'AddedID='.(int)$result['trans_no']);
}

/**
 * Send the change of a sales order for approval when it needs one. The page ends when it waits.
 *
 * @param object $cart Open document
 * @param int $order_no Set to the order when its change was approved and saved at once, otherwise 0
 * @return bool True when the change was refused. The page then shows the reason and keeps the entry
 */
function changed_sales_order_is_refused($cart, &$order_no) {
	$order_no = 0;
	if ($cart->trans_no == 0 || $cart->trans_type != ST_SALESORDER)
		return false;
	if (\Notrinos\Core\OrderChange::isForeign($cart) || \Notrinos\Core\OrderChange::isWaiting($cart))
		return true;
	// Without its cart the open form cannot send the change a second time.
	unset($_SESSION['Items'], $_SESSION['Processing']);
	$approval = \Notrinos\Core\OrderChange::send($cart);
	$_SESSION['Items'] = $cart;
	$_SESSION['Processing'] = $_SERVER['PHP_SELF'];
	if ($approval !== false && $approval['status'] === 'auto_approved')
		$order_no = (int)$approval['trans_no'];
	return $approval !== false && !$order_no;
}

//-----------------------------------------------------------------------------

if (isset($_POST['update'])) {
	copy_to_cart();
	$Ajax->activate('items_table');
}

// Ordinary new orders retain native pricing and use the current shared policy.
if (isset($_POST['ProcessOrder']) && can_process() && waiting_document_has_its_goods($_SESSION['Items']) && !new_sales_order_is_refused($_SESSION['Items'])
	&& !changed_sales_order_is_refused($_SESSION['Items'], $changed_order_no)) {

	$modified = ($_SESSION['Items']->trans_no != 0);
	$so_type = $_SESSION['Items']->so_type;
	$trans_type = $_SESSION['Items']->trans_type;
	$is_refused = false;

	// --- Approval workflow check (new quotations, direct deliveries and direct invoices only) ---
	$direct_invoice = $trans_type == ST_SALESINVOICE;
	if (direct_document_can_wait($_SESSION['Items'])) {
		$cart = $_SESSION['Items'];
		$amount = $cart->get_items_total();
		$draft_data = \Notrinos\Warehouse\TypedTracking::save(collect_sales_cart_data($cart));
		$draft_data['so_type'] = $so_type;
		if ($trans_type == ST_SALESQUOTE) {
			$draft_data = \Notrinos\Core\WaitingDocument::saveDates($draft_data, array('document_date', 'due_date', 'validity_date'));
			$draft_data['pos'] = null; // Not used here, and its opaque column would block the deletion of tracking values.
		}
		$labels = array(ST_SALESQUOTE => _('Sales Quotation'), ST_SALESINVOICE => _('Sales Invoice'), ST_CUSTDELIVERY => _('Delivery'));
		// The check ends the page when the draft waits. Without its cart the open form cannot submit the document again.
		unset($_SESSION['Items'], $_SESSION['Processing']);
		$approval_result = approval_check_before_save($trans_type, $draft_data, $amount, array(
			'summary'     => sprintf(_('%s to %s'), $labels[$trans_type], $cart->customer_name),
			'date'        => $cart->document_date,
			'currency'    => $cart->customer_currency,
			'person_type' => PT_CUSTOMER,
			'person_id'   => $cart->customer_id,
		));
		$_SESSION['Items'] = $cart;
		$_SESSION['Processing'] = $_SERVER['PHP_SELF'];
		if ($approval_result !== false && $approval_result['status'] === 'auto_approved') {
			$trans_no = isset($approval_result['trans_no']) ? $approval_result['trans_no'] : 0;
			new_doc_date($_SESSION['Items']->document_date);
			processing_end();
			if ($trans_type == ST_SALESQUOTE)
				meta_forward($_SERVER['PHP_SELF'], 'AddedQU='.$trans_no);
			meta_forward($_SERVER['PHP_SELF'], ($direct_invoice ? 'AddedDI=' : 'AddedDN=').$trans_no.'&Type='.$so_type);
		}
		$is_refused = $approval_result !== false;
	}
	// --- End approval check ---

	$ret = $is_refused ? 0 : ($changed_order_no ?: $_SESSION['Items']->write(1));
	if ($is_refused)
		$Ajax->activate('_page_body'); // The reason is shown, and the entry stays.
	elseif ($ret == -1) {
		display_error(_('The entered reference is already in use.'));
		$ref = $Refs->get_next($_SESSION['Items']->trans_type, null, array('date' => Today()));
		if ($ref != $_SESSION['Items']->reference) {
			unset($_POST['ref']); // force refresh reference
			display_error(_('The reference number field has been increased. Please save the document again.'));
		}
		set_focus('ref');
	}
	elseif ($ret == -4) {
		display_error(_('The coupon no longer qualifies. Remove it or apply a valid coupon before saving.'));
	}
	elseif ($ret == -3) {
		display_error(_('Financial or warranty provision validation failed. No document changes were saved. Review its accounts, tracking values and retained provision history.'));
	}
	elseif ($ret == -2) {
		$Ajax->activate('items_table'); // The lines can now offer their expired stock.
		display_error(_('The delivery was not saved. Check the available bin stock and any serial or batch numbers, then try again.'));
	}
	else {
		if (count($messages)) { // abort on failure or error messages are lost
			$Ajax->activate('_page_body');
			display_footer_exit();
		}
		$trans_no = key($_SESSION['Items']->trans_no);
		$trans_type = $_SESSION['Items']->trans_type;
		$receipt_query = $_SESSION['Items']->point_of_sale ? '&PointOfSaleReceipt=1'
			: ($_SESSION['Items']->fixed_asset ? '&FixedAsset=1' : '');
		new_doc_date($_SESSION['Items']->document_date);
		processing_end();
		if ($modified) {
			if ($trans_type == ST_SALESQUOTE)
				meta_forward($_SERVER['PHP_SELF'], 'UpdatedQU='.$trans_no);
			else	
				meta_forward($_SERVER['PHP_SELF'], 'UpdatedID='.$trans_no);
		}
		elseif ($trans_type == ST_SALESORDER)
			meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$trans_no);
		elseif ($trans_type == ST_SALESQUOTE)
			meta_forward($_SERVER['PHP_SELF'], 'AddedQU='.$trans_no);
		elseif ($trans_type == ST_SALESINVOICE)
			meta_forward($_SERVER['PHP_SELF'], 'AddedDI='.$trans_no.'&Type='.$so_type.$receipt_query);
		else
			meta_forward($_SERVER['PHP_SELF'], 'AddedDN='.$trans_no.'&Type='.$so_type);
	}	
}

//--------------------------------------------------------------------------------

function check_item_data() {
	global $SysPrefs;
	
	$is_inventory_item = is_inventory_item(get_post('stock_id'));
	if(!get_post('stock_id_text', true)) {
		display_error( _('Item description cannot be empty.'));
		set_focus('stock_id_edit');
		return false;
	}
	elseif (!check_num('qty', 0)) {
		display_field_error('qty', _('Enter a quantity of zero or greater.'));
		return false;
	}
	elseif (!check_num('Disc', 0, 100)) {
		display_field_error('Disc', _('Enter a discount from 0 to 100 percent.'));
		return false;
	}
	elseif (!check_num('price', 0) && (!$SysPrefs->allow_negative_prices() || $is_inventory_item)) {
		display_field_error('price', _('Price for inventory item must be entered and can not be less than 0'));
		return false;
	}
	elseif (isset($_POST['LineNo']) && isset($_SESSION['Items']->line_items[$_POST['LineNo']]) && !check_num('qty', $_SESSION['Items']->line_items[$_POST['LineNo']]->qty_done)) {
		display_field_error('qty', _('You attempting to make the quantity ordered a quantity less than has already been delivered. The quantity delivered cannot be modified retrospectively.'));
		return false;
	}

	// A quantity that is on the line already stays possible. A part that is in stock can leave with a direct delivery or invoice.
	$order = $_SESSION['Items'];
	$edited_line = isset($_POST['LineNo'], $order->line_items[$_POST['LineNo']]) ? $order->line_items[$_POST['LineNo']] : null;
	$held = in_array($order->trans_type, array(ST_CUSTDELIVERY, ST_SALESINVOICE)) && $is_inventory_item
		? get_qoh_on_date(get_post('stock_id'), get_post('Location', $order->Location)) : null;
	if ((!$edited_line || input_num('qty') != $edited_line->quantity)
		&& ($part_refusal = \Notrinos\Inventory\WholeUnits::refusal(get_post('stock_id'), input_num('qty'), $held)) !== '') {
		display_field_error('qty', $part_refusal);
		return false;
	}

	// Only replace the automatic suggestion. Preserve a negotiated unit price.
	if (get_company_pref('use_advanced_pricelists')) {
		$line = $order->line_items[get_post('LineNo', -1)] ?? null;
		$old_qty = $line ? $line->quantity : 1;
		if (input_num('qty') != $old_qty && input_num('price') == sales_entry_unit_price($order, get_post('stock_id'), $old_qty))
			$_POST['price'] = price_format(sales_entry_unit_price($order, get_post('stock_id'), input_num('qty')));
	}

	$cost_home = get_unit_cost(get_post('stock_id'));
	$cost = $cost_home / get_exchange_rate_from_home_currency($_SESSION['Items']->customer_currency, $_SESSION['Items']->document_date);
	if (input_num('price') < $cost) {
		$dec = user_price_dec();
		$curr = $_SESSION['Items']->customer_currency;
		$price = number_format2(input_num('price'), $dec);
		if ($cost_home == $cost)
			$std_cost = number_format2($cost_home, $dec);
		else {
			$price = $curr.' '.$price;
			$std_cost = $curr.' '.number_format2($cost, $dec);
		}
		display_warning(sprintf(_('Price %s is below Standard Cost %s'), $price, $std_cost));
	}	
	return true;
}

//--------------------------------------------------------------------------------

/**
 * Apply the line-level category controls to the selected/new cart line.
 *
 * @param object $line Cart line
 * @return bool True when the submitted pair is valid
 */
function apply_sales_line_classification_post($line)
{
	if (!is_object($line))
		return false;
	$intents = sales_classification_intents_from_values(
		get_post('line_dimension_id', 0),
		get_post('line_dimension2_id', 0),
		get_post('_line_classification_unassigned_1', 0),
		get_post('_line_classification_unassigned_2', 0),
		'sales_line');
	if ($intents === false) {
		display_error(_('A line category cannot be both selected and explicitly unassigned.'));
		return false;
	}
	$line->classification_intents = $intents;
	return true;
}

//--------------------------------------------------------------------------------

function handle_update_item() {
	if ($_POST['UpdateItem'] != '' && check_item_data()) {
		$line_no = (int)$_POST['LineNo'];
		if (!apply_sales_line_classification_post($_SESSION['Items']->line_items[$line_no]))
			return;
		$_SESSION['Items']->update_cart_item($line_no, input_num('qty'), input_num('price'), input_num('Disc') / 100, $_POST['item_description']);
	}
	
	page_modified();
	line_start_focus();
}

//--------------------------------------------------------------------------------

function handle_delete_item($line_no) {
	if ($_SESSION['Items']->some_already_delivered($line_no) == 0)
		$_SESSION['Items']->remove_from_cart($line_no);
	else
		display_error(_('This item cannot be deleted because some of it has already been delivered.'));
	
	line_start_focus();
}

//--------------------------------------------------------------------------------

function handle_new_item() {

	if (!check_item_data())
		return;
	
	$line_intents = sales_classification_intents_from_values(
		get_post('line_dimension_id', 0),
		get_post('line_dimension2_id', 0),
		get_post('_line_classification_unassigned_1', 0),
		get_post('_line_classification_unassigned_2', 0),
		'sales_line');
	if ($line_intents === false) {
		display_error(_('A line category cannot be both selected and explicitly unassigned.'));
		return;
	}
	$first_new = count($_SESSION['Items']->line_items);
	add_to_order($_SESSION['Items'], get_post('stock_id'), input_num('qty'), input_num('price'), input_num('Disc') / 100, get_post('stock_id_text'));
	for ($index = $first_new; $index < count($_SESSION['Items']->line_items); $index++)
		$_SESSION['Items']->line_items[$index]->classification_intents = $line_intents;

	unset($_POST['_stock_id_edit'], $_POST['stock_id']);
	page_modified();
	line_start_focus();
}

/** Add one unit at the native price for the scanned item code, alias, or kit. */
function handle_checkout_scan(Cart $order) {
	global $Ajax;
	$code = trim((string) get_post('checkout_scan'));
	set_focus('checkout_scan');
	if (!$order->customer_id || !$order->Branch
		|| (int) get_post('customer_id') !== (int) $order->customer_id
		|| (int) get_post('branch_id') !== (int) $order->Branch) {
		display_error(_('Select a customer and branch before scanning items.'));
		return;
	}
	if (!is_date(get_post('OrderDate'))) {
		display_error(_('The entered date is invalid.'));
		return;
	}
	$items = get_item_kit($code);
	$description = '';
	while ($item = db_fetch($items)) {
		$stock = stock_master_entity::find($item['stock_id']);
		if (!empty($item['inactive']) || !$stock || $stock['inactive'] || $stock['no_sale'] || $stock['mb_flag'] === 'F') {
			$description = '';
			break;
		}
		$description = $item['description'];
	}
	if ($description === '') {
		display_error(_('No active sales item matches this code.'));
		return;
	}
	$price = sales_entry_unit_price($order, $code, 1);
	if ($price <= 0) {
		display_error(_('This item has no positive checkout price. Use the item line to enter its price.'));
		return;
	}
	add_to_order($order, $code, 1, $price, $order->default_discount, $description);
	unset($_POST['checkout_scan']);
	page_modified();
	$Ajax->activate('items_table');
}

//--------------------------------------------------------------------------------

function  handle_cancel_order() {
	global $path_to_root, $Ajax;

	if ($_SESSION['Items']->point_of_sale) {
		processing_end();
		meta_forward($_SERVER['PHP_SELF'], 'PointOfSale=1');
	}
	if ($_SESSION['Items']->trans_type == ST_CUSTDELIVERY) {
		display_notification(_('Direct delivery entry has been cancelled as requested.'), 1);
		submenu_option(_('Enter a New Sales Delivery'),	'/sales/sales_order_entry.php?NewDelivery=1');
	}
	elseif ($_SESSION['Items']->trans_type == ST_SALESINVOICE) {
		display_notification(_('Direct invoice entry has been cancelled as requested.'), 1);
		submenu_option(_('Enter a New Sales Invoice'),	'/sales/sales_order_entry.php?NewInvoice=1');
	}
	elseif ($_SESSION['Items']->trans_type == ST_SALESQUOTE) {
		if ($_SESSION['Items']->trans_no != 0) 
			delete_sales_order(key($_SESSION['Items']->trans_no), $_SESSION['Items']->trans_type);
		display_notification(_('This sales quotation has been cancelled as requested.'), 1);
		submenu_option(_('Enter a New Sales Quotation'), '/sales/sales_order_entry.php?NewQuotation=Yes');
	}
	else { // sales order
		if ($_SESSION['Items']->trans_no != 0) {
			$order_no = key($_SESSION['Items']->trans_no);
			if (sales_order_has_deliveries($order_no)) {
				close_sales_order($order_no);
				display_notification(_('Undelivered part of order has been cancelled as requested.'), 1);
				submenu_option(_('Select Another Sales Order for Edition'), '/sales/inquiry/sales_orders_view.php?type='.ST_SALESORDER);
			}
			else {
				delete_sales_order(key($_SESSION['Items']->trans_no), $_SESSION['Items']->trans_type);

				display_notification(_('This sales order has been cancelled as requested.'), 1);
				submenu_option(_('Enter a New Sales Order'), '/sales/sales_order_entry.php?NewOrder=Yes');
			}
		}
		else {
			processing_end();
			meta_forward($path_to_root.'/index.php','application=orders');
		}
	}
	processing_end();
	display_footer_exit();
}

//--------------------------------------------------------------------------------

if (isset($_POST['CancelOrder'])) {
    try { handle_cancel_order(); }
    catch (DimensionFinancialReferenceWriteException $exception) {
        display_error(_('The order could not be cancelled because its retained classifications could not be preserved. No changes were saved.'));
    }
}

$id = find_submit('Delete');
if ($id!=-1)
	handle_delete_item($id);

if (isset($_POST['UpdateItem']))
	handle_update_item();

if (isset($_POST['ScanItem']) && $_SESSION['Items']->point_of_sale)
	handle_checkout_scan($_SESSION['Items']);
elseif (isset($_POST['AddItem']))
	handle_new_item();

if (isset($_POST['CancelItemChanges']))
	line_start_focus();

//--------------------------------------------------------------------------------

if ($_SESSION['Items']->fixed_asset)
	check_db_has_disposable_fixed_assets(_('There are no fixed assets defined in the system.'));
else
	check_db_has_stock_items(_('There are no inventory items defined in the system.'));

check_db_has_customer_branches(_('There are no customers, or there are no customers with branches. Please define customers and customer branches.'));

if ($_SESSION['Items']->trans_type == ST_SALESINVOICE) {
	$idate = _('Invoice Date:');
	$orderitems = _('Sales Invoice Items');
	$deliverydetails = _('Enter Delivery Details and Confirm Invoice');
	$cancelorder = _('Cancel Invoice');
	$porder = _('Place Invoice');
	if ($_SESSION['Items']->point_of_sale) {
		$orderitems = _('Checkout Items');
		$porder = _('Complete Cash Sale');
		$cancelorder = _('Cancel Sale');
	}
}
elseif ($_SESSION['Items']->trans_type == ST_CUSTDELIVERY) {
	$idate = _('Delivery Date:');
	$orderitems = _('Delivery Note Items');
	$deliverydetails = _('Enter Delivery Details and Confirm Dispatch');
	$cancelorder = _('Cancel Delivery');
	$porder = _('Place Delivery');
}
elseif ($_SESSION['Items']->trans_type == ST_SALESQUOTE) {
	$idate = _('Quotation Date:');
	$orderitems = _('Sales Quotation Items');
	$deliverydetails = _('Enter Delivery Details and Confirm Quotation');
	$cancelorder = _('Cancel Quotation');
	$porder = _('Place Quotation');
	$corder = _('Commit Quotations Changes');
}
else {
	$idate = _('Order Date:');
	$orderitems = _('Sales Order Items');
	$deliverydetails = _('Enter Delivery Details and Confirm Order');
	$cancelorder = _('Cancel Order');
	$porder = _('Place Order');
	$corder = _('Commit Order Changes');
}
if ($sales_order_editor)
	SalesOrderEditor::start($path_to_root);
start_form();

hidden('cart_id');
$customer_error = display_order_header($_SESSION['Items'], !$_SESSION['Items']->is_started(), $idate);

if ($customer_error == '') {

	// Phase 2: Show quotation template selector for new quotations
	$use_quote_tpl = get_company_pref('use_quotation_templates');
	if ($use_quote_tpl && $_SESSION['Items']->trans_type == ST_SALESQUOTE
		&& $_SESSION['Items']->trans_no == 0)
	{
		$templates_result = get_quotation_templates(false);
		$tpl_options = array(0 => _('-- Select Template (optional) --'));
		while ($tpl = db_fetch($templates_result))
			$tpl_options[$tpl['id']] = $tpl['name'];

		if (count($tpl_options) > 1) {
			display_heading2(_('Quotation Template'));
			start_table(TABLESTYLE_NOBORDER);
			start_row();
			label_cell(_('Load Template:'), "class='label'");
			echo '<td>';
			echo array_selector('quote_template_id', get_post('quote_template_id', 0), $tpl_options);
			echo '</td><td>';
			submit('apply_template', _('Apply Template'), true, _('Load products from the selected template'), true);
			echo '</td>';
			end_row();
			end_table(1);
		}
	}

	// Phase 2: CRM Opportunity link (for quotations, if CRM enabled)
	if (module_enabled('crm') && $_SESSION['Items']->trans_type == ST_SALESQUOTE) {
		$opps = get_crm_opportunities_for_customer($_SESSION['Items']->customer_id);
		if ($opps && db_num_rows($opps) > 0) {
			$opp_options = array(0 => _('-- No linked opportunity --'));
			while ($opp = db_fetch($opps))
				$opp_options[$opp['id']] = $opp['lead_ref'] . ': ' . $opp['title'];

			display_heading2(_('CRM Pipeline'));
			start_table(TABLESTYLE_NOBORDER);
			start_row();
			label_cell(_('Linked Opportunity:'), "class='label'");
			echo '<td>';
			echo array_selector('opportunity_id', get_post('opportunity_id', $_SESSION['Items']->opportunity_id), $opp_options);
			echo '</td>';
			end_row();
			end_table(1);
		}
	}

	display_order_summary($orderitems, $_SESSION['Items'], true);

	// Phase 3: From Agreement — show linked agreement info on new SOs
	$use_agreements = !empty($SysPrefs->prefs['use_sales_agreements']);
	if ($use_agreements && $_SESSION['Items']->trans_type == ST_SALESORDER
		&& $_SESSION['Items']->trans_no == 0)
	{
		$cust_id = $_SESSION['Items']->customer_id;
		$active_agreements = array();
		if ($cust_id > 0) {
			$agr_result = get_sales_agreements($cust_id, 'active', true);
			while ($agr = db_fetch($agr_result))
				$active_agreements[$agr['id']] = $agr['reference'] . ' (' . $agr['customer_name'] . ')';
		}
		if (!empty($active_agreements)) {
			$agr_options = array(0 => _('-- No linked agreement --')) + $active_agreements;
			display_heading2(_('Sales Agreement'));
			start_table(TABLESTYLE_NOBORDER);
			start_row();
			label_cell(_('From Agreement:'), "class='label'");
			echo '<td>';
			echo array_selector('agreement_id',
				get_post('agreement_id', isset($_SESSION['Items']->agreement_id) ? $_SESSION['Items']->agreement_id : 0),
				$agr_options);
			echo '</td>';
			end_row();
			end_table(1);
		}
	}

	// Phase 4: Coupon code entry and discount breakdown (if feature enabled)
	$use_discounts = !empty(get_company_pref('use_discount_programs'));
	if ($use_discounts
		&& in_array($_SESSION['Items']->trans_type, array(ST_SALESORDER, ST_SALESQUOTE, ST_SALESINVOICE)))
	{
		display_heading2(_('Discounts & Promotions'));
		start_table(TABLESTYLE_NOBORDER);
		start_row();
		label_cell(_('Coupon Code:'), "class='label'");
		echo '<td>';
		// Coupon code persists through cart->coupon_code (propagated to $_POST via copy_from_cart)
		$display_coupon_code = !empty($_SESSION['Items']->coupon_code) ? $_SESSION['Items']->coupon_code : '';
		if ($display_coupon_code === '' && isset($_POST['ApplyCoupon']))
			$display_coupon_code = get_post('coupon_code', '');
		text_cells_ex(null, 'coupon_code', 20, 30, $display_coupon_code);
		echo '</td><td>';
		submit('ApplyCoupon', _('Apply Coupon'), true, _('Apply the entered coupon code'), true);
		if (!empty($_SESSION['Items']->coupon_code)) {
			echo '&nbsp;';
			submit('RemoveCoupon', _('Remove'), true, _('Remove applied coupon'), false);
		}
		echo '</td>';
		end_row();
		end_table(1);

		// Show available automatic discounts
		$auto_discounts = $_SESSION['Items']->get_automatic_discounts();
		if (!empty($auto_discounts)) {
			display_note(_('Available automatic promotions:'));
			echo '<ul style="margin:4px 0 8px 20px;">';
			foreach ($auto_discounts as $ad) {
				$val = ($ad['reward_type'] === 'percentage_discount')
					? number_format2($ad['reward_value'], 1) . '%'
					: price_format($ad['reward_value']);
				echo '<li>' . htmlspecialchars($ad['name'], ENT_QUOTES, 'UTF-8', false) . ' &mdash; ' . $val . '</li>';
			}
			echo '</ul>';
		}

		// Show discount breakdown if any applied
		if (!empty($_SESSION['Items']->applied_discounts)) {
			start_table(TABLESTYLE, "width='50%'");
			table_header(array(_('Promotion'), _('Type'), _('Discount')));
			$grand_disc = 0;
			$kd = 0;
			foreach ($_SESSION['Items']->applied_discounts as $disc) {
				alt_table_row_color($kd);
				label_cell(htmlspecialchars($disc['name'], ENT_QUOTES, 'UTF-8', false));
				label_cell(!empty($disc['coupon_code'])
					? _('Coupon') . ' (' . htmlspecialchars($disc['coupon_code'], ENT_QUOTES, 'UTF-8', false) . ')'
					: ucfirst(str_replace('_', ' ', $disc['reward_type'])));
				amount_cell($disc['discount_amount']);
				end_row();
				$grand_disc += $disc['discount_amount'];
			}
			start_row();
			label_cell('<strong>' . _('Total Discount') . '</strong>', 'colspan=2 align=right');
			amount_cell($grand_disc, true);
			end_row();
			end_table(1);
		}
	}

	// Phase 2: Optional items panel (upsell products from template)
	if (!empty($_SESSION['Items']->optional_items)) {		display_heading2(_('Optional / Upsell Products'));
		div_start('optional_items_table');
		start_table(TABLESTYLE);
		$opt_th = array(_('Stock ID'), _('Description'), _('Qty'), _('Unit'), _('Price'), _('Disc %'), '');
		table_header($opt_th);
		$k = 0;
		foreach ($_SESSION['Items']->optional_items as $opt_idx => $opt) {
			alt_table_row_color($k);
			label_cell($opt['stock_id']);
			label_cell($opt['description']);
			qty_cell($opt['quantity'], false, user_qty_dec());
			label_cell(isset($opt['units']) ? $opt['units'] : '');
			amount_cell($opt['price']);
			percent_cell($opt['discount_percent'] * 100);
			echo '<td>';
			submit('AcceptOptional' . $opt_idx, _('Accept'), true, _('Add this optional product to the order'));
			echo '</td>';
			end_row();
		}
		end_table(1);
		div_end();
	}

	// Phase 2: Margin display for quotations (if enabled)
	$use_margin = get_company_pref('use_margin_display');
	if ($use_margin && $_SESSION['Items']->trans_type == ST_SALESQUOTE
		&& count($_SESSION['Items']->line_items) > 0)
	{
		$margin_data = $_SESSION['Items']->calculate_margins();
		display_heading2(_('Margin Summary'));
		start_table(TABLESTYLE_NOBORDER);
		start_row();
		label_cell(_('Cost Total:'), "class='label'");
		amount_cell($margin_data['cost_total']);
		label_cell('&nbsp;&nbsp;&nbsp;' . _('Margin:'), "class='label'");
		amount_cell($margin_data['margin_total']);
		label_cell('&nbsp;&nbsp;&nbsp;' . _('Margin %:'), "class='label'");
		label_cell(number_format2($margin_data['margin_percent'], 1) . '%');
		end_row();
		end_table(1);
	}

	// Phase 2: Terms & Conditions for quotations
	if ($_SESSION['Items']->trans_type == ST_SALESQUOTE) {
		$tpl_id = $_SESSION['Items']->template_id;
		$show_tnc = !empty($_SESSION['Items']->terms_and_conditions)
			|| ($tpl_id > 0 && ($tpl = get_quotation_template($tpl_id)) && !empty($tpl['terms_and_conditions']));
		if ($show_tnc || $tpl_id > 0) {
			display_heading2(_('Terms & Conditions'));
			start_table(TABLESTYLE_NOBORDER);
			start_row();
			label_cell(_('T&C:'), "class='label'");
			textarea_cells(null, 'terms_and_conditions', get_post('terms_and_conditions', $_SESSION['Items']->terms_and_conditions), 80, 4, 0);
			end_row();
			end_table(1);
		}
	}

	// Phase 2: Mark Won / Mark Lost buttons for existing quotations
	if ($_SESSION['Items']->trans_type == ST_SALESQUOTE
		&& $_SESSION['Items']->trans_no != 0
		&& module_enabled('crm')
		&& $_SESSION['Items']->opportunity_id > 0)
	{
		display_heading2(_('Pipeline Actions'));
		start_table(TABLESTYLE_NOBORDER);
		start_row();
		echo '<td>';
		submit('MarkQuoteWon', _('Mark Won'), false, _('Mark the linked CRM opportunity as Won'), false);
		echo '&nbsp;&nbsp;';
		submit('MarkQuoteLost', _('Mark Lost'), false, _('Mark the linked CRM opportunity as Lost'), false);
		echo '</td>';
		end_row();
		end_table(1);
	}

	display_delivery_details($_SESSION['Items']);
	$order_submit = $sales_order_editor ? 'default nonajax' : 'default';

	if ($_SESSION['Items']->trans_no == 0) {

		submit_center_first('ProcessOrder', $porder,  _('Check entered data and save document'), $order_submit);
		submit_center_last('CancelOrder', $cancelorder, _('Cancels document entry or removes sales order when editing an old document'));
		submit_js_confirm('CancelOrder', _('You are about to void this Document.\nDo you want to continue?'));
	}
	else {
		submit_center_first('ProcessOrder', $corder, _('Validate changes and update document'), $order_submit);
		submit_center_last('CancelOrder', $cancelorder, _('Cancels document entry or removes sales order when editing an old document'));
		if ($_SESSION['Items']->trans_type==ST_SALESORDER)
			submit_js_confirm('CancelOrder', _('You are about to cancel undelivered part of this order.\nDo you want to continue?'));
		else
			submit_js_confirm('CancelOrder', _('You are about to void this Document.\nDo you want to continue?'));
	}
}
else
	display_error($customer_error);

end_form();
if ($sales_order_editor)
	echo '</div></div>';
end_page();
