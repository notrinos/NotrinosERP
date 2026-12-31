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

/**
 * Add a new sales discount program.
 *
 * @param string $name             Program name
 * @param string $program_type     Type: 'coupon','loyalty','automatic','volume'
 * @param string $date_start       Start date (YYYY-MM-DD) or empty
 * @param string $date_end         End date (YYYY-MM-DD) or empty
 * @param double $min_order_amount Minimum order amount to qualify
 * @param double $min_quantity     Minimum quantity to qualify
 * @param string $reward_type      Reward type: 'percentage_discount','fixed_discount','free_product','free_shipping'
 * @param double $reward_value     Discount value (% or fixed amount)
 * @param array  $options          Additional options array
 * @return int The new program ID
 */
function add_discount_program($name, $program_type, $date_start, $date_end,
	$min_order_amount, $min_quantity, $reward_type, $reward_value, $options = array()) {

	foreach (array('usage_limit', 'per_customer_limit', 'priority') as $field) {
		if (!isset($options[$field]))
			continue;
		$value = $options[$field];
		if (!is_numeric($value) || $value != (int)$value || $value > 2147483647
			|| $value < ($field === 'priority' ? -2147483648 : 0))
			return false;
	}
	$date_start_sql = (!empty($date_start)) ? "'".date2sql($date_start)."'" : 'NULL';
	$date_end_sql   = (!empty($date_end))   ? "'".date2sql($date_end)."'"   : 'NULL';

	$applicable_items      = isset($options['applicable_items'])      ? $options['applicable_items']      : '';
	$applicable_categories = isset($options['applicable_categories']) ? $options['applicable_categories'] : '';
	$applicable_customers  = isset($options['applicable_customers'])  ? $options['applicable_customers']  : '';
	$applicable_sales_types= isset($options['applicable_sales_types'])? $options['applicable_sales_types']: '';
	$reward_product_id     = isset($options['reward_product_id'])     ? $options['reward_product_id']     : '';
	$reward_max_amount     = isset($options['reward_max_amount'])     ? (float)$options['reward_max_amount'] : 0;
	$usage_limit           = isset($options['usage_limit'])           ? (int)$options['usage_limit']      : 0;
	$per_customer_limit    = isset($options['per_customer_limit'])    ? (int)$options['per_customer_limit']: 0;
	$stackable             = isset($options['stackable'])             ? (int)$options['stackable']        : 0;
	$priority              = isset($options['priority'])              ? (int)$options['priority']         : 10;
	$custom_data           = isset($options['custom_data'])           ? $options['custom_data']           : array();
	$custom_json           = is_string($custom_data) ? $custom_data : json_encode($custom_data);
	if (!is_string($custom_json))
		return false;

	$sql = "INSERT INTO ".TB_PREF."sales_discount_programs
		(name, program_type, status, date_start, date_end,
		 min_order_amount, min_quantity,
		 applicable_items, applicable_categories, applicable_customers, applicable_sales_types,
		 reward_type, reward_value, reward_product_id, reward_max_amount,
		 usage_limit, per_customer_limit, stackable, priority, inactive, custom_data)
		VALUES (
			".db_escape($name).",
			".db_escape($program_type).",
			'draft',
			".$date_start_sql.",
			".$date_end_sql.",
			".db_escape($min_order_amount).",
			".db_escape($min_quantity).",
			".db_escape($applicable_items).",
			".db_escape($applicable_categories).",
			".db_escape($applicable_customers).",
			".db_escape($applicable_sales_types).",
			".db_escape($reward_type).",
			".db_escape($reward_value).",
			".db_escape($reward_product_id).",
			".db_escape($reward_max_amount).",
			".db_escape($usage_limit).",
			".db_escape($per_customer_limit).",
			".db_escape($stackable).",
			".db_escape($priority).",
			0,
			".db_escape_json($custom_json)."
		)";

	// A fresh reference must be open on its axis; the stored bytes must equal the admitted payload.
	return sales_dimension_custody_write('sales_discount_programs', null, array('custom_data' => $custom_json), function() use ($sql) {
		return db_query($sql, 'Sales discount program cannot be added') ? db_insert_id() : false;
	});
}

/**
 * Update an existing sales discount program.
 *
 * @param int   $id          Program ID
 * @param array $update_data Associative array of fields to update
 * @return bool True on success
 */
