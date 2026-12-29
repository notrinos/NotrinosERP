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
require_once __DIR__.'/../../../includes/tracking/tracking_resolution.inc';
require_once __DIR__.'/purchasing_receipt_invoice_classification_db.inc';
require_once __DIR__.'/purchasing_credit_payment_classification_db.inc';
include_once($path_to_root.'/purchasing/includes/db/invoice_items_db.inc');
include_once($path_to_root.'/admin/db/attachments_db.inc');

/**
 * Derive the transaction due date from supplier terms.
 *
 * @param object $transaction
 * @return void
 */
function get_duedate_from_terms(&$transaction) {
	$date = get_class($transaction) == 'purch_order' ? $transaction->orig_order_date : $transaction->tran_date;

	if (!is_date($date))
		$date = Today();

	if ($transaction->terms['day_in_following_month'])
		$transaction->due_date = add_days(end_month($date), $transaction->terms['day_in_following_month']);
	else
		$transaction->due_date = add_days($date, $transaction->terms['days_before_due']);
}

function read_supplier_details_to_trans(&$supp_trans, $supplier_id) {
	$sql = "SELECT supp.supp_name, terms.terms, terms.days_before_due, supp.dimension_id, supp.dimension2_id,
		terms.day_in_following_month, supp.tax_included,
		supp.tax_group_id, tax_group.name AS tax_group_name,
		supp.credit_limit - Sum((ov_amount + ov_gst + ov_discount)) as cur_credit, curr_code
		FROM ".TB_PREF."suppliers supp LEFT JOIN "
			.TB_PREF."supp_trans trans ON supp.supplier_id = trans.supplier_id, "
			.TB_PREF."payment_terms terms, "
			.TB_PREF."tax_groups tax_group
		WHERE supp.tax_group_id = tax_group.id
		AND supp.payment_terms=terms.terms_indicator
		AND supp.supplier_id = ".db_escape($supplier_id)." GROUP BY supp.supp_name";

	$result = db_query($sql, 'The supplier record selected: '.$supplier_id.' cannot be retrieved');

	$myrow = db_fetch($result);

	if ($supp_trans->tran_date == '') {
		$supp_trans->tran_date = Today();

		if (!is_date_in_fiscalyear($supp_trans->tran_date))
			$supp_trans->tran_date = end_fiscalyear();
	}

	$supp_trans->tax_included = $myrow['tax_included'];
	$supp_trans->supplier_name = $myrow['supp_name'];
	$supp_trans->terms = array( 
		'description' => $myrow['terms'],
		'days_before_due' => $myrow['days_before_due'], 
		'day_in_following_month' => $myrow['day_in_following_month']);

	if ($supp_trans->supplier_id != $supplier_id)
		get_duedate_from_terms($supp_trans);

	$supp_trans->supplier_id = $supplier_id;
	$supp_trans->credit = $myrow['cur_credit'];
	$supp_trans->tax_description = $myrow['tax_group_name'];
	$supp_trans->tax_group_id = $myrow['tax_group_id'];
	$supp_trans->dimension = $myrow['dimension_id'];
	$supp_trans->dimension2 = $myrow['dimension2_id'];
	$supp_trans->currency = $myrow['curr_code'];
}

//
//	Updates invoiced quantity in PO and GRN line, and act_price in PO
//  Returns:
//	if chg_price is set: previous act_price, delivery date and unit_price from PO
//
function update_supp_received_items_for_invoice($id, $po_detail_item, $qty_invoiced, $chg_price=null) {
	if ($chg_price != null) {
		$sql = "SELECT act_price, unit_price FROM ".TB_PREF."purch_order_details WHERE
			po_detail_item = ".db_escape($po_detail_item);
		$result = db_query($sql, "The old actual price of the purchase order line could not be retrieved");
		$row = db_fetch($result);
		$ret = $row['act_price'];

		$unit_price = $row['unit_price'];

		$sql = "SELECT delivery_date FROM ".TB_PREF."grn_batch grn,".TB_PREF."grn_items line WHERE grn.id = line.grn_batch_id AND line.id=".db_escape($id);
		$result = db_query($sql, 'The old delivery date from the received record cout not be retrieved');
		$row = db_fetch($result);
		$date = $row['delivery_date'];
	}
	else {
		$ret = 0;
		$date = '';
		$unit_price = 0;
	}
	$sql = "UPDATE ".TB_PREF."purch_order_details SET qty_invoiced = qty_invoiced + ".db_escape($qty_invoiced);

	if ($chg_price != null)
		$sql .= " , act_price = ".db_escape($chg_price);

	$sql .= " WHERE po_detail_item = ".db_escape($po_detail_item);
	$grn_sql = "UPDATE ".TB_PREF."grn_items
		SET quantity_inv = quantity_inv + ".db_escape($qty_invoiced)."
		WHERE id = ".db_escape($id);
	// Invoice quantities are native state; retained PO-line/receipt metadata must survive both updates.
	purchase_document_dimension_guard(array('purch_order_details'=>array($po_detail_item), 'grn_items'=>array($id)),
		function() use ($sql, $grn_sql) {
			return db_query($sql, 'The quantity invoiced of the purchase order line could not be updated')
				&& db_query($grn_sql, 'The quantity invoiced off the items received record could not be updated');
		});
	return array($ret, $date, $unit_price);
}

function get_diff_in_home_currency($supplier, $old_date, $date, $amount1, $amount2) {
	$dec = user_price_dec();
	price_decimal_format($amount2, $dec);
	$currency = get_supplier_currency($supplier);
	$ex_rate = get_exchange_rate_to_home_currency($currency, $old_date);
	$amount1 = $amount1 / $ex_rate;
	$ex_rate = get_exchange_rate_to_home_currency($currency, $date);
	$amount2 = $amount2 / $ex_rate;
	$diff = $amount2 - $amount1;
	
	return $diff;
}

/**
 * Lock the receipt lines of a supplier invoice and refuse a quantity above what is still to be invoiced.
 *
 * The invoice form reads the received and invoiced quantities when a line is added, so another
 * invoice can bill the same receipt before this one is processed. The form's rule is repeated here
 * against the stored receipt rows, which stay locked until the invoice commits. It uses the same
 * setting and allowance as the form: check_qty_charged_vs_del_qty and the over-charge percentage.
 *
 * @param supp_trans $supp_trans Invoice cart. Call inside the posting transaction, after a reentered invoice is voided.
 * @return string|null Error message for the first line over the limit, or null when every line fits.
 */
