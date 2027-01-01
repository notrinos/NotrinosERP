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
function add_exchange_variation($trans_no, $date_, $acc_id, $account, $currency, $person_type_id=null, $person_id='', $memo='') {
	if (is_company_currency($currency))
		return false;
	if ($date_ == null)
		$date_ = Today();
	$for_amount = 0;

	// We have to calculate all the currency accounts belonging to the GL account
	// upto $date_ and calculate with the exchange rates. And then compare with the GL account balance.
	$sql = "SELECT SUM(bt.amount) AS for_amount, ba.bank_curr_code 		
		FROM ".TB_PREF."bank_trans bt, ".TB_PREF."bank_accounts ba
		WHERE ba.id = bt.bank_act AND ba.account_code = ".db_escape($account)." AND bt.trans_date<='".date2sql($date_)."'
		GROUP BY ba.bank_curr_code";	
	$result = db_query($sql, "Transactions for bank account $acc_id could not be calculated");
	while ($row = db_fetch($result)) {
		if ($row['for_amount'] == 0)
			continue;
		$rate = get_exchange_rate_from_home_currency($row['bank_curr_code'], $date_);
		$for_amount += round2($row['for_amount'] * $rate, user_price_dec());
	}	
	$amount = get_gl_trans_from_to('', $date_, $account);
	$diff = $amount - $for_amount;
	if (floatcmp($diff,0)) {
		// generate journal entry // FIXME: use cart?
		global $Refs;

		begin_transaction();
		$trans_no = get_next_trans_no(ST_JOURNAL);
		$ref = $Refs->get_next(ST_JOURNAL, null, $date_);

		add_journal(ST_JOURNAL, $trans_no, $diff, $date_ , get_company_currency(), $ref, '', 1, $date_, $date_);
		$Refs->save(ST_JOURNAL, $trans_no, $ref);
		add_audit_trail(ST_JOURNAL, $trans_no, $date_);

		if ($person_type_id == null)
			$person_type_id = PT_MISC;
		// DIM-GL-002: the bank control leg is a non-P&L control (explicitly unassigned only on a
		// balance-sheet account); the exchange-difference leg is the declared FX account.
		add_gl_trans(ST_JOURNAL, $trans_no, $date_, $account, 0, 0, _('Exchange Variance'), -$diff, null, $person_type_id, $person_id, '', 0, null, 'non_pnl_control');
		add_gl_trans(ST_JOURNAL, $trans_no, $date_, \Notrinos\Accounting\AccountingMethods::exchangeDifferenceAccount($diff), 0, 0, _('Exchange Variance'), $diff, null, $person_type_id, $person_id, '', 0, null, 'fx_variance');

		if ($memo)
			add_comments(ST_JOURNAL, $trans_no, $date_, $memo);

		$Refs->save(ST_JOURNAL, $trans_no, $ref);
		add_audit_trail(ST_JOURNAL, $trans_no, $date_);

		commit_transaction();
		return true;
	}
	return false;
}

function add_cust_supp_revaluation($ledger_act, $ex_act, $date, $amount, $person_type_id, $person_id, $memo) {
	global $Refs;
	if ($amount == 0)
		return;

	begin_transaction();
	$trans_no = get_next_trans_no(ST_JOURNAL);
	$ref = $Refs->get_next(ST_JOURNAL);

	add_journal(ST_JOURNAL, $trans_no, $amount, $date, get_company_currency(), $ref, '', 1, $date, $date);
	$Refs->save(ST_JOURNAL, $trans_no, $ref);
	add_audit_trail(ST_JOURNAL, $trans_no, $date);

	// DIM-GL-002: the AR/AP ledger leg is a non-P&L control and the exchange-difference leg is the
	// declared FX account; both are explicitly unassigned automatic legs, never an economic pair.
	add_gl_trans(ST_JOURNAL, $trans_no, $date, $ledger_act, 0, 0, _('Exchange Variance'), $amount, null, $person_type_id, $person_id, '', 0, null, 'non_pnl_control');
	add_gl_trans(ST_JOURNAL, $trans_no, $date, $ex_act, 0, 0, _('Exchange Variance'), -$amount, null, $person_type_id, $person_id, '', 0, null, 'fx_variance');
	add_comments(ST_JOURNAL, $trans_no, $date, $memo);
	commit_transaction();
}

