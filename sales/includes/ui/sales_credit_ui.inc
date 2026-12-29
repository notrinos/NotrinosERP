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
// DIM-NAM-003: the company name of each tracking category (also when this file is loaded without a page).
include_once(dirname(dirname(dirname(dirname(__FILE__)))).'/includes/tracking/tracking_axis_label.inc');
include_once($path_to_root.'/includes/ui.inc');

function display_credit_header(&$order) {
	global $Ajax, $Refs;

	start_outer_table(TABLESTYLE2, "data-order-header='1'");
	table_section(1);

	$customer_error = '';
	$change_prices = 0;

	if (!isset($_POST['customer_id']) && (get_global_customer() != ALL_TEXT))
		$_POST['customer_id'] = get_global_customer();

	customer_list_row(_('Customer:'), 'customer_id', null, false, true, false, true);

	if ($order->customer_id != $_POST['customer_id'] /*|| $order->sales_type != $_POST['sales_type_id']*/)
		// customer has changed
		$Ajax->activate('branch_id');

	customer_branches_list_row(_('Branch:'), $_POST['customer_id'], 'branch_id', null, false, true, true, true);

	if (($order->customer_id != $_POST['customer_id']) || ($order->Branch != $_POST['branch_id'])) {

		$old_order = (PHP_VERSION<5) ? $order : clone $order;
		$customer_error = get_customer_details_to_order($order, $_POST['customer_id'], $_POST['branch_id']);

		$_POST['Location'] = $order->Location;
		$_POST['deliver_to'] = $order->deliver_to;
		$_POST['delivery_address'] = $order->delivery_address;
		$_POST['phone'] = $order->phone;
		$Ajax->activate('Location');
		$Ajax->activate('deliver_to');
		$Ajax->activate('phone');
		$Ajax->activate('delivery_address');
		// change prices if necessary
		// what about discount in template case?
		if ($old_order->customer_currency != $order->customer_currency)
			$change_prices = 1;
		
		if ($old_order->sales_type != $order->sales_type) {
			$_POST['sales_type_id'] = $order->sales_type;
			$Ajax->activate('sales_type_id');
			$change_prices = 1;
		}
		if ($old_order->dimension_id != $order->dimension_id) {
			$_POST['dimension_id'] = $order->dimension_id;
			$Ajax->activate('dimension_id');
		}
		if ($old_order->dimension2_id != $order->dimension2_id) {
			$_POST['dimension2_id'] = $order->dimension2_id;
			$Ajax->activate('dimension2_id');
		}
		unset($old_order);
	}
	set_global_customer($_POST['customer_id']);

	if (!isset($_POST['ref']))
		$_POST['ref'] = $Refs->get_next(ST_CUSTCREDIT, null, array('customer' => get_post('customer_id'), 'branch' => get_post('branch_id'), 'date' => get_post('OrderDate')));
	if ($order->trans_no==0)
		ref_row(_('Reference').':', 'ref', _('Reference number unique for this document type'), null, '', $order->trans_type, array('date'=> @$_POST['OrderDate']));
	else
		label_row(_('Reference').':', $order->reference);

	if (!is_company_currency($order->customer_currency)) {
		label_row(_('Customer Currency:'), $order->customer_currency);
		exchange_rate_display(get_company_currency(), $order->customer_currency, $_POST['OrderDate']);
	}

	customer_credit_row($_POST['customer_id'], $order->credit);

	table_section(2);

	label_row(_('Customer Discount:'), ($order->default_discount * 100).'%');

	if (!isset($_POST['sales_type_id']))
		$_POST['sales_type_id'] = $order->sales_type;
	sales_types_list_row(_('Sales Type'), 'sales_type_id', $_POST['sales_type_id'], true);
	
	if ($order->sales_type != $_POST['sales_type_id']) {
		$myrow = sales_types_entity::find($_POST['sales_type_id']);
		$order->set_sales_type($myrow['id'], $myrow['sales_type'],
		$myrow['tax_included'], $myrow['factor']);
		$Ajax->activate('sales_type_id');
		$change_prices = 1;
	}

	shippers_list_row(_('Shipping Company:'), 'ShipperID', $order->ship_via);

	if (!isset($_POST['OrderDate']) || $_POST['OrderDate'] == '')
		$_POST['OrderDate'] = $order->document_date;

	date_row(_('Date:'), 'OrderDate', '', $order->trans_no==0, 0, 0, 0, null, true);
	if (isset($_POST['_OrderDate_changed'])) {
		if (!is_company_currency($order->customer_currency) && (get_base_sales_type()>0))
			$change_prices = 1;
		
		$Ajax->activate('_ex_rate');
	}
	// added dimensions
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

	if ($change_prices != 0) {
		foreach ($order->line_items as $line_no=>$item) {
			$line = &$order->line_items[$line_no];
			$line->price = get_price($line->stock_id, $order->customer_currency, $order->sales_type, $order->price_factor, get_post('OrderDate'));
		}
		$Ajax->activate('items_table');
	}

	return $customer_error;
}

