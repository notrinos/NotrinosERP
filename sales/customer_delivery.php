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
//-----------------------------------------------------------------------------
//
//	Entry/Modify Delivery Note against Sales Order
//
$page_security = 'SA_SALESDELIVERY';
$path_to_root = '..';

include_once($path_to_root . '/sales/includes/cart_class.inc');
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/data_checks.inc');
include_once($path_to_root . '/sales/includes/sales_db.inc');
include_once($path_to_root . '/sales/includes/sales_ui.inc');
include_once($path_to_root . '/reporting/includes/reporting.inc');
include_once($path_to_root . '/taxes/tax_calc.inc');
include_once($path_to_root . '/inventory/includes/db/serial_batch_db.inc');
include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');
// Phase 8: Advanced Credit Control
include_once($path_to_root . '/sales/includes/db/sales_credit_control_db.inc');

$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(900, 500);
if (user_use_date_picker())
	$js .= get_js_date_picker();

if (isset($_GET['ModifyDelivery'])) {
	$_SESSION['page_title'] = sprintf(_('Modifying Delivery Note # %d.'), $_GET['ModifyDelivery']);
	$help_context = 'Modifying Delivery Note';
	processing_start();
}
elseif (isset($_GET['OrderNumber'])) {
	$_SESSION['page_title'] = _($help_context = 'Deliver Items for a Sales Order');
	processing_start();
}
elseif (isset($_GET['UpdatedID']) || isset($_GET['AddedID']) || processing_active()) {
	// Confirmations no longer have a cart. Never send the numbered title to Help.
	$editing = isset($_GET['UpdatedID']) || (!isset($_GET['AddedID']) && !empty($_SESSION['Items']->trans_no));
	$help_context = $editing ? 'Modifying Delivery Note' : 'Deliver Items for a Sales Order';
}

page($_SESSION['page_title'], false, false, '', $js);

if (isset($_GET['AddedID'])) {
	$dispatch_no = $_GET['AddedID'];

	display_notification_centered(sprintf(_('Delivery # %d has been entered.'),$dispatch_no));

	display_note(get_customer_trans_view_str(ST_CUSTDELIVERY, $dispatch_no, _('&View This Delivery')), 0, 1);

	display_note(print_document_link($dispatch_no, _('&Print Delivery Note'), ST_CUSTDELIVERY));
	display_note(print_document_link($dispatch_no, _('&Email Delivery Note'), ST_CUSTDELIVERY, false, 'printlink', '', 1), 1, 1);
	display_note(print_document_link($dispatch_no, _('P&rint as Packing Slip'), ST_CUSTDELIVERY, false, 'printlink', '', 0, 1));
	display_note(print_document_link($dispatch_no, _('E&mail as Packing Slip'), ST_CUSTDELIVERY, false, 'printlink', '', 1, 1), 1);

	display_note(get_gl_view_str(13, $dispatch_no, _('View the GL Journal Entries for this Dispatch')),1);

	if (!isset($_GET['prepaid']))
		hyperlink_params($path_to_root.'/sales/customer_invoice.php', _('Invoice This Delivery'), 'DeliveryNumber='.$dispatch_no);

	hyperlink_params($path_to_root.'/sales/inquiry/sales_orders_view.php', _('Select Another Order For Dispatch'), 'OutstandingOnly=1');

	hyperlink_params($path_to_root.'/admin/attachments.php', _("Add an Attachment"), "filterType=".ST_CUSTDELIVERY."&trans_no=$dispatch_no");

	display_footer_exit();
}
elseif (isset($_GET['UpdatedID'])) {

	$delivery_no = $_GET['UpdatedID'];

	display_notification_centered(sprintf(_('Delivery Note # %d has been updated.'),$delivery_no));

	display_note(get_trans_view_str(ST_CUSTDELIVERY, $delivery_no, _('View this delivery')), 0, 1);

	display_note(print_document_link($delivery_no, _('&Print Delivery Note'), ST_CUSTDELIVERY));
	display_note(print_document_link($delivery_no, _('&Email Delivery Note'), ST_CUSTDELIVERY, false, 'printlink', '', 1), 1, 1);
	display_note(print_document_link($delivery_no, _('P&rint as Packing Slip'), ST_CUSTDELIVERY, false, 'printlink', '', 0, 1));
	display_note(print_document_link($delivery_no, _('E&mail as Packing Slip'), ST_CUSTDELIVERY, false, 'printlink', '', 1, 1), 1);

	if (!isset($_GET['prepaid']))
		hyperlink_params($path_to_root.'/sales/customer_invoice.php', _('Confirm Delivery and Invoice'), 'DeliveryNumber='.$delivery_no);

	hyperlink_params($path_to_root.'/sales/inquiry/sales_deliveries_view.php', _('Select A Different Delivery'), 'OutstandingOnly=1');

	display_footer_exit();
}

