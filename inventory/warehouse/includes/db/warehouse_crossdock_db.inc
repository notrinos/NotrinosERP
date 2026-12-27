<?php
/**********************************************************************
	Copyright (C) NotrinosERP.
	Released under the terms of the GNU General Public License, GPL,
	as published by the Free Software Foundation, either version 3
	of the License, or (at your option) any later version.
	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
	See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/
require_once __DIR__ . '/warehouse_config_tracking_db.inc';

/**
 * Cross-Docking & Drop-Shipping Database Functions.
 *
 * Cross-dock: receipt items matched against pending outbound demand are
 * routed directly from receiving dock to shipping dock, bypassing putaway.
 *
 * Drop-ship: PO is created with the customer's delivery address; goods
 * go from supplier to customer with no warehouse stock movement.
 *
 * @package NotrinosERP
 * @subpackage Inventory/Warehouse
 */

// =====================================================================
// CROSS-DOCK: Candidate Detection
// =====================================================================

/**
 * Find pending sales order lines that match a received item and location.
 *
 * A "cross-dock candidate" is a pending SO line where:
 *   - item is cross_dock_eligible
 *   - warehouse location has cross_dock_enabled
 *   - SO line has outstanding qty (quantity - qty_sent > 0)
 *   - SO is not on hold / completed
 *
 * @param string $stock_id  Item code
 * @param string $loc_code  Warehouse location code
 * @param float  $available_qty  Received qty available for cross-dock
 * @return array Array of candidate rows (order_no, stk_code, description,
 *               outstanding_qty, delivery_date, debtor_no, name, deliver_to)
 */
function get_cross_dock_candidates($stock_id, $loc_code, $available_qty = 0)
{
	$sql = "SELECT sod.id AS so_line_id, sod.order_no, sod.stk_code,
			sod.description, (sod.quantity - sod.qty_sent) AS outstanding_qty,
			so.delivery_date, so.debtor_no, d.name AS customer_name,
			so.deliver_to, so.delivery_address, so.from_stk_loc,
			sod.drop_ship, sod.drop_ship_supplier_id
		FROM " . TB_PREF . "sales_order_details sod
		INNER JOIN " . TB_PREF . "sales_orders so ON sod.order_no = so.order_no
			AND sod.trans_type = so.trans_type
			AND so.trans_type = " . ST_SALESORDER . "
		INNER JOIN " . TB_PREF . "debtors_master d ON so.debtor_no = d.debtor_no
		INNER JOIN " . TB_PREF . "stock_master sm ON sod.stk_code = sm.stock_id
		WHERE sod.stk_code = " . db_escape($stock_id) . "
			AND sod.trans_type = " . ST_SALESORDER . "
			AND so.from_stk_loc = " . db_escape($loc_code) . "
			AND (sod.quantity - sod.qty_sent) > 0
			AND sm.cross_dock_eligible = 1
			AND sod.drop_ship = 0
		ORDER BY so.delivery_date ASC, sod.order_no ASC";

	return db_query($sql, 'could not get cross-dock candidates');
}

/**
 * Check if a location has cross-docking enabled.
 *
 * @param string $loc_code Location code
 * @return bool
 */
function is_cross_dock_enabled($loc_code)
{
	$sql = "SELECT cross_dock_enabled FROM " . TB_PREF . "locations
		WHERE loc_code = " . db_escape($loc_code);
	$result = db_query($sql, 'could not check cross-dock status');
	$row = db_fetch($result);
	return $row && $row['cross_dock_enabled'];
}

/**
 * Check if an item is eligible for cross-docking.
 *
 * @param string $stock_id Item code
 * @return bool
 */
function is_item_cross_dock_eligible($stock_id)
{
	$sql = "SELECT cross_dock_eligible FROM " . TB_PREF . "stock_master
		WHERE stock_id = " . db_escape($stock_id);
	$result = db_query($sql, 'could not check item cross-dock eligibility');
	$row = db_fetch($result);
	return $row && $row['cross_dock_eligible'];
}

/**
 * Allocate received qty to cross-dock candidates (FIFO by delivery date).
 *
 * Returns an array of allocations, each containing the SO line info
 * and the allocated quantity.
 *
 * @param string $stock_id      Item code
 * @param string $loc_code      Location code
 * @param float  $received_qty  Total received quantity available
 * @return array Allocations [{so_line_id, order_no, qty_allocated, customer_name, deliver_to, delivery_address}]
 */