function update_discount_program($id, $update_data) {
	foreach (array('usage_limit', 'per_customer_limit', 'priority') as $field) {
		if (!isset($update_data[$field]))
			continue;
		$value = $update_data[$field];
		if (!is_numeric($value) || $value != (int)$value || $value > 2147483647
			|| $value < ($field === 'priority' ? -2147483648 : 0))
			return false;
	}
	$allowed_string = array('name','program_type','status','applicable_items',
		'applicable_categories','applicable_customers','applicable_sales_types',
		'reward_type','reward_product_id','custom_data');
	$allowed_num = array('min_order_amount','min_quantity','reward_value','reward_max_amount',
		'usage_limit','usage_count','per_customer_limit','stackable','priority','inactive');
	$allowed_date = array('date_start','date_end');

	$set_clause = array();
	$next = array();
	foreach ($update_data as $field => $value) {
		if (in_array($field, $allowed_string)) {
			if ($field === 'custom_data') {
				$custom_json = is_array($value) ? json_encode($value) : $value;
				if (!is_string($custom_json))
					return false;
				$next['custom_data'] = $custom_json;
				$set_clause[] = "$field = ".db_escape_json($custom_json);
			} else
				$set_clause[] = "$field = ".db_escape($value);
		} elseif (in_array($field, $allowed_num)) {
			$set_clause[] = "$field = ".db_escape($value);
		} elseif (in_array($field, $allowed_date)) {
			$set_clause[] = "$field = ".(!empty($value) ? "'".date2sql($value)."'" : 'NULL');
		}
	}

	if (empty($set_clause))
		return true;

	$sql = "UPDATE ".TB_PREF."sales_discount_programs SET "
		.implode(", ", $set_clause)
		." WHERE id = ".db_escape($id);
	// Updates that omit custom_data must leave the retained bytes untouched.
	return sales_dimension_custody_write('sales_discount_programs', $id, $next, function() use ($sql) {
		return db_query($sql, 'Sales discount program cannot be updated') ? true : false;
	}) ? true : false;
}

/**
 * Delete a discount program. Only allowed when status is 'draft'.
 *
 * @param int $id Program ID
 * @return bool True on success, false if not allowed
 */
function delete_discount_program($id) {
	$prog = get_discount_program($id);
	if (!$prog || $prog['status'] !== 'draft')
		return false;
	// Refused while the program or any of its coupons retains a Dimension reference.
	return sales_discount_program_dimension_remove($id);
}

/**
 * Retrieve a single discount program by ID.
 *
 * @param int $id Program ID
 * @return array|false Row array or false
 */
function get_discount_program($id) {
	$sql = "SELECT * FROM ".TB_PREF."sales_discount_programs WHERE id = ".db_escape($id);
	$result = db_query($sql, 'Cannot get sales discount program');
	return db_fetch($result);
}

/**
 * Retrieve all discount programs.
 *
 * @param bool $active_only When true, return only active (status='active') programs
 * @return resource DB result
 */
function get_discount_programs($active_only = true) {
	$where = $active_only ? "WHERE status = 'active' AND inactive = 0" : "WHERE 1=1";
	$sql = "SELECT * FROM ".TB_PREF."sales_discount_programs ".$where." ORDER BY priority ASC, name ASC";
	return db_query($sql, 'Cannot get sales discount programs');
}

/**
 * Retrieve programs applicable to a given order context.
 * Returns programs matching customer, sales_type, date and order amount.
 *
 * @param int    $debtor_no    Customer debtor number
 * @param int    $sales_type   Sales type ID
 * @param string $date         Order date (YYYY-MM-DD or display format)
 * @param double $order_amount Order gross total before discounts
 * @param array  $items        Array of ['stock_id'=>'', 'qty'=>0, 'category_id'=>'']
 * @return array Array of matching program rows
 */
function get_applicable_programs($debtor_no, $sales_type, $date, $order_amount, $items = array()) {
	$date_sql = date2sql($date);

	$sql = "SELECT * FROM ".TB_PREF."sales_discount_programs
		WHERE status = 'active'
		  AND inactive = 0
		  AND (date_start IS NULL OR date_start <= ".db_escape($date_sql).")
		  AND (date_end   IS NULL OR date_end   >= ".db_escape($date_sql).")
		  AND (usage_limit = 0 OR usage_count < usage_limit)
		ORDER BY priority ASC, name ASC";

	$result = db_query($sql, 'Cannot get applicable discount programs');
	$matching = array();

	while ($prog = db_fetch($result)) {
		// Check minimum order amount
		if ($prog['min_order_amount'] > 0 && $order_amount < $prog['min_order_amount'])
			continue;

		// Check customer restriction
		if (!empty($prog['applicable_customers'])) {
			$allowed_customers = array_map('intval', explode(',', $prog['applicable_customers']));
			if (!in_array((int)$debtor_no, $allowed_customers))
				continue;
		}

		// Check sales type restriction
		if (!empty($prog['applicable_sales_types'])) {
			$allowed_types = array_map('intval', explode(',', $prog['applicable_sales_types']));
			if (!in_array((int)$sales_type, $allowed_types))
				continue;
		}

		// Check item or category restriction (if any items passed)
		if (!empty($prog['applicable_items']) && !empty($items)) {
			$allowed_items = array_map('trim', explode(',', $prog['applicable_items']));
			$item_match = false;
			foreach ($items as $item) {
				if (in_array($item['stock_id'], $allowed_items)) {
					$item_match = true;
					break;
				}
			}
			if (!$item_match)
				continue;
		}

		if (!empty($prog['applicable_categories']) && !empty($items)) {
			$allowed_cats = array_map('trim', explode(',', $prog['applicable_categories']));
			$cat_match = false;
			foreach ($items as $item) {
				if (!empty($item['category_id']) && in_array($item['category_id'], $allowed_cats)) {
					$cat_match = true;
					break;
				}
			}
			if (!$cat_match)
				continue;
		}

		$matching[] = $prog;
	}

	return $matching;
}

// ============================================================================
// COUPON FUNCTIONS
// ============================================================================

