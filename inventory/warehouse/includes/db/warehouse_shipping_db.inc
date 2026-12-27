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
 * Warehouse Shipping DB layer — Shipment CRUD, ship confirmation,
 * carrier tracking, and shipping workflow.
 *
 * A shipment groups one or more sealed packages for dispatch.
 * Shipment lifecycle: draft → confirmed → shipped → delivered
 *
 * Uses: 0_wh_operations (op_type='ship'), 0_wh_packages
 *
 * Note: This module does NOT create a separate shipments table.
 * Instead, it uses the wh_operations infrastructure with op_type='ship'
 * and links to packages via wh_operation_lines.package_id.
 *
 * @package NotrinosERP
 * @subpackage Inventory/Warehouse
 */

include_once(dirname(__FILE__) . '/warehouse_operations_db.inc');
include_once(dirname(__FILE__) . '/warehouse_packing_db.inc');

// =====================================================================
// Shipment Status Helpers
// =====================================================================

/**
 * Get valid shipment statuses (mapped to operation statuses).
 *
 * @return array Associative array of status_code => display_label.
 */
function get_shipment_statuses() {
	return array(
		'draft'       => _('Draft'),
		'ready'       => _('Confirmed'),
		'in_progress' => _('Shipping'),
		'done'        => _('Shipped'),
		'cancelled'   => _('Cancelled'),
	);
}

/**
 * Render a colored shipment status badge.
 *
 * @param string $status Status code.
 * @return string HTML span with background color.
 */
function shipment_status_badge($status) {
	$statuses = get_shipment_statuses();
	$label = isset($statuses[$status]) ? $statuses[$status] : $status;
	$color = get_wh_operation_status_color($status);
	return '<span style="background:' . $color . ';color:#fff;padding:2px 8px;border-radius:10px;font-size:11px;">'
		. htmlspecialchars($label) . '</span>';
}

// =====================================================================
// Shipment CRUD (using wh_operations with op_type='ship')
// =====================================================================

/**
 * Create a new shipment (ship operation).
 *
 * @param string   $warehouse_loc_code Warehouse location code (for lookup).
 * @param string   $carrier            Carrier name.
 * @param string   $tracking_number    Master tracking number.
 * @param string   $ship_date          Planned ship date (SQL date).
 * @param int|null $assigned_to        Assigned worker user ID.
 * @param string   $memo               Notes/special instructions.
 * @return int The new shipment operation ID.
 */
function add_shipment($warehouse_loc_code, $carrier = '', $tracking_number = '',
	$ship_date = null, $assigned_to = null, $memo = '')
{
	// Store carrier/tracking in memo field as structured data
	$ship_memo = $memo;
	if (!empty($carrier) || !empty($tracking_number)) {
		$meta = array();
		if (!empty($carrier))
			$meta[] = 'Carrier: ' . $carrier;
		if (!empty($tracking_number))
			$meta[] = 'Tracking: ' . $tracking_number;
		$ship_memo = implode(' | ', $meta) . (!empty($memo) ? ' | ' . $memo : '');
	}

	// Store carrier & tracking in custom_data JSON-like field
	$custom = array(
		'carrier'         => $carrier,
		'tracking_number' => $tracking_number,
		'ship_date'       => $ship_date ? $ship_date : date('Y-m-d'),
		'warehouse'       => $warehouse_loc_code,
	);

	$op_id = add_wh_operation(
		'ship',        // op_type
		'draft',       // op_status
		null,          // source_doc_type
		null,          // source_doc_no
		null,          // parent_op_id
		null,          // from_loc_id
		null,          // to_loc_id
		$ship_date,    // scheduled_date
		$assigned_to,
		5,             // default priority
		null,          // route_id
		$ship_memo
	);

		// Store structured data in custom_data (the exact text written is what the fence certifies)
	$custom_text = json_encode($custom);
	$sql = "UPDATE " . TB_PREF . "wh_operations SET custom_data="
		. db_escape_json($custom_text)
		. " WHERE op_id=" . (int)$op_id;
	warehouse_config_dimension_guard('wh_operations', (int)$op_id, array('custom_data' => $custom_text), function() use ($sql) {
		return db_query($sql, 'could not set shipment custom data') ? true : false;
	});


	return $op_id;
}