//-----------------------------------------------------------------------------

if (isset($_GET['OrderNumber']) && is_numeric($_GET['OrderNumber']) && $_GET['OrderNumber'] > 0) {

	$ord = new Cart(ST_SALESORDER, $_GET['OrderNumber'], true);
	if ($ord->is_prepaid())
		check_deferred_income_act(_('You have to set Deferred Income Account in GL Setup to entry prepayment invoices.'));

	if ($ord->count_items() == 0) {
		hyperlink_params($path_to_root . '/sales/inquiry/sales_orders_view.php', _('Select a different sales order to delivery'), 'OutstandingOnly=1');
		echo '<br><center><b>' . _('This order has no items. There is nothing to delivery.') .
			'</center></b>';
		display_footer_exit();
	}
	else if (!$ord->is_released()) {
		hyperlink_params($path_to_root . '/sales/inquiry/sales_orders_view.php',_('Select a different sales order to delivery'), 'OutstandingOnly=1');
		echo '<br><center><b>'._('This prepayment order is not yet ready for delivery due to insufficient amount received.').'</center></b>';
		display_footer_exit();
	}
	// Adjust Shipping Charge based upon previous deliveries TAM
	adjust_shipping_charge($ord, $_GET['OrderNumber']);
 
	$_SESSION['Items'] = $ord;
	copy_from_cart();
}
elseif (isset($_GET['ModifyDelivery']) && is_numeric($_GET['ModifyDelivery']) && $_GET['ModifyDelivery'] > 0) {

	check_is_editable(ST_CUSTDELIVERY, $_GET['ModifyDelivery']);
	$refusal = \Notrinos\Warehouse\DeliveryStock::refusal($_GET['ModifyDelivery']);
	if ($refusal !== '') {
		display_error($refusal);
		display_footer_exit();
	}
	$_SESSION['Items'] = new Cart(ST_CUSTDELIVERY,$_GET['ModifyDelivery']);

	if (!$_SESSION['Items']->prepaid && $_SESSION['Items']->count_items() == 0) {
		hyperlink_params($path_to_root.'/sales/inquiry/sales_orders_view.php', _('Select a different delivery'), 'OutstandingOnly=1');
		echo '<br><center><b>' . _('This delivery has all items invoiced. There is nothing to modify.').'</center></b>';
		display_footer_exit();
	}

	copy_from_cart();
}
elseif ( !processing_active() ) {
	/* This page can only be called with an order number for invoicing*/

	display_error(_('This page can only be opened if an order or delivery note has been selected. Please select it first.'));

	hyperlink_params($path_to_root.'/sales/inquiry/sales_orders_view.php', _('Select a Sales Order to Delivery'), 'OutstandingOnly=1');

	end_page();
	exit;
}
else {
	check_edit_conflicts(get_post('cart_id'));

	if (!check_quantities())
		display_error(_('Selected quantity cannot be less than quantity invoiced nor more than quantity	not dispatched on sales order.'));
	elseif(!check_num('ChargeFreightCost', 0)) {
		display_error(_('Freight cost cannot be less than zero'));
		set_focus('ChargeFreightCost');
	}
}

