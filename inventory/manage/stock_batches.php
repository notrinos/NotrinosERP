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
 * Batch/Lot Management — List, Create, Edit, Bulk Generate, Import,
 * Split, Merge, Status management.
 *
 * Features:
 *   - Filterable list by item, status, expiry, search text
 *   - Create / Edit single batch
 *   - Bulk generate batch numbers for an item
 *   - Import batch numbers from text
 *   - Split a batch into a new batch
 *   - Merge multiple batches into one
 *   - Expiry auto-calculation from shelf life
 *   - Color-coded expiry indicators
 */
$page_security = 'SA_BATCHNUMBER';
$path_to_root = '../..';
$help_context = 'Inventory'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');

$_SESSION['page_title'] = _($help_context = 'Batch / Lot Numbers');

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page($_SESSION['page_title'], false, false, '', $js);

include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');
include_once($path_to_root . '/inventory/includes/db/serial_batch_db.inc');
include_once($path_to_root . '/inventory/includes/serial_batch_ui.inc');
include_once($path_to_root . '/inventory/includes/inventory_db.inc');


/** A blank informational quantity keeps the original zero default. */
$read_initial_quantity = static function ($field)
{
	$raw = get_post($field, '');
	$value = $raw === '' ? 0 : \Notrinos\Core\UserAmount::parse($raw);
	if ($value === false || $value < 0) {
		$value = false;
		display_error(_('Enter zero or a positive initial quantity. Use a stock adjustment for corrections.'));
		set_focus($field);
	}
	return $value;
};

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
if ($changing_record && !\Notrinos\Core\MaintenanceRevision::beginChange('stock_batches', (int)$selected_id, $Mode == 'Delete')) {
	$changing_record = false;
	$Mode = 'RESET';
}

if ($Mode == 'ADD_ITEM' || $Mode == 'UPDATE_ITEM') {
	$input_error = 0;

	if (strlen(get_post('batch_no')) == 0) {
		$input_error = 1;
		display_error(_('The batch number must be entered.'));
		set_focus('batch_no');
	}

	if (strlen(get_post('stock_id_edit')) == 0) {
		$input_error = 1;
		display_error(_('An item must be selected.'));
		set_focus('stock_id_edit');
	}

	if (!stock_batch_dates_are_valid(get_post('manufacturing_date'), get_post('expiry_date'),
		get_post('best_before_date'), get_post('retest_date'))) {
		$input_error = 1;
		display_error(_('Enter valid dates. Expiry cannot precede manufacture.'));
	}

	if (!stock_batch_shelf_life_is_valid(get_post('shelf_life_days'))) {
		$input_error = 1;
		display_error(_('Enter zero to 99999 whole days for shelf life, or leave it empty.'));
		set_focus('shelf_life_days');
	}

	$initial_qty = $read_initial_quantity('initial_qty');
	if ($initial_qty === false)
		$input_error = 1;

	// Check duplicate
	if ($input_error == 0) {
		$exclude = ($selected_id != -1) ? $selected_id : 0;
		if (is_batch_number_duplicate(get_post('batch_no'), get_post('stock_id_edit'), $exclude)) {
			$input_error = 1;
			display_error(_('This batch number already exists for the selected item.'));
			set_focus('batch_no');
		}
	}

	// Validate status
	if ($input_error == 0) {
		$valid_statuses = get_batch_statuses();
		if (!isset($valid_statuses[get_post('status')])) {
			$input_error = 1;
			display_error(_('Invalid status selected.'));
			set_focus('status');
		}
	}

	if ($input_error == 0) {
		if ($selected_id != -1) {
			$old_batch = get_stock_batch($selected_id);

						$batch_saved = update_stock_batch(
				$selected_id,
				get_post('batch_no'),
				get_post('status'),
				get_post('manufacturing_date'),
				get_post('expiry_date'),
				get_post('best_before_date'),
				get_post('retest_date'),
				get_post('shelf_life_days'),
				get_post('supplier_id', null),
				get_post('supplier_batch_no', null) === '' && !isset($old_batch['supplier_batch_no']) ? null : get_post('supplier_batch_no', null),
				null /* grn_id */,
				null /* work_order_id */,
				$initial_qty,
				get_post('country_of_origin', null) === '' && !isset($old_batch['country_of_origin']) ? null : get_post('country_of_origin', null),
				get_post('certification', null) === '' && !isset($old_batch['certification']) ? null : get_post('certification', null),
				get_post('notes', null) === '' && !isset($old_batch['notes']) ? null : get_post('notes', null)
			);

						// Log status change if changed
			if ($batch_saved && $old_batch && $old_batch['status'] !== get_post('status')) {
				add_batch_movement(
					$selected_id, 0, 0,
					'', null, 0,
					Today(), '', sprintf(_('Status changed from %s to %s'),
						get_batch_status_label($old_batch['status']),
						get_batch_status_label(get_post('status')))
				);
			}

						if ($batch_saved)
				display_notification(_('Batch has been updated.'));
			else
				display_error(_('The batch could not be updated.'));
		} else {
						try {
			$new_id = add_stock_batch(
				get_post('batch_no'),
				get_post('stock_id_edit'),
				get_post('status'),
				get_post('manufacturing_date'),
				get_post('expiry_date'),
				get_post('best_before_date'),
				get_post('retest_date'),
				get_post('shelf_life_days'),
				get_post('supplier_id', null),
				get_post('supplier_batch_no'),
				get_post('grn_id', null),
				get_post('work_order_id', null),
				$initial_qty,
				get_post('country_of_origin'),
				get_post('certification'),
								get_post('notes')
			);
			} catch (DimensionFinancialReferenceWriteException $e) {
				$new_id = false;
			}

						if ($new_id)
				display_notification(_('New batch has been added.'));
			else
				display_error(_('The batch could not be added.'));
		}
		$Mode = 'RESET';
	}
}

