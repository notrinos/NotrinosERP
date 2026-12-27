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
$page_security = 'SA_RECONCILE';
$path_to_root = '..';

include($path_to_root.'/includes/db_pager.inc');
$help_context = 'General Ledger'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');

include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/data_checks.inc');

include_once($path_to_root.'/gl/includes/gl_db.inc');
include_once($path_to_root.'/includes/banking.inc');

use Notrinos\Banking\BankStatementImport;
use Notrinos\Banking\BankStatementReconciliation;

$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(800, 500);
if (user_use_date_picker())
	$js .= get_js_date_picker();

add_js_file('reconcile.js');

page(_($help_context = 'Reconcile Bank Account'), false, false, '', $js);

check_db_has_bank_accounts(_('There are no bank accounts defined in the system.'));

function check_date() {
	if (!is_date(get_post('reconcile_date'))) {
		display_error(_('Invalid reconcile date format'));
		set_focus('reconcile_date');
		return false;
	}
	return true;
}
/*
*	This function can be used directly in table pager 
*	if we would like to change page layout.
*/
function rec_checkbox($row) {
	$name = 'rec_' .$row['id'];
	$hidden = 'last['.$row['id'].']';
	$value = $row['reconciled'] != '';

	// The bank can clear an item after its period was closed. Only the mark is saved, the ledger entries stay as they are.
	// save also in hidden field for testing during 'Reconcile'
	return checkbox(null, $name, $value, true, _('Reconcile this transaction')).hidden($hidden, $value, false);
}

function fmt_debit($row) {
	return $row['amount'] >= 0 ? price_format($row['amount']) : '';
}

function fmt_credit($row) {
	return -$row['amount'] > 0 ? price_format(-$row['amount']) : '';
}

function fmt_person($trans) {
	return get_counterparty_name($trans['type'], $trans['trans_no']);
}

function fmt_memo($row) {
	return $row['memo_'];
}

function update_data() {
	global $Ajax;
	
	unset($_POST['beg_balance']);
	unset($_POST['end_balance']);
	$Ajax->activate('summary');
}

/** Parse an uploaded statement and bind a review to the current account, date and ending balance. */
function preview_bank_statement(): array
{
	$upload = $_FILES['bank_statement'] ?? [];
	if (($upload['error'] ?? null) !== UPLOAD_ERR_OK || !is_string($upload['tmp_name'] ?? null)
		|| !is_uploaded_file($upload['tmp_name'])) {
		throw new DomainException(_('Select a statement file to preview.'));
	}
	if (!is_string(get_post('reconcile_date')) || !check_date() || !is_string(get_post('end_balance'))
		|| get_post('end_balance') === '' || !check_num('end_balance') || !is_finite(input_num('end_balance'))) {
		throw new DomainException(_('Enter a valid statement date and ending balance.'));
	}
	$accountId = filter_var(get_post('bank_account'), FILTER_VALIDATE_INT, ['options' => ['min_range' => 1]]);
	if ($accountId === false) {
		throw new DomainException(_('Select a bank account in this company.'));
	}
	$account = BankStatementReconciliation::account($accountId);
	$date = get_post('reconcile_date');
	$sqlDate = date2sql($date);
	if ($sqlDate < substr($account['last_reconciled_date'], 0, 10)) {
		throw new DomainException(_('The statement date precedes the last bank reconciliation.'));
	}
	$contents = file_get_contents($upload['tmp_name'], false, null, 0, BankStatementImport::MAX_BYTES + 1);
	if ($contents === false) {
		throw new DomainException(_('Could not read the uploaded statement.'));
	}
	$format = get_post('bank_statement_format');
	if (!is_string($format)) {
		throw new DomainException(_('Select a bank statement format.'));
	}
	$entries = BankStatementImport::parse($contents, $format, $account['bank_curr_code']);
	if (max(array_column($entries, 'date')) > $sqlDate) {
		throw new DomainException(_('The statement contains entries after the reconcile date.'));
	}
	return ['token' => bin2hex(random_bytes(16)), 'company' => $_SESSION['wa_current_user']->cur_con,
		'account_id' => $accountId, 'account' => $account, 'date' => $date, 'balance' => input_num('end_balance'),
		'entries' => $entries, 'matches' => BankStatementReconciliation::matches($accountId, $entries)];
}

/** An import confirmation can only apply the preview shown for this company and form selection. */
function bank_statement_preview_is_current(array $preview): bool
{
	return $preview['company'] === $_SESSION['wa_current_user']->cur_con
		&& (string)$preview['account_id'] === get_post('bank_account')
		&& $preview['date'] === get_post('reconcile_date') && is_string(get_post('end_balance'))
		&& $preview['balance'] === input_num('end_balance');
}

