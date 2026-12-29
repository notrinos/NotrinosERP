<?php
/**********************************************************************
	NotrinosERP-1.0 Approval Workflow System
	Purchasing Module Registration & Executors

	Registers Purchase Order, Supplier Invoice, and GRN transaction
	types for the approval workflow. Provides executor callbacks that
	reconstruct purch_order objects and post approved drafts.

	PHP 5.6+ compatible.
***********************************************************************/

include_once($path_to_root . '/includes/approval/ui/approval_ui.inc');
require_once(__DIR__.'/../../../includes/agreement_rules.inc');
include_once($path_to_root . '/inventory/warehouse/includes/db/warehouse_material_po_approval_db.inc');
include_once($path_to_root . '/purchasing/includes/db/purch_requisition_reopen_db.inc');

// =====================================================
// TRANSACTION TYPE REGISTRATIONS
// =====================================================

ApprovalWorkflow::registerTransactionType(ST_PURCHORDER, array(
	'approver_areas' => array('SA_PURCHASEORDER'),
	'label'          => _('Purchase Order'),
	'date_fields'    => array('orig_order_date', 'due_date', 'line_items.*.req_del_date'),
	'application'    => 'AP',
	'executor'       => 'execute_approved_purchase_order',
	'action_validator' => 'validate_purchase_order_source_action',
	'action_completion_validator' => 'verify_material_purchase_order_completion',
	'amount_getter'  => 'get_purchase_draft_amount',
	'draft_renderer' => 'render_purchase_draft',
	'edit_url'       => 'purchasing/po_entry_items.php',
));

ApprovalWorkflow::registerTransactionType(ST_SUPPINVOICE, array(
	'approver_areas' => array('SA_SUPPLIERINVOICE'),
	'label'          => _('Supplier Invoice'),
	'date_fields'    => array('tran_date', 'orig_order_date', 'due_date', 'line_items.*.req_del_date'),
	'application'    => 'AP',
	'executor'       => 'execute_approved_supplier_invoice',
	'action_validator' => 'validate_direct_supplier_financial_action',
	'amount_getter'  => 'get_purchase_draft_amount',
	'draft_renderer' => 'render_purchase_draft',
	'edit_url'       => 'purchasing/supplier_invoice.php',
));

ApprovalWorkflow::registerTransactionType(ST_PURCHREQUISITION, array(
	'approver_areas' => array('SA_PURCHREQUISITION', 'SA_MATERIALREQUEST'),
	'label'          => _('Purchase Requisition'),
	'independent_approval' => true,
	'application'    => 'AP',
	'executor'       => 'execute_approved_purchase_requisition',
	'rejector'       => 'reject_purchase_requisition_draft',
	'canceler'       => 'cancel_purchase_requisition_draft',
	'action_validator' => 'validate_purchase_requisition_reopen_action',
	'action_completion_validator' => 'verify_purchase_requisition_core_completion',
	'amount_getter'  => 'get_purchase_requisition_draft_amount',
	'draft_renderer' => 'render_purchase_requisition_draft',
	'edit_url'       => 'purchasing/purch_requisition_entry.php',
));

require_once __DIR__.'/../../../purchasing/includes/db/purch_agreement_lifecycle_db.inc';

ApprovalWorkflow::registerTransactionType(ST_PURCHAGREEMENT, array(
	'approver_areas' => array('SA_PURCHAGREEMENT'),
	'label'          => _('Purchase Agreement'),
	'application'    => 'AP',
	'executor'       => 'execute_approved_purchase_agreement',
	'rejector'       => 'reject_purchase_agreement_draft',
	'canceler'       => 'cancel_purchase_agreement_draft',
	'amount_getter'  => 'agreement_draft_committed_amount',
	'draft_renderer' => 'render_purchase_agreement_draft',
	'edit_url'       => 'purchasing/purch_agreement_entry.php',
	'action_locker' => 'lock_purchase_agreement_core_action',
	'action_validator' => 'validate_purchase_agreement_core_action',
	'action_completion_validator' => 'verify_purchase_agreement_core_completion',
));

ApprovalWorkflow::registerTransactionType(ST_PROCUREMENTPLAN, array(
	'label'          => _('Procurement Plan'),
	'application'    => 'AP',
	'executor'       => 'execute_approved_procurement_plan',
	'rejector'       => 'reject_procurement_plan_draft',
	'canceler'       => 'cancel_procurement_plan_draft',
	'amount_getter'  => 'get_procurement_plan_draft_amount',
	'draft_renderer' => 'render_procurement_plan_draft',
	'edit_url'       => 'purchasing/procurement_plan.php',
));

ApprovalWorkflow::registerTransactionType(ST_PURCHMATCHEXCEPTION, array(
	'label'          => _('Purchase Matching Exception'),
	'application'    => 'AP',
	'executor'       => 'execute_approved_matching_exception',
	'rejector'       => 'reject_matching_exception_draft',
	'canceler'       => 'cancel_matching_exception_draft',
	'amount_getter'  => 'get_matching_exception_draft_amount',
	'draft_renderer' => 'render_matching_exception_draft',
	'edit_url'       => 'purchasing/inquiry/matching_exceptions.php',
));

ApprovalWorkflow::registerTransactionType(ST_VENDOR_EVALUATION, array(
	'label'          => _('Vendor Evaluation'),
	'application'    => 'AP',
	'executor'       => 'execute_approved_vendor_evaluation',
	'rejector'       => 'reject_vendor_evaluation_draft',
	'canceler'       => 'cancel_vendor_evaluation_draft',
	'amount_getter'  => 'get_vendor_evaluation_draft_amount',
	'draft_renderer' => 'render_vendor_evaluation_draft',
	'edit_url'       => 'purchasing/manage/vendor_evaluation.php',
));

// =====================================================
// EXECUTOR CALLBACKS
// =====================================================

/**
 * Restore a purch_order object from draft data array.
 *
 * Creates a new purch_order instance and populates it with saved
 * properties and line items from the JSON draft.
 *
 * @param array $data Draft data array (decoded JSON)
 * @return object|false Restored current-company cart, or false for an invalid/foreign envelope
 */
