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
/* Definition of the cart class
this class can hold all the information for:

i)   a sales order
ii)  an invoice
iii) a credit note
iv)  a delivery note
*/

include_once($path_to_root.'/inventory/includes/inventory_db.inc');
include_once($path_to_root.'/taxes/tax_calc.inc');
include_once($path_to_root.'/sales/includes/db/sales_classification_db.inc');
include_once($path_to_root.'/sales/includes/db/sales_fulfillment_classification_db.inc');
include_once($path_to_root.'/sales/includes/db/sales_credit_classification_db.inc');

class Cart {
	public $trans_type; // invoice, order, quotation, delivery note ...
	public $trans_no = array();// array (num1=>ver1,..) or 0 for new
	public $so_type = 0;		// for sales order: simple=0 template=1
	public $cart_id;		// used to detect multi-tab edition conflits
	public $editor_revision = 0;	// Orders use this to reject stale editor requests.
	public $line_items;  //array of objects of class line_details

	public $src_docs = array();	// array of arrays(num1=>ver1,...) or 0 for no src
	public $src_date;			// src document date (for info only)

	public $document_date;
	public $due_date;
	public $sales_type; // set to the customer's sales type
	public $sales_type_name; // set to customer's sales type name
	public $tax_included;

	public $customer_currency; // set to the customer's currency
	public $default_discount; // set to the customer's discount %
	public $customer_name;
	public $customer_id;
	public $Branch;
	public $salesman;
	public $email;

	public $deliver_to;
	public $delivery_address;
	public $phone;

	public $cust_ref;
	public $reference;
	public $Comments;
	public $Location;
	public $location_name;
	public $order_no; 		// the original order number

	public $ship_via;
	public $freight_cost = 0;

	public $tax_group_id;
	public $tax_group_name;
	public $tax_group_array = null; // saves db queries
	public $price_factor;	 // ditto for price calculations

	public	$pos;			// user assigned POS
	public $point_of_sale = false;
	public $cash_account;
	public $account_name;
	public $cash_discount;	// not used as of FA 2.1
	public $dimension_id;
	public $dimension2_id;
	// DIM-FND-005 explicit ADR-02 modes for this request; null is a legacy document.
	public $classification_intents = null;
	// DIM-SAL-001 durable identity of an unsaved source and its captured revisions.
	public $classification_draft_token = null;
	public $classification_draft_revisions = array();
	public $classification_revision_id = 0;
	public $classification_lineage_state = 'legacy_unspecified';
	public $classification_source = null;
	// DIM-SAL-002: delivery/invoice classification reviewed for approval (null when not governed).
	public $classification_fulfillment = null;
	// DIM-SAL-003: the RMA that produced a credit note (null for a credit entered on the page).
	public $classification_rma = null;
	public $warehouse_return_id = 0; // Set only after matching the posted RMA receipt.
	public $payment;
	public $payment_terms = array('cash_sale' => false, 'days_before_due' => 0); // cached payment terms
	public $credit;
	// prepayment mode:
	public $prepaid=false;	// true for documents issued in prepayment mode
	public $prep_amount=0;	// prepayment required for SO, invoiced amount for prepaiament invoice
	public $sum_paid; 		// sum of all allocated prepayments both to order and related invoices
	public $alloc; 		// sum of payments allocated to this document
	public $prepayments = array(); // allocation records for this document
	public $ex_rate;
	
	public $fixed_asset = false;
	public $bo_policy = null;

	// --- Phase 2: Quotation Templates & CRM Pipeline Integration ---
	public $template_id = 0;           // ID of quotation template used to create this doc
	public $validity_date = null;       // Expiry date for quotations
	public $opportunity_id = 0;        // FK to CRM opportunity (0 = no link)
	public $terms_and_conditions = ''; // T&C text set by template or manually
	public $margin_total = 0;          // Calculated margin amount (sell - cost)
	public $cost_total = 0;            // Calculated cost total for margin display
	public $optional_items = array();  // Optional/upsell items from template (not in line_items)

	// --- Phase 3: Sales Agreements & Contracts ---
	public $company = null;
	public $company_prefix = null;
	public $company_sha256 = null;
	public $agreement_id = 0;          // FK to 0_sales_agreements (0 = no agreement)

	// --- Phase 4: Advanced Discount & Promotion Engine ---
	public $applied_discounts = array(); // Array of applied discount entries (from programs/coupons)
	public $coupon_code = '';            // Currently entered coupon code

