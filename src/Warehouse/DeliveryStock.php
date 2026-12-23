<?php
namespace Notrinos\Warehouse;

/**
 * Warehouse side of a posted sales delivery that is voided or posted again.
 *
 * As long as the goods are in the warehouse, their bins, serial numbers and lots go back to where they were and the open
 * tasks are cancelled. Once somebody confirmed that they left, the delivery stays and a customer return corrects it.
 */
final class DeliveryStock
{
	/** Mark on an operation whose goods went back, so that a later change does not return them twice. */
	private const MARK = 'stock_returned';

	/**
	 * Why a delivery can no longer be voided or changed, or an empty string.
	 *
	 * @param int $delivery_no Delivery number
	 * @return string
	 */
	public static function refusal($delivery_no)
	{
		$no = (int)$delivery_no;
		$tasks = db_query("SELECT o.op_id,o.op_status,o.parent_op_id,o.started_at,COALESCE(SUM(l.qty_done),0) AS shipped FROM ".TB_PREF."wh_operations o
			LEFT JOIN ".TB_PREF."wh_operation_lines l ON l.op_id=o.op_id WHERE o.source_doc_type=".ST_CUSTDELIVERY." AND o.source_doc_no=".$no
			." AND o.op_type='ship' AND o.op_status<>'cancelled' GROUP BY o.op_id", 'could not check the shipping tasks');
		while ($task = db_fetch($tasks)) {
			// With one outbound step the task closes itself when the delivery is posted. Nobody confirmed that the goods left.
			$closed_itself = $task['op_status'] === 'done' && !$task['parent_op_id'] && !$task['started_at'];
			if (!$closed_itself && ($task['op_status'] === 'done' || $task['shipped'] > 0))
				return sprintf(_('The goods of this delivery left the warehouse with operation #%d. Post a customer return instead of voiding or changing the delivery.'), $task['op_id']);
		}
		$packages = self::packages($no);
		while ($package = db_fetch($packages)) {
			if (in_array($package['status'], array('shipped', 'delivered'), true))
				return sprintf(_('Package %s of this delivery was shipped. Post a customer return instead of voiding or changing the delivery.'), $package['package_code']);
			if ($package['shipment'])
				return sprintf(_('Package %s of this delivery is on shipment #%d. Remove it from the shipment first.'), $package['package_code'], $package['shipment']);
			if ($package['others'])
				return sprintf(_('Package %s also holds goods of another delivery. Cancel that package first.'), $package['package_code']);
		}
		$serials = db_query("SELECT id,serial_no,status,batch_id FROM ".TB_PREF."serial_numbers WHERE delivery_id=".$no, 'could not check the delivered serials');
		while ($serial = db_fetch($serials)) {
			self::load();
			if ($serial['status'] !== 'delivered' || tracking_has_open_recall($serial['id'], $serial['batch_id']))
				return sprintf(_('Serial %s of this delivery was returned, serviced or recalled since. The delivery cannot be voided or changed.'), $serial['serial_no']);
		}
		return '';
	}

	/**
	 * Return the goods of a delivery to stock and cancel its tasks. Call it inside the transaction that voids the delivery
	 * or posts it again, while its stock movements still exist.
	 *
	 * @param int $delivery_no Delivery number
	 * @return string Refusal, or an empty string
	 */
	public static function takeBack($delivery_no)
	{
		$no = (int)$delivery_no;
		db_query("SELECT op_id FROM ".TB_PREF."wh_operations WHERE source_doc_type=".ST_CUSTDELIVERY." AND source_doc_no=".$no." FOR UPDATE", 'could not lock the tasks of the delivery');
		db_query("SELECT id FROM ".TB_PREF."serial_numbers WHERE delivery_id=".$no." FOR UPDATE", 'could not lock the delivered serials');
		$refusal = self::refusal($no);
		if ($refusal !== '')
			return $refusal;
		$move = db_fetch(db_query("SELECT loc_code,tran_date,reference FROM ".TB_PREF."stock_moves WHERE type=".ST_CUSTDELIVERY." AND trans_no=".$no." LIMIT 1", 'could not find the site of the delivery'));
		if (!$move)
			return '';

		$packages = self::packages($no);
		$codes = array();
		while ($package = db_fetch($packages))
			$codes[] = $package['package_id'];
		foreach ($codes as $package_id) {
			self::load();
			$result = cancel_package($package_id);
			if (!$result['success'])
				return $result['message'];
		}
		$bins = self::returnToBins($no, $move['loc_code']);
		self::returnSerials($no, $move, $bins);
		self::returnLots($no, $move);
		return '';
	}

