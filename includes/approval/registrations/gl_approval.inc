<?php
/**********************************************************************
	NotrinosERP-1.0 Approval Workflow System
	GL/Banking Module Registration & Executors

	Registers GL Journal Entry, Bank Payment, and Bank Deposit transaction
	types for the approval workflow. Provides executor callbacks that
	reconstruct and post approved drafts.

	PHP 5.6+ compatible.
***********************************************************************/

include_once($path_to_root . '/includes/approval/ui/approval_ui.inc');

// =====================================================
// TRANSACTION TYPE REGISTRATIONS
// =====================================================

ApprovalWorkflow::registerTransactionType(ST_JOURNAL, array(
	'label'          => _('Journal Entry'),
	'date_fields'    => array('tran_date', 'doc_date', 'event_date', 'tax_info.tax_date'),
	'application'    => 'GL',
	'executor'       => 'execute_approved_journal_entry',
	'action_validator' => array(\Notrinos\Core\JournalCorrection::class, 'validateAction'),
	'amount_getter'  => 'get_journal_draft_amount',
	'draft_renderer' => 'render_journal_draft',
	'edit_url'       => 'gl/gl_journal.php',
	// DIM-ALC-001: a guided allocation journal binds its run to the draft atomically and releases it on
	// rejection or cancellation. Every other journal draft passes these hooks unchanged.
	'submitted'      => 'journal_allocation_draft_submitted',
	'rejector'       => 'journal_allocation_draft_released',
	'canceler'       => 'journal_allocation_draft_released',
));

ApprovalWorkflow::registerTransactionType(ST_BANKPAYMENT, array(
	'label'          => _('Bank Payment'),
	'date_fields'    => array('tran_date', 'doc_date', 'event_date'),
	'application'    => 'GL',
	'executor'       => 'execute_approved_bank_payment',
	'action_validator' => array(\Notrinos\Core\BankCorrection::class, 'validateAction'),
	'amount_getter'  => 'get_bank_draft_amount',
	'draft_renderer' => 'render_bank_draft',
	'edit_url'       => 'gl/gl_bank.php',
));

ApprovalWorkflow::registerTransactionType(ST_BANKDEPOSIT, array(
	'label'          => _('Bank Deposit'),
	'date_fields'    => array('tran_date', 'doc_date', 'event_date'),
	'application'    => 'GL',
	'executor'       => 'execute_approved_bank_deposit',
	'action_validator' => array(\Notrinos\Core\BankCorrection::class, 'validateAction'),
	'amount_getter'  => 'get_bank_draft_amount',
	'draft_renderer' => 'render_bank_draft',
	'edit_url'       => 'gl/gl_bank.php',
));

// =====================================================
// EXECUTOR CALLBACKS
// =====================================================

/**
 * Execute an approved Journal Entry draft.
 *
 * Reconstructs the items_cart from saved draft data and calls
 * write_journal_entries() to post the actual transaction.
 *
 * @param array $draft_data  Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id    Approval draft ID
 * @return int|false Posted transaction number or false on failure
 */
