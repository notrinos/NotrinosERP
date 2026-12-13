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
//--------------------------------------------------------------------------------------------------

function get_security_role($id) {
	$sql = "SELECT * FROM ".TB_PREF."security_roles WHERE id=".(int)$id;
	$ret = db_query($sql, 'could not retrieve security roles');
	$row = db_fetch($ret);
	if ($row != false) {
		$row['areas'] = explode(';', $row['areas']);
		$row['sections'] = explode(';', $row['sections']);
	}
	return $row;
}

//--------------------------------------------------------------------------------------------------

function add_security_role($name, $description, $sections, $areas) {
	$sql = "INSERT INTO ".TB_PREF."security_roles (role, description, sections, areas)
	VALUES ("
	.db_escape($name).","
	.db_escape($description).","
	.db_escape(implode(';', $sections)).","
	.db_escape(implode(';', $areas)).")";

	db_query($sql, 'could not add new security role');
	return db_insert_id();
}

//--------------------------------------------------------------------------------------------------

function update_security_role($id, $name, $description, $sections, $areas) {
	$sql = "UPDATE ".TB_PREF."security_roles SET role=".db_escape($name).",description=".db_escape($description).",sections=".db_escape(implode(';', $sections)).",areas=".db_escape(implode(';', $areas))." WHERE id=".(int)$id;
	db_query($sql, 'could not update role');
}

//--------------------------------------------------------------------------------------------------

function delete_security_role($id) {
	$sql = "DELETE FROM ".TB_PREF."security_roles WHERE id=".(int)$id;

	db_query($sql, 'could not delete role');
	set_role_start_page($id, '');
}

//--------------------------------------------------------------------------------------------------

/**
 * Start pages a role can have: '' (the first application the user can open), each application
 * of the menu, and Employee Self Service when Human Resources is in use.
 *
 * @return array Start page value => label
 */
function role_start_page_options() {
	$options = array('' => _('First application the user can open'));
	if (isset($_SESSION['App']->applications))
		foreach ($_SESSION['App']->applications as $application)
			$options[$application->id] = access_string($application->name, true);
	if (isset($_SESSION['App']->applications['hrm']) && !\Notrinos\Core\CompanyWorkflows::pending('people'))
		$options[ROLE_START_PAGE_SELF_SERVICE] = _('Employee Self Service');

	return $options;
}

/**
 * Store a security role's start page in the company settings; '' removes it.
 *
 * @param int $role_id Security role id
 * @param string $start_page Application id, ROLE_START_PAGE_SELF_SERVICE or ''
 * @return void
 */
function set_role_start_page($role_id, $start_page) {
	global $SysPrefs;

	$name = role_start_page_setting_name($role_id);
	if ((string)$start_page === '') {
		db_query("DELETE FROM ".TB_PREF."sys_prefs WHERE name=".db_escape($name), 'could not remove the role start page');
		unset($SysPrefs->prefs[$name]);
	}
	else {
		set_company_pref($name, 'setup.access', 'varchar', 20, $start_page);
		$SysPrefs->prefs[$name] = (string)$start_page;
	}
}

//--------------------------------------------------------------------------------------------------

function check_role_used($id) {
	$sql = "SELECT count(*) FROM ".TB_PREF."users WHERE role_id=".(int)$id;
	$ret = db_query($sql, 'cannot check role usage');
	$row = db_fetch($ret);
	return $row[0];
}
