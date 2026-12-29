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
 * Warranty Claims Management.
 *
 * Features:
 *   - List warranty claims with filters (item, customer, status, date range)
 *   - Summary cards by status
 *   - Create/edit warranty claims for goods that were delivered to the customer, with a warranty validity check
 *   - Status transitions: Open → Acknowledged → In Repair → Resolved/Replaced/Rejected → Closed
 *   - Repair parts tracking with cost calculation
 */
use Notrinos\Inventory\TrackedNumbers;
use Notrinos\Inventory\WarrantyClaimRules;

$page_security = 'SA_WARRANTY';
$path_to_root = '../..';
$help_context = 'Inventory'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');

$_SESSION['page_title'] = _($help_context = 'Warranty Claims');

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page($_SESSION['page_title'], false, false, '', $js);

include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/inventory/includes/db/warranty_recall_db.inc');
include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
include_once($path_to_root . '/inventory/includes/serial_batch_ui.inc');
include_once($path_to_root . '/inventory/includes/inventory_db.inc');
include_once($path_to_root . '/admin/db/users_db.inc');

simple_page_mode(true);

//----------------------------------------------------------------------
// Handle Delete
//----------------------------------------------------------------------
if ($Mode == 'Delete') {
	$can = can_delete_warranty_claim($selected_id);
	if ($can !== true) {
		display_error($can);
	} else {
				if (delete_warranty_claim($selected_id))
			display_notification(_('Warranty claim has been deleted.'));
		else
			display_error(_('The warranty claim cannot be deleted while it retains a tracking reference.'));
	}
	$Mode = 'RESET';
}

//----------------------------------------------------------------------
// Handle Status Change
//----------------------------------------------------------------------
if (get_post('change_status')) {
	$claim_id = (int)get_post('status_claim_id');
	$new_status = get_post('new_status');
	$resolution_desc = get_post('resolution_description');
	$resolution_date = get_post('resolution_date');
	// A cost that was not changed on the screen keeps the exact amount of the parts.
	$changed_claim = get_warranty_claim($claim_id);
	$repair_cost = input_num('repair_cost_input', null);
	if ($changed_claim && $repair_cost !== null && price_format($repair_cost) === price_format($changed_claim['repair_cost']))
		$repair_cost = null;

	$valid_statuses = array_keys(get_warranty_claim_statuses());
	if (get_post('repair_cost_input') !== '' && !check_num('repair_cost_input', 0))
		display_error(_('The repair cost must be zero or a positive number.'));
	elseif ($resolution_date !== '' && !is_date($resolution_date))
		display_error(_('Enter a valid resolution date.'));
	elseif (in_array($new_status, $valid_statuses)) {
		if (!transition_warranty_claim($claim_id, $new_status, $resolution_desc, $resolution_date, $repair_cost)) {
			display_error(_('The claim could not be changed. Check the current status, recall holds and tracking details.'));
			$new_status = null;
		}
		if ($new_status !== null) {
			display_notification(sprintf(_('Warranty claim status changed to %s.'),
				get_warranty_claim_status_label($new_status)));
			unset($_POST['new_status'], $_POST['resolution_description'], $_POST['resolution_date'], $_POST['repair_cost_input']);
		}
	}
	$Ajax->activate('_page_body');
}

//----------------------------------------------------------------------
// Handle Add Part
//----------------------------------------------------------------------
if (get_post('add_part')) {
	$claim_id = (int)get_post('part_claim_id');
	$part_stock_id = get_post('part_stock_id');
	$part_qty = input_num('part_qty');
	$part_cost = input_num('part_cost');

	if (!WarrantyClaimRules::partsAreOpen(get_warranty_claim($claim_id))) {
		display_error(_('The repair parts of this claim can no longer change.'));
	} elseif ($part_stock_id == '' || !check_num('part_qty') || $part_qty <= 0) {
		display_error(_('Please select a part and enter a valid quantity.'));
	} elseif (!check_num('part_cost', 0)) {
		display_error(_('The unit cost must be zero or a positive number.'));
	} else {
		add_warranty_claim_part($claim_id, $part_stock_id, $part_qty, $part_cost);
		recalculate_warranty_claim_cost($claim_id);
		display_notification(_('Repair part has been added.'));
		unset($_POST['part_stock_id'], $_POST['part_qty'], $_POST['part_cost'], $_POST['repair_cost_input']);
	}
	$Ajax->activate('_page_body');
}

