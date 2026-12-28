<?php
namespace Notrinos\Core;

/**
 * Documents that are entered on a form of their own and can wait for approval: quotations, credit notes, payments,
 * goods receipts and the material and production entries of a work order.
 *
 * For each document one method saves what is on the open form, one shows it to the approver, one gives its amount and
 * one posts it after the approval. What can have changed in the meantime is checked again before posting.
 */
final class EntryDocuments
{
	// Sales quotations and credit notes

	/**
	 * Save an approved sales quotation.
	 *
	 * @param array $draft_data Saved quotation
	 * @param int $reserved_trans_no Reserved number
	 * @param int $draft_id Approval draft
	 * @return int|false Quotation number
	 */
	public static function postQuotation($draft_data, $reserved_trans_no, $draft_id)
	{
		global $path_to_root;
		include_once($path_to_root . '/sales/includes/sales_db.inc');

		$draft_data = WaitingDocument::restoreDates($draft_data);
		$cart = restore_sales_cart_from_data($draft_data);
		$cart->trans_type = ST_SALESQUOTE;
		$cart->reference = WaitingDocument::reference(ST_SALESQUOTE, $cart->reference, $cart->document_date, array('customer' => $cart->customer_id, 'branch' => $cart->Branch));
		return WaitingDocument::post(array(), function () use ($cart) {
			$number = $cart->write(1);
			if ($number == -4)
				return WaitingDocument::refuse(_('The coupon no longer qualifies. Reject the quotation, so that it can be entered again.'));
			return $number > 0 ? (int)key($cart->trans_no) : false;
		});
	}

	/**
	 * The customer credit note on the open form.
	 *
	 * @param object $cart Credit note
	 * @param string $write_off_account Account of a write-off, 0 when the goods come back
	 * @return array Data for the approval draft
	 */
	public static function customerCredit($cart, $write_off_account)
	{
		$data = collect_sales_cart_data($cart);
		$data['order_no'] = $cart->order_no;
		$data['pos'] = null; // Not used here, and its opaque column would block the deletion of tracking values.
		$data['write_off_account'] = $write_off_account;
		$data['typed'] = WaitingDocument::typedLines(array('credit_serial_', 'credit_batch_'), array_keys($cart->line_items));
		return WaitingDocument::saveDates($data, array('document_date', 'due_date'));
	}

	/** Credited lines of a saved customer credit note, with the credited quantity as the quantity. */
	private static function creditedLines($draft_data)
	{
		$lines = array();
		foreach ($draft_data['line_items'] as $line)
			if ((float)$line['qty_dispatched'] != 0)
				$lines[] = array('quantity' => $line['qty_dispatched']) + $line;
		return array('line_items' => $lines) + $draft_data;
	}

	/**
	 * Post an approved customer credit note.
	 *
	 * @param array $draft_data Saved credit note
	 * @param int $reserved_trans_no Reserved number
	 * @param int $draft_id Approval draft
	 * @return int|false Credit note number
	 */
	public static function postCustomerCredit($draft_data, $reserved_trans_no, $draft_id)
	{
		global $path_to_root;
		include_once($path_to_root . '/sales/includes/sales_db.inc');

		$draft_data = WaitingDocument::restoreDates($draft_data);
		if (!WaitingDocument::dateIsOpen($draft_data['document_date']))
			return false;
		$cart = restore_sales_cart_from_data($draft_data);
		$cart->trans_type = ST_CUSTCREDIT;
		$cart->order_no = $draft_data['order_no'];
		$cart->reference = WaitingDocument::reference(ST_CUSTCREDIT, $cart->reference, $cart->document_date, array('customer' => $cart->customer_id, 'branch' => $cart->Branch));
		return WaitingDocument::post($draft_data['typed'], function () use ($cart, $draft_data) {
			$number = $cart->write($draft_data['write_off_account']);
			if ($number > 0)
				return $number;
			return WaitingDocument::refuse(_('The credit note was not saved. The invoice, the write-off account or the returned goods may have changed. Reject it, so that it can be entered again.'));
		});
	}

	/** Amount of a saved customer credit note. */
	public static function customerCreditAmount($draft_data)
	{
		return get_sales_draft_amount(self::creditedLines($draft_data));
	}

