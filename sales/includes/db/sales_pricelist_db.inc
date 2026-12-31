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

require_once __DIR__ . '/sales_tracking_custody_db.inc';
require_once __DIR__.'/../../../includes/agreement_rules.inc';

/**
 * Add a new sales pricelist.
 * 
 * @param string $name Pricelist name
 * @param string $currency Currency code (empty = all currencies)
 * @param string $date_start Start date (format: YYYY-MM-DD)
 * @param string $date_end End date (format: YYYY-MM-DD)
 * @param int $priority Priority level (lower = higher priority)
 * @param string $applicable_to Applicability scope: 'all', 'sales_type', 'customer', 'customer_group', 'branch'
 * @param int $applicable_id Foreign key ID based on applicable_to
 * @param string $description Optional description
 * @param bool $is_default Mark as default pricelist
 * @param array $custom_data Optional custom data as JSON
 * @return int The ID of the newly created pricelist
 */
function add_sales_pricelist($name, $currency = '', $date_start = null, $date_end = null, $priority = 10, 
	$applicable_to = 'all', $applicable_id = 0, $description = '', $is_default = false, $custom_data = array()) {
	if (!sales_pricelist_numbers_valid(array('priority' => $priority)))
		return false;
	
	$pricelist_data = array(
		'name' => $name,
		'currency' => $currency,
		'date_start' => $date_start,
		'date_end' => $date_end,
		'priority' => $priority,
		'applicable_to' => $applicable_to,
		'applicable_id' => $applicable_id,
		'description' => $description,
		'is_default' => $is_default,
		'custom_data' => $custom_data
	);

		$custom_json = json_encode($custom_data);
	if (!is_string($custom_json))
		return false;
	if (!begin_transaction())
		return false;
	hook_invoke_all('sales_pricelist_before_save', $pricelist_data);

	$date_start_sql = ($date_start) ? db_escape(date2sql($date_start)) : 'NULL';
	$date_end_sql = ($date_end) ? db_escape(date2sql($date_end)) : 'NULL';

	$sql = "INSERT INTO ".TB_PREF."sales_pricelists  
		(name, description, currency, is_default, date_start, date_end, priority, 
		 applicable_to, applicable_id, custom_data, inactive)
		VALUES (
			".db_escape($name).",
			".db_escape($description).",
			".db_escape($currency).",
			".($is_default ? 1 : 0).",
			".$date_start_sql.",
			".$date_end_sql.",
			".db_escape($priority).",
			".db_escape($applicable_to).",
			".db_escape($applicable_id).",
						".db_escape_json($custom_json).",
			0
		)";

	// A fresh reference must be open on its axis; a refusal unwinds this whole transaction.
	$pricelist_id = sales_dimension_custody_write('sales_pricelists', null, array('custom_data' => $custom_json), function() use ($sql, $currency) {
		if (!offer_currency_is_valid($currency, null, true))
			return false;
		return db_query($sql, 'Sales pricelist cannot be added') ? db_insert_id() : false;
	});
	if (!$pricelist_id) {
		cancel_transaction();
		return false;
	}

	hook_invoke_all('sales_pricelist_after_save', $pricelist_id);
	if (!commit_transaction()) {
		cancel_transaction();
		return false;
	}

	return $pricelist_id;
}

/**
 * Update an existing sales pricelist.
 * 
 * @param int $id Pricelist ID
 * @param array $update_data Associative array of fields to update
 * @return bool True on success
 */