/**
 * Update the details of a draft shipment. Its warehouse stays: the packages were chosen for it.
 *
 * @param int      $shipment_id  Shipment operation ID.
 * @param string   $carrier      Carrier name.
 * @param string   $tracking     Master tracking number.
 * @param string   $ship_date    Ship date.
 * @param int|null $assigned_to  Assigned worker, or null to keep the present one.
 * @param string   $memo         Notes.
 * @return bool False when the shipment is not a draft any more; nothing is written then.
 */
function update_shipment($shipment_id, $carrier, $tracking, $ship_date = null,
	$assigned_to = null, $memo = '')
{
	begin_transaction();
	$op = db_fetch(db_query("SELECT * FROM " . TB_PREF . "wh_operations WHERE op_id=" . (int)$shipment_id . " FOR UPDATE", 'could not lock shipment'));
	if (!$op || $op['op_type'] !== 'ship' || $op['op_status'] !== 'draft') {
		cancel_transaction();
		return false;
	}

	$custom = array(
		'carrier'         => $carrier,
		'tracking_number' => $tracking,
		'ship_date'       => $ship_date ? $ship_date : date('Y-m-d'),
	);

	// Every other existing key (the warehouse and retained Dimension references included) is carried over;
	// only the shipment fields set above are replaced.
	if (!empty($op['custom_data'])) {
		$existing = json_decode($op['custom_data'], true);
		if (is_array($existing))
			$custom = array_merge($existing, $custom);
	}

	$ship_memo = $memo;
	if (!empty($carrier) || !empty($tracking)) {
		$meta = array();
		if (!empty($carrier))
			$meta[] = 'Carrier: ' . $carrier;
		if (!empty($tracking))
			$meta[] = 'Tracking: ' . $tracking;
		$ship_memo = implode(' | ', $meta) . (!empty($memo) ? ' | ' . $memo : '');
	}

		$custom_text = json_encode($custom);
	$sql = "UPDATE " . TB_PREF . "wh_operations SET "
		. "memo=" . db_escape($ship_memo) . ", "
		. "custom_data=" . db_escape_json($custom_text) . ", "
		. "scheduled_date=" . ($ship_date ? db_escape($ship_date) : 'NULL')
		. ($assigned_to === null ? '' : ", assigned_to=" . ($assigned_to ? (int)$assigned_to : 'NULL'))
		. " WHERE op_id=" . (int)$shipment_id;
	// The merged custom_data keeps every existing key; retained references may not be dropped.
	warehouse_config_dimension_guard('wh_operations', (int)$shipment_id, array('custom_data' => $custom_text), function() use ($sql) {
		return db_query($sql, 'could not update shipment') ? true : false;
	});
	return commit_transaction() ? true : false;
}

/**
 * Get the notes of a shipment as they were entered, without the carrier and tracking summary that is stored before them.
 *
 * @param array $shipment Shipment row of get_shipment().
 * @return string Notes
 */
function get_shipment_notes($shipment) {
	$meta = array();
	if (!empty($shipment['carrier']))
		$meta[] = 'Carrier: ' . $shipment['carrier'];
	if (!empty($shipment['tracking_number']))
		$meta[] = 'Tracking: ' . $shipment['tracking_number'];
	$memo = html_entity_decode((string)$shipment['memo'], ENT_QUOTES, 'UTF-8');
	$summary = html_entity_decode(implode(' | ', $meta), ENT_QUOTES, 'UTF-8');
	if ($summary !== '' && $memo === $summary)
		$memo = '';
	elseif ($summary !== '' && strpos($memo, $summary . ' | ') === 0)
		$memo = substr($memo, strlen($summary . ' | '));
	return htmlspecialchars($memo, ENT_QUOTES, 'UTF-8');
}

