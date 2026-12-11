<?php
/**********************************************************************
	Copyright (C) NotrinosERP.
	Released under the terms of the GNU General Public License, GPL, 
	as published by the Free Software Foundation, either version 3 
	of the License, or (at your option) any later version.
***********************************************************************/

use Notrinos\Payroll\PayrollPro;

class StoreApp extends application {
	function __construct() {
		parent::__construct('store', _($this->help_context = 'App St&ore'));

		$this->add_module(_('Catalog'));
		$this->add_lapp_function(0, _('Browse &Packages'), 'admin/notrinos_store.php?', 'SA_CREATEMODULES', MENU_INQUIRY);
		$this->add_rapp_function(0, _('Manage &Languages'), 'admin/notrinos_store.php?type=language', 'SA_CREATELANGUAGE', MENU_INQUIRY, MENU_PROFILE_STANDARD);

		$local = 1;
		if (function_exists('user_company') && (int)user_company() === 0 && PayrollPro::countryPacksEnabled()) {
			$this->add_module(_('Country Packs'));
			$this->add_lapp_function(1, _('Signed Country &Packs'), 'admin/pay_ctry_packs.php?', 'SA_PAY_CTRY_INSTALL', MENU_UPDATE, MENU_PROFILE_ADVANCED);
			$this->add_rapp_function(1, _('Publisher &Trust'), 'admin/pay_ctry_trust.php?', 'SA_PAY_CTRY_TRUST', MENU_UPDATE, MENU_PROFILE_ADVANCED);
			$local++;
		}

		$this->add_module(_('Local Management'));
		$this->add_lapp_function($local, _('Local &Extensions'), 'admin/inst_module.php?legacy=manage', 'SA_CREATEMODULES', MENU_UPDATE, MENU_PROFILE_STANDARD);
		$this->add_lapp_function($local, _('Local &Themes'), 'admin/inst_theme.php?legacy=manage', 'SA_CREATEMODULES', MENU_UPDATE, MENU_PROFILE_STANDARD);
		$this->add_rapp_function($local, _('Local &Charts of Accounts'), 'admin/inst_chart.php?legacy=manage', 'SA_CREATEMODULES', MENU_UPDATE, MENU_PROFILE_STANDARD);
		$this->add_rapp_function($local, _('Manual &Languages'), 'admin/inst_lang.php?legacy=manage', 'SA_CREATELANGUAGE', MENU_UPDATE, MENU_PROFILE_ADVANCED);
	}
}