//----------------------------------------------------------------------
// Handle Delete Part
//----------------------------------------------------------------------
$part_id = find_submit('delete_part_');
if ($part_id > 0) {
	$claim_id = WarrantyClaimRules::claimOfPart($part_id);
	if (!WarrantyClaimRules::partsAreOpen(get_warranty_claim($claim_id)))
		display_error(_('The repair parts of this claim can no longer change.'));
	else {
		delete_warranty_claim_part($part_id);
		recalculate_warranty_claim_cost($claim_id);
		display_notification(_('Repair part has been removed.'));
		unset($_POST['repair_cost_input']);
	}
	$Ajax->activate('_page_body');
}

//----------------------------------------------------------------------
// Handle Check Warranty
//----------------------------------------------------------------------
if (get_post('check_warranty')) {
	$_POST['warranty_valid'] = 0;
	$found = TrackedNumbers::find(get_post('stock_id'), get_post('serial_no'), get_post('batch_no'));
	if ($found['error'] !== '')
		display_error($found['error']);
	elseif (!$found['serial'])
		display_error(_('Enter the serial number to check its warranty.'));
	elseif (!is_date(get_post('claim_date')))
		display_error(_('Enter a valid claim date.'));
	else {
		$validity = check_warranty_validity($found['serial']['id'], get_post('claim_date'));
		if ($validity['valid']) {
			$_POST['warranty_valid'] = 1;
			display_notification(sprintf(_('The warranty covers the claim date. It ends on %s (%d days later).'),
				$validity['warranty_end'], $validity['days_remaining']));
		} elseif ($validity['not_started'])
			display_warning(sprintf(_('The warranty does not cover the claim date. It starts on %s.'), $validity['warranty_start']));
		elseif ($validity['warranty_end'])
			display_warning(sprintf(_('The warranty does not cover the claim date. It ended on %s (%d days earlier).'),
				$validity['warranty_end'], abs($validity['days_remaining'])));
		else
			display_warning(_('No warranty information found for this serial number.'));
	}
	$Ajax->activate('_page_body');
}

//----------------------------------------------------------------------
// Handle Add / Update
//----------------------------------------------------------------------
if ($Mode == 'ADD_ITEM' || $Mode == 'UPDATE_ITEM') {

	$input_error = 0;

	if (!get_post('stock_id')) {
		$input_error = 1;
		display_error(_('Please select an item.'));
	}
	if (!get_post('customer_id') || get_post('customer_id') <= 0) {
		$input_error = 1;
		display_error(_('Please select a customer.'));
	}
	if (strlen(trim(get_post('issue_description'))) == 0) {
		$input_error = 1;
		display_error(_('Please describe the issue.'));
	}
	if ($input_error != 1) {
		$identity = WarrantyClaimRules::check(get_post('stock_id'), (int)get_post('customer_id'), get_post('claim_date'),
			get_post('serial_no'), get_post('batch_no'), check_value('warranty_valid'));
		$technician = get_post('assigned_to') !== '' ? get_user_by_login(get_post('assigned_to')) : null;
		if ($identity['error'] !== '') {
			$input_error = 1;
			display_error($identity['error']);
		} elseif ($technician === false || $technician === array()) {
			$input_error = 1;
			display_error(_('The assigned user does not exist.'));
		} elseif ($Mode == 'UPDATE_ITEM' && !WarrantyClaimRules::isEditable(get_warranty_claim($selected_id))) {
			$input_error = 1;
			display_error(_('This claim can no longer be edited.'));
		}
	}

	if ($input_error != 1) {
		$serial_id = $identity['serial_id'];
		$batch_id = $identity['batch_id'];
		$assigned_to = $technician ? (int)$technician['id'] : null;

		if ($Mode == 'ADD_ITEM') {
			$reference = get_next_warranty_claim_reference();
						$id = add_warranty_claim(
				$reference,
				get_post('stock_id'),
				(int)get_post('customer_id'),
				get_post('claim_date'),
				get_post('issue_type'),
				get_post('issue_description'),
				$serial_id,
				$batch_id,
				check_value('warranty_valid'),
				check_value('is_chargeable'),
				$assigned_to,
								get_post('notes')
			);
			if ($id)
				display_notification(sprintf(_('Warranty claim %s has been created.'), $reference));
			else
				display_error(_('The warranty claim could not be created.'));
		} else {
						$claim_saved = update_warranty_claim(
				$selected_id,
				get_post('stock_id'),
				(int)get_post('customer_id'),
				get_post('claim_date'),
				get_post('issue_type'),
				get_post('issue_description'),
				$serial_id,
				$batch_id,
				check_value('warranty_valid'),
				check_value('is_chargeable'),
				$assigned_to,
								get_post('notes')
			);
			if ($claim_saved)
				display_notification(_('Warranty claim has been updated.'));
			else
				display_error(_('The warranty claim could not be updated.'));
		}
		$Mode = 'RESET';
	}
}

