<?php
namespace Notrinos\Warehouse;

/**
 * Goods without serial number or lot that wait for their inspection, or failed it, at a site without bins.
 *
 * Such a site has no bin or status that could hold them, so the hold is a quantity: what the inspections of its
 * receipts did not accept. Serial numbers and lots carry their own hold, and a site with bins keeps such goods out of
 * its bins (TransferBins). Rejected goods leave by supplier credit, supplier return, or scrap with the reason QC Failure.
 */
final class InspectionHold
{
	/**
	 * Quantities on hold.
	 *
	 * @param string $stock_id Item code
	 * @param string $site Location code
	 * @return array Quantity 'pending' an inspection and quantity 'rejected' that is still at the site
	 */
	public static function quantities($stock_id, $site)
	{
		$lock = self::lock();
		$checks = db_query("SELECT trans_no,result,inspected_qty,accepted_qty,completion_date FROM ".TB_PREF."quality_inspections WHERE inspection_type='incoming'
			AND trans_type=".ST_SUPPRECEIVE." AND stock_id=".db_escape($stock_id)." AND batch_id IS NULL AND serial_id IS NULL AND loc_code=".db_escape($site)
			." ORDER BY id".$lock, 'could not check the inspections of the site');
		$receipts = array();
		$first_rejection = null;
		while ($check = db_fetch($checks)) {
			$grn = (int)$check['trans_no'];
			$receipts += array($grn => array('open' => 0, 'accepted' => 0));
			if ($check['result'] === 'pending')
				$receipts[$grn]['open'] += $check['inspected_qty'];
			else {
				$receipts[$grn]['accepted'] += $check['accepted_qty'];
				if ($check['accepted_qty'] < $check['inspected_qty'] && ($first_rejection === null || $check['completion_date'] < $first_rejection))
					$first_rejection = $check['completion_date'];
			}
		}
		$pending = $rejected = 0;
		foreach ($receipts as $grn => $receipt) {
			// Goods credited to the supplier, or voided with their receipt, left the receipt line.
			$kept = db_fetch(db_query("SELECT COALESCE(SUM(qty_recd),0) AS qty FROM ".TB_PREF."grn_items WHERE grn_batch_id=".$grn
				." AND item_code=".db_escape($stock_id)." AND batch_id IS NULL".$lock, 'could not check the inspected receipt'));
			$held = max(0, $kept['qty'] - $receipt['accepted']);
			$pending += min($held, $receipt['open']);
			$rejected += max(0, $held - $receipt['open']);
		}
		if ($rejected > 0)
			$rejected = max(0, $rejected - self::removed($stock_id, $site, $first_rejection));
		return array('pending' => round($pending, 4), 'rejected' => round($rejected, 4));
	}

	/**
	 * Refuse goods that inspection has not accepted.
	 *
	 * @param string $site Location code. A site with bins is not checked here.
	 * @param array $goods Rows with stock_id and quantity, only goods without serial number or lot
	 * @param int $type Transaction type of movements already written for these goods, which still count as stock
	 * @param int $trans_no Transaction number of those movements
	 * @return string Refusal, or an empty string
	 */
	public static function refusal($site, $goods, $type = 0, $trans_no = 0)
	{
		if (!$goods || self::hasBins($site))
			return '';
		$wanted = array();
		foreach ($goods as $row)
			$wanted[$row['stock_id']] = ($wanted[$row['stock_id']] ?? 0) + (float)$row['quantity'];
		foreach ($wanted as $stock_id => $quantity) {
			if ($quantity <= 0)
				continue;
			$held = self::quantities($stock_id, $site);
			if ($held['pending'] + $held['rejected'] <= 0)
				continue;
			$free = max(0, self::free($stock_id, $site, $held, $type, $trans_no));
			if (round($quantity - $free, 4) > 0)
				return sprintf(_('Only %s of item %s can leave location %s. The rest waits for its quality inspection or was rejected. Rejected goods leave by supplier credit, supplier return, or scrap with the reason QC Failure.'),
					number_format2($free, get_qty_dec($stock_id)), $stock_id, $site);
		}
		return '';
	}

	/**
	 * The same check for the lines of a document. Lines with serial numbers or lots are checked by their own rules.
	 *
	 * @param string $site Location code
	 * @param array $lines Lines with a stock_id and the given quantity property
	 * @param string $property Property with the quantity
	 * @param int $sign -1 when goods that leave have a negative quantity
	 * @param int $type Transaction type of movements already written
	 * @param int $trans_no Transaction number of those movements
	 * @return string Refusal, or an empty string
	 */
	public static function lineRefusal($site, $lines, $property = 'quantity', $sign = 1, $type = 0, $trans_no = 0)
	{
		$goods = array();
		foreach ($lines as $line)
			if ($sign * (float)$line->$property > 0 && !self::isTracked($line->stock_id))
				$goods[] = array('stock_id' => $line->stock_id, 'quantity' => $sign * (float)$line->$property);
		return self::refusal($site, $goods, $type, $trans_no);
	}

