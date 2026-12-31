<?php
require_once(__DIR__.'/../../includes/value_helpers.inc');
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
 * Serial Number Management — List, Create, Edit, Bulk Generate, Import.
 *
 * Features:
 *   - Filterable list by item, status, location, search text
 *   - Create / Edit single serial number
 *   - Bulk generate serial numbers for an item
 *   - Import serial numbers from CSV text
 *   - Manual status change with movement logging
 */
$page_security = 'SA_SERIALNUMBER';
$path_to_root = '../..';
$help_context = 'Inventory'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');

$_SESSION['page_title'] = _($help_context = 'Serial Numbers');

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page($_SESSION['page_title'], false, false, '', $js);

include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
include_once($path_to_root . '/inventory/includes/db/serial_batch_db.inc');
include_once($path_to_root . '/inventory/includes/serial_batch_ui.inc');
include_once($path_to_root . '/inventory/includes/inventory_db.inc');

simple_page_mode(true);

//----------------------------------------------------------------------
// Handle GET parameter for pre-selected item
//----------------------------------------------------------------------
if (isset($_GET['stock_id']))
	$_POST['filter_stock_id'] = $_GET['stock_id'];

//----------------------------------------------------------------------
// Handle ADD / UPDATE
//----------------------------------------------------------------------
$changing_record = $selected_id != -1 && in_array($Mode, ['ADD_ITEM', 'UPDATE_ITEM', 'Delete'], true);
if ($changing_record && !\Notrinos\Core\MaintenanceRevision::beginChange('serial_numbers', (int)$selected_id, $Mode == 'Delete')) {
	$changing_record = false;
	$Mode = 'RESET';
}

if ($Mode == 'ADD_ITEM' || $Mode == 'UPDATE_ITEM') {
	$input_error = 0;
	$_POST['serial_no'] = trim(get_post('serial_no'));

	if (strlen(get_post('serial_no')) == 0) {
		$input_error = 1;
		display_error(_('The serial number must be entered.'));
		set_focus('serial_no');
	}
	elseif (strlen(get_post('serial_no')) > 100) {
		$input_error = 1;
		display_error(_('The serial number cannot be longer than 100 characters.'));
		set_focus('serial_no');
	}
	elseif (preg_match('/[\x00-\x1F\x7F]/', get_post('serial_no'))) {
		$input_error = 1;
		display_error(_('The serial number contains unsupported control characters.'));
		set_focus('serial_no');
	}

	if (strlen(get_post('stock_id_edit')) == 0) {
		$input_error = 1;
		display_error(_('An item must be selected.'));
		set_focus('stock_id_edit');
	}

	$cost_input = get_post('purchase_cost');
	$purchase_cost = $cost_input === '' ? 0 : \Notrinos\Core\UserAmount::parse($cost_input);
	if ($purchase_cost === false) {
		$input_error = 1;
		display_error(_('Enter a valid purchase cost.'));
		set_focus('purchase_cost');
	}

	if (!serial_dates_are_valid(get_post('purchase_date'), null, get_post('manufacturing_date'),
		get_post('expiry_date'), get_post('warranty_start'), get_post('warranty_end'))) {
		$input_error = 1;
		display_error(_('Enter valid dates. Expiry cannot precede manufacture and warranty end cannot precede its start.'));
	}

	// Check duplicate
	if ($input_error == 0) {
		$exclude = ($selected_id != -1) ? $selected_id : 0;
		if (is_serial_number_duplicate(get_post('serial_no'), get_post('stock_id_edit'), $exclude)) {
			$input_error = 1;
			display_error(_('This serial number already exists for the selected item.'));
			set_focus('serial_no');
		}
	}

	// Validate status
	if ($input_error == 0) {
		$valid_statuses = get_serial_statuses();
		if (!isset($valid_statuses[get_post('status')])) {
			$input_error = 1;
			display_error(_('Invalid status selected.'));
			set_focus('status');
		}
	}

	if ($input_error == 0) {
		if ($selected_id != -1) {
			// Get old serial to detect status change
			$old_serial = get_serial_number($selected_id);

						$serial_saved = update_serial_number(
				$selected_id,
				get_post('serial_no'),
				get_post('status'),
				get_post('loc_code'),
				null /* wh_loc_id */,
				null /* batch_id */,
				get_post('supplier_id', null),
				get_post('customer_id', null),
				get_post('purchase_date'),
				null /* delivery_date */,
				get_post('manufacturing_date'),
				get_post('expiry_date'),
				get_post('warranty_start'),
				get_post('warranty_end'),
				get_post('warranty_type', null) === '' && !isset($old_serial['warranty_type']) ? null : get_post('warranty_type', null),
				$purchase_cost,
				null /* grn_id */,
				null /* delivery_note_id */,
				null /* work_order_id */,
				get_post('notes', null) === '' && !isset($old_serial['notes']) ? null : get_post('notes', null)
			);

						// Log status change if changed
			if ($serial_saved && $old_serial && $old_serial['status'] !== get_post('status')) {
				add_serial_movement(
					$selected_id, 0, 0,
					$old_serial['loc_code'], get_post('loc_code'),
					$old_serial['status'], get_post('status'),
					Today(), '', _('Manual status change from serial management')
				);
			}

						if ($serial_saved)
				display_notification(_('Serial number has been updated.'));
			else
				display_error(_('The serial number could not be updated.'));
		} else {
						try {
			$new_id = add_serial_number(
				get_post('serial_no'),
				get_post('stock_id_edit'),
				get_post('status'),
				get_post('loc_code'),
				get_post('wh_loc_id', null),
				get_post('batch_id', null),
				get_post('supplier_id', null),
				get_post('purchase_date'),
				get_post('manufacturing_date'),
				get_post('expiry_date'),
				get_post('warranty_start'),
				get_post('warranty_end'),
				get_post('warranty_type'),
				$purchase_cost,
				get_post('grn_id', null),
								get_post('notes')
			);
			} catch (DimensionFinancialReferenceWriteException $e) {
				$new_id = false;
			}

			if ($new_id) {
			// Log initial creation movement
			add_serial_movement(
				$new_id, 0, 0,
				null, get_post('loc_code'),
				null, get_post('status'),
				Today(), '', _('Serial number created manually')
			);

						display_notification(_('New serial number has been added.'));
			} else {
				display_error(_('The serial number could not be added.'));
			}
		}
		$Mode = 'RESET';
	}
}

