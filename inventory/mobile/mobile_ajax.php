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
require_once __DIR__ . '/../includes/db/traceability_tracking_db.inc';

/**
 * Mobile Scanner AJAX Endpoint
 *
 * Handles server-side operations for mobile warehouse pages:
 *   - scan_lookup: Barcode/serial/batch/bin lookup
 *   - confirm_receive: Confirm receipt of item into bin
 *   - confirm_ship: Confirm serial selection for delivery
 *   - confirm_transfer: Confirm bin-to-bin transfer
 *   - count_line: Submit a cycle count line
 *   - serial_lookup: Quick serial info lookup
 *   - confirm_putaway: Confirm putaway to bin
 *   - confirm_pick: Confirm pick from bin
 *
 * All responses are JSON. Requires valid session.
 */

$page_security = 'SA_OPEN';
$path_to_root = '../..';

// Buffer any HTML error output from session/CSRF checks so it doesn't
// corrupt the JSON response body.
ob_start();

include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/db/connect_db.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/inventory/includes/db/items_db.inc');
include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');
include_once($path_to_root . '/inventory/includes/db/serial_batch_db.inc');
include_once($path_to_root . '/inventory/includes/gs1_standards.inc');
include_once($path_to_root . '/inventory/warehouse/includes/db/warehouse_locations_db.inc');
include_once($path_to_root . '/inventory/warehouse/includes/db/warehouse_operations_db.inc');
include_once($path_to_root . '/inventory/warehouse/includes/warehouse_operations.inc');

// Load optional DB modules
$counting_db = $path_to_root . '/inventory/warehouse/includes/db/warehouse_counting_db.inc';
if (file_exists($counting_db))
	include_once($counting_db);

$transfers_db = $path_to_root . '/inventory/warehouse/includes/db/warehouse_transfers_db.inc';
if (file_exists($transfers_db))
	include_once($transfers_db);

$picking_db = $path_to_root . '/inventory/warehouse/includes/db/warehouse_picking_db.inc';
if (file_exists($picking_db))
	include_once($picking_db);

header('Content-Type: application/json; charset=utf-8');
header('Cache-Control: no-cache, no-store, must-revalidate');

/**
 * Emit a clean JSON response, discarding any buffered page/session output.
 *
 * @param array       $response
 * @param string|null $status_header
 * @return void
 */
function mobile_emit_json($response, $status_header = null) {
	while (ob_get_level() > 0) {
		ob_end_clean();
	}

	if ($status_header !== null)
		header($status_header);

	global $messages;
	$messages = array();
	echo json_encode($response);
	exit();
}

$action = '';
if (isset($_POST['action']))
	$action = trim($_POST['action']);
elseif (isset($_GET['action']))
	$action = trim($_GET['action']);

if (empty($action)) {
	mobile_emit_json(array('success' => false, 'error' => 'No action specified'));
}

/**
 * Resolve required security areas for a given mobile AJAX action.
 *
 * @param string $action
 * @return array
 */
function mobile_get_action_security_areas($action) {
	$action_security_map = array(
		'scan_lookup' => array('SA_WAREHOUSE_OPERATIONS', 'SA_DISPATCH_OPERATIONS', 'SA_LOCATIONTRANSFER', 'SA_WAREHOUSE_CYCLE_COUNT', 'SA_WAREHOUSE_PICKING', 'SA_SERIALINQUIRY'),
		'confirm_receive' => array('SA_WAREHOUSE_OPERATIONS'),
		'confirm_ship' => array('SA_DISPATCH_OPERATIONS'),
		'confirm_transfer' => array('SA_LOCATIONTRANSFER'),
		'count_line' => array('SA_WAREHOUSE_CYCLE_COUNT'),
		'serial_lookup' => array('SA_SERIALINQUIRY'),
		'confirm_putaway' => array('SA_WAREHOUSE_OPERATIONS'),
		'confirm_pick' => array('SA_WAREHOUSE_PICKING'),
		'get_pending_picks' => array('SA_WAREHOUSE_PICKING'),
		'get_pending_counts' => array('SA_WAREHOUSE_CYCLE_COUNT'),
		'get_bin_contents' => array('SA_WAREHOUSE_OPERATIONS', 'SA_LOCATIONTRANSFER', 'SA_WAREHOUSE_PICKING', 'SA_WAREHOUSE_CYCLE_COUNT'),
	);

	return isset($action_security_map[$action]) ? $action_security_map[$action] : array();
}

/**
 * Check whether current user has access to at least one security area.
 *
 * @param array $security_areas
 * @return bool
 */
function mobile_user_has_any_access($security_areas) {
	if (empty($security_areas))
		return false;

	foreach ($security_areas as $security_area) {
		if (user_check_access($security_area))
			return true;
	}

	return false;
}