/**
 * Generate coupon codes for a discount program.
 *
 * @param int    $program_id  Program ID
 * @param int    $count       Number of coupons to generate
 * @param string $prefix      Optional prefix for code
 * @param int    $debtor_no   0 = generic; >0 = customer-specific
 * @param string $valid_from  Start date (optional)
 * @param string $valid_until Expiry date (optional)
 * @param int    $usage_limit Max uses per coupon (default 1)
 * @return int Number of coupons created
 */
function generate_coupons($program_id, $count, $prefix = '', $debtor_no = 0,
	$valid_from = '', $valid_until = '', $usage_limit = 1) {

	foreach (array($count, $usage_limit) as $number)
		if (!is_numeric($number) || $number < 1 || $number > 2147483647 || (int)$number != $number)
			return 0;
	$created = 0;
	if (!begin_transaction())
		return 0;
	$valid_from_sql  = (!empty($valid_from))  ? "'".date2sql($valid_from)."'"  : 'NULL';
	$valid_until_sql = (!empty($valid_until)) ? "'".date2sql($valid_until)."'" : 'NULL';

	for ($i = 0; $i < $count; $i++) {
		$code = strtoupper($prefix . substr(md5(uniqid(mt_rand(), true)), 0, 8));
		// Ensure uniqueness
		$check = db_query("SELECT id FROM ".TB_PREF."sales_coupons WHERE code = ".db_escape($code));
		if (db_num_rows($check) > 0) {
			cancel_transaction();
			return 0;
		}

		$sql = "INSERT INTO ".TB_PREF."sales_coupons
			(code, program_id, debtor_no, valid_from, valid_until, usage_limit, is_active)
			VALUES (
				".db_escape($code).",
				".db_escape($program_id).",
				".db_escape($debtor_no).",
				".$valid_from_sql.",
				".$valid_until_sql.",
				".db_escape($usage_limit).",
				1
			)";
		if (!sales_dimension_custody_write('sales_coupons', null, array('custom_data' => null), function() use ($sql) {
			return db_query($sql, 'Coupon cannot be inserted') ? db_insert_id() : false;
		})) {
			// A refused birth unwinds the whole batch.
			cancel_transaction();
			return 0;
		}
		$created++;
	}
	if (!commit_transaction()) {
		cancel_transaction();
		return 0;
	}
	return $created;
}

/**
 * Validate a coupon code against a customer and date.
 *
 * @param string $code      Coupon code
 * @param int    $debtor_no Customer debtor number
 * @param string $date      Check date (display format or YYYY-MM-DD)
 * @param bool   $lock      Read the current rows under lock inside a posting transaction
 * @param int    $reserved  Uses already counted for the quotation being converted
 * @return array ['valid'=>bool, 'program'=>row|null, 'coupon'=>row|null, 'message'=>string]
 */
function validate_coupon($code, $debtor_no, $date, $lock = false, $reserved = 0) {
	$result = array('valid' => false, 'program' => null, 'coupon' => null, 'message' => '');

	// Allow hook to override validation
	hook_invoke_all('sales_coupon_validate', $result, array('code' => $code, 'debtor_no' => $debtor_no));
	if (!$lock && $result['valid'])
		return $result; // hook already resolved it
	$result['valid'] = false;

	$date_sql = date2sql($date);

	$sql = "SELECT c.*, p.name AS program_name, p.status AS prog_status,
			p.reward_type, p.reward_value, p.reward_max_amount,
			p.min_order_amount, p.inactive AS prog_inactive,
			p.per_customer_limit, p.stackable, p.date_start, p.date_end,
			p.usage_count AS program_count, p.usage_limit AS program_limit
		FROM ".TB_PREF."sales_coupons c
		JOIN ".TB_PREF."sales_discount_programs p ON p.id = c.program_id
		WHERE c.code = ".db_escape($code).($lock ? ' FOR UPDATE' : '');
	$res = db_query($sql, 'Cannot validate coupon');
	$coupon = db_fetch($res);

	if (!$coupon) {
		$result['message'] = _('Coupon code not found.');
		return $result;
	}

	if (!$coupon['is_active']) {
		$result['message'] = _('This coupon is no longer active.');
		return $result;
	}

	if ($coupon['prog_status'] !== 'active' || $coupon['prog_inactive']) {
		$result['message'] = _('The promotion associated with this coupon is not active.');
		return $result;
	}

	if (($coupon['date_start'] && $coupon['date_start'] > $date_sql)
		|| ($coupon['date_end'] && $coupon['date_end'] < $date_sql)
		|| ($coupon['program_limit'] > 0 && $coupon['program_count'] - $reserved >= $coupon['program_limit'])) {
		$result['message'] = _('This promotion is outside its validity period or has reached its limit.');
		return $result;
	}

	if ($coupon['valid_from'] !== null && $coupon['valid_from'] > $date_sql) {
		$result['message'] = _('This coupon is not yet valid.');
		return $result;
	}

	if ($coupon['valid_until'] !== null && $coupon['valid_until'] < $date_sql) {
		$result['message'] = _('This coupon has expired.');
		return $result;
	}

	if ($coupon['usage_limit'] > 0 && $coupon['usage_count'] - $reserved >= $coupon['usage_limit']) {
		$result['message'] = _('This coupon has reached its usage limit.');
		return $result;
	}

	// Check per-customer limit
	if ($coupon['per_customer_limit'] > 0) {
		$used_sql = "SELECT COUNT(*) AS cnt FROM ".TB_PREF."sales_discount_usage
			WHERE program_id = ".db_escape($coupon['program_id'])."
			  AND debtor_no  = ".db_escape($debtor_no).($lock ? ' FOR UPDATE' : '');
		$used_res = db_query($used_sql, 'Cannot check coupon usage');
		$used_row = db_fetch($used_res);
		if ($used_row['cnt'] - $reserved >= $coupon['per_customer_limit']) {
			$result['message'] = _('You have already used this coupon the maximum number of times.');
			return $result;
		}
	}

	// Check debtor restriction (0 = generic)
	if ($coupon['debtor_no'] > 0 && (int)$coupon['debtor_no'] !== (int)$debtor_no) {
		$result['message'] = _('This coupon is not valid for your account.');
		return $result;
	}

	$result['valid']   = true;
	$result['coupon']  = $coupon;
	$result['program'] = $lock ? $coupon : get_discount_program($coupon['program_id']);
	$result['message'] = _('Coupon is valid.');
	return $result;
}

