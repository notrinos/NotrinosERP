<?php
namespace Notrinos\Purchasing;

/**
 * Sales order lines that a supplier delivers directly to the customer.
 *
 * A line has one drop-ship purchase order. When purchase orders need approval, the draft names the line, and the
 * order and its link are written together once the draft is approved.
 */
final class DropShipOrders
{
	/**
	 * Open sales order lines of drop-ship items that have no drop-ship purchase order, earliest delivery first.
	 *
	 * @param int|null $line_id Only this line
	 * @return array Rows with so_line_id, order_no, stk_code, description, outstanding_qty, delivery_date, customer_name
	 *               and draft_id, the purchase order draft that waits for approval or 0
	 */
	public static function openLines($line_id = null)
	{
		$drafts = self::pendingDrafts();
		$rows = array();
		$result = db_query("SELECT d.id AS so_line_id, d.order_no, d.stk_code, d.description, d.quantity-d.qty_sent AS outstanding_qty,
				o.delivery_date, c.name AS customer_name
			FROM ".TB_PREF."sales_order_details d
			JOIN ".TB_PREF."sales_orders o ON o.order_no=d.order_no AND o.trans_type=d.trans_type
			JOIN ".TB_PREF."debtors_master c ON c.debtor_no=o.debtor_no
			JOIN ".TB_PREF."stock_master i ON i.stock_id=d.stk_code
			WHERE d.trans_type=".ST_SALESORDER." AND d.quantity>d.qty_sent AND d.drop_ship=0 AND i.drop_ship_eligible=1"
			.($line_id === null ? '' : ' AND d.id='.(int)$line_id)."
			ORDER BY o.delivery_date, d.order_no, d.id", 'could not get the open drop-ship lines');
		while ($row = db_fetch_assoc($result)) {
			$row['draft_id'] = $drafts[(int)$row['so_line_id']] ?? 0;
			$rows[] = $row;
		}
		return $rows;
	}

	/**
	 * Purchase order drafts that wait for approval, by the sales order line they are for.
	 *
	 * @return array Sales order line ID => draft ID
	 */
	private static function pendingDrafts()
	{
		$json = approval_draft_current_json_sql();
		$drafts = array();
		$result = db_query('SELECT id, line_id FROM (SELECT id, CASE WHEN JSON_VALID('.$json.') THEN JSON_EXTRACT('.$json
			.", '$.drop_ship_line.so_line_id') END AS line_id FROM ".TB_PREF.'approval_drafts WHERE trans_type='.ST_PURCHORDER
			.' AND status=0) pending WHERE line_id IS NOT NULL', 'could not get the pending drop-ship orders');
		while ($row = db_fetch_assoc($result))
			$drafts[(int)$row['line_id']] = (int)$row['id'];
		return $drafts;
	}

	/**
	 * Lock a sales order line and check that it can still be ordered from the supplier.
	 *
	 * @param array $line so_no, so_line_id, stock_id and quantity
	 * @param bool $ignore_draft The line's own draft is being approved
	 * @return array Result of validate_drop_ship_po_request()
	 */
	public static function lockAndValidate($line, $ignore_draft = false)
	{
		// Two users can ask for the same line. The second one waits here and then sees the first order.
		db_query('SELECT id FROM '.TB_PREF.'sales_order_details WHERE id='.(int)$line['so_line_id'].' FOR UPDATE',
			'could not lock the sales order line');
		$result = validate_drop_ship_po_request($line['so_no'], $line['so_line_id'], $line['stock_id'], $line['quantity']);
		$drafts = $result['success'] && !$ignore_draft ? self::pendingDrafts() : array();
		if (isset($drafts[(int)$line['so_line_id']])) {
			$result['success'] = false;
			$result['message'] = sprintf(_('A purchase order for this line already waits for approval as draft #%d.'), $drafts[(int)$line['so_line_id']]);
		}
		return $result;
	}

	/**
	 * Link a new purchase order and its sales order line to each other.
	 *
	 * @param array $line so_no and so_line_id
	 * @param int $supplier_id Supplier of the purchase order
	 * @param int $po_no Purchase order number
	 * @return void
	 */
	public static function link($line, $supplier_id, $po_no)
	{
		mark_po_as_drop_ship($po_no, $line['so_no']);
		mark_so_line_drop_ship($line['so_line_id'], $supplier_id, $po_no);
	}

	/**
	 * Create the purchase order of an approved draft and link it. The line is checked again, because it can have
	 * changed while the draft waited. Runs inside the approval transaction.
	 *
	 * @param array $data Approved draft data
	 * @param object|false $order Purchase order restored from the draft
	 * @return int|false Purchase order number, or false when the line can no longer be ordered
	 */
	public static function postApproved($data, $order)
	{
		global $path_to_root;
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_crossdock_db.inc';
		$line = $data['drop_ship_line'];
		if (!is_array($line) || !isset($line['so_no'], $line['so_line_id'], $line['stock_id'], $line['quantity']))
			return false;
		$checked = self::lockAndValidate($line, true);
		if (!$checked['success']) {
			display_error($checked['message']);
			return false;
		}
		if ($order === false || count($order->line_items) !== 1 || $order->line_items[0]->stock_id !== $line['stock_id']
			|| (float)$order->line_items[0]->quantity !== (float)$line['quantity'])
			return false;
		$po_no = add_po($order, 0, true);
		if (!$po_no)
			return false;
		self::link($line, $order->supplier_id, $po_no);
		return $po_no;
	}
}