$required_security_areas = mobile_get_action_security_areas($action);
if (!mobile_user_has_any_access($required_security_areas)) {
	mobile_emit_json(array(
		'success' => false,
		'error' => _('Access denied for this mobile action')
	), 'HTTP/1.1 403 Forbidden');
}

$response = array('success' => false, 'error' => 'Unknown action');

try {
switch ($action) {

	case 'scan_lookup':
		$response = mobile_scan_lookup();
		break;

	case 'confirm_receive':
		$response = mobile_confirm_receive();
		break;

	case 'confirm_ship':
		$response = mobile_confirm_ship();
		break;

	case 'confirm_transfer':
		$response = mobile_confirm_transfer();
		break;

	case 'count_line':
		$response = mobile_count_line();
		break;

	case 'serial_lookup':
		$response = mobile_serial_lookup();
		break;

	case 'confirm_putaway':
		$response = mobile_confirm_putaway();
		break;

	case 'confirm_pick':
		$response = mobile_confirm_pick();
		break;

	case 'get_pending_picks':
		$response = mobile_get_pending_picks();
		break;

	case 'get_pending_counts':
		$response = mobile_get_pending_counts();
		break;

	case 'get_bin_contents':
		$response = mobile_get_bin_contents();
		break;
}
} catch (Throwable $e) {
	$response = array('success' => false, 'error' => $e->getMessage());
}

mobile_emit_json($response);

// ======================================================================
// Action handlers
// ======================================================================

/**
 * Scan lookup — identify barcode content (item, serial, batch, or bin location).
 *
 * @return array JSON response
 */
function mobile_scan_lookup() {
	$scan = isset($_POST['scan']) ? trim($_POST['scan']) : '';
	if (empty($scan))
		return array('success' => false, 'error' => _('No scan data'));

	$result = array('success' => true, 'scan' => $scan, 'matches' => array());

	// 1. Try GS1 parse
	$gs1 = parse_gs1_barcode($scan);
	if (!empty($gs1)) {
		$result['gs1'] = $gs1;
		if (isset($gs1['21']))
			$result['matches'] = mobile_serial_matches($gs1['21']);
		if (isset($gs1['10']))
			$result['matches'] = array_merge($result['matches'], mobile_batch_matches($gs1['10']));
		if (!empty($result['matches']))
			return $result;
	}

	// 2. Try serial number exact match, then 3. batch number exact match
	$result['matches'] = mobile_serial_matches($scan);
	if (!$result['matches'])
		$result['matches'] = mobile_batch_matches($scan);
	if ($result['matches'])
		return $result;

	// 4. Try bin location code
	$bin = get_warehouse_location_by_code($scan, mobile_scan_field('loc_code'));
	if ($bin) {
		$result['matches'][] = array(
			'type' => 'bin',
			'loc_id' => $bin['loc_id'],
			'loc_code' => $bin['loc_code'],
			'loc_name' => $bin['loc_name'],
			'can_store_stock' => (bool)get_active_storable_bin($bin['loc_id']),
		);
		return $result;
	}

	// 5. Try item stock_id
	$item = stock_master_entity::find($scan);
	if ($item) {
		$result['matches'][] = array(
			'type' => 'item',
			'stock_id' => $item['stock_id'],
			'description' => $item['description'],
			'units' => $item['units'],
			'track_by' => $item['track_by'],
		);
		return $result;
	}

	$result['success'] = false;
	$result['error'] = sprintf(_('No match found for "%s"'), $scan);
	return $result;
}

/**
 * Serial numbers with a scanned code, one entry for each item that uses it.
 *
 * @param string $serial_no Serial number
 * @return array
 */
function mobile_serial_matches($serial_no) {
	$matches = array();
	foreach (get_serial_numbers_by_code($serial_no) as $serial)
		$matches[] = array(
			'type' => 'serial',
			'serial_id' => $serial['id'],
			'serial_no' => $serial['serial_no'],
			'stock_id' => $serial['stock_id'],
			'description' => (string)$serial['item_description'],
			'track_by' => $serial['track_by'] ? $serial['track_by'] : 'serial',
			'status' => $serial['status'],
			'loc_code' => $serial['loc_code'],
			'wh_loc_id' => $serial['wh_loc_id'],
		);
	return $matches;
}

/**
 * Lots with a scanned number, one entry for each item that uses it.
 *
 * @param string $batch_no Lot number
 * @return array
 */
