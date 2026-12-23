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
 * Warehouse Routes & Push/Pull Rules — CRUD, resolution, and auto-trigger logic.
 *
 * Tables: 0_wh_routes, 0_wh_route_rules
 *
 * A "route" defines a stock-flow pattern for a warehouse (inbound, outbound,
 * internal, or crossdock). Each route contains ordered "rules" (push or pull)
 * that describe individual operation steps (e.g., Receipt → QC → Putaway).
 *
 * Route resolution: given a warehouse + direction + optional item, find the
 * applicable route (item-specific > warehouse default > global default).
 *
 * Push rule execution: when stock arrives at a trigger location, auto-create
 * the next operation defined by the route's push rules.
 *
 *
 * @package NotrinosERP
 * @subpackage Inventory/Warehouse
 */

//----------------------------------------------------------------------
// Route Type & Rule Type Constants
//----------------------------------------------------------------------

/**
 * Get valid route types.
 *
 * @return array Associative array of type_code => display_label
 */
function get_route_types() {
	return array(
		'inbound'   => _('Inbound'),
		'outbound'  => _('Outbound'),
		'internal'  => _('Internal'),
		'crossdock' => _('Cross-Dock'),
	);
}

/**
 * Get a CSS color for a route type.
 *
 * @param string $type Route type code
 * @return string CSS color
 */
function get_route_type_color($type) {
	$colors = array(
		'inbound'   => '#28a745',
		'outbound'  => '#007bff',
		'internal'  => '#ffc107',
		'crossdock' => '#6f42c1',
	);
	return isset($colors[$type]) ? $colors[$type] : '#6c757d';
}

/**
 * Get route type badge HTML.
 *
 * @param string $type Route type code
 * @return string HTML badge
 */
function route_type_badge($type) {
	$types = get_route_types();
	$label = isset($types[$type]) ? $types[$type] : $type;
	$color = get_route_type_color($type);
	return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;'
		. 'background:' . $color . ';color:#fff;font-size:11px;font-weight:bold;">'
		. htmlspecialchars($label, ENT_QUOTES) . '</span>';
}

/**
 * Get valid rule types (push/pull).
 *
 * @return array Associative array of type_code => display_label
 */
function get_rule_types() {
	return array(
		'push' => _('Push'),
		'pull' => _('Pull'),
	);
}

/**
 * Get valid operation types for rules (subset of warehouse operations).
 *
 * @return array Associative array of op_type => display_label
 */
function get_rule_operation_types() {
	return array(
		'receipt'        => _('Receipt'),
		'quality_check'  => _('Quality Check'),
		'putaway'        => _('Putaway'),
		'pick'           => _('Pick'),
		'pack'           => _('Pack'),
		'ship'           => _('Ship'),
		'transfer'       => _('Transfer'),
	);
}

/**
 * Get valid trigger methods for rules.
 *
 * @return array Associative array of method => display_label
 */
function get_trigger_methods() {
	return array(
		'manual'    => _('Manual'),
		'auto'      => _('Automatic'),
		'scheduled' => _('Scheduled'),
	);
}

//----------------------------------------------------------------------
// CRUD: Routes
//----------------------------------------------------------------------

/**
 * Add a new warehouse route.
 *
 * @param string      $route_name          Route display name
 * @param string      $route_type          Route type (inbound/outbound/internal/crossdock)
 * @param string|null $warehouse_loc_code  Warehouse scope (null = global)
 * @param bool        $is_default          Whether this is the default route for the type+warehouse
 * @param int         $sequence            Sort priority (lower = higher priority)
 * @param bool        $active              Active flag
 * @param string      $description         Optional description
 * @return int        Inserted route_id
 */
function add_route($route_name, $route_type, $warehouse_loc_code = null,
	$is_default = false, $sequence = 10, $active = true, $description = '')
{
		$sql = "INSERT INTO " . TB_PREF . "wh_routes (
		route_name, route_type, warehouse_loc_code,
		is_default, sequence, active, description
	) VALUES (
		" . db_escape($route_name) . ",
		" . db_escape($route_type) . ",
		" . ($warehouse_loc_code ? db_escape($warehouse_loc_code) : 'NULL') . ",
		" . ($is_default ? 1 : 0) . ",
		" . (int)$sequence . ",
		" . ($active ? 1 : 0) . ",
		" . db_escape($description) . "
	)";
		return warehouse_config_dimension_write('wh_routes', null, array('custom_data' => null), function() use ($sql, $is_default, $route_type, $warehouse_loc_code) {
		// If setting as default, unset any existing default for this type+warehouse (siblings held)
		if ($is_default && !warehouse_route_reset_default($route_type, $warehouse_loc_code))
			return false;
		return db_query($sql, 'could not add warehouse route') ? db_insert_id() : false;
	});
}

