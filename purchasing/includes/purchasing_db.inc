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
include_once($path_to_root . '/purchasing/includes/supp_trans_class.inc');

include_once($path_to_root . '/includes/banking.inc');
include_once($path_to_root . '/includes/inventory.inc');
require_once __DIR__.'/../../inventory/includes/db/items_purchases_db.inc';

include_once($path_to_root . '/includes/date_functions.inc');

include_once($path_to_root . '/includes/db/allocations_db.inc');

include_once($path_to_root . '/purchasing/includes/db/supp_trans_db.inc');
include_once($path_to_root . '/purchasing/includes/db/po_db.inc');
include_once($path_to_root . '/purchasing/includes/db/grn_db.inc');
include_once($path_to_root . '/purchasing/includes/db/invoice_db.inc');
include_once($path_to_root . '/purchasing/includes/db/suppalloc_db.inc');
include_once($path_to_root . '/purchasing/includes/db/supp_payment_db.inc');
include_once($path_to_root . '/purchasing/includes/db/suppliers_db.inc');
include_once($path_to_root . '/purchasing/includes/db/purch_requisition_db.inc');
include_once($path_to_root . '/purchasing/includes/db/purch_rfq_db.inc');
include_once($path_to_root . '/purchasing/includes/db/purch_agreement_db.inc');
include_once($path_to_root . '/purchasing/includes/db/vendor_pricelist_db.inc');
include_once($path_to_root . '/purchasing/includes/db/purch_template_db.inc');
include_once($path_to_root . '/purchasing/includes/db/vendor_evaluation_db.inc');
include_once($path_to_root . '/purchasing/includes/db/purch_matching_db.inc');
include_once($path_to_root . '/purchasing/includes/db/reorder_purchasing_bridge_db.inc');
include_once($path_to_root . '/purchasing/includes/db/procurement_plan_db.inc');
include_once($path_to_root . '/purchasing/includes/db/purch_analytics_db.inc');

// add a supplier-related gl transaction
// $date_ is display date (non-sql)
// $amount is in SUPPLIERS'S currency
function add_gl_trans_supplier($type, $type_no, $date_, $account, $dimension, $dimension2, $amount, $supplier_id, $err_msg='', $rate=0, $memo='') {
	if ($err_msg == '')
		$err_msg = 'The supplier GL transaction could not be inserted';	
		
	return add_gl_trans($type, $type_no, $date_, $account, $dimension, $dimension2, $memo, $amount, get_supplier_currency($supplier_id), PT_SUPPLIER, $supplier_id, $err_msg, $rate);
}

if (!function_exists('get_purchase_price_source_label')) {
	function get_purchase_price_source_label($source) {
		$labels = array(
			'agreement' => _('Agreement'),
			'vendor_pricelist' => _('Pricelist'),
			'purch_data' => _('Purchase Data'),
			'manual' => _('Manual'),
		);

		return isset($labels[$source]) ? $labels[$source] : $source;
	}
}

function get_purchase_price($supplier_id, $stock_id, $quantity=0, $date='', $agreement_id=0) {
	$pricing_context = array(
		'supplier_id' => (int)$supplier_id,
		'stock_id' => $stock_id,
		'quantity' => (float)$quantity,
		'date' => $date !== '' ? $date : date2sql(Today()),
		'agreement_id' => (int)$agreement_id,
		'price' => 0,
		'source' => 'manual',
	);

	if (function_exists('get_supplier_pricing_context')) {
		$pricing_context = get_supplier_pricing_context(
			(int)$supplier_id,
			$stock_id,
			(float)$quantity,
			get_supplier_currency((int)$supplier_id),
			$pricing_context['date'],
			(int)$agreement_id,
			function_exists('get_company_pref') ? (bool)get_company_pref('use_vendor_pricelists') : true
		);
	}

	if (function_exists('hook_invoke_all'))
		hook_invoke_all('purch_price_compute', $pricing_context);

	return isset($pricing_context['price']) ? (float)$pricing_context['price'] : 0;
}

function get_purchase_conversion_factor($supplier_id, $stock_id) {
	if (function_exists('get_vendor_pricelist_match') && get_company_pref('use_vendor_pricelists')) {
		$pricelist_row = get_vendor_pricelist_match($supplier_id, $stock_id, 0, get_supplier_currency($supplier_id), date2sql(Today()), true);
		if ($pricelist_row && (float)$pricelist_row['conversion_factor'] > 0)
			return (float)$pricelist_row['conversion_factor'];
	}

	$data = get_purchase_data_row($supplier_id, $stock_id);
	if ($data !== false && (float)$data['conversion_factor'] > 0)
		return (float)$data['conversion_factor'];

	return 1;
}