function execute_approved_journal_entry($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;

	include_once($path_to_root . '/includes/ui/items_cart.inc');
	include_once($path_to_root . '/gl/includes/gl_db.inc');

	// A warranty provision release is checked and posted by its own writer, which also keeps the provision log.
	if (isset($draft_data['warranty_provision_release'])) {
		include_once($path_to_root . '/inventory/includes/db/warranty_provision_db.inc');
		$release = $draft_data['warranty_provision_release'];
		$posted = \Notrinos\Inventory\WarrantyProvisionRelease::post($release['picked'], sql2date($release['date']),
			$draft_data['memo_'], $draft_data['reference']);
		if ($posted['error'] !== '')
			display_error($posted['error']);
		return $posted['trans_no'] ?: false;
	}

	$cart = restore_items_cart_from_data($draft_data);

	// Set reference from draft data
	$cart->reference = $draft_data['reference'];
	$cart->tran_date = $draft_data['tran_date'];
	$cart->doc_date  = isset($draft_data['doc_date']) ? $draft_data['doc_date'] : $draft_data['tran_date'];
	$cart->event_date = isset($draft_data['event_date']) ? $draft_data['event_date'] : '';
	$cart->source_ref = isset($draft_data['source_ref']) ? $draft_data['source_ref'] : '';
	$cart->memo_     = isset($draft_data['memo_']) ? $draft_data['memo_'] : '';
	$cart->currency  = isset($draft_data['currency']) ? $draft_data['currency'] : '';
	$cart->rate      = isset($draft_data['rate']) ? $draft_data['rate'] : 1;

	// Re-apply tax_info if present
	if (isset($draft_data['tax_info']) && $draft_data['tax_info']) {
		$cart->tax_info = $draft_data['tax_info'];
	}

	if ($cart->order_id || isset($draft_data['journal_correction']))
		return \Notrinos\Core\JournalCorrection::post($cart, $draft_data, $draft_id);

	$trans_no = write_journal_entries($cart);

	// DIM-ALC-001: a guided allocation journal is confirmed against its run (digest, ledger rows) inside
	// the same transaction; a mismatch aborts the approval execution. Ordinary journals are untouched.
	if ($trans_no && isset($draft_data['dimension_allocation'])) {
		journal_allocation_include();
		if (!dimension_allocation_confirm_posted($draft_data, $trans_no, $draft_id))
			return false;
	}

	return $trans_no;
}

/** Load the guided allocation authority only when an allocation draft needs it. */
function journal_allocation_include()
{
	global $path_to_root;
	include_once($path_to_root . '/includes/tracking/tracking_allocation.inc');
}

/**
 * Approval submission hook: bind an allocation run to its draft.
 *
 * @param array $data     Draft data
 * @param int   $draft_id New draft identity
 * @return bool False aborts the submission
 */
function journal_allocation_draft_submitted($data, $draft_id)
{
	if (!is_array($data) || !isset($data['dimension_allocation']))
		return true;
	journal_allocation_include();
	return dimension_allocation_approval_submitted($data, $draft_id);
}

/**
 * Approval rejection/cancellation hook: release an allocation run.
 *
 * @param array  $draft_data Draft data
 * @param int    $draft_id   Draft identity
 * @param string $comments   Reviewer comment
 * @return bool False aborts the action
 */
function journal_allocation_draft_released($draft_data, $draft_id, $comments = '')
{
	if (!is_array($draft_data) || !isset($draft_data['dimension_allocation']))
		return true;
	journal_allocation_include();
	return dimension_allocation_approval_released($draft_data, $draft_id, $comments);
}

/**
 * Execute an approved Bank Payment draft.
 *
 * @param array $draft_data  Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id    Approval draft ID
 * @return int|false Posted transaction number or false on failure
 */
function execute_approved_bank_payment($draft_data, $reserved_trans_no, $draft_id)
{
	return execute_approved_bank_transaction($draft_data, $reserved_trans_no, $draft_id);
}

/**
 * Execute an approved Bank Deposit draft.
 *
 * @param array $draft_data  Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id    Approval draft ID
 * @return int|false Posted transaction number or false on failure
 */
function execute_approved_bank_deposit($draft_data, $reserved_trans_no, $draft_id)
{
	return execute_approved_bank_transaction($draft_data, $reserved_trans_no, $draft_id);
}

/**
 * Shared executor for Bank Payment and Bank Deposit.
 *
 * @param array $draft_data  Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id    Approval draft ID
 * @return int|false Posted transaction number or false on failure
 */
