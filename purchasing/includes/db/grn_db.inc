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
require_once __DIR__.'/purchase_document_tracking_db.inc';
require_once __DIR__.'/purchasing_receipt_invoice_classification_db.inc';

// probably this function should be optimized
// passing transaction cart as argument. This would
// save a couple of db calls like suppliers_entity::find
function update_average_material_cost($supplier, $stock_id, $price, $qty, $date, $adj_only=false) {
	
	if ($supplier != null) {
		$supp = suppliers_entity::find($supplier);
		$currency = $supp['curr_code'];
		if ($supp['tax_included'])
			$price = get_tax_free_price_for_item($stock_id, $price, $supp['tax_group_id'],
				$supp['tax_included']);
	}
	else
		$currency = null;

	if ($currency != null) {
		$ex_rate = get_exchange_rate_to_home_currency($currency, $date);
		$price_in_home_currency = $price / $ex_rate;
	}	
	else
		$price_in_home_currency = $price;

	$price_in_home_currency_ = $price_in_home_currency;

	// Handle if inventory will become negative
	// Skip negative inventory adjustment for case of adjust_only
	if (is_inventory_item($stock_id) && !$adj_only) 
		handle_negative_inventory($stock_id, $qty, $price_in_home_currency, $date);
	
	$sql = "SELECT mb_flag, material_cost FROM ".TB_PREF."stock_master WHERE stock_id=".db_escape($stock_id);
	$result = db_query($sql, 'could not get stock data');
	$myrow = db_fetch($result);
	$material_cost = $myrow['material_cost'];
	
	$cost_adjust = false;

	$qoh = get_qoh_on_date($stock_id);

	if ($adj_only) {
		if ($qoh > .0000000001) // avoid very small values
			$material_cost = ($qoh * $material_cost + $qty * $price_in_home_currency) /	$qoh;
	}
	else {
		if ($qoh < 0) {
			if ($qoh + $qty >= 0)
				$cost_adjust = true;
			$qoh = 0;
		}
		if ($qoh + $qty > .0000000001) // avoid very small values
			$material_cost = ($qoh * $material_cost + $qty * $price_in_home_currency) /	($qoh + $qty);
	}

	if ($cost_adjust) // Material_cost replaced with price
		adjust_deliveries($stock_id, $price_in_home_currency_, $date);
	$sql = "UPDATE ".TB_PREF."stock_master SET material_cost=".db_escape($material_cost)." WHERE stock_id=".db_escape($stock_id);

	db_query($sql, 'The cost details for the inventory item could not be updated');
	return $material_cost;
}

/**
 * Log vendor delivery performance events for one received PO line.
 *
 * @param int    $supplier_id
 * @param int    $grn_no
 * @param string $delivery_date
 * @param object $order_line
 * @return void
 */
function log_grn_vendor_delivery_events($supplier_id, $grn_no, $delivery_date, $order_line)
{
	if ((int)$supplier_id <= 0 || !get_company_pref('use_vendor_evaluation'))
		return;

	$vendor_evaluation_db = dirname(__FILE__) . '/vendor_evaluation_db.inc';
	if (!function_exists('log_vendor_event') && file_exists($vendor_evaluation_db))
		include_once($vendor_evaluation_db);

	if (!function_exists('log_vendor_event'))
		return;

	$item_label = !empty($order_line->item_description) ? $order_line->item_description : $order_line->stock_id;
	$actual_date_sql = is_date($delivery_date) ? date2sql($delivery_date) : $delivery_date;
	$custom_data = array(
		'stock_id' => $order_line->stock_id,
		'po_detail_item' => isset($order_line->po_detail_rec) ? (int)$order_line->po_detail_rec : 0,
		'received_qty' => (float)$order_line->receive_qty,
		'ordered_qty' => isset($order_line->quantity) ? (float)$order_line->quantity : 0,
		'actual_date' => $actual_date_sql,
	);

	if (!empty($order_line->req_del_date) && is_date($order_line->req_del_date))
		$custom_data['requested_date'] = date2sql($order_line->req_del_date);

	log_vendor_event(
		$supplier_id,
		'delivery_received',
		$actual_date_sql,
		ST_SUPPRECEIVE,
		$grn_no,
		sprintf(_('Received %s, qty %s.'), $item_label, number_format2((float)$order_line->receive_qty, 2)),
		0,
		$custom_data
	);

	if (empty($order_line->req_del_date) || !is_date($order_line->req_del_date) || !is_date($delivery_date))
		return;

	$variance_days = date_diff2($delivery_date, $order_line->req_del_date, 'd');
	$custom_data['variance_days'] = (int)$variance_days;

	if ($variance_days > 0) {
		log_vendor_event(
			$supplier_id,
			'late_delivery',
			$actual_date_sql,
			ST_SUPPRECEIVE,
			$grn_no,
			sprintf(_('Received %s %s day(s) late against requested date %s.'), $item_label, $variance_days, $order_line->req_del_date),
			0 - abs($variance_days),
			$custom_data
		);
	} elseif ($variance_days < 0) {
		log_vendor_event(
			$supplier_id,
			'early_delivery',
			$actual_date_sql,
			ST_SUPPRECEIVE,
			$grn_no,
			sprintf(_('Received %s %s day(s) early against requested date %s.'), $item_label, abs($variance_days), $order_line->req_del_date),
			abs($variance_days),
			$custom_data
		);
	}
}

