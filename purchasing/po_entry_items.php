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
$path_to_root = '..';
$page_security = 'SA_PURCHASEORDER';
include_once($path_to_root.'/purchasing/includes/po_class.inc');
$help_context = 'Purchases'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/purchasing/includes/purchasing_ui.inc');
include_once($path_to_root.'/purchasing/includes/db/suppliers_db.inc');
include_once($path_to_root.'/includes/agreement_rules.inc');
include_once($path_to_root.'/reporting/includes/reporting.inc');
include_once($path_to_root.'/includes/tracking/tracking_budget_availability.inc');

// A new GET may deliberately replace an old cart. Never rebind a stale POST,
// including a form whose query string still contains NewOrder/ModifyOrderNumber.
if (isset($_SESSION['PO']) && (!is_object($_SESSION['PO'])
	|| !method_exists($_SESSION['PO'], 'is_current_company') || !$_SESSION['PO']->is_current_company())
	&& (!empty($_POST) || (!isset($_GET['NewOrder']) && !isset($_GET['NewGRN'])
		&& !isset($_GET['NewInvoice']) && !isset($_GET['ModifyOrderNumber'])))) {
	page(_('Purchase Order'));
	display_error(_('This purchase cart belongs to another company or an older session. Start a new document or reload the order in the current company.'));
	display_footer_exit();
}

set_page_security( \Notrinos\Core\SentDocument::type('PO'),
	array(	ST_PURCHORDER => 'SA_PURCHASEORDER',
			ST_SUPPRECEIVE => 'SA_GRN',
			ST_SUPPINVOICE => 'SA_SUPPLIERINVOICE'),
	array(	'NewOrder' => 'SA_PURCHASEORDER',
			'ModifyOrderNumber' => 'SA_PURCHASEORDER',
			'AddedID' => 'SA_PURCHASEORDER',
			'NewGRN' => 'SA_GRN',
			'AddedGRN' => 'SA_GRN',
			'NewInvoice' => 'SA_SUPPLIERINVOICE',
			'AddedPI' => 'SA_SUPPLIERINVOICE')
);

// create_new_po() can read an existing order before page() renders. Admit the
// actual native mode before loading any source or allocating its reference.
enforce_declared_page_security($page_security, true);
unset($help_context); // The page chooses its own topic below.

add_js_file('order_line_entry.js');
$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(900, 500);
if (user_use_date_picker())
	$js .= get_js_date_picker();

if (isset($_GET['ModifyOrderNumber']) && is_numeric($_GET['ModifyOrderNumber'])) {

	$_SESSION['page_title'] = _('Modify Purchase Order #') . $_GET['ModifyOrderNumber'];
	create_new_po(ST_PURCHORDER, $_GET['ModifyOrderNumber']);
	copy_from_cart();
}
elseif (isset($_GET['NewOrder'])) {

	$_SESSION['page_title'] = _('Purchase Order Entry');
	create_new_po(ST_PURCHORDER, 0);
	copy_from_cart();
}
elseif (isset($_GET['NewGRN'])) {

	$_SESSION['page_title'] = _('Direct GRN Entry');
	create_new_po(ST_SUPPRECEIVE, 0);
	copy_from_cart();
}
elseif (isset($_GET['NewInvoice'])) {

	create_new_po(ST_SUPPINVOICE, 0);
	copy_from_cart();

	if (isset($_GET['FixedAsset'])) {
		$_SESSION['page_title'] = _('Fixed Asset Purchase Invoice Entry');
		$_SESSION['PO']->fixed_asset = true;
	}
	else
		$_SESSION['page_title'] = _('Direct Purchase Invoice Entry');
}