function get_cust_account_curr_balances($date) {

	$sql = "SELECT SUM(IF(t.type IN(". implode(',', array(ST_CUSTCREDIT, ST_CUSTPAYMENT, ST_BANKDEPOSIT, ST_JOURNAL))."),
		-(t.ov_amount + t.ov_gst + t.ov_freight + t.ov_freight_tax + t.ov_discount), 
		(t.ov_amount + t.ov_gst + t.ov_freight + t.ov_freight_tax + t.ov_discount))) AS amount,
		dt.debtor_no, dt.name, dt.curr_code, b.receivables_account
	FROM ".TB_PREF."debtor_trans t 
		LEFT JOIN ".TB_PREF."debtors_master dt ON t.debtor_no = dt.debtor_no
		LEFT JOIN ".TB_PREF."cust_branch b ON t.debtor_no = b.debtor_no
		LEFT JOIN ".TB_PREF."voided as v ON v.type = t.type and v.id=t.trans_no
	WHERE ISNULL(v.date_) AND t.type <> ".ST_CUSTDELIVERY." AND t.tran_date <= '".date2sql($date)."' 
		AND t.branch_code=b.branch_code AND dt.curr_code<>'".get_company_pref('curr_default')."' 
	GROUP BY t.debtor_no, b.receivables_account";

	return  db_query($sql, 'Open balances in foreign currency for cannot be retrieved');
}

function get_supp_account_curr_balances($date) {

	$sql = "SELECT SUM(-(t.ov_amount + t.ov_gst + t.ov_discount)) AS amount,
		supp.supplier_id, supp.supp_name, supp.curr_code, supp.payable_account
	FROM ".TB_PREF."supp_trans t 
		LEFT JOIN ".TB_PREF."suppliers supp ON t.supplier_id = supp.supplier_id
		LEFT JOIN ".TB_PREF."voided as v ON v.type = t.type and v.id=t.trans_no
	WHERE ISNULL(v.date_) AND t.tran_date <= '".date2sql($date)."' 
		AND supp.curr_code<>'".get_company_pref('curr_default')."' 
	GROUP BY t.supplier_id";

	return  db_query($sql, 'Open balances in foreign currency for cannot be retrieved');
}

function get_account_home_balance($person_id, $person_type, $rec_account, $to_date) {

	$sql = "SELECT SUM(amount) FROM ".TB_PREF."gl_trans  
	WHERE person_id=".db_escape($person_id)." AND account=".db_escape($rec_account)." 
	AND person_type_id=".(int)$person_type." AND tran_date <= ".db_escape(date2sql($to_date));

	$result = db_query($sql, "The AR/AP balance for customer $person_id could not be calculated");
	$row = db_fetch_row($result);
	return $row[0];
}

/*
*	Calculate and post currency accounts revaluation including foreign AP/AR
*/
function add_exchange_variation_all($date, $memo) {
	begin_transaction();
	$exchanged = false;
	$trans_no = get_next_trans_no(ST_JOURNAL);
	$sql = "SELECT * FROM ".TB_PREF."bank_accounts";
	$result = db_query($sql, 'could not retreive bank accounts');
	$b_num = 0;
	while ($myrow = db_fetch($result)) {
		if (add_exchange_variation($trans_no, $date, $myrow['id'], $myrow['account_code'],
			$myrow['bank_curr_code'], null, '', $memo))
		$b_num++;
	}

	// revaluation of customer/supplier currencies
	if ($date == null)
		$date = Today();
	$je = 0;
	// debtors
	$res = get_cust_account_curr_balances($date);
	
	while($row = db_fetch($res)) {
		$exrate = get_exchange_rate_from_home_currency($row['curr_code'], $date);
		$foreign = round2($row['amount']*$exrate, user_price_dec());
		$home = round2(get_account_home_balance($row['debtor_no'], PT_CUSTOMER, $row['receivables_account'], $date), user_price_dec());
		if ($foreign != $home) {
			$amount = $foreign - $home;	
			add_cust_supp_revaluation($row['receivables_account'], \Notrinos\Accounting\AccountingMethods::exchangeDifferenceAccount(-$amount), $date, $amount, PT_CUSTOMER,
				$row['debtor_no'], $memo);
			$je++;	
		}
	}
	// creditors
	$res = get_supp_account_curr_balances($date);
	
	while($row = db_fetch($res)) {
		$exrate = get_exchange_rate_from_home_currency($row['curr_code'], $date);
		$foreign = round2($row['amount']*$exrate, user_price_dec());
		$home = round2(get_account_home_balance($row['supplier_id'], PT_SUPPLIER, $row['payable_account'], $date), user_price_dec());
		if ($foreign != $home) {
			$amount = $foreign - $home;	
			add_cust_supp_revaluation($row['payable_account'], \Notrinos\Accounting\AccountingMethods::exchangeDifferenceAccount(-$amount), $date, $amount, PT_SUPPLIER, $row['supplier_id'], $memo);
			$je++;	
		}
	}

	commit_transaction();
	return array($b_num, $je);
}

