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
 * Warehouse Operations CRUD, queries, and status management.
 *
 * Tables: 0_wh_operations, 0_wh_operation_lines
 */

//----------------------------------------------------------------------
// Operation Type & Status Constants
//----------------------------------------------------------------------

/**
 * Get operations filtered by type, location code, and status.
 * Convenience wrapper around get_wh_operations_filtered().
 *
 * @param string $op_type   Operation type (e.g. 'receipt', 'pick')
 * @param string $loc_code  Warehouse location code (optional)
 * @param string $op_status Operation status (e.g. 'pending'); empty = all except cancelled
 * @param int    $limit     Max rows (0 = unlimited)
 * @return resource DB result
 */
function get_wh_operations_by_type($op_type, $loc_code = '', $op_status = '', $limit = 50) {
	$filters = array('op_type' => $op_type);
	if (!empty($op_status))
		$filters['op_status'] = $op_status;
	if (!empty($loc_code))
		$filters['warehouse_loc_code'] = $loc_code;
	return get_wh_operations_filtered($filters, $limit, 0);
}

/**
 * Get valid operation types.
 *
 * @return array Associative array of type_code => display_label
 */
function get_wh_operation_types() {
	return array(
		'receipt'        => _('Receipt'),
		'quality_check'  => _('Quality Check'),
		'putaway'        => _('Putaway'),
		'pick'           => _('Pick'),
		'pack'           => _('Pack'),
		'ship'           => _('Ship'),
		'transfer'       => _('Transfer'),
		'adjustment'     => _('Adjustment'),
		'scrap'          => _('Scrap'),
		'return'         => _('Return'),
	);
}

/**
 * Get valid operation statuses.
 *
 * @return array Associative array of status_code => display_label
 */
function get_wh_operation_statuses() {
	return array(
		'draft'       => _('Draft'),
		'ready'       => _('Ready'),
		'in_progress' => _('In Progress'),
		'done'        => _('Done'),
		'cancelled'   => _('Cancelled'),
	);
}

/**
 * Get a CSS color for an operation status.
 *
 * @param string $status Status code
 * @return string CSS color
 */
function get_wh_operation_status_color($status) {
	$colors = array(
		'draft'       => '#6c757d',
		'ready'       => '#007bff',
		'in_progress' => '#ffc107',
		'done'        => '#28a745',
		'cancelled'   => '#dc3545',
	);
	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Get a CSS color for an operation type.
 *
 * @param string $type Operation type code
 * @return string CSS color
 */
function get_wh_operation_type_color($type) {
	$colors = array(
		'receipt'        => '#28a745',
		'quality_check'  => '#17a2b8',
		'putaway'        => '#007bff',
		'pick'           => '#ffc107',
		'pack'           => '#fd7e14',
		'ship'           => '#6f42c1',
		'transfer'       => '#20c997',
		'adjustment'     => '#6c757d',
		'scrap'          => '#dc3545',
		'return'         => '#e83e8c',
	);
	return isset($colors[$type]) ? $colors[$type] : '#6c757d';
}

//----------------------------------------------------------------------
// CRUD: Operations
//----------------------------------------------------------------------

/**
 * Create a new warehouse operation.
 *
 * @param string   $op_type        Operation type (receipt, putaway, etc.)
 * @param string   $op_status      Initial status (default: 'ready')
 * @param int|null $source_doc_type Source document type (ST_SUPPRECEIVE, etc.)
 * @param int|null $source_doc_no  Source document number
 * @param int|null $parent_op_id   Parent operation (for multi-step chains)
 * @param int|null $from_loc_id    Source bin/location
 * @param int|null $to_loc_id      Destination bin/location
 * @param string|null $scheduled_date SQL datetime
 * @param int|null $assigned_to    Worker user id
 * @param int      $priority       Priority 1-9
 * @param int|null $route_id       Route id
 * @param string   $memo           Notes
 * @return int     The inserted op_id
 */
function add_wh_operation($op_type, $op_status = 'ready', $source_doc_type = null,
	$source_doc_no = null, $parent_op_id = null, $from_loc_id = null,
	$to_loc_id = null, $scheduled_date = null, $assigned_to = null,
	$priority = 5, $route_id = null, $memo = '')
{
	$sql = "INSERT INTO " . TB_PREF . "wh_operations (
		op_type, op_status, source_doc_type, source_doc_no,
		parent_op_id, from_loc_id, to_loc_id,
		scheduled_date, assigned_to, priority, route_id, memo
	) VALUES (
		" . db_escape($op_type) . ",
		" . db_escape($op_status) . ",
		" . ($source_doc_type !== null ? (int)$source_doc_type : 'NULL') . ",
		" . ($source_doc_no !== null ? (int)$source_doc_no : 'NULL') . ",
		" . ($parent_op_id !== null ? (int)$parent_op_id : 'NULL') . ",
		" . ($from_loc_id !== null ? (int)$from_loc_id : 'NULL') . ",
		" . ($to_loc_id !== null ? (int)$to_loc_id : 'NULL') . ",
		" . ($scheduled_date !== null ? db_escape($scheduled_date) : 'NULL') . ",
		" . ($assigned_to !== null ? (int)$assigned_to : 'NULL') . ",
		" . (int)$priority . ",
		" . ($route_id !== null ? (int)$route_id : 'NULL') . ",
		" . db_escape($memo) . "
	)";
		// The native birth writes no metadata (NULL). Operation flows ignore the result, so a refusal throws.
	return warehouse_config_dimension_guard('wh_operations', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'could not add warehouse operation') ? db_insert_id() : false;
	});
}

