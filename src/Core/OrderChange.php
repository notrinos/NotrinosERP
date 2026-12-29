<?php
namespace Notrinos\Core;

/**
 * Changes of purchase and sales orders.
 *
 * The person who entered an order stays its owner after the approval. While an approval rule is active, a change of
 * quantity, price, supplier or customer waits for a new approval, also when it is made by a user who may edit the entries
 * of others. Until then the order stays as it is. A comment, a date or a delivery address needs no approval.
 */
final class OrderChange
{
	/** Name of the part that a saved change carries. */
	const PART = 'order_change';

	/** Header table, line table, right and party field of each kind of order. */
	private const ORDERS = array(
		ST_PURCHORDER => array('purch_orders', 'purch_order_details', 'SA_PURCHASEORDER', 'supplier_id', ''),
		ST_SALESORDER => array('sales_orders', 'sales_order_details', 'SA_SALESORDER', 'customer_id', ' AND trans_type=30'),
	);

	/** @var string Order whose approved change is posted now */
	private static $posting = '';

	/** Whether a saved document is a change of an order. */
	public static function isChange($data)
	{
		return is_array($data) && isset($data[self::PART]['order']);
	}

	/**
	 * Whether the signed-in user may change the entry of an order.
	 *
	 * @param int $type ST_PURCHORDER or ST_SALESORDER
	 * @param int $order_no Order
	 * @return bool
	 */
	public static function isOwner($type, $order_no)
	{
		require_once __DIR__.'/../../includes/approval/approval_workflow.inc';
		return self::isPosting($type, $order_no) || (int)self::owner($type, $order_no) === (int)$_SESSION['wa_current_user']->user;
	}

	/** Require both the session grant and the current company role for edits of another maker's order. */
	public static function mayEditOthers()
	{
		global $security_areas;
		$user = $_SESSION['wa_current_user'];
		$area = $security_areas['SA_EDITOTHERSTRANS'][0] ?? null;
		if (!$area || !$user->can_access('SA_EDITOTHERSTRANS'))
			return false;
		$role = db_fetch_assoc(db_query('SELECT r.areas, r.sections FROM '.TB_PREF.'users u'
			.' JOIN '.TB_PREF.'security_roles r ON r.id=u.role_id'
			.' WHERE u.id='.(int)$user->user.' AND u.role_id='.(int)$user->access.' AND u.inactive=0 AND r.inactive=0',
			'could not check order edit access'));
		return $role && in_array((string)$area, \Notrinos\Security\AreaCode::enabled(
			explode(';', $role['areas']), explode(';', $role['sections'])), true);
	}

	/**
	 * Whether the signed-in user may not change this order. An open form does not prove the right.
	 *
	 * @param object $cart Order with its changes
	 * @return bool True after telling the user
	 */
	public static function isForeign($cart)
	{
		if (self::isOwner((int)$cart->trans_type, self::number($cart)) || self::mayEditOthers())
			return false;
		display_error(_('You have no edit access to transactions created by other users.'));
		return true;
	}

	/** User who sent the order for approval. Without an approval, the user who saved it last. */
	private static function owner($type, $order_no)
	{
		$changed_by = 0;
		$result = db_query('SELECT submitted_by, draft_data FROM '.TB_PREF.'approval_drafts WHERE trans_type='.(int)$type.' AND approved_trans_no='.(int)$order_no
			.' AND status='.APPROVAL_STATUS_APPROVED.' ORDER BY id', 'could not read the approvals of the order');
		while ($draft = db_fetch_assoc($result)) {
			if (strpos($draft['draft_data'], self::PART) === false || !self::isChange(get_approval_workflow_service()->decodeStoredDraftData($draft['draft_data'])))
				return $draft['submitted_by'];
			$changed_by = $draft['submitted_by'];
		}
		$audit = $changed_by ? false : get_audit_trail_last($type, $order_no);
		return $audit ? $audit['user'] : $changed_by;
	}

	/**
	 * Refuse a change that skips its approval, or that would pass one that waits. The writers of both orders ask this.
	 *
	 * @param object $cart Order with its changes
	 * @return bool True after telling the user why
	 */
	public static function isRefused($cart)
	{
		require_once __DIR__.'/../../includes/approval/approval_workflow.inc';
		$type = (int)$cart->trans_type;
		if (!isset(self::ORDERS[$type]) || self::isPosting($type, self::number($cart)) || !\ApprovalWorkflow::isRegistered($type))
			return false;
		if (self::isWaiting($cart))
			return true;
		if (!self::approvalIsRequired($cart) || !self::difference($cart))
			return false;
		display_error(_('A change of quantity, price, supplier or customer needs an approval. Nothing was saved. Change the order on its own page.'));
		return true;
	}