//----------------------------------------------------------------------
// Handle DELETE
//----------------------------------------------------------------------
if ($Mode == 'Delete') {
	$can = can_delete_serial_number($selected_id);
	if ($can === true) {
				if (delete_serial_number($selected_id))
			display_notification(_('Selected serial number has been deleted.'));
		else
			display_error(_('The serial number cannot be deleted while it retains a tracking reference.'));
	} else {
		display_error($can);
	}
	$Mode = 'RESET';
}

if ($changing_record)
	commit_transaction();

//----------------------------------------------------------------------
// Handle BULK GENERATE
//----------------------------------------------------------------------
if (isset($_POST['bulk_generate']) && $_POST['bulk_generate'] != '') {
	$input_error = 0;

	if (strlen(get_post('bulk_stock_id')) == 0) {
		$input_error = 1;
		display_error(_('An item must be selected for bulk generation.'));
		set_focus('bulk_stock_id');
	}

	if (!serial_dates_are_valid(get_post('bulk_purchase_date'), null, null, null, null, null)) {
		$input_error = 1;
		display_error(_('Enter a valid purchase date or leave it blank.'));
		set_focus('bulk_purchase_date');
	}

	$bulk_count = parse_positive_integer_strict(get_post('bulk_count'));
	if ($bulk_count === false || $bulk_count > 1000) {
		$input_error = 1;
		display_error(_('Quantity must be between 1 and 1000.'));
		set_focus('bulk_count');
	}

	if ($input_error == 0) {
		$generated = bulk_create_serial_numbers(
			get_post('bulk_stock_id'),
			$bulk_count,
			'available',
			get_post('bulk_loc_code', null),
			null,
			get_post('bulk_supplier_id', null),
			get_post('bulk_purchase_date'),
			get_post('bulk_notes')
		);
		if (!$generated)
			display_error(_('The serial numbers could not be generated.'));
		else
			display_notification(sprintf(_('%d serial numbers have been generated successfully.'), count($generated)));

		// Show the generated serials
		if ($generated && count($generated) <= 20) {
			display_note(_('Generated:') . ' ' . implode(', ', $generated));
		} elseif ($generated) {
			display_note(sprintf(_('Generated %d serial numbers. First: %s, Last: %s'),
				count($generated), $generated[0], $generated[count($generated) - 1]));
		}
		$Ajax->activate('serial_list');
	}
}

