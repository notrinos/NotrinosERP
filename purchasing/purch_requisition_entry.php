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

$page_security = 'SA_PURCHREQUISITION';
$path_to_root = '..';

$help_context = 'Purchases'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/data_checks.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/ui/ui_lists.inc');
include_once($path_to_root . '/purchasing/includes/purchasing_db.inc');
include_once($path_to_root . '/includes/tracking/tracking_budget_availability.inc');
include_once($path_to_root . '/purchasing/includes/db/purch_requisition_refresh_db.inc');

$js = '';
if ($SysPrefs->use_popup_windows && $SysPrefs->use_popup_search)
	$js .= get_js_open_window(900, 600);
if (user_use_date_picker())
	$js .= get_js_date_picker();

$selected_id = get_post('selected_id', 0);
if (!$selected_id && isset($_GET['requisition_id']))
	$selected_id = (int)$_GET['requisition_id'];
if (isset($_GET['New']))
	$selected_id = 0;

$help_context = 'Purchase Requisition Entry';
$language_code = $_SESSION['language']->code ?? 'C';
if ($selected_id > 0 && ($language_code === 'C' || preg_match('/^en(?:[_-]|$)/i', $language_code)))
	$help_context = 'Review Purchase Requisition';
page(_('Purchase Requisition Entry'), false, false, '', $js);

/**
 * Validate the requisition header form.
 *
 * @return bool
 */
function can_save_purchase_requisition_header()
{
	if (!is_date(get_post('request_date'))) {
		display_error(_('The request date is invalid.'));
		set_focus('request_date');
		return false;
	}

	if (get_post('required_date') !== '' && !is_date(get_post('required_date'))) {
		display_error(_('The required date is invalid.'));
		set_focus('required_date');
		return false;
	}

	if (get_post('requester_id') === '' || get_post('requester_id') == ALL_TEXT) {
		display_error(_('You must select a requester.'));
		set_focus('requester_id');
		return false;
	}

	if (get_post('location') === '' || get_post('location') == ALL_TEXT) {
		display_error(_('You must select a location.'));
		set_focus('location');
		return false;
	}

	return true;
}

/**
 * Validate the requisition line form.
 *
 * @param string $stock_id_field_name
 * @param string $quantity_field_name
 * @param string $estimated_price_field_name
 * @return bool
 */
function can_save_purchase_requisition_line($stock_id_field_name = 'line_stock_id', $quantity_field_name = 'line_quantity', $estimated_price_field_name = 'line_estimated_price')
{
	if (get_post($stock_id_field_name) === '') {
		display_error(_('You must select an item.'));
		set_focus($stock_id_field_name);
		return false;
	}

	if (!check_num($quantity_field_name, 0)) {
		display_error(_('The quantity must be greater than zero.'));
		set_focus($quantity_field_name);
		return false;
	}

	if (!check_num($estimated_price_field_name, 0)) {
		display_error(_('The estimated unit price must be zero or greater.'));
		set_focus($estimated_price_field_name);
		return false;
	}

	return true;
}

/** Bind native header commands to their rendering actor/company configuration. */
function get_purch_requisition_header_form_context()
{
	global $db_connections;
	$user = $_SESSION['wa_current_user'];
	return hash_hmac('sha256', serialize(array($user->user, $user->cur_con,
		$db_connections[$user->cur_con])), ensure_csrf_token());
}

if (isset($_POST['ADD_ITEM']) || isset($_POST['UPDATE_ITEM']) || isset($_POST['DeleteRequisition']) || isset($_POST['AddLine']) || isset($_POST['SubmitRequisition']) || isset($_POST['RefreshRequisition']) || isset($_POST['RecoverDuplicateRequisition'])
	|| isset($_POST['CreateFromMaterialRequest']) || find_submit('UpdateLine') > 0 || find_submit('DeleteLine') > 0) {
	$header_context = get_post('header_context', '');
	if (!is_string($header_context) || !hash_equals(get_purch_requisition_header_form_context(), $header_context)) {
		unset($_POST['ADD_ITEM'], $_POST['UPDATE_ITEM'], $_POST['DeleteRequisition'], $_POST['AddLine'], $_POST['CreateFromMaterialRequest'], $_POST['SubmitRequisition'], $_POST['RefreshRequisition'], $_POST['RecoverDuplicateRequisition']);
		foreach (array_keys($_POST) as $key)
			if (preg_match('/^(?:UpdateLine|DeleteLine)/', $key)) unset($_POST[$key]);
		display_error(_('The requisition form context has changed. Reload this page before saving.'));
	}
}