function restore_purchase_order_from_data($data)
{
	global $path_to_root;
	include_once($path_to_root . '/purchasing/includes/po_class.inc');

	$po = new purch_order();
	// Legacy envelopes are already company-scoped by the workflow's own row.
	// New envelopes must never be silently rebound after a company switch.
	if (!is_array($data) || array_key_exists('plan_conversion', $data) || array_key_exists('material_request_conversion', $data) || array_key_exists('agreement_conversion', $data) || array_key_exists('rfq_conversion', $data) || array_key_exists('requisition_conversion', $data) || !$po->is_current_company()
		|| ((array_key_exists('company', $data) || array_key_exists('company_prefix', $data))
			&& (!isset($data['company'], $data['company_prefix'])
				|| !is_scalar($data['company']) || (string)$data['company'] !== (string)$po->company
				|| $data['company_prefix'] !== $po->company_prefix)))
		return false;
	if (!isset($data['trans_type'], $data['supplier_id'], $data['line_items'])
		|| !is_scalar($data['trans_type'])
		|| !in_array((string)$data['trans_type'], array((string)ST_PURCHORDER, (string)ST_SUPPRECEIVE, (string)ST_SUPPINVOICE), true)
		|| !is_scalar($data['supplier_id']) || (string)(int)$data['supplier_id'] !== (string)$data['supplier_id']
		|| (int)$data['supplier_id'] <= 0 || !is_array($data['line_items']) || !$data['line_items'])
		return false;
	foreach ($data['line_items'] as $line_data) {
		if (!is_array($line_data) || !isset($line_data['stock_id'], $line_data['quantity'], $line_data['price'])
			|| !is_string($line_data['stock_id']) || $line_data['stock_id'] === ''
			|| !is_numeric($line_data['quantity']) || !is_finite((float)$line_data['quantity']) || $line_data['quantity'] <= 0
			|| !is_numeric($line_data['price']) || !is_finite((float)$line_data['price']))
			return false;
	}

	$po->trans_type       = (int)$data['trans_type'];
	$po->trans_no         = isset($data['trans_no']) ? $data['trans_no'] : 0;
	$po->supplier_id      = (int)$data['supplier_id'];
	$po->supplier_name    = isset($data['supplier_name']) ? $data['supplier_name'] : '';
	$po->curr_code        = isset($data['curr_code']) ? $data['curr_code'] : '';
	$po->supp_ref         = isset($data['supp_ref']) ? $data['supp_ref'] : '';
	$po->delivery_address = isset($data['delivery_address']) ? $data['delivery_address'] : '';
	$po->Comments         = isset($data['Comments']) ? $data['Comments'] : '';
	$po->Location         = isset($data['Location']) ? $data['Location'] : '';
	$po->agreement_id     = isset($data['agreement_id']) ? (int)$data['agreement_id'] : 0;
	$po->requisition_id   = isset($data['requisition_id']) ? (int)$data['requisition_id'] : 0;
	$po->rfq_id           = isset($data['rfq_id']) ? (int)$data['rfq_id'] : 0;
	$po->orig_order_date  = isset($data['orig_order_date']) ? $data['orig_order_date'] : '';
	$po->due_date         = isset($data['due_date']) ? $data['due_date'] : '';
	$po->order_no         = isset($data['order_no']) ? (int)$data['order_no'] : 0;
	$po->reference        = isset($data['reference']) ? $data['reference'] : '';
	$po->tax_group_id     = isset($data['tax_group_id']) ? (int)$data['tax_group_id'] : 0;
	$po->tax_included     = isset($data['tax_included']) ? (int)$data['tax_included'] : 0;
	$po->terms            = isset($data['terms']) ? $data['terms'] : array();
	$po->ex_rate          = isset($data['ex_rate']) ? $data['ex_rate'] : 1;
	$po->cash_account     = isset($data['cash_account']) ? $data['cash_account'] : '';
	if (array_key_exists('direct_finance_binding', $data))
		$po->direct_finance_binding = $data['direct_finance_binding'];
	if (array_key_exists('approval_gross_amount', $data)) {
		if (!is_numeric($data['approval_gross_amount']) || !is_finite((float)$data['approval_gross_amount'])) return false;
		$po->approval_gross_amount = $data['approval_gross_amount'];
	}
	$po->dimension        = isset($data['dimension']) ? (int)$data['dimension'] : 0;
	$po->dimension2       = isset($data['dimension2']) ? (int)$data['dimension2'] : 0;
	$po->tax_overrides    = isset($data['tax_overrides']) ? $data['tax_overrides'] : array();
	$po->prep_amount      = isset($data['prep_amount']) ? (float)$data['prep_amount'] : 0;
	$po->fixed_asset      = isset($data['fixed_asset']) ? $data['fixed_asset'] : false;
	// DIM-PUR-002: restore the sealed classification carriers exactly; a legacy payload still
	// restores nothing and stays visibly legacy.
	foreach (array('classification_intents','classification_draft_token',
		'classification_draft_revisions','classification_revision_id',
		'classification_lineage_state','classification_source',
		'dimension_id','dimension2_id') as $field)
		if (array_key_exists($field, $data))
			$po->$field = $data[$field];

	// Restore line items
	if (!empty($data['line_items'])) {
		foreach ($data['line_items'] as $line_data) {
			$added = $po->add_to_order(
				count($po->line_items),
				$line_data['stock_id'],
				$line_data['quantity'],
				isset($line_data['item_description']) ? $line_data['item_description'] : '',
				$line_data['price'],
				isset($line_data['units']) ? $line_data['units'] : '',
				isset($line_data['req_del_date']) ? $line_data['req_del_date'] : '',
				isset($line_data['qty_inv']) ? $line_data['qty_inv'] : 0,
				isset($line_data['qty_received']) ? $line_data['qty_received'] : 0
			);
			if (!$added)
				continue;
			$restored_line = $po->line_items[count($po->line_items) - 1];
			foreach (array('classification_intents','classification_token','draft_line_key',
				'classification_draft_revision_id','classification_revision_id',
				'classification_lineage_state','classification_source',
				'dimension_id','dimension2_id') as $field)
				if (array_key_exists($field, $line_data))
					$restored_line->$field = $line_data[$field];
		}
	}

	return $po;
}

/**
 * Restore a supp_trans object from draft data array.
 *
 * @param array $data Draft data array (decoded JSON)
 * @return object Restored supp_trans instance
 */