/**
 * Update an existing warehouse route.
 *
 * @param int         $route_id            Route to update
 * @param string      $route_name          Route display name
 * @param string      $route_type          Route type
 * @param string|null $warehouse_loc_code  Warehouse scope
 * @param bool        $is_default          Default flag
 * @param int         $sequence            Sort priority
 * @param bool        $active              Active flag
 * @param string      $description         Description
 */
function update_route($route_id, $route_name, $route_type, $warehouse_loc_code = null,
	$is_default = false, $sequence = 10, $active = true, $description = '')
{
		$sql = "UPDATE " . TB_PREF . "wh_routes SET "
		. "route_name=" . db_escape($route_name) . ","
		. "route_type=" . db_escape($route_type) . ","
		. "warehouse_loc_code=" . ($warehouse_loc_code ? db_escape($warehouse_loc_code) : 'NULL') . ","
		. "is_default=" . ($is_default ? 1 : 0) . ","
		. "sequence=" . (int)$sequence . ","
		. "active=" . ($active ? 1 : 0) . ","
		. "description=" . db_escape($description)
		. " WHERE route_id=" . (int)$route_id;
		return warehouse_config_dimension_write('wh_routes', (int)$route_id, array(), function() use ($sql, $is_default, $route_type, $warehouse_loc_code, $route_id) {
		if ($is_default && !warehouse_route_reset_default($route_type, $warehouse_loc_code, $route_id))
			return false;
		return db_query($sql, 'could not update warehouse route') ? true : false;
	}) ? true : false;
}

/**
 * Get a single route by ID.
 *
 * @param int $route_id Route ID
 * @return array|false Route row or false
 */
function get_route($route_id) {
	$sql = "SELECT r.*, l.location_name AS warehouse_name
		FROM " . TB_PREF . "wh_routes r
		LEFT JOIN " . TB_PREF . "locations l ON r.warehouse_loc_code = l.loc_code
		WHERE r.route_id=" . (int)$route_id;
	$result = db_query($sql, 'could not get route');
	return db_fetch($result);
}

/**
 * Get all routes, optionally filtered by type/warehouse/active.
 *
 * @param string|null $route_type          Filter by type
 * @param string|null $warehouse_loc_code  Filter by warehouse
 * @param bool        $show_inactive       Include inactive routes
 * @return resource   DB result
 */
function get_routes($route_type = null, $warehouse_loc_code = null, $show_inactive = false) {
	$sql = "SELECT r.*, l.location_name AS warehouse_name
		FROM " . TB_PREF . "wh_routes r
		LEFT JOIN " . TB_PREF . "locations l ON r.warehouse_loc_code = l.loc_code
		WHERE 1=1";

	if ($route_type) {
		$sql .= " AND r.route_type=" . db_escape($route_type);
	}
	if ($warehouse_loc_code) {
		$sql .= " AND r.warehouse_loc_code=" . db_escape($warehouse_loc_code);
	}
	if (!$show_inactive) {
		$sql .= " AND r.active=1";
	}
	$sql .= " ORDER BY r.sequence ASC, r.route_name ASC";
	return db_query($sql, 'could not get routes');
}

/**
 * Check if a route can be deleted.
 *
 * Blocks deletion if any warehouse operations reference this route.
 *
 * @param int $route_id Route ID
 * @return true|string True if can delete, or error message
 */
function can_delete_route($route_id) {
	// Check if any operations reference this route
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "wh_operations WHERE route_id=" . (int)$route_id;
	$result = db_query($sql, 'could not check route references');
	$row = db_fetch($result);
	if ($row['cnt'] > 0) {
		return _('Cannot delete this route because it is referenced by existing warehouse operations.');
	}

	// Check if any location defaults to this route
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "locations WHERE default_route_in=" . (int)$route_id
		. " OR default_route_out=" . (int)$route_id;
	$result = db_query($sql, 'could not check default route references');
	$row = db_fetch($result);
	if ($row['cnt'] > 0) {
		return _('Cannot delete this route because it is set as default on one or more inventory locations.');
	}

	return true;
}

/**
 * Delete a route and all its rules.
 *
 * @param int $route_id Route ID
 */
function delete_route($route_id) {
		// Refused while the route or any of its rules retains a Dimension reference.
	return warehouse_route_dimension_remove($route_id);
}

/**
 * Unset default flag for all routes of a given type+warehouse.
 *
 * @param string      $route_type          Route type
 * @param string|null $warehouse_loc_code  Warehouse code
 * @param int|null    $exclude_route_id    Route to exclude (during update)
 */