//-----------------------------------------------------------------------------

function check_data() {
	global $Refs, $SysPrefs;

	if (!isset($_POST['DispatchDate']) || !is_date($_POST['DispatchDate']))	{
		display_error(_('The entered date of delivery is invalid.'));
		set_focus('DispatchDate');
		return false;
	}
	if (!is_date_in_fiscalyear($_POST['DispatchDate'])) {
		display_error(_('The entered date is out of fiscal year or is closed for further data entry.'));
		set_focus('DispatchDate');
		return false;
	}
	if (!isset($_POST['due_date']) || !is_date($_POST['due_date']))	{
		display_error(_('The entered dead-line for invoice is invalid.'));
		set_focus('due_date');
		return false;
	}
	if ($_SESSION['Items']->trans_no==0) {
		if (!$Refs->is_valid($_POST['ref'], ST_CUSTDELIVERY)) {
			display_error(_('You must enter a reference.'));
			set_focus('ref');
			return false;
		}
	}
	if ($_POST['ChargeFreightCost'] == '') {
		$_POST['ChargeFreightCost'] = price_format(0);
	}
	if (!check_num('ChargeFreightCost',0)) {
		display_error(_('The entered shipping value is not numeric.'));
		set_focus('ChargeFreightCost');
		return false;
	}
	if ($_SESSION['Items']->has_items_dispatch() == 0 && input_num('ChargeFreightCost') == 0) {
		display_error(_('There are no item quantities on this delivery note.'));
		return false;
	}
	if (!check_quantities())
		return false;
	copy_to_cart();

	if (!$SysPrefs->allow_negative_stock() && ($low_stock = $_SESSION['Items']->check_qoh())) {
		display_error(_('This document cannot be processed because there is insufficient quantity for items marked.'));
		return false;
	}

	return true;
}

//------------------------------------------------------------------------------

function copy_to_cart() {
	$cart = &$_SESSION['Items'];
	$cart->ship_via = $_POST['ship_via'];
	$cart->freight_cost = input_num('ChargeFreightCost');
	$cart->document_date = $_POST['DispatchDate'];
	$cart->due_date =  $_POST['due_date'];
	$cart->Location = $_POST['Location'];
	$cart->Comments = $_POST['Comments'];
	$cart->dimension_id = $_POST['dimension_id'];
	$cart->dimension2_id = $_POST['dimension2_id'];
	if ($cart->trans_no == 0)
		$cart->reference = $_POST['ref'];
}

//------------------------------------------------------------------------------

function copy_from_cart() {
	$cart = &$_SESSION['Items'];
	$_POST['ship_via'] = $cart->ship_via;
	$_POST['ChargeFreightCost'] = price_format($cart->freight_cost);
	$_POST['DispatchDate'] = $cart->document_date;
	$_POST['due_date'] = $cart->due_date;
	$_POST['Location'] = $cart->Location;
	$_POST['Comments'] = $cart->Comments;
	$_POST['dimension_id'] = $cart->dimension_id;
	$_POST['dimension2_id'] = $cart->dimension2_id;
	$_POST['cart_id'] = $cart->cart_id;
	$_POST['ref'] = $cart->reference;
}

//------------------------------------------------------------------------------

function check_quantities() {
	$ok =1;
	// Update cart delivery quantities/descriptions
	foreach ($_SESSION['Items']->line_items as $line=>$itm) {
		if (isset($_POST['Line'.$line])) {
			if($_SESSION['Items']->trans_no) {
				$min = $itm->qty_done;
				$max = $itm->quantity;
			}
			else {
				$min = 0;
				// Fixing floating point problem in PHP.
				$max = round2($itm->quantity - $itm->qty_done, get_qty_dec($itm->stock_id));
			}
			if (check_num('Line'.$line, $min, $max))
				$_SESSION['Items']->line_items[$line]->qty_dispatched = input_num('Line'.$line);
			else {
				set_focus('Line'.$line);
				$ok = 0;
			}

		}

		if (isset($_POST['Line'.$line.'Desc'])) {
			$line_desc = $_POST['Line'.$line.'Desc'];
			if (strlen($line_desc) > 0)
				$_SESSION['Items']->line_items[$line]->item_description = $line_desc;
		}
	}
	return $ok;
}

