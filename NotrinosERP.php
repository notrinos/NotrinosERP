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
if (!isset($path_to_root) || isset($_GET['path_to_root']) || isset($_POST['path_to_root']))
	die('Restricted access');

include_once($path_to_root.'/applications/application.php');
include_once($path_to_root.'/applications/customers.php');
include_once($path_to_root.'/applications/suppliers.php');
include_once($path_to_root.'/applications/inventory.php');
include_once($path_to_root.'/applications/fixed_assets.php');
include_once($path_to_root.'/applications/manufacturing.php');
include_once($path_to_root.'/applications/generalledger.php');
include_once($path_to_root.'/applications/setup.php');
include_once($path_to_root.'/applications/store.php');
include_once($path_to_root.'/installed_extensions.php');
// First-party modules (crm/, hrm/, tracking/ ...) declare their tabs in <folder>/module.json. Their classes load before
// the session starts, so a menu kept in the session is restored with them.
require_once($path_to_root.'/includes/module_registry.inc');
module_applications_load();

class NotrinosErp {
	public $user;
	public $settings;
	public $applications;
	public $selected_application;
	public $renderer = null;

	public $menu;

	function add_application($app) {	
		if (!$app->enabled) // skip inactive modules
			return;
		if (method_exists($app, 'tidy_menu_profile_modules'))
			$app->tidy_menu_profile_modules();
		$this->applications[$app->id] = $app;
	}
	function get_application($id) {
		if (isset($this->applications[$id]))
			return $this->applications[$id];
		return null;
	}
	function get_selected_application() {
		if (isset($this->selected_application))
			return $this->applications[$this->selected_application];
		foreach ($this->applications as $application)
			return $application;
		return null;
	}
	function display() {
		global $path_to_root;
			
		include_once($path_to_root.'/themes/'.user_theme().'/renderer.php');

		$this->init();
		$rend = new renderer();
		$rend->wa_header();

		$rend->display_applications($this);

		$rend->wa_footer();
		$this->renderer =& $rend;
	}
	function init() {
		global $SysPrefs;

		$this->menu = new menu(_('Main Menu'));
		$this->menu->add_item(_('Main Menu'), 'index.php');
		$this->menu->add_item(_('Logout'), '/account/access/logout.php');
		$this->applications = array();
		foreach ($this->tab_order() as $tab)
			if ($tab['switch'] === '' || !empty($SysPrefs->prefs[$tab['switch']]))
				$this->add_application(new $tab['class']());

		hook_invoke_all('install_tabs', $this);
		
		$this->add_application(new SetupApp());
		$this->add_application(new StoreApp());
	}

	/**
	 * The core tabs and the tabs of the enabled first-party modules, ordered by position. Extension tabs and the
	 * Setup and Store tabs come after them.
	 *
	 * @return array<int,array{position:int,class:string,switch:string}>
	 */
	function tab_order() {
		$tabs = array(
			array('position' => 20, 'class' => 'CustomersApp', 'switch' => ''),
			array('position' => 30, 'class' => 'SuppliersApp', 'switch' => ''),
			array('position' => 40, 'class' => 'InventoryApp', 'switch' => ''),
			array('position' => 50, 'class' => 'ManufacturingApp', 'switch' => 'use_manufacturing'),
			array('position' => 60, 'class' => 'AssetsApp', 'switch' => 'use_fixed_assets'),
			array('position' => 80, 'class' => 'GeneralLedgerApp', 'switch' => ''),
		);
		foreach (module_applications_load() as $application)
			if (module_enabled($application['module']))
				$tabs[] = array('position' => $application['position'], 'class' => $application['class'], 'switch' => '');
		usort($tabs, function ($first, $second) {
			return $first['position'] - $second['position'];
		});
		return $tabs;
	}
}
