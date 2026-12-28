<?php
namespace Notrinos\Warehouse;

/**
 * Bin side of a transfer between two sites, posted as a location transfer or shipped and received on a transfer order.
 *
 * At a site with bins the goods leave the bins they are in and, on arrival, wait in a putaway task until they are stored.
 * The bins the goods left are kept on a warehouse operation of the transfer, so that voiding it can put them back.
 *
 * Goods are rows with stock_id, quantity, batch_id and serial_ids.
 */
final class TransferBins
{
	/**
	 * Refuse goods without serial number or lot that wait for their inspection or failed it.
	 *
	 * Accepted goods must be put away first. Otherwise their putaway task would later show rejected goods as available.
	 *
	 * At a site with bins such goods never reach a bin, so a delivery cannot pick them. A transfer must not take them to
	 * another site either. A site without bins holds them as a quantity (InspectionHold). Call it before the stock
	 * movements are written, and again inside the transaction that posts them.
	 *
	 * @param string $from Source location
	 * @param array $goods Goods that leave without naming a bin
	 * @return string Refusal, or an empty string
	 */
	public static function heldRefusal($from, $goods)
	{
		if (!$goods)
			return '';
		$plain = array_filter(self::storable($goods), function ($row) { return !$row['batch_id'] && !$row['serial_ids']; });
		if (!get_wms_location_settings($from))
			return InspectionHold::refusal($from, $plain);
		$wanted = array();
		foreach ($plain as $row)
			$wanted[$row['stock_id']] = ($wanted[$row['stock_id']] ?? 0) + (float)$row['quantity'];
		foreach ($wanted as $stock_id => $quantity) {
			$held = self::heldOutsideBins($stock_id, $from);
			if ($held <= 0)
				continue;
			$lock = empty($GLOBALS['transaction_level']) ? '' : ' FOR UPDATE';
			$on_hand = db_fetch(db_query("SELECT COALESCE(SUM(qty),0) AS qty FROM ".TB_PREF."stock_moves WHERE stock_id=".db_escape($stock_id)
				." AND loc_code=".db_escape($from).$lock, 'could not read the stock of the site'));
			$bins = db_fetch(db_query("SELECT COALESCE(SUM(s.qty_on_hand),0) AS qty,COALESCE(SUM(IF(s.stock_status='available',s.qty_available,0)),0) AS free FROM ".TB_PREF."wh_bin_stock s
				JOIN ".TB_PREF."wh_locations b ON b.loc_id=s.wh_loc_id WHERE s.stock_id=".db_escape($stock_id)." AND b.warehouse_loc_code=".db_escape($from).$lock, 'could not read the bin stock'));
			$free = round($bins['free'] + max(0, $on_hand['qty'] - $bins['qty'] - $held), 4);
			if (round($quantity - $free, 4) > 0)
				return sprintf(_('Only %s of item %s can leave location %s. The rest waits for its quality inspection or putaway, or was rejected.'),
					number_format2(max(0, $free), get_qty_dec($stock_id)), $stock_id, $from);
		}
		return '';
	}

	/**
	 * Quantity of an inspected item without serial number or lot that must not leave yet and that is in no bin: what
	 * inspections have not accepted, and what still waits for its putaway.
	 *
	 * Goods credited to the supplier left the receipt line and count no longer. A receipt that stores its goods at once
	 * keeps the held quantity in the bin, where it is not available.
	 */
	private static function heldOutsideBins($stock_id, $site)
	{
		$lock = empty($GLOBALS['transaction_level']) ? '' : ' FOR UPDATE';
		$checks = db_query("SELECT trans_no,result,accepted_qty FROM ".TB_PREF."quality_inspections WHERE inspection_type='incoming' AND trans_type=".ST_SUPPRECEIVE
			." AND stock_id=".db_escape($stock_id)." AND batch_id IS NULL AND serial_id IS NULL AND loc_code=".db_escape($site)." ORDER BY id".$lock, 'could not check quality holds');
		$accepted = array();
		while ($check = db_fetch($checks))
			$accepted[(int)$check['trans_no']] = ($accepted[(int)$check['trans_no']] ?? 0) + ($check['result'] === 'pending' ? 0 : $check['accepted_qty']);
		$held = 0;
		foreach ($accepted as $grn => $quantity) {
			$kept = db_fetch(db_query("SELECT COALESCE(SUM(qty_recd),0) AS qty FROM ".TB_PREF."grn_items WHERE grn_batch_id=".$grn." AND item_code=".db_escape($stock_id)
				." AND batch_id IS NULL".$lock, 'could not check the inspected receipt'));
			if (round($kept['qty'] - $quantity, 4) <= 0)
				continue;
			$stored = db_query("SELECT op_id FROM ".TB_PREF."wh_operations WHERE source_doc_type=".ST_SUPPRECEIVE." AND source_doc_no=".$grn
				." AND op_type='receipt' AND op_status='done' AND next_op_id IS NULL AND parent_op_id IS NULL LIMIT 1", 'could not check the receipt task');
			if (!db_num_rows($stored))
				$held += $kept['qty'] - $quantity;
		}
		if ($accepted) {
			$tasks = db_query("SELECT o.source_doc_type,o.source_doc_no,l.qty_planned-l.qty_done AS qty FROM ".TB_PREF."wh_operation_lines l
				JOIN ".TB_PREF."wh_operations o ON o.op_id=l.op_id JOIN ".TB_PREF."wh_locations b ON b.loc_id=l.to_loc_id WHERE o.op_type='putaway'
				AND o.op_status IN ('draft','ready','in_progress') AND l.stock_id=".db_escape($stock_id)." AND l.batch_id IS NULL AND l.serial_id IS NULL
				AND l.qty_planned>l.qty_done AND b.warehouse_loc_code=".db_escape($site).$lock, 'could not check the open putaway');
			while ($task = db_fetch($tasks)) {
				$grn = (int)$task['source_doc_no'];
				$waiting = (float)$task['qty'];
				// Before the inspection the task still plans the whole receipt, which is counted above.
				if ($task['source_doc_type'] == ST_SUPPRECEIVE && isset($accepted[$grn])) {
					$waiting = min($waiting, $accepted[$grn]);
					$accepted[$grn] -= $waiting;
				}
				$held += $waiting;
			}
		}
		return round($held, 4);
	}

	/**
	 * Take goods that leave a site out of its bins. Call it inside the transaction of the transfer, after its stock
	 * movements were written.
	 *
	 * @param int $transfer_no Location transfer number
	 * @param string $from Source location
	 * @param string $to Destination location
	 * @param array $goods Goods that are still in a bin
	 * @return string Refusal, or an empty string
	 */
	public static function leave($transfer_no, $from, $to, $goods)
	{
		if (!$goods || !get_wms_location_settings($from))
			return '';
		self::load();
		$goods = self::storable($goods);
		$taken = array();
		foreach ($goods as $row) {
			$refusal = self::take($row, $from, $taken);
			if ($refusal !== '')
				return $refusal;
		}
		if ($taken) {
			$operation = add_wh_operation('transfer', 'done', ST_LOCTRANSFER, $transfer_no, null, null, null, null, null, 5, null, self::memo($transfer_no, $from, $to));
			foreach ($taken as $line)
				add_wh_operation_line($operation, $line['stock_id'], $line['quantity'], $line['quantity'], $line['bin_id'], null, $line['batch_id'], $line['serial_id']);
		}
		return '';
	}

	/**
	 * Create the putaway task for goods that arrived at a site with bins, inside the transaction of the transfer.
	 *
	 * @param int $transfer_no Location transfer number
	 * @param string $from Source location
	 * @param string $to Destination location
	 * @param array $goods Goods that have no bin yet
	 * @return string Refusal, or an empty string
	 */
	public static function arrive($transfer_no, $from, $to, $goods)
	{
		if (!$goods || !get_wms_location_settings($to))
			return '';
		self::load();
		$goods = self::storable($goods);
		$operation = null;
		foreach ($goods as $row) {
			$assignments = get_putaway_assignments_for_item($row['stock_id'], $to, $row['quantity']);
			foreach ($assignments as $assignment)
				if (!is_valid_putaway_bin_location($assignment['bin_loc_id'], $to))
					$assignments = array();
			if (!$assignments)
				return sprintf(_('No putaway bin found for item %s in warehouse %s.'), $row['stock_id'], $to);
			if ($operation === null)
				$operation = add_wh_operation('putaway', 'ready', ST_LOCTRANSFER, $transfer_no, null, null, null, null, null, 5, null, self::memo($transfer_no, $from, $to));
			add_wh_operation_assignment_lines($operation, $row, null, $assignments, $to);
		}
		return '';
	}

	/**
	 * Put the goods of a transfer back before its stock movements are voided.
	 *
	 * @param int $transfer_no Transfer number
	 * @return string Refusal, or an empty string
	 */
	public static function takeBack($transfer_no)
	{
		self::load();
		foreach (array('serial_movements', 'batch_movements') as $table) {
			$tracked = db_query("SELECT id FROM ".TB_PREF.$table." WHERE trans_type=".ST_LOCTRANSFER." AND trans_no=".(int)$transfer_no." LIMIT 1", 'could not check tracked goods');
			if (db_num_rows($tracked))
				return _('This transfer moved goods with serial or lot numbers. Post a transfer back instead of voiding it.');
		}
		$operations = db_query("SELECT op_id,op_type,op_status FROM ".TB_PREF."wh_operations WHERE source_doc_type=".ST_LOCTRANSFER." AND source_doc_no=".(int)$transfer_no
			." AND op_status<>'cancelled' ORDER BY op_id FOR UPDATE", 'could not lock the tasks of the transfer');
		while ($operation = db_fetch($operations)) {
			$stored = $operation['op_type'] === 'putaway';
			$lines = db_query("SELECT * FROM ".TB_PREF."wh_operation_lines WHERE op_id=".(int)$operation['op_id']." AND qty_done>0 ORDER BY line_id FOR UPDATE",
				'could not lock the lines of the transfer');
			while ($line = db_fetch($lines)) {
				$bin = $stored ? $line['to_loc_id'] : $line['from_loc_id'];
				if ($stored) {
					$rows = mobile_lock_bin_stock($bin, $line['stock_id'], null, null);
					if (count($rows) !== 1 || round($rows[0]['qty_available'] - $line['qty_done'], 4) < 0)
						return sprintf(_('Item %s was already used or moved at the destination. Post a transfer back instead of voiding this one.'), $line['stock_id']);
				}
				update_bin_stock($bin, $line['stock_id'], $stored ? -$line['qty_done'] : $line['qty_done']);
			}
			update_wh_operation_status($operation['op_id'], 'cancelled');
		}
		return '';
	}

	/** Take one row of goods out of its bins: a serial or lot from where it is, other goods in the removal order of the site. */
	private static function take($row, $site, &$taken)
	{
		$stock_id = $row['stock_id'];
		$bins = "FROM ".TB_PREF."wh_bin_stock s JOIN ".TB_PREF."wh_locations b ON b.loc_id=s.wh_loc_id WHERE s.stock_id=".db_escape($stock_id)
			." AND b.warehouse_loc_code=".db_escape($site);
		$tracked = db_query("SELECT s.* ".$bins." ORDER BY s.id FOR UPDATE", 'could not lock the bin stock of the transfer');
		$allocations = array();
		if ($row['serial_ids'] || $row['batch_id']) {
			while ($stock = db_fetch($tracked))
				if ($stock['stock_status'] === 'available' && $stock['qty_available'] > 0 && ($row['serial_ids'] ? in_array($stock['serial_id'], $row['serial_ids'])
					: !$stock['serial_id'] && $stock['batch_id'] == $row['batch_id']))
					$allocations[] = array('bin_loc_id' => $stock['wh_loc_id'], 'qty_to_pick' => (float)$stock['qty_available'], 'batch_id' => $stock['batch_id'], 'serial_id' => $stock['serial_id']);
		} else
			$allocations = execute_removal($stock_id, $site, $row['quantity'], null, true);
		$left = (float)$row['quantity'];
		foreach ($allocations as $allocation) {
			$quantity = min($left, $allocation['qty_to_pick']);
			if ($quantity <= 0)
				break;
			update_bin_stock($allocation['bin_loc_id'], $stock_id, -$quantity, $allocation['batch_id'], $allocation['serial_id']);
			$taken[] = array('stock_id' => $stock_id, 'quantity' => $quantity, 'bin_id' => $allocation['bin_loc_id'], 'batch_id' => $allocation['batch_id'], 'serial_id' => $allocation['serial_id']);
			$left = round($left - $quantity, 4);
		}
		if ($left <= 0)
			return '';
		// The rest can only be stock that was never put into a bin. Bins must not show more than the site holds.
		$in_bins = db_fetch(db_query("SELECT COALESCE(SUM(s.qty_on_hand),0) AS qty ".$bins, 'could not read the bin stock'));
		$on_hand = db_fetch(db_query("SELECT COALESCE(SUM(qty),0) AS qty FROM ".TB_PREF."stock_moves WHERE stock_id=".db_escape($stock_id)." AND loc_code=".db_escape($site),
			'could not read the stock of the site'));
		if ($in_bins['qty'] > 0 && round($in_bins['qty'] - $on_hand['qty'], 4) > 0)
			return sprintf(_('Only %s of item %s can leave the bins of location %s. The rest is reserved or on hold.'),
				number_format2($row['quantity'] - $left, get_qty_dec($stock_id)), $stock_id, $site);
		return '';
	}

	/** Goods that a warehouse stores in bins. Fixed assets are not. */
	private static function storable($goods)
	{
		return array_filter($goods, function ($row) { return get_mb_flag($row['stock_id']) !== 'F'; });
	}

	/** Note on the tasks of a transfer. */
	private static function memo($transfer_no, $from, $to)
	{
		return sprintf(_('Transfer #%d from %s to %s'), $transfer_no, $from, $to);
	}

	/** The maintained warehouse functions that a transfer uses. */
	private static function load()
	{
		global $path_to_root;
		foreach (array('db/warehouse_locations_db', 'db/warehouse_operations_db', 'warehouse_operations', 'removal_engine') as $file)
			include_once $path_to_root.'/inventory/warehouse/includes/'.$file.'.inc';
	}
}
