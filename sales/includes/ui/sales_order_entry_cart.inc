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

/** Cart setup and form transfer used by Sales Order Entry. */

/** Apply submitted Sales document fields to the active session cart. */
function copy_to_cart() {
	$cart = &$_SESSION['Items'];

	$cart->reference = get_post('ref');
	$cart->Comments =  $_POST['Comments'];
	$cart->document_date = $_POST['OrderDate'];
	$newpayment = false;

	if (isset($_POST['payment']) && ($cart->payment != $_POST['payment'])) {
		$cart->payment = $_POST['payment'];
		$cart->payment_terms = payment_terms_entity::find($_POST['payment']);
		$newpayment = true;
	}
	if ($cart->payment_terms['cash_sale']) {
		if ($newpayment) {
			$cart->due_date = $cart->document_date;
			$cart->phone = '';
			$cart->cust_ref = '';
			$cart->delivery_address = '';
			$cart->ship_via = 0;
			$cart->deliver_to = '';
			$cart->prep_amount = 0;
		}
	}
	else {
		$cart->due_date = $_POST['delivery_date'];
		if ($cart->trans_type == ST_SALESQUOTE && !empty($cart->template_id))
			$cart->validity_date = $cart->due_date;
		$cart->cust_ref = $_POST['cust_ref'];
		$cart->deliver_to = $_POST['deliver_to'];
		$cart->delivery_address = $_POST['delivery_address'];
		$cart->phone = $_POST['phone'];
		$cart->ship_via = $_POST['ship_via'];
		if (!$cart->trans_no || ($cart->trans_type == ST_SALESORDER && !$cart->is_started()))
			$cart->prep_amount = input_num('prep_amount', 0);
	}
	$cart->Location = $_POST['Location'];
	$cart->freight_cost = input_num('freight_cost');
	$cart->email = isset($_POST['email']) ? $_POST['email'] : '';
	$cart->customer_id	= $_POST['customer_id'];
	$cart->Branch = $_POST['branch_id'];
	$cart->salesman = $_POST['salesman_code'];
	$cart->sales_type = $_POST['sales_type'];

	if ($cart->trans_type!=ST_SALESORDER && $cart->trans_type!=ST_SALESQUOTE) {
		$cart->dimension_id = $_POST['dimension_id'];
		$cart->dimension2_id = $_POST['dimension2_id'];
	} else {
		$cart->dimension_id = isset($_POST['dimension_id']) ? (int)$_POST['dimension_id'] : 0;
		$cart->dimension2_id = isset($_POST['dimension2_id']) ? (int)$_POST['dimension2_id'] : 0;
		$intents = sales_classification_intents_from_values(
			$cart->dimension_id, $cart->dimension2_id,
			get_post('_classification_unassigned_1', 0),
			get_post('_classification_unassigned_2', 0), 'sales_header');
		if ($intents !== false)
			$cart->classification_intents = $intents;
	}
	$cart->ex_rate = input_num('_ex_rate', null);

	// Phase 2: Quotation Templates & CRM Pipeline Integration
	if ($cart->trans_type == ST_SALESQUOTE) {
		if (isset($_POST['opportunity_id']))
			$cart->opportunity_id = (int)$_POST['opportunity_id'];
		if (isset($_POST['terms_and_conditions']))
			$cart->terms_and_conditions = $_POST['terms_and_conditions'];
	}
	// Phase 3: Sales Agreements — persist agreement_id on SO
	if ($cart->trans_type == ST_SALESORDER) {
		if (isset($_POST['agreement_id']))
			$cart->agreement_id = $_POST['agreement_id'];
	}
	// Phase 4: Discount programs — persist coupon_code and applied_discounts
	if (!empty(get_company_pref('use_discount_programs'))) {
		// Only update coupon_code from POST if not already set (preserve applied coupons)
		if (empty($cart->coupon_code))
			$cart->coupon_code = get_post('coupon_code', '');
		// Re-evaluate automatic discounts on every save to cart
		$auto = $cart->get_automatic_discounts();
		// Keep coupon-type entries, replace automatic ones
		$coupon_entries = array();
		foreach ($cart->applied_discounts as $d) {
			if (!empty($d['coupon_code']))
				$coupon_entries[] = $d;
		}
		$cart->applied_discounts = array_merge($coupon_entries, $auto);
	}
}