function allocate_cross_dock_qty($stock_id, $loc_code, $received_qty)
{
	$allocations = array();
	$remaining = $received_qty;

	$candidates = get_cross_dock_candidates($stock_id, $loc_code, $received_qty);
	while ($row = db_fetch($candidates)) {
		if ($remaining <= 0) break;
		$alloc_qty = min($remaining, (float)$row['outstanding_qty']);
		$allocations[] = array(
			'so_line_id'       => (int)$row['so_line_id'],
			'order_no'         => (int)$row['order_no'],
			'qty_allocated'    => $alloc_qty,
			'outstanding_qty'  => (float)$row['outstanding_qty'],
			'customer_name'    => $row['customer_name'],
			'deliver_to'       => $row['deliver_to'],
			'delivery_address' => $row['delivery_address'],
			'delivery_date'    => $row['delivery_date'],
			'debtor_no'        => (int)$row['debtor_no'],
		);
		$remaining -= $alloc_qty;
	}

	return $allocations;
}

/**
 * Validate whether a resolved cross-dock route is safe for bypass flow.
 *
 * @param array $route Resolved route row.
 * @return bool
 */
function is_valid_crossdock_route($route)
{
	if (!$route || !function_exists('get_route_rules'))
		return false;

	$rules = get_route_rules($route['route_id'], true);
	$rule_count = 0;
	$has_receipt = false;
	$has_ship = false;

	while ($rule = db_fetch($rules)) {
		$rule_count++;
		if ($rule['operation_type'] === 'receipt')
			$has_receipt = true;
		elseif ($rule['operation_type'] === 'ship')
			$has_ship = true;
		else
			return false;
	}

	return $rule_count > 0 && $has_receipt && $has_ship;
}

// =====================================================================
// CROSS-DOCK: Operation Creation
// =====================================================================

/**
 * Create a cross-dock WMS operation chain (receipt → ship) for allocated items.
 *
 * Uses the 'crossdock' route template if available, or creates receipt+ship
 * operations directly.
 *
 * @param int    $grn_no       GRN number
 * @param string $loc_code     Warehouse location code
 * @param array  $allocations  From allocate_cross_dock_qty()
 * @param array  $item_info    Item detail: [stock_id, std_cost, serial_ids, batch_id]
 * @return array Result with 'success', 'operations', 'message'
 */
function create_cross_dock_operations($grn_no, $loc_code, $allocations, $item_info)
{
	$result = array('success' => false, 'operations' => array(), 'message' => '');
	if (empty($allocations)) {
		$result['message'] = _('No allocations for cross-dock.');
		return $result;
	}

	if (!isset($item_info['stock_id']) || !is_scalar($item_info['stock_id'])) {
		$result['message'] = _('Invalid cross-dock item payload.');
		return $result;
	}

	$stock_id = trim((string)$item_info['stock_id']);
	if ($stock_id === '') {
		$result['message'] = _('Cross-dock item code is required.');
		return $result;
	}

	$std_cost = isset($item_info['std_cost']) ? $item_info['std_cost'] : 0;
	$serial_ids = isset($item_info['serial_ids']) ? $item_info['serial_ids'] : array();
	$batch_id = isset($item_info['batch_id']) ? $item_info['batch_id'] : null;
	$total_qty = 0;
	foreach ($allocations as $a) {
		$qty = isset($a['qty_allocated']) && is_numeric($a['qty_allocated']) ? (float)$a['qty_allocated'] : 0;
		if ($qty > 0)
			$total_qty += $qty;
	}
	if ($total_qty <= 0) {
		$result['message'] = _('Cross-dock allocation quantity must be greater than zero.');
		return $result;
	}

	// Try route-based creation
	if (function_exists('resolve_route')) {
		$route = resolve_route($loc_code, 'crossdock');
		if ($route && is_valid_crossdock_route($route)) {
			$items = array(array(
				'stock_id'   => $stock_id,
				'qty'        => $total_qty,
				'std_cost'   => $std_cost,
				'serial_ids' => $serial_ids,
				'batch_id'   => $batch_id,
			));
			return create_operations_from_route($route, ST_SUPPRECEIVE, $grn_no, $items, $loc_code);
		}
	}

	// Fallback: manual receipt → ship operations
	$now = date('Y-m-d H:i:s');
	$dock_zone_id = find_zone_by_type($loc_code, 'dock');
	$staging_zone_id = find_zone_by_type($loc_code, 'staging');
	$ship_to = $dock_zone_id ? $dock_zone_id : $staging_zone_id;

	// Receipt operation
	$receipt_op = add_wh_operation(
		'receipt',
		'ready',
		ST_SUPPRECEIVE,
		$grn_no,
		null,
		null,       // from external
		$ship_to,   // direct to dock/staging for cross-dock
		$now,
		null,
		8,          // higher priority for cross-dock
		null,
		sprintf(_('Cross-dock receipt for GRN #%d'), $grn_no)
	);

	// Ship operation — linked to receipt
	$ship_op = add_wh_operation(
		'ship',
		'draft',
		ST_SUPPRECEIVE,
		$grn_no,
		$receipt_op,
		$ship_to,
		null, // out
		$now,
		null,
		8,
		null,
		sprintf(_('Cross-dock ship for GRN #%d'), $grn_no)
	);

	if (!$receipt_op || !$ship_op) {
		$result['message'] = _('Unable to create cross-dock receipt/ship operations.');
		return $result;
	}

	link_wh_operations($receipt_op, $ship_op);

	// Add operation lines for each allocation
	foreach ($allocations as $alloc) {
		$qty = isset($alloc['qty_allocated']) && is_numeric($alloc['qty_allocated']) ? (float)$alloc['qty_allocated'] : 0;
		if ($qty <= 0)
			continue;

		// Receipt line
		add_wh_operation_line($receipt_op, $stock_id, $qty, 0,
			null, $ship_to, $batch_id, null, null, $std_cost);

		// Ship line
		add_wh_operation_line($ship_op, $stock_id, $qty, 0,
			$ship_to, null, $batch_id, null, null, $std_cost);
	}

	// Auto-complete receipt (goods arrived)
	complete_wh_operation($receipt_op);

	$result['success'] = true;
	$result['operations'] = array($receipt_op, $ship_op);
	$result['message'] = sprintf(_('Cross-dock operations created for GRN #%d (%d allocation(s)).'),
		$grn_no, count($allocations));
	return $result;
}