	/**
	 * Whether a change of this order waits already. No other change can pass it.
	 *
	 * @param object $cart Order with its changes
	 * @return bool True after telling the user which request waits
	 */
	public static function isWaiting($cart)
	{
		$draft_id = self::waiting((int)$cart->trans_type, self::number($cart));
		if ($draft_id)
			display_error(sprintf(_('A change of this order already waits for approval as draft #%d. Decide about it or withdraw it first.'), $draft_id));
		return $draft_id > 0;
	}

	/**
	 * Send the change of an order for approval when it needs one. The page ends when it waits.
	 *
	 * @param object $cart Order with its changes
	 * @param array $context More of the approval request, for example the session name of the form
	 * @return array|false Result of the submission, or false when the change can be saved at once
	 */
	public static function send($cart, array $context = array())
	{
		$type = (int)$cart->trans_type;
		if (!self::approvalIsRequired($cart) || self::waiting($type, self::number($cart)) || !($difference = self::difference($cart)))
			return false;
		if (self::isForeign($cart))
			return array('status' => 'refused', 'trans_no' => 0);
		$purchase = $type === ST_PURCHORDER;
		$data = $purchase ? collect_purchase_order_data($cart) : collect_sales_cart_data($cart);
		$data[self::PART] = array('order' => self::number($cart), 'state' => self::state($type, self::number($cart))) + $difference;
		if ($purchase) {
			$data[self::PART]['precision'] = user_price_dec();
			if ($cart->tax_included) {
				// Preserve included tax at submission, even if rates change before review.
				$tax = 0;
				if ($cart->tax_group_array)
					foreach ($cart->get_taxes() as $item)
						$tax += round($item['Value'], user_price_dec());
				$data[self::PART]['included_tax'] = $tax;
			}
		}
		return approval_check_before_save($type, $data, self::amount($cart), $context + array(
			'summary' => $purchase ? sprintf(_('Change of Purchase Order %d from %s'), self::number($cart), $cart->supplier_name)
				: sprintf(_('Change of Sales Order %d to %s'), self::number($cart), $cart->customer_name),
			'date' => $purchase ? $cart->orig_order_date : $cart->document_date,
			'currency' => $purchase ? $cart->curr_code : $cart->customer_currency,
			'person_type' => $purchase ? PT_SUPPLIER : PT_CUSTOMER,
			'person_id' => $purchase ? $cart->supplier_id : $cart->customer_id,
			'loc_code' => $cart->Location,
			self::PART => self::number($cart),
		));
	}

	/**
	 * Number and reference of the request. The order has both already, so no new number is used.
	 *
	 * @param int $type Order type
	 * @param int $order_no Order
	 * @return array|false False when the order is gone or another change of it waits
	 */
	public static function numbering($type, $order_no)
	{
		$order = self::ORDERS[(int)$type] ?? null;
		if (!$order || empty($GLOBALS['transaction_level']))
			return false;
		$row = db_fetch_assoc(db_query('SELECT reference FROM '.TB_PREF.$order[0].' WHERE order_no='.(int)$order_no.$order[4].' FOR UPDATE', 'could not lock the order'));
		return $row && !self::waiting($type, $order_no) ? array('trans_no' => (int)$order_no, 'reference' => $row['reference']) : false;
	}

	/** Whether the signed-in user can send or decide about the change. Everybody who takes part can stop it. */
	public static function isAllowed($type, $action)
	{
		return in_array($action, array('reject', 'cancel'), true) || $_SESSION['wa_current_user']->can_access(self::ORDERS[(int)$type][2]);
	}