require_once __DIR__.'/../../../includes/tracking/tracking_document_classification.inc';

function add_bank_transfer($from_account, $to_account, $date_, $amount, $ref, $memo_, $dim1, $dim2, $charge=0, $target_amount=0) {
	global $Refs, $SysPrefs;

	begin_transaction();
	$args = func_get_args();
	// Trailing defaults stay optional for extension callers: charge and target_amount default to 0.
	while (count($args) < 10) $args[] = 0;
	$args = (object)array_combine(array('from_account', 'to_account', 'date_', 'amount', 'ref', 'memo_', 'dimension_id', 'dimension2_id', 'charge', 'target_amount'), $args);
	$args->trans_no = 0;
	hook_db_prewrite($args, ST_BANKTRANSFER);

	$trans_type = ST_BANKTRANSFER;

	$currency = get_bank_account_currency($from_account);

	$trans_no = get_next_trans_no($trans_type);
	
	$fromact = get_bank_account($from_account);
	$toact = get_bank_account($to_account);
	$person_id = _('From').' '.$fromact['bank_account_name'].' '._('To').' '.$toact['bank_account_name'];

	$from_gl_account = get_bank_gl_account($from_account);
	$to_gl_account = get_bank_gl_account($to_account);

	// DIM-GL-001: a transfer is one explicit classification selected on the page. It applies to both
	// bank movements and to the bank-charge GL leg the page also selected it for; the automatic
	// exchange-variance journal legs below remain explicit-unassigned control legs. The two bank
	// source rows therefore retain the same declaration instead of omitting their axes.
	// DIM-GL-002 makes the per-leg policy explicit: the two bank movements and the charge leg are
	// source-recorded pairs, while the automatic exchange-difference balancing leg is an
	// explicit-unassigned FX exception and never copies the page pair.
	$classification = dimension_document_classification_line($dim1, $dim2);
	if ($classification === false)
		dimension_financial_reference_failure();

	$total = 0;
	// do the source account postings
	$total += add_gl_trans($trans_type, $trans_no, $date_, $from_gl_account, $dim1, $dim2, $person_id,
		-($amount + $charge), $currency, null, null, '', 0, null, 'document_pair');

	add_bank_trans($trans_type, $trans_no, $from_account, $ref, $date_, -($amount + $charge), PT_MISC, $person_id, $currency, 'Cannot insert a source bank transaction', 0, $classification);
	if ($SysPrefs->auto_currency_revaluation()) {
		$trans_no1 = get_next_trans_no(ST_JOURNAL);
		add_exchange_variation($trans_no1, $date_, $from_account, $from_gl_account, $currency, PT_MISC, $person_id);
	}
	if ($charge != 0) {
		/* Now Debit bank charge account with charges */
		$charge_act = get_bank_charge_account($from_account);
		$total += add_gl_trans($trans_type, $trans_no, $date_, $charge_act, $dim1, $dim2, $person_id, $charge, $currency, null, null, '', 0, null, 'charge_line');
	}

	// provide backward compatibility for extension modules (target amount can be not passed)
	$to_currency = $target_amount ? $toact['bank_curr_code'] : $currency;
	$to_amount = $target_amount ? $target_amount : $amount;

	// do the destination account postings
	$total += add_gl_trans($trans_type, $trans_no, $date_, $to_gl_account, $dim1, $dim2, $person_id, $to_amount, $to_currency, null, null, '', 0, null, 'document_pair');
		
	// Post a balance post if $total != 0
	if ($currency == $to_currency)
		add_gl_balance($trans_type, $trans_no, $date_, -$total);
	else	// in this case those are exchange variances between bank and home rates
		add_gl_trans($trans_type, $trans_no, $date_, \Notrinos\Accounting\AccountingMethods::exchangeDifferenceAccount(-$total), 0, 0, _('Exchange Variance'), -$total, null, null, null, '', 0, null, 'fx_variance');
	
	add_bank_trans($trans_type, $trans_no, $to_account, $ref, $date_, $to_amount, PT_MISC, $person_id, $to_currency, 'Cannot insert a destination bank transaction', 0, $classification);

	if ($SysPrefs->auto_currency_revaluation()) {
		$currency = get_bank_account_currency($to_account);
		add_exchange_variation($trans_no1, $date_, $to_account, $to_gl_account,	$currency, PT_MISC, $person_id);
	}
	add_comments($trans_type, $trans_no, $date_, $memo_);

	$Refs->save($trans_type, $trans_no, $ref);
	add_audit_trail($trans_type, $trans_no, $date_);

	$args->trans_no = $trans_no;
	hook_db_postwrite($args, ST_BANKTRANSFER);
	commit_transaction();

	return $trans_no;
}

