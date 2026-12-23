<?php
namespace Notrinos\Warehouse;

/**
 * Warehouse side of a goods receipt that is voided or partly removed.
 *
 * What was not put away yet leaves the open putaway task. What is in a bin leaves the bins of the site, first the ones the
 * receipt was stored in. When too little of it is still free there, the receipt stays.
 */
final class ReceiptStock
{
	/**
	 * Take all goods of a receipt out of the warehouse and cancel its tasks. Call it inside the voiding transaction, while
	 * the receipt lines still hold their quantities.
	 *
	 * @param int $grn_no Goods receipt number
	 * @return string Refusal, or an empty string
	 */
	public static function takeBack($grn_no)
	{
		$no = (int)$grn_no;
		$tasks = db_query("SELECT o.op_id,o.op_type,o.op_status,o.memo,COALESCE(SUM(l.qty_done),0) AS moved FROM ".TB_PREF."wh_operations o LEFT JOIN ".TB_PREF."wh_operation_lines l
			ON l.op_id=o.op_id WHERE o.source_doc_type=".ST_SUPPRECEIVE." AND o.source_doc_no=".$no." GROUP BY o.op_id ORDER BY o.op_id", 'could not read the tasks of the receipt');
		$open = array();
		while ($task = db_fetch($tasks)) {
			if ($task['op_type'] === 'ship' && $task['op_status'] !== 'cancelled' && ($task['op_status'] === 'done' || $task['moved'] > 0))
				return sprintf(_('Goods of this receipt left the warehouse with operation #%d. The receipt cannot be voided.'), $task['op_id']);
			$open[] = $task;
		}
		$receipt = db_fetch(db_query("SELECT * FROM ".TB_PREF."grn_batch WHERE id=".$no, 'could not read the receipt'));
		$rows = db_query("SELECT * FROM ".TB_PREF."grn_items WHERE grn_batch_id=".$no." AND qty_recd>0 ORDER BY id", 'could not read the receipt lines');
		$lines = array();
		while ($row = db_fetch($rows))
			$lines[] = $row;
		self::load();
		foreach ($lines as $line) {
			$refusal = self::remove($line, $receipt, (float)$line['qty_recd']);
			if ($refusal !== '')
				return $refusal;
		}
		foreach ($open as $task)
			if ($task['op_status'] !== 'cancelled')
				warehouse_config_dimension_update('wh_operations', (int)$task['op_id'], "UPDATE ".TB_PREF."wh_operations SET op_status='cancelled', memo="
					.db_escape(trim($task['memo']."\n"._('Goods receipt voided.')))." WHERE op_id=".(int)$task['op_id'], 'could not cancel the task of the receipt');
		return '';
	}

	/**
	 * Take a quantity of one receipt line out of the bins, and out of the serial numbers and lots it created.
	 *
	 * @param array $line Receipt line
	 * @param array $receipt Receipt header
	 * @param float $quantity Quantity to remove
	 * @return string Refusal, or an empty string
	 */
	public static function remove($line, $receipt, $quantity)
	{
		self::load();
		$no = (int)$line['grn_batch_id'];
		$stock_id = $line['item_code'];
		$site = $receipt['loc_code'];
		$batch_id = $line['batch_id'] ? (int)$line['batch_id'] : null;
		$date = sql2date($receipt['delivery_date']);
		$note = sprintf(_('Removed via GRN removal (GRN #%d)'), $no);
		if (item_has_serial_tracking($stock_id)) {
			$left = (int)round($quantity);
			foreach (get_grn_serial_ids_from_json($line['serial_numbers_json'], $stock_id) as $serial_id) {
				$serial = db_fetch(db_query("SELECT * FROM ".TB_PREF."serial_numbers WHERE id=".(int)$serial_id." FOR UPDATE", 'could not lock the received serial'));
				if ($left <= 0 || !$serial || $serial['status'] !== 'available' || $serial['loc_code'] !== $site)
					continue;
				if ($serial['wh_loc_id'])
					update_bin_stock($serial['wh_loc_id'], $stock_id, -1, $serial['batch_id'] ? (int)$serial['batch_id'] : null, (int)$serial_id);
				self::shrinkPutaway($no, $stock_id, "l.serial_id=".(int)$serial_id, 1);
				update_serial_status($serial_id, 'scrapped', ST_SUPPRECEIVE, $no, $site, '', $date, '', $note);
				traceability_dimension_update('serial_numbers', (int)$serial_id, "UPDATE ".TB_PREF."serial_numbers SET wh_loc_id=NULL WHERE id=".(int)$serial_id, 'could not take the serial out of its bin');
				$left--;
			}
			if ($left > 0)
				return sprintf(_('%d serial number(s) of item %s from this receipt were already used, moved to another location or are on hold.'), $left, $stock_id);
		} else {
			$refusal = self::leaveBins($no, $site, $stock_id, $batch_id, (float)$quantity, $line['inspection_status']);
			if ($refusal !== '')
				return $refusal;
		}
		if ($batch_id && item_has_batch_tracking($stock_id))
			add_batch_movement($batch_id, ST_SUPPRECEIVE, $no, $site, null, -$quantity, $date, '', $note);
		return '';
	}

	/** Take goods without a serial number out of the open putaway first and then out of the bins. */
	private static function leaveBins($no, $site, $stock_id, $batch_id, $quantity, $inspection)
	{
		$identity = "l.serial_id IS NULL AND l.batch_id <=> ".($batch_id ? $batch_id : 'NULL');
		// Goods are stored by a putaway, or by the receipt itself when nothing follows it.
		$stored = 0.0;
		$bins = array(0);
		$rows = db_query("SELECT l.to_loc_id,l.qty_done FROM ".TB_PREF."wh_operation_lines l JOIN ".TB_PREF."wh_operations o ON o.op_id=l.op_id
			WHERE o.source_doc_type=".ST_SUPPRECEIVE." AND o.source_doc_no=".$no." AND o.op_status<>'cancelled' AND l.stock_id=".db_escape($stock_id)." AND ".$identity."
			AND l.qty_done>0 AND l.to_loc_id IS NOT NULL AND (o.op_type='putaway' OR (o.op_type='receipt' AND o.next_op_id IS NULL AND o.parent_op_id IS NULL)) FOR UPDATE", 'could not lock the stored goods of the receipt');
		while ($row = db_fetch($rows)) {
			$stored += $row['qty_done'];
			$bins[] = (int)$row['to_loc_id'];
		}
		$waiting = self::shrinkPutaway($no, $stock_id, $identity, $quantity);
		$take = min(round($quantity - $waiting, 4), round($stored, 4));
		if ($take <= 0)
			return '';
		if (in_array($inspection, array('fail', 'partial'), true))
			return sprintf(_('Inspection rejected goods of item %s from this receipt. Send them back with a supplier return instead.'), $stock_id);
		$held = $inspection === 'pending' ? $take : 0.0;
		$rows = db_query("SELECT s.*, s.wh_loc_id IN (".implode(',', $bins).") AS own FROM ".TB_PREF."wh_bin_stock s JOIN ".TB_PREF."wh_locations b ON b.loc_id=s.wh_loc_id
			WHERE b.warehouse_loc_code=".db_escape($site)." AND s.stock_id=".db_escape($stock_id)." AND s.serial_id IS NULL AND s.batch_id <=> ".($batch_id ? $batch_id : 'NULL')."
			AND s.stock_status='available' ORDER BY own DESC, s.id FOR UPDATE", 'could not lock the bins of the receipt');
		$left = $take;
		$balances = array();
		while ($row = db_fetch($rows))
			$balances[] = $row;
		foreach ($balances as $row) {
			// Goods that wait for inspection are in the bin but not available. They leave with their hold.
			$release = $row['own'] ? min($held, max(0, round($row['qty_on_hand'] - $row['qty_reserved'] - $row['qty_available'], 4))) : 0;
			$out = min($left, round($row['qty_available'] + $release, 4));
			if ($out <= 0)
				continue;
			$release = min($release, $out);
			if ($release > 0) {
				warehouse_config_dimension_update('wh_bin_stock', (int)$row['id'], "UPDATE ".TB_PREF."wh_bin_stock SET qty_available=qty_available+".$release." WHERE id=".(int)$row['id'], 'could not release the uninspected goods');
				$held = round($held - $release, 4);
			}
			update_bin_stock($row['wh_loc_id'], $stock_id, -$out, $batch_id);
			$left = round($left - $out, 4);
		}
		return $left <= 0 ? '' : sprintf(_('Only %s of the %s units of item %s that this receipt stored are still free in the bins of location %s. The rest was used, moved out or is on hold.'),
			number_format2($take - $left, get_qty_dec($stock_id)), number_format2($take, get_qty_dec($stock_id)), $stock_id, $site);
	}

	/** Reduce what the open putaway of a receipt still has to store. Answer the reduction. */
	private static function shrinkPutaway($no, $stock_id, $identity, $quantity)
	{
		$rows = db_query("SELECT l.line_id,l.qty_planned,l.qty_done FROM ".TB_PREF."wh_operation_lines l JOIN ".TB_PREF."wh_operations o ON o.op_id=l.op_id
			WHERE o.source_doc_type=".ST_SUPPRECEIVE." AND o.source_doc_no=".$no." AND o.op_type='putaway' AND o.op_status IN ('draft','ready','in_progress')
			AND l.stock_id=".db_escape($stock_id)." AND ".$identity." AND l.qty_planned>l.qty_done ORDER BY l.line_id FOR UPDATE", 'could not lock the open putaway');
		$lines = array();
		while ($row = db_fetch($rows))
			$lines[] = $row;
		$left = $quantity;
		foreach ($lines as $line) {
			$cut = min($left, round($line['qty_planned'] - $line['qty_done'], 4));
			if ($cut <= 0)
				break;
			warehouse_config_dimension_update('wh_operation_lines', (int)$line['line_id'], "UPDATE ".TB_PREF."wh_operation_lines SET qty_planned=qty_planned-".$cut
				." WHERE line_id=".(int)$line['line_id'], 'could not reduce the open putaway');
			$left = round($left - $cut, 4);
		}
		return round($quantity - $left, 4);
	}

	/** The maintained warehouse and tracking functions that a removed receipt uses. */
	private static function load()
	{
		global $path_to_root;
		foreach (array('includes/db/serial_batch_db', 'includes/db/serial_numbers_db', 'includes/db/stock_batches_db', 'warehouse/includes/db/warehouse_locations_db',
			'warehouse/includes/db/warehouse_operations_db', 'warehouse/includes/warehouse_operations') as $file)
			include_once $path_to_root.'/inventory/'.$file.'.inc';
	}
}
