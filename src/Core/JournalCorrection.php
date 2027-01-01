<?php
namespace Notrinos\Core;

/** A manual journal stays posted until its replacement has been independently approved. */
final class JournalCorrection
{
	/** @var object|null Only the restored cart inside the workflow executor can replace a reviewed journal. */
	private static $posting;

	/** Keep the audit actor intact. The replacement's posting entry also identifies the original maker. */
	private static function maker($number)
	{
		$audit = get_audit_trail_last(ST_JOURNAL, $number);
		if (!$audit)
			return 0;
		if (preg_match('/^Journal correction #\d+, maker #(\d+)$/D', $audit['description'], $match))
			return (int)$match[1];
		$draft = db_fetch_assoc(db_query('SELECT submitted_by FROM '.TB_PREF.'approval_drafts
			WHERE trans_type='.ST_JOURNAL.' AND approved_trans_no='.(int)$number.'
			AND status='.APPROVAL_STATUS_APPROVED.' ORDER BY id LIMIT 1', 'could not identify the journal maker'));
		return (int)($draft['submitted_by'] ?? $audit['user']);
	}

	/** Check on opening and again when the form is sent. */
	public static function mayEdit($number)
	{
		$user = $_SESSION['wa_current_user'];
		return $user->can_access('SA_JOURNALENTRY') && (int)$number > 0
			&& (self::maker($number) === (int)$user->user || OrderChange::mayEditOthers());
	}

	/** An active rule requires a checker for corrections even for someone who can post new entries directly. */
	private static function activeRule($lock)
	{
		$workflow = get_approval_workflow_by_type(ST_JOURNAL, $lock);
		return $workflow && workflow_has_active_levels($workflow['id'], $lock);
	}

	/** Read the posted values in the same order as the journal editor. Lock current rows before a replacement. */
	private static function original($number, $lock)
	{
		$where = ' WHERE type='.ST_JOURNAL.' AND trans_no='.(int)$number;
		$suffix = $lock ? ' FOR UPDATE' : '';
		$header = db_fetch_assoc(db_query('SELECT * FROM '.TB_PREF.'journal'.$where.$suffix, 'could not read journal'));
		if (!$header || !(float)$header['amount'] || db_num_rows(db_query('SELECT id FROM '.TB_PREF.'voided WHERE type='
			.ST_JOURNAL.' AND id='.(int)$number.$suffix, 'could not check journal reversal')))
			throw new \DimensionFinancialReferenceWriteException(_('This journal has already been replaced or voided.'));
		$lines = db_query('SELECT account, amount, dimension_id, dimension2_id, person_id FROM '.TB_PREF.'gl_trans
			WHERE type='.ST_JOURNAL.' AND type_no='.(int)$number.' AND amount<>0 ORDER BY tran_date, counter'.$suffix,
			'could not read journal lines');
		$header['lines'] = array();
		while ($row = db_fetch_assoc($lines))
			$header['lines'][] = self::line($row['account'], $row['amount'] / ((float)$header['rate'] ?: 1),
				$row['dimension_id'], $row['dimension2_id'], $row['person_id']);
		$taxes = db_query('SELECT tax_type_id, net_amount, rate, tran_date, reg_type FROM '.TB_PREF.'trans_tax_details
			WHERE trans_type='.ST_JOURNAL.' AND trans_no='.(int)$number.' AND (net_amount<>0 OR amount<>0)
			ORDER BY tax_type_id'.$suffix, 'could not read journal tax');
		$header['taxes'] = array();
		while ($row = db_fetch_assoc($taxes))
			$header['taxes'][(int)$row['tax_type_id']] = array((float)$row['net_amount'], (float)$row['rate'],
				$row['tran_date'], (int)$row['reg_type']);
		return $header;
	}

	/** Keep the stored state independent of the reviewer's display precision. Ignore the line memo. */
	private static function line($account, $amount, $first, $second, $person)
	{
		return array((string)$account, (float)$amount, (int)$first, (int)$second, (int)$person);
	}

	/** Compare the individual legs and the tax register, including changes that leave the total unchanged. */
	public static function changed($cart, array $original)
	{
		foreach (array('tran_date', 'event_date', 'doc_date') as $field)
			if (date2sql($cart->$field) !== $original[$field])
				return true;
		if ($cart->currency !== $original['currency'] || (float)$cart->rate !== (float)$original['rate'])
			return true;
		$lines = array();
		foreach ($cart->gl_items as $line)
			$lines[] = self::line($line->code_id, $line->amount, $line->dimension_id, $line->dimension2_id, $line->person_id);
		foreach ($original['lines'] as $index => $stored)
			$original['lines'][$index][1] = round($stored[1], user_price_dec());
		$tax = $cart->tax_info;
		$taxes = array();
		foreach (($tax['net_amount'] ?? array()) as $id => $net)
			if ($net)
				$taxes[(int)$id] = array((float)$net, (float)$tax['rate'][$id], date2sql($tax['tax_date']),
					isset($tax['tax_in'][$id]) ? TR_INPUT : (isset($tax['tax_out'][$id]) ? TR_OUTPUT : (int)$tax['tax_reg']));
		ksort($taxes);
		return $lines !== $original['lines'] || $taxes !== $original['taxes'];
	}

	/** Return false only when the normal writer should handle this edit. */
	public static function submitIfRequired($cart)
	{
		$number = (int)$cart->order_id;
		if (!self::mayEdit($number))
			throw new \DimensionFinancialReferenceWriteException(_('You have no edit access to transactions created by other users.'));
		if (!self::activeRule(false))
			return false;
		$original = self::original($number, false);
		if (!self::changed($cart, $original))
			return false;
		$data = collect_items_cart_data($cart);
		$data['journal_correction'] = hash('sha256', serialize($original));
		$data['reconciled_date'] = $cart->reconciled_date;
		return approval_submit_for_review(ST_JOURNAL, $data, abs($cart->gl_items_total_debit()), array(
			'journal_correction' => $number, 'currency' => $cart->currency, 'cart' => 'journal_items',
			'summary' => sprintf(_('Correction of journal #%d'), $number),
		)) !== false;
	}

	/** Use the original number for the request. Only the final posting allocates a new number. */
	public static function numbering($number)
	{
		if (empty($GLOBALS['transaction_level']))
			return false;
		$row = db_fetch_assoc(db_query('SELECT reference FROM '.TB_PREF.'journal WHERE type='.ST_JOURNAL
			.' AND trans_no='.(int)$number.' AND amount<>0 FOR UPDATE', 'could not lock journal'));
		if (!$row || db_num_rows(db_query('SELECT id FROM '.TB_PREF.'approval_drafts WHERE trans_type='.ST_JOURNAL
			.' AND reserved_trans_no='.(int)$number.' AND status='.APPROVAL_STATUS_PENDING.' FOR UPDATE',
			'could not check pending corrections')))
			return false;
		return array('trans_no' => (int)$number, 'reference' => $row['reference']);
	}

	/** Keep the normal journal rules for new entries. Corrections need an independent decision. */
	public static function validateAction($action, $data, $draft, $actor)
	{
		if (empty($data['order_id']) && !isset($data['journal_correction']))
			return true;
		if ($action === 'submit')
			return isset($data['journal_correction']) && self::mayEdit($data['order_id']);
		return $action !== 'auto_approve' && ($action !== 'approve' || (int)$draft['submitted_by'] !== (int)$actor['user_id']);
	}

	/** Bind the approved request to its original journal and the exact reviewed lines. */
	public static function post($cart, $data, $draftId)
	{
		$draft = get_approval_draft($draftId);
		if (!$draft || empty($GLOBALS['transaction_level']) || (int)$draft['status'] !== APPROVAL_STATUS_APPROVED
			|| (int)$draft['trans_type'] !== ST_JOURNAL || (int)$draft['reserved_trans_no'] !== (int)$cart->order_id
			|| !empty($draft['approved_trans_no']) || (int)$draft['submitted_by'] === (int)$_SESSION['wa_current_user']->user)
			return false;
		try {
			$original = self::original($cart->order_id, true);
			if (($data['journal_correction'] ?? '') !== hash('sha256', serialize($original)))
				return WaitingDocument::refuse(_('The journal changed while awaiting approval. Reject this request and enter the correction again.'));
			$cart->reconciled_date = $data['reconciled_date'];
			foreach (array_values($data['gl_items']) as $index => $line) {
				// The checker's display precision and person type must not change a reviewed amount or date.
				$cart->gl_items[$index]->amount = $line['amount'];
				$cart->gl_items[$index]->date = $cart->tran_date;
			}
			self::$posting = $cart;
			return write_journal_entries($cart);
		} catch (\DimensionFinancialReferenceWriteException $exception) {
			return WaitingDocument::refuse($exception->getMessage());
		} finally {
			self::$posting = null;
		}
	}

	/** Enforce the decision under the writer's locks before voiding anything. Return the replacement audit note. */
	public static function authorizeWrite($cart)
	{
		$number = (int)$cart->order_id;
		$approved = self::$posting === $cart;
		$rule = !$approved && self::activeRule(true);
		db_query('SELECT id FROM '.TB_PREF.'reflines WHERE trans_type='.ST_JOURNAL.' ORDER BY id FOR UPDATE',
			'could not lock journal numbering');
		$original = self::original($number, true);
		$maker = self::maker($number);
		if ((int)$cart->trans_type !== ST_JOURNAL || !$maker || (!$approved && !self::mayEdit($number)) || is_closed_trans(ST_JOURNAL, $number)
			|| !is_date_in_fiscalyear($cart->tran_date) || \Notrinos\Inventory\WarrantyProvisionRelease::isReleaseJournal($number))
			throw new \DimensionFinancialReferenceWriteException(_('This journal is no longer available for correction.'));
		if (!empty($cart->tax_info['tax_date']) && !is_date_in_fiscalyear($cart->tax_info['tax_date']))
			throw new \DimensionFinancialReferenceWriteException(_('The tax date is outside the open fiscal year.'));
		if ($rule && self::changed($cart, $original))
			throw new \DimensionFinancialReferenceWriteException(_('Submit the journal correction for approval before posting.'));
		if (db_num_rows(db_query('SELECT id FROM '.TB_PREF.'refs WHERE type='.ST_JOURNAL.' AND id<>'.$number
			.' AND reference='.db_escape(trim($cart->reference)).' AND id NOT IN (SELECT id FROM '.TB_PREF.'voided WHERE type='
			.ST_JOURNAL.') LIMIT 1 FOR UPDATE', 'could not verify the journal reference')))
			throw new \DimensionFinancialReferenceWriteException(_('The journal reference is already in use. Reload and try again.'));
		return 'Journal correction #'.$number.', maker #'.$maker;
	}
}