/**
 * Add a line item to a warehouse operation.
 *
 * @param int       $op_id       Operation id
 * @param string    $stock_id    Item code
 * @param float     $qty_planned Planned quantity
 * @param float     $qty_done    Done quantity (default 0)
 * @param int|null  $from_loc_id Source bin
 * @param int|null  $to_loc_id   Destination bin
 * @param int|null  $batch_id    Batch FK
 * @param int|null  $serial_id   Serial FK
 * @param int|null  $package_id  Package FK
 * @param float     $unit_cost   Unit cost
 * @return int      The inserted line_id
 */
function add_wh_operation_line($op_id, $stock_id, $qty_planned, $qty_done = 0,
	$from_loc_id = null, $to_loc_id = null, $batch_id = null,
	$serial_id = null, $package_id = null, $unit_cost = 0)
{
	$sql = "INSERT INTO " . TB_PREF . "wh_operation_lines (
		op_id, stock_id, qty_planned, qty_done,
		from_loc_id, to_loc_id, batch_id, serial_id, package_id, unit_cost
	) VALUES (
		" . (int)$op_id . ",
		" . db_escape($stock_id) . ",
		" . (float)$qty_planned . ",
		" . (float)$qty_done . ",
		" . ($from_loc_id !== null ? (int)$from_loc_id : 'NULL') . ",
		" . ($to_loc_id !== null ? (int)$to_loc_id : 'NULL') . ",
		" . ($batch_id !== null ? (int)$batch_id : 'NULL') . ",
		" . ($serial_id !== null ? (int)$serial_id : 'NULL') . ",
		" . ($package_id !== null ? (int)$package_id : 'NULL') . ",
		" . (float)$unit_cost . "
	)";
		return warehouse_config_dimension_guard('wh_operation_lines', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'could not add warehouse operation line') ? db_insert_id() : false;
	});
}

/**
 * Update operation status.
 *
 * @param int    $op_id     Operation id
 * @param string $new_status New status
 */
function update_wh_operation_status($op_id, $new_status) {
	$sets = array("op_status=" . db_escape($new_status));

	if ($new_status === 'in_progress')
		$sets[] = "started_at=NOW()";
	elseif ($new_status === 'done')
		$sets[] = "completed_at=NOW()";

	$sql = "UPDATE " . TB_PREF . "wh_operations SET "
		. implode(', ', $sets)
		. " WHERE op_id=" . (int)$op_id;
		warehouse_config_dimension_guard('wh_operations', (int)$op_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update operation status') ? true : false;
	});
}

/**
 * Link two operations as parent/child (chained steps).
 *
 * @param int $parent_op_id Parent op id
 * @param int $child_op_id  Child op id
 */
function link_wh_operations($parent_op_id, $child_op_id) {
	$sql = "UPDATE " . TB_PREF . "wh_operations SET next_op_id="
		. (int)$child_op_id . " WHERE op_id=" . (int)$parent_op_id;
		warehouse_config_dimension_guard('wh_operations', (int)$parent_op_id, array(), function() use ($sql) {
		return db_query($sql, 'could not link parent operation') ? true : false;
	});
}

/**
 * Update operation line qty_done.
 *
 * @param int   $line_id Line id
 * @param float $qty_done New done quantity
 */
function update_wh_operation_line_done($line_id, $qty_done) {
	$sql = "UPDATE " . TB_PREF . "wh_operation_lines SET qty_done="
		. (float)$qty_done . " WHERE line_id=" . (int)$line_id;
		warehouse_config_dimension_guard('wh_operation_lines', (int)$line_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update operation line done qty') ? true : false;
	});
}

/**
 * Complete an operation: set all lines qty_done = qty_planned, status = done.
 *
 * @param int $op_id Operation id
 */
