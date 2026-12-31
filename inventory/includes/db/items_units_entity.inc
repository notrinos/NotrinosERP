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

/**
 * Entity class for item_units (Units of Measure).
 *
 * Single-table CRUD via static API: ::find(), ::all(), ::create(), ::modify(), ::remove(), ::upsert().
 * ::all() returns a plain PHP array (foreach-ready).
 * ::all_db_resource() returns a DB resource for streaming/backward-compat with while(db_fetch()).
 *
 * PK: abbr (varchar) — natural key.
 */
include_once($path_to_root . '/includes/db/class.entity.inc');
require_once __DIR__.'/../../../src/Inventory/UnitCode.php';

class item_units_entity extends Entity {
	function __construct() {
		parent::__construct(
			'item_units',
			array('abbr', 'name', 'decimals', 'inactive'),
			'abbr'
		);
	}

	/** Keep a new or changed item reference valid until its writer commits. */
	public static function lock_unit($unit) {
		$result = db_query('SELECT abbr FROM '.TB_PREF.'item_units WHERE abbr='.\Notrinos\Inventory\UnitCode::sql($unit).' FOR UPDATE');
		return $result && db_num_rows($result) === 1;
	}

	/** Check both item and category references while holding the unit lock. */
	public static function can_remove($unit) {
		foreach (array('stock_master' => 'units', 'stock_category' => 'dflt_units') as $table => $column) {
			$result = db_query('SELECT 1 FROM '.TB_PREF.$table.' WHERE '.$column.'='.\Notrinos\Inventory\UnitCode::sql($unit).' LIMIT 1 FOR UPDATE');
			if (!$result || db_num_rows($result))
				return false;
		}
		return true;
	}

	/**
	 * Upsert — insert if not exists, update if exists.
	 * Matches legacy write_item_unit() behavior.
	 *
	 * @param string $key    PK value (abbr), empty for insert
	 * @param array  $data   Assoc array with 'abbr', 'name', 'decimals'
	 * @return bool
	 */
	public static function upsert($key, $data) {
		if (!\Notrinos\Inventory\UnitCode::valid($data['abbr'] ?? null))
			return false;
		$editing = $key !== '' && $key !== null;
		if (!begin_transaction())
			return false;
		$unit = new static();
		// Compare both unique keys using the database collation.
		$sql = 'SELECT abbr FROM '.TB_PREF.'item_units WHERE (abbr='.\Notrinos\Inventory\UnitCode::sql($data['abbr'])
			.' OR name='.db_escape($data['name']).')';
		if ($editing)
			$sql .= ' AND abbr<>'.\Notrinos\Inventory\UnitCode::sql($key);
		$conflict = db_query($sql.' FOR UPDATE');
		if (!$conflict || db_num_rows($conflict) || ($editing && !$unit->get($key))) {
			cancel_transaction();
			return false;
		}
		$saved = $editing ? $unit->update($key, $data) : $unit->insert($data);
		if ($saved && commit_transaction())
			return true;
		cancel_transaction();
		return false;
	}

	/**
	 * Get the decimal places for a given item's unit of measure.
	 * Replaces legacy get_unit_dec().
	 *
	 * @param string $stock_id
	 * @return int|null
	 */
	public static function get_decimals_for_item($stock_id) {
		$sql = "SELECT decimals FROM " . TB_PREF . "item_units, " . TB_PREF . "stock_master
			WHERE abbr=units AND stock_id=" . db_escape($stock_id) . " LIMIT 1";
		$result = db_query($sql, 'could not get unit decimals');
		$row = db_fetch_row($result);
		return isset($row[0]) ? $row[0] : null;
	}

	/**
	 * Get the descriptive name for a unit abbreviation.
	 * Replaces legacy get_unit_descr().
	 *
	 * @param string $unit
	 * @return string|null
	 */
	public static function get_description($unit) {
		$row = self::find($unit);
		return $row ? $row['name'] : null;
	}

	/**
	 * Check whether a unit is in use by any stock_master record.
	 * Replaces legacy item_unit_used().
	 *
	 * @param string $unit
	 * @return bool
	 */
	public static function is_in_use($unit) {
		$sql = "SELECT COUNT(*) FROM " . TB_PREF . "stock_master WHERE units=" . \Notrinos\Inventory\UnitCode::sql($unit);
		$result = db_query($sql, 'could not query stock master');
		$myrow = db_fetch_row($result);
		return ($myrow[0] > 0);
	}
}