// Line submissions omit the entry query. Confirmations arrive after the cart is cleared.
// Keep the numbered title out of both help links.
$help_type = match (true) {
	isset($_GET['AddedID']) => ST_PURCHORDER,
	isset($_GET['AddedGRN']) => ST_SUPPRECEIVE,
	isset($_GET['AddedPI']) => ST_SUPPINVOICE,
	default => \Notrinos\Core\SentDocument::type('PO'),
};
if ($help_type == ST_PURCHORDER) {
	$editing = isset($_GET['AddedID']) ? isset($_GET['Updated']) : !empty($_SESSION['PO']->order_no);
	if ($editing) {
		$help_context = 'Modify Purchase Order';
		$language_code = $_SESSION['language']->code ?? 'C';
		if ($language_code !== 'C' && !preg_match('/^en(?:[_-]|$)/i', $language_code))
			$help_context .= ' #';
	} else
		$help_context = 'Purchase Order Entry';
} elseif ($help_type == ST_SUPPRECEIVE)
	$help_context = 'Direct GRN Entry';
elseif ($help_type == ST_SUPPINVOICE) {
	$asset_invoice = isset($_GET['AddedPI']) ? isset($_GET['FixedAsset']) : !empty($_SESSION['PO']->fixed_asset);
	if ($asset_invoice)
		$help_context = 'Fixed Asset Purchase Invoice Entry';
	else
		$help_context = 'Direct Purchase Invoice Entry';
}

page($_SESSION['page_title'], false, false, '', $js);

if (isset($_GET['ModifyOrderNumber']))
	check_is_editable(ST_PURCHORDER, $_GET['ModifyOrderNumber']);

//---------------------------------------------------------------------------------------------------

check_db_has_suppliers(_('There are no suppliers defined in the system.'));

//---------------------------------------------------------------------------------------------------------------

if (isset($_GET['AddedID'])) {
	$order_no = $_GET['AddedID'];
	$trans_type = ST_PURCHORDER;	

	if (!isset($_GET['Updated']))
		display_notification_centered(_('Purchase Order has been entered'));
	else
		display_notification_centered(_('Purchase Order has been updated') . " #$order_no");
	display_note(get_trans_view_str($trans_type, $order_no, _('&View this order')), 0, 1);

	display_note(print_document_link($order_no, _('&Print This Order'), $trans_type), 0, 1);

	display_note(print_document_link($order_no, _('&Email This Order'), $trans_type, false, 'printlink', '', 1));

	hyperlink_params($path_to_root . '/purchasing/po_receive_items.php', _('&Receive Items on this Purchase Order'), 'PONumber='.$order_no);

	// TODO, for fixed asset
	hyperlink_params($_SERVER['PHP_SELF'], _('Enter &Another Purchase Order'), 'NewOrder=yes');
	
	hyperlink_no_params($path_to_root.'/purchasing/inquiry/po_search.php', _('Select An &Outstanding Purchase Order'));

	hyperlink_params($path_to_root.'/admin/attachments.php', _('Add an Attachment'), "filterType=$trans_type&trans_no=$order_no");
	
	display_footer_exit();	

}
elseif (isset($_GET['AddedGRN'])) {

	$trans_no = $_GET['AddedGRN'];
	$trans_type = ST_SUPPRECEIVE;

	display_notification_centered(_('Direct GRN has been entered'));

	display_note(get_trans_view_str($trans_type, $trans_no, _('&View this GRN')), 0);

	$clearing_act = get_company_pref('grn_clearing_act');
	if ($clearing_act)	
		display_note(get_gl_view_str($trans_type, $trans_no, _('View the GL Journal Entries for this Delivery')), 1);

	hyperlink_params($path_to_root.'/purchasing/supplier_invoice.php', _('Entry purchase &invoice for this receival'), 'New=1');

	hyperlink_params($_SERVER['PHP_SELF'], _('Enter &Another GRN'), 'NewGRN=Yes');

	hyperlink_params($path_to_root.'/admin/attachments.php', _('Add an Attachment'), 'filterType='.$trans_type.'&trans_no='.$trans_no);
	
	display_footer_exit();	

}
elseif (isset($_GET['AddedPI'])) {

	$trans_no = $_GET['AddedPI'];
	$trans_type = ST_SUPPINVOICE;

	display_notification_centered(_('Direct Purchase Invoice has been entered'));

	display_note(get_trans_view_str($trans_type, $trans_no, _('&View this Invoice')), 0);

	display_note(get_gl_view_str($trans_type, $trans_no, _('View the GL Journal Entries for this Invoice')), 1);

	hyperlink_params($path_to_root.'/purchasing/supplier_payment.php', _('Entry supplier &payment for this invoice'), 'trans_type='.$trans_type.'&PInvoice='.$trans_no);

	hyperlink_params($_SERVER['PHP_SELF'], _("Enter &Another Direct Invoice"), "NewInvoice=Yes");

	hyperlink_params($path_to_root.'/admin/attachments.php', _('Add an Attachment'), 'filterType='.$trans_type.'&trans_no='.$trans_no);
	
	display_footer_exit();	
}