function mobile_batch_matches($batch_no) {
	$matches = array();
	foreach (get_stock_batches_by_code($batch_no) as $batch)
		$matches[] = array(
			'type' => 'batch',
			'batch_id' => $batch['id'],
			'batch_no' => $batch['batch_no'],
			'stock_id' => $batch['stock_id'],
			'description' => (string)$batch['item_description'],
			'track_by' => $batch['track_by'] ? $batch['track_by'] : 'batch',
			'status' => $batch['status'],
			'expiry_date' => $batch['expiry_date'],
		);
	return $matches;
}

/**
 * Check whether a scalar value contains ASCII control characters.
 *
 * @param mixed $value
 * @return bool
 */
function mobile_has_control_chars($value) {
	if (!is_scalar($value))
		return true;

	return preg_match('/[\x00-\x1F\x7F]/', (string)$value) === 1;
}

/**
 * Validate positive numeric input and reject non-finite values.
 *
 * @param mixed $value
 * @param float|null $normalized_value
 * @return bool
 */
function mobile_parse_positive_numeric($value, &$normalized_value) {
	$normalized_value = null;

	if (!is_scalar($value))
		return false;

	$trimmed = trim((string)$value);
	if ($trimmed === '' || !is_numeric($trimmed))
		return false;

	$parsed = (float)$trimmed;
	if (is_nan($parsed) || is_infinite($parsed) || $parsed <= 0)
		return false;

	$normalized_value = $parsed;
	return true;
}

/**
 * Validate stock item code and load active item master row.
 *
 * @param mixed $stock_id_raw
 * @param array|null $item_row
 * @return array
 */
function mobile_validate_stock_item($stock_id_raw, &$item_row) {
	$item_row = null;

	if (!is_scalar($stock_id_raw))
		return array('success' => false, 'error' => _('Invalid item code'));

	$stock_id = trim((string)$stock_id_raw);
	if ($stock_id === '')
		return array('success' => false, 'error' => _('Item is required'));

	if (mobile_has_control_chars($stock_id))
		return array('success' => false, 'error' => _('Invalid item code format'));

	$item = stock_master_entity::find($stock_id);
	if (!$item || (isset($item['inactive']) && (int)$item['inactive'] !== 0))
		return array('success' => false, 'error' => sprintf(_('Item "%s" not found'), $stock_id));

	$item_row = $item;
	return array('success' => true, 'stock_id' => $stock_id);
}

/** Confirm a scan and its stock effects in one transaction. */
function mobile_confirm_transaction($callback) {
	$error = array('success' => false, 'error' => _('Could not save the scan. Check the task before retrying.'));
	if (!begin_transaction())
		return $error;
	try {
		$result = $callback();
		if ($result['success'] && commit_transaction())
			return $result;
		cancel_transaction();
		return $result['success'] ? $error : $result;
	} catch (Throwable $exception) {
		cancel_transaction();
		throw $exception;
	}
}

/** Read one scanner field without coercing a malformed value. */
function mobile_scan_field($key) {
	return isset($_POST[$key]) && is_scalar($_POST[$key]) ? trim((string)$_POST[$key]) : '';
}

/** Match the operator's selection to the current locked line. */
function mobile_selected_line($type) {
	$line = db_fetch(mobile_operation_lines($type, mobile_scan_field('line_id')));
	if (!$line || $line['site'] !== mobile_scan_field('loc_code') || $line['stock_id'] !== mobile_scan_field('stock_id')
		|| !is_numeric(mobile_scan_field('expected_done')) || (float)$line['qty_done'] !== (float)mobile_scan_field('expected_done'))
		return false;
	return $line;
}

/** Record only the quantity scanned on this locked task line. */
function mobile_record_line_progress($line, $qty) {
	update_wh_operation_line_done($line['line_id'], round($line['qty_done'] + $qty, 4));
	$totals = get_wh_operation_completion($line['op_id']);
	update_wh_operation_status($line['op_id'], 'in_progress'); // Keeps the time at which somebody worked on it.
	if ($totals && !$totals['open_lines'])
		update_wh_operation_status($line['op_id'], 'done');
}

/** Only final storage adds bin stock. The GRN already posted the site and tracking movements. */
function mobile_complete_putaway_operation_lines($line, $qty, $expiry) {
	$refusal = \Notrinos\Warehouse\PutawayTasks::store($line, $line['site'], $qty, $expiry);
	return $refusal === '' ? array('success' => true) : array('success' => false, 'error' => $refusal);
}

/**
 * Validate destination/source bin and ensure the location is active and storable.
 *
 * @param mixed $bin_loc_id_raw
 * @param int|null $bin_loc_id
 * @return array
 */
