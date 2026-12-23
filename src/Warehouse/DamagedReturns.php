<?php
namespace Notrinos\Warehouse;

/**
 * Damaged units that a completed customer return still holds, for goods without a serial or lot.
 *
 * The return line keeps the count: scrapping moves units from damaged to scrapped, a restock after repair moves them
 * from damaged to good. The damaged quantity of the line is therefore always what is still held.
 */
final class DamagedReturns
{
	/**
	 * Damaged quantity of a line that can still be scrapped or restocked.
	 *
	 * @param array $order Return order row
	 * @param array $line Return line row
	 * @return float
	 */
	public static function held($order, $line)
	{
		return $order['return_type'] === 'customer' && $order['status'] === 'completed' && !$line['serial_id'] && !$line['batch_id']
			? (float)$line['qty_damaged'] : 0.0;
	}

	/**
	 * Scrap damaged units, or send the scrap for approval when the company requires it.
	 *
	 * @param int $line_id Return line
	 * @param float $quantity Units to scrap
	 * @param string $note Reason
	 * @return string|false 'posted', 'pending' while it waits for approval, or false after showing the refusal
	 */
	public static function requestScrap($line_id, $quantity, $note)
	{
		global $path_to_root;
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_scrap_db.inc';
		// Page input is HTML-encoded. The approval draft keeps plain text.
		$note = html_entity_decode((string)$note, ENT_QUOTES, 'UTF-8');
		if (!begin_transaction())
			return false;
		$held = self::lock($line_id, $quantity, $note);
		cancel_transaction();
		if (!$held)
			return false;
		list($order, $line) = $held;
		// The posting locks the line again, now or when the approver decides.
		$result = submit_scrap_entry_for_core_approval($line['stock_id'], $quantity, $order['warehouse_loc_code'], Today(), 'customer_return',
			$note, $line['to_bin_id'], null, null, null, sprintf(_('Damaged goods of return order RO#%s'), $order['return_no']), $line_id);
		$status = is_array($result) && isset($result['status']) ? $result['status'] : '';
		if ($status === 'auto_approved')
			return 'posted';
		if ($status === 'pending')
			return 'pending';
		if ($result)
			display_error(_('The scrap could not be sent for approval. Check the approval rule for Scrap Entry.'));
		return false;
	}

	/**
	 * Post the scrap of damaged units and count them on the line.
	 *
	 * @param int $line_id Return line
	 * @param float $quantity Units to scrap
	 * @param string $date Posting date in the user's format
	 * @param string $note Reason
	 * @param int|null $approved_by User who approved the scrap
	 * @param array|null $classification Classification carriers of an approved draft
	 * @return int|false Scrap entry, or false when refused
	 */
	public static function scrap($line_id, $quantity, $date, $note, $approved_by, $classification = null)
	{
		global $path_to_root;
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_scrap_db.inc';
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_returns_db.inc';
		if (!begin_transaction())
			return false;
		$held = self::lock($line_id, $quantity, $note);
		if (!$held) {
			cancel_transaction();
			return false;
		}
		list($order, $line) = $held;
		$classification = is_array($classification) ? $classification : array();
		$classification['original'] = warehouse_return_original_pair($order, $line['stock_id']);
		$classification['evidence'] = array('return_id' => (int)$order['return_id'], 'return_line' => (int)$line_id)
			+ (isset($classification['evidence']) ? $classification['evidence'] : array());
		$scrap_id = add_scrap_entry($line['stock_id'], $quantity, $order['warehouse_loc_code'], $date, 'customer_return', $note, $line['to_bin_id'],
			null, null, null, sprintf(_('Damaged goods of return order RO#%s'), $order['return_no']), $approved_by, $classification, true);
		// A refused entry has already undone everything.
		if (!$scrap_id)
			return false;
		self::settle($line, $quantity, 'qty_scrap');
		self::freeGoodUnits($order, $line);
		return commit_transaction() ? $scrap_id : false;
	}

