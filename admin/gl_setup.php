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
$page_security = 'SA_GLSETUP';
$path_to_root = '..';
$help_context = 'Setup'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');

$js = '';
if ($SysPrefs->use_popup_windows && $SysPrefs->use_popup_search)
	$js .= get_js_open_window(900, 500);

page(_($help_context = 'System and General GL Setup'), false, false, '', $js);

include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/data_checks.inc');

include_once($path_to_root.'/admin/db/company_db.inc');

//-------------------------------------------------------------------------------------------------

function can_process() {
	$limits = array('past_due_days' => 100, 'default_quote_valid_days' => 32767,
		'default_delivery_required' => 32767, 'default_receival_required' => 32767,
		'default_workorder_required' => 2147483647, 'default_dim_required' => 2147483647);
	foreach ($limits as $field => $maximum) {
		$value = get_post($field);
		if (!is_string($value) || !preg_match('/^[0-9]+$/D', $value) || $value > $maximum) {
			display_error(sprintf(_('Enter a whole number of days from 0 to %d.'), $maximum));
			set_focus($field);
			return false;
		}
	}
	$credit = \Notrinos\Core\UserAmount::parse(get_post('default_credit_limit'));
	if ($credit === false || $credit < 0) {
		display_error(_('Enter a valid nonnegative default credit limit.'));
		set_focus('default_credit_limit');
		return false;
	}
	if (!check_num('po_over_receive', 0, 100)) {
		display_error(_('The delivery over-receive allowance must be between 0 and 100.'));
		set_focus('po_over_receive');
		return false;
	}
	if (!check_num('po_over_charge', 0, 100)) {
		display_error(_('The invoice over-charge allowance must be between 0 and 100.'));
		set_focus('po_over_charge');
		return false;
	}
	$grn_act = get_company_pref('grn_clearing_act');
	$post_grn_act = get_post('grn_clearing_act');
	if ($post_grn_act == null)
		$post_grn_act = 0;
	if (($post_grn_act != $grn_act) && db_num_rows(get_grn_items(0, '', true))) {
		display_error(_('Before GRN Clearing Account can be changed all GRNs have to be invoiced'));
		$_POST['grn_clearing_act'] = $grn_act;
		set_focus('grn_clearing_account');
		return false;
	}
	if (!is_account_balancesheet(get_post('retained_earnings_act')) || is_account_balancesheet(get_post('profit_loss_year_act'))) {
		display_error(_('The Retained Earnings Account should be a Balance Account or the Profit and Loss Year Account should be an Expense Account (preferred the last one in the Expense Class)'));
		return false;
	}
	list($field, $reason) = \Notrinos\Accounting\AccountingMethods::problem(\Notrinos\Accounting\AccountingMethods::read($_POST));
	if ($field !== '') {
		display_error($reason);
		set_focus($field);
		return false;
	}
	return true;
}

//-------------------------------------------------------------------------------------------------

// Read exactly the preferences this form can replace, including optional accounts.
$gl_fields = array('retained_earnings_act', 'profit_loss_year_act', 'debtors_act', 'pyt_discount_act',
		'creditors_act', 'freight_act', 'deferred_income_act', 'exchange_diff_act', 'bank_charge_act', 'default_sales_act', 'default_sales_discount_act',
		'default_prompt_payment_act', 'default_inventory_act', 'default_cogs_act', 'depreciation_period', 'default_loss_on_asset_disposal_act',
		'default_adj_act', 'default_inv_sales_act', 'default_wip_act', 'legal_text', 'past_due_days', 'default_workorder_required',
		'default_dim_required', 'default_receival_required', 'default_delivery_required', 'default_quote_valid_days', 'grn_clearing_act',
		'tax_algorithm', 'no_zero_lines_amount', 'show_po_item_codes', 'accounts_alpha', 'loc_notification', 'print_invoice_no',
		'allow_negative_prices', 'print_item_images_on_quote', 'allow_negative_stock'=> 0, 'accumulate_shipping'=> 0, 'po_over_receive' => 0.0,
		'po_over_charge' => 0.0, 'default_credit_limit'=>0.0);