function supplier_invoice_receipt_quantity_refusal($supp_trans) {
	global $SysPrefs;

	if ((int)$supp_trans->trans_type != ST_SUPPINVOICE || !is_object($SysPrefs)
		|| empty($SysPrefs->check_qty_charged_vs_del_qty))
		return null;
	$margin = method_exists($SysPrefs, 'over_charge_allowance') ? (float)$SysPrefs->over_charge_allowance() : 0;
	foreach ($supp_trans->grn_items as $entered_grn) {
		$sql = "SELECT qty_recd, quantity_inv FROM ".TB_PREF."grn_items WHERE id=".db_escape($entered_grn->id)." FOR UPDATE";
		$row = db_fetch(db_query($sql, 'The received quantity of the invoiced item could not be checked'));
		if (!$row)
			return sprintf(_('The received item %s is no longer available for invoicing.'), $entered_grn->item_code);
		$remaining = (float)$row['qty_recd'] - (float)$row['quantity_inv'];
		if (floatcmp($entered_grn->this_quantity_inv, $remaining * (1 + $margin / 100)) > 0)
			return sprintf(_('Item %s has only %s still to be invoiced on its receipt. Another invoice may have billed it after this invoice was opened. Start the invoice again to see the current quantities.'),
				$entered_grn->item_code, number_format2($remaining, get_qty_dec($entered_grn->item_code)));
	}
	return null;
}

/**
 * Lock the credited receipt lines and refuse a supplier credit note that credits more than a line still holds.
 *
 * A credit lowers both the received and the invoiced quantity of its receipt line, so it may credit at most
 * the smaller of the two as they stand under the row lock. Credit notes opened together on the same line are
 * serialized by the lock, and the later one sees what the earlier one credited. Call inside the posting
 * transaction, after a reentered credit note has been voided.
 *
 * @param supp_trans $supp_trans Credit note cart whose grn_items still carry positive quantities.
 * @return string|null Refusal message, or null when every line fits.
 */
function supplier_credit_receipt_quantity_refusal($supp_trans) {
	if ((int)$supp_trans->trans_type != ST_SUPPCREDIT)
		return null;
	foreach ($supp_trans->grn_items as $entered_grn) {
		$sql = "SELECT qty_recd, quantity_inv FROM ".TB_PREF."grn_items WHERE id=".db_escape($entered_grn->id)." FOR UPDATE";
		$row = db_fetch(db_query($sql, 'The credited quantity of the received item could not be checked'));
		if (!$row)
			return sprintf(_('The received item %s is no longer available for crediting.'), $entered_grn->item_code);
		$remaining = max(0, min((float)$row['qty_recd'], (float)$row['quantity_inv']));
		if (floatcmp($entered_grn->this_quantity_inv, $remaining) > 0)
			return sprintf(_('Item %s has only %s still to be credited on its receipt. Another credit note may have credited it after this credit note was opened. Start the credit note again to see the current quantities.'),
				$entered_grn->item_code, number_format2($remaining, get_qty_dec($entered_grn->item_code)));
	}
	return null;
}
//----------------------------------------------------------------------------------------

/** Capture approved invoice inputs while excluding the generated transaction number. */
function supplier_invoice_approved_intent($invoice) {
	$state = array();
	foreach (array('trans_type','supplier_id','tran_date','due_date','dimension','dimension2','reference',
		'supp_reference','Comments','tax_included','tax_group_id','tax_overrides','currency','ex_rate',
		'ov_discount') as $field)
		$state[$field] = isset($invoice->$field) ? $invoice->$field : null;
	foreach (array('grn_items','gl_codes') as $field) {
		$state[$field] = array();
		$fields = $field === 'grn_items'
			? array('id','po_detail_item','item_code','item_description','qty_recd','prev_quantity_inv',
				'this_quantity_inv','order_price','chg_price','std_cost_unit','gl_code','tax_included')
			: array('gl_code','gl_dim','gl_dim2','amount','memo_');
		foreach ($invoice->$field as $key => $line) {
			$state[$field][$key] = array();
			foreach ($fields as $name) $state[$field][$key][$name] = isset($line->$name) ? $line->$name : null;
		}
	}
	return $state;
}

/**
 * Compare a supplier invoice with its orders and receipts before it is posted or sent for approval. Differences are shown
 * on the page, and get_last_purch_match_result() keeps the result.
 *
 * @param object $supp_trans Supplier invoice
 * @param bool $for_approval A difference that asks for an approval is accepted, because the invoice goes to an approver
 * @return bool False when the invoice cannot go on
 */
function supplier_invoice_matching_accepted($supp_trans, $for_approval = false) {
	$match = perform_3way_match((int)$supp_trans->trans_type, (int)$supp_trans->trans_no, (int)$supp_trans->supplier_id, $supp_trans, 0);
	if (function_exists('set_last_purch_match_result'))
		set_last_purch_match_result($match);

	if (!$match['bill_control_allowed']) {
		display_error($match['bill_control_reason']);
		return false;
	}
	if ($match['should_block']) {
		display_error(_('Invoice cannot be posted because matching exceptions exceed configured tolerances.'));
		foreach ($match['exceptions'] as $exception)
			display_error($exception['message']);
		return false;
	}
	if ($match['requires_approval'] && !$for_approval)
		return false;
	foreach ($match['warning_messages'] as $warning_message)
		display_warning($warning_message);
	return true;
}