function complete_wh_operation($op_id) {
			// The line completion and the status change are one unit.
	if (!begin_transaction())
		return;
	warehouse_operation_lines_each($op_id, function($complete_line_id) {
		return "UPDATE " . TB_PREF . "wh_operation_lines SET qty_done = qty_planned WHERE line_id=" . (int)$complete_line_id;
	}, 'could not complete operation lines');

	update_wh_operation_status($op_id, 'done');
	if (!commit_transaction())
		cancel_transaction();
}

//----------------------------------------------------------------------
// Queries
//----------------------------------------------------------------------

/**
 * Get a single warehouse operation by id.
 *
 * @param int $op_id Operation id
 * @return array|false The operation row
 */
function get_wh_operation($op_id) {
	$sql = "SELECT op.*,
			fl.loc_name AS from_loc_name,
			COALESCE(fl.loc_code, '') AS from_loc_code,
			tl.loc_name AS to_loc_name,
			COALESCE(tl.loc_code, '') AS to_loc_code
		FROM " . TB_PREF . "wh_operations op
		LEFT JOIN " . TB_PREF . "wh_locations fl ON op.from_loc_id = fl.loc_id
		LEFT JOIN " . TB_PREF . "wh_locations tl ON op.to_loc_id = tl.loc_id
		WHERE op.op_id=" . (int)$op_id;
	$result = db_query($sql, 'could not get warehouse operation');
	return db_fetch($result);
}

/**
 * Get operation lines for an operation.
 *
 * @param int $op_id Operation id
 * @return resource DB result
 */
function get_wh_operation_lines($op_id) {
	$sql = "SELECT ol.*,
			sm.description AS item_description,
			sm.units,
			fl.loc_name AS from_bin_name,
			COALESCE(fl.loc_code, '') AS from_bin_code,
			tl.loc_name AS to_bin_name,
			COALESCE(tl.loc_code, '') AS to_bin_code,
			sn.serial_no,
			sb.batch_no
		FROM " . TB_PREF . "wh_operation_lines ol
		LEFT JOIN " . TB_PREF . "stock_master sm ON ol.stock_id = sm.stock_id
		LEFT JOIN " . TB_PREF . "wh_locations fl ON ol.from_loc_id = fl.loc_id
		LEFT JOIN " . TB_PREF . "wh_locations tl ON ol.to_loc_id = tl.loc_id
		LEFT JOIN " . TB_PREF . "serial_numbers sn ON ol.serial_id = sn.id
		LEFT JOIN " . TB_PREF . "stock_batches sb ON ol.batch_id = sb.id
		WHERE ol.op_id=" . (int)$op_id
		. " ORDER BY ol.line_id";
	return db_query($sql, 'could not get operation lines');
}

/**
 * SQL condition for the operations of one warehouse.
 *
 * Most tasks of a delivery or receipt name their bins on the lines only, and a shipment created on Shipping Management
 * names its warehouse in its custom data. A task without any bin belongs to the site of its source document.
 *
 * @param string $warehouse_loc_code Warehouse location code
 * @param string $operation Alias of wh_operations in the query
 * @return string
 */
function get_wh_operation_warehouse_condition($warehouse_loc_code, $operation = 'op') {
	$warehouse = db_escape($warehouse_loc_code);
	$bins = "SELECT loc_id FROM " . TB_PREF . "wh_locations WHERE warehouse_loc_code=" . $warehouse;
	return "(" . $operation . ".from_loc_id IN (" . $bins . ") OR " . $operation . ".to_loc_id IN (" . $bins . ")"
		. " OR EXISTS (SELECT 1 FROM " . TB_PREF . "wh_operation_lines wl WHERE wl.op_id=" . $operation . ".op_id"
		. " AND (wl.from_loc_id IN (" . $bins . ") OR wl.to_loc_id IN (" . $bins . ")))"
		. " OR (" . $operation . ".op_type='ship' AND CASE WHEN JSON_VALID(" . $operation . ".custom_data) THEN "
		. "JSON_UNQUOTE(JSON_EXTRACT(" . $operation . ".custom_data, '$.warehouse')) END=" . $warehouse . ")"
		. " OR (" . $operation . ".source_doc_type IN (" . ST_CUSTDELIVERY . "," . ST_SUPPRECEIVE . ") AND EXISTS (SELECT 1 FROM " . TB_PREF . "stock_moves sm"
		. " WHERE sm.type=" . $operation . ".source_doc_type AND sm.trans_no=" . $operation . ".source_doc_no AND sm.loc_code=" . $warehouse . ")))";
}

