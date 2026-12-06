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
//----------------------------------------------------------------------------------
//	The event catalog: every event the core and its first-party modules dispatch to extension hooks.
//
// An extension handles an event with a method of the same name on its hooks_<package> class. The handler receives
// ($data, $opts); it declares $data by reference when it changes the payload of a "filter" or "before" event.
//
// Each entry says:
//   owner    the module that dispatches the event
//   kind     before  runs before the record is written; a handler may change the payload the writer reads
//                    afterwards. Version 1 has no veto: a handler cannot refuse the write by its return value.
//            after   runs after the record is written; the return value and payload changes are ignored.
//            filter  a calculation or check: a handler may change the payload, and the caller uses the result.
//            build   a handler adds entries (menus, tabs, registry entries) to the object it receives.
//            query   the dispatcher uses a handler's return value (see dispatch).
//            render  runs while a page is drawn; the return value is ignored.
//   dispatch all     hook_invoke_all(): every handler runs, in extension order.
//            first   hook_invoke_first(): the first non-null return value wins.
//            last    hook_invoke_last(): the last installed extension's non-null return value wins.
//            one     hook_invoke(): one named extension only.
//            direct  the core calls the method itself (extension activation), not through a dispatcher.
//   data     the type of $data; opts the type of $opts (see event_payload_type_matches() for the type words).
//   keys     the keys $data always carries when it is an array (it may carry more).
//   version  the payload contract version; a changed payload gets a new version and a note here.
//   about    when the event runs and what a handler may do.
//
// The dispatchers check the payload of a catalogued event before its first handler runs and refuse the dispatch
// with a warning when it does not match, so a handler never receives a payload its contract does not promise.
// An extension may dispatch its own events with names outside the catalog; those are not checked. The default test
// test_event_catalog refuses an uncatalogued event name, a dispatcher or argument count that differs from the
// catalog, and a catalogued event without a dispatch site.

/**
 * Return the event catalog: event name => contract (see the file header for the fields).
 *
 * @return array<string,array<string,mixed>>
 */
