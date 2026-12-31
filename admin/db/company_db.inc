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
include_once($path_to_root . '/admin/db/payment_terms_entity.inc');
/*
	Update main or gl company setup.
*/
/**
 * Update company preferences, refusing an unresolvable Dimension axis reduction.
 *
 * DIM-CFG-001: reducing `use_dimension` disables a category for new events. The change is applied
 * only when no active source, stored default, pending draft, HRM binding or published policy rule
 * still depends on the category being disabled; otherwise nothing is written and the conflicts are
 * available through `dimension_category_transition_last_error()` so the page can explain them.
 * Increasing the axis count, or updating any other preference, is never gated here.
 *
 * @param array $params Preference name => new value
 * @return bool True only when every preference was written
 */
function update_company_prefs($params) {
	$GLOBALS['dimension_category_transition_error'] = array();
	if (isset($params['use_dimension'])) {
		$current_axis_count = (int)get_company_pref('use_dimension');
		$requested_axis_count = (int)$params['use_dimension'];
		if ($requested_axis_count >= 0 && $requested_axis_count <= 2
			&& $requested_axis_count < $current_axis_count) {
			require_once dirname(dirname(__DIR__)).'/includes/tracking/tracking_category_policy.inc';
			$conflicts = dimension_category_transition_refusal($current_axis_count, $requested_axis_count);
			if (count($conflicts)) {
				$GLOBALS['dimension_category_transition_error'] = $conflicts;
				return false;
			}
		}
	}
	$sql = "UPDATE ".TB_PREF."sys_prefs SET value = ";
	foreach($params as $name => $value) {
		if (!db_query($sql. db_escape($value). " WHERE name=".db_escape($name), 'The company prefferences could not be updated '))
			return false;
		// update cached value
		$_SESSION['SysPrefs']->prefs[$name] = $value;
	}
	return true;
}
/*
	Get company preferences. Returns cached values from global variable SysPrefs
	or retrieved from database if SysPrefs values are not set.
	$prefs can be preference name, array of names, or null for all preferences.
	
*/
function get_company_pref($prefs = null) {
	global $SysPrefs, $db_version;

	if (!isset($SysPrefs->prefs))	 // just after first login or reset
		$SysPrefs->refresh();

	$all = $SysPrefs->prefs;

	if ($prefs && is_string($prefs))
		return @$all[$prefs];

	if (!is_array($all))
		$all = array();

	return $all;
}

function get_company_prefs() {
	return get_company_pref(null);
}

function set_company_pref($pref, $category, $type, $length, $value) {
	$sql = "REPLACE `".TB_PREF."sys_prefs` SET `name`=".db_escape($pref).", `category`=".db_escape($category)
		.", `type`=".db_escape($type).", `length`=".db_escape($length).", `value`=".db_escape($value);
	return db_query($sql, 'cannot set company pref');
}

/** Fetch the displayed GL preferences from storage, independently of the session cache. */
function gl_setup_values($names, $lock = false) {
	$rows = db_query("SELECT name, value FROM ".TB_PREF."sys_prefs WHERE name IN ("
		.implode(',', array_map(fn($name) => db_escape($name), $names)).") ORDER BY name".($lock ? ' FOR UPDATE' : ''));
	$values = array();
	while ($row = db_fetch_assoc($rows))
		$values[$row['name']] = $row['value'];
	return $values;
}

/** Identify the four warranty preferences shown together in both settings forms. */
function warranty_settings_revision($preferences) {
	$values = array();
	foreach (array('warranty_provision_enabled', 'warranty_provision_account',
		'warranty_expense_account', 'warranty_provision_rate') as $name)
		$values[$name] = isset($preferences[$name]) ? (string)$preferences[$name] : null;
	return \Notrinos\Core\MaintenanceRevision::token('sys_prefs', $values);
}

/** Lock the displayed settings until the caller commits the entire form. */
function begin_warranty_settings_change() {
	$token = get_post('warranty_revision');
	if (is_string($token) && begin_transaction()) {
		$rows = db_query("SELECT name, value FROM ".TB_PREF."sys_prefs
			WHERE name IN ('warranty_provision_enabled', 'warranty_provision_account',
				'warranty_expense_account', 'warranty_provision_rate') ORDER BY name FOR UPDATE");
		if ($rows) {
			$values = array();
			while ($row = db_fetch_assoc($rows))
				$values[$row['name']] = $row['value'];
			if (hash_equals(warranty_settings_revision($values), $token))
				return true;
		}
		cancel_transaction();
	}
	display_error(_('Warranty settings have changed or could not be verified. Reload the page and try again.'));
	return false;
}

function get_base_sales_type() {
	return get_company_pref('base_sales');
}

function get_company_extensions($id = -1) {
	global $path_to_root;

	$file = $path_to_root.($id == -1 ? '' : '/company/'.(int)$id).'/installed_extensions.php';
	$installed_extensions = array();
	if (is_file($file))
		include($file);
	
	return $installed_extensions;
}


/*
	Return number of records in tables, where some foreign key $id is used.
	$id - searched key value
	$tables - array of table names (without prefix); when table name is used as a key, then
		value is name of foreign key field. For numeric keys $stdkey field name is used.
	$stdkey - standard name of foreign key.
*/
function key_in_foreign_table($id, $tables, $stdkey) {

	if (!is_array($tables))
		$tables = array($tables);

	$sqls = array();
	foreach ($tables as $tbl => $key) {
		if (is_numeric($tbl)) {
			$tbl = $key;
			$key = $stdkey;
		}
		$sqls[] = "(SELECT COUNT(*) as cnt FROM `".TB_PREF.$tbl."` WHERE `".$key."`=".db_escape($id).")\n";
	}

	$sql = "SELECT sum(cnt) FROM (". implode(' UNION ', $sqls).") as counts";

	$result = db_query($sql, 'check relations for '.implode(',',$tables).' failed');
	$count =  db_fetch($result);

	return $count[0];
}

//---------------------------------------------------------------------------------------------
//
// Resets $theme references in users records to 'default'.
//
function clean_user_themes($theme) {
	global $db_connections, $db;

	$comp = user_company();

	$connections = $db_connections;	// do not use db_connections directly here, or script will hang due to db_connections usage inside the loop
	foreach ($connections as $n => $conn) {
		$db = $_SESSION['wa_current_user']->set_db_connection($n);
		$sql = "UPDATE ".$conn['tbpref']."users SET theme='default' WHERE theme = ?";
		if (!db_execute($sql, array($theme), 'Cannot update user theme settings'))
			return false;
	}
	$db = $_SESSION['wa_current_user']->set_db_connection($comp);
	$_SESSION['wa_current_user']->prefs->theme = 'default';
	return true;
}
