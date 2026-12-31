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

/**
 * Sales Quotation Template Database Functions
 *
 * Provides CRUD and application functions for quotation templates.
 * Quotation templates allow pre-defining sets of products (required and
 * optional/upsell) that can be loaded into a new quotation in one click.
 *
 * NOTE: so_type=1 on 0_sales_orders means "Invoice Template" (for recurrent
 * invoicing). The quotation templates managed here are an entirely separate
 * concept stored in 0_sales_quotation_templates. Use distinct UI labels.
 *
 * @package NotrinosERP
 * @subpackage Sales
 */

require_once __DIR__ . '/sales_tracking_custody_db.inc';
require_once __DIR__ . '/sales_classification_db.inc';

// ============================================================================
// QUOTATION TEMPLATE CRUD
// ============================================================================

/**
 * Add a new quotation template.
 *
 * @param string $name             Template name.
 * @param string $description      Optional description.
 * @param int    $validity_days    Auto-set expiry on quotes using this template.
 * @param string $terms_and_conditions Full T&C text.
 * @param string $notes            Internal notes.
 * @param int    $sales_type       Default sales type (0 = use order default).
 * @param int    $default_payment_terms  Default payment terms.
 * @param int    $default_ship_via Default shipper.
 * @return int  The new template ID.
 */