//----------------------------------------------------------------------
// Handle DELETE
//----------------------------------------------------------------------
if ($Mode == 'Delete') {
	$can = can_delete_stock_batch($selected_id);
	if ($can === true) {
				if (delete_stock_batch($selected_id))
			display_notification(_('Selected batch has been deleted.'));
		else
			display_error(_('The batch cannot be deleted while it retains a tracking reference.'));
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

	if (!stock_batch_dates_are_valid(get_post('bulk_manufacturing_date'), get_post('bulk_expiry_date'))) {
		$input_error = 1;
		display_error(_('Enter valid dates. Expiry cannot precede manufacture.'));
	}

	$initial_qty = $read_initial_quantity('bulk_initial_qty');
	if ($initial_qty === false)
		$input_error = 1;

	$bulk_count = parse_positive_integer_strict(get_post('bulk_count'));
	if ($bulk_count === false || $bulk_count > 1000) {
		$input_error = 1;
		display_error(_('Quantity must be between 1 and 1000.'));
		set_focus('bulk_count');
	}

	if ($input_error == 0) {
		$generated = bulk_create_stock_batches(
			get_post('bulk_stock_id'),
			$bulk_count,
			'active',
			get_post('bulk_manufacturing_date'),
			get_post('bulk_expiry_date'),
			get_post('bulk_supplier_id', null),
			$initial_qty,
			get_post('bulk_notes')
		);
		if (!$generated)
			display_error(_('Could not generate the batches.'));
		else
			display_notification(sprintf(_('%d batch numbers have been generated successfully.'), count($generated)));

		if ($generated && count($generated) <= 20) {
			display_note(_('Generated:') . ' ' . implode(', ', $generated));
		} elseif ($generated) {
			display_note(sprintf(_('Generated %d batch numbers. First: %s, Last: %s'),
				count($generated), $generated[0], $generated[count($generated) - 1]));
		}
		$Ajax->activate('batch_list');
	}
}

//----------------------------------------------------------------------
// Handle IMPORT
//----------------------------------------------------------------------
if (isset($_POST['import_batches']) && $_POST['import_batches'] != '') {
	$input_error = 0;

	if (strlen(get_post('import_stock_id')) == 0) {
		$input_error = 1;
		display_error(_('An item must be selected for import.'));
		set_focus('import_stock_id');
	}

	$initial_qty = $read_initial_quantity('import_initial_qty');
	if ($initial_qty === false)
		$input_error = 1;

	$import_text = get_post('import_text');
	if (strlen(trim($import_text)) == 0) {
		$input_error = 1;
		display_error(_('Batch numbers text must not be empty.'));
		set_focus('import_text');
	}

	if ($input_error == 0) {
		$result = import_stock_batches(
			get_post('import_stock_id'),
			$import_text,
			'active',
			get_post('import_expiry_date'),
			get_post('import_supplier_id', null),
			$initial_qty
		);

		if ($result['imported'] > 0)
			display_notification(sprintf(_('%d batch numbers imported successfully.'), $result['imported']));
		if (count($result['duplicates']) > 0)
			display_warning(sprintf(_('%d duplicate batch numbers skipped: %s'),
				count($result['duplicates']),
				implode(', ', array_slice($result['duplicates'], 0, 10))
				. (count($result['duplicates']) > 10 ? '...' : '')));
		if (count($result['errors']) > 0) {
			foreach ($result['errors'] as $err)
				display_error($err);
		}
		$Ajax->activate('batch_list');
	}
}

//----------------------------------------------------------------------
// Handle SPLIT
//----------------------------------------------------------------------
if (isset($_POST['do_split']) && $_POST['do_split'] != '') {
	$input_error = 0;

	$split_batch_id = (int)get_post('split_batch_id');
	$split_qty = input_num('split_qty');
	$split_new_no = get_post('split_new_batch_no');
	$split_loc = get_post('split_loc_code', '');

	if ($split_batch_id <= 0) {
		$input_error = 1;
		display_error(_('No batch selected for split.'));
	}

	if ($split_qty <= 0) {
		$input_error = 1;
		display_error(_('Split quantity must be greater than zero.'));
		set_focus('split_qty');
	}

	if ($input_error == 0) {
		$new_id = split_batch($split_batch_id, $split_qty, $split_new_no ? $split_new_no : null,
			$split_loc, get_post('split_notes', ''), (int)get_post('split_movement', -1));

		if ($new_id === false)
			display_error(_('Split failed. Refresh the batch and check the new number and available stock at this location.'));
		else {
			$new_batch = get_stock_batch($new_id);
			display_notification(sprintf(_('Batch split successful. New batch: %s (ID: %d)'),
				$new_batch['batch_no'], $new_id));
		}
		$Ajax->activate('batch_list');
	}
}

//----------------------------------------------------------------------
// RESET
//----------------------------------------------------------------------
if ($Mode == 'RESET') {
	$selected_id = -1;
	$sav_stock = get_post('filter_stock_id');
	$sav_status = get_post('filter_status');
	$sav_expiry = get_post('filter_expiry');
	$sav_search = get_post('filter_search');
	$sav_inactive = get_post('show_inactive');
	unset($_POST);
	$_POST['filter_stock_id'] = $sav_stock;
	$_POST['filter_status'] = $sav_status;
	$_POST['filter_expiry'] = $sav_expiry;
	$_POST['filter_search'] = $sav_search;
	$_POST['show_inactive'] = $sav_inactive;
}

//----------------------------------------------------------------------
// Handle Auto-Generate button
//----------------------------------------------------------------------
if (isset($_POST['auto_generate_batch']) && $_POST['auto_generate_batch'] != '') {
	if (strlen(get_post('stock_id_edit')) > 0) {
		$_POST['batch_no'] = generate_batch_number(get_post('stock_id_edit'));
		$Ajax->activate('_page_body');
	} else {
		display_error(_('Select an item first before auto-generating.'));
	}
}

//----------------------------------------------------------------------
// Handle Calculate Expiry button
//----------------------------------------------------------------------
if (isset($_POST['calc_expiry']) && $_POST['calc_expiry'] != '') {
	$batch_life = get_post('shelf_life_days', '');
	if (!stock_batch_shelf_life_is_valid($batch_life)) {
		display_error(_('Enter the shelf life in whole days, or leave it empty to use the shelf life of the item.'));
		set_focus('shelf_life_days');
	} elseif (strlen(get_post('stock_id_edit')) > 0 && is_date(get_post('manufacturing_date'))) {
		// The shelf life entered for this batch comes before the one of the item.
		$calc = calculate_expiry_from_shelf_life(get_post('stock_id_edit'), get_post('manufacturing_date'), (int)$batch_life);
		if ($calc) {
			$_POST['expiry_date'] = $calc;
			display_note((int)$batch_life > 0 ? sprintf(_('Expiry date calculated: %s, from the %d days entered for this batch.'), $calc, $batch_life)
				: sprintf(_('Expiry date calculated: %s, from the shelf life of the item.'), $calc));
		} else {
			display_warning(_('Could not calculate expiry. Enter a shelf life for this batch, or set one on the item.'));
		}
		$Ajax->activate('_page_body');
	} else {
		display_error(_('Select an item and enter a manufacturing date first.'));
	}
}

//----------------------------------------------------------------------
// Refresh list on filter changes
//----------------------------------------------------------------------
if (get_post('_show_inactive_update'))
	$Ajax->activate('_page_body');

if (list_updated('filter_stock_id') || list_updated('filter_status') || list_updated('filter_expiry')
	|| isset($_POST['search_batches']))
	$Ajax->activate('batch_list');

//======================================================================
//  F I L T E R S
//======================================================================

start_form();

$show_inactive = check_value('show_inactive');

start_table(TABLESTYLE_NOBORDER);
start_row();

batch_tracked_items_list_cells(null, 'filter_stock_id', get_post('filter_stock_id'), true, true);
batch_status_list_cells(null, 'filter_status', get_post('filter_status'), true, true);
batch_expiry_filter_cells(null, 'filter_expiry', get_post('filter_expiry'), true);

end_row();
start_row();

ref_cells(_('Search:'), 'filter_search', '', null, _('Enter reference fragment or leave empty'));
check_cells(_('Show inactive:'), 'show_inactive', $show_inactive, true);
submit_cells('search_batches', _('Search'), '', _('Filter batch numbers'), 'default');

end_row();
end_table();

// The dashboard lists the batches that are due before anything changes.
if (user_check_access('SA_BATCHINQUIRY'))
	echo '<p><a href="' . $path_to_root . '/inventory/inquiry/expiry_dashboard.php?stock_id=' . urlencode(get_post('filter_stock_id', '')) . '">'
		. _('Expired batches still active') . '</a></p>';

//======================================================================
//  L I S T   T A B L E
//======================================================================

div_start('batch_list');

$stock_id_filter = get_post('filter_stock_id', '');
$status_filter = get_post('filter_status', '');
$expiry_filter = get_post('filter_expiry', '');
$search_filter = get_post('filter_search', '');
$result = get_stock_batches($stock_id_filter, $status_filter, $search_filter,
	$show_inactive, $expiry_filter);

$total = count_stock_batches($stock_id_filter, $status_filter, $search_filter,
	$show_inactive, $expiry_filter);

// Summary line
display_note(sprintf(_('Showing %d batch(es)'), $total), 0, 0, "style='margin:5px 0;'");

// Expiry summary cards
$expiry_summary = get_batch_expiry_summary($stock_id_filter);
$critical_days = get_batch_expiry_critical_days();
echo "<div style='margin:5px 0 10px 0;'>";
echo "<span style='display:inline-block;padding:3px 10px;margin:2px;border-radius:3px;color:#fff;background:#dc3545;'>"
	. sprintf(_('Expired: %d'), $expiry_summary['expired']) . "</span>";
echo "<span style='display:inline-block;padding:3px 10px;margin:2px;border-radius:3px;color:#fff;background:#fd7e14;'>"
	. sprintf(str_replace('30', $critical_days, _('Critical (≤30d): %d')), $expiry_summary['critical']) . "</span>";
echo "<span style='display:inline-block;padding:3px 10px;margin:2px;border-radius:3px;color:#fff;background:#ffc107;'>"
	. sprintf(_('Warning: %d'), $expiry_summary['warning']) . "</span>";
echo "<span style='display:inline-block;padding:3px 10px;margin:2px;border-radius:3px;color:#fff;background:#28a745;'>"
	. sprintf(_('OK: %d'), $expiry_summary['ok']) . "</span>";
echo "<span style='display:inline-block;padding:3px 10px;margin:2px;border-radius:3px;color:#fff;background:#999;'>"
	. sprintf(_('No Expiry: %d'), $expiry_summary['no_expiry']) . "</span>";
echo "</div>";

start_table(TABLESTYLE_DATA);
$th = array(
	_('Batch #'), _('Item'), _('Status'), _('Expiry Date'), _('Days'),
	_('Mfg Date'), _('Initial Qty'), _('Supplier'), _('Created'), '', ''
);
inactive_control_column($th);
table_header($th);

$k = 0;
while ($myrow = db_fetch($result)) {
	alt_table_row_color($k);

	// Batch number — link to inquiry
	$batch_link = '<a href="' . $path_to_root . '/inventory/inquiry/batch_inquiry.php?batch_id='
		. $myrow['id'] . '">' . $myrow['batch_no'] . '</a>';
	label_cell($batch_link);

	// Item
	label_cell($myrow['stock_id'] . ' - ' . $myrow['item_description']);

	// Status badge
	label_cell(batch_status_badge($myrow['status']));

	// Expiry date with color badge
	if ($myrow['expiry_date'])
		label_cell(batch_expiry_badge($myrow['expiry_date']));
	else
		label_cell('-');

	// Days until expiry
	if ($myrow['days_until_expiry'] !== null) {
		$days = (int)$myrow['days_until_expiry'];
		if ($days < 0)
			label_cell('<span style="color:red;font-weight:bold;">' . $days . '</span>', "align='right'");
		elseif ($days <= $critical_days)
			label_cell('<span style="color:orange;font-weight:bold;">' . $days . '</span>', "align='right'");
		else
			label_cell($days, "align='right'");
	} else {
		label_cell('-', "align='right'");
	}

	// Manufacturing date
	label_cell($myrow['manufacturing_date'] ? sql2date($myrow['manufacturing_date']) : '-');

	// Initial qty
	label_cell($myrow['initial_qty'] > 0 ? number_format2($myrow['initial_qty'], 2) : '-', "align='right'");

	// Supplier
	label_cell($myrow['supplier_name'] ? $myrow['supplier_name'] : '-');

	// Created
	label_cell(sql2date($myrow['created_at']));

	inactive_control_cell($myrow['id'], $myrow['inactive'], 'stock_batches', 'id');
	edit_button_cell("Edit" . $myrow['id'], _('Edit'));
	hidden('delete_revision_'.$myrow['id'], \Notrinos\Core\MaintenanceRevision::token('stock_batches', $myrow));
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
		$myrow = get_stock_batch($selected_id);
		$_POST['batch_no'] = $myrow['batch_no'];
		$_POST['stock_id_edit'] = $myrow['stock_id'];
		$_POST['status'] = $myrow['status'];
		$_POST['manufacturing_date'] = $myrow['manufacturing_date'] ? sql2date($myrow['manufacturing_date']) : '';
		$_POST['expiry_date'] = $myrow['expiry_date'] ? sql2date($myrow['expiry_date']) : '';
		$_POST['best_before_date'] = $myrow['best_before_date'] ? sql2date($myrow['best_before_date']) : '';
		$_POST['retest_date'] = $myrow['retest_date'] ? sql2date($myrow['retest_date']) : '';
		$_POST['shelf_life_days'] = $myrow['shelf_life_days'];
		$_POST['supplier_id'] = $myrow['supplier_id'];
		$_POST['supplier_batch_no'] = $myrow['supplier_batch_no'];
		$_POST['grn_id'] = $myrow['grn_id'];
		$_POST['work_order_id'] = $myrow['work_order_id'];
		$_POST['initial_qty'] = $myrow['initial_qty'] == 0 ? '0' : number_format2($myrow['initial_qty'], 'max');
		$_POST['country_of_origin'] = $myrow['country_of_origin'];
		$_POST['certification'] = $myrow['certification'];
		$_POST['notes'] = $myrow['notes'];
	}
	\Notrinos\Core\MaintenanceRevision::editor('stock_batches', $Mode == 'Edit' ? $myrow : null);
	hidden('selected_id', $selected_id);
}

