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
require_once __DIR__ . '/../../../includes/db/inventory_event_classification_db.inc';

/**
 * Warehouse Scrap — CRUD, stock move creation, GL posting, serial/batch status updates.
 *
 * Scrap entries remove inventory (negative stock move) and create a GL journal
 * debiting the adjustment (scrap) account and crediting the inventory account.
 *
 * Tables: 0_wh_scrap, 0_stock_moves, 0_gl_trans
 *
 * @package NotrinosERP
 * @subpackage Inventory/Warehouse
 */

/**
 * Get standard scrap reason codes with labels.
 *
 * @return array reason_code => label
 */
function get_scrap_reason_codes() {
	return array(
		'damaged'       => _('Damaged'),
		'expired'       => _('Expired'),
		'qc_fail'       => _('QC Failure'),
		'obsolete'      => _('Obsolete'),
		'production'    => _('Production Waste'),
		'contaminated'  => _('Contaminated'),
		'customer_return' => _('Customer Return (Unsalvageable)'),
		'recall'        => _('Product Recall'),
		'other'         => _('Other'),
	);
}

/**
 * Get CSS color for a scrap reason code.
 *
 * @param string $reason_code Reason code
 * @return string Hex color
 */
function get_scrap_reason_color($reason_code) {
	$colors = array(
		'damaged'       => '#dc3545',
		'expired'       => '#fd7e14',
		'qc_fail'       => '#e83e8c',
		'obsolete'      => '#6c757d',
		'production'    => '#17a2b8',
		'contaminated'  => '#6610f2',
		'customer_return' => '#ffc107',
		'recall'        => '#b02a37',
		'other'         => '#495057',
	);
	return isset($colors[$reason_code]) ? $colors[$reason_code] : '#6c757d';
}

/**
 * Get a display label for a reason code.
 *
 * @param string $reason_code Reason code
 * @return string Display label
 */
function get_scrap_reason_label($reason_code) {
	$reasons = get_scrap_reason_codes();
	return isset($reasons[$reason_code]) ? $reasons[$reason_code] : $reason_code;
}

/**
 * Lock current movements and check every closing balance from the proposed scrap date onward.
 * A consistent read made earlier by an approval executor may predate another scrap.
 */
