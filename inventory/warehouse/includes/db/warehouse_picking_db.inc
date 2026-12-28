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
 * Warehouse Picking Operations — Wave/Pick CRUD, pick generation, path optimization.
 *
 * Tables: 0_wh_picking_waves, 0_wh_operations (op_type='pick'), 0_wh_operation_lines
 *
 * Picking methods:
 *   - single:  Pick one order at a time
 *   - batch:   Combine multiple orders into one trip
 *   - wave:    Group by zone/aisle, consolidate at packing
 *   - cluster: Pick multiple orders simultaneously, sort during pick
 *
 * Wave lifecycle: draft → released (pick ops generated) → in_progress → done → cancelled
 *
 * @package NotrinosERP
 * @subpackage Inventory/Warehouse
 */

include_once(dirname(__FILE__) . '/warehouse_operations_db.inc');
include_once(dirname(dirname(__FILE__)) . '/removal_engine.inc');

// =====================================================================
// Wave status/type helpers
// =====================================================================

/**
 * Get valid wave statuses.
 *
 * @return array Associative array of status_code => display_label.
 */
function get_wave_statuses() {
	return array(
		'draft'       => _('Draft'),
		'released'    => _('Released'),
		'in_progress' => _('In Progress'),
		'done'        => _('Done'),
		'cancelled'   => _('Cancelled'),
	);
}

/**
 * Get CSS color for a wave status.
 *
 * @param string $status Status code.
 * @return string CSS color hex code.
 */
function get_wave_status_color($status) {
	$colors = array(
		'draft'       => '#6c757d',
		'released'    => '#007bff',
		'in_progress' => '#ffc107',
		'done'        => '#28a745',
		'cancelled'   => '#dc3545',
	);
	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Render a colored wave status badge.
 *
 * @param string $status Status code.
 * @return string HTML span with background color.
 */
function wave_status_badge($status) {
	$statuses = get_wave_statuses();
	$label = isset($statuses[$status]) ? $statuses[$status] : $status;
	$color = get_wave_status_color($status);
	return '<span style="background:' . $color . ';color:#fff;padding:2px 8px;border-radius:10px;font-size:11px;">'
		. htmlspecialchars($label) . '</span>';
}

/**
 * Get valid wave types.
 *
 * @return array Associative array of type_code => display_label.
 */
function get_wave_types() {
	return array(
		'standard'  => _('Standard'),
		'rush'      => _('Rush'),
		'backorder' => _('Backorder'),
	);
}

/**
 * Get CSS color for a wave type.
 *
 * @param string $type Type code.
 * @return string CSS color hex code.
 */
function get_wave_type_color($type) {
	$colors = array(
		'standard'  => '#007bff',
		'rush'      => '#dc3545',
		'backorder' => '#fd7e14',
	);
	return isset($colors[$type]) ? $colors[$type] : '#6c757d';
}

/**
 * Get valid picking methods.
 *
 * @return array Associative array of method_code => display_label.
 */
function get_picking_methods() {
	return array(
		'single'  => _('Single Order'),
		'batch'   => _('Batch Pick'),
		'wave'    => _('Wave Pick'),
		'cluster' => _('Cluster Pick'),
	);
}

// =====================================================================
// CRUD: Picking Waves
// =====================================================================

/**
 * Create a new picking wave.
 *
 * @param string $wave_name          Wave display name.
 * @param string $warehouse_loc_code Warehouse location code.
 * @param string $picking_method     Picking method (single/batch/wave/cluster).
 * @param string $wave_type          Wave type (standard/rush/backorder).
 * @param int|null $assigned_to      Assigned worker user ID.
 * @param string $memo               Notes.
 * @return int The inserted wave_id.
 */
function add_picking_wave($wave_name, $warehouse_loc_code, $picking_method = 'single',
	$wave_type = 'standard', $assigned_to = null, $memo = '')
{
	$sql = "INSERT INTO " . TB_PREF . "wh_picking_waves (
		wave_name, warehouse_loc_code, picking_method, wave_type,
		status, assigned_to, memo
	) VALUES (
		" . db_escape($wave_name) . ",
		" . db_escape($warehouse_loc_code) . ",
		" . db_escape($picking_method) . ",
		" . db_escape($wave_type) . ",
		'draft',
		" . ($assigned_to ? (int)$assigned_to : 'NULL') . ",
		" . db_escape($memo) . "
	)";
		// The native birth writes no metadata: the stored default must stay NULL.
	return warehouse_config_dimension_write('wh_picking_waves', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'could not add picking wave') ? db_insert_id() : false;
	});
}

/**
 * Update an existing picking wave.
 *
 * @param int    $wave_id            Wave ID.
 * @param string $wave_name          Wave display name.
 * @param string $warehouse_loc_code Warehouse location code.
 * @param string $picking_method     Picking method.
 * @param string $wave_type          Wave type.
 * @param int|null $assigned_to      Assigned worker user ID.
 * @param string $memo               Notes.
 */