//------------------------------------------------------------------------------

// Refuse a stale form before submission as well as a new dispatch.
if (get_company_pref('use_advanced_credit_control') && get_company_pref('credit_check_on_delivery')) {
	$credit = check_customer_credit($_SESSION['Items']->customer_id, 0, 'delivery');
	if (!$credit['allowed']) {
		display_error($credit['reason']);
		end_page();
		exit;
	}
}

/**
 * Send a new delivery for approval when a rule asks for it. Without this form it is posted later from its saved data.
 *
 * @param int $bo_policy 1 = the rest of the order stays open, 0 = it is cancelled
 * @return array|false Result of the submission, or false when no approval is needed
 */
function submit_delivery_for_approval($bo_policy) {
	global $path_to_root, $Ajax;

	$cart = $_SESSION['Items'];
	$amount = $cart->get_items_total_dispatch();
	if (!get_approval_workflow_service()->isApprovalRequired(ST_CUSTDELIVERY, $amount))
		return false;
	include_once($path_to_root.'/inventory/warehouse/includes/warehouse_operations.inc');
	try {
		$refused = !delivery_tracking_is_accepted($cart);
		if ($refused)
			display_error(_('The document was not submitted for approval. Check the available bin stock and any serial or batch numbers, then try again.'));
		else
			// The approver reviews the tracking values that the delivery will post with.
			$cart->classification_fulfillment = sales_fulfillment_approval_evidence($cart, ST_CUSTDELIVERY);
	} catch (DimensionFinancialReferenceWriteException $exception) {
		$refused = true;
		display_error($exception->getMessage());
	}
	if ($refused) {
		$Ajax->activate('items_table'); // The lines can now offer their expired stock.
		return array('status' => 'refused');
	}

	$draft_data = \Notrinos\Warehouse\TypedTracking::save(collect_sales_cart_data($cart));
	$draft_data['order_no'] = $cart->order_no;
	$draft_data['bo_policy'] = $bo_policy;
	// The check ends the page when the delivery waits. Without its cart the open form cannot submit it again.
	unset($_SESSION['Items'], $_SESSION['Processing']);
	$approval_result = approval_check_before_save(ST_CUSTDELIVERY, $draft_data, $amount, array(
		'summary'     => sprintf(_('%s to %s'), _('Delivery'), $cart->customer_name),
		'date'        => $cart->document_date,
		'currency'    => $cart->customer_currency,
		'person_type' => PT_CUSTOMER,
		'person_id'   => $cart->customer_id,
		'loc_code'    => $cart->Location,
		'once'        => true,
	));
	$_SESSION['Items'] = $cart;
	$_SESSION['Processing'] = $_SERVER['PHP_SELF'];
	$cart->classification_fulfillment = null; // It belongs to the submitted delivery only.

	return $approval_result;
}

