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
include_once($path_to_root.'/sales/includes/cart_class.inc');

$serial_batch_db_path = $path_to_root . '/inventory/includes/db/serial_batch_db.inc';
if (file_exists($serial_batch_db_path))
	include_once($serial_batch_db_path);

/**
 * Quote the item in the customer's currency at the selected quantity.
 * Keep kit distribution and the standard fallback independent of the rule.
 * The date is the one on the form, unless another day is given.
 */
function sales_entry_unit_price($order, $stock_id, $quantity, $date = null)
{
	$date = $date ?? get_post('OrderDate', $order->document_date);
	if ($order->customer_id > 0 && $stock_id !== '' && get_company_pref('use_advanced_pricelists')) {
		$quote = compute_pricelist_price($stock_id, $quantity, $order->customer_id,
			$order->Branch, $order->sales_type, $order->customer_currency, $date);
		if ($quote['source'] === 'pricelist')
			return round2($quote['price'], user_price_dec());
	}
	return get_kit_price($stock_id, $order->customer_currency, $order->sales_type, $order->price_factor, $date);
}

/**
 * Price the lines for a new order date. A price that differs from the list on the earlier date was typed or agreed, and stays.
 *
 * @param object $order Open document, still with its earlier date
 * @return void
 */
function sales_entry_follow_date($order)
{
	$new_date = get_post('OrderDate');
	if (!is_date($new_date))
		return;
	foreach ($order->line_items as $line)
		if (round2($line->price, user_price_dec()) == round2(sales_entry_unit_price($order, $line->stock_id, $line->quantity, $order->document_date), user_price_dec()))
			$line->price = sales_entry_unit_price($order, $line->stock_id, $line->quantity, $new_date);
	$order->document_date = $new_date;
}

function add_to_order(&$order, $new_item, $new_item_qty, $price, $discount, $description='') {
	// calculate item price to sum of kit element prices factor for value distribution over all exploded kit items
	$std_price = get_kit_price($new_item, $order->customer_currency, $order->sales_type, $order->price_factor, get_post('OrderDate'), true);

	$price_factor = $std_price == 0 ? 0 : $price/$std_price;

	$kit = get_item_kit($new_item);
	$item_num = db_num_rows($kit);

	while($item = db_fetch($kit)) {
		$std_price = get_kit_price($item['stock_id'], $order->customer_currency, $order->sales_type, $order->price_factor, get_post('OrderDate'), true);

		// rounding differences are included in last price item in kit
		$item_num--;
		if ($item_num) {
			$price -= $item['quantity']*$std_price*$price_factor;
			$item_price = $std_price*$price_factor;
		}
		else {
			if ($item['quantity']) 
				$price = $price/$item['quantity'];
			$item_price = $price;
		}
		$item_price = round($item_price, user_price_dec());

		if (!$item['is_foreign'] && $item['item_code'] != $item['stock_id']) {	// this is sales kit - recurse
			add_to_order($order, $item['stock_id'], $new_item_qty*$item['quantity'], $item_price, $discount);
		}
		else {	// stock item record eventually with foreign code

			// check duplicate stock item
			foreach ($order->line_items as $order_item) {
				if (strcasecmp($order_item->stock_id, $item['stock_id']) == 0) {
					display_warning(_('For Part :').$item['stock_id'].' '._('This item is already on this document. You have been warned.'));
					break;
				}
			}
			$order->add_to_cart(count($order->line_items), $item['stock_id'], $new_item_qty*$item['quantity'], $item_price, $discount, 0, 0, $description);
		}
	}
}

//---------------------------------------------------------------------------------