function add_grn(&$po, $preserve_approved_intent = false) {
	global $Refs;
	// Native approval execution does not load the PO UI's tracking dependency.
	include_once(dirname(dirname(dirname(dirname(__FILE__)))) . '/inventory/includes/db/serial_batch_db.inc');

	$date_ = $po->orig_order_date;
	$wh_ops_path = dirname(dirname(dirname(dirname(__FILE__))))
		. '/inventory/warehouse/includes/warehouse_operations.inc';
	if (file_exists($wh_ops_path))
		include_once($wh_ops_path);
	$can_process_grn_tracking = function_exists('process_grn_tracking_and_wms');

	// DIM-PUR-003: resolve every received line from its purchase-order-line snapshot before any row
	// is written. The inventory and clearing legs then carry the pair the order authorized instead
	// of the current item/supplier defaults; an order with no snapshot keeps the characterized E10
	// behavior (plan === null) and a refusal leaves nothing written.
	try {
		$classification_plan = purchasing_receipt_plan($po, ST_SUPPRECEIVE);
	} catch (DimensionFinancialReferenceWriteException $classification_refusal) {
		display_error($classification_refusal->getMessage());
		return false;
	}

	begin_transaction();
	if ($preserve_approved_intent) {
		include_once(dirname(__FILE__).'/direct_purchase_integrity_db.inc');
		$effect_context = direct_purchase_effect_context();
	}
	$approved_intent = $preserve_approved_intent ? purchase_order_creation_cart_state($po) : null;
	hook_db_prewrite($po, ST_SUPPRECEIVE);
	if ($preserve_approved_intent && purchase_order_creation_cart_state($po) !== $approved_intent)
		throw new RuntimeException('Approved direct receipt intent changed before posting.');

	if (!is_company_currency($po->curr_code)) {
		if (!$po->ex_rate)
			$po->ex_rate = get_date_exchange_rate($po->curr_code, $date_);
		else
			add_new_exchange_rate($po->curr_code, $date_, $po->ex_rate);
	}
	else
		$po->ex_rate = 1;

	$grn = add_grn_batch($po->order_no, $po->supplier_id, $po->reference, $po->Location, $date_, $po->ex_rate);

	purchasing_receipt_record_header(ST_SUPPRECEIVE, $grn, $classification_plan);

	$clearing_act = get_company_pref('grn_clearing_act');
	$clearing_groups = array();
	if ($clearing_act)	// otherwise GRN clearing account is not used
		$total = 0;
	foreach ($po->line_items as $line_no => $order_line) {
		if ($order_line->receive_qty != 0 && $order_line->receive_qty != '' && isset($order_line->receive_qty)) {
			$stock_gl_code = get_stock_gl_code($order_line->stock_id);
			// DIM-PUR-003: a snapshotted order line posts with its immutable pair; the item default is
			// kept only for a legacy (unsnapshotted) line.
			$planned_pair = dimension_source_revision_plan_line_pair($classification_plan, $line_no);
			if ($planned_pair !== null) {
				$stock_gl_code['dimension_id'] = $planned_pair[1];
				$stock_gl_code['dimension2_id'] = $planned_pair[2];
			}

			/*Update sales_order_details for the new quantity received and the standard cost used for postings to GL
			  and recorded in the stock movements for FIFO/LIFO stocks valuations*/
			//------------------- update average material cost and clearing account --------------------------------
			if (is_inventory_item($order_line->stock_id)) {
				if ($clearing_act) {
					$inventory_leg = add_gl_trans_supplier(ST_SUPPRECEIVE, $grn, $date_, $stock_gl_code['inventory_account'], $stock_gl_code['dimension_id'], $stock_gl_code['dimension2_id'], $order_line->taxfree_charge_value($po), $po->supplier_id, '', 0, $order_line->stock_id);
					$total += $inventory_leg;
					if ($planned_pair !== null) {
						$group_key = $planned_pair[1].':'.$planned_pair[2];
						if (!isset($clearing_groups[$group_key]))
							$clearing_groups[$group_key] = array('dim' => $planned_pair[1], 'dim2' => $planned_pair[2], 'amount' => 0);
						$clearing_groups[$group_key]['amount'] += $inventory_leg;
					}
				}
				// A zero/negative-stock correction provoked by this receipt keeps its lineage.
				purchasing_receipt_inventory_context('push', $grn, $order_line->stock_id, $planned_pair);
				try {
					update_average_material_cost($po->supplier_id, $order_line->stock_id, $order_line->price, $order_line->receive_qty, $date_);
				} finally {
					if ($planned_pair !== null)
						purchasing_receipt_inventory_context('pop');
				}
			}
			//------------------------------------------------------------------------------------------------------
			if ($order_line->qty_received == 0) {
				/*This must be the first receipt of goods against this line */
				/*Need to get the standard cost as it is now so we can process GL jorunals later*/
				$order_line->standard_cost = get_unit_cost($order_line->stock_id);
			}
			// Update the purchase data table
			add_or_update_purchase_data($po->supplier_id, $order_line->stock_id, $order_line->price, $order_line->item_description); 
			if (function_exists('update_last_purchase_price'))
				update_last_purchase_price($po->supplier_id, $order_line->stock_id, $order_line->price, $date_);

			// Keep the original basis for matching before expanding the PO for an allowed over-receipt.
			$ordered_qty = (float)$order_line->quantity;
			$received_to_date = $order_line->qty_received + $order_line->receive_qty;
			if ($received_to_date > $ordered_qty)
				$order_line->quantity = $received_to_date;
			$grn_item = add_grn_detail_item($grn, $order_line->po_detail_rec, $order_line->stock_id, $order_line->item_description, $order_line->standard_cost,	$order_line->receive_qty, $order_line->price, $order_line->quantity);

			// A positive outstanding balance is still deliverable. Only an excess can be a receipt variance.
			if ($received_to_date > $ordered_qty && function_exists('get_company_pref') && get_company_pref('use_3way_matching')
				&& function_exists('get_matching_tolerance') && function_exists('build_matching_exception_entry')) {
				$qty_tolerance = get_matching_tolerance('quantity_variance', (int)$po->supplier_id);
				$qty_check = check_quantity_match(
					array('ordered_qty' => $ordered_qty),
					array('received_qty' => $ordered_qty, 'already_invoiced_qty' => 0),
					array('quantity' => $received_to_date),
					$qty_tolerance
				);

				if ($qty_check['exceeded']) {
					build_matching_exception_entry(
						'quantity_variance',
						ST_SUPPRECEIVE,
						$grn,
						(int)$po->supplier_id,
						(int)$po->order_no,
						(int)$grn,
						$order_line->stock_id,
						$qty_check,
						$qty_tolerance,
						1
					);
				}
			}

			$po->line_items[$line_no]->grn_item_id = $grn_item;
			purchasing_receipt_record_line($order_line, ST_SUPPRECEIVE, $grn, $line_no, $grn_item, $classification_plan);
			/* Update location stock records - NB  a po cannot be entered for a service/kit parts done automatically */
			$tracking_mode = get_item_tracking_mode($order_line->stock_id);
			$has_tracking = ($tracking_mode === 'serial' || $tracking_mode === 'batch' || $tracking_mode === 'serial_batch');
			if (!$has_tracking || !$can_process_grn_tracking) {
				add_stock_move(ST_SUPPRECEIVE, $order_line->stock_id, $grn, $po->Location, $date_, '', $order_line->receive_qty, $order_line->standard_cost, $order_line->taxfree_charge_value($po)/$order_line->receive_qty);
			}
			log_grn_vendor_delivery_events($po->supplier_id, $grn, $date_, $order_line);

		} /*quantity received is != 0 */
	} /*end of order_line loop */

	// --- Advanced Inventory: serial/batch tracking + WMS inbound operations ---
	if ($can_process_grn_tracking) {
		$tracking_result = process_grn_tracking_and_wms($po, $grn, $date_, $po->Location);
		if ($tracking_result === false) {
			cancel_transaction();
			return false;
		}
	}
	\Notrinos\Inventory\RegulatedReceipts::record($grn, date2sql($date_), $po->supplier_id, $po->Location);

	if ($clearing_act && $total != 0.0) {
		$accs = get_supplier_accounts($po->supplier_id);
		// DIM-PUR-003: clearing is credited per planned pair so it reconciles to the bill's clearing
		// debit by source, account and category; any legacy remainder stays on the supplier pair.
		foreach ($clearing_groups as $clearing_group)
			if ($clearing_group['amount'] != 0.0)
				$total += add_gl_trans_supplier(ST_SUPPRECEIVE, $grn, $date_, $clearing_act, $clearing_group['dim'], $clearing_group['dim2'], -$clearing_group['amount'], null);
		if (count($clearing_groups) ? round($total, 6) != 0.0 : $total != 0.0)
			$total += add_gl_trans_supplier(ST_SUPPRECEIVE, $grn, $date_, $clearing_act, $accs['dimension_id'], $accs['dimension2_id'], -$total, null);
	}

	if (function_exists('get_company_pref') && get_company_pref('use_3way_matching')
		&& function_exists('get_bill_control_policy') && function_exists('hook_invoke_all')) {
		$policy = get_bill_control_policy();
		if (!empty($policy['auto_match_on_grn']))
			hook_invoke_all('purch_match_performed', $grn, array('mode' => 'grn_auto_match', 'supplier_id' => (int)$po->supplier_id));
	}

	$Refs->save(ST_SUPPRECEIVE, $grn, $po->reference);

	add_audit_trail(ST_SUPPRECEIVE, $grn, $date_);

	$po->trans_no = $grn;
	$approved_intent = $preserve_approved_intent ? purchase_order_creation_cart_state($po) : null;
	$native_effects = $preserve_approved_intent ? direct_purchase_native_effect_state(ST_SUPPRECEIVE, $grn, $effect_context) : null;
	hook_db_postwrite($po, ST_SUPPRECEIVE, $preserve_approved_intent);
	if ($preserve_approved_intent && (purchase_order_creation_cart_state($po) !== $approved_intent
		|| (string)$po->trans_no !== (string)$grn))
		throw new RuntimeException('Approved direct receipt intent changed at completion.');
	if ($preserve_approved_intent)
		direct_purchase_assert_native_effects($native_effects,
			direct_purchase_native_effect_state(ST_SUPPRECEIVE, $grn, $effect_context));
	\Notrinos\Warehouse\MaterialPurchaseReceipts::reconcile($po->order_no);
	commit_transaction();
	if (!empty($po->agreement_id) && function_exists('update_agreement_fulfillment'))
		update_agreement_fulfillment((int)$po->agreement_id);

	return $grn;
}