function get_purchase_data_row($supplier_id, $stock_id) {
	$sql = "SELECT * FROM ".TB_PREF."purch_data 
		WHERE supplier_id = ".db_escape($supplier_id) . "
		AND stock_id = ".db_escape($stock_id);
	$result = db_query($sql, 'The supplier pricing details for ' . $stock_id . ' could not be retrieved');    

	return db_fetch($result);
}

function get_purchase_data($supplier_id, $stock_id) {
	$data = get_purchase_data_row($supplier_id, $stock_id);
	if (isset($data['supplier_description']))
		$data['supplier_description'] = htmlspecialchars((string)$data['supplier_description'], ENT_QUOTES | ENT_SUBSTITUTE, 'UTF-8', false);

	if (function_exists('get_vendor_pricelist_match')) {
		$pricelist_row = get_vendor_pricelist_match($supplier_id, $stock_id, 0, get_supplier_currency($supplier_id), date2sql(Today()), true);
		if ($pricelist_row) {
			if ($data === false)
				$data = array('supplier_id' => $supplier_id, 'stock_id' => $stock_id);
			$data['vendor_pricelist_id'] = $pricelist_row['id'];
			$data['vendor_uom'] = $pricelist_row['vendor_uom'];
			$data['conversion_factor'] = $pricelist_row['conversion_factor'];
			$data['supplier_description'] = $pricelist_row['vendor_product_name'] !== ''
				? $pricelist_row['vendor_product_name']
				: (isset($data['supplier_description']) ? $data['supplier_description'] : '');
			$data['effective_unit_price'] = $pricelist_row['effective_unit_price'];
			$data['price_source'] = 'vendor_pricelist';
		}
	}

	return $data;
}

function add_or_update_purchase_data($supplier_id, $stock_id, $price, $description='', $uom='') {
	require_once __DIR__.'/../../includes/tracking/tracking_composite_metadata_writer.inc';
	if (!begin_transaction()) dimension_financial_reference_failure();
	try {
	$key=array('supplier_id'=>$supplier_id,'stock_id'=>$stock_id);
	$rows=dimension_composite_metadata_rows('purch_data',$key);
	if (!$rows || db_num_rows($rows)>1) dimension_financial_reference_failure();
	$data=db_num_rows($rows)?db_fetch_assoc($rows):false;

	$description_sql = supplier_description_sql($description);
	if ($data === false) {
		$sql = "INSERT INTO ".TB_PREF."purch_data (supplier_id, stock_id, price, suppliers_uom,
			conversion_factor, supplier_description) VALUES (".db_escape($supplier_id)
			.", ".db_escape($stock_id).", ".db_escape($price).", "
			.db_escape($uom).", 1, ".$description_sql.")";
		if (!dimension_composite_metadata_write('purch_data',null,array(),function($admitted)use($sql,$supplier_id,$stock_id){if(!db_query($sql, 'The supplier purchasing details could not be added'))return false;return !function_exists('sync_purchase_data_to_vendor_pricelist') || sync_purchase_data_to_vendor_pricelist($supplier_id,$stock_id);},false,$key)) dimension_financial_reference_failure();
		if (!commit_transaction()) dimension_financial_reference_failure();
		return true;
	}	
	//$price = round($price * $data['conversion_factor'], user_price_dec());
	$sql = "UPDATE ".TB_PREF."purch_data SET price=".db_escape($price);
	if ($uom != "")
		$sql .= ",suppliers_uom=".db_escape($uom);
	if ($description != '')
		$sql .= ",supplier_description=".$description_sql;
	$sql .= " WHERE stock_id=".db_escape($stock_id)." AND supplier_id=".db_escape($supplier_id);
	if (!dimension_composite_metadata_write('purch_data',$key,array(),function($admitted)use($sql,$supplier_id,$stock_id){if(!db_query($sql, 'The supplier purchasing details could not be updated'))return false;return !function_exists('sync_purchase_data_to_vendor_pricelist') || sync_purchase_data_to_vendor_pricelist($supplier_id,$stock_id);})) dimension_financial_reference_failure();
	if (!commit_transaction()) dimension_financial_reference_failure();
	return true;
	} catch (Exception $e) {cancel_transaction();throw $e;} catch (Throwable $e) {cancel_transaction();throw $e;}
}