/** Render the statement upload and the proposed matches with escaped bank-supplied references. */
function display_bank_statement_import(?array $preview): void
{
	display_heading(_('Import Bank Statement'));
	start_table(TABLESTYLE2);
	array_selector_row(_('Statement format:'), 'bank_statement_format', null,
		['csv' => _('CSV'), 'ofx' => _('OFX'), 'camt' => _('CAMT.053'), 'mt940' => _('MT940')]);
	file_row(_('Statement file:'), 'bank_statement', 'bank_statement');
	end_table(1);
	submit_center('PreviewBankStatement', _('Preview Matches'));
	if (!$preview) {
		return;
	}
	$matched = count($preview['matches']);
	display_heading(sprintf(_('%d of %d statement entries matched'), $matched, count($preview['entries'])));
	start_table(TABLESTYLE);
	table_header([_('Date'), _('Amount'), _('Statement Reference'), _('ERP Transaction')]);
	foreach ($preview['entries'] as $index => $entry) {
		start_row();
		label_cell(sql2date($entry['date']));
		amount_cell((float)$entry['amount']);
		label_cell(htmlspecialchars($entry['reference'], ENT_QUOTES | ENT_SUBSTITUTE, 'UTF-8'));
		$transaction = $preview['matches'][$index] ?? null;
		label_cell($transaction ? get_trans_view_str($transaction['type'], $transaction['trans_no']) : _('Unmatched'));
		end_row();
	}
	end_table(1);
	if ($matched) {
		hidden('bank_statement_token', $preview['token']);
		submit_center('ApplyBankStatement', _('Reconcile Matched Entries'));
	}
}

//---------------------------------------------------------------------------------------------
// Update db record if respective checkbox value has changed.
//
function change_tpl_flag($reconcile_id) {
	global	$Ajax;

	if (!check_date() 
		&& check_value('rec_'.$reconcile_id)) // temporary fix
		return false;

	if (get_post('bank_date')=='')	// new reconciliation
		$Ajax->activate('bank_date');

	$_POST['bank_date'] = date2sql(get_post('reconcile_date'));
	$reconcile_value = check_value('rec_'.$reconcile_id) ? ("'".$_POST['bank_date'] ."'") : 'NULL';
	
	update_reconciled_values($reconcile_id, $reconcile_value, $_POST['reconcile_date'], input_num('end_balance'), $_POST['bank_account']);
		
	$_POST['loaded_end_balance'] = get_post('end_balance'); // saved with the statement
	$Ajax->activate('loaded_end_balance');
	$Ajax->activate('reconciled');
	$Ajax->activate('difference');
	return true;
}

function set_tpl_flag($reconcile_id) {
	global	$Ajax;

	if (check_value('rec_'.$reconcile_id))
		return;

	if (get_post('bank_date')=='')	// new reconciliation
		$Ajax->activate('bank_date');

	$_POST['bank_date'] = date2sql(get_post('reconcile_date'));
	$reconcile_value =  ("'".$_POST['bank_date']."'");
	
	update_reconciled_values($reconcile_id, $reconcile_value, $_POST['reconcile_date'], input_num('end_balance'), $_POST['bank_account']);
		
	$_POST['loaded_end_balance'] = get_post('end_balance'); // saved with the statement
	$Ajax->activate('reconciled');
	$Ajax->activate('difference');
}

if (!isset($_POST['reconcile_date'])) { // init page
	$_POST['reconcile_date'] = new_doc_date();
//	$_POST['bank_date'] = date2sql(Today());
}

if (list_updated('bank_account')) {
	$Ajax->activate('bank_date');
	update_data();
}
if (list_updated('bank_date')) {
	$_POST['reconcile_date'] = 
		get_post('bank_date')=='' ? Today() : sql2date($_POST['bank_date']);
	update_data();
}
$typed_end_balance = null;
if (get_post('_reconcile_date_changed')) {
	// A balance that was typed before the date belongs to the statement being entered.
	if (get_post('end_balance') !== '' && isset($_POST['loaded_end_balance'])
		&& round(input_num('end_balance') - input_num('loaded_end_balance'), user_price_dec()) != 0)
		$typed_end_balance = $_POST['end_balance'];
	$_POST['bank_date'] = check_date() ? date2sql(get_post('reconcile_date')) : '';
	$Ajax->activate('bank_date');
	update_data();
}

$statementPreview = null;
if (isset($_POST['PreviewBankStatement']) || isset($_POST['ApplyBankStatement'])) {
	$previous = $_SESSION['bank_statement_preview'] ?? null;
	unset($_SESSION['bank_statement_preview']);
	try {
		if (isset($_POST['ApplyBankStatement'])) {
			$token = get_post('bank_statement_token');
			if (!$previous || !is_string($token) || !hash_equals($previous['token'], $token)
				|| !bank_statement_preview_is_current($previous)) {
				throw new DomainException(_('The statement preview expired or the selection changed. Preview it again.'));
			}
			$matched = BankStatementReconciliation::apply($previous);
			$_POST['bank_date'] = date2sql($previous['date']);
			update_data();
			display_notification(sprintf(_('%d bank entries reconciled.'), $matched));
		} else {
			$statementPreview = $_SESSION['bank_statement_preview'] = preview_bank_statement();
		}
	} catch (InvalidArgumentException | DomainException | DimensionFinancialReferenceWriteException $exception) {
		display_error(_($exception->getMessage()));
	}
} else {
	$id = find_submit('_rec_');
	if ($id != -1)
		change_tpl_flag($id);

	if (isset($_POST['last']) && isset($_POST['Reconcile'])) {
		set_focus('bank_date');
		foreach($_POST['last'] as $id => $value)
			if ($value != check_value('rec_'.$id))
				if(!change_tpl_flag($id)) break;

		$Ajax->activate('_page_body');
	}

	if (isset($_POST['last']) && isset($_POST['ReconcileAll'])) {
		set_focus('bank_date');
		foreach($_POST['last'] as $id => $value)
			set_tpl_flag($id);

		$Ajax->activate('_page_body');
	}
}

