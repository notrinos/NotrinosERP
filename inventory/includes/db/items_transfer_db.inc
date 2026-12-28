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
require_once __DIR__ . '/traceability_tracking_db.inc';
require_once __DIR__ . '/inventory_classification_db.inc';

/**
 * Remove tracked batch quantity from warehouse bins for a non-bin transfer.
 *
 * @param string $stock_id      Item code.
 * @param int    $batch_id      Batch id.
 * @param string $location_code Source warehouse location code.
 * @param float  $qty           Quantity to remove.
 * @return float
 */
function transfer_remove_batch_quantity_from_bin_stock($stock_id, $batch_id, $location_code, $qty) {
	if (!function_exists('update_bin_stock') || $stock_id === '' || !$batch_id
		|| $location_code === '' || (float)$qty <= 0)
		return 0;

	$remaining_qty = (float)$qty;
	$removed_qty = 0;

	$sql = "SELECT bs.wh_loc_id, bs.qty_available, bs.stock_status
		FROM " . TB_PREF . "wh_bin_stock bs
		INNER JOIN " . TB_PREF . "wh_locations wl ON wl.loc_id = bs.wh_loc_id
		WHERE wl.warehouse_loc_code=" . db_escape($location_code)
			. " AND bs.stock_id=" . db_escape($stock_id)
			. " AND bs.batch_id=" . (int)$batch_id
			. " AND bs.serial_id IS NULL AND bs.qty_available > 0 AND bs.stock_status='available'
		ORDER BY bs.id FOR UPDATE";
	$result = db_query($sql, 'could not get tracked batch bin stock for transfer');

	while (($row = db_fetch($result)) && $remaining_qty > 0) {
		$pick_qty = min($remaining_qty, (float)$row['qty_available']);
		if ($pick_qty <= 0)
			continue;

		update_bin_stock(
			(int)$row['wh_loc_id'],
			$stock_id,
			-$pick_qty,
			(int)$batch_id,
			null,
			null,
			$row['stock_status']
		);
		$remaining_qty -= $pick_qty;
		$removed_qty += $pick_qty;
	}

	return $removed_qty;
}

/**
 * Validate tracked transfer input before processing the document.
 *
 * @param array  $items          Transfer cart line items.
 * @param string $location_from  Source location code.
 * @param string $error_message  Validation error output.
 * @return bool
 */