$new_documents = array(ST_PURCHORDER => array(_('Enter &Another Purchase Order') => 'NewOrder=yes'), ST_SUPPRECEIVE => array(_('Enter &Another GRN') => 'NewGRN=Yes'),
	ST_SUPPINVOICE => \Notrinos\Core\SentDocument::isFixedAsset('PO') ? array(_('Enter &Another Direct Invoice') => 'NewInvoice=Yes&FixedAsset=1') : array(_('Enter &Another Direct Invoice') => 'NewInvoice=Yes'));
\Notrinos\Core\SentDocument::stopWithoutDocument('PO', $new_documents[\Notrinos\Core\SentDocument::type('PO')] ?? array());

if ($_SESSION['PO']->fixed_asset)
	check_db_has_purchasable_fixed_assets(_('There are no purchasable fixed assets defined in the system.'));
else
	check_db_has_purchasable_items(_('There are no purchasable inventory items defined in the system.'));

if ($_SESSION['PO']->trans_type == ST_PURCHORDER && $_SESSION['PO']->order_no == 0
	&& isset($_GET['agreement_id']) && (int)$_GET['agreement_id'] > 0
	&& !$_SESSION['PO']->order_has_items()) {
	if (load_purchase_order_from_agreement($_SESSION['PO'], (int)$_GET['agreement_id']))
		copy_from_cart();
}

if ($_SESSION['PO']->trans_type == ST_PURCHORDER && $_SESSION['PO']->order_no == 0
	&& isset($_GET['template_id']) && (int)$_GET['template_id'] > 0
	&& !$_SESSION['PO']->order_has_items()) {
	if (apply_template_to_po($_SESSION['PO'], (int)$_GET['template_id']))
		copy_from_cart();
	else
		display_error(_('The selected purchase template is inactive, invalid, or has no valid lines.'));
}

//--------------------------------------------------------------------------------------------------

function line_start_focus() {
	global $Ajax;

	$Ajax->activate('items_table');
	set_focus('_stock_id_edit');
}

//--------------------------------------------------------------------------------------------------

function unset_form_variables() {
	unset($_POST['stock_id']);
	unset($_POST['qty']);
	unset($_POST['price']);
	unset($_POST['req_del_date']);
}

/**
 * Load outstanding agreement lines into the current purchase order cart.
 *
 * @param purch_order $purchase_order
 * @param int         $agreement_id
 * @return bool
 */