	/** Render a saved customer credit note for the approver. */
	public static function showCustomerCredit($draft_data)
	{
		$html = WaitingDocument::fieldsView(array(
			array(_('Credit Note Type'), $draft_data['write_off_account'] ? sprintf(_('Write-off to account %s'), $draft_data['write_off_account']) : _('Items Returned to Inventory Location')),
			array(_('Items Returned to Location'), $draft_data['write_off_account'] ? '' : $draft_data['Location']),
			array(_('Credited invoice'), implode(', ', array_keys($draft_data['src_docs']))),
		));
		return $html.render_sales_draft(self::creditedLines($draft_data))
			.WaitingDocument::typedView($draft_data['typed'], array('credit_serial_' => _('Serial Numbers'), 'credit_batch_' => _('Batch / Lot Allocation')));
	}

	// Payments

	/**
	 * Post an approved customer or supplier payment.
	 *
	 * @param array $draft_data Saved payment
	 * @param int $reserved_trans_no Reserved number
	 * @param int $draft_id Approval draft
	 * @return int|false Payment number
	 */
	public static function postPayment($draft_data, $reserved_trans_no, $draft_id)
	{
		return WaitingPayment::post($draft_data);
	}

	/** Amount of a saved payment. */
	public static function paymentAmount($draft_data)
	{
		return isset($draft_data['amount']) ? (float)$draft_data['amount'] : 0;
	}

	/** Render a saved payment and the documents that it settles for the approver. */
	public static function showPayment($draft_data)
	{
		$draft_data = WaitingDocument::restoreDates($draft_data);
		$customer = $draft_data['trans_type'] == ST_CUSTPAYMENT;
		$bank = get_bank_account($draft_data['bank_account']);
		$currency = $customer ? get_customer_currency($draft_data['person_id']) : get_supplier_currency($draft_data['person_id']);
		$html = WaitingDocument::fieldsView(array(
			array($customer ? _('From Customer') : _('Payment To'), payment_person_name($customer ? PT_CUSTOMER : PT_SUPPLIER, $draft_data['person_id'], false)),
			array(_('Bank Account'), $bank ? $bank['bank_account_name'].' ('.$bank['bank_curr_code'].')' : ''),
			array(_('Date'), $draft_data['tran_date']),
			array(_('Reference'), $draft_data['reference']),
			array(_('Amount'), price_format($draft_data['amount']).' '.$currency),
			array(_('Discount'), (float)$draft_data['discount'] ? price_format($draft_data['discount']).' '.$currency : ''),
			array(_('Bank Amount'), $bank && $bank['bank_curr_code'] !== $currency ? price_format($draft_data['bank_amount']).' '.$bank['bank_curr_code'] : ''),
			array(_('Bank Charge'), (float)$draft_data['charge'] ? price_format($draft_data['charge']).($bank ? ' '.$bank['bank_curr_code'] : '') : ''),
			array(_('Memo'), $draft_data['memo_']),
		));
		if (!$draft_data['allocations'])
			return $html.'<p>'._('This payment is not allocated to a document.')."</p>\n";
		global $systypes_array;
		$html .= '<br><table class="tablestyle" width="100%"><tr><th>'._('Allocated to').'</th><th>'._('Number').'</th><th>'._('Amount')."</th></tr>\n";
		foreach ($draft_data['allocations'] as $row)
			$html .= '<tr><td>'.$systypes_array[$row['type']].'</td><td>'.get_trans_view_str($row['type'], $row['type_no']).'</td><td align="right" nowrap>'
				.price_format($row['amount'])."</td></tr>\n";
		return $html."</table>\n";
	}

	// Supplier credit notes and goods receipts