//---------------------------------------------------------------------------------

function display_credit_items($title, &$order) {
	global $path_to_root;

	display_heading($title);
	div_start('items_table');
	start_table(TABLESTYLE, "width='90%'");
	$th = array(_('Item Code'), _('Item Description'), _('Quantity'), _('Unit'), _('Price'), _('Discount %'), _('Total'),'');

	if (count($order->line_items)) $th[]= '';

	table_header($th);

	$subtotal = 0;
	$k = 0;

	$id = find_submit('Edit');

	foreach ($order->get_items() as $line_no=>$line) {
		$line_total =	round($line->qty_dispatched * $line->price * (1 - $line->discount_percent),
		user_price_dec());

		if ( $id != $line_no) {
			alt_table_row_color($k);

			label_cell("<a target='_blank' href='$path_to_root/inventory/inquiry/stock_status.php?stock_id=" . $line->stock_id . "'>$line->stock_id</a>");
			label_cell($line->item_description, 'nowrap');
			qty_cell($line->qty_dispatched, false, get_qty_dec($line->stock_id));
			label_cell($line->units);
			amount_cell($line->price);

			percent_cell($line->discount_percent * 100);
			amount_cell($line_total);

			edit_button_cell('Edit'.$line_no, _('Edit'), _('Edit document line'));
			delete_button_cell('Delete'.$line_no, _('Delete'), _('Remove line from document'));

			end_row();

			// --- Serial/Batch return panels for credit notes ---
			if (function_exists('get_item_tracking_mode') && isset($_POST['CreditType']) && $_POST['CreditType'] == 'Return') {
				$tracking_mode = get_item_tracking_mode($line->stock_id);
				if ($tracking_mode !== 'none') {
					$colspan_credit = count($th);

					if (function_exists('item_has_serial_tracking') && item_has_serial_tracking($line->stock_id)) {
						echo '<tr><td colspan="'.$colspan_credit.'" style="padding:4px 8px 8px 24px; border-left:3px solid #67c23a; background:#f0f9eb;">';
						echo '<b style="color:#67c23a;"><i class="fa fa-barcode"></i> '._('Serial Numbers to Return').'</b>';
						echo ' <small style="color:#888;">('._('Enter serial numbers being returned — one per line or comma-separated').')</small><br>';

						// Show delivered serials for this customer+item
						$cust_id = isset($order->customer_id) ? (int)$order->customer_id : 0;
						if ($cust_id > 0) {
							$del_sql = "SELECT serial_no FROM " . TB_PREF . "serial_numbers "
								. "WHERE stock_id = " . db_escape($line->stock_id)
								. " AND customer_id = " . (int)$cust_id
								. " AND status = 'delivered' ORDER BY serial_no";
							$del_result = db_query($del_sql, 'could not get delivered serials');
							$del_serials = array();
							while ($dr = db_fetch($del_result)) {
								$del_serials[] = htmlspecialchars($dr['serial_no']);
							}
							if (!empty($del_serials)) {
								echo '<div style="margin:4px 0;padding:4px 8px;background:#e8f4e8;border:1px solid #c3e6c3;border-radius:3px;font-size:11px;">';
								echo '<b>'._('Delivered to customer:').'</b> ' . implode(', ', $del_serials);
								echo '</div>';
							}
						}

						$rows_cr = min(max(2, (int)$line->qty_dispatched), 10);
						echo '<textarea name="credit_serial_'.$line_no.'" id="credit_serial_'.$line_no.'" rows="'.$rows_cr.'" cols="40" style="width:350px;margin-top:4px;font-family:monospace;">';
						echo htmlspecialchars(get_post('credit_serial_'.$line_no));
						echo '</textarea>';
						echo '</td></tr>';
					}

					if (function_exists('item_has_batch_tracking') && item_has_batch_tracking($line->stock_id)) {
						echo '<tr><td colspan="'.$colspan_credit.'" style="padding:4px 8px 8px 24px; border-left:3px solid #e6a23c; background:#fdf6ec;">';
						echo '<b style="color:#e6a23c;"><i class="fa fa-cubes"></i> '._('Batch / Lot Return').'</b>';
						echo ' <small style="color:#888;">('._('Format: batch_id:qty per line').')</small><br>';
						echo '<textarea name="credit_batch_'.$line_no.'" id="credit_batch_'.$line_no.'" rows="2" cols="40" style="width:350px;margin-top:4px;font-family:monospace;">';
						echo htmlspecialchars(get_post('credit_batch_'.$line_no));
						echo '</textarea>';
						echo '</td></tr>';
					}
				}
			}
			// --- End serial/batch return panels ---
		}
		else
			credit_edit_item_controls($order, $k, $line_no);
		$subtotal += $line_total;
	}

	if ($id==-1)
		credit_edit_item_controls($order, $k);

	$colspan = 6;
	$display_sub_total = price_format($subtotal);
	label_row(_('Sub-total'), $display_sub_total, "colspan=$colspan align=right", "align=right", 2);

	if (!isset($_POST['ChargeFreightCost']) OR ($_POST['ChargeFreightCost'] == ''))
		$_POST['ChargeFreightCost'] = 0;
	start_row();
	label_cell(_('Shipping'), "colspan=$colspan align=right");
	small_amount_cells(null, 'ChargeFreightCost', price_format(get_post('ChargeFreightCost',0)));
	label_cell('', 'colspan=2');
	end_row();

	$taxes = $order->get_taxes($_POST['ChargeFreightCost']);
	$tax_total = display_edit_tax_items($taxes, $colspan, $order->tax_included, 2);
	$display_total = price_format(($subtotal + input_num('ChargeFreightCost') + $tax_total));

	label_row(_('Credit Note Total'), $display_total, "colspan=$colspan align=right","class='amount'", 2);

	end_table();
	div_end();
}