	//-------------------------------------------------------------------------
	//
	//  $trans_no==0 => open new/direct document
	//  $trans_no!=0 && $prepare_child==false => update with parent constarints for reedition
	//  $trans_no!=0 && $prepare_child==true => prepare for child doc entry
	//	$prepare_child is set to ST_SALESINVOICE for prepayment invoices
	//
	function __construct($type, $trans_no=0, $prepare_child=false) {
        global $db_connections;
        $user=isset($_SESSION['wa_current_user'])?$_SESSION['wa_current_user']:null;
        if(is_object($user) && isset($user->cur_con,$db_connections[$user->cur_con]['tbpref'])) {
            $this->company=$user->cur_con;$this->company_prefix=$db_connections[$user->cur_con]['tbpref'];
            $this->company_sha256=hash('sha256',serialize(array($user->cur_con,$db_connections[$user->cur_con])));
        }
		/*Constructor function initialises a new shopping cart */
		$this->line_items = array();
		$this->sales_type = '';
		if ($type == ST_SALESQUOTE)
			$this->trans_type = $type;
		else	
			$this->trans_type = ST_SALESORDER;
		$this->dimension_id = 0;
		$this->dimension2_id = 0;
		$this->classification_lineage_state = 'new';
		$this->pos = sales_points_entity::find_with_details(user_pos());
		$this->read($type, $trans_no, $prepare_child);
		$this->cart_id = uniqid('');
	}

    /** Retain the trusted company of a live cart across session requests. */
    function is_current_company() {
        global $db_connections;
        $user=isset($_SESSION['wa_current_user'])?$_SESSION['wa_current_user']:null;
        return is_object($user) && isset($user->cur_con,$db_connections[$user->cur_con]['tbpref'])
            && isset($this->company,$this->company_prefix,$this->company_sha256)
            && (string)$this->company===(string)$user->cur_con && $this->company_prefix===$db_connections[$user->cur_con]['tbpref']
            && $this->company_sha256===hash('sha256',serialize(array($user->cur_con,$db_connections[$user->cur_con])));
    }

	/*
		Optional sorting items by stock_id.
	*/
	function _cmp_lines($a, $b) {
		return strcmp($a->stock_id, $b->stock_id);
	}

	/*
		Returns items array optionally sorted by item code.
	*/
	function get_items() {
		global $SysPrefs;

		$items = $this->line_items;
		if (@$SysPrefs->sort_sales_items)
			uasort($items, array($this, '_cmp_lines'));

		return $items;
	}
	/*
		Prepare cart to new child document entry, just after initial parent doc read.
	*/
	function prepare_child($type) {
		global $Refs;

		if ($type === true)
			$type = get_child_type($this->trans_type);

		$this->trans_type = $type;
		$this->reference = $Refs->get_next($this->trans_type, null, array('date' => $this->document_date,
			'customer' => $this->customer_id, 'branch' => $this->Branch));
		if ($type == ST_CUSTCREDIT)
			$this->src_date = $this->document_date;

		$this->document_date = new_doc_date();

		for($line_no = 0; $line_no < count($this->line_items); $line_no++) {
			$line = &$this->line_items[$line_no];
			$line->src_id = $line->id; // save src line ids for update
			// A converted order resolves its quote through src_docs and src_id. The
			// saved quote decisions are not new explicit selections on the order.
			if ($type == ST_SALESORDER)
				$line->classification_intents = null;
			$line->qty_dispatched = $type == ST_CUSTCREDIT ? '0' : 
				 (($this->prepaid && $type == ST_SALESINVOICE) ? $line->quantity : $line->quantity - $line->qty_done);
			$line->qty_old = 0;
		}
		unset($line);
		
		if ($type == ST_CUSTDELIVERY) {
			$this->order_no = key($this->trans_no);
			// DIM-SAL-002: a snapshotted order hands its saved header pair to the delivery; only a
			// legacy order falls back to the customer's current defaults.
			$source_header = sales_fulfillment_source_header_values($this);
			if ($source_header !== false) {
				$this->dimension_id = $source_header[1];
				$this->dimension2_id = $source_header[2];
			}
			else {
				$cust = debtors_master_entity::find($this->customer_id);
				$this->dimension_id = $cust['dimension_id'];
				$this->dimension2_id = $cust['dimension2_id'];
			}
		}
		if ($type == ST_SALESINVOICE)
			$this->due_date = get_invoice_duedate($this->payment, $this->document_date);

		$this->src_docs = $this->trans_no;
		$this->trans_no = 0;
	}

