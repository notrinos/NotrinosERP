<?php
namespace Notrinos\Warehouse;

/**
 * Inbound warehouse tasks: receipt into staging, quality check and putaway into a storage bin.
 *
 * The goods receipt or location transfer already posted the quantity of the site. Only putaway adds it to a bin, once,
 * whether the task is completed on Receipt Operations or confirmed with the mobile scanner.
 */
final class PutawayTasks
{
	/**
	 * Complete a started inbound task from Receipt Operations.
	 *
	 * @param int $op_id Operation
	 * @return string Refusal, or an empty string when the task was completed
	 */
	public static function complete($op_id)
	{
		self::load();
		if (!begin_transaction())
			return _('The operation could not be completed.');
		try {
			$refusal = self::completeLocked((int)$op_id);
			if ($refusal === '' && !commit_transaction())
				$refusal = _('The operation could not be completed.');
		} catch (\Throwable $exception) {
			cancel_transaction();
			throw $exception;
		}
		if ($refusal !== '')
			cancel_transaction();
		return $refusal;
	}

	/**
	 * Add stock of a putaway line to its bin. Call it inside the transaction that records the progress of the line.
	 *
	 * @param array $line Operation line with stock_id, to_loc_id, batch_id and serial_id
	 * @param string $site Warehouse of the task
	 * @param float $quantity Quantity to store
	 * @param string|null $expiry Expiry date of the lot
	 * @return string Refusal, or an empty string when the bin holds the quantity
	 */
	public static function store($line, $site, $quantity, $expiry = null)
	{
		self::load();
		$bin = $line['to_loc_id'];
		if (!is_valid_putaway_bin_location($bin, $site))
			return _('Choose an active storage bin in this warehouse.');
		$rows = mobile_lock_bin_stock($bin, $line['stock_id'], $line['batch_id'], $line['serial_id']);
		if (count($rows) > 1 || ($rows && ($rows[0]['stock_status'] !== 'available' || $rows[0]['qty_reserved'] != 0)))
			return _('The bin stock is held or reserved.');
		if ($line['serial_id'] && mobile_serial_has_bin_stock($line['serial_id']))
			return _('The serial is already assigned to a bin.');
		$capacity = check_can_store($bin, $line['stock_id'], $quantity, null, null, $line['batch_id']);
		if (!$capacity['ok'])
			return implode(' ', $capacity['errors']);
		update_bin_stock($bin, $line['stock_id'], $quantity, $line['batch_id'], $line['serial_id'], $expiry);
		if ($line['serial_id'])
			update_serial_put_away_location($line['serial_id'], $site, $bin);
		return '';
	}

	/** Check the task under its lock, store what a putaway still has to store and close it. */
	private static function completeLocked($op_id)
	{
		$task = db_fetch(db_query("SELECT o.*, p.op_status AS parent_status FROM ".TB_PREF."wh_operations o
			LEFT JOIN ".TB_PREF."wh_operations p ON p.op_id=o.parent_op_id WHERE o.op_id=".$op_id." FOR UPDATE", 'could not lock inbound task'));
		if (!$task || !in_array($task['op_type'], array('receipt', 'quality_check', 'putaway'), true))
			return _('Invalid operation id for Complete action.');
		if ($task['op_status'] !== 'in_progress')
			return sprintf(_('Operation #%d can only be completed from In Progress status.'), $op_id);
		if ($task['parent_op_id'] && $task['parent_status'] !== 'done')
			return sprintf(_('Complete operation #%d first.'), $task['parent_op_id']);
		if ($task['op_type'] === 'putaway') {
			$site = self::site($task);
			$lines = db_query("SELECT l.*, b.expiry_date FROM ".TB_PREF."wh_operation_lines l LEFT JOIN ".TB_PREF."stock_batches b ON b.id=l.batch_id
				WHERE l.op_id=".$op_id." ORDER BY l.line_id FOR UPDATE", 'could not lock putaway lines');
			while ($line = db_fetch($lines)) {
				$open = round($line['qty_planned'] - $line['qty_done'], 4);
				if ($open <= 0)
					continue;
				$refusal = self::arrivalRefusal($task, $line, $site);
				if ($refusal === '')
					$refusal = self::store($line, $site, $open, $line['expiry_date']);
				if ($refusal !== '')
					return $line['stock_id'].': '.$refusal;
			}
		}
		complete_wh_operation($op_id);
		return '';
	}

	/** Site that the source document brought the goods to. */
	private static function site($task)
	{
		if ((int)$task['source_doc_type'] === ST_SUPPRECEIVE)
			$sql = "SELECT loc_code FROM ".TB_PREF."grn_batch WHERE id=".(int)$task['source_doc_no'];
		else
			$sql = "SELECT loc_code FROM ".TB_PREF."stock_moves WHERE type=".(int)$task['source_doc_type']." AND trans_no=".(int)$task['source_doc_no']
				." AND qty>0 LIMIT 1";
		$row = db_fetch(db_query($sql, 'could not find the site of the putaway'));
		return $row ? $row['loc_code'] : '';
	}

	/** Why the goods of a line cannot be stored yet: not received any more, not inspected, held or already stored. */
	private static function arrivalRefusal($task, $line, $site)
	{
		$arrived = 0;
		if ((int)$task['source_doc_type'] === ST_SUPPRECEIVE) {
			$items = mobile_lock_receipt_items($task['source_doc_no'], $line['stock_id'], $line['batch_id']);
			while ($item = db_fetch($items)) {
				if (!in_array($item['inspection_status'], array('none', 'pass', 'partial'), true))
					return _('Complete quality inspection before putaway.');
				$arrived += $item['qty_recd'];
			}
		} else {
			$moves = db_query("SELECT qty FROM ".TB_PREF."stock_moves WHERE type=".(int)$task['source_doc_type']." AND trans_no=".(int)$task['source_doc_no']
				." AND stock_id=".db_escape($line['stock_id'])." AND loc_code=".db_escape($site)." AND qty>0 FOR UPDATE", 'could not check the arrived quantity');
			while ($move = db_fetch($moves))
				$arrived += $move['qty'];
		}
		if (round($arrived - $line['qty_planned'], 4) < 0)
			return _('The source document no longer brings in this quantity.');
		if ($line['serial_id']) {
			$serial = db_fetch(db_query("SELECT loc_code, wh_loc_id FROM ".TB_PREF."serial_numbers WHERE id=".(int)$line['serial_id']." FOR UPDATE", 'could not lock the serial'));
			if (!$serial || $serial['loc_code'] !== $site || $serial['wh_loc_id'])
				return _('The serial is no longer waiting at this warehouse.');
		}
		if (!tracking_can_release($line['stock_id'], $line['serial_id'], $line['batch_id']))
			return _('The stock is held.');
		return '';
	}

	/** The maintained warehouse and tracking functions that these tasks use. */
	private static function load()
	{
		global $path_to_root;
		foreach (array('includes/db/serial_batch_db', 'includes/db/serial_numbers_db', 'includes/db/stock_batches_db', 'warehouse/includes/db/warehouse_locations_db',
			'warehouse/includes/db/warehouse_operations_db', 'warehouse/includes/warehouse_operations') as $file)
			include_once $path_to_root.'/inventory/'.$file.'.inc';
	}
}