function get_po_prepayments($supp_trans) {
	// collect purchase order line ids
	$allocations = array();
	$line_ids = array();
	foreach($supp_trans->grn_items as $item)
		if ($item->po_detail_item)
			$line_ids[] = $item->po_detail_item;

	if (!count($line_ids))
		return $allocations;

	$sql = "SELECT DISTINCT allocs.*
		FROM ".TB_PREF."supp_allocations allocs 
			LEFT JOIN ".TB_PREF."purch_order_details line ON line.order_no=allocs.trans_no_to AND trans_type_to=".ST_PURCHORDER."
		WHERE line.po_detail_item IN(".implode(',', array_values($line_ids)).")";

	$result = db_query($sql, 'Cannot retrieve po prepayments');

	while($dat = db_fetch($result)) {
		$allocations[] = $dat;
	}

	return $allocations;
}

//
//	Add Purchase Order, GRN or Purchase Invoice with parent auto documents (if any)
//
/** Recheck current accounting-period settings under the owning direct-document transaction. */
function direct_supplier_period_authorized($cart) {
	if (empty($GLOBALS['transaction_level']) || !is_string($cart->orig_order_date) || !is_date($cart->orig_order_date))
		return false;
	$date = date2sql($cart->orig_order_date);
	$result = db_query("SELECT name,value FROM ".TB_PREF."sys_prefs WHERE name IN ('f_year','gl_closing_date')"
		." ORDER BY name FOR UPDATE", 'Could not verify current purchasing period settings');
	if (!$result)
		return false;
	$settings = array();
	while ($row = db_fetch($result))
		$settings[$row['name']] = $row['value'];
	if (!isset($settings['f_year'], $settings['gl_closing_date'])
		|| (string)(int)$settings['f_year'] !== (string)$settings['f_year'] || (int)$settings['f_year'] <= 0)
		return false;
	$closing_date = $settings['gl_closing_date'];
	if ($closing_date !== '' && $closing_date !== '0000-00-00') {
		if (!preg_match('/^([0-9]{4})-([0-9]{2})-([0-9]{2})$/D', $closing_date, $parts)
			|| !checkdate((int)$parts[2], (int)$parts[3], (int)$parts[1]) || $date <= $closing_date)
			return false;
	}
	$sql = "SELECT id,begin,end,closed FROM ".TB_PREF."fiscal_year WHERE ";
	if ($_SESSION['wa_current_user']->can_access('SA_MULTIFISCALYEARS'))
		$sql .= "begin<=".db_escape($date)." AND end>=".db_escape($date);
	else
		$sql .= "id=".db_escape($settings['f_year']);
	$result = db_query($sql.' ORDER BY id FOR UPDATE', 'Could not verify current purchasing fiscal year');
	if (!$result)
		return false;
	while ($year = db_fetch($result))
		if ((string)$year['closed'] === '0' && $year['begin'] <= $date && $date <= $year['end'])
			return true;
	return false;
}

/** Recheck the admitted company, command identity and current role between direct stages. */
function direct_supplier_transaction_authorized($cart, $original, $order_no, $creation_context = null) {
	return purchase_order_creation_authorized($original)
		&& ($creation_context === null || purchase_order_creation_context($cart) === $creation_context)
		&& $cart->is_current_company()
		&& (string)$cart->order_no === (string)$order_no
		&& (string)$cart->company === (string)$original->company
		&& $cart->company_prefix === $original->company_prefix
		&& $cart->trans_type === $original->trans_type
		&& (string)$cart->supplier_id === (string)$original->supplier_id
		&& $cart->orig_order_date === $original->orig_order_date
		&& direct_supplier_period_authorized($cart);
}

/** Publish generated direct-document identities only after the complete native command succeeds. */
function publish_direct_supplier_cart($cart, $submitted_cart) {
	foreach (get_object_vars($cart) as $key => $value)
		$submitted_cart->$key = $value;
}