	/*
		Prepares transaction for reedition updating with parent transaction data 
	*/
	function set_parent_constraints($sodata, $src_no) {

		$srcdetails = get_sales_parent_lines($this->trans_type, $src_no);
		$src_type = get_parent_type($this->trans_type);

		// calculate & save: qtys on other docs and free qtys on src doc
		$line_no = 0; $src_docs = array();
		// Loop speed optimisation below depends on fact 
		// that child line_items contains subset of parent lines in _the_same_ order !
		while (($line_no < count($this->line_items)) && ($srcline = db_fetch($srcdetails))) {
			$line = &$this->line_items[$line_no];
			$src_docs[] = $src_type == ST_SALESORDER ?  $srcline['order_no'] : $srcline['debtor_trans_no'];
			while($srcline['id'] != $line->src_id) {// Logic : This will increment the line_items array till sales_order line is matched.
													// Fixes Delivery note bug : Parent constraints not working if sales order line deleted after delivery 
				$line_no++;
				$line = &$this->line_items[$line_no];
			}
			if ($srcline['id'] == $line->src_id) {
				if ($this->trans_type == ST_SALESINVOICE)
					$line->src_no = $srcline['debtor_trans_no'];
				$line->qty_old = $line->qty_dispatched = $line->quantity;
				$line->quantity += $srcline['quantity'] - 
					($src_type==ST_SALESORDER ? $srcline['qty_sent'] : $srcline['qty_done']); // add free qty on src doc
				$line_no++;
			}
		}

		if ($src_type == ST_SALESORDER || $src_type == 0)
			$this->src_docs = array( $sodata['order_no']=>$sodata['version']);
		else
			// get src_data from debtor_trans
			$this->src_docs = get_customer_trans_version($src_type, array_unique($src_docs));

		if ($this->trans_type == ST_CUSTCREDIT && $this->src_docs) {
			$invoice = get_customer_trans(key($this->src_docs), $src_type, $this->customer_id);
			$this->src_date = $invoice ? sql2date($invoice['tran_date']) : '';
		}
	}
	//-------------------------------------------------------------------------
	// Reading document into cart
	//
	function read($type, $trans_no=0, $prepare_child=false) {

		global $SysPrefs, $Refs;

		if (!is_array($trans_no)) $trans_no = array($trans_no);

		if ($trans_no[0]) { // read old transaction
			if ($type == ST_SALESORDER || $type == ST_SALESQUOTE) { // sales order || sales quotation
				read_sales_order($trans_no[0], $this, $type);
			}
			else {	// other type of sales transaction
				read_sales_trans($type, $trans_no, $this);
				$this->prepayments = get_payments_for($trans_no[0], $type, $this->customer_id);
				$this->update_payments();
				if ($this->order_no) { // free hand credit notes have no order_no
					$sodata = get_sales_order_header($this->order_no, ST_SALESORDER);
					$this->cust_ref = $sodata['customer_ref'];
					// currently currency is hard linked to debtor account
					$this->deliver_to = $sodata['deliver_to'];
					$this->delivery_address = $sodata['delivery_address'];
					// child transaction reedition - update with parent info unless it is freehand
					if (!$this->is_prepaid() && !$prepare_child) // this is read for view/reedition
						$this->set_parent_constraints($sodata, $trans_no[0]);
				}
			}
			// convert document into child and prepare qtys for entry
			if ($prepare_child)
				$this->prepare_child($prepare_child);
		}
		else { // new document
			$this->trans_type = $type;
			$this->trans_no = 0;
			$this->customer_currency = get_company_currency();
			// set new sales document defaults here
			if (get_global_customer() != ALL_TEXT)
				$this->customer_id = get_global_customer();
			else
				$this->customer_id = '';
			$this->document_date = new_doc_date();
			if (!is_date_in_fiscalyear($this->document_date))
				$this->document_date = end_fiscalyear();
			$this->reference = $Refs->get_next($this->trans_type, null, array('date' => Today(),
				'customer' => $this->customer_id));
			if ($type != ST_SALESORDER && $type != ST_SALESQUOTE) {
				$dim = get_company_pref('use_dimension');
				if ($dim > 0) {
					if ($this->customer_id == '')
						$this->dimension_id = 0;
					else {
						$cust = debtors_master_entity::find($this->customer_id);
						$this->dimension_id = $cust['dimension_id'];
					}	
					if ($dim > 1) {
						if ($this->customer_id == '')
							$this->dimension2_id = 0;
						else
							$this->dimension2_id = $cust['dimension2_id'];
					}		
				}		
			}	
			if ($type == ST_SALESINVOICE) {
				$this->due_date =
					get_invoice_duedate($this->payment, $this->document_date);
			}
			else
				$this->due_date = add_days($this->document_date, $SysPrefs->default_delivery_required_by());
		}
		$this->credit = get_current_cust_credit($this->customer_id);
	}