function load_purchase_order_from_agreement(&$purchase_order, $agreement_id) {
	$agreement = get_purch_agreement($agreement_id);
	if (!$agreement || $agreement['status'] !== 'active')
		return false;

	update_agreement_fulfillment($agreement_id);

	get_supplier_details_to_order($purchase_order, (int)$agreement['supplier_id']);
	$purchase_order->agreement_id = (int)$agreement['id'];
	$purchase_order->rfq_id = (int)$agreement['rfq_id'];
	$purchase_order->Location = $agreement['delivery_location'];
	$purchase_order->delivery_address = $agreement['delivery_location_name'] ? $agreement['delivery_location_name'] : get_location_name($agreement['delivery_location']);
	$purchase_order->dimension = (int)$agreement['dimension_id'];
	$purchase_order->dimension2 = (int)$agreement['dimension2_id'];
	$purchase_order->Comments = sprintf(_('Created from Purchase Agreement %s'), $agreement['reference']);
	$purchase_order->line_items = array();
	$purchase_order->lines_on_order = 0;
	$classification_lines = array();

	$agreement_lines = get_agreement_lines((int)$agreement['id']);
	while ($agreement_line = db_fetch($agreement_lines)) {
		if (!agreement_line_data_is_valid(
			$agreement_line['committed_qty'],
			$agreement_line['unit_price'],
			$agreement_line['discount_percent'],
			$agreement_line['min_qty_per_order'],
			$agreement_line['price_valid_until']
		))
			continue;

		if ($agreement_line['price_valid_until']
			&& $agreement_line['price_valid_until'] !== '0000-00-00'
			&& $agreement_line['price_valid_until'] < date2sql(Today()))
			continue;

		$remaining_quantity = max(0, (float)$agreement_line['committed_qty'] - (float)$agreement_line['ordered_qty']);
		if ($remaining_quantity <= 0)
			continue;

		$effective_price = round((float)$agreement_line['unit_price'] * (1 - ((float)$agreement_line['discount_percent'] / 100)), user_price_dec());
		$required_delivery_date = ($agreement['date_end'] && $agreement['date_end'] !== '0000-00-00') ? sql2date($agreement['date_end']) : Today();
		$description = $agreement_line['line_description'] !== '' ? $agreement_line['line_description'] : null;

		$purchase_order->add_to_order(
			count($purchase_order->line_items),
			$agreement_line['stock_id'],
			$remaining_quantity,
			$description,
			$effective_price,
			$agreement_line['stock_units'],
			$required_delivery_date,
			0,
			0
		);
		$classification_lines[(int)$agreement_line['id']] = count($purchase_order->line_items) - 1;
	}

	// DIM-PUR-002: a direct agreement conversion applies the shared contract before add_po writes.
	function_exists('purchasing_classification_apply_conversion') && purchasing_classification_apply_conversion($purchase_order, ST_PURCHAGREEMENT,
		(int)$agreement['id'], $classification_lines);

	return $purchase_order->order_has_items();
}

//---------------------------------------------------------------------------------------------------

function handle_delete_item($line_no) {
	if($_SESSION['PO']->some_already_received($line_no) == 0) {
		$_SESSION['PO']->remove_from_order($line_no);
		unset_form_variables();
	} 
	else 
		display_error(_('This item cannot be deleted because some of it has already been received.'));
	
	line_start_focus();
}

//---------------------------------------------------------------------------------------------------

function handle_cancel_po() {
	global $path_to_root;
	
	//need to check that not already dispatched or invoiced by the supplier
	if(($_SESSION['PO']->order_no != 0) && $_SESSION['PO']->any_already_received() == 1) {
		display_error(_('This order cannot be cancelled because some of it has already been received.') 
			. '<br>' . _('The line item quantities may be modified to quantities more than already received. prices cannot be altered for lines that have already been received and quantities cannot be reduced below the quantity already received.'));
		return;
	}

	$fixed_asset = $_SESSION['PO']->fixed_asset;

	if($_SESSION['PO']->order_no != 0) {
		if (!delete_po($_SESSION['PO']->order_no))
			return;
	}
	else {
		unset($_SESSION['PO']);

		if ($fixed_asset)
			meta_forward($path_to_root.'/index.php', 'application=assets');
		else
			meta_forward($path_to_root.'/index.php', 'application=AP');
	}

	$_SESSION['PO']->clear_items();
	$_SESSION['PO'] = new purch_order;

	display_notification(_('This purchase order has been cancelled.'));

	hyperlink_params($path_to_root . '/purchasing/po_entry_items.php', _('Enter a new purchase order'), 'NewOrder=Yes');
	echo '<br>';

	end_page();
	exit;
}

//---------------------------------------------------------------------------------------------------