//---------------------------------------------------------------------------------

function credit_edit_item_controls(&$order, $rowcounter, $line_no=-1) {
	global $Ajax;
	alt_table_row_color($rowcounter);
	$id = find_submit('Edit');

	if ($line_no!=-1 && $line_no == $id) {
		$_POST['stock_id'] = $order->line_items[$id]->stock_id;
		$dec = get_qty_dec($_POST['stock_id']);
		$_POST['qty'] = qty_format($order->line_items[$id]->qty_dispatched, $_POST['stock_id'], $dec);
		$_POST['price'] = price_format($order->line_items[$id]->price);
		$_POST['Disc'] = percent_format(($order->line_items[$id]->discount_percent)*100);
		$units = $order->line_items[$id]->units;
		hidden('stock_id', $_POST['stock_id']);
		label_cell($_POST['stock_id']);
		label_cell($order->line_items[$id]->item_description, 'nowrap');
		$Ajax->activate('items_table');
	}
	else {
		echo stock_items_list('stock_id', null, false, true, array('cells' => true));
		if (list_updated('stock_id')) {
			$Ajax->activate('price');
			$Ajax->activate('qty');
			$Ajax->activate('units');
			$Ajax->activate('line_total');
		}
		$item_info = get_item_edit_info($_POST['stock_id']);

		$dec = !$item_info ? 0 :  $item_info['decimals'];
		$_POST['qty'] = number_format2(0, $dec);
		$units = !$item_info ? '' : $item_info["units"];
		$price = get_price($_POST['stock_id'], $order->customer_currency, $order->sales_type, $order->price_factor, get_post('OrderDate'));
		$_POST['price'] = price_format($price);
		
		// default to the customer's discount %
		$_POST['Disc'] = percent_format($order->default_discount * 100);
	}

	qty_cells(null, 'qty', $_POST['qty'], null, null, $dec, _('Quantity'), \Notrinos\Inventory\WholeUnits::limited($_POST['stock_id']));

	label_cell($units, '', 'units');
	amount_cells(null, 'price');
	small_amount_cells(null, 'Disc', percent_format($_POST['Disc']), null, null, user_percent_dec());

	amount_cell(input_num('qty') * input_num('price') * (1 - input_num('Disc')/100), false, '', 'line_total');

	if ($id!=-1) {
		button_cell('UpdateItem', _('Update'), _('Confirm changes'), ICON_UPDATE);
		button_cell('CancelItemChanges', _('Cancel'), _('Cancel changes'), ICON_CANCEL);
		hidden('line_no', $line_no);
		set_focus('qty');
	}
	else
		submit_cells('AddItem', _('Add Item'), 'colspan=2', _('Add new item to document'), true);

	end_row();
}

