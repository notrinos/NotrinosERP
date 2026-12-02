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
	Query result readers. connect_db.inc loads this file after the database driver, and every file that calls a reader
	loads it as well. It needs only db_query(), db_num_rows() and db_fetch_assoc(), so test database layers that define
	their own db_query() can load it too.
*/

/**
 * Run a query and return all of its rows as associative arrays.
 *
 * @param string $sql Complete SQL statement; values must already be escaped.
 * @return array|false The rows in query order (an empty array when there is none), or false when the query fails.
 */
function db_query_rows($sql)
{
	$result = db_query($sql);
	if (!$result)
		return false;
	$rows = array();
	while ($row = db_fetch_assoc($result))
		$rows[] = $row;
	return $rows;
}

/**
 * Run a query that must yield exactly one row and return that row.
 *
 * @param string $sql Complete SQL statement; values must already be escaped.
 * @return array|false The row as an associative array, or false when the query fails or yields no row or more than one.
 */
function db_query_single_row($sql)
{
	$result = db_query($sql);
	if (!$result || db_num_rows($result) !== 1)
		return false;
	return db_fetch_assoc($result);
}
