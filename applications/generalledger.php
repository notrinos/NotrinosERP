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
class GeneralLedgerApp extends application {
	function __construct() {
		parent::__construct('GL', _($this->help_context = '&General Ledger'));

		$this->add_module(_('Transactions'));
		$this->add_lapp_function(0, _('&Payments'), 'gl/gl_bank.php?NewPayment=Yes', 'SA_PAYMENT', MENU_TRANSACTION);
		$this->add_lapp_function(0, _('&Deposits'), 'gl/gl_bank.php?NewDeposit=Yes', 'SA_DEPOSIT', MENU_TRANSACTION);
		$this->add_lapp_function(0, _('Bank Account &Transfers'), 'gl/bank_transfer.php?', 'SA_BANKTRANSFER', MENU_TRANSACTION);
		$this->add_rapp_function(0, _('&Journal Entry'), 'gl/gl_journal.php?NewJournal=Yes', 'SA_JOURNALENTRY', MENU_TRANSACTION);
		// DIM-ALC-001: guided approved Dimension allocation and reclassification journals (same journal authority).
		$this->add_rapp_function(0, _('Cost &Allocation Journal'), 'gl/gl_allocation.php?', 'SA_JOURNALENTRY', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		// DIM-ALC-002: versioned measured drivers (overhead and labor) and driver-based allocation runs.
		$this->add_rapp_function(0, _('Cost Allocation &Drivers'), 'gl/gl_allocation_driver.php?', 'SA_JOURNALENTRY', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(0, _('&Budget Entry'), 'gl/gl_budget.php?', 'SA_BUDGETENTRY', MENU_TRANSACTION, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(0, _('Budget Baselines and &Revisions'), 'gl/gl_budget_version.php?', 'SA_BUDGETENTRY', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		// DIM-ADV-001: advisory purchase commitments, separately activated reservations and the forecast.
		$this->add_rapp_function(0, _('Commitments, Reservations and &Forecast'), 'gl/gl_commitment_forecast.php?', 'SA_BUDGETENTRY', MENU_TRANSACTION, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(0, _('&Reconcile Bank Account'), 'gl/bank_account_reconcile.php?', 'SA_RECONCILE', MENU_TRANSACTION);
		$this->add_rapp_function(0, _('Revenue / &Costs Accruals'), 'gl/accruals.php?', 'SA_ACCRUALS', MENU_TRANSACTION, MENU_PROFILE_STANDARD);

		$this->add_module(_('Inquiries and Reports'));
		$this->add_lapp_function(1, _('&Journal Inquiry'), 'gl/inquiry/journal_inquiry.php?', 'SA_GLANALYTIC', MENU_INQUIRY);
		$this->add_lapp_function(1, _('GL &Inquiry'), 'gl/inquiry/gl_account_inquiry.php?', 'SA_GLTRANSVIEW', MENU_INQUIRY);
		$this->add_lapp_function(1, _('Bank Account &Inquiry'), 'gl/inquiry/bank_inquiry.php?', 'SA_BANKTRANSVIEW', MENU_INQUIRY);
		$this->add_lapp_function(1, _('Ta&x Inquiry'), 'gl/inquiry/tax_inquiry.php?', 'SA_TAXREP', MENU_INQUIRY);
		// DIM-UX-002: the Overview of the Cost & Profit Tracking pages that live in this menu and in Cost & Profit Tracking.
		if (module_enabled('tracking'))
			$this->add_lapp_function(1, _('Cost & Profit &Tracking Overview'), 'tracking/overview.php?', 'SA_DIMTRANSVIEW', MENU_INQUIRY, MENU_PROFILE_STANDARD);

		$this->add_rapp_function(1, _('Trial &Balance'), 'gl/inquiry/gl_trial_balance.php?', 'SA_GLANALYTIC', MENU_INQUIRY);
		$this->add_rapp_function(1, _('&Group Trial Balance'), 'gl/inquiry/group_trial_balance.php?', 'SA_GL_CONSOLIDATION', MENU_INQUIRY, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(1, _('Balance &Sheet Drilldown'), 'gl/inquiry/balance_sheet.php?', 'SA_GLANALYTIC', MENU_INQUIRY);
		$this->add_rapp_function(1, _('&Profit and Loss Drilldown'), 'gl/inquiry/profit_loss.php?', 'SA_GLANALYTIC', MENU_INQUIRY);
		$this->add_rapp_function(1, _('Banking &Reports'), 'reporting/reports_main.php?Class=5', 'SA_BANKREP', MENU_REPORT);
		$this->add_rapp_function(1, _('Cash &Flow Statement and Forecast'), 'gl/inquiry/cash_flow.php?', 'SA_GLREP', MENU_REPORT, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(1, _('General Ledger &Reports'), 'reporting/reports_main.php?Class=6', 'SA_GLREP', MENU_REPORT);

		$this->add_module(_('Maintenance'));
		$this->add_lapp_function(2, _('Bank &Accounts'), 'gl/manage/bank_accounts.php?', 'SA_BANKACCOUNT', MENU_MAINTENANCE);
		$this->add_lapp_function(2, _('&Quick Entries'), 'gl/manage/gl_quick_entries.php?', 'SA_QUICKENTRY', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(2, _('Account &Tags'), 'admin/tags.php?type=account', 'SA_GLACCOUNTTAGS', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(2, '','');
		$this->add_lapp_function(2, _('&Currencies'), 'gl/manage/currencies.php?', 'SA_CURRENCY', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(2, _('&Exchange Rates'), 'gl/manage/exchange_rates.php?', 'SA_EXCHANGERATE', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);

		$this->add_rapp_function(2, _('&GL Accounts'), 'gl/manage/gl_accounts.php?', 'SA_GLACCOUNT', MENU_ENTRY);
		$this->add_rapp_function(2, _('GL Account &Groups'), 'gl/manage/gl_account_types.php?', 'SA_GLACCOUNTGROUP', MENU_MAINTENANCE);
		$this->add_rapp_function(2, _('GL Account &Classes'), 'gl/manage/gl_account_classes.php?', 'SA_GLACCOUNTCLASS', MENU_MAINTENANCE);
		$this->add_rapp_function(2, _('&Closing GL Transactions'), 'gl/manage/close_period.php?', 'SA_GLCLOSE', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(2, _('&Revaluation of Currency Accounts'), 'gl/manage/revaluate_currencies.php?', 'SA_EXCHANGERATE', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);

		$this->add_extensions();
	}
}