/**
 * Get operations filtered by various criteria.
 *
 * @param array $filters Associative array of filter criteria:
 *   'op_type', 'op_status', 'source_doc_type', 'source_doc_no',
 *   'warehouse_loc_code', 'from_date', 'to_date', 'assigned_to'
 * @param int   $limit   Max rows (0 = unlimited)
 * @param int   $offset  Row offset
 * @return resource DB result
 */
function get_wh_operations_filtered($filters = array(), $limit = 50, $offset = 0) {
	$where = array("1=1");

	if (!empty($filters['op_type'])) {
		if (is_array($filters['op_type'])) {
			$escaped = array_map('db_escape', $filters['op_type']);
			$where[] = "op.op_type IN (" . implode(',', $escaped) . ")";
		} else {
			$where[] = "op.op_type=" . db_escape($filters['op_type']);
		}
	}

	if (!empty($filters['op_status'])) {
		if (is_array($filters['op_status'])) {
			$escaped = array_map('db_escape', $filters['op_status']);
			$where[] = "op.op_status IN (" . implode(',', $escaped) . ")";
		} else {
			$where[] = "op.op_status=" . db_escape($filters['op_status']);
		}
	}

	if (!empty($filters['source_doc_type']))
		$where[] = "op.source_doc_type=" . db_escape($filters['source_doc_type']);

	if (!empty($filters['source_doc_no']))
		$where[] = "op.source_doc_no=" . db_escape($filters['source_doc_no']);

	if (!empty($filters['assigned_to']))
		$where[] = "op.assigned_to=" . (int)$filters['assigned_to'];

	if (!empty($filters['from_date']))
		$where[] = "op.created_at >= " . db_escape($filters['from_date'] . ' 00:00:00');

	if (!empty($filters['to_date']))
		$where[] = "op.created_at <= " . db_escape($filters['to_date'] . ' 23:59:59');

	if (!empty($filters['warehouse_loc_code'])) {
		$where[] = get_wh_operation_warehouse_condition($filters['warehouse_loc_code']);
	}

	// Exclude cancelled by default unless explicitly requested
	if (!isset($filters['include_cancelled']) || !$filters['include_cancelled'])
		$where[] = "op.op_status <> 'cancelled'";

	$sql = "SELECT op.*,
			fl.loc_name AS from_loc_name,
			tl.loc_name AS to_loc_name
		FROM " . TB_PREF . "wh_operations op
		LEFT JOIN " . TB_PREF . "wh_locations fl ON op.from_loc_id = fl.loc_id
		LEFT JOIN " . TB_PREF . "wh_locations tl ON op.to_loc_id = tl.loc_id
		WHERE " . implode(' AND ', $where)
		. " ORDER BY op.priority ASC, op.created_at DESC";

	if ($limit > 0)
		$sql .= " LIMIT " . (int)$offset . ", " . (int)$limit;

	return db_query($sql, 'could not get warehouse operations');
}

/**
 * Count operations matching filters.
 *
 * @param array $filters Same as get_wh_operations_filtered()
 * @return int
 */
function count_wh_operations_filtered($filters = array()) {
	$where = array("1=1");

	if (!empty($filters['op_type'])) {
		if (is_array($filters['op_type'])) {
			$escaped = array_map('db_escape', $filters['op_type']);
			$where[] = "op.op_type IN (" . implode(',', $escaped) . ")";
		} else {
			$where[] = "op.op_type=" . db_escape($filters['op_type']);
		}
	}
	if (!empty($filters['op_status'])) {
		if (is_array($filters['op_status'])) {
			$escaped = array_map('db_escape', $filters['op_status']);
			$where[] = "op.op_status IN (" . implode(',', $escaped) . ")";
		} else {
			$where[] = "op.op_status=" . db_escape($filters['op_status']);
		}
	}
	if (!empty($filters['source_doc_type']))
		$where[] = "op.source_doc_type=" . db_escape($filters['source_doc_type']);

	if (!empty($filters['warehouse_loc_code']))
		$where[] = get_wh_operation_warehouse_condition($filters['warehouse_loc_code']);

	if (!isset($filters['include_cancelled']) || !$filters['include_cancelled'])
		$where[] = "op.op_status <> 'cancelled'";

	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "wh_operations op WHERE " . implode(' AND ', $where);
	$result = db_query($sql, 'could not count operations');
	$row = db_fetch_row($result);
	return (int)$row[0];
}

/**
 * Get operations for a source document (e.g., all ops for a GRN).
 *
 * @param int $doc_type Source document type
 * @param int $doc_no   Source document number
 * @return resource DB result
 */