	/**
	 * The supplier credit note on the open form.
	 *
	 * @param object $credit Credit note
	 * @return array Data for the approval draft
	 */
	public static function supplierCredit($credit)
	{
		$data = collect_supp_trans_data($credit);
		$data['src_docs'] = $credit->src_docs;
		$data['replacement_expected'] = (bool)$credit->replacement_expected;
		$data['classification_intents'] = $credit->classification_intents;
		// Whole numbers, so that the check before a tracking value is deleted can read them.
		foreach (array('dimension', 'dimension2') as $axis)
			$data[$axis] = (int)$data[$axis];
		foreach ($data['gl_codes'] as $key => $line)
			foreach (array('gl_dim', 'gl_dim2') as $axis)
				$data['gl_codes'][$key][$axis] = (int)$line[$axis];
		foreach ($credit->grn_items as $key => $line)
			$data['grn_items'][$key]['classification_override'] = $line->classification_override;
		return WaitingDocument::saveDates($data, array('tran_date', 'due_date'));
	}

	/**
	 * Post an approved supplier credit note.
	 *
	 * @param array $draft_data Saved credit note
	 * @param int $reserved_trans_no Reserved number
	 * @param int $draft_id Approval draft
	 * @return int|false Credit note number
	 */
	public static function postSupplierCredit($draft_data, $reserved_trans_no, $draft_id)
	{
		global $path_to_root, $SysPrefs;
		include_once($path_to_root . '/purchasing/includes/purchasing_db.inc');
		include_once($path_to_root . '/includes/approval/registrations/purchasing_approval.inc');

		$draft_data = WaitingDocument::restoreDates($draft_data);
		if (!WaitingDocument::dateIsOpen($draft_data['tran_date']))
			return false;
		$credit = restore_supplier_trans_from_data($draft_data);
		$credit->src_docs = $draft_data['src_docs'];
		$credit->replacement_expected = $draft_data['replacement_expected'];
		$credit->classification_intents = $draft_data['classification_intents'];
		if (is_reference_already_there($credit->supplier_id, $credit->supp_reference))
			return WaitingDocument::refuse(sprintf(_("The supplier's reference %s was entered on another document in the meantime."), $credit->supp_reference));
		foreach ($draft_data['grn_items'] as $line) {
			if (isset($credit->grn_items[$line['id']]))
				$credit->grn_items[$line['id']]->classification_override = $line['classification_override'];
			// Another credit can have been posted while this one waited.
			$receipt = get_grn_item_detail($line['id']);
			if (!$receipt || floatcmp($line['this_quantity_inv'], max(0, min((float)$receipt['qty_recd'], (float)$receipt['quantity_inv']))) > 0)
				return WaitingDocument::refuse(sprintf(_('Item %s is no longer invoiced for this quantity. Reject the credit note, so that it can be entered again.'), $line['item_code']));
			if (!$SysPrefs->allow_negative_stock() && is_inventory_item($line['item_code'])
				&& check_negative_stock($line['item_code'], -$line['this_quantity_inv'], null, $credit->tran_date))
				return WaitingDocument::refuse(sprintf(_('There is not enough stock of item %s to return it.'), $line['item_code']));
		}
		$credit->reference = WaitingDocument::reference(ST_SUPPCREDIT, $credit->reference, $credit->tran_date, array('supplier' => $credit->supplier_id));
		return WaitingDocument::post(array(), function () use ($credit) {
			$number = add_supp_invoice($credit);
			return $number ? $number : false;
		});
	}

	/** Amount of a saved supplier credit note, without tax. */
	public static function supplierCreditAmount($draft_data)
	{
		$total = 0;
		foreach ($draft_data['grn_items'] as $line)
			$total += round((float)$line['this_quantity_inv'] * (float)$line['chg_price'], user_price_dec());
		foreach ($draft_data['gl_codes'] as $line)
			$total += (float)$line['amount'];
		return abs($total);
	}