function restore_supplier_trans_from_data($data)
{
	global $path_to_root;
	include_once($path_to_root . '/purchasing/includes/supp_trans_class.inc');

	$supp_trans = new supp_trans(ST_SUPPINVOICE);
	$supp_trans->trans_type = isset($data['trans_type']) ? (int)$data['trans_type'] : ST_SUPPINVOICE;
	$supp_trans->trans_no = isset($data['trans_no']) ? (int)$data['trans_no'] : 0;
	$supp_trans->supplier_id = isset($data['supplier_id']) ? (int)$data['supplier_id'] : 0;
	$supp_trans->supplier_name = isset($data['supplier_name']) ? $data['supplier_name'] : '';
	$supp_trans->currency = isset($data['currency']) ? $data['currency'] : '';
	$supp_trans->tax_group_id = isset($data['tax_group_id']) ? (int)$data['tax_group_id'] : 0;
	$supp_trans->tax_included = isset($data['tax_included']) ? (int)$data['tax_included'] : 0;
	$supp_trans->tran_date = isset($data['tran_date']) ? $data['tran_date'] : '';
	$supp_trans->due_date = isset($data['due_date']) ? $data['due_date'] : '';
	$supp_trans->reference = isset($data['reference']) ? $data['reference'] : '';
	$supp_trans->supp_reference = isset($data['supp_reference']) ? $data['supp_reference'] : '';
	$supp_trans->Comments = isset($data['Comments']) ? $data['Comments'] : '';
	$supp_trans->ov_amount = isset($data['ov_amount']) ? (float)$data['ov_amount'] : 0;
	$supp_trans->ov_discount = isset($data['ov_discount']) ? (float)$data['ov_discount'] : 0;
	$supp_trans->ov_gst = isset($data['ov_gst']) ? (float)$data['ov_gst'] : 0;
	$supp_trans->dimension = isset($data['dimension']) ? (int)$data['dimension'] : 0;
	$supp_trans->dimension2 = isset($data['dimension2']) ? (int)$data['dimension2'] : 0;
	$supp_trans->ex_rate = isset($data['ex_rate']) ? (float)$data['ex_rate'] : 1;
	// DIM-PUR-003: the classification the approver reviewed is what execution must reproduce.
	$supp_trans->classification_receipt_invoice = isset($data['classification_receipt_invoice'])
		&& is_array($data['classification_receipt_invoice']) ? $data['classification_receipt_invoice'] : null;

	$supp_trans->grn_items = array();
	if (!empty($data['grn_items']) && is_array($data['grn_items'])) {
		foreach ($data['grn_items'] as $row) {
			$supp_trans->add_grn_to_trans(
				isset($row['id']) ? $row['id'] : 0,
				isset($row['po_detail_item']) ? $row['po_detail_item'] : 0,
				isset($row['item_code']) ? $row['item_code'] : '',
				isset($row['item_description']) ? $row['item_description'] : '',
				isset($row['qty_recd']) ? $row['qty_recd'] : 0,
				isset($row['prev_quantity_inv']) ? $row['prev_quantity_inv'] : 0,
				isset($row['this_quantity_inv']) ? $row['this_quantity_inv'] : 0,
				isset($row['order_price']) ? $row['order_price'] : 0,
				isset($row['chg_price']) ? $row['chg_price'] : 0,
				isset($row['std_cost_unit']) ? $row['std_cost_unit'] : null,
				isset($row['gl_code']) ? $row['gl_code'] : ''
			);
		}
	}

	$supp_trans->gl_codes = array();
	if (!empty($data['gl_codes']) && is_array($data['gl_codes'])) {
		foreach ($data['gl_codes'] as $row) {
			$supp_trans->add_gl_codes_to_trans(
				isset($row['gl_code']) ? $row['gl_code'] : '',
				isset($row['gl_act_name']) ? $row['gl_act_name'] : '',
				isset($row['gl_dim']) ? $row['gl_dim'] : 0,
				isset($row['gl_dim2']) ? $row['gl_dim2'] : 0,
				isset($row['amount']) ? $row['amount'] : 0,
				isset($row['memo_']) ? $row['memo_'] : ''
			);
		}
	}
	// Adding lines clears the taxes that were entered by hand, so they come last.
	$supp_trans->tax_overrides = isset($data['tax_overrides']) && is_array($data['tax_overrides'])
		? $data['tax_overrides'] : array();
	if (isset($data['classification_intents']))
		$supp_trans->classification_intents = $data['classification_intents'];

	return $supp_trans;
}

/**
 * Execute an approved Purchase Order draft.
 *
 * Reconstructs the purch_order from saved data and calls
 * add_direct_supp_trans() to post the order.
 *
 * @param array $draft_data  Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id    Approval draft ID
 * @return int|false Posted transaction number or false on failure
 */
function execute_approved_purchase_order($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;
	if (!isset($_SESSION['wa_current_user'])
		|| !$_SESSION['wa_current_user']->can_access('SA_PURCHASEORDER')
		|| !is_array($draft_data) || !isset($draft_data['trans_type'])
		|| !is_scalar($draft_data['trans_type']) || (string)$draft_data['trans_type'] !== (string)ST_PURCHORDER)
		return false;
	include_once($path_to_root . '/purchasing/includes/purchasing_db.inc');
	include_once($path_to_root . '/purchasing/includes/po_class.inc');
	if (\Notrinos\Core\OrderChange::isChange($draft_data))
		return \Notrinos\Core\OrderChange::post(ST_PURCHORDER, $draft_data);
	$markers = array_intersect(array('plan_conversion','requisition_conversion','rfq_conversion','agreement_conversion','material_request_conversion'), array_keys($draft_data));
	if (count($markers) > 1) return false;
	if (array_key_exists('drop_ship_line', $draft_data))
		return $markers ? false : \Notrinos\Purchasing\DropShipOrders::postApproved($draft_data, restore_purchase_order_from_data($draft_data));
	if (array_key_exists('plan_conversion', $draft_data)) {
		include_once($path_to_root.'/purchasing/includes/db/procurement_plan_po_approval_db.inc');
		return execute_plan_purchase_order($draft_data, $reserved_trans_no, $draft_id);
	}
	if (array_key_exists('requisition_conversion', $draft_data)) {
		include_once($path_to_root.'/purchasing/includes/db/purch_requisition_po_approval_db.inc');
		return execute_requisition_purchase_order($draft_data, $reserved_trans_no, $draft_id);
	}
	if (array_key_exists('rfq_conversion', $draft_data)) {
		include_once($path_to_root.'/purchasing/includes/db/purch_rfq_db.inc');
		return !array_key_exists('agreement_conversion', $draft_data) && !array_key_exists('material_request_conversion', $draft_data)
			? execute_rfq_purchase_order($draft_data, $reserved_trans_no, $draft_id) : false;
	}
	if (array_key_exists('agreement_conversion', $draft_data)) {
		include_once($path_to_root.'/purchasing/includes/db/purch_agreement_db.inc');
		include_once($path_to_root.'/purchasing/includes/db/purch_agreement_po_approval_db.inc');
		return !array_key_exists('material_request_conversion', $draft_data)
			? execute_agreement_purchase_order($draft_data, $reserved_trans_no, $draft_id) : false;
	}
	if (array_key_exists('material_request_conversion', $draft_data)) {
		include_once($path_to_root . '/inventory/warehouse/includes/db/warehouse_material_requests_db.inc');
		return execute_material_request_purchase_order($draft_data, $reserved_trans_no, $draft_id);
	}

	$po = restore_purchase_order_from_data($draft_data);
	if ($po === false)
		return false;
	$po->reference = \Notrinos\Core\WaitingDocument::reference(ST_PURCHORDER, $po->reference, $po->orig_order_date, array('supplier' => $po->supplier_id));

	$order_no = add_po($po, 0, true);

	return $order_no ? $order_no : false;
}

/**
 * Execute an approved Supplier Invoice draft.
 *
 * @param array $draft_data  Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id    Approval draft ID
 * @return int|false Posted transaction number or false on failure
 */