function update_picking_wave($wave_id, $wave_name, $warehouse_loc_code, $picking_method,
	$wave_type, $assigned_to = null, $memo = '')
{
	$sql = "UPDATE " . TB_PREF . "wh_picking_waves SET "
		. "wave_name=" . db_escape($wave_name) . ", "
		. "warehouse_loc_code=" . db_escape($warehouse_loc_code) . ", "
		. "picking_method=" . db_escape($picking_method) . ", "
		. "wave_type=" . db_escape($wave_type) . ", "
		. "assigned_to=" . ($assigned_to ? (int)$assigned_to : 'NULL') . ", "
		. "memo=" . db_escape($memo)
		. " WHERE wave_id=" . (int)$wave_id;
		return warehouse_config_dimension_write('wh_picking_waves', (int)$wave_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update picking wave') ? true : false;
	}) ? true : false;
}

/**
 * Get a single picking wave by ID.
 *
 * @param int $wave_id Wave ID.
 * @return array|false The wave row or false.
 */
function get_picking_wave($wave_id) {
	$sql = "SELECT pw.*, l.location_name AS warehouse_name "
		. "FROM " . TB_PREF . "wh_picking_waves pw "
		. "LEFT JOIN " . TB_PREF . "locations l ON pw.warehouse_loc_code = l.loc_code "
		. "WHERE pw.wave_id=" . (int)$wave_id;
	$result = db_query($sql, 'could not get picking wave');
	return db_fetch($result);
}

/**
 * Get picking waves with optional filters.
 *
 * @param array $filters Associative filter array: 'status', 'warehouse_loc_code',
 *                       'picking_method', 'wave_type', 'show_inactive'.
 * @param int   $limit  Max rows.
 * @param int   $offset Offset.
 * @return resource DB result.
 */
function get_picking_waves($filters = array(), $limit = 50, $offset = 0) {
	$where = array("1=1");

	if (!empty($filters['status'])) {
		if (is_array($filters['status'])) {
			$escaped = array_map('db_escape', $filters['status']);
			$where[] = "pw.status IN (" . implode(',', $escaped) . ")";
		} else {
			$where[] = "pw.status=" . db_escape($filters['status']);
		}
	}

	if (!empty($filters['warehouse_loc_code']))
		$where[] = "pw.warehouse_loc_code=" . db_escape($filters['warehouse_loc_code']);

	if (!empty($filters['picking_method']))
		$where[] = "pw.picking_method=" . db_escape($filters['picking_method']);

	if (!empty($filters['wave_type']))
		$where[] = "pw.wave_type=" . db_escape($filters['wave_type']);

	if (empty($filters['show_inactive']))
		$where[] = "pw.status NOT IN ('cancelled')";

	$sql = "SELECT pw.*, l.location_name AS warehouse_name "
		. "FROM " . TB_PREF . "wh_picking_waves pw "
		. "LEFT JOIN " . TB_PREF . "locations l ON pw.warehouse_loc_code = l.loc_code "
		. "WHERE " . implode(' AND ', $where)
		. " ORDER BY FIELD(pw.status, 'in_progress', 'released', 'draft', 'done', 'cancelled'), pw.created_date DESC";

	if ($limit > 0)
		$sql .= " LIMIT " . (int)$offset . ", " . (int)$limit;

	return db_query($sql, 'could not get picking waves');
}

/**
 * Count picking waves matching filters.
 *
 * @param array $filters Same filter keys as get_picking_waves().
 * @return int Count.
 */
function count_picking_waves($filters = array()) {
	$where = array("1=1");

	if (!empty($filters['status'])) {
		if (is_array($filters['status'])) {
			$escaped = array_map('db_escape', $filters['status']);
			$where[] = "status IN (" . implode(',', $escaped) . ")";
		} else {
			$where[] = "status=" . db_escape($filters['status']);
		}
	}
	if (!empty($filters['warehouse_loc_code']))
		$where[] = "warehouse_loc_code=" . db_escape($filters['warehouse_loc_code']);
	if (empty($filters['show_inactive']))
		$where[] = "status NOT IN ('cancelled')";

	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "wh_picking_waves WHERE " . implode(' AND ', $where);
	$result = db_query($sql, 'could not count picking waves');
	$row = db_fetch_row($result);
	return (int)$row[0];
}

/**
 * Check whether a picking wave can be deleted.
 *
 * Can only delete draft waves that have no pick operations.
 *
 * @param int $wave_id Wave ID.
 * @return bool|string True if deletable, or error reason string.
 */
function can_delete_picking_wave($wave_id) {
	$wave = get_picking_wave($wave_id);
	if (!$wave)
		return _('Wave not found.');

	if ($wave['status'] !== 'draft')
		return _('Only draft waves can be deleted.');

	// Check for linked pick operations
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "wh_operations WHERE wave_id=" . (int)$wave_id;
	$result = db_query($sql, 'could not check wave operations');
	$row = db_fetch_row($result);
	if ((int)$row[0] > 0)
		return _('Cannot delete — this wave has pick operations. Cancel the wave instead.');

	return true;
}

/**
 * Delete a picking wave. Only draft waves with no operations can be deleted.
 *
 * @param int $wave_id Wave ID.
 * @return bool True on success.
 */
