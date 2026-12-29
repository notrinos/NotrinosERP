<?php
namespace Notrinos\Warehouse;

use Notrinos\Core\WaitingDocument;
use Notrinos\Core\WaitingRequests;

/**
 * Supplier invoices for consumed consignment stock that wait for approval.
 *
 * A consumption is posted together with its invoice, so the whole consumption waits. Stock, ledger and consignment
 * quantity stay as they are until the approval.
 */
final class WaitingConsignment
{
	/** Name of the part that a saved supplier invoice carries. */
	const PART = 'consignment_invoice';

	/**
	 * Send a consumption for approval when supplier invoices need one. The page ends when it waits.
	 *
	 * @param int $consignment_id Consignment record
	 * @param float $quantity Quantity to consume
	 * @param string $date Consumption date in the format of the user
	 * @param string $memo Notes
	 * @return array|false Result of the submission, or false when the consumption can be posted at once
	 */
	public static function sendConsumption($consignment_id, $quantity, $date, $memo)
	{
		$record = get_consignment_record($consignment_id);
		if (!$record || !self::waits($quantity * $record['unit_cost']))
			return false;
		$waiting = 0;
		foreach (WaitingRequests::parts(ST_SUPPINVOICE, self::PART, array(APPROVAL_STATUS_PENDING)) as $part)
			if (($part['consignment_id'] ?? 0) === (int)$consignment_id)
				$waiting += $part['quantity'];
		if (floatcmp($quantity + $waiting, $record['qty_on_hand']) > 0) {
			$decimals = get_qty_dec($record['stock_id']);
			display_error($waiting ? sprintf(_('Cannot consume %s — %s on hand, and %s of them already wait for approval.'), number_format2($quantity, $decimals),
					number_format2($record['qty_on_hand'], $decimals), number_format2($waiting, $decimals))
				: sprintf(_('Cannot consume %s — only %s on hand.'), number_format2($quantity, $decimals), number_format2($record['qty_on_hand'], $decimals)));
			return array('status' => 'refused');
		}
		return self::send((int)$record['supplier_id'], $date, $memo, array(self::line($record, $quantity)), array('consignment_id' => (int)$consignment_id, 'quantity' => (float)$quantity));
	}

	/**
	 * Send an invoice that collects consumptions for approval when supplier invoices need one. The page ends when it waits.
	 *
	 * @param int $supplier_id Supplier
	 * @param string $from First day in the format of the user
	 * @param string $to Last day in the format of the user
	 * @return array|false Result of the submission, or false when the invoice can be posted at once
	 */
	public static function sendCollectedInvoice($supplier_id, $from, $to)
	{
		$movements = get_unbilled_consignment_movements($supplier_id, $from, $to);
		$lines = $ids = array();
		$amount = 0;
		foreach ($movements as $movement) {
			$lines[] = self::line($movement, $movement['qty']);
			$ids[] = (int)$movement['id'];
			$amount += $movement['line_total'];
		}
		if (!$lines || !self::waits($amount))
			return false;
		foreach (WaitingRequests::parts(ST_SUPPINVOICE, self::PART, array(APPROVAL_STATUS_PENDING)) as $draft_id => $part)
			if (array_intersect($ids, $part['movements'] ?? array())) {
				display_error(sprintf(_('This consumption already waits for approval as draft #%d.'), $draft_id));
				return array('status' => 'refused');
			}
		return self::send((int)$supplier_id, $to, '', $lines, array('movements' => $ids, 'from' => date2sql($from), 'to' => date2sql($to)));
	}