/** Dispatch a native new document under one current core-policy transaction. */
function submit_or_post_purchase_document($cart, $context = array()) {
	global $path_to_root;
	if (!purchase_order_creation_authorized($cart) || !class_exists('ApprovalWorkflow'))
		return false;
	$type = $cart->trans_type;
	$identity = purchase_order_creation_context($cart);
	$working = clone $cart;
	foreach ($cart->line_items as $key => $line)
		$working->line_items[$key] = clone $line;
	if (!begin_transaction()) return false;
	$refusal = _('The purchase document could not be submitted or posted. Reload it before retrying.');
	try {
		$amount = $cart->get_trans_total();
		if ($type == ST_PURCHORDER) $working->approval_gross_amount = $amount;
		if ($type == ST_SUPPINVOICE) {
			include_once($path_to_root.'/purchasing/includes/db/direct_purchase_integrity_db.inc');
			$working->direct_finance_binding = direct_purchase_financial_binding($working);
			$amount = $working->direct_finance_binding['amount'];
		}
		$approval = new ApprovalWorkflow($_SESSION['wa_current_user']->access, $_SESSION['wa_current_user']->user);
		$governed = $type == ST_PURCHORDER || $type == ST_SUPPINVOICE || ($type == ST_SUPPRECEIVE && ApprovalWorkflow::isRegistered($type));
		if ($governed && !ApprovalWorkflow::isRegistered($type))
			throw new RuntimeException('Purchase approval registration is unavailable.');
		$required = $governed && $approval->isApprovalRequired($type, $amount, true);
		$dimension_snapshot = null;
		if ($required && $type == ST_PURCHORDER && purchasing_classification_schema_ready()) {
			// DIM-PUR-002: seal the exact header/line intent this submission already resolved.
			$classification = purchasing_classification_capture_cart($working);
			$dimension_snapshot = purchasing_classification_approval_request($classification);
			if ($dimension_snapshot === null)
				throw new RuntimeException('Purchase order classification envelope is unavailable.');
		}
		if ($required) {
			$data = collect_purchase_order_data($working);
			if ($data === false) throw new RuntimeException('Purchase approval envelope is unavailable.');
			if ($type == ST_SUPPRECEIVE) {
				$data['typed'] = \Notrinos\Core\WaitingDocument::typedLines(array_keys(\Notrinos\Core\EntryDocuments::receiptFields()), array_keys($working->line_items));
				$data = \Notrinos\Core\WaitingDocument::saveDates($data, array('orig_order_date', 'due_date'));
			}
			if ($dimension_snapshot !== null)
				$context['dimension_snapshot'] = $dimension_snapshot;
			$result = $approval->submit($type, $data, $amount, $context, true);
			if (!in_array($result['status'], array('pending','auto_approved'), true)) {
				$refusal = !empty($result['message']) ? $result['message'] : \Notrinos\Core\ApprovalGuidance::submissionFailure($result['status'], $type);
				throw new RuntimeException('Purchase approval submission failed.');
			}
		} else {
			$number = add_direct_supp_trans($working);
			if (!$number || ($governed && $approval->isApprovalRequired($type, $amount, true)))
				throw new RuntimeException('Purchase posting or current approval policy changed.');
			$result = array('status'=>'posted','trans_no'=>$number);
		}
		if (!purchase_order_creation_authorized($cart) || purchase_order_creation_context($cart) !== $identity
			|| empty($GLOBALS['transaction_level']))
			throw new RuntimeException('Purchase dispatch authority changed.');
		if (!commit_transaction()) {
			if (!empty($GLOBALS['transaction_level']))
				throw new RuntimeException('Purchase dispatch commit failed.');
			display_error(_('The purchase document was committed, but resource cleanup needs recovery. Reload it before continuing.'));
		}
		if (!$required) publish_direct_supplier_cart($working, $cart);
		return $result;
	} catch (Exception $exception) {
		cancel_transaction();
		display_error($refusal);
		return false;
	} catch (Throwable $exception) {
		cancel_transaction();
		throw $exception;
	}
}