function get_customer_details_to_order(&$order, $customer_id, $branch_id, $customer = null) {
	global $SysPrefs;
	
	$ret_error = '';

	$myrow = $customer ?? get_customer_to_order($customer_id);

	if ($myrow['dissallow_invoices'] == 1)
		$ret_error = _('The selected customer account is currently on hold. Please contact the credit control personnel to discuss.');

	$deliver = $myrow['address']; // in case no branch address use company address

	$order->set_customer($customer_id, $myrow['name'], $myrow['curr_code'], $myrow['discount'], $myrow['payment_terms'], $myrow['pymt_discount']);

	// the sales type determines the price list to be used by default
	$order->set_sales_type($myrow['salestype'], $myrow['sales_type'], $myrow['tax_included'], $myrow['factor']);

	$order->credit = $myrow['cur_credit'];

	$order->dimension_id = $myrow['dimension_id'];
	$order->dimension2_id = $myrow['dimension2_id'];
	if (in_array($order->trans_type, array(ST_SALESORDER, ST_SALESQUOTE), true)
		&& $order->classification_intents === null) {
		$order->classification_intents = array(
			1 => dimension_resolution_inherit('customer_default')['intent'],
			2 => dimension_resolution_inherit('customer_default')['intent']);
	}
	$result = get_branch_to_order($customer_id, $branch_id);

	if (db_num_rows($result) == 0)
		return _('The selected customer and branch are not valid, or the customer does not have any branches.');

	$myrow = db_fetch($result);

	$order->salesman = $myrow['salesman'];

	// FIX - implement editable contact selector in sales order 
	$contact = get_branch_contacts($branch_id, 'order', $customer_id);
	$order->set_branch($branch_id, $myrow['tax_group_id'], $myrow['tax_group_name'], @$contact['phone'], @$contact['email']);
	$address = trim($myrow['br_post_address']) != '' ? $myrow['br_post_address'] : (trim($myrow['br_address']) != '' ? $myrow['br_address']:$deliver);
	$order->set_delivery($myrow['default_ship_via'], $myrow['br_name'], $address);

	if ($order->trans_type == ST_SALESINVOICE)
		$order->due_date = get_invoice_duedate($order->payment, $order->document_date);
	elseif ($order->trans_type == ST_SALESORDER)
		$order->due_date = add_days($order->document_date, $SysPrefs->default_delivery_required_by());
	elseif ($order->trans_type == ST_SALESQUOTE)
		$order->due_date = add_days($order->document_date, $SysPrefs->default_quote_valid_days());

	if($order->payment_terms['cash_sale'])
		$order->set_location($order->pos['pos_location'], $order->pos['location_name']);
	else
		$order->set_location($myrow['default_location'], $myrow['location_name']);

	return $ret_error;
}

/**
 * Render serial/batch tracking input panels for direct delivery rows.
 *
 * This is used by direct delivery shortcut flow in sales_order_entry.php
 * and posts keys consumed by process_delivery_tracking_and_wms():
 * - delivery_serial_{line_no}
 * - delivery_batch_{line_no}
 *
 * @param int   $line_no     Delivery line number
 * @param mixed $stock_item  Cart line item object
 * @param int   $column_span Number of table columns to span
 *
 * @return void
 */
function display_direct_delivery_tracking_inputs($line_no, $stock_item, $column_span) {
	if (!function_exists('item_has_serial_tracking') || !function_exists('item_has_batch_tracking'))
		return;

	$has_serial_tracking = item_has_serial_tracking($stock_item->stock_id);
	$has_batch_tracking = item_has_batch_tracking($stock_item->stock_id);

	if (!$has_serial_tracking && !$has_batch_tracking)
		return;

	if ($has_serial_tracking) {
		$serial_input_name = 'delivery_serial_' . $line_no;
		$serial_input_value = get_post($serial_input_name);
		$serial_rows = min(max(2, (int)$stock_item->qty_dispatched), 10);

		echo '<tr>';
		echo '<td></td>';
		echo '<td colspan="' . max(1, (int)$column_span - 1) . '" style="padding:4px 8px 8px 24px; border-left:3px solid #67c23a; background:#f0f9eb;">';
		echo '<b style="color:#67c23a;"><i class="fa fa-barcode"></i> ' . _('Serial Numbers to Deliver') . '</b>';
		echo ' <small style="color:#888;">(' . _('One per line or comma-separated') . ')</small><br>';
		echo '<textarea name="' . $serial_input_name . '" id="' . $serial_input_name . '" rows="' . $serial_rows . '" cols="40" style="width:350px;margin-top:4px;font-family:monospace;">';
		echo htmlspecialchars($serial_input_value, ENT_QUOTES);
		echo '</textarea>';
		echo '</td></tr>';
	}

	if ($has_batch_tracking) {
		$batch_input_name = 'delivery_batch_' . $line_no;
		$batch_input_value = get_post($batch_input_name);

		echo '<tr>';
		echo '<td></td>';
		echo '<td colspan="' . max(1, (int)$column_span - 1) . '" style="padding:4px 8px 8px 24px; border-left:3px solid #e6a23c; background:#fdf6ec;">';
		echo '<b style="color:#e6a23c;"><i class="fa fa-cubes"></i> ' . _('Batch / Lot Allocation') . '</b>';
		echo ' <small style="color:#888;">(' . _('Format: batch_id:qty per line') . ')</small><br>';
		echo '<textarea name="' . $batch_input_name . '" id="' . $batch_input_name . '" rows="2" cols="40" style="width:350px;margin-top:4px;font-family:monospace;">';
		echo htmlspecialchars($batch_input_value, ENT_QUOTES);
		echo '</textarea>';
		\Notrinos\Inventory\LaterLotRight::showTickBox();
		echo '</td></tr>';
	}
}