/**
 * Link a PO line to a SO line for cross-dock tracking.
 *
 * @param int $po_detail_id  PO detail row id
 * @param int $so_no         Sales order number
 * @param int $so_line_id    Sales order detail line id
 */
function link_po_line_to_crossdock_so($po_detail_id, $so_no, $so_line_id)
{
	$sql = "UPDATE " . TB_PREF . "purch_order_details
		SET cross_dock_so_no = " . (int)$so_no . ",
			cross_dock_so_line = " . (int)$so_line_id . "
		WHERE po_detail_item = " . (int)$po_detail_id;
	require_once dirname(dirname(dirname(dirname(__DIR__)))).'/purchasing/includes/db/purchase_document_tracking_db.inc';
	// Cross-dock linkage is native state; the PO line's retained metadata must survive.
	purchase_document_dimension_guard(array('purch_order_details'=>array($po_detail_id)), function() use ($sql) {
		return db_query($sql, 'could not link PO line to cross-dock SO');
	});
}

// =====================================================================
// DROP-SHIP: Functions
// =====================================================================

/**
 * Check if an item is eligible for drop-shipping.
 *
 * @param string $stock_id Item code
 * @return bool
 */
function is_item_drop_ship_eligible($stock_id)
{
	$sql = "SELECT drop_ship_eligible FROM " . TB_PREF . "stock_master
		WHERE stock_id = " . db_escape($stock_id);
	$result = db_query($sql, 'could not check drop-ship eligibility');
	$row = db_fetch($result);
	return $row && $row['drop_ship_eligible'];
}

/**
 * Get the preferred supplier for drop-shipping an item.
 *
 * Returns the default supplier from purchasing_data (ordering priority).
 *
 * @param string $stock_id Item code
 * @return array|false Supplier row (supplier_id, supp_name, price, etc.) or false
 */
function get_drop_ship_supplier($stock_id)
{
	$sql = "SELECT pd.supplier_id, s.supp_name, pd.price, pd.suppliers_uom,
			pd.conversion_factor, pd.supplier_description
		FROM " . TB_PREF . "purch_data pd
		INNER JOIN " . TB_PREF . "suppliers s ON pd.supplier_id = s.supplier_id
		WHERE pd.stock_id = " . db_escape($stock_id) . "
		ORDER BY pd.supplier_id ASC LIMIT 1";
	$result = db_query($sql, 'could not get drop-ship supplier');
	$row = db_fetch($result);
	return $row ? $row : false;
}

/**
 * Load purchase-order dependencies required by drop-ship PO creation.
 *
 * @return void
 */
function load_drop_ship_purchase_dependencies()
{
	global $path_to_root;

	if (!isset($path_to_root) || $path_to_root === '')
		$path_to_root = dirname(__FILE__) . '/../../../..';

	include_once($path_to_root . '/purchasing/includes/po_class.inc');
	include_once($path_to_root . '/purchasing/includes/purchasing_db.inc');
	include_once($path_to_root . '/purchasing/includes/db/suppliers_db.inc');
	include_once($path_to_root . '/purchasing/includes/db/po_db.inc');
	include_once($path_to_root . '/inventory/includes/db/items_purchases_db.inc');
}