//----------------------------------------------------------------------
// Handle IMPORT
//----------------------------------------------------------------------
if (isset($_POST['import_serials']) && $_POST['import_serials'] != '') {
	$input_error = 0;

	if (strlen(get_post('import_stock_id')) == 0) {
		$input_error = 1;
		display_error(_('An item must be selected for import.'));
		set_focus('import_stock_id');
	}

	$import_text = get_post('import_text');
	if (strlen(trim($import_text)) == 0) {
		$input_error = 1;
		display_error(_('Serial numbers text must not be empty.'));
		set_focus('import_text');
	}

	if ($input_error == 0) {
		$result = import_serial_numbers(
			get_post('import_stock_id'),
			$import_text,
			'available',
			get_post('import_loc_code', null),
			get_post('import_supplier_id', null)
		);

		if ($result['imported'] > 0)
			display_notification(sprintf(_('%d serial numbers imported successfully.'), $result['imported']));
		if (count($result['duplicates']) > 0)
			display_warning(sprintf(_('%d duplicate serial numbers skipped: %s'),
				count($result['duplicates']),
				implode(', ', array_slice($result['duplicates'], 0, 10))
				. (count($result['duplicates']) > 10 ? '...' : '')));
		if (count($result['errors']) > 0) {
			foreach ($result['errors'] as $err)
				display_error($err);
		}
		$Ajax->activate('serial_list');
	}
}

//----------------------------------------------------------------------
// RESET
//----------------------------------------------------------------------
if ($Mode == 'RESET') {
	$selected_id = -1;
	$sav_stock = get_post('filter_stock_id');
	$sav_status = get_post('filter_status');
	$sav_loc = get_post('filter_loc_code');
	$sav_search = get_post('filter_search');
	$sav_inactive = get_post('show_inactive');
	unset($_POST);
	$_POST['filter_stock_id'] = $sav_stock;
	$_POST['filter_status'] = $sav_status;
	$_POST['filter_loc_code'] = $sav_loc;
	$_POST['filter_search'] = $sav_search;
	$_POST['show_inactive'] = $sav_inactive;
}

//----------------------------------------------------------------------
// Refresh list on filter changes
//----------------------------------------------------------------------
if (get_post('_show_inactive_update'))
	$Ajax->activate('_page_body');

if (list_updated('filter_stock_id') || list_updated('filter_status') || list_updated('filter_loc_code')
	|| isset($_POST['search_serials']))
	$Ajax->activate('serial_list');

//----------------------------------------------------------------------
// Handle Auto-Generate button
//----------------------------------------------------------------------
if (isset($_POST['auto_generate']) && $_POST['auto_generate'] != '') {
	if (strlen(get_post('stock_id_edit')) > 0) {
		$_POST['serial_no'] = generate_serial_number(get_post('stock_id_edit'));
		$Ajax->activate('_page_body');
	} else {
		display_error(_('Select an item first before auto-generating.'));
	}
}

//======================================================================
//  F I L T E R S
//======================================================================

start_form();

$show_inactive = check_value('show_inactive');

start_table(TABLESTYLE_NOBORDER);
start_row();

serial_tracked_items_list_cells(null, 'filter_stock_id', get_post('filter_stock_id'), true, true);
serial_status_list_cells(null, 'filter_status', get_post('filter_status'), true, true);
locations_list_cells(_('Location:'), 'filter_loc_code', null, true);

end_row();
start_row();

ref_cells(_('Search:'), 'filter_search', '', null, _('Enter serial number fragment or leave empty'));
check_cells(_('Show inactive:'), 'show_inactive', $show_inactive, true);
submit_cells('search_serials', _('Search'), '', _('Filter serial numbers'), 'default');

end_row();
end_table();

//======================================================================
//  L I S T   T A B L E
//======================================================================

div_start('serial_list');

$stock_id_filter = get_post('filter_stock_id', '');
$status_filter = get_post('filter_status', '');
$loc_filter = get_post('filter_loc_code', '');
$search_filter = get_post('filter_search', '');
$result = get_serial_numbers($stock_id_filter, $status_filter, $loc_filter,
	$search_filter, $show_inactive);

$total = count_serial_numbers($stock_id_filter, $status_filter, $loc_filter,
	$search_filter, $show_inactive);

// Summary line
display_note(sprintf(_('Showing %d serial number(s)'), $total), 0, 0, "style='margin:5px 0;'");

start_table(TABLESTYLE_DATA);
$th = array(
	_('Serial Number'), _('Item'), _('Status'), _('Location'),
	_('Supplier'), _('Customer'), _('Warranty End'), _('Created'), '', ''
);
inactive_control_column($th);
table_header($th);