if (isset($_POST['CreateFromMaterialRequest'])) {
	$material_request_id = get_post('material_request_id');
	if (!is_string($material_request_id) || !preg_match('/^[1-9][0-9]*$/D', $material_request_id)) {
		display_error(_('Enter a valid material request ID to bridge.'));
	} else {
		$bridged_requisition_id = create_requisition_from_material_request($material_request_id);
		if ($bridged_requisition_id) {
			meta_forward($_SERVER['PHP_SELF'], 'requisition_id=' . $bridged_requisition_id . get_sel_app_param());
		} else {
			display_error(_('The material request could not be bridged. New bridges require an unlinked draft with valid, unfulfilled lines and permission for both modules.'));
		}
	}
}

if ((isset($_POST['ADD_ITEM']) || isset($_POST['UPDATE_ITEM'])) && can_save_purchase_requisition_header()) {
	$request_date = date2sql(get_post('request_date'));
	$required_date = get_post('required_date') !== '' ? date2sql(get_post('required_date')) : null;
	$requester_id = (int)get_post('requester_id');
	$department_id = (int)get_post('department_id');
	$priority = get_post('priority') !== '' ? get_post('priority') : 'normal';
	$purpose = get_post('purpose');
	$notes = get_post('notes');
	$location = get_post('location');
	$reference = trim(get_post('reference'));
	$dimension_id = get_post('dimension_id', null);
	$dimension2_id = get_post('dimension2_id', null);
	// A disabled selector is absent. Only a submitted zero can clear a category.
	$header_intents = array();
	foreach (array(1 => $dimension_id, 2 => $dimension2_id) as $axis => $value) {
		$blank = get_post('_classification_unassigned_'.$axis, 0);
		if ($value === null && isset($_POST['UPDATE_ITEM']) && !$blank)
			continue;
		$decision = purchasing_classification_intent_from_values($value, $blank, $axis, 'requisition_header');
		if ($decision !== null && !$decision['ok']) {
			display_error($decision['errors'][0]);
			set_focus($axis === 1 ? 'dimension_id' : 'dimension2_id');
			$header_intents = false;
			break;
		}
		$header_intents[$axis] = $decision === null
			? dimension_resolution_inherit('requisition_header')['intent'] : $decision['intent'];
	}
	if ($header_intents === false) {
		// The field-specific error above prevents both create and update.
	} elseif (isset($_POST['ADD_ITEM'])) {
		$selected_id = add_purch_requisition(
			$requester_id,
			$department_id,
			$required_date,
			$purpose,
			$location,
			$priority,
			$notes,
			$dimension_id,
			$dimension2_id,
			$reference,
			$request_date,
			0,
			array(),
			$header_intents
		);

		if ($selected_id) {
			display_notification(_('Purchase requisition has been created.'));
			meta_forward($_SERVER['PHP_SELF'], 'requisition_id=' . $selected_id . get_sel_app_param());
		} else {
			display_error(_('The purchase requisition could not be created.'));
		}
	} else {
		if (update_purch_requisition(
			$selected_id,
			$department_id,
			$required_date,
			$purpose,
			$location,
			$priority,
			$notes,
			$dimension_id,
			$dimension2_id,
			$reference,
			$request_date,
			null,
			$header_intents ?: null
		)) {
			display_notification(_('Purchase requisition has been updated.'));
		} else {
			display_error(_('The purchase requisition could not be updated.'));
		}
	}
}