function delete_picking_wave($wave_id) {
	$check = can_delete_picking_wave($wave_id);
	if ($check !== true)
		return false;

	$sql = "DELETE FROM " . TB_PREF . "wh_picking_waves WHERE wave_id=" . (int)$wave_id;
		// Refused while the wave retains a Dimension reference (closed/orphan included).
	return warehouse_config_dimension_write('wh_picking_waves', (int)$wave_id, array(), function() use ($sql) {
		return db_query($sql, 'could not delete picking wave') ? true : false;
	}, true) ? true : false;
}

// =====================================================================
// Wave lifecycle actions
// =====================================================================

/**
 * Release a wave: generate pick operations from pending delivery orders.
 *
 * For each delivery order line that needs picking, applies the removal engine
 * to determine source bins, creates pick operations with path-optimized lines.
 *
 * @param int $wave_id Wave ID.
 * @return array Result with 'success', 'message', 'operations_created', 'lines_created'.
 */
function release_picking_wave($wave_id) {
	if (!begin_transaction())
		return array('success' => false, 'message' => _('Could not start wave release.'));
	// Competing methods at a warehouse share this scheduling lock before reading pending work.
	$wave = db_fetch(db_query("SELECT pw.* FROM ".TB_PREF."wh_picking_waves pw
		JOIN ".TB_PREF."locations w ON w.loc_code=pw.warehouse_loc_code
		WHERE pw.wave_id=".(int)$wave_id." AND w.wh_enabled=1 AND w.inactive=0 FOR UPDATE",
		'could not lock picking warehouse'));
	if (!$wave || $wave['status'] !== 'draft') {
		cancel_transaction();
		return array('success' => false, 'message' => _('Only draft waves at active warehouses can be released.'));
	}
	$warehouse_loc_code = $wave['warehouse_loc_code'];
	$deliveries = get_pending_deliveries_for_picking($warehouse_loc_code, true);
	if (empty($deliveries)) {
		cancel_transaction();
		return array('success' => false, 'message' => _('No pending deliveries found for picking at this warehouse.'));
	}

	// Account for open scheduled quantities without posting another inventory movement.
	$scheduled = array();
	$rows = db_query("SELECT l.* FROM ".TB_PREF."wh_operation_lines l
		JOIN ".TB_PREF."wh_operations o ON o.op_id=l.op_id
		JOIN ".TB_PREF."wh_locations b ON b.loc_id=l.from_loc_id
		WHERE o.op_type='pick' AND o.wave_id IS NOT NULL AND o.op_status IN ('draft','ready','in_progress')
		AND b.warehouse_loc_code=".db_escape($warehouse_loc_code)." FOR UPDATE", 'could not read scheduled picks');
	while ($row = db_fetch($rows)) {
		$key = serialize(array($row['stock_id'], (int)$row['from_loc_id'], (int)$row['batch_id'], (int)$row['serial_id']));
		$scheduled[$key] = ($scheduled[$key] ?? 0) + max(0, $row['qty_planned'] - $row['qty_done']);
	}
	$operations_created = 0;
	$total_lines = 0;
	$total_orders = 0;
	require_once $GLOBALS['path_to_root'].'/inventory/includes/db/serial_batch_db.inc';
	$all_pick_lines = array();

	foreach ($deliveries as $delivery) {
		$order_lines = get_delivery_lines_for_picking($delivery['trans_no']);
		if (empty($order_lines))
			continue;

		$planned = $scheduled;
		$lines = array();
		foreach ($order_lines as $line) {
			$stock_id = $line['stock_id'];
			$remaining = (float)$line['quantity'];
			// Ask for the full ordered bin list so a prior allocation can be skipped.
			foreach (execute_removal($stock_id, $warehouse_loc_code, PHP_FLOAT_MAX) as $alloc) {
				$key = serialize(array($stock_id, (int)$alloc['bin_loc_id'], (int)$alloc['batch_id'], (int)$alloc['serial_id']));
				$used = $planned[$key] ?? 0;
				$qty = min($remaining, round($alloc['qty_available'] - $used, 4));
				if ($qty <= 0)
					continue;
				if (!tracking_can_release($stock_id, $alloc['serial_id'], $alloc['batch_id']))
					continue;
				$planned[$key] = $used + $qty;
				$alloc['qty_to_pick'] = $qty;
				$alloc['delivery_no'] = $delivery['trans_no'];
				$alloc['from_bin_id'] = $alloc['bin_loc_id'];
				$lines[] = $alloc;
				$remaining = round($remaining - $qty, 4);
				if ($remaining <= 0)
					break;
			}
			if ($remaining > 0)
				continue 2; // Never claim a delivery after only scheduling part of it.
		}
		$scheduled = $planned;
		$total_orders++;
		$all_pick_lines = array_merge($all_pick_lines, $lines);
	}

	if (empty($all_pick_lines)) {
		cancel_transaction();
		return array('success' => false, 'message' => _('No items to pick — no bin stock available for the pending deliveries.'));
	}

	// Sort all pick lines by pick_sequence for walking path optimization
	usort($all_pick_lines, function($a, $b) {
		$seq_a = $a['pick_sequence'] !== null ? $a['pick_sequence'] : 999999;
		$seq_b = $b['pick_sequence'] !== null ? $b['pick_sequence'] : 999999;
		if ($seq_a === $seq_b)
			return strcmp($a['bin_code'], $b['bin_code']);
		return $seq_a - $seq_b;
	});

	// Keep the wave's combined pick list, but retain the delivery on every operation.
	$grouped = array();
	foreach ($all_pick_lines as $pl) {
		$grouped[$pl['delivery_no']][] = $pl;
	}

	foreach ($grouped as $delivery_no => $lines) {
		$op_id = add_wh_operation(
			'pick', 'ready', ST_CUSTDELIVERY, $delivery_no,
			null, null, null, null, $wave['assigned_to'],
			($wave['wave_type'] === 'rush' ? 1 : 5), null,
			sprintf(_('Wave #%d — Pick for DN #%d'), $wave_id, $delivery_no)
		);

		// Link operation to wave
		update_operation_wave($op_id, $wave_id);

		foreach ($lines as $pl) {
			add_wh_operation_line(
				$op_id, $pl['stock_id'], $pl['qty_to_pick'], 0,
				$pl['from_bin_id'], null, $pl['batch_id'], $pl['serial_id']
			);
			$total_lines++;
		}

		$operations_created++;
	}

	// Update wave status and counts
	$sql = "UPDATE " . TB_PREF . "wh_picking_waves SET "
		. "status='released', "
		. "released_date=NOW(), "
		. "total_orders=" . (int)$total_orders . ", "
		. "total_lines=" . (int)$total_lines
		. " WHERE wave_id=" . (int)$wave_id;
		// A refusal has already rolled back the whole release (operations and lines included).
	if (!warehouse_config_dimension_write('wh_picking_waves', (int)$wave_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update wave to released') ? true : false;
	})) {
		cancel_transaction();
		return array('success' => false, 'message' => _('The wave could not be released: its retained tracking metadata could not be certified.'));
	}

	if (!commit_transaction()) {
		cancel_transaction();
		return array('success' => false, 'message' => _('Could not save wave release.'));
	}

	return array(
		'success' => true,
		'message' => sprintf(
			_('Wave released: %d pick operation(s) created with %d line(s) across %d order(s).'),
			$operations_created, $total_lines, $total_orders
		),
		'operations_created' => $operations_created,
		'lines_created' => $total_lines,
	);
}

