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

require_once __DIR__.'/purchasing_credit_payment_classification_db.inc';

/** Post a native payment; an approved direct invoice can require exact native-effect custody. */
function write_supp_payment($trans_no, $supplier_id, $bank_account, $date_, $ref, $supp_amount, $supp_discount, $memo_, $bank_charge=0, $bank_amount=0, $dimension=0, $dimension2=0, $preserve_approved_intent=false) {
	global $Refs;

	// DIM-PUR-004: the payment's own settlement classification is validated before the first native row.
	// A company without the companion revision schema posts exactly as before (plan === null).
	$classification_plan = purchasing_payment_plan($dimension, $dimension2, $date_);

	begin_transaction();
	$args = array_slice(func_get_args(), 0, 12);
	while (count($args) < 12)
		$args[] = 0;
	$args = (object)array_combine(array('trans_no', 'supplier_id', 'bank_account', 'date_', 'ref', 'supp_amount', 'supp_discount', 'memo_', 'bank_charge', 'bank_amount', 'dimension', 'dimension2'), $args);
	$args->trans_no = 0;
	if ($preserve_approved_intent) {
		include_once(dirname(__FILE__).'/direct_purchase_integrity_db.inc');
		$effect_context = direct_purchase_effect_context();
		$approved_args = get_object_vars($args);
	}
	hook_db_prewrite( $args, ST_SUPPAYMENT);
	if ($preserve_approved_intent && (direct_purchase_effect_context() !== $effect_context
		|| array_intersect_key(get_object_vars($args), $approved_args) !== $approved_args))
		throw new RuntimeException('Approved direct payment intent changed before posting.');

	if ($trans_no != 0) {
		delete_comments(ST_SUPPAYMENT, $trans_no);
		void_bank_trans(ST_SUPPAYMENT, $trans_no, true);
		void_gl_trans(ST_SUPPAYMENT, $trans_no, true);
		void_supp_allocations(ST_SUPPAYMENT, $trans_no, $date_);
	}

	$bank = get_bank_account($bank_account);

	if (!$bank_amount) { // auto 
		$rate = get_exchange_rate_from_to(get_supplier_currency($supplier_id), $bank['bank_curr_code'], $date_ );
		$bank_amount = $supp_amount/$rate;
	}
	$rate = $bank['bank_curr_code'] == get_company_currency() ? $bank_amount/$supp_amount : 0;

	// Create a supp_trans entry for the supplier payment
	$payment_id = write_supp_trans(ST_SUPPAYMENT, 0, $supplier_id, $date_, $date_, $ref, '', -$supp_amount, 0, -$supp_discount, '', $rate);
	try {
		purchasing_payment_record($payment_id, $classification_plan, array('amount' => $supp_amount,
			'discount' => $supp_discount, 'charge' => $bank_charge, 'bank_amount' => $bank_amount));
	}
	catch (DimensionFinancialReferenceWriteException $exception) {
		cancel_transaction();
		throw $exception;
	}

	// Now debit creditors account with payment + discount
	$total = 0;
	$supplier_accounts = get_supplier_accounts($supplier_id);
	$total += add_gl_trans_supplier(ST_SUPPAYMENT, $payment_id, $date_, $supplier_accounts['payable_account'], $dimension, $dimension2, $supp_amount + $supp_discount, $supplier_id, '', $rate);

	// Now credit discount received account with discounts
	if ($supp_discount != 0)
		$total += add_gl_trans_supplier(ST_SUPPAYMENT, $payment_id, $date_, $supplier_accounts['payment_discount_account'], $dimension, $dimension2, -$supp_discount, $supplier_id, '', $rate);

	if ($bank_charge != 0) {
		$charge_act = get_company_pref('bank_charge_act');
		$total += add_gl_trans(ST_SUPPAYMENT, $payment_id, $date_, $charge_act, $dimension, $dimension2, '', $bank_charge, $bank['bank_curr_code']);
	}

	$total += add_gl_trans(ST_SUPPAYMENT, $payment_id, $date_, $bank['account_code'], $dimension, $dimension2, '', -($bank_amount + $bank_charge), $bank['bank_curr_code'], PT_SUPPLIER, $supplier_id);

	// Post a balance post if $total != 0 due to variance in AP and bank posted values
	$total = round2($total, user_price_dec()); // adding the rounded lines leaves a remainder far below a cent
	if ($total != 0) {
		// One currency, or a payment rate taken from the bank amount, leaves only a rounding difference.
		$variance_act = $rate == 0 && $bank['bank_curr_code'] != get_supplier_currency($supplier_id)
			? \Notrinos\Accounting\AccountingMethods::exchangeDifferenceAccount(-$total) : get_company_pref('exchange_diff_act');
		add_gl_trans(ST_SUPPAYMENT, $payment_id, $date_, $variance_act, $dimension, $dimension2, '', -$total, null, PT_SUPPLIER,  $supplier_id);
	}

	// now enter the bank_trans entry
	add_bank_trans(ST_SUPPAYMENT, $payment_id, $bank_account, $ref, $date_, -($bank_amount + $bank_charge), PT_SUPPLIER, $supplier_id);

	add_comments(ST_SUPPAYMENT, $payment_id, $date_, $memo_);

	$Refs->save(ST_SUPPAYMENT, $payment_id, $ref);

	$args->trans_no = $payment_id;
	if ($preserve_approved_intent) {
		$approved_args['trans_no'] = $payment_id;
		$native_effects = direct_purchase_native_effect_state(ST_SUPPAYMENT, $payment_id, $effect_context);
	}
	hook_db_postwrite($args, ST_SUPPAYMENT);
	if ($preserve_approved_intent) {
		if (array_intersect_key(get_object_vars($args), $approved_args) !== $approved_args)
			throw new RuntimeException('Approved direct payment intent changed at completion.');
		direct_purchase_assert_native_effects($native_effects,
			direct_purchase_native_effect_state(ST_SUPPAYMENT, $payment_id, $effect_context));
	}

	commit_transaction();

	return $payment_id;
}

function void_supp_payment($type, $type_no) {
	begin_transaction();
	hook_db_prevoid($type, $type_no);

	void_bank_trans($type, $type_no, true);
	void_gl_trans($type, $type_no, true);
	void_supp_allocations($type, $type_no);
	void_supp_trans($type, $type_no);

	commit_transaction();
}