function get_wh_operations_for_document($doc_type, $doc_no) {
	$sql = "SELECT op.*,
			fl.loc_name AS from_loc_name,
			tl.loc_name AS to_loc_name
		FROM " . TB_PREF . "wh_operations op
		LEFT JOIN " . TB_PREF . "wh_locations fl ON op.from_loc_id = fl.loc_id
		LEFT JOIN " . TB_PREF . "wh_locations tl ON op.to_loc_id = tl.loc_id
		WHERE op.source_doc_type=" . (int)$doc_type
		. " AND op.source_doc_no=" . (int)$doc_no
		. " ORDER BY op.op_id";
	return db_query($sql, 'could not get operations for document');
}

/**
 * Get the operation chain starting from a given operation.
 * Follows next_op_id links.
 *
 * @param int $start_op_id Starting operation id
 * @return array Array of operation rows in chain order
 */
function get_wh_operation_chain($start_op_id) {
	$chain = array();
	$current_id = $start_op_id;
	$safety = 0;

	while ($current_id && $safety < 10) {
		$op = get_wh_operation($current_id);
		if (!$op) break;
		$chain[] = $op;
		$current_id = $op['next_op_id'];
		$safety++;
	}

	return $chain;
}

/**
 * Get pending inbound operations (receipt, quality_check, putaway) that need action.
 *
 * @param string|null $warehouse_loc_code Filter by warehouse (null = all)
 * @param int         $limit             Max rows
 * @return resource DB result
 */
function get_pending_inbound_operations($warehouse_loc_code = null, $limit = 50) {
	$where = array(
		"op.op_type IN ('receipt', 'quality_check', 'putaway')",
		"op.op_status IN ('ready', 'in_progress')"
	);

	if ($warehouse_loc_code)
		$where[] = get_wh_operation_warehouse_condition($warehouse_loc_code);

	$sql = "SELECT op.*,
			fl.loc_name AS from_loc_name,
			tl.loc_name AS to_loc_name,
			COUNT(ol.line_id) AS line_count,
			SUM(ol.qty_planned) AS total_qty_planned,
			SUM(ol.qty_done) AS total_qty_done
		FROM " . TB_PREF . "wh_operations op
		LEFT JOIN " . TB_PREF . "wh_locations fl ON op.from_loc_id = fl.loc_id
		LEFT JOIN " . TB_PREF . "wh_locations tl ON op.to_loc_id = tl.loc_id
		LEFT JOIN " . TB_PREF . "wh_operation_lines ol ON op.op_id = ol.op_id
		WHERE " . implode(' AND ', $where)
		. " GROUP BY op.op_id"
		. " ORDER BY op.priority ASC, op.created_at ASC"
		. " LIMIT " . (int)$limit;
	return db_query($sql, 'could not get pending inbound operations');
}

/**
 * Get summary counts for inbound operations by status.
 *
 * @param string|null $warehouse_loc_code Filter by warehouse
 * @return array Associative: status => count
 */
function get_inbound_operation_summary($warehouse_loc_code = null) {
	$where = array("op_type IN ('receipt', 'quality_check', 'putaway')");

	if ($warehouse_loc_code)
		$where[] = get_wh_operation_warehouse_condition($warehouse_loc_code);

	$sql = "SELECT op_status, op_type, COUNT(*) AS cnt
		FROM " . TB_PREF . "wh_operations op
		WHERE " . implode(' AND ', $where)
		. " GROUP BY op_status, op_type";
	$result = db_query($sql, 'could not get inbound summary');

	$summary = array();
	while ($row = db_fetch($result)) {
		$key = $row['op_type'] . '_' . $row['op_status'];
		$summary[$key] = (int)$row['cnt'];
		if (!isset($summary[$row['op_status']]))
			$summary[$row['op_status']] = 0;
		$summary[$row['op_status']] += (int)$row['cnt'];
	}
	return $summary;
}

/**
 * Cancel a warehouse operation and all its chained descendants.
 *
 * @param int    $op_id  Operation id
 * @param string $reason Cancellation reason
 */
function cancel_wh_operation($op_id, $reason = '') {
	$op = get_wh_operation($op_id);
	if (!$op) return;

	// Can only cancel non-done operations
	if ($op['op_status'] === 'done') return;

	$memo = $op['memo'];
	if ($reason)
		$memo .= ($memo ? "\n" : '') . _('Cancelled: ') . $reason;

	$sql = "UPDATE " . TB_PREF . "wh_operations SET op_status='cancelled', memo="
		. db_escape($memo) . " WHERE op_id=" . (int)$op_id;
		warehouse_config_dimension_guard('wh_operations', (int)$op_id, array(), function() use ($sql) {
		return db_query($sql, 'could not cancel operation') ? true : false;
	});


	// Cancel chained next operations
	if ($op['next_op_id'])
		cancel_wh_operation($op['next_op_id'], $reason);
}

