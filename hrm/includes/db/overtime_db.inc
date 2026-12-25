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

require_once(__DIR__.'/overtime_type_db.inc');

function update_overtime($overtime_id, $overtime_name, $pay_rate) {
	$sql = "UPDATE ".TB_PREF.overtime_type_table()." SET overtime_name = ".db_escape($overtime_name).", pay_rate = ".db_escape($pay_rate)." WHERE overtime_id = ".db_escape($overtime_id);
	db_query($sql, 'could not update overtime record');
}

function add_overtime($overtime_name, $pay_rate) {
	$sql = "INSERT INTO ".TB_PREF.overtime_type_table()." (overtime_name, pay_rate) VALUES (".db_escape($overtime_name).",".db_escape($pay_rate).")";
	db_query($sql, 'could not add overtime data');
}

function get_overtime($overtime_id) {
	$sql = "SELECT * FROM ".TB_PREF.overtime_type_table()." WHERE overtime_id = ".db_escape($overtime_id);
	$result = db_query($sql, 'could not get overtime record');

	return db_fetch($result);
}

function get_all_overtime($all=false) {
	$sql = "SELECT * FROM ".TB_PREF.overtime_type_table();

	if(!$all)
		$sql .= " WHERE !inactive";

	return db_query($sql, 'could not get overtime data');
}

/**
 * Delete one overtime type.
 *
 * B07: the legacy Dimension coordinate columns of the row are retained
 * references (no HRM source writes them), so a row that still carries one is
 * never deleted. The check and the delete share one transaction and a locking read.
 *
 * @param int|string $overtime_id Overtime type identity
 * @return bool True when the row was deleted or absent; false when it is retained evidence
 */
function delete_overtime($overtime_id) {
	require_once dirname(dirname(dirname(__DIR__))).'/includes/tracking/tracking_retention_authority.inc';
	begin_transaction();
	if (!dimension_retention_row_delete_admit('overtime', 't.overtime_id = '.db_escape($overtime_id))) {
		cancel_transaction();
		return false;
	}
	$sql = "DELETE FROM ".TB_PREF."overtime WHERE overtime_id = ".db_escape($overtime_id);
	db_query($sql, 'Could not delete overtime record');
	commit_transaction();
	return true;
}