function validate_transfer_tracking_input($items, $location_from, &$error_message) {
	global $path_to_root;

	include_once($path_to_root . '/inventory/includes/db/serial_batch_db.inc');
	include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
	include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');

	$error_message = '';
	$batch_totals = array();
	$line_no = 0;

	foreach ($items as $line_item) {
		$stock_id = $line_item->stock_id;
		$required_qty = abs((float)$line_item->quantity);

		if (get_item_tracking_mode($stock_id) === 'none') {
			$line_no++;
			continue;
		}

		if (item_has_serial_tracking($stock_id)) {
			if (abs($required_qty - round($required_qty)) > 0.000001) {
				$error_message = sprintf(_('Serial-tracked item %s requires a whole-number quantity.'), $stock_id);
				return false;
			}

			$serial_text = isset($_POST['transfer_serial_' . $line_no]) ? trim($_POST['transfer_serial_' . $line_no]) : '';
			if ($serial_text === '') {
				$error_message = sprintf(_('Serial numbers are required for item %s.'), $stock_id);
				return false;
			}

			$serial_entries = preg_split('/[\r\n,]+/', $serial_text);
			$serial_entries = array_values(array_filter(array_map('trim', $serial_entries), 'strlen'));
			if (count($serial_entries) !== (int)round($required_qty)) {
				$error_message = sprintf(_('Item %s requires %d serial number(s).'), $stock_id, (int)round($required_qty));
				return false;
			}

			$seen_serials = array();
			foreach ($serial_entries as $serial_no) {
				if (preg_match('/[\x00-\x1F\x7F]/', $serial_no)) {
					$error_message = sprintf(_('Serial number for item %s contains unsupported control characters.'), $stock_id);
					return false;
				}
				if (isset($seen_serials[$serial_no])) {
					$error_message = sprintf(_('Duplicate serial number %s entered for item %s.'), $serial_no, $stock_id);
					return false;
				}
				$seen_serials[$serial_no] = true;

				$serial = get_serial_number_by_code($serial_no, $stock_id);
				if (!$serial || $serial['loc_code'] !== $location_from
					|| !tracking_can_release($stock_id, $serial['id'], $serial['batch_id'])) {
					$error_message = sprintf(_('Serial %s is not available at location %s for item %s.'), $serial_no, $location_from, $stock_id);
					return false;
				}
			}
		}

		if (item_has_batch_tracking($stock_id)) {
			$batch_input = isset($_POST['transfer_batch_' . $line_no]) ? trim($_POST['transfer_batch_' . $line_no]) : '';
			if ($batch_input === '') {
				$error_message = sprintf(_('Batch allocation is required for item %s.'), $stock_id);
				return false;
			}

			$batch_entries = preg_split('/[\r\n;]+/', $batch_input);
			$remaining_qty = $required_qty;
			$allocated_qty = 0;
			$seen_batches = array();

			foreach ($batch_entries as $entry) {
				$entry = trim($entry);
				if ($entry === '')
					continue;

				if (strpos($entry, ':') !== false) {
					list($batch_id_raw, $batch_qty_raw) = explode(':', $entry, 2);
					$batch_id_raw = trim($batch_id_raw);
					$batch_qty_raw = trim($batch_qty_raw);
					if (!preg_match('/^\d+$/', $batch_id_raw) || !is_numeric($batch_qty_raw) || (float)$batch_qty_raw <= 0) {
						$error_message = sprintf(_('Invalid batch allocation entry "%s" for item %s.'), $entry, $stock_id);
						return false;
					}
					$batch_id = (int)$batch_id_raw;
					$batch_qty = (float)$batch_qty_raw;
				} else {
					if (!preg_match('/^\d+$/', $entry)) {
						$error_message = sprintf(_('Invalid batch allocation entry "%s" for item %s.'), $entry, $stock_id);
						return false;
					}
					$batch_id = (int)$entry;
					$batch_qty = $remaining_qty;
				}

				if (isset($seen_batches[$batch_id])) {
					$error_message = sprintf(_('Duplicate batch id %d entered for item %s.'), $batch_id, $stock_id);
					return false;
				}
				$seen_batches[$batch_id] = true;

				$batch = get_stock_batch($batch_id);
				if (!$batch || $batch['stock_id'] !== $stock_id) {
					$error_message = sprintf(_('Batch id %d is invalid for item %s.'), $batch_id, $stock_id);
					return false;
				}

				$alloc_qty = min($batch_qty, $remaining_qty);
				$batch_totals[$batch_id] = ($batch_totals[$batch_id] ?? 0) + $alloc_qty;
				if (!tracking_can_release($stock_id, null, $batch_id)
					|| $batch_totals[$batch_id] > batch_dispatch_quantity($batch_id, $location_from) + 0.000001) {
					$error_message = _('The batch is held or does not have enough inspected stock for transfer.');
					return false;
				}
				$allocated_qty += $alloc_qty;
				$remaining_qty -= $alloc_qty;
			}

			if ($allocated_qty <= 0 || abs($allocated_qty - $required_qty) > 0.000001) {
				$error_message = sprintf(_('Allocated batch quantity does not match transfer quantity for item %s.'), $stock_id);
				return false;
			}
		}

		$line_no++;
	}

	return true;
}

/**
 * Refuse a transfer of goods without tracking that inspection has not accepted.
 *
 * @param array  $items         Transfer cart line items
 * @param string $location_from Source location code
 * @return string Refusal, or an empty string
 */
function transfer_held_goods_refusal($items, $location_from) {
	global $path_to_root;

	include_once($path_to_root . '/inventory/includes/db/serial_batch_db.inc');
	include_once($path_to_root . '/inventory/warehouse/includes/warehouse_operations.inc');

	$goods = array();
	foreach ($items as $line_item)
		if (get_item_tracking_mode($line_item->stock_id) === 'none')
			$goods[] = array('stock_id' => $line_item->stock_id, 'quantity' => $line_item->quantity, 'batch_id' => null, 'serial_ids' => array());
	return \Notrinos\Warehouse\TransferBins::heldRefusal($location_from, $goods);
}