//---------------------------------------------------------------------------------

function display_order_summary($title, &$order, $editable_items=false) {

	display_heading($title);

	div_start('items_table');
	if ($order->point_of_sale) {
		start_table(TABLESTYLE2);
		start_row();
		text_cells(_('Scan or enter item code:'), 'checkout_scan', '', 26, 50);
		submit_cells('ScanItem', _('Add Scanned Item'), '', '', true);
		end_row();
		end_table(1);
	}
	start_table(TABLESTYLE);

	$th = array(_('Item Code'), _('Item Description'), _('Quantity'), _('Delivered'), _('Unit'), $order->tax_included ? _('Price after Tax') : _('Price before Tax'), _('Discount %'), _('Total'), '');

	if ($order->trans_no == 0)
		unset($th[3]);

	if (count($order->line_items))
		$th[] = '';

	table_header($th);

	$total = 0;
	$k = 0;  //row colour counter

	$id = find_submit('Edit');

	if ($id == -1 && $editable_items)
		sales_order_item_controls($order, $k);
	else {
		start_row();
		label_cell('&nbsp;', "colspan=".count($th));
		end_row();
	}

	$low_stock = $order->check_qoh($_POST['OrderDate'], $_POST['Location']);
	foreach ($order->get_items() as $line_no=>$stock_item) {

		$line_total = round($stock_item->qty_dispatched * $stock_item->price * (1 - $stock_item->discount_percent), user_price_dec());
		$qoh_msg = '';

		if (!$editable_items || $id != $line_no) {
			if (in_array($stock_item->stock_id, $low_stock))
				start_row("class='stockmankobg'");	// notice low stock status
			else 
				alt_table_row_color($k);

			view_stock_status_cell($stock_item->stock_id);

			label_cell($stock_item->item_description );
			$dec = get_qty_dec($stock_item->stock_id);
			qty_cell($stock_item->qty_dispatched, false, $dec);

			if ($order->trans_no!=0)
				qty_cell($stock_item->qty_done, false, $dec);

			label_cell($stock_item->units);
			amount_cell($stock_item->price);

			percent_cell($stock_item->discount_percent * 100);
			amount_cell($line_total);

			if ($editable_items) {
				edit_button_cell('Edit'.$line_no, _('Edit'), _('Edit document line'));
				delete_button_cell('Delete'.$line_no, _('Delete'), _('Remove line from document'));
			}
			end_row();
		}
		else
			sales_order_item_controls($order, $k,  $line_no);

		if ($order->trans_type == ST_CUSTDELIVERY || $order->trans_type == ST_SALESINVOICE) {
			display_direct_delivery_tracking_inputs($line_no, $stock_item, count($th));
			echo \Notrinos\Warehouse\ExpiredStock::row($line_no, $stock_item->stock_id, $_POST['Location'], count($th));
			echo \Notrinos\Inventory\DeviceRegister::row($stock_item->stock_id, count($th));
		}

		$total += $line_total;
	}

	$colspan = 6;
	if ($order->trans_no != 0)
		++$colspan;
	if ($order->point_of_sale)
		hidden('freight_cost', price_format(0));
	else {
		start_row();
		label_cell(_('Shipping Charge'), "colspan=$colspan align=right");
		small_amount_cells(null, 'freight_cost', price_format(get_post('freight_cost', 0)));
		label_cell('', 'colspan=2');
		end_row();
	}
	$display_sub_total = price_format($total + input_num('freight_cost'));
	label_row(_('Sub-total'), $display_sub_total, "colspan=$colspan align=right","align=right", 2);
	$taxes = $order->get_taxes(input_num('freight_cost'));
	$tax_total = display_edit_tax_items($taxes, $colspan, $order->tax_included, 2);
	$discount_total = 0;
	if (method_exists($order, 'get_items_total_discount'))
		$discount_total = $order->get_items_total_discount();
	if ($discount_total > 0)
		label_row(_('Promotions Discount'), price_format(-$discount_total), "colspan=$colspan align=right", "align=right", 2);

	$display_total = price_format(($total + input_num('freight_cost') + $tax_total - $discount_total));

	start_row();
	label_cells(_('Amount Total'), $display_total, "colspan=$colspan align=right","align=right");
	submit_cells('update', _('Update'), "colspan=2 align='center'", _('Refresh'), true);
	end_row();

	end_table(1);
	if ($low_stock)
		display_note(_('Marked items have insufficient quantities in stock as on day of delivery.'), 0, 1, "class='stockmankofg'");

	div_end();
}