function execute_approved_supplier_invoice($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;
	if (!isset($_SESSION['wa_current_user'])
		|| !is_array($draft_data)
		|| !($_SESSION['wa_current_user']->can_access('SA_SUPPLIERINVOICE') || \Notrinos\Warehouse\WaitingConsignment::isPostedByItsClerk($draft_data, $draft_id))
		|| (isset($draft_data['trans_type']) && (!is_scalar($draft_data['trans_type'])
			|| (string)$draft_data['trans_type'] !== (string)ST_SUPPINVOICE)))
		return false;
	include_once($path_to_root . '/purchasing/includes/purchasing_db.inc');

	if (isset($draft_data[\Notrinos\Warehouse\WaitingConsignment::PART]))
		return \Notrinos\Warehouse\WaitingConsignment::post($draft_data);

	if (isset($draft_data['grn_items']) || isset($draft_data['gl_codes'])) {
		$supp_trans = restore_supplier_trans_from_data($draft_data);
		if (!\Notrinos\Core\WaitingDocument::dateIsOpen($supp_trans->tran_date))
			return false;
		if (is_reference_already_there($supp_trans->supplier_id, $supp_trans->supp_reference, $supp_trans->trans_no))
			return \Notrinos\Core\WaitingDocument::refuse(sprintf(_("The supplier's reference %s was entered on another document in the meantime."),
				$supp_trans->supp_reference));
		if (!$supp_trans->trans_no)
			$supp_trans->reference = \Notrinos\Core\WaitingDocument::reference(ST_SUPPINVOICE, $supp_trans->reference, $supp_trans->tran_date,
				array('supplier' => $supp_trans->supplier_id));
		$invoice_no = add_supp_invoice($supp_trans, array('skip_matching' => true, 'from_approval' => true,
			'record_matching' => !empty($draft_data['record_matching'])));
		return $invoice_no ? $invoice_no : false;
	}

	$po = restore_purchase_order_from_data($draft_data);
	if ($po === false)
		return false;
	$po->trans_type = ST_SUPPINVOICE;
	if (is_reference_already_there($po->supplier_id, $po->supp_ref))
		return \Notrinos\Core\WaitingDocument::refuse(sprintf(_("The supplier's reference %s was entered on another document in the meantime."), $po->supp_ref));
	$po->reference = \Notrinos\Core\WaitingDocument::reference(ST_SUPPINVOICE, $po->reference, $po->orig_order_date, array('supplier' => $po->supplier_id));

	$order_no = add_direct_supp_trans($po, true);

	return $order_no ? $order_no : false;
}

/** Validate new direct-invoice financial intent through the existing core action boundary. */
function validate_direct_supplier_financial_action($action, $data, $draft, $actor, $comments) {
	if (!is_array($data)) return false;
	if (!array_key_exists('direct_finance_binding', $data)
		&& (isset($data['grn_items']) || isset($data['gl_codes']) || !array_key_exists('line_items', $data)))
		return true;
	if (!isset($_SESSION['wa_current_user'], $actor['user_id'], $actor['role_id'])
		|| (int)$actor['user_id'] !== (int)$_SESSION['wa_current_user']->user
		|| (int)$actor['role_id'] !== (int)$_SESSION['wa_current_user']->access)
		return false;
	if (in_array($action, array('reject','cancel'), true)) return true;
	if (!array_key_exists('direct_finance_binding', $data)) return true;
	if (!isset($_SESSION['wa_current_user']) || !$_SESSION['wa_current_user']->can_access('SA_SUPPLIERINVOICE')
		|| isset($data['grn_items']) || isset($data['gl_codes']) || !is_array($data['direct_finance_binding']))
		return false;
	global $path_to_root;
	include_once($path_to_root.'/purchasing/includes/db/direct_purchase_integrity_db.inc');
	try {
		$cart = restore_purchase_order_from_data($data);
		if ($cart === false) return false;
		$binding = direct_purchase_financial_binding($cart, $data['direct_finance_binding']);
		return !isset($draft['amount']) || round2($draft['amount'] - $binding['amount'], $binding['precision']) == 0;
	} catch (Exception $exception) { return false; }
}

/**
 * Execute an approved Purchase Requisition draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id Approval draft ID
 * @return int|false
 */
function execute_approved_purchase_requisition($draft_data, $reserved_trans_no, $draft_id)
{
    include_once($GLOBALS['path_to_root'].'/purchasing/includes/db/purch_requisition_approve_db.inc');
    if (!is_array($draft_data) || !isset($draft_data['requisition_id'])) return false;
    return approve_purch_requisition_from_core($draft_data['requisition_id'], 0, $draft_id, $draft_data)
        ? (int)$draft_data['requisition_id'] : false;
}

/**
 * Execute an approved Purchase Agreement draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id Approval draft ID
 * @return int|false
 */
function execute_approved_purchase_agreement($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;
	require_once $path_to_root.'/purchasing/includes/db/purch_agreement_db.inc';
	return execute_purchase_agreement_core_action('approve',$draft_data,$draft_id);

}

/**
 * Execute an approved Procurement Plan draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id Approval draft ID
 * @return int|false
 */
function execute_approved_procurement_plan($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;
	include_once($path_to_root . '/purchasing/includes/db/procurement_plan_db.inc');

	$plan_id = isset($draft_data['plan_id']) ? (int)$draft_data['plan_id'] : 0;
	if ($plan_id <= 0)
		return false;

	return procurement_plan_review_matches($draft_data, true) && confirm_procurement_plan($plan_id) ? $plan_id : false;
}

/**
 * Execute an approved Purchase Matching Exception draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id Approval draft ID
 * @return int|false
 */
function execute_approved_matching_exception($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;
	include_once($path_to_root . '/purchasing/includes/db/purch_matching_db.inc');

	$exception_id = isset($draft_data['exception_id']) ? (int)$draft_data['exception_id'] : 0;
	$target_status = isset($draft_data['target_status']) ? $draft_data['target_status'] : 'approved';
	$requested_notes = isset($draft_data['requested_notes']) ? $draft_data['requested_notes'] : '';

	if ($exception_id <= 0)
		return false;

	return apply_matching_exception_decision($exception_id, $target_status, (int)$_SESSION['wa_current_user']->user, $requested_notes)
		? $exception_id
		: false;
}

/**
 * Execute an approved Vendor Evaluation draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @param int   $reserved_trans_no Reserved transaction number
 * @param int   $draft_id Approval draft ID
 * @return int|false
 */
function execute_approved_vendor_evaluation($draft_data, $reserved_trans_no, $draft_id)
{
	global $path_to_root;
	include_once($path_to_root . '/purchasing/includes/db/vendor_evaluation_db.inc');

	$evaluation_id = isset($draft_data['evaluation_id']) ? (int)$draft_data['evaluation_id'] : 0;
	if ($evaluation_id <= 0)
		return false;

	$approver_user_id = isset($_SESSION['wa_current_user']) ? (int)$_SESSION['wa_current_user']->user : 0;

	return approve_evaluation($evaluation_id, $approver_user_id) ? $evaluation_id : false;
}

/**
 * Sync a rejected requisition approval draft back to the requisition record.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Rejection comments
 * @return bool
 */
function reject_purchase_requisition_draft($draft_data, $draft_id, $comments)
{
    include_once($GLOBALS['path_to_root'].'/purchasing/includes/db/purch_requisition_reject_db.inc');
    if (!is_array($draft_data) || !isset($draft_data['requisition_id'])) return false;
    return reject_purch_requisition_from_core($draft_data['requisition_id'], 0, $comments, $draft_id, $draft_data);
}