/**
 * Return a sales order line only when the order, line, and optional item match.
 *
 * @param int         $so_no      Sales order number
 * @param int         $so_line_id Sales order detail id
 * @param string|null $stock_id   Optional item code guard
 * @return array|false Matching line row or false
 */
function get_drop_ship_sales_order_line($so_no, $so_line_id, $stock_id = null)
{
	$sql = "SELECT sod.id, sod.order_no, sod.trans_type, sod.stk_code,
			sod.description, sod.quantity, sod.qty_sent, sod.drop_ship,
			sod.drop_ship_supplier_id, sod.drop_ship_po_no,
			(sod.quantity - sod.qty_sent) AS outstanding_qty,
			so.delivery_address, so.deliver_to, so.from_stk_loc,
			so.debtor_no, sm.drop_ship_eligible
		FROM " . TB_PREF . "sales_order_details sod
		INNER JOIN " . TB_PREF . "sales_orders so ON sod.order_no = so.order_no
			AND sod.trans_type = so.trans_type
			AND so.trans_type = " . ST_SALESORDER . "
		INNER JOIN " . TB_PREF . "stock_master sm ON sod.stk_code = sm.stock_id
		WHERE sod.id = " . (int)$so_line_id . "
			AND sod.order_no = " . (int)$so_no . "
			AND sod.trans_type = " . ST_SALESORDER;

	if ($stock_id !== null)
		$sql .= " AND sod.stk_code = " . db_escape($stock_id);

	$sql .= " LIMIT 1";
	$result = db_query($sql, 'could not get drop-ship sales order line');
	$row = db_fetch($result);
	return $row ? $row : false;
}

/**
 * Validate and normalize a drop-ship PO request.
 *
 * @param int    $so_no       Sales order number
 * @param int    $so_line_id  Sales order detail id
 * @param string $stock_id    Item code
 * @param float  $qty         Requested drop-ship quantity
 * @param int    $supplier_id Supplier id, or zero to auto-select
 * @return array Result with success, message, line, qty, and supplier_id keys
 */
function validate_drop_ship_po_request($so_no, $so_line_id, $stock_id, $qty, $supplier_id = 0)
{
	$result = array(
		'success' => false,
		'message' => '',
		'line' => false,
		'qty' => 0,
		'supplier_id' => (int)$supplier_id,
	);

	$stock_id = trim((string)$stock_id);
	$qty = is_numeric($qty) ? (float)$qty : 0;

	if ((int)$so_no <= 0 || (int)$so_line_id <= 0) {
		$result['message'] = _('Invalid sales order reference.');
		return $result;
	}
	if ($stock_id === '') {
		$result['message'] = _('No item specified.');
		return $result;
	}
	if (!is_finite($qty) || $qty <= 0) {
		$result['message'] = _('Quantity must be greater than zero.');
		return $result;
	}

	$line = get_drop_ship_sales_order_line($so_no, $so_line_id, $stock_id);
	if (!$line) {
		$result['message'] = _('The sales order line does not match the supplied order and item.');
		return $result;
	}
	if ((int)$line['drop_ship']) {
		$result['message'] = _('This sales order line is already linked to a drop-ship purchase order.');
		return $result;
	}
	if (!(int)$line['drop_ship_eligible']) {
		$result['message'] = sprintf(_('Item %s is not eligible for drop-shipping.'), $stock_id);
		return $result;
	}

	$outstanding_qty = (float)$line['outstanding_qty'];
	if ($outstanding_qty <= 0) {
		$result['message'] = _('This sales order line has no outstanding quantity to drop-ship.');
		return $result;
	}
	if ($qty > $outstanding_qty) {
		$result['message'] = sprintf(_('Drop-ship quantity cannot exceed the outstanding quantity of %s.'), number_format2($outstanding_qty, user_qty_dec()));
		return $result;
	}

	$result['success'] = true;
	$result['line'] = $line;
	$result['qty'] = $qty;
	return $result;
}

/**
 * Mark a SO line as drop-ship and record the supplier/PO reference.
 *
 * @param int $so_line_id     Sales order detail id
 * @param int $supplier_id    Supplier used for drop-ship
 * @param int $po_no          Purchase order number created
 */
function mark_so_line_drop_ship($so_line_id, $supplier_id, $po_no)
{
	$sql = "UPDATE " . TB_PREF . "sales_order_details
		SET drop_ship = 1,
			drop_ship_supplier_id = " . (int)$supplier_id . ",
			drop_ship_po_no = " . (int)$po_no . "
		WHERE id = " . (int)$so_line_id;
	db_query($sql, 'could not mark SO line as drop-ship');
}

/**
 * Mark a PO as a drop-ship purchase order tied to a sales order.
 *
 * @param int $po_no   Purchase order number
 * @param int $so_no   Sales order number
 */