function execute_approved_bank_transaction($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;

	include_once($path_to_root . '/includes/ui/items_cart.inc');
	include_once($path_to_root . '/gl/includes/gl_db.inc');

	$cart = restore_items_cart_from_data($draft_data);

	if ($cart->order_id || isset($draft_data['bank_correction'])) {
		include_once($path_to_root.'/admin/db/attachments_db.inc');
		include_once($path_to_root.'/admin/db/voiding_db.inc');
		return \Notrinos\Core\BankCorrection::post($cart, $draft_data, $draft_id);
	}

	// Restore bank-specific fields
	$trans_type      = (int)$draft_data['trans_type'];
	$bank_account    = $draft_data['bank_account'];
	$date_           = $draft_data['tran_date'];
	$pay_type        = isset($draft_data['pay_type']) ? (int)$draft_data['pay_type'] : 0;
	$person_id       = isset($draft_data['person_id']) ? $draft_data['person_id'] : '';
	$person_detail_id = isset($draft_data['person_detail_id']) ? $draft_data['person_detail_id'] : '';
	$ref             = \Notrinos\Core\WaitingDocument::reference($trans_type, $draft_data['reference'], $date_);
	$memo_           = isset($draft_data['memo_']) ? $draft_data['memo_'] : '';
	$settled_amount  = isset($draft_data['settled_amount']) ? $draft_data['settled_amount'] : null;

	$trans = write_bank_transaction(
		$trans_type, 0, $bank_account,
		$cart, $date_,
		$pay_type, $person_id, $person_detail_id,
		$ref, $memo_, true, $settled_amount
	);

	if (is_array($trans)) {
		return (int)$trans[1]; // $trans = array(trans_type, trans_no)
	}

	return false;
}

// =====================================================
// AMOUNT GETTERS
// =====================================================

/**
 * Calculate the total amount of a journal entry draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float Total debit amount
 */
function get_journal_draft_amount($draft_data)
{
	$total = 0;
	if (!empty($draft_data['gl_items'])) {
		foreach ($draft_data['gl_items'] as $gl) {
			if ($gl['amount'] > 0)
				$total += $gl['amount'];
		}
	}
	return $total;
}

/**
 * Calculate the total amount of a bank transaction draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float Total amount
 */
function get_bank_draft_amount($draft_data)
{
	$total = 0;
	if (!empty($draft_data['gl_items'])) {
		foreach ($draft_data['gl_items'] as $gl) {
			$total += abs($gl['amount']);
		}
	}
	return $total;
}

// =====================================================
// DRAFT RENDERERS
// =====================================================

/**
 * Render the ledger lines of a journal or bank draft: account, tracking values, line memo, person and amounts.
 *
 * Names and memos can come from the form already encoded, so the output does not encode them twice.
 *
 * @param array $gl_items Lines of the draft
 * @param string $currency Currency of the amounts
 * @return string HTML representation
 */
function render_gl_draft_lines($gl_items, $currency)
{
	$axes = max(0, min(2, (int)get_company_pref('use_dimension')));
	$used = array(1 => false, 2 => false);
	foreach ($gl_items as $gl) {
		$used[1] = $used[1] || !empty($gl['dimension_id']);
		$used[2] = $used[2] || !empty($gl['dimension2_id']);
	}
	$show = array(1 => $axes >= 1 || $used[1], 2 => $axes >= 2 || $used[2]);

	$html = '<br><table class="tablestyle" width="100%"><tr><th>'._('Account').'</th>';
	foreach (array(1, 2) as $axis)
		if ($show[$axis])
			$html .= '<th>'.dimension_axis_label_html($axis).'</th>';
	$html .= '<th>'._('Person').'</th><th>'._('Memo').'</th><th>'.sprintf(_('Debit (%s)'), htmlspecialchars($currency, ENT_QUOTES, 'UTF-8'))
		.'</th><th>'.sprintf(_('Credit (%s)'), htmlspecialchars($currency, ENT_QUOTES, 'UTF-8'))."</th></tr>\n";

	$total = array('debit' => 0, 'credit' => 0);
	foreach ($gl_items as $gl) {
		$amount = (float)$gl['amount'];
		$total[$amount < 0 ? 'credit' : 'debit'] += abs($amount);
		$html .= '<tr><td>'.htmlspecialchars($gl['code_id'].' '.(isset($gl['description']) ? $gl['description'] : ''), ENT_QUOTES, 'UTF-8', false).'</td>';
		if ($show[1])
			$html .= '<td>'.get_dimension_string(isset($gl['dimension_id']) ? $gl['dimension_id'] : 0, true).'</td>';
		if ($show[2])
			$html .= '<td>'.get_dimension_string(isset($gl['dimension2_id']) ? $gl['dimension2_id'] : 0, true).'</td>';
		$html .= '<td>'.htmlspecialchars(isset($gl['person_name']) ? (string)$gl['person_name'] : '', ENT_QUOTES, 'UTF-8', false).'</td>';
		$html .= '<td>'.htmlspecialchars(isset($gl['reference']) ? (string)$gl['reference'] : '', ENT_QUOTES, 'UTF-8', false).'</td>';
		$html .= '<td align="right" nowrap>'.($amount > 0 ? price_format($amount) : '').'</td>';
		$html .= '<td align="right" nowrap>'.($amount < 0 ? price_format(-$amount) : '')."</td></tr>\n";
	}
	$html .= '<tr><td colspan="'.(3 + ($show[1] ? 1 : 0) + ($show[2] ? 1 : 0)).'"><b>'._('Total').'</b></td>';
	$html .= '<td align="right" nowrap><b>'.price_format($total['debit']).'</b></td>';
	$html .= '<td align="right" nowrap><b>'.price_format($total['credit'])."</b></td></tr></table>\n";
	return $html;
}