/**
 * Record coupon redemption and increment usage counters.
 * Call this after the transaction is committed.
 *
 * @param string $code       Coupon code
 * @param int    $debtor_no  Customer debtor number
 * @param int    $trans_type Transaction type constant (ST_*)
 * @param int    $trans_no   Transaction number
 * @param double $amount     Discount amount actually applied
 * @return void
 */
function redeem_coupon($code, $debtor_no, $trans_type, $trans_no, $amount) {
	$sql = "SELECT id, program_id FROM ".TB_PREF."sales_coupons WHERE code = ".db_escape($code);
	$res = db_query($sql, 'Cannot get coupon for redemption');
	$coupon = db_fetch($res);
	if (!$coupon)
		return;

	if (!begin_transaction())
		return;
	// Increment coupon usage count without touching retained metadata
	$usage_sql = "UPDATE ".TB_PREF."sales_coupons SET usage_count = usage_count + 1 WHERE id = ".db_escape($coupon['id']);
	if (!sales_dimension_custody_write('sales_coupons', $coupon['id'], array(), function() use ($usage_sql) {
		return db_query($usage_sql, 'Cannot update coupon usage count') ? true : false;
	})) {
		cancel_transaction();
		return;
	}

	// Record usage
	record_discount_usage($coupon['program_id'], $coupon['id'], $debtor_no, $trans_type, $trans_no, $amount);
	commit_transaction();
}

// ============================================================================
// AUTOMATIC DISCOUNT CALCULATION
// ============================================================================

/**
 * Calculate automatic discounts applicable to a Cart object.
 * Returns an array of discount entries sorted by priority.
 * Only 'automatic' and 'volume' type programs are evaluated here.
 *
 * @param object $cart Cart instance
 * @return array Array of ['program_id'=>, 'name'=>, 'reward_type'=>, 'reward_value'=>, 'discount_amount'=>, 'stackable'=>]
 */
function calculate_automatic_discounts(&$cart) {
	$discounts = array();

	if (empty(get_company_pref('use_discount_programs')))
		return $discounts;

	$date = $cart->document_date ? $cart->document_date : today();
	$date_sql = date2sql($date);
	$order_amount = $cart->get_items_total();

	// Build items list for category/item checks
	$items = array();
	foreach ($cart->line_items as $line) {
		$items[] = array('stock_id' => $line->stock_id, 'qty' => $line->quantity, 'category_id' => '');
	}

	$programs = get_applicable_programs(
		$cart->customer_id,
		$cart->sales_type,
		$date,
		$order_amount,
		$items
	);

	foreach ($programs as $prog) {
		// Only automatic & volume types are evaluated without coupon entry
		if (!in_array($prog['program_type'], array('automatic', 'volume')))
			continue;

		$discount_amount = _compute_discount_amount($prog, $order_amount);
		if ($discount_amount <= 0)
			continue;

		$discounts[] = array(
			'program_id'      => $prog['id'],
			'name'            => $prog['name'],
			'reward_type'     => $prog['reward_type'],
			'reward_value'    => $prog['reward_value'],
			'discount_amount' => $discount_amount,
			'stackable'       => (bool)$prog['stackable'],
			'coupon_code'     => '',
			'coupon_id'       => 0,
		);
	}

	hook_invoke_all('sales_discount_calculate', $discounts, $cart);

	return $discounts;
}

/**
 * Apply a specific discount program (or coupon) to a Cart.
 * Validates conditions, computes amount, and updates cart->applied_discounts.
 *
 * @param object $cart        Cart instance (passed by reference)
 * @param int    $program_id  Discount program ID
 * @param string $coupon_code Coupon code (empty for automatic programs)
 * @return array ['success'=>bool, 'message'=>string, 'discount_amount'=>double]
 */