if (isset($_POST['AddLine']) && $selected_id > 0 && can_save_purchase_requisition_line()) {
	$preferred_supplier_id = get_post('line_preferred_supplier_id') == ALL_TEXT ? 0 : (int)get_post('line_preferred_supplier_id');
	$line_error_message = '';
	$line_intents = purchasing_classification_intents_from_values(
		get_post('line_dimension_id', 0), get_post('line_dimension2_id', 0),
		get_post('_line_classification_unassigned_1', 0),
		get_post('_line_classification_unassigned_2', 0), 'requisition_line');
	if ($line_intents === false) {
		display_error(_('A line category cannot be both selected and explicitly unassigned.'));
	} else {
	$line_id = add_requisition_line(
		$selected_id,
		get_post('line_stock_id'),
		input_num('line_quantity'),
		input_num('line_estimated_price'),
		$preferred_supplier_id,
		trim(get_post('line_description')),
		trim(get_post('line_unit_of_measure')),
		trim(get_post('line_notes')),
		array(),
		$line_error_message,
		$line_intents
	);

	if ($line_id) {
		display_notification(_('Line has been added to the purchase requisition.'));
	} else {
		display_error($line_error_message !== ''
			? $line_error_message
			: _('The purchase requisition line could not be added.'));
	}
	}
}

$update_line_id = find_submit('UpdateLine');
if ($update_line_id > 0 && $selected_id > 0) {
	if (can_save_purchase_requisition_line(
		'edit_stock_' . $update_line_id,
		'edit_quantity_' . $update_line_id,
		'edit_estimated_price_' . $update_line_id
	)) {
		$preferred_supplier_id = get_post('edit_supplier_' . $update_line_id) == ALL_TEXT ? 0 : (int)get_post('edit_supplier_' . $update_line_id);
		$updated = update_requisition_line(
			$update_line_id,
			get_post('edit_stock_' . $update_line_id),
			input_num('edit_quantity_' . $update_line_id),
			input_num('edit_estimated_price_' . $update_line_id),
			$preferred_supplier_id,
			trim(get_post('edit_description_' . $update_line_id)),
			trim(get_post('edit_uom_' . $update_line_id)),
			trim(get_post('edit_notes_' . $update_line_id))
		);

		if ($updated)
			display_notification(_('Purchase requisition line has been updated.'));
		else
			display_error(_('The purchase requisition line could not be updated.'));
	}
}

$delete_line_id = find_submit('DeleteLine');
if ($delete_line_id > 0 && $selected_id > 0) {
	if (delete_requisition_line($delete_line_id))
		display_notification(_('Purchase requisition line has been deleted.'));
	else
		display_error(_('The purchase requisition line could not be deleted.'));
}

if (isset($_POST['SubmitRequisition']) && $selected_id > 0) {
	$result = submit_requisition($selected_id);
	if ($result === false) {
		display_error(_('The purchase requisition could not be submitted.').' '
			.(\Notrinos\Core\ApprovalGuidance::submissionRefusal(ST_PURCHREQUISITION, array('SA_MATERIALREQUEST'))
				?: _('Check that it is a draft with at least one line and reload the page.')));
	} elseif (is_array($result) && isset($result['status']) && $result['status'] === 'pending') {
		display_notification_centered(sprintf(
			_('Purchase requisition has been submitted for approval. Draft #%d, Reference: %s'),
			$result['draft_id'],
			$result['reference']
		));
		hyperlink_no_params($path_to_root.'/admin/approval_dashboard.php?&sel_app=system', _('Go to Approval Dashboard'));
	} elseif (is_array($result) && isset($result['status']) && $result['status'] === 'auto_approved') {
		display_notification(_('Purchase requisition has been auto-approved.'));
	} else {
		display_notification(_('Purchase requisition has been submitted for approval.'));
	}
}

if (isset($_POST['RefreshRequisition']) && $selected_id > 0) {
	$result = refresh_purch_requisition_approval($selected_id, get_post('refresh_draft_id', ''));
	if ($result === false) {
		display_error(_('The pending review could not be refreshed. Reload and verify the original submitter, source history and current approval setup.'));
	} else {
		display_notification(sprintf(_('Approval review restarted as draft #%d. All checker decisions are required again.'), $result['draft_id']));
	}
}