//---------------------------------------------------------------------------------

/** Restore the posting choice only on opening an edit, before line and option controls render. */
function restore_sales_credit_options($number) {
	$options = sales_credit_saved_options($number);
	if ($options) {
		list($_POST['CreditType'], $_POST['WriteOffGLCode']) = $options;
		if ($options[0] === 'WriteOff' && $options[1] === '')
			display_warning(_('No return movement was found. Select the original write-off account before saving.'));
	}
}

/** Validate both credit entry forms and ignore stale write-off inputs on a return. */
function sales_credit_options_valid() {
	$type = get_post('CreditType');
	if ($type === 'Return') {
		$_POST['WriteOffGLCode'] = 0;
		return true;
	}
	if ($type === 'WriteOff' && sales_credit_write_off_account_valid(get_post('WriteOffGLCode')))
		return true;
	display_error(_('Choose a credit type and select an active non-bank account for a write-off.'));
	set_focus('WriteOffGLCode');
	return false;
}

/**
 * Submit a new customer credit note for approval when a rule covers it. The page ends when the credit note waits.
 *
 * @param object $credit Credit note
 * @param string $write_off_account Account of a write-off, 0 when the goods come back
 * @return array|false Result of the submission, or false when the credit note is posted at once
 */
function customer_credit_approval($credit, $write_off_account) {
	global $path_to_root;
	include_once($path_to_root.'/includes/approval/ui/approval_ui.inc');

	$data = \Notrinos\Core\EntryDocuments::customerCredit($credit, $write_off_account);
	return approval_check_before_save(ST_CUSTCREDIT, $data, \Notrinos\Core\EntryDocuments::customerCreditAmount($data), array(
		'summary' => sprintf(_('Credit Note to %s'), $credit->customer_name),
		'date' => $credit->document_date,
		'currency' => $credit->customer_currency,
		'person_type' => PT_CUSTOMER,
		'person_id' => $credit->customer_id,
		'once' => true,
	));
}

function credit_options_controls($credit) {
	global $Ajax;
	br();

	if (isset($_POST['_CreditType_update']))
		$Ajax->activate('options');

	div_start('options');
	start_table(TABLESTYLE2);

	credit_type_list_row(_('Credit Note Type'), 'CreditType', null, true);

	//if the credit note is a return of goods then need to know which location to receive them into
	if ($_POST['CreditType'] == 'Return') {
		if (!isset($_POST['Location']))
			$_POST['Location'] = $credit->Location;
		locations_list_row(_('Items Returned to Location'), 'Location', $_POST['Location']);
	}
	else // the goods are to be written off to somewhere
		gl_all_accounts_list_row(_('Write off the cost of the items to'), 'WriteOffGLCode', null, true, false, _('-- Select an account --'));

	textarea_row(_('Memo'), 'CreditText', null, 51, 3);
	end_table();
	div_end();
}