if (isset($_POST['process_delivery']) && check_data()) {
	$dn = &$_SESSION['Items'];

	if ($_POST['bo_policy'])
		$bo_policy = 0;
	else
		$bo_policy = 1;
	
	$newdelivery = ($dn->trans_no == 0);

	if ($newdelivery)
		new_doc_date($dn->document_date);

	$approval_result = false;
	if ($newdelivery) {
		include_once($path_to_root.'/includes/approval/ui/approval_ui.inc');
		$approval_result = submit_delivery_for_approval($bo_policy);
		$dn = &$_SESSION['Items'];
	}

	if ($approval_result === false)
		$delivery_no = $dn->write($bo_policy);
	else // Only a delivery that is posted already goes on. The reason for anything else is on the page.
		$delivery_no = $approval_result['status'] === 'auto_approved' ? $approval_result['trans_no'] : 0;

	if (!$delivery_no) {
		unset($_POST['process_delivery']);
		if ($approval_result === false)
			display_error(_('The delivery was not saved. Check the available bin stock and any serial or batch numbers, then try again.'));
	}
	elseif ($delivery_no == -1) {
		display_error(_('The entered reference is already in use.'));
		set_focus('ref');
	}
	elseif ($delivery_no == -3) {
		display_error(_('Financial or warranty provision validation failed. No delivery changes were saved. Review its accounts, tracking values and retained provision history.'));
	}
	elseif ($delivery_no == -2) {
		display_error(_('The delivery was not saved. Check the available bin stock and any serial or batch numbers, then try again.'));
	}
	else {
		$is_prepaid = $dn->is_prepaid() ? '&prepaid=Yes' : '';

		processing_end();
		if ($newdelivery)
			meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$delivery_no.$is_prepaid);
		else
			meta_forward($_SERVER['PHP_SELF'], 'UpdatedID='.$delivery_no.$is_prepaid);
	}
}

if (isset($_POST['Update']) || isset($_POST['_Location_update']) || isset($_POST['qty']) || isset($_POST['process_delivery']))
	$Ajax->activate('items_table');

//------------------------------------------------------------------------------

start_form();
hidden('cart_id');

start_outer_table(TABLESTYLE2, "data-order-header='1'");

table_section(1);

label_row(_('Customer:'), $_SESSION['Items']->customer_name);
label_row(_('Branch:'), get_branch_name($_SESSION['Items']->Branch));
label_row(_('Currency:'), $_SESSION['Items']->customer_currency);

if ($_SESSION['Items']->trans_no==0) {
	ref_row(_('Reference:'), 'ref', '', null, '', ST_CUSTDELIVERY,
	array('customer' => $_SESSION['Items']->customer_id,
			'branch' => $_SESSION['Items']->Branch,
			'date' => get_post('DispatchDate')));
}
else
	label_row(_('Reference:'), $_SESSION['Items']->reference);

label_row(_('For Sales Order:'), get_customer_trans_view_str(ST_SALESORDER, $_SESSION['Items']->order_no));
label_row(_('Sales Type:'), $_SESSION['Items']->sales_type_name);

table_section(2);

if (!isset($_POST['Location']))
	$_POST['Location'] = $_SESSION['Items']->Location;

locations_list_row(_('Delivery From:'), 'Location', null, false, true);

if (!isset($_POST['ship_via']))
	$_POST['ship_via'] = $_SESSION['Items']->ship_via;

shippers_list_row(_('Shipping Company:'), 'ship_via', $_POST['ship_via']);

// set this up here cuz it's used to calc qoh
if (!isset($_POST['DispatchDate']) || !is_date($_POST['DispatchDate'])) {
	$_POST['DispatchDate'] = new_doc_date();
	if (!is_date_in_fiscalyear($_POST['DispatchDate']))
		$_POST['DispatchDate'] = end_fiscalyear();
}
date_row(_('Date:'), 'DispatchDate', '', $_SESSION['Items']->trans_no==0, 0, 0, 0, null, true);

if (!isset($_POST['due_date']) || !is_date($_POST['due_date']))
	$_POST['due_date'] = get_invoice_duedate($_SESSION['Items']->payment, $_POST['DispatchDate']);

date_row(_('Invoice Dead-line:'), 'due_date', '', null, 0, 0, 0);

customer_credit_row($_SESSION['Items']->customer_id, $_SESSION['Items']->credit);