/**
 * Render label and value pairs of a ledger draft; empty values are left out.
 *
 * @param array $fields Pairs of label and plain text value
 * @return string HTML representation
 */
function render_gl_draft_fields($fields)
{
	$html = '<table class="tablestyle" width="100%">';
	foreach ($fields as $field)
		if (trim((string)$field[1]) !== '')
			$html .= '<tr><td width="200"><b>'.$field[0].'</b></td><td>'.nl2br(htmlspecialchars((string)$field[1], ENT_QUOTES, 'UTF-8', false))."</td></tr>\n";
	return $html."</table>\n";
}

/**
 * Render the source rows and the rule of a cost allocation, so the approver can compare them with the journal lines.
 *
 * @param array $marker Allocation marker of the draft: run_id, run_key and journal_sha256
 * @return string HTML representation, empty when the run is not available
 */
function render_allocation_draft_rule($marker)
{
	global $path_to_root;

	include_once($path_to_root.'/includes/tracking/tracking_allocation.inc');
	$run = dimension_allocation_get_run(isset($marker['run_id']) ? (int)$marker['run_id'] : 0);
	$payload = dimension_allocation_run_payload($run);
	if (!$run || !$payload || !isset($marker['journal_sha256']) || $run['journal_sha256'] !== $marker['journal_sha256'])
		return '<p><b>'._('The allocation of this journal could not be read. Check the lines above or reject the request.')."</b></p>\n";
	if ($run['run_kind'] === 'inverse')
		return '<p>'.sprintf(_('This journal reverses allocation run #%d.'), (int)$run['inverse_of_run_id'])."</p>\n";

	$request = isset($payload['request']) ? $payload['request'] : array('mode' => '', 'targets' => array(), 'sources' => array());
	$html = '<h3>'.sprintf(_('Allocation run #%d'), (int)$run['run_id']).'</h3>';
	$html .= '<table class="tablestyle" width="100%"><tr><th>'._('Target').'</th><th>'
		.($request['mode'] === 'percent' ? _('Percentage') : _('Amount'))."</th></tr>\n";
	foreach ($request['targets'] as $target)
		$html .= '<tr><td>'.get_dimension_string($target['dimension_id'], true).'</td><td align="right">'
			.($request['mode'] === 'percent' ? number_format2($target['value'] / 10000, 4).' %' : dimension_allocation_format_minor($target['value']))
			."</td></tr>\n";
	$html .= '</table><br><table class="tablestyle" width="100%"><tr><th>'._('Source').'</th><th>'._('Date').'</th><th>'._('Account')
		.'</th><th>'._('Memo').'</th><th>'._('Amount')."</th></tr>\n";
	$sources = dimension_allocation_load_sources($request['sources']);
	foreach ($sources ? $sources : array() as $source)
		$html .= '<tr><td>'.get_trans_view_str($source['type'], $source['type_no']).'</td><td>'.sql2date($source['tran_date']).'</td><td>'
			.htmlspecialchars($source['account'].' '.get_gl_account_name($source['account']), ENT_QUOTES, 'UTF-8', false).'</td><td>'
			.htmlspecialchars((string)$source['memo_'], ENT_QUOTES, 'UTF-8', false).'</td><td align="right" nowrap>'.price_format($source['amount'])
			."</td></tr>\n";
	return $html."</table>\n";
}