function mark_po_as_drop_ship($po_no, $so_no)
{
	$sql = "UPDATE " . TB_PREF . "purch_orders
		SET drop_ship = 1,
			drop_ship_so_no = " . (int)$so_no . "
		WHERE order_no = " . (int)$po_no;
	require_once dirname(dirname(dirname(dirname(__DIR__)))).'/purchasing/includes/db/purchase_document_tracking_db.inc';
	// Drop-ship marking is native state; the PO header's retained metadata must survive.
	purchase_document_dimension_guard(array('purch_orders'=>array($po_no)), function() use ($sql) {
		return db_query($sql, 'could not mark PO as drop-ship');
	});
}

/**
 * Create a drop-ship purchase order for a sales order line, or send it for approval when purchase orders need it.
 *
 * Creates a PO with the customer's delivery address. The item goes
 * directly from the supplier to the customer — no warehouse stock moves.
 *
 * @param int    $so_no        Sales order number
 * @param int    $so_line_id   Sales order detail row id
 * @param string $stock_id     Item code
 * @param float  $qty          Quantity
 * @param int    $supplier_id  Supplier id (if null, uses default supplier)
 * @param string $delivery_address Customer delivery address
 * @param string $deliver_to       Customer company name
 * @param string $loc_code         Warehouse location code (for reference)
 * @return array Result with 'success', 'po_no' (0 while the order waits for approval), 'message'
 */
function create_drop_ship_po($so_no, $so_line_id, $stock_id, $qty, $supplier_id = null,
	$delivery_address = '', $deliver_to = '', $loc_code = '')
{
	$result = array('success' => false, 'po_no' => 0, 'message' => '');
	load_drop_ship_purchase_dependencies();

	if (!$_SESSION['wa_current_user']->can_access('SA_PURCHASEORDER')) {
		$result['message'] = _('You need the access right for purchase orders to create a drop-ship order.');
		return $result;
	}
	$source = array('so_no' => (int)$so_no, 'so_line_id' => (int)$so_line_id, 'stock_id' => (string)$stock_id, 'quantity' => (float)$qty);
	if (!begin_transaction())
		return $result;
	$validation = \Notrinos\Purchasing\DropShipOrders::lockAndValidate($source);
	if (!$validation['success']) {
		cancel_transaction();
		$result['message'] = $validation['message'];
		return $result;
	}

	$line = $validation['line'];
	$qty = $validation['qty'];
	if ($delivery_address === '')
		$delivery_address = $line['delivery_address'];
	if ($deliver_to === '')
		$deliver_to = $line['deliver_to'];
	if ($loc_code === '')
		$loc_code = $line['from_stk_loc'];

	// Get supplier
	if (!$supplier_id) {
		$supplier_info = get_drop_ship_supplier($stock_id);
		if (!$supplier_info) {
			cancel_transaction();
			$result['message'] = sprintf(_('No supplier found for item %s.'), $stock_id);
			return $result;
		}
		$supplier_id = (int)$supplier_info['supplier_id'];
	}

	// Get supplier details
	$supplier = suppliers_entity::find($supplier_id);
	if (!$supplier) {
		cancel_transaction();
		$result['message'] = _('Invalid supplier.');
		return $result;
	}

	// Get item purchasing data
	$purch_data = get_item_purchasing_data($supplier_id, $stock_id);
	if (!$purch_data) {
		cancel_transaction();
		$result['message'] = _('The selected supplier does not have purchasing data for this item.');
		return $result;
	}
	$purchase_price = (float)$purch_data['price'];
	$supplier_uom = $purch_data['suppliers_uom'];

	// Reference with drop-ship identifier
	$reference = sprintf('DS-%d-%d-%s', $so_no, $so_line_id, $stock_id);

	// Build minimal PO object for add_po()
	$po = new purch_order;
	$po->trans_type = ST_PURCHORDER;
	$po->drop_ship_line = $source;
	$po->orig_order_date = Today();
	$po->reference = $reference;
	$po->Comments = sprintf(_('Drop-ship for SO#%d — ship to: %s'), $so_no, $deliver_to);
	$po->Location = $loc_code;
	$po->delivery_address = $delivery_address;
	
	// Set supplier using proper setter method to initialize all required fields
	$po->set_supplier(
		$supplier_id,
		$supplier['supp_name'],
		$supplier['curr_code'],
		$supplier['tax_group_id'],
		$supplier['tax_included']
	);

	// Add PO line
	$po->add_to_order(
		0,                 // line_no
		$stock_id,
		$qty,
		'',                // item description (will use default)
		$purchase_price,
		$supplier_uom,
		Today(),           // req_del_date
		0,                 // qty_received
		0                  // qty_invoiced
	);

	$posted = submit_or_post_purchase_document($po, array('summary' => $po->Comments, 'currency' => $po->curr_code,
		'person_type' => PT_SUPPLIER, 'person_id' => $supplier_id, 'loc_code' => $loc_code));
	if ($posted === false) {
		cancel_transaction();
		$result['message'] = _('The drop-ship purchase order was not created. Nothing was saved.');
		return $result;
	}
	if ($posted['status'] === 'pending')
		$result['message'] = sprintf(_('The drop-ship purchase order for SO #%d, item %s waits for approval as draft #%d.'),
			$so_no, $stock_id, $posted['draft_id']);
	else {
		$result['po_no'] = (int)$posted['trans_no'];
		// An order that the workflow approved at once was linked by its approval.
		if ($posted['status'] === 'posted')
			\Notrinos\Purchasing\DropShipOrders::link($source, $supplier_id, $result['po_no']);
		$result['message'] = sprintf(_('Drop-ship PO #%d created for SO #%d, item %s.'), $result['po_no'], $so_no, $stock_id);
	}
	$result['success'] = commit_transaction();
	return $result;
}