$retained_delivery = false;
if (!empty($_SESSION['Items']->trans_no)) {
	$retained_number = is_array($_SESSION['Items']->trans_no) ? key($_SESSION['Items']->trans_no) : $_SESSION['Items']->trans_no;
	$retained_delivery = get_customer_trans($retained_number, ST_CUSTDELIVERY);
}
$dim = get_company_pref('use_dimension');
if ($dim > 0)
	dimensions_list_row(dimension_axis_label_html(1, ':'), 'dimension_id', null, true, ' ', false, 1, false,
		$retained_delivery ? $retained_delivery['dimension_id'] : 0);
else
	hidden('dimension_id', 0);
if ($dim > 1)
	dimensions_list_row(dimension_axis_label_html(2, ':'), 'dimension2_id', null, true, ' ', false, 2, false,
		$retained_delivery ? $retained_delivery['dimension2_id'] : 0);
else
	hidden('dimension2_id', 0);

end_outer_table(1);

$row = get_customer_to_order($_SESSION['Items']->customer_id);
if ($row['dissallow_invoices'] == 1) {
	display_error(_('The selected customer account is currently on hold. Please contact the credit control personnel to discuss.'));
	end_form();
	end_page();
	exit();
}
display_heading(_('Delivery Items'));
div_start('items_table');
start_table(TABLESTYLE, "width='80%'");

$new = $_SESSION['Items']->trans_no==0;
$th = array(_('Item Code'), _('Item Description'), $new ? _('Ordered') : _('Max. delivery'), _('Units'), $new ? _('Delivered') : _('Invoiced'), _('This Delivery'), _('Price'), _('Tax Type'), _('Discount'), _('Total'));

table_header($th);
$k = 0;
$has_marked = false;

