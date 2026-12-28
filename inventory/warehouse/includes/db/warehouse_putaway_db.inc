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
require_once __DIR__ . '/warehouse_config_tracking_db.inc';

/**
 * Database functions for warehouse putaway rules.
 *
 * Putaway rules define the logic for automatically assigning incoming goods
 * to the optimal bin location based on item, category, storage category,
 * and zone criteria with configurable strategies.
 *
 * Strategies: fixed_bin, first_available, add_to_existing,
 *             nearest_available, abc_class, storage_category_match, least_packages
 *
 * Rule priority resolution: item-specific -> category -> warehouse -> default
 *
 * @package NotrinosERP
 * @subpackage Inventory/Warehouse
 */

/**
 * Add a new putaway rule.
 *
 * @param string      $rule_name           Display name for this rule.
 * @param string|null $warehouse_loc_code  Warehouse code (null = all warehouses).
 * @param int         $sequence            Priority sequence (lower = higher priority).
 * @param string|null $stock_id            Specific item code (null = any item).
 * @param int|null    $category_id         Item category ID (null = any category).
 * @param int|null    $storage_category_id Required storage category (null = any).
 * @param int|null    $target_loc_id       Fixed target bin location ID.
 * @param int|null    $target_zone_id      Target zone location ID (find bin within).
 * @param string      $strategy            Putaway strategy name.
 * @param int         $active              Whether the rule is active (0/1).
 * @return void
 */
function add_putaway_rule($rule_name, $warehouse_loc_code, $sequence, $stock_id,
	$category_id, $storage_category_id, $target_loc_id, $target_zone_id,
	$strategy, $active = 1) {

	$sql = "INSERT INTO " . TB_PREF . "wh_putaway_rules "
		. "(rule_name, warehouse_loc_code, sequence, stock_id, category_id, "
		. "storage_category_id, target_loc_id, target_zone_id, strategy, active) VALUES ("
		. db_escape($rule_name) . ", "
		. ($warehouse_loc_code ? db_escape($warehouse_loc_code) : "NULL") . ", "
		. db_escape((int)$sequence) . ", "
		. ($stock_id ? db_escape($stock_id) : "NULL") . ", "
		. ($category_id ? db_escape((int)$category_id) : "NULL") . ", "
		. ($storage_category_id ? db_escape((int)$storage_category_id) : "NULL") . ", "
		. ($target_loc_id ? db_escape((int)$target_loc_id) : "NULL") . ", "
		. ($target_zone_id ? db_escape((int)$target_zone_id) : "NULL") . ", "
		. db_escape($strategy) . ", "
		. db_escape((int)$active) . ")";

		return warehouse_config_dimension_write('wh_putaway_rules', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'could not add putaway rule') ? db_insert_id() : false;
	});
}

/**
 * Update an existing putaway rule.
 *
 * @param int         $rule_id             The rule ID to update.
 * @param string      $rule_name           Display name.
 * @param string|null $warehouse_loc_code  Warehouse code.
 * @param int         $sequence            Priority sequence.
 * @param string|null $stock_id            Specific item code.
 * @param int|null    $category_id         Item category ID.
 * @param int|null    $storage_category_id Required storage category.
 * @param int|null    $target_loc_id       Fixed target bin ID.
 * @param int|null    $target_zone_id      Target zone ID.
 * @param string      $strategy            Putaway strategy.
 * @param int         $active              Active flag.
 * @return void
 */