$is_edit = ($selected_id != -1);

// Section header
table_section(1);
table_section_title($is_edit ? _('Edit Batch') : _('Add New Batch'));

// Batch Number
text_row_ex(_('Batch Number:'), 'batch_no', 50, 100);

// Item selector
if ($is_edit) {
	label_row(_('Item:'), get_post('stock_id_edit') . ' - '
		. (isset($myrow['item_description']) ? $myrow['item_description'] : ''));
	hidden('stock_id_edit', get_post('stock_id_edit'));
} else {
	echo "<tr><td class='label'>" . _('Item:') . "</td><td>";
	echo batch_tracked_items_list('stock_id_edit', get_post('stock_id_edit'), false, false);
	echo "</td></tr>\n";
}

// Auto-generate button (only for new)
if (!$is_edit) {
	echo "<tr><td></td><td>";
	submit('auto_generate_batch', _('Auto-Generate Batch #'), true, _('Generate batch number using format template'), true);
	echo "</td></tr>\n";
}

// Status
batch_status_list_row(_('Status:'), 'status', get_post('status', 'active'), false, false);

// Initial Quantity
// Keep the original grouping for validation. Amount inputs reformat it on blur.
text_row(_('Initial Quantity:'), 'initial_qty', get_post('initial_qty', ''), 16, 40);
if (!$is_edit)
	label_row('', _('For information only. Registering a batch number adds no stock. Receipts, production and adjustments do.'));