function check_data() {
	if(!get_post('stock_id_text', true)) {
		display_error( _('Item description cannot be empty.'));
		set_focus('stock_id_edit');
		return false;
	}

	$dec = get_qty_dec($_POST['stock_id']);
	$min = 1 / pow(10, $dec);
	if (!check_num('qty',$min)) {
		$min = number_format2($min, $dec);
		display_field_error('qty', _('The quantity of the order item must be numeric and not less than ').$min);
		return false;
	}

	// A quantity that is on the line already stays possible.
	$edited_line = isset($_POST['line_no'], $_SESSION['PO']->line_items[$_POST['line_no']]) ? $_SESSION['PO']->line_items[$_POST['line_no']] : null;
	if ((!$edited_line || input_num('qty') != $edited_line->quantity)
		&& ($part_refusal = \Notrinos\Inventory\WholeUnits::refusal($_POST['stock_id'], input_num('qty'))) !== '') {
		display_field_error('qty', $part_refusal);
		return false;
	}

	if (!check_num('price', 0)) {
		display_field_error('price', _('The price entered must be numeric and not less than zero.'));
		return false;	   
	}
	if ($_SESSION['PO']->trans_type == ST_PURCHORDER && !is_date($_POST['req_del_date'])) {
		display_field_error('req_del_date', _('The date entered is in an invalid format.'));
		return false;    	 
	}
	 
	return true;	
}

//---------------------------------------------------------------------------------------------------

/**
 * Apply the posted explicit line classification to one purchase order line.
 *
 * @param object $line Purchase order line
 * @return bool
 */
function apply_purchasing_line_classification_post($line) {
	if (!is_object($line))
		return false;
	$intents = purchasing_classification_intents_from_values(
		get_post('line_dimension_id', 0), get_post('line_dimension2_id', 0),
		get_post('_line_classification_unassigned_1', 0),
		get_post('_line_classification_unassigned_2', 0), 'purchasing_line');
	if ($intents === false) {
		display_error(_('A line category cannot be both selected and explicitly unassigned.'));
		return false;
	}
	$line->classification_intents = $intents;
	return true;
}

/**
 * Reprice an unchanged supplier quote at the entered quantity. Retain negotiated
 * prices, agreement pricing and amounts already used by a receipt or invoice.
 */
function purchase_order_quantity_price($line = null)
{
	$order = $_SESSION['PO'];
	$price = input_num('price');
	$date = get_post('OrderDate', Today());
	if ($order->trans_type != ST_PURCHORDER || !get_company_pref('use_vendor_pricelists')
		|| !empty($order->agreement_id) || $order->fixed_asset || !is_date($date)
		|| ($line && ($line->qty_received || $line->qty_inv)))
		return $price;

	$stock = $line ? $line->stock_id : $_POST['stock_id'];
	$initial = $line ? $line->quantity : get_purchase_conversion_factor($order->supplier_id, $stock);
	$quantity = input_num('qty');
	if ($quantity == $initial)
		return $price;
	$quoted = get_purchase_price($order->supplier_id, $stock, $initial, date2sql($date));
	if (round($quoted, 6) != $price || ($line && round($line->price, 6) != $price))
		return $price;
	$updated = get_purchase_price($order->supplier_id, $stock, $quantity, date2sql($date));
	return $updated > 0 ? round($updated, 6) : $price;
}

function handle_update_item() {
	$allow_update = check_data(); 

	if ($allow_update) {
		if ($_SESSION['PO']->line_items[$_POST['line_no']]->qty_inv > input_num('qty') || $_SESSION['PO']->line_items[$_POST['line_no']]->qty_received > input_num('qty')) {
			display_error(_('You are attempting to make the quantity ordered a quantity less than has already been invoiced or received.  This is prohibited.') .
				'<br>' . _('The quantity received can only be modified by entering a negative receipt and the quantity invoiced can only be reduced by entering a credit note against this item.'));
			set_focus('qty');
			return;
		}
	
		if (!apply_purchasing_line_classification_post($_SESSION['PO']->line_items[$_POST['line_no']]))
			return;
		$_SESSION['PO']->update_order_item($_POST['line_no'], input_num('qty'),
			purchase_order_quantity_price($_SESSION['PO']->line_items[$_POST['line_no']]), @$_POST['req_del_date'], $_POST['item_description'] );
		unset_form_variables();
	}	
	line_start_focus();
}