function update_putaway_rule($rule_id, $rule_name, $warehouse_loc_code, $sequence,
	$stock_id, $category_id, $storage_category_id, $target_loc_id, $target_zone_id,
	$strategy, $active = 1) {

	$sql = "UPDATE " . TB_PREF . "wh_putaway_rules SET "
		. "rule_name = " . db_escape($rule_name) . ", "
		. "warehouse_loc_code = " . ($warehouse_loc_code ? db_escape($warehouse_loc_code) : "NULL") . ", "
		. "sequence = " . db_escape((int)$sequence) . ", "
		. "stock_id = " . ($stock_id ? db_escape($stock_id) : "NULL") . ", "
		. "category_id = " . ($category_id ? db_escape((int)$category_id) : "NULL") . ", "
		. "storage_category_id = " . ($storage_category_id ? db_escape((int)$storage_category_id) : "NULL") . ", "
		. "target_loc_id = " . ($target_loc_id ? db_escape((int)$target_loc_id) : "NULL") . ", "
		. "target_zone_id = " . ($target_zone_id ? db_escape((int)$target_zone_id) : "NULL") . ", "
		. "strategy = " . db_escape($strategy) . ", "
		. "active = " . db_escape((int)$active)
		. " WHERE rule_id = " . db_escape((int)$rule_id);

		return warehouse_config_dimension_write('wh_putaway_rules', (int)$rule_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update putaway rule') ? true : false;
	}) ? true : false;
}

/**
 * Delete a putaway rule.
 *
 * @param int $rule_id The rule ID to delete.
 * @return void
 */
function delete_putaway_rule($rule_id) {
	$sql = "DELETE FROM " . TB_PREF . "wh_putaway_rules WHERE rule_id = " . db_escape((int)$rule_id);
		return warehouse_config_dimension_write('wh_putaway_rules', (int)$rule_id, array(), function() use ($sql) {
		return db_query($sql, 'could not delete putaway rule') ? true : false;
	}, true) ? true : false;
}

/**
 * Check if a putaway rule can be safely deleted.
 *
 * A rule can be deleted if it is not referenced by any item in stock_master.putaway_rule_id.
 *
 * @param int $rule_id The rule ID.
 * @return string|true True if safe, or error message string.
 */
function can_delete_putaway_rule($rule_id) {
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "stock_master "
		. "WHERE putaway_rule_id = " . db_escape((int)$rule_id);
	$result = db_query($sql, 'could not check putaway rule usage');
	$row = db_fetch($result);
	if ($row['cnt'] > 0) {
		return _('Cannot delete this putaway rule because it is assigned to one or more items.');
	}
	return true;
}

/**
 * Get a single putaway rule by ID.
 *
 * @param int $rule_id The rule ID.
 * @return array|false The row or false.
 */
function get_putaway_rule($rule_id) {
	$sql = "SELECT * FROM " . TB_PREF . "wh_putaway_rules WHERE rule_id = " . db_escape((int)$rule_id);
	$result = db_query($sql, 'could not get putaway rule');
	return db_fetch($result);
}

/**
 * Get all putaway rules, ordered by sequence.
 *
 * @param string|null $warehouse_loc_code Filter by warehouse (null = all).
 * @param bool        $show_inactive      Whether to include inactive rules.
 * @return resource DB result.
 */
function get_putaway_rules($warehouse_loc_code = null, $show_inactive = false) {
	$sql = "SELECT r.*, "
		. "l.location_name AS warehouse_name, "
		. "sm.description AS item_description, "
		. "sc.description AS item_category_name, "
		. "stc.category_name AS storage_category_name, "
		. "tl.loc_name AS target_location_name, tl.loc_code AS target_loc_code, "
		. "tz.loc_name AS target_zone_name, tz.loc_code AS target_zone_code "
		. "FROM " . TB_PREF . "wh_putaway_rules r "
		. "LEFT JOIN " . TB_PREF . "locations l ON r.warehouse_loc_code = l.loc_code "
		. "LEFT JOIN " . TB_PREF . "stock_master sm ON r.stock_id = sm.stock_id "
		. "LEFT JOIN " . TB_PREF . "stock_category sc ON r.category_id = sc.category_id "
		. "LEFT JOIN " . TB_PREF . "wh_storage_categories stc ON r.storage_category_id = stc.id "
		. "LEFT JOIN " . TB_PREF . "wh_locations tl ON r.target_loc_id = tl.loc_id "
		. "LEFT JOIN " . TB_PREF . "wh_locations tz ON r.target_zone_id = tz.loc_id ";

	$where = array();
	if ($warehouse_loc_code) {
		$where[] = "(r.warehouse_loc_code = " . db_escape($warehouse_loc_code) . " OR r.warehouse_loc_code IS NULL)";
	}
	if (!$show_inactive) {
		$where[] = "r.active = 1";
	}

	if (!empty($where)) {
		$sql .= "WHERE " . implode(' AND ', $where) . " ";
	}

	$sql .= "ORDER BY r.sequence, r.rule_id";
	return db_query($sql, 'could not get putaway rules');
}

