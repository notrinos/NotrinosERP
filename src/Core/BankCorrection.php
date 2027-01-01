<?php
namespace Notrinos\Core;

/** A payment or deposit correction leaves the posted transaction in place until the final decision. */
final class BankCorrection
{
	/** @var object|null Only the cart restored by the approval executor can post a reviewed correction. */
	private static $posting;

	/** Keep the actor in the audit trail and the original submitter as owner across replacements. */
	private static function maker($type, $number)
	{
		$audit = get_audit_trail_last($type, $number);
		if (!$audit)
			return 0;
		if (preg_match('/^Bank correction #\d+, maker #(\d+)$/D', $audit['description'], $match))
			return (int)$match[1];
		$draft = db_fetch_assoc(db_query('SELECT submitted_by FROM '.TB_PREF.'approval_drafts
			WHERE trans_type='.(int)$type.' AND approved_trans_no='.(int)$number.'
			AND status='.APPROVAL_STATUS_APPROVED.' ORDER BY id LIMIT 1', 'could not identify bank entry maker'));
		return (int)($draft['submitted_by'] ?? $audit['user']);
	}

	/** Verify both the route and ownership before opening a posted entry or accepting an edit. */
	public static function mayEdit($type, $number)
	{
		$user = $_SESSION['wa_current_user'];
		$maker = self::maker($type, $number);
		return $number > 0 && $maker && $user->can_access($type == ST_BANKPAYMENT ? 'SA_PAYMENT' : 'SA_DEPOSIT')
			&& ($maker === (int)$user->user || OrderChange::mayEditOthers());
	}

	/** Even a clerk who can post new entries directly must submit a financial correction. */
	private static function activeRule($type, $lock)
	{
		$rule = get_approval_workflow_by_type($type, $lock);
		return $rule && workflow_has_active_levels($rule['id'], $lock);
	}

	/** Preserve the signed home-currency legs and both tracking values independently of memo edits. */
	private static function line($account, $amount, $first, $second)
	{
		return array((string)$account, (float)$amount, (int)$first, (int)$second);
	}

	/** Read the economic fields in writer order. The last GL leg balances the source bank. */
	private static function original($type, $number, $lock)
	{
		$where = ' WHERE type='.(int)$type.' AND trans_no='.(int)$number;
		$suffix = $lock ? ' FOR UPDATE' : '';
		$bank = db_fetch_assoc(db_query('SELECT * FROM '.TB_PREF.'bank_trans'.$where.' ORDER BY id LIMIT 1'.$suffix,
			'could not read the original bank entry'));
		if (!$bank || !(float)$bank['amount'] || db_num_rows(db_query('SELECT id FROM '.TB_PREF.'voided
			WHERE type='.(int)$type.' AND id='.(int)$number.$suffix, 'could not check bank reversal')))
			throw new \DimensionFinancialReferenceWriteException(_('This bank transaction has already been replaced or voided.'));

		$lines = $taxes = array();
		$rows = db_query('SELECT account, amount, dimension_id, dimension2_id FROM '.TB_PREF.'gl_trans
			WHERE type='.(int)$type.' AND type_no='.(int)$number.' ORDER BY counter'.$suffix, 'could not read bank GL lines');
		while ($row = db_fetch_assoc($rows))
			$lines[] = self::line($row['account'], $row['amount'], $row['dimension_id'], $row['dimension2_id']);
		$balance = array_pop($lines);
		$rows = db_query('SELECT tax_type_id, rate, amount FROM '.TB_PREF.'trans_tax_details
			WHERE trans_type='.(int)$type.' AND trans_no='.(int)$number.' ORDER BY id'.$suffix, 'could not read bank tax');
		while ($row = db_fetch_assoc($rows))
			$taxes[] = array((int)$row['tax_type_id'], (float)$row['rate'], (float)$row['amount']);

		$party = (int)$bank['person_type_id'];
		$settlement = array();
		if ($party === PT_CUSTOMER || $party === PT_SUPPLIER) {
			$source = $party === PT_CUSTOMER ? 'branch_code, ov_amount FROM '.TB_PREF.'debtor_trans'
				: '0 AS branch_code, ov_amount FROM '.TB_PREF.'supp_trans';
			$row = db_fetch_assoc(db_query('SELECT '.$source.$where.$suffix, 'could not read the bank settlement'));
			if (!$row)
				throw new \DimensionFinancialReferenceWriteException(_('The original settlement could not be verified.'));
			$settlement = array((int)$row['branch_code'], abs((float)$row['ov_amount']));
		}
		return array('bank' => (int)$bank['bank_act'], 'date' => $bank['trans_date'], 'amount' => (float)$bank['amount'],
			'party' => $party, 'person' => (string)$bank['person_id'], 'settlement' => $settlement,
			'lines' => $lines, 'account' => $balance[0], 'taxes' => $taxes);
	}

	/** Compare what the writer will actually post, including tax accounts and settlement currency. */
	public static function proposed($data, $rate)
	{
		$bank = get_bank_account($data['bank_account']);
		$currency = $bank['bank_curr_code'];
		$date = $data['tran_date'];
		$rate = is_company_currency($currency) ? 1 : (get_date_exchange_rate($currency, $date)
			?: ($rate ?: get_exchange_rate_from_home_currency($currency, $date)));
		$lines = $taxes = $settlement = array();
		$total = 0;
		foreach ($data['gl_items'] as $line) {
			$total += $line['amount'];
			$lines[] = self::line($line['code_id'], round2($line['amount'] * $rate, user_price_dec()),
				$line['dimension_id'], $line['dimension2_id']);
			if ($id = is_tax_account($line['code_id'])) {
				$tax = \tax_types_entity::find($id);
				$taxes[] = array((int)$id, (float)$tax['rate'], -(float)$line['amount']);
			}
		}
		$party = (int)$data['pay_type'];
		$person = (string)$data['person_id'];
		if ($party === PT_CUSTOMER || $party === PT_SUPPLIER) {
			$other = $party === PT_CUSTOMER ? get_customer_currency($person) : get_supplier_currency($person);
			$settlement = array($party === PT_CUSTOMER ? (int)$data['person_detail_id'] : 0,
				(float)($data['settled_amount'] ?? exchange_from_to(abs($total), $currency, $other, $date)));
		}
		return array('bank' => (int)$data['bank_account'], 'date' => date2sql($date), 'amount' => (float)round2(-$total, user_price_dec()),
			'party' => $party, 'person' => $person, 'settlement' => $settlement, 'lines' => $lines,
			'account' => (string)$bank['account_code'], 'taxes' => $taxes);
	}

	/** The workflow stores the review basis with the draft, without changing any bank or ledger row. */
	public static function submitIfRequired($data, $rate)
	{
		$type = (int)$data['trans_type'];
		$number = (int)$data['order_id'];
		if (!self::mayEdit($type, $number))
			throw new \DimensionFinancialReferenceWriteException(_('You have no edit access to transactions created by other users.'));
		if (!self::activeRule($type, false))
			return false;
		$original = self::original($type, $number, false);
		$proposal = self::proposed($data, $rate);
		if ($original === $proposal)
			return false;
		$data['bank_correction'] = hash('sha256', serialize(array($original, $proposal)));
		$data['bank_taxes'] = $proposal['taxes'];
		$data['bank_rate'] = $rate;
		approval_registrations_load();
		return approval_submit_for_review($type, $data, get_bank_draft_amount($data), array(
			'bank_correction' => $number, 'cart' => 'pay_items', 'currency' => get_bank_account_currency($data['bank_account']),
			'summary' => sprintf(_('Correction of %s #%d'), $type === ST_BANKPAYMENT ? _('Bank Payment') : _('Bank Deposit'), $number),
		)) !== false;
	}

	/** Serialize competing requests on the original. Reserve no replacement number until approval. */
	public static function numbering($type, $number)
	{
		if (empty($GLOBALS['transaction_level']))
			return false;
		$row = db_fetch_assoc(db_query('SELECT ref FROM '.TB_PREF.'bank_trans WHERE type='.$type.' AND trans_no='.$number
			.' AND amount<>0 ORDER BY id LIMIT 1 FOR UPDATE', 'could not lock original bank transaction'));
		if (!$row || db_num_rows(db_query('SELECT id FROM '.TB_PREF.'approval_drafts WHERE trans_type='.$type
			.' AND reserved_trans_no='.$number.' AND status='.APPROVAL_STATUS_PENDING.' FOR UPDATE',
			'could not check pending bank corrections')))
			return false;
		return array('trans_no' => $number, 'reference' => $row['ref']);
	}

	/** Preserve new-entry policy. Corrections always need a different checker. */
	public static function validateAction($action, $data, $draft, $actor)
	{
		if (empty($data['order_id']) && !isset($data['bank_correction']))
			return true;
		if ($action === 'submit')
			return isset($data['bank_correction']) && self::mayEdit($data['trans_type'], $data['order_id']);
		return $action !== 'auto_approve' && ($action !== 'approve' || (int)$draft['submitted_by'] !== (int)$actor['user_id']);
	}

	/** Execute only the final independent decision on this original and this restored cart. */
	public static function post($cart, $data, $draftId)
	{
		$draft = get_approval_draft($draftId);
		if (!$draft || empty($GLOBALS['transaction_level']) || (int)$draft['status'] !== APPROVAL_STATUS_APPROVED
			|| (int)$draft['trans_type'] !== (int)$cart->trans_type || (int)$draft['reserved_trans_no'] !== (int)$cart->order_id
			|| !$cart->order_id || !isset($data['bank_correction']) || !empty($draft['approved_trans_no'])
			|| (int)$draft['submitted_by'] === (int)$_SESSION['wa_current_user']->user)
			return false;
		try {
			foreach (array_values($data['gl_items']) as $index => $line)
				$cart->gl_items[$index]->amount = $line['amount'];
			self::$posting = array($cart, $data['bank_correction']);
			add_new_exchange_rate(get_bank_account_currency($data['bank_account']), $cart->tran_date, $data['bank_rate']);
			$result = write_bank_transaction($cart->trans_type, $cart->order_id, $data['bank_account'],
				$cart, $cart->tran_date, $data['pay_type'], $data['person_id'], $data['person_detail_id'],
				$cart->reference, $cart->memo_, true, $data['settled_amount']);
			return $result ? (int)$result[1] : false;
		} catch (\DimensionFinancialReferenceWriteException $exception) {
			return WaitingDocument::refuse($exception->getMessage());
		} finally {
			self::$posting = null;
		}
	}

	/** Recheck policy, posted amounts and source availability before moving attachments or restoring references. */
	public static function authorizeWrite($args)
	{
		$type = (int)$args->trans_type;
		$number = (int)$args->trans_no;
		$approved = self::$posting && self::$posting[0] === $args->items;
		$rule = !$approved && self::activeRule($type, true);
		WaitingDocument::lockNumbering($type);
		$original = self::original($type, $number, true);
		$maker = self::maker($type, $number);
		if (!$maker || (!$approved && !self::mayEdit($type, $number)) || is_closed_trans($type, $number)
			|| !is_date_in_fiscalyear($args->date_) || empty($GLOBALS['transaction_level']))
			throw new \DimensionFinancialReferenceWriteException(_('This bank transaction is no longer available for correction.'));
		if ($rule || $approved) {
			$data = collect_items_cart_data($args->items);
			$proposal = self::proposed(array_merge($data, array('bank_account' => $args->from_account,
				'tran_date' => $args->date_, 'pay_type' => $args->person_type_id, 'person_id' => $args->person_id,
				'person_detail_id' => $args->person_detail_id, 'settled_amount' => $args->settled_amount)), null);
			if ($rule && $proposal !== $original)
				throw new \DimensionFinancialReferenceWriteException(_('Submit the bank correction for approval before posting.'));
			if ($approved && self::$posting[1] !== hash('sha256', serialize(array($original, $proposal))))
				throw new \DimensionFinancialReferenceWriteException(_('The bank transaction changed. Reject this request and enter the correction again.'));
		}
		if (db_num_rows(db_query('SELECT id FROM '.TB_PREF.'bank_trans WHERE type='.$type.' AND trans_no<>'.$number
			.' AND ref='.db_escape(trim($args->ref)).' AND trans_no NOT IN (SELECT id FROM '.TB_PREF.'voided WHERE type='
			.$type.') LIMIT 1 FOR UPDATE', 'could not verify bank reference')))
			throw new \DimensionFinancialReferenceWriteException(_('The bank reference is already in use. Reload and try again.'));
		$delta = -$args->items->gl_items_total();
		if ((int)$args->from_account === $original['bank'] && date2sql($args->date_) >= $original['date'])
			$delta -= $original['amount'];
		if (check_bank_account_history($delta, $args->from_account, $args->date_))
			throw new \DimensionFinancialReferenceWriteException(_('The correction would exceed the bank account limit.'));
		return 'Bank correction #'.$number.', maker #'.$maker;
	}
}