	//-------------------------------------------------------------------------
	// Writing new/modified sales document to database.
	// Makes parent documents for direct delivery/invoice by recurent call.
	// $policy - 0 or 1:  writeoff/return for IV, back order/cancel for DN
	function write($policy=0, $direct_parent=false) {
		
		global $SysPrefs, $Refs;
        if(method_exists($this,'is_current_company') && !$this->is_current_company()) {cancel_transaction();return -3;}
		$original = clone $this;
        foreach($original->line_items as $index=>$line)$original->line_items[$index]=clone $line;
        try {
		begin_transaction(); // prevents partial database changes in case of direct delivery/invoice
		// Serialize competing redemptions before either quote reads its next document number.
		if ($this->trans_type == ST_SALESQUOTE && !$this->trans_no && !empty($this->applied_discounts)) {
			require_once($GLOBALS['path_to_root'].'/sales/includes/db/sales_discount_db.inc');
			if (!sales_cart_coupons_are_current($this, true)) {
				cancel_transaction();
				return -4;
			}
		}
		$classification_source = in_array($this->trans_type, array(ST_SALESORDER, ST_SALESQUOTE), true);
		if ($this->reference != 'auto' && $this->trans_no == 0 && !is_new_reference($this->reference, $this->trans_type)) {
			if (!empty($SysPrefs->prefs['ref_no_auto_increase']))
				$this->reference = $Refs->get_next($this->trans_type, null, array('date' => Today()));
			else {
				commit_transaction();
				return -1;
			}
		}
		if ($classification_source && $this->trans_no == 0
			&& (empty($this->classification_draft_revisions)
				|| !isset($this->classification_draft_revisions['document_key'])))
			sales_classification_capture_cart($this);
		if (count($this->src_docs) == 0 && ($this->trans_type == ST_SALESINVOICE || $this->trans_type == ST_CUSTDELIVERY) && !$this->is_prepaid()) {
			// this is direct document - first add parent
			$ref = $this->reference;
			$date = $this->document_date;
			$due_date = $this->due_date;
			$dimension_id = $this->dimension_id;
			$dimension2_id = $this->dimension2_id;
			$this->trans_type = get_parent_type($this->trans_type);

			$this->reference = 'auto'; 
			$trans_no = $this->write(1, true);
            if ($trans_no === false || $trans_no <= 0) {
                cancel_transaction();
                foreach (get_object_vars($original) as $field=>$value) $this->$field = $value;
                return $trans_no === false ? -3 : $trans_no;
            }

			// re-read parent document converting it to child
			$this->read($this->trans_type, $trans_no, true); 
			$this->document_date = $date;
			$this->reference = $ref;
			$this->due_date = $due_date;
			$this->dimension_id = $dimension_id;
			$this->dimension2_id = $dimension2_id;
		}
		$this->reference = @html_entity_decode($this->reference, ENT_QUOTES);
		$this->Comments = @html_entity_decode($this->Comments, ENT_QUOTES);
		foreach($this->line_items as $lineno => $line) {
			$this->line_items[$lineno]->stock_id = @html_entity_decode($line->stock_id, ENT_QUOTES);
			$this->line_items[$lineno]->item_description = @html_entity_decode($line->item_description, ENT_QUOTES);
		}
		switch($this->trans_type) {
			case ST_SALESINVOICE:
				$ret = write_sales_invoice($this); break;
			case ST_CUSTCREDIT:
				$ret = write_credit_note($this, $policy); break;
			case ST_CUSTDELIVERY:
				$ret = write_sales_delivery($this, $policy); break;
			case ST_SALESORDER:
			case ST_SALESQUOTE:
				if ($this->trans_no==0)	// new document
					$ret = add_sales_order($this, $direct_parent);
				else
					$ret = update_sales_order($this);
		}

        $failed = $ret === false || (is_numeric($ret) && $ret <= 0);
		if (!$failed && $classification_source) {
			$was_new = $original->trans_no == 0;
			if ($was_new ? !sales_classification_bind_cart($this, $ret)
				: !sales_classification_capture_cart($this, $ret, true))
				$failed = true;
		}
        if ($failed || !commit_transaction()) {
            cancel_transaction();
            foreach (get_object_vars($original) as $field=>$value) $this->$field = $value;
            return $failed && is_numeric($ret) ? $ret : -3;
        }
        return $ret;
        }catch(DimensionFinancialReferenceWriteException $exception){
            cancel_transaction();
            foreach(get_object_vars($this) as $field=>$value)if(!array_key_exists($field,get_object_vars($original)))unset($this->$field);
            foreach(get_object_vars($original) as $field=>$value)$this->$field=$value;
            return -3;
        }
	}

	function set_customer($customer_id, $customer_name, $currency, $discount, $payment, $cdiscount=0) {
		$this->customer_name = $customer_name;
		$this->customer_id = $customer_id;
		$this->default_discount = $discount;
		$this->customer_currency = $currency;
		$this->payment = $payment;
		$this->payment_terms = payment_terms_entity::find($payment);
		$this->cash_discount = $cdiscount;

		if ($this->payment_terms['cash_sale']) {
			$this->Location = $this->pos['pos_location'];
			$this->location_name = $this->pos['location_name'];
		}
		$this->credit = get_current_cust_credit($customer_id);
	}