if (isset($_POST['RecoverDuplicateRequisition']) && $selected_id > 0) {
	$result = recover_purch_requisition_duplicate_approvals($selected_id, get_post('duplicate_draft_ids', array()));
	if ($result === false) {
		display_error(_('The duplicate reviews could not be recovered. Reload and verify the original submitter, unchanged source history and current approval setup.'));
	} else {
		display_notification(sprintf(_('Duplicate reviews were cancelled and approval restarted as draft #%d. All checker decisions are required again.'), $result['draft_id']));
	}
}

if (isset($_POST['DeleteRequisition']) && $selected_id > 0) {
	if (delete_purch_requisition($selected_id)) {
		display_notification(_('Purchase requisition has been deleted.'));
		$selected_id = 0;
	} else {
		display_error(_('Only draft purchase requisitions can be deleted.'));
	}
}

if (isset($_POST['CreatePO']) && $selected_id > 0) {
	$supplier_id = get_post('create_po_supplier') == ALL_TEXT ? 0 : (int)get_post('create_po_supplier');
 include_once($path_to_root.'/purchasing/includes/db/purch_requisition_po_approval_db.inc');
 $results = submit_requisition_purchase_orders($selected_id, $supplier_id);
 if (!$results) display_error(_('No purchase order could be created or submitted from this requisition.'));
 else foreach ($results as $result) {
  if ($result['status'] === 'pending') display_notification(sprintf(_('Purchase order %d has been submitted for approval.'), $result['trans_no']));
  else display_note(get_trans_view_str(ST_PURCHORDER, $result['trans_no'], _('View Purchase Order').' #'.$result['trans_no']), 0, 1);
 }

}

/** What stops an RFQ from a requisition: the right for the linked material request, or its lines. */
function requisition_rfq_refusal($requisition_id)
{
	$requisition = get_purch_requisition($requisition_id);
	if ($requisition && (int)$requisition['material_request_id'] > 0 && !$_SESSION['wa_current_user']->can_access('SA_MATERIALREQUEST'))
		return sprintf(_('Your role also needs access to: %s.'), $GLOBALS['security_areas']['SA_MATERIALREQUEST'][1]);
	return _('Check that it is approved and that a line is still open for an active item, supplier and location.');
}

$can_create_rfq = get_company_pref('use_purchase_rfq') && $_SESSION['wa_current_user']->can_access('SA_PURCHRFQ');
if (isset($_POST['CreateRFQ']) && $selected_id > 0) {
	$rfq_id = $can_create_rfq ? create_rfq_from_requisition($selected_id) : false;
	if ($rfq_id) {
		display_notification(_('Purchase RFQ has been created from this requisition.'));
		meta_forward($path_to_root . '/purchasing/purch_rfq_entry.php', 'rfq_id=' . $rfq_id);
	} else {
		display_error(_('No RFQ could be created from this requisition.').' '.requisition_rfq_refusal($selected_id));
	}
}

$requisition = $selected_id > 0 ? get_purch_requisition($selected_id) : false;
$editable = !$requisition || in_array($requisition['status'], get_purch_requisition_editable_statuses());

if ($requisition) {
	$_POST['request_date'] = sql2date($requisition['request_date']);
	$_POST['required_date'] = $requisition['required_date'] ? sql2date($requisition['required_date']) : '';
	$_POST['requester_id'] = $requisition['requester_id'];
	$_POST['department_id'] = $requisition['department_id'];
	$_POST['priority'] = $requisition['priority'];
	$_POST['purpose'] = $requisition['purpose'];
	$_POST['notes'] = $requisition['notes'];
	$_POST['location'] = $requisition['location'];
	$_POST['reference'] = $requisition['reference'];
	$_POST['dimension_id'] = $requisition['dimension_id'];
	$_POST['dimension2_id'] = $requisition['dimension2_id'];
	// DIM-PUR-002: reload the durable header decision (including an explicit blank).
	$stored_header_intents = purchasing_classification_load_header_intents(ST_PURCHREQUISITION, $selected_id);
	$stored_header_values = purchasing_classification_carrier_values(
		array('classification_intents' => $stored_header_intents));
	$_POST['_classification_unassigned_1'] = $stored_header_values['unassigned'][1];
	$_POST['_classification_unassigned_2'] = $stored_header_values['unassigned'][2];
} else {
	if (!isset($_POST['request_date']))
		$_POST['request_date'] = Today();
	if (!isset($_POST['requester_id']))
		$_POST['requester_id'] = $_SESSION['wa_current_user']->user;
	if (!isset($_POST['priority']))
		$_POST['priority'] = 'normal';
	if (!isset($_POST['dimension_id']))
		$_POST['dimension_id'] = 0;
	if (!isset($_POST['dimension2_id']))
		$_POST['dimension2_id'] = 0;
}