function event_catalog()
{
	static $catalog = null;
	if ($catalog !== null)
		return $catalog;

	$catalog = array(
		// Core: extension lifecycle and application structure.
		'install_tabs' => event_contract('core', 'build', 'all', 'object', 'null',
			'NotrinosErp::init(): add application tabs with $data->add_application().'),
		'install_options' => event_contract('core', 'build', 'all', 'object', 'null',
			'Each application, while it is built: add menu entries with $data->add_rapp_function() and friends.'),
		'install_access' => event_contract('core', 'query', 'one', 'null', 'null',
			'add_access_extensions(): return array($security_areas, $security_sections) for the extension.'),
		'install_extension' => event_contract('core', 'query', 'one', 'null', 'null',
			'The package installer, once for all companies: return false to refuse the installation.'),
		'uninstall_extension' => event_contract('core', 'query', 'one', 'null', 'null',
			'The package installer, before the files are removed: return false to refuse the removal.'),
		'activate_extension' => event_contract('core', 'query', 'direct', 'id', 'bool',
			'activate_hooks(): ($company, $check_only) for one company; return false to refuse the activation.'),
		'deactivate_extension' => event_contract('core', 'query', 'direct', 'id', 'bool',
			'activate_hooks(): ($company, $check_only) for one company; return false to refuse the deactivation.'),

		// Core: pages, sign-in and documents.
		'pre_header' => event_contract('core', 'render', 'all', 'array', 'null',
			'page_header(), before the page header is drawn: $data holds the page_header() arguments.'),
		'pre_footer' => event_contract('core', 'render', 'all', 'array', 'null',
			'page_footer(), before the page footer is drawn: $data holds the page_footer() arguments.'),
		'index_startup_redirect' => event_contract('core', 'query', 'last', 'array', 'null',
			'index.php after the application tab is chosen: return a URL to open instead.',
			array('path_to_root', 'selected_application', 'application')),
		'authenticate' => event_contract('core', 'query', 'last', 'string', 'string|null',
			'Sign-in and password change: ($login, $password); return true or false, or null to leave it to the core.'),
		'retrieve_exrate' => event_contract('core', 'query', 'last', 'string', 'string',
			'Exchange rate lookup: ($currency, $sql_date); return the rate, or null to leave it to the core.'),
		'price_in_words' => event_contract('core', 'query', 'last', 'numeric', 'id',
			'Printed documents: ($amount, $document_type); return the amount in words, or null for the core text.'),
		'tax_report_done' => event_contract('core', 'after', 'all', 'null', 'null',
			'The end of the tax report (report 709).'),
		'get_dispatchable_quantity' => event_contract('core', 'query', 'first', 'object', 'array',
			'Customer delivery, per line: ($line_item, array($location, $date, $qoh)); return the quantity to'
			.' dispatch, a CSS class pair, or "skip" to hide the line.'),

		// Core: transaction writes. $data is the cart or the argument array, $opts the transaction type.
		'db_prewrite' => event_contract('core', 'before', 'all', 'array|object', 'id',
			'Before a transaction is written. Module guards seal what an extension may not change.'),
		'db_postwrite' => event_contract('core', 'after', 'all', 'array|object', 'id',
			'After a transaction is written. Module guards restore and record what an extension changed.'),
		'db_prevoid' => event_contract('core', 'before', 'all', 'id', 'id',
			'Before a transaction is voided: ($trans_type, $trans_no).'),

		// Formula framework and designer.
		'formula_register_providers' => event_contract('formula', 'build', 'all', 'object', 'object',
			'Before the formula registries are frozen: ($function_registry, $variable_registry).'),
		'formula_designer_register_fields' => event_contract('formula', 'build', 'all', 'object', 'string',
			'Formula Designer field registry of a module, before it is frozen: ($registry, $module).'),
		'formula_designer_register_templates' => event_contract('formula', 'build', 'all', 'object', 'string',
			'Formula Designer template registry of a module, before it is frozen: ($registry, $module).'),

		// Shared user interface.
		'kanban_before_render' => event_contract('ui', 'render', 'all', 'string', 'null',
			'Before a kanban board is drawn: $data is the board id.'),
		'kanban_after_render' => event_contract('ui', 'render', 'all', 'string', 'null',
			'After a kanban board is drawn: $data is the board id.'),

		// Sales.
		'sales_margin_calculate' => event_contract('sales', 'after', 'all', 'array', 'object',
			'Sales cart margins: $data is line number => sell, cost and margin; $opts is the cart.'),
		'sales_template_apply' => event_contract('sales', 'filter', 'all', 'object', 'id',
			'A quotation template was applied: ($cart, $template_id); a handler may change the cart.'),
		'sales_price_compute' => event_contract('sales', 'filter', 'all', 'array', 'array',
			'Price list price of an item: a handler may change $data (price, source, rule).',
			array('price'), array('stock_id', 'customer_id', 'quantity', 'branch_code', 'sales_type', 'currency', 'date')),
		'sales_price_override' => event_contract('sales', 'filter', 'all', 'numeric', 'array',
			'The final price list price: a handler may replace $data.',
			array(), array('stock_id', 'customer_id', 'quantity', 'branch_code', 'sales_type', 'currency', 'date')),
		'sales_pricelist_before_save' => event_contract('sales', 'before', 'all', 'array', 'null',
			'Before a price list is added or changed: $data holds the fields being written.'),
		'sales_pricelist_after_save' => event_contract('sales', 'after', 'all', 'id', 'null',
			'After a price list is added or changed: $data is its id.'),
		'sales_discount_calculate' => event_contract('sales', 'filter', 'all', 'array', 'object',
			'Automatic discounts of a cart: a handler may change the list in $data; $opts is the cart.'),
		'sales_discount_before_apply' => event_contract('sales', 'before', 'all', 'array', 'object',
			'Before a discount program is applied: $data is the program row, $opts the cart.', array('id')),
		'sales_discount_after_apply' => event_contract('sales', 'after', 'all', 'id', 'object',
			'After a discount program was applied: ($program_id, $cart).'),
		'sales_coupon_validate' => event_contract('sales', 'filter', 'all', 'array', 'array',
			'Coupon check: a handler may resolve it by setting valid, program, coupon and message in $data.',
			array('valid', 'program', 'coupon', 'message'), array('code', 'debtor_no')),
		'sales_credit_check' => event_contract('sales', 'filter', 'all', 'array', 'array',
			'Customer credit check: a handler may change the verdict in $data.',
			array('allowed'), array('debtor_no', 'amount')),
		'sales_credit_hold_placed' => event_contract('sales', 'after', 'all', 'id', 'id',
			'A credit hold was placed: ($hold_id, $debtor_no).'),
		'sales_credit_hold_released' => event_contract('sales', 'after', 'all', 'id', 'id',
			'A credit hold was released: ($hold_id, $debtor_no).'),
		'sales_commission_calculate' => event_contract('sales', 'filter', 'all', 'numeric', 'array',
			'A commission amount before it is saved: a handler may change $data.',
			array(), array('salesman_id', 'plan_id', 'trans_type', 'trans_no', 'debtor_no', 'base_amount', 'date')),
		'sales_commission_approved' => event_contract('sales', 'after', 'all', 'array', 'null',
			'Commission entries were approved: $data is the list of entry ids.'),
		'sales_commission_paid' => event_contract('sales', 'after', 'all', 'array', 'string',
			'Commission entries were paid: ($entry_ids, $payment_reference).'),
		'sales_quote_won' => event_contract('sales', 'after', 'all', 'id', 'id',
			'A quotation was won and its CRM opportunity marked: ($order_no, $opportunity_id).'),
		'sales_quote_lost' => event_contract('sales', 'after', 'all', 'id', 'id',
			'A quotation was lost and its CRM opportunity marked: ($order_no, $opportunity_id).'),
		'sales_agreement_before_save' => event_contract('sales', 'before', 'all', 'array', 'null',
			'Before a sales agreement is added or changed: $data holds the fields being written.',
			array('agreement_type', 'debtor_no')),
		'sales_agreement_after_save' => event_contract('sales', 'after', 'all', 'id', 'null',
			'After a sales agreement is added or changed: $data is its id.'),
		'sales_agreement_activated' => event_contract('sales', 'after', 'all', 'id', 'null',
			'A sales agreement became active: $data is its id.'),
		'sales_agreement_expired' => event_contract('sales', 'after', 'all', 'id', 'null',
			'A sales agreement expired: $data is its id.'),
		'sales_agreement_renewed' => event_contract('sales', 'after', 'all', 'id', 'id',
			'A sales agreement was renewed: ($old_id, $new_id).'),
		'sales_agreement_order_created' => event_contract('sales', 'after', 'all', 'id', 'id',
			'A sales order was written from an agreement: ($agreement_id, $order_no).'),
		'sales_rma_before_save' => event_contract('sales', 'before', 'all', 'array', 'null',
			'Before a return authorization is added: $data holds its customer and source document.',
			array('debtor_no', 'branch_code', 'source_type', 'source_no')),
		'sales_rma_authorized' => event_contract('sales', 'after', 'all', 'id', 'null',
			'A return authorization was authorized: $data is its id.'),
		'sales_rma_rejected' => event_contract('sales', 'after', 'all', 'id', 'string',
			'A return authorization was rejected: ($rma_id, $reason).'),
		'sales_rma_wh_return_created' => event_contract('sales', 'after', 'all', 'id', 'id',
			'A warehouse return was created from a return authorization: ($rma_id, $warehouse_return_id).'),
		'sales_rma_credit_created' => event_contract('sales', 'after', 'all', 'id', 'id',
			'A credit note was created from a return authorization: ($rma_id, $credit_no).'),
		'sales_rma_replacement_created' => event_contract('sales', 'after', 'all', 'id', 'id',
			'A replacement order was created from a return authorization: ($rma_id, $order_no).'),

		// Purchasing.
		'purch_price_compute' => event_contract('purchasing', 'filter', 'all', 'array', 'null',
			'Supplier price of an item: a handler may change the price and its source in $data.',
			array('supplier_id', 'stock_id', 'price', 'source')),
		'purch_template_applied' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A purchase order template was applied.', array('template_id', 'purchase_order', 'template')),
		'purch_agreement_before_save' => event_contract('purchasing', 'before', 'all', 'array', 'null',
			'Before a purchase agreement is added or changed: $data holds the fields being written.',
			array('agreement_type', 'supplier_id')),
		'purch_agreement_confirmed' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A purchase agreement was confirmed.', array('agreement_id')),
		'purch_agreement_expired' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A purchase agreement expired.', array('agreement_id')),
		'purch_agreement_renewed' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A purchase agreement was renewed.', array('old_id', 'new_id')),
		'purch_agreement_po_created' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A purchase order was written from an agreement.', array('agreement_id', 'po_no')),
		'purch_requisition_before_save' => event_contract('purchasing', 'before', 'all', 'array', 'null',
			'Before a purchase requisition header is written: the writer checks $data again after the handlers.'),
		'purch_requisition_submitted' => event_contract('purchasing', 'after', 'all', 'id', 'null',
			'A purchase requisition was submitted for approval: $data is its id.'),
		'purch_requisition_approved' => event_contract('purchasing', 'after', 'all', 'id', 'null',
			'A purchase requisition was approved: $data is its id.'),
		'purch_requisition_rejected' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A purchase requisition was rejected.', array('requisition_id', 'reason')),
		'purch_requisition_from_mr' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A purchase requisition was created from a material request.', array('requisition_id', 'material_request_id')),
		'purch_requisition_po_created' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'Purchase orders were written from a requisition.', array('requisition_id', 'po_numbers')),
		'purch_rfq_before_save' => event_contract('purchasing', 'before', 'all', 'array', 'null',
			'Before a request for quotation is added or changed: $data holds the fields being written.',
			array('rfq_type', 'description')),
		'purch_rfq_sent' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A request for quotation was sent to vendors.', array('rfq_id', 'vendor_ids')),
		'purch_rfq_response_received' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A vendor response was recorded.', array('rfq_id', 'supplier_id', 'rfq_vendor_id')),
		'purch_rfq_compare' => event_contract('purchasing', 'filter', 'all', 'array', 'null',
			'Vendor responses compared: a handler may replace the comparison in $data.', array('comparison', 'rfq_id')),
		'purch_rfq_awarded' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A request for quotation was awarded.', array('rfq_id', 'vendor_id', 'awarded_vendor_ids', 'line_awards')),
		'purch_rfq_po_created' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A purchase order was written from an awarded vendor.', array('rfq_id', 'rfq_vendor_id', 'po_no')),
		'purch_bill_control_check' => event_contract('purchasing', 'filter', 'all', 'bool', 'array',
			'Bill control: a handler may change whether the supplier invoice is allowed ($data).',
			array(), array('supplier_id', 'context')),
		'purch_match_performed' => event_contract('purchasing', 'after', 'all', 'id', 'array',
			'Three-way matching ran: $data is the received batch or the invoice number, $opts the match result'
			.' (an automatic match on receipt sends mode and supplier_id).'),
		'purch_match_exception_created' => event_contract('purchasing', 'after', 'all', 'id', 'null',
			'A matching exception was recorded: $data is its id.'),
		'purch_match_exception_resolved' => event_contract('purchasing', 'after', 'all', 'id', 'string',
			'A matching exception was resolved: ($exception_id, $status).'),
		'purch_dashboard_data' => event_contract('purchasing', 'filter', 'all', 'array', 'null',
			'Purchase dashboard figures: a handler may add or change figures in $data.',
			array('date_from', 'date_to', 'total_spend')),
		'purch_kpi_refresh' => event_contract('purchasing', 'filter', 'all', 'array', 'null',
			'Purchase KPI cache refresh: a handler may change the KPI values in $data before they are stored.'),
		'procurement_plan_generated' => event_contract('purchasing', 'after', 'all', 'id', 'null',
			'A procurement plan was generated: $data is its id.'),
		'procurement_plan_pos_created' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'Purchase orders were written from a procurement plan.', array('plan_id', 'po_numbers')),
		'demand_forecast_calculated' => event_contract('purchasing', 'filter', 'all', 'array', 'null',
			'Item demand forecast: a handler may change the forecast in $data.',
			array('stock_id', 'location', 'forecast_quantity')),
		'vendor_pricelist_imported' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A vendor price list was imported.', array('supplier_id', 'imported_count', 'errors')),
		'vendor_evaluation_before_save' => event_contract('purchasing', 'before', 'all', 'array', 'null',
			'Before a vendor evaluation is added or changed: a handler may change the fields in $data.',
			array('supplier_id', 'period_from', 'period_to', 'custom_data')),
		'vendor_evaluation_approved' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A vendor evaluation was approved.', array('evaluation_id', 'supplier_id', 'approved_by', 'overall_score')),
		'vendor_tier_changed' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A vendor tier changed after an evaluation.', array('supplier_id', 'old_tier', 'new_tier', 'approved_by')),
		'vendor_score_calculated' => event_contract('purchasing', 'after', 'all', 'array', 'id',
			'Vendor scores were calculated in a batch: ($scores, $supplier_id).', array('overall_score')),
		'vendor_event_logged' => event_contract('purchasing', 'after', 'all', 'array', 'null',
			'A vendor performance event was logged.', array('id', 'supplier_id', 'event_type')),
	);
	return $catalog;
}