/**
 * Delete all operations for a source document (used when voiding).
 *
 * @param int $doc_type Source document type
 * @param int $doc_no   Source document number
 */
function void_wh_operations_for_document($doc_type, $doc_no) {
		// Each operation and each of its lines is removed under the writer fence (lines first, as the
	// CASCADE would): an operation or line that retains a Dimension reference refuses the whole
	// voiding, which throws so the voided document unwinds with it.
	if (!begin_transaction())
		return;
	$rows = db_query("SELECT op_id FROM " . TB_PREF . "wh_operations
		WHERE source_doc_type=" . (int)$doc_type
		. " AND source_doc_no=" . (int)$doc_no . " ORDER BY op_id FOR UPDATE", 'could not find operations to void');
	$op_ids = array();
	while ($rows && ($row = db_fetch_assoc($rows)))
		$op_ids[] = (int)$row['op_id'];
	foreach ($op_ids as $void_op_id) {
		warehouse_operation_lines_each($void_op_id, function($void_line_id) {
			return "DELETE FROM " . TB_PREF . "wh_operation_lines WHERE line_id=" . (int)$void_line_id;
		}, 'could not void operation lines', '', true);
		$sql = "DELETE FROM " . TB_PREF . "wh_operations WHERE op_id=" . $void_op_id;
		warehouse_config_dimension_guard('wh_operations', $void_op_id, array(), function() use ($sql) {
			return db_query($sql, 'could not void operations') ? true : false;
		}, true);
	}
	if (!commit_transaction())
		cancel_transaction();
}

/**
 * Lines of a putaway operation that a confirmation for one item and bin can complete.
 *
 * @param int $op_id Operation id
 * @param string $stock_id Item code
 * @param int $bin_loc_id Destination bin id
 * @param int|null $batch_id Batch id, or null
 * @param int|null $serial_id Serial number id, or null (takes precedence over the batch)
 * @return resource Rows with line_id, qty_planned and qty_done, by line id
 */
function get_putaway_operation_lines_for_bin($op_id, $stock_id, $bin_loc_id, $batch_id = null, $serial_id = null)
{
	$where = "op_id=" . (int)$op_id
		. " AND stock_id=" . db_escape($stock_id)
		. " AND to_loc_id=" . (int)$bin_loc_id;

	if ($serial_id !== null)
		$where .= " AND serial_id=" . (int)$serial_id;
	elseif ($batch_id !== null)
		$where .= " AND batch_id=" . (int)$batch_id;

	$sql = "SELECT line_id, qty_planned, qty_done FROM " . TB_PREF . "wh_operation_lines "
		. "WHERE " . $where . " ORDER BY line_id";
	return db_query($sql, 'could not get putaway operation lines for mobile confirmation');
}

/**
 * How many lines an operation has and how many are still open.
 *
 * @param int $op_id Operation id
 * @return array|false Row with line_count and open_lines
 */
function get_wh_operation_completion($op_id)
{
	$totals_sql = "SELECT COUNT(*) AS line_count, "
		. "SUM(CASE WHEN qty_done + 0.000001 >= qty_planned THEN 0 ELSE 1 END) AS open_lines "
		. "FROM " . TB_PREF . "wh_operation_lines WHERE op_id=" . (int)$op_id;
	$totals_result = db_query($totals_sql, 'could not summarize putaway operation completion');
	return db_fetch($totals_result);
}

/**
 * Number of lines of one warehouse operation.
 *
 * @param int $op_id Operation id
 * @return string Line count as the database returns it
 */
function count_wh_operation_lines($op_id)
{
	$lines_sql = "SELECT COUNT(*) FROM " . TB_PREF . "wh_operation_lines WHERE op_id=" . (int)$op_id;
	$lines_res = db_query($lines_sql, 'count lines');
	$lines_row = db_fetch_row($lines_res);
	return $lines_row[0];
}

/**
 * Quantity on hand of an item in one bin, optionally for one batch or serial number.
 *
 * @param int $bin_loc_id Bin id
 * @param string $stock_id Item code
 * @param int|null $batch_id Batch id, or empty for every batch
 * @param int|null $serial_id Serial number id, or empty for every serial
 * @return float Quantity on hand (0 when there is none)
 */
function get_bin_stock_qty($bin_loc_id, $stock_id, $batch_id = null, $serial_id = null)
{
	$sql = "SELECT COALESCE(SUM(qty_on_hand), 0) FROM " . TB_PREF . "wh_bin_stock"
		. " WHERE wh_loc_id=" . (int)$bin_loc_id
		. " AND stock_id=" . db_escape($stock_id);
	if ($batch_id)
		$sql .= " AND batch_id=" . (int)$batch_id;
	if ($serial_id)
		$sql .= " AND serial_id=" . (int)$serial_id;
	$_res = db_query($sql);
	$_row = db_fetch_row($_res);
	return $_row ? (float)$_row[0] : 0.0;
}

