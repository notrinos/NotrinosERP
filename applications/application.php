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

define('MENU_ENTRY', 'menu_entry');
define('MENU_TRANSACTION', 'menu_transaction');
define('MENU_INQUIRY', 'menu_inquiry');
define('MENU_REPORT', 'menu_report');
define('MENU_MAINTENANCE', 'menu_maintenance');
define('MENU_UPDATE', 'menu_update');
define('MENU_SETTINGS', 'menu_settings');
define('MENU_SYSTEM', 'menu_system');

// Menu profiles: how much of each application menu a company shows. An entry names the smallest profile that shows
// it; the company setting `menu_profile` chooses the profile. Profiles change navigation only: the SA_* areas still
// decide who may open a page, and a hidden page still opens from a link.
define('MENU_PROFILE_SIMPLE', 'simple');
define('MENU_PROFILE_STANDARD', 'standard');
define('MENU_PROFILE_ADVANCED', 'advanced');

/**
 * The menu profiles from smallest to largest, with their labels.
 *
 * @return array Profile name => translated label.
 */
function menu_profile_options() {
	return array(
		MENU_PROFILE_SIMPLE => _('Simple: daily essentials'),
		MENU_PROFILE_STANDARD => _('Standard: typical business'),
		MENU_PROFILE_ADVANCED => _('Advanced: every menu entry'),
	);
}

/**
 * The menu profile the current company uses. A company that never chose one keeps every menu entry (Advanced),
 * so the menus of an existing company do not change until an administrator picks a smaller profile.
 *
 * @return string One of the MENU_PROFILE_* names.
 */
function menu_profile_current() {
	global $SysPrefs;

	$profile = isset($SysPrefs->prefs['menu_profile']) ? (string)$SysPrefs->prefs['menu_profile'] : '';
	return array_key_exists($profile, menu_profile_options()) ? $profile : MENU_PROFILE_ADVANCED;
}

/**
 * Whether a menu entry shows in a menu profile.
 *
 * @param string $entry_profile Smallest profile that shows the entry; an unknown name shows it everywhere.
 * @param string $company_profile Profile the company uses.
 * @return bool True when the company profile is the entry's profile or a larger one.
 */
function menu_profile_shows($entry_profile, $company_profile) {
	$order = array_keys(menu_profile_options());
	$entry_rank = array_search($entry_profile, $order, true);
	$company_rank = array_search($company_profile, $order, true);
	if ($entry_rank === false)
		return true;
	if ($company_rank === false)
		$company_rank = count($order) - 1;
	return $entry_rank <= $company_rank;
}

/**
 * A menu column without separators at its top or bottom or next to another separator.
 *
 * @param app_function[] $functions Column entries; a separator has an empty label.
 * @return app_function[]
 */
function menu_profile_tidy_column($functions) {
	$tidy = array();
	foreach ($functions as $function) {
		if ($function->label == '' && (!count($tidy) || end($tidy)->label == ''))
			continue;
		$tidy[] = $function;
	}
	while (count($tidy) && end($tidy)->label == '')
		array_pop($tidy);
	return $tidy;
}

class menu_item {
	public $label;
	public $link;
	
	function __construct($label, $link) {
		$this->label = $label;
		$this->link = $link;
	}
}

class menu {
	public $title;
	public $items;
	
	function __construct($title)  {
		$this->title = $title;
		$this->items = array();
	}
	
	function add_item($label, $link) {
		$item = new menu_item($label, $link);
		array_push($this->items, $item);
		return $item;
	}
}

class app_function {
	public $label;
	public $link;
	public $access;
	public $category;
	
	function __construct($label, $link, $access='SA_OPEN', $category='') {
		$this->label = $label;
		$this->link = $link;
		$this->access = $access;
		$this->category = $category;
	}
}

class module {
	public $name;
	public $icon;
	public $lappfunctions;
	public $rappfunctions;
	
	function __construct($name, $icon=null) {
		$this->name = $name;
		$this->icon = $icon;
		$this->lappfunctions = array();
		$this->rappfunctions = array();
	}
	
	/**
	 * Add an entry to the left column. $profile is the smallest menu profile that shows it.
	 *
	 * @return app_function The entry, also when the company menu profile leaves it out.
	 */
	function add_lapp_function($label, $link='', $access='SA_OPEN', $category='', $profile=MENU_PROFILE_SIMPLE) {
		$appfunction = new app_function($label, $link, $access, $category);
		if (menu_profile_shows($profile, menu_profile_current()))
			$this->lappfunctions[] = $appfunction;
		return $appfunction;
	}