if ($Mode == 'RESET') {
	$selected_id = -1;
	unset($_POST['stock_id']);
	unset($_POST['customer_id']);
	unset($_POST['serial_no']);
	unset($_POST['batch_no']);
	unset($_POST['claim_date']);
	unset($_POST['issue_type']);
	unset($_POST['issue_description']);
	unset($_POST['warranty_valid']);
	unset($_POST['is_chargeable']);
	unset($_POST['assigned_to']);
	unset($_POST['notes']);
}

//----------------------------------------------------------------------
// Links from the customer equipment register
//----------------------------------------------------------------------
if ($_SERVER['REQUEST_METHOD'] === 'GET' && !isset($_GET['id'])) {
	$linked_serial = TrackedNumbers::printed('serial_numbers', isset($_GET['serial_id']) ? $_GET['serial_id'] : 0);
	if (isset($_GET['AddNew'])) {
		$_POST['serial_no'] = $linked_serial;
		if (isset($_GET['stock_id']))
			$_POST['stock_id'] = $_GET['stock_id'];
		if (isset($_GET['customer_id']))
			$_POST['customer_id'] = (int)$_GET['customer_id'];
	} else {
		$_POST['filter_serial_no'] = $linked_serial;
		if (isset($_GET['customer_id']))
			$_POST['filter_customer_id'] = (int)$_GET['customer_id'];
	}
}

//----------------------------------------------------------------------
// View claim detail mode
//----------------------------------------------------------------------
$viewing_claim = null;
if (get_post('view_claim_id') || isset($_GET['id'])) {
	$view_id = get_post('view_claim_id') ? (int)get_post('view_claim_id') : (int)$_GET['id'];
	$viewing_claim = get_warranty_claim($view_id);
}

start_form();