/**
 * Get a shipment with parsed custom data.
 *
 * @param int $shipment_id Shipment operation ID.
 * @return array|false Shipment data with carrier/tracking fields.
 */
function get_shipment($shipment_id) {
	$op = get_wh_operation($shipment_id);
	if (!$op || $op['op_type'] !== 'ship')
		return false;

	// Parse custom_data
	$op['carrier'] = '';
	$op['tracking_number'] = '';
	$op['ship_date'] = $op['scheduled_date'] ? substr($op['scheduled_date'], 0, 10) : '';
	$op['warehouse'] = '';

	if (!empty($op['custom_data'])) {
		$custom = json_decode($op['custom_data'], true);
		if (is_array($custom)) {
			$op['carrier'] = isset($custom['carrier']) ? $custom['carrier'] : '';
			$op['tracking_number'] = isset($custom['tracking_number']) ? $custom['tracking_number'] : '';
			$op['ship_date'] = isset($custom['ship_date']) ? $custom['ship_date'] : $op['ship_date'];
			$op['warehouse'] = isset($custom['warehouse']) ? $custom['warehouse'] : '';
		}
	}

	return $op;
}

/**
 * Get shipments with optional filters.
 *
 * @param array $filters Associative filter array: 'status', 'carrier',
 *                       'warehouse_loc_code', 'from_date', 'to_date'.
 * @param int   $limit   Max rows.
 * @param int   $offset  Offset.
 * @return resource DB result.
 */
function get_shipments($filters = array(), $limit = 50, $offset = 0) {
	$op_filters = array(
		'op_type' => 'ship',
	);

	if (!empty($filters['status']))
		$op_filters['op_status'] = $filters['status'];
	else
		$op_filters['op_status'] = array('draft', 'ready', 'in_progress', 'done');

	if (!empty($filters['warehouse_loc_code']))
		$op_filters['warehouse_loc_code'] = $filters['warehouse_loc_code'];

	if (!empty($filters['from_date']))
		$op_filters['from_date'] = $filters['from_date'];

	if (!empty($filters['to_date']))
		$op_filters['to_date'] = $filters['to_date'];

	if (!empty($filters['show_inactive']))
		$op_filters['include_cancelled'] = true;

	return get_wh_operations_filtered($op_filters, $limit, $offset);
}

/**
 * Count shipments matching filters.
 *
 * @param array $filters Same filter keys as get_shipments().
 * @return int Count.
 */
function count_shipments($filters = array()) {
	$where = array("op_type='ship'");

	if (!empty($filters['status']))
		$where[] = "op_status=" . db_escape($filters['status']);
	else
		$where[] = "op_status IN ('draft','ready','in_progress','done')";

	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "wh_operations WHERE " . implode(' AND ', $where);
	$result = db_query($sql, 'could not count shipments');
	$row = db_fetch($result);
	return (int)$row['cnt'];
}

// =====================================================================
// Shipment Package Management
// =====================================================================

/**
 * Add a sealed package to a shipment.
 *
 * Creates an operation line referencing the package.
 *
 * @param int $shipment_id Shipment operation ID.
 * @param int $package_id  Package ID to add.
 * @return array Result: ['success' => bool, 'message' => string].
 */