function add_grn_batch($po_number, $supplier_id, $reference, $location, $date_, $rate) {
	$date = date2sql($date_);

	$sql = "INSERT INTO ".TB_PREF."grn_batch (purch_order_no, delivery_date, supplier_id, reference, loc_code, rate)
			VALUES (".db_escape($po_number).", ".db_escape($date).", "
			.db_escape($supplier_id).", ".db_escape($reference).", ".db_escape($location).", ".db_escape($rate).")";

	return purchase_document_dimension_write('grn_batch',null,function()use($sql){return db_query($sql, 'A grn batch record could not be inserted.')?db_insert_id():false;});
}

function add_grn_detail_item($grn_batch_id, $po_detail_item, $item_code, $description, $standard_unit_cost, $quantity_received, $price, $quantity) {
	if(!begin_transaction())dimension_financial_reference_failure();
	try {
	$dimension_before=purchase_document_dimension_snapshot(array('purch_order_details'=>array($po_detail_item),'grn_batch'=>array($grn_batch_id)));
	$sql = "UPDATE ".TB_PREF."purch_order_details
		SET quantity_received = quantity_received + ".db_escape($quantity_received).",
		std_cost_unit=".db_escape($standard_unit_cost).",
		quantity_ordered=".db_escape($quantity).",
		act_price=".db_escape($price)."
		WHERE po_detail_item = ".db_escape($po_detail_item);
	purchase_document_dimension_write('purch_order_details',$po_detail_item,function()use($sql){return db_query($sql, 'a purchase order details record could not be updated. This receipt of goods has not been processed ');});

	$sql = "INSERT INTO ".TB_PREF."grn_items (grn_batch_id, po_detail_item, item_code, description, qty_recd)
		VALUES (".db_escape($grn_batch_id).", ".db_escape($po_detail_item).", ".db_escape($item_code).", ".db_escape($description).", ".db_escape($quantity_received).")";

	$grn_item_id=purchase_document_dimension_write('grn_items',null,function()use($sql){return db_query($sql, 'A GRN detail item could not be inserted.')?db_insert_id():false;});
	purchase_document_dimension_verify($dimension_before,array('grn_items'=>array($grn_item_id)));
	if(!commit_transaction())dimension_financial_reference_failure();
	if(!db_preserve_insert_id($grn_item_id))dimension_financial_reference_failure();
	return $grn_item_id;
	}catch(Exception $e){cancel_transaction();throw $e;}catch(Throwable $e){cancel_transaction();throw $e;}
}

function get_grn_batch_from_item($item) {
	$sql = "SELECT grn_batch_id FROM ".TB_PREF."grn_items WHERE id=".db_escape($item);
	$result = db_query($sql, 'Could not retreive GRN batch id');
	$row = db_fetch_row($result);
	return $row[0];
}

function get_grn_batch($grn) {
	$sql = "SELECT * FROM ".TB_PREF."grn_batch WHERE id=".db_escape($grn);
	$result = db_query($sql, 'Could not retreive GRN batch id');
	return db_fetch($result);
}

/**
 * Take credited goods off their receipt, order and stock.
 *
 * The order gives up the credited quantity, unless a replacement is expected: then it stays open for that delivery.
 */
function set_grn_item_credited(&$entered_grn, $supplier, $transno, $date, $taxfree_line, $replacement_expected = false) {
	// The credit quantity is already negative. The cost helper removes supplier tax itself.
	if ($entered_grn->this_quantity_inv >= 0)
		dimension_financial_reference_failure();
	$net_unit_price = $taxfree_line / -$entered_grn->this_quantity_inv;
	$mcost = update_average_material_cost($supplier, $entered_grn->item_code, $entered_grn->chg_price, $entered_grn->this_quantity_inv, $date);

	$sql = "SELECT grn.*, item.*
		FROM ".TB_PREF."grn_batch grn,"
			.TB_PREF."grn_items item
		WHERE item.grn_batch_id=grn.id
		AND item.id=".db_escape($entered_grn->id)."
		AND item.item_code=".db_escape($entered_grn->item_code);

	$result = db_query($sql, 'Could not retreive GRNS');
	$myrow = db_fetch($result);
	if (!$myrow)
		dimension_financial_reference_failure();

	$sql = "UPDATE ".TB_PREF."purch_order_details
		SET quantity_received = quantity_received + "
			.db_escape($entered_grn->this_quantity_inv).","
		.($replacement_expected ? '' : " quantity_ordered = quantity_ordered + ".db_escape($entered_grn->this_quantity_inv).",")."
		qty_invoiced = qty_invoiced + ".db_escape($entered_grn->this_quantity_inv).",
		std_cost_unit=".db_escape($mcost).",
		act_price=".db_escape($entered_grn->chg_price)."
		WHERE po_detail_item = ".$myrow["po_detail_item"];
	//$sql = "UPDATE ".TB_PREF."grn_items SET qty_recd=0, quantity_inv=0 WHERE id=$entered_grn->id";
	$grn_sql = "UPDATE ".TB_PREF."grn_items SET qty_recd=qty_recd+".db_escape($entered_grn->this_quantity_inv)
	.",quantity_inv=quantity_inv+".db_escape($entered_grn->this_quantity_inv)
	." WHERE id=".db_escape($entered_grn->id);
	// Credit quantities are native state; retained PO-line/receipt metadata must survive both updates.
	purchase_document_dimension_guard(array('purch_order_details'=>array($myrow['po_detail_item']),
		'grn_batch'=>array($myrow['grn_batch_id']),'grn_items'=>array($entered_grn->id)),
		function() use ($sql, $grn_sql) {
			return db_query($sql, 'a purchase order details record could not be updated. This receipt of goods has not been processed ')
				&& db_query($grn_sql, 'A GRN detail item could not be credited.');
		});

	\Notrinos\Warehouse\MaterialPurchaseReceipts::reconcile($myrow['purch_order_no']);
	// --- Advanced Inventory: serial/batch tracking for supplier credit ---
	$extended = array();
	$serial_batch_db_path = dirname(dirname(dirname(dirname(__FILE__))))
		. '/inventory/includes/db/serial_batch_db.inc';
	if (file_exists($serial_batch_db_path)) {
		include_once($serial_batch_db_path);
		$tracking_mode = get_item_tracking_mode($entered_grn->item_code);

		if ($tracking_mode !== 'none') {
			// Look up serial/batch from original GRN record
			if (isset($myrow['batch_id']) && $myrow['batch_id']) {
				$extended['batch_id'] = (int)$myrow['batch_id'];
			}
			if (isset($myrow['serial_numbers_json']) && !empty($myrow['serial_numbers_json'])) {
				$serial_ids = function_exists('get_grn_serial_ids_from_json')
					? get_grn_serial_ids_from_json($myrow['serial_numbers_json'], $entered_grn->item_code)
					: array();
				if (count($serial_ids) === 1) {
					$extended['serial_id'] = (int)reset($serial_ids);
				}
			}
			if (isset($myrow['expiry_date']) && !empty($myrow['expiry_date'])) {
				$extended['expiry_date'] = $myrow['expiry_date'];
			}
			$extended['stock_status'] = 'available';
		}
	}

	if (!empty($extended)) {
		add_stock_move_extended(ST_SUPPCREDIT, $entered_grn->item_code, $transno,
			$myrow['loc_code'], $date, '', $entered_grn->this_quantity_inv,
			$mcost, $net_unit_price, $extended);
	} else {
		add_stock_move(ST_SUPPCREDIT, $entered_grn->item_code, $transno,
			$myrow['loc_code'], $date, '', $entered_grn->this_quantity_inv,
			$mcost, $net_unit_price);
	}

	// --- Advanced Inventory: WMS supplier credit tracking ---
	$wms_ops_path = dirname(dirname(dirname(dirname(__FILE__))))
		. '/inventory/warehouse/includes/warehouse_operations.inc';
	if (file_exists($wms_ops_path)) {
		include_once($wms_ops_path);
		if (function_exists('process_supp_credit_tracking')) {
			process_supp_credit_tracking(
				$entered_grn, $transno, $date,
				$myrow['loc_code'], $myrow
			);
		}
	}
}

function get_grn_items($grn_batch_id=0, $supplier_id='', $outstanding_only=false, $is_invoiced_only=false, $invoice_no=0, $begin='', $end='') {
	$sql = "SELECT grn.*, grn_item.*, po_item.delivery_date as req_del_date,
		grn_item.quantity_inv".($invoice_no ? "-invoice_item.quantity" : '')."  quantity_inv,
		po_item.unit_price,
		po_item.act_price,
		po_item.quantity_ordered,
		po_item.std_cost_unit, units
		FROM	".TB_PREF."grn_batch grn, "
				.TB_PREF."purch_order_details po_item, "
				.TB_PREF."stock_master stock_item,"
				.TB_PREF."grn_items grn_item ";
 
	if ($invoice_no != 0) {
		$sql .= " LEFT JOIN ".TB_PREF."supp_invoice_items invoice_item ON ";

		$inv_cond = "invoice_item.supp_trans_type=".ST_SUPPINVOICE." AND invoice_item.supp_trans_no ";
		if (is_array($invoice_no))
			$inv_cond .= " IN (".implode(',', array_map('intval', $invoice_no)).")";
		else
			$inv_cond .= " = ".(int)$invoice_no;
		$sql .= "(".$inv_cond.") AND grn_item.id=invoice_item.grn_item_id";
	}
	$sql .= " WHERE grn_item.grn_batch_id=grn.id AND grn_item.po_detail_item=po_item.po_detail_item";

	if ($outstanding_only)
		$sql .= " AND (".($invoice_no ? "$inv_cond OR ":'')."grn_item.qty_recd - grn_item.quantity_inv > 0)";

	$sql .= " AND stock_item.stock_id=grn_item.item_code ";

	if ($begin != '')
		$sql .= " AND grn.delivery_date>='".date2sql($begin)."'";
	if ($end != '')
		$sql .= " AND grn.delivery_date<='".date2sql($end)."'";
	if ($grn_batch_id != 0)
		$sql .= " AND grn.id=".db_escape($grn_batch_id)." AND grn_item.grn_batch_id=".db_escape($grn_batch_id);
	if ($is_invoiced_only)
		$sql .= " AND grn_item.quantity_inv > 0";
	if ($supplier_id != "")
		$sql .= " AND grn.supplier_id =".db_escape($supplier_id);

	$sql .= " ORDER BY grn.delivery_date, grn.id, grn_item.id";

	return db_query($sql, 'Could not retreive GRNS');
}

// get the details for a given grn item
function get_grn_item_detail($grn_item_no) {
	$sql = "SELECT grn.*, po.unit_price, grn.qty_recd - grn.quantity_inv AS QtyOstdg,
			po.std_cost_unit
		FROM ".TB_PREF."grn_items grn,"
			.TB_PREF."purch_order_details po,"
			.TB_PREF."stock_master item
		WHERE grn.po_detail_item=po.po_detail_item
			AND item.stock_id=grn.item_code
			AND grn.id=".db_escape($grn_item_no);

	$result = db_query($sql, 'could not retreive grn item details');
	return db_fetch($result);
}

function read_grn_items_to_order($grn_batch, &$order) {
	$result = get_grn_items($grn_batch);

	if (db_num_rows($result) > 0) {

		while ($myrow = db_fetch($result)) {
			if ($myrow['qty_recd'] == 0 && $myrow['quantity_inv'] == 0)
				continue; // We will not have empty credited rows.
			if (is_null($myrow['units']))
				$units = '';
			else
				$units = $myrow['units'];

			$order->add_to_order($order->lines_on_order, $myrow['item_code'], $myrow['qty_recd'],$myrow['description'], $myrow['unit_price'],$units, sql2date($myrow['req_del_date']), $myrow['quantity_inv'], $myrow['qty_recd']);

			$order->line_items[$order->lines_on_order-1]->po_detail_rec = $myrow['po_detail_item'];
		} /* line po from purchase order details */
	} //end of checks on returned data set
}

// read a grn into an order class
function read_grn($grn_batch, &$order) {
	$sql= "SELECT *	FROM ".TB_PREF."grn_batch WHERE id=".db_escape($grn_batch);

	$result = db_query($sql, 'The grn sent is not valid');

	$row = db_fetch($result);
	$po_number = $row['purch_order_no'];
	$order->ex_rate = $row['rate'];

	$result = read_po_header($po_number, $order);

	if ($result) {

		$order->trans_type = ST_SUPPRECEIVE;
		$order->orig_order_date = sql2date($row['delivery_date']);
		$order->Location = $row['loc_code'];
		$order->reference = $row['reference'];

		read_grn_items_to_order($grn_batch, $order);
	}
}

// get the GRNs (batch info not details) for a given po number
function get_po_grns($po_number) {
	$sql = "SELECT * FROM ".TB_PREF."grn_batch WHERE purch_order_no=".db_escape($po_number);

	return db_query($sql, 'The grns for the po $po_number could not be retreived');
}

function exists_grn($grn_batch) {
	$sql = "SELECT id FROM ".TB_PREF."grn_batch WHERE id=".db_escape($grn_batch);
	$result = db_query($sql, 'Cannot retreive a grn');

	return (db_num_rows($result) > 0);
}

function exists_grn_on_invoices($grn_batch) {
	$sql = "SELECT inv.id
		FROM ".TB_PREF."supp_invoice_items inv,"
			.TB_PREF."grn_items grn
		WHERE inv.grn_item_id=grn.id
		AND quantity != 0
		AND grn_batch_id=".db_escape($grn_batch);
	$result = db_query($sql, 'Cannot query GRNs');

	return (db_num_rows($result) > 0);
}

function void_grn($grn_batch) {
	// if this grn is references on any invoices/credit notes, then it can't be voided
	if (exists_grn_on_invoices($grn_batch))
		return false;

	if (!begin_transaction())
		dimension_financial_reference_failure();
	try {
	if (\Notrinos\Purchasing\LandedCost::blocksVoid(ST_SUPPRECEIVE, (int) $grn_batch)) {
		cancel_transaction();
		display_error(_('Reverse the landed cost allocation before voiding this goods receipt.'));
		return false;
	}
	// Void keeps every retained PO/GRN payload; hooks and quantity SQL cannot erase it.
	$dimension_before = purchase_document_dimension_snapshot(purchase_grn_batch_dimension_identities($grn_batch));
	hook_db_prevoid(ST_SUPPRECEIVE, $grn_batch);
	$refusal = \Notrinos\Warehouse\ReceiptStock::takeBack($grn_batch);
	if ($refusal !== '') {
		cancel_transaction();
		display_error($refusal);
		return false;
	}

	void_bank_trans(ST_SUPPRECEIVE, $grn_batch, true);
	void_gl_trans(ST_SUPPRECEIVE, $grn_batch, true);

	// clear the quantities of the grn items in the POs and invoices
	$result = get_grn_items($grn_batch);

	if (db_num_rows($result) > 0) {

		while ($myrow = db_fetch($result)) {
			$sql = "UPDATE ".TB_PREF."purch_order_details
				SET quantity_received = quantity_received - " . $myrow["qty_recd"] . "
				WHERE po_detail_item = " . $myrow["po_detail_item"];

			if (!db_query($sql, 'a purchase order details record could not be voided.'))
				dimension_financial_reference_failure();
		}
	}

	// clear the quantities in the grn items
	$sql = "UPDATE ".TB_PREF."grn_items SET qty_recd=0, quantity_inv=0 WHERE grn_batch_id=".db_escape($grn_batch);

	if (!db_query($sql, 'A grn detail item could not be voided.'))
		dimension_financial_reference_failure();

	// clear the stock move items
	void_stock_move(ST_SUPPRECEIVE, $grn_batch);
	\Notrinos\Inventory\RegulatedReceipts::reverse($grn_batch);

	$batch = get_grn_batch($grn_batch);
	\Notrinos\Warehouse\MaterialPurchaseReceipts::reconcile($batch['purch_order_no']);
	purchase_document_dimension_verify($dimension_before);
	if (!commit_transaction())
		dimension_financial_reference_failure();

	return true;
	} catch (Exception $e) { cancel_transaction(); throw $e; } catch (Throwable $e) { cancel_transaction(); throw $e; }
}
