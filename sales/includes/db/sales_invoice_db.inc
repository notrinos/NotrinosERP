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
require_once __DIR__.'/../../../includes/tracking/tracking_resolution.inc';
require_once __DIR__.'/sales_fulfillment_classification_db.inc';
/*
	Add or update Sales Invoice
*/
function write_sales_invoice(&$invoice) {
	global $Refs;
	global $path_to_root;

	if (!function_exists('get_cart_total_discount'))
		include_once($path_to_root . '/sales/includes/db/sales_discount_db.inc');

	$trans_no = $invoice->trans_no;
	if (is_array($trans_no))
		$trans_no = key($trans_no);

	$date_ = $invoice->document_date;
	$charge_shipping =$invoice->freight_cost;

	begin_transaction();

	hook_db_prewrite($invoice, ST_SALESINVOICE);
	$company_data = get_company_prefs();

	$branch_data = get_branch_accounts($invoice->Branch);

	$customer = debtors_master_entity::find($invoice->customer_id);

	add_new_exchange_rate($customer['curr_code'], $date_, $invoice->ex_rate);

	// offer price values without freight costs
	$items_total = $invoice->get_items_total_dispatch();
	$freight_tax = $invoice->get_shipping_tax();

	// DIM-SAL-002: resolve every invoiced line from its delivery-line (or, for a prepayment
	// invoice, order-line) snapshot before any row is written. Revenue therefore carries the pair
	// that the delivery already used for COGS; this writer posts no COGS of its own. A legacy
	// parent (no snapshot) keeps the characterized E08 behavior (plan === null).
	$classification_plan = sales_fulfillment_plan($invoice, ST_SALESINVOICE);
	sales_fulfillment_apply_header($invoice, $classification_plan);

	if (isset($invoice->applied_discounts))
		$invoice->fulfillment_discount(true);
	if (!$invoice->is_prepaid())
		update_customer_trans_version(get_parent_type(ST_SALESINVOICE), $invoice->src_docs);
	elseif (count($invoice->prepayments)) {	// partial invoice
		$last_payment = end($invoice->prepayments);
		$gl_date = sql2date($last_payment['tran_date']);
	}
	else	// final invoice
		$gl_date = $invoice->document_date;

	$ov_gst = 0;
	$taxes = $invoice->get_taxes(); // all taxes with freight_tax
	$dec = user_price_dec();
	foreach ($taxes as $taxitem) {
		$taxitem['Value'] =  round2($taxitem['Value'], $dec);
		$ov_gst +=  $taxitem['Value'];
	}

	if($invoice->tax_included==0) {
		$items_added_tax = $ov_gst-$freight_tax;
		$freight_added_tax = $freight_tax;
	}
	else {
		$items_added_tax = 0;
		$freight_added_tax = 0;
	}

	/* Insert/update the debtor_trans */
	$sales_order = $invoice->order_no;
	if (is_array($sales_order))
			$sales_order = $sales_order[0]; // assume all crucial SO data are same for every delivery

	if ($trans_no) {
		$allocs = get_payments_for($trans_no, ST_SALESINVOICE, $invoice->customer_id);
		delete_comments(ST_SALESINVOICE, $trans_no);
		void_gl_trans(ST_SALESINVOICE, $trans_no, true);
		void_trans_tax_details(ST_SALESINVOICE, $trans_no);
	}
	else
		$allocs = get_payments_for($invoice->order_no, ST_SALESORDER, $invoice->customer_id);

	if ($invoice->is_prepaid()) { // selected prepayment is already in cart
		$allocs = $invoice->prepayments;
		// values posted are reduced by prepaid_factor
		$prepaid_factor = $invoice->prep_amount/$invoice->get_trans_total();
	}
	else
		$prepaid_factor = 1;
	$discount_total = get_cart_total_discount($invoice);
	$posted_discount_total = round($discount_total * $prepaid_factor, user_price_dec());

	 // write_customer_trans have to be called after optional void_cust_allocations above
	$invoice_no = write_customer_trans(ST_SALESINVOICE, $trans_no, $invoice->customer_id,
		$invoice->Branch, $date_, $invoice->reference, $items_total, -$posted_discount_total,
		$items_added_tax, $invoice->freight_cost, $freight_added_tax,
		$invoice->sales_type, $sales_order, $invoice->ship_via, 
		$invoice->due_date, 0, 0, $invoice->dimension_id, 
		$invoice->dimension2_id, $invoice->payment, $invoice->tax_included, $invoice->prep_amount); 
    $key=array('type'=>ST_SALESINVOICE,'trans_no'=>$invoice_no,'debtor_no'=>$invoice->customer_id);
	sales_fulfillment_record_header($invoice, ST_SALESINVOICE, $invoice_no, $classification_plan);
    $current=dimension_financial_reference_row('debtor_trans',$key);
    if(!$current || dimension_master_payload_references($current['custom_data'])===false)
        dimension_financial_reference_failure();
    $metadata=json_encode(get_discount_custom_data_for_save($current['custom_data'],$invoice));
    if(!is_string($metadata))dimension_financial_reference_failure();
    dimension_financial_reference_write('debtor_trans',$key,array('custom_data'=>$metadata),function($admitted)use($key){
        return db_query('UPDATE '.TB_PREF.'debtor_trans SET custom_data=\'' .db_escape_function($admitted['custom_data']).'\' WHERE '.dimension_financial_reference_predicate('debtor_trans',$key))!==false;
    });

	if ($trans_no == 0)
		$invoice->trans_no = array($invoice_no=>0);
	else
		move_trans_attachments(ST_SALESINVOICE, $trans_no, $invoice_no);

	$total = 0;
	// for prepayments use deferred income account if set
	$sales_account = $invoice->is_prepaid() ? get_company_pref('deferred_income_act') : 0;

	foreach ($invoice->line_items as $line_no => $invoice_line) {
		$qty = $invoice_line->qty_dispatched;
		$line_taxfree_price = get_tax_free_price_for_item($invoice_line->stock_id,
			$invoice_line->price * $qty, 0, $invoice->tax_included,
			$invoice->tax_group_array);

		$line_tax = get_full_price_for_item($invoice_line->stock_id,
			$invoice_line->price * $qty, 0, $invoice->tax_included,
			$invoice->tax_group_array) - $line_taxfree_price;

		$invoice_detail_id = write_customer_trans_detail_item(ST_SALESINVOICE, $invoice_no, $invoice_line->stock_id,
			$invoice_line->item_description, $invoice_line->qty_dispatched,
			$invoice_line->line_price(), $qty ? $line_tax/$qty : 0, $invoice_line->discount_percent,
			$invoice_line->standard_cost, $invoice_line->src_id,
			$trans_no ? $invoice_line->id : 0);
		sales_fulfillment_record_line($invoice, ST_SALESINVOICE, $invoice_no, $line_no,
			$invoice_detail_id, $classification_plan);

		// Update delivery items for the quantity invoiced
		if ($invoice_line->qty_old != $invoice_line->qty_dispatched) {
			if ($invoice->is_prepaid())
				update_prepaid_so_line($invoice_line->src_id, $invoice_line->qty_dispatched-$invoice_line->qty_old);
			else
				update_parent_line(ST_SALESINVOICE, $invoice_line->src_id, ($invoice_line->qty_dispatched-$invoice_line->qty_old));
		}
		if ($invoice_line->qty_dispatched != 0) {
			$stock_gl_code = get_stock_gl_code($invoice_line->stock_id);

			if ($invoice_line->line_price() != 0) {
				//Post sales transaction to GL credit sales

				// If there is a Branch Sales Account, then override with this,
				// else take the Item Sales Account
				if (!$invoice->is_prepaid())
					$sales_account = ($branch_data['sales_account'] != '' ? $branch_data['sales_account'] : $stock_gl_code['sales_account']);
				// DIM-SAL-002: a snapshotted source line posts revenue and discount with its immutable
				// pair. DIM-FND-005 keeps the characterized E08 equality/default adapter only for a
				// legacy (unsnapshotted) line; an explicit intent (including Explicitly Unassigned)
				// is honored and never falls through to a default.
				$planned_pair = dimension_source_revision_plan_line_pair($classification_plan, $line_no);
				if ($planned_pair !== null) {
					$dim = $planned_pair[1];
					$dim2 = $planned_pair[2];
				} else {
					$dim = dimension_resolution_document_value(dimension_resolution_document_axis('sales',
						$invoice->dimension_id, $customer['dimension_id'], $stock_gl_code['dimension_id'], 1,
						dimension_resolution_document_intent($invoice, 1)));
					$dim2 = dimension_resolution_document_value(dimension_resolution_document_axis('sales',
						$invoice->dimension2_id, $customer['dimension2_id'], $stock_gl_code['dimension2_id'], 2,
						dimension_resolution_document_intent($invoice, 2)));
				}
				$total += add_gl_trans_customer(ST_SALESINVOICE, $invoice_no, $date_, $sales_account, $dim, $dim2,
					-$line_taxfree_price*$prepaid_factor,
					$invoice->customer_id, 'The sales price GL posting could not be inserted');

				if ($invoice_line->discount_percent != 0) {

					$total += add_gl_trans_customer(ST_SALESINVOICE, $invoice_no, $date_,
						$branch_data['sales_discount_account'], $dim, $dim2,
						($line_taxfree_price * $invoice_line->discount_percent)*$prepaid_factor,
						$invoice->customer_id, 'The sales discount GL posting could not be inserted');
				} /*end of if discount !=0 */
			}
		} /*quantity dispatched is more than 0 */
	} /*end of delivery_line loop */

	// A full merchandise discount can still leave tax payable on the approved basis.
	$to_allocate = (($items_total + $charge_shipping + $items_added_tax + $freight_added_tax)*$prepaid_factor) - $posted_discount_total;
	if ($to_allocate != 0) {
		$total += add_gl_trans_customer(ST_SALESINVOICE, $invoice_no, $date_, $branch_data['receivables_account'], $invoice->dimension_id, $invoice->dimension2_id,
			$to_allocate,
			$invoice->customer_id, 'The total debtor GL posting could not be inserted');
	}

	if ($posted_discount_total != 0) {
		$total += add_gl_trans_customer(ST_SALESINVOICE, $invoice_no, $date_, $branch_data['sales_discount_account'],
			$invoice->dimension_id, $invoice->dimension2_id, $posted_discount_total - $invoice->get_promotion_tax() * $prepaid_factor,
			$invoice->customer_id, 'The promotion discount GL posting could not be inserted');
	}

	if ($charge_shipping != 0) {
		$total += add_gl_trans_customer(ST_SALESINVOICE, $invoice_no, $date_, $company_data['freight_act'], $invoice->dimension_id, $invoice->dimension2_id,
			-$invoice->get_tax_free_shipping()*$prepaid_factor, $invoice->customer_id,
			'The freight GL posting could not be inserted');
	}
	// post all taxes
	foreach ($taxes as $taxitem) {
		if ($taxitem['Net'] != 0) {
			$ex_rate = get_exchange_rate_from_home_currency(get_customer_currency($invoice->customer_id), $date_);
			add_trans_tax_details(ST_SALESINVOICE, $invoice_no, $taxitem['tax_type_id'],
				$taxitem['rate'], $invoice->tax_included, $prepaid_factor*$taxitem['Value'],
				 $taxitem['Net'], $ex_rate, $date_, $invoice->reference, TR_OUTPUT);
			if (isset($taxitem['sales_gl_code']) && !empty($taxitem['sales_gl_code']) && $taxitem['Value'] != 0)
				$total += add_gl_trans_customer(ST_SALESINVOICE, $invoice_no, $date_, $taxitem['sales_gl_code'], $invoice->dimension_id, $invoice->dimension2_id,
					(-$taxitem['Value'])*$prepaid_factor, $invoice->customer_id,
					'A tax GL posting could not be inserted');
		}
	}

	/*Post a balance post if $total != 0 */
	add_gl_balance(ST_SALESINVOICE, $invoice_no, $date_, -$total, PT_CUSTOMER, $invoice->customer_id);	

	add_comments(ST_SALESINVOICE, $invoice_no, $date_, $invoice->Comments);

	if ($trans_no == 0) {
		$Refs->save(ST_SALESINVOICE, $invoice_no, $invoice->reference, null, $invoice->fixed_asset);
		if ($invoice->payment_terms['cash_sale'] && $invoice->pos['pos_account']) {
			$amount = (($items_total + $items_added_tax + $invoice->freight_cost 
				+ $freight_added_tax) * $prepaid_factor) - $posted_discount_total;
			if ($amount != 0) {
				// to use debtors.pmt_discount on cash sale:
				// extend invoice entry page with final amount after discount 
				// and change line below.
				$discount = 0; // $invoice->cash_discount*$amount;
				$payment_info = $invoice->pos['pos_name'].' #'.$invoice_no;
				if (!empty($invoice->payment_info))
					$payment_info .= ' ' . $invoice->payment_info;
				$pmtno = write_customer_payment(0, $invoice->customer_id, 
					$invoice->Branch, $invoice->pos['pos_account'], $date_,
					$Refs->get_next(ST_CUSTPAYMENT, null, array('customer' => $invoice->customer_id, 'branch' => $invoice->Branch, 'date' => $date_)),
					$amount-$discount, $discount, $payment_info, 0, 0, $invoice->dimension_id, $invoice->dimension2_id);
				add_cust_allocation($amount, ST_CUSTPAYMENT, $pmtno, ST_SALESINVOICE, $invoice_no, $invoice->customer_id, $date_);

				update_debtor_trans_allocation(ST_SALESINVOICE, $invoice_no, $invoice->customer_id);
				update_debtor_trans_allocation(ST_CUSTPAYMENT, $pmtno, $invoice->customer_id);
			}
		}
	}
	reallocate_payments($invoice_no, ST_SALESINVOICE, $date_, $to_allocate, $allocs, $invoice->customer_id);
	record_cart_discount_usage($invoice, ST_SALESINVOICE, $invoice_no);
	if (!empty($sales_order)) {
		if (!function_exists('get_sales_agreement_id_for_sales_order'))
			include_once($path_to_root . '/sales/includes/db/sales_agreement_db.inc');
		$agreement_id = get_sales_agreement_id_for_sales_order($sales_order);
		if ($agreement_id > 0)
			update_sales_agreement_fulfillment($agreement_id);
	}
	// Phase 6: Auto-calculate commission if advanced commissions enabled
	if (get_company_pref('use_advanced_commissions') && !empty($invoice->salesman)) {
		if (!function_exists('calculate_commission'))
			include_once($path_to_root . '/sales/includes/db/sales_commission_db.inc');
		$base = $items_total + $invoice->freight_cost - $discount_total;
		calculate_commission((int)$invoice->salesman, ST_SALESINVOICE, $invoice_no,
			$invoice->customer_id, $base, $date_);
	}
	hook_db_postwrite($invoice, ST_SALESINVOICE);

	commit_transaction();

	return $invoice_no;
}