function add_package_to_shipment($shipment_id, $package_id) {
	$op = get_wh_operation($shipment_id);
	if (!$op || $op['op_type'] !== 'ship')
		return array('success' => false, 'message' => _('Invalid shipment.'));

	if (!in_array($op['op_status'], array('draft', 'ready')))
		return array('success' => false, 'message' => _('Can only add packages to draft or confirmed shipments.'));

	$pkg = get_package($package_id);
	if (!$pkg)
		return array('success' => false, 'message' => _('Package not found.'));

	if ($pkg['status'] !== 'sealed')
		return array('success' => false, 'message' => _('Only sealed packages can be added to a shipment.'));

	// Check if package is already in this shipment
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "wh_operation_lines "
		. "WHERE op_id=" . (int)$shipment_id . " AND package_id=" . (int)$package_id;
	$result = db_query($sql, 'could not check shipment package');
	$row = db_fetch($result);
	if ((int)$row['cnt'] > 0)
		return array('success' => false, 'message' => _('Package is already in this shipment.'));

	// Check if package is in another active shipment
	$sql = "SELECT op.op_id FROM " . TB_PREF . "wh_operation_lines ol "
		. "INNER JOIN " . TB_PREF . "wh_operations op ON ol.op_id = op.op_id "
		. "WHERE op.op_type='ship' AND op.op_status NOT IN ('cancelled','done') "
		. "AND ol.package_id=" . (int)$package_id
		. " AND op.op_id <> " . (int)$shipment_id;
	$result = db_query($sql, 'could not check package in other shipment');
	$existing = db_fetch($result);
	if ($existing)
		return array('success' => false, 'message' => sprintf(
			_('Package is already assigned to shipment #%d.'), (int)$existing['op_id']
		));

	// Add a summary line for the package (aggregate package contents)
	$total_qty = get_package_total_qty($package_id);
	add_wh_operation_line(
		$shipment_id,
		'',               // no specific stock_id for package-level line
		$total_qty,       // qty_planned
		0,                // qty_done
		$pkg['current_loc_id'], // from_loc_id
		null,             // to_loc_id
		null,             // batch_id
		null,             // serial_id
		$package_id,      // package_id
		0                 // unit_cost
	);

	return array('success' => true, 'message' => sprintf(
		_('Package %s added to shipment.'), $pkg['package_code']
	));
}

/**
 * Remove a package from a shipment.
 *
 * @param int $shipment_id Shipment operation ID.
 * @param int $package_id  Package ID to remove.
 * @return array Result: ['success' => bool, 'message' => string].
 */
function remove_package_from_shipment($shipment_id, $package_id) {
	$op = get_wh_operation($shipment_id);
	if (!$op || $op['op_type'] !== 'ship')
		return array('success' => false, 'message' => _('Invalid shipment.'));

	if (!in_array($op['op_status'], array('draft', 'ready')))
		return array('success' => false, 'message' => _('Can only remove packages from draft or confirmed shipments.'));

	$sql = "SELECT line_id FROM " . TB_PREF . "wh_operation_lines WHERE op_id=" . (int)$shipment_id . " AND package_id=" . (int)$package_id;
	if (!db_num_rows(db_query($sql, 'could not check shipment package')))
		return array('success' => false, 'message' => _('The package was not added to this shipment.'));

	// Each line is removed under the writer fence (a retained line refuses and throws).
	warehouse_operation_lines_each($shipment_id, function($pkg_line_id) {
		return "DELETE FROM " . TB_PREF . "wh_operation_lines WHERE line_id=" . (int)$pkg_line_id;
	}, 'could not remove package from shipment', ' AND package_id=' . (int)$package_id, true);


	return array('success' => true, 'message' => _('Package removed from shipment.'));
}

/**
 * SQL condition for the packages of a shipment: those that were added to it and, for the shipping task of a delivery,
 * those that the delivery was packed into.
 *
 * @param int $shipment_id Shipment operation ID.
 * @return string Condition on wh_packages p
 */