$names = array_merge(array_keys(get_post($gl_fields)), array_keys(\Notrinos\Accounting\AccountingMethods::read([])));

if (isset($_POST['submit']) && can_process()) {
	if (!begin_transaction())
		display_error(_('Cannot start the settings update.'));
	else {
		$current = gl_setup_values($names, true);
		$revision = get_post('edit_revision');
		if (!is_string($revision) || !hash_equals(\Notrinos\Core\MaintenanceRevision::token('sys_prefs', $current), $revision)) {
			cancel_transaction();
			display_error(_('The GL settings have changed. Review the current values before saving.'));
		} elseif (update_company_prefs(get_post($gl_fields))
			&& \Notrinos\Accounting\AccountingMethods::save(\Notrinos\Accounting\AccountingMethods::read($_POST))
			&& commit_transaction())
			display_notification(_('The general GL setup has been updated.'));
		else {
			cancel_transaction();
			display_error(_('The GL settings could not be saved.'));
		}
	}
}

//-------------------------------------------------------------------------------------------------

start_form();

start_outer_table(TABLESTYLE2);

table_section(1);

$myrow = gl_setup_values($names);
\Notrinos\Core\MaintenanceRevision::editor('sys_prefs', $myrow);
$_SESSION['SysPrefs']->prefs = $myrow + array_diff_key(get_company_prefs(), array_flip($names));

$_POST['retained_earnings_act']  = $myrow['retained_earnings_act'];
$_POST['profit_loss_year_act']  = $myrow['profit_loss_year_act'];
$_POST['debtors_act']  = $myrow['debtors_act'];
$_POST['creditors_act']  = $myrow['creditors_act'];
$_POST['freight_act'] = $myrow['freight_act'];
$_POST['deferred_income_act'] = $myrow['deferred_income_act'];
$_POST['pyt_discount_act']  = $myrow['pyt_discount_act'];

$_POST['exchange_diff_act'] = $myrow['exchange_diff_act'];
$_POST['exchange_loss_act'] = $myrow['exchange_loss_act'] ?? '';
$_POST['bank_charge_act'] = $myrow['bank_charge_act'];
$_POST['tax_algorithm'] = $myrow['tax_algorithm'];
$_POST['default_sales_act'] = $myrow['default_sales_act'];
$_POST['default_sales_discount_act']  = $myrow['default_sales_discount_act'];
$_POST['default_prompt_payment_act']  = $myrow['default_prompt_payment_act'];

$_POST['default_inventory_act'] = $myrow['default_inventory_act'];
$_POST['default_cogs_act'] = $myrow['default_cogs_act'];
$_POST['default_adj_act'] = $myrow['default_adj_act'];
$_POST['stock_shortage_act'] = $myrow['stock_shortage_act'] ?? '';
$_POST['stock_surplus_act'] = $myrow['stock_surplus_act'] ?? '';
$_POST['default_inv_sales_act'] = $myrow['default_inv_sales_act'];
$_POST['default_wip_act'] = $myrow['default_wip_act'];

$_POST['allow_negative_stock'] = $myrow['allow_negative_stock'];

$_POST['po_over_receive'] = percent_format($myrow['po_over_receive']);
$_POST['po_over_charge'] = percent_format($myrow['po_over_charge']);
$_POST['past_due_days'] = $myrow['past_due_days'];

$_POST['grn_clearing_act'] = $myrow['grn_clearing_act'];

$_POST['default_credit_limit'] = price_format($myrow['default_credit_limit']);
$_POST['legal_text'] = $myrow['legal_text'];
$_POST['accumulate_shipping'] = $myrow['accumulate_shipping'];