$k = 0;
while ($myrow = db_fetch($result)) {
	alt_table_row_color($k);

	// Serial number — link to inquiry
	$serial_link = '<a href="' . $path_to_root . '/inventory/inquiry/serial_inquiry.php?serial_id='
		. (int)$myrow['id'] . '">' . htmlspecialchars($myrow['serial_no'], ENT_QUOTES) . '</a>';
	label_cell($serial_link);

	// Item
	label_cell(htmlspecialchars($myrow['stock_id'] . ' - ' . $myrow['item_description'], ENT_QUOTES));

	// Status badge
	label_cell(serial_status_badge($myrow['status']));

	// Location
	label_cell($myrow['location_name'] ? htmlspecialchars($myrow['location_name'], ENT_QUOTES) : '-');

	// Supplier
	label_cell($myrow['supplier_name'] ? htmlspecialchars($myrow['supplier_name'], ENT_QUOTES) : '-');

	// Customer
	label_cell($myrow['customer_name'] ? htmlspecialchars($myrow['customer_name'], ENT_QUOTES) : '-');

	// Warranty end
	if ($myrow['warranty_end']) {
		$wend = sql2date($myrow['warranty_end']);
		if ($myrow['warranty_end'] < date('Y-m-d'))
			label_cell('<span style="color:red;">' . $wend . '</span>');
		else
			label_cell('<span style="color:green;">' . $wend . '</span>');
	} else {
		label_cell('-');
	}

	// Created date
	label_cell(sql2date($myrow['created_at']));

	inactive_control_cell($myrow['id'], $myrow['inactive'], 'serial_numbers', 'id');
	edit_button_cell("Edit" . $myrow['id'], _('Edit'));
	hidden('delete_revision_'.$myrow['id'], \Notrinos\Core\MaintenanceRevision::token('serial_numbers', $myrow));
	delete_button_cell("Delete" . $myrow['id'], _('Delete'));

	end_row();
}

end_table(1);

div_end();

//======================================================================
//  A D D  /  E D I T   F O R M
//======================================================================

start_outer_table();

if ($selected_id != -1) {
	if ($Mode == 'Edit') {
		$myrow = get_serial_number($selected_id);
		$_POST['serial_no'] = $myrow['serial_no'];
		$_POST['stock_id_edit'] = $myrow['stock_id'];
		$_POST['status'] = $myrow['status'];
		$_POST['loc_code'] = $myrow['loc_code'];
		$_POST['wh_loc_id'] = $myrow['wh_loc_id'];
		$_POST['batch_id'] = $myrow['batch_id'];
		$_POST['supplier_id'] = $myrow['supplier_id'];
		$_POST['customer_id'] = $myrow['customer_id'];
		$_POST['purchase_date'] = $myrow['purchase_date'] ? sql2date($myrow['purchase_date']) : '';
		$_POST['delivery_date'] = $myrow['delivery_date'] ? sql2date($myrow['delivery_date']) : '';
		$_POST['manufacturing_date'] = $myrow['manufacturing_date'] ? sql2date($myrow['manufacturing_date']) : '';
		$_POST['expiry_date'] = $myrow['expiry_date'] ? sql2date($myrow['expiry_date']) : '';
		$_POST['warranty_start'] = $myrow['warranty_start'] ? sql2date($myrow['warranty_start']) : '';
		$_POST['warranty_end'] = $myrow['warranty_end'] ? sql2date($myrow['warranty_end']) : '';
		$_POST['warranty_type'] = $myrow['warranty_type'];
		$_POST['purchase_cost'] = str_replace('.', $SysPrefs->decseps[user_dec_sep()], (string)$myrow['purchase_cost']);
		$_POST['grn_id'] = $myrow['grn_id'];
		$_POST['delivery_note_id'] = $myrow['delivery_id'];
		$_POST['work_order_id'] = $myrow['work_order_id'];
		$_POST['notes'] = $myrow['notes'];
	}
	\Notrinos\Core\MaintenanceRevision::editor('serial_numbers', $Mode == 'Edit' ? $myrow : null);
	hidden('selected_id', $selected_id);
}

$is_edit = ($selected_id != -1);

// Section header
table_section(1);
table_section_title($is_edit ? _('Edit Serial Number') : _('Add New Serial Number'));

// Serial Number
text_row_ex(_('Serial Number:'), 'serial_no', 50, 100);

// Item selector
if ($is_edit) {
	// Item is locked when editing
	label_row(_('Item:'), get_post('stock_id_edit') . ' - ' .
		(isset($myrow['item_description']) ? $myrow['item_description'] : ''));
	hidden('stock_id_edit', get_post('stock_id_edit'));
} else {
	// For new serial: select from serial-tracked items
	echo "<tr><td class='label'>" . _('Item:') . "</td><td>";
	echo serial_tracked_items_list('stock_id_edit', get_post('stock_id_edit'), false, false);
	echo "</td></tr>\n";
}