// Dates section
table_section_title(_('Dates & Shelf Life'));
date_row(_('Manufacturing Date:'), 'manufacturing_date', '', null, 0, 0, 1001);
date_row(_('Expiry Date:'), 'expiry_date', '', null, 0, 0, 1001);
date_row(_('Best Before Date:'), 'best_before_date', '', null, 0, 0, 1001);

table_section(2);
table_section_title(_('Dates & Shelf Life'));
date_row(_('Retest Date:'), 'retest_date', '', null, 0, 0, 1001);
text_row_ex(_('Shelf Life (days):'), 'shelf_life_days', 10, 10);

// Auto-calc expiry button
if (!$is_edit) {
	echo "<tr><td></td><td>";
	submit('calc_expiry', _('Calculate Expiry from Shelf Life'), true,
		_('Manufacturing date plus the shelf life entered here. When that is empty, the shelf life of the item counts.'), true);
	echo "</td></tr>\n";
}

// Supplier section
table_section_title(_('Source'));

supplier_list_row(_('Supplier:'), 'supplier_id', get_post('supplier_id'), _('Select Supplier'), true, $is_edit);

text_row_ex(_('Supplier Batch #:'), 'supplier_batch_no', 50, 100);

// Origin & Certification
table_section_title(_('Quality & Origin'));

