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
/*
	Exact-name schema probes. connect_db.inc loads this file after the database driver; it needs only db_query() and
	db_fetch_assoc(), so test database layers that define their own db_query() can load it as well.
*/

/**
 * Return true when a name can be part of a table or column name in a probe: letters, digits and "_" only.
 * Every NotrinosERP table, column and company prefix fits, and a name that does not is answered as missing, so no
 * value needs escaping.
 *
 * @param string $name Name or name part.
 * @return bool
 */
function db_schema_name_is_plain($name)
{
	return preg_match('/^[A-Za-z0-9_]+$/D', (string)$name) === 1;
}

/**
 * Return true when a table or view exists in the connected company database.
 *
 * Use this instead of SHOW TABLES LIKE: "_" in a table name is a LIKE wildcard, so SHOW TABLES LIKE reads the
 * whole table list of the database (about 25 ms on a full install of 700 tables), while an exact
 * information_schema name is a direct lookup (well under 1 ms). Both answer for base tables and views.
 *
 * @param string      $table  Table name without the company prefix.
 * @param string|null $prefix Company prefix; null uses TB_PREF, which db_query() resolves to the current company.
 * @return bool
 */
function db_table_exists($table, $prefix = null)
{
	// TB_PREF is not checked: in a browser session it is a placeholder that db_query() replaces.
	if (!db_schema_name_is_plain($table) || ($prefix !== null && !db_schema_name_is_plain($prefix)))
		return false;
	$result = db_query("SELECT 1 AS found FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = '"
		.($prefix === null ? TB_PREF : $prefix).$table."' LIMIT 1");
	return $result ? is_array(db_fetch_assoc($result)) : false;
}

/**
 * Return true when a column exists in a table of the connected company database.
 *
 * Each probe opens the table definition (about 5 ms), and some readers check the same optional columns for every
 * row they build, so a column that was found is remembered for the rest of the request, per database and company
 * prefix. A missing column is asked again on every call, so a column added later in the same request is found.
 *
 * @param string $table  Table name without the company prefix.
 * @param string $column Column name.
 * @return bool
 */
function db_column_exists($table, $column)
{
	global $db_connections;
	static $found = array();

	if (!db_schema_name_is_plain($table) || !db_schema_name_is_plain($column))
		return false;
	$company = isset($_SESSION['wa_current_user']->cur_con) ? $_SESSION['wa_current_user']->cur_con : 0;
	$connection = isset($db_connections[$company]) && is_array($db_connections[$company]) ? $db_connections[$company] : array();
	$key = json_encode(array(isset($connection['host']) ? $connection['host'] : '', isset($connection['port']) ? $connection['port'] : '',
		isset($connection['dbname']) ? $connection['dbname'] : '', isset($connection['tbpref']) ? $connection['tbpref'] : '',
		TB_PREF, $table, $column));
	if (isset($found[$key]))
		return true;
	$result = db_query("SELECT 1 AS found FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = '"
		.TB_PREF.$table."' AND COLUMN_NAME = '".$column."' LIMIT 1");
	if (!$result || !is_array(db_fetch_assoc($result)))
		return false;
	$found[$key] = true;
	return true;
}