function update_sales_pricelist($id, $update_data) {
	if (!sales_pricelist_numbers_valid($update_data))
		return false;
	if (!begin_transaction())
		return false;
	hook_invoke_all('sales_pricelist_before_save', $update_data);

	$set_clause = array();
	$next = array();
	foreach ($update_data as $field => $value) {
		if (in_array($field, array('name', 'description', 'currency', 'applicable_to'))) {
			$set_clause[] = "$field = ".db_escape($value);
		} else if (in_array($field, array('is_default', 'priority', 'applicable_id', 'inactive'))) {
			$set_clause[] = "$field = ".db_escape($value);
		} else if ($field == 'date_start' || $field == 'date_end') {
			$set_clause[] = "$field = ".($value ? db_escape(date2sql($value)) : 'NULL');
				} else if ($field == 'custom_data') {
			$custom_json = json_encode($value);
			if (!is_string($custom_json)) {
				cancel_transaction();
				return false;
			}
			$next['custom_data'] = $custom_json;
			$set_clause[] = "$field = ".db_escape_json($custom_json);
		}
	}

	if (empty($set_clause)) {
		commit_transaction();
		return true;
	}

	$sql = "UPDATE ".TB_PREF."sales_pricelists SET ".implode(", ", $set_clause)." WHERE id = ".db_escape($id);
	// Updates that omit custom_data must leave the retained bytes untouched.
	if (!sales_dimension_custody_write('sales_pricelists', $id, $next, function() use ($sql, $update_data) {
		if (!offer_currency_is_valid($update_data['currency'] ?? '', null, true))
			return false;
		return db_query($sql, 'Sales pricelist cannot be updated') ? true : false;
	})) {
		cancel_transaction();
		return false;
	}

	hook_invoke_all('sales_pricelist_after_save', $id);
	if (!commit_transaction()) {
		cancel_transaction();
		return false;
	}

	return true;
}

/**
 * Delete a sales pricelist and all its rules.
 * 
 * @param int $id Pricelist ID
 * @return bool True on success
 */
function delete_sales_pricelist($id) {
	// Refused while the pricelist or any of its rules retains a Dimension reference.
	return sales_pricelist_dimension_remove($id);
}

/**
 * Get a specific sales pricelist by ID.
 * 
 * @param int $id Pricelist ID
 * @return array|null Pricelist data or null if not found
 */
function get_sales_pricelist($id, $lock = false) {
	$sql = "SELECT * FROM ".TB_PREF."sales_pricelists WHERE id = ".db_escape($id).($lock ? " FOR UPDATE" : "");
	$result = db_query($sql, 'Pricelist cannot be retrieved');
	
	if (db_num_rows($result) > 0) {
		$data = db_fetch_assoc($result);
		if (!empty($data['custom_data'])) {
			$data['custom_data'] = json_decode($data['custom_data'], true);
		}
		return $data;
	}
	return null;
}

/**
 * Get all sales pricelists with optional filtering.
 * 
 * @param bool $inactive Include inactive pricelists
 * @param string $applicable_to Filter by applicability type
 * @param int $applicable_id Filter by applicable ID
 * @return array Array of pricelist records
 */
function get_sales_pricelists($inactive = false, $applicable_to = '', $applicable_id = 0) {
	$sql = "SELECT * FROM ".TB_PREF."sales_pricelists WHERE 1=1";
	
	if (!$inactive) {
		$sql .= " AND inactive = 0";
	}
	
	if (!empty($applicable_to)) {
		$sql .= " AND applicable_to = ".db_escape($applicable_to);
	}
	
	if ($applicable_id > 0) {
		$sql .= " AND applicable_id = ".db_escape($applicable_id);
	}
	
	$sql .= " ORDER BY priority ASC, id ASC";
	
	$result = db_query($sql, 'Pricelists cannot be retrieved');
	$pricelists = array();
	
	while ($row = db_fetch_assoc($result)) {
		if (!empty($row['custom_data'])) {
			$row['custom_data'] = json_decode($row['custom_data'], true);
		}
		$pricelists[] = $row;
	}
	
	return $pricelists;
}

/**
 * Get applicable pricelists for a given context (customer, branch, sales_type, currency).
 * Returns pricelists ordered by priority.
 * 
 * @param int $customer_id Customer ID (debtor_no)
 * @param int $branch_code Branch code
 * @param int $sales_type Sales type ID
 * @param string $currency Currency code
 * @param string $date Current date (YYYY-MM-DD format)
 * @return array Array of applicable pricelists
 */