text_row_ex(_('Country of Origin:'), 'country_of_origin', 50, 60);
text_row_ex(_('Certification:'), 'certification', 50, 200);

// Notes
textarea_row(_('Notes:'), 'notes', get_post('notes', ''), 40, 3);

end_outer_table(1);

submit_add_or_update_center($selected_id == -1, '', 'both');

//======================================================================
//  S P L I T   B A T C H   S E C T I O N
//======================================================================

if ($selected_id != -1 && $is_edit) {
	br();
	echo "<fieldset style='border:1px solid #ccc;padding:10px;margin:10px 0;'>";
	echo "<legend><strong>" . _('Split Batch') . "</strong></legend>";

	$current_qty = get_batch_quantity_on_hand($selected_id);
	echo "<p>" . sprintf(_('Current quantity on hand: <strong>%s</strong>'), number_format2($current_qty, 2)) . "</p>";

	start_table(TABLESTYLE2);
	hidden('split_batch_id', $selected_id);
	hidden('split_movement', batch_last_movement_id($selected_id));

	small_amount_row(_('Quantity to Split:'), 'split_qty', '', null, null, 2);
	text_row_ex(_('New Batch # (blank=auto):'), 'split_new_batch_no', 50, 100);
	locations_list_row(_('Location:'), 'split_loc_code', null, false);
	textarea_row(_('Notes:'), 'split_notes', '', 40, 2);

	end_table(1);
	submit_center('do_split', _('Split Batch'), true, _('Create a new batch from a portion of this batch'), 'default');

	echo "</fieldset>";
}