foreach ($_SESSION['Items']->line_items as $line=>$ln_itm) {
	if ($ln_itm->quantity==$ln_itm->qty_done)
		continue; //this line is fully delivered
	
	if(isset($_POST['_Location_update']) || isset($_POST['clear_quantity']) || isset($_POST['reset_quantity']))
		// reset quantity
		$ln_itm->qty_dispatched = $ln_itm->quantity-$ln_itm->qty_done;
	
	// if it's a non-stock item (eg. service) don't show qoh
	$row_classes = null;
	if (has_stock_holding($ln_itm->mb_flag) && $ln_itm->qty_dispatched) {
		// It's a stock : call get_dispatchable_quantity hook  to get which quantity to preset in the
		// quantity input box. This allows for example a hook to modify the default quantity to what's dispatchable
		// (if there is not enough in hand), check at other location or other order people etc ...
		// This hook also returns a 'reason' (css classes) which can be used to theme the row.
		//
		// FIXME: hook_get_dispatchable definition does not allow qoh checks on transaction level
		// (but anyway dispatch is checked again later before transaction is saved)

		$qty = $ln_itm->qty_dispatched;
		if ($check = check_negative_stock($ln_itm->stock_id, $ln_itm->qty_done-$ln_itm->qty_dispatched, $_POST['Location'], $_POST['DispatchDate']))
			$qty = $check['qty'];

		$q_class =  hook_get_dispatchable_quantity($ln_itm, $_POST['Location'], $_POST['DispatchDate'], $qty);

		// Skip line if needed
		if($q_class === 'skip')  continue;
		if(is_array($q_class)) {
			list($ln_itm->qty_dispatched, $row_classes) = $q_class;
			$has_marked = true;
		}
	}

	alt_table_row_color($k, $row_classes);
	view_stock_status_cell($ln_itm->stock_id);

	if ($ln_itm->descr_editable)
		text_cells(null, 'Line'.$line.'Desc', $ln_itm->item_description, 30, 50);
	else
		label_cell($ln_itm->item_description);

	$dec = get_qty_dec($ln_itm->stock_id);
	qty_cell($ln_itm->quantity, false, $dec);
	label_cell($ln_itm->units);
	qty_cell($ln_itm->qty_done, false, $dec);

	if(isset($_POST['clear_quantity']))
		$ln_itm->qty_dispatched = 0;
	
	$_POST['Line'.$line]=$ln_itm->qty_dispatched; /// clear post so value displayed in the fiel is the 'new' quantity
	small_qty_cells(null, 'Line'.$line, qty_format($ln_itm->qty_dispatched, $ln_itm->stock_id, $dec), null, null, $dec);

	$display_discount_percent = percent_format($ln_itm->discount_percent*100) . '%';

	$line_total = ($ln_itm->qty_dispatched * $ln_itm->price * (1 - $ln_itm->discount_percent));

	amount_cell($ln_itm->price);
	label_cell($ln_itm->tax_type_name);
	label_cell($display_discount_percent, "nowrap align=right");
	amount_cell($line_total);

	end_row();

	// --- Serial/Batch tracking panels ---
	$tracking_mode = get_item_tracking_mode($ln_itm->stock_id);
	if ($tracking_mode !== 'none') {
		$colspan_track = count($th);

		if (item_has_serial_tracking($ln_itm->stock_id)) {
			// Serial selection panel
			echo '<tr><td colspan="'.$colspan_track.'" style="padding:4px 8px 8px 24px; border-left:3px solid #5b9bd5; background:#f7f9fc;">';
			echo '<b style="color:#5b9bd5;"><i class="fa fa-barcode"></i> '._('Serial Numbers').'</b>';
			echo ' <small style="color:#888;">('._('Enter serial numbers to deliver — one per line or comma-separated').')</small><br>';

			// Show available serials for this item at this location
			$loc = isset($_POST['Location']) ? $_POST['Location'] : $_SESSION['Items']->Location;
			if (function_exists('get_serial_numbers_at_location')) {
				$sn_list = array();
				$avail_serials = get_serial_numbers_at_location($ln_itm->stock_id, $loc, 'available');
				while ($asn = db_fetch($avail_serials))
					$sn_list[] = htmlspecialchars($asn['serial_no'], ENT_QUOTES, 'UTF-8', false);
				if ($sn_list) {
					echo '<div style="margin:4px 0;padding:4px 8px;background:#e8f4e8;border:1px solid #c3e6c3;border-radius:3px;font-size:11px;">';
					echo '<b>'._('Available:').'</b> ';
					echo implode(', ', $sn_list);
					echo '</div>';
				}
			}

			$qty_int = max(1, (int)$ln_itm->qty_dispatched);
			$rows = min(max(2, $qty_int), 10);
			echo '<textarea name="delivery_serial_'.$line.'" id="delivery_serial_'.$line.'" rows="'.$rows.'" cols="40" style="width:350px;margin-top:4px;font-family:monospace;">';
			echo htmlspecialchars(get_post('delivery_serial_'.$line));
			echo '</textarea>';
			echo '</td></tr>';
		}

		if (item_has_batch_tracking($ln_itm->stock_id)) {
			// Batch allocation panel
			echo '<tr><td colspan="'.$colspan_track.'" style="padding:4px 8px 8px 24px; border-left:3px solid #e6a23c; background:#fdf6ec;">';
			echo '<b style="color:#e6a23c;"><i class="fa fa-cubes"></i> '._('Batch / Lot Allocation').'</b>';
			echo ' <small style="color:#888;">('._('Format: batch_id:qty per line. Leave blank for auto FEFO/FIFO allocation.').')</small><br>';

			// Show available batches with FEFO ordering
			$loc = isset($_POST['Location']) ? $_POST['Location'] : $_SESSION['Items']->Location;
			$avail_batches = array();
			if (function_exists('get_fefo_batches')) {
				$avail_batches = get_fefo_batches($ln_itm->stock_id, $loc, $ln_itm->qty_dispatched);
				if (!empty($avail_batches)) {
					echo '<div style="margin:4px 0;padding:4px 8px;background:#fef0d5;border:1px solid #f5deb3;border-radius:3px;font-size:11px;">';
					echo '<b>'._('Available (FEFO order):').'</b><br>';
					echo '<table style="width:100%;font-size:11px;border-collapse:collapse;">';
					echo '<tr><th style="text-align:left;padding:2px 4px;">'._('ID').'</th>';
					echo '<th style="text-align:left;padding:2px 4px;">'._('Batch #').'</th>';
					echo '<th style="text-align:right;padding:2px 4px;">'._('Available').'</th>';
					echo '<th style="text-align:left;padding:2px 4px;">'._('Expiry').'</th></tr>';
					foreach ($avail_batches as $ab) {
						$expiry_str = !empty($ab['expiry_date']) ? sql2date($ab['expiry_date']) : '-';
						echo '<tr>';
						echo '<td style="padding:2px 4px;">'.(int)$ab['batch_id'].'</td>';
						echo '<td style="padding:2px 4px;">'.htmlspecialchars($ab['batch_no']).'</td>';
						echo '<td style="padding:2px 4px;text-align:right;">'.number_format2((float)$ab['qty_available'], get_qty_dec($ln_itm->stock_id)).'</td>';
						echo '<td style="padding:2px 4px;">'.$expiry_str.'</td>';
						echo '</tr>';
					}
					echo '</table>';
					echo '</div>';
				}
			}

			$rows = min(5, max(2, count($avail_batches)));
			echo '<textarea name="delivery_batch_'.$line.'" id="delivery_batch_'.$line.'" rows="'.$rows.'" cols="40" style="width:350px;margin-top:4px;font-family:monospace;">';
			echo htmlspecialchars(get_post('delivery_batch_'.$line));
			echo '</textarea>';
			\Notrinos\Inventory\LaterLotRight::showTickBox();
			echo '</td></tr>';
		}
	}
	// --- End serial/batch tracking panels ---
	echo \Notrinos\Warehouse\ExpiredStock::row($line, $ln_itm->stock_id, $_POST['Location'], count($th));
	echo \Notrinos\Inventory\DeviceRegister::row($ln_itm->stock_id, count($th));
}