/**
 * Post an ordinary location transfer.
 *
 * DIM-INV-001: a same-owner location transfer recognises no cost and writes no ledger row, so the
 * optional seventh argument (the header carrier) only records the durable classification evidence
 * of each line, with the source and destination location and `posting_effect` = `none`. It never
 * manufactures an expense and never blocks a stock move on a company requiredness rule. An install
 * without the companion schema posts exactly as before.
 *
 * @param array $Items Transfer line items
 * @param string $location_from Source location code
 * @param string $location_to Destination location code
 * @param string $date_ Document date
 * @param string $reference Reference
 * @param string $memo_ Memo
 * @param object|null $classification_cart Header classification carrier
 * @return int Posted transaction number
 */
function add_stock_transfer($Items, $location_from, $location_to, $date_, $reference, $memo_, $classification_cart = null) {
	global $SysPrefs, $path_to_root, $Refs;

	begin_transaction();
	$args = array($Items, $location_from, $location_to, $date_, $reference, $memo_);
	$args = (object)array_combine(array('Items', 'location_from', 'location_to', 'date_', 'reference', 'memo_'), $args);
	$args->trans_no = 0;
	hook_db_prewrite($args, ST_LOCTRANSFER);

	// Held goods are counted before this transfer writes its own movements.
	$refusal = transfer_held_goods_refusal($Items, $location_from);
	if ($refusal !== '') {
		cancel_transaction();
		display_error($refusal);
		return false;
	}

	$transfer_id = get_next_trans_no(ST_LOCTRANSFER);
	if (inventory_classification_schema_ready()) {
		try {
			inventory_classification_capture(ST_LOCTRANSFER,
				is_object($classification_cart) ? $classification_cart : new stdClass(),
				$Items, $date_, $transfer_id, array('from_location' => (string)$location_from,
					'to_location' => (string)$location_to, 'ownership' => 'same_owner'));
		} catch (Exception $exception) {
			cancel_transaction();
			throw $exception;
		}
	}

	if ($SysPrefs->loc_notification() == 1) {
		include_once($path_to_root.'/inventory/includes/inventory_db.inc');
		$st_ids = array();
		$st_names = array();
		$st_num = array();
		$st_reorder = array();
	}
	$line_no = 0;
	foreach ($Items as $line_item) {
		if ($SysPrefs->loc_notification() == 1)
			$loc = calculate_reorder_level($location_from, $line_item, $st_ids, $st_names, $st_num, $st_reorder);
		add_stock_transfer_item($transfer_id, $line_item->stock_id, $location_from, $location_to, $date_, $reference, $line_item->quantity);
		$line_no++;
	}

	// --- Serial/batch tracking for simple transfers ---
	if (process_transfer_tracking($Items, $transfer_id, $location_from, $location_to, $date_, $reference) === false) {
		cancel_transaction();
		return false;
	}

	add_comments(ST_LOCTRANSFER, $transfer_id, $date_, $memo_);

	$Refs->save(ST_LOCTRANSFER, $transfer_id, $reference);
	add_audit_trail(ST_LOCTRANSFER, $transfer_id, $date_);

	$args->trans_no = $transfer_id;
	hook_db_postwrite($args, ST_LOCTRANSFER);

	commit_transaction();
	
	if ($SysPrefs->loc_notification() == 1 && count($st_ids) > 0)
		send_reorder_email($loc, $st_ids, $st_names, $st_num, $st_reorder);

	return $transfer_id;
}

// add 2 stock_moves entries for a stock transfer
// $date_ is display date (not sql)
// std_cost is in HOME currency
// it seems the standard_cost field is not used at all

function add_stock_transfer_item($transfer_id, $stock_id, $location_from, $location_to, $date_, $reference, $quantity) {
	add_stock_move(ST_LOCTRANSFER, $stock_id, $transfer_id, $location_from, $date_, $reference, -$quantity, 0);
	add_stock_move(ST_LOCTRANSFER, $stock_id, $transfer_id, $location_to, $date_, $reference, $quantity, 0);
}