/**
 * Stock held in one bin, with item, serial and batch details.
 *
 * @param int $bin_loc_id Bin id
 * @return resource wh_bin_stock rows with quantity on hand, plus description, units, track_by, serial_no, batch_no
 *                  and batch_expiry, by item and batch expiry
 */
function get_bin_stock_contents($bin_loc_id)
{
	$sql = "SELECT bs.*, sm.description, sm.units, sm.track_by,"
		. " sn.serial_no, sb.batch_no, sb.expiry_date AS batch_expiry"
		. " FROM " . TB_PREF . "wh_bin_stock bs"
		. " LEFT JOIN " . TB_PREF . "stock_master sm ON bs.stock_id = sm.stock_id"
		. " LEFT JOIN " . TB_PREF . "serial_numbers sn ON bs.serial_id = sn.id"
		. " LEFT JOIN " . TB_PREF . "stock_batches sb ON bs.batch_id = sb.id"
		. " WHERE bs.wh_loc_id=" . (int)$bin_loc_id
		. " AND bs.qty_on_hand > 0"
		. " ORDER BY bs.stock_id, sb.expiry_date";
	return db_query($sql);
}

/** Lock the exact stock identity before changing a bin. */
function mobile_lock_bin_stock($bin, $stock_id, $batch_id, $serial_id) {
	$sql = "SELECT * FROM ".TB_PREF."wh_bin_stock WHERE wh_loc_id=".(int)$bin." AND stock_id=".db_escape($stock_id)
		." AND serial_id ".($serial_id ? "=".(int)$serial_id : "IS NULL")
		." AND batch_id ".($batch_id ? "=".(int)$batch_id : "IS NULL")." FOR UPDATE";
	$result = db_query($sql, 'could not lock bin stock');
	$rows = array();
	while ($row = db_fetch($result))
		$rows[] = $row;
	return $rows;
}

/** Check for a remaining bin assignment under the same lock as the scanner action. */
function mobile_serial_has_bin_stock($serial_id) {
	return (bool)db_fetch(db_query("SELECT id FROM ".TB_PREF."wh_bin_stock WHERE serial_id=".(int)$serial_id
		." AND (qty_on_hand<>0 OR qty_reserved<>0 OR qty_available<>0) FOR UPDATE", 'could not check assigned serial'));
}

/** Lock receipt quantities and inspection states matching the task's lot. */
function mobile_lock_receipt_items($grn, $stock_id, $batch_id) {
	return db_query("SELECT qty_recd, inspection_status FROM ".TB_PREF."grn_items WHERE grn_batch_id=".(int)$grn
		." AND item_code=".db_escape($stock_id)." AND batch_id ".($batch_id ? "=".(int)$batch_id : "IS NULL")
		." FOR UPDATE", 'could not check receipt');
}

/** Read pending work for the operator. Lock the selected line and its source on confirmation. */
function mobile_operation_lines($type, $line_id = null)
{
	$source = "JOIN ".TB_PREF."grn_batch g ON g.id=o.source_doc_no AND o.source_doc_type=".ST_SUPPRECEIVE."
		JOIN ".TB_PREF."wh_locations b ON b.loc_id=l.to_loc_id AND b.warehouse_loc_code=g.loc_code AND b.is_active=1";
	if ($type === 'ship') {
		$source = "JOIN ".TB_PREF."stock_moves g ON g.trans_no=o.source_doc_no AND o.source_doc_type=".ST_CUSTDELIVERY."
			AND g.type=o.source_doc_type AND g.stock_id=l.stock_id AND g.qty<0
			JOIN ".TB_PREF."debtor_trans d ON d.type=g.type AND d.trans_no=g.trans_no
			LEFT JOIN ".TB_PREF."wh_locations b ON b.loc_id=l.to_loc_id";
	}
	$sql = "SELECT l.*, o.source_doc_no, o.next_op_id, g.loc_code AS site, b.loc_code AS destination,
			s.serial_no, t.batch_no
		FROM ".TB_PREF."wh_operation_lines l
		JOIN ".TB_PREF."wh_operations o ON o.op_id=l.op_id
		".$source."
		JOIN ".TB_PREF."locations w ON w.loc_code=g.loc_code AND w.wh_enabled=1 AND w.inactive=0
		LEFT JOIN ".TB_PREF."wh_operations p ON p.op_id=o.parent_op_id
		LEFT JOIN ".TB_PREF."serial_numbers s ON s.id=l.serial_id AND s.stock_id=l.stock_id
		LEFT JOIN ".TB_PREF."stock_batches t ON t.id=l.batch_id AND t.stock_id=l.stock_id
		WHERE o.op_type=".db_escape($type)." AND o.op_status IN ('draft','ready','in_progress')
		AND (o.assigned_to IS NULL OR o.assigned_to=".(int)$_SESSION['wa_current_user']->user.")
		AND (o.parent_op_id IS NULL OR (p.op_status='done' AND p.next_op_id=o.op_id
			AND p.source_doc_type=o.source_doc_type AND p.source_doc_no=o.source_doc_no))
		AND l.qty_done < l.qty_planned";
	if ($type === 'ship')
		$sql .= " AND s.delivery_id=o.source_doc_no AND s.status='delivered' AND s.wh_loc_id IS NULL
			AND l.qty_planned=1 AND l.qty_done=0
			AND (l.to_loc_id IS NULL OR b.warehouse_loc_code=g.loc_code)
			AND EXISTS (SELECT 1 FROM ".TB_PREF."serial_movements sm WHERE sm.serial_id=s.id
				AND sm.trans_type=g.type AND sm.trans_no=g.trans_no AND sm.from_loc=g.loc_code AND sm.to_status='delivered')";
	$sql .= $line_id === null ? " ORDER BY o.op_id,l.line_id" : " AND l.line_id=".(int)$line_id." FOR UPDATE";
	return db_query($sql, 'could not read open scanner tasks');
}