function mobile_validate_storable_bin($bin_loc_id_raw, &$bin_loc_id) {
	$bin_loc_id = 0;

	if (!is_scalar($bin_loc_id_raw))
		return array('success' => false, 'error' => _('Invalid bin value'));

	$parsed_bin = (int)$bin_loc_id_raw;
	if ($parsed_bin <= 0)
		return array('success' => false, 'error' => _('Bin is required'));

	$bin = get_active_storable_bin($parsed_bin);
	if (!$bin)
		return array('success' => false, 'error' => _('Bin not found or inactive'));

	$bin_loc_id = (int)$bin['loc_id'];
	return array('success' => true, 'bin' => $bin);
}

/**
 * Check whether a tracking mode requires serial capture.
 *
 * @param string $track_by Item tracking mode.
 * @return bool
 */
function mobile_item_has_serial_tracking($track_by) {
	return in_array($track_by, array('serial', 'serial_batch', 'both'));
}

/**
 * Check whether a tracking mode requires batch capture.
 *
 * @param string $track_by Item tracking mode.
 * @return bool
 */
function mobile_item_has_batch_tracking($track_by) {
	return in_array($track_by, array('batch', 'serial_batch', 'both'));
}

/**
 * Validate tracked input requirements for mobile warehouse actions.
 *
 * @param array  $stock_item   Active item master row.
 * @param float  $qty          Requested quantity.
 * @param string $serial_no    Serial number input.
 * @param string $batch_no     Batch number input.
 * @param string $action_label Action label for error text.
 * @return array
 */
function mobile_validate_tracking_payload($stock_item, $qty, $serial_no, $batch_no, $action_label) {
	$track_by = isset($stock_item['track_by']) && is_scalar($stock_item['track_by'])
		? trim((string)$stock_item['track_by']) : 'none';
	$stock_id = isset($stock_item['stock_id']) ? $stock_item['stock_id'] : '';
	$requires_serial = mobile_item_has_serial_tracking($track_by);
	$requires_batch = mobile_item_has_batch_tracking($track_by);

	if ($requires_serial && abs((float)$qty - 1.0) > 0.000001) {
		return array(
			'success' => false,
			'error' => sprintf(_('Serial-tracked %s requires quantity 1'), $action_label),
		);
	}

	if ($requires_serial && $serial_no === '') {
		return array(
			'success' => false,
			'error' => sprintf(_('Serial number is required for item "%s".'), $stock_id),
		);
	}

	if ($requires_batch && $batch_no === '') {
		return array(
			'success' => false,
			'error' => sprintf(_('Batch number is required for item "%s".'), $stock_id),
		);
	}

	return array(
		'success' => true,
		'track_by' => $track_by,
		'requires_serial' => $requires_serial,
		'requires_batch' => $requires_batch,
	);
}

/** Confirm receipt into staging without adding available stock. */
function mobile_confirm_receive() {
	return mobile_confirm_transaction(function() { return mobile_confirm_inbound_line('receipt'); });
}

/** Confirm final storage after the preceding receipt and inspection steps. */
function mobile_confirm_putaway() {
	return mobile_confirm_transaction(function() { return mobile_confirm_inbound_line('putaway'); });
}

/** Match a scan to the outstanding GRN quantity and its tracking identities. */
function mobile_confirm_inbound_line($type) {
	$error = array('success' => false, 'error' => _('Check the open task, warehouse, item, tracking, bin and remaining quantity.'));
	$line = mobile_selected_line($type);
	if (!$line || (int)$line['to_loc_id'] !== (int)mobile_scan_field('bin_loc_id')
		|| !mobile_parse_positive_numeric(mobile_scan_field('qty'), $qty) || round($qty, 4) != $qty
		|| round($line['qty_done'] + $qty, 4) > $line['qty_planned'])
		return $error;

	$stock_id = $line['stock_id'];
	$part_refusal = \Notrinos\Inventory\WholeUnits::refusal($stock_id, $qty, $line['qty_planned'] - $line['qty_done']);
	if ($part_refusal !== '')
		return array('success' => false, 'error' => $part_refusal);
	$item_check = mobile_validate_stock_item($stock_id, $item);
	if (!$item_check['success'])
		return $item_check;
	$tracking = mobile_validate_tracking_payload($item, $qty, mobile_scan_field('serial_no'), mobile_scan_field('batch_no'), $type);
	if (!$tracking['success'])
		return $tracking;
	if ((bool)$line['serial_id'] !== $tracking['requires_serial'] || (bool)$line['batch_id'] !== $tracking['requires_batch']
		|| (string)$line['serial_no'] !== mobile_scan_field('serial_no') || (string)$line['batch_no'] !== mobile_scan_field('batch_no'))
		return $error;

	$grn = (int)$line['source_doc_no'];
	$items = mobile_lock_receipt_items($grn, $stock_id, $line['batch_id']);
	$received = 0;
	while ($row = db_fetch($items)) {
		if ($type === 'putaway' && !in_array($row['inspection_status'], array('none','pass','partial'), true))
			return array('success' => false, 'error' => _('Complete quality inspection before putaway.'));
		$received += $row['qty_recd'];
	}
	if ($received < $line['qty_planned'])
		return $error;

	$expiry = null;
	if ($line['batch_id']) {
		$batch = get_stock_batch_by_code($line['batch_no'], $stock_id);
		if (!$batch || $batch['id'] != $line['batch_id'] || ($type === 'putaway' && $batch['status'] !== 'active'))
			return $error;
		$expiry = $batch['expiry_date'];
	}
	if ($line['serial_id']) {
		$serial = get_serial_number_by_code($line['serial_no'], $stock_id);
		if (!$serial || $serial['id'] != $line['serial_id'] || $serial['grn_id'] != $grn || $serial['wh_loc_id']
			|| $serial['loc_code'] !== $line['site'] || $serial['batch_id'] != $line['batch_id']
			|| ($type === 'putaway' && $serial['status'] !== 'available'))
			return $error;
	}
	if ($type === 'receipt') {
		if (!$line['next_op_id'])
			return $error;
	} else {
		if (!tracking_can_release($stock_id, $line['serial_id'], $line['batch_id']))
			return $error;
		$result = mobile_complete_putaway_operation_lines($line, $qty, $expiry);
		if (!$result['success'])
			return $result;
	}
	mobile_record_line_progress($line, $qty);
	return array('success' => true, 'message' => sprintf($type === 'receipt' ? _('%s × %s received at %s') : _('%s × %s put away to %s'),
		$stock_id, number_format2($qty, get_qty_dec($stock_id)), $line['destination']));
}