//---------------------------------------------------------------------------------------------------

function handle_add_new_item() {
	$allow_update = check_data();
	
	if ($allow_update == true) {
		if (count($_SESSION['PO']->line_items) > 0) {
			foreach ($_SESSION['PO']->line_items as $order_item) {
				/* do a loop round the items on the order to see that the item
				is not already on this order */
				if (($order_item->stock_id == $_POST['stock_id'])) 
					display_warning(_('The selected item is already on this order.'));
				
			} /* end of the foreach loop to look for pre-existing items of the same code */
		}

		if ($allow_update == true) {
			$result = get_short_info($_POST['stock_id']);

			if (db_num_rows($result) == 0)
				$allow_update = false;

			if ($allow_update) {
				$_SESSION['PO']->add_to_order (count($_SESSION['PO']->line_items), $_POST['stock_id'], input_num('qty'), 
					get_post('stock_id_text'), //$myrow['description'], 
					purchase_order_quantity_price(), '', // $myrow['units'], (retrived in cart)
					$_SESSION['PO']->trans_type == ST_PURCHORDER ? $_POST['req_del_date'] : '', 0, 0);
				$added_line = $_SESSION['PO']->line_items[count($_SESSION['PO']->line_items) - 1];
				if (!apply_purchasing_line_classification_post($added_line)) {
					$_SESSION['PO']->remove_from_order(count($_SESSION['PO']->line_items) - 1);
					line_start_focus();
					return;
				}

				unset_form_variables();
				$_POST['stock_id']	= '';
			} 
			else 
				 display_error(_('The selected item does not exist or it is a kit part and therefore cannot be purchased.'));

		} /* end of if not already on the order and allow input was true*/
	}
	line_start_focus();
}

//---------------------------------------------------------------------------------------------------

function can_commit() {
	if (!get_post('supplier_id')) {
		display_field_error('supplier_id', _('There is no supplier selected.'));
		return false;
	}
	if ($_SESSION['PO']->trans_type == ST_PURCHORDER) {
		foreach (array(1 => array('dimension', '_classification_unassigned_1'),
			2 => array('dimension2', '_classification_unassigned_2')) as $axis => $fields) {
			if ((int)get_post($fields[0], 0) > 0 && get_post($fields[1], 0)) {
				display_field_error($fields[0], _('A header category cannot be both selected and explicitly unassigned.'));
				return false;
			}
		}
	}
	if (!is_date($_POST['OrderDate'])) {
		display_field_error('OrderDate', _('The entered order date is invalid.'));
		return false;
	} 
	if (($_SESSION['PO']->trans_type == ST_SUPPRECEIVE || $_SESSION['PO']->trans_type == ST_SUPPINVOICE) 
		&& !is_date_in_fiscalyear($_POST['OrderDate'])) {
		display_field_error('OrderDate', _('The entered date is out of fiscal year or is closed for further data entry.'));
		return false;
	}
	if (($_SESSION['PO']->trans_type==ST_SUPPINVOICE) && !is_date($_POST['due_date'])) {
		display_field_error('due_date', _('The entered due date is invalid.'));
		return false;
	} 
	if (!$_SESSION['PO']->order_no) {
		if (!check_reference(get_post('ref'), $_SESSION['PO']->trans_type))
		{
			set_focus('ref');
			return false;
		}
	}
	if ($_SESSION['PO']->trans_type == ST_SUPPINVOICE && trim(get_post('supp_ref')) == false) {
		display_field_error('supp_ref', _("You must enter a supplier's invoice reference."));
		return false;
	}
	if ($_SESSION['PO']->trans_type==ST_SUPPINVOICE && is_reference_already_there($_SESSION['PO']->supplier_id, get_post('supp_ref'), $_SESSION['PO']->order_no)) {
		display_field_error('supp_ref', _('This invoice number has already been entered. It cannot be entered again.') . ' (' . get_post('supp_ref') . ')');
		return false;
	}
	if ($_SESSION['PO']->trans_type == ST_PURCHORDER && get_post('delivery_address') == '') {
		display_field_error('delivery_address', _('There is no delivery address specified.'));
		return false;
	} 
	if (get_post('StkLocation') == '') {
		display_field_error('StkLocation', _('There is no location specified to move any items into.'));
		return false;
	} 
	if (!db_has_currency_rates($_SESSION['PO']->curr_code, $_POST['OrderDate'], true))
		return false;
	if ($_SESSION['PO']->order_has_items() == false) {
		display_error (_('The order cannot be placed because there are no lines entered on this order.'));
		return false;
	}
	if (floatcmp(input_num('prep_amount'), $_SESSION['PO']->get_trans_total()) > 0) {
		display_field_error('prep_amount', _('Required prepayment is greater than total invoice value.'));
		return false;
	}

	if ($_SESSION['PO']->trans_type == ST_PURCHORDER && (int)get_post('agreement_id') > 0) {
		$agreement = get_purch_agreement((int)get_post('agreement_id'));
		if (!$agreement || $agreement['status'] !== 'active') {
			display_field_error('agreement_id', _('The selected purchase agreement is not active.'));
			return false;
		}
		if ((int)$agreement['supplier_id'] !== (int)get_post('supplier_id')) {
			display_field_error('agreement_id', _('The selected purchase agreement belongs to a different supplier.'));
			return false;
		}
		if ($_SESSION['PO']->order_no == 0) {
			foreach ($_SESSION['PO']->line_items as $line) {
				$availability = check_agreement_availability((int)get_post('agreement_id'), $line->stock_id, $line->quantity);
				if (!$availability['line']) {
					display_error(sprintf(_('Item %s is not part of the selected purchase agreement.'), $line->stock_id));
					return false;
				}
				if (!$availability['available']) {
					display_error(sprintf(
						_('Item %s exceeds the remaining agreement quantity. Remaining quantity: %s.'),
						$line->stock_id,
						number_format2($availability['remaining_qty'], get_qty_dec($line->stock_id))
					));
					return false;
				}
			}
		}
	}

	return true;
}