/**
 * Quantity of a wave that is planned but not picked yet.
 *
 * @param int  $wave_id Wave ID.
 * @param bool $lock    Lock the lines until the transaction ends.
 * @return array ['open' => quantity, 'lines' => number of short lines, 'picked' => quantity].
 */
function get_wave_open_quantity($wave_id, $lock = false) {
	$sql = "SELECT ol.qty_planned, ol.qty_done FROM " . TB_PREF . "wh_operation_lines ol "
		. "INNER JOIN " . TB_PREF . "wh_operations op ON ol.op_id = op.op_id "
		. "WHERE op.wave_id=" . (int)$wave_id . " AND op.op_status <> 'cancelled' ORDER BY ol.line_id"
		. ($lock ? " FOR UPDATE" : "");
	$result = db_query($sql, 'could not get open pick quantity');
	$totals = array('open' => 0.0, 'lines' => 0, 'picked' => 0.0);
	while ($row = db_fetch($result)) {
		$open = max(0, round($row['qty_planned'] - $row['qty_done'], 4));
		$totals['open'] += $open;
		$totals['lines'] += $open > 0 ? 1 : 0;
		$totals['picked'] += (float)$row['qty_done'];
	}
	return $totals;
}

/**
 * Complete a wave with the quantities that were picked. Nothing is filled in.
 *
 * A wave with open quantities is only completed when the caller accepts the shortage and something was picked.
 *
 * @param int  $wave_id      Wave ID.
 * @param bool $accept_short Finish although some quantities were not picked.
 * @return bool True on success.
 */