/**
 * Get putaway rules for dropdown/selector use.
 *
 * @param string|null $warehouse_loc_code Filter by warehouse.
 * @return array Array of rule_id => rule_name.
 */
function get_putaway_rules_list($warehouse_loc_code = null) {
	$result = get_putaway_rules($warehouse_loc_code, false);
	$list = array();
	while ($row = db_fetch($result)) {
		$list[$row['rule_id']] = $row['rule_name'] . ' [' . $row['strategy'] . ']';
	}
	return $list;
}

/**
 * Check whether a warehouse code exists.
 *
 * @param string $warehouse_loc_code Warehouse location code.
 * @return bool True when the warehouse exists.
 */
function putaway_rule_warehouse_exists($warehouse_loc_code) {
	$sql = "SELECT loc_code FROM " . TB_PREF . "locations WHERE loc_code = " . db_escape($warehouse_loc_code);
	$result = db_query($sql, 'could not validate putaway warehouse');
	return db_num_rows($result) > 0;
}

/**
 * Check whether a stock item exists.
 *
 * @param string $stock_id Stock item code.
 * @return bool True when the item exists.
 */
function putaway_rule_stock_item_exists($stock_id) {
	$sql = "SELECT stock_id FROM " . TB_PREF . "stock_master WHERE stock_id = " . db_escape($stock_id);
	$result = db_query($sql, 'could not validate putaway stock item');
	return db_num_rows($result) > 0;
}

/**
 * Check whether an item category exists.
 *
 * @param int $category_id Item category identifier.
 * @return bool True when the category exists.
 */
function putaway_rule_category_exists($category_id) {
	$sql = "SELECT category_id FROM " . TB_PREF . "stock_category WHERE category_id = " . db_escape((int)$category_id);
	$result = db_query($sql, 'could not validate putaway item category');
	return db_num_rows($result) > 0;
}

/**
 * Check whether a storage category exists.
 *
 * @param int $storage_category_id Storage category identifier.
 * @return bool True when the storage category exists.
 */
function putaway_rule_storage_category_exists($storage_category_id) {
	$sql = "SELECT id FROM " . TB_PREF . "wh_storage_categories WHERE id = " . db_escape((int)$storage_category_id);
	$result = db_query($sql, 'could not validate putaway storage category');
	return db_num_rows($result) > 0;
}

/**
 * Get a warehouse location row with type metadata for putaway validation.
 *
 * @param int $location_id Warehouse location identifier.
 * @return array|false The location row or false when missing.
 */
function get_putaway_rule_location($location_id) {
	$sql = "SELECT wl.loc_id, wl.loc_code, wl.loc_name, wl.warehouse_loc_code, wl.is_active, lt.can_store, lt.type_code "
		. "FROM " . TB_PREF . "wh_locations wl "
		. "INNER JOIN " . TB_PREF . "wh_location_types lt ON wl.location_type_id = lt.id "
		. "WHERE wl.loc_id = " . db_escape((int)$location_id);
	$result = db_query($sql, 'could not validate putaway target location');
	return db_fetch($result);
}