function unset_default_route($route_type, $warehouse_loc_code = null, $exclude_route_id = null) {
	$sql = "UPDATE " . TB_PREF . "wh_routes SET is_default=0 WHERE route_type=" . db_escape($route_type);
	if ($warehouse_loc_code) {
		$sql .= " AND warehouse_loc_code=" . db_escape($warehouse_loc_code);
	} else {
		$sql .= " AND warehouse_loc_code IS NULL";
	}
	if ($exclude_route_id) {
		$sql .= " AND route_id != " . (int)$exclude_route_id;
	}
		return db_query($sql, 'could not unset default route') ? true : false;
}

/**
 * Count routes by type for summary display.
 *
 * @return array Associative array of type => count
 */
function get_route_type_summary() {
	$sql = "SELECT route_type, COUNT(*) AS cnt FROM " . TB_PREF . "wh_routes WHERE active=1 GROUP BY route_type";
	$result = db_query($sql, 'could not get route summary');
	$summary = array();
	while ($row = db_fetch($result)) {
		$summary[$row['route_type']] = (int)$row['cnt'];
	}
	return $summary;
}

/**
 * Check whether a submitted warehouse code exists and is WMS-enabled.
 *
 * @param string $warehouse_loc_code Warehouse code from 0_locations.loc_code
 * @return bool
 */
function warehouse_route_warehouse_exists($warehouse_loc_code) {
	if (!is_scalar($warehouse_loc_code) || trim((string)$warehouse_loc_code) === '')
		return false;

	$sql = "SELECT loc_code FROM " . TB_PREF . "locations"
		. " WHERE loc_code=" . db_escape(trim((string)$warehouse_loc_code))
		. " AND wh_enabled=1 AND inactive=0 LIMIT 1";
	$result = db_query($sql, 'could not validate warehouse route warehouse');
	return (bool)db_fetch($result);
}

/**
 * Check whether a warehouse route belongs to the requested route type/scope.
 *
 * Global routes are valid for any warehouse. Warehouse-specific routes must
 * match the warehouse being resolved.
 *
 * @param array       $route               Route row
 * @param string      $route_type          Requested route type
 * @param string|null $warehouse_loc_code  Requested warehouse code
 * @return bool
 */
function route_matches_resolution_context($route, $route_type, $warehouse_loc_code = null) {
	if (!$route || empty($route['active']))
		return false;

	if ($route['route_type'] !== $route_type)
		return false;

	if ($warehouse_loc_code === null || $warehouse_loc_code === '')
		return true;

	return empty($route['warehouse_loc_code']) || $route['warehouse_loc_code'] === $warehouse_loc_code;
}

/**
 * Whether a route can be used at a warehouse: it has an active step, and every location that its active steps name is an
 * active one of this warehouse.
 *
 * @param int    $route_id           Route ID
 * @param string $warehouse_loc_code Warehouse code
 * @return bool
 */
function route_is_usable_at($route_id, $warehouse_loc_code) {
	$here = db_escape($warehouse_loc_code);
	$sql = "SELECT COUNT(*) AS steps,
			SUM((rr.from_loc_id IS NOT NULL AND NOT (COALESCE(fl.warehouse_loc_code, '') = " . $here . " AND COALESCE(fl.is_active, 0) = 1))
				OR (rr.to_loc_id IS NOT NULL AND NOT (COALESCE(tl.warehouse_loc_code, '') = " . $here . " AND COALESCE(tl.is_active, 0) = 1))) AS elsewhere
		FROM " . TB_PREF . "wh_route_rules rr
		LEFT JOIN " . TB_PREF . "wh_locations fl ON rr.from_loc_id = fl.loc_id
		LEFT JOIN " . TB_PREF . "wh_locations tl ON rr.to_loc_id = tl.loc_id
		WHERE rr.active=1 AND rr.route_id=" . (int)$route_id;
	$row = db_fetch(db_query($sql, 'could not check the steps of the route'));
	return $row['steps'] > 0 && !(int)$row['elsewhere'];
}

/**
 * Why a location cannot be a step of a route, or an empty string. A global route serves every warehouse, so its steps
 * leave the locations to each warehouse.
 *
 * @param int|null    $loc_id             Location ID, or empty for any
 * @param string|null $warehouse_loc_code Warehouse of the route, or empty when global
 * @return string
 */