function complete_picking_wave($wave_id, $accept_short = false) {
	$wave = get_picking_wave($wave_id);
	if (!$wave)
		return false;

	if (!in_array($wave['status'], array('released', 'in_progress')))
		return false;

	begin_transaction();

	$quantity = get_wave_open_quantity($wave_id, true);
	if ($quantity['open'] > 0 && (!$accept_short || $quantity['picked'] <= 0)) {
		cancel_transaction();
		return false;
	}

	// Close all pick operations of this wave
	$sql = "SELECT op_id FROM " . TB_PREF . "wh_operations "
		. "WHERE wave_id=" . (int)$wave_id . " AND op_status <> 'cancelled' AND op_status <> 'done'";
	$result = db_query($sql, 'could not get wave operations');
	while ($row = db_fetch($result)) {
		update_wh_operation_status($row['op_id'], 'done');
	}

	// Update wave status
	$sql = "UPDATE " . TB_PREF . "wh_picking_waves SET "
		. "status='done', completed_date=NOW() "
		. "WHERE wave_id=" . (int)$wave_id;
		if (!warehouse_config_dimension_write('wh_picking_waves', (int)$wave_id, array(), function() use ($sql) {
		return db_query($sql, 'could not complete wave') ? true : false;
	})) {
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return true;
}

/**
 * Cancel a wave: cancel all pick operations and mark wave as cancelled.
 *
 * @param int $wave_id Wave ID.
 * @return bool True on success.
 */
function cancel_picking_wave($wave_id) {
	$wave = get_picking_wave($wave_id);
	if (!$wave)
		return false;

	if ($wave['status'] === 'done' || $wave['status'] === 'cancelled')
		return false;

	begin_transaction();

	// Cancel all non-completed operations in this wave
	$sql = "SELECT op_id FROM " . TB_PREF . "wh_operations "
		. "WHERE wave_id=" . (int)$wave_id . " AND op_status <> 'done' AND op_status <> 'cancelled'";
	$result = db_query($sql, 'could not get wave operations');
	while ($row = db_fetch($result)) {
		cancel_wh_operation($row['op_id']);
	}

	$sql = "UPDATE " . TB_PREF . "wh_picking_waves SET status='cancelled' "
		. "WHERE wave_id=" . (int)$wave_id;
		if (!warehouse_config_dimension_write('wh_picking_waves', (int)$wave_id, array(), function() use ($sql) {
		return db_query($sql, 'could not cancel wave') ? true : false;
	})) {
		cancel_transaction();
		return false;
	}

	commit_transaction();
	return true;
}

/**
 * Start a wave: transition from released to in_progress.
 *
 * @param int $wave_id Wave ID.
 * @return bool True on success.
 */
function start_picking_wave($wave_id) {
	$wave = get_picking_wave($wave_id);
	if (!$wave || $wave['status'] !== 'released')
		return false;

		if (!begin_transaction())
		return false;
	$sql = "UPDATE " . TB_PREF . "wh_picking_waves SET status='in_progress' "
		. "WHERE wave_id=" . (int)$wave_id;
	if (!warehouse_config_dimension_write('wh_picking_waves', (int)$wave_id, array(), function() use ($sql) {
		return db_query($sql, 'could not start wave') ? true : false;
	})) {
		cancel_transaction();
		return false;
	}


	// Start all ready operations in this wave
	$sql = "SELECT op_id FROM " . TB_PREF . "wh_operations "
		. "WHERE wave_id=" . (int)$wave_id . " AND op_status='ready'";
	$result = db_query($sql, 'could not get wave operations');
	while ($row = db_fetch($result)) {
				update_wh_operation_status($row['op_id'], 'in_progress');
	}

	if (!commit_transaction()) {
		cancel_transaction();
		return false;
	}

	return true;
}

// =====================================================================
// Operation-wave linking helper
// =====================================================================

/**
 * Link an operation to a wave by setting wave_id on the operation.
 *
 * @param int $op_id   Operation ID.
 * @param int $wave_id Wave ID.
 */
function update_operation_wave($op_id, $wave_id) {
	$sql = "UPDATE " . TB_PREF . "wh_operations SET wave_id=" . (int)$wave_id
		. " WHERE op_id=" . (int)$op_id;
		warehouse_config_dimension_guard('wh_operations', (int)$op_id, array(), function() use ($sql) {
		return db_query($sql, 'could not set wave_id on operation') ? true : false;
	});
}

// =====================================================================
// Delivery queries for picking
// =====================================================================

/**
 * Get pending delivery orders that need picking at a warehouse.
 *
 * A delivery is "pending picking" if it has been created (type 13 = ST_CUSTDELIVERY)
 * and no completed pick operation exists for it yet.
 *
 * @param string $warehouse_loc_code Warehouse location code.
 * @return array Array of delivery rows.
 */
function get_pending_deliveries_for_picking($warehouse_loc_code, $lock = false) {
	$sql = "SELECT dt.trans_no, dt.reference, dt.tran_date, dt.debtor_no, dt.branch_code, "
		. "d.name AS customer_name "
		. "FROM " . TB_PREF . "debtor_trans dt "
		. "INNER JOIN " . TB_PREF . "debtors_master d ON dt.debtor_no = d.debtor_no "
		. "WHERE dt.type = " . ST_CUSTDELIVERY
		. " AND EXISTS (SELECT 1 FROM ".TB_PREF."stock_moves m WHERE m.type=dt.type AND m.trans_no=dt.trans_no"
		. " AND m.qty<0 AND m.loc_code=".db_escape($warehouse_loc_code).")"
		. " AND NOT EXISTS (SELECT 1 FROM ".TB_PREF."stock_moves m WHERE m.type=dt.type AND m.trans_no=dt.trans_no"
		. " AND m.qty<0 AND m.loc_code<>".db_escape($warehouse_loc_code).")"
		. " AND NOT EXISTS (SELECT 1 FROM ".TB_PREF."wh_operations o WHERE o.source_doc_type=dt.type"
		. " AND o.source_doc_no=dt.trans_no AND ((o.op_type='pick' AND o.op_status<>'cancelled')"
		. " OR (o.op_type='ship' AND o.op_status='done')))"
		. " ORDER BY dt.tran_date ASC, dt.trans_no ASC".($lock ? " FOR UPDATE" : "");
	$result = db_query($sql, 'could not get pending deliveries');
	$rows = array();
	while ($row = db_fetch($result))
		$rows[] = $row;
	return $rows;
}

/**
 * Get line items for a delivery order that need picking.
 *
 * @param int $delivery_no Delivery (dispatch) number.
 * @return array Array of line item rows.
 */
function get_delivery_lines_for_picking($delivery_no) {
	$sql = "SELECT dtd.id, dtd.stock_id, dtd.quantity, dtd.unit_price, "
		. "sm.description AS item_description, sm.units, sm.track_by "
		. "FROM " . TB_PREF . "debtor_trans_details dtd "
		. "INNER JOIN " . TB_PREF . "stock_master sm ON dtd.stock_id = sm.stock_id "
		. "WHERE dtd.debtor_trans_no = " . (int)$delivery_no
		. " AND dtd.debtor_trans_type = " . ST_CUSTDELIVERY
		. " AND dtd.quantity > 0 "
		. " AND sm.mb_flag <> 'D'"
		. " ORDER BY dtd.id";
	$result = db_query($sql, 'could not get delivery lines for picking');
	$rows = array();
	while ($row = db_fetch($result))
		$rows[] = $row;
	return $rows;
}

// =====================================================================
// Wave pick operations queries
// =====================================================================

/**
 * Get pick operations belonging to a wave.
 *
 * @param int $wave_id Wave ID.
 * @return resource DB result.
 */
function get_wave_pick_operations($wave_id) {
	$sql = "SELECT op.*, "
		. "fl.loc_name AS from_loc_name, "
		. "tl.loc_name AS to_loc_name "
		. "FROM " . TB_PREF . "wh_operations op "
		. "LEFT JOIN " . TB_PREF . "wh_locations fl ON op.from_loc_id = fl.loc_id "
		. "LEFT JOIN " . TB_PREF . "wh_locations tl ON op.to_loc_id = tl.loc_id "
		. "WHERE op.wave_id=" . (int)$wave_id
		. " ORDER BY op.op_id ASC";
	return db_query($sql, 'could not get wave pick operations');
}

/**
 * Get wave progress: count operations by status, and the picked share of the planned quantity.
 *
 * @param int $wave_id Wave ID.
 * @return array ['total', 'done', 'in_progress', 'ready', 'cancelled', 'pct_complete'].
 */
function get_wave_progress($wave_id) {
	$sql = "SELECT "
		. "COUNT(*) AS total, "
		. "SUM(CASE WHEN op_status='done' THEN 1 ELSE 0 END) AS done, "
		. "SUM(CASE WHEN op_status='in_progress' THEN 1 ELSE 0 END) AS in_progress, "
		. "SUM(CASE WHEN op_status='ready' THEN 1 ELSE 0 END) AS ready, "
		. "SUM(CASE WHEN op_status='cancelled' THEN 1 ELSE 0 END) AS cancelled "
		. "FROM " . TB_PREF . "wh_operations "
		. "WHERE wave_id=" . (int)$wave_id;
	$result = db_query($sql, 'could not get wave progress');
	$row = db_fetch($result);
	if (!$row)
		return array('total' => 0, 'done' => 0, 'in_progress' => 0, 'ready' => 0, 'cancelled' => 0, 'pct_complete' => 0);

	$quantities = get_wave_lines_progress($wave_id);

	return array(
		'total' => (int)$row['total'],
		'done' => (int)$row['done'],
		'in_progress' => (int)$row['in_progress'],
		'ready' => (int)$row['ready'],
		'cancelled' => (int)$row['cancelled'],
		'pct_complete' => $quantities['pct_lines_complete'],
	);
}

/**
 * Get line-level pick progress for a wave (sum of all pick operation lines).
 *
 * @param int $wave_id Wave ID.
 * @return array ['total_planned', 'total_done', 'pct_lines_complete'].
 */
function get_wave_lines_progress($wave_id) {
	$sql = "SELECT "
		. "COALESCE(SUM(ol.qty_planned), 0) AS total_planned, "
		. "COALESCE(SUM(ol.qty_done), 0) AS total_done "
		. "FROM " . TB_PREF . "wh_operation_lines ol "
		. "INNER JOIN " . TB_PREF . "wh_operations op ON ol.op_id = op.op_id "
		. "WHERE op.wave_id=" . (int)$wave_id
		. " AND op.op_status <> 'cancelled'";
	$result = db_query($sql, 'could not get wave lines progress');
	$row = db_fetch($result);
	$planned = (float)$row['total_planned'];
	$done = (float)$row['total_done'];
	// Only a wave without any open quantity is complete.
	$pct = $planned > 0 ? floor(round(($done / $planned) * 100, 4)) : 0;

	return array(
		'total_planned' => $planned,
		'total_done' => $done,
		'pct_lines_complete' => $pct,
	);
}

// =====================================================================
// Pick list generation (path-optimized)
// =====================================================================

/**
 * Generate a consolidated, path-optimized pick list for a wave.
 *
 * Returns all pick operation lines, sorted by pick_sequence for efficient
 * warehouse walking. Includes bin location, item, quantity, order reference,
 * and batch/serial info.
 *
 * @param int $wave_id Wave ID.
 * @return array Array of pick list line arrays, sorted by pick_sequence.
 */
function generate_pick_list($wave_id) {
	$sql = "SELECT ol.line_id, ol.op_id, ol.stock_id, ol.qty_planned, ol.qty_done, "
		. "ol.from_loc_id, ol.to_loc_id, ol.batch_id, ol.serial_id, "
		. "sm.description AS item_description, sm.units, "
		. "wl.loc_code AS bin_code, wl.loc_name AS bin_name, wl.pick_sequence, "
		. "wl.zone_type, wl.location_path, "
		. "op.source_doc_no AS delivery_no, op.op_status, op.memo, "
		. "sn.serial_no, sb.batch_no, sb.expiry_date AS batch_expiry "
		. "FROM " . TB_PREF . "wh_operation_lines ol "
		. "INNER JOIN " . TB_PREF . "wh_operations op ON ol.op_id = op.op_id "
		. "INNER JOIN " . TB_PREF . "stock_master sm ON ol.stock_id = sm.stock_id "
		. "LEFT JOIN " . TB_PREF . "wh_locations wl ON ol.from_loc_id = wl.loc_id "
		. "LEFT JOIN " . TB_PREF . "serial_numbers sn ON ol.serial_id = sn.id "
		. "LEFT JOIN " . TB_PREF . "stock_batches sb ON ol.batch_id = sb.id "
		. "WHERE op.wave_id=" . (int)$wave_id
		. " AND op.op_status <> 'cancelled'"
		. " ORDER BY COALESCE(wl.pick_sequence, 999999) ASC, wl.loc_code ASC, ol.stock_id ASC, ol.line_id ASC";
	$result = db_query($sql, 'could not generate pick list');
	$lines = array();
	while ($row = db_fetch($result))
		$lines[] = $row;
	return $lines;
}

// =====================================================================
// Short-pick handling
// =====================================================================

/**
 * Record a pick: the quantity taken now is added to what was picked on the line before.
 *
 * When less than the open quantity is taken this is a "short pick". The line stays open and the result names the
 * shortfall and other bins with stock. The pick operation is done once all its lines are fully picked.
 *
 * @param int        $line_id       Operation line ID.
 * @param float      $qty_picked    Quantity picked now.
 * @param float|null $picked_before Picked quantity the operator saw, to refuse a repeated or outdated form.
 * @return array Result: ['success', 'message', 'qty_picked', 'shortfall', 'alternate_bins'].
 */
function confirm_pick_line($line_id, $qty_picked, $picked_before = null) {
	require_once $GLOBALS['path_to_root'].'/inventory/includes/db/serial_batch_db.inc';
	if (!begin_transaction())
		return array('success' => false, 'message' => _('Could not start picking.'));
	$sql = "SELECT ol.*, op.wave_id, op.source_doc_no, op.op_type, op.op_status, "
		. "wl.warehouse_loc_code, wl.loc_code AS bin_code "
		. "FROM " . TB_PREF . "wh_operation_lines ol "
		. "INNER JOIN " . TB_PREF . "wh_operations op ON ol.op_id = op.op_id "
		. "LEFT JOIN " . TB_PREF . "wh_locations wl ON ol.from_loc_id = wl.loc_id "
		. "WHERE ol.line_id=" . (int)$line_id . " FOR UPDATE";
	$result = db_query($sql, 'could not get pick line');
	$line = db_fetch($result);

	$refusal = '';
	$open = $line ? round($line['qty_planned'] - $line['qty_done'], 4) : 0;
	if (!$line || $line['op_type'] !== 'pick')
		$refusal = _('Pick line not found.');
	elseif (!in_array($line['op_status'], array('ready', 'in_progress')))
		$refusal = _('This pick is already closed.');
	elseif ($picked_before !== null && round($line['qty_done'] - $picked_before, 4) != 0)
		$refusal = _('The picked quantity changed in the meantime. Check the line and enter what you pick now.');
	elseif (!is_numeric($qty_picked) || $qty_picked <= 0 || round($qty_picked, 4) != $qty_picked || round($qty_picked - $open, 4) > 0)
		$refusal = sprintf(_('Enter a quantity up to %s, which is still to be picked.'), number_format2($open, get_qty_dec($line['stock_id'])));
	elseif (!tracking_can_release($line['stock_id'], $line['serial_id'], $line['batch_id']))
		$refusal = _('Stock is held or unavailable for picking.');
	else
		$refusal = \Notrinos\Inventory\WholeUnits::refusal($line['stock_id'], $qty_picked, $open);
	if ($refusal !== '') {
		cancel_transaction();
		return array('success' => false, 'message' => $refusal);
	}

	$planned = (float)$line['qty_planned'];
	$picked = round($line['qty_done'] + $qty_picked, 4);
	$shortfall = round($planned - $picked, 4);

	// Update the line's qty_done
	update_wh_operation_line_done($line_id, $picked);
	$completion = get_wh_operation_completion($line['op_id']);
	update_wh_operation_status($line['op_id'], $completion && !$completion['open_lines'] ? 'done' : 'in_progress');
	if (!commit_transaction()) {
		cancel_transaction();
		return array('success' => false, 'message' => _('Could not start picking.'));
	}
	$decimals = get_qty_dec($line['stock_id']);

	$alternate_bins = array();

	// If short pick, suggest alternate bins with available stock
	if ($shortfall > 0 && !empty($line['warehouse_loc_code'])) {
		$alt_sql = "SELECT bs.wh_loc_id, bs.qty_available, "
			. "wl.loc_code AS bin_code, wl.loc_name AS bin_name, wl.pick_sequence "
			. "FROM " . TB_PREF . "wh_bin_stock bs "
			. "INNER JOIN " . TB_PREF . "wh_locations wl ON bs.wh_loc_id = wl.loc_id "
			. "WHERE bs.stock_id = " . db_escape($line['stock_id'])
			. " AND wl.warehouse_loc_code = " . db_escape($line['warehouse_loc_code'])
			. " AND bs.wh_loc_id <> " . (int)$line['from_loc_id']
			. " AND bs.stock_status = 'available'"
			. " AND bs.qty_available > 0"
			. " ORDER BY wl.pick_sequence ASC"
			. " LIMIT 5";
		$alt_result = db_query($alt_sql, 'could not find alternate bins');
		while ($alt = db_fetch($alt_result)) {
			$alternate_bins[] = array(
				'bin_loc_id'   => (int)$alt['wh_loc_id'],
				'bin_code'     => $alt['bin_code'],
				'bin_name'     => $alt['bin_name'],
				'qty_available'=> (float)$alt['qty_available'],
				'pick_sequence'=> (int)$alt['pick_sequence'],
			);
		}
	}

	return array(
		'success'        => true,
		'qty_picked'     => $picked,
		'shortfall'      => $shortfall,
		'alternate_bins' => $alternate_bins,
		'message'        => $shortfall > 0
			? sprintf(_('Short pick: %s of %s picked. %s remaining.'), number_format2($picked, $decimals), number_format2($planned, $decimals), number_format2($shortfall, $decimals))
				. (!empty($alternate_bins) ? ' ' . sprintf(_('%d alternate bin(s) available.'), count($alternate_bins)) : '')
			: sprintf(_('Pick confirmed: %s picked.'), number_format2($picked, $decimals)),
	);
}

// =====================================================================
// Wave summary for status display
// =====================================================================

/**
 * Get count summary of waves by status.
 *
 * @param string|null $warehouse_loc_code Optional warehouse filter.
 * @return array ['draft', 'released', 'in_progress', 'done', 'total_active'].
 */
function get_wave_status_summary($warehouse_loc_code = null) {
	$where = "1=1";
	if ($warehouse_loc_code)
		$where .= " AND warehouse_loc_code=" . db_escape($warehouse_loc_code);

	$sql = "SELECT "
		. "SUM(CASE WHEN status='draft' THEN 1 ELSE 0 END) AS draft, "
		. "SUM(CASE WHEN status='released' THEN 1 ELSE 0 END) AS released, "
		. "SUM(CASE WHEN status='in_progress' THEN 1 ELSE 0 END) AS in_progress, "
		. "SUM(CASE WHEN status='done' THEN 1 ELSE 0 END) AS done "
		. "FROM " . TB_PREF . "wh_picking_waves "
		. "WHERE " . $where;
	$result = db_query($sql, 'could not get wave status summary');
	$row = db_fetch($result);
	if (!$row)
		return array('draft' => 0, 'released' => 0, 'in_progress' => 0, 'done' => 0, 'total_active' => 0);

	$draft = (int)$row['draft'];
	$released = (int)$row['released'];
	$in_progress = (int)$row['in_progress'];

	return array(
		'draft'        => $draft,
		'released'     => $released,
		'in_progress'  => $in_progress,
		'done'         => (int)$row['done'],
		'total_active' => $draft + $released + $in_progress,
	);
}

/**
 * The user a pick wave or operation is assigned to.
 *
 * @param int $user_id User id
 * @return array|false Row with real_name, or false when there is no such user
 */
function get_picking_assignee($user_id)
{
	$user_sql = "SELECT real_name FROM " . TB_PREF . "users WHERE id=" . (int)$user_id;
	$user_result = db_query($user_sql, 'could not get user');
	return db_fetch($user_result);
}

/**
 * Choice query for the user a pick wave is assigned to: active users by name (combo_input source).
 *
 * @return string SELECT of id and real_name
 */
function get_picking_assignee_choice_sql()
{
	return "SELECT id, real_name FROM " . TB_PREF . "users WHERE inactive = 0 ORDER BY real_name";
}