/**
 * Sync a cancelled requisition approval draft back to draft status.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Cancellation comments
 * @return bool
 */
function cancel_purchase_requisition_draft($draft_data, $draft_id, $comments)
{
	return cancel_purchase_requisition_reopen($draft_data, $draft_id, $comments);
}

/**
 * Record agreement draft rejection metadata.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Rejection comments
 * @return bool
 */
function reject_purchase_agreement_draft($draft_data, $draft_id, $comments)
{
	global $path_to_root;
	require_once $path_to_root.'/purchasing/includes/db/purch_agreement_db.inc';
	return execute_purchase_agreement_core_action('reject',$draft_data,$draft_id,$comments);

}

/**
 * Record agreement draft cancellation metadata.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Cancellation comments
 * @return bool
 */
function cancel_purchase_agreement_draft($draft_data, $draft_id, $comments)
{
	global $path_to_root;
	require_once $path_to_root.'/purchasing/includes/db/purch_agreement_db.inc';
	return execute_purchase_agreement_core_action('cancel',$draft_data,$draft_id,$comments);

}

/**
 * Sync a rejected procurement plan draft back to draft status.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Rejection comments
 * @return bool
 */
function reject_procurement_plan_draft($draft_data, $draft_id, $comments)
{
	global $path_to_root;
	include_once($path_to_root . '/purchasing/includes/db/procurement_plan_db.inc');

	$plan_id = isset($draft_data['plan_id']) ? (int)$draft_data['plan_id'] : 0;
	if ($plan_id <= 0)
		return false;

	return procurement_plan_review_matches($draft_data, false);
}

/**
 * Sync a cancelled procurement plan draft back to draft status.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Cancellation comments
 * @return bool
 */
function cancel_procurement_plan_draft($draft_data, $draft_id, $comments)
{
	return reject_procurement_plan_draft($draft_data, $draft_id, $comments);
}

/**
 * Handle matching exception draft rejection by keeping business record open.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Rejection comments
 * @return bool
 */
function reject_matching_exception_draft($draft_data, $draft_id, $comments)
{
	return true;
}

/**
 * Handle matching exception draft cancellation by keeping business record open.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Cancellation comments
 * @return bool
 */
function cancel_matching_exception_draft($draft_data, $draft_id, $comments)
{
	return true;
}

/**
 * Reopen vendor evaluation on approval rejection.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Rejection comments
 * @return bool
 */
function reject_vendor_evaluation_draft($draft_data, $draft_id, $comments)
{
	global $path_to_root;
	include_once($path_to_root . '/purchasing/includes/db/vendor_evaluation_db.inc');

	$evaluation_id = isset($draft_data['evaluation_id']) ? (int)$draft_data['evaluation_id'] : 0;
	if ($evaluation_id <= 0)
		return false;

	return reopen_vendor_evaluation($evaluation_id);
}

/**
 * Reopen vendor evaluation on approval cancellation.
 *
 * @param array  $draft_data Decoded JSON draft data
 * @param int    $draft_id Approval draft ID
 * @param string $comments Cancellation comments
 * @return bool
 */
function cancel_vendor_evaluation_draft($draft_data, $draft_id, $comments)
{
	return reject_vendor_evaluation_draft($draft_data, $draft_id, $comments);
}

// =====================================================
// AMOUNT GETTERS
// =====================================================

/**
 * Calculate the total amount of a purchase draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float Total amount (sum of qty * price)
 */
function get_purchase_draft_amount($draft_data)
{
	if (isset($draft_data['approval_gross_amount']) && is_numeric($draft_data['approval_gross_amount']))
		return (float)$draft_data['approval_gross_amount'];
	if (isset($draft_data['direct_finance_binding']['amount'])
		&& is_numeric($draft_data['direct_finance_binding']['amount']))
		return (float)$draft_data['direct_finance_binding']['amount'];
	$total = 0;
	if (!empty($draft_data['line_items'])) {
		foreach ($draft_data['line_items'] as $line) {
			$price = isset($line['price']) ? (float)$line['price'] : 0;
			$qty   = isset($line['quantity']) ? (float)$line['quantity'] : 0;
			$total += round($qty * $price, 2);
		}
	}
	return $total;
}

/**
 * Calculate the total estimated amount of a purchase requisition draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float
 */
function get_purchase_requisition_draft_amount($draft_data)
{
	return isset($draft_data['total_estimated']) ? (float)$draft_data['total_estimated'] : 0;
}

/**
 * Calculate the total estimated amount of a procurement plan draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float
 */
function get_procurement_plan_draft_amount($draft_data)
{
	return isset($draft_data['estimated_total']) ? (float)$draft_data['estimated_total'] : 0;
}

/**
 * Calculate approval amount for one matching exception draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float
 */
function get_matching_exception_draft_amount($draft_data)
{
	if (isset($draft_data['variance_amount']))
		return abs((float)$draft_data['variance_amount']);

	if (isset($draft_data['actual_value']) && isset($draft_data['expected_value']))
		return abs((float)$draft_data['actual_value'] - (float)$draft_data['expected_value']);

	return 0;
}

/**
 * Calculate amount for vendor evaluation draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float
 */
function get_vendor_evaluation_draft_amount($draft_data)
{
	if (isset($draft_data['overall_score']))
		return (float)$draft_data['overall_score'];

	if (isset($draft_data['amount']))
		return (float)$draft_data['amount'];

	return 0;
}

// =====================================================
// DRAFT RENDERERS
// =====================================================

/**
 * A supplier invoice for receipts or accounts in the form of the other purchase documents, for the view of the approver.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return array The same data when it is another document
 */
function supplier_invoice_draft_for_view($draft_data)
{
	if (!isset($draft_data['grn_items']) && !isset($draft_data['gl_codes']))
		return $draft_data;
	$lines = array();
	foreach ($draft_data['grn_items'] ?? array() as $line)
		$lines[] = array('stock_id' => $line['item_code'], 'item_description' => $line['item_description'],
			'quantity' => $line['this_quantity_inv'], 'price' => $line['chg_price']);
	foreach ($draft_data['gl_codes'] ?? array() as $line)
		$lines[] = array('stock_id' => $line['gl_code'], 'item_description' => trim($line['gl_act_name'].' '.$line['memo_']), 'quantity' => 1, 'price' => $line['amount']);
	return array('line_items' => $lines, 'orig_order_date' => $draft_data['tran_date'] ?? '', 'supp_ref' => $draft_data['supp_reference'] ?? '') + $draft_data;
}

/**
 * Render a purchase transaction draft for the approval review UI.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string HTML
 */