function get_shipment_package_condition($shipment_id) {
	return "(p.package_id IN (SELECT ol.package_id FROM " . TB_PREF . "wh_operation_lines ol WHERE ol.op_id=" . (int)$shipment_id . " AND ol.package_id IS NOT NULL)"
		. " OR (p.status <> 'cancelled' AND p.package_id IN (SELECT ol.package_id FROM " . TB_PREF . "wh_operations ship"
		. " INNER JOIN " . TB_PREF . "wh_operations pack ON pack.op_type='pack' AND pack.op_status <> 'cancelled'"
		. " AND pack.source_doc_type = ship.source_doc_type AND pack.source_doc_no = ship.source_doc_no"
		. " INNER JOIN " . TB_PREF . "wh_operation_lines ol ON ol.op_id = pack.op_id"
		. " WHERE ship.op_id=" . (int)$shipment_id . " AND ship.source_doc_type=" . ST_CUSTDELIVERY . " AND ol.package_id IS NOT NULL)))";
}

/**
 * Get packages in a shipment.
 *
 * @param int  $shipment_id Shipment operation ID.
 * @param bool $lock        Lock the packages until the transaction ends.
 * @return resource DB result. was_added is 0 for a package that belongs to the shipment through its delivery;
 *                  content_qty is what it holds now.
 */
function get_shipment_packages($shipment_id, $lock = false) {
	$sql = "SELECT p.package_id, p.package_code, p.package_type, p.status AS package_status,
			p.weight, p.carrier, p.tracking_number,
			(SELECT COALESCE(SUM(pc.qty), 0) FROM " . TB_PREF . "wh_package_contents pc WHERE pc.package_id = p.package_id) AS content_qty,
			EXISTS (SELECT 1 FROM " . TB_PREF . "wh_operation_lines own WHERE own.op_id=" . (int)$shipment_id . " AND own.package_id = p.package_id) AS was_added,
			wl.loc_name AS location_name, wl.loc_code AS location_code
		FROM " . TB_PREF . "wh_packages p
		LEFT JOIN " . TB_PREF . "wh_locations wl ON p.current_loc_id = wl.loc_id
		WHERE " . get_shipment_package_condition($shipment_id)
		. " ORDER BY p.package_id" . ($lock ? " FOR UPDATE" : "");
	return db_query($sql, 'could not get shipment packages');
}

/**
 * Count packages in a shipment.
 *
 * @param int $shipment_id Shipment operation ID.
 * @return int Package count.
 */
function count_shipment_packages($shipment_id) {
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "wh_packages p WHERE " . get_shipment_package_condition($shipment_id);
	$result = db_query($sql, 'could not count shipment packages');
	$row = db_fetch($result);
	return (int)$row['cnt'];
}

/**
 * Why the packages of a shipment cannot leave, or an empty string. Call it inside the shipping transaction.
 *
 * @param int   $shipment_id Shipment operation ID.
 * @param array $packages    Receives the packages that leave now. One that already left with another shipment is not repeated.
 * @return string
 */
function shipment_package_refusal($shipment_id, &$packages) {
	$packages = array();
	$found = 0;
	$result = get_shipment_packages($shipment_id, true);
	while ($pkg = db_fetch($result)) {
		$found++;
		if (!$pkg['was_added'] && in_array($pkg['package_status'], array('shipped', 'delivered')))
			continue;
		if ($pkg['package_status'] !== 'sealed' || $pkg['content_qty'] <= 0)
			return sprintf(_('Package %s is not sealed or is empty. Seal it again or remove it from the shipment.'), $pkg['package_code']);
		$other = db_fetch(db_query("SELECT op.op_id FROM " . TB_PREF . "wh_operation_lines ol INNER JOIN " . TB_PREF . "wh_operations op ON op.op_id = ol.op_id
			WHERE op.op_type='ship' AND op.op_status IN ('draft','ready','in_progress') AND ol.package_id=" . (int)$pkg['package_id']
			. " AND op.op_id <> " . (int)$shipment_id . " LIMIT 1", 'could not check package in other shipment'));
		if ($other)
			return sprintf(_('Package %s is already assigned to shipment #%d.'), $pkg['package_code'], $other['op_id']);
		$packages[] = $pkg;
	}
	return $found ? '' : _('This shipment has no packages. Add packages first.');
}

/**
 * Finish the shipping tasks of deliveries once all their packages have left.
 *
 * @param array $package_ids Packages that were just shipped
 */