function get_applicable_pricelists($customer_id = 0, $branch_code = 0, $sales_type = 0, $currency = '', $date = null) {
	if (!$date) {
		$date = date('Y-m-d');
	}
	
	$sql_date = preg_match('/^\d{4}-\d{2}-\d{2}$/D', $date) ? $date : date2sql($date);
	
	$sql = "SELECT * FROM ".TB_PREF."sales_pricelists 
		WHERE inactive = 0
		AND (date_start IS NULL OR DATE(date_start) <= ".db_escape($sql_date).")
		AND (date_end IS NULL OR DATE(date_end) >= ".db_escape($sql_date).")
		AND (currency = '' OR currency = ".db_escape($currency).")
		AND (
			applicable_to = 'all'
			OR (applicable_to = 'customer' AND applicable_id = ".db_escape($customer_id).")
			OR (applicable_to = 'sales_type' AND applicable_id = ".db_escape($sales_type).")
			OR (applicable_to = 'branch' AND applicable_id = ".db_escape($branch_code).")
			OR (applicable_to = 'customer_group' AND applicable_id > 0 AND applicable_id =
				(SELECT group_no FROM ".TB_PREF."cust_branch WHERE branch_code = ".db_escape($branch_code)."))
		)
		ORDER BY priority ASC, id ASC";
	
	$result = db_query($sql, 'Applicable pricelists cannot be retrieved');
	$pricelists = array();
	
	while ($row = db_fetch_assoc($result)) {
		if (!empty($row['custom_data'])) {
			$row['custom_data'] = json_decode($row['custom_data'], true);
		}
		$pricelists[] = $row;
	}
	
	return $pricelists;
}

/**
 * Add a rule to a pricelist.
 * 
 * @param int $pricelist_id Pricelist ID
 * @param string $stock_id Item code (empty = all items)
 * @param int $category_id Stock category ID (0 = all categories)
 * @param double $min_quantity Minimum quantity for this rule to apply
 * @param string $computation_type 'fixed', 'percentage', or 'formula'
 * @param double $fixed_price Fixed price (for fixed computation type)
 * @param double $percentage Percentage discount/markup (for percentage type)
 * @param string $base_price_type 'list_price', 'cost', or 'other_pricelist'
 * @param int $base_pricelist_id Base pricelist ID (for other_pricelist type)
 * @param double $surcharge Surcharge to add after computation
 * @param double $rounding Rounding value
 * @param int $priority Priority level
 * @param string $date_start Rule start date
 * @param string $date_end Rule end date
 * @param array $custom_data Custom data
 * @return int Rule ID
 */
