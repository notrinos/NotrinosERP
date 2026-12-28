<?php
namespace Notrinos\Warehouse;

/** Goods that leave a warehouse with a completed supplier return: check, bin, serial, lot and return line. */
final class SupplierReturns
{
	/**
	 * Lock the goods of one return line and check that they are there and free to leave.
	 *
	 * @param array $order Return order row
	 * @param array $line Return line row
	 * @return array|null The locked bin and the part of the quantity that was on hold, or null after showing the refusal
	 */
	public static function lockSource($order, $line)
	{
		global $path_to_root;
		$site = db_escape($order['warehouse_loc_code']);
		$quantity = (float)$line['qty_expected'];
		$bin_id = (int)$line['to_bin_id'];
		$serial_id = (int)$line['serial_id'];
		$batch_id = (int)$line['batch_id'];
		$item = db_fetch(db_query("SELECT m.track_by,l.wh_enabled FROM ".TB_PREF."stock_master m JOIN ".TB_PREF."locations l ON l.loc_code=".$site."
			WHERE m.stock_id=".db_escape($line['stock_id'])." FOR UPDATE", 'could not lock returned item'));
		if (!$item || $quantity <= 0
			|| (bool)$serial_id !== in_array($item['track_by'], array('serial', 'serial_batch', 'both'), true)
			|| (bool)$batch_id !== in_array($item['track_by'], array('batch', 'serial_batch', 'both'), true))
			return self::refuse($line, _('choose its serial or lot again'));

		$on_hold = false;
		if ($serial_id) {
			$serial = db_fetch(db_query("SELECT status,loc_code,wh_loc_id,batch_id FROM ".TB_PREF."serial_numbers WHERE id=".$serial_id."
				AND stock_id=".db_escape($line['stock_id'])." FOR UPDATE", 'could not lock returned serial'));
			if (!$serial || $quantity != 1 || $serial['loc_code'] !== $order['warehouse_loc_code'] || (int)$serial['wh_loc_id'] !== $bin_id
				|| (int)$serial['batch_id'] !== $batch_id || !in_array($serial['status'], array('available', 'quarantine', 'returned', 'recalled'), true))
				return self::refuse($line, _('the serial is not in this warehouse and bin'));
			$on_hold = $serial['status'] !== 'available';
		}
		if ($serial_id || $batch_id) {
			$identity = $serial_id ? 'serial_id='.$serial_id : 'serial_id IS NULL AND batch_id='.$batch_id;
			$inspections = db_query("SELECT id FROM ".TB_PREF."quality_inspections WHERE result='pending' AND inspection_type IN ('incoming','recall')
				AND ".$identity." AND (loc_code=".$site." OR loc_code IS NULL) FOR UPDATE", 'could not check open inspections');
			$returns = db_query("SELECT l.line_id FROM ".TB_PREF."wh_return_order_lines l JOIN ".TB_PREF."wh_return_orders o ON o.return_id=l.return_id
				WHERE o.return_type='customer' AND o.status IN ('received','inspected') AND o.warehouse_loc_code=".$site." AND l."
				.($serial_id ? 'serial_id='.$serial_id : 'batch_id='.$batch_id)." FOR UPDATE", 'could not check open customer returns');
			if (db_num_rows($inspections) || db_num_rows($returns))
				return self::refuse($line, _('finish its inspection or customer return first'));
		}

		$bin = null;
		if ($bin_id) {
			$bins = db_query("SELECT s.* FROM ".TB_PREF."wh_bin_stock s JOIN ".TB_PREF."wh_locations b ON b.loc_id=s.wh_loc_id
				WHERE b.warehouse_loc_code=".$site." AND s.wh_loc_id=".$bin_id." AND s.stock_id=".db_escape($line['stock_id'])."
				AND s.serial_id ".($serial_id ? '='.$serial_id : 'IS NULL')." AND s.batch_id ".($batch_id ? '='.$batch_id : 'IS NULL')." FOR UPDATE",
				'could not lock returned bin');
			$bin = db_num_rows($bins) === 1 ? db_fetch($bins) : null;
			if (!$bin || round($bin['qty_on_hand'] - $bin['qty_reserved'] - $quantity, 4) < 0)
				return self::refuse($line, _('the bin does not hold this quantity without reservations'));
		}
		if ($batch_id) {
			$lot = db_fetch(db_query("SELECT SUM(quantity) AS qty FROM ".TB_PREF."batch_movements WHERE batch_id=".$batch_id." AND loc_code=".$site
				." FOR UPDATE", 'could not check returned lot'));
			if (round($lot['qty'] - $quantity, 4) < 0)
				return self::refuse($line, _('the lot does not hold this quantity'));
		}
		// Only tracked goods that never reached a bin, such as rejects, can leave a warehouse with bins without naming one.
		if ($item['wh_enabled'] && !$bin && !($serial_id ? $on_hold : $batch_id && round(self::unbinned($batch_id, $site, $lot['qty']) - $quantity, 4) >= 0))
			return self::refuse($line, _('choose the bin that holds it'));

		$held = $on_hold ? $quantity : 0;
		if (!$serial_id && !$batch_id && !$item['wh_enabled']) {
			$held = InspectionHold::disposable($line['stock_id'], $order['warehouse_loc_code'], $quantity, true);
			if ($held === false)
				return self::refuse($line, _('finish its inspection or customer return first'));
		}
		if ($batch_id && !$serial_id) {
			require_once $path_to_root.'/inventory/includes/db/stock_batches_db.inc';
			$held = min($quantity, batch_held_quantity($batch_id, $order['warehouse_loc_code']), $bin ? self::unavailable($bin) : $quantity);
		}
		return array('bin' => $bin, 'held' => $held);
	}

	/**
	 * Take the goods out of their bin, serial and lot, and record on the line how many of them were on hold.
	 *
	 * @param array $order Return order row
	 * @param array $line Return line row
	 * @param array $source Result of lockSource()
	 * @param int $trans_no Inventory adjustment that posts the return
	 * @param string $date Posting date in the user's format
	 * @param string $reference Reference of the adjustment
	 * @param int $stock_move_id Stock movement of this line
	 * @return void
	 */
	public static function record($order, $line, $source, $trans_no, $date, $reference, $stock_move_id)
	{
		global $path_to_root;
		$quantity = (float)$line['qty_expected'];
		$site = $order['warehouse_loc_code'];
		$note = sprintf(_('Returned to supplier with RO#%s'), $order['return_no']);
		if ($source['bin']) {
			require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_locations_db.inc';
			$released = max(0, round($quantity - self::unavailable($source['bin']), 4));
			warehouse_config_dimension_update('wh_bin_stock', $source['bin']['id'], "UPDATE ".TB_PREF."wh_bin_stock SET qty_on_hand=qty_on_hand-"
				.$quantity.",qty_available=qty_available-".$released." WHERE id=".(int)$source['bin']['id'], 'could not reduce returned bin');
			recalculate_bin_capacity($source['bin']['wh_loc_id']);
		}
		if ($line['serial_id']) {
			// The same final status as a serial returned with a supplier credit.
			require_once $path_to_root.'/inventory/includes/db/serial_numbers_db.inc';
			update_serial_status($line['serial_id'], 'scrapped', ST_INVADJUST, $trans_no, $site, null, $date, $reference, $note, $stock_move_id);
			traceability_dimension_update('serial_numbers', $line['serial_id'], "UPDATE ".TB_PREF."serial_numbers SET wh_loc_id=NULL
				WHERE id=".(int)$line['serial_id'], 'could not clear returned serial bin');
		}
		if ($line['batch_id']) {
			require_once $path_to_root.'/inventory/includes/db/stock_batches_db.inc';
			add_batch_movement($line['batch_id'], ST_INVADJUST, $trans_no, $site, $line['to_bin_id'] ?: null, -$quantity, $date, $reference, $note, $stock_move_id);
		}
		warehouse_config_dimension_update('wh_return_order_lines', $line['line_id'], "UPDATE ".TB_PREF."wh_return_order_lines SET qty_received=".$quantity
			.",qty_good=".($quantity - $source['held']).",qty_damaged=".$source['held'].",disposition_code='return_to_vendor' WHERE line_id="
			.(int)$line['line_id'], 'could not update returned line');
	}

	/** Quantity of a bin that is neither reserved nor available, such as rejected or quarantined goods. */
	private static function unavailable($bin)
	{
		return max(0, round($bin['qty_on_hand'] - $bin['qty_reserved'] - $bin['qty_available'], 4));
	}

	/** Quantity of a lot at a site that no bin holds. */
	private static function unbinned($batch_id, $site, $lot_quantity)
	{
		$bins = db_fetch(db_query("SELECT SUM(s.qty_on_hand) AS qty FROM ".TB_PREF."wh_bin_stock s JOIN ".TB_PREF."wh_locations b ON b.loc_id=s.wh_loc_id
			WHERE b.warehouse_loc_code=".$site." AND s.batch_id=".$batch_id." FOR UPDATE", 'could not check binned lot'));
		return $lot_quantity - $bins['qty'];
	}

	/** Show why a line cannot leave. */
	private static function refuse($line, $reason)
	{
		display_error(sprintf(_('%s cannot be returned to the supplier: %s.'), $line['stock_id'], $reason));
		return null;
	}
}