//-----------------------------------------------------------------------------

/** Populate the entry form from the active Sales session cart. */
function copy_from_cart() {
	$cart = &$_SESSION['Items'];
	$_POST['ref'] = $cart->reference;
	$_POST['Comments'] = $cart->Comments;

	$_POST['OrderDate'] = $cart->document_date;
	$_POST['delivery_date'] = $cart->due_date;
	$_POST['cust_ref'] = $cart->cust_ref;
	$_POST['freight_cost'] = price_format($cart->freight_cost);

	$_POST['deliver_to'] = $cart->deliver_to;
	$_POST['delivery_address'] = $cart->delivery_address;
	$_POST['phone'] = $cart->phone;
	$_POST['Location'] = $cart->Location;
	$_POST['ship_via'] = $cart->ship_via;

	$_POST['customer_id'] = $cart->customer_id;

	$_POST['branch_id'] = $cart->Branch;
	$_POST['salesman_code'] = $cart->salesman;
	$_POST['sales_type'] = $cart->sales_type;
	$_POST['prep_amount'] = price_format($cart->prep_amount);
	// POS 
	$_POST['payment'] = $cart->payment;
	if ($cart->trans_type!=ST_SALESORDER && $cart->trans_type!=ST_SALESQUOTE) {
		$_POST['dimension_id'] = $cart->dimension_id;
		$_POST['dimension2_id'] = $cart->dimension2_id;
	} else {
		$values = sales_classification_carrier_values($cart);
		$_POST['dimension_id'] = $values['ids'][1];
		$_POST['dimension2_id'] = $values['ids'][2];
		$_POST['_classification_unassigned_1'] = $values['unassigned'][1];
		$_POST['_classification_unassigned_2'] = $values['unassigned'][2];
	}
	$_POST['cart_id'] = $cart->cart_id;
	$_POST['_ex_rate'] = $cart->ex_rate;

	// Phase 2: Quotation Templates & CRM Pipeline Integration
	if ($cart->trans_type == ST_SALESQUOTE) {
		$_POST['quote_template_id']      = $cart->template_id;
		$_POST['opportunity_id']         = $cart->opportunity_id;
		$_POST['terms_and_conditions']   = $cart->terms_and_conditions;
	}
	// Phase 3: Sales Agreements
	if ($cart->trans_type == ST_SALESORDER) {
		$_POST['agreement_id'] = isset($cart->agreement_id) ? $cart->agreement_id : 0;
	}
	// Phase 4: Discount programs
	if (!empty(get_company_pref('use_discount_programs'))) {
		$_POST['coupon_code'] = isset($cart->coupon_code) ? $cart->coupon_code : '';
	}
}

/** Open a new or existing Sales document cart, including a conversion or template. */
function create_cart($type, $trans_no) { 
	global $Refs, $SysPrefs;

	if (!$SysPrefs->db_ok) // create_cart is called before page() where the check is done
		return;

	processing_start();

	if (isset($_GET['NewQuoteToSalesOrder'])) {
		$trans_no = $_GET['NewQuoteToSalesOrder'];
		$doc = new Cart(ST_SALESQUOTE, $trans_no, true);
		$doc->Comments = _('Sales Quotation').' # '.$trans_no;
		$_SESSION['Items'] = $doc;
	}	
	elseif($type != ST_SALESORDER && $type != ST_SALESQUOTE && $trans_no != 0) { // this is template

		$doc = new Cart(ST_SALESORDER, array($trans_no));
		$doc->trans_type = $type;
		$doc->trans_no = 0;
		$doc->document_date = new_doc_date();
		if ($type == ST_SALESINVOICE) {
			$doc->due_date = get_invoice_duedate($doc->payment, $doc->document_date);
			$doc->pos = sales_points_entity::find_with_details(user_pos());
		}
		else
			$doc->due_date = $doc->document_date;
		$doc->reference = $Refs->get_next($doc->trans_type, null, array('date' => Today()));
		
		foreach($doc->line_items as $line_no => $line) {
			$doc->line_items[$line_no]->qty_done = 0;
		}
		$_SESSION['Items'] = $doc;
	}
	else
		$_SESSION['Items'] = new Cart($type, array($trans_no));
	copy_from_cart();
}
