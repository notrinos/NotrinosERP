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
$page_security = 'SA_PURCHASEPRICING';
$path_to_root = @$_GET['page_level'] == 1 ? '../..' : '..';

$help_context = 'Inventory'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/data_checks.inc');

$js = '';
if ($SysPrefs->use_popup_windows && $SysPrefs->use_popup_search)
	$js .= get_js_open_window(900, 500);
page(_($help_context = 'Supplier Purchasing Data'), false, false, '', $js);

check_db_has_purchasable_items(_('There are no purchasable inventory items defined in the system.'));
check_db_has_suppliers(_('There are no suppliers defined in the system.'));

//----------------------------------------------------------------------------------------

simple_page_mode(true);
if (isset($_GET['stock_id']))
	$_POST['stock_id'] = $_GET['stock_id'];

//--------------------------------------------------------------------------------------------------

if ($Mode=='ADD_ITEM' || $Mode=='UPDATE_ITEM') {

	$input_error = 0;
	if ($_POST['stock_id'] == '' || !isset($_POST['stock_id'])) {
		$input_error = 1;
		display_error( _('There is no item selected.'));
		set_focus('stock_id');
	}
	elseif (!check_num('price', 0)) {
		$input_error = 1;
		display_error( _('The price entered was not numeric.'));
		set_focus('price');
	}
	elseif (\Notrinos\Core\UserAmount::parse(get_post('conversion_factor')) <= 0) {
		$input_error = 1;
		display_error( _('Enter a conversion factor greater than zero. The purchase price is divided by this factor to get the unit price.'));
		set_focus('conversion_factor');
	}
	elseif ($Mode == 'ADD_ITEM' && get_item_purchasing_data($_POST['supplier_id'], $_POST['stock_id'])) {
		$input_error = 1;
		display_error( _('The purchasing data for this supplier has already been added.'));
		set_focus('supplier_id');
	}
	if ($input_error == 0) {
		if ($Mode == 'ADD_ITEM') {
			$saved = add_item_purchasing_data($_POST['supplier_id'], $_POST['stock_id'], input_num('price',0), $_POST['suppliers_uom'], input_num('conversion_factor'), $_POST['supplier_description']);
			if ($saved) display_notification(_('This supplier purchasing data has been added.'));
		} 
		elseif (\Notrinos\Core\MaintenanceRevision::beginChange('purch_data', (int)$selected_id, false, $_POST['stock_id'])) {
			$saved = update_item_purchasing_data($selected_id, $_POST['stock_id'], input_num('price',0), $_POST['suppliers_uom'], input_num('conversion_factor'), $_POST['supplier_description']);
			$saved = $saved && commit_transaction();
			if ($saved) display_notification(_('Supplier purchasing data has been updated.'));
			else cancel_transaction();
		} else {
			$saved = false;
			$Mode = 'RESET';
		}
		if ($saved) $Mode = 'RESET';
		elseif ($Mode != 'RESET') display_error(_('The supplier purchasing data could not be saved. No changes were saved.'));
	}
}

//--------------------------------------------------------------------------------------------------

if ($Mode == 'Delete') {
	if (!\Notrinos\Core\MaintenanceRevision::beginChange('purch_data', (int)$selected_id, true, $_POST['stock_id'])) {
		$Mode = 'RESET';
	} elseif (delete_item_purchasing_data($selected_id, $_POST['stock_id']) && commit_transaction()) {
		display_notification(_('The purchasing data item has been successfully deleted.'));
		$Mode = 'RESET';
	} else {
		cancel_transaction();
		display_error(_('The supplier purchasing data could not be deleted. No changes were saved.'));
	}
}

if ($Mode == 'RESET')
	$selected_id = -1;

if (isset($_POST['_selected_id_update'])) {
	$selected_id = $_POST['selected_id'];
	$Ajax->activate('_page_body');
}

if (list_updated('stock_id')) {
	$selected_id = -1;
	$Ajax->activate('_page_body');
}

//--------------------------------------------------------------------------------------------------

$action = $_SERVER['PHP_SELF'];
if ($page_nested)
	$action .= '?stock_id='.get_post('stock_id');
start_form(false, $action);