function render_purchase_draft($draft_data)
{
	$draft_data = supplier_invoice_draft_for_view($draft_data);
	$html = '<table class="tablestyle" width="100%">';
	if (isset($draft_data['plan_conversion']['plan_id'])) {
		$html .= '<tr><th>'._('Immutable Procurement Plan').'</th><td colspan="3">'
			.\Notrinos\Core\WaitingDocument::text((string)$draft_data['plan_conversion']['plan_id']).'</td></tr>';
	}
	if (isset($draft_data['requisition_conversion']['requisition_id'])) {
		$html .= '<tr><th>'._('Immutable Purchase Requisition').'</th><td colspan="3">'
			.\Notrinos\Core\WaitingDocument::text((string)$draft_data['requisition_conversion']['requisition_id']).'</td></tr>';
	}
	if (isset($draft_data['rfq_conversion']['rfq_id'])) {
		$html .= '<tr><th>'._('RFQ source').'</th><td>'
			.\Notrinos\Core\WaitingDocument::text((string)$draft_data['rfq_conversion']['rfq_id']).'</td></tr>';
		$html .= '<tr><th>'._('Awarded vendor').'</th><td>'
			.\Notrinos\Core\WaitingDocument::text((string)$draft_data['rfq_conversion']['vendor_id']).'</td></tr>';
	}
	if (isset($draft_data['agreement_conversion']['agreement_id'])) {
		$html .= '<tr><th>'._('Purchase Agreement').'</th><td>'
			.\Notrinos\Core\WaitingDocument::text((string)$draft_data['agreement_conversion']['agreement_id']).'</td>'
			.'<th>'._('Tracking value IDs').'</th><td>'
			.\Notrinos\Core\WaitingDocument::text((string)$draft_data['dimension']).' / '.\Notrinos\Core\WaitingDocument::text((string)$draft_data['dimension2']).'</td></tr>';
	}

	$html .= '<tr><th>' . _('Supplier') . '</th><td>' . \Notrinos\Core\WaitingDocument::text(isset($draft_data['supplier_name']) ? $draft_data['supplier_name'] : $draft_data['supplier_id']) . '</td>';
	$html .= '<th>' . _('Reference') . '</th><td>' . \Notrinos\Core\WaitingDocument::text(isset($draft_data['reference']) ? $draft_data['reference'] : '') . '</td></tr>';
	$html .= '<tr><th>' . _('Date') . '</th><td>' . \Notrinos\Core\WaitingDocument::text(isset($draft_data['orig_order_date']) ? $draft_data['orig_order_date'] : '') . '</td>';
	$html .= '<th>' . _('Due Date') . '</th><td>' . \Notrinos\Core\WaitingDocument::text(isset($draft_data['due_date']) ? $draft_data['due_date'] : '') . '</td></tr>';

	if (!empty($draft_data['supp_ref']))
		$html .= '<tr><th>' . _('Supplier Ref') . '</th><td colspan="3">' . \Notrinos\Core\WaitingDocument::text($draft_data['supp_ref']) . '</td></tr>';

	if (!empty($draft_data['Comments']))
		$html .= '<tr><th>' . _('Comments') . '</th><td colspan="3">' . \Notrinos\Core\WaitingDocument::text($draft_data['Comments']) . '</td></tr>';

	$html .= '</table>';

	// Line items
	if (!empty($draft_data['line_items'])) {
		$html .= '<br><table class="tablestyle" width="100%">';
		$html .= '<tr><th>' . _('Item Code') . '</th><th>' . _('Description') . '</th>';
		$html .= '<th>' . _('Qty') . '</th><th>' . _('Price') . '</th><th>' . _('Total') . '</th></tr>';

		$change = $draft_data['order_change'] ?? null;
		$precision = $change['precision'] ?? 2;
		$grand_total = 0;
		foreach ($draft_data['line_items'] as $line) {
			$price     = isset($line['price']) ? (float)$line['price'] : 0;
			$qty       = isset($line['quantity']) ? (float)$line['quantity'] : 0;
			$line_total = round($qty * $price, $precision);
			$grand_total += $line_total;

			$html .= '<tr><td>' . \Notrinos\Core\WaitingDocument::text($line['stock_id']) . '</td>';
			$html .= '<td>' . \Notrinos\Core\WaitingDocument::text(isset($line['item_description']) ? $line['item_description'] : '') . '</td>';
			$html .= '<td align="right">' . number_format($qty, 2) . '</td>';
			$html .= '<td align="right">' . number_format2($price, $precision) . '</td>';
			$html .= '<td align="right">' . number_format2($line_total, $precision) . '</td></tr>';
		}

		if (isset($change['total'][1])) {
			$total = $change['total'][1];
			$tax = empty($draft_data['tax_included']) ? $total - $grand_total : ($change['included_tax'] ?? null);
			// Older tax-inclusive requests did not retain a breakdown. Do not apply today's rates.
			$html .= '<tr><td colspan="4">'._('Subtotal').'</td><td align="right">'
				.($tax === null ? _('Unavailable') : price_format($total - $tax)).'</td></tr>';
			$html .= '<tr><td colspan="4">'._('Tax').'</td><td align="right">'
				.($tax === null ? _('Unavailable') : price_format($tax)).'</td></tr>';
			$grand_total = $total;
		}
		$html .= '<tr><td colspan="4"><b>' . _('Total') . '</b></td>';
		$html .= '<td align="right"><b>' . number_format2($grand_total, $precision) . '</b></td></tr>';
		$html .= '</table>';
	}

	return $html;
}

/**
 * Render a purchase requisition draft for the approval review UI.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string
 */
function render_purchase_requisition_draft($draft_data)
{
	$html = '<table class="tablestyle" width="100%">';
	$html .= '<tr><th>' . _('Reference') . '</th><td>' . htmlspecialchars(isset($draft_data['reference']) ? $draft_data['reference'] : '') . '</td>';
	$html .= '<th>' . _('Requester') . '</th><td>' . htmlspecialchars(isset($draft_data['requester_name']) ? $draft_data['requester_name'] : '') . '</td></tr>';
	$html .= '<tr><th>' . _('Department') . '</th><td>' . htmlspecialchars(isset($draft_data['department_name']) ? $draft_data['department_name'] : '') . '</td>';
	$html .= '<th>' . _('Location') . '</th><td>' . htmlspecialchars(isset($draft_data['location_name']) ? $draft_data['location_name'] : '') . '</td></tr>';
	$html .= '<tr><th>' . _('Request Date') . '</th><td>' . htmlspecialchars(isset($draft_data['request_date']) ? $draft_data['request_date'] : '') . '</td>';
	$html .= '<th>' . _('Required Date') . '</th><td>' . htmlspecialchars(isset($draft_data['required_date']) ? $draft_data['required_date'] : '') . '</td></tr>';

	if (!empty($draft_data['purpose']))
		$html .= '<tr><th>' . _('Purpose') . '</th><td colspan="3">' . htmlspecialchars($draft_data['purpose']) . '</td></tr>';

	if (!empty($draft_data['notes']))
		$html .= '<tr><th>' . _('Notes') . '</th><td colspan="3">' . htmlspecialchars($draft_data['notes']) . '</td></tr>';

	$html .= '<tr><th>' . _('Estimated Total') . '</th><td colspan="3"><b>' . number_format(get_purchase_requisition_draft_amount($draft_data), 2) . '</b></td></tr>';
	$html .= '</table>';

	if (!empty($draft_data['line_items'])) {
		$html .= '<br><table class="tablestyle" width="100%">';
		$html .= '<tr><th>' . _('Item Code') . '</th><th>' . _('Description') . '</th><th>' . _('Qty') . '</th>';
		$html .= '<th>' . _('Estimated Price') . '</th><th>' . _('Preferred Supplier') . '</th><th>' . _('Line Total') . '</th></tr>';

		foreach ($draft_data['line_items'] as $line) {
			$quantity = isset($line['quantity']) ? (float)$line['quantity'] : 0;
			$price = isset($line['estimated_unit_price']) ? (float)$line['estimated_unit_price'] : 0;
			$line_total = round($quantity * $price, 2);

			$html .= '<tr><td>' . htmlspecialchars(isset($line['stock_id']) ? $line['stock_id'] : '') . '</td>';
			$html .= '<td>' . htmlspecialchars(isset($line['description']) ? $line['description'] : '') . '</td>';
			$html .= '<td align="right">' . number_format($quantity, 2) . '</td>';
			$html .= '<td align="right">' . number_format($price, 2) . '</td>';
			$html .= '<td>' . htmlspecialchars(isset($line['preferred_supplier_name']) ? $line['preferred_supplier_name'] : '') . '</td>';
			$html .= '<td align="right">' . number_format($line_total, 2) . '</td></tr>';
		}

		$html .= '</table>';
	}

	return $html;
}