	/**
	 * Save an approved change. The caller loads the writers of the order.
	 *
	 * @param int $type Order type
	 * @param array $data Saved order with its changes
	 * @return int|false Order number, or false after telling the approver why
	 */
	public static function post($type, array $data)
	{
		if (!self::isAllowed($type, 'approve'))
			return false;
		$purchase = (int)$type === ST_PURCHORDER;
		$order_no = (int)$data[self::PART]['order'];
		if (self::state($type, $order_no) !== $data[self::PART]['state'])
			return WaitingDocument::refuse(_('The order was changed, delivered, received or cancelled in the meantime. Reject the request, so that the change can be entered again.'));
		$cart = $purchase ? self::purchaseOrder($order_no, $data) : restore_sales_cart_from_data($data);
		if (!$purchase)
			$cart->so_type = $data['so_type'];
		self::$posting = $type.'/'.$order_no;
		try {
			$posted = $purchase ? update_po($cart) : $cart->write(1);
		} finally {
			self::$posting = '';
		}
		return (int)$posted === $order_no ? $order_no : WaitingDocument::refuse(_('The change of the order could not be saved. Reject the request, so that the change can be entered again.'));
	}

	/** The purchase order as it is stored, with the saved changes. */
	private static function purchaseOrder($order_no, array $data)
	{
		$cart = new \purch_order();
		read_po($order_no, $cart);
		foreach (array('supp_ref', 'delivery_address', 'Comments', 'Location', 'orig_order_date', 'prep_amount', 'tax_included', 'agreement_id', 'requisition_id', 'rfq_id',
			'dimension', 'dimension2', 'classification_intents') as $field)
			if (array_key_exists($field, $data))
				$cart->$field = $data[$field];
		$stored = array();
		foreach ($cart->line_items as $line)
			$stored[(int)$line->po_detail_rec] = $line;
		$cart->line_items = array();
		foreach ($data['line_items'] as $saved) {
			$line = $stored[(int)$saved['po_detail_rec']] ?? new \po_line_details(0, $saved['stock_id'], $saved['item_description'], 0, 0, '', '', 0, 0);
			$line->line_no = count($cart->line_items);
			foreach (array('item_description', 'quantity', 'price', 'req_del_date', 'classification_intents') as $field)
				if (array_key_exists($field, $saved))
					$line->$field = $saved[$field];
			$cart->line_items[] = $line;
		}
		$cart->lines_on_order = count($cart->line_items);
		return $cart;
	}

	/**
	 * What changes, for the approver.
	 *
	 * @param array $data Saved order with its changes
	 * @return string HTML
	 */
	public static function view(array $data)
	{
		$part = $data[self::PART];
		$pair = function ($values, callable $format) {
			list($before, $after) = array_map(function ($value) use ($format) { return $value === null ? '' : $format($value); }, $values);
			return '<td align="right">'.$before.'</td><td align="right">'.($before === $after ? $after : '<b>'.$after.'</b>').'</td>';
		};
		$html = '<h3>'.sprintf(_('Change of order %d'), $part['order']).'</h3>';
		if ($part['party'][0] !== $part['party'][1])
			$html .= '<p>'.sprintf(_('From %s to %s'), WaitingDocument::text($part['party'][0]), '<b>'.WaitingDocument::text($part['party'][1]).'</b>').'</p>';
		$html .= '<table class="tablestyle" width="100%"><tr><th>'.implode('</th><th>', array(_('Item Code'), _('Description'), _('Quantity before'), _('Quantity after'),
			_('Price before'), _('Price after'), _('Discount before'), _('Discount after'))).'</th></tr>';
		foreach ($part['lines'] as $line)
			$html .= '<tr><td>'.WaitingDocument::text($line['item']).'</td><td>'.WaitingDocument::text($line['description']).'</td>'
				.$pair($line['quantity'], function ($quantity) use ($line) { return number_format2($quantity, get_qty_dec($line['item'])); })
				.$pair($line['price'], function ($price) { $decimals = user_price_dec(); return price_decimal_format($price, $decimals); }).$pair($line['discount'], function ($discount) { return percent_format($discount * 100).'%'; }).'</tr>';
		$html .= '<tr><td colspan="4"><b>'._('Total').'</b></td>'.$pair($part['total'], 'price_format').'<td colspan="2"></td></tr></table>';
		return $html.'<h3>'._('The order after the change').'</h3>';
	}

	/** Pending request that changes this order, or 0. */
	private static function waiting($type, $order_no)
	{
		$result = db_query('SELECT id, draft_data FROM '.TB_PREF.'approval_drafts WHERE trans_type='.(int)$type.' AND reserved_trans_no='.(int)$order_no
			.' AND status='.APPROVAL_STATUS_PENDING, 'could not read the waiting changes');
		while ($draft = db_fetch_assoc($result))
			if (self::isChange(get_approval_workflow_service()->decodeStoredDraftData($draft['draft_data'])))
				return (int)$draft['id'];
		return 0;
	}