//
//	Get inventory transfer common data (currently this is still stored in stock_moves table).
//
function get_stock_transfer($trans_no) {
	// retrieve common data from any two from/to move records
	$sql = "SELECT loc_from.*, loc_to.*
	FROM
	(SELECT trans_no, type, tran_date, reference, move.loc_code as from_loc, loc.location_name as from_name
		FROM ".TB_PREF."stock_moves move
			LEFT JOIN ".TB_PREF."locations loc ON loc.loc_code=move.loc_code
		WHERE type=".ST_LOCTRANSFER." AND trans_no=".db_escape($trans_no). " AND qty<0 LIMIT 1) loc_from,

		(SELECT move.loc_code as to_loc, loc.location_name as to_name
		FROM ".TB_PREF."stock_moves move
			LEFT JOIN ".TB_PREF."locations loc ON loc.loc_code=move.loc_code
		WHERE type=".ST_LOCTRANSFER." AND trans_no=".db_escape($trans_no). " AND qty>0 LIMIT 1) loc_to";

	$result = db_query($sql, 'Could not get transfer common data');

	return db_fetch($result);
}

function get_stock_transfer_items($trans_no) {

	$result = get_stock_moves(ST_LOCTRANSFER, $trans_no);
	if (db_num_rows($result) == 0)
		return null;

	return $result;
}

/** Void an ordinary transfer atomically; retained WMS receipts use reviewed return events. */
function void_stock_transfer($type_no) {
	require_once __DIR__.'/../../warehouse/includes/db/warehouse_transfer_stock_void_db.inc';
	try {
		if (!begin_transaction()) return false;
		if (!warehouse_transfer_stock_void_allowed($type_no)) { cancel_transaction(); return false; }
		$refusal = \Notrinos\Warehouse\TransferBins::takeBack($type_no);
		if ($refusal !== '') { cancel_transaction(); display_error($refusal); return false; }
		hook_db_prevoid(ST_LOCTRANSFER, $type_no);
		if (void_stock_move(ST_LOCTRANSFER, $type_no) === false || !commit_transaction()) {
			cancel_transaction(); return false;
		}
		return true;
	} catch (Exception $exception) { cancel_transaction(); return false;
	} catch (Throwable $exception) { cancel_transaction(); return false; }
}

/**
 * Process serial/batch tracking for simple inventory transfers.
 *
 * Reads POST data (transfer_serial_{line_no}, transfer_batch_{line_no}) and
 * updates serial locations, logs batch movements, and updates bin stock. Goods without tracking leave
 * their bins here too, and goods that arrive at a site with bins get a putaway task.
 *
 * @param array  $items         Line items from cart
 * @param int    $transfer_id   Transaction number
 * @param string $location_from Source location code
 * @param string $location_to   Destination location code
 * @param string $date_         Transfer date (display format)
 * @param string $reference     Reference string
 */