	/** Put the goods back into the bins that the first task of every posting names, and cancel all tasks. Answer the bins of the serials. */
	private static function returnToBins($no, $site)
	{
		$serial_bins = array();
		$rows = db_query("SELECT * FROM ".TB_PREF."wh_operations WHERE source_doc_type=".ST_CUSTDELIVERY." AND source_doc_no=".$no." ORDER BY op_id", 'could not read the tasks of the delivery');
		$tasks = array();
		while ($row = db_fetch($rows))
			$tasks[] = $row;
		foreach ($tasks as $task) {
			$custom = json_decode((string)$task['custom_data'], true);
			$custom = is_array($custom) ? $custom : array();
			if (!empty($custom[self::MARK]))
				continue;
			self::load();
			// A picking wave plans the same goods once more without moving them.
			if (!$task['parent_op_id'] && !$task['wave_id'] && in_array($task['op_type'], array('pick', 'ship'), true)) {
				$lines = db_query("SELECT l.*, t.can_store FROM ".TB_PREF."wh_operation_lines l LEFT JOIN ".TB_PREF."wh_locations b ON b.loc_id=l.from_loc_id AND b.warehouse_loc_code=".db_escape($site)
					." LEFT JOIN ".TB_PREF."wh_location_types t ON t.id=b.location_type_id WHERE l.op_id=".(int)$task['op_id']." AND l.package_id IS NULL ORDER BY l.line_id", 'could not read the bins of the delivery');
				while ($line = db_fetch($lines)) {
					if ($line['can_store']) {
						update_bin_stock($line['from_loc_id'], $line['stock_id'], (float)$line['qty_planned'], $line['batch_id'] ? (int)$line['batch_id'] : null, $line['serial_id'] ? (int)$line['serial_id'] : null);
						if ($line['serial_id'])
							$serial_bins[(int)$line['serial_id']] = (int)$line['from_loc_id'];
					} elseif (!$line['serial_id'] && function_exists('display_warning'))
						display_warning(sprintf(_('This delivery did not record the bins of item %s. Check where the returned goods are.'), $line['stock_id']));
				}
			}
			$custom[self::MARK] = true;
			$text = json_encode($custom);
			$sql = "UPDATE ".TB_PREF."wh_operations SET op_status='cancelled', custom_data=".db_escape_json($text)
				.", memo=".db_escape(trim($task['memo']."\n"._('Delivery voided or changed: goods returned to stock.')))." WHERE op_id=".(int)$task['op_id'];
			warehouse_config_dimension_guard('wh_operations', (int)$task['op_id'], array('custom_data' => $text), function() use ($sql) {
				return db_query($sql, 'could not cancel the task of the delivery') ? true : false;
			});
		}
		return $serial_bins;
	}

	/** Make the delivered serials available again at their site and bin, without the customer and the warranty of the delivery. */
	private static function returnSerials($no, $move, $bins)
	{
		$rows = db_query("SELECT id FROM ".TB_PREF."serial_numbers WHERE delivery_id=".$no, 'could not read the delivered serials');
		$serials = array();
		while ($row = db_fetch($rows))
			$serials[] = (int)$row['id'];
		foreach ($serials as $id) {
			self::load();
			update_serial_status($id, 'available', ST_CUSTDELIVERY, $no, '', $move['loc_code'], sql2date($move['tran_date']), $move['reference'],
				sprintf(_('Delivery #%d voided or changed'), $no));
			traceability_dimension_update('serial_numbers', $id, "UPDATE ".TB_PREF."serial_numbers SET wh_loc_id=".(isset($bins[$id]) ? $bins[$id] : 'NULL')
				.", customer_id=NULL, delivery_id=NULL, delivery_date=NULL, warranty_start=NULL, warranty_end=NULL WHERE id=".$id, 'could not return the serial');
		}
	}

	/** Reverse what the delivery still takes out of each lot. */
	private static function returnLots($no, $move)
	{
		$rows = db_query("SELECT batch_id,loc_code,SUM(quantity) AS quantity FROM ".TB_PREF."batch_movements WHERE trans_type=".ST_CUSTDELIVERY." AND trans_no=".$no
			." GROUP BY batch_id,loc_code", 'could not read the delivered lots');
		$lots = array();
		while ($row = db_fetch($rows))
			if (round($row['quantity'], 4) != 0)
				$lots[] = $row;
		foreach ($lots as $lot) {
			self::load();
			add_batch_movement($lot['batch_id'], ST_CUSTDELIVERY, $no, $lot['loc_code'], null, -$lot['quantity'], sql2date($move['tran_date']), $move['reference'],
				sprintf(_('Delivery #%d voided or changed'), $no));
		}
	}

	/** Live packages with goods of the delivery, the open shipment each is on and whether it holds goods of another document. */
	private static function packages($no)
	{
		return db_query("SELECT p.package_id,p.package_code,p.status,
			(SELECT MIN(s.op_id) FROM ".TB_PREF."wh_operation_lines sl JOIN ".TB_PREF."wh_operations s ON s.op_id=sl.op_id
				WHERE sl.package_id=p.package_id AND s.op_type='ship' AND s.op_status IN ('draft','ready','in_progress')) AS shipment,
			EXISTS (SELECT 1 FROM ".TB_PREF."wh_operation_lines ol JOIN ".TB_PREF."wh_operations o ON o.op_id=ol.op_id WHERE ol.package_id=p.package_id AND o.op_type='pack'
				AND o.op_status<>'cancelled' AND NOT (o.source_doc_type <=> ".ST_CUSTDELIVERY." AND o.source_doc_no <=> ".$no.")) AS others
			FROM ".TB_PREF."wh_packages p WHERE p.status<>'cancelled' AND p.package_id IN (SELECT l.package_id FROM ".TB_PREF."wh_operation_lines l
				JOIN ".TB_PREF."wh_operations k ON k.op_id=l.op_id WHERE k.op_type='pack' AND k.op_status<>'cancelled' AND k.source_doc_type=".ST_CUSTDELIVERY." AND k.source_doc_no=".$no
			." AND l.package_id IS NOT NULL) ORDER BY p.package_id", 'could not check the packages of the delivery');
	}

	/** The maintained warehouse and tracking functions that a returned delivery uses. */
	private static function load()
	{
		global $path_to_root;
		foreach (array('includes/db/serial_batch_db', 'includes/db/serial_numbers_db', 'includes/db/stock_batches_db', 'warehouse/includes/db/warehouse_locations_db',
			'warehouse/includes/db/warehouse_operations_db', 'warehouse/includes/warehouse_operations', 'warehouse/includes/db/warehouse_packing_db') as $file)
			include_once $path_to_root.'/inventory/'.$file.'.inc';
	}
}
