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

/**
 * Warranty Provision Settings — configure GL accounts and rates for
 * automatic warranty provision accrual. A user posts the releases.
 *
 * Access: SA_TRACKINGSETTINGS
 */
use Notrinos\Inventory\WarrantyProvisionAccounts;

$page_security = 'SA_TRACKINGSETTINGS';
$path_to_root = '../..';
$help_context = 'Inventory'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');

$_SESSION['page_title'] = _($help_context = 'Warranty Provision Settings');

page($_SESSION['page_title']);

include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/inventory/includes/db/warranty_provision_db.inc');

//----------------------------------------------------------------------
// Save settings
//----------------------------------------------------------------------
if (isset($_POST['save'])) {
	$provision_account = get_post('warranty_provision_account', '');
	$expense_account = get_post('warranty_expense_account', '');
	$rate = \Notrinos\Core\UserAmount::parse(get_post('warranty_provision_rate'));
	$enabled = check_value('warranty_provision_enabled') ? 1 : 0;
	$input_error = 0;

	// Validate: rate must be non-negative
	if ($rate === false || $rate < 0) {
		display_error(_('Enter a valid warranty provision rate of zero or more.'));
		set_focus('warranty_provision_rate');
		$input_error = 1;
	}

	list($field, $problem) = WarrantyProvisionAccounts::problem($provision_account, $expense_account, $enabled);
	if ($problem !== '') {
		display_error($problem);
		set_focus($field);
		$input_error = 1;
	}

	if (!$input_error && begin_warranty_settings_change()) {
		if (set_company_pref('warranty_provision_account', 'tracking', 'VARCHAR', 15, $provision_account)
			&& set_company_pref('warranty_expense_account', 'tracking', 'VARCHAR', 15, $expense_account)
			&& set_company_pref('warranty_provision_rate', 'tracking', 'REAL', 8, $rate)
			&& set_company_pref('warranty_provision_enabled', 'tracking', 'TINYINT', 1, $enabled)
			&& commit_transaction()) {
			display_notification(_('Warranty provision settings have been updated.'));
		} else {
			cancel_transaction();
			display_error(_('Warranty provision settings could not be saved.'));
		}
	}
	$Ajax->activate('_page_body');
}

//----------------------------------------------------------------------
// Load current settings
//----------------------------------------------------------------------
$SysPrefs->refresh();
$config = get_warranty_provision_config();

//----------------------------------------------------------------------
// Form
//----------------------------------------------------------------------
start_form();
hidden('warranty_revision', warranty_settings_revision(get_company_prefs()));

start_outer_table(TABLESTYLE2);

table_section(1);
table_section_title(_('Warranty Provision GL Settings'));

check_row(_('Enable Automatic Warranty Provision:'), 'warranty_provision_enabled', $config['enabled']);

gl_all_accounts_list_row(_('Warranty Provision Account (Liability):'), 'warranty_provision_account',
	$config['provision_account'], true, false, _('Select a liability account for warranty provision'));

gl_all_accounts_list_row(_('Warranty Expense Account (P&&L):'), 'warranty_expense_account',
	$config['expense_account'], true, false, _('Select an expense account for warranty costs'));

text_row(_('Default Provision Rate (%):'), 'warranty_provision_rate',
	str_replace('.', $SysPrefs->decseps[user_dec_sep()], (string)$config['rate']), 12, 40,
	_('Percentage of item cost to accrue as warranty provision'));

table_section(2);
table_section_title(_('How It Works'));

label_row(_('At Delivery:'), _('When a warranted item is delivered, an accrual is posted:'));
label_row('', _('DR: Warranty Expense Account (P&L)'));
label_row('', _('CR: Warranty Provision Account (Liability)'));
label_row('', '');
label_row(_('Amount:'), _('Item Cost x Quantity x Provision Rate (%)'));
label_row('', '');
label_row(_('On Expiry/Resolution:'), _('When the warranty expires or a claim is resolved, the provision is listed as due under Warranty Provision Inquiry. A user reviews the list and posts the release:'));
label_row('', _('DR: Warranty Provision Account'));
label_row('', _('CR: Warranty Expense Account'));

// Show current balance
$balance = get_warranty_provision_balance();
label_row('', '');
label_row(_('Current Outstanding Provision:'), price_format($balance),
	'style="font-weight:bold; font-size:14px;"');

end_outer_table(1);

submit_center('save', _('Save Settings'), true, '', 'default');

end_form();
end_page();