/**
 * Build one event contract of the catalog (version 1).
 *
 * @param string   $owner     Module that dispatches the event.
 * @param string   $kind      before, after, filter, build, query or render.
 * @param string   $dispatch  all, first, last, one or direct.
 * @param string   $data      Type of $data (event_payload_type_matches() words, joined by |).
 * @param string   $opts      Type of $opts.
 * @param string   $about     When the event runs and what a handler may do.
 * @param string[] $keys      Keys $data always carries when it is an array.
 * @param string[] $opts_keys Keys $opts always carries when it is an array.
 * @return array<string,mixed>
 */
function event_contract($owner, $kind, $dispatch, $data, $opts, $about, $keys = array(), $opts_keys = array())
{
	return array('owner' => $owner, 'kind' => $kind, 'dispatch' => $dispatch, 'data' => $data, 'opts' => $opts,
		'keys' => $keys, 'opts_keys' => $opts_keys, 'version' => 1, 'about' => $about);
}

/**
 * Tell whether a value has one of the types of a catalog type expression.
 *
 * Type words: null, bool, int, numeric (a number or a numeric string), string, id (an int or a string of digits,
 * as database rows return keys), array, object, mixed. Alternatives are joined by |.
 *
 * @param string $type  Type expression, e.g. 'array|object'.
 * @param mixed  $value Value to check.
 * @return bool
 */