	/** Render a saved supplier credit note for the approver. */
	public static function showSupplierCredit($draft_data)
	{
		$draft_data = WaitingDocument::restoreDates($draft_data);
		$html = WaitingDocument::fieldsView(array(
			array(_('Supplier'), $draft_data['supplier_name']),
			array(_('Reference'), $draft_data['reference']),
			array(_("Supplier's Reference"), $draft_data['supp_reference']),
			array(_('Date'), $draft_data['tran_date']),
			array(_('Credited invoice'), implode(', ', array_keys($draft_data['src_docs']))),
			array(_('Replacement expected'), $draft_data['replacement_expected'] ? _('Yes') : ''),
			array(_('Memo'), $draft_data['Comments']),
		));
		$rows = array();
		foreach ($draft_data['grn_items'] as $line)
			$rows[] = array($line['item_code'], $line['item_description'], $line['this_quantity_inv'], $line['chg_price']);
		if ($rows)
			$html .= self::goodsTable($rows, $draft_data['currency']);
		if ($draft_data['gl_codes']) {
			$html .= '<br><table class="tablestyle" width="100%"><tr><th>'._('Account').'</th><th>'._('Memo').'</th><th>'._('Amount')."</th></tr>\n";
			foreach ($draft_data['gl_codes'] as $line)
				$html .= '<tr><td>'.htmlspecialchars($line['gl_code'].' '.$line['gl_act_name'], ENT_QUOTES, 'UTF-8', false).'</td><td>'
					.htmlspecialchars($line['memo_'], ENT_QUOTES, 'UTF-8', false).'</td><td align="right" nowrap>'.price_format($line['amount'])."</td></tr>\n";
			$html .= "</table>\n";
		}
		return $html;
	}

	/** Fields of one receipt line that goods receipts read from the form, up to the line number. */
	public static function receiptFields()
	{
		return array('batch_no_' => _('Batch/Lot Number'), 'batch_expiry_' => _('Expiry Date'), 'batch_mfg_' => _('Manufacturing Date'), 'serial_' => _('Serial Numbers'));
	}

	/**
	 * The receipt of a purchase order on the open form.
	 *
	 * @param object $order Purchase order with the received quantities
	 * @return array Data for the approval draft
	 */
	public static function goodsReceipt($order)
	{
		$data = array(
			'order_no' => (int)$order->order_no,
			'supplier_id' => $order->supplier_id,
			'supplier_name' => $order->supplier_name,
			'curr_code' => $order->curr_code,
			'receipt_date' => $order->orig_order_date,
			'reference' => $order->reference,
			'Location' => $order->Location,
			'ex_rate' => $order->ex_rate,
			'receipt_lines' => array(),
			'typed' => WaitingDocument::typedLines(array_keys(self::receiptFields()), array_keys($order->line_items)),
		);
		foreach (array_values($order->line_items) as $line)
			$data['receipt_lines'][] = array(
				'po_detail_rec' => (int)$line->po_detail_rec, 'stock_id' => $line->stock_id, 'item_description' => $line->item_description,
				'price' => $line->price, 'quantity' => $line->quantity, 'qty_received' => $line->qty_received, 'qty_inv' => $line->qty_inv,
				'receive_qty' => $line->receive_qty,
			);
		return WaitingDocument::saveDates($data, array('receipt_date'));
	}

	/**
	 * Post an approved goods receipt, of a purchase order or entered directly.
	 *
	 * @param array $draft_data Saved receipt
	 * @param int $reserved_trans_no Reserved number
	 * @param int $draft_id Approval draft
	 * @return int|false Receipt number
	 */
	public static function postGoodsReceipt($draft_data, $reserved_trans_no, $draft_id)
	{
		global $path_to_root;
		include_once($path_to_root . '/purchasing/includes/purchasing_db.inc');
		include_once($path_to_root . '/includes/approval/registrations/purchasing_approval.inc');
		include_once($path_to_root . '/purchasing/includes/po_class.inc');

		if (!$_SESSION['wa_current_user']->can_access('SA_GRN'))
			return false;
		$draft_data = WaitingDocument::restoreDates($draft_data);
		if (isset($draft_data['line_items'])) {
			$order = restore_purchase_order_from_data($draft_data);
			if (!$order || !WaitingDocument::dateIsOpen($order->orig_order_date))
				return false;
			$order->trans_type = ST_SUPPRECEIVE;
			$order->reference = WaitingDocument::reference(ST_SUPPRECEIVE, $order->reference, $order->orig_order_date, array('supplier' => $order->supplier_id));
			return WaitingDocument::post($draft_data['typed'], function () use ($order) { return add_direct_supp_trans($order); });
		}

		if (!WaitingDocument::dateIsOpen($draft_data['receipt_date']))
			return false;
		$order = new \purch_order;
		$order->trans_type = ST_SUPPRECEIVE;
		read_po($draft_data['order_no'], $order);
		$order->order_no = $draft_data['order_no'];
		$lines = array_values($order->line_items);
		$same = count($lines) === count($draft_data['receipt_lines']);
		foreach ($draft_data['receipt_lines'] as $position => $saved) {
			foreach (array('po_detail_rec', 'stock_id', 'price', 'quantity', 'qty_received', 'qty_inv') as $field)
				$same = $same && (string)$lines[$position]->$field === (string)$saved[$field];
			if (!$same)
				return WaitingDocument::refuse(_('The purchase order was changed, received or invoiced while this receipt waited. Reject it, so that it can be entered again.'));
			$lines[$position]->receive_qty = $saved['receive_qty'];
			$lines[$position]->item_description = $saved['item_description'];
		}
		$order->line_items = $lines;
		$order->orig_order_date = $draft_data['receipt_date'];
		$order->Location = $draft_data['Location'];
		$order->ex_rate = $draft_data['ex_rate'];
		$order->reference = WaitingDocument::reference(ST_SUPPRECEIVE, $draft_data['reference'], $draft_data['receipt_date'], array('supplier' => $order->supplier_id));
		return WaitingDocument::post($draft_data['typed'], function () use ($order) {
			$number = add_grn($order);
			return $number ? $number : false;
		});
	}