/**
 * Confirm serial selection for outbound shipment.
 *
 * @return array JSON response
 */
function mobile_confirm_ship() {
	return mobile_confirm_transaction(function() {
		$line = mobile_selected_line('ship');
		$error = array('success' => false, 'error' => _('Scan the serial issued for this open delivery task.'));
		if (!$line || !$line['serial_id'] || $line['serial_no'] !== mobile_scan_field('serial_no'))
			return $error;
		if (mobile_serial_has_bin_stock($line['serial_id']))
			return $error;

		// Sales has already posted the issue, serial history and bin depletion.
		mobile_record_line_progress($line, 1);
		return array('success' => true, 'message' => sprintf(_('Serial %s shipped on delivery #%d'),
			$line['serial_no'], $line['source_doc_no']));
	});
}

/**
 * Confirm bin-to-bin transfer.
 *
 * @return array JSON response
 */
function mobile_confirm_transfer() {
	$scan_id = mobile_scan_field('scan_id');
	if (empty($_SESSION['mobile_transfer_forms'][$scan_id]))
		return array('success' => false, 'error' => _('Start a new transfer before confirming again.'));
	$result = mobile_confirm_transaction('mobile_move_bin_stock');
	if ($result['success'])
		unset($_SESSION['mobile_transfer_forms'][$scan_id]);
	return $result;
}

