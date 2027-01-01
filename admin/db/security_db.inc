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

/** Whether this role can administer both accounts and access levels. */
function security_role_is_administrator($areas, $sections) {
	global $security_areas;
	$enabled = \Notrinos\Security\AreaCode::enabled($areas, $sections);
	return in_array($security_areas['SA_SECROLES'][0], $enabled)
		&& in_array($security_areas['SA_USERS'][0], $enabled);
}

/** Lock the roles in a consistent order and preserve the last usable administrator. */
function security_role_change_allowed($id, $inactive, $areas, $sections) {
	$current = $_SESSION['wa_current_user'];
	if ((int)$id === (int)$current->access
		&& ($inactive || !in_array($GLOBALS['security_areas']['SA_SECROLES'][0], \Notrinos\Security\AreaCode::enabled($areas, $sections))))
		return false;
	$roles = db_query('SELECT id, areas, sections, inactive FROM '.TB_PREF.'security_roles ORDER BY id FOR UPDATE');
	$found = $was_admin = $another_admin = false;
	while ($role = db_fetch($roles)) {
		$target = (int)$role['id'] === (int)$id;
		$found = $found || $target;
		if ($role['inactive'] || !security_role_is_administrator(explode(';', $role['areas']), explode(';', $role['sections'])))
			continue;
		if ($target)
			$was_admin = true;
		else {
			$users = db_query('SELECT id FROM '.TB_PREF.'users WHERE inactive=0 AND role_id='.(int)$role['id'].' LIMIT 1 FOR UPDATE');
			if (db_num_rows($users))
				$another_admin = true;
		}
	}
	return $found && (!$was_admin || $another_admin || (!$inactive && security_role_is_administrator($areas, $sections)));
}

/** Save status and rights together. A later reactivation must never revive an old session. */
function save_security_role_access($id, $name, $description, $sections, $areas, $inactive) {
	begin_transaction();
	if (!security_role_change_allowed($id, $inactive, $areas, $sections)) {
		cancel_transaction();
		return false;
	}
	update_security_role($id, $name, $description, $sections, $areas);
	db_query('UPDATE '.TB_PREF.'security_roles SET inactive='.(int)$inactive.' WHERE id='.(int)$id);
	if ($inactive) {
		$sql = "UPDATE ".TB_PREF."user_sessions SET revoked_at=UTC_TIMESTAMP(),
			revocation_reason='role_inactive', revoked_by=".(int)$_SESSION['wa_current_user']->user."
			WHERE role_id=".(int)$id." AND revoked_at IS NULL";
		if (!db_query($sql, 'Could not end sessions for the inactive role')) {
			cancel_transaction();
			return false;
		}
	}
	commit_transaction();
	return true;
}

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
