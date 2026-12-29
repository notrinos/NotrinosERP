<?php
namespace Notrinos\Sales;

/**
 * Serial numbers and lots of returned goods. A return names the numbers that come back, so that the warehouse receives the
 * goods it delivered and nobody else can sell them in the meantime.
 *
 * Only numbers that the source document delivered to the customer and that are still there can be chosen. A return line
 * holds one serial number or one lot. Goods with several of them get one line each.
 */
final class ReturnNumbers
{
	/**
	 * Whether an item needs a number on its return line.
	 *
	 * @param string $stock_id Item code
	 * @return bool
	 */
	public static function needed($stock_id)
	{
		self::load();
		return get_item_tracking_mode($stock_id) !== 'none';
	}

	/**
	 * Numbers of an item that can come back.
	 *
	 * @param array $rma Return header, or the source of a new one: debtor_no, source_type, source_no and id
	 * @param string $stock_id Item code
	 * @return array Rows by id with number and quantity. A serial number has the quantity 1.
	 */
	public static function offered($rma, $stock_id)
	{
		self::load();
		$deliveries = self::deliveries($rma);
		return item_has_serial_tracking($stock_id) ? self::serials($rma, $stock_id, $deliveries) : self::lots($rma, $stock_id, $deliveries);
	}

	/**
	 * Fields to choose the numbers of one line.
	 *
	 * @param string $key Name of the line in the form
	 * @param string $stock_id Item code
	 * @param array $offered Result of offered()
	 * @param float $quantity Quantity to propose
	 * @param array $proposed Quantities by id that other lines of the form already propose
	 * @param bool $entered Whether the form was sent before, so that the entered values count
	 * @return string HTML
	 */
	public static function fields($key, $stock_id, $offered, $quantity, &$proposed, $entered)
	{
		if (!$offered)
			return _('No serial number or lot of this item is recorded at the customer.');
		$serial = item_has_serial_tracking($stock_id);
		$html = array();
		$left = (float)$quantity;
		foreach ($offered as $id => $row) {
			$name = self::field($key, $id);
			$number = htmlspecialchars((string)$row['number'], ENT_QUOTES, 'UTF-8', false);
			$take = min($left, max(0, round($row['quantity'] - (isset($proposed[$id]) ? $proposed[$id] : 0), 4)));
			$left = round($left - $take, 4);
			$proposed[$id] = (isset($proposed[$id]) ? $proposed[$id] : 0) + $take;
			if ($serial)
				$html[] = "<label><input type='checkbox' name='".$name."' value='1'".(($entered ? check_value($name) : $take > 0) ? ' checked' : '').'> '.$number.'</label>';
			else
				$html[] = "<label>".$number." <input type='text' class='amount' dec='".get_qty_dec($stock_id)."' name='".$name."' size='8' value='".htmlspecialchars($entered ? (string)get_post($name)
					: number_format2($take, get_qty_dec($stock_id)), ENT_QUOTES, 'UTF-8', false)."'></label> ".sprintf(_('of %s'), number_format2($row['quantity'], get_qty_dec($stock_id)));
		}
		return implode('<br>', $html);
	}

	/**
	 * Read the numbers that the user chose for one line.
	 *
	 * @param string $key Name of the line in the form
	 * @param string $stock_id Item code
	 * @param array $offered Result of offered(), read again when the form is saved
	 * @param array $used Quantities by id that other lines of the form took
	 * @param string $refusal Reason when the entry cannot be used
	 * @return array Rows with serial_number, batch_number and quantity
	 */
	public static function chosen($key, $stock_id, $offered, &$used, &$refusal)
	{
		$refusal = '';
		$rows = array();
		$serial = item_has_serial_tracking($stock_id);
		foreach ($offered as $id => $row) {
			$name = self::field($key, $id);
			if ($serial)
				$quantity = check_value($name) ? 1 : 0;
			elseif (get_post($name) === '')
				$quantity = 0;
			elseif (!check_num($name, 0)) {
				$refusal = sprintf(_('Enter the returned quantity of lot %s as a number.'), $row['number']);
				return array();
			} else
				$quantity = input_num($name);
			if ($quantity <= 0)
				continue;
			$used[$id] = (isset($used[$id]) ? $used[$id] : 0) + $quantity;
			if (round($used[$id] - $row['quantity'], 4) > 0) {
				$refusal = $serial ? sprintf(_('Serial number %s is chosen twice.'), $row['number'])
					: sprintf(_('Only %s of lot %s can come back.'), number_format2($row['quantity'], get_qty_dec($stock_id)), $row['number']);
				return array();
			}
			if (!$serial && ($refusal = \Notrinos\Inventory\WholeUnits::refusal($stock_id, $quantity, $row['quantity'])) !== '')
				return array();
			$rows[] = array('serial_number' => $serial ? $row['number'] : '', 'batch_number' => $serial ? '' : $row['number'], 'quantity' => (float)$quantity);
		}
		return $rows;
	}