$priorities = get_purch_requisition_priorities();

start_form();
hidden('header_context', get_purch_requisition_header_form_context());

echo '<div style="display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;">';
echo '<div>';
echo '<h2 style="margin:0;">' . ($requisition ? htmlspecialchars($requisition['reference']) : _('New Purchase Requisition')) . '</h2>';
if ($requisition) {
	echo '<div style="margin-top:6px;">' . purch_requisition_status_badge($requisition['status']) . ' ';
	echo purch_requisition_priority_badge($requisition['priority']) . '</div>';
	if (!empty($requisition['rejection_reason']))
		echo '<div style="margin-top:8px;color:#dc3545;">' . _('Rejection Reason: ') . htmlspecialchars($requisition['rejection_reason']) . '</div>';
}
echo '</div>';
echo '<div>';
hyperlink_params($path_to_root . '/purchasing/inquiry/purch_requisitions_view.php', _('Back to Requisition Inquiry'), ltrim(get_sel_app_param(), '&'));
echo '</div>';
echo '</div>';

br();

if (!$requisition) {
	display_note(_('Save the requisition header first, then add line items and submit it for approval.'), 0, 1);
}

start_outer_table();

table_section(1);

if ($editable) {
	users_list_row(_('Requester:'), 'requester_id', get_post('requester_id'), false, false);
	departments_list_row(_('Department:'), 'department_id', get_post('department_id'), false, _('Select department'));
	date_row(_('Request Date:'), 'request_date');
	date_row(_('Required Date:'), 'required_date');
	locations_list_row(_('Deliver To Location:'), 'location', get_post('location'));
	echo '<tr><td class="label">' . _('Priority:') . '</td><td>';
	echo array_selector('priority', get_post('priority'), $priorities, array('class' => array('nosearch')));
	echo '</td></tr>';
	table_section(2);
	text_row(_('Reference:'), 'reference', get_post('reference'), 20, 60);
	dimensions_list_row(dimension_axis_label_html(1, ':'), 'dimension_id', get_post('dimension_id'), true);
	check_row(_('Leave this category explicitly unassigned'), '_classification_unassigned_1',
		get_post('_classification_unassigned_1', 0));
	dimensions_list_row(dimension_axis_label_html(2, ':'), 'dimension2_id', get_post('dimension2_id'), true);
	check_row(_('Leave this category explicitly unassigned'), '_classification_unassigned_2',
		get_post('_classification_unassigned_2', 0));
	text_row(_('Purpose:'), 'purpose', get_post('purpose'), 50, 255);
	textarea_row(_('Notes:'), 'notes', get_post('notes'), 35, 5);
} else {
	label_row(_('Requester:'), $requisition['requester_name']);
	label_row(_('Department:'), $requisition['department_name'] ? $requisition['department_name'] : '-');
	label_row(_('Request Date:'), sql2date($requisition['request_date']));
	label_row(_('Required Date:'), $requisition['required_date'] ? sql2date($requisition['required_date']) : '-');
	label_row(_('Location:'), $requisition['location_name']);
	label_row(_('Priority:'), purch_requisition_priority_badge($requisition['priority']));
	table_section(2);
	label_row(_('Reference:'), $requisition['reference']);
	label_row(_('Purpose:'), $requisition['purpose'] ? $requisition['purpose'] : '-');
	label_row(_('Notes:'), $requisition['notes'] ? nl2br(htmlspecialchars($requisition['notes'])) : '-');
	label_row(_('Estimated Total:'), price_format($requisition['total_estimated']));
}