function add_pricelist_rule($pricelist_id, $stock_id = '', $category_id = 0, $min_quantity = 0, 
	$computation_type = 'fixed', $fixed_price = 0, $percentage = 0, $base_price_type = 'list_price', 
	$base_pricelist_id = 0, $surcharge = 0, $rounding = 0.01, $priority = 10, 
		$date_start = null, $date_end = null, $custom_data = array()) {
	if (!sales_pricelist_numbers_valid(array('priority' => $priority, 'rounding' => $rounding)))
		return false;

	$custom_json = json_encode($custom_data);
	if (!is_string($custom_json))
		return false;
	if (!begin_transaction())
		return false;

	$date_start_sql = ($date_start) ? db_escape(date2sql($date_start)) : 'NULL';
	$date_end_sql = ($date_end) ? db_escape(date2sql($date_end)) : 'NULL';
	
	$sql = "INSERT INTO ".TB_PREF."sales_pricelist_rules 
		(pricelist_id, stock_id, stock_category_id, min_quantity, computation_type, 
		 fixed_price, percentage, base_price_type, base_pricelist_id, surcharge, 
		 rounding, priority, date_start, date_end, custom_data, inactive)
		VALUES (
			".db_escape($pricelist_id).",
			".db_escape($stock_id).",
			".db_escape($category_id).",
			".db_escape($min_quantity).",
			".db_escape($computation_type).",
			".db_escape($fixed_price).",
			".db_escape($percentage).",
			".db_escape($base_price_type).",
			".db_escape($base_pricelist_id).",
			".db_escape($surcharge).",
			".db_escape($rounding).",
			".db_escape($priority).",
			".$date_start_sql.",
			".$date_end_sql.",
						".db_escape_json($custom_json).",
			0
		)";

	$rule_id = sales_dimension_custody_write('sales_pricelist_rules', null, array('custom_data' => $custom_json), function() use ($sql, $pricelist_id, $stock_id) {
		// The parent is held for the birth; a rule cannot be born under an absent pricelist.
		$rows = db_query('SELECT id FROM '.TB_PREF.'sales_pricelists WHERE id='.(int)$pricelist_id.' FOR UPDATE');
		if (!$rows || db_num_rows($rows) !== 1 || !sales_pricelist_item_exists($stock_id, true))
			return false;
		return db_query($sql, 'Pricelist rule cannot be added') ? db_insert_id() : false;
	});
	if (!$rule_id || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return $rule_id;
}

/**
 * Only a blank selector covers all items. Hold the exact item through the rule write.
 */
function sales_pricelist_item_exists($stock_id, $lock = false) {
	if ($stock_id === '')
		return true;
	if (!is_scalar($stock_id))
		return false;
	$result = db_query("SELECT stock_id FROM ".TB_PREF."stock_master WHERE stock_id = ".db_escape($stock_id)
		." AND BINARY stock_id = BINARY ".db_escape($stock_id).($lock ? " FOR UPDATE" : ""), 'Cannot check pricelist item');
	return $result && db_num_rows($result) == 1;
}

/**
 * Reject malformed values from direct callers before the database can coerce them.
 */
function sales_pricelist_numbers_valid($data) {
	if (array_key_exists('priority', $data)) {
		$value = $data['priority'];
		if (!is_numeric($value) || !preg_match('/^[+-]?[0-9]+$/D', (string)$value)
			|| $value < -2147483648 || $value > 2147483647)
			return false;
	}
	return !array_key_exists('rounding', $data) || (is_numeric($data['rounding']) && is_finite((float)$data['rounding']));
}

/**
 * Update a pricelist rule.
 * 
 * @param int $id Rule ID
 * @param array $update_data Associative array of fields to update
 * @return bool True on success
 */
function update_pricelist_rule($id, $update_data) {
	if (!sales_pricelist_numbers_valid($update_data))
		return false;
	if (!begin_transaction())
		return false;

	$set_clause = array();
	$next = array();
	foreach ($update_data as $field => $value) {
		if (in_array($field, array('stock_id', 'computation_type', 'base_price_type'))) {
			$set_clause[] = "$field = ".db_escape($value);
		} else if (in_array($field, array('stock_category_id', 'priority', 'base_pricelist_id', 'inactive'))) {
			$set_clause[] = "$field = ".db_escape($value);
		} else if (in_array($field, array('min_quantity', 'fixed_price', 'percentage', 'surcharge', 'rounding'))) {
			$set_clause[] = "$field = ".db_escape($value);
		} else if ($field == 'date_start' || $field == 'date_end') {
			$set_clause[] = "$field = ".($value ? db_escape(date2sql($value)) : 'NULL');
				} else if ($field == 'custom_data') {
			$custom_json = json_encode($value);
			if (!is_string($custom_json)) {
				cancel_transaction();
				return false;
			}
			$next['custom_data'] = $custom_json;
			$set_clause[] = "$field = ".db_escape_json($custom_json);
		}
	}

	if (empty($set_clause)) {
		commit_transaction();
		return true;
	}

	$sql = "UPDATE ".TB_PREF."sales_pricelist_rules SET ".implode(", ", $set_clause)." WHERE id = ".db_escape($id);
	if (!sales_dimension_custody_write('sales_pricelist_rules', $id, $next, function() use ($sql, $update_data) {
		if (array_key_exists('stock_id', $update_data) && !sales_pricelist_item_exists($update_data['stock_id'], true))
			return false;
		return db_query($sql, 'Pricelist rule cannot be updated') ? true : false;
	}) || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return true;
}

/**
 * Delete a pricelist rule.
 * 
 * @param int $id Rule ID
 * @return bool True on success
 */
function delete_pricelist_rule($id) {
	$sql = "DELETE FROM ".TB_PREF."sales_pricelist_rules WHERE id = ".db_escape($id);
	// Refused while the rule retains a Dimension reference (closed/orphan included).
	return sales_dimension_custody_write('sales_pricelist_rules', $id, array(), function() use ($sql) {
		return db_query($sql, 'Pricelist rule cannot be deleted') ? true : false;
	}, true) ? true : false;
}

/**
 * Collect rule revisions by parent, including inactive rules that list removal would delete.
 * The maintenance list reads these together. A writer locks only its own list.
 */
function sales_pricelist_rule_revisions($list_id = null) {
	$sql = "SELECT * FROM ".TB_PREF."sales_pricelist_rules";
	if ($list_id !== null)
		$sql .= " WHERE pricelist_id = ".db_escape($list_id);
	$rows = db_query($sql." ORDER BY id".($list_id !== null ? " FOR UPDATE" : ""), 'Cannot check price rules');
	$revisions = array();
	while ($row = db_fetch_assoc($rows)) {
		if (!empty($row['custom_data']))
			$row['custom_data'] = json_decode($row['custom_data'], true);
		$revisions[$row['pricelist_id']][$row['id']] = hash('sha256', serialize($row));
	}
	return $revisions;
}

/** Compare the original form with current terms while holding the rows through the existing tracking writer. */
function sales_pricelist_change($list_id, $revision, $write, $rule_id = null, $remove_list = false) {
	if (!begin_transaction())
		return false;
	$list = get_sales_pricelist($list_id, true);
	$current = $list ? hash('sha256', serialize($list)) : null;
	if ($list && ($remove_list || $rule_id !== null)) {
		$rules = sales_pricelist_rule_revisions($list_id)[$list_id] ?? array();
		$current = $remove_list ? hash('sha256', serialize(array($list, $rules))) : ($rules[$rule_id] ?? null);
	}
	if (!$current || $current !== $revision || !$write() || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return true;
}

/**
 * Get all rules for a specific pricelist.
 * 
 * @param int $pricelist_id Pricelist ID
 * @param bool $inactive Include inactive rules
 * @return array Array of rule records
 */
function get_pricelist_rules($pricelist_id, $inactive = false) {
	$sql = "SELECT * FROM ".TB_PREF."sales_pricelist_rules WHERE pricelist_id = ".db_escape($pricelist_id);
	
	if (!$inactive) {
		$sql .= " AND inactive = 0";
	}
	
	$sql .= " ORDER BY priority ASC, min_quantity ASC, id ASC";
	
	$result = db_query($sql, 'Pricelist rules cannot be retrieved');
	$rules = array();
	
	while ($row = db_fetch_assoc($result)) {
		if (!empty($row['custom_data'])) {
			$row['custom_data'] = json_decode($row['custom_data'], true);
		}
		$rules[] = $row;
	}
	
	return $rules;
}

/**
 * Compute the best price for an item using applicable pricelists and rules.
 * This is the core pricing engine function.
 * 
 * @param string $stock_id Item code
 * @param double $quantity Quantity ordered
 * @param int $customer_id Customer ID (debtor_no)
 * @param int $branch_code Branch code
 * @param int $sales_type Sales type ID
 * @param string $currency Currency code
 * @param string $date Current date (YYYY-MM-DD)
 * @return array Result with keys: 'price', 'base_price', 'discount_percent', 'applied_pricelist_id', 'rule_id'
 */
function compute_pricelist_price($stock_id, $quantity, $customer_id = 0, $branch_code = 0, 
	$sales_type = 0, $currency = '', $date = null) {
	
	if (!$date) {
		$date = Today();
	} elseif (preg_match('/^\d{4}-\d{2}-\d{2}$/D', $date)) {
		$date = sql2date($date);
	}
	
	// Initialize result with default (list price)
	$result = array(
		'price' => 0,
		'base_price' => 0,
		'discount_percent' => 0,
		'applied_pricelist_id' => 0,
		'rule_id' => 0,
		'source' => 'standard'  // 'pricelist' or 'standard'
	);
	
	// Get standard price first (fallback)
	$standard_price = get_price($stock_id, $currency, $sales_type, null, $date);
	$result['base_price'] = $standard_price;
	$result['price'] = $standard_price;
	
	// Check if advanced pricelists are enabled
	if (!get_company_pref('use_advanced_pricelists')) {
		return $result;
	}
	
	// Get applicable pricelists
	$pricelists = get_applicable_pricelists($customer_id, $branch_code, $sales_type, $currency, $date);
	
	if (empty($pricelists)) {
		return $result;
	}
	
	$rule_date = date2sql($date);
	$base_prices = array('list_price' => $standard_price,
		'cost' => get_unit_cost($stock_id) / get_exchange_rate_from_home_currency($currency, $date));
	// Find the best matching rule
	$best_price = $standard_price;
	$best_rule = null;
	$best_pricelist = null;
	
	foreach ($pricelists as $pricelist) {
		$rules = get_pricelist_rules($pricelist['id'], false);
		
		foreach ($rules as $rule) {
			if (!pricelist_rule_applies($rule, $stock_id, $quantity, $rule_date))
				continue;
			$computed_price = get_pricelist_rule_price($rule, $stock_id, $quantity, $base_prices, $rule_date, array($pricelist['id']));
			
			// Keep best price (lowest)
			if ($computed_price < $best_price) {
				$best_price = $computed_price;
				$best_rule = $rule;
				$best_pricelist = $pricelist;
			}
		}
	}
	
	// If a better price was found, update result
	if ($best_rule && $best_pricelist) {
		$result['price'] = $best_price;
		$result['applied_pricelist_id'] = $best_pricelist['id'];
		$result['rule_id'] = $best_rule['id'];
		$result['source'] = 'pricelist';
		$result['discount_percent'] = round(($standard_price - $best_price) / $standard_price * 100, 2);
	}
	
	// Fire hook to allow extensions to override/adjust price
	$price_context = array(
		'stock_id' => $stock_id,
		'customer_id' => $customer_id,
		'quantity' => $quantity,
		'branch_code' => $branch_code,
		'sales_type' => $sales_type,
		'currency' => $currency,
		'date' => $date
	);
	hook_invoke_all('sales_price_compute', $result, $price_context);
	
	hook_invoke_all('sales_price_override', $result['price'], $price_context);
	
	return $result;
}

/**
 * Does a pricelist rule cover this item, quantity and day?
 *
 * @param array  $rule      Row of sales_pricelist_rules
 * @param string $stock_id  Item code
 * @param float  $quantity  Quantity
 * @param string $rule_date Date (YYYY-MM-DD)
 * @return bool
 */
function pricelist_rule_applies($rule, $stock_id, $quantity, $rule_date) {
	return ($rule['stock_id'] === '' || (string)$rule['stock_id'] === (string)$stock_id)
		&& $quantity >= $rule['min_quantity']
		&& (is_null($rule['date_start']) || strtotime($rule_date) >= strtotime($rule['date_start']))
		&& (is_null($rule['date_end']) || strtotime($rule_date) <= strtotime($rule['date_end']));
}

/**
 * Price that one pricelist rule gives.
 *
 * @param array  $rule           Row of sales_pricelist_rules
 * @param string $stock_id       Item code
 * @param float  $quantity       Quantity
 * @param array  $base_prices    List price and cost of the item, both in the currency of the document
 * @param string $rule_date      Date (YYYY-MM-DD)
 * @param int[]  $visited        Pricelists on the way to this rule, so that two lists that name each other end
 * @return float
 */
function get_pricelist_rule_price($rule, $stock_id, $quantity, $base_prices, $rule_date, $visited) {
	$price = $base_prices['list_price'];

	if ($rule['base_price_type'] == 'cost') {
		$price = $base_prices['cost'];
	} else if ($rule['base_price_type'] == 'other_pricelist' && $rule['base_pricelist_id'] > 0) {
		$price = compute_pricelist_price_from_pricelist($stock_id, $quantity, $rule['base_pricelist_id'], $base_prices, $rule_date, $visited);
	}

	if ($rule['computation_type'] == 'fixed') {
		$price = $rule['fixed_price'];
	} else if ($rule['computation_type'] == 'percentage') {
		$price = $price * (1 - $rule['percentage'] / 100);
	}
	// 'formula' keeps the base price: such a rule is the base price plus the surcharge.

	$price += $rule['surcharge'];

	if ($rule['rounding'] > 0) {
		$price = round($price / $rule['rounding']) * $rule['rounding'];
	}

	return $price;
}

/**
 * Lowest price of one pricelist, for a rule that starts from it. Without a matching rule this is the list price.
 *
 * @param string $stock_id       Item code
 * @param float  $quantity       Quantity
 * @param int    $pricelist_id   Pricelist to use as base
 * @param array  $base_prices    List price and cost of the item, both in the currency of the document
 * @param string $rule_date      Date (YYYY-MM-DD)
 * @param int[]  $visited        Pricelists that led here
 * @return float
 */
function compute_pricelist_price_from_pricelist($stock_id, $quantity, $pricelist_id, $base_prices, $rule_date, $visited = array()) {
	$best_price = $base_prices['list_price'];
	if (in_array($pricelist_id, $visited))
		return $best_price;
	$visited[] = $pricelist_id;

	foreach (get_pricelist_rules($pricelist_id, false) as $rule) {
		if (pricelist_rule_applies($rule, $stock_id, $quantity, $rule_date))
			$best_price = min($best_price, get_pricelist_rule_price($rule, $stock_id, $quantity, $base_prices, $rule_date, $visited));
	}

	return $best_price;
}

/**
 * Pricelists that a rule of one pricelist can start from: every other active one with the same currency or for all currencies.
 *
 * @param int $pricelist_id Pricelist the rule belongs to
 * @param int $current_id   Base that is saved with the rule, offered even when it is inactive now
 * @return string[]         Names by id
 */
function get_base_pricelist_choices($pricelist_id, $current_id = 0) {
	$own = get_sales_pricelist($pricelist_id);
	$choices = array();
	foreach (get_sales_pricelists(true) as $pricelist)
		if ($pricelist['id'] != $pricelist_id && ($pricelist['id'] == $current_id || (!$pricelist['inactive']
			&& ($pricelist['currency'] == '' || $pricelist['currency'] == $own['currency']))))
			$choices[$pricelist['id']] = $pricelist['name'];

	return $choices;
}

/**
 * One rule of a pricelist.
 *
 * @param int $rule_id Rule id
 * @param int $pricelist_id Pricelist the rule must belong to
 * @return resource At most one full sales_pricelist_rules row
 */
function get_pricelist_rule($rule_id, $pricelist_id)
{
	return db_query(
		"SELECT * FROM ".TB_PREF."sales_pricelist_rules WHERE id = ".db_escape($rule_id)." AND pricelist_id = ".db_escape($pricelist_id),
		'Pricelist rule cannot be retrieved'
	);
}

/**
 * The query behind the branch choice of a pricelist rule (combo_input adds its own conditions).
 *
 * @return string SQL selecting branch_code, branch_name and inactive
 */
function get_pricelist_branch_choice_sql()
{
	return "SELECT branch_code, CONCAT(branch_ref, ' - ', br_name) AS branch_name, inactive FROM ".TB_PREF."cust_branch";
}