function handle_commit_order() {
	$cart = &$_SESSION['PO'];

	if (can_commit()) {

		copy_to_cart();
		new_doc_date($cart->orig_order_date);
		if ($cart->order_no == 0) { // new po/grn/invoice

			$trans_type = $cart->trans_type;
			$result = submit_or_post_purchase_document($cart, array(
				'summary'=>sprintf(_('%s from %s'), ($trans_type == ST_PURCHORDER ? _('Purchase Order') : ($trans_type == ST_SUPPRECEIVE ? _('Goods Receipt') : _('Supplier Invoice'))), $cart->supplier_name),
				'currency'=>$cart->curr_code, 'person_type'=>PT_SUPPLIER, 'person_id'=>$cart->supplier_id,
			));
			if ($result === false) return;
			if ($result['status'] === 'pending') {
				// The document is closed and its filled form goes away, so a second press cannot send it again.
				\Notrinos\Core\SentDocument::close('PO', $result['draft_id']);
				$GLOBALS['Ajax']->activate('_page_body');
				$notice = sprintf(_('Transaction has been submitted for approval. Draft #%d, Reference: %s'),
					$result['draft_id'], html_specials_encode($result['reference']));
				if ($_SESSION['wa_current_user']->can_access('SA_APPROVALDASHBOARD'))
					$notice .= ' '.menu_link('admin/approval_dashboard.php', _('Go to Approval Dashboard'));
				display_notification_centered($notice);
				display_note(_('The transaction is now pending approval. You can track its status on the Approval Dashboard.'), 0, 1);
				display_footer_exit();
				return;
			}
			$trans_no = $result['trans_no'];
			unset($_SESSION['PO']);
			if ($trans_type == ST_PURCHORDER)
				meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$trans_no);
			elseif ($trans_type == ST_SUPPRECEIVE)
				meta_forward($_SERVER['PHP_SELF'], 'AddedGRN='.$trans_no);
			else
				meta_forward($_SERVER['PHP_SELF'], 'AddedPI='.$trans_no.($cart->fixed_asset ? '&FixedAsset=1' : ''));
		}
		else { // order modification
			if (\Notrinos\Core\OrderChange::isForeign($cart))
				return;
			$approval = \Notrinos\Core\OrderChange::send($cart, array('cart' => 'PO'));
			if ($approval !== false && $approval['status'] !== 'auto_approved')
				return;
			$order_no = $approval === false ? update_po($cart) : $approval['trans_no'];
			if (!$order_no)
				return;
			unset($_SESSION['PO']);
			meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$order_no.'&Updated=1');	
		}
	}
}