if (!isset($_POST['stock_id']))
	$_POST['stock_id'] = get_global_stock_item();

if (!$page_nested) {
	start_table(TABLESTYLE_NOBORDER);
	// All items can be purchased
	stock_items_list_cells(null, 'stock_id', $_POST['stock_id'], false, true);
	end_table();
}
else
	br(2);

set_global_stock_item($_POST['stock_id']);

$mb_flag = get_mb_flag($_POST['stock_id']);

if ($mb_flag == -1) {
	display_error(_('Entered item is not defined. Please re-enter.'));
	$Ajax->activate('price_table');
	set_focus('stock_id');
}
else {
	$result = get_items_purchasing_data($_POST['stock_id']);
	div_start('price_table');
	if (db_num_rows($result) == 0)
		display_note(_('There is no purchasing data set up for the part selected'));
	else {
		start_table(TABLESTYLE, "width='65%'");

		$th = array(_('Supplier'), _('Price'), _('Currency'), _("Supplier's Unit"), _('Conversion Factor'), _("Supplier's Description"), '', '');

		table_header($th);

		$k = 0;
		$j = 0;

		while ($myrow = db_fetch($result)) {
			alt_table_row_color($k);

			label_cell($myrow['supp_name']);
			amount_decimal_cell($myrow['price']);
			label_cell($myrow['curr_code']);
			label_cell($myrow['suppliers_uom']);
			qty_cell($myrow['conversion_factor'], false, 'max');
			label_cell(htmlspecialchars((string)$myrow['supplier_description'], ENT_QUOTES | ENT_SUBSTITUTE, 'UTF-8', false));
			hidden('delete_revision_'.$myrow['supplier_id'], \Notrinos\Core\MaintenanceRevision::token('purch_data', $myrow));
			edit_button_cell('Edit'.$myrow['supplier_id'], _('Edit'));
			delete_button_cell('Delete'.$myrow['supplier_id'], _('Delete'));
			end_row();

			$j++;
			if ($j == 12) {
				$j = 1;
				table_header($th);
			}
		}

		end_table();
	}
	div_end();
}

//-----------------------------------------------------------------------------------------------

if ($Mode =='Edit') {
	$myrow = get_item_purchasing_data($selected_id, $_POST['stock_id']);

	if (!$myrow) {
		display_error(_('The purchasing data no longer exists.'));
		$Mode = 'RESET';
		$selected_id = -1;
	}
}
if ($Mode == 'Edit') {
	$_POST['supplier_id'] = $selected_id;
	$_POST['price'] = \Notrinos\Purchasing\EditableNumber::format($myrow['price']);
	$_POST['suppliers_uom'] = $myrow['suppliers_uom'];
	$_POST['supplier_description'] = htmlspecialchars((string)$myrow['supplier_description'], ENT_QUOTES | ENT_SUBSTITUTE, 'UTF-8', false);
	$_POST['conversion_factor'] = \Notrinos\Purchasing\EditableNumber::format($myrow['conversion_factor']);
}

br();
hidden('selected_id', $selected_id);
if ($selected_id != -1)
	\Notrinos\Core\MaintenanceRevision::editor('purch_data', $Mode == 'Edit' ? $myrow : null);

start_table(TABLESTYLE2);

if ($selected_id != -1) {
	hidden('supplier_id', $selected_id);
	label_row(_('Supplier:'), suppliers_entity::name($selected_id));
} else {
	supplier_list_row(_('Supplier:'), 'supplier_id', null, false, true);
	if ($Mode == 'RESET' || list_updated('stock_id'))
		unset($_POST['price'], $_POST['suppliers_uom'], $_POST['conversion_factor'], $_POST['supplier_description']);
}
text_row(_('Price'), 'price', get_post('price'), 16, 40, null, '', get_supplier_currency(get_post('supplier_id')));
text_row(_('Suppliers Unit of Measure:'), 'suppliers_uom', null, 50, 51);
text_row(_('Conversion Factor (to our UOM):'), 'conversion_factor', get_post('conversion_factor', '1'), 16, 40);
text_row(_("Supplier's Code or Description:"), 'supplier_description', null, 50, 50);

end_table(1);

submit_add_or_update_center($selected_id == -1, '', 'both');

end_form();
end_page();