/**
 * Validate putaway rule references and target/scope consistency.
 *
 * @param string|null $warehouse_loc_code  Warehouse code or null for global rules.
 * @param string|null $stock_id            Specific item code.
 * @param int|null    $category_id         Item category identifier.
 * @param int|null    $storage_category_id Storage category identifier.
 * @param int|null    $target_loc_id       Fixed-bin location identifier.
 * @param int|null    $target_zone_id      Zone location identifier.
 * @param string      $strategy            Putaway strategy name.
 * @return array Validation error messages.
 */
function validate_putaway_rule_definition($warehouse_loc_code, $stock_id, $category_id,
	$storage_category_id, $target_loc_id, $target_zone_id, $strategy) {
	$validation_errors = array();
	$target_location = false;
	$target_zone = false;

	if ($warehouse_loc_code !== null && $warehouse_loc_code !== ''
		&& !putaway_rule_warehouse_exists($warehouse_loc_code)) {
		$validation_errors[] = _('Selected warehouse does not exist.');
	}

	if ($stock_id !== null && $stock_id !== '' && !putaway_rule_stock_item_exists($stock_id)) {
		$validation_errors[] = _('Selected item does not exist.');
	}

	if ($category_id !== null && !putaway_rule_category_exists($category_id)) {
		$validation_errors[] = _('Selected item category does not exist.');
	}

	if ($storage_category_id !== null && !putaway_rule_storage_category_exists($storage_category_id)) {
		$validation_errors[] = _('Selected storage category does not exist.');
	}

	if ($target_loc_id !== null) {
		$target_location = get_putaway_rule_location($target_loc_id);
		if (!$target_location) {
			$validation_errors[] = _('Selected target bin does not exist.');
		} elseif (!$target_location['is_active']) {
			$validation_errors[] = _('Selected target bin is inactive.');
		} elseif (!$target_location['can_store'] || $target_location['type_code'] !== 'bin') {
			$validation_errors[] = _('Selected target bin must be a storable bin location.');
		}
	}

	if ($target_zone_id !== null) {
		$target_zone = get_putaway_rule_location($target_zone_id);
		if (!$target_zone) {
			$validation_errors[] = _('Selected target zone does not exist.');
		} elseif (!$target_zone['is_active']) {
			$validation_errors[] = _('Selected target zone is inactive.');
		} elseif ($target_zone['can_store']) {
			$validation_errors[] = _('Selected target zone must be a non-storable parent location.');
		}
	}

	if (($target_loc_id !== null || $target_zone_id !== null)
		&& ($warehouse_loc_code === null || $warehouse_loc_code === '')) {
		$validation_errors[] = _('Please select a warehouse when a target bin or target zone is specified.');
	}

	if ($strategy == 'fixed_bin') {
		if ($target_zone_id !== null) {
			$validation_errors[] = _('Fixed Bin strategy cannot also target a zone.');
		}
	} elseif ($target_loc_id !== null) {
		$validation_errors[] = _('Only Fixed Bin strategy may target a specific bin.');
	}

	if ($warehouse_loc_code !== null && $warehouse_loc_code !== '') {
		if ($target_location && $target_location['warehouse_loc_code'] !== $warehouse_loc_code) {
			$validation_errors[] = sprintf(
				_('Selected target bin %s belongs to warehouse %s and cannot be used with warehouse %s.'),
				$target_location['loc_code'],
				$target_location['warehouse_loc_code'],
				$warehouse_loc_code
			);
		}

		if ($target_zone && $target_zone['warehouse_loc_code'] !== $warehouse_loc_code) {
			$validation_errors[] = sprintf(
				_('Selected target zone %s belongs to warehouse %s and cannot be used with warehouse %s.'),
				$target_zone['loc_code'],
				$target_zone['warehouse_loc_code'],
				$warehouse_loc_code
			);
		}
	}

	return $validation_errors;
}

/**
 * Whether a putaway rule may choose a bin at a warehouse: it is not limited to another warehouse, its target bin or zone
 * is at this one, and a target bin is a real bin and not, for example, a dock.
 *
 * @param array  $rule               Putaway rule row.
 * @param string $warehouse_loc_code Warehouse that receives the goods.
 * @return bool
 */