//------------------------------------------------------------------------------------------------

start_form(true);
start_table(TABLESTYLE_NOBORDER);
start_row();
bank_accounts_list_cells(_('Account:'), 'bank_account', null, true);

bank_reconciliation_list_cells(_('Bank Statement:'), get_post('bank_account'), 'bank_date', null, true, _('New'));
end_row();
end_table(1);

$result = get_max_reconciled(get_post('reconcile_date'), $_POST['bank_account']);

if ($row = db_fetch($result)) {
	$_POST['reconciled'] = price_format($row['end_balance']-$row['beg_balance']);
	$total = $row['total'];
	if (!isset($_POST['beg_balance'])) { // new selected account/statement
		$_POST['last_date'] = sql2date($row['last_date'] ? $row['last_date'] : '');
		$_POST['beg_balance'] = price_format($row['beg_balance']);
		$_POST['end_balance'] = price_format($row['end_balance']);
		$saved_statement = false;
		if (get_post('bank_date')) {
			// if it is the last updated bank statement retrieve ending balance
			$saved_statement = get_ending_reconciled($_POST['bank_account'], $_POST['bank_date']);
			if ($saved_statement)
				$_POST['end_balance'] = price_format($saved_statement['ending_reconcile_balance']);
		}
		$_POST['loaded_end_balance'] = $_POST['end_balance'];
		if ($typed_end_balance !== null && $typed_end_balance !== $_POST['end_balance']) {
			if ($saved_statement)
				display_warning(sprintf(_('The bank statement of this date is already saved. Its ending balance %s replaces the entered %s.'),
					$_POST['end_balance'], htmlspecialchars($typed_end_balance, ENT_QUOTES, 'UTF-8')));
			else
				$_POST['end_balance'] = $typed_end_balance;
		}
	} 
}

div_start('summary');

start_table(TABLESTYLE);
$th = array(_('Reconcile Date'), _('Beginning<br>Balance'), _('Ending<br>Balance'), _('Account<br>Total'),_('Reconciled<br>Amount'), _('Difference'));
table_header($th);
start_row();

date_cells('', 'reconcile_date', _('Date of bank statement to reconcile'), get_post('bank_date')=='', 0, 0, 0, null, true);
amount_cells_ex('', 'beg_balance', 15);
amount_cells_ex('', 'end_balance', 15);
hidden('loaded_end_balance', get_post('loaded_end_balance'));

$reconciled = input_num('reconciled');
$difference = input_num('end_balance') - input_num('beg_balance') - $reconciled;

amount_cell($total);
amount_cell($reconciled, false, '', 'reconciled');
amount_cell($difference, false, '', 'difference');

end_row();
end_table(1);
div_end();

display_bank_statement_import($statementPreview);

//------------------------------------------------------------------------------------------------

if (!isset($_POST['bank_account']))
	$_POST['bank_account'] = '';

$sql = get_sql_for_bank_account_reconcile(get_post('bank_account'), get_post('reconcile_date'));

$act = get_bank_account($_POST['bank_account']);
display_heading($act['bank_account_name'].' - '.$act['bank_curr_code']);

$cols = array(
	_('Type') => array('fun'=>'pager_systype_name', 'ord'=>''),
	_('#') => array('fun'=>'pager_trans_view_link', 'ord'=>''),
	_('Reference'), 
	_('Date') => 'date',
	_('Debit') => array('align'=>'right', 'fun'=>'fmt_debit'), 
	_('Credit') => array('align'=>'right','insert'=>true, 'fun'=>'fmt_credit'), 
	_('Person/Item') => array('fun'=>'fmt_person'), 
	_('Memo') => array('fun'=>'fmt_memo'),
	array('insert'=>true, 'fun'=>'pager_gl_view_link'),
	'X'=>array('insert'=>true, 'fun'=>'rec_checkbox')
);
$table =& new_db_pager('trans_tbl', $sql, $cols);

$table->width = '80%';
display_db_pager($table);

br(1);
echo '<center>';
submit('Reconcile', _('Reconcile'), true, '', null);
submit('ReconcileAll', _('Reconcile All'), true, '');
submit_js_confirm('ReconcileAll', _('Reconcile every transaction in this list, also those the bank has not cleared yet?'));
echo '</center>';
end_form();

end_page();