function apply_discount_to_cart(&$cart, $program_id, $coupon_code = '') {
	$prog = get_discount_program($program_id);
	if (!$prog)
		return array('success' => false, 'message' => _('Discount program not found.'), 'discount_amount' => 0);

	hook_invoke_all('sales_discount_before_apply', $prog, $cart);

	$order_amount = $cart->get_items_total();

	// Validate coupon if required
	$coupon_row = null;
	$coupon_id  = 0;
	if (!empty($coupon_code)) {
		$validation = validate_coupon($coupon_code, $cart->customer_id, $cart->document_date ? $cart->document_date : today());
		if (!$validation['valid'])
			return array('success' => false, 'message' => $validation['message'], 'discount_amount' => 0);
		$coupon_row = $validation['coupon'];
		$coupon_id  = $coupon_row['id'];
		if ((int)$coupon_row['program_id'] !== (int)$program_id || $order_amount < $coupon_row['min_order_amount'])
			return array('success'=>false, 'message'=>_('The minimum order amount for this coupon has not been reached.'), 'discount_amount'=>0);
		foreach ($cart->applied_discounts as $applied)
			if ((int)($applied['coupon_id'] ?? 0) === (int)$coupon_id)
				return array('success'=>false, 'message'=>_('This coupon is already applied.'), 'discount_amount'=>0);
	}

	// Check non-stackable conflict
	if (!$prog['stackable'] && !empty($cart->applied_discounts)) {
		// Check if any non-stackable discount already applied
		foreach ($cart->applied_discounts as $applied) {
			if (!$applied['stackable'])
				return array('success' => false, 'message' => _('A non-stackable discount is already applied.'), 'discount_amount' => 0);
		}
	}

	$discount_amount = _compute_discount_amount($prog, $order_amount);

	if ($discount_amount <= 0)
		return array('success' => false, 'message' => _('Discount conditions not met.'), 'discount_amount' => 0);

	// Add to cart's applied discounts list
	$cart->applied_discounts[] = array(
		'program_id'      => $program_id,
		'name'            => $prog['name'],
		'reward_type'     => $prog['reward_type'],
		'reward_value'    => $prog['reward_value'],
		'discount_amount' => $discount_amount,
		\Notrinos\Sales\PromotionTax::MARK => true,
		'stackable'       => (bool)$prog['stackable'],
		'coupon_code'     => $coupon_code,
		'coupon_id'       => $coupon_id,
	);

	if (!empty($coupon_code))
		$cart->coupon_code = $coupon_code;

	hook_invoke_all('sales_discount_after_apply', $program_id, $cart);

	return array('success' => true, 'message' => _('Discount applied.'), 'discount_amount' => $discount_amount);
}

// ============================================================================
// DISCOUNT USAGE RECORDING
// ============================================================================

/**
 * Record a discount program usage entry in 0_sales_discount_usage.
 * Also increments the program usage_count.
 *
 * @param int    $program_id  Discount program ID
 * @param int    $coupon_id   Coupon row ID (0 if not a coupon discount)
 * @param int    $debtor_no   Customer debtor number
 * @param int    $trans_type  Transaction type (ST_* constant)
 * @param int    $trans_no    Transaction number
 * @param double $amount      Discount amount applied
 * @return void
 */
function record_discount_usage($program_id, $coupon_id, $debtor_no, $trans_type, $trans_no, $amount) {
	$sql = "INSERT INTO ".TB_PREF."sales_discount_usage
		(program_id, coupon_id, debtor_no, trans_type, trans_no, discount_amount, applied_date)
		VALUES (
			".db_escape($program_id).",
			".db_escape($coupon_id).",
			".db_escape($debtor_no).",
			".db_escape($trans_type).",
			".db_escape($trans_no).",
			".db_escape($amount).",
			NOW()
		)";
	db_query($sql, 'Cannot record discount usage');

	// Increment program usage_count (a program that no longer exists keeps its legacy no-op)
	$exists = db_query("SELECT id FROM ".TB_PREF."sales_discount_programs WHERE id = ".db_escape($program_id)." FOR UPDATE");
	if (!$exists || db_num_rows($exists) !== 1)
		return;
	$usage_sql = "UPDATE ".TB_PREF."sales_discount_programs SET usage_count = usage_count + 1
		WHERE id = ".db_escape($program_id);
	sales_dimension_custody_write('sales_discount_programs', $program_id, array(), function() use ($usage_sql) {
		return db_query($usage_sql, 'Cannot update discount program usage count') ? true : false;
	}) or dimension_financial_reference_failure();
}

/**
 * Get the discount usage report between two dates.
 *
 * @param string $date_from  From date (display format)
 * @param string $date_to    To date (display format)
 * @param int    $program_id Filter by program (0 = all)
 * @return resource DB result
 */
function get_discount_usage_report($date_from, $date_to, $program_id = 0) {
	$from_sql = date2sql($date_from);
	$to_sql   = date2sql($date_to);

	$where_prog = ($program_id > 0) ? " AND u.program_id = ".db_escape($program_id) : '';

	$sql = "SELECT u.id, u.program_id, u.coupon_id, u.debtor_no, u.trans_type, u.trans_no,
		u.discount_amount, u.applied_date,
		p.name AS program_name, p.program_type,
		c.code AS coupon_code,
		d.name AS customer_name
	FROM ".TB_PREF."sales_discount_usage u
	LEFT JOIN ".TB_PREF."sales_discount_programs p ON p.id = u.program_id
	LEFT JOIN ".TB_PREF."sales_coupons c ON c.id = u.coupon_id
	LEFT JOIN ".TB_PREF."debtors_master d ON d.debtor_no = u.debtor_no
	WHERE DATE(u.applied_date) >= ".db_escape($from_sql)."
	  AND DATE(u.applied_date) <= ".db_escape($to_sql)."
	".$where_prog."
	ORDER BY u.applied_date DESC";

	return db_query($sql, 'Cannot get discount usage report');
}