function process_transfer_tracking($items, $transfer_id, $location_from, $location_to, $date_, $reference) {
	global $path_to_root;

	include_once($path_to_root . '/inventory/includes/db/serial_batch_db.inc');
	include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
	include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');
	include_once($path_to_root . '/inventory/warehouse/includes/warehouse_operations.inc');

	// Recheck under the posting transaction, including previously prepared transfers.
	if (!validate_transfer_tracking_input($items, $location_from, $tracking_error))
		return false;
	$line_no = 0;
	$goods = array(); // What arrives, by item and lot.
	foreach ($items as $line_item) {
		$stock_id = $line_item->stock_id;
		$qty = $line_item->quantity;
		$tracking_mode = get_item_tracking_mode($stock_id);

		if ($tracking_mode === 'none') {
			$goods[] = array('stock_id' => $stock_id, 'quantity' => $qty, 'batch_id' => null, 'serial_ids' => array());
			$line_no++;
			continue;
		}

		// --- Serial number processing ---
		if (item_has_serial_tracking($stock_id)) {
			$serial_key = 'transfer_serial_' . $line_no;
			$serial_text = isset($_POST[$serial_key]) ? trim($_POST[$serial_key]) : '';

			if (!empty($serial_text)) {
				$serial_entries = preg_split('/[\r\n,]+/', $serial_text);
				foreach ($serial_entries as $sn) {
					$sn = trim($sn);
					if (empty($sn)) continue;

					// Find the serial by number and item at source location
					$serial = get_serial_number_by_code($sn, $stock_id);
					if ($serial && $serial['status'] === 'available') {
						$sid = (int)$serial['id'];
						$lot = $stock_id.'/'.(int)$serial['batch_id'];
						if (!isset($goods[$lot]))
							$goods[$lot] = array('stock_id' => $stock_id, 'quantity' => 0,
								'batch_id' => $serial['batch_id'] ? (int)$serial['batch_id'] : null, 'serial_ids' => array());
						$goods[$lot]['quantity']++;
						$goods[$lot]['serial_ids'][] = $sid;

						if (!empty($serial['wh_loc_id']) && function_exists('update_bin_stock')) {
							update_bin_stock(
								(int)$serial['wh_loc_id'],
								$stock_id,
								-1,
								!empty($serial['batch_id']) ? (int)$serial['batch_id'] : null,
								$sid,
								null,
								$serial['status']
							);
						}

						// Update serial location to destination
						$sql = "UPDATE " . TB_PREF . "serial_numbers SET "
							. "loc_code=" . db_escape($location_to)
							. ", wh_loc_id=NULL"
							. " WHERE id=" . (int)$sid;
												traceability_dimension_update('serial_numbers', $sid, $sql, 'could not update serial location for transfer');

						// Log serial movement
						add_serial_movement(
							$sid,
							ST_LOCTRANSFER,
							$transfer_id,
							$location_from,
							$location_to,
							'available',
							'available',
							$date_,
							$reference,
							sprintf(_('Transferred from %s to %s'), $location_from, $location_to)
						);
					}
				}
			}
		}

		// --- Batch/Lot processing ---
		if (item_has_batch_tracking($stock_id)) {
			$batch_key = 'transfer_batch_' . $line_no;
			$batch_input = isset($_POST[$batch_key]) ? trim($_POST[$batch_key]) : '';

			if (!empty($batch_input)) {
				// Format: "batch_id:qty,batch_id:qty" or "batch_id" for full qty
				$batch_entries = preg_split('/[\r\n;]+/', $batch_input);
				$remaining_qty = $qty;

				foreach ($batch_entries as $entry) {
					$entry = trim($entry);
					if (empty($entry) || $remaining_qty <= 0) continue;

					if (strpos($entry, ':') !== false) {
						list($bid, $bqty) = explode(':', $entry, 2);
						$bid = (int)trim($bid);
						$bqty = (float)trim($bqty);
					} else {
						$bid = (int)$entry;
						$bqty = $remaining_qty;
					}

					if ($bid > 0 && $bqty > 0) {
						$alloc_qty = min($bqty, $remaining_qty);
						$remaining_qty -= $alloc_qty;

						// Log outbound batch movement from source
						add_batch_movement(
							$bid,
							ST_LOCTRANSFER,
							$transfer_id,
							$location_from,
							null,
							-$alloc_qty,
							$date_,
							$reference,
							sprintf(_('Transfer out to %s'), $location_to)
						);

						// Log inbound batch movement at destination
						add_batch_movement(
							$bid,
							ST_LOCTRANSFER,
							$transfer_id,
							$location_to,
							null,
							$alloc_qty,
							$date_,
							$reference,
							sprintf(_('Transfer in from %s'), $location_from)
						);

						if (item_has_serial_tracking($stock_id))
							continue;
						$goods[] = array('stock_id' => $stock_id, 'quantity' => $alloc_qty, 'batch_id' => $bid, 'serial_ids' => array());
						$removed = transfer_remove_batch_quantity_from_bin_stock(
							$stock_id,
							$bid,
							$location_from,
							$alloc_qty
						);
						if ($removed + 0.000001 < $alloc_qty
							&& get_wms_location_settings($location_from))
							return false;
					}
				}
			}
		}

		$line_no++;
	}

	// Serial numbers and lots already left their bins above.
	$untracked = array_filter($goods, function($row) { return !$row['batch_id'] && !$row['serial_ids']; });
	$refusal = \Notrinos\Warehouse\TransferBins::leave($transfer_id, $location_from, $location_to, $untracked);
	if ($refusal === '')
		$refusal = \Notrinos\Warehouse\TransferBins::arrive($transfer_id, $location_from, $location_to, $goods);
	if ($refusal !== '') {
		display_error($refusal);
		return false;
	}
	return true;
}