function get_route_location_refusal($loc_id, $warehouse_loc_code) {
	if (!$loc_id)
		return '';
	if (!$warehouse_loc_code)
		return _('A global route applies to every warehouse. Choose Any / Auto for its locations, or create a route for the warehouse.');
	$row = db_fetch(db_query("SELECT loc_code, warehouse_loc_code, is_active FROM " . TB_PREF . "wh_locations WHERE loc_id=" . (int)$loc_id, 'could not check the location of the step'));
	if (!$row || !$row['is_active'])
		return _('The location of a step must be an active warehouse location.');
	if ($row['warehouse_loc_code'] !== $warehouse_loc_code)
		return sprintf(_('Location %s belongs to warehouse %s and cannot be a step of a route for warehouse %s.'), $row['loc_code'], $row['warehouse_loc_code'], $warehouse_loc_code);
	return '';
}

/**
 * Why the warehouse of a route cannot change, or an empty string: its steps must not keep locations of another warehouse.
 *
 * @param int         $route_id           Route ID
 * @param string|null $warehouse_loc_code New warehouse, or empty for global
 * @return string
 */
function get_route_warehouse_refusal($route_id, $warehouse_loc_code) {
	$rules = get_route_rules($route_id);
	while ($rule = db_fetch($rules))
		foreach (array('from_loc_id', 'to_loc_id') as $end) {
			$refusal = get_route_location_refusal($rule[$end], $warehouse_loc_code);
			if ($refusal !== '')
				return sprintf(_('Step %s: %s Delete this step first.'), $rule['sequence'], $refusal);
		}
	return '';
}

//----------------------------------------------------------------------
// CRUD: Route Rules
//----------------------------------------------------------------------

/**
 * Add a rule to a route.
 *
 * @param int         $route_id        Parent route ID
 * @param string      $rule_type       Rule type (push/pull)
 * @param int         $sequence        Sort order within route
 * @param int|null    $from_loc_id     Source location (FK to 0_wh_locations)
 * @param int|null    $to_loc_id       Destination location (FK to 0_wh_locations)
 * @param string      $operation_type  Operation type (receipt/putaway/pick/etc.)
 * @param string      $trigger_method  Trigger method (manual/auto/scheduled)
 * @param int         $delay_days      Delay before execution (days)
 * @param bool        $active          Active flag
 * @return int        Inserted rule_id
 */
function add_route_rule($route_id, $rule_type, $sequence = 10, $from_loc_id = null,
	$to_loc_id = null, $operation_type = 'receipt', $trigger_method = 'manual',
	$delay_days = 0, $active = true)
{
	$sql = "INSERT INTO " . TB_PREF . "wh_route_rules (
		route_id, rule_type, sequence, from_loc_id, to_loc_id,
		operation_type, trigger_method, delay_days, active
	) VALUES (
		" . (int)$route_id . ",
		" . db_escape($rule_type) . ",
		" . (int)$sequence . ",
		" . ($from_loc_id ? (int)$from_loc_id : 'NULL') . ",
		" . ($to_loc_id ? (int)$to_loc_id : 'NULL') . ",
		" . db_escape($operation_type) . ",
		" . db_escape($trigger_method) . ",
		" . (int)$delay_days . ",
		" . ($active ? 1 : 0) . "
	)";
		return warehouse_config_dimension_write('wh_route_rules', null, array('custom_data' => null), function() use ($sql, $route_id) {
		// The parent is held for the birth; a rule cannot be born under an absent route.
		$rows = db_query('SELECT route_id FROM ' . TB_PREF . 'wh_routes WHERE route_id=' . (int)$route_id . ' FOR UPDATE');
		if (!$rows || db_num_rows($rows) !== 1)
			return false;
		return db_query($sql, 'could not add route rule') ? db_insert_id() : false;
	});
}

/**
 * Update an existing route rule.
 *
 * @param int         $rule_id         Rule to update
 * @param string      $rule_type       Rule type (push/pull)
 * @param int         $sequence        Sort order
 * @param int|null    $from_loc_id     Source location
 * @param int|null    $to_loc_id       Destination location
 * @param string      $operation_type  Operation type
 * @param string      $trigger_method  Trigger method
 * @param int         $delay_days      Delay days
 * @param bool        $active          Active flag
 */