	/** Whether an active rule asks for an approval of this order. */
	private static function approvalIsRequired($cart)
	{
		return isset(self::ORDERS[(int)$cart->trans_type]) && self::number($cart) > 0
			&& get_approval_workflow_service()->isApprovalRequired((int)$cart->trans_type, self::amount($cart));
	}

	/** Amount that the approval rule compares, as for a new order. */
	private static function amount($cart)
	{
		return (int)$cart->trans_type === ST_PURCHORDER ? $cart->get_trans_total() : $cart->get_items_total();
	}

	/**
	 * Quantity, price, discount, total, supplier or customer that differ from the stored order.
	 *
	 * @param object $cart Order with its changes
	 * @return array|null Changed lines, party and total, each before and after. Null when none of them changes
	 */
	private static function difference($cart)
	{
		$purchase = (int)$cart->trans_type === ST_PURCHORDER;
		if ($purchase) {
			$stored = new \purch_order();
			read_po(self::number($cart), $stored);
		} else
			$stored = new \Cart(ST_SALESORDER, array(self::number($cart)));
		$party = self::ORDERS[(int)$cart->trans_type][3];
		$name = $purchase ? 'supplier_name' : 'customer_name';
		$before = self::lines($stored, $purchase);
		$after = self::lines($cart, $purchase);
		$lines = array();
		foreach ($before + $after as $id => $line) {
			$pair = array($before[$id] ?? null, $after[$id] ?? null);
			if ($pair[0] && $pair[1] && array_slice($pair[0], 2) === array_slice($pair[1], 2) && $pair[0]['item'] === $pair[1]['item'])
				continue;
			$changed = array('item' => $line['item'], 'description' => ($pair[1] ?: $line)['description']);
			foreach (array('quantity', 'price', 'discount') as $field)
				$changed[$field] = array($pair[0][$field] ?? null, $pair[1][$field] ?? null);
			$lines[] = $changed;
		}
		$total = array(round($stored->get_trans_total(), 4), $cart->line_items ? round($cart->get_trans_total(), 4) : 0.0);
		if (!$lines && (string)$stored->$party === (string)$cart->$party && $total[0] == $total[1])
			return null;
		return array('lines' => $lines, 'party' => array((string)$stored->$name, (string)$cart->$name), 'total' => $total);
	}

	/** Lines by their stored number, new lines after them. */
	private static function lines($cart, $purchase)
	{
		$lines = array();
		foreach ($cart->line_items as $line) {
			$id = (int)($purchase ? $line->po_detail_rec : $line->id);
			$lines[$id ? $id : 'new'.count($lines)] = array('item' => html_entity_decode($line->stock_id, ENT_QUOTES, 'UTF-8'), 'description' => (string)$line->item_description,
				'quantity' => round($line->quantity, 6), 'price' => round($line->price, 6), 'discount' => $purchase ? null : round($line->discount_percent, 6));
		}
		return $lines;
	}

	/** Fingerprint of the stored order, to notice that it changed while the request waited. */
	private static function state($type, $order_no)
	{
		$order = self::ORDERS[(int)$type];
		$rows = array();
		foreach (array($order[0], $order[1]) as $table) {
			$result = db_query('SELECT * FROM '.TB_PREF.$table.' WHERE order_no='.(int)$order_no.$order[4].(empty($GLOBALS['transaction_level']) ? '' : ' FOR UPDATE'), 'could not read the order');
			while ($row = db_fetch_assoc($result)) {
				unset($row['alloc']); // A payment does not change the order.
				$rows[] = array_map('strval', $row);
			}
		}
		return hash('sha256', serialize($rows));
	}

	/** Number of the open order, 0 for a new one. */
	private static function number($cart)
	{
		return (int)((int)$cart->trans_type === ST_PURCHORDER ? $cart->order_no : (is_array($cart->trans_no) ? key($cart->trans_no) : $cart->trans_no));
	}

	/** Whether the approved change of this order is posted now. */
	private static function isPosting($type, $order_no)
	{
		return self::$posting === $type.'/'.$order_no;
	}
}