	/**
	 * Put repaired units back into available stock. Their value never left inventory, so nothing is posted to the ledger.
	 *
	 * @param int $line_id Return line
	 * @param float $quantity Repaired units
	 * @param int $bin_id Storage bin, in a warehouse with bins
	 * @param string $note What was repaired
	 * @return bool
	 */
	public static function restock($line_id, $quantity, $bin_id, $note)
	{
		global $path_to_root;
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_operations_db.inc';
		if (!begin_transaction())
			return false;
		$held = self::lock($line_id, $quantity, $note);
		if (!$held) {
			cancel_transaction();
			return false;
		}
		list($order, $line) = $held;
		$bin_id = (int)$bin_id;
		$source_id = (int)$line['to_bin_id'];
		$refusal = $source_id ? self::moveToBin($order, $line, $quantity, $bin_id) : '';
		if ($refusal === '') {
			self::settle($line, $quantity, 'qty_good');
			$freed = self::freeGoodUnits($order, $line);
			if ($source_id && $bin_id === $source_id && !$freed)
				$refusal = _('This bin still holds damaged goods. Choose another bin for the repaired units.');
		}
		if ($refusal !== '') {
			cancel_transaction();
			display_error($refusal);
			return false;
		}
		$memo = sprintf(_('Restocked after repair from return order RO#%s: %s'), $order['return_no'], $note);
		$operation = add_wh_operation('return', 'done', null, $order['return_id'], null, $source_id ?: null, $bin_id ?: null, null, null, 5, null, $memo);
		if ($operation)
			add_wh_operation_line($operation, $line['stock_id'], $quantity, $quantity, $source_id ?: null, $bin_id ?: null);
		return commit_transaction();
	}