function putaway_rule_applies_at($rule, $warehouse_loc_code) {
	if ((string)$rule['warehouse_loc_code'] !== '' && $rule['warehouse_loc_code'] !== $warehouse_loc_code) {
		return false;
	}
	foreach (array('target_loc_id', 'target_zone_id') as $target) {
		if ($rule[$target]) {
			$location = get_putaway_rule_location($rule[$target]);
			if (!$location || $location['warehouse_loc_code'] !== $warehouse_loc_code
				|| ($target === 'target_loc_id' && $location['type_code'] !== 'bin')) {
				return false;
			}
		}
	}
	return true;
}

/**
 * Find matching putaway rules for a given item and warehouse.
 *
 * Resolves rules in priority order: item-specific -> category -> warehouse -> default.
 * Returns the first active rule that matches and applies at the warehouse, or null if there is none.
 * A rule assigned to the item for another warehouse is passed over, so the next matching rule decides.
 *
 * @param string $stock_id           The item code.
 * @param string $warehouse_loc_code The warehouse code.
 * @return array|null The matching rule row, or null if no match.
 */
function find_putaway_rule_for_item($stock_id, $warehouse_loc_code) {
	// Get item details for matching
	$item_sql = "SELECT stock_id, category_id, storage_category_id, abc_class "
		. "FROM " . TB_PREF . "stock_master WHERE stock_id = " . db_escape($stock_id);
	$item_result = db_query($item_sql, 'could not get item for putaway');
	$item = db_fetch($item_result);

	if (!$item) {
		return null;
	}

	// Check if item has a specific putaway_rule_id assigned
	$specific_sql = "SELECT putaway_rule_id FROM " . TB_PREF . "stock_master "
		. "WHERE stock_id = " . db_escape($stock_id) . " AND putaway_rule_id IS NOT NULL";
	$specific_result = db_query($specific_sql, 'could not check item putaway rule');
	$specific = db_fetch($specific_result);
	if ($specific && $specific['putaway_rule_id']) {
		$rule = get_putaway_rule($specific['putaway_rule_id']);
		if ($rule && $rule['active'] && putaway_rule_applies_at($rule, $warehouse_loc_code)) {
			return $rule;
		}
	}

	// Item-scoped rows should outrank broader category/default rows.
	$item_rule_sql = "SELECT * FROM " . TB_PREF . "wh_putaway_rules "
		. "WHERE active = 1 "
		. "AND (warehouse_loc_code = " . db_escape($warehouse_loc_code) . " OR warehouse_loc_code IS NULL) "
		. "AND stock_id = " . db_escape($stock_id) . " "
		. "ORDER BY sequence, rule_id";
	$item_rule_result = db_query($item_rule_sql, 'could not find item-scoped putaway rules');
	while ($item_rule = db_fetch($item_rule_result)) {
		if (putaway_rule_applies_at($item_rule, $warehouse_loc_code)) {
			return $item_rule;
		}
	}

	// Find all remaining matching rules sorted by sequence.
	$sql = "SELECT * FROM " . TB_PREF . "wh_putaway_rules "
		. "WHERE active = 1 "
		. "AND (warehouse_loc_code = " . db_escape($warehouse_loc_code) . " OR warehouse_loc_code IS NULL) "
		. "AND (stock_id IS NULL OR stock_id = '' OR stock_id = '-1') "
		. "ORDER BY sequence, rule_id";
	$result = db_query($sql, 'could not find putaway rules');

	while ($rule = db_fetch($result)) {
		if (!putaway_rule_applies_at($rule, $warehouse_loc_code)) {
			continue;
		}

		// Check category match
		if ($rule['category_id'] !== null && $rule['category_id'] !== '' && $rule['category_id'] != -1 && $rule['category_id'] != 0) {
			if ($rule['category_id'] != $item['category_id']) {
				continue; // Category mismatch
			}
		}

		// Check storage category match
		if ($rule['storage_category_id'] !== null && $rule['storage_category_id'] !== '' && $rule['storage_category_id'] != -1 && $rule['storage_category_id'] != 0) {
			if ($rule['storage_category_id'] != $item['storage_category_id']) {
				continue; // Storage category mismatch
			}
		}

		// All criteria matched (or were NULL = any)
		return $rule;
	}

	return null; // No matching rule found
}