function check_bank_transfer($trans_no, $from_account, $to_account, $date_, $amount, $target_amount=0) {
	$dbResult = get_bank_trans(ST_BANKTRANSFER, $trans_no);

	$old_from = db_fetch($dbResult);
	$old_to = db_fetch($dbResult);
	if ($old_to['amount'] < 0.0) {
		$tmp = $old_from;
		$old_from = $old_to;
		$old_to = $tmp;
	}
	// There are four accounts to consider:
	// 1) The original from account that is being voided. This results in funds being put back which is always fine.
	// 2) The original to account that is being voided. This results in funds being removed which may result in a
	//    negative balance in the account at some time and therefore needs to be checked.
	$problemTransaction = check_bank_account_history(-$old_to['amount'], $old_to['bank_act'], sql2date($old_from['trans_date']));
	if ($problemTransaction) {
		// If the destination account is the same as that being edited, 
		// it may be that this edit will resolve the problem of voiding.
		if ($to_account == $old_to['bank_act'] && sql_date_comp($problemTransaction['trans_date'], date2sql($date_)) > 0) {
			$problemTransaction['amount'] += $amount;
			if ($problemTransaction['amount'] >= 0)
				$problemTransaction = null;
		}
		if ($problemTransaction != null) {
			$problemTransaction['account'] = $old_to['bank_act'];
			$problemTransaction['bank_account_name'] = $old_to['bank_account_name'];
			return $problemTransaction;
		}
	}

	// 3) The edited from account, that is having funds removed which may result in a
	//    negative balance in the account at some time and therefore needs to be checked.
	$balance_offset = 0;
	if ($from_account == $old_from['bank_act'] && sql_date_comp(date2sql($date_), $old_from['trans_date']) >= 0) {
		// If the edited from_account is the same as the original transaction, and the new date is later than the old date
		// then add the amount from the original from transaction when checking the history to simulate the void that would
		// take effect from that date.
		$balance_offset = -$old_from['amount'];
	}
	$problemTransaction = check_bank_account_history(-$amount, $from_account, $date_, null, $balance_offset);
	if ($problemTransaction != null) {
		$problemTransaction['account'] = $old_from['bank_act'];
		$problemTransaction['bank_account_name'] = $old_from['bank_account_name'];
		return $problemTransaction;
	}
	// 4) The edited to account, that is having funds added which is always ok.

	return $problemTransaction;
}

/**
 * Return the bank charge of a posted bank transfer in the source bank account's currency.
 *
 * The bank rows do not store the charge: the source row holds the amount plus the charge. The
 * charge is read back from the transfer's own GL rows and converted back at the rate the source
 * bank leg was posted with, so an edit form can show the amount and charge that were entered.
 * add_bank_transfer() writes the charge with the same memo as the bank legs, while the automatic
 * exchange variance and rounding rows carry their own memo, so the charge is told apart even when
 * the charge and exchange difference accounts are the same.
 *
 * @param int   $trans_no   Bank transfer number.
 * @param array $from_trans Source bank_trans row (negative amount).
 * @param array $to_trans   Destination bank_trans row.
 * @return float Charge in the source account currency; 0 when the transfer has none.
 */