function add_quotation_template($name, $description = '', $validity_days = 30,
	$terms_and_conditions = '', $notes = '', $sales_type = 0,
	$default_payment_terms = 0, $default_ship_via = 0, $classification_intents = null)
{
	if (!is_numeric($validity_days) || (int)$validity_days != $validity_days || $validity_days < 1 || $validity_days > 2147483647)
		return false;
	$sql = "INSERT INTO " . TB_PREF . "sales_quotation_templates
		(name, description, validity_days, terms_and_conditions, notes,
		 sales_type, default_payment_terms, default_ship_via, inactive)
		VALUES (" .
			db_escape($name) . ", " .
			db_escape($description) . ", " .
			db_escape((int)$validity_days) . ", " .
			db_escape($terms_and_conditions) . ", " .
			db_escape($notes) . ", " .
			db_escape((int)$sales_type) . ", " .
			db_escape((int)$default_payment_terms) . ", " .
			db_escape((int)$default_ship_via) . ", " .
			"0)";

	// The native birth writes no metadata: the stored default must stay NULL.
	return sales_dimension_custody_write('sales_quotation_templates', null, array('custom_data' => null), function() use ($default_payment_terms, $sql) {
		require_once $GLOBALS['path_to_root'].'/admin/db/payment_terms_entity.inc';
		if (!payment_terms_entity::lockReference($default_payment_terms))
			return false;
		return db_query($sql, "Could not add quotation template") ? db_insert_id() : false;
	}, false, function($admitted, $template_id) use ($classification_intents) {
		sales_classification_capture_template($template_id, $classification_intents);
		return true;
	});
}

/**
 * Update an existing quotation template.
 *
 * @param int    $id               Template ID.
 * @param string $name             Template name.
 * @param string $description      Optional description.
 * @param int    $validity_days    Auto-set expiry on quotes using this template.
 * @param string $terms_and_conditions Full T&C text.
 * @param string $notes            Internal notes.
 * @param int    $sales_type       Default sales type.
 * @param int    $default_payment_terms Default payment terms.
 * @param int    $default_ship_via Default shipper.
 * @param int    $inactive         1 to deactivate, 0 to activate.
 * @return bool
 */
function update_quotation_template($id, $name, $description = '', $validity_days = 30,
	$terms_and_conditions = '', $notes = '', $sales_type = 0,
	$default_payment_terms = 0, $default_ship_via = 0, $inactive = 0,
	$classification_intents = null)
{
	if (!is_numeric($validity_days) || (int)$validity_days != $validity_days || $validity_days < 1 || $validity_days > 2147483647)
		return false;
	$sql = "UPDATE " . TB_PREF . "sales_quotation_templates SET
		name = " . db_escape($name) . ",
		description = " . db_escape($description) . ",
		validity_days = " . db_escape((int)$validity_days) . ",
		terms_and_conditions = " . db_escape($terms_and_conditions) . ",
		notes = " . db_escape($notes) . ",
		sales_type = " . db_escape((int)$sales_type) . ",
		default_payment_terms = " . db_escape((int)$default_payment_terms) . ",
		default_ship_via = " . db_escape((int)$default_ship_via) . ",
		inactive = " . db_escape((int)$inactive) . "
		WHERE id = " . db_escape((int)$id);

	return sales_dimension_custody_write('sales_quotation_templates', $id, array(), function() use ($default_payment_terms, $sql) {
		require_once $GLOBALS['path_to_root'].'/admin/db/payment_terms_entity.inc';
		if (!payment_terms_entity::lockReference($default_payment_terms))
			return false;
		return db_query($sql, "Could not update quotation template") ? true : false;
	}, false, function($admitted, $result) use ($id,$classification_intents) {
		if ($classification_intents !== null)
			sales_classification_capture_template($id, $classification_intents);
		return true;
	}) ? true : false;
}

/**
 * Delete a quotation template and all its lines.
 *
 * @param int $id Template ID.
 * @return bool
 */
function delete_quotation_template($id)
{
	// Refused while the header or any line retains a Dimension reference (closed/orphan included).
	return sales_quotation_template_dimension_remove($id);
}

/**
 * Retrieve a single quotation template by ID.
 *
 * @param int $id Template ID.
 * @return array|false Associative array or false.
 */
function get_quotation_template($id)
{
	$sql = "SELECT * FROM " . TB_PREF . "sales_quotation_templates WHERE id = " . db_escape((int)$id);
	$result = db_query($sql, "Could not get quotation template");
	return db_fetch($result);
}

/**
 * Get all quotation templates, optionally including inactive ones.
 *
 * @param bool $include_inactive If true, returns inactive templates too.
 * @return resource Database result.
 */
function get_quotation_templates($include_inactive = false)
{
	$sql = "SELECT * FROM " . TB_PREF . "sales_quotation_templates";
	if (!$include_inactive)
		$sql .= " WHERE inactive = 0";
	$sql .= " ORDER BY name";
	return db_query($sql, "Could not get quotation templates");
}

// ============================================================================
// TEMPLATE LINE CRUD
// ============================================================================

/** Require a catalog item for both required and optional products. */
function quotation_template_item_exists($type, $stock_id, $lock = false)
{
	if (in_array($type, array('note', 'section'), true))
		return true;
	if (!in_array($type, array('product', 'optional'), true) || !is_string($stock_id) || trim($stock_id) === '')
		return false;
	$result = db_query('SELECT stock_id FROM '.TB_PREF.'stock_master WHERE stock_id='.db_escape($stock_id)
		.($lock ? ' FOR UPDATE' : ''));
	return $result && db_num_rows($result) === 1;
}

/**
 * Add a line to a quotation template.
 *
 * @param int    $template_id     Parent template ID.
 * @param string $line_type       'product', 'section', 'note', or 'optional'.
 * @param string $stock_id        Stock item code (empty for section/note lines).
 * @param string $description     Line description.
 * @param double $quantity        Default quantity.
 * @param double $discount_percent Default discount %.
 * @param int    $is_optional     1 if this is an optional/upsell product.
 * @param int    $sort_order      Display order.
 * @return int New line ID.
 */
function add_quotation_template_line($template_id, $line_type = 'product', $stock_id = '',
	$description = '', $quantity = 1, $discount_percent = 0, $is_optional = 0, $sort_order = 0,
	$classification_intents = null)
{
	$sql = "INSERT INTO " . TB_PREF . "sales_quotation_template_lines
		(template_id, line_type, stock_id, description, quantity, discount_percent,
		 is_optional, sort_order)
		VALUES (" .
			db_escape((int)$template_id) . ", " .
			db_escape($line_type) . ", " .
			db_escape($stock_id) . ", " .
			db_escape($description) . ", " .
			db_escape($quantity) . ", " .
			db_escape($discount_percent) . ", " .
			db_escape((int)$is_optional) . ", " .
			db_escape((int)$sort_order) . ")";

	$line = array('id' => 0, 'stock_id' => $stock_id, 'quantity' => $quantity);
	return sales_dimension_custody_write('sales_quotation_template_lines', null, array('custom_data' => null), function() use ($line_type, $stock_id, $sql, $template_id) {
		if (!quotation_template_item_exists($line_type, $stock_id, true))
			return false;
		// The parent is held for the birth; a line cannot be born under an absent template.
		$rows = db_query('SELECT id FROM ' . TB_PREF . 'sales_quotation_templates WHERE id=' . (int)$template_id . ' FOR UPDATE');
		if (!$rows || db_num_rows($rows) !== 1)
			return false;
		return db_query($sql, "Could not add template line") ? db_insert_id() : false;
	}, false, function($admitted, $line_id) use ($template_id,$line,$classification_intents) {
		$line['id'] = $line_id;
		sales_classification_capture_template($template_id, null, $line, $classification_intents);
		return true;
	});
}

/**
 * Update an existing template line.
 *
 * @param int    $id              Line ID.
 * @param string $line_type       Line type.
 * @param string $stock_id        Stock item code.
 * @param string $description     Line description.
 * @param double $quantity        Default quantity.
 * @param double $discount_percent Default discount %.
 * @param int    $is_optional     1 if optional.
 * @param int    $sort_order      Display order.
 * @return bool
 */
function update_quotation_template_line($id, $line_type, $stock_id, $description,
	$quantity, $discount_percent, $is_optional, $sort_order, $classification_intents = null)
{
	$sql = "UPDATE " . TB_PREF . "sales_quotation_template_lines SET
		line_type = " . db_escape($line_type) . ",
		stock_id = " . db_escape($stock_id) . ",
		description = " . db_escape($description) . ",
		quantity = " . db_escape($quantity) . ",
		discount_percent = " . db_escape($discount_percent) . ",
		is_optional = " . db_escape((int)$is_optional) . ",
		sort_order = " . db_escape((int)$sort_order) . "
		WHERE id = " . db_escape((int)$id);

	return sales_dimension_custody_write('sales_quotation_template_lines', $id, array(), function() use ($line_type, $stock_id, $sql) {
		if (!quotation_template_item_exists($line_type, $stock_id, true))
			return false;
		return db_query($sql, "Could not update template line") ? true : false;
	}, false, function($admitted, $result) use ($id,$stock_id,$quantity,$classification_intents) {
		if ($classification_intents === null)
			return true;
		$rows = db_query('SELECT template_id FROM '.TB_PREF.'sales_quotation_template_lines WHERE id='.(int)$id);
		$row = $rows ? db_fetch_assoc($rows) : false;
		if (!$row)
			throw new DimensionFinancialReferenceWriteException(_('The quotation template line is unavailable.'));
		sales_classification_capture_template((int)$row['template_id'], null,
			array('id' => (int)$id, 'stock_id' => $stock_id, 'quantity' => $quantity),
			$classification_intents);
		return true;
	}) ? true : false;
}

/**
 * Delete a single template line.
 *
 * @param int $id Line ID.
 * @return bool
 */
function delete_quotation_template_line($id)
{
	$sql = "DELETE FROM " . TB_PREF . "sales_quotation_template_lines WHERE id = " . db_escape((int)$id);
	return sales_dimension_custody_write('sales_quotation_template_lines', $id, array(), function() use ($sql) {
		return db_query($sql, "Could not delete template line") ? true : false;
	}, true) ? true : false;
}

/**
 * Get all lines for a quotation template, ordered by sort_order then id.
 *
 * @param int $template_id Template ID.
 * @return resource Database result.
 */
function get_quotation_template_lines($template_id)
{
	$sql = "SELECT tl.*, sm.stock_id AS catalog_item, sm.long_description AS item_long_desc,
		sm.units, sm.material_cost
		FROM " . TB_PREF . "sales_quotation_template_lines tl
		LEFT JOIN " . TB_PREF . "stock_master sm ON sm.stock_id = tl.stock_id
		WHERE tl.template_id = " . db_escape((int)$template_id) . "
		ORDER BY tl.sort_order, tl.id";
	return db_query($sql, "Could not get template lines");
}

// ============================================================================
// APPLY TEMPLATE TO CART
// ============================================================================

/**
 * Populate a Cart with lines from a quotation template.
 *
 * Required product lines are added to $cart->line_items.
 * Optional/upsell lines are added to $cart->optional_items.
 * Pricing is resolved via the standard get_price() function which
 * respects the advanced pricelist engine if enabled.
 *
 * @param object $cart        Cart instance (by reference).
 * @param int    $template_id Template ID to apply.
 * @return bool  False if template not found.
 */
function apply_template_to_cart(&$cart, $template_id)
{
	global $path_to_root;

	$template = get_quotation_template($template_id);
	if (!$template || !empty($template['inactive']))
		return false;

	// Resolve every product before changing the draft.
	$lines = get_quotation_template_lines($template_id);
	if (!$lines)
		return false;
	$products = array();
	while ($line = db_fetch($lines)) {
		if (in_array($line['line_type'], array('section', 'note'), true))
			continue;
		if (!in_array($line['line_type'], array('product', 'optional'), true) || $line['catalog_item'] === null)
			return false;
		$products[] = $line;
	}
	hook_invoke_all('sales_template_apply', $cart, $template_id);

	// Set template-level defaults
	$cart->template_id = (int)$template_id;
	if (!empty($template['terms_and_conditions']))
		$cart->terms_and_conditions = $template['terms_and_conditions'];
	sales_classification_apply_template_header($cart, $template_id);

	foreach ($products as $line) {
		// Resolve price via standard pricing engine
		$price = get_price($line['stock_id'], $cart->customer_currency,
			$cart->sales_type, $cart->price_factor, $cart->document_date, $cart->customer_id,
			$cart->Branch, $line['quantity']);
		if ($price === false)
			$price = 0;

		$discount = $line['discount_percent'] / 100;

		// Apply customer default discount if line has no explicit discount
		if ($line['discount_percent'] == 0 && $cart->default_discount > 0)
			$discount = $cart->default_discount;

		if ($line['is_optional'] || $line['line_type'] === 'optional') {
			// Add to optional items list (separate from main line_items)
			$cart->optional_items[] = array(
				'stock_id'        => $line['stock_id'],
				'description'     => $line['description'] ? $line['description'] : $line['item_long_desc'],
				'quantity'        => $line['quantity'],
				'price'           => $price,
				'discount_percent'=> $discount,
				'units'           => $line['units'],
				'sort_order'      => $line['sort_order'],
				'template_line_id'=> $line['id'],
				'template_id'     => (int)$template_id,
			);
		} else {
			// Add required product to cart line items
			$first_line = count($cart->line_items);
			add_to_order($cart, $line['stock_id'], $line['quantity'], $price,
				$discount,
				$line['description'] ? $line['description'] : '');
			for ($index = $first_line; $index < count($cart->line_items); $index++)
				sales_classification_apply_template_line($cart->line_items[$index],
					$template_id, $line['id']);
		}
	}

	return true;
}

/**
 * How many sales orders and quotations were made from a template.
 *
 * @param int $template_id Template id
 * @return array|false Row with cnt
 */
function count_sales_orders_using_quotation_template($template_id)
{
	return db_fetch(db_query(
		"SELECT COUNT(*) AS cnt FROM " . TB_PREF . "sales_orders WHERE template_id = " . db_escape((int)$template_id),
		"check template in use"
	));
}

/**
 * The name of the sales type a template sets.
 *
 * @param int $sales_type_id Sales type id
 * @return array|false Row with sales_type, or false when there is no such sales type
 */
function get_quotation_template_sales_type_row($sales_type_id)
{
	return db_fetch(db_query("SELECT sales_type FROM " . TB_PREF . "sales_types WHERE id = " . db_escape((int)$sales_type_id)));
}

/**
 * One template line.
 *
 * @param int $line_id Template line id
 * @return array|false Full sales_quotation_template_lines row, or false when there is none
 */
function get_quotation_template_line($line_id)
{
	return db_fetch(db_query(
		"SELECT * FROM " . TB_PREF . "sales_quotation_template_lines WHERE id = " . db_escape((int)$line_id),
		"get template line for edit"
	));
}