function update_route_rule($rule_id, $rule_type, $sequence = 10, $from_loc_id = null,
	$to_loc_id = null, $operation_type = 'receipt', $trigger_method = 'manual',
	$delay_days = 0, $active = true)
{
	$sql = "UPDATE " . TB_PREF . "wh_route_rules SET "
		. "rule_type=" . db_escape($rule_type) . ","
		. "sequence=" . (int)$sequence . ","
		. "from_loc_id=" . ($from_loc_id ? (int)$from_loc_id : 'NULL') . ","
		. "to_loc_id=" . ($to_loc_id ? (int)$to_loc_id : 'NULL') . ","
		. "operation_type=" . db_escape($operation_type) . ","
		. "trigger_method=" . db_escape($trigger_method) . ","
		. "delay_days=" . (int)$delay_days . ","
		. "active=" . ($active ? 1 : 0)
		. " WHERE rule_id=" . (int)$rule_id;
		return warehouse_config_dimension_write('wh_route_rules', (int)$rule_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update route rule') ? true : false;
	}) ? true : false;
}

/**
 * Get a single rule by ID.
 *
 * @param int $rule_id Rule ID
 * @return array|false Rule row or false
 */
function get_route_rule($rule_id) {
	$sql = "SELECT rr.*,
		fl.loc_name AS from_loc_name, fl.loc_code AS from_loc_code,
		tl.loc_name AS to_loc_name, tl.loc_code AS to_loc_code
		FROM " . TB_PREF . "wh_route_rules rr
		LEFT JOIN " . TB_PREF . "wh_locations fl ON rr.from_loc_id = fl.loc_id
		LEFT JOIN " . TB_PREF . "wh_locations tl ON rr.to_loc_id = tl.loc_id
		WHERE rr.rule_id=" . (int)$rule_id;
	$result = db_query($sql, 'could not get route rule');
	return db_fetch($result);
}

/**
 * Check whether a route rule belongs to the expected route.
 *
 * @param int $rule_id  Rule ID
 * @param int $route_id Route ID
 * @return bool
 */
function route_rule_belongs_to_route($rule_id, $route_id) {
	$sql = "SELECT rule_id FROM " . TB_PREF . "wh_route_rules"
		. " WHERE rule_id=" . (int)$rule_id
		. " AND route_id=" . (int)$route_id . " LIMIT 1";
	$result = db_query($sql, 'could not validate route rule ownership');
	return (bool)db_fetch($result);
}

/**
 * Get all rules for a route, ordered by sequence.
 *
 * @param int  $route_id       Route ID
 * @param bool $active_only    Only return active rules
 * @return resource DB result
 */
function get_route_rules($route_id, $active_only = false) {
	$sql = "SELECT rr.*,
		fl.loc_name AS from_loc_name, fl.loc_code AS from_loc_code, fl.warehouse_loc_code AS from_warehouse,
		tl.loc_name AS to_loc_name, tl.loc_code AS to_loc_code, tl.warehouse_loc_code AS to_warehouse
		FROM " . TB_PREF . "wh_route_rules rr
		LEFT JOIN " . TB_PREF . "wh_locations fl ON rr.from_loc_id = fl.loc_id
		LEFT JOIN " . TB_PREF . "wh_locations tl ON rr.to_loc_id = tl.loc_id
		WHERE rr.route_id=" . (int)$route_id;

	if ($active_only) {
		$sql .= " AND rr.active=1";
	}
	$sql .= " ORDER BY rr.sequence ASC, rr.rule_id ASC";
	return db_query($sql, 'could not get route rules');
}

/**
 * Count rules for a route.
 *
 * @param int $route_id Route ID
 * @return int Rule count
 */
function count_route_rules($route_id) {
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "wh_route_rules WHERE route_id=" . (int)$route_id;
	$result = db_query($sql, 'could not count rules');
	$row = db_fetch($result);
	return (int)$row['cnt'];
}

/**
 * Delete a single route rule.
 *
 * @param int $rule_id Rule ID
 */
function delete_route_rule($rule_id) {
		$sql = "DELETE FROM " . TB_PREF . "wh_route_rules WHERE rule_id=" . (int)$rule_id;
	return warehouse_config_dimension_write('wh_route_rules', (int)$rule_id, array(), function() use ($sql) {
		return db_query($sql, 'could not delete route rule') ? true : false;
	}, true) ? true : false;
}

/**
 * Delete all rules for a route.
 *
 * @param int $route_id Route ID
 */
function delete_route_rules($route_id) {
		return warehouse_route_rules_dimension_remove($route_id);
}

//----------------------------------------------------------------------
// Route Resolution
//----------------------------------------------------------------------

/**
 * Resolve the applicable route for a warehouse + direction + optional item.
 *
 * Resolution order (highest priority first):
 * 1. Location's default_route_in/out (if set on 0_locations)
 * 2. Route marked is_default=1 for this type + warehouse
 * 3. Route marked is_default=1 for this type + global (warehouse IS NULL)
 * 4. Fallback: first active route matching type + warehouse, sorted by sequence
 * 5. Fallback: first active global route matching type
 * A route without active steps, or with a step at another warehouse, is passed over.
 *
 * @param string      $warehouse_loc_code  Warehouse code (0_locations.loc_code)
 * @param string      $route_type          Route type (inbound/outbound/internal)
 * @param string|null $stock_id            Optional item code (for future item-specific routes)
 * @return array|false The route row or false if none found
 */