	/**
	 * Return lines without the number that their item needs.
	 *
	 * @param array $lines Return lines
	 * @return array Lines
	 */
	public static function missing($lines)
	{
		return array_values(array_filter($lines, function ($line) {
			if (!self::needed($line['stock_id']))
				return false;
			$numbers = resolve_rma_line_tracking_payload($line);
			return item_has_serial_tracking($line['stock_id']) ? !$numbers['serial_id'] || (float)$line['quantity_authorized'] != 1 : !$numbers['batch_id'];
		}));
	}

	/**
	 * Words for return lines without a number.
	 *
	 * @param array $lines Return lines
	 * @return string Refusal, or an empty string when every line has its number
	 */
	public static function refusal($lines)
	{
		$items = array_unique(array_column(self::missing($lines), 'stock_id'));
		return $items ? sprintf(_('Choose the serial numbers or lots that come back for item %s first.'), implode(', ', $items)) : '';
	}

	/**
	 * Words for a return line with a part of an item that is counted in whole units. A part that was sold can come back.
	 *
	 * @param array $rma Return header, or the source of a new one: source_type and source_no
	 * @param array $lines Return lines
	 * @return string Refusal, or an empty string
	 */
	public static function partRefusal($rma, $lines)
	{
		$sold = array();
		if (in_array((int)$rma['source_type'], array(ST_SALESINVOICE, ST_CUSTDELIVERY), true)) {
			$rows = db_query('SELECT stock_id, SUM(quantity) AS quantity FROM '.TB_PREF.'debtor_trans_details WHERE debtor_trans_type='.(int)$rma['source_type']
				.' AND debtor_trans_no='.(int)$rma['source_no'].' AND quantity>0 GROUP BY stock_id', 'could not read the sold quantities');
			while ($row = db_fetch($rows))
				$sold[strtolower($row['stock_id'])] = (float)$row['quantity'];
		}
		foreach ($lines as $line) {
			$item = strtolower($line['stock_id']);
			$refusal = \Notrinos\Inventory\WholeUnits::refusal($line['stock_id'], $line['quantity_authorized'], isset($sold[$item]) ? $sold[$item] : null);
			if ($refusal !== '')
				return $refusal;
		}
		return '';
	}

	/**
	 * Save the numbers for lines that have none. A line for several numbers becomes one line for each of them, with the
	 * same item, price and total quantity.
	 *
	 * @param int $rma_id Return
	 * @return string Refusal, or an empty string when the numbers were saved
	 */
	public static function save($rma_id)
	{
		if (!begin_transaction())
			return _('The numbers could not be saved.');
		$rma = lock_sales_rma_for_posting($rma_id);
		$refusal = $rma && self::editable($rma) ? '' : _('The numbers of this return can no longer be changed.');
		$used = array(); // By item: serial numbers and lots count their record numbers separately.
		foreach ($refusal === '' ? self::missing(self::lines($rma_id)) : array() as $line) {
			$used += array($line['stock_id'] => array());
			$chosen = self::chosen('line'.(int)$line['id'], $line['stock_id'], self::offered($rma, $line['stock_id']), $used[$line['stock_id']], $refusal);
			if ($refusal === '' && round(array_sum(array_column($chosen, 'quantity')) - $line['quantity_authorized'], 4) != 0)
				$refusal = sprintf(_('Choose serial numbers or lots for exactly %s of item %s.'),
					number_format2($line['quantity_authorized'], get_qty_dec($line['stock_id'])), $line['stock_id']);
			if ($refusal !== '')
				break;
			foreach ($chosen as $index => $row)
				if (!($index === 0 ? self::number($line, $row) : add_rma_line($rma_id, $line['stock_id'], $line['description'], $row['quantity'], $line['unit_price'],
					$line['return_condition'], $row['serial_number'], $row['batch_number'], (string)$line['notes'])))
					$refusal = _('The numbers could not be saved.');
		}
		if ($refusal === '' && !commit_transaction())
			$refusal = _('The numbers could not be saved.');
		if ($refusal !== '')
			cancel_transaction();
		return $refusal;
	}

	/**
	 * Whether numbers can still be chosen: before the approval was sent, or after it until the warehouse or a credit note
	 * uses the lines.
	 *
	 * @param array $rma Return header
	 * @return bool
	 */
	public static function editable($rma)
	{
		return !(int)$rma['wh_return_order_id'] && !(int)$rma['credit_note_no']
			&& ($rma['status'] === 'authorized' || ($rma['status'] === 'pending' && !has_pending_sales_rma_approval($rma['id'])));
	}

	/** Write the first number and its quantity on an existing line. */
	private static function number($line, $row)
	{
		$sql = 'UPDATE '.TB_PREF.'sales_rma_lines SET serial_number='.db_escape($row['serial_number']).', batch_number='.db_escape($row['batch_number'])
			.', quantity_requested='.(float)$row['quantity'].', quantity_authorized='.(float)$row['quantity'].' WHERE id='.(int)$line['id'];
		return sales_dimension_custody_write('sales_rma_lines', (int)$line['id'], array(), function () use ($sql) {
			return db_query($sql, 'could not save the number of the return line') ? true : false;
		}) && _recalc_rma_totals($line['rma_id']);
	}