if (!empty($requisition['material_request_id']) && !empty($requisition['material_request_no'])) {
	$material_number = format_material_request_no($requisition['material_request_no']);
	if ($_SESSION['wa_current_user']->can_access('SA_MATERIALREQUEST')) {
		$material_number = viewer_link($material_number, 'inventory/warehouse/material_requests.php?selected_id='
			. (int)$requisition['material_request_id']);
		label_row(_('Linked Material Request:'), $material_number);
	} elseif (!$editable) {
		label_row(_('Linked Material Request:'), $material_number);
	}
}

end_outer_table(1);

hidden('selected_id', $selected_id);

if ($editable) {
	if ($requisition)
		submit_center('UPDATE_ITEM', _('Update Purchase Requisition'), true, '', 'default');
	else
		submit_center('ADD_ITEM', _('Create Purchase Requisition'), true, '', 'default');
}

if ($requisition) {
	$user_price_decimal_places = user_price_dec();
	display_heading(_('Line Items'));
	start_table(TABLESTYLE, "width='100%'");
	$th = array(_('Item'), _('Description'), _('Quantity'), _('Qty Ordered'), _('Estimated Price'), _('Preferred Supplier'), _('Status'), _('Notes'));
	if ($editable)
		$th[] = '';
	table_header($th);

	$k = 0;
	$lines_result = get_requisition_lines($selected_id);
	while ($line = db_fetch($lines_result)) {
		alt_table_row_color($k);

		if ($editable) {
			$edit_preferred_supplier_id = (int)$line['preferred_supplier_id'];
			label_cell($line['stock_id']);
			echo '<td><input type="text" name="edit_description_' . $line['id'] . '" value="'
				. htmlspecialchars($line['line_description'], ENT_QUOTES, 'UTF-8') . '" size="24"></td>';
			echo '<td><input type="text" name="edit_quantity_' . $line['id'] . '" value="'
				. number_format2($line['quantity'], get_qty_dec($line['stock_id'])) . '" size="8" class="amount" data-exact="1" dec="' . get_qty_dec($line['stock_id']) . '"></td>';
			qty_cell($line['qty_ordered']);
			echo '<td><input type="text" name="edit_estimated_price_' . $line['id'] . '" value="'
				. price_decimal_format($line['estimated_unit_price'], $user_price_decimal_places) . '" size="8" class="amount" data-exact="1" dec="' . $user_price_decimal_places . '"></td>';
			echo '<td>' . supplier_list('edit_supplier_' . $line['id'], $edit_preferred_supplier_id, true, false, true) . '</td>';
			label_cell(purch_requisition_status_badge($line['status']));
			echo '<td><input type="text" name="edit_notes_' . $line['id'] . '" value="'
				. htmlspecialchars($line['notes'] !== null ? $line['notes'] : '', ENT_QUOTES, 'UTF-8') . '" size="20"></td>';
			echo '<td nowrap>';
			hidden('edit_stock_' . $line['id'], $line['stock_id']);
			hidden('edit_uom_' . $line['id'], $line['line_unit_of_measure']);
			submit('UpdateLine' . $line['id'], _('Update'), true, _('Update this line'));
			echo '&nbsp;';
			echo delete_button('DeleteLine' . $line['id'], _('Delete this line'), '', false);
			echo '</td>';
		} else {
			label_cell($line['stock_id']);
			label_cell($line['line_description']);
			qty_cell($line['quantity']);
			qty_cell($line['qty_ordered']);
			amount_cell($line['estimated_unit_price']);
			label_cell($line['preferred_supplier_name'] ? $line['preferred_supplier_name'] : '-');
			label_cell(purch_requisition_status_badge($line['status']));
			label_cell($line['notes'] ? $line['notes'] : '-');
		}

		end_row();
		$k++;
	}

	if ($k == 0)
		label_row('', _('No line items have been added yet.'), 'colspan=' . ($editable ? 9 : 8) . ' align=center');

	end_table(1);

	if ($editable) {
		display_heading(_('Add Line'));
		start_table(TABLESTYLE2);
		start_row();
		label_cell(_('Select Item:'));
		stock_costable_items_list_cells(null, 'line_stock_id', null, false, true);
		end_row();
		text_row(_('Description:'), 'line_description', null, 40, 255);
		qty_row(_('Quantity:'), 'line_quantity', null, null, null, get_qty_dec(''));
		amount_row(_('Estimated Unit Price:'), 'line_estimated_price');
		supplier_list_row(_('Preferred Supplier:'), 'line_preferred_supplier_id', null, true, false, true);
		text_row(_('Unit of Measure:'), 'line_unit_of_measure', null, 20, 20);
		text_row(_('Notes:'), 'line_notes', null, 40, 255);
		if ((int)get_company_pref('use_dimension') > 0) {
			dimensions_list_row(dimension_category_policy_label(1).':', 'line_dimension_id', 0,
				true, _('Inherit header'), false, 1, false);
			check_row(_('Leave this category explicitly unassigned'),
				'_line_classification_unassigned_1', 0);
		}
		if ((int)get_company_pref('use_dimension') > 1) {
			dimensions_list_row(dimension_category_policy_label(2).':', 'line_dimension2_id', 0,
				true, _('Inherit header'), false, 2, false);
			check_row(_('Leave this category explicitly unassigned'),
				'_line_classification_unassigned_2', 0);
		}
		end_table(1);
		submit_center('AddLine', _('Add Line'), true, '', 'default');
	}

	br();

	// DIM-BUD-003: advisory budget availability of the open requisition quantity (never blocks).
	dimension_availability_show('requisition', $selected_id);

	echo '<div style="text-align:center;margin-top:18px;">';
	if ($requisition['status'] === 'draft' || $requisition['status'] === 'rejected') {
		submit('SubmitRequisition', _('Submit for Approval'), true, _('Submit this requisition'));
		echo '&nbsp;';
		if ($requisition['status'] === 'draft')
			submit('DeleteRequisition', _('Delete Requisition'), true, _('Delete this requisition'));
	} elseif ($requisition['status'] === 'submitted') {
		display_note(_('This requisition is pending approval in the core Approval Dashboard.'), 0, 1);
		hyperlink_no_params($path_to_root.'/admin/approval_dashboard.php?&sel_app=system', _('Go to Approval Dashboard'));
		$refresh_draft = get_purch_requisition_refresh_draft($selected_id);
		if ($refresh_draft !== false) {
			hidden('refresh_draft_id', $refresh_draft);
			br();
			submit('RefreshRequisition', _('Restart Approval Review'), true, _('Cancel this pending review and submit under current policy; all checker decisions restart.'));
		}
		$duplicates = get_purch_requisition_duplicate_drafts($selected_id);
		if ($duplicates !== false) {
			foreach ($duplicates as $draft_id) hidden('duplicate_draft_ids[]', $draft_id);
			display_note(sprintf(_('Duplicate pending review IDs: %s'), implode(', ', $duplicates)), 0, 1);
			submit('RecoverDuplicateRequisition', _('Recover Duplicate Reviews'), true, _('Cancel every listed review and restart under current policy; all checker decisions restart.'));
		}
	} elseif (in_array($requisition['status'], array('approved', 'partially_ordered'))) {
		if ($_SESSION['wa_current_user']->can_access('SA_PURCHASEORDER')) {
			start_table(TABLESTYLE_NOBORDER, "style='margin:0 auto;' width='420'");
			supplier_list_row(_('Create PO For Supplier:'), 'create_po_supplier', null, true, false, true);
			end_table(1);
			submit('CreatePO', _('Create Purchase Order(s)'), true, _('Create purchase order from this requisition'));
			echo '&nbsp;';
		}
		if ($can_create_rfq)
			submit('CreateRFQ', _('Create RFQ'), true, _('Create RFQ from this requisition'));
	}
	echo '</div>';
}

if (!$requisition && $_SESSION['wa_current_user']->can_access('SA_MATERIALREQUEST')) {
	br();
	display_heading(_('Bridge Existing Material Request'));
	start_table(TABLESTYLE2, "width='50%'");
	text_row(_('Material Request ID:'), 'material_request_id', null, 10, 10);
	end_table(1);
	submit_center('CreateFromMaterialRequest', _('Create from Material Request'), true, '', 'default');
}

end_form();
if ($requisition) {
	\Notrinos\Navigation\DocumentFlowPanel::display(ST_PURCHREQUISITION, $selected_id);
}
end_page();
