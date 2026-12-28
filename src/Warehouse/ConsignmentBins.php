<?php
namespace Notrinos\Warehouse;

/**
 * Bin side of consumed consignment goods at a site with Warehouse Management.
 *
 * The consumption brings the goods into the stock of the site. Like goods of a location transfer they wait in a putaway
 * task until they are in a bin. Voiding the consumption takes them out of the bins and cancels the task.
 */
final class ConsignmentBins
{
	/**
	 * Create the putaway task of a consumption. Call it inside its transaction, after the stock movement was written.
	 *
	 * @param int $adjustment_no Stock adjustment of the consumption
	 * @param array $record Consignment record
	 * @param float $quantity Consumed quantity
	 * @return array Task number, 0 when there is none, and refusal, empty when the goods have their place
	 */
	public static function store($adjustment_no, $record, $quantity)
	{
		self::load();
		$site = $record['loc_code'];
		if (!get_wms_location_settings($site) || !self::storable($record))
			return array(0, '');
		$assignments = get_putaway_assignments_for_item($record['stock_id'], $site, $quantity);
		foreach ($assignments as $assignment)
			if (!is_valid_putaway_bin_location($assignment['bin_loc_id'], $site))
				$assignments = array();
		if (!$assignments)
			return array(0, sprintf(_('No putaway bin found for item %s in warehouse %s.'), $record['stock_id'], $site));
		$task = add_wh_operation('putaway', 'ready', ST_INVADJUST, $adjustment_no, null, null, null, null, null, 5, null,
			sprintf(_('Consignment #%d consumed'), $record['id']));
		add_wh_operation_assignment_lines($task, array('stock_id' => $record['stock_id'], 'quantity' => $quantity,
			'batch_id' => $record['batch_id'] ? (int)$record['batch_id'] : null, 'std_cost' => (float)$record['unit_cost']), null, $assignments, $site);
		return array((int)$task, '');
	}

	/**
	 * Take the goods of a consumption out of the bins, first out of those they were put into, and cancel its task.
	 * Call it inside the voiding transaction. A consumption from before the tasks existed has nothing to take back.
	 *
	 * @param int $adjustment_no Stock adjustment of the consumption
	 * @param string $site Location of the consignment record
	 * @return string Refusal, or an empty string
	 */
	public static function takeBack($adjustment_no, $site)
	{
		self::load();
		$tasks = db_query("SELECT op_id FROM ".TB_PREF."wh_operations WHERE source_doc_type=".ST_INVADJUST." AND source_doc_no=".(int)$adjustment_no
			." AND op_type='putaway' AND op_status<>'cancelled' ORDER BY op_id FOR UPDATE", 'could not lock the putaway of the consumption');
		while ($task = db_fetch($tasks)) {
			$stored = db_query("SELECT * FROM ".TB_PREF."wh_operation_lines WHERE op_id=".(int)$task['op_id']." AND qty_done>0 ORDER BY line_id FOR UPDATE",
				'could not lock the stored goods of the consumption');
			while ($line = db_fetch($stored)) {
				$left = self::leaveBins($line, $site);
				if ($left > 0)
					return sprintf(_('%s of item %s are no longer free in the bins of location %s. They were moved out, are reserved or on hold.'),
						number_format2($left, get_qty_dec($line['stock_id'])), $line['stock_id'], $site);
			}
			update_wh_operation_status($task['op_id'], 'cancelled');
		}
		return '';
	}

	/** Take the quantity of a finished line out of its bin and then out of other bins of the site. Answer what is missing. */
	private static function leaveBins($line, $site)
	{
		$left = (float)$line['qty_done'];
		$rows = db_query("SELECT stock.* FROM ".TB_PREF."wh_bin_stock stock JOIN ".TB_PREF."wh_locations bin ON bin.loc_id=stock.wh_loc_id
			WHERE bin.warehouse_loc_code=".db_escape($site)." AND stock.stock_id=".db_escape($line['stock_id'])." AND stock.serial_id IS NULL
			AND stock.batch_id <=> ".($line['batch_id'] ? (int)$line['batch_id'] : 'NULL')." AND stock.stock_status='available' AND stock.qty_available>0
			ORDER BY stock.wh_loc_id=".(int)$line['to_loc_id']." DESC, stock.id FOR UPDATE", 'could not lock the bins of the consumption');
		$balances = array();
		while ($row = db_fetch($rows))
			$balances[] = $row;
		foreach ($balances as $row) {
			$quantity = min($left, (float)$row['qty_available']);
			if ($quantity <= 0)
				break;
			update_bin_stock($row['wh_loc_id'], $line['stock_id'], -$quantity, $row['batch_id'] ? (int)$row['batch_id'] : null);
			$left = round($left - $quantity, 4);
		}
		return $left;
	}

	/**
	 * Whether the goods can be put into a bin. A consignment record holds no serial numbers, and only some name their lot.
	 * Goods that need a number get no task, because a bin could not say which ones it holds.
	 */
	private static function storable($record)
	{
		return !item_has_serial_tracking($record['stock_id']) && (!item_has_batch_tracking($record['stock_id']) || $record['batch_id']);
	}

	/** The maintained warehouse and tracking functions that these tasks use. */
	private static function load()
	{
		global $path_to_root;
		foreach (array('includes/db/serial_batch_db', 'includes/db/stock_batches_db', 'warehouse/includes/db/warehouse_locations_db',
			'warehouse/includes/db/warehouse_operations_db', 'warehouse/includes/warehouse_operations') as $file)
			include_once $path_to_root.'/inventory/'.$file.'.inc';
	}
}
