<?php
namespace Notrinos\Warehouse;

/**
 * A consumption of supplier-owned stock is posted as two documents: a stock adjustment with its ledger rows and a
 * supplier invoice without any. They are one event, so they can only be reversed together, from the supplier invoice.
 */
final class ConsignmentConsumption
{
	/**
	 * Due date of a consignment invoice under the payment terms of the supplier.
	 *
	 * @param int $supplier_id Supplier
	 * @param string $date Invoice date in the user's format
	 * @return string Due date in the user's format. Without terms the invoice is due on its own date.
	 */
	public static function dueDate($supplier_id, $date)
	{
		$terms = db_fetch_assoc(db_query('SELECT t.days_before_due, t.day_in_following_month FROM '.TB_PREF.'suppliers s
			JOIN '.TB_PREF.'payment_terms t ON t.terms_indicator=s.payment_terms WHERE s.supplier_id='.(int)$supplier_id,
			'could not read the payment terms of the supplier'));
		if ($terms && (int)$terms['day_in_following_month'] > 0)
			return add_days(end_month($date), (int)$terms['day_in_following_month']);
		return add_days($date, $terms ? (int)$terms['days_before_due'] : 0);
	}

	/**
	 * Consumptions that a supplier invoice bills, whether it is their own invoice or a consolidated one.
	 *
	 * @param int $invoice_no Supplier invoice number
	 * @param bool $lock Lock the movements until the transaction ends
	 * @return array Movement rows with the stock item, supplier and location of their consignment record
	 */
	public static function billedBy($invoice_no, $lock = false)
	{
		$rows = array();
		$result = db_query("SELECT m.*, s.stock_id, s.supplier_id, s.loc_code FROM ".TB_PREF."wh_consignment_movements m
			JOIN ".TB_PREF."wh_consignment_stock s ON s.id=m.consignment_id
			JOIN ".TB_PREF."supp_trans t ON t.type=".ST_SUPPINVOICE." AND t.trans_no=".(int)$invoice_no." AND t.supplier_id=s.supplier_id
			WHERE m.movement_type='consume' AND (m.reference_no=".(int)$invoice_no." OR m.invoice_trans_no=".(int)$invoice_no.")
			ORDER BY m.id".($lock ? ' FOR UPDATE' : ''), 'could not read the billed consignment consumption');
		while ($row = db_fetch_assoc($result))
			$rows[] = $row;
		return $rows;
	}

	/**
	 * Void a stock adjustment. One that belongs to a billed consumption is refused: its supplier invoice takes back both.
	 *
	 * @param int $adjustment_no Stock adjustment number
	 * @param string $date Voiding date in the user's format
	 * @param string $memo Reason
	 * @return string Refusal, or an empty string when the adjustment was voided
	 */
	public static function voidAdjustment($adjustment_no, $date, $memo)
	{
		$consumption = self::ofAdjustment($adjustment_no);
		if (!$consumption) {
			void_stock_adjustment($adjustment_no);
			return '';
		}
		if (!get_voided_entry(ST_SUPPINVOICE, $consumption['reference_no']))
			return sprintf(_('This stock adjustment belongs to a consignment consumption that supplier invoice %s bills. Void that supplier invoice instead. It takes back the stock, the ledger entries and the consignment quantity together.'),
				$consumption['reference_no']);
		// Only the invoice was voided, before both halves were kept together. Finish the reversal from here.
		if (!begin_transaction())
			return _('The consignment consumption could not be reversed.');
		$refusal = ConsignmentBins::takeBack($adjustment_no, $consumption['loc_code']);
		if ($refusal === '') {
			void_stock_adjustment($adjustment_no);
			$refusal = self::returnQuantity($consumption, $adjustment_no, $date, $memo);
		}
		if ($refusal === '' && !commit_transaction())
			$refusal = _('The consignment consumption could not be reversed.');
		if ($refusal !== '')
			cancel_transaction();
		return $refusal;
	}

	/**
	 * Void a supplier invoice that bills consumptions, together with the consumptions it was posted with.
	 * Consumptions that a consolidated invoice only collected become unbilled again.
	 *
	 * @param int $invoice_no Supplier invoice number
	 * @param string $date Voiding date in the user's format
	 * @param string $memo Reason
	 * @return string Refusal, or an empty string when everything was reversed
	 */
	public static function voidInvoice($invoice_no, $date, $memo)
	{
		if (!begin_transaction())
			return _('The consignment consumption could not be reversed.');
		try {
			$refusal = '';
			foreach (self::billedBy($invoice_no, true) as $consumption) {
				$refusal = (int)$consumption['reference_no'] === (int)$invoice_no
					? self::reverse($consumption, $date, $memo) : self::release($consumption);
				if ($refusal !== '')
					break;
			}
			if ($refusal === '' && !post_void_supp_trans(ST_SUPPINVOICE, $invoice_no))
				$refusal = _('Error encountered when voiding transaction.');
			if ($refusal === '' && !commit_transaction())
				$refusal = _('The consignment consumption could not be reversed.');
		} catch (\Throwable $exception) {
			cancel_transaction();
			throw $exception;
		}
		if ($refusal !== '')
			cancel_transaction();
		return $refusal;
	}

	/** Take back the stock, ledger entries and consignment quantity of one consumption. */
	private static function reverse($consumption, $date, $memo)
	{
		if ($consumption['invoice_trans_no'] !== null && (int)$consumption['invoice_trans_no'] !== (int)$consumption['reference_no'])
			return sprintf(_('This consumption was also billed by supplier invoice %s. Void that invoice first.'), $consumption['invoice_trans_no']);
		$adjustment_no = self::adjustmentNumber($consumption);
		if ($adjustment_no) {
			$shortage = validate_void_stock(ST_INVADJUST, $adjustment_no, $date);
			if ($shortage)
				return $shortage;
			$refusal = ConsignmentBins::takeBack($adjustment_no, $consumption['loc_code']);
			if ($refusal !== '')
				return $refusal;
			void_stock_adjustment($adjustment_no);
			add_audit_trail(ST_INVADJUST, $adjustment_no, $date, _('Voided.')."\n".$memo);
			add_voided_entry(ST_INVADJUST, $adjustment_no, $date, $memo);
		} else {
			// Only the adjustment was voided, before both halves were kept together. Finish the reversal from here.
			$number = self::namedAdjustment($consumption);
			if ($number && get_voided_entry(ST_INVADJUST, $number))
				$adjustment_no = $number;
			if (!$adjustment_no)
				return _('The stock adjustment of this consignment consumption was not found or was already changed. The supplier invoice cannot be voided on its own.');
		}
		return self::returnQuantity($consumption, $adjustment_no, $date, $memo);
	}

	/** Put the consumed quantity back on the consignment record and keep a line about it in its history. */
	private static function returnQuantity($consumption, $adjustment_no, $date, $memo)
	{
		global $path_to_root;
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_consignment_db.inc';
		if (lock_consignment_quantity_on_hand($consumption['consignment_id']) === false)
			return _('Consignment record not found.');
		$quantity = (float)$consumption['qty'];
		$sql = "UPDATE ".TB_PREF."wh_consignment_stock SET qty_on_hand=qty_on_hand+".$quantity.", qty_consumed=qty_consumed-".$quantity
			.", status='on_hand' WHERE id=".(int)$consumption['consignment_id'];
		if (!warehouse_config_dimension_write('wh_consignment_stock', (int)$consumption['consignment_id'], array(), function() use ($sql) {
			return db_query($sql, 'could not return the consumed quantity') ? true : false;
		}))
			return _('The consignment consumption could not be reversed.');
		add_consignment_movement($consumption['consignment_id'], 'adjust', $quantity, $date,
			sprintf(_('Consumption voided — GL adj #%s, AP inv #%s'), $adjustment_no, $consumption['reference_no']), $consumption['reference_no'], $memo);
		return '';
	}

	/** Let a consumption that only a consolidated invoice billed be billed again. */
	private static function release($consumption)
	{
		db_query("UPDATE ".TB_PREF."wh_consignment_movements SET invoiced=0, invoice_trans_no=NULL WHERE id=".(int)$consumption['id'],
			'could not release the billed consumption');
		return '';
	}

	/** Billed consumption that a stock adjustment was posted for, or null. */
	private static function ofAdjustment($adjustment_no)
	{
		$moves = db_query("SELECT reference FROM ".TB_PREF."stock_moves WHERE type=".ST_INVADJUST." AND trans_no=".(int)$adjustment_no
			." AND reference LIKE 'CONSIGN-%' AND qty>0", 'could not read the stock adjustment');
		while ($move = db_fetch($moves)) {
			$consumptions = db_query("SELECT m.*, s.stock_id, s.supplier_id, s.loc_code FROM ".TB_PREF."wh_consignment_movements m
				JOIN ".TB_PREF."wh_consignment_stock s ON s.id=m.consignment_id
				WHERE m.movement_type='consume' AND m.reference_no IS NOT NULL AND m.consignment_id=".(int)substr($move['reference'], 8)
				." ORDER BY m.id", 'could not read the consignment consumption');
			while ($consumption = db_fetch_assoc($consumptions))
				if (self::adjustmentNumber($consumption) === (int)$adjustment_no)
					return $consumption;
		}
		return null;
	}

	/**
	 * Stock adjustment that a consumption was posted with. The movement names it in its description only, so the number
	 * counts only when the stock movement of that adjustment matches the consignment record, item and quantity.
	 *
	 * @param array $consumption Movement row with its stock item
	 * @return int Adjustment number, or 0 when no matching adjustment is left
	 */
	private static function adjustmentNumber($consumption)
	{
		$number = self::namedAdjustment($consumption);
		if (!$number)
			return 0;
		$move = db_fetch(db_query("SELECT trans_no FROM ".TB_PREF."stock_moves WHERE type=".ST_INVADJUST." AND trans_no=".$number
			." AND reference=".db_escape('CONSIGN-'.(int)$consumption['consignment_id'])
			." AND stock_id=".db_escape($consumption['stock_id'])." AND qty=".(float)$consumption['qty']." LIMIT 1", 'could not find the stock adjustment'));
		return $move ? $number : 0;
	}

	/** Adjustment number in the description of a consumption. It always comes before the supplier invoice number. */
	private static function namedAdjustment($consumption)
	{
		return preg_match('/#(\d+)/', (string)$consumption['description'], $number) ? (int)$number[1] : 0;
	}
}