//---------------------------------------------------------------------------------------------------

if (isset($_POST['update'])) {
	copy_to_cart();
	$Ajax->activate('items_table');
}

$id = find_submit('Delete');
if ($id != -1)
	handle_delete_item($id);

if (isset($_POST['Commit']))
	handle_commit_order();

if (isset($_POST['LoadFromAgreement']) && $_SESSION['PO']->trans_type == ST_PURCHORDER && $_SESSION['PO']->order_no == 0) {
	$agreement_id = (int)get_post('agreement_id');
	if ($agreement_id <= 0) {
		display_error(_('Select an active purchase agreement first.'));
	} elseif (load_purchase_order_from_agreement($_SESSION['PO'], $agreement_id)) {
		copy_from_cart();
		display_notification(_('Agreement lines have been loaded into the purchase order.'));
	} else {
		display_error(_('The selected purchase agreement has no outstanding lines available for ordering.'));
	}
}

if (isset($_POST['UpdateLine']))
	handle_update_item();

if (isset($_POST['EnterLine']))
	handle_add_new_item();

if (isset($_POST['CancelOrder'])) 
	handle_cancel_po();

if (isset($_POST['CancelUpdate']))
	unset_form_variables();

if (isset($_POST['CancelUpdate']) || isset($_POST['UpdateLine']))
	line_start_focus();

//---------------------------------------------------------------------------------------------------

start_form();

display_po_header($_SESSION['PO']);
hidden('requisition_id', isset($_SESSION['PO']->requisition_id) ? (int)$_SESSION['PO']->requisition_id : 0);
hidden('rfq_id', isset($_SESSION['PO']->rfq_id) ? (int)$_SESSION['PO']->rfq_id : 0);
echo '<br>';

display_po_items($_SESSION['PO']);

start_table(TABLESTYLE2);


if ($_SESSION['PO']->trans_type == ST_SUPPINVOICE)
	cash_accounts_list_row(_('Payment:'), 'cash_account', null, false, _('Delayed'));

textarea_row(_('Memo:'), 'Comments', null, 70, 4);

end_table(1);

// DIM-BUD-003: advisory budget availability of the order being entered (never blocks).
$Ajax->activate('budget_availability');
div_start('budget_availability');
if ($_SESSION['PO']->trans_type == ST_PURCHORDER)
	dimension_availability_show('cart', $_SESSION['PO']);
div_end();

div_start('controls', 'items_table');
$process_txt = _('Place Order');
$update_txt = _('Update Order');
$cancel_txt = _('Cancel Order');
if ($_SESSION['PO']->trans_type == ST_SUPPRECEIVE) {
	$process_txt = _('Process GRN');
	$update_txt = _('Update GRN');
	$cancel_txt = _('Cancel GRN');
}	
elseif ($_SESSION['PO']->trans_type == ST_SUPPINVOICE) {
	$process_txt = _('Process Invoice');
	$update_txt = _('Update Invoice');
	$cancel_txt = _('Cancel Invoice');
}	
if ($_SESSION['PO']->order_has_items()) {
	if ($_SESSION['PO']->order_no)
		submit_center_first('Commit', $update_txt, '', 'default');
	else
		submit_center_first('Commit', $process_txt, '', 'default');
	submit_center_last('CancelOrder', $cancel_txt); 	
}
else
	submit_center('CancelOrder', $cancel_txt, true, false, 'cancel');

div_end();

end_form();
end_page();