/**
 * Render a purchase agreement draft for the approval review UI.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string
 */
function render_purchase_agreement_draft($draft_data)
{
	$classification = array(); $opaque = false;
	foreach (array('dimension_id'=>1,'dimension2_id'=>2) as $field=>$axis)
		if (!empty($draft_data[$field])) $classification[$axis.':'.(int)$draft_data[$field]] = sprintf(_('Tracking category %d: #%d'),$axis,(int)$draft_data[$field]);
	$payloads = array(isset($draft_data['custom_data']) ? $draft_data['custom_data'] : null);
	foreach (isset($draft_data['line_items']) ? $draft_data['line_items'] : array() as $line)
		$payloads[] = isset($line['custom_data']) ? $line['custom_data'] : null;
	foreach ($payloads as $payload) {
		$references = dimension_master_payload_references(is_array($payload) ? json_encode($payload) : $payload);
		if ($references === false) { $opaque = true; continue; }
		foreach ($references as $reference) $classification[$reference[1].':'.$reference[0]] = sprintf(_('Tracking category %d: #%d'),$reference[1],$reference[0]);
	}
	$html = '<table class="tablestyle" width="100%">';
	$html .= '<tr><th>' . _('Reference') . '</th><td>' . htmlspecialchars(isset($draft_data['reference']) ? $draft_data['reference'] : '') . '</td>';
	$html .= '<th>' . _('Supplier') . '</th><td>' . htmlspecialchars(isset($draft_data['supplier_name']) ? $draft_data['supplier_name'] : (isset($draft_data['supplier_id']) ? '#'.$draft_data['supplier_id'] : '')) . '</td></tr>';
	$html .= '<tr><th>' . _('Agreement Type') . '</th><td>' . htmlspecialchars(isset($draft_data['agreement_type']) ? $draft_data['agreement_type'] : '') . '</td>';
	$html .= '<th>' . _('Buyer') . '</th><td>' . htmlspecialchars(isset($draft_data['buyer_name']) ? $draft_data['buyer_name'] : (isset($draft_data['buyer_id']) ? '#'.$draft_data['buyer_id'] : '')) . '</td></tr>';
	$html .= '<tr><th>' . _('Start Date') . '</th><td>' . htmlspecialchars(isset($draft_data['date_start']) ? $draft_data['date_start'] : '') . '</td>';
	$html .= '<th>' . _('End Date') . '</th><td>' . htmlspecialchars(isset($draft_data['date_end']) ? $draft_data['date_end'] : '') . '</td></tr>';
	$html .= '<tr><th>' . _('Delivery Location') . '</th><td>' . htmlspecialchars(isset($draft_data['delivery_location_name']) ? $draft_data['delivery_location_name'] : (isset($draft_data['delivery_location']) ? $draft_data['delivery_location'] : '')) . '</td>';
	$html .= '<th>' . _('Committed Total') . '</th><td><b>' . number_format(agreement_draft_committed_amount($draft_data), 2) . '</b></td></tr>';
	$html .= '<tr><th>'._('Classifications').'</th><td colspan="3">'.htmlspecialchars(implode(', ',$classification))
		.($opaque ? ' '.htmlspecialchars(_('Additional retained classification requires owner review.')) : '').'</td></tr>';
	if (!empty($draft_data['terms_and_conditions']))
		$html .= '<tr><th>'._('Terms and Conditions').'</th><td colspan="3">'.htmlspecialchars($draft_data['terms_and_conditions']).'</td></tr>';

	if (!empty($draft_data['notes']))
		$html .= '<tr><th>' . _('Notes') . '</th><td colspan="3">' . htmlspecialchars($draft_data['notes']) . '</td></tr>';

	$html .= '</table>';

	if (!empty($draft_data['line_items'])) {
		$html .= '<br><table class="tablestyle" width="100%">';
		$html .= '<tr><th>' . _('Item Code') . '</th><th>' . _('Description') . '</th><th>' . _('Committed Qty') . '</th>';
		$html .= '<th>' . _('Unit Price') . '</th><th>' . _('Discount %') . '</th><th>' . _('Line Total') . '</th></tr>';

		foreach ($draft_data['line_items'] as $line) {
			$quantity = isset($line['committed_qty']) ? (float)$line['committed_qty'] : 0;
			$price = isset($line['unit_price']) ? (float)$line['unit_price'] : 0;
			$discount = isset($line['discount_percent']) ? (float)$line['discount_percent'] : 0;
			$line_total = round($quantity * ($price * (1 - ($discount / 100))), 2);

			$html .= '<tr><td>' . htmlspecialchars(isset($line['stock_id']) ? $line['stock_id'] : '') . '</td>';
			$html .= '<td>' . htmlspecialchars(isset($line['description']) ? $line['description'] : '') . '</td>';
			$html .= '<td align="right">' . number_format($quantity, 2) . '</td>';
			$html .= '<td align="right">' . number_format($price, 2) . '</td>';
			$html .= '<td align="right">' . number_format($discount, 2) . '</td>';
			$html .= '<td align="right">' . number_format($line_total, 2) . '</td></tr>';
		}

		$html .= '</table>';
	}

	return $html;
}

/**
 * Render a procurement plan draft for the approval review UI.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string
 */