function get_bank_transfer_charge($trans_no, $from_trans, $to_trans) {
	$from_gl_account = get_bank_gl_account($from_trans['bank_act']);
	$to_gl_account = get_bank_gl_account($to_trans['bank_act']);

	$sql = "SELECT account, memo_, amount FROM ".TB_PREF."gl_trans
		WHERE type=".ST_BANKTRANSFER." AND type_no=".db_escape($trans_no);
	$result = db_query($sql, 'could not read the GL rows of a bank transfer');

	$rows = array();
	$from_home = 0;
	$transfer_memo = null;
	while ($row = db_fetch($result)) {
		$rows[] = $row;
		if ($row['account'] == $from_gl_account && $row['amount'] < 0) {
			$from_home += $row['amount'];
			$transfer_memo = $row['memo_'];
		}
	}
	$charge_home = 0;
	foreach ($rows as $row)
		if ($row['account'] != $from_gl_account && $row['account'] != $to_gl_account
			&& $row['amount'] > 0 && $row['memo_'] === $transfer_memo)
			$charge_home += $row['amount'];

	if ($charge_home <= 0 || $from_home >= 0)
		return 0;

	return round2($charge_home * -$from_trans['amount'] / -$from_home, user_price_dec());
}

function update_bank_transfer($trans_no, $from_account, $to_account, $date_, $amount, $ref, $memo_, $dim1, $dim2, $charge=0, $target_amount=0) {
	begin_transaction();
	delete_comments(ST_BANKTRANSFER, $trans_no);
	void_transaction(ST_BANKTRANSFER, $trans_no, $date_, _("Document reentered."));
	void_gl_trans(ST_BANKTRANSFER, $trans_no, true);
	$new_trans_no = add_bank_transfer($from_account, $to_account, $date_, $amount, $ref, $memo_, $dim1, $dim2, $charge, $target_amount);
	commit_transaction();
	return $new_trans_no;
}

/**
 * Keep the allocation identities and destinations when replacing a customer deposit.
 * The outer posting transaction owns both deposits and the subsequent void.
 */