function scrap_stock_is_available($stock_id, $location, $date, $quantity) {
	$rows = db_query("SELECT m.tran_date, m.qty FROM ".TB_PREF."stock_moves m
		LEFT JOIN ".TB_PREF."voided v ON v.type=m.type AND v.id=m.trans_no
		WHERE m.stock_id=".db_escape($stock_id)." AND m.loc_code=".db_escape($location)."
		AND v.id IS NULL ORDER BY m.tran_date, m.trans_id FOR UPDATE", 'Could not lock scrap stock');
	if (!$rows)
		return false;
	$balance = 0;
	$start = date2sql($date);
	$day = $start;
	while ($row = db_fetch($rows)) {
		if ($row['tran_date'] > $day) {
			if (round($balance - $quantity, 8) < 0)
				return false;
			$day = $row['tran_date'];
		}
		$balance += (float)$row['qty'];
	}
	return round($balance - $quantity, 8) >= 0;
}

/**
 * Decide whether a serial or lot may be scrapped. Quarantined units need a way out as well as
 * available ones, but not while a recall, an inspection or a customer return still decides on them. Units that stay
 * recalled after their outcome was approved can be scrapped too.
 *
 * @param string   $stock_id     Item code
 * @param int|null $serial       Serial number ID
 * @param int|null $batch        Lot ID
 * @param bool     $return_scrap Set by the return writer for its own locked, inspected line
 * @return bool|string False when refused, 'held' for a quarantined identity, true for available stock
 */
function scrap_tracking_state($stock_id, $serial, $batch, $return_scrap) {
	if (tracking_can_release($stock_id, $serial, $batch) && !($return_scrap && $serial))
		return true;
	if ((!$serial && !$batch) || tracking_has_open_recall($serial, $batch))
		return false;
	$held = false;
	if ($serial) {
		$row = db_fetch(db_query("SELECT status,batch_id FROM ".TB_PREF."serial_numbers WHERE id=".(int)$serial."
			AND stock_id=".db_escape($stock_id)." AND inactive=0 FOR UPDATE", 'Could not check held serial'));
		$allowed = $return_scrap ? array('returned') : array('available', 'quarantine', 'returned', 'recalled');
		if (!$row || !in_array($row['status'], $allowed, true) || ($batch && $row['batch_id'] != $batch)
			|| tracking_has_open_recall($serial, $row['batch_id']))
			return false;
		$checks = db_query("SELECT id FROM ".TB_PREF."quality_inspections WHERE serial_id=".(int)$serial."
			AND inspection_type IN ('incoming','recall') AND result='pending' FOR UPDATE", 'Could not check serial inspection');
		if (!$checks || db_num_rows($checks))
			return false;
		$held = $row['status'] !== 'available';
		$batch = $row['batch_id'];
	}
	if ($batch) {
		$row = db_fetch(db_query("SELECT status FROM ".TB_PREF."stock_batches WHERE id=".(int)$batch."
			AND stock_id=".db_escape($stock_id)." AND inactive=0 FOR UPDATE", 'Could not check held lot'));
		if (!$row || !in_array($row['status'], array('active', 'quarantine', 'recalled'), true))
			return false;
		if (!$serial) {
			$checks = db_query("SELECT id FROM ".TB_PREF."quality_inspections WHERE batch_id=".(int)$batch."
				AND serial_id IS NULL AND inspection_type='recall' AND result='pending' FOR UPDATE", 'Could not check lot inspection');
			if (!$checks || db_num_rows($checks))
				return false;
		}
		$held = $held || $row['status'] !== 'active';
	}
	if (!$return_scrap) {
		$open = db_query("SELECT l.line_id FROM ".TB_PREF."wh_return_order_lines l JOIN ".TB_PREF."wh_return_orders o
			ON o.return_id=l.return_id WHERE o.status IN ('received','inspected') AND o.return_type='customer' AND "
			.($serial ? "l.serial_id=".(int)$serial : "l.batch_id=".(int)$batch)." FOR UPDATE", 'Could not check open returns');
		if (!$open || db_num_rows($open))
			return false;
	}
	return $held ? 'held' : true;
}

/**
 * Lot quantity set aside by a finished inspection or a finished customer return, for the matching reason.
 * Nothing is offered while a decision is still open, so scrap cannot anticipate it.
 */
function scrap_held_lot_quantity($batch, $site, $reason) {
	if ($reason === 'qc_fail') {
		$open = db_query("SELECT id FROM ".TB_PREF."quality_inspections WHERE batch_id=".(int)$batch." AND loc_code=".db_escape($site)."
			AND inspection_type='incoming' AND result='pending' FOR UPDATE", 'Could not check lot inspections');
		return !$open || db_num_rows($open) ? 0 : min(batch_inspection_hold($batch, $site), batch_held_quantity($batch, $site));
	}
	if ($reason === 'customer_return') {
		$open = db_query("SELECT l.line_id FROM ".TB_PREF."wh_return_order_lines l JOIN ".TB_PREF."wh_return_orders o
			ON o.return_id=l.return_id WHERE l.batch_id=".(int)$batch." AND o.warehouse_loc_code=".db_escape($site)."
			AND o.return_type='customer' AND o.status IN ('received','inspected') FOR UPDATE", 'Could not check lot returns');
		return !$open || db_num_rows($open) ? 0 : min(batch_return_hold($batch, $site), batch_held_quantity($batch, $site));
	}
	return 0;
}

/** Tracked quantity at a WMS site that was never put into a bin, such as goods rejected at receipt. */
function scrap_unbinned_quantity($site, $serial, $batch) {
	$row = db_fetch(db_query("SELECT SUM(s.qty_on_hand) AS qty FROM ".TB_PREF."wh_bin_stock s
		JOIN ".TB_PREF."wh_locations b ON b.loc_id=s.wh_loc_id WHERE b.warehouse_loc_code=".db_escape($site)." AND "
		.($serial ? "s.serial_id=".(int)$serial : "s.batch_id=".(int)$batch)." FOR UPDATE", 'Could not check binned quantity'));
	if ($serial)
		return $row['qty'] > 0 ? 0 : 1;
	$lot = db_fetch(db_query("SELECT SUM(quantity) AS qty FROM ".TB_PREF."batch_movements WHERE batch_id=".(int)$batch."
		AND loc_code=".db_escape($site)." FOR UPDATE", 'Could not check lot quantity'));
	return round($lot['qty'] - $row['qty'], 4);
}

/**
 * Lock the item, its tracking identities and the exact unreserved bin balance for this scrap.
 * The returned row carries 'held' when the quantity leaves quarantine instead of available stock.
 */
function lock_scrap_source($stock_id, $site, $qty, $bin, $serial, $batch, $destination, $return_scrap = false, $reason = '') {
	global $path_to_root;
	require_once $path_to_root.'/inventory/includes/db/serial_batch_db.inc';
	require_once $path_to_root.'/inventory/includes/db/stock_batches_db.inc';
	$item = db_fetch(db_query("SELECT m.track_by,l.wh_enabled FROM ".TB_PREF."stock_master m
		JOIN ".TB_PREF."locations l ON l.loc_code=".db_escape($site)." AND l.inactive=0
		WHERE m.stock_id=".db_escape($stock_id)." AND m.inactive=0 FOR UPDATE", 'Could not lock scrap item'));
	if (!$item || ($bin && !$item['wh_enabled'])
		|| (bool)$serial !== in_array($item['track_by'], array('serial','serial_batch','both'), true)
		|| (bool)$batch !== in_array($item['track_by'], array('batch','serial_batch','both'), true)
		|| !($state = scrap_tracking_state($stock_id, $serial, $batch, $return_scrap)))
		return false;
	$set_aside = !$return_scrap && $batch && !$serial && $state !== 'held'
		&& round(scrap_held_lot_quantity($batch, $site, $reason) - $qty, 4) >= 0;
	$rejected = !$return_scrap && ($state === 'held' || $set_aside);
	// Only held goods that never reached a bin may be scrapped at a WMS site without one.
	if ($item['wh_enabled'] && !$bin && (!$rejected || scrap_unbinned_quantity($site, $serial, $batch) < $qty))
		return false;
	if ($serial) {
		$row = db_fetch(db_query("SELECT loc_code,wh_loc_id,batch_id FROM ".TB_PREF."serial_numbers
			WHERE id=".(int)$serial." FOR UPDATE", 'Could not check scrap serial'));
		if (!$row || $qty != 1 || $row['loc_code'] !== $site || (int)$row['wh_loc_id'] !== (int)$bin
			|| (int)$row['batch_id'] !== (int)$batch)
			return false;
	}
	if ($batch) {
		$row = db_fetch(db_query("SELECT SUM(quantity) AS balance FROM ".TB_PREF."batch_movements
			WHERE batch_id=".(int)$batch." AND loc_code=".db_escape($site)." FOR UPDATE", 'Could not check scrap lot'));
		if (!$row || round($row['balance'] - $qty, 8) < 0)
			return false;
		// Ordinary scrap may not use up goods that an inspection or a return has set aside.
		if (!$serial && !$return_scrap && !$rejected && round(batch_dispatch_quantity($batch, $site) - $qty, 4) < 0)
			return false;
	}
	// At a site without bins, inspected goods are held as a quantity. Rejects may be scrapped as a QC failure.
	if (!$item['wh_enabled'] && !$serial && !$batch && !$return_scrap
		&& \Notrinos\Warehouse\InspectionHold::disposable($stock_id, $site, $qty, $reason === 'qc_fail') === false)
		return false;
	if ($destination && (!$bin || $destination == $bin || !db_fetch(db_query("SELECT loc_id FROM ".TB_PREF."wh_locations
		WHERE loc_id=".(int)$destination." AND warehouse_loc_code=".db_escape($site)." AND is_active=1 FOR UPDATE",
		'Could not check scrap destination'))))
		return false;
	if (!$bin)
		return array();
	$rows = db_query("SELECT s.* FROM ".TB_PREF."wh_bin_stock s JOIN ".TB_PREF."wh_locations b ON b.loc_id=s.wh_loc_id
		WHERE b.warehouse_loc_code=".db_escape($site)." AND b.is_active=1 AND s.wh_loc_id=".(int)$bin."
		AND s.stock_id=".db_escape($stock_id)." AND s.serial_id ".($serial ? "=".(int)$serial : "IS NULL")."
		AND s.batch_id ".($batch ? "=".(int)$batch : "IS NULL")." FOR UPDATE", 'Could not lock scrap bin');
	if (!$rows || db_num_rows($rows) !== 1)
		return false;
	$row = db_fetch($rows);
	// Rejected goods sit in the part of the balance that was never released to picking.
	$row['held'] = $return_scrap;
	if ($rejected && !($set_aside && $reason === 'qc_fail' && $row['stock_status'] === 'quarantine') && $row['qty_reserved'] >= 0 && $row['qty_available'] >= 0
		&& in_array($row['stock_status'], array('available', 'quarantine', 'on_hold'), true)
		&& round($row['qty_on_hand'] - $row['qty_reserved'] - $row['qty_available'], 4) >= $qty
		&& (!$serial || $row['qty_on_hand'] == 1)) {
		$row['held'] = true;
		return $row;
	}
	if ($row['stock_status'] !== ($return_scrap ? 'quarantine' : 'available') || $row['qty_reserved'] < 0
		|| ($return_scrap ? ($row['qty_available'] != 0 || $row['qty_reserved'] != 0) : $row['qty_available'] < $qty)
		|| $row['qty_on_hand'] - $row['qty_reserved'] < $qty || ($serial && $row['qty_on_hand'] != 1))
		return false;
	return $row;
}

/**
 * Why goods cannot be scrapped now. Runs inside a transaction, because the checks lock the stock they read.
 *
 * @param array|false $source Source bin balance from lock_scrap_source(), set here
 * @return string Refusal, or an empty string
 */
function scrap_stock_refusal(&$source, $stock_id, $qty, $loc_code, $date_, $reason_code, $from_bin_id, $scrap_loc_id, $serial_id, $batch_id,
	$return_scrap = false) {
	$source = lock_scrap_source($stock_id, $loc_code, $qty, $from_bin_id, $serial_id, $batch_id, $scrap_loc_id, $return_scrap, $reason_code);
	if ($source === false)
		return _('Select available stock in the source warehouse, including its bin and required serial or lot. Goods that wait for their inspection must stay. For rejected goods use the reason QC Failure, for returned lots Customer Return.');
	if (!scrap_stock_is_available($stock_id, $loc_code, $date_, $qty))
		return _('Insufficient stock at this warehouse for the scrap date and quantity.');
	return '';
}

/**
 * Create a scrap entry with stock move and GL posting.
 *
 * @param string      $stock_id      Item code
 * @param float       $qty           Quantity to scrap (positive)
 * @param string      $loc_code      Warehouse location code (0_locations.loc_code)
 * @param string      $date_         Scrap date (display format)
 * @param string      $reason_code   Reason code
 * @param string|null $reason_detail Free-text reason detail
 * @param int|null    $from_bin_id   Source bin (wh_locations.loc_id)
 * @param int|null    $scrap_loc_id  Scrap destination bin (wh_locations.loc_id)
 * @param int|null    $serial_id     Serial number FK
 * @param int|null    $batch_id      Batch FK
 * @param string|null $memo          Memo text
 * @param int|null    $approved_by   User ID that approved this entry
 * @param array|null  $classification DIM-INV-002 carriers: header and line (restored approval intent) and an
 *                                    optional original pair; null classifies the entry as a new event
 * @param bool $return_scrap Only set by the customer return writer for its locked, inspected line.
 * @return int|false  scrap_id on success, false on failure
 */
function add_scrap_entry($stock_id, $qty, $loc_code, $date_, $reason_code, $reason_detail = null,
	$from_bin_id = null, $scrap_loc_id = null, $serial_id = null, $batch_id = null, $memo = null, $approved_by = null,
	$classification = null, $return_scrap = false) {

	global $Refs, $path_to_root;

	if (!is_numeric($qty) || !is_finite((float)$qty) || $qty <= 0 || !is_date($date_) || !begin_transaction())
		return false;

	$refusal = scrap_stock_refusal($source, $stock_id, $qty, $loc_code, $date_, $reason_code, $from_bin_id, $scrap_loc_id, $serial_id, $batch_id, $return_scrap);
	if ($refusal !== '') {
		cancel_transaction();
		display_error($refusal);
		return false;
	}

	// Get item cost
	$item_cost = get_unit_cost($stock_id);
	$unit_cost = round2($item_cost, user_price_dec());
	$total_cost = round2($unit_cost * $qty, user_price_dec());

	// Create inventory adjustment (negative stock move)
	$adj_id = get_next_trans_no(ST_INVADJUST);
	$ref = $Refs->get_next(ST_INVADJUST, null, $date_);

	// DIM-INV-002: the pair is captured once, before the first ledger row. The sealed approval pair (or the
	// original pair of a returned item) outranks the current item default, which only classifies a new event.
	$captured = null;
	if (function_exists('inventory_event_classification_capture')) {
		$classification = is_array($classification) ? $classification : array();
		$scrap_line = inventory_event_classification_line($stock_id, $qty,
			isset($classification['original']) ? $classification['original'] : null,
			array('location' => (string)$loc_code, 'reason_code' => (string)$reason_code));
		if (isset($classification['line']) && is_object($classification['line'])
			&& isset($classification['line']->classification_intents))
			$scrap_line->classification_intents = $classification['line']->classification_intents;
		try {
			$captured = inventory_event_classification_capture(ST_INVADJUST, $adj_id, $date_, array($scrap_line), 'scrap',
				array_merge(array('location' => (string)$loc_code),
					isset($classification['evidence']) && is_array($classification['evidence']) ? $classification['evidence'] : array()),
				isset($classification['header']) ? $classification['header'] : null);
		} catch (DimensionFinancialReferenceWriteException $exception) {
			cancel_transaction();
			throw $exception;
		}
	}

	// Update average material cost
	update_average_material_cost(null, $stock_id, $unit_cost, -$qty, $date_);

	// Build extended params for bin/serial/batch tracking
	$extended = array();
	if ($from_bin_id) $extended['from_bin_id'] = $from_bin_id;
	if ($scrap_loc_id) $extended['to_bin_id'] = $scrap_loc_id;
	if ($serial_id) $extended['serial_id'] = $serial_id;
	if ($batch_id) $extended['batch_id'] = $batch_id;
	$extended['stock_status'] = 'quarantine';

	$stock_move_id = add_stock_move_extended(
		ST_INVADJUST, $stock_id, $adj_id, $loc_code, $date_, $ref,
		-$qty, $unit_cost, 0, $extended
	);

	// GL posting: debit adjustment (scrap) account, credit inventory account
	$stock_gl_codes = get_stock_gl_code($stock_id);
	if (function_exists('inventory_event_classification_apply_pair'))
		$stock_gl_codes = inventory_event_classification_apply_pair($stock_gl_codes, $captured, 0);
	$gl_memo = $memo ? $memo : sprintf(_('Scrap: %s x%s — %s'), $stock_id, $qty, get_scrap_reason_label($reason_code));

	if ($unit_cost > 0) {
		// Debit adjustment/scrap account (expense)
		add_gl_trans_std_cost(ST_INVADJUST, $adj_id, $date_,
			$stock_gl_codes['adjustment_account'],
			$stock_gl_codes['dimension_id'], $stock_gl_codes['dimension2_id'],
			$gl_memo, $total_cost);

		// Credit inventory account (reduce inventory value)
		add_gl_trans_std_cost(ST_INVADJUST, $adj_id, $date_,
			$stock_gl_codes['inventory_account'],
			$stock_gl_codes['dimension_id'], $stock_gl_codes['dimension2_id'],
			$gl_memo, -$total_cost);
	}

	$Refs->save(ST_INVADJUST, $adj_id, $ref);
	add_comments(ST_INVADJUST, $adj_id, $date_, $gl_memo);
	add_audit_trail(ST_INVADJUST, $adj_id, $date_);

	// Insert scrap record
	$sql = "INSERT INTO " . TB_PREF . "wh_scrap (
		scrap_date, stock_id, qty, from_loc_id, scrap_loc_id,
		reason_code, reason_detail, serial_id, batch_id,
		unit_cost, total_cost, stock_move_id, memo, approved_by
	) VALUES ("
		. "'" . date2sql($date_) . "', "
		. db_escape($stock_id) . ", "
		. db_escape($qty) . ", "
		. ($from_bin_id ? (int)$from_bin_id : 'NULL') . ", "
		. ($scrap_loc_id ? (int)$scrap_loc_id : 'NULL') . ", "
		. db_escape($reason_code) . ", "
		. ($reason_detail ? db_escape($reason_detail) : 'NULL') . ", "
		. ($serial_id ? (int)$serial_id : 'NULL') . ", "
		. ($batch_id ? (int)$batch_id : 'NULL') . ", "
		. db_escape($unit_cost) . ", "
		. db_escape($total_cost) . ", "
		. ($stock_move_id ? (int)$stock_move_id : 'NULL') . ", "
		. ($memo ? db_escape($memo) : 'NULL') . ", "
		. ($approved_by ? (int)$approved_by : 'NULL')
		. ")";
		// The native birth writes no metadata (NULL). A refusal has already rolled back the whole
	// transaction (stock move, GL and references included), so the entry stops here.
	$scrap_id = warehouse_config_dimension_write('wh_scrap', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'Could not insert scrap record') ? db_insert_id() : false;
	});
	if (!$scrap_id) {
		cancel_transaction();
		return false;
	}


	if ($source) {
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_locations_db.inc';
		$sql = "UPDATE ".TB_PREF."wh_bin_stock SET qty_on_hand=qty_on_hand-".db_escape($qty)
			.($source['held'] ? '' : ", qty_available=qty_available-".db_escape($qty))." WHERE id=".(int)$source['id'];
		if (!warehouse_config_dimension_update('wh_bin_stock', $source['id'], $sql, 'Could not reduce scrap bin')) {
			cancel_transaction();
			return false;
		}
		recalculate_bin_capacity($from_bin_id);
	}
	$notes = _('Scrapped: ') . get_scrap_reason_label($reason_code);
	if ($serial_id) {
		require_once $path_to_root.'/inventory/includes/db/serial_numbers_db.inc';
		update_serial_status($serial_id, 'scrapped', ST_INVADJUST, $adj_id,
			$loc_code, null, $date_, $ref, $notes, $stock_move_id);
		traceability_dimension_update('serial_numbers', $serial_id, "UPDATE ".TB_PREF."serial_numbers
			SET wh_loc_id=NULL WHERE id=".(int)$serial_id, 'Could not clear scrap bin');
	}
	if ($batch_id) {
		require_once $path_to_root.'/inventory/includes/db/stock_batches_db.inc';
		add_batch_movement($batch_id, ST_INVADJUST, $adj_id, $loc_code, $from_bin_id, -$qty,
			$date_, $ref, $notes, $stock_move_id);
	}

	// Create warehouse operation record
	include_once(dirname(__FILE__) . '/warehouse_operations_db.inc');
	if (function_exists('add_wh_operation')) {
		$op_id = add_wh_operation('scrap', 'done', ST_INVADJUST, $adj_id,
			null, $from_bin_id, $scrap_loc_id, null, null, 5, null, $gl_memo);
		if ($op_id && function_exists('add_wh_operation_line')) {
			add_wh_operation_line($op_id, $stock_id, $qty, $qty,
				$from_bin_id, $scrap_loc_id, $batch_id, $serial_id, null, $unit_cost);
		}
	}

	commit_transaction();
	return $scrap_id;
}

/**
 * Get a single scrap record by ID.
 *
 * @param int $scrap_id Scrap ID
 * @return array|false Row data or false
 */
function get_scrap_entry($scrap_id) {
	$sql = "SELECT s.*, sm.description, sm.units,
		fl.loc_name AS from_loc_name, sl.loc_name AS scrap_loc_name
		FROM " . TB_PREF . "wh_scrap s
		LEFT JOIN " . TB_PREF . "stock_master sm ON sm.stock_id = s.stock_id
		LEFT JOIN " . TB_PREF . "wh_locations fl ON fl.loc_id = s.from_loc_id
		LEFT JOIN " . TB_PREF . "wh_locations sl ON sl.loc_id = s.scrap_loc_id
		WHERE s.scrap_id = " . (int)$scrap_id;
	$result = db_query($sql, 'Could not get scrap entry');
	return db_fetch($result);
}

/**
 * SQL conditions of the scrap filters for the table alias s.
 *
 * The warehouse is the one of the source bin. Scrap without a source bin belongs to the warehouse of its stock movement.
 *
 * @param array $filters Same as get_scrap_entries()
 * @return string Conditions, each starting with AND
 */
function scrap_filter_sql($filters) {
	$sql = '';
	if (!empty($filters['stock_id']))
		$sql .= " AND s.stock_id = " . db_escape($filters['stock_id']);
	if (!empty($filters['reason_code']))
		$sql .= " AND s.reason_code = " . db_escape($filters['reason_code']);
	if (!empty($filters['date_from']))
		$sql .= " AND s.scrap_date >= '" . date2sql($filters['date_from']) . "'";
	if (!empty($filters['date_to']))
		$sql .= " AND s.scrap_date <= '" . date2sql($filters['date_to']) . "'";
	if (!empty($filters['loc_code'])) {
		$loc_code = db_escape($filters['loc_code']);
		$sql .= " AND (s.from_loc_id IN (SELECT loc_id FROM " . TB_PREF . "wh_locations WHERE warehouse_loc_code = " . $loc_code . ")
			OR (s.from_loc_id IS NULL AND s.stock_move_id IN (SELECT trans_id FROM " . TB_PREF . "stock_moves WHERE loc_code = " . $loc_code . ")))";
	}

	return $sql;
}

/**
 * Get scrap entries with optional filters.
 *
 * @param array $filters Associative array of filter params:
 *   'stock_id'    => string  Item code filter
 *   'reason_code' => string  Reason code filter
 *   'date_from'   => string  Start date (display format)
 *   'date_to'     => string  End date (display format)
 *   'loc_code'    => string  Warehouse location code (0_locations)
 *   'offset'      => int     Pagination offset
 *   'limit'       => int     Pagination limit
 * @return resource DB result
 */
function get_scrap_entries($filters = array()) {
	$sql = "SELECT s.*, sm.description, sm.units,
		fl.loc_name AS from_loc_name, sl.loc_name AS scrap_loc_name,
		sn.serial_no, sb.batch_no
		FROM " . TB_PREF . "wh_scrap s
		LEFT JOIN " . TB_PREF . "stock_master sm ON sm.stock_id = s.stock_id
		LEFT JOIN " . TB_PREF . "wh_locations fl ON fl.loc_id = s.from_loc_id
		LEFT JOIN " . TB_PREF . "wh_locations sl ON sl.loc_id = s.scrap_loc_id
		LEFT JOIN " . TB_PREF . "serial_numbers sn ON sn.id = s.serial_id
		LEFT JOIN " . TB_PREF . "stock_batches sb ON sb.id = s.batch_id
		WHERE 1=1";

	$sql .= scrap_filter_sql($filters);

	$sql .= " ORDER BY s.scrap_date DESC, s.scrap_id DESC";

	if (isset($filters['limit'])) {
		$offset = isset($filters['offset']) ? (int)$filters['offset'] : 0;
		$sql .= " LIMIT " . $offset . ", " . (int)$filters['limit'];
	}

	return db_query($sql, 'Could not get scrap entries');
}

/**
 * Count scrap entries matching filters.
 *
 * @param array $filters Same as get_scrap_entries()
 * @return int Count
 */
function count_scrap_entries($filters = array()) {
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "wh_scrap s WHERE 1=1" . scrap_filter_sql($filters);

	$result = db_query($sql, 'Could not count scrap entries');
	$row = db_fetch_row($result);
	return (int)$row[0];
}

/**
 * Get scrap summary statistics.
 *
 * @param array $filters Same as get_scrap_entries()
 * @return array Summary with total_entries, total_qty, total_cost, by_reason breakdown
 */
function get_scrap_summary($filters = array()) {
	$where = "1=1" . scrap_filter_sql($filters);

	// Overall totals
	$sql = "SELECT COUNT(*) AS total_entries,
		COALESCE(SUM(qty), 0) AS total_qty,
		COALESCE(SUM(total_cost), 0) AS total_cost
		FROM " . TB_PREF . "wh_scrap s WHERE " . $where;
	$result = db_query($sql, 'Could not get scrap summary');
	$summary = db_fetch($result);

	// Breakdown by reason
	$sql = "SELECT reason_code, COUNT(*) AS cnt,
		COALESCE(SUM(qty), 0) AS qty,
		COALESCE(SUM(total_cost), 0) AS cost
		FROM " . TB_PREF . "wh_scrap s
		WHERE " . $where
		. " GROUP BY reason_code ORDER BY cost DESC";
	$result = db_query($sql, 'Could not get scrap reason summary');
	$by_reason = array();
	while ($row = db_fetch($result)) {
		$by_reason[] = $row;
	}
	$summary['by_reason'] = $by_reason;

	return $summary;
}

/**
 * Estimate total scrap value before posting.
 *
 * @param string $stock_id Item code
 * @param float  $qty Quantity
 * @return float
 */
function estimate_scrap_total_cost($stock_id, $qty)
{
	$qty = (float)$qty;
	if ($qty <= 0)
		return 0;

	$unit_cost = (float)get_unit_cost($stock_id);
	return round2($unit_cost * $qty, user_price_dec());
}

/**
 * Build scrap draft payload for core approval.
 *
 * @param string   $stock_id
 * @param float    $qty
 * @param string   $loc_code
 * @param string   $date_
 * @param string   $reason_code
 * @param string   $reason_detail
 * @param int|null $from_bin_id
 * @param int|null $scrap_loc_id
 * @param int|null $serial_id
 * @param int|null $batch_id
 * @param string   $memo
 * @return array
 */
function get_scrap_submission_data($stock_id, $qty, $loc_code, $date_, $reason_code, $reason_detail = '',
	$from_bin_id = null, $scrap_loc_id = null, $serial_id = null, $batch_id = null, $memo = '')
{
	$item = stock_master_entity::find($stock_id);
	$reason_label = get_scrap_reason_label($reason_code);

	// The approver can write dates in another format than the person who sent the entry.
	return \Notrinos\Core\WaitingDocument::saveDates(array(
		'stock_id' => $stock_id,
		'item_description' => $item ? $item['description'] : '',
		'qty' => (float)$qty,
		'loc_code' => $loc_code,
		'scrap_date' => $date_,
		'reason_code' => $reason_code,
		'reason_label' => $reason_label,
		'reason_detail' => $reason_detail ? $reason_detail : '',
		'from_bin_id' => $from_bin_id ? (int)$from_bin_id : 0,
		'scrap_loc_id' => $scrap_loc_id ? (int)$scrap_loc_id : 0,
		'serial_id' => $serial_id ? (int)$serial_id : 0,
		'batch_id' => $batch_id ? (int)$batch_id : 0,
		'memo' => $memo ? $memo : '',
		'unit_cost' => (float)get_unit_cost($stock_id),
		'total_cost' => (float)estimate_scrap_total_cost($stock_id, $qty),
	), array('scrap_date'));
}

/**
 * Why a scrap entry was neither posted nor sent for approval, or null when it was.
 *
 * @param array|bool $result Result of submit_scrap_entry_for_core_approval()
 * @return string|null Message for the user
 */
function scrap_submission_refusal($result)
{
	$status = is_array($result) && isset($result['status']) ? $result['status'] : '';
	if ($status === 'pending' || $status === 'auto_approved')
		return null;
	if (!empty($result['message']))
		return $result['message'];
	if ($status === 'no_approvers')
		return _('The scrap was not saved or sent. No active user can approve it. Check the approval rule for Scrap Entry.');
	if ($status === 'execution_failed')
		return _('The scrap could not be posted. Nothing was saved.');
	return _('The scrap was not saved or sent for approval. Check the entry and the approval rule for Scrap Entry.');
}

/**
 * Submit a scrap entry into the core approval workflow.
 *
 * @param string   $stock_id
 * @param float    $qty
 * @param string   $loc_code
 * @param string   $date_
 * @param string   $reason_code
 * @param string   $reason_detail
 * @param int|null $from_bin_id
 * @param int|null $scrap_loc_id
 * @param int|null $serial_id
 * @param int|null $batch_id
 * @param string   $memo
 * @param int|null $return_line_id Completed return line whose damaged units are scrapped
 * @return array|bool Result with a status, or false after a refusal. See scrap_submission_refusal().
 */
function submit_scrap_entry_for_core_approval($stock_id, $qty, $loc_code, $date_, $reason_code,
	$reason_detail = '', $from_bin_id = null, $scrap_loc_id = null, $serial_id = null, $batch_id = null, $memo = '', $return_line_id = null)
{
	$qty = (float)$qty;
	if ($qty <= 0)
		return false;

	$approval_registered = class_exists('ApprovalWorkflow') && ApprovalWorkflow::isRegistered(ST_WH_SCRAP);
	$approval_amount = (float)estimate_scrap_total_cost($stock_id, $qty);
	$approval_required = false;
	$approval = null;

	if ($approval_registered) {
		$approval = get_approval_workflow_service();
		$approval_required = $approval->isApprovalRequired(ST_WH_SCRAP, $approval_amount);
	}

	if (!$approval_registered || !$approval_required) {
		$approved_by = isset($_SESSION['wa_current_user']) ? (int)$_SESSION['wa_current_user']->user : null;
		$scrap_id = $return_line_id
			? \Notrinos\Warehouse\DamagedReturns::scrap($return_line_id, $qty, $date_, $reason_detail, $approved_by)
			: add_scrap_entry(
				$stock_id,
				$qty,
				$loc_code,
				$date_,
				$reason_code,
				$reason_detail,
				$from_bin_id,
				$scrap_loc_id,
				$serial_id,
				$batch_id,
				$memo,
				$approved_by
			);

		if (!$scrap_id)
			return false;

		return array('status' => 'auto_approved', 'scrap_id' => (int)$scrap_id);
	}

	// An approver can only post what is in stock, so the same checks run before the request is sent. The return line has its own.
	if (!$return_line_id) {
		if (!is_date($date_))
			return array('status' => 'refused', 'message' => _('The scrap date is invalid.'));
		if (!begin_transaction())
			return false;
		$refusal = scrap_stock_refusal($source, $stock_id, $qty, $loc_code, $date_, $reason_code, $from_bin_id, $scrap_loc_id, $serial_id, $batch_id);
		cancel_transaction();
		if ($refusal !== '')
			return array('status' => 'refused', 'message' => $refusal);
	}

	$draft_data = get_scrap_submission_data(
		$stock_id,
		$qty,
		$loc_code,
		$date_,
		$reason_code,
		$reason_detail,
		$from_bin_id,
		$scrap_loc_id,
		$serial_id,
		$batch_id,
		$memo
	);
	$original = null;
	if ($return_line_id) {
		$draft_data['return_line_id'] = (int)$return_line_id;
		$original = \Notrinos\Warehouse\DamagedReturns::originalPair($return_line_id);
	}

	// DIM-INV-002: the reviewed cost-recognition pair is captured as a pending revision and sealed into the
	// approval envelope, so a default that changes while the draft waits cannot re-attribute the scrap.
	$classification = array('payload' => array(), 'context' => array());
	if (function_exists('inventory_event_classification_draft'))
		$classification = inventory_event_classification_draft(ST_WH_SCRAP, array(
			inventory_event_classification_line($stock_id, $qty, $original,
				array('location' => (string)$loc_code, 'reason_code' => (string)$reason_code))),
			$date_, array('location' => (string)$loc_code));
	$draft_data = array_merge($draft_data, $classification['payload']);

	return $approval->submit(
		ST_WH_SCRAP,
		$draft_data,
		$approval_amount,
		array_merge(array(
			'summary' => sprintf(_('Scrap Entry %s x %s'), $stock_id, number_format2($qty, user_qty_dec())),
			'currency' => get_company_pref('curr_default'),
			'person_type' => PT_MISC,
			'person_id' => $_SESSION['wa_current_user']->user,
			'loc_code' => $loc_code,
		), $classification['context'])
	);
}

/**
 * Check if a scrap entry needs approval based on threshold value.
 *
 * The threshold is stored in company preferences as 'scrap_approval_threshold'.
 * If not set, no approval is required.
 *
 * @param float $total_cost Total cost of the scrap entry
 * @return bool True if approval is required
 */
function scrap_needs_approval($total_cost) {
	$threshold = get_company_pref('scrap_approval_threshold');
	if (!$threshold || $threshold <= 0) return false;
	return ($total_cost > $threshold);
}

/**
 * Approve a scrap entry.
 *
 * @param int $scrap_id Scrap ID
 * @return bool Success
 */
function approve_scrap_entry($scrap_id) {
	global $current_user;
	$user_id = $current_user ? $current_user : 0;

	$sql = "UPDATE " . TB_PREF . "wh_scrap SET approved_by = " . (int)$user_id
		. " WHERE scrap_id = " . (int)$scrap_id;
		return warehouse_config_dimension_write('wh_scrap', (int)$scrap_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not approve scrap entry') ? true : false;
	}) ? true : false;
}

/**
 * Get scrap entries pending approval (above threshold, not yet approved).
 *
 * @return resource DB result
 */
function get_scrap_pending_approval() {
	$threshold = get_company_pref('scrap_approval_threshold');
	if (!$threshold || $threshold <= 0) {
		// No threshold set — no entries need approval
		$sql = "SELECT * FROM " . TB_PREF . "wh_scrap WHERE 1=0";
		return db_query($sql, 'no-op');
	}

	$sql = "SELECT s.*, sm.description, sm.units,
		fl.loc_name AS from_loc_name
		FROM " . TB_PREF . "wh_scrap s
		LEFT JOIN " . TB_PREF . "stock_master sm ON sm.stock_id = s.stock_id
		LEFT JOIN " . TB_PREF . "wh_locations fl ON fl.loc_id = s.from_loc_id
		WHERE s.total_cost > " . db_escape($threshold)
		. " AND s.approved_by IS NULL
		ORDER BY s.total_cost DESC";
	return db_query($sql, 'Could not get pending scrap entries');
}

/**
 * Delete a scrap entry. Only deletes the scrap record — does NOT reverse the stock move or GL.
 * Reversals should be done via a separate void/reversal process.
 *
 * @param int $scrap_id Scrap ID
 * @return bool Success
 */
function delete_scrap_entry($scrap_id) {
	$sql = "DELETE FROM " . TB_PREF . "wh_scrap WHERE scrap_id = " . (int)$scrap_id;
		// Refused while the record retains a Dimension reference (closed/orphan included).
	return warehouse_config_dimension_write('wh_scrap', (int)$scrap_id, array(), function() use ($sql) {
		return db_query($sql, 'Could not delete scrap entry') ? true : false;
	}, true) ? true : false;
}

/**
 * Choice query for the serial number of a scrap entry: available, returned or quarantined serials (combo_input source).
 *
 * @param string $stock_id Item code
 * @return string SELECT of id and serial_no, by serial number
 */
function get_scrap_serial_choice_sql($stock_id)
{
	return "SELECT id, serial_no FROM " . TB_PREF . "serial_numbers"
		. " WHERE stock_id = " . db_escape($stock_id)
		. " AND status IN ('available', 'returned', 'quarantine', 'recalled') AND inactive=0"
		. " ORDER BY serial_no";
}

/**
 * Choice query for the batch of a scrap entry: active or quarantined batches (combo_input source).
 *
 * @param string $stock_id Item code
 * @return string SELECT of id and batch_no, by batch number
 */
function get_scrap_batch_choice_sql($stock_id)
{
	return "SELECT id, batch_no FROM " . TB_PREF . "stock_batches"
		. " WHERE stock_id = " . db_escape($stock_id)
		. " AND status IN ('active', 'quarantine', 'recalled') AND inactive=0"
		. " ORDER BY batch_no";
}