/**
 * Render a journal entry draft for the approval review UI.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string HTML representation
 */
function render_journal_draft($draft_data)
{
	$home = get_company_pref('curr_default');
	$currency = !empty($draft_data['currency']) ? $draft_data['currency'] : $home;
	$html = '';
	if (isset($draft_data['journal_correction'])) {
		$html = '<h3>'.sprintf(_('Correction of journal #%d'), (int)$draft_data['order_id']).'</h3>';
		$tax = $draft_data['tax_info'];
		$fields = array(array(_('VAT date'), $tax['tax_date'] ?? _('Not included in the tax register')));
		foreach (($tax['net_amount'] ?? array()) as $id => $net)
			if ($net)
				$fields[] = array(sprintf(_('Tax #%d at %s%%'), $id, $tax['rate'][$id]), price_format($net));
		$html .= render_gl_draft_fields($fields);
	}
	$html .= render_gl_draft_fields(array(
		array(_('Reference'), $draft_data['reference']),
		array(_('Journal Date'), $draft_data['tran_date']),
		array(_('Document Date'), isset($draft_data['doc_date']) ? $draft_data['doc_date'] : ''),
		array(_('Event Date'), isset($draft_data['event_date']) ? $draft_data['event_date'] : ''),
		array(_('Source Ref'), isset($draft_data['source_ref']) ? $draft_data['source_ref'] : ''),
		array(_('Memo'), isset($draft_data['memo_']) ? $draft_data['memo_'] : ''),
		array(_('Currency'), $currency),
		array(_('Exchange Rate'), $currency !== $home && isset($draft_data['rate']) ? $draft_data['rate'] : '')));

	if (!empty($draft_data['gl_items']))
		$html .= render_gl_draft_lines($draft_data['gl_items'], $currency);
	if (!empty($draft_data['dimension_allocation']))
		$html .= render_allocation_draft_rule($draft_data['dimension_allocation']);

	return $html;
}

/**
 * Render a bank transaction draft for the approval review UI.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string HTML representation
 */
function render_bank_draft($draft_data)
{
	$bank = !empty($draft_data['bank_account']) ? get_bank_account((int)$draft_data['bank_account']) : false;
	$currency = $bank ? $bank['bank_curr_code'] : get_company_pref('curr_default');
	$html = render_gl_draft_fields(array(
		array(_('Type'), (int)$draft_data['trans_type'] === ST_BANKPAYMENT ? _('Bank Payment') : _('Bank Deposit')),
		array(_('Reference'), $draft_data['reference']),
		array(_('Date'), $draft_data['tran_date']),
		array(_('Bank Account'), $bank ? html_entity_decode($bank['bank_account_name'], ENT_QUOTES, 'UTF-8') : ''),
		array(_('Person'), isset($draft_data['pay_type'], $draft_data['person_id'])
			? html_entity_decode((string)payment_person_name((int)$draft_data['pay_type'], $draft_data['person_id']), ENT_QUOTES, 'UTF-8') : ''),
		array(_('Memo'), isset($draft_data['memo_']) ? $draft_data['memo_'] : '')));

	if (isset($draft_data['bank_correction'])) {
		$fields = array(array(_('Correction of transaction'), '#'.(int)$draft_data['order_id']));
		if (!empty($draft_data['person_detail_id']))
			$fields[] = array(_('Branch'), $draft_data['person_detail_id']);
		if (isset($draft_data['settled_amount']))
			$fields[] = array(_('Settled Amount'), $draft_data['settled_amount']);
		foreach ($draft_data['bank_taxes'] as $tax)
			$fields[] = array(_('Tax'), sprintf('%s%% (%s)', $tax[1], $tax[2]));
		$html .= render_gl_draft_fields($fields);
	}
	if (!empty($draft_data['gl_items']))
		$html .= render_gl_draft_lines($draft_data['gl_items'], $currency);

	return $html;
}