$_POST['default_workorder_required'] = $myrow['default_workorder_required'];
$_POST['default_dim_required'] = $myrow['default_dim_required'];
$_POST['default_delivery_required'] = $myrow['default_delivery_required'];
$_POST['default_receival_required'] = $myrow['default_receival_required'];
$_POST['default_quote_valid_days'] = $myrow['default_quote_valid_days'];
$_POST['no_zero_lines_amount'] = $myrow['no_zero_lines_amount'];
$_POST['show_po_item_codes'] = $myrow['show_po_item_codes'];
$_POST['accounts_alpha'] = $myrow['accounts_alpha'];
$_POST['loc_notification'] = $myrow['loc_notification'];
$_POST['print_invoice_no'] = $myrow['print_invoice_no'];
$_POST['allow_negative_prices'] = $myrow['allow_negative_prices'];
$_POST['print_item_images_on_quote'] = $myrow['print_item_images_on_quote'];
$_POST['default_loss_on_asset_disposal_act'] = $myrow['default_loss_on_asset_disposal_act'];
$_POST['depreciation_period'] = $myrow['depreciation_period'];

table_section_title(_('General GL'));

text_row(_('Past Due Days Interval:'), 'past_due_days', $_POST['past_due_days'], 6, 20, '', '', _('days'));
accounts_type_list_row(_('Accounts Type:'), 'accounts_alpha', $_POST['accounts_alpha']); 
gl_all_accounts_list_row(_('Retained Earnings:'), 'retained_earnings_act', $_POST['retained_earnings_act']);
gl_all_accounts_list_row(_('Profit/Loss Year:'), 'profit_loss_year_act', $_POST['profit_loss_year_act']);
gl_all_accounts_list_row(_('Exchange Variances Account:'), 'exchange_diff_act', $_POST['exchange_diff_act']);
gl_all_accounts_list_row(_('Exchange Loss Account (optional):'), 'exchange_loss_act', $_POST['exchange_loss_act'], true, false, _('Not used'));
label_row(null, _('Leave this empty to post exchange gains and losses to the Exchange Variances Account. Choose an account to post losses there and keep only gains on the Exchange Variances Account. Earlier entries do not change.'), '', "colspan=2");
gl_all_accounts_list_row(_('Bank Charges Account:'), 'bank_charge_act', $_POST['bank_charge_act']);
tax_algorithm_list_row(_('Tax Algorithm:'), 'tax_algorithm', $_POST['tax_algorithm']);

table_section_title(_('Tracking Defaults'));

text_row(_('Tracking Value Required By After:'), 'default_dim_required', $_POST['default_dim_required'], 6, 20, '', '', _('days'));


table_section_title(_('Customers and Sales'));

amount_row(_('Default Credit Limit:'), 'default_credit_limit', $_POST['default_credit_limit']);
yesno_list_row(_('Invoice Identification:'), 'print_invoice_no', $_POST['print_invoice_no'], $name_yes = _('Number'), $name_no=_('Reference'));
check_row(_('Accumulate batch shipping:'), 'accumulate_shipping', null);
check_row(_('Print Item Image on Quote:'), 'print_item_images_on_quote', null);
textarea_row(_('Legal Text on Invoice:'), 'legal_text', $_POST['legal_text'], 32, 4);
gl_all_accounts_list_row(_('Shipping Charged Account:'), 'freight_act', $_POST['freight_act']);
gl_all_accounts_list_row(_('Deferred Income Account:'), 'deferred_income_act', $_POST['deferred_income_act'], true, false, _('Not used'), false, false, false);

table_section_title(_('Customers and Sales Defaults'));
// default for customer branch
gl_all_accounts_list_row(_('Receivable Account:'), 'debtors_act');
gl_all_accounts_list_row(_('Sales Account:'), 'default_sales_act', null, false, false, true);
gl_all_accounts_list_row(_('Sales Discount Account:'), 'default_sales_discount_act');
gl_all_accounts_list_row(_('Prompt Payment Discount Account:'), 'default_prompt_payment_act');
text_row(_('Quote Valid Days:'), 'default_quote_valid_days', $_POST['default_quote_valid_days'], 6, 20, '', '', _('days'));
text_row(_('Delivery Required By:'), 'default_delivery_required', $_POST['default_delivery_required'], 6, 20, '', '', _('days'));