function complete_shipped_deliveries($package_ids) {
	if (!$package_ids)
		return;
	$result = db_query("SELECT DISTINCT ship.op_id FROM " . TB_PREF . "wh_operation_lines ol
		INNER JOIN " . TB_PREF . "wh_operations pack ON pack.op_id = ol.op_id AND pack.op_type='pack' AND pack.op_status='done' AND pack.source_doc_type=" . ST_CUSTDELIVERY . "
		INNER JOIN " . TB_PREF . "wh_operations ship ON ship.op_type='ship' AND ship.op_status IN ('draft','ready','in_progress')
			AND ship.source_doc_type = pack.source_doc_type AND ship.source_doc_no = pack.source_doc_no
		WHERE ol.package_id IN (" . implode(',', array_map('intval', $package_ids)) . ")", 'could not find the deliveries of the packages');
	while ($task = db_fetch($result)) {
		$waiting = false;
		$rows = get_shipment_packages($task['op_id']);
		while ($pkg = db_fetch($rows))
			$waiting = $waiting || !in_array($pkg['package_status'], array('shipped', 'delivered'));
		if (!$waiting && !get_unfinished_packing($task['op_id']))
			complete_wh_operation($task['op_id']);
	}
}

/**
 * Pack operation of a delivery that is still open while its shipping task is to be finished.
 *
 * @param int $shipment_id Shipment operation ID.
 * @return int Pack operation ID, or 0
 */
function get_unfinished_packing($shipment_id) {
	$row = db_fetch(db_query("SELECT pack.op_id FROM " . TB_PREF . "wh_operations ship INNER JOIN " . TB_PREF . "wh_operations pack
			ON pack.op_type='pack' AND pack.op_status IN ('draft','ready','in_progress')
			AND pack.source_doc_type = ship.source_doc_type AND pack.source_doc_no = ship.source_doc_no
		WHERE ship.op_id=" . (int)$shipment_id . " AND ship.source_doc_type=" . ST_CUSTDELIVERY . " LIMIT 1", 'could not check packing'));
	return $row ? (int)$row['op_id'] : 0;
}

// =====================================================================
// Shipment Lifecycle
// =====================================================================

/**
 * Confirm a shipment — mark as ready for dispatch.
 *
 * @param int $shipment_id Shipment operation ID.
 * @return array Result: ['success' => bool, 'message' => string].
 */
function confirm_shipment($shipment_id) {
	$op = get_wh_operation($shipment_id);
	if (!$op || $op['op_type'] !== 'ship')
		return array('success' => false, 'message' => _('Invalid shipment.'));

	if ($op['op_status'] !== 'draft')
		return array('success' => false, 'message' => _('Only draft shipments can be confirmed.'));

	$pkg_count = count_shipment_packages($shipment_id);
	if ($pkg_count === 0)
		return array('success' => false, 'message' => _('Cannot confirm an empty shipment. Add packages first.'));

	begin_transaction();
	$refusal = shipment_package_refusal($shipment_id, $packages);
	if ($refusal !== '') {
		cancel_transaction();
		return array('success' => false, 'message' => $refusal);
	}
	update_wh_operation_status($shipment_id, 'ready');
	commit_transaction();

	return array('success' => true, 'message' => sprintf(
		_('Shipment #%d confirmed with %d package(s).'), $shipment_id, $pkg_count
	));
}

/**
 * Ship a shipment — update all packages to shipped status, record ship date.
 *
 * @param int    $shipment_id    Shipment operation ID.
 * @param string $carrier        Carrier name (override).
 * @param string $tracking       Master tracking number (override).
 * @return array Result: ['success' => bool, 'message' => string].
 */
function ship_shipment($shipment_id, $carrier = '', $tracking = '') {
	begin_transaction();

	$op = db_fetch(db_query("SELECT * FROM " . TB_PREF . "wh_operations WHERE op_id=" . (int)$shipment_id . " FOR UPDATE", 'could not lock shipment'));
	if (!$op || $op['op_type'] !== 'ship')
		$refusal = _('Invalid shipment.');
	elseif (!in_array($op['op_status'], array('ready', 'in_progress')))
		$refusal = _('Only confirmed shipments can be shipped.');
	elseif ($unfinished = get_unfinished_packing($shipment_id))
		$refusal = sprintf(_('Finish pack operation #%d of this delivery first.'), $unfinished);
	else
		$refusal = shipment_package_refusal($shipment_id, $packages);
	if ($refusal !== '') {
		cancel_transaction();
		return array('success' => false, 'message' => $refusal);
	}

	// Update all packages in this shipment to shipped
	$shipped = array();
	foreach ($packages as $pkg_row) {
		try {
			$result = ship_package((int)$pkg_row['package_id'], $carrier, $tracking);
		} catch (DimensionFinancialReferenceWriteException $e) {
			// The fence has already rolled the whole shipment back.
			cancel_transaction();
			return array('success' => false, 'message' => _("The shipment could not be shipped: a package's retained tracking metadata could not be certified."));
		}
		if (!$result['success']) {
			cancel_transaction();
			return $result;
		}
		$shipped[] = (int)$pkg_row['package_id'];
		// The contents may have changed since the package was added.
		if ($pkg_row['was_added'])
			warehouse_operation_lines_each($shipment_id, function($ship_line_id) use ($pkg_row) {
				return "UPDATE " . TB_PREF . "wh_operation_lines SET qty_planned=" . (float)$pkg_row['content_qty'] . " WHERE line_id=" . (int)$ship_line_id;
			}, 'could not update shipped quantity', ' AND package_id=' . (int)$pkg_row['package_id']);
	}
	$pkg_count = count_shipment_packages($shipment_id);

	// Update carrier/tracking if provided
	if (!empty($carrier) || !empty($tracking)) {
		$custom_str = $op['custom_data'];
		$custom = !empty($custom_str) ? json_decode($custom_str, true) : array();
		if (!is_array($custom)) $custom = array();
		if (!empty($carrier))
			$custom['carrier'] = $carrier;
		if (!empty($tracking))
			$custom['tracking_number'] = $tracking;
		$custom['shipped_at'] = date('Y-m-d H:i:s');

				$custom_text = json_encode($custom);
		$sql = "UPDATE " . TB_PREF . "wh_operations SET custom_data="
			. db_escape_json($custom_text)
			. " WHERE op_id=" . (int)$shipment_id;
		warehouse_config_dimension_guard('wh_operations', (int)$shipment_id, array('custom_data' => $custom_text), function() use ($sql) {
			return db_query($sql, 'could not update shipment custom data') ? true : false;
		});

	}

	// Complete all operation lines
		warehouse_operation_lines_each($shipment_id, function($ship_line_id) {
		return "UPDATE " . TB_PREF . "wh_operation_lines SET qty_done = qty_planned WHERE line_id=" . (int)$ship_line_id;
	}, 'could not complete shipment lines');


	// Mark shipment as done
	update_wh_operation_status($shipment_id, 'done');
	complete_shipped_deliveries($shipped);

	if (!commit_transaction()) {
		cancel_transaction();
		return array('success' => false, 'message' => _('The shipment could not be shipped.'));
	}

	return array('success' => true, 'message' => sprintf(
		_('Shipment #%d shipped with %d package(s).'), $shipment_id, $pkg_count
	));
}

/**
 * Cancel a shipment — remove package associations.
 *
 * @param int $shipment_id Shipment operation ID.
 * @return array Result: ['success' => bool, 'message' => string].
 */
function cancel_shipment($shipment_id) {
	$op = get_wh_operation($shipment_id);
	if (!$op || $op['op_type'] !== 'ship')
		return array('success' => false, 'message' => _('Invalid shipment.'));

	if ($op['op_status'] === 'done')
		return array('success' => false, 'message' => _('Cannot cancel a completed shipment.'));

	begin_transaction();

	// Remove operation lines (package references)
		warehouse_operation_lines_each($shipment_id, function($cancel_line_id) {
		return "DELETE FROM " . TB_PREF . "wh_operation_lines WHERE line_id=" . (int)$cancel_line_id;
	}, 'could not remove shipment lines', '', true);


	// Cancel the operation
	update_wh_operation_status($shipment_id, 'cancelled');

	commit_transaction();

	return array('success' => true, 'message' => sprintf(_('Shipment #%d cancelled.'), $shipment_id));
}

// =====================================================================
// Summary & Statistics
// =====================================================================

/**
 * Get shipment status summary counts.
 *
 * @return array Associative array of status => count.
 */
function get_shipment_status_summary() {
	$summary = array(
		'draft'       => 0,
		'ready'       => 0,
		'in_progress' => 0,
		'done'        => 0,
		'cancelled'   => 0,
	);

	$sql = "SELECT op_status, COUNT(*) AS cnt FROM " . TB_PREF . "wh_operations "
		. "WHERE op_type='ship' GROUP BY op_status";
	$result = db_query($sql, 'could not get shipment status summary');
	while ($row = db_fetch($result)) {
		if (isset($summary[$row['op_status']]))
			$summary[$row['op_status']] = (int)$row['cnt'];
	}

	return $summary;
}

/**
 * Get available sealed packages not yet assigned to any active shipment.
 *
 * @param string $warehouse_loc_code Filter by warehouse. Empty for all.
 * @return resource DB result.
 */
function get_packages_available_for_shipping($warehouse_loc_code = '') {
	$where = array(
		"p.status = 'sealed'",
	);

	// Exclude packages already in active shipments
	$where[] = "p.package_id NOT IN (
		SELECT ol.package_id FROM " . TB_PREF . "wh_operation_lines ol
		INNER JOIN " . TB_PREF . "wh_operations op ON ol.op_id = op.op_id
		WHERE op.op_type='ship' AND op.op_status NOT IN ('cancelled','done')
		AND ol.package_id IS NOT NULL
	)";

	if (!empty($warehouse_loc_code)) {
		$where[] = "p.current_loc_id IN (
			SELECT loc_id FROM " . TB_PREF . "wh_locations
			WHERE warehouse_loc_code=" . db_escape($warehouse_loc_code)
		. ")";
	}

	$sql = "SELECT p.*, wl.loc_name AS location_name,
			(SELECT COUNT(*) FROM " . TB_PREF . "wh_package_contents pc WHERE pc.package_id = p.package_id) AS item_count,
			(SELECT COALESCE(SUM(pc2.qty), 0) FROM " . TB_PREF . "wh_package_contents pc2 WHERE pc2.package_id = p.package_id) AS total_qty
		FROM " . TB_PREF . "wh_packages p
		LEFT JOIN " . TB_PREF . "wh_locations wl ON p.current_loc_id = wl.loc_id
		WHERE " . implode(' AND ', $where)
		. " ORDER BY p.created_at ASC";
	return db_query($sql, 'could not get packages available for shipping');
}

/**
 * Delete a shipment operation. Refused while the shipment retains a Tracking reference (closed or orphan included).
 * The caller checks that the shipment is a draft without packages. The shipping task of a delivery is not removed here:
 * it goes with its delivery.
 *
 * @param int $op_id Shipment operation id
 * @return bool True when the shipment was deleted
 */
function delete_draft_shipment_operation($op_id)
{
	$sql = "DELETE FROM " . TB_PREF . "wh_operations WHERE op_id=" . (int)$op_id . " AND op_type='ship'";
	return warehouse_config_dimension_write('wh_operations', (int)$op_id, array(), function() use ($sql) {
		return db_query($sql, 'could not delete shipment') ? true : false;
	}, true) ? true : false;
}