	/** Amount of a saved goods receipt in the currency of the supplier. */
	public static function goodsReceiptAmount($draft_data)
	{
		global $path_to_root;
		if (isset($draft_data['line_items'])) {
			include_once($path_to_root . '/includes/approval/registrations/purchasing_approval.inc');
			return get_purchase_draft_amount($draft_data);
		}
		$total = 0;
		foreach ($draft_data['receipt_lines'] as $line)
			$total += round((float)$line['receive_qty'] * (float)$line['price'], user_price_dec());
		return $total;
	}

	/** Render a saved goods receipt for the approver. */
	public static function showGoodsReceipt($draft_data)
	{
		$draft_data = WaitingDocument::restoreDates($draft_data);
		$typed = WaitingDocument::typedView($draft_data['typed'], self::receiptFields());
		if (isset($draft_data['line_items'])) {
			global $path_to_root;
			include_once($path_to_root . '/includes/approval/registrations/purchasing_approval.inc');
			return WaitingDocument::fieldsView(array(array(_('Location'), $draft_data['Location']))).render_purchase_draft($draft_data).$typed;
		}
		$rows = array();
		foreach ($draft_data['receipt_lines'] as $line)
			if ((float)$line['receive_qty'] != 0)
				$rows[] = array($line['stock_id'], $line['item_description'], $line['receive_qty'], $line['price']);
		return WaitingDocument::fieldsView(array(
			array(_('Supplier'), $draft_data['supplier_name']),
			array(_('Purchase Order'), $draft_data['order_no']),
			array(_('Reference'), $draft_data['reference']),
			array(_('Date'), $draft_data['receipt_date']),
			array(_('Location'), $draft_data['Location']),
		)).self::goodsTable($rows, $draft_data['curr_code']).$typed;
	}

	// Work order issues and production

	/**
	 * The material issue of a work order on the open form.
	 *
	 * @param object $cart Issued items
	 * @return array Data for the approval draft
	 */
	public static function workOrderIssue($cart)
	{
		$data = array(
			'work_order' => (int)$cart->order_id,
			'movement_date' => $_POST['date_'],
			'reference' => $_POST['ref'],
			'return_to_stock' => (bool)$_POST['IssueType'],
			'Location' => $_POST['Location'],
			'work_centre' => $_POST['WorkCentre'],
			'memo_' => $_POST['memo_'],
			'goods' => array(),
			'typed' => WaitingDocument::typedLines(array('issue_serial_', 'issue_batch_'), array_keys($cart->line_items)),
		);
		foreach ($cart->line_items as $line)
			$data['goods'][] = array('stock_id' => $line->stock_id, 'item_description' => $line->item_description, 'quantity' => (float)$line->quantity,
				'unit_cost' => (float)get_unit_cost($line->stock_id));
		return WaitingDocument::saveDates($data, array('movement_date'));
	}

