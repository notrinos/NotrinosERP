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
class SetupApp extends application {
	function __construct() {
		parent::__construct('system', _($this->help_context = 'S&etup'));

		$this->add_module(_('Company Setup'));
		$this->add_lapp_function(0, _('&Company Setup'), 'admin/company_preferences.php?', 'SA_SETUPCOMPANY', MENU_SETTINGS);
		$this->add_lapp_function(0, _('&User Accounts Setup'), 'admin/users.php?', 'SA_USERS', MENU_SETTINGS);
		$this->add_lapp_function(0, _('Authenticated &Sessions'), 'admin/user_sessions.php?', 'SA_USERS', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(0, _('Federated Identity &Links'), 'admin/federation_first_link.php?', 'SA_USERS', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);
		$this->add_lapp_function(0, _('&Access Setup'), 'admin/security_roles.php?', 'SA_SECROLES', MENU_SETTINGS);
		$this->add_lapp_function(0, _('&Display Setup'), 'admin/display_prefs.php?', 'SA_SETUPDISPLAY', MENU_SETTINGS);
		$this->add_lapp_function(0, _('Transaction &References'), 'admin/forms_setup.php?', 'SA_FORMSETUP', MENU_SETTINGS, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(0, _('&Taxes'), 'taxes/tax_types.php?', 'SA_TAXRATES', MENU_MAINTENANCE);
		$this->add_rapp_function(0, _('Tax &Groups'), 'taxes/tax_groups.php?', 'SA_TAXGROUPS', MENU_MAINTENANCE);
		$this->add_rapp_function(0, _('Item Ta&x Types'), 'taxes/item_tax_types.php?', 'SA_ITEMTAXTYPE', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(0, _('System and &General GL Setup'), 'admin/gl_setup.php?', 'SA_GLSETUP', MENU_SETTINGS);
		$this->add_rapp_function(0, _('&Fiscal Years'), 'admin/fiscalyears.php?', 'SA_FISCALYEARS', MENU_MAINTENANCE);
		$this->add_rapp_function(0, _('&Print Profiles'), 'admin/print_profiles.php?', 'SA_PRINTPROFILE', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);

		$this->add_module(_('Approval Workflow'));
		$this->add_lapp_function(1, _('Approval &Dashboard'), 'admin/approval_dashboard.php?', 'SA_APPROVALDASHBOARD', MENU_TRANSACTION, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(1, _('Approval &Inquiry'), 'admin/approval_inquiry.php?', 'SA_APPROVALINQUIRY', MENU_INQUIRY, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(1, _('Approval &Rules'), 'admin/approval_rules.php?', 'SA_APPROVALRULES', MENU_SETTINGS, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(1, _('Approval De&legations'), 'admin/approval_delegations.php?', 'SA_APPROVALRULES', MENU_SETTINGS, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(1, _('&Escalation Processing'), 'admin/approval_cron.php?', 'SA_APPROVALRULES', MENU_MAINTENANCE, MENU_PROFILE_ADVANCED);

		$this->add_module(_('Miscellaneous'));
		$this->add_lapp_function(2, _('Pa&yment Terms'), 'admin/payment_terms.php?', 'SA_PAYTERMS', MENU_MAINTENANCE);
		$this->add_lapp_function(2, _('Shi&pping Company'), 'admin/shipping_companies.php?', 'SA_SHIPPING', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(2, _('&Points of Sale'), 'sales/manage/sales_points.php?', 'SA_POSSETUP', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(2, _('&Printers'), 'admin/printers.php?', 'SA_PRINTERS', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(2, _('Contact &Categories'), 'admin/crm_categories.php?', 'SA_CRMCATEGORY', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);

		$this->add_module(_('Maintenance'));
		$this->add_lapp_function(3, _('&Void a Transaction'), 'admin/void_transaction.php?', 'SA_VOIDTRANSACTION', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(3, _('View or &Print Transactions'), 'admin/view_print_transaction.php?', 'SA_VIEWPRINTTRANSACTION', MENU_MAINTENANCE);
		$this->add_lapp_function(3, _('&Attach Documents'), 'admin/attachments.php?filterType=20', 'SA_ATTACHDOCUMENT', MENU_MAINTENANCE, MENU_PROFILE_STANDARD);
		$this->add_lapp_function(3, _('System &Diagnostics'), 'admin/system_diagnostics.php?', 'SA_SOFTWAREUPGRADE', MENU_SYSTEM, MENU_PROFILE_ADVANCED);

		$this->add_rapp_function(3, _('&Backup and Restore'), 'admin/backups.php?', 'SA_BACKUP', MENU_SYSTEM);
		$this->add_rapp_function(3, _('Create/Update &Companies'), 'admin/create_coy.php?', 'SA_CREATECOMPANY', MENU_UPDATE, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(3, _('Notrinos App &Store'), 'admin/notrinos_store.php?sel_app=store', 'SA_CREATEMODULES', MENU_UPDATE, MENU_PROFILE_STANDARD);
		$this->add_rapp_function(3, _('Install/Update &Languages'), 'admin/inst_lang.php?', 'SA_CREATELANGUAGE', MENU_UPDATE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(3, _('Install/Activate &Extensions'), 'admin/inst_module.php?', 'SA_CREATEMODULES', MENU_UPDATE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(3, _('Install/Activate &Themes'), 'admin/inst_theme.php?', 'SA_CREATEMODULES', MENU_UPDATE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(3, _('Install/Activate &Chart of Accounts'), 'admin/inst_chart.php?', 'SA_CREATEMODULES', MENU_UPDATE, MENU_PROFILE_ADVANCED);
		$this->add_module(_('Country Packs'));
		$this->add_lapp_function(4, _('Country Pack &Verification'), 'admin/pay_ctry_packs.php?', 'SA_PAY_CTRY_INSTALL', MENU_UPDATE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(4, _('Country Pack &Trust'), 'admin/pay_ctry_trust.php?', 'SA_PAY_CTRY_TRUST', MENU_UPDATE, MENU_PROFILE_ADVANCED);
		$this->add_rapp_function(3, _('Software &Upgrade'), 'admin/inst_upgrade.php?', 'SA_SOFTWAREUPGRADE', MENU_UPDATE, MENU_PROFILE_STANDARD);

		$this->add_extensions();
	}
}