function add_supp_invoice(&$supp_trans, $options = array()) {
	global $Refs;
	$preserve_approved_intent = !empty($options['preserve_approved_intent']);
	$approved_intent = $preserve_approved_intent ? supplier_invoice_approved_intent($supp_trans) : null;

	$skip_matching = isset($options['skip_matching']) && $options['skip_matching'];

	if ((int)$supp_trans->trans_type == ST_SUPPINVOICE && !$skip_matching && function_exists('perform_3way_match')
		&& !supplier_invoice_matching_accepted($supp_trans))
		return false;

	$trans_no = $supp_trans->trans_no;
	if ($preserve_approved_intent && supplier_invoice_approved_intent($supp_trans) !== $approved_intent)
		throw new RuntimeException('Approved direct invoice intent changed during matching.');
	$trans_type = $supp_trans->trans_type;
	$supplier = suppliers_entity::find($supp_trans->supplier_id);
	// DIM-FND-005: one shared resolver. An unsnapshotted document keeps the characterized
	// E10 nonempty supplier default; an explicit intent (including Explicitly Unassigned)
	// is honored and never falls through to that default.
	$dim = dimension_resolution_document_value(dimension_resolution_document_axis('purchasing',
		$supp_trans->dimension, $supplier['dimension_id'], null, 1,
		dimension_resolution_document_intent($supp_trans, 1)));
	$dim2 = dimension_resolution_document_value(dimension_resolution_document_axis('purchasing',
		$supp_trans->dimension2, $supplier['dimension2_id'], null, 2,
		dimension_resolution_document_intent($supp_trans, 2)));

	// DIM-PUR-003: resolve every billed receipt line from its goods-receipt (or order) line snapshot
	// before any row is written, so price variance, GRN clearing and expense carry the pair the
	// order authorized and a later supplier/item default change cannot re-attribute them. An
	// unsnapshotted source keeps the characterized E10 behavior (plan === null); a refusal leaves
	// nothing written. DIM-PUR-004: a credit note is the inverse of its source bill line and resolves
	// from that line's revision (never from a current default); a legacy or standalone credit keeps E10.
	try {
		$classification_plan = (int)$trans_type === ST_SUPPCREDIT
			? purchasing_credit_plan($supp_trans) : purchasing_receipt_plan($supp_trans, (int)$trans_type);
	} catch (DimensionFinancialReferenceWriteException $classification_refusal) {
		display_error($classification_refusal->getMessage());
		return false;
	}
	$planned_header = dimension_source_revision_plan_header_pair($classification_plan);
	if ($planned_header !== null) {
		$dim = $planned_header[1];
		$dim2 = $planned_header[2];
	}

	begin_transaction();
	if ($preserve_approved_intent) {
		include_once(dirname(__FILE__).'/direct_purchase_integrity_db.inc');
		$effect_context = direct_purchase_effect_context();
	}
	hook_db_prewrite($supp_trans, $trans_type);
	if ($preserve_approved_intent && supplier_invoice_approved_intent($supp_trans) !== $approved_intent)
		throw new RuntimeException('Approved direct invoice intent changed before posting.');
	$tax_total = 0;
	$taxes = $supp_trans->get_taxes($supp_trans->tax_group_id);
	if ($trans_no) {
		$allocs = get_payments_for($trans_no, $trans_type, $supp_trans->supplier_id); // save allocations
		$void_error = (int)$trans_type == ST_SUPPINVOICE && \Notrinos\Warehouse\ConsignmentConsumption::billedBy($trans_no)
			? _('This invoice bills consignment consumption and cannot be changed. Void it instead.')
			: void_transaction($trans_type, $trans_no, $supp_trans->tran_date, _('Document reentered.'));
		if ($void_error) {
			cancel_transaction();
			display_error($void_error);
			return false;
		}
		$Refs->restore_last($trans_type, $trans_no);
	}
	else
		$allocs = get_po_prepayments($supp_trans);

	$quantity_refusal = (int)$trans_type == ST_SUPPCREDIT
		? supplier_credit_receipt_quantity_refusal($supp_trans) : supplier_invoice_receipt_quantity_refusal($supp_trans);
	if ($quantity_refusal !== null) {
		cancel_transaction();
		display_error($quantity_refusal);
		return false;
	}

	add_new_exchange_rate($supp_trans->currency, $supp_trans->tran_date, $supp_trans->ex_rate);

	foreach ($taxes as $n => $taxitem) {
		$taxes[$n]['Value'] =  round2($taxitem['Value'], user_price_dec());
		$tax_total += $taxes[$n]['Value'];
	}

	$invoice_items_total = $supp_trans->get_items_total();

	$item_added_tax = 0;
	if (!$supp_trans->tax_included) {
		$taxes = $supp_trans->get_taxes($supp_trans->tax_group_id);
		foreach ($taxes as $n => $taxitem)
			$item_added_tax += isset($taxitem['Override']) ? $taxitem['Override'] : round2($taxitem['Value'], user_price_dec());
	}

	if ($trans_type == ST_SUPPCREDIT) {
		// let's negate everything because it's a credit note
		$invoice_items_total = -$invoice_items_total;
		$tax_total = -$tax_total;
		$supp_trans->ov_discount = -$supp_trans->ov_discount; // this isn't used at all...
		$item_added_tax = -$item_added_tax;
	}

	$date_ = $supp_trans->tran_date;
	$ex_rate = get_exchange_rate_from_home_currency($supp_trans->currency, $date_);

	/*First insert the invoice into the supp_trans table*/
	$invoice_id = write_supp_trans($trans_type, 0, $supp_trans->supplier_id, $date_, $supp_trans->due_date, $supp_trans->reference, $supp_trans->supp_reference, $invoice_items_total, $item_added_tax, $supp_trans->ov_discount, '', 0, $supp_trans->tax_included);

	$replacement_expected = $trans_type == ST_SUPPCREDIT && !empty($supp_trans->replacement_expected) && count($supp_trans->grn_items) > 0;
	if ($replacement_expected)
		\Notrinos\Purchasing\CreditReplacement::remember((int)$invoice_id, (int)$supp_trans->supplier_id);

	if ($trans_no)
		move_trans_attachments($trans_type, $trans_no, $invoice_id);

	$supp_trans->trans_no = $invoice_id;
	if ($trans_type == ST_SUPPCREDIT)
		purchasing_credit_record_header($invoice_id, $classification_plan, array('items' => $invoice_items_total,
			'tax' => $tax_total, 'discount' => $supp_trans->ov_discount),
			array('currency' => $supp_trans->currency, 'rate' => $ex_rate));
	else
		purchasing_receipt_record_header($trans_type, $invoice_id, $classification_plan);

	$total = 0;

	/* Now the TAX account */
	$taxes = $supp_trans->get_taxes($supp_trans->tax_group_id, 0, false);
	$net_diff = 0;

	foreach ($taxes as $taxitem) {
		if ($taxitem['Net'] != 0) {
			if (isset($taxitem['Override'])) {
				if ($supp_trans->tax_included) { // if tax included, fix net amount to preserve overall line price
					$net_diff += $taxitem['Override'] - $taxitem['Value'];
					$taxitem['Net'] -= $taxitem['Override'] - $taxitem['Value'];
				}
				$taxitem['Value'] = $taxitem['Override'];
			}
			add_trans_tax_details($trans_type, $invoice_id, $taxitem['tax_type_id'], $taxitem['rate'], $supp_trans->tax_included, $taxitem['Value'], $taxitem['Net'], $ex_rate, $date_, $supp_trans->supp_reference, TR_INPUT);

			if (isset($taxitem['purchasing_gl_code'])) {
				if ($trans_type == ST_SUPPCREDIT)
					$taxitem['Value'] = -$taxitem['Value'];
				$total += add_gl_trans_supplier($trans_type, $invoice_id, $date_, $taxitem['purchasing_gl_code'], $dim, $dim2, $taxitem['Value'], $supp_trans->supplier_id, 'A general ledger transaction for the tax amount could not be added');
			}
		}
	}
	if ($trans_type == ST_SUPPCREDIT)
		$net_diff = -$net_diff;

	/* Now the AP account */
	$total += add_gl_trans_supplier($trans_type, $invoice_id, $date_, $supplier['payable_account'], $dim, $dim2, -($invoice_items_total +  $item_added_tax + $supp_trans->ov_discount), $supp_trans->supplier_id, 'The general ledger transaction for the control total could not be added');

	$to_allocate = ($invoice_items_total + $item_added_tax + $supp_trans->ov_discount);

	foreach ($supp_trans->gl_codes as $gl_index => $entered_gl_code) {
		/*GL Items are straight forward - just do the debit postings to the GL accounts specified -
		the credit is to creditors control act  done later for the total invoice value + tax*/

		if ($trans_type == ST_SUPPCREDIT)
			$entered_gl_code->amount = -$entered_gl_code->amount;

		$memo_ = $entered_gl_code->memo_;
		$total += add_gl_trans_supplier($trans_type, $invoice_id, $date_, $entered_gl_code->gl_code, $entered_gl_code->gl_dim, $entered_gl_code->gl_dim2, $entered_gl_code->amount, $supp_trans->supplier_id, '', 0, $memo_);

		$gl_detail_id = add_supp_invoice_gl_item($trans_type, $invoice_id, $entered_gl_code->gl_code, $entered_gl_code->amount, $memo_, $entered_gl_code->gl_dim, $entered_gl_code->gl_dim2);
		if ($trans_type == ST_SUPPCREDIT)
			purchasing_credit_record_gl_line($entered_gl_code, $invoice_id, $gl_index, $gl_detail_id, $classification_plan);
		else
			purchasing_receipt_record_gl_line($entered_gl_code, $invoice_id, $gl_index, $gl_detail_id, $classification_plan);

		// store tax details if the gl account is a tax account
		if ($trans_type == ST_SUPPCREDIT)
			$entered_gl_code->amount = -$entered_gl_code->amount;
		add_gl_tax_details($entered_gl_code->gl_code, $trans_type, $invoice_id, $entered_gl_code->amount, $ex_rate, $date_, $supp_trans->supp_reference, $supp_trans->tax_included);
	}

	$clearing_act = get_company_pref('grn_clearing_act');
	foreach ($supp_trans->grn_items as $line_no => $entered_grn) {

		// moved this line up to calculate the taxfree price.
    	$taxfree_line = get_tax_free_price_for_item($entered_grn->item_code, $entered_grn->this_quantity_inv * $entered_grn->chg_price, $supp_trans->tax_group_id, $supp_trans->tax_included) - $net_diff;
    	$net_diff = 0;

		if ($trans_type == ST_SUPPCREDIT) {
			$entered_grn->this_quantity_inv = -$entered_grn->this_quantity_inv;
			set_grn_item_credited($entered_grn, $supp_trans->supplier_id, $invoice_id, $date_, $taxfree_line, $replacement_expected);
		}

		// For tax included pricelist the net price is calculated down from tax_included price.
		// To avoid rounding errors we have to operate on line value instead of price
		// Additionally we have to take into account differences in net value
		// due to variations in tax calculations on supplier side. More over there is no direct relation between
		// taxes and sales accounts, so we add net_diff just to first posted net value. This is _ugly_hack_
		// which save us from rewriting whole routine, and works right only for small tax differences.

		$line_tax = get_full_price_for_item($entered_grn->item_code, $entered_grn->this_quantity_inv * $entered_grn->chg_price, $supp_trans->tax_group_id, $supp_trans->tax_included) - $taxfree_line;

		$stock_gl_code = get_stock_gl_code($entered_grn->item_code);

		// DIM-FND-005: the expense/GRN line adds the item default only after the supplier
		// default; an explicit unassigned header still wins over both.
		$dim = dimension_resolution_document_value(dimension_resolution_document_axis('purchasing',
			$supp_trans->dimension, $supplier['dimension_id'], $stock_gl_code['dimension_id'], 1,
			dimension_resolution_document_intent($supp_trans, 1)));
		$dim2 = dimension_resolution_document_value(dimension_resolution_document_axis('purchasing',
			$supp_trans->dimension2, $supplier['dimension2_id'], $stock_gl_code['dimension2_id'], 2,
			dimension_resolution_document_intent($supp_trans, 2)));
		// DIM-PUR-003: a snapshotted line posts with its immutable pair; the item default above
		// remains only for a legacy line.
		$planned_pair = dimension_source_revision_plan_line_pair($classification_plan, $line_no);
		if ($planned_pair !== null) {
			$dim = $planned_pair[1];
			$dim2 = $planned_pair[2];
		}
		if ($trans_type == ST_SUPPCREDIT) {
			$iv_act = (is_inventory_item($entered_grn->item_code) ? $stock_gl_code['inventory_account'] : ($supplier['purchase_account'] ? $supplier['purchase_account'] : $stock_gl_code['cogs_account']));
			// DIM-PUR-004: $taxfree_line is the positive credited value (it is computed before the credit
			// quantity is negated), so the stock/expense leg of a credit must post its negation. Posted
			// positive it left a rounding plug of twice the line value on an unclassified row.
			$total += add_gl_trans_supplier($trans_type, $invoice_id, $date_, $iv_act, $dim, $dim2, -$taxfree_line, $supp_trans->supplier_id);
		}
		else {
			// -------------- if price changed since po received.
			$iv_act = is_inventory_item($entered_grn->item_code) ? ($clearing_act ? $clearing_act : $stock_gl_code['inventory_account']) : ($supplier['purchase_account'] ? $supplier['purchase_account'] : $stock_gl_code['cogs_account']);
			$old = update_supp_received_items_for_invoice($entered_grn->id, $entered_grn->po_detail_item, $entered_grn->this_quantity_inv, $entered_grn->chg_price);

			// Since the standard cost is always calculated on basis of the po unit_price,
			// this is also the price that should be the base of calculating the price diff.
			// In cases where there is two different po invoices on the same delivery with different unit prices this will not work either

			$old_price = $old[2];

			$old_date = sql2date($old[1]);
			if (!is_inventory_item($entered_grn->item_code))
				$total += add_gl_trans_supplier($trans_type, $invoice_id, $date_, $iv_act,
					$dim, $dim2, $taxfree_line, $supp_trans->supplier_id);
			else {
				$ex_rate = get_exchange_rate_from_home_currency($supp_trans->currency, $old_date);
				$old_value = get_tax_free_price_for_item($entered_grn->item_code, $entered_grn->this_quantity_inv * $old_price, $supp_trans->tax_group_id, $supp_trans->tax_included);

				$currency = get_supplier_currency($supp_trans->supplier_id);

				$total += add_gl_trans_supplier($trans_type, $invoice_id, $date_, $iv_act, $dim, $dim2, $old_value, $supp_trans->supplier_id, '', $ex_rate);
				$diff = get_diff_in_home_currency($supp_trans->supplier_id, $old_date, $date_, $old_value, $taxfree_line);

				$mat_cost = update_average_material_cost(null, $entered_grn->item_code, $diff/$entered_grn->this_quantity_inv, $entered_grn->this_quantity_inv, null, true);

				//Add GL transaction for GRN Provision in case of difference
				if ($diff != 0) {
					$total += add_gl_trans($trans_type, $invoice_id, $date_, $stock_gl_code['inventory_account'], $dim, $dim2, 'GRN Provision', $diff, null, null, null, 'The general ledger transaction could not be added for the GRN of the inventory item');

					//If QOH is 0 or negative then update_average_material_cost will be skipped
					//Thus difference in PO and Supp Invoice should be handled separately
					$qoh = get_qoh_on_date($entered_grn->item_code);
					if ($qoh <= 0) {
						global $Refs;

						$id = get_next_trans_no(ST_JOURNAL);
						$ref = $Refs->get_next(ST_JOURNAL, null, $date_);
						add_journal(ST_JOURNAL, $id, $diff, $date_, get_company_currency(), $ref);
						$stock_id = $entered_grn->item_code;
						$memo = _('Supplier invoice adjustment for zero inventory of ').$stock_id.' '._('Invoice').' '.$supp_trans->reference;
						//Reverse the inventory effect if $qoh <=0
						add_gl_trans_std_cost(ST_JOURNAL, $id, $date_, $stock_gl_code['inventory_account'], $dim, $dim2, $memo, -$diff);
						//GL Posting to inventory adjustment account
						add_gl_trans_std_cost(ST_JOURNAL, $id, $date_, $stock_gl_code['adjustment_account'], $dim, $dim2, $memo, $diff);

						add_audit_trail(ST_JOURNAL, $id, $date_);
						add_comments(ST_JOURNAL, $id, $date_, $memo);
						$Refs->save(ST_JOURNAL, $id, $ref);
					}
				}
			}
			add_or_update_purchase_data($supp_trans->supplier_id, $entered_grn->item_code, $entered_grn->chg_price); 
			if (function_exists('update_last_purchase_price'))
				update_last_purchase_price($supp_trans->supplier_id, $entered_grn->item_code, $entered_grn->chg_price, $date_);
		}
		update_purchase_value($entered_grn->item_code, $entered_grn->chg_price * $ex_rate);
		$grn_detail_id = add_supp_invoice_item($trans_type, $invoice_id, $entered_grn->item_code, $entered_grn->item_description, 0, 	$entered_grn->chg_price, $line_tax/$entered_grn->this_quantity_inv, $entered_grn->this_quantity_inv, $entered_grn->id, $entered_grn->po_detail_item, '',
			$planned_pair !== null ? $planned_pair[1] : 0, $planned_pair !== null ? $planned_pair[2] : 0);
		if ($trans_type == ST_SUPPCREDIT)
			purchasing_credit_record_line($entered_grn, $invoice_id, $line_no, $grn_detail_id, $classification_plan);
		else
			purchasing_receipt_record_line($entered_grn, $trans_type, $invoice_id, $line_no, $grn_detail_id, $classification_plan);
	} /* end of GRN postings */
	if ($trans_type == ST_SUPPCREDIT)
		\Notrinos\Inventory\RegulatedCorrections::returnToSupplier(ST_SUPPCREDIT, $invoice_id);

	/*Post a balance post if $total != 0 */
	add_gl_balance($trans_type, $invoice_id, $date_, -$total, PT_SUPPLIER, $supp_trans->supplier_id); // ??

	add_comments($trans_type, $invoice_id, $date_, $supp_trans->Comments);

	$Refs->save($trans_type, $invoice_id, $supp_trans->reference);

	// for credit issued to single invoice autoallocate amount
	if ($trans_type==ST_SUPPCREDIT && count($supp_trans->src_docs) == 1) {
		$invoice_no = key($supp_trans->src_docs);
		$invoice_alloc_balance = get_supp_trans_allocation_balance(ST_SUPPINVOICE, $invoice_no);
		if ($invoice_alloc_balance > 0) { //the invoice is not already fully allocated 

			$trans = get_supp_trans($invoice_id, ST_SUPPCREDIT);
			$total = -$trans['Total'];

			$allocate_amount = ($invoice_alloc_balance > $total) ? $total : $invoice_alloc_balance;

			/*Now insert the allocation record if > 0 */
			if ($allocate_amount != 0) {
				add_supp_allocation($allocate_amount, ST_SUPPCREDIT, $invoice_id, ST_SUPPINVOICE, $invoice_no, $supp_trans->supplier_id, $date_);
				update_supp_trans_allocation(ST_SUPPINVOICE, $invoice_no, $supp_trans->supplier_id);
				update_supp_trans_allocation(ST_SUPPCREDIT, $invoice_id, $supp_trans->supplier_id);

				exchange_variation(ST_SUPPCREDIT, $invoice_id, ST_SUPPINVOICE, $invoice_no, $date_, $allocate_amount, PT_SUPPLIER);
			}
		}
	}

	reallocate_payments($invoice_id, ST_SUPPINVOICE, $date_, $to_allocate, $allocs, $supp_trans->supplier_id);
	$supp_trans->trans_no = $invoice_id;

	$native_effects = $preserve_approved_intent ? direct_purchase_native_effect_state($trans_type, $invoice_id, $effect_context) : null;
	if ((int)$trans_type == ST_SUPPINVOICE && (!$skip_matching || !empty($options['record_matching'])) && function_exists('perform_3way_match')) {
		$post_match_result = perform_3way_match(
			(int)$trans_type,
			(int)$invoice_id,
			(int)$supp_trans->supplier_id,
			$supp_trans,
			1
		);
		if (function_exists('set_last_purch_match_result'))
			set_last_purch_match_result($post_match_result);
	} else {
		if (function_exists('clear_last_purch_match_result'))
			clear_last_purch_match_result();
	}

	hook_db_postwrite($supp_trans, $supp_trans->trans_type, $preserve_approved_intent);
	if ($preserve_approved_intent && (supplier_invoice_approved_intent($supp_trans) !== $approved_intent
		|| (string)$supp_trans->trans_no !== (string)$invoice_id))
		throw new RuntimeException('Approved direct invoice intent changed at completion.');
	if ($preserve_approved_intent)
		direct_purchase_assert_native_effects($native_effects,
			direct_purchase_native_effect_state($trans_type, $invoice_id, $effect_context));
	commit_transaction();
	if ((int)$trans_type == ST_SUPPINVOICE && function_exists('get_purch_agreement_ids_for_po_detail_items')
		&& function_exists('update_agreement_fulfillment')) {
		$po_detail_item_ids = array();
		foreach ($supp_trans->grn_items as $entered_grn) {
			if (!empty($entered_grn->po_detail_item))
				$po_detail_item_ids[] = (int)$entered_grn->po_detail_item;
		}

		$agreement_ids = get_purch_agreement_ids_for_po_detail_items($po_detail_item_ids);
		foreach ($agreement_ids as $agreement_id)
			update_agreement_fulfillment((int)$agreement_id);
	}

	return $invoice_id;
}