$_POST['ChargeFreightCost'] =  get_post('ChargeFreightCost', price_format($_SESSION['Items']->freight_cost));

$colspan = 9;

start_row();
label_cell(_('Shipping Cost'), "colspan=$colspan align=right");
small_amount_cells(null, 'ChargeFreightCost', $_SESSION['Items']->freight_cost);
end_row();

$inv_items_total = $_SESSION['Items']->get_items_total_dispatch();

$display_sub_total = price_format($inv_items_total + input_num('ChargeFreightCost'));

label_row(_('Sub-total'), $display_sub_total, "colspan=$colspan align=right","align=right");

$promotion = $_SESSION['Items']->fulfillment_discount(); // first, the tax follows it
$taxes = $_SESSION['Items']->get_taxes(input_num('ChargeFreightCost'));
$tax_total = display_edit_tax_items($taxes, $colspan, $_SESSION['Items']->tax_included);

if ($promotion)
	label_row(_('Promotion discount'), price_format(-$promotion), "colspan=$colspan align=right", "align=right");
$display_total = price_format(($inv_items_total + input_num('ChargeFreightCost') + $tax_total - $promotion));

label_row(_('Amount Total'), $display_total, "colspan=$colspan align=right","align=right");

end_table(1);

if ($has_marked)
	display_note(_('Marked items have insufficient quantities in stock as on day of delivery.'), 0, 1, "class='stockmankofg'");

start_table(TABLESTYLE2);

policy_list_row(_('Action For Balance'), 'bo_policy', null);

textarea_row(_('Memo'), 'Comments', null, 50, 4);

end_table(1);
div_end();
submit_center_first('Update', _('Update'), _('Refresh document page'), true);
if(isset($_POST['clear_quantity']))
	submit('reset_quantity', _('Reset quantity'), true, _('Refresh document page'));
else
	submit('clear_quantity', _('Clear quantity'), true, _('Refresh document page'));

submit_center_last('process_delivery', _('Process Dispatch'), _('Check entered data and save document'), 'default');

end_form();

end_page();