// ============================================================================
// HELPER FUNCTIONS
// ============================================================================

/**
 * Compute the discount amount from a program row given an order total.
 *
 * @param array  $prog         Program row from DB
 * @param double $order_amount Gross order total
 * @return double Computed discount amount (>= 0)
 */
function _compute_discount_amount($prog, $order_amount) {
	switch ($prog['reward_type']) {
		case 'percentage_discount':
			$amount = $order_amount * ($prog['reward_value'] / 100.0);
			if ($prog['reward_max_amount'] > 0 && $amount > $prog['reward_max_amount'])
				$amount = $prog['reward_max_amount'];
			return round($amount, user_price_dec());

		case 'fixed_discount':
			return min($prog['reward_value'], $order_amount);

		case 'free_shipping':
			// Caller handles free_shipping; return 0 here (no monetary amount computed)
			return 0;

		case 'free_product':
			// Free product is handled by adding a line with zero price; return 0 here
			return 0;

		default:
			return 0;
	}
}

/**
 * Get all coupons for a given program.
 *
 * @param int  $program_id Program ID
 * @param bool $active_only When true, return only active coupons
 * @return resource DB result
 */
function get_coupons_for_program($program_id, $active_only = false) {
	$where_active = $active_only ? " AND is_active = 1" : '';
	$sql = "SELECT c.*, d.name AS customer_name
		FROM ".TB_PREF."sales_coupons c
		LEFT JOIN ".TB_PREF."debtors_master d ON d.debtor_no = c.debtor_no
		WHERE c.program_id = ".db_escape($program_id)."
		".$where_active."
		ORDER BY c.id ASC";
	return db_query($sql, 'Cannot get coupons for program');
}

/**
 * Get the total discount amount from all entries in cart->applied_discounts.
 *
 * @param object $cart Cart instance
 * @return double Sum of all applied discount amounts
 */
function get_cart_total_discount(&$cart) {
	$total = 0;
	if (!empty($cart->applied_discounts)) {
		foreach ($cart->applied_discounts as $d)
			$total += $d['discount_amount'];
	}
	return $total;
}

/**
 * Merge the cart's discount state into an existing custom_data payload.
 *
 * @param mixed  $existing_custom_data Existing JSON string or array payload
 * @param object $cart                 Cart instance
 * @return array Merged custom_data array
 */
function get_discount_custom_data_for_save($existing_custom_data, &$cart) {
	$data = array();

	if (is_array($existing_custom_data))
		$data = $existing_custom_data;
	elseif (!empty($existing_custom_data)) {
		$decoded = json_decode($existing_custom_data, true);
		if (is_array($decoded))
			$data = $decoded;
	}

	$data['sales_discount_state'] = array(
		'coupon_code' => isset($cart->coupon_code) ? (string) $cart->coupon_code : '',
		'applied_discounts' => !empty($cart->applied_discounts) && is_array($cart->applied_discounts)
			? array_values($cart->applied_discounts)
			: array(),
	);

	return $data;
}

/**
 * Build a SQL-safe JSON literal for discount custom_data columns.
 *
 * JSON must bypass db_escape() because that path HTML-encodes quotes,
 * which breaks json_valid() constraints on runtime tables.
 *
 * @param mixed  $existing_custom_data Existing JSON string or array payload
 * @param object $cart                 Cart instance
 * @return string SQL literal including surrounding quotes
 */
function get_discount_custom_data_sql_value($existing_custom_data, &$cart) {
	$json = json_encode(get_discount_custom_data_for_save($existing_custom_data, $cart));

	if (!is_string($json) || $json === '')
		$json = '{}';

	return "'" . db_escape_function($json) . "'";
}

/**
 * Restore cart discount state from a custom_data payload.
 *
 * @param object $cart             Cart instance
 * @param mixed  $raw_custom_data  Existing JSON string or array payload
 * @return void
 */
function restore_cart_discount_state(&$cart, $raw_custom_data) {
	$data = array();

	if (is_array($raw_custom_data))
		$data = $raw_custom_data;
	elseif (!empty($raw_custom_data)) {
		$decoded = json_decode($raw_custom_data, true);
		if (is_array($decoded))
			$data = $decoded;
	}

	if (isset($data['sales_discount_state']) && is_array($data['sales_discount_state']))
		$data = $data['sales_discount_state'];

	$cart->coupon_code = isset($data['coupon_code']) ? (string) $data['coupon_code'] : '';
	$cart->applied_discounts = isset($data['applied_discounts']) && is_array($data['applied_discounts'])
		? array_values($data['applied_discounts'])
		: array();
}

/**
 * Record applied cart discounts for a posted document, skipping duplicates.
 *
 * @param object $cart       Cart instance
 * @param int    $trans_type Transaction type
 * @param int    $trans_no   Transaction number
 * @return void
 */