//======================================================================
//  B U L K   G E N E R A T E   S E C T I O N
//======================================================================

if ($selected_id == -1) {

	br();
	echo "<fieldset style='border:1px solid #ccc;padding:10px;margin:10px 0;'>";
	echo "<legend><strong>" . _('Bulk Generate Batch Numbers') . "</strong></legend>";

	start_table(TABLESTYLE2);

	echo "<tr><td class='label'>" . _('Item:') . "</td><td>";
	echo batch_tracked_items_list('bulk_stock_id', get_post('bulk_stock_id'), false, false);
	echo "</td></tr>\n";

	text_row_ex(_('Quantity (1-1000):'), 'bulk_count', 10, 10);
	text_row(_('Initial Qty per Batch:'), 'bulk_initial_qty', get_post('bulk_initial_qty', ''), 16, 40);
	label_row('', _('For information only. Registering a batch number adds no stock. Receipts, production and adjustments do.'));
	date_row(_('Manufacturing Date:'), 'bulk_manufacturing_date', '', null, 0, 0, 1001);
	date_row(_('Expiry Date:'), 'bulk_expiry_date', '', null, 0, 0, 1001);

	echo "<tr><td class='label'>" . _('Supplier:') . "</td><td>";
	supplier_list('bulk_supplier_id', get_post('bulk_supplier_id'), _('None'), true);
	echo "</td></tr>\n";

	textarea_row(_('Notes:'), 'bulk_notes', '', 40, 2);

	end_table(1);

	submit_center('bulk_generate', _('Generate Batches'), true, _('Bulk generate batch numbers'), 'default');

	echo "</fieldset>";

	//======================================================================
	//  I M P O R T   S E C T I O N
	//======================================================================

	echo "<fieldset style='border:1px solid #ccc;padding:10px;margin:10px 0;'>";
	echo "<legend><strong>" . _('Import Batch Numbers') . "</strong></legend>";

	start_table(TABLESTYLE2);

	echo "<tr><td class='label'>" . _('Item:') . "</td><td>";
	echo batch_tracked_items_list('import_stock_id', get_post('import_stock_id'), false, false);
	echo "</td></tr>\n";

	text_row(_('Initial Qty per Batch:'), 'import_initial_qty', get_post('import_initial_qty', ''), 16, 40);
	label_row('', _('For information only. Registering a batch number adds no stock. Receipts, production and adjustments do.'));
	date_row(_('Expiry Date:'), 'import_expiry_date', '', null, 0, 0, 1001);

	echo "<tr><td class='label'>" . _('Supplier:') . "</td><td>";
	supplier_list('import_supplier_id', get_post('import_supplier_id'), _('None'), true);
	echo "</td></tr>\n";

	textarea_row(_('Batch Numbers (one per line or comma-separated):'), 'import_text', '', 60, 5);

	end_table(1);

	submit_center('import_batches', _('Import'), true, _('Import batch numbers from text'), 'default');

	echo "</fieldset>";
}

end_form();
end_page();
