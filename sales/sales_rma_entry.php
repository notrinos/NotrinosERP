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
 * Sales RMA Entry
 *
 * Customer-facing RMA authorization form.  Handles:
 *   - New RMA creation (optionally pre-populated from an invoice or delivery)
 *   - Edit while status = 'pending'
 *   - Authorize / Reject actions
 *   - "Create WH Return" button (after authorization, delegates to existing WH system)
 *   - "Create Credit Note" button (after WH processing or upon authorization)
 *   - "Create Replacement Order" button (when return_method = replacement)
 *   - Serial numbers and lots of the goods that come back
 *
 * @package NotrinosERP
 * @subpackage Sales
 */
$page_security = 'SA_SALESRETURN';
$path_to_root  = '..';
require_once(__DIR__.'/../includes/value_helpers.inc');

$help_context = 'Sales'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/data_checks.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/ui/ui_lists.inc');
include_once($path_to_root . '/sales/includes/db/sales_rma_db.inc');
include_once($path_to_root . '/sales/includes/db/customers_db.inc');

use Notrinos\Sales\ReturnNumbers;

$js = '';
if ($SysPrefs->use_popup_windows && $SysPrefs->use_popup_search)
	$js .= get_js_open_window(900, 600);
if (user_use_date_picker())
	$js .= get_js_date_picker();

// ============================================================================
// INITIALISE FROM URL PARAMS (pre-populate from invoice/delivery)
// ============================================================================

$rma_id        = get_post('selected_id', -1);
if ($rma_id === '') $rma_id = -1;
$rma_id = (int)$rma_id;
if ($rma_id <= 0 && isset($_GET['selected_id']))
	$rma_id = (int)$_GET['selected_id'];

$help_context = 'Sales Return Material Authorization Entry';
$language_code = $_SESSION['language']->code ?? 'C';
if ($rma_id > 0 && ($language_code === 'C' || preg_match('/^en(?:[_-]|$)/i', $language_code)))
	$help_context = 'Review Sales RMA';
page(_('Sales Return Material Authorization Entry'), false, false, '', $js);

$source_type_init = (int)get_post('source_type', $_GET['source_type'] ?? 0);
$source_no_init = (int)get_post('source_no', $_GET['source_no'] ?? 0);
$source_key = $source_type_init.':'.$source_no_init;
$source_loaded = get_post('loaded_source') === $source_key;
if ($rma_id <= 0 && ($source_no_init || $source_type_init)) {
	$source = get_sales_rma_source($source_type_init, $source_no_init);
	if (!$source) {
		display_error(_('Select an invoice or delivery with an active branch.'));
	} elseif (!$source_loaded) {
		$_POST['debtor_no'] = $source['debtor_no'];
		$_POST['branch_code'] = $source['branch_code'];
	}
}
if (isset($_POST['LOAD_RMA_SOURCE']) || list_updated('debtor_no'))
	$Ajax->activate('_page_body');

// ============================================================================
// VALIDATION
// ============================================================================

/**
 * Validate the RMA header form before saving.
 *
 * @return bool
 */
function can_save_rma_header()
{
	if (isset($_POST['SAVE_RMA_NEW']) && !sales_rma_branch_available(get_post('debtor_no'), get_post('branch_code'))) {
		display_error(_('Select an active branch for this customer.'));
		return false;
	}
	if (isset($_POST['SAVE_RMA_NEW']) && (!get_post('debtor_no') || get_post('debtor_no') == ALL_TEXT)) {
		display_error(_('You must select a customer.'));
		set_focus('debtor_no');
		return false;
	}
	if (isset($_POST['SAVE_RMA_NEW']) && !is_date(get_post('request_date'))) {
		display_error(_('The request date is invalid.'));
		set_focus('request_date');
		return false;
	}
	if (!get_post('return_reason_id')) {
		display_error(_('You must select a return reason.'));
		set_focus('return_reason_id');
		return false;
	}
	return true;
}

/**
 * Guard modifications when the RMA is already pending in core approval.
 *
 * @param int $rma_id
 * @return bool
 */
function can_modify_rma_draft($rma_id)
{
	if ($rma_id > 0 && has_pending_sales_rma_approval($rma_id)) {
		display_error(_('This RMA is pending in the core approval workflow and cannot be modified.'));
		return false;
	}

	return true;
}