//
// get all the invoices/credits for a given PO - quite long route to get there !
//
function get_po_invoices_credits($po_number) {
	$sql = "SELECT DISTINCT trans.trans_no, trans.type,	ov_amount+ov_discount+ov_gst AS Total, trans.tran_date
		FROM ".TB_PREF."supp_trans trans,"
			.TB_PREF."supp_invoice_items line,"
			.TB_PREF."purch_order_details poline,"
			.TB_PREF."purch_orders po
		WHERE line.supp_trans_no = trans.trans_no
			AND line.supp_trans_type = trans.type
			AND line.po_detail_item_id = poline.po_detail_item
			AND po.supplier_id = trans.supplier_id
			AND po.order_no = poline.order_no
			AND poline.order_no = ".db_escape($po_number);

	return db_query($sql, 'The invoices/credits for the po '.$po_number.' could not be retreived');
}

//
// Retrieve tax ovverides from tax register.
//
function get_tax_overrides($trans_type, $trans_no) {
	$tax_overrides = array();
	$sql = "SELECT amount, tax_type_id as id, rate
		FROM ".TB_PREF."trans_tax_details details
		WHERE trans_type=".db_escape($trans_type)." AND trans_no=".db_escape($trans_no)
		." AND amount>0"; // skip reposting of nondeductible VAT

	$result = db_query($sql, 'Cannot retrieve tax overrides');
	while($row = db_fetch($result)) {
		$tax_overrides[$row['id']] = $row['amount'];
	}

	return $tax_overrides;
}