	/**
	 * The production of a work order on the open form.
	 *
	 * @param array $work_order Work order
	 * @param bool $close Close the work order afterwards
	 * @return array Data for the approval draft
	 */
	public static function workOrderProduction($work_order, $close)
	{
		return WaitingDocument::saveDates(array(
			'work_order' => (int)$work_order['id'],
			'movement_date' => $_POST['date_'],
			'reference' => $_POST['ref'],
			'unassemble' => $_POST['ProductionType'] == 0,
			'close' => (bool)$close,
			'Location' => $work_order['loc_code'],
			'memo_' => $_POST['memo_'],
			'goods' => array(array('stock_id' => $work_order['stock_id'], 'item_description' => $work_order['StockItemName'], 'quantity' => abs(input_num('quantity')),
				'unit_cost' => (float)get_unit_cost($work_order['stock_id']))),
			'typed' => WaitingDocument::typedFields(array('produce_serials', 'produce_batch_no', 'produce_batch_expiry')),
		), array('movement_date'));
	}

	/** The open work order of a saved movement, or false after telling the approver why it cannot be used. */
	private static function openWorkOrder($draft_data)
	{
		global $path_to_root;
		include_once($path_to_root . '/manufacturing/includes/manufacturing_db.inc');
		include_once($path_to_root . '/includes/ui/items_cart.inc');

		if (!WaitingDocument::dateIsOpen($draft_data['movement_date']))
			return false;
		$work_order = get_work_order($draft_data['work_order'], true);
		if (!$work_order || $work_order['closed'] || !$work_order['released'])
			return WaitingDocument::refuse(_('The work order was closed while this entry waited.'));
		return $work_order;
	}

	/**
	 * Post an approved material issue of a work order.
	 *
	 * @param array $draft_data Saved issue
	 * @param int $reserved_trans_no Reserved number
	 * @param int $draft_id Approval draft
	 * @return int|false Issue number
	 */
	public static function postWorkOrderIssue($draft_data, $reserved_trans_no, $draft_id)
	{
		$draft_data = WaitingDocument::restoreDates($draft_data);
		if (!self::openWorkOrder($draft_data))
			return false;
		$cart = new \items_cart(ST_MANUISSUE);
		foreach ($draft_data['goods'] as $position => $line)
			$cart->add_to_cart($position, $line['stock_id'], $line['quantity'], $line['unit_cost']);
		$date = $draft_data['movement_date'];
		$back = $draft_data['return_to_stock'];
		if ($cart->check_qoh($draft_data['Location'], $date, !$back))
			return WaitingDocument::refuse(_('The issue cannot be processed because it would cause negative inventory balance for marked items as of document date or later.'));
		$reference = WaitingDocument::reference(ST_MANUISSUE, $draft_data['reference'], $date);
		return WaitingDocument::post($draft_data['typed'], function () use ($draft_data, $cart, $date, $back, $reference) {
			if (!$back && !validate_work_order_issue_tracking($cart->line_items, $draft_data['Location']))
				return false;
			if (add_work_order_issue($draft_data['work_order'], $reference, $back ? 1 : 0, $cart->line_items, $draft_data['Location'], $draft_data['work_centre'],
				$date, $draft_data['memo_']) != null)
				return false;
			$issue = db_fetch(db_query("SELECT MAX(issue_no) AS number FROM ".TB_PREF."wo_issues WHERE workorder_id=".(int)$draft_data['work_order'], 'could not read the posted issue'));
			return $issue && $issue['number'] ? (int)$issue['number'] : false;
		});
	}