/** Create a native direct document, optionally preserving its approved business intent. */
function add_direct_supp_trans($cart, $preserve_approved_intent = false) {
	global $Refs, $type_shortcuts, $path_to_root;
	if (!purchase_order_creation_authorized($cart))
		return false;
	if ($cart->trans_type == ST_PURCHORDER)
		return add_po($cart);
	$creation_context = purchase_order_creation_context($cart);
	$original = clone $cart;
	foreach ($cart->line_items as $key => $line)
		$original->line_items[$key] = clone $line;
	// Native SQL errors can terminate a request rather than throw. Keep the
	// session/submitted cart unchanged until the complete command commits.
	$submitted_cart = $cart;
	$cart = clone $cart;
	foreach ($cart->line_items as $key => $line)
		$cart->line_items[$key] = clone $line;
	if (!begin_transaction())
		return false;
	try {
		if (!direct_supplier_period_authorized($cart))
			throw new RuntimeException('Direct purchasing accounting period is closed or unavailable.');
		if ($preserve_approved_intent) {
			include_once($path_to_root.'/purchasing/includes/db/direct_purchase_integrity_db.inc');
			$effect_context = direct_purchase_effect_context();
			$financial_binding = direct_purchase_financial_binding($cart,
				isset($cart->direct_finance_binding) ? $cart->direct_finance_binding : null);
		}
		if ($cart->trans_type != ST_PURCHORDER) {
			// for direct grn/invoice set same dates for lines as for whole document
			foreach ($cart->line_items as $line_no =>$line)
				$cart->line_items[$line_no]->req_del_date = $cart->orig_order_date;
		}

		$ref = $cart->reference;
		if ($cart->trans_type != ST_PURCHORDER) {
			$cart->reference = 'auto';
		}
		$order_no = add_po($cart, 0, $preserve_approved_intent);
		if (!$order_no)
			throw new RuntimeException('Direct purchase order parent failed.');
		$cart->order_no = $order_no;
		if (!direct_supplier_transaction_authorized($cart, $original, $order_no, $creation_context))
			throw new RuntimeException('Direct purchase authority changed after parent creation.');
		$parent_effects = $preserve_approved_intent ? purchase_order_creation_native_state($order_no) : null;
		if ($preserve_approved_intent) direct_purchase_financial_binding($cart, $financial_binding);

		//Direct GRN
		if ($cart->trans_type == ST_SUPPRECEIVE)
			$cart->reference = $ref;
		if ($cart->trans_type != ST_SUPPINVOICE)
			$cart->Comments = $cart->reference; //grn does not hold supp_ref
		foreach($cart->line_items as $key => $line)
			$cart->line_items[$key]->receive_qty = $line->quantity;
		$grn_no = add_grn($cart, $preserve_approved_intent);
		if (!$grn_no)
			throw new RuntimeException('Direct goods receipt failed.');
		if (!direct_supplier_transaction_authorized($cart, $original, $order_no, $creation_context))
			throw new RuntimeException('Direct purchase authority changed after receipt.');
		if ($preserve_approved_intent) {
			direct_purchase_financial_binding($cart, $financial_binding);
			direct_purchase_assert_native_effects($parent_effects, purchase_order_creation_native_state($order_no));
			$receipt_effects = direct_purchase_native_effect_state(ST_SUPPRECEIVE, $grn_no, $effect_context, false);
		}
		if ($cart->trans_type == ST_SUPPRECEIVE) {
			if (!commit_transaction()) {
				if (!empty($GLOBALS['transaction_level']))
					throw new RuntimeException('Direct purchase commit failed.');
				display_error(_('The purchase document was committed, but resource cleanup needs recovery. Reload it before continuing.'));
			}
			publish_direct_supplier_cart($cart, $submitted_cart);
			return $grn_no;
		}
		//	Direct Purchase Invoice
		$inv = new supp_trans(ST_SUPPINVOICE);
		$inv->Comments = $cart->Comments;
		$inv->supplier_id = $cart->supplier_id;
		$inv->tran_date = $cart->orig_order_date;
		$inv->due_date = $cart->due_date;
		$inv->dimension = $cart->dimension;
		$inv->dimension2 = $cart->dimension2;
		$inv->reference = $ref;
		$inv->supp_reference = $cart->supp_ref;
		$inv->tax_included = $cart->tax_included;
		$supp = suppliers_entity::find($cart->supplier_id);
		$inv->tax_group_id = $supp['tax_group_id'];
		$inv->ov_amount = $inv->ov_gst = $inv->ov_discount = 0;
		$total = 0;
			foreach($cart->line_items as $key => $line) {
			$inv->add_grn_to_trans($line->grn_item_id, $line->po_detail_rec, $line->stock_id,
				$line->item_description, $line->receive_qty, 0, $line->receive_qty,
				$line->price, $line->price, true, get_unit_cost($line->stock_id), '');
			$total += round2(($line->receive_qty * $line->price), user_price_dec());
		}
		$inv->tax_overrides = $cart->tax_overrides;
		if (!$inv->tax_included) {
			$taxes = $inv->get_taxes($inv->tax_group_id, 0, false);
			foreach( $taxes as $taxitem) {
				$total += isset($taxitem['Override']) ? $taxitem['Override'] : $taxitem['Value'];
			}
		}
		$inv->currency = $cart->curr_code;
		$inv->ex_rate = $cart->ex_rate;

		$inv_no = add_supp_invoice($inv, array('preserve_approved_intent'=>$preserve_approved_intent));
		if (!$inv_no)
			throw new RuntimeException('Direct supplier invoice failed.');
		if (!direct_supplier_transaction_authorized($cart, $original, $order_no, $creation_context)
			|| (string)$inv->supplier_id !== (string)$original->supplier_id || $inv->trans_type != ST_SUPPINVOICE
			|| $inv->tran_date !== $original->orig_order_date)
			throw new RuntimeException('Direct purchase authority changed after invoice.');
		if ($preserve_approved_intent) {
			direct_purchase_financial_binding($cart, $financial_binding);
			direct_purchase_assert_native_effects($parent_effects, purchase_order_creation_native_state($order_no));
			direct_purchase_assert_native_effects($receipt_effects,
				direct_purchase_native_effect_state(ST_SUPPRECEIVE, $grn_no, $effect_context, false));
			$invoice_effects = direct_purchase_native_effect_state(ST_SUPPINVOICE, $inv_no, $effect_context, false);
			$posted_invoice = $invoice_effects['header'][0];
			if (round2($posted_invoice['ov_amount'] + $posted_invoice['ov_gst'] + $posted_invoice['ov_discount']
				- $financial_binding['amount'], $financial_binding['precision']) != 0)
				throw new RuntimeException('Native direct invoice total differs from its approved gross amount.');
		}

		if ($cart->cash_account) {
			$pmt_no = write_supp_payment(0, $inv->supplier_id, $cart->cash_account,	$inv->tran_date, $Refs->get_next(ST_SUPPAYMENT, null, $inv->tran_date), $total, 0, _('Payment for:').$inv->supp_reference.' ('.$type_shortcuts[ST_SUPPINVOICE].$inv_no.')'.' '.$cart->Comments, 0, 0, $cart->dimension, $cart->dimension2, $preserve_approved_intent);
			if (!$pmt_no)
				throw new RuntimeException('Direct supplier payment failed.');
			if (!direct_supplier_transaction_authorized($cart, $original, $order_no, $creation_context))
				throw new RuntimeException('Direct purchase authority changed after payment.');
			add_supp_allocation($total, ST_SUPPAYMENT, $pmt_no, ST_SUPPINVOICE, $inv_no, $inv->supplier_id, $inv->tran_date);
			update_supp_trans_allocation(ST_SUPPINVOICE, $inv_no, $inv->supplier_id);
			update_supp_trans_allocation(ST_SUPPAYMENT, $pmt_no, $inv->supplier_id);
			if ($preserve_approved_intent)
				direct_purchase_assert_cash_allocation($inv_no, $pmt_no, $inv->supplier_id, $total, $inv->tran_date, $effect_context);
		}
		if ($preserve_approved_intent) {
			direct_purchase_financial_binding($cart, $financial_binding);
			direct_purchase_assert_native_effects($parent_effects, purchase_order_creation_native_state($order_no));
			direct_purchase_assert_native_effects($receipt_effects,
				direct_purchase_native_effect_state(ST_SUPPRECEIVE, $grn_no, $effect_context, false));
			direct_purchase_assert_native_effects($invoice_effects,
				direct_purchase_native_effect_state(ST_SUPPINVOICE, $inv_no, $effect_context, false));
		}
		if (!commit_transaction()) {
			if (!empty($GLOBALS['transaction_level']))
				throw new RuntimeException('Direct purchase commit failed.');
			display_error(_('The purchase document was committed, but resource cleanup needs recovery. Reload it before continuing.'));
		}
		publish_direct_supplier_cart($cart, $submitted_cart);
		return $inv_no;
	} catch (Exception $exception) {
		cancel_transaction();
		foreach (get_object_vars($cart) as $key => $value)
			if (!property_exists($original, $key))
				unset($cart->$key);
		foreach (get_object_vars($original) as $key => $value)
			$cart->$key = $value;
		return false;
	} catch (Throwable $exception) {
		cancel_transaction();
		foreach (get_object_vars($cart) as $key => $value)
			if (!property_exists($original, $key))
				unset($cart->$key);
		foreach (get_object_vars($original) as $key => $value)
			$cart->$key = $value;
		throw $exception;
	}
}