function read_supp_invoice($trans_no, $trans_type, &$supp_trans) {
	$sql = "SELECT trans.*, supp_name, dimension_id, dimension2_id, curr_code
		FROM ".TB_PREF."supp_trans trans,".TB_PREF."suppliers sup WHERE trans_no = ".db_escape($trans_no)." AND type = ".db_escape($trans_type)." AND sup.supplier_id=trans.supplier_id";

	$result = db_query($sql, 'Cannot retreive a supplier transaction');

	if (db_num_rows($result) == 1) {
		$trans_row = db_fetch($result);

		$supp_trans->supplier_id = $trans_row['supplier_id'];
		$supp_trans->supplier_name = $trans_row['supp_name'];
		$supp_trans->tran_date = sql2date($trans_row['tran_date']);
		$supp_trans->due_date = sql2date($trans_row['due_date']);
		$supp_trans->Comments = get_comments_string($trans_type, $trans_no);
		$supp_trans->reference = $trans_row['reference'];
		$supp_trans->supp_reference = $trans_row['supp_reference'];
		$supp_trans->ov_amount = $trans_row['ov_amount'];
		$supp_trans->ov_discount = $trans_row['ov_discount'];
		$supp_trans->ov_gst = $trans_row['ov_gst'];
		$supp_trans->tax_included = $trans_row['tax_included'];
		$supp_trans->dimension = $trans_row['dimension_id'];
		$supp_trans->dimension2 = $trans_row['dimension2_id'];
		$supp_trans->currency = $trans_row['curr_code'];
		if ($trans_type == ST_SUPPCREDIT)
			$supp_trans->replacement_expected = \Notrinos\Purchasing\CreditReplacement::isExpected($trans_row['custom_data']);

		$id = $trans_row['trans_no'];

		$result = get_supp_invoice_items($trans_type, $id);

		if (db_num_rows($result) > 0) {

			while ($details_row = db_fetch($result)) {

				if ($details_row['gl_code'] == 0)
					$supp_trans->add_grn_to_trans($details_row['grn_item_id'], $details_row['po_detail_item_id'], $details_row['stock_id'], $details_row['description'], $details_row['qty_recd'], $details_row['quantity_inv'], ($trans_type == ST_SUPPCREDIT ? -1 : 1) * $details_row['quantity'], 0, $details_row['FullUnitPrice'], 0, 0); // SUPPCREDIT quantities are stored negative in database
				else
					$supp_trans->add_gl_codes_to_trans($details_row['gl_code'], get_gl_account_name($details_row['gl_code']), $details_row['dimension_id'], $details_row['dimension2_id'], $details_row['FullUnitPrice'], $details_row['memo_']);
			}
			$supp_trans->tax_overrides = get_tax_overrides($trans_type, $trans_no);
		}
		else
			return display_db_error('Invalid supptrans details for supptrans number : '.$trans_no.' and type : '.$trans_type, $sql, true);

	}
	else
		return display_db_error('Invalid supptrans number : '.$trans_no.' and type : '.$trans_type, $sql, true);
}