//----------------------------------------------------------------------
// Claim Detail View
//----------------------------------------------------------------------
if ($viewing_claim) {
	$claim = $viewing_claim;
	hidden('view_claim_id', $claim['id']);

	echo '<div style="margin-bottom:15px;">';
	echo '<a href="' . $_SERVER['PHP_SELF'] . '">&laquo; ' . _('Back to Claims List') . '</a>';
	echo '</div>';

	// Header
	echo '<div style="margin-bottom:15px;">';
	echo '<h3 style="margin:0 0 5px 0;">' . $claim['reference'] . ' — '
		. warranty_claim_status_badge($claim['status']) . '</h3>';
	echo '<span style="color:#666;">' . $claim['item_description'] . ' (' . $claim['stock_id'] . ')</span>';
	echo '</div>';

	// Detail table
	start_table(TABLESTYLE, "width='80%'");
	$th = array(_('Field'), _('Value'));
	table_header($th);

	label_row(_('Reference'), $claim['reference']);
	label_row(_('Customer'), $claim['customer_name']);
	label_row(_('Item'), $claim['item_description'] . ' (' . $claim['stock_id'] . ')');
	if ($claim['serial_no'])
		label_row(_('Serial Number'), $claim['serial_no']);
	if ($claim['batch_no'])
		label_row(_('Batch Number'), $claim['batch_no']);
	label_row(_('Claim Date'), sql2date($claim['claim_date']));
	label_row(_('Issue Type'), get_warranty_issue_type_label($claim['issue_type']));
	label_row(_('Issue Description'), nl2br(htmlspecialchars($claim['issue_description'], ENT_QUOTES, 'UTF-8', false)));
	label_row(_('Warranty Valid'), $claim['warranty_valid'] ? _('Yes') : _('No'));
	label_row(_('Chargeable'), $claim['is_chargeable'] ? _('Yes') : _('No'));
	label_row(_('Status'), warranty_claim_status_badge($claim['status']));
	if ($claim['assigned_to_name'])
		label_row(_('Assigned To'), $claim['assigned_to_name']);
	if ($claim['resolution_description'])
		label_row(_('Resolution'), nl2br(htmlspecialchars($claim['resolution_description'], ENT_QUOTES, 'UTF-8', false)));
	if ($claim['resolution_date'])
		label_row(_('Resolution Date'), sql2date($claim['resolution_date']));
	label_row(_('Repair Cost'), price_format($claim['repair_cost']));
	if ($claim['replacement_serial_no'])
		label_row(_('Replacement Serial'), $claim['replacement_serial_no']);
	if ($claim['notes'])
		label_row(_('Notes'), nl2br(htmlspecialchars($claim['notes'], ENT_QUOTES, 'UTF-8', false)));
	label_row(_('Created'), sql2date($claim['created_at']) . ' ' . _('by') . ' ' . $claim['created_by_name']);
	end_table(1);

	// Repair Parts
	echo '<h3>' . _('Repair Parts') . '</h3>';
	start_table(TABLESTYLE, "width='100%'");
	$th = array(_('Part'), _('Description'), _('Qty'), _('Unit Cost'), _('Total'), '');
	table_header($th);

	$parts = get_warranty_claim_parts($claim['id']);
	$total_cost = 0;
	while ($part = db_fetch($parts)) {
		alt_table_row_color($k);
		label_cell($part['stock_id']);
		label_cell($part['part_description']);
		qty_cell($part['quantity']);
		amount_cell($part['unit_cost']);
		amount_cell($part['quantity'] * $part['unit_cost']);
		$total_cost += $part['quantity'] * $part['unit_cost'];
		// Delete part button (only if claim not closed)
		if (WarrantyClaimRules::partsAreOpen($claim)) {
			echo '<td>';
			submit('delete_part_' . $part['id'], _('Remove'), true, _('Remove this part'), 'fa-times');
			echo '</td>';
		} else {
			label_cell('');
		}
		end_row();
	}
	// Total row
	label_cell('<b>' . _('Total') . '</b>', "colspan=4 align='right'");
	amount_cell($total_cost);
	label_cell('');
	end_row();
	end_table(1);

	// Add Part form (if claim is in_repair or acknowledged)
	if (WarrantyClaimRules::partsAreOpen($claim)) {
		echo '<h4>' . _('Add Repair Part') . '</h4>';
		start_table(TABLESTYLE2);
		label_cell(_('Part Item'));
		stock_items_list_cells(null, 'part_stock_id', null, false, false, true);
		end_row();
		small_amount_row(_('Quantity'), 'part_qty', 1);
		small_amount_row(_('Unit Cost'), 'part_cost', 0);
		hidden('part_claim_id', $claim['id']);
		end_table(1);
		submit_center('add_part', _('Add Part'), true, '', 'fa-plus');
	}

	// Status Change form
	$allowed_transitions = warranty_claim_transitions();
	$current = $claim['status'];
	if (isset($allowed_transitions[$current])) {
		echo '<h3>' . _('Change Status') . '</h3>';
		start_table(TABLESTYLE2);

		$options = array();
		foreach ($allowed_transitions[$current] as $st) {
			$options[$st] = get_warranty_claim_status_label($st);
		}
		array_selector_row(_('New Status'), 'new_status', null, $options);
		// What was saved earlier stays on the screen, so closing a claim keeps it.
		if (!isset($_POST['resolution_date']))
			$_POST['resolution_date'] = $claim['resolution_date'] ? sql2date($claim['resolution_date']) : '';
		textarea_row(_('Resolution Notes'), 'resolution_description', $claim['resolution_description'], 40, 3, 0);
		date_row(_('Resolution Date'), 'resolution_date', '', true, 0, 0, 1001);
		small_amount_row(_('Override Repair Cost'), 'repair_cost_input', price_format($claim['repair_cost']));
		hidden('status_claim_id', $claim['id']);
		end_table(1);
		submit_center('change_status', _('Update Status'), true, '', 'fa-check');
	}

	end_form();
	end_page();
	exit;
}