/**
 * SQL condition for the places where a putaway task may store goods: active bins. Receiving areas, docks, inspection and
 * scrap places can hold goods as well, but a goods receipt refuses them as the target. Use it with the aliases wl and lt.
 *
 * @return string
 */
function get_putaway_bin_condition() {
	return "lt.can_store = 1 AND lt.type_code = 'bin' AND wl.is_active = 1";
}

/**
 * Build the shared usage subquery used by putaway bin candidate lookups.
 *
 * @return string SQL subquery text.
 */
function get_putaway_bin_usage_subquery() {
	return "("
		. " SELECT bs.wh_loc_id, "
		. " SUM(bs.qty_on_hand) AS total_qty, "
		. " COUNT(DISTINCT bs.stock_id) AS item_count, "
		. " SUM(bs.qty_on_hand * COALESCE(sm.item_weight, 0)) AS total_weight, "
		. " SUM(bs.qty_on_hand * COALESCE(sm.item_volume, 0)) AS total_volume "
		. " FROM " . TB_PREF . "wh_bin_stock bs "
		. " LEFT JOIN " . TB_PREF . "stock_master sm ON sm.stock_id = bs.stock_id "
		. " GROUP BY bs.wh_loc_id"
		. ")";
}

/**
 * Get bins within a zone ordered for putaway use.
 *
 * Returns storable bin locations within the specified zone (or warehouse)
 * with current capacity utilization for the putaway engine.
 *
 * @param int         $zone_loc_id         The zone (or warehouse root) loc_id.
 * @param string      $warehouse_loc_code  The warehouse code.
 * @param int|null    $storage_category_id Filter by storage category (null = any).
 * @return resource DB result with bin details and utilization.
 */
function get_bins_for_putaway($zone_loc_id, $warehouse_loc_code, $storage_category_id = null) {
	$usage_sql = get_putaway_bin_usage_subquery();
	$sql = "SELECT wl.loc_id, wl.loc_code, wl.loc_name, wl.location_path, "
		. "wl.max_weight, wl.max_volume, wl.max_units, "
		. "wl.storage_category_id, wl.pick_sequence, wl.abc_class, "
		. "COALESCE(bs.total_qty, 0) AS current_qty, "
		. "COALESCE(bs.total_weight, 0) AS current_weight, "
		. "COALESCE(bs.total_volume, 0) AS current_volume, "
		. "COALESCE(bs.item_count, 0) AS distinct_items, "
		. "sc.allow_mixed_items, sc.allow_mixed_lots "
		. "FROM " . TB_PREF . "wh_locations wl "
		. "INNER JOIN " . TB_PREF . "wh_location_types lt ON wl.location_type_id = lt.id "
		. "LEFT JOIN " . TB_PREF . "wh_storage_categories sc ON wl.storage_category_id = sc.id "
		. "LEFT JOIN " . $usage_sql . " bs ON wl.loc_id = bs.wh_loc_id "
		. "WHERE wl.warehouse_loc_code = " . db_escape($warehouse_loc_code)
		. " AND " . get_putaway_bin_condition() . " "
		. " AND wl.location_path LIKE (SELECT CONCAT(location_path, '%') FROM " . TB_PREF . "wh_locations WHERE loc_id = " . db_escape((int)$zone_loc_id) . ")";

	if ($storage_category_id) {
		$sql .= " AND wl.storage_category_id = " . db_escape((int)$storage_category_id);
	}

	$sql .= " ORDER BY wl.pick_sequence, wl.loc_code";

	return db_query($sql, 'could not get bins for putaway');
}