function get_matching_invoice_item($stock_id, $po_item_id) {
	$sql = "SELECT *, tran_date
		FROM ".TB_PREF."supp_invoice_items,".TB_PREF."supp_trans
		WHERE supp_trans_type = ".ST_SUPPINVOICE." AND stock_id = ".db_escape($stock_id)." AND po_detail_item_id = ".db_escape($po_item_id)." AND supp_trans_no = trans_no";
	$result = db_query($sql, 'Cannot retreive supplier transaction detail records');
	return db_fetch($result);  
}

function void_supp_invoice($type, $type_no) {
	begin_transaction();
	if ((int) $type === ST_SUPPINVOICE && \Notrinos\Purchasing\LandedCost::blocksVoid((int) $type, (int) $type_no)) {
		cancel_transaction();
		display_error(_('Reverse the landed cost allocation before voiding or replacing this invoice.'));
		return false;
	}

	$trans = get_supp_trans($type_no, $type);
	$replacement_expected = (int)$type === ST_SUPPCREDIT && \Notrinos\Purchasing\CreditReplacement::isExpected($trans['custom_data']);
	$refusal = $replacement_expected ? \Notrinos\Purchasing\CreditReplacement::voidRefusal((int)$type_no) : null;
	if ($refusal !== null) {
		cancel_transaction();
		display_error($refusal);
		return false;
	}

	hook_db_prevoid($type, $type_no);

	void_bank_trans($type, $type_no, true);

	void_gl_trans($type, $type_no, true);

	void_supp_allocations($type, $type_no);

	void_supp_trans($type, $type_no);

	$result = get_supp_invoice_items($type, $type_no);

	// now remove this invoice/credit from any GRNs/POs that it's related to
	if (db_num_rows($result) > 0) {
		$date_ = Today();
		while ($details_row = db_fetch($result)) {
			if ((int)$details_row['grn_item_id'] > 0) {// it can be empty for GL items
				
				$old = update_supp_received_items_for_invoice($details_row['grn_item_id'],
					$details_row['po_detail_item_id'], -$details_row['quantity'], $details_row['FullUnitPrice']); 
				
				$old_date = sql2date($old[1]);
				
				$batch = get_grn_batch_from_item($details_row['grn_item_id']);	
				$grn = get_grn_batch($batch);
				if ($type == ST_SUPPCREDIT) { // credit note Must restore the po and grn
					// We must get the corresponding invoice item to check for price chg.
					$match = get_matching_invoice_item($details_row['stock_id'], $details_row['po_detail_item_id']);

					$sql = "UPDATE ".TB_PREF."purch_order_details SET ".($replacement_expected ? '' : "quantity_ordered = quantity_ordered + ".-$details_row['quantity'].", ");
					if ($match !== false)
						$sql .= "act_price=".$match['unit_price'].", ";
					$sql .= "quantity_received = quantity_received + ".-$details_row['quantity']." WHERE po_detail_item = ".$details_row['po_detail_item_id'];
					$grn_sql = "UPDATE ".TB_PREF."grn_items SET qty_recd=qty_recd+".-$details_row['quantity']." WHERE id=".$details_row['grn_item_id'];
					purchase_document_dimension_guard(array('purch_order_details'=>array($details_row['po_detail_item_id']), 'grn_items'=>array($details_row['grn_item_id'])),
						function() use ($sql, $grn_sql) {
							return db_query($sql, 'a purchase order details record could not be updated. This receipt of goods has not been processed ')
								&& db_query($grn_sql, 'a grn item record could not be updated');
						});
					\Notrinos\Warehouse\MaterialPurchaseReceipts::reconcile($grn['purch_order_no']);
				}
				else {
					$diff = get_diff_in_home_currency($grn['supplier_id'], $old_date, sql2date($trans['tran_date']), $old[2], $details_row['FullUnitPrice']);
					// Only adjust the avg for the diff
					$mat_cost = update_average_material_cost(null, $details_row['stock_id'], $diff, -$details_row['quantity'], $old_date, true);
						
					//Reverse effect
					//If QOH is 0 or negative then update_average_material_cost will be skipped
					//Thus difference in PO and Supp Invoice should be handled separately
					
					$qoh = get_qoh_on_date($details_row['stock_id']);
					if ($diff*$details_row['quantity'] !=0 && $qoh <= 0) {
						global $Refs;

						//Post a journal entry
						$id = get_next_trans_no(ST_JOURNAL);
						$ref = $Refs->get_next(ST_JOURNAL, null, $date_);
						add_journal(ST_JOURNAL, $id, $details_row['quantity'] * $diff, $old_date, get_company_currency(), $ref);
						$stock_id = $details_row['stock_id'];
						$stock_gl_code = get_stock_gl_code($stock_id);
						$memo = 'Reversing Supplier invoice adjustment for zero inventory of '.$stock_id.' Invoice: '.$trans['reference'];
						//Reverse the inventory effect if $qoh <=0
						add_gl_trans_std_cost(ST_JOURNAL, $id, $old_date, $stock_gl_code['inventory_account'], $details_row['dimension_id'], $details_row['dimension2_id'], $memo, $details_row['quantity'] * $diff);
						//GL Posting to inventory adjustment account
						add_gl_trans_std_cost(ST_JOURNAL, $id, $old_date, $stock_gl_code['adjustment_account'], $details_row['dimension_id'], $details_row['dimension2_id'], $memo, -$details_row['quantity'] * $diff);
						
						add_audit_trail(ST_JOURNAL, $id, $old_date);
						add_comments(ST_JOURNAL, $id, $old_date, $memo);
						$Refs->save(ST_JOURNAL, $id, $ref);
					}
				}
			}
		}
	}

	if ($type == ST_SUPPCREDIT) { // void the credits in stock moves
		void_stock_move($type, $type_no);
		\Notrinos\Inventory\RegulatedCorrections::supplierCreditVoided($type_no);
	}
	void_supp_invoice_items($type, $type_no);
	void_trans_tax_details($type, $type_no);

	commit_transaction();
	return true;
}