/** Lock both bins in a consistent order, then move only free stock of the scanned identity. */
function mobile_move_bin_stock() {
	$stock_id = mobile_scan_field('stock_id');
	$site = mobile_scan_field('loc_code');
	$from = (int)mobile_scan_field('from_bin_id');
	$to = (int)mobile_scan_field('to_bin_id');
	$serial_no = mobile_scan_field('serial_no');
	$batch_no = mobile_scan_field('batch_no');
	$error = array('success' => false, 'error' => _('Check warehouse, bins, tracking and available stock.'));
	if (!$from || !$to || $from === $to || !mobile_parse_positive_numeric(mobile_scan_field('qty'), $qty)
		|| round($qty, 4) != $qty)
		return $error;

	$bins = mobile_lock_transfer_bins($from, $to, $site);
	if (db_num_rows($bins) !== 2)
		return $error;

	$serial_id = $batch_id = null;
	if ($batch_no !== '') {
		$batch = mobile_lock_transfer_batch($batch_no, $stock_id);
		if (!$batch)
			return $error;
		$batch_id = $batch['id'];
	}
	if ($serial_no !== '') {
		$serial = mobile_lock_transfer_serial($serial_no, $stock_id, $site, $from);
		if (!$serial || $qty != 1 || $serial['batch_id'] != $batch_id)
			return $error;
		$serial_id = $serial['id'];
	}
	if (!tracking_can_release($stock_id, $serial_id, $batch_id))
		return $error;
	$source = mobile_lock_bin_stock($from, $stock_id, $batch_id, $serial_id);
	$target = mobile_lock_bin_stock($to, $stock_id, $batch_id, $serial_id);
	if (count($source) !== 1 || count($target) > 1)
		return $error;
	foreach (array_merge($source, $target) as $row) {
		if ($row['stock_status'] !== 'available' || $row['qty_reserved'] != 0 || $row['qty_on_hand'] < 0
			|| $row['qty_available'] != $row['qty_on_hand'])
			return $error;
	}
	if ($source[0]['qty_available'] < $qty || ($serial_id && ($source[0]['qty_on_hand'] != 1
		|| ($target && $target[0]['qty_on_hand'] != 0))))
		return $error;

	$part_refusal = \Notrinos\Inventory\WholeUnits::refusal($stock_id, $qty, $source[0]['qty_available']);
	if ($part_refusal !== '')
		return array('success' => false, 'error' => $part_refusal);
	$check = mobile_validate_stock_item($stock_id, $item);
	if (!$check['success'])
		return $check;
	$tracking = mobile_validate_tracking_payload($item, $qty, $serial_no, $batch_no, 'transfer');
	if (!$tracking['success'])
		return $tracking;
	if ($tracking['requires_serial'] !== (bool)$serial_id || $tracking['requires_batch'] !== (bool)$batch_id)
		return $error;
	$cap = check_can_store($to, $stock_id, $qty, null, null, $batch_id);
	if (!$cap['ok'])
		return array('success' => false, 'error' => implode(' ', $cap['errors']));

	$op = add_wh_operation('transfer', 'in_progress', null, null, null, $from, $to, null,
		$_SESSION['wa_current_user']->user, 5, null, _('Mobile bin transfer'));
	add_wh_operation_line($op, $stock_id, $qty, $qty, $from, $to, $batch_id, $serial_id);
	update_bin_stock($from, $stock_id, -$qty, $batch_id, $serial_id);
	update_bin_stock($to, $stock_id, $qty, $batch_id, $serial_id, $source[0]['expiry_date']);
	$reference = sprintf(_('Bin transfer #%d'), $op);
	if ($serial_id) {
		update_serial_bin($serial_id, $to);
		add_serial_movement($serial_id, ST_WH_INTERNAL_MOVE, $op, $site, $site, 'available', 'available', Today(), $reference);
	}
	if ($batch_id) {
		add_batch_movement($batch_id, ST_WH_INTERNAL_MOVE, $op, $site, $from, -$qty, Today(), $reference);
		add_batch_movement($batch_id, ST_WH_INTERNAL_MOVE, $op, $site, $to, $qty, Today(), $reference);
	}
	update_wh_operation_status($op, 'done');
	return array('success' => true, 'message' => sprintf(_('%s × %s moved from %s to %s'),
		$stock_id, number_format2($qty, get_qty_dec($stock_id)),
		get_warehouse_location($from)['loc_code'], get_warehouse_location($to)['loc_code']));
}

/**
 * Record what was counted in a bin. Counting the same goods again replaces the quantity.
 *
 * @return array JSON response
 */
function mobile_count_line() {
	$item_check = mobile_validate_stock_item(mobile_scan_field('stock_id'), $item);
	if (!$item_check['success'])
		return $item_check;
	$stock_id = $item_check['stock_id'];
	$counted = mobile_scan_field('counted_qty');
	if (!is_numeric($counted) || !((float)$counted >= 0 && (float)$counted <= 99999999999) || round((float)$counted, 4) != (float)$counted)
		return array('success' => false, 'error' => _('Enter the counted quantity, 0 or more.'));
	$counted = (float)$counted;
	$part_refusal = \Notrinos\Inventory\WholeUnits::refusal($stock_id, $counted);
	if ($part_refusal !== '')
		return array('success' => false, 'error' => $part_refusal);

	$batch_id = $serial_id = null;
	if (mobile_item_has_batch_tracking($item['track_by'])) {
		$batch = mobile_scan_field('batch_no') !== '' ? get_stock_batch_by_code(mobile_scan_field('batch_no'), $stock_id) : false;
		if (!$batch)
			return array('success' => false, 'tracked' => true, 'error' => sprintf(_('Enter the batch number of item "%s".'), $stock_id));
		$batch_id = (int)$batch['id'];
	}
	if (mobile_item_has_serial_tracking($item['track_by'])) {
		$serial = mobile_scan_field('serial_no') !== '' ? get_serial_number_by_code(mobile_scan_field('serial_no'), $stock_id) : false;
		if (!$serial)
			return array('success' => false, 'tracked' => true, 'error' => sprintf(_('Enter the serial number of item "%s".'), $stock_id));
		if ($counted != 0 && $counted != 1)
			return array('success' => false, 'tracked' => true, 'error' => _('Count 1 for a serial number that is in the bin, or 0.'));
		$serial_id = (int)$serial['id'];
	}

	$count_id = (int)mobile_scan_field('count_id');
	$line = record_cycle_count_scan($count_id, mobile_scan_field('loc_code'), (int)mobile_scan_field('bin_loc_id'), $stock_id, $counted, $batch_id, $serial_id);
	if (!$line)
		return array('success' => false, 'error' => _('Choose a count session in progress and a bin of its warehouse.'));

	$decimals = get_qty_dec($stock_id);
	if (cycle_count_hides_expected(get_cycle_count($count_id)))
		return array('success' => true, 'message' => sprintf(_('Counted %s: %s'), $stock_id, number_format2($counted, $decimals)));

	return array(
		'success' => true,
		'message' => sprintf(_('Counted %s: %s (system: %s, variance: %s)'), $stock_id, number_format2($counted, $decimals),
			number_format2($line['system_qty'], $decimals), number_format2($line['variance_qty'], $decimals)),
		'variance' => (float)$line['variance_qty'],
	);
}