	/**
	 * Post an approved consumption or collected invoice.
	 *
	 * @param array $draft Saved supplier invoice
	 * @return int|false Supplier invoice number, or false after telling the approver why
	 */
	public static function post(array $draft)
	{
		global $path_to_root;
		include_once $path_to_root.'/inventory/includes/inventory_db.inc';
		include_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_consignment_db.inc';
		include_once $path_to_root.'/inventory/warehouse/includes/warehouse_operations.inc';

		$part = $draft[self::PART];
		if (!WaitingDocument::dateIsOpen($draft['orig_order_date']))
			return false;
		try {
			if (isset($part['movements'])) {
				$posted = generate_consignment_invoice($draft['supplier_id'], sql2date($part['from']), sql2date($part['to']), $part['movements']);
				return $posted ? (int)$posted['trans_no'] : WaitingDocument::refuse(_('Some of this consumption was billed or changed in the meantime. Reject the request, so that it can be sent again.'));
			}
			$record = get_consignment_record($part['consignment_id']);
			$line = $draft['line_items'][0];
			if (!$record || (int)$record['supplier_id'] !== (int)$draft['supplier_id'] || $record['stock_id'] !== $line['stock_id'] || floatcmp($record['unit_cost'], $line['price']) != 0)
				return WaitingDocument::refuse(_('The consignment record was changed in the meantime. Reject the request, so that it can be sent again.'));
			if (floatcmp($part['quantity'], $record['qty_on_hand']) > 0)
				return WaitingDocument::refuse(sprintf(_('Cannot consume %s — only %s on hand.'), number_format2($part['quantity'], get_qty_dec($record['stock_id'])),
					number_format2($record['qty_on_hand'], get_qty_dec($record['stock_id']))));
			$posted = consume_consignment_stock($part['consignment_id'], $part['quantity'], $draft['orig_order_date'], $draft['Comments']);
		} catch (\DimensionFinancialReferenceWriteException $refusal) {
			return WaitingDocument::refuse($refusal->getMessage());
		}
		if (!$posted)
			return WaitingDocument::refuse(_('The consumption could not be posted. Check the bin and the accounts of the item.'));
		if ($posted['putaway_no'])
			display_notification(sprintf(_('Putaway task #%d was created. Complete it on Receipt Operations or with the mobile scanner, so that the goods get their bin.'), $posted['putaway_no']));
		return (int)$posted['trans_no'];
	}

	/**
	 * Whether the clerk who entered a consumption posts it, because the rule approves its amount at once. The right for
	 * consignments is enough then, as without a rule.
	 *
	 * @param array $draft Saved supplier invoice
	 * @param int $draft_id Approval request
	 * @return bool
	 */
	public static function isPostedByItsClerk(array $draft, $draft_id)
	{
		if (!isset($draft[self::PART]) || !$_SESSION['wa_current_user']->can_access('SA_CONSIGNMENT'))
			return false;
		$request = get_approval_draft($draft_id);
		return $request && (int)$request['submitted_by'] === (int)$_SESSION['wa_current_user']->user;
	}

	/** Whether a supplier invoice of this amount waits for approval. */
	private static function waits($amount)
	{
		return get_approval_workflow_service()->isApprovalRequired(ST_SUPPINVOICE, $amount);
	}

	/** One line as the approver sees it. */
	private static function line($record, $quantity)
	{
		$item = db_fetch_assoc(db_query('SELECT description FROM '.TB_PREF.'stock_master WHERE stock_id='.db_escape($record['stock_id']), 'could not read the item'));
		return array('stock_id' => $record['stock_id'], 'item_description' => $item['description'] ?? '', 'quantity' => (float)$quantity, 'price' => (float)$record['unit_cost']);
	}

	/** Send the supplier invoice. */
	private static function send($supplier_id, $date, $memo, array $lines, array $part)
	{
		$supplier = \suppliers_entity::find($supplier_id);
		$amount = 0;
		foreach ($lines as $line)
			$amount += round2($line['quantity'] * $line['price'], user_price_dec());
		return approval_check_before_save(ST_SUPPINVOICE, array('trans_type' => ST_SUPPINVOICE, 'supplier_id' => $supplier_id, 'supplier_name' => $supplier['supp_name'],
			'reference' => '', 'orig_order_date' => $date, 'due_date' => ConsignmentConsumption::dueDate($supplier_id, $date),
			'Comments' => $memo !== '' ? $memo : (isset($part['movements']) ? _('Invoice for consumed consignment stock') : sprintf(_('Consumption of consignment record %d'), $part['consignment_id'])),
			'line_items' => $lines, self::PART => $part), $amount, array(
			'summary' => sprintf(_('Consignment invoice from %s'), $supplier['supp_name']), 'date' => $date, 'currency' => $supplier['curr_code'],
			'person_type' => PT_SUPPLIER, 'person_id' => $supplier_id, 'once' => true));
	}
}
