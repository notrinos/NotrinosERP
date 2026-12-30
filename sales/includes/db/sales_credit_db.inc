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
require_once __DIR__.'/../../../includes/tracking/tracking_resolution.inc';
require_once __DIR__.'/sales_credit_classification_db.inc';
//----------------------------------------------------------------------------------------
/** Only an active, explicitly selected non-bank ledger account can absorb stock cost. */
function sales_credit_write_off_account_valid($account, $lock = false) {
	if (!is_scalar($account) || trim((string)$account) === '' || $account == 0)
		return false;
	$sql = "SELECT c.account_code FROM ".TB_PREF."chart_master c
		LEFT JOIN ".TB_PREF."bank_accounts b ON b.account_code=c.account_code
		WHERE c.account_code=".db_escape((string)$account)." AND c.inactive=0 AND b.account_code IS NULL";
	$result = db_query($sql.($lock ? ' FOR UPDATE' : ''), 'Could not verify credit write-off account');
	return $result && db_num_rows($result) === 1;
}

/** Read the saved decision. A legacy stock credit without a movement needs explicit account selection. */
function sales_credit_saved_options($number, $lock = false) {
	$sql = "SELECT custom_data FROM ".TB_PREF."debtor_trans WHERE type=".ST_CUSTCREDIT
		." AND trans_no=".(int)$number.($lock ? " FOR UPDATE" : "");
	$result = db_query($sql, 'Could not read credit options');
	if (!$result || db_num_rows($result) !== 1)
		return false;
	$row = db_fetch($result);
	$data = json_decode($row['custom_data']);
	if (isset($data->credit_write_off_account))
		return array('WriteOff', $data->credit_write_off_account);
	$stock = db_query("SELECT d.id FROM ".TB_PREF."debtor_trans_details d
		JOIN ".TB_PREF."stock_master s ON s.stock_id=d.stock_id
		WHERE d.debtor_trans_type=".ST_CUSTCREDIT." AND d.debtor_trans_no=".(int)$number."
		AND d.quantity<>0 AND s.mb_flag<>'D' AND NOT EXISTS (SELECT 1 FROM ".TB_PREF."stock_moves m
			WHERE m.type=".ST_CUSTCREDIT." AND m.trans_no=d.debtor_trans_no AND m.stock_id=d.stock_id AND m.qty<>0)
		LIMIT 1", 'Could not check earlier credit movements');
	return db_num_rows($stock) ? array('WriteOff', '') : array('Return', 0);
}

/** Preserve other custom fields and the document's tracking references while recording the cost account. */
function sales_credit_save_write_off($number, $customer, $account) {
	$key = array('type'=>ST_CUSTCREDIT, 'trans_no'=>$number, 'debtor_no'=>$customer);
	$current = dimension_financial_reference_row('debtor_trans', $key);
	$data = $current ? json_decode($current['custom_data']) : null;
	if (!is_object($data))
		dimension_financial_reference_failure();
	$data->credit_write_off_account = (string)$account;
	$metadata = json_encode($data);
	if ($metadata === false)
		dimension_financial_reference_failure();
	dimension_financial_reference_write('debtor_trans', $key, array('custom_data'=>$metadata), function($admitted) use ($key) {
		return db_query("UPDATE ".TB_PREF."debtor_trans SET custom_data='".db_escape_function($admitted['custom_data'])
			."' WHERE ".dimension_financial_reference_predicate('debtor_trans', $key)) !== false;
	});
}

/**
 * Whether a credit note was made from a sales invoice. Such a credit is changed in the invoice credit editor only:
 * the editor of separate credit notes does not know the invoice and would drop the link.
 *
 * @param int $number Customer credit note number
 * @return bool
 */
function is_invoice_credit_note($number) {
	$result = db_query("SELECT order_ FROM ".TB_PREF."debtor_trans WHERE type=".ST_CUSTCREDIT." AND trans_no=".(int)$number,
		'Could not read the source of a credit note');
	$row = db_fetch($result);
	return $row && $row['order_'] != 0;
}

/**
 * An invoice credit belongs to its original clerk. Later edits move gl_seq
 * to the latest audit entry, but do not transfer ownership.
 */
function can_edit_invoice_credit($number) {
	if (!user_check_access('SA_SALESCREDITINV'))
		return false;
	if (user_check_access('SA_EDITOTHERSTRANS'))
		return true;

	$result = db_query("SELECT user FROM ".TB_PREF."audit_trail
		WHERE type=".ST_CUSTCREDIT." AND trans_no=".(int)$number." ORDER BY id LIMIT 1",
		'Could not read the original invoice credit clerk');
	$first = db_fetch($result);
	return $first && (int)$first['user'] > 0 && (int)$first['user'] === (int)$_SESSION['wa_current_user']->user;
}

/** Only offer the invoice credit editor to a user who can open it. */
function invoice_credit_edit_denied($type, $number) {
	return $type == ST_CUSTCREDIT && is_invoice_credit_note($number)
		&& (!can_edit_invoice_credit($number) || get_voided_entry(ST_CUSTCREDIT, $number));
}

// if ($writeoff_acc==0) return goods into $cart->Location
// if src_docs!=0 => credit invoice else credit note
//
function write_credit_note(&$credit_note, $write_off_acc) {
	global $Refs;

	if (is_array($credit_note->src_docs)) {
		$docs = array_keys($credit_note->src_docs);
		$credit_invoice = reset($docs);
	}
	else
		$credit_invoice = $credit_note->src_docs;

	$credit_date = $credit_note->document_date;
	$tax_group_id = $credit_note->tax_group_id;

	$trans_no = $credit_note->trans_no;
	if (is_array($trans_no))
		$trans_no = key($trans_no);
	
	$credit_type = $write_off_acc == 0 ? 'Return' : 'WriteOff';

	begin_transaction();
	if ($credit_type === 'WriteOff' && !sales_credit_write_off_account_valid($write_off_acc, true)) {
		cancel_transaction();
		return false;
	}
	if ($trans_no) {
		$saved = sales_credit_saved_options($trans_no, true);
		if (!$saved || $saved[0] !== $credit_type) {
			cancel_transaction();
			return false;
		}
		// A generic credit edit cannot recreate the warehouse link or turn it into a second return.
		$linked = db_query("SELECT id FROM " . TB_PREF . "sales_rma WHERE credit_note_no = " . (int)$trans_no
			. " AND wh_return_order_id > 0 FOR UPDATE", 'Could not verify warehouse credit');
		if (!$linked || db_num_rows($linked)) {
			cancel_transaction();
			return false;
		}
	}
	if (!empty($credit_note->warehouse_return_id))
		$credit_type = 'WarehouseReceipt';
	hook_db_prewrite($credit_note, ST_CUSTCREDIT);
	if ($credit_invoice && !$trans_no) {
		// A regular invoice credit opened before an RMA must also see the new balance.
		$locked = db_fetch(db_query("SELECT version FROM ".TB_PREF."debtor_trans WHERE type=".ST_SALESINVOICE
			." AND trans_no=".(int)$credit_invoice." AND debtor_no=".(int)$credit_note->customer_id." FOR UPDATE",
			'Could not verify the credit invoice version'));
		if (!$locked || (is_array($credit_note->src_docs) && $locked['version'] != $credit_note->src_docs[$credit_invoice])) {
			cancel_transaction();
			return false;
		}
	}

	$company_data = get_company_prefs();
	$branch_data = get_branch_accounts($credit_note->Branch);

	add_new_exchange_rate(get_customer_currency($credit_note->customer_id), $credit_date, $credit_note->ex_rate);

	// DIM-SAL-003: resolve every credited line from its source invoice-line snapshot before any row is
	// written. A credit with no snapshotted source keeps the characterized E08 behavior (plan === null).
	$classification_plan = sales_credit_plan($credit_note, $credit_type);
	sales_fulfillment_apply_header($credit_note, $classification_plan);

	$promotion = $credit_invoice && isset($credit_note->applied_discounts) ? $credit_note->fulfillment_discount(true) : 0;
	$credit_note_total = $credit_note->get_items_total_dispatch() - $promotion;
	$freight_tax = $credit_note->get_shipping_tax();

	$taxes = $credit_note->get_taxes();

	$tax_total = 0;
	foreach ($taxes as $taxitem) {
		$taxitem['Value'] =  round2($taxitem['Value'], user_price_dec());
		$tax_total += $taxitem['Value'];
	}

	if ($credit_note->tax_included == 0) {
		$items_added_tax = $tax_total-$freight_tax;
		$freight_added_tax = $freight_tax;
	}
	else {
		$items_added_tax = 0;
		$freight_added_tax = 0;
	}
	// If the Customer Branch AR Account is set to a Bank Account,
	// the transaction will be settled at once.
	if (is_bank_account($branch_data['receivables_account']))
		$alloc = $credit_note_total + $items_added_tax + $credit_note->freight_cost + $freight_added_tax;
	else
		$alloc = 0;

	if (!isset($credit_note->order_no))
		$credit_note->order_no = 0;

	/*Now insert the Credit Note into the debtor_trans table with the allocations as calculated above*/
	// all amounts in debtor's currency
	$credit_no = write_customer_trans(ST_CUSTCREDIT, $trans_no, $credit_note->customer_id,
		$credit_note->Branch, $credit_date, $credit_note->reference,
		$credit_note_total + $promotion, -$promotion, $items_added_tax,
		$credit_note->freight_cost, $freight_added_tax,
		$credit_note->sales_type, $credit_note->order_no, $credit_note->ship_via,
		null, $alloc, 0, $credit_note->dimension_id, $credit_note->dimension2_id,
		$credit_note->payment, $credit_note->tax_included); 
	if ($credit_type === 'WriteOff')
		sales_credit_save_write_off($credit_no, $credit_note->customer_id, $write_off_acc);
	sales_credit_record_header($credit_note, $credit_no, $classification_plan);

	if ($trans_no==0)
		$credit_note->trans_no = array($credit_no=>0);
	else {
		delete_comments(ST_CUSTCREDIT, $credit_no);
		void_cust_allocations(ST_CUSTCREDIT, $credit_no, $credit_date);
		void_gl_trans(ST_CUSTCREDIT, $credit_no, true);
		void_stock_move(ST_CUSTCREDIT, $credit_no);
		void_trans_tax_details(ST_CUSTCREDIT, $credit_no);
	}
	if ($credit_invoice) {
		update_customer_trans_version(get_parent_type(ST_CUSTCREDIT), $credit_note->src_docs );

		$total = $credit_note_total + $credit_note->freight_cost + $items_added_tax 
			+ $freight_added_tax;

		if (!credit_sales_invoice_allocate($credit_invoice, $credit_no, $total, $credit_date))
			return false;
	}

	$total = 0;
	foreach ($credit_note->line_items as $line_no => $credit_line) {

		if ($credit_invoice && $credit_line->qty_dispatched!=$credit_line->qty_old )
			update_parent_line(ST_CUSTCREDIT, $credit_line->src_id,($credit_line->qty_dispatched - $credit_line->qty_old));

		$line_taxfree_price = get_tax_free_price_for_item($credit_line->stock_id, $credit_line->price, 0, $credit_note->tax_included, $credit_note->tax_group_array);

		$line_tax = get_full_price_for_item($credit_line->stock_id, $credit_line->price, 0, $credit_note->tax_included, $credit_note->tax_group_array) - $line_taxfree_price;

		$credit_line->standard_cost = get_unit_cost($credit_line->stock_id); 
		
		$credit_detail_id = write_customer_trans_detail_item(ST_CUSTCREDIT, $credit_no, $credit_line->stock_id,
			$credit_line->item_description, $credit_line->qty_dispatched,
			$credit_line->line_price(), $line_tax, $credit_line->discount_percent,
			$credit_line->standard_cost, $credit_line->src_id, $trans_no==0 ? 0:  $credit_line->id);
		sales_credit_record_line($credit_note, $credit_no, $line_no, $credit_detail_id, $classification_plan);

		if ($credit_type == 'Return')
			add_credit_movements_item($credit_note, $credit_line,
				$credit_type, ($line_taxfree_price+$line_tax)*(1-$credit_line->discount_percent), $credit_invoice, $line_no);

		$total += add_gl_trans_credit_costs($credit_note, $credit_line, $credit_no,
			$credit_date, $credit_type, $write_off_acc, $branch_data, $classification_plan, $line_no);
	} /*end of credit_line loop */

	// --- Serial/Batch return tracking integration ---
	if ($credit_type == 'Return') {
		$wms_ops_path = dirname(dirname(dirname(dirname(__FILE__))))
			. '/inventory/warehouse/includes/warehouse_operations.inc';
		if (file_exists($wms_ops_path)) {
			include_once($wms_ops_path);
			if (function_exists('process_credit_tracking_returns')) {
				process_credit_tracking_returns(
					$credit_note, $credit_no, $credit_date,
					isset($credit_note->Location) ? $credit_note->Location : ''
				);
			}
		}
	}

	/*Post credit note transaction to GL credit debtors,
	debit freight re-charged and debit sales */

	if ($promotion != 0)
		$total += add_gl_trans_customer(ST_CUSTCREDIT, $credit_no, $credit_date,
			$branch_data['sales_discount_account'], $credit_note->dimension_id, $credit_note->dimension2_id,
			$credit_note->get_promotion_tax() - $promotion, $credit_note->customer_id, 'The promotion discount reversal could not be inserted');

	if (($credit_note_total + $credit_note->freight_cost + $items_added_tax + $freight_added_tax) != 0) {

		$total += add_gl_trans_customer(ST_CUSTCREDIT, $credit_no, $credit_date, $branch_data['receivables_account'], $credit_note->dimension_id, $credit_note->dimension2_id,
			-($credit_note_total + $credit_note->freight_cost + $items_added_tax + $freight_added_tax),
			$credit_note->customer_id,
			'The total debtor GL posting for the credit note could not be inserted');
	}

	if ($credit_note->freight_cost != 0) {
		$total += add_gl_trans_customer(ST_CUSTCREDIT, $credit_no, $credit_date, $company_data['freight_act'], $credit_note->dimension_id, $credit_note->dimension2_id,
			$credit_note->get_tax_free_shipping(), $credit_note->customer_id,
			'The freight GL posting for this credit note could not be inserted');
	}

	foreach ($taxes as $taxitem) {
		if ($taxitem['Net'] != 0) {

			$ex_rate = get_exchange_rate_from_home_currency(get_customer_currency($credit_note->customer_id), $credit_note->document_date);
			add_trans_tax_details(ST_CUSTCREDIT, $credit_no, $taxitem['tax_type_id'],
				$taxitem['rate'], $credit_note->tax_included, $taxitem['Value'],
				$taxitem['Net'], $ex_rate,
				$credit_note->document_date, $credit_note->reference, TR_OUTPUT);
			// sales_gl_code is not set for taxexempt
			if (isset($taxitem['sales_gl_code']))
				$total += add_gl_trans_customer(ST_CUSTCREDIT, $credit_no, $credit_date, $taxitem['sales_gl_code'], $credit_note->dimension_id, $credit_note->dimension2_id,
				$taxitem['Value'], $credit_note->customer_id,
				'A tax GL posting for this credit note could not be inserted');
		}
	}
	/*Post a balance post if $total != 0 */
	add_gl_balance(ST_CUSTCREDIT, $credit_no, $credit_date, -$total, PT_CUSTOMER, $credit_note->customer_id);	

	add_comments(ST_CUSTCREDIT, $credit_no, $credit_date, $credit_note->Comments);

	if ($trans_no == 0)
		$Refs->save(ST_CUSTCREDIT, $credit_no, $credit_note->reference);

	// Phase 6: Reverse commission for credit note if advanced commissions enabled
	if (get_company_pref('use_advanced_commissions') && !empty($credit_note->salesman)) {
		global $path_to_root;
		if (!function_exists('reverse_commission_for_credit'))
			include_once($path_to_root . '/sales/includes/db/sales_commission_db.inc');
		$credit_base = $credit_note_total + $credit_note->freight_cost;
		reverse_commission_for_credit((int)$credit_note->salesman, $credit_no,
			$credit_note->customer_id, $credit_base, $credit_date);
	}

	hook_db_postwrite($credit_note, ST_CUSTCREDIT);
	commit_transaction();

	return $credit_no;
}

//----------------------------------------------------------------------------------------
// Insert a stock movement coming back in to show the credit note and
// 	a reversing stock movement to show the write off
//
function add_credit_movements_item(&$credit_note, &$credit_line, $credit_type, $price, $credited_invoice=0, $line_no=0) {
	global $path_to_root;

	//Chaitanya : Stamp current cost in stock moves $credit_line does not fetch cost
	$curr_std_cost = get_unit_cost($credit_line->stock_id);

	$reference = _('Return');
	if ($credited_invoice) 
		$reference .= ' '._('Ex Inv:').' ' . $credited_invoice;

	// --- Build extended tracking data from POST for serial/batch items ---
	$extended = array();
	$serial_batch_db_path = $path_to_root . '/inventory/includes/db/serial_batch_db.inc';
	if (file_exists($serial_batch_db_path)) {
		include_once($serial_batch_db_path);
		$tracking_mode = get_item_tracking_mode($credit_line->stock_id);

		if ($tracking_mode !== 'none') {
			// Get first serial ID from credit return data
			if (item_has_serial_tracking($credit_line->stock_id)) {
				$serial_key = 'credit_serial_' . $line_no;
				$serial_text = isset($_POST[$serial_key]) ? trim($_POST[$serial_key]) : '';
				if (!empty($serial_text)) {
					include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
					$serials = preg_split('/[\r\n,]+/', $serial_text);
					$first_sn = trim(reset($serials));
					if (!empty($first_sn)) {
						$serial = get_serial_number_by_code($first_sn, $credit_line->stock_id);
						if ($serial) {
							$extended['serial_id'] = (int)$serial['id'];
						}
					}
				}
			}

			// Get first batch ID from credit return data
			if (item_has_batch_tracking($credit_line->stock_id)) {
				$batch_key = 'credit_batch_' . $line_no;
				$batch_text = isset($_POST[$batch_key]) ? trim($_POST[$batch_key]) : '';
				if (!empty($batch_text)) {
					$entries = preg_split('/[\r\n;]+/', $batch_text);
					$first_entry = trim(reset($entries));
					if (!empty($first_entry) && strpos($first_entry, ':') !== false) {
						list($bid, $bqty) = explode(':', $first_entry, 2);
						$bid = (int)trim($bid);
						if ($bid > 0) {
							$extended['batch_id'] = $bid;
						}
					}
				}
			}

			$extended['stock_status'] = 'available';
		}
	}

	if (!empty($extended)) {
		add_stock_move_extended(ST_CUSTCREDIT, $credit_line->stock_id,
			key($credit_note->trans_no), $credit_note->Location,
			$credit_note->document_date, $reference, $credit_line->qty_dispatched,
			$curr_std_cost, $price, $extended);
	} else {
		add_stock_move(ST_CUSTCREDIT, $credit_line->stock_id,
			key($credit_note->trans_no), $credit_note->Location,
			$credit_note->document_date, $reference, $credit_line->qty_dispatched,
			$curr_std_cost, $price);
	}
}

//----------------------------------------------------------------------------------------

function add_gl_trans_credit_costs($order, $order_line, $credit_no, $date_, $credit_type, $write_off_gl_code, &$branch_data,
	$classification_plan = null, $line_no = null) {
	$stock_gl_codes = get_stock_gl_code($order_line->stock_id);
	$customer = debtors_master_entity::find($order->customer_id);
	// DIM-SAL-003: a snapshotted source line is reversed with its recorded pair (revenue and discount with
	// the invoice-line pair, COGS and stock with the delivery-line pair), never from a current default.
	// DIM-FND-005 keeps the characterized E08 equality/default adapter only for a legacy (unsnapshotted)
	// line; an explicit intent (including Explicitly Unassigned) is honored and never falls through.
	$planned_pair = dimension_source_revision_plan_line_pair($classification_plan, $line_no);
	$planned_cogs_pair = sales_credit_cogs_pair($classification_plan, $line_no);
	if ($planned_pair !== null) {
		$dim = $planned_pair[1];
		$dim2 = $planned_pair[2];
		$cogs_dim = $planned_cogs_pair[1];
		$cogs_dim2 = $planned_cogs_pair[2];
	}
	else {
		$dim = dimension_resolution_document_value(dimension_resolution_document_axis('sales',
			$order->dimension_id, $customer['dimension_id'], $stock_gl_codes['dimension_id'], 1,
			dimension_resolution_document_intent($order, 1)));
		$dim2 = dimension_resolution_document_value(dimension_resolution_document_axis('sales',
			$order->dimension2_id, $customer['dimension2_id'], $stock_gl_codes['dimension2_id'], 2,
			dimension_resolution_document_intent($order, 2)));
		$cogs_dim = $dim;
		$cogs_dim2 = $dim2;
	}

	$total = 0;
	/* insert gl_trans to credit stock and debit cost of sales at standard cost*/
	$unit_cost = get_unit_cost($order_line->stock_id);

	if ($credit_type !== 'WarehouseReceipt' && $stock_gl_codes['mb_flag'] != 'D' && $unit_cost != 0) {
		/*first the cost of sales entry*/

		$total += add_gl_trans_std_cost(ST_CUSTCREDIT, $credit_no, $date_, $stock_gl_codes['cogs_account'],
			$cogs_dim, $cogs_dim2, '', -($unit_cost * $order_line->qty_dispatched),
			PT_CUSTOMER, $order->customer_id,
			'The cost of sales GL posting could not be inserted');

		/*now the stock entry*/
		if ($credit_type == 'WriteOff')
			$stock_entry_account = $write_off_gl_code;
		else {
			$stock_gl_code = get_stock_gl_code($order_line->stock_id);
			$stock_entry_account = $stock_gl_code['inventory_account'];
		}

		$total += add_gl_trans_std_cost(ST_CUSTCREDIT, $credit_no, $date_, $stock_entry_account, $cogs_dim, $cogs_dim2,
			'', ($unit_cost * $order_line->qty_dispatched),
			PT_CUSTOMER, $order->customer_id,
			'The stock side (or write off) of the cost of sales GL posting could not be inserted');

	} /* end of if GL and stock integrated and standard cost !=0 */

	if ($order_line->line_price() != 0) {

		$line_taxfree_price =
		get_tax_free_price_for_item($order_line->stock_id, $order_line->price,
		  0, $order->tax_included, $order->tax_group_array);

		$line_tax = get_full_price_for_item($order_line->stock_id, $order_line->price,
		  0, $order->tax_included, $order->tax_group_array) - $line_taxfree_price;

		//Post sales transaction to GL credit sales

		// If there is a Branch Sales Account, then override with this,
		// else take the Item Sales Account
		if ($branch_data['sales_account'] != '')
			$sales_account = $branch_data['sales_account'];
		else
			$sales_account = $stock_gl_codes['sales_account'];
		$total += add_gl_trans_customer(ST_CUSTCREDIT, $credit_no, $date_, $sales_account, $dim, $dim2,
			($line_taxfree_price * $order_line->qty_dispatched), $order->customer_id,
			'The credit note GL posting could not be inserted');

		if ($order_line->discount_percent != 0) {

			$total += add_gl_trans_customer(ST_CUSTCREDIT, $credit_no, $date_, $branch_data['sales_discount_account'],
				$dim, $dim2, -($line_taxfree_price * $order_line->qty_dispatched * $order_line->discount_percent),
				$order->customer_id,
				'The credit note discount GL posting could not be inserted');

		} /*end of if discount !=0 */
	} /*if line_price!=0 */
	return $total;
}