function event_payload_type_matches($type, $value)
{
	foreach (explode('|', $type) as $word) {
		switch ($word) {
			case 'mixed': return true;
			case 'null': if ($value === null) return true; break;
			case 'bool': if (is_bool($value)) return true; break;
			case 'int': if (is_int($value)) return true; break;
			case 'numeric': if (is_int($value) || is_float($value) || (is_string($value) && is_numeric($value))) return true; break;
			case 'string': if (is_string($value)) return true; break;
			case 'id': if (is_int($value) || (is_string($value) && ctype_digit($value))) return true; break;
			case 'array': if (is_array($value)) return true; break;
			case 'object': if (is_object($value)) return true; break;
		}
	}
	return false;
}

/**
 * Check a dispatched payload against its catalog contract.
 *
 * @param string $event Event (hook method) name.
 * @param mixed  $data  The $data argument.
 * @param mixed  $opts  The $opts argument.
 * @return string Empty when the payload matches or the event is not catalogued, else what does not match.
 */
function event_payload_problem($event, $data, $opts)
{
	$catalog = event_catalog();
	if (!isset($catalog[$event]))
		return '';
	$contract = $catalog[$event];
	if (!event_payload_type_matches($contract['data'], $data))
		return sprintf('data is %s, the contract says %s', gettype($data), $contract['data']);
	if (!event_payload_type_matches($contract['opts'], $opts))
		return sprintf('opts is %s, the contract says %s', gettype($opts), $contract['opts']);
	foreach (array('keys' => $data, 'opts_keys' => $opts) as $field => $value)
		if (is_array($value))
			foreach ($contract[$field] as $key)
				if (!array_key_exists($key, $value))
					return sprintf('%s has no key %s', $field === 'keys' ? 'data' : 'opts', $key);
	return '';
}

/**
 * Decide whether the handlers of an event may run, once per dispatch, before the first handler.
 *
 * A catalogued event whose payload does not match its contract is not dispatched, and a warning names the event
 * and the mismatch: the dispatching code is wrong, and a handler must not receive a payload it was not promised.
 *
 * @param string $event Event (hook method) name.
 * @param mixed  $data  The $data argument.
 * @param mixed  $opts  The $opts argument.
 * @return bool
 */
function event_dispatch_allowed($event, $data, $opts)
{
	$problem = event_payload_problem($event, $data, $opts);
	if ($problem === '')
		return true;
	trigger_error(sprintf('Event %s was not dispatched: %s.', $event, $problem), E_USER_WARNING);
	return false;
}