/**
 * Quick serial number lookup — returns full serial detail.
 *
 * @return array JSON response
 */
function mobile_serial_lookup() {
	$serial_no = isset($_POST['serial_no']) ? trim($_POST['serial_no']) : '';
	$scan = isset($_POST['scan']) ? trim($_POST['scan']) : '';

	$search = !empty($serial_no) ? $serial_no : $scan;
	if (empty($search))
		return array('success' => false, 'error' => _('Serial number is required'));

	$serials = get_serial_numbers_by_code($search, mobile_scan_field('stock_id'));
	if (!$serials)
		return array('success' => false, 'error' => sprintf(_('Serial "%s" not found'), $search));
	// Several items can use the same code. The user names the item before any detail is shown.
	if (count($serials) > 1)
		return array('success' => true, 'matches' => mobile_serial_matches($search));
	$serial = $serials[0];
	$loc_name = $serial['bin_code'] ? $serial['bin_code'] . ' — ' . $serial['bin_name'] : '';

	// Get recent movements
	$movements = array();
	$movs = get_serial_movements($serial['id']);
	while (count($movements) < 5 && ($mov = db_fetch($movs))) {
		$movements[] = array(
			'date' => sql2date($mov['tran_date']),
			'type' => $mov['trans_type'] > 0 && isset($GLOBALS['systypes_array'][$mov['trans_type']])
				? $GLOBALS['systypes_array'][$mov['trans_type']] : _('Manual'),
			'from_status' => $mov['from_status'],
			'to_status' => $mov['to_status'],
			'from_loc' => $mov['from_loc'],
			'to_loc' => $mov['to_loc'],
			'reference' => $mov['reference'],
		);
	}

	return array(
		'success' => true,
		'serial' => array(
			'id' => $serial['id'],
			'serial_no' => $serial['serial_no'],
			'stock_id' => $serial['stock_id'],
			'item_description' => (string)$serial['item_description'],
			'status' => $serial['status'],
			'loc_code' => $serial['loc_code'],
			'location' => $loc_name,
			'wh_loc_id' => $serial['wh_loc_id'],
			'batch_id' => $serial['batch_id'],
			'supplier_id' => $serial['supplier_id'],
			'customer_id' => $serial['customer_id'],
			'purchase_date' => $serial['purchase_date'],
			'manufacturing_date' => $serial['manufacturing_date'],
			'expiry_date' => $serial['expiry_date'],
			'warranty_start' => $serial['warranty_start'],
			'warranty_end' => $serial['warranty_end'],
			'purchase_cost' => $serial['purchase_cost'],
			'notes' => $serial['notes'],
		),
		'movements' => $movements,
	);
}

/**
 * Record what was picked from the bin of a task line. The delivery already took the goods out of the bin when it was posted.
 *
 * @return array JSON response
 */
function mobile_confirm_pick() {
	$line = db_fetch(mobile_open_pick_lines(mobile_scan_field('loc_code'), (int)mobile_scan_field('line_id')));
	if (!$line)
		return array('success' => false, 'error' => _('This pick is closed or belongs to another warehouse. Load the picks again.'));
	if ($line['bin_code'] !== '' && strcasecmp($line['bin_code'], mobile_scan_field('bin_code')) !== 0)
		return array('success' => false, 'error' => sprintf(_('Scan bin %s to confirm this pick.'), $line['bin_code']));
	if ((string)$line['serial_no'] !== mobile_scan_field('serial_no'))
		return array('success' => false, 'error' => $line['serial_no'] ? sprintf(_('Scan serial %s, which was issued for this delivery.'), $line['serial_no']) : _('This item has no serial number on the task.'));
	if ((string)$line['batch_no'] !== mobile_scan_field('batch_no'))
		return array('success' => false, 'error' => $line['batch_no'] ? sprintf(_('Scan batch %s, which was issued for this delivery.'), $line['batch_no']) : _('This item has no batch number on the task.'));
	if (!mobile_parse_positive_numeric(mobile_scan_field('qty'), $qty) || !is_numeric(mobile_scan_field('expected_done')))
		return array('success' => false, 'error' => _('Enter the picked quantity.'));

	$result = confirm_pick_line($line['line_id'], $qty, (float)mobile_scan_field('expected_done'));
	return $result['success'] ? array('success' => true, 'message' => $result['message'], 'done' => $result['qty_picked'], 'open' => $result['shortfall'])
		: array('success' => false, 'error' => $result['message']);
}