// ============================================================================
// ACTION HANDLERS
// ============================================================================

/** Validate selected source rows before creating the request and its lines together. */
function create_requested_sales_rma()
{
	$type = (int)get_post('source_type');
	$number = (int)get_post('source_no');
	$lines = array();
	if ($number || $type) {
		$source = get_sales_rma_source($type, $number);
		if (!$source || get_post('loaded_source') !== $type.':'.$number
			|| (int)$source['debtor_no'] !== (int)get_post('debtor_no')
			|| (int)$source['branch_code'] !== (int)get_post('branch_code')) {
			display_error(_('Load the source document and verify its customer and branch before saving.'));
			return false;
		}
		$rows = $type == ST_SALESINVOICE ? get_invoice_items_for_rma($number) : get_delivery_items_for_rma($number);
		$header = array('id' => 0, 'debtor_no' => $source['debtor_no'], 'source_type' => $type, 'source_no' => $number);
		$used = array();
		while ($rows && ($item = db_fetch($rows))) {
			$id = (int)$item['id'];
			if (get_post('select_item_'.$id) !== '1')
				continue;
			if (ReturnNumbers::needed($item['stock_id'])) {
				$used += array($item['stock_id'] => array());
				$numbers = ReturnNumbers::chosen('item'.$id, $item['stock_id'], ReturnNumbers::offered($header, $item['stock_id']),
					$used[$item['stock_id']], $refusal);
				if ($refusal === '' && round(array_sum(array_column($numbers, 'quantity')) - (float)$item['quantity'], 4) > 0)
					$refusal = _('Enter a valid return quantity within the source quantity.');
				if ($refusal === '' && !$numbers)
					$refusal = sprintf(_('Choose the serial numbers or lots that come back for item %s, or clear its tick box.'), $item['stock_id']);
				if ($refusal !== '') {
					display_error($refusal);
					return false;
				}
				foreach ($numbers as $row)
					$lines[] = array('requested' => $row['quantity'], 'serial_number' => $row['serial_number'], 'batch_number' => $row['batch_number']) + $item;
				continue;
			}
			$field = 'qty_'.$id;
			if (!is_string(get_post($field)) || !check_num($field, 0, (float)$item['quantity'])) {
				display_error(_('Enter a valid return quantity within the source quantity.'));
				return false;
			}
			$item['requested'] = input_num($field);
			$part_refusal = ReturnNumbers::partRefusal($header, array(array('stock_id' => $item['stock_id'], 'quantity_authorized' => $item['requested'])));
			if ($part_refusal !== '') {
				display_error($part_refusal);
				return false;
			}
			if ($item['requested'] > 0)
				$lines[] = $item;
		}
		if (!$lines) {
			display_error(_('Select at least one item and enter a positive return quantity.'));
			return false;
		}
	}

	if (!begin_transaction())
		return false;
	$rma_id = add_sales_rma((int)get_post('debtor_no'), (int)get_post('branch_code'),
		get_post('request_date'), $type, $number, (int)get_post('return_reason_id'),
		get_post('return_method', 'credit_note'), get_post('customer_notes', ''),
		get_post('internal_notes', ''), input_num('restocking_fee_percent'));
	foreach ($lines as $item) {
		$price = (float)$item['unit_price'] * (1 - (float)$item['discount_percent']);
		if (!$rma_id || !add_rma_line($rma_id, $item['stock_id'], $item['description'] ?: $item['item_name'],
			$item['requested'], $price, 'good', $item['serial_number'] ?? '', $item['batch_number'] ?? '')) {
			cancel_transaction();
			return false;
		}
	}
	if (!$rma_id || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return $rma_id;
}

/** Items of a return whose serial numbers or lots are not chosen yet, or that come back in parts, in words. */
function return_numbers_refusal($rma_id)
{
	$lines = array();
	$rows = get_rma_lines($rma_id);
	while ($rows && $line = db_fetch($rows))
		$lines[] = $line;
	return ReturnNumbers::refusal($lines) ?: ReturnNumbers::partRefusal(get_sales_rma($rma_id), $lines);
}

/**
 * Save or resubmit under the source lock. A failed approval cannot leave a new orphan.
 */
function submit_requested_sales_rma($existing_id)
{
	if (!begin_transaction())
		return false;
	$id = $existing_id > 0 ? $existing_id : create_requested_sales_rma();
	$row = $id ? lock_sales_rma_for_posting($id) : false;
	if ($row && ($refusal = return_numbers_refusal($id)) !== '') {
		cancel_transaction();
		display_error($refusal);
		return false;
	}
	if (!$row || $row['status'] !== 'pending' || has_pending_sales_rma_approval($id)
		|| !($data = get_sales_rma_approval_draft_data($id))) {
		cancel_transaction();
		return false;
	}
	$service = get_approval_workflow_service();
	$amount = (float)$data['refund_amount'];
	if ($service->isApprovalRequired(ST_SALESRETURN, $amount, true)) {
		$result = $service->submit(ST_SALESRETURN, $data, $amount,
			array('rma_id' => (int)$id, 'summary' => sprintf(_('Sales RMA: %s'), $data['reference'])), true);
		$pending = $result['status'] === 'pending' ? find_pending_sales_rma_approval_draft($id) : false;
		$ok = $result['status'] === 'auto_approved'
			|| ($pending && (int)$pending['id'] === (int)$result['draft_id']);
	} else {
		$ok = authorize_rma($id, _('Auto-approved (no approval required).'));
	}
	if (!$ok || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return (int)$id;
}

if (isset($_POST['SAVE_RMA_NEW']) || isset($_POST['SUBMIT_RMA_FOR_APPROVAL'])) {
	$creating = isset($_POST['SAVE_RMA_NEW']);
	if ($creating ? ($rma_id <= 0 && can_save_rma_header()) : $rma_id > 0) {
		$saved_id = submit_requested_sales_rma($rma_id);
		if ($saved_id) {
			$rma_id = $saved_id;
			$draft = find_pending_sales_rma_approval_draft($rma_id);
			if ($draft)
				display_notification(sprintf(_('RMA #%d submitted for approval as draft #%d.'), $rma_id, $draft['id']));
			else
				display_notification(sprintf(_('RMA #%d has been automatically approved.'), $rma_id));
		} else {
			display_error(_('The return could not be submitted. Check its status, lines and approval settings.'));
		}
	}
	$Ajax->activate('_page_body');
}

// --- Update existing RMA ---
if (isset($_POST['SAVE_RMA_UPDATE']) && $rma_id > 0) {
	if (can_modify_rma_draft($rma_id) && can_save_rma_header()) {
		if (update_sales_rma(
			$rma_id,
			(int)get_post('return_reason_id'),
			get_post('return_method', 'credit_note'),
			get_post('customer_notes', ''),
			get_post('internal_notes', ''),
			(float)get_post('restocking_fee_percent', 0)
		))
			display_notification(_('RMA has been updated.'));
		else
			display_error(_('The RMA could not be updated.'));
		$Ajax->activate('_page_body');
	} else {
		$Ajax->activate('_page_body');
	}
}

// --- Serial numbers and lots of lines that have none ---
if (isset($_POST['SAVE_RMA_NUMBERS']) && $rma_id > 0) {
	$number_refusal = ReturnNumbers::save($rma_id);
	if ($number_refusal === '')
		display_notification(_('The serial numbers and lots have been saved.'));
	else
		display_error($number_refusal);
	$Ajax->activate('_page_body');
}

// --- Create WH Return ---
if (isset($_POST['CREATE_WH_RETURN']) && $rma_id > 0) {
	$wh_loc = get_post('wh_location', '');
	if (empty($wh_loc)) {
		display_error(_('Please select a warehouse location for the return.'));
	} else {
		$wh_id = create_wh_return_from_rma($rma_id, $wh_loc);
		if ($wh_id) {
			display_notification(sprintf(_('WH Return Order #%d has been created.'), $wh_id));
		} elseif (($number_refusal = return_numbers_refusal($rma_id)) !== '') {
			display_error($number_refusal);
		} else {
			display_error(_('Could not create WH Return Order. Make sure the RMA is authorized.'));
		}
	}
	$Ajax->activate('_page_body');
}

// --- Create Credit Note ---
if (isset($_POST['CREATE_CREDIT']) && $rma_id > 0) {
	$credit_no = current_user_has_access('SA_SALESCREDIT') ? create_credit_from_rma($rma_id) : false;
	if ($credit_no) {
		display_notification(sprintf(_('Credit Note #%d has been created.'), $credit_no));
	} elseif (current_user_has_access('SA_SALESCREDIT') && ($site_refusal = \Notrinos\Sales\ReturnSite::refusal($rma_id)) !== '') {
		display_error($site_refusal);
	} elseif (current_user_has_access('SA_SALESCREDIT') && ($number_refusal = return_numbers_refusal($rma_id)) !== '') {
		display_error($number_refusal);
	} else {
		display_error(_('Cannot create the credit. Check the RMA authorization and lines. If a warehouse return is linked, receive the matching items and quantities first.'));
	}
	$Ajax->activate('_page_body');
}

// --- Create Replacement Order ---
if (isset($_POST['CREATE_REPLACEMENT']) && $rma_id > 0) {
	$order_no = create_replacement_from_rma($rma_id);
	if ($order_no) {
		display_notification(sprintf(_('Replacement Sales Order #%d has been created.'), $order_no));
	} else {
		display_error(_('Could not create replacement order.'));
	}
	$Ajax->activate('_page_body');
}

// --- Add manual line ---
if (isset($_POST['ADD_RMA_LINE']) && $rma_id > 0) {
	if (!can_modify_rma_draft($rma_id)) {
		$Ajax->activate('_page_body');
	} else {
	$stock_id = get_post('line_stock_id', '');
	$qty      = input_num('line_qty');
	$price    = input_num('line_price');
	$cond     = get_post('line_condition', 'good');
	if (!$stock_id) {
		display_error(_('Please select an item.'));
	} elseif (!check_num('line_qty', 0) || $qty <= 0) {
		display_error(_('Quantity must be greater than zero.'));
	} elseif (!check_num('line_price', 0)) {
		display_error(_('The price must be zero or a positive number.'));
	} elseif (($part_refusal = ReturnNumbers::partRefusal(get_sales_rma($rma_id), array(array('stock_id' => $stock_id, 'quantity_authorized' => $qty)))) !== '') {
		display_error($part_refusal);
	} else {
		$item_row = get_rma_item_description_row($stock_id);
		if (add_rma_line($rma_id, $stock_id,
			$item_row ? $item_row['description'] : $stock_id,
			$qty, $price, $cond))
			display_notification(_('Line added.'));
		else
			display_error(_('The line could not be added.'));
	}
	$Ajax->activate('_page_body');
	}
}

// --- Delete line ---
if (isset($_POST['DELETE_LINE'])) {
	if (!can_modify_rma_draft($rma_id)) {
		$Ajax->activate('_page_body');
	} else {
		$line_id = (int)get_post('DELETE_LINE');
		if ($line_id > 0) {
			if (delete_rma_line($line_id))
				display_notification(_('Line removed.'));
			else
				display_error(_('The line cannot be removed while it retains a tracking reference.'));
		}
		$Ajax->activate('_page_body');
	}
}

// Reload RMA data after any action
if ($rma_id > 0)
	$rma = get_sales_rma($rma_id);
else
	$rma = null;

$has_pending_core_approval = ($rma && $rma['status'] === 'pending') ? has_pending_sales_rma_approval($rma['id']) : false;

// Pre-load source document items if coming from invoice/delivery link
$source_items = array();
if ($rma_id <= 0 && !empty($source)) {
	if ($source_type_init == ST_SALESINVOICE)
		$src_result = get_invoice_items_for_rma($source_no_init);
	elseif ($source_type_init == ST_CUSTDELIVERY)
		$src_result = get_delivery_items_for_rma($source_no_init);
	else
		$src_result = false;

	if ($src_result)
		while ($row = db_fetch($src_result)) $source_items[] = $row;
}

// ============================================================================
// DISPLAY HELPERS
// ============================================================================

/**
 * Render an inline dropdown list of return reasons.
 *
 * @param string $name    Field name
 * @param int    $selected Currently selected ID
 * @return void
 */
function rma_reason_list($name, $selected = 0)
{
	$result = get_rma_reasons();
	$items = array(0 => _('-- Select Reason --'));
	while ($row = db_fetch($result))
		$items[$row['id']] = $row['description'];
	return array_selector($name, $selected, $items);
}

// ============================================================================
// MAIN FORM
// ============================================================================
start_form();
hidden('selected_id', $rma_id);

// Status banner for existing RMA
if ($rma) {
	$status_color = get_rma_status_color($rma['status']);
	$status_label = get_rma_status_label($rma);
	echo '<div style="background:' . $status_color . '; color:#fff; padding:6px 14px; border-radius:4px; margin-bottom:10px; font-weight:bold;">'
		. sprintf(_('RMA #%d — %s — %s'), $rma['id'], $rma['reference'], $status_label)
		. '</div>';

	if ($has_pending_core_approval)
		display_notification(_('This RMA is pending in the core approval workflow. Edit actions are locked until it is processed.'));
}

// ============ HEADER SECTION ============
start_outer_table(TABLESTYLE2);

table_section(1);

// $th = array(_('RMA Details'), '');
// table_header($th);

if ($rma) {
	// View mode: show customer/branch read-only
	label_row(_('Customer'), $rma['customer_name']);
	label_row(_('Branch'), $rma['branch_name']);
	label_row(_('Request Date'), sql2date($rma['request_date']));
	if ($rma['source_no'] > 0) {
		$src_types = array(ST_SALESINVOICE => _('Invoice'), ST_CUSTDELIVERY => _('Delivery'));
		$src_label = isset($src_types[$rma['source_type']]) ? $src_types[$rma['source_type']] : _('Document');
		label_row(_('Source Document'), $src_label . ' #' . $rma['source_no']);
	}
	
	// Editable fields if still pending
	if ($rma['status'] === 'pending' && !$has_pending_core_approval) {
		label_cells(_('Return Reason'), '', '', '');
		start_row(); label_cell(_('Return Reason'));
		hidden('return_reason_id_view', $rma['return_reason_id']);
		echo '<td>' . rma_reason_list('return_reason_id', (int)$rma['return_reason_id']) . '</td>'; end_row();

		start_row(); label_cell(_('Return Method'));
		echo '<td>';
		echo array_selector('return_method', $rma['return_method'], get_rma_return_methods());
		echo '</td>'; end_row();

		start_row(); label_cell(_('Restocking Fee %'));
		echo '<td>'; text_cells_ex(null, 'restocking_fee_percent', 8, 8, $rma['restocking_fee_percent']); echo '</td>'; end_row();

		table_section(2);

		start_row(); label_cell(_('Customer Notes'));
		echo '<td><textarea name="customer_notes" rows="2" style="width:350px">' . htmlspecialchars($rma['customer_notes'], ENT_QUOTES, 'UTF-8', false) . '</textarea></td>'; end_row();

		start_row(); label_cell(_('Internal Notes'));
		echo '<td><textarea name="internal_notes" rows="2" style="width:350px">' . htmlspecialchars($rma['internal_notes'], ENT_QUOTES, 'UTF-8', false) . '</textarea></td>'; end_row();
	} else {
		// Read-only display for non-pending RMAs
		$methods = get_rma_return_methods();
		label_row(_('Return Reason'), $rma['reason_description']);
		label_row(_('Return Method'), isset($methods[$rma['return_method']]) ? $methods[$rma['return_method']] : $rma['return_method']);
		label_row(_('Restocking Fee %'), number_format2((float)$rma['restocking_fee_percent'], 2) . '%');

		if ($rma['customer_notes'])
			label_row(_('Customer Notes'), nl2br(htmlspecialchars($rma['customer_notes'], ENT_QUOTES, 'UTF-8', false)));
		
		table_section(2);

		if ($rma['internal_notes'])
			label_row(_('Internal Notes'), nl2br(htmlspecialchars($rma['internal_notes'], ENT_QUOTES, 'UTF-8', false)));
	}

	// Totals
	label_row(_('Total Amount'), price_format((float)$rma['total_amount']));
	if ((float)$rma['restocking_fee_amount'] > 0)
		label_row(_('Restocking Fee'), price_format((float)$rma['restocking_fee_amount']));
	label_row(_('<b>Refund Amount</b>'), '<b>' . price_format((float)$rma['refund_amount']) . '</b>');

	// Linked documents
	if ($rma['wh_return_order_id'] > 0) {
		$warehouse_link = user_check_access('SA_WAREHOUSE_RETURNS')
			? ' &nbsp;<a href="' . $path_to_root . '/inventory/warehouse/returns.php?return_id=' . (int)$rma['wh_return_order_id'] . '">' . _('View') . '</a>' : '';
		label_row(_('WH Return Order'), '#' . (int)$rma['wh_return_order_id'] . $warehouse_link);
	}
	if ($rma['credit_note_no'] > 0) {
		$credit_link = user_check_access('SA_SALESTRANSVIEW')
			? ' &nbsp;<a href="' . $path_to_root . '/' . html_specials_encode(commercial_document_url(ST_CUSTCREDIT, (int)$rma['credit_note_no'])) . '">' . _('View') . '</a>' : '';
		label_row(_('Credit Note'), '#' . (int)$rma['credit_note_no'] . $credit_link);
	}
	if ($rma['replacement_order_no'] > 0)
		label_row(_('Replacement Order'), '#' . $rma['replacement_order_no']
			. ' &nbsp;<a href="' . $path_to_root . '/sales/sales_order_entry.php?OrderNumber=' . (int)$rma['replacement_order_no'] . '">' . _('View') . '</a>');

} else {
	// New RMA entry
	start_row();
	label_cell(_('Customer:'));
	customer_list_cells(null, 'debtor_no', get_post('debtor_no', 0), false, true);
	end_row();

	start_row();
	label_cell(_('Branch'));
	echo '<td>'.customer_branches_list(get_post('debtor_no'), 'branch_code', get_post('branch_code'), false).'</td>';
	end_row();

	date_row(_('Request Date'), 'request_date', '', null, 0, 0, 0, null, true);

	start_row();

	$src_types = array(0 => _('None'),
		ST_SALESINVOICE => _('Sales Invoice'),
		ST_CUSTDELIVERY => _('Customer Delivery'));
	label_cell(_('Source Document Type'));
	echo '<td>'.array_selector('source_type', $source_type_init ?: get_post('source_type', 0), $src_types).'</td>';
	end_row();

	start_row();
	label_cell(_('Source Document #'));
	text_cells_ex(null, 'source_no', 10, 10, $source_no_init ?: get_post('source_no', ''));
	submit('LOAD_RMA_SOURCE', _('Load items'), true);
	end_row();

	table_section(2);

	start_row();
	label_cell(_('Return Reason'));
	echo '<td>'.rma_reason_list('return_reason_id', (int)get_post('return_reason_id', 0)).'</td>';
	end_row();

	start_row(); label_cell(_('Return Method'));
	echo '<td>'.array_selector('return_method', get_post('return_method', 'credit_note'), get_rma_return_methods()).'</td>';
	end_row();

	start_row();
	label_cell(_('Restocking Fee %'));
	text_cells_ex(null, 'restocking_fee_percent', 8, 8, get_post('restocking_fee_percent', 0));
	end_row();

	start_row();
	label_cell(_('Customer Notes'));
	echo '<td><textarea name="customer_notes" rows="2">' . htmlspecialchars(get_post('customer_notes', ''), ENT_QUOTES, 'UTF-8', false) . '</textarea></td>';
	end_row();

	start_row();
	label_cell(_('Internal Notes'));
	echo '<td><textarea name="internal_notes" rows="2">' . htmlspecialchars(get_post('internal_notes', ''), ENT_QUOTES, 'UTF-8', false) . '</textarea></td>';
	end_row();
}

end_outer_table(1);

// ============ SOURCE ITEMS SELECTOR (new RMA from document) ============
if (!$rma && !empty($source_items)) {
	hidden('loaded_source', $source_key);
	echo '<p><b>' . _('Select items to return:') . '</b></p>';
	start_table(TABLESTYLE);
	$th = array(_(''), _('Item Code'), _('Description'), _('Qty'), _('Return Qty'));
	table_header($th);
	$k = 0;
	$proposed = array();
	$number_header = array('id' => 0, 'debtor_no' => $source['debtor_no'], 'source_type' => $source_type_init, 'source_no' => $source_no_init);
	foreach ($source_items as $item) {
		$id = (int)$item['id'];
		$checked = !$source_loaded || get_post('select_item_'.$id) === '1';
		$quantity = $source_loaded ? get_post('qty_'.$id) : number_format2((float)$item['quantity'], get_qty_dec($item['stock_id']));
		alt_table_row_color($k);
		echo '<td><input type="checkbox" name="select_item_' . (int)$item['id']
			. '" value="1"' . ($checked ? ' checked' : '') . '></td>';
		label_cell($item['stock_id']);
		label_cell($item['item_name'] ? $item['item_name'] : $item['description']);
		label_cell(number_format2((float)$item['quantity'], get_qty_dec($item['stock_id'])));
		if (ReturnNumbers::needed($item['stock_id'])) {
			$proposed += array($item['stock_id'] => array());
			echo '<td>'.ReturnNumbers::fields('item'.$id, $item['stock_id'], ReturnNumbers::offered($number_header, $item['stock_id']), (float)$item['quantity'],
				$proposed[$item['stock_id']], $source_loaded).'</td>';
		} else
			echo '<td><input type="text" name="qty_' . (int)$item['id']
				. '" value="' . htmlspecialchars((string)$quantity, ENT_QUOTES)
				. '" size="8"></td>';
		end_row();
	}
	end_table(1);
}

// ============ LINE ITEMS TABLE (existing RMA) ============
if ($rma) {
	echo '<h3 style="margin-top:16px;">' . _('Return Lines') . '</h3>';
	start_table(TABLESTYLE);
	$conditions = array('new' => _('New'), 'good' => _('Good'), 'damaged' => _('Damaged'), 'defective' => _('Defective'));
	$th = array(_('Item Code'), _('Description'), _('Requested'), _('Authorized'), _('Unit Price'), _('Condition'), _('Serial #'), _('Batch #'), _('Notes'), '');
	table_header($th);
	$k = 0;
	$lines_result = get_rma_lines($rma['id']);
	while ($line = db_fetch($lines_result)) {
		alt_table_row_color($k);
		label_cell($line['stock_id']);
		label_cell($line['description'] ? $line['description'] : $line['item_name']);
		label_cell(number_format2((float)$line['quantity_requested'], get_qty_dec($line['stock_id'])));
		// The stored quantity is only a proposal until the RMA is authorized.
		label_cell(in_array($rma['status'], array('pending', 'rejected'), true) ? '-'
			: number_format2((float)$line['quantity_authorized'], get_qty_dec($line['stock_id'])));
		label_cell(price_format((float)$line['unit_price']));
		$cond_label = isset($conditions[$line['return_condition']]) ? $conditions[$line['return_condition']] : $line['return_condition'];
		label_cell($cond_label);
		label_cell($line['serial_number']);
		label_cell($line['batch_number']);
		label_cell($line['notes']);
		if ($rma['status'] === 'pending' && !$has_pending_core_approval) {
			echo '<td>';
			echo '<button class="ajaxsubmit" type="submit" name="DELETE_LINE" value="'
				. (int)$line['id'] . '"><span>' . _('Remove') . '</span></button>';
			echo '</td>';
		} else {
			label_cell('');
		}
		end_row();
	}
	end_table(1);

	$unnumbered = array();
	if (ReturnNumbers::editable($rma)) {
		$line_rows = get_rma_lines($rma['id']);
		while ($line = db_fetch($line_rows))
			$unnumbered[] = $line;
		$unnumbered = ReturnNumbers::missing($unnumbered);
	}
	if ($unnumbered) {
		echo '<b>'._('Choose the serial numbers or lots that come back').'</b><br>';
		start_table(TABLESTYLE);
		table_header(array(_('Item Code'), _('Quantity'), _('Serial numbers or lots')));
		$k = 0;
		$proposed = array();
		foreach ($unnumbered as $line) {
			alt_table_row_color($k);
			label_cell($line['stock_id']);
			label_cell(number_format2((float)$line['quantity_authorized'], get_qty_dec($line['stock_id'])));
			$proposed += array($line['stock_id'] => array());
			echo '<td>'.ReturnNumbers::fields('line'.(int)$line['id'], $line['stock_id'], ReturnNumbers::offered($rma, $line['stock_id']),
				(float)$line['quantity_authorized'], $proposed[$line['stock_id']], isset($_POST['SAVE_RMA_NUMBERS'])).'</td>';
			end_row();
		}
		end_table(1);
		submit_center('SAVE_RMA_NUMBERS', _('Save Serial Numbers and Lots'), true, '', ICON_SUBMIT);
	}

	// Add line form (only in pending status)
	if ($rma['status'] === 'pending' && !$has_pending_core_approval) {
		echo '<b>' . _('Add Line') . '</b><br>';
		start_table(TABLESTYLE2);
		start_row();
		echo '<td>' . _('Item') . ':</td><td>';
		echo stock_items_list('line_stock_id', get_post('line_stock_id', ''), false, true);
		echo '</td><td>' . _('Qty') . ':</td><td>';
		text_cells_ex(null, 'line_qty', 8, 8, get_post('line_qty', 1));
		echo '</td><td>' . _('Price') . ':</td><td>';
		text_cells_ex(null, 'line_price', 10, 10, get_post('line_price', 0));
		echo '</td><td>' . _('Condition') . ':</td><td>';
		echo array_selector('line_condition', get_post('line_condition', 'good'), $conditions);
		echo '</td><td>';
		submit('ADD_RMA_LINE', _('Add Line'), true, '', ICON_ADD);
		echo '</td>';
		end_row();
		end_table(1);
	}
}

// ============ ACTION BUTTONS ============
div_start('action_buttons');
start_table();
start_row();

if (!$rma) {
	submit_center('SAVE_RMA_NEW', _('Create RMA'), true, '', ICON_SUBMIT);
} elseif ($rma['status'] === 'pending') {
	if ($has_pending_core_approval) {
		label_cell(_('Pending core approval...'));
	} else {
		submit('SAVE_RMA_UPDATE', _('Save Changes'), true, '', ICON_SUBMIT);
		echo '&nbsp;';
		submit('SUBMIT_RMA_FOR_APPROVAL', _('Submit For Core Approval'), true, '', ICON_SUBMIT);
	}
} elseif ($rma['status'] === 'authorized') {
	// WH Return creation
	if ($rma['wh_return_order_id'] == 0) {
		if (!isset($_POST['wh_location'])) {
			$delivered_lines = array();
			$rma_line_rows = get_rma_lines($rma_id);
			while ($rma_line = db_fetch($rma_line_rows))
				$delivered_lines[] = $rma_line;
			$delivered_sites = \Notrinos\Sales\ReturnSite::delivered($rma, $delivered_lines);
			$_POST['wh_location'] = $delivered_sites ? $delivered_sites[0] : '';
		}
		echo '<td>' . _('Warehouse') . ': ';
		echo locations_list('wh_location', get_post('wh_location', ''));
		echo '</td><td>&nbsp;';
		submit('CREATE_WH_RETURN', _('Create WH Return'), true, '', ICON_SUBMIT);
		echo '</td><td>&nbsp;</td>';
	}
	// Credit note / replacement
	if ($rma['credit_note_no'] == 0) {
		if ($rma['return_method'] === 'replacement') {
			if ($rma['replacement_order_no'] == 0)
				submit('CREATE_REPLACEMENT', _('Create Replacement Order'), true, '', ICON_SUBMIT);
		} elseif (current_user_has_access('SA_SALESCREDIT')) {
			submit('CREATE_CREDIT', _('Create Credit Note'), true, '', ICON_SUBMIT);
		}
	}
} elseif ($rma['status'] === 'wh_processing') {
	if ($rma['credit_note_no'] == 0) {
		if ($rma['return_method'] === 'replacement') {
			if ($rma['replacement_order_no'] == 0)
				submit('CREATE_REPLACEMENT', _('Create Replacement Order'), true, '', ICON_SUBMIT);
		} elseif (current_user_has_access('SA_SALESCREDIT')) {
			submit('CREATE_CREDIT', _('Create Credit Note'), true, '', ICON_SUBMIT);
		}
	}
}

end_row();
end_table(0);
div_end();

end_form();
end_page();