function record_cart_discount_usage(&$cart, $trans_type, $trans_no) {
	if (empty($cart->applied_discounts) || !$trans_no)
		return;

	foreach ($cart->applied_discounts as $discount_entry) {
		$program_id = isset($discount_entry['program_id']) ? (int) $discount_entry['program_id'] : 0;
		$coupon_id = isset($discount_entry['coupon_id']) ? (int) $discount_entry['coupon_id'] : 0;
		$amount = isset($discount_entry['discount_amount']) ? (float) $discount_entry['discount_amount'] : 0;

		if ($program_id <= 0 || $amount <= 0)
			continue;

		$sql = "SELECT COUNT(*) AS existing_count
			FROM ".TB_PREF."sales_discount_usage
			WHERE program_id = ".db_escape($program_id)."
				AND coupon_id = ".db_escape($coupon_id)."
				AND trans_type = ".db_escape($trans_type)."
				AND trans_no = ".db_escape($trans_no)." FOR UPDATE";
		$result = db_query($sql, 'Cannot validate existing discount usage');
		$row = db_fetch($result);

		if (!empty($row['existing_count']))
			continue;

		// The quotation already counted this promotion. The order takes that use over.
		$reserved = sales_quotation_discount_use($cart, $discount_entry, true);
		if ($reserved) {
			if (($coupon_id || !empty($discount_entry['coupon_code'])) && !sales_cart_coupon_is_current($cart, $discount_entry, true))
				dimension_financial_reference_failure();
			if (!db_query("UPDATE ".TB_PREF."sales_discount_usage SET trans_type=".(int)$trans_type.", trans_no=".(int)$trans_no.",
					discount_amount=".db_escape($amount).", applied_date=NOW() WHERE id=".$reserved, 'Cannot carry discount usage to the order'))
				dimension_financial_reference_failure();
			continue;
		}

		if ($coupon_id || !empty($discount_entry['coupon_code'])) {
			if (!sales_cart_coupon_is_current($cart, $discount_entry, true))
				dimension_financial_reference_failure();
			$sql = "UPDATE ".TB_PREF."sales_coupons SET usage_count = usage_count + 1 WHERE id = ".$coupon_id."
				AND (usage_limit = 0 OR usage_count < usage_limit)";
			if (!sales_dimension_custody_write('sales_coupons', $coupon_id, array(), function() use ($sql) {
				return db_query($sql, 'Cannot record coupon use') && db_num_affected_rows() === 1;
			}))
				dimension_financial_reference_failure();
		}
		record_discount_usage($program_id, $coupon_id, $cart->customer_id, $trans_type, $trans_no, $amount);
	}
}

/**
 * Find the use that a quotation recorded for the promotion now being ordered.
 *
 * @param object $cart  New sales order that may come from a quotation
 * @param array  $entry Applied discount
 * @param bool   $lock  Lock the usage row for the posting transaction
 * @return int Usage row, or 0 when the order must count its own use
 */
function sales_quotation_discount_use($cart, $entry, $lock)
{
	if (($cart->trans_type ?? null) != ST_SALESORDER || empty($cart->src_docs) || !is_array($cart->src_docs))
		return 0;
	$result = db_query("SELECT id FROM ".TB_PREF."sales_discount_usage WHERE trans_type=".ST_SALESQUOTE."
		AND trans_no IN (".implode(',', array_map('intval', array_keys($cart->src_docs))).")
		AND program_id=".(int)($entry['program_id'] ?? 0)." AND coupon_id=".(int)($entry['coupon_id'] ?? 0)."
		AND debtor_no=".(int)$cart->customer_id." ORDER BY id LIMIT 1".($lock ? ' FOR UPDATE' : ''),
		'Cannot check the quotation discount usage');
	$row = $result ? db_fetch($result) : false;
	return $row ? (int)$row['id'] : 0;
}

/** Verify the reviewed coupon identity and reward against the current cart and program. */
function sales_cart_coupon_is_current($cart, $entry, $lock)
{
	if ($lock && empty($GLOBALS['transaction_level']))
		return false;
	$validation = validate_coupon($entry['coupon_code'] ?? '', $cart->customer_id, $cart->document_date, $lock,
		sales_quotation_discount_use($cart, $entry, $lock) ? 1 : 0);
	if (!$validation['valid'])
		return false;
	$coupon = $validation['coupon'];
	$items = $cart->get_items_total();
	return (int)$coupon['id'] === (int)($entry['coupon_id'] ?? 0)
		&& (int)$coupon['program_id'] === (int)$entry['program_id']
		&& $items >= $coupon['min_order_amount']
		&& (float)_compute_discount_amount($coupon, $items) === (float)$entry['discount_amount'];
}

/** A pending submission must still qualify, but reserves no coupon use. */
function sales_cart_coupons_are_current($cart, $lock = false)
{
	foreach ($cart->applied_discounts ?? array() as $entry)
		if ((!empty($entry['coupon_id']) || !empty($entry['coupon_code']))
			&& !sales_cart_coupon_is_current($cart, $entry, $lock))
			return false;
	return true;
}


/**
 * Split the saved promotion by net merchandise value. Keep freight and tax out
 * of the ratio. The last posting takes the actual unallocated minor units.
 */
function sales_promotion_share($approved, $basis, $portion, $remaining, $used, $precision)
{
	$balance = round($approved - $used, $precision);
	if ($basis <= 0 || $portion <= 0 || $balance <= 0)
		return 0;
	if ($remaining - $portion < 0.00000001)
		return $balance;
	return min($balance, round($approved * $portion / $basis, $precision));
}

/**
 * Read each source independently, including for a combined delivery invoice.
 * Only the posting path locks the source. Re-edits exclude their old quantities
 * and amounts. Voided documents have zero quantity and zero header discount.
 */
function sales_fulfillment_discounts($cart, $type, $lock = false)
{
	$entries = array();
	if (empty($cart->src_docs) || ($type == ST_SALESINVOICE && $cart->is_prepaid()))
		return $entries;

	$order = $type == ST_CUSTDELIVERY;
	$parent = get_parent_type($type);
	$numbers = is_array($cart->src_docs) ? array_keys($cart->src_docs) : array($cart->src_docs);
	sort($numbers, SORT_NUMERIC);
	$current = is_array($cart->trans_no) ? key($cart->trans_no) : $cart->trans_no;
	$quantities = array();
	foreach ($cart->line_items as $line) {
		$id = (int)$line->src_id;
		$quantities[$id] = ($quantities[$id] ?? 0) + $line->qty_dispatched;
	}
	$suffix = $lock ? ' FOR UPDATE' : '';
	foreach ($numbers as $number) {
		$number = (int)$number;
		$sql = $order
			? 'SELECT custom_data FROM '.TB_PREF.'sales_orders WHERE trans_type='.$parent.' AND order_no='.$number
			: 'SELECT ov_discount,custom_data,order_ FROM '.TB_PREF.'debtor_trans WHERE type='.$parent.' AND trans_no='.$number;
		$row = db_fetch(db_query($sql.' AND debtor_no='.(int)$cart->customer_id.$suffix, 'Could not read promotion source'));
		if (!$row)
			continue;
		$source = new stdClass();
		if ($type == ST_SALESINVOICE) { // a delivery stores the amount only, the tax rule is that of its order
			$rule = db_fetch(db_query('SELECT custom_data FROM '.TB_PREF.'sales_orders WHERE trans_type='.ST_SALESORDER
				.' AND order_no='.(int)$row['order_'], 'Could not read the promotion of the order'));
			$row['custom_data'] = $rule ? $rule['custom_data'] : null;
		}
		restore_cart_discount_state($source, $row['custom_data']);
		$approved = $order ? get_cart_total_discount($source) : -(float)$row['ov_discount'];
		if ($approved <= 0)
			continue;

		$sql = 'SELECT id, quantity, unit_price, discount_percent FROM '.TB_PREF.($order
			? 'sales_order_details WHERE trans_type='.$parent.' AND order_no='.$number
			: 'debtor_trans_details WHERE debtor_trans_type='.$parent.' AND debtor_trans_no='.$number);
		$rows = db_query($sql.' ORDER BY id'.$suffix, 'Could not read promotion lines');
		$basis = $portion = $used = 0;
		$prices = array();
		while ($line = db_fetch($rows)) {
			$id = (int)$line['id'];
			$price = $line['unit_price'] * (1 - $line['discount_percent']);
			if ($price <= 0 || $line['quantity'] <= 0)
				continue;
			$prices[$id] = $price;
			$basis += $price * $line['quantity'];
			$portion += $price * ($quantities[$id] ?? 0);
		}
		if (!$prices || $portion <= 0)
			continue;

		$rows = db_query('SELECT h.trans_no,h.ov_discount,h.custom_data,d.src_id,d.quantity FROM '
			.TB_PREF.'debtor_trans_details d JOIN '.TB_PREF.'debtor_trans h ON h.type=d.debtor_trans_type
			AND h.trans_no=d.debtor_trans_no WHERE h.type='.(int)$type.' AND h.debtor_no='.(int)$cart->customer_id
			.' AND h.trans_no<>'.(int)$current.' AND d.quantity>0 AND d.src_id IN ('.implode(',', array_keys($prices)).')'
			.$suffix, 'Could not reconcile prior promotion allocations');
		$remaining = $basis;
		$seen = array();
		while ($prior = db_fetch($rows)) {
			$remaining -= $prior['quantity'] * $prices[$prior['src_id']];
			if (isset($seen[$prior['trans_no']]))
				continue;
			$seen[$prior['trans_no']] = true;
			if ($type == ST_SALESINVOICE) {
				$previous = new stdClass();
				restore_cart_discount_state($previous, $prior['custom_data']);
				foreach ($previous->applied_discounts as $allocation)
					if (($allocation['delivery_no'] ?? 0) == $number)
						$used += $allocation['discount_amount'];
			} else {
				$used -= $prior['ov_discount'];
			}
		}
		$share = sales_promotion_share($approved, $basis, $portion, $remaining, $used, user_price_dec());
		if ($share > 0)
			$entries = array_merge($entries, \Notrinos\Sales\PromotionTax::follow($share, $source->applied_discounts,
				array('name'=>_('Promotion discount'), 'reward_type'=>'fixed_discount',
				'coupon_code'=>'', 'program_id'=>0, 'coupon_id'=>0, 'source_lines'=>array_keys($prices),
				'delivery_no'=>$type == ST_SALESINVOICE ? $number : 0), user_price_dec()));
	}
	return $entries;
}