//--------------------------------------------------------------------------------------------------

function void_sales_invoice($type, $type_no) {
	begin_transaction();

	if ($type == ST_CUSTCREDIT) {
		require_once __DIR__ . '/sales_rma_db.inc';
		if (!reopen_rma_credit($type_no)) {
			cancel_transaction();
			return false;
		}
	}
	hook_db_prevoid($type, $type_no);
	void_bank_trans($type, $type_no, true);
	void_gl_trans($type, $type_no, true);

	// reverse all the changes in parent document(s)
	$factor = $type == ST_SALESINVOICE ? get_cust_prepayment_invoice_factor($type_no) : 0;
	if ($factor != 0) {
		$lines = get_customer_trans_details($type, $type_no);
		while($line = db_fetch($lines)) {
			update_prepaid_so_line($line['src_id'], -$factor*$line['quantity']);
		}
	}
	else {
		$deliveries = get_sales_parent_numbers($type, $type_no);

		if ($deliveries !== 0) {
			if ($type == ST_SALESINVOICE && count($deliveries) == 1 && get_reference(ST_CUSTDELIVERY, $deliveries[0]) == 'auto') {
				$trans = get_customer_trans($deliveries[0], ST_CUSTDELIVERY);
				if (void_sales_delivery(ST_CUSTDELIVERY, $deliveries[0], false) === false) { cancel_transaction(); return false; }
				$date_ = sql2date($trans['tran_date']);
				add_audit_trail(ST_CUSTDELIVERY, $deliveries[0], $date_, _('Voided.'));
				add_voided_entry(ST_CUSTDELIVERY, $deliveries[0], $date_, '');
			}
			else {
				if ($type == ST_CUSTCREDIT) {
					// Only reverse this credit's contribution, leaving earlier credits in place.
					$srcdetails = db_query("SELECT src_id AS id, SUM(quantity) AS qty_done FROM ".TB_PREF."debtor_trans_details
						WHERE debtor_trans_type=".ST_CUSTCREDIT." AND debtor_trans_no=".(int)$type_no."
						AND src_id>0 GROUP BY src_id FOR UPDATE", 'Could not reverse credited quantities');
				} else
					$srcdetails = get_sales_parent_lines($type, $type_no);
				while ($row = db_fetch($srcdetails)) {
					update_parent_line($type, $row['id'], -$row['qty_done']);
				}
			}
		}
	}
	// clear details after they've been reversed in the sales order
	void_customer_trans_details($type, $type_no);

	void_stock_move($type, $type_no); // in case of credit note with return

	void_trans_tax_details($type, $type_no);

	void_cust_allocations($type, $type_no);

	// do this last because other voidings can depend on it - especially voiding
	// DO NOT MOVE THIS ABOVE VOIDING or we can end up with trans with alloc < 0
	void_customer_trans($type, $type_no);

	commit_transaction();
}

function is_cust_invoice_credited($trans_no) {
	return db_num_rows(get_sales_child_lines(ST_SALESINVOICE, $trans_no));
}

function get_cust_prepayment_invoice_factor($trans_no) {
	$sql = "SELECT IF(dt.prep_amount>0, dt.prep_amount/so.total ,0) 
		FROM ".TB_PREF."debtor_trans dt
		LEFT JOIN ".TB_PREF."sales_orders so ON so.trans_type=".ST_SALESORDER." AND so.order_no=dt.order_
		 WHERE dt.type=".ST_SALESINVOICE." AND trans_no=".db_escape($trans_no);
	$row = db_fetch(db_query($sql, 'cannot retrieve prepaid invoice factor'));
	return $row[0];
}

/*
	Return yet not invoiced amount of prepayment invoice (or 0 if normal invoice)
*/
function prepaid_invoice_remainder($order) {
	$sql = "SELECT so.total - SUM(IFNULL(inv.prep_amount,0)) FROM "
		.TB_PREF."sales_orders so
			LEFT JOIN ".TB_PREF."payment_terms pt ON so.payment_terms=pt.terms_indicator AND pt.days_before_due = -1
			LEFT JOIN ".TB_PREF."debtor_trans inv ON inv.type=".ST_SALESINVOICE ." AND inv.order_=so.order_no
		WHERE  so.order_no=".db_escape($order)
			." AND so.trans_type=".ST_SALESORDER
			." AND so.payment_terms=pt.terms_indicator";

	$result = db_fetch(db_query($sql, 'cannot find final invoice value'));
	return $result[0] ? $result[0] : 0;
}


/*
	Find oldest delivery date for sales invoice
*/
function get_oldest_delivery_date($invoice_no) {
	$sql = "SELECT MIN(trans.tran_date)
			FROM
				".TB_PREF."debtor_trans_details del
			LEFT JOIN ".TB_PREF."debtor_trans_details inv
				ON inv.src_id=del.id
			LEFT JOIN ".TB_PREF."debtor_trans trans 
				ON trans.type=".ST_CUSTDELIVERY." AND trans.trans_no = del.debtor_trans_no
			WHERE
				inv.debtor_trans_type=".ST_SALESINVOICE
				." AND inv.debtor_trans_no=".db_escape($invoice_no);
	$res = db_query($sql, 'cannot find oldest delivery date');
	$date = db_fetch($res);
	return $date[0];
}

/*
	Find oldest payment date for sales invoice
*/
function get_oldest_payment_date($invoice_no) {
	$sql = "SELECT MIN(payment.tran_date)
			FROM
			".TB_PREF."cust_allocations alloc,
			".TB_PREF."debtor_trans payment
			WHERE
				alloc.trans_type_to=".ST_SALESINVOICE." AND alloc.trans_no_to=".db_escape($invoice_no)
			." AND alloc.trans_type_from=payment.type AND alloc.trans_no_from=payment.trans_no";
	$res = db_query($sql, 'cannot find oldest delivery date');
	$date = db_fetch($res);
	return $date[0];
}