function get_gl_account_info($acc) {
	$sql = "SELECT account_code, account_name FROM ".TB_PREF."chart_master WHERE account_code=".db_escape($acc);
	return db_query($sql, 'get account information');
}

function is_reference_already_there($supplier_id, $supp_reference, $trans_no=0) {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."supp_trans WHERE supplier_id="
		.db_escape($supplier_id) . " AND supp_reference=" 
		.db_escape($supp_reference) 
		. " AND ov_amount!=0"; // ignore voided invoice references
	if ($trans_no)
		$sql .= " AND trans_no!=".(int)$trans_no;
	$result=db_query($sql, 'The sql to check for the previous entry of the same invoice failed');

	$myrow = db_fetch_row($result);
	return $myrow[0] > 0;
}

function remove_not_invoice_item($id) {
	begin_transaction();

	$myrow = get_grn_item_detail($id);

	$grn = get_grn_batch($myrow['grn_batch_id']);

	$supp = suppliers_entity::find($grn['supplier_id']);

	if (!$myrow)
		dimension_financial_reference_failure();
	$sql = "UPDATE ".TB_PREF."purch_order_details SET quantity_received = qty_invoiced, quantity_ordered = qty_invoiced WHERE po_detail_item = ".$myrow["po_detail_item"];
	$grn_sql = "UPDATE ".TB_PREF."grn_items SET qty_recd = quantity_inv WHERE id = ".$myrow["id"];
	// Removing the uninvoiced remainder keeps retained PO-line/receipt metadata exactly.
	purchase_document_dimension_guard(array('purch_order_details'=>array($myrow['po_detail_item']),
		'grn_batch'=>array($myrow['grn_batch_id']), 'grn_items'=>array($myrow['id'])),
		function() use ($sql, $grn_sql) {
			return db_query($sql, 'The quantity invoiced of the purchase order line could not be updated')
				&& db_query($grn_sql, 'The quantity invoiced off the items received record could not be updated');
		});

	\Notrinos\Warehouse\MaterialPurchaseReceipts::reconcile($grn['purch_order_no']);
	update_average_material_cost($grn['supplier_id'], $myrow['item_code'], $myrow['unit_price'], -$myrow['QtyOstdg'], Today());

	$price = $myrow['unit_price'];
	if ($supp['tax_included'])
		$price = get_tax_free_price_for_item($myrow['item_code'], $myrow['unit_price'], $supp['tax_group_id'], $supp['tax_included']);        

	// --- Advanced Inventory: serial/batch tracking for GRN removal ---
	$extended = array();
	$serial_batch_db_path = dirname(dirname(dirname(dirname(__FILE__))))
		. '/inventory/includes/db/serial_batch_db.inc';
	if (file_exists($serial_batch_db_path)) {
		include_once($serial_batch_db_path);
		$tracking_mode = get_item_tracking_mode($myrow['item_code']);

		if ($tracking_mode !== 'none') {
			if (isset($myrow['batch_id']) && $myrow['batch_id']) {
				$extended['batch_id'] = (int)$myrow['batch_id'];
			}
			if (isset($myrow['serial_numbers_json']) && !empty($myrow['serial_numbers_json'])) {
				$serial_ids = function_exists('get_grn_serial_ids_from_json')
					? get_grn_serial_ids_from_json($myrow['serial_numbers_json'], $myrow['item_code'])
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
		add_stock_move_extended(ST_SUPPRECEIVE, $myrow['item_code'], $myrow['grn_batch_id'],
			$grn['loc_code'], sql2date($grn['delivery_date']), '',
			-$myrow['QtyOstdg'], $myrow['std_cost_unit'], $price, $extended);
	} else {
		add_stock_move(ST_SUPPRECEIVE, $myrow['item_code'], $myrow['grn_batch_id'],
			$grn['loc_code'], sql2date($grn['delivery_date']), '',
			-$myrow['QtyOstdg'], $myrow['std_cost_unit'], $price);
	}

	// --- Advanced Inventory: WMS GRN removal tracking ---
	$wms_ops_path = dirname(dirname(dirname(dirname(__FILE__))))
		. '/inventory/warehouse/includes/warehouse_operations.inc';
	if (file_exists($wms_ops_path)) {
		include_once($wms_ops_path);
		if (function_exists('process_grn_removal_tracking')) {
			$refusal = process_grn_removal_tracking($myrow, $grn, -$myrow['QtyOstdg']);
			if ($refusal !== '') {
				cancel_transaction();
				display_error($refusal);
				return false;
			}
		}
	}

	$clearing_act = get_company_pref('grn_clearing_act');
	if ($clearing_act) {    // otherwise GRN clearing account is not used
		if (is_inventory_item($myrow['item_code'])) {
			$total = 0;
			$stock_gl_code = get_stock_gl_code($myrow['item_code']);
			$date = sql2date($grn['delivery_date']);
			$total += add_gl_trans_supplier(ST_SUPPRECEIVE, $myrow['grn_batch_id'], $date, $stock_gl_code['inventory_account'], $stock_gl_code['dimension_id'], $stock_gl_code['dimension2_id'], -$myrow['QtyOstdg'] * $price, $grn['supplier_id'], '', 0, _('GRN Removal'));
			$total += add_gl_trans_supplier(ST_SUPPRECEIVE, $myrow['grn_batch_id'], $date, $clearing_act, 0, 0, -$total, null, '', 0, _('GRN Removal'));
		}
	}

	return commit_transaction();
}

function find_src_invoices($cart) {
	$invoices = $po_ids = array();
	foreach($cart->grn_items as $item)
		$po_ids[] = "'$item->po_detail_item'";	// credit item lines

	if (count($po_ids)) {
		$sql = "SELECT DISTINCT trans.trans_no, trans.reference, trans.supp_reference
			FROM ".TB_PREF."supp_invoice_items items
			LEFT JOIN ".TB_PREF."supp_trans trans ON trans.trans_no=items.supp_trans_no AND trans.`type`=items.supp_trans_type
			WHERE items.po_detail_item_id IN (" . implode(',', $po_ids). ")"." AND items.supp_trans_type=20";
		$result = db_query($sql, 'cannot find source invoice details');
		while ($rec = db_fetch($result)) {
			$invoices[$rec['trans_no']] = $rec['supp_reference'];
		}
	}
	return $invoices;
}