	/**
	 * Refuse a production that uses goods on hold.
	 *
	 * @param int $work_order Work order
	 * @param array $requirements Requirements of the work order
	 * @param float $quantity Produced quantity, negative when the product is taken apart
	 * @return string Refusal, or an empty string
	 */
	public static function productionRefusal($work_order, array $requirements, $quantity)
	{
		$sites = array();
		if ($quantity < 0) {
			$product = get_work_order($work_order);
			$sites[$product['loc_code']][] = (object)array('stock_id' => $product['stock_id'], 'quantity' => -$quantity);
		} else
			foreach ($requirements as $row)
				$sites[$row['loc_code']][] = (object)array('stock_id' => $row['stock_id'], 'quantity' => $row['units_req'] * $quantity);
		foreach ($sites as $site => $lines) {
			$refusal = self::lineRefusal($site, $lines);
			if ($refusal !== '')
				return $refusal;
		}
		return '';
	}

	/**
	 * Whether goods may be scrapped or sent back to the supplier.
	 *
	 * @param string $stock_id Item code
	 * @param string $site Location code without bins
	 * @param float $quantity Quantity that leaves
	 * @param bool $rejects True when rejected goods may leave this way
	 * @return float|false Part of the quantity that was rejected, or false when it includes goods that must stay
	 */
	public static function disposable($stock_id, $site, $quantity, $rejects)
	{
		$held = self::quantities($stock_id, $site);
		if ($held['pending'] + $held['rejected'] <= 0)
			return 0;
		$rejected = $rejects ? min($held['rejected'], (float)$quantity) : 0;
		return round($quantity - $rejected - max(0, self::free($stock_id, $site, $held)), 4) > 0 ? false : $rejected;
	}

	/** Whether the item is kept by serial number or lot. */
	private static function isTracked($stock_id)
	{
		$row = db_fetch(db_query("SELECT track_by FROM ".TB_PREF."stock_master WHERE stock_id=".db_escape($stock_id), 'could not read the item'));
		return $row && !in_array($row['track_by'], array(null, '', 'none'), true);
	}

	/** Whether the site keeps its goods in bins. */
	private static function hasBins($site)
	{
		$row = db_fetch(db_query("SELECT wh_enabled FROM ".TB_PREF."locations WHERE loc_code=".db_escape($site), 'could not read the site'));
		return $row && $row['wh_enabled'];
	}

	/** Stock of the site that is not on hold. */
	private static function free($stock_id, $site, $held, $type = 0, $trans_no = 0)
	{
		$row = db_fetch(db_query("SELECT COALESCE(SUM(qty),0) AS qty FROM ".TB_PREF."stock_moves WHERE stock_id=".db_escape($stock_id)." AND loc_code=".db_escape($site)
			.($type ? " AND NOT (type=".(int)$type." AND trans_no=".(int)$trans_no.")" : '').self::lock(), 'could not read the stock of the site'));
		return round($row['qty'] - $held['pending'] - $held['rejected'], 4);
	}

	/** Rejected quantity that was scrapped as a QC failure or sent back to the supplier. */
	private static function removed($stock_id, $site, $first_rejection)
	{
		$scrapped = db_fetch(db_query("SELECT COALESCE(SUM(s.qty),0) AS qty FROM ".TB_PREF."wh_scrap s JOIN ".TB_PREF."stock_moves m ON m.trans_id=s.stock_move_id AND m.qty<0
			WHERE s.stock_id=".db_escape($stock_id)." AND s.batch_id IS NULL AND s.serial_id IS NULL AND s.reason_code='qc_fail' AND s.created_at>=".db_escape($first_rejection)
			." AND m.loc_code=".db_escape($site).self::lock(), 'could not check scrapped rejects'));
		$returned = db_fetch(db_query("SELECT COALESCE(SUM(l.qty_damaged),0) AS qty FROM ".TB_PREF."wh_return_order_lines l JOIN ".TB_PREF."wh_return_orders o ON o.return_id=l.return_id
			WHERE l.stock_id=".db_escape($stock_id)." AND l.batch_id IS NULL AND l.serial_id IS NULL AND o.return_type='supplier' AND o.status='completed'
			AND o.warehouse_loc_code=".db_escape($site).self::lock(), 'could not check returned rejects'));
		return $scrapped['qty'] + $returned['qty'];
	}

	/** Lock what is read when a transaction is open. */
	private static function lock()
	{
		return empty($GLOBALS['transaction_level']) ? '' : ' FOR UPDATE';
	}
}