function resolve_route($warehouse_loc_code, $route_type, $stock_id = null) {
	// 1. Check location defaults only for inbound/outbound types.
	// Internal and crossdock routes do not have dedicated default columns.
	$route_col = null;
	if ($route_type === 'inbound')
		$route_col = 'default_route_in';
	elseif ($route_type === 'outbound')
		$route_col = 'default_route_out';

	if ($route_col !== null) {
		$sql = "SELECT ".$route_col." FROM " . TB_PREF . "locations WHERE loc_code=" . db_escape($warehouse_loc_code);
		$result = db_query($sql, 'could not get location default route');
		$loc = db_fetch($result);
		if ($loc && $loc[$route_col]) {
			$route = get_route((int)$loc[$route_col]);
			if (route_matches_resolution_context($route, $route_type, $warehouse_loc_code) && route_is_usable_at($route['route_id'], $warehouse_loc_code)) {
				return $route;
			}
		}
	}

	// 2. to 5. Defaults before the others, routes of the warehouse before global ones, then by sequence
	$sql = "SELECT r.*, l.location_name AS warehouse_name
		FROM " . TB_PREF . "wh_routes r
		LEFT JOIN " . TB_PREF . "locations l ON r.warehouse_loc_code = l.loc_code
		WHERE r.route_type=" . db_escape($route_type)
		. " AND (r.warehouse_loc_code=" . db_escape($warehouse_loc_code) . " OR r.warehouse_loc_code IS NULL)
		AND r.active=1
		ORDER BY r.is_default DESC, r.warehouse_loc_code IS NULL, r.sequence ASC, r.route_id ASC";
	$result = db_query($sql, 'could not resolve warehouse route');
	$routes = array();
	while ($row = db_fetch($result))
		$routes[] = $row;
	foreach ($routes as $row)
		if (route_is_usable_at($row['route_id'], $warehouse_loc_code))
			return $row;

	return false;
}

/**
 * Get the active push rules for a route, ordered by sequence.
 * Used by the push rule engine to determine which operations to auto-create.
 *
 * @param int $route_id Route ID
 * @return array Array of rule rows
 */
function get_push_rules_for_route($route_id) {
	$sql = "SELECT rr.*,
		fl.loc_name AS from_loc_name, fl.loc_code AS from_loc_code,
		tl.loc_name AS to_loc_name, tl.loc_code AS to_loc_code
		FROM " . TB_PREF . "wh_route_rules rr
		LEFT JOIN " . TB_PREF . "wh_locations fl ON rr.from_loc_id = fl.loc_id
		LEFT JOIN " . TB_PREF . "wh_locations tl ON rr.to_loc_id = tl.loc_id
		WHERE rr.route_id=" . (int)$route_id
		. " AND rr.rule_type='push'
		AND rr.active=1
		ORDER BY rr.sequence ASC";
	$result = db_query($sql, 'could not get push rules');
	$rules = array();
	while ($row = db_fetch($result)) {
		$rules[] = $row;
	}
	return $rules;
}

//----------------------------------------------------------------------
// Push Rule Execution
//----------------------------------------------------------------------

/**
 * Execute push rules for a route after stock arrives at a trigger location.
 *
 * When an operation completes at a location, this function checks if the
 * route has any push rules that should auto-create the next operation.
 *
 * @param int         $route_id        Route ID
 * @param int         $completed_op_id The operation that just completed
 * @param int|null    $trigger_loc_id  Location where stock has arrived
 * @param int|null    $source_doc_type Source document type
 * @param int|null    $source_doc_no   Source document number
 * @param array       $items           Array of items: [{stock_id, qty, batch_id, serial_id, unit_cost}]
 * @return array      Result with 'created_ops' (IDs of newly created operations)
 */