/**
 * Get all storable bins in a warehouse with capacity info.
 *
 * Used by strategies that scan the entire warehouse (e.g., first_available).
 *
 * @param string   $warehouse_loc_code The warehouse code.
 * @param int|null $storage_category_id Filter by storage category.
 * @return resource DB result.
 */
function get_all_bins_for_putaway($warehouse_loc_code, $storage_category_id = null) {
	$usage_sql = get_putaway_bin_usage_subquery();
	$sql = "SELECT wl.loc_id, wl.loc_code, wl.loc_name, wl.location_path, "
		. "wl.max_weight, wl.max_volume, wl.max_units, "
		. "wl.storage_category_id, wl.pick_sequence, wl.abc_class, "
		. "COALESCE(bs.total_qty, 0) AS current_qty, "
		. "COALESCE(bs.total_weight, 0) AS current_weight, "
		. "COALESCE(bs.total_volume, 0) AS current_volume, "
		. "COALESCE(bs.item_count, 0) AS distinct_items "
		. "FROM " . TB_PREF . "wh_locations wl "
		. "INNER JOIN " . TB_PREF . "wh_location_types lt ON wl.location_type_id = lt.id "
		. "LEFT JOIN " . $usage_sql . " bs ON wl.loc_id = bs.wh_loc_id "
		. "WHERE wl.warehouse_loc_code = " . db_escape($warehouse_loc_code)
		. " AND " . get_putaway_bin_condition();

	if ($storage_category_id) {
		$sql .= " AND wl.storage_category_id = " . db_escape((int)$storage_category_id);
	}

	$sql .= " ORDER BY wl.pick_sequence, wl.loc_code";

	return db_query($sql, 'could not get all bins for putaway');
}

/**
 * Get bins that already contain a specific item (for add_to_existing strategy).
 *
 * @param string   $stock_id             The item code.
 * @param string   $warehouse_loc_code   The warehouse code.
 * @param int|null $zone_loc_id          Optional zone restriction.
 * @param int|null $storage_category_id  Optional storage category restriction.
 * @return resource DB result.
 */
function get_bins_with_existing_item($stock_id, $warehouse_loc_code, $zone_loc_id = null, $storage_category_id = null) {
	$usage_sql = get_putaway_bin_usage_subquery();
	$sql = "SELECT DISTINCT wl.loc_id, wl.loc_code, wl.loc_name, wl.location_path, "
		. "wl.max_weight, wl.max_volume, wl.max_units, "
		. "wl.storage_category_id, wl.pick_sequence, "
		. "COALESCE(bs.total_qty, 0) AS current_qty, "
		. "COALESCE(bs.total_weight, 0) AS current_weight, "
		. "COALESCE(bs.total_volume, 0) AS current_volume, "
		. "COALESCE(bs.item_count, 0) AS distinct_items "
		. "FROM " . TB_PREF . "wh_bin_stock item_bins "
		. "INNER JOIN " . TB_PREF . "wh_locations wl ON item_bins.wh_loc_id = wl.loc_id "
		. "INNER JOIN " . TB_PREF . "wh_location_types lt ON wl.location_type_id = lt.id "
		. "LEFT JOIN " . $usage_sql . " bs ON bs.wh_loc_id = wl.loc_id "
		. "WHERE item_bins.stock_id = " . db_escape($stock_id)
		. " AND wl.warehouse_loc_code = " . db_escape($warehouse_loc_code)
		. " AND " . get_putaway_bin_condition() . " ";

	if ($zone_loc_id !== null) {
		$sql .= " AND wl.location_path LIKE (SELECT CONCAT(location_path, '%') FROM " . TB_PREF . "wh_locations WHERE loc_id = " . db_escape((int)$zone_loc_id) . ")";
	}

	if ($storage_category_id !== null) {
		$sql .= " AND wl.storage_category_id = " . db_escape((int)$storage_category_id);
	}

	$sql .= "ORDER BY wl.pick_sequence, wl.loc_code";

	return db_query($sql, 'could not get bins with existing item');
}