// Auto-generate button (only for new)
if (!$is_edit) {
	echo "<tr><td></td><td>";
	submit('auto_generate', _('Auto-Generate Serial'), true, _('Generate serial number using format template'), true);
	echo "</td></tr>\n";
}

serial_status_list_row(_('Status:'), 'status', get_post('status', 'available'), false, false);

locations_list_row(_('Location:'), 'loc_code', get_post('loc_code'), true);

supplier_list_row(_('Supplier:'), 'supplier_id', get_post('supplier_id'), _('Select Supplier'), true, $is_edit);

// Customer (only for edit)
if ($is_edit) {
	echo "<tr><td class='label'>" . _('Customer:') . "</td><td>";
	echo customer_list('customer_id', get_post('customer_id'), _('None'), true, true);
	echo "</td></tr>\n";
}

// Dates section
table_section_title(_('Dates'));

date_row(_('Purchase Date:'), 'purchase_date', '', null, 0, 0, 1001);
date_row(_('Manufacturing Date:'), 'manufacturing_date', '', null, 0, 0, 1001);

table_section(2);
table_section_title(_('Dates'));
date_row(_('Expiry Date:'), 'expiry_date', '', null, 0, 0, 1001);

// Warranty section
table_section_title(_('Warranty'));
date_row(_('Warranty Start:'), 'warranty_start', '', null, 0, 0, 1001);
date_row(_('Warranty End:'), 'warranty_end', '', null, 0, 0, 1001);

$warranty_types = array('' => _('None'), 'standard' => _('Standard'), 'extended' => _('Extended'), 'limited' => _('Limited'));
array_selector_row(_('Warranty Type:'), 'warranty_type', get_post('warranty_type', ''), $warranty_types);

// Cost
text_row(_('Purchase Cost:'), 'purchase_cost', get_post('purchase_cost', ''), 16, 40);

// Notes
textarea_row(_('Notes:'), 'notes', get_post('notes', ''), 40, 4);

end_outer_table(1);

submit_add_or_update_center($selected_id == -1, '', 'both');

//======================================================================
//  B U L K   G E N E R A T E   S E C T I O N
//======================================================================

if ($selected_id == -1) {

	br();
	echo "<fieldset style='border:1px solid #ccc;padding:10px;margin:10px 0;'>";
	echo "<legend><strong>" . _('Bulk Generate Serial Numbers') . "</strong></legend>";

	start_table(TABLESTYLE2);

	echo "<tr><td class='label'>" . _('Item:') . "</td><td>";
	echo serial_tracked_items_list('bulk_stock_id', get_post('bulk_stock_id'), false, false);
	echo "</td></tr>\n";

	text_row_ex(_('Quantity (1-1000):'), 'bulk_count', 10, 10);

	locations_list_row(_('Location:'), 'bulk_loc_code', null, true);

	echo "<tr><td class='label'>" . _('Supplier:') . "</td><td>";
	supplier_list('bulk_supplier_id', get_post('bulk_supplier_id'), _('None'), true);
	echo "</td></tr>\n";

	date_row(_('Purchase Date:'), 'bulk_purchase_date', '', null, 0, 0, 1001);

	textarea_row(_('Notes:'), 'bulk_notes', '', 40, 2);

	end_table(1);

	submit_center('bulk_generate', _('Generate Serials'), true, _('Bulk generate serial numbers'), 'default');

	echo "</fieldset>";

	//======================================================================
	//  I M P O R T   S E C T I O N
	//======================================================================

	echo "<fieldset style='border:1px solid #ccc;padding:10px;margin:10px 0;'>";
	echo "<legend><strong>" . _('Import Serial Numbers') . "</strong></legend>";

	start_table(TABLESTYLE2);

	echo "<tr><td class='label'>" . _('Item:') . "</td><td>";
	echo serial_tracked_items_list('import_stock_id', get_post('import_stock_id'), false, false);
	echo "</td></tr>\n";

	locations_list_row(_('Location:'), 'import_loc_code', null, true);

	echo "<tr><td class='label'>" . _('Supplier:') . "</td><td>";
	supplier_list('import_supplier_id', get_post('import_supplier_id'), _('None'), true);
	echo "</td></tr>\n";

	textarea_row(_('Serial Numbers (one per line or comma-separated):'), 'import_text', '', 60, 5);

	end_table(1);

	submit_center('import_serials', _('Import'), true, _('Import serial numbers from text'), 'default');

	echo "</fieldset>";
}

end_form();
end_page();