//----------------------------------------------------------------------
// Filter Section
//----------------------------------------------------------------------
echo '<div style="margin-bottom:10px;">';
start_table(TABLESTYLE_NOBORDER);
start_row();
stock_items_list_cells(null, 'filter_stock_id', null, _('All Items'), true, true);
customer_list_cells(_('Customer:'), 'filter_customer_id', null, _('All Customers'), true);
$status_options = array_merge(array('' => _('All Statuses')), get_warranty_claim_statuses());
label_cell(_('Status:'));
echo '<td>';
echo array_selector('filter_status', get_post('filter_status'), $status_options,
	array('select_submit' => true));
echo '</td>';
end_row();
end_table();

start_table(TABLESTYLE_NOBORDER);
start_row();
ref_cells(_('Serial Number:'), 'filter_serial_no', '', null, _('Enter the whole serial number or leave empty'));
date_cells(_('From:'), 'filter_date_from', '', true, 0, 0, 1001);
date_cells(_('To:'), 'filter_date_to', '', true, 0, 0, 1001);
submit_cells('search', _('Search'), '', _('Search warranty claims'), 'default');
end_row();
end_table();
echo '</div>';

//----------------------------------------------------------------------
// Summary Cards
//----------------------------------------------------------------------
$summary = get_warranty_claim_summary();
$all_statuses = get_warranty_claim_statuses();

echo '<div style="display:flex;gap:10px;margin-bottom:15px;flex-wrap:wrap;">';
foreach ($all_statuses as $status_code => $status_label) {
	$cnt = isset($summary[$status_code]) ? $summary[$status_code] : 0;
	$color = get_warranty_claim_status_color($status_code);
	echo '<div style="flex:1;min-width:100px;padding:10px;border-radius:6px;text-align:center;'
		. 'background-color:' . $color . '15;border:1px solid ' . $color . '40;">';
	echo '<div style="font-size:20px;font-weight:bold;color:' . $color . ';">' . $cnt . '</div>';
	echo '<div style="font-size:11px;color:' . $color . ';">' . $status_label . '</div>';
	echo '</div>';
}
echo '</div>';

//----------------------------------------------------------------------
// Claims List
//----------------------------------------------------------------------
div_start('claims_list');

$filter_stock = get_post('filter_stock_id');
$filter_customer = get_post('filter_customer_id') ? (int)get_post('filter_customer_id') : 0;
$filter_status = get_post('filter_status');
$filter_from = get_post('filter_date_from');
$filter_to = get_post('filter_date_to');

$result = get_warranty_claims($filter_stock, $filter_customer, $filter_status, $filter_from, $filter_to, 0, 0, trim(get_post('filter_serial_no')));