function execute_push_rules($route_id, $completed_op_id, $trigger_loc_id = null,
	$source_doc_type = null, $source_doc_no = null, $items = array())
{
	$created_ops = array();
	$push_rules = get_push_rules_for_route($route_id);

	// Load operation functions
	$ops_db_path = dirname(__FILE__) . '/warehouse_operations_db.inc';
	if (file_exists($ops_db_path)) {
		include_once($ops_db_path);
	}

	foreach ($push_rules as $rule) {
		// Check if this rule's trigger location matches where stock arrived
		if ($trigger_loc_id && $rule['from_loc_id'] && (int)$rule['from_loc_id'] !== (int)$trigger_loc_id) {
			continue; // This rule doesn't apply to this location
		}

		// Skip if trigger method is 'manual' (user must start manually)
		if ($rule['trigger_method'] === 'manual') {
			continue;
		}

		$scheduled_date = null;
		if ($rule['delay_days'] > 0) {
			$scheduled_date = date('Y-m-d H:i:s', strtotime('+' . (int)$rule['delay_days'] . ' days'));
		} else {
			$scheduled_date = date('Y-m-d H:i:s');
		}

		$new_status = ($rule['trigger_method'] === 'auto') ? 'ready' : 'draft';

		if (!function_exists('add_wh_operation')) {
			continue;
		}

		// Create the operation
		$new_op_id = add_wh_operation(
			$rule['operation_type'],
			$new_status,
			$source_doc_type,
			$source_doc_no,
			$completed_op_id,
			$rule['from_loc_id'],
			$rule['to_loc_id'],
			$scheduled_date,
			null,     // assigned_to
			5,        // priority
			$route_id,
			sprintf(_('Auto-created by push rule #%d from route #%d'), $rule['rule_id'], $route_id)
		);

		if ($new_op_id) {
			// Link to completed operation
			if (function_exists('link_wh_operations')) {
				link_wh_operations($completed_op_id, $new_op_id);
			}

			// Add operation lines for each item
			if (function_exists('add_wh_operation_line') && !empty($items)) {
				foreach ($items as $item) {
					add_wh_operation_line(
						$new_op_id,
						$item['stock_id'],
						isset($item['qty']) ? $item['qty'] : 0,
						0,
						$rule['from_loc_id'],
						$rule['to_loc_id'],
						isset($item['batch_id']) ? $item['batch_id'] : null,
						isset($item['serial_id']) ? $item['serial_id'] : null,
						null,
						isset($item['unit_cost']) ? $item['unit_cost'] : 0
					);
				}
			}

			$created_ops[] = $new_op_id;
		}
	}

	return $created_ops;
}

//----------------------------------------------------------------------
// Default Route Templates
//----------------------------------------------------------------------

/**
 * Get pre-built route templates that can be installed with one click.
 *
 * @return array Array of templates: [key => {name, type, description, rules:[]}]
 */
function get_route_templates() {
	return array(
		'inbound_1step' => array(
			'name'        => _('1-Step Inbound (Direct Receipt)'),
			'type'        => 'inbound',
			'description' => _('Goods received directly to stock bin. Simplest flow for low-volume warehouses.'),
			'rules'       => array(
				array('rule_type' => 'push', 'sequence' => 10, 'operation_type' => 'receipt', 'trigger_method' => 'auto'),
			),
		),
		'inbound_2step' => array(
			'name'        => _('2-Step Inbound (Receipt + Putaway)'),
			'type'        => 'inbound',
			'description' => _('Goods received to staging area, then put away to stock bins. Standard flow.'),
			'rules'       => array(
				array('rule_type' => 'push', 'sequence' => 10, 'operation_type' => 'receipt', 'trigger_method' => 'auto'),
				array('rule_type' => 'push', 'sequence' => 20, 'operation_type' => 'putaway', 'trigger_method' => 'auto'),
			),
		),
		'inbound_3step' => array(
			'name'        => _('3-Step Inbound (Receipt + QC + Putaway)'),
			'type'        => 'inbound',
			'description' => _('Goods received to staging, quality checked, then put away. Full control flow.'),
			'rules'       => array(
				array('rule_type' => 'push', 'sequence' => 10, 'operation_type' => 'receipt',       'trigger_method' => 'auto'),
				array('rule_type' => 'push', 'sequence' => 20, 'operation_type' => 'quality_check', 'trigger_method' => 'auto'),
				array('rule_type' => 'push', 'sequence' => 30, 'operation_type' => 'putaway',       'trigger_method' => 'auto'),
			),
		),
		'outbound_1step' => array(
			'name'        => _('1-Step Outbound (Direct Ship)'),
			'type'        => 'outbound',
			'description' => _('Pick and ship in one step. For small warehouses or pre-packed items.'),
			'rules'       => array(
				array('rule_type' => 'push', 'sequence' => 10, 'operation_type' => 'ship', 'trigger_method' => 'auto'),
			),
		),
		'outbound_2step' => array(
			'name'        => _('2-Step Outbound (Pick + Ship)'),
			'type'        => 'outbound',
			'description' => _('Goods picked from bins, then shipped from dock. Standard outbound flow.'),
			'rules'       => array(
				array('rule_type' => 'push', 'sequence' => 10, 'operation_type' => 'pick', 'trigger_method' => 'auto'),
				array('rule_type' => 'push', 'sequence' => 20, 'operation_type' => 'ship', 'trigger_method' => 'auto'),
			),
		),
		'outbound_3step' => array(
			'name'        => _('3-Step Outbound (Pick + Pack + Ship)'),
			'type'        => 'outbound',
			'description' => _('Full outbound flow: pick from bins, pack at packing station, ship from dock.'),
			'rules'       => array(
				array('rule_type' => 'push', 'sequence' => 10, 'operation_type' => 'pick', 'trigger_method' => 'auto'),
				array('rule_type' => 'push', 'sequence' => 20, 'operation_type' => 'pack', 'trigger_method' => 'auto'),
				array('rule_type' => 'push', 'sequence' => 30, 'operation_type' => 'ship', 'trigger_method' => 'auto'),
			),
		),
		'crossdock' => array(
			'name'        => _('Cross-Dock (Receipt to Ship)'),
			'type'        => 'crossdock',
			'description' => _('Goods received and immediately shipped without storage. For pre-allocated orders.'),
			'rules'       => array(
				array('rule_type' => 'push', 'sequence' => 10, 'operation_type' => 'receipt', 'trigger_method' => 'auto'),
				array('rule_type' => 'push', 'sequence' => 20, 'operation_type' => 'ship',    'trigger_method' => 'auto'),
			),
		),
		'internal_transfer' => array(
			'name'        => _('Internal Transfer'),
			'type'        => 'internal',
			'description' => _('Move stock between locations within the same warehouse.'),
			'rules'       => array(
				array('rule_type' => 'push', 'sequence' => 10, 'operation_type' => 'transfer', 'trigger_method' => 'manual'),
			),
		),
	);
}