	function set_branch($branch_id, $tax_group_id, $tax_group_name, $phone='', $email='') {
		$this->Branch = $branch_id;
		$this->phone = $phone;
		$this->email = $email;
		$this->tax_group_id = $tax_group_id;
		$this->tax_group_array = get_tax_group_items_as_array($tax_group_id);
	}

	function set_sales_type($sales_type, $sales_name, $tax_included=0, $factor=0) {
		$this->sales_type = $sales_type;
		$this->sales_type_name = $sales_name;
		$this->tax_included = $tax_included;
		$this->price_factor = $factor;
	}

	function set_location($id, $name) {
		$this->Location = $id;
		$this->location_name = $name;
	}

	function set_delivery($shipper, $destination, $address, $freight_cost=null) {
		$this->ship_via = $shipper;
		$this->deliver_to = $destination;
		$this->delivery_address = $address;
		if (isset($freight_cost))
			$this->freight_cost = $freight_cost;
	}

	function add_to_cart($line_no, $stock_id, $qty, $price, $disc, $qty_done=0, $standard_cost=0, $description=null, $id=0, $src_no=0, $src_id=0) {
		$line = new line_details($stock_id, $qty, $price, $disc,
			$qty_done,  $standard_cost, $description, $id, $src_no, $src_id);

		if ($line->valid) {
			$this->line_items[$line_no] = $line;
			return 1;
		}
		else
			display_error(_('You have to enter valid stock code or nonempty description'));
		return 0;
	}

	function update_cart_item($line_no, $qty, $price, $disc, $description='') {
		if ($description != '')
			$this->line_items[$line_no]->item_description = $description;
		$this->line_items[$line_no]->quantity = $qty;
		$this->line_items[$line_no]->qty_dispatched = $qty;
		$this->line_items[$line_no]->price = $price;
		$this->line_items[$line_no]->discount_percent = $disc;
	}

	function update_add_cart_item_qty($line_no, $qty) {
		$this->line_items[$line_no]->quantity += $qty;
	}

	function remove_from_cart($line_no) {
		array_splice($this->line_items, $line_no, 1);
	}

	function clear_items() {
		unset($this->line_items);
		$this->line_items = array();
		$this->sales_type = '';
		$this->trans_no = 0;
		$this->customer_id = $this->order_no = 0;
	}

	function count_items() {
		$counter=0;
		foreach ($this->line_items as $line) {
			if ($line->quantity!=$line->qty_done) $counter++;
		}
		return $counter;
	}

	function get_items_total() {
		$total = 0;

		foreach ($this->line_items as $ln_itm) {
			$price = $ln_itm->line_price();
			$total += round($ln_itm->quantity * $price * (1 - $ln_itm->discount_percent), 
			   user_price_dec());
		}
		return $total;
	}

	function get_items_total_dispatch() {
		$total = 0;

		foreach ($this->line_items as $ln_itm) {
			$price = $ln_itm->line_price();
			$total += round(($ln_itm->qty_dispatched * $price * (1 - $ln_itm->discount_percent)), 
			   user_price_dec());
		}
		return $total;
	}

	function has_items_dispatch() {
		foreach ($this->line_items as $ln_itm) {
			if ($ln_itm->qty_dispatched > 0)
				return true;
		}
		return false;
	}

	function any_already_delivered() {
		/* Checks if there have been any line item processed */

		foreach ($this->line_items as $stock_item) {
			if ($stock_item->qty_done !=0)
				return 1;
		}

		return 0;

	}

	function some_already_delivered($line_no) {
		/* Checks if there have been deliveries of a specific line item */
		if (isset($this->line_items[$line_no]) &&
			$this->line_items[$line_no]->qty_done != 0) {
			return 1;
		}
		return 0;
	}

	function get_taxes($shipping_cost=null, $after_promotion=true) {
		$items = array();
		$prices = array();
		$sources = array();
		if($shipping_cost==null)
			$shipping_cost = $this->freight_cost;

		foreach ($this->line_items as $ln_itm) {
			$items[] = $ln_itm->stock_id;
			$sources[] = $ln_itm->src_id;
			$prices[] = round(((
				$this->trans_type==ST_SALESORDER ? 	$ln_itm->quantity : $ln_itm->qty_dispatched) *
				$ln_itm->line_price()* (1 - $ln_itm->discount_percent)),  user_price_dec());
		}

		if ($after_promotion)
			$prices = \Notrinos\Sales\PromotionTax::taxedAmounts($prices, $this->applied_discounts, user_price_dec(), $sources);

		$taxes = get_tax_for_items($items, $prices, $shipping_cost,
			$this->tax_group_id, $this->tax_included,  $this->tax_group_array);

	// Adjustment for swiss franken, we always have 5 rappen = 1/20 franken
	if ($this->customer_currency == 'CHF') {
			$val = $taxes['1']['Value'];
			$val1 = (floatval((intval(round(($val*20),0)))/20));
			$taxes['1']['Value'] = $val1;
		} 
		return $taxes;
	}