function render_procurement_plan_draft($draft_data)
{
	$html = '<table class="tablestyle" width="100%">';
	$html .= '<tr><th>' . _('Reference') . '</th><td>' . htmlspecialchars(isset($draft_data['reference']) ? $draft_data['reference'] : '') . '</td>';
	$html .= '<th>' . _('Plan Date') . '</th><td>' . htmlspecialchars(isset($draft_data['plan_date']) ? $draft_data['plan_date'] : '') . '</td></tr>';
	$html .= '<tr><th>' . _('Plan Type') . '</th><td>' . htmlspecialchars(isset($draft_data['plan_type']) ? ucwords(str_replace('_', ' ', $draft_data['plan_type'])) : '') . '</td>';
	$html .= '<th>' . _('Estimated Total') . '</th><td><b>' . number_format(get_procurement_plan_draft_amount($draft_data), 2) . ' ' . htmlspecialchars($draft_data['currency'] ?? '') . '</b></td></tr>';
	$html .= '<tr><th>' . _('Line Count') . '</th><td>' . (isset($draft_data['line_count']) ? (int)$draft_data['line_count'] : 0) . '</td>';
	$html .= '<th>' . _('Pending/Approved/Ordered/Skipped') . '</th><td>'
		. (isset($draft_data['pending_count']) ? (int)$draft_data['pending_count'] : 0) . ' / '
		. (isset($draft_data['approved_count']) ? (int)$draft_data['approved_count'] : 0) . ' / '
		. (isset($draft_data['ordered_count']) ? (int)$draft_data['ordered_count'] : 0) . ' / '
		. (isset($draft_data['skipped_count']) ? (int)$draft_data['skipped_count'] : 0)
		. '</td></tr>';
	$html .= '</table>';

	if (!empty($draft_data['lines'])) {
		$html .= '<br><table class="tablestyle" width="100%">';
		$html .= '<tr><th>' . _('Item') . '</th><th>' . _('Location') . '</th><th>' . _('Qty') . '</th>';
		$html .= '<th>' . _('Supplier') . '</th><th>' . _('Estimated Price') . '</th><th>' . _('Status') . '</th></tr>';

		foreach ($draft_data['lines'] as $line) {
			$html .= '<tr><td>' . htmlspecialchars(isset($line['stock_id']) ? $line['stock_id'] : '') . '</td>';
			$html .= '<td>' . htmlspecialchars(isset($line['location_name']) && $line['location_name'] !== '' ? $line['location_name'] : (isset($line['location']) ? $line['location'] : '')) . '</td>';
			$html .= '<td align="right">' . number_format(isset($line['suggested_order_qty']) ? (float)$line['suggested_order_qty'] : 0, 2) . '</td>';
			$html .= '<td>' . htmlspecialchars(isset($line['supplier_name']) ? $line['supplier_name'] : '') . '</td>';
			$html .= '<td align="right">' . number_format(isset($line['estimated_price']) ? (float)$line['estimated_price'] : 0, 2) . ' ' . htmlspecialchars($line['currency'] ?? '') . '</td>';
			$html .= '<td>' . htmlspecialchars(isset($line['status_label']) ? $line['status_label'] : '') . '</td></tr>';
		}

		$html .= '</table>';
	}

	return $html;
}

/**
 * Render a matching exception draft for the approval review UI.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string
 */
function render_matching_exception_draft($draft_data)
{
	$target_status = isset($draft_data['target_status']) ? ucfirst($draft_data['target_status']) : _('Approve');
	$html = '<table class="tablestyle" width="100%">';
	$html .= '<tr><th>' . _('Exception ID') . '</th><td>#' . (isset($draft_data['exception_id']) ? (int)$draft_data['exception_id'] : 0) . '</td>';
	$html .= '<th>' . _('Requested Action') . '</th><td><b>' . htmlspecialchars($target_status) . '</b></td></tr>';
	$html .= '<tr><th>' . _('Type') . '</th><td>' . htmlspecialchars(isset($draft_data['exception_type']) ? $draft_data['exception_type'] : '') . '</td>';
	$html .= '<th>' . _('Supplier') . '</th><td>' . htmlspecialchars(isset($draft_data['supplier_name']) ? $draft_data['supplier_name'] : '') . '</td></tr>';
	$html .= '<tr><th>' . _('Document') . '</th><td>' . htmlspecialchars((isset($draft_data['trans_no']) ? (int)$draft_data['trans_no'] : 0) > 0 ? ('#' . (int)$draft_data['trans_no']) : '') . '</td>';
	$html .= '<th>' . _('Item') . '</th><td>' . htmlspecialchars(isset($draft_data['stock_id']) ? $draft_data['stock_id'] : '') . '</td></tr>';
	$html .= '<tr><th>' . _('Expected') . '</th><td>' . number_format(isset($draft_data['expected_value']) ? (float)$draft_data['expected_value'] : 0, 2) . '</td>';
	$html .= '<th>' . _('Actual') . '</th><td>' . number_format(isset($draft_data['actual_value']) ? (float)$draft_data['actual_value'] : 0, 2) . '</td></tr>';
	$html .= '<tr><th>' . _('Variance') . '</th><td>' . number_format(get_matching_exception_draft_amount($draft_data), 2) . '</td>';
	$html .= '<th>' . _('Variance %') . '</th><td>' . number_format(isset($draft_data['variance_percent']) ? (float)$draft_data['variance_percent'] : 0, 2) . '%</td></tr>';

	if (!empty($draft_data['requested_notes']))
		$html .= '<tr><th>' . _('Notes') . '</th><td colspan="3">' . htmlspecialchars($draft_data['requested_notes']) . '</td></tr>';

	$html .= '</table>';
	return $html;
}

/**
 * Render vendor evaluation draft summary.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return string HTML
 */
function render_vendor_evaluation_draft($draft_data)
{
	$html = '<table class="tablestyle2">';
	$html .= '<tr><td class="label">' . _('Evaluation ID') . ':</td><td>'
		. (int)(isset($draft_data['evaluation_id']) ? $draft_data['evaluation_id'] : 0)
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Supplier') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['supplier_name']) ? $draft_data['supplier_name'] : (isset($draft_data['supplier_id']) ? $draft_data['supplier_id'] : ''))
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Evaluator') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['evaluator_name']) ? $draft_data['evaluator_name'] : (isset($draft_data['evaluator_id']) ? $draft_data['evaluator_id'] : ''))
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Evaluation Date') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['evaluation_date']) ? $draft_data['evaluation_date'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Period') . ':</td><td>'
		. htmlspecialchars(isset($draft_data['period_from']) ? $draft_data['period_from'] : '')
		. ' - '
		. htmlspecialchars(isset($draft_data['period_to']) ? $draft_data['period_to'] : '')
		. '</td></tr>';
	$html .= '<tr><td class="label">' . _('Overall Score') . ':</td><td>'
		. number_format((float)(isset($draft_data['overall_score']) ? $draft_data['overall_score'] : 0), 2)
		. '</td></tr>';

	if (!empty($draft_data['recommendation'])) {
		$html .= '<tr><td class="label">' . _('Recommendation') . ':</td><td>'
			. htmlspecialchars($draft_data['recommendation'])
			. '</td></tr>';
	}

	$html .= '</table>';

	return $html;
}