// =====================================================================
// INQUIRY: Cross-dock & Drop-ship History
// =====================================================================

/**
 * Get all cross-dock operations history.
 *
 * @param string|null $from_date  SQL date range start (null = all)
 * @param string|null $to_date    SQL date range end
 * @param string|null $loc_code   Filter by location
 * @param string|null $stock_id   Filter by item
 * @return resource DB result
 */
function get_cross_dock_history($from_date = null, $to_date = null, $loc_code = null, $stock_id = null)
{
	$sql = "SELECT op.op_id, op.op_type, op.op_status, op.source_doc_no,
			op.created_at, op.completed_at, op.memo,
			ol.stock_id, ol.qty_planned, ol.qty_done,
			sm.description AS item_description
		FROM " . TB_PREF . "wh_operations op
		INNER JOIN " . TB_PREF . "wh_operation_lines ol ON op.op_id = ol.op_id
		INNER JOIN " . TB_PREF . "stock_master sm ON ol.stock_id = sm.stock_id
		WHERE op.memo LIKE '%Cross-dock%'";

	if ($from_date)
		$sql .= " AND op.created_at >= " . db_escape($from_date);
	if ($to_date)
		$sql .= " AND op.created_at <= " . db_escape($to_date . ' 23:59:59');
	if ($loc_code)
		$sql .= " AND (ol.from_loc_id IN (SELECT loc_id FROM " . TB_PREF
			. "wh_locations WHERE warehouse_loc_code = " . db_escape($loc_code) . ")
			OR ol.to_loc_id IN (SELECT loc_id FROM " . TB_PREF
			. "wh_locations WHERE warehouse_loc_code = " . db_escape($loc_code) . "))";
	if ($stock_id)
		$sql .= " AND ol.stock_id = " . db_escape($stock_id);

	$sql .= " ORDER BY op.created_at DESC";
	return db_query($sql, 'could not get cross-dock history');
}

/**
 * Get all drop-ship purchase orders.
 *
 * @param string|null $from_date  SQL date range start
 * @param string|null $to_date    SQL date range end
 * @param int|null    $supplier_id  Filter by supplier
 * @param string|null $stock_id     Only orders with this item. The items and quantities stay those of the whole order.
 * @return resource DB result
 */
function get_drop_ship_orders($from_date = null, $to_date = null, $supplier_id = null, $stock_id = null)
{
	$sql = "SELECT po.order_no, po.supplier_id, s.supp_name, po.ord_date,
			po.delivery_address, po.drop_ship_so_no,
			po.comments, po.total,
			GROUP_CONCAT(DISTINCT pod.item_code SEPARATOR ', ') AS items,
			SUM(pod.quantity_ordered) AS total_qty,
			SUM(pod.quantity_received) AS total_received
		FROM " . TB_PREF . "purch_orders po
		INNER JOIN " . TB_PREF . "suppliers s ON po.supplier_id = s.supplier_id
		INNER JOIN " . TB_PREF . "purch_order_details pod ON po.order_no = pod.order_no
		WHERE po.drop_ship = 1";

	if ($from_date)
		$sql .= " AND po.ord_date >= " . db_escape($from_date);
	if ($to_date)
		$sql .= " AND po.ord_date <= " . db_escape($to_date);
	if ($supplier_id)
		$sql .= " AND po.supplier_id = " . (int)$supplier_id;
	if ($stock_id)
		$sql .= " AND po.order_no IN (SELECT line.order_no FROM " . TB_PREF . "purch_order_details line WHERE line.item_code = " . db_escape($stock_id) . ")";

	$sql .= " GROUP BY po.order_no, po.supplier_id, s.supp_name, po.ord_date,
			po.delivery_address, po.drop_ship_so_no, po.comments, po.total
		ORDER BY po.ord_date DESC";
	return db_query($sql, 'could not get drop-ship orders');
}

/**
 * Get drop-ship SO lines (lines on sales orders that are drop-shipped).
 *
 * @param int|null $so_no Filter by specific SO
 * @return resource DB result
 */
function get_drop_ship_so_lines($so_no = null)
{
	$sql = "SELECT sod.id, sod.order_no, sod.stk_code, sod.description,
			sod.quantity, sod.qty_sent, sod.drop_ship_supplier_id,
			sod.drop_ship_po_no, s.supp_name,
			so.debtor_no, d.name AS customer_name, so.deliver_to
		FROM " . TB_PREF . "sales_order_details sod
		INNER JOIN " . TB_PREF . "sales_orders so ON sod.order_no = so.order_no
			AND sod.trans_type = so.trans_type
			AND so.trans_type = " . ST_SALESORDER . "
		INNER JOIN " . TB_PREF . "debtors_master d ON so.debtor_no = d.debtor_no
		LEFT JOIN " . TB_PREF . "suppliers s ON sod.drop_ship_supplier_id = s.supplier_id
		WHERE sod.drop_ship = 1
			AND sod.trans_type = " . ST_SALESORDER;

	if ($so_no)
		$sql .= " AND sod.order_no = " . (int)$so_no;

	$sql .= " ORDER BY sod.order_no DESC, sod.id ASC";
	return db_query($sql, 'could not get drop-ship SO lines');
}

// =====================================================================
// CONFIGURATION: Item & Location Flags
// =====================================================================

/**
 * Update item cross-dock and drop-ship eligibility flags.
 *
 * @param string $stock_id            Item code
 * @param bool   $cross_dock_eligible Cross-dock eligible flag
 * @param bool   $drop_ship_eligible  Drop-ship eligible flag
 */
function update_item_crossdock_dropship_flags($stock_id, $cross_dock_eligible, $drop_ship_eligible)
{
	$sql = "UPDATE " . TB_PREF . "stock_master
		SET cross_dock_eligible = " . ($cross_dock_eligible ? 1 : 0)
		. ", drop_ship_eligible = " . ($drop_ship_eligible ? 1 : 0)
		. " WHERE stock_id = " . db_escape($stock_id);
	db_query($sql, 'could not update item cross-dock/drop-ship flags');
}

/**
 * Update location cross-dock enabled flag.
 *
 * @param string $loc_code         Location code
 * @param bool   $cross_dock_enabled  Enable/disable cross-dock
 */
function update_location_cross_dock_flag($loc_code, $cross_dock_enabled)
{
		$sql = "UPDATE " . TB_PREF . "locations
		SET cross_dock_enabled = " . ($cross_dock_enabled ? 1 : 0)
		. " WHERE loc_code = " . db_escape($loc_code);
	warehouse_config_dimension_update('locations', $loc_code, $sql, 'could not update location cross-dock flag');
}

/**
 * Get items eligible for cross-dock or drop-ship.
 *
 * @param string $flag  'cross_dock' or 'drop_ship'
 * @return resource DB result
 */
function get_eligible_items($flag = 'cross_dock')
{
	$col = ($flag === 'drop_ship') ? 'drop_ship_eligible' : 'cross_dock_eligible';
	$sql = "SELECT sm.stock_id, sm.description, sm.category_id, sc.description AS category,
			sm.drop_ship_eligible, sm.cross_dock_eligible
		FROM " . TB_PREF . "stock_master sm
		LEFT JOIN " . TB_PREF . "stock_category sc ON sm.category_id = sc.category_id
		WHERE sm." . $col . " = 1
		ORDER BY sm.stock_id";
	return db_query($sql, 'could not get eligible items');
}

/**
 * Get locations with cross-dock enabled.
 *
 * @return resource DB result
 */
function get_cross_dock_locations()
{
	$sql = "SELECT loc_code, location_name, cross_dock_enabled
		FROM " . TB_PREF . "locations
		WHERE cross_dock_enabled = 1 AND inactive = 0
		ORDER BY location_name";
	return db_query($sql, 'could not get cross-dock locations');
}

// =====================================================================
// BADGE: Pending counts for dashboard
// =====================================================================

/**
 * Get count of pending cross-dock candidates across all locations.
 *
 * @return int
 */
function get_pending_cross_dock_count()
{
	$sql = "SELECT COUNT(DISTINCT sod.id) AS cnt
		FROM " . TB_PREF . "sales_order_details sod
		INNER JOIN " . TB_PREF . "sales_orders so ON sod.order_no = so.order_no
			AND sod.trans_type = so.trans_type
			AND so.trans_type = " . ST_SALESORDER . "
		INNER JOIN " . TB_PREF . "stock_master sm ON sod.stk_code = sm.stock_id
		INNER JOIN " . TB_PREF . "locations loc ON so.from_stk_loc = loc.loc_code
		WHERE (sod.quantity - sod.qty_sent) > 0
			AND sod.trans_type = " . ST_SALESORDER . "
			AND sm.cross_dock_eligible = 1
			AND loc.cross_dock_enabled = 1
			AND sod.drop_ship = 0";
	$result = db_query($sql, 'could not count cross-dock candidates');
	$row = db_fetch($result);
	return $row ? (int)$row['cnt'] : 0;
}

/**
 * Get count of active drop-ship POs (not fully received).
 *
 * @return int
 */
function get_active_drop_ship_count()
{
	$sql = "SELECT COUNT(*) AS cnt
		FROM " . TB_PREF . "purch_orders po
		WHERE po.drop_ship = 1
			AND EXISTS (
				SELECT 1 FROM " . TB_PREF . "purch_order_details pod
				WHERE pod.order_no = po.order_no
				AND pod.quantity_received < pod.quantity_ordered
			)";
	$result = db_query($sql, 'could not count active drop-ship POs');
	$row = db_fetch($result);
	return $row ? (int)$row['cnt'] : 0;
}

/**
 * Open sales order lines of cross-dock eligible items that ship from one location, earliest delivery first.
 *
 * @param string $loc_code Location the orders ship from
 * @return resource Rows with so_line_id, order_no, stk_code, description, outstanding_qty, delivery_date, debtor_no,
 *                  customer_name, deliver_to, cross_dock_eligible and drop_ship_eligible
 */
function get_cross_dock_candidate_lines($loc_code)
{
	$sql = "SELECT sod.id AS so_line_id, sod.order_no, sod.stk_code,
			sod.description, (sod.quantity - sod.qty_sent) AS outstanding_qty,
			so.delivery_date, so.debtor_no, d.name AS customer_name,
			so.deliver_to, sm.cross_dock_eligible, sm.drop_ship_eligible
		FROM " . TB_PREF . "sales_order_details sod
		INNER JOIN " . TB_PREF . "sales_orders so ON sod.order_no = so.order_no
			AND sod.trans_type = so.trans_type
			AND so.trans_type = " . ST_SALESORDER . "
		INNER JOIN " . TB_PREF . "debtors_master d ON so.debtor_no = d.debtor_no
		INNER JOIN " . TB_PREF . "stock_master sm ON sod.stk_code = sm.stock_id
		WHERE so.from_stk_loc = " . db_escape($loc_code) . "
			AND sod.trans_type = " . ST_SALESORDER . "
			AND (sod.quantity - sod.qty_sent) > 0
			AND sm.cross_dock_eligible = 1
			AND sod.drop_ship = 0
		ORDER BY so.delivery_date ASC, sod.order_no ASC";
	return db_query($sql, 'could not get candidates');
}

/**
 * Cross-dock and drop-ship flags of one item.
 *
 * @param string $stock_id Item code
 * @return array|false Row with cross_dock_eligible and drop_ship_eligible, or false when there is no such item
 */
function get_item_cross_dock_flags($stock_id)
{
	$item_sql = "SELECT cross_dock_eligible, drop_ship_eligible
		FROM " . TB_PREF . "stock_master WHERE stock_id = " . db_escape($stock_id);
	$item_r = db_query($item_sql, 'could not get item flags');
	return db_fetch($item_r);
}

/**
 * Cross-dock flag of one location.
 *
 * @param string $loc_code Location code
 * @return array|false Row with cross_dock_enabled, or false when there is no such location
 */
function get_location_cross_dock_flag($loc_code)
{
	$loc_sql = "SELECT cross_dock_enabled FROM " . TB_PREF . "locations
		WHERE loc_code = " . db_escape($loc_code);
	$loc_r = db_query($loc_sql, 'could not get location flag');
	return db_fetch($loc_r);
}

/**
 * Items that are cross-dock or drop-ship eligible, with their category.
 *
 * @return resource Rows with stock_id, description, cross_dock_eligible, drop_ship_eligible and category, by item code
 */
function get_cross_dock_eligible_items()
{
	return db_query("SELECT sm.stock_id, sm.description,
			sm.cross_dock_eligible, sm.drop_ship_eligible,
			sc.description AS category
		FROM " . TB_PREF . "stock_master sm
		LEFT JOIN " . TB_PREF . "stock_category sc ON sm.category_id = sc.category_id
		WHERE sm.cross_dock_eligible = 1 OR sm.drop_ship_eligible = 1
		ORDER BY sm.stock_id", 'could not get eligible items');
}