function transfer_customer_deposit_matches($old, $new, $person_type, $person, $date) {
	$from = "trans_type_from=".ST_BANKDEPOSIT." AND trans_no_from=".(int)$old;
	$rows = db_query("SELECT person_id,amt,date_alloc FROM ".TB_PREF."cust_allocations
		WHERE ".$from." FOR UPDATE", 'Could not lock deposit allocations');
	if (!$rows)
		return false;
	$total = 0;
	while ($row = db_fetch($rows)) {
		if ($person_type != PT_CUSTOMER || $row['person_id'] != $person || $row['amt'] <= 0
			|| $row['date_alloc'] < date2sql($date))
			return false;
		$total += $row['amt'];
	}
	$old_row = dimension_financial_reference_row('debtor_trans', array('type'=>ST_BANKDEPOSIT, 'trans_no'=>$old));
	if (!$total)
		return !$old_row || !$old_row['alloc'];
	if (!$old_row || $old_row['debtor_no'] != $person || floatcmp($old_row['alloc'], $total) != 0)
		return false;
	$key = array('type'=>ST_BANKDEPOSIT, 'trans_no'=>$new, 'debtor_no'=>$person);
	$replacement = dimension_financial_reference_row('debtor_trans', $key);
	if (!$replacement || $replacement['alloc'] || floatcmp($replacement['ov_amount'], $total) < 0)
		return false;
	if (!db_query("UPDATE ".TB_PREF."cust_allocations SET trans_no_from=".(int)$new." WHERE ".$from,
		'Could not transfer deposit allocations'))
		return false;
	return update_debtor_trans_allocation(ST_BANKDEPOSIT, $new, $person);
}

/*
*	Add bank payment or deposit to database.
*	$from_account - bank account id
*  	$items - transaction cart (line amounts in bank account's currency); negative for deposit
*  	$person_type_id - defines type of $person_id identifiers
*  	$person_id	- supplier/customer/other id
*  	$person_detail_id - customer branch id or not used
*  	$settled_amount - settled amount in AR/AP (if applicable) in customer/supplier currency (always non-negative number)
*	returns an array of (inserted trans type, trans no)
*
*	DIM-GL-001: the document header is derived from the exact per-line classifications, never from
*	the last cart line. A homogeneous document declares its single pair on the bank balancing GL leg
*	and on the source bank row; a mixed document declares `mixed` on the source bank row and leaves
*	the balancing leg explicitly unassigned, because the whole bank amount cannot honestly be
*	attributed to either line's pair. Each destination bank row (a deposit line posted to another
*	bank account) declares its own line pair. Customer/supplier settlement rows and automatic
*	exchange-variation legs stay the owning adapter/control legs they already were.
*	FIXME -revise code for update case
*/
function write_bank_transaction($trans_type, $trans_no, $from_account, $items, $date_, $person_type_id, $person_id, $person_detail_id,	$ref, $memo_, $use_transaction=true, $settled_amount=null) {
    $original=clone $items;
    foreach($original->gl_items as $index=>$line)$original->gl_items[$index]=clone $line;
    try {
	global $Refs, $SysPrefs;

	// we can only handle type 1 (payment)and type 2 (deposit)
	if ($trans_type != ST_BANKPAYMENT && $trans_type != ST_BANKDEPOSIT)
		display_db_error("Invalid type ($trans_type) sent to add_bank_transaction");

	$do_exchange_variance = false;
	if ($use_transaction)
		begin_transaction();

	$args = func_get_args();
	// Trailing defaults stay optional for extension callers: use_transaction defaults to true and
	// settled_amount to null, exactly like the declared signature.
	if (count($args) >= 10 && count($args) < 12) {
		if (count($args) < 11) $args[] = true;
		$args[] = null;
	}
	$args = (object)array_combine(array('trans_type', 'trans_no', 'from_account', 'items', 'date_', 'person_type_id', 'person_id', 'person_detail_id', 'ref', 'memo_', 'use_transaction', 'settled_amount'),
		$args);
	hook_db_prewrite($args, $trans_type);

	$aid = 0;
	if ($trans_no) {
		$correction = \Notrinos\Core\BankCorrection::authorizeWrite($args);
		$old_trans = $trans_no;
		$Refs->restore_last($trans_type, $trans_no);
		$aid = has_attachment($trans_type, $trans_no);
	}
	else
		$old_trans = false;

	$currency = get_bank_account_currency($from_account);
	$bank_gl_account = get_bank_gl_account($from_account);

	// the gl items are already inversed/negated for type 2 (deposit)
	$total_amount = $items->gl_items_total();

	// DIM-GL-001: one exact document-level declaration, computed before any source row is written.
	// A heterogeneous line set is recorded as mixed; it never inherits the last line's axes.
	$header_classification = dimension_document_classification_row(
		dimension_document_classification_summary($items->gl_items));
	if ($header_classification === false)
		dimension_financial_reference_failure();

	if ($person_type_id == PT_CUSTOMER) {
		// we need to add a customer transaction record
		// convert to customer currency
		if (!isset($settled_amount)) // leaved for backward/ext compatibility 
			$cust_amount = exchange_from_to(abs($total_amount), $currency, get_customer_currency($person_id), $date_);
		else
			$cust_amount = $settled_amount;

		if ($trans_type == ST_BANKPAYMENT)
			$cust_amount = -$cust_amount;

		$trans_no = write_customer_trans($trans_type, 0, $person_id, $person_detail_id, $date_, $ref, $cust_amount);
		if ($old_trans)
			move_trans_attachments($trans_type, $old_trans, $trans_no);
	}
	elseif ($person_type_id == PT_SUPPLIER) {
		// we need to add a supplier transaction record
		// convert to supp currency
		if (!isset($settled_amount)) // leaved for for backward/ext compatibility 
			$supp_amount = exchange_from_to(abs($total_amount), $currency, get_supplier_currency($person_id), $date_);
		else
			$supp_amount = $settled_amount;

		if ($trans_type == ST_BANKPAYMENT)
			$supp_amount = -$supp_amount;

		$trans_no = write_supp_trans($trans_type, 0, $person_id, $date_, '',
			$ref, '', $supp_amount, 0, 0);
		if ($old_trans)
			move_trans_attachments($trans_type, $old_trans, $trans_no);
	}
	else {
		$trans_no = get_next_trans_no($trans_type);
		$do_exchange_variance = $SysPrefs->auto_currency_revaluation();
		if ($do_exchange_variance)
			$trans_no1 = get_next_trans_no(ST_JOURNAL);
	}
	if ($aid != 0) {
		move_trans_attachments($trans_type, $old_trans, $trans_no);
		//$row = get_attachment($aid);
		//update_attachment($aid, $row['type_no'], $trans_no, $row['description'],
		//	$row['filename'], $row['unique_name'], $row['filesize'], $row['filetype']);
	}
	// do the source account postings

	add_bank_trans($trans_type, $trans_no, $from_account, $ref, $date_, -$total_amount, $person_type_id, $person_id, $currency, 'Cannot insert a source bank transaction', 0, $header_classification);
	$total = 0;
	foreach ($items->gl_items as $gl_item) {
		$is_bank_to = is_bank_account($gl_item->code_id);

		// we don't allow payments to go to a bank account. use transfer for this !
		if ($trans_type == ST_BANKPAYMENT AND $is_bank_to)
			display_db_error('invalid payment entered. Cannot pay to another bank account', '');

		// do the destination account postings
		$total += add_gl_trans($trans_type, $trans_no, $date_, $gl_item->code_id, $gl_item->dimension_id, $gl_item->dimension2_id, $gl_item->reference, $gl_item->amount, $currency, $person_type_id, $person_id, '', 0, null, 'document_line');

		if ($is_bank_to) {
			// DIM-GL-001: this bank row is the exact line it was posted from, not a document total.
			$line_classification = dimension_document_classification_line($gl_item->dimension_id,
				$gl_item->dimension2_id);
			if ($line_classification === false)
				dimension_financial_reference_failure();
			add_bank_trans($trans_type, $trans_no, $is_bank_to, $ref, $date_, $gl_item->amount, $person_type_id, $person_id, $currency, 'Cannot insert a destination bank transaction', 0, $line_classification);
			if ($do_exchange_variance)
				add_exchange_variation($trans_no1, $date_, $is_bank_to, $gl_item->code_id, $currency, $person_type_id, $person_id);
		}

		// store tax details if the gl account is a tax account
		$amount = $gl_item->amount;
		$ex_rate = get_exchange_rate_from_home_currency($currency, $date_);

		add_gl_tax_details($gl_item->code_id, $trans_type, $trans_no, -$amount, $ex_rate, $date_, $memo_);
	}

	// do the source account postings
	add_gl_trans($trans_type, $trans_no, $date_, $bank_gl_account, $header_classification['dimension_id'], $header_classification['dimension2_id'], $memo_, -$total, null, $person_type_id, $person_id, '', 0, null, 'document_header');

	if ($do_exchange_variance)
		add_exchange_variation($trans_no1, $date_, $from_account, $bank_gl_account, $currency, $person_type_id, $person_id);

	add_comments($trans_type, $trans_no, $date_, $memo_);

	$Refs->save($trans_type, $trans_no, $ref);
	add_audit_trail($trans_type, $trans_no, $date_, $correction ?? '');

	// Repoint the original matches before void removes them. Invoice balances and allocation dates stay intact.
	if ($old_trans && $trans_type == ST_BANKDEPOSIT
		&& !transfer_customer_deposit_matches($old_trans, $trans_no, $person_type_id, $person_id, $date_)) {
		cancel_transaction();
		display_error(_('The corrected deposit must cover the existing allocations for the same customer. Check the amount and date.'));
		return false;
	}

	// old transaction can be voided only after new transaction is entered,
	//  otherwise the operation could fail for cash accounts due to temporary negative balance
	if ($old_trans) {
		$msg = void_transaction($trans_type, $old_trans, $date_, _('Document reentered.'));
		if ($msg) {
			cancel_transaction();
			display_error($msg);
			return false;
		}
	}

	$args->trans_no = $trans_no;
	hook_db_postwrite($args, $trans_type);
	if ($use_transaction)
		commit_transaction();

	return array($trans_type, $trans_no);
    }catch(DimensionFinancialReferenceWriteException $exception){
        cancel_transaction();
        foreach(get_object_vars($items) as $field=>$value)if(!array_key_exists($field,get_object_vars($original)))unset($items->$field);
        foreach(get_object_vars($original) as $field=>$value)$items->$field=$value;
        throw $exception;
    }

}