/**
 * Install a route template for a specific warehouse.
 *
 * @param string      $template_key       Template key from get_route_templates()
 * @param string|null $warehouse_loc_code  Warehouse code (null for global)
 * @param bool        $set_as_default      Set as default route for this type+warehouse
 * @return int|false   Created route_id or false on error
 */
function install_route_template($template_key, $warehouse_loc_code = null, $set_as_default = false) {
	$templates = get_route_templates();
	if (!isset($templates[$template_key])) {
		return false;
	}

	$template = $templates[$template_key];

		if (!begin_transaction())
		return false;
	$route_id = add_route(
		$template['name'],
		$template['type'],
		$warehouse_loc_code,
		$set_as_default,
		10,
		true,
		$template['description']
	);

	if (!$route_id) {
		cancel_transaction();
		return false;
	}

	foreach ($template['rules'] as $rule_def) {
		if (!add_route_rule(
			$route_id,
			$rule_def['rule_type'],
			$rule_def['sequence'],
			null, // from_loc_id — user configures via UI
			null, // to_loc_id — user configures via UI
			$rule_def['operation_type'],
						$rule_def['trigger_method'],
			0,    // delay_days
			true
		)) {
			cancel_transaction();
			return false;
		}
	}

	if (!commit_transaction()) {
		cancel_transaction();
		return false;
	}

	return $route_id;
}

/**
 * Get routes formatted for combo_input dropdown selector.
 *
 * @param string|null $route_type Filter by type
 * @return string SQL query for combo_input
 */
function get_routes_combo_sql($route_type = null) {
	$sql = "SELECT route_id, CONCAT(route_name, ' [', route_type, ']') AS display_name, "
		. "CASE WHEN active=0 THEN 1 ELSE 0 END AS inactive "
		. "FROM " . TB_PREF . "wh_routes WHERE 1=1";
	if ($route_type) {
		$sql .= " AND route_type=" . db_escape($route_type);
	}
	$sql .= " ORDER BY sequence ASC, route_name ASC";
	return $sql;
}

/**
 * Choice query for the from and to locations of a route rule (combo_input source): the active locations of the
 * route's warehouse, and none for a global route.
 *
 * @param string|null $warehouse_loc_code Route warehouse, or empty
 * @return string SELECT of loc_id, display_name and inactive, by location path
 */
function get_route_location_choice_sql($warehouse_loc_code)
{
	return "SELECT wl.loc_id, CONCAT(wl.loc_code, ' - ', wl.loc_name) AS display_name, 0 AS inactive
			FROM " . TB_PREF . "wh_locations wl
			WHERE wl.warehouse_loc_code = " . db_escape((string)$warehouse_loc_code) . " AND wl.is_active = 1
			ORDER BY wl.location_path";
}
