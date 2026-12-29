<?php
namespace Notrinos\Sales;

use Notrinos\Core\WaitingDocument;

/**
 * Checks of a delivery or sales invoice that waited for approval, just before it is posted.
 *
 * The order, the delivery and the stock can have changed since it was entered.
 */
final class WaitingSale
{
	/**
	 * Whether the document can still be posted as it was entered. The approver reads the reason when it cannot.
	 *
	 * @param object $cart Restored sales cart. It gets a free reference and the present version of its orders.
	 * @return bool
	 */
	public static function isReady($cart)
	{
		global $SysPrefs;
		if (!WaitingDocument::dateIsOpen($cart->document_date))
			return false;
		$item = self::exceededItem($cart);
		if ($item !== '')
			return WaitingDocument::refuse(sprintf($cart->trans_type == ST_CUSTDELIVERY
				? _('Item %s is no longer open on the sales order for this quantity. Reject the delivery, so that it can be entered again.')
				: _('Item %s is no longer open on the delivery for this quantity. Reject the invoice, so that it can be entered again.'), $item));
		if ($cart->trans_type == ST_CUSTDELIVERY) {
			if (!$SysPrefs->allow_negative_stock() && ($low_stock = $cart->check_qoh()))
				return WaitingDocument::refuse(sprintf(_('There is not enough stock at the location for: %s.'), implode(', ', $low_stock)));
			// Another part of the same order can have been delivered in the meantime.
			foreach (array_keys((array)$cart->src_docs) as $order_no) {
				$order = get_sales_order_header($order_no, ST_SALESORDER);
				$cart->src_docs[$order_no] = (int)$order['version'];
			}
		}
		$cart->reference = WaitingDocument::reference($cart->trans_type, $cart->reference, $cart->document_date,
			array('customer' => $cart->customer_id, 'branch' => $cart->Branch));
		return true;
	}

	/** Code of an item whose source line has less left than the document takes, or an empty string. */
	private static function exceededItem($cart)
	{
		if (!$cart->src_docs || ($cart->is_prepaid() && $cart->trans_type != ST_CUSTDELIVERY))
			return '';
		$taken = $items = array();
		foreach ($cart->line_items as $line)
			if ($line->src_id && $line->qty_dispatched) {
				$taken[$line->src_id] = ($taken[$line->src_id] ?? 0) + $line->qty_dispatched;
				$items[$line->src_id] = $line->stock_id;
			}
		foreach ($taken as $source_line => $quantity) {
			$sql = $cart->trans_type == ST_CUSTDELIVERY
				? 'SELECT quantity-qty_sent FROM '.TB_PREF.'sales_order_details WHERE trans_type='.ST_SALESORDER.' AND id='.(int)$source_line
				: 'SELECT quantity-qty_done FROM '.TB_PREF.'debtor_trans_details WHERE debtor_trans_type='.ST_CUSTDELIVERY.' AND id='.(int)$source_line;
			$left = db_fetch_row(db_query($sql.' FOR UPDATE', 'could not read the source line'));
			if (!$left || floatcmp($quantity, (float)$left[0]) > 0)
				return $items[$source_line];
		}
		return '';
	}

	/**
	 * Result of the posting for the workflow, with a reason when the writer gave none.
	 *
	 * @param mixed $result Result of Cart::write()
	 * @return bool
	 */
	public static function isPosted($result)
	{
		if ($result !== false && $result > 0)
			return true;
		return \ApprovalWorkflow::refusalReason() !== '' ? false
			: WaitingDocument::refuse(_('The document was not saved. The stock, the lots or serial numbers, or the source document may have changed. Reject it, so that it can be entered again.'));
	}

	/**
	 * Lines of a saved document with the quantity that it delivers or invoices as the quantity.
	 *
	 * @param array $draft_data Saved document
	 * @return array
	 */
	public static function ownQuantities(array $draft_data)
	{
		$type = (int)($draft_data['trans_type'] ?? 0);
		if (empty($draft_data['src_docs']) || !in_array($type, array(ST_CUSTDELIVERY, ST_SALESINVOICE), true)
			|| ($type === ST_SALESINVOICE && !empty($draft_data['prepaid'])))
			return $draft_data;
		$lines = array();
		foreach ($draft_data['line_items'] ?? array() as $line)
			if ((float)$line['qty_dispatched'] != 0)
				$lines[] = array('quantity' => $line['qty_dispatched']) + $line;
		return array('line_items' => $lines) + $draft_data;
	}
}