/**
 * Pick lines of a warehouse that are still open for the signed-in user, or one of them.
 *
 * @param string   $warehouse_loc_code Warehouse location code
 * @param int|null $line_id            Operation line id, or null for all
 * @return resource Lines with their delivery, bin, serial and lot, in walking order of each task
 */
function mobile_open_pick_lines($warehouse_loc_code, $line_id = null)
{
	return db_query("SELECT l.*, o.source_doc_no, o.wave_id, COALESCE(b.loc_code, '') AS bin_code, s.serial_no, t.batch_no, i.description AS item_description
		FROM ".TB_PREF."wh_operation_lines l
		JOIN ".TB_PREF."wh_operations o ON o.op_id=l.op_id
		LEFT JOIN ".TB_PREF."wh_locations b ON b.loc_id=l.from_loc_id
		LEFT JOIN ".TB_PREF."stock_master i ON i.stock_id=l.stock_id
		LEFT JOIN ".TB_PREF."serial_numbers s ON s.id=l.serial_id
		LEFT JOIN ".TB_PREF."stock_batches t ON t.id=l.batch_id
		WHERE o.op_type='pick' AND o.op_status IN ('ready','in_progress') AND l.qty_done < l.qty_planned
		AND (o.assigned_to IS NULL OR o.assigned_to=".(int)$_SESSION['wa_current_user']->user.")
		AND ".get_wh_operation_warehouse_condition($warehouse_loc_code, 'o')
		.($line_id === null ? "" : " AND l.line_id=".(int)$line_id)
		." ORDER BY o.priority, o.op_id, b.pick_sequence, l.line_id", 'could not read open picks');
}

/** Lock both active storage bins at one enabled site, in stable order. */
function mobile_lock_transfer_bins($from, $to, $site) {
	return db_query("SELECT b.loc_id FROM ".TB_PREF."wh_locations b
		JOIN ".TB_PREF."locations w ON w.loc_code=b.warehouse_loc_code
		JOIN ".TB_PREF."wh_location_types t ON t.id=b.location_type_id
		WHERE b.loc_id IN (".(int)$from.",".(int)$to.") AND w.loc_code=".db_escape($site)."
		AND w.wh_enabled=1 AND w.inactive=0 AND b.is_active=1 AND t.can_store=1 AND t.type_code='bin'
		ORDER BY b.loc_id FOR UPDATE", 'could not check transfer bins');
}

/** Lock the available batch matching the transfer scan. */
function mobile_lock_transfer_batch($batch_no, $stock_id) {
	return db_fetch(db_query("SELECT id FROM ".TB_PREF."stock_batches WHERE batch_no=".db_escape($batch_no)
			." AND stock_id=".db_escape($stock_id)." AND status='active' AND inactive=0 FOR UPDATE", 'could not check transfer batch'));
}

/** Lock the available serial matching the transfer scan. */
function mobile_lock_transfer_serial($serial_no, $stock_id, $site, $from) {
	return db_fetch(db_query("SELECT id,batch_id FROM ".TB_PREF."serial_numbers WHERE serial_no=".db_escape($serial_no)
			." AND stock_id=".db_escape($stock_id)." AND status='available' AND loc_code=".db_escape($site)
			." AND wh_loc_id=".(int)$from." FOR UPDATE", 'could not check transfer serial'));
}