	/**
	 * Post an approved production of a work order.
	 *
	 * @param array $draft_data Saved production
	 * @param int $reserved_trans_no Reserved number
	 * @param int $draft_id Approval draft
	 * @return int|false Production number
	 */
	public static function postWorkOrderProduction($draft_data, $reserved_trans_no, $draft_id)
	{
		$draft_data = WaitingDocument::restoreDates($draft_data);
		$work_order = self::openWorkOrder($draft_data);
		if (!$work_order)
			return false;
		$date = $draft_data['movement_date'];
		$quantity = $draft_data['goods'][0]['quantity'];
		$refusal = work_order_production_refusal($work_order, $quantity, $draft_data['unassemble'], $date);
		if ($refusal !== '')
			return WaitingDocument::refuse($refusal);
		$reference = WaitingDocument::reference(ST_MANURECEIVE, $draft_data['reference'], $date);
		return WaitingDocument::post($draft_data['typed'], function () use ($draft_data, $work_order, $date, $quantity, $reference) {
			if (!$draft_data['unassemble'] && !validate_work_order_production_tracking($work_order, $quantity, $date))
				return false;
			$number = work_order_produce($draft_data['work_order'], $reference, $draft_data['unassemble'] ? -$quantity : $quantity, $date, $draft_data['memo_'],
				$draft_data['close'] ? 1 : 0);
			return $number ? (int)$number : false;
		});
	}

	/** Value of the goods of a saved work order movement at their cost when it was entered. */
	public static function workOrderAmount($draft_data)
	{
		$total = 0;
		foreach ($draft_data['goods'] as $line)
			$total += round($line['quantity'] * $line['unit_cost'], user_price_dec());
		return $total;
	}

	/** Render a saved work order issue or production for the approver. */
	public static function showWorkOrderMovement($draft_data)
	{
		$draft_data = WaitingDocument::restoreDates($draft_data);
		if (isset($draft_data['return_to_stock']))
			$kind = $draft_data['return_to_stock'] ? _('Return Items to Location') : _('Issue Items to Work order');
		else
			$kind = $draft_data['unassemble'] ? _('Return Items to Work Order') : _('Produce Finished Items');
		$rows = array();
		foreach ($draft_data['goods'] as $line)
			$rows[] = array($line['stock_id'], $line['item_description'], $line['quantity'], $line['unit_cost']);
		return WaitingDocument::fieldsView(array(
			array(_('Type'), $kind),
			array(_('Work Order'), $draft_data['work_order']),
			array(_('Reference'), $draft_data['reference']),
			array(_('Date'), $draft_data['movement_date']),
			array(_('Location'), $draft_data['Location']),
			array(_('Close the work order'), !empty($draft_data['close']) ? _('Yes') : ''),
			array(_('Memo'), $draft_data['memo_']),
		)).self::goodsTable($rows, get_company_currency()).WaitingDocument::typedView($draft_data['typed'], array(
			'issue_serial_' => _('Serial Numbers'), 'issue_batch_' => _('Batch / Lot Allocation'), 'produce_serials' => _('Serial Numbers'),
			'produce_batch_no' => _('Batch/Lot Number'), 'produce_batch_expiry' => _('Expiry Date')));
	}

	/**
	 * Render goods with quantity, price and total.
	 *
	 * @param array $rows Rows of item code, description, quantity and price
	 * @param string $currency Currency of the prices
	 * @return string HTML
	 */
	private static function goodsTable($rows, $currency)
	{
		$html = '<br><table class="tablestyle" width="100%"><tr><th>'._('Item Code').'</th><th>'._('Description').'</th><th>'._('Qty').'</th><th>'._('Price').'</th><th>'
			._('Total').' '.htmlspecialchars($currency, ENT_QUOTES, 'UTF-8')."</th></tr>\n";
		$total = 0;
		foreach ($rows as $row) {
			$value = round((float)$row[2] * (float)$row[3], user_price_dec());
			$total += $value;
			$html .= '<tr><td>'.htmlspecialchars($row[0], ENT_QUOTES, 'UTF-8', false).'</td><td>'.htmlspecialchars((string)$row[1], ENT_QUOTES, 'UTF-8', false)
				.'</td><td align="right" nowrap>'.number_format2($row[2], get_qty_dec($row[0])).'</td><td align="right" nowrap>'.price_format($row[3])
				.'</td><td align="right" nowrap>'.price_format($value)."</td></tr>\n";
		}
		return $html.'<tr><td colspan="4"><b>'._('Total').'</b></td><td align="right" nowrap><b>'.price_format($total)."</b></td></tr></table>\n";
	}
}