/**
 * Get bins matching a specific ABC class within a warehouse.
 *
 * @param string   $abc_class           The ABC class letter (A/B/C).
 * @param string   $warehouse_loc_code  The warehouse code.
 * @param int|null $zone_loc_id         Optional zone restriction.
 * @return resource DB result.
 */
function get_bins_by_abc_class($abc_class, $warehouse_loc_code, $zone_loc_id = null) {
	$usage_sql = get_putaway_bin_usage_subquery();
	$sql = "SELECT wl.loc_id, wl.loc_code, wl.loc_name, wl.location_path, "
		. "wl.max_weight, wl.max_volume, wl.max_units, "
		. "wl.storage_category_id, wl.pick_sequence, "
		. "COALESCE(bs.total_qty, 0) AS current_qty, "
		. "COALESCE(bs.total_weight, 0) AS current_weight, "
		. "COALESCE(bs.total_volume, 0) AS current_volume, "
		. "COALESCE(bs.item_count, 0) AS distinct_items "
		. "FROM " . TB_PREF . "wh_locations wl "
		. "INNER JOIN " . TB_PREF . "wh_location_types lt ON wl.location_type_id = lt.id "
		. "LEFT JOIN " . $usage_sql . " bs ON wl.loc_id = bs.wh_loc_id "
		. "WHERE wl.warehouse_loc_code = " . db_escape($warehouse_loc_code)
		. " AND " . get_putaway_bin_condition() . " "
		. " AND wl.abc_class = " . db_escape($abc_class);

	if ($zone_loc_id !== null) {
		$sql .= " AND wl.location_path LIKE (SELECT CONCAT(location_path, '%') FROM " . TB_PREF . "wh_locations WHERE loc_id = " . db_escape((int)$zone_loc_id) . ")";
	}

	$sql .= " ORDER BY wl.pick_sequence, wl.loc_code";

	return db_query($sql, 'could not get bins by ABC class');
}

/**
 * Choice query for the fixed target bin of a putaway rule: active storing bins of every warehouse (combo_input source).
 *
 * @return string SELECT of loc_id, display_name (bin code, name and warehouse) and inactive
 */
function get_putaway_storable_bin_choice_sql()
{
	return "SELECT wl.loc_id, CONCAT(wl.loc_code, ' - ', wl.loc_name, ' [', l.location_name, ']') AS display_name, 0 AS inactive
		FROM " . TB_PREF . "wh_locations wl
		INNER JOIN " . TB_PREF . "wh_location_types lt ON wl.location_type_id = lt.id
		INNER JOIN " . TB_PREF . "locations l ON wl.warehouse_loc_code = l.loc_code
		WHERE " . get_putaway_bin_condition() . "
		ORDER BY l.location_name, wl.location_path";
}

/**
 * Choice query for the target zone of a putaway rule: active non-storing locations (combo_input source).
 *
 * @param string|null $warehouse_loc_code Warehouse to limit the zones to, or empty for every warehouse
 * @return string SELECT of loc_id, display_name and inactive, by location path
 */
function get_putaway_zone_choice_sql($warehouse_loc_code = null)
{
	$zone_sql = "SELECT wl.loc_id, CONCAT(wl.loc_code, ' - ', wl.loc_name) AS display_name, 0 AS inactive
	FROM " . TB_PREF . "wh_locations wl
	INNER JOIN " . TB_PREF . "wh_location_types lt ON wl.location_type_id = lt.id
	WHERE lt.can_store = 0 AND wl.is_active = 1";
	if ($warehouse_loc_code) {
		$zone_sql .= " AND wl.warehouse_loc_code = " . db_escape($warehouse_loc_code);
	}
	$zone_sql .= " ORDER BY wl.location_path";
	return $zone_sql;
}