table_section(2);

table_section_title(_('Suppliers and Purchasing Defaults'));

percent_row(_('Delivery Over-Receive Allowance:'), 'po_over_receive');
percent_row(_('Invoice Over-Charge Allowance:'), 'po_over_charge');

gl_all_accounts_list_row(_('Payable Account:'), 'creditors_act', $_POST['creditors_act']);
gl_all_accounts_list_row(_('Purchase Discount Account:'), 'pyt_discount_act', $_POST['pyt_discount_act']);
gl_all_accounts_list_row(_('GRN Clearing Account:'), 'grn_clearing_act', get_post('grn_clearing_act'), true, false, _('No postings on GRN'));
text_row(_('Receival Required By:'), 'default_receival_required', $_POST['default_receival_required'], 6, 20, '', '', _('days'));
check_row(_('Show PO item codes:'), 'show_po_item_codes', null);

table_section_title(_('Inventory'));

check_row(_('Allow Negative Inventory:'), 'allow_negative_stock', null);
label_row(null, _('Warning:  This may cause a delay in GL postings'), '', "class='stockmankofg' colspan=2"); 
check_row(_('No zero-amounts (Service):'), 'no_zero_lines_amount', null);
check_row(_('Location Notifications:'), 'loc_notification', null);
check_row(_('Allow Negative Prices:'), 'allow_negative_prices', null);
gl_all_accounts_list_row(_('Stock Shortage Account (optional):'), 'stock_shortage_act', $_POST['stock_shortage_act'], true, false, _('Not used'));
gl_all_accounts_list_row(_('Stock Surplus Account (optional):'), 'stock_surplus_act', $_POST['stock_surplus_act'], true, false, _('Not used'));
label_row(null, _('Leave these empty to post stock differences to the adjustment account of the item. Choose accounts to hold the differences of cycle counts and manual inventory adjustments until you decide, then clear them with a journal entry.')
	.' '._('Enter your opening stock first: with these accounts, opening stock entered as an inventory adjustment goes to the surplus account.')
	.' '._('Scrap, supplier returns, asset disposals and cost corrections still use the adjustment account. Earlier entries do not change.'), '', "colspan=2");

table_section_title(_('Items Defaults'));
gl_all_accounts_list_row(_('Sales Account:'), 'default_inv_sales_act', $_POST['default_inv_sales_act']);
gl_all_accounts_list_row(_('Inventory Account:'), 'default_inventory_act', $_POST['default_inventory_act']);
// this one is default for items and suppliers (purchase account)
gl_all_accounts_list_row(_('C.O.G.S. Account:'), 'default_cogs_act', $_POST['default_cogs_act']);
gl_all_accounts_list_row(_('Inventory Adjustments Account:'), 'default_adj_act', $_POST['default_adj_act']);
gl_all_accounts_list_row(_('WIP Account:'), 'default_wip_act', $_POST['default_wip_act']);

table_section_title(_('Fixed Assets Defaults'));

gl_all_accounts_list_row(_('Loss On Asset Disposal Account:'), 'default_loss_on_asset_disposal_act', $_POST['default_loss_on_asset_disposal_act']);
array_selector_row (_('Depreciation Period:'), 'depreciation_period', $_POST['depreciation_period'], array(FA_MONTHLY => _('Monthly'), FA_YEARLY => _('Yearly')));

table_section_title(_('Manufacturing Defaults'));

text_row(_('Work Order Required By After:'), 'default_workorder_required', $_POST['default_workorder_required'], 6, 20, '', '', _('days'));

end_outer_table(1);

submit_center('submit', _('Update'), true, '', 'default');

end_form(2);

end_page();