/**
 * Get pending pick operations.
 *
 * @return array JSON response
 */
function mobile_get_pending_picks() {
	$loc_code = mobile_scan_field('loc_code');
	if ($loc_code === '')
		return array('success' => false, 'error' => _('Location code is required'));

	$picks = array();
	$lines = mobile_open_pick_lines($loc_code);
	while ($line = db_fetch($lines)) {
		$op_id = (int)$line['op_id'];
		if (!isset($picks[$op_id]))
			$picks[$op_id] = array('op_id' => $op_id, 'source_doc_no' => $line['source_doc_no'], 'wave_id' => $line['wave_id'], 'lines' => array());
		$picks[$op_id]['lines'][] = array(
			'line_id' => (int)$line['line_id'],
			'stock_id' => $line['stock_id'],
			'description' => $line['item_description'],
			'open' => round($line['qty_planned'] - $line['qty_done'], 4),
			'done' => (float)$line['qty_done'],
			'bin_code' => $line['bin_code'],
			'serial_no' => (string)$line['serial_no'],
			'batch_no' => (string)$line['batch_no'],
		);
	}

	return array('success' => true, 'operations' => array_values($picks));
}

/**
 * Get pending cycle count sessions.
 *
 * @return array JSON response
 */
function mobile_get_pending_counts() {
	$loc_code = mobile_scan_field('loc_code');
	if ($loc_code === '')
		return array('success' => false, 'error' => _('Location code is required'));

	$counts = get_cycle_counts($loc_code, 'in_progress');
	$items = array();
	while ($count = db_fetch($counts)) {
		$items[] = array(
			'count_id' => (int)$count['count_id'],
			'count_date' => sql2date($count['count_date']),
			'plan' => (string)$count['plan_name'],
			'progress' => (int)$count['counted_lines'] . '/' . (int)$count['total_lines'],
		);
	}

	return array('success' => true, 'counts' => $items);
}

/**
 * Get bin contents.
 *
 * @return array JSON response
 */
function mobile_get_bin_contents() {
	$bin_loc_id = isset($_POST['bin_loc_id']) ? (int)$_POST['bin_loc_id'] : 0;
	$bin_code = isset($_POST['bin_code']) ? trim($_POST['bin_code']) : '';

	if ($bin_loc_id <= 0 && !empty($bin_code)) {
		$bin = get_warehouse_location_by_code($bin_code);
		if ($bin) $bin_loc_id = $bin['loc_id'];
	}

	if ($bin_loc_id <= 0)
		return array('success' => false, 'error' => _('Bin ID or code is required'));

	// A counter of a blind count sees what is in the bin, not how much.
	$counting = isset($_POST['count_id']) || !mobile_user_has_any_access(array('SA_WAREHOUSE_OPERATIONS', 'SA_LOCATIONTRANSFER', 'SA_WAREHOUSE_PICKING'));
	$hidden = $counting && (bin_is_in_open_blind_count($bin_loc_id) || cycle_count_hides_expected(get_cycle_count((int)mobile_scan_field('count_id'))));
	$result = get_bin_stock_contents($bin_loc_id);
	$items = array();
	while ($row = db_fetch($result)) {
		if ($hidden)
			$row['qty_on_hand'] = $row['qty_available'] = $row['qty_reserved'] = null;
		$items[] = array(
			'stock_id' => $row['stock_id'],
			'description' => $row['description'],
			'qty_on_hand' => $row['qty_on_hand'],
			'qty_available' => $row['qty_available'],
			'qty_reserved' => $row['qty_reserved'],
			'serial_no' => $row['serial_no'],
			'batch_no' => $row['batch_no'],
			'batch_expiry' => $row['batch_expiry'],
			'stock_status' => $row['stock_status'],
		);
	}

	$bin = get_warehouse_location($bin_loc_id);
	return array(
		'success' => true,
		'bin' => $bin ? array(
			'loc_id' => $bin['loc_id'],
			'loc_code' => $bin['loc_code'],
			'loc_name' => $bin['loc_name'],
		) : null,
		'items' => $items,
	);
}