	/** Lines of a return. */
	private static function lines($rma_id)
	{
		$lines = array();
		$rows = get_rma_lines($rma_id);
		while ($rows && $row = db_fetch($rows))
			$lines[] = $row;
		return $lines;
	}

	/** Name of the field of one number. */
	private static function field($key, $id)
	{
		return 'return_number_'.$key.'_'.(int)$id;
	}

	/** SQL for the numbers of the deliveries of a return: those of its source document, or all of the customer. */
	private static function deliveries($rma)
	{
		$source = (int)$rma['source_no'];
		if ((int)$rma['source_type'] === ST_CUSTDELIVERY && $source)
			return (string)$source;
		$customer = 'SELECT delivery.trans_no FROM '.TB_PREF.'debtor_trans delivery WHERE delivery.type='.ST_CUSTDELIVERY.' AND delivery.debtor_no='.(int)$rma['debtor_no'];
		if ((int)$rma['source_type'] !== ST_SALESINVOICE || !$source)
			return $customer;
		$billed = 'SELECT delivered.debtor_trans_no FROM '.TB_PREF.'debtor_trans_details billed JOIN '.TB_PREF.'debtor_trans_details delivered
			ON delivered.id=billed.src_id AND delivered.debtor_trans_type='.ST_CUSTDELIVERY.' WHERE billed.debtor_trans_type='.ST_SALESINVOICE
			.' AND billed.debtor_trans_no='.$source;
		if (db_num_rows(db_query($billed.' LIMIT 1', 'could not read the deliveries of the invoice')))
			return $billed;
		// An invoice made before its delivery is linked with the order only.
		return $customer.' AND delivery.order_>0 AND delivery.order_=(SELECT invoice.order_ FROM '.TB_PREF.'debtor_trans invoice WHERE invoice.type='.ST_SALESINVOICE
			.' AND invoice.trans_no='.$source.')';
	}

	/** Serial numbers that are with the customer and on no other open return. */
	private static function serials($rma, $stock_id, $deliveries)
	{
		$rows = db_query("SELECT serial.id, serial.serial_no FROM ".TB_PREF."serial_numbers serial WHERE serial.stock_id=".db_escape($stock_id)."
			AND serial.customer_id=".(int)$rma['debtor_no']." AND serial.status IN ('delivered','in_repair','recalled') AND serial.inactive=0
			AND EXISTS (SELECT 1 FROM ".TB_PREF."serial_movements moved WHERE moved.serial_id=serial.id AND moved.trans_type=".ST_CUSTDELIVERY."
				AND moved.to_status='delivered' AND moved.trans_no IN (".$deliveries."))
			AND NOT EXISTS (SELECT 1 FROM ".TB_PREF."sales_rma_lines line JOIN ".TB_PREF."sales_rma other ON other.id=line.rma_id
				WHERE line.stock_id=serial.stock_id AND line.serial_number=serial.serial_no AND other.id<>".(int)$rma['id']."
				AND other.status IN ('pending','authorized','wh_processing') AND other.debtor_no=".(int)$rma['debtor_no'].")
			ORDER BY serial.serial_no", 'could not read the serial numbers of the customer');
		$offered = array();
		while ($row = db_fetch($rows))
			$offered[(int)$row['id']] = array('number' => $row['serial_no'], 'quantity' => 1);
		return $offered;
	}

	/** Lots that were delivered, less what other returns of the same source already bring back. */
	private static function lots($rma, $stock_id, $deliveries)
	{
		$rows = db_query("SELECT lot.id, lot.batch_no, -SUM(moved.quantity) AS delivered,
				(SELECT COALESCE(SUM(line.quantity_authorized),0) FROM ".TB_PREF."sales_rma_lines line JOIN ".TB_PREF."sales_rma other ON other.id=line.rma_id
					WHERE line.stock_id=lot.stock_id AND line.batch_number=lot.batch_no AND other.id<>".(int)$rma['id']." AND other.status<>'rejected'
					AND other.debtor_no=".(int)$rma['debtor_no']." AND other.source_type=".(int)$rma['source_type']." AND other.source_no=".(int)$rma['source_no'].") AS returned
			FROM ".TB_PREF."batch_movements moved JOIN ".TB_PREF."stock_batches lot ON lot.id=moved.batch_id
			WHERE moved.trans_type=".ST_CUSTDELIVERY." AND lot.stock_id=".db_escape($stock_id)." AND moved.trans_no IN (".$deliveries.")
			GROUP BY lot.id, lot.batch_no, lot.stock_id ORDER BY lot.batch_no", 'could not read the lots of the customer');
		$offered = array();
		while ($row = db_fetch($rows))
			if (round($row['delivered'] - $row['returned'], 4) > 0)
				$offered[(int)$row['id']] = array('number' => $row['batch_no'], 'quantity' => round($row['delivered'] - $row['returned'], 4));
		return $offered;
	}

	/** The maintained functions for serial numbers and lots. */
	private static function load()
	{
		global $path_to_root;
		foreach (array('serial_batch_db', 'serial_numbers_db', 'stock_batches_db') as $file)
			include_once $path_to_root.'/inventory/includes/db/'.$file.'.inc';
	}
}