	/**
	 * Tax that is contained in the promotion when prices include tax. The ledger gets the promotion without it.
	 *
	 * @return float
	 */
	function get_promotion_tax() {
		if (!$this->tax_included || !\Notrinos\Sales\PromotionTax::amount($this->applied_discounts))
			return 0;
		$tax = 0;
		foreach (array(1 => false, -1 => true) as $sign => $after_promotion)
			foreach ($this->get_taxes(null, $after_promotion) as $item)
				$tax += $sign * round2($item['Value'], user_price_dec());
		return round2($tax, user_price_dec());
	}

	function get_tax_free_shipping() {

		if ($this->tax_included==0)
			return $this->freight_cost;
		else
			return ($this->freight_cost - $this->get_shipping_tax());
	}

	function get_shipping_tax() {

		$tax_items = get_shipping_tax_as_array($this->tax_group_id);
		$tax_rate = 0;
		if ($tax_items != null) {
			foreach ($tax_items as $item_tax) {
				$index = $item_tax['tax_type_id'];
				if (isset($this->tax_group_array[$index]['rate'])) {
					$tax_rate += $item_tax['rate'];
				}
			}
		}
		if($this->tax_included)
			return round($this->freight_cost*$tax_rate/($tax_rate+100),  user_price_dec());
		else
			return round($this->freight_cost*$tax_rate/100,  user_price_dec());
	}
	/*
		Returns transaction value including all taxes
	*/
	function get_trans_total() {
		
		$total = $this->get_items_total() + $this->freight_cost - $this->get_items_total_discount();
		$dec = user_price_dec();
		if (!$this->tax_included ) {
			$taxes = $this->get_taxes();
			foreach($taxes as $tax)
				$total += round($tax['Value'], $dec);
		}

		return $total;
	}

	/*
		Checks cart quantities on document_date.
		Returns array of stock_ids which stock quantities would go negative on some day.
	*/
	function check_qoh($date=null, $location=null) {
		$low_stock = array();
		// check only for customer delivery and direct sales invoice 
		if (!($this->trans_type == ST_CUSTDELIVERY || ($this->trans_type == ST_SALESINVOICE && $this->trans_no==0)))
			return $low_stock;

		// collect quantities by stock_id
		$qtys = array();
		foreach ($this->line_items as $line_no => $line_item) {
			if (has_stock_holding($line_item->mb_flag)) {
				if (!$this->trans_no) // new delivery
					$qtys[$line_item->stock_id]['qty'] = $line_item->qty_dispatched + @$qtys[$line_item->stock_id]['qty'];
				else	// DN modification: check change in quantity
					$qtys[$line_item->stock_id]['qty'] = ($line_item->qty_dispatched-$line_item->qty_old) + @$qtys[$line_item->stock_id]['qty'];
				$qtys[$line_item->stock_id]['line'] = $line_no;
			}
		}

		foreach($qtys as $stock_id => $sum) {
			if (check_negative_stock($stock_id, -$sum['qty'], $location ? $location : $this->Location, $date ? $date : $this->document_date))
				$low_stock[] = $stock_id;
		}

		return $low_stock;
	}

	/*
		Returns true for documents issued in prepayment cycle.
	*/
	function is_prepaid() {
		return $this->prepaid; 
	}
	/*
		Order is ready for delivery in prepament mode.
	*/
	function is_released() {
		return floatcmp($this->sum_paid, $this->prep_amount) >= 0;
	}

	/*
		Check whether order has been already invoiced/send or not.
	*/
	function is_started() {
		if ($this->trans_no==0)
			return false;
		$order_no = array_keys($this->trans_no);

		return  is_sales_order_started(reset($order_no));
	}

	/*
		Check payment terms and prepayments selected for this invoice,
		and updates	partial/final invoice value respectively.
	*/
	function update_payments() {
		$remainder = prepaid_invoice_remainder($this->order_no);

		// recalculate prepaid part from payments
		if ($this->payment_terms['days_before_due'] == -1) {	// this is partial invoice for selected prepayments made.
			$paid = 0;
			foreach($this->prepayments as $payment)
				$paid += $payment['amt'];
			$this->prep_amount = $this->trans_no ? $paid : min($remainder, $paid);
		}
		else	// this is final invoice
			$this->prep_amount = $remainder;
	}
	// -------------------------------------------------------------------------
	// Phase 2: Quotation Templates & CRM Pipeline Integration Methods
	// -------------------------------------------------------------------------