	/** Cost-recognition pair of the sale a line came from, for the approval draft of its scrap. */
	public static function originalPair($line_id)
	{
		global $path_to_root;
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_returns_db.inc';
		$row = db_fetch(db_query("SELECT o.source_doc_type,o.source_doc_no,l.stock_id FROM ".TB_PREF."wh_return_orders o JOIN ".TB_PREF."wh_return_order_lines l
			ON l.return_id=o.return_id WHERE l.line_id=".(int)$line_id, 'could not read return source'));
		return $row ? warehouse_return_original_pair($row, $row['stock_id']) : null;
	}

	/**
	 * Lock a completed customer return and one of its lines, and check the quantity against what is still held.
	 *
	 * @return array|null Order and line, or null after showing the refusal
	 */
	private static function lock($line_id, $quantity, $note)
	{
		$order = db_fetch(db_query("SELECT o.* FROM ".TB_PREF."wh_return_orders o JOIN ".TB_PREF."wh_return_order_lines l ON l.return_id=o.return_id
			WHERE l.line_id=".(int)$line_id." FOR UPDATE", 'could not lock completed return'));
		$line = db_fetch(db_query("SELECT * FROM ".TB_PREF."wh_return_order_lines WHERE line_id=".(int)$line_id." FOR UPDATE", 'could not lock damaged line'));
		$held = $order && $line ? self::held($order, $line) : 0;
		if (trim((string)$note) === '')
			display_error(_('Enter a note that explains the decision.'));
		elseif (!is_numeric($quantity) || $quantity <= 0 || round($quantity, 4) != $quantity || round($held - $quantity, 4) < 0)
			display_error(sprintf(_('Enter a quantity up to %s, the damaged units this return still holds.'), $held));
		else
			return array($order, $line);
		return null;
	}

	/** Move units from damaged to their final count on the return line. */
	private static function settle($line, $quantity, $count)
	{
		warehouse_config_dimension_update('wh_return_order_lines', $line['line_id'], "UPDATE ".TB_PREF."wh_return_order_lines SET qty_damaged=qty_damaged-"
			.(float)$quantity.",".$count."=".$count."+".(float)$quantity." WHERE line_id=".(int)$line['line_id'], 'could not update damaged line');
	}

	/** Take repaired units out of the quarantine balance and into an available one. The same bin needs no move. */
	private static function moveToBin($order, $line, $quantity, $bin_id)
	{
		global $path_to_root;
		$bin = db_query("SELECT b.loc_id FROM ".TB_PREF."wh_locations b JOIN ".TB_PREF."wh_location_types t ON t.id=b.location_type_id
			WHERE b.loc_id=".$bin_id." AND b.warehouse_loc_code=".db_escape($order['warehouse_loc_code'])." AND b.is_active=1 AND t.can_store=1 FOR UPDATE",
			'could not lock restock bin');
		if (!db_num_rows($bin))
			return _('Choose an active storage bin of this warehouse.');
		$source = self::lockBalance($line, $line['to_bin_id']);
		if (!$source || $source['stock_status'] !== 'quarantine' || $source['qty_reserved'] != 0 || round($source['qty_on_hand'] - $quantity, 4) < 0)
			return _('The quarantine bin no longer holds these units.');
		if ($bin_id === (int)$line['to_bin_id'])
			return '';
		$target = self::lockBalance($line, $bin_id);
		if ($target && $target['stock_status'] !== 'available' && $target['qty_on_hand'] != 0)
			return _('The chosen bin holds this item on hold. Choose another bin.');
		if ($target && $target['stock_status'] !== 'available')
			self::setBalance($target, "stock_status='available',qty_available=0");
		require_once $path_to_root.'/inventory/warehouse/includes/warehouse_operations.inc';
		update_bin_stock($line['to_bin_id'], $line['stock_id'], -$quantity, null, null, null, 'quarantine');
		update_bin_stock($bin_id, $line['stock_id'], $quantity);
		return '';
	}

	/**
	 * Free the rest of the quarantine balance once no return holds damaged or undecided units of the item in that bin.
	 * What is left then are units that returns found good. A line with damaged units could not free them on completion.
	 *
	 * @return bool Whether the balance is available now
	 */
	private static function freeGoodUnits($order, $line)
	{
		if (!$line['to_bin_id'])
			return false;
		$balance = self::lockBalance($line, $line['to_bin_id']);
		$counts = db_fetch(db_query("SELECT SUM(IF(o.status='completed',l.qty_damaged,l.qty_received)) AS held,SUM(IF(o.status='completed',l.qty_good,0)) AS good
			FROM ".TB_PREF."wh_return_order_lines l JOIN ".TB_PREF."wh_return_orders o ON o.return_id=l.return_id
			WHERE o.return_type='customer' AND o.status IN ('received','inspected','completed') AND l.to_bin_id=".(int)$line['to_bin_id']."
			AND l.stock_id=".db_escape($line['stock_id'])." AND l.serial_id IS NULL AND l.batch_id IS NULL FOR UPDATE", 'could not check held returns'));
		if (!$balance || $balance['stock_status'] !== 'quarantine' || $balance['qty_reserved'] != 0 || $balance['qty_on_hand'] <= 0
			|| $counts['held'] > 0 || round($counts['good'] - $balance['qty_on_hand'], 4) < 0)
			return false;
		self::setBalance($balance, "stock_status='available',qty_available=qty_on_hand");
		return true;
	}

	/** Lock the balance of an untracked item in one bin. */
	private static function lockBalance($line, $bin_id)
	{
		return db_fetch(db_query("SELECT * FROM ".TB_PREF."wh_bin_stock WHERE wh_loc_id=".(int)$bin_id." AND stock_id=".db_escape($line['stock_id'])
			." AND serial_id IS NULL AND batch_id IS NULL FOR UPDATE", 'could not lock bin balance'));
	}

	/** Change one locked bin balance. */
	private static function setBalance($balance, $values)
	{
		warehouse_config_dimension_update('wh_bin_stock', $balance['id'], "UPDATE ".TB_PREF."wh_bin_stock SET ".$values." WHERE id=".(int)$balance['id'],
			'could not change bin balance');
	}
}