// ------------------------------------------------------------------------------

function display_order_header(&$order, $editable, $date_text) {
	global $Ajax, $SysPrefs;

	start_outer_table(TABLESTYLE2, "data-order-header='1'");

	table_section(1);
	
	$customer_error = '';
	$change_prices = 0;

	if (isset($order) && !$editable) {
		label_row(null, $order->customer_name.' - '.$order->deliver_to);
		hidden('customer_id', $order->customer_id);
		hidden('branch_id', $order->Branch);
		hidden('sales_type', $order->sales_type);
		hidden('salesman_code', $order->salesman);
		if ($order->trans_type != ST_SALESORDER && $order->trans_type != ST_SALESQUOTE) {
			hidden('dimension_id', $order->dimension_id);
			hidden('dimension2_id', $order->dimension2_id);
		} else {
			label_row(dimension_category_policy_label(1).':',
				$order->dimension_id ? get_dimension_string($order->dimension_id) :
				($order->classification_lineage_state === 'legacy_unspecified'
					? _('Legacy — intent unavailable') : _('Inherited / unassigned')));
			label_row(dimension_category_policy_label(2).':',
				$order->dimension2_id ? get_dimension_string($order->dimension2_id) :
				($order->classification_lineage_state === 'legacy_unspecified'
					? _('Legacy — intent unavailable') : _('Inherited / unassigned')));
		}
	}
	else {
		customer_list_row(_('Customer:'), 'customer_id', null, false, true, false, true);

		if ($order->customer_id != get_post('customer_id', -1)) // customer has changed
			$Ajax->activate('branch_id');

		customer_branches_list_row(_('Branch:'), $_POST['customer_id'], 'branch_id', null, false, true, true, true);

		// A listed customer may be missing the credit status or price list required by the order.
		$has_branch = get_post('branch_id', '') != '';
		$customer = $has_branch ? get_customer_to_order($_POST['customer_id']) : false;
		if ($has_branch && !$customer) {
			end_outer_table(1);
			return _('Check the credit status and price list for the selected customer before entering an order.');
		}

		if( ($order->customer_id != get_post('customer_id', -1)) || ($order->Branch != get_post('branch_id', -1)) || list_updated('customer_id')) {

			if (!$has_branch) {
				// ignore errors on customer search box call
				if ($_POST['customer_id'] == '')
					$customer_error = _('No customer found for entered text.');
				else
					$customer_error = _('The selected customer does not have any branches. Please create at least one branch.');
				unset($_POST['branch_id']);
				$order->Branch = 0;
			} 
			else {
				$old_order = (PHP_VERSION < 5) ? $order : clone $order;

				$customer_error = get_customer_details_to_order($order, $_POST['customer_id'], $_POST['branch_id'], $customer);
				$_POST['Location'] = $order->Location;
				$_POST['deliver_to'] = $order->deliver_to;
				$_POST['delivery_address'] = $order->delivery_address;
				$_POST['phone'] = $order->phone;
				$_POST['delivery_date'] = $order->due_date;

				if (!in_array($order->trans_type, array(ST_SALESQUOTE, ST_SALESORDER)) && ($order->pos['cash_sale'] != $order->pos['credit_sale']) && (($order->payment_terms['cash_sale'] && !$order->pos['cash_sale']) || (!$order->payment_terms['cash_sale'] && !$order->pos['credit_sale']))) {
					// force payment terms refresh if terms are editable
					// and pos have no permitions for terms selected in customer record.
					// Terms are set to first terms in allowed category below.
					display_warning(sprintf(_("Customer's payment terms '%s' cannot be selected on this POS"), $order->payment_terms['terms']));
					$order->payment = '';
				}
				elseif (get_post('payment') !== $order->payment) {
					$_POST['payment'] = $order->payment;
					$Ajax->activate('delivery');
					$Ajax->activate('payment');
				}
				else {
					if ($order->trans_type == ST_SALESINVOICE) {
						$_POST['delivery_date'] = $order->due_date;
						$Ajax->activate('delivery_date');
					}
					$Ajax->activate('Location');
					$Ajax->activate('deliver_to');
					$Ajax->activate('phone');
					$Ajax->activate('delivery_address');
				}
				// change prices if necessary
				// what about discount in template case?
				if ($old_order->customer_currency != $order->customer_currency
					|| (get_company_pref('use_advanced_pricelists') && ($old_order->customer_id != $order->customer_id || $old_order->Branch != $order->Branch)))
					$change_prices = 1;
				
				if ($old_order->sales_type != $order->sales_type) {
					$_POST['sales_type'] = $order->sales_type;
					$Ajax->activate('sales_type');
					$change_prices = 1;
				}
				if($old_order->salesman != $order->salesman) {
					$_POST['salesman_code'] = $order->salesman;
					$Ajax->activate('salesman_code');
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
		} // changed branch
		elseif ($customer && $customer['dissallow_invoices'] == 1)
			$customer_error = _('The selected customer account is currently on hold. Please contact the credit control personnel to discuss.');
	}

	ref_row(_('Reference').':', 'ref', _('Reference number unique for this document type'), null, '', $order->trans_type, array('date' => @$_POST['OrderDate']));

	// table_section(2);

	if (!is_company_currency($order->customer_currency) && in_array($order->trans_type, array(ST_SALESINVOICE, ST_CUSTDELIVERY))) {
		label_row(_('Customer Currency:'), $order->customer_currency);
		exchange_rate_display(get_company_currency(), $order->customer_currency, ($editable ? $_POST['OrderDate'] : $order->document_date));
	}

	customer_credit_row($_POST['customer_id'], $order->credit);

	label_row(_('Customer Discount:'), ($order->default_discount * 100).'%');

	table_section(2);
	// table_section(3);
	start_row();
	if (($order->pos['cash_sale'] || $order->pos['credit_sale']) && !$order->is_started()) {
		// editable payment type 
		if (isset($_POST['payment']) && $_POST['payment'] !== $order->payment) {
			$order->payment = get_post('payment');
			$order->payment_terms = payment_terms_entity::find($order->payment);
			$order->due_date = get_invoice_duedate($order->payment, $order->document_date);
			if ($order->payment_terms['cash_sale']) {
				$_POST['Location'] = $order->Location = $order->pos['pos_location'];
				$order->location_name = $order->pos['location_name'];
			}
			$Ajax->activate('items_table');
			$Ajax->activate('delivery');
		}
		$paymcat = !$order->pos['cash_sale'] ? PM_CREDIT : (!$order->pos['credit_sale'] || $order->point_of_sale ? PM_CASH : PM_ANY);
		// all terms are available for SO
		$is_order = in_array($order->trans_type, array(ST_SALESQUOTE, ST_SALESORDER));
		sale_payment_list_cells(_('Payment:'), 'payment', $is_order ? PM_ANY : $paymcat, null, true, $is_order);
	}
	else
		label_cells(_('Payment:'), $order->payment_terms['terms'], "class='label'");
	
	end_row();

	if($editable)
		sales_types_list_row(_('Price List:'), 'sales_type', null, true);
	else
		label_row(_('Price List:'), $order->sales_type_name);
	
	if ($order->sales_type != $_POST['sales_type']) {
		$myrow = sales_types_entity::find($_POST['sales_type']);
		$order->set_sales_type($myrow['id'], $myrow['sales_type'], $myrow['tax_included'], $myrow['factor']);
		$Ajax->activate('sales_type');
		$change_prices = 1;
	}

	sales_persons_list_row(_('Salesman:'), 'salesman_code');

	// table_section(4);

	if ($editable) {
		if (!isset($_POST['OrderDate']) || $_POST['OrderDate'] == '')
			$_POST['OrderDate'] = $order->document_date;

		date_row($date_text, 'OrderDate', _('Date of order receive'), $order->trans_no==0, 0, 0, 0, null, true);
		if (isset($_POST['_OrderDate_changed']) || list_updated('payment')) {
			if ((!is_company_currency($order->customer_currency) && (get_base_sales_type() > 0))
				|| (isset($_POST['_OrderDate_changed']) && get_company_pref('use_advanced_pricelists')))
				$date_prices = true;
			
			$Ajax->activate('_ex_rate');
			if ($order->trans_type == ST_SALESINVOICE)
				$_POST['delivery_date'] = get_invoice_duedate(get_post('payment'), get_post('OrderDate'));
			elseif($order->trans_type == ST_SALESQUOTE)
				$_POST['delivery_date'] = add_days(get_post('OrderDate'), $SysPrefs->default_quote_valid_days());
			else 
				$_POST['delivery_date'] = add_days(get_post('OrderDate'), $SysPrefs->default_delivery_required_by());
			$Ajax->activate('items_table');
			$Ajax->activate('delivery_date');
		}
		if ($order->trans_type != ST_SALESORDER && $order->trans_type != ST_SALESQUOTE) {
			$dim = get_company_pref('use_dimension');
			if ($dim > 0)
				dimensions_list_row(dimension_axis_label_html(1, ':'), 'dimension_id', null, true, ' ', false, 1, false);
			else
				hidden('dimension_id', 0);
			if ($dim > 1)
				dimensions_list_row(dimension_axis_label_html(2, ':'), 'dimension2_id', null, true, ' ', false, 2, false);
			else
				hidden('dimension2_id', 0);
		} else {
			$dim = (int)get_company_pref('use_dimension');
			if ($dim > 0) {
				dimensions_list_row(dimension_category_policy_label(1).':', 'dimension_id',
					$order->dimension_id, true, _('Inherit customer default'), false, 1, false);
				check_row(_('Leave this category explicitly unassigned'),
					'_classification_unassigned_1', sales_classification_carrier_values($order)['unassigned'][1]);
			} else {
				hidden('dimension_id', 0);
			}
			if ($dim > 1) {
				dimensions_list_row(dimension_category_policy_label(2).':', 'dimension2_id',
					$order->dimension2_id, true, _('Inherit customer default'), false, 2, false);
				check_row(_('Leave this category explicitly unassigned'),
					'_classification_unassigned_2', sales_classification_carrier_values($order)['unassigned'][2]);
			} else {
				hidden('dimension2_id', 0);
			}
			if ($order->classification_lineage_state === 'legacy_unspecified')
				display_note(_('This saved document has no durable classification lineage. Review the category selections before saving; no intent will be inferred from current customer or item defaults.'));
		}
	}
	else {
		label_row($date_text, $order->document_date);
		hidden('OrderDate', $order->document_date);
	}

	end_outer_table(1);

	if ($change_prices != 0) {
		foreach ($order->line_items as $line_no=>$item) {
			$line = &$order->line_items[$line_no];
			$line->price = sales_entry_unit_price($order, $line->stock_id, $line->quantity);
		}
		$Ajax->activate('items_table');
	}
	elseif (!empty($date_prices))
		sales_entry_follow_date($order);

	if ($order->point_of_sale) {
		$order->set_location($order->pos['pos_location'], $order->pos['location_name']);
		$_POST['Location'] = $order->Location;
	}
	return $customer_error;
}

//--------------------------------------------------------------------------------

/**
 * Render the explicit line override controls for an order or quotation.
 *
 * A zero selector means inherit the header. The checkbox is the only way to record an explicit
 * blank, so a changed item/customer default can never silently replace that decision.
 *
 * @param object $order Sales cart
 * @param int $line_no Cart line index, or -1 for a new line
 * @param int $column_span Number of table columns covered by this section
 * @return void
 */
function sales_order_line_classification_controls(&$order, $line_no, $column_span) {
	$carrier = $line_no >= 0 && isset($order->line_items[$line_no])
		? $order->line_items[$line_no] : null;
	$values = sales_classification_carrier_values($carrier);
	$dim = (int)get_company_pref('use_dimension');
	if ($dim < 1)
		return;
	start_row();
	label_cell(_('Line tracking'), 'colspan=2');
	echo '<td colspan="'.max(1, (int)$column_span - 2).'">';
	echo '<div style="display:flex;gap:18px;align-items:center;flex-wrap:wrap;">';
	echo '<label>'.htmlspecialchars(dimension_category_policy_label(1), ENT_QUOTES, 'UTF-8').' ';
	echo dimensions_list('line_dimension_id', get_post('line_dimension_id', $values['ids'][1]),
		true, _('Inherit header'), false, false, 1, false).' ';
	echo '<input type="checkbox" name="_line_classification_unassigned_1" value="1"'
		.(get_post('_line_classification_unassigned_1', $values['unassigned'][1]) ? ' checked' : '').'> ';
	echo htmlspecialchars(_('Explicitly unassigned'), ENT_QUOTES, 'UTF-8').'</label>';
	if ($dim > 1) {
		echo '<label>'.htmlspecialchars(dimension_category_policy_label(2), ENT_QUOTES, 'UTF-8').' ';
		echo dimensions_list('line_dimension2_id', get_post('line_dimension2_id', $values['ids'][2]),
			true, _('Inherit header'), false, false, 2, false).' ';
		echo '<input type="checkbox" name="_line_classification_unassigned_2" value="1"'
			.(get_post('_line_classification_unassigned_2', $values['unassigned'][2]) ? ' checked' : '').'> ';
		echo htmlspecialchars(_('Explicitly unassigned'), ENT_QUOTES, 'UTF-8').'</label>';
	}
	echo '</div></td>';
	end_row();
}

/**
 * Put the stored categories of a line into its form, or empty them for the next new line.
 *
 * @param object|null $line Cart line that is opened for editing, or null for a new line
 * @return void
 */
function sales_order_line_classification_post($line) {
	$values = sales_classification_carrier_values($line);
	$_POST['line_dimension_id'] = $values['ids'][1];
	$_POST['line_dimension2_id'] = $values['ids'][2];
	$_POST['_line_classification_unassigned_1'] = $values['unassigned'][1];
	$_POST['_line_classification_unassigned_2'] = $values['unassigned'][2];
}

function sales_order_item_controls(&$order, &$rowcounter, $line_no=-1) {
	global $Ajax;

	alt_table_row_color($rowcounter);

	$id = find_submit('Edit');
	if ($line_no!=-1 && $line_no == $id) { // edit old line
		$_POST['stock_id'] = $order->line_items[$id]->stock_id;
		$dec = get_qty_dec($_POST['stock_id']);
		$_POST['qty'] = number_format2($order->line_items[$id]->qty_dispatched, $dec);
		$_POST['price'] = price_format($order->line_items[$id]->price);
		$_POST['Disc'] = percent_format($order->line_items[$id]->discount_percent*100);
		$units = $order->line_items[$id]->units;
		$_POST['item_description'] = $order->line_items[$id]->item_description;
		sales_order_line_classification_post($order->line_items[$id]);
		hidden('stock_id', $_POST['stock_id']);
		label_cell($_POST['stock_id']);
		if ($order->line_items[$id]->descr_editable)
			text_cells(null,'item_description', null, 45, 50);
		else {
			hidden('item_description', $_POST['item_description']);
			label_cell($_POST['item_description']);
		}
		$Ajax->activate('items_table');
	}
	else { // prepare new line
		if (isset($_POST['UpdateItem']) || isset($_POST['CancelItemChanges']))
			sales_order_line_classification_post(null);
		if ($order->fixed_asset)
			stock_disposable_fa_list_cells(null,'stock_id', null, _('[Select item]'), true, $order->line_items);
		else {
			if (!isset($_POST['stock_id']))   // Check if stock_id dosesn't exist
				$_POST['stock_id'] = last_sales_order_detail($order, 'stk_code');  //get the llast sales stock id.

			// sales_items_list() with cells=true already renders table cells.
			echo sales_items_list('stock_id', $_POST['stock_id'], false, true,
				'', array('cells' => true, 'max' => 50), true);
		}
		if (list_updated('stock_id')) {
			$Ajax->activate('price');
			$Ajax->activate('units');
			$Ajax->activate('qty');
			$Ajax->activate('line_total');
		}		

		$item_info = get_item_edit_info($_POST['stock_id']);
		$units = '';
		$dec = user_qty_dec();
		if ($item_info) {
			$units = $item_info['units'];
			$dec = $item_info['decimals'];
		}
		$_POST['qty'] = number_format2(1, $dec);
		$price = sales_entry_unit_price($order, $_POST['stock_id'], 1);
		$_POST['price'] = price_format($price);
		// default to the customer's discount %
		$_POST['Disc'] = percent_format($order->default_discount * 100);
	}

	if ($order->fixed_asset) {
		label_cell(1, '', 'qty');
		hidden('qty', 1);
	}
	else 
		qty_cells(null, 'qty', $_POST['qty'], null, null, $dec, _('Quantity'), \Notrinos\Inventory\WholeUnits::limited($_POST['stock_id']));

	if ($order->trans_no!=0)
		qty_cell($line_no==-1 ? 0 :$order->line_items[$line_no]->qty_done, false, $dec);

	label_cell($units, '', 'units');
	amount_cells(null, 'price', field_label: _('Price'));
	small_amount_cells(null, 'Disc', percent_format($_POST['Disc']), null, null, user_percent_dec(), _('Discount percent'));
	$line_total = input_num('qty') * input_num('price') * (1 - input_num('Disc') / 100);
	amount_cell($line_total, false, '','line_total');

	if ($id != -1) {
		button_cell('UpdateItem', _('Update'), _('Confirm changes'), ICON_UPDATE);
		button_cell('CancelItemChanges', _('Cancel'), _('Cancel changes'), ICON_CANCEL);
		hidden('LineNo', $line_no);
		set_focus('qty');
	}
	else
		submit_cells('AddItem', _('Add Item'), "colspan=2 align='center'", _('Add new item to document'), true);

	end_row();
	if (in_array($order->trans_type, array(ST_SALESORDER, ST_SALESQUOTE), true)) {
		$column_span = 8 + (($order->trans_no != 0 || count($order->line_items) > 0) ? 1 : 0);
		sales_order_line_classification_controls($order, $line_no, $column_span);
	}
}

//--------------------------------------------------------------------------------

function display_delivery_details(&$order) {
	global $Ajax;

	div_start('delivery');	

	if ($order->point_of_sale || $order->payment_terms['cash_sale']) {	// Direct payment sale
		$Ajax->activate('items_table');
		display_heading(_('Cash payment'));
		start_table(TABLESTYLE2);

		if ($order->point_of_sale) {
			label_row(_('Stock Location:'), $order->location_name);
			hidden('Location', $order->Location);
		}
		else {
			locations_list_row(_('Deliver from Location:'), 'Location', null, false, true);
			if (list_updated('Location'))
				$Ajax->activate('items_table');
		}
		label_row(_('Cash account:'), $order->pos['bank_account_name']);
		textarea_row(_('Comments:'), 'Comments', $order->Comments, 31, 5);
		end_table();
		hidden('delivery_date', $order->due_date);
	}
	else {
		if ($order->trans_type==ST_SALESINVOICE) {
			$title = _('Delivery Details');
			$delname = _('Due Date').':';
		}
		elseif ($order->trans_type==ST_CUSTDELIVERY) {
			$title = _('Invoice Delivery Details');
			$delname = _('Invoice before').':';
		}
		elseif ($order->trans_type==ST_SALESQUOTE) {
			$title = _('Quotation Delivery Details');
			$delname = _('Valid until').':';
		}
		else {
			$title = _('Order Delivery Details');
			$delname = _('Required Delivery Date').':';
		}
		display_heading($title);
		start_outer_table(TABLESTYLE2, "data-order-header='1'");
		table_section(1);

		locations_list_row(_('Deliver from Location:'), 'Location', null, false, true, $order->fixed_asset);
		if ($order->payment_terms['days_before_due'] == -1) {
			$Ajax->addUpdate('items_table', 'prep_amount', price_format($order->get_trans_total())); // bind to items_table update
			if (!$order->is_started())
				amount_row(_('Pre-Payment Required:'), 'prep_amount');
			else
				label_row(_('Pre-Payment Required:'), price_format($order->prep_amount), "class='label'");
		}
		if (list_updated('Location'))
			$Ajax->activate('items_table');

		date_row($delname, 'delivery_date', $order->trans_type==ST_SALESORDER ?  _('Enter requested day of delivery') : ($order->trans_type == ST_SALESQUOTE ? _('Enter Valid until Date') : ''));
		text_row(_('Deliver To:'), 'deliver_to', $order->deliver_to, 50, 60, _('Additional identifier for delivery e.g. name of receiving person'));
		textarea_row(_('Address:'), 'delivery_address', $order->delivery_address, 35, 5, 255, _('Delivery address. Default is address of customer branch'));

		table_section(2);

		text_row(_('Contact Phone Number:'), 'phone', $order->phone, 25, 25, _('Phone number of ordering person. Defaults to branch phone number'));
		text_row(_('Customer Reference:'), 'cust_ref', $order->cust_ref, 25, 25, _('Customer reference number for this order (if any)'));
		textarea_row(_('Comments:'), 'Comments', $order->Comments, 31, 5);
		shippers_list_row(_('Shipping Company:'), 'ship_via', $order->ship_via);

		end_outer_table();
	}
	div_end();
	br();
}