	/**
	 * Add an entry to the right column. $profile is the smallest menu profile that shows it.
	 *
	 * @return app_function The entry, also when the company menu profile leaves it out.
	 */
	function add_rapp_function($label, $link='', $access='SA_OPEN', $category='', $profile=MENU_PROFILE_SIMPLE) {
		$appfunction = new app_function($label, $link, $access, $category);
		if (menu_profile_shows($profile, menu_profile_current()))
			$this->rappfunctions[] = $appfunction;
		return $appfunction;
	}
}

class application {
	public $id;
	public $name;
	public $help_context;
	public $modules;
	public $enabled;
	/** @var string Menu profile this menu was built for. */
	public $menu_profile;
	/** @var int[] Entries the menu profile left out, by module index. */
	public $menu_profile_hidden = array();
	/** @var bool[] Links of the entries the menu profile left out, keyed without a trailing ?; kept after tidying. */
	public $menu_profile_hidden_links = array();
	
	function __construct($id, $name, $enabled=true) {
		$this->id = $id;
		$this->name = $name;
		$this->enabled = $enabled;
		$this->modules = array();
		$this->menu_profile = menu_profile_current();
	}

	/**
	 * Return this application's guide, a local path to an existing guide, or null for the built-in catalog.
	 *
	 * @return array|string|null
	 */
	function module_user_guide() {
		return null;
	}
	
	function add_module($name, $icon = null) {
		$module = new module($name, $icon);
		$this->modules[] = $module;
		return $module;
	}
	
	/**
	 * Add an entry to the left column of module $level. $profile is the smallest menu profile that shows it;
	 * extensions that pass none show their entries in every profile.
	 */
	function add_lapp_function($level, $label, $link='', $access='SA_OPEN', $category='', $profile=MENU_PROFILE_SIMPLE) {
		if ($this->menu_profile_keeps($level, $profile))
			$this->modules[$level]->lappfunctions[] = new app_function($label, $link, $access, $category);
		else
			$this->menu_profile_hidden_links[rtrim($link, '?')] = true;
	}
	
	/**
	 * Add an entry to the right column of module $level. $profile is the smallest menu profile that shows it.
	 */
	function add_rapp_function($level, $label, $link='', $access='SA_OPEN', $category='', $profile=MENU_PROFILE_SIMPLE) {
		if ($this->menu_profile_keeps($level, $profile))
			$this->modules[$level]->rappfunctions[] = new app_function($label, $link, $access, $category);
		else
			$this->menu_profile_hidden_links[rtrim($link, '?')] = true;
	}

	/**
	 * Whether this menu's profile shows an entry; counts the entries it leaves out per module.
	 *
	 * @param int $level Module index.
	 * @param string $profile Smallest profile that shows the entry.
	 * @return bool
	 */
	function menu_profile_keeps($level, $profile) {
		if (menu_profile_shows($profile, $this->menu_profile))
			return true;
		$this->menu_profile_hidden[$level] = (isset($this->menu_profile_hidden[$level]) ? $this->menu_profile_hidden[$level] : 0) + 1;
		return false;
	}

	/**
	 * Tidy the modules the menu profile shortened: drop separators left at the top or bottom of a column or next to
	 * another one, and drop a module with no entry left. Modules the profile did not touch stay as they are.
	 * NotrinosErp::add_application() calls it once the menu, extension entries included, is complete.
	 */
	function tidy_menu_profile_modules() {
		$modules = array();
		foreach ($this->modules as $level => $module) {
			if (empty($this->menu_profile_hidden[$level])) {
				$modules[] = $module;
				continue;
			}
			$module->lappfunctions = menu_profile_tidy_column($module->lappfunctions);
			$module->rappfunctions = menu_profile_tidy_column($module->rappfunctions);
			if (count($module->lappfunctions) + count($module->rappfunctions) > 0)
				$modules[] = $module;
		}
		$this->modules = $modules;
		$this->menu_profile_hidden = array();
	}
	
	function add_extensions() {
		hook_invoke_all('install_options', $this);
	}
	/*
	*	Helper returning link to report class added by extension module.
	*/
	function report_class_url($class) {
		return 'reporting/reports_main.php?Class='.$class;
	}
}