	/**
	 * Load a quotation template into this cart.
	 *
	 * Populates required lines into $line_items and optional lines into
	 * $optional_items. Requires apply_template_to_cart() from
	 * sales_quotation_template_db.inc to be loaded.
	 *
	 * @param int $template_id Template ID.
	 * @return bool False if template not found or function unavailable.
	 */
	function load_template($template_id)
	{
		global $path_to_root;
		if (!function_exists('apply_template_to_cart')) {
			include_once($path_to_root . '/sales/includes/db/sales_quotation_template_db.inc');
		}
		return apply_template_to_cart($this, $template_id);
	}

	/**
	 * Accept an optional item (move it from $optional_items to $line_items).
	 *
	 * @param int $opt_index Index in $optional_items array.
	 * @return bool True if moved successfully.
	 */
	function accept_optional_item($opt_index)
	{
		if (!isset($this->optional_items[$opt_index]))
			return false;

		$opt = $this->optional_items[$opt_index];
		$first_line = count($this->line_items);
		add_to_order($this, $opt['stock_id'], $opt['quantity'], $opt['price'],
			$opt['discount_percent'], $opt['description']);
		if (isset($opt['template_id'], $opt['template_line_id']))
			for ($index = $first_line; $index < count($this->line_items); $index++)
				sales_classification_apply_template_line($this->line_items[$index],
					$opt['template_id'], $opt['template_line_id']);

		unset($this->optional_items[$opt_index]);
		$this->optional_items = array_values($this->optional_items); // re-index
		return true;
	}

	/**
	 * Calculate margin amounts for each line and the cart total.
	 *
	 * Updates $margin_total and $cost_total on the cart.
	 * Also fires the sales_margin_calculate hook.
	 *
	 * @return array Array with 'margin_total', 'cost_total', 'margin_percent'.
	 */
	function calculate_margins()
	{
		$cost_total = 0;
		$sell_total = 0;
		$margin_data = array();

		foreach ($this->line_items as $line_no => $line) {
			$sell_line  = round($line->qty_dispatched * $line->price * (1 - $line->discount_percent), 2);
			$cost_line  = round($line->qty_dispatched * $line->standard_cost, 2);
			$sell_total += $sell_line;
			$cost_total += $cost_line;

			$margin_data[$line_no] = array(
				'sell'   => $sell_line,
				'cost'   => $cost_line,
				'margin' => $sell_line - $cost_line,
			);
		}

		$this->cost_total   = $cost_total;
		$this->margin_total = $sell_total - $cost_total;

		hook_invoke_all('sales_margin_calculate', $margin_data, $this);
		return array(
			'margin_total'   => $this->margin_total,
			'cost_total'     => $this->cost_total,
			'margin_percent' => $sell_total > 0 ? (($sell_total - $cost_total) / $sell_total) * 100 : 0,
		);
	}

	/**
	 * Return the overall margin percentage for this cart.
	 *
	 * Recalculates if needed.
	 *
	 * @return float Margin percentage (0-100).
	 */
	function get_margin_percent()
	{
		$data = $this->calculate_margins();
		return $data['margin_percent'];
	}

	// --- Phase 4: Advanced Discount & Promotion Engine ---

	/**
	 * Validate and apply a coupon code to the cart.
	 * Adds the discount entry to $applied_discounts if valid.
	 *
	 * @param string $code Coupon code
	 * @return array ['success'=>bool, 'message'=>string, 'discount_amount'=>double]
	 */
	function apply_coupon($code)
	{
		global $path_to_root;
		if (!function_exists('validate_coupon'))
			include_once($path_to_root . '/sales/includes/db/sales_discount_db.inc');

		$date = $this->document_date ? $this->document_date : today();
		$validation = validate_coupon($code, $this->customer_id, $date);
		if (!$validation['valid'])
			return array('success' => false, 'message' => $validation['message'], 'discount_amount' => 0);

		$prog = $validation['program'];
		return apply_discount_to_cart($this, $prog['id'], $code);
	}

	/**
	 * Remove any applied coupon from $applied_discounts.
	 *
	 * @return void
	 */
	function remove_coupon()
	{
		$this->coupon_code = '';
		// Remove coupon-type entries from applied_discounts
		$filtered = array();
		foreach ($this->applied_discounts as $d) {
			if (empty($d['coupon_code']))
				$filtered[] = $d;
		}
		$this->applied_discounts = $filtered;
	}