start_table(TABLESTYLE_DATA);
$th = array(_('#'), _('Reference'), _('Item'), _('Customer'), _('Serial/Batch'),
	_('Date'), _('Issue'), _('Status'), _('Cost'), _('Assigned'), '');
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
	alt_table_row_color($k);

	label_cell($row['id']);

	// Reference as link to detail view
	$link = '<a href="' . $_SERVER['PHP_SELF'] . '?id=' . $row['id'] . '">' . $row['reference'] . '</a>';
	label_cell($link);

	label_cell($row['item_description'] . ' (' . $row['stock_id'] . ')');
	label_cell($row['customer_name']);

	// Serial / Batch
	$tracking = '';
	if ($row['serial_no']) $tracking .= _('SN:') . ' ' . $row['serial_no'];
	if ($row['batch_no']) $tracking .= ($tracking ? ' / ' : '') . _('Batch:') . ' ' . $row['batch_no'];
	label_cell($tracking ? $tracking : '-');

	label_cell(sql2date($row['claim_date']));
	label_cell(get_warranty_issue_type_label($row['issue_type']));
	label_cell(warranty_claim_status_badge($row['status']));
	amount_cell($row['repair_cost']);
	label_cell($row['assigned_to_name'] ? $row['assigned_to_name'] : '-');

	// Actions
	echo '<td>';
	$edit_ok = in_array($row['status'], array('open', 'acknowledged'));
	if ($edit_ok) {
		edit_button_cell("Edit" . $row['id'], _('Edit'));
	}
	$del_ok = can_delete_warranty_claim($row['id']);
	if ($del_ok === true) {
		delete_button_cell("Delete" . $row['id'], _('Delete'));
	}
	echo '</td>';
	end_row();
}
end_table(1);

div_end();

//----------------------------------------------------------------------
// Add / Edit Form
//----------------------------------------------------------------------
start_outer_table();

$is_edit = ($selected_id != -1 && $Mode == 'Edit');
if ($is_edit) {
	$claim = get_warranty_claim($selected_id);
	if ($claim) {
		$_POST['stock_id'] = $claim['stock_id'];
		$_POST['customer_id'] = $claim['customer_id'];
		$_POST['serial_no'] = TrackedNumbers::printed('serial_numbers', $claim['serial_id']);
		$_POST['batch_no'] = TrackedNumbers::printed('stock_batches', $claim['batch_id']);
		$_POST['claim_date'] = sql2date($claim['claim_date']);
		$_POST['issue_type'] = $claim['issue_type'];
		$_POST['issue_description'] = $claim['issue_description'];
		$_POST['warranty_valid'] = $claim['warranty_valid'];
		$_POST['is_chargeable'] = $claim['is_chargeable'];
		$technician = $claim['assigned_to'] ? get_user($claim['assigned_to']) : null;
		$_POST['assigned_to'] = $technician ? $technician['login_id'] : '';
		$_POST['notes'] = $claim['notes'];
	}
}

if (!isset($_POST['claim_date']))
	$_POST['claim_date'] = Today();

table_section(1);
label_cell(_('Select Item:'));
stock_items_list_cells(null, 'stock_id', null, false, false, true);

customer_list_row(_('Customer:'), 'customer_id', null, false, true);

// The numbers printed on the goods
text_row(_('Serial Number:'), 'serial_no', get_post('serial_no'), 30, 100);
text_row(_('Lot Number:'), 'batch_no', get_post('batch_no'), 30, 100);

submit_row('check_warranty', _('Check Warranty Validity'), true, '', '', false);

date_row(_('Claim Date:'), 'claim_date');


table_section(2);
$issue_types = get_warranty_issue_types();
array_selector_row(_('Issue Type:'), 'issue_type', get_post('issue_type'), $issue_types);

textarea_row(_('Issue Description:'), 'issue_description', get_post('issue_description'), 50, 4);

check_row(_('Warranty Valid:'), 'warranty_valid', get_post('warranty_valid'));
check_row(_('Chargeable to Customer:'), 'is_chargeable', get_post('is_chargeable'));

users_list_row(_('Assigned To:'), 'assigned_to', null, false, _('Nobody'));

textarea_row(_('Notes:'), 'notes', get_post('notes'), 50, 3);

end_outer_table(1);

hidden('selected_id', $selected_id);

submit_add_or_update_center($selected_id == -1, '', 'both');

end_form();
end_page();