	/**
	 * Evaluate and return applicable automatic discount programs for this cart.
	 * Does NOT modify $applied_discounts.
	 *
	 * @return array Array of applicable program discount entries
	 */
	function get_automatic_discounts()
	{
		global $path_to_root;
		if (!function_exists('calculate_automatic_discounts'))
			include_once($path_to_root . '/sales/includes/db/sales_discount_db.inc');

		return calculate_automatic_discounts($this);
	}

	/**
	 * Return a breakdown of all applied discounts.
	 *
	 * @return array Array of ['name'=>, 'reward_type'=>, 'discount_amount'=>, 'coupon_code'=>]
	 */
	function get_discount_breakdown()
	{
		$breakdown = array();
		foreach ($this->applied_discounts as $d) {
			$breakdown[] = array(
				'program_id'      => $d['program_id'],
				'name'            => $d['name'],
				'reward_type'     => $d['reward_type'],
				'discount_amount' => $d['discount_amount'],
				'coupon_code'     => $d['coupon_code'],
			);
		}
		return $breakdown;
	}

	/** Allocate a source discount without redeeming its coupon again. */
	function fulfillment_discount($lock = false)
	{
		require_once __DIR__.'/db/sales_discount_db.inc';
		if ($this->src_docs && !($this->trans_type == ST_SALESINVOICE && $this->is_prepaid())) {
			$this->applied_discounts = sales_fulfillment_discounts($this, $this->trans_type, $lock);
			$this->coupon_code = '';
		}
		return $this->get_items_total_discount();
	}

	/**
	 * Get the total discount amount from all entries in $applied_discounts.
	 *
	 * @return double Total discount amount
	 */
	function get_items_total_discount()
	{
		$total = 0;
		foreach ($this->applied_discounts as $d)
			$total += $d['discount_amount'];
		return $total;
	}

} /* end of class defintion */

class line_details {
	public $id;
	// DIM-SAL-003: source document line of an RMA credit line (a classification carrier only).
	public $classification_source_line = null;
	public $dimension_id = 0;
	public $dimension2_id = 0;
	public $stock_id;
	public $item_description;
	public $units;
	public $mb_flag;
	public $tax_type;
	public $tax_type_name;
	public $src_no;	// number of src doc for this line
	public $src_id;
	public $price;
	public $discount_percent;
	
	public $standard_cost;
	public $descr_editable;

	public $valid; // validation in constructor
	/*
		Line quantity properties in various cart create modes:
		
		view:
		$quantity - quantity on current document
		$qty_done - quantity processed on all child documents
		$qty_dispatched - not used
		$qty_old - not used

		edit:
		$quantity - free parent quantity including this doc (= max allowed quantity)
		$qty_done - qty processed on child documents (= min allowed qty)
		$qty_dispatched - quantity currently selected to process
		$qty_old - quantity processed on this document before reedition 

		new child entry (view parent followed by prepare_child() call):
		$quantity - max allowed quantity (get from parent)
		$qty_done - qty processed on other child documents
		$qty_dispatched - quantity currently selected to process
		$qty_old - 0; not used
	*/
	public $quantity;
	public $qty_done;
	public $qty_dispatched;
	public $qty_old = 0;
	// DIM-SAL-001 line override and stable draft/final source identity.
	public $classification_intents = null;
	public $classification_token;
	public $draft_line_key = '';
	public $classification_draft_revision_id = 0;
	public $classification_revision_id = 0;
	public $classification_lineage_state = 'new';
	public $classification_source = null;


	function __construct($stock_id, $qty, $prc, $disc_percent, $qty_done, $standard_cost, $description, $id=0, $src_no=0, $src_id=0) {
	/* Constructor function to add a new LineDetail object with passed params */

		$this->id = $id;
		$this->dimension_id = 0;
		$this->dimension2_id = 0;
		$this->src_no = $src_no;
		$this->src_id = $src_id;
		$item_row = stock_master_entity::find($stock_id);

		if (!$item_row) 
			return;
			
		$this->mb_flag = $item_row['mb_flag'];
		$this->units = $item_row['units'];
		$this->descr_editable = $item_row['editable'];
		if ($description == null || !$this->descr_editable)
			$this->item_description = $item_row['description'];
		else
			$this->item_description = $description;
		$this->tax_type = $item_row['tax_type_id'];
		$this->tax_type_name = $item_row['tax_type_name'];
		$this->stock_id = $stock_id;
		$this->quantity = $qty;
		$this->qty_dispatched = $qty;
		$this->price = $prc;
		$this->discount_percent = $disc_percent;
		$this->qty_done = $qty_done;
		$this->standard_cost = $standard_cost;
		$this->classification_token = dimension_source_revision_random_token('line');
		$this->classification_lineage_state = 'new';
		$this->valid = true;
	}

	// get unit price as stated on document
	function line_price() {
		return $this->price;
	}
}
