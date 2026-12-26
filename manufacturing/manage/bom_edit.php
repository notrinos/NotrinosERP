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
$page_security = 'SA_BOM';
$path_to_root = '../..';
$help_context = 'Manufacturing'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');

page(_($help_context = 'Bill Of Materials'));

include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/data_checks.inc');

check_db_has_bom_stock_items(_('There are no manufactured or kit items defined in the system.'));

check_db_has_workcentres(_('There are no work centres defined in the system. BOMs require at least one work centre be defined.'));

simple_page_mode(true);
$selected_component = $selected_id;

//--------------------------------------------------------------------------------------------------

if (isset($_GET['stock_id'])) {
	$_POST['stock_id'] = $_GET['stock_id'];
	$selected_parent =  $_GET['stock_id'];
}

//--------------------------------------------------------------------------------------------------

function display_bom_items($selected_parent) {
	
	$result = get_bom($selected_parent);
	div_start('bom');
	start_table(TABLESTYLE, "width='80%'");
	$th = array(_('Code'), _('Description'), _('Location'), _('Work Centre'), _('Quantity'), _('Units'), '', '');
	table_header($th);

	$k = 0;
	$found = false;
	while ($myrow = db_fetch($result)) {
		$found = true;
		alt_table_row_color($k);

		label_cell($myrow['component']);
		label_cell($myrow['description']);
		label_cell($myrow['location_name']);
		label_cell($myrow['WorkCentreDescription']);
		qty_cell($myrow['quantity'], false, get_qty_dec($myrow['component']));
		label_cell($myrow['units']);
		edit_button_cell('Edit'.$myrow['id'], _('Edit'));
		delete_button_cell('Delete'.$myrow['id'], _('Delete'));
		end_row();
	}
	end_table();
	
	if ($found) {
		start_table(TABLESTYLE, "width='80%'");
		start_row();
		label_cell(_('Copy BOM to another manufacturable item'));
		end_row();
		start_row();
		stock_manufactured_items_list_cells(null, 'new_stock_id', $selected_parent, false, true);
		end_row();
		end_table();
	}

	div_end();
}

/** Copy the complete native BOM atomically; a refused component never publishes a partial copy. */
function copy_bom_items($stock_id, $new_stock_id) {
    try {
        if (!begin_transaction()) return false;
        $result=get_bom($stock_id);if (!$result) {cancel_transaction();return false;}
        while ($row=db_fetch($result)) {
            if (!is_numeric($row['quantity']) || $row['quantity'] < 0
                || check_for_recursive_bom($new_stock_id,$row['component'])
                || is_component_already_on_bom($row['component'],$row['workcentre_added'],$row['loc_code'],$new_stock_id)
                || !add_bom($new_stock_id,$row['component'],$row['workcentre_added'],$row['loc_code'],$row['quantity'])) {cancel_transaction();return false;}
        }
        if (!commit_transaction()) {cancel_transaction();return false;}
        return true;
    } catch (Exception $e) {cancel_transaction();return false;} catch (Throwable $e) {cancel_transaction();return false;}
}
 
//--------------------------------------------------------------------------------------------------

function on_submit($selected_parent, $selected_component=-1) {
	global $Mode;
	if (!check_num('quantity', 0) || input_num('quantity') == 0) {
		display_error(_('The quantity entered must be numeric and greater than zero.'));
		set_focus('quantity');
		return;
	}

	if ($selected_component != -1) {
		if (!update_bom($selected_parent, $selected_component, $_POST['workcentre_added'], $_POST['loc_code'], input_num('quantity'))) {display_error(_('The BOM component could not be saved. No changes were saved.'));return false;}
		display_notification(_('Selected component has been updated'));
		$Mode = 'RESET';
	}
	else {
		/*Selected component is null cos no item selected on first time round
		so must be adding a record must be Submitting new entries in the new
		component form */

		// need to check not recursive bom component of itself!
		if (!check_for_recursive_bom($selected_parent, $_POST['component'])) {

			// Now check to see that the component is not already on the bom
			if (!is_component_already_on_bom($_POST['component'], $_POST['workcentre_added'], $_POST['loc_code'], $selected_parent)) {
				if (!add_bom($selected_parent, $_POST['component'], $_POST['workcentre_added'], $_POST['loc_code'], input_num('quantity'))) {display_error(_('The BOM component could not be saved. No changes were saved.'));return false;}
				display_notification(_('A new component part has been added to the bill of material for this item.'));
				$Mode = 'RESET';
			}
			else // The component must already be on the bom
				display_error(_("The selected component is already on this bom. You can modify it's quantity but it cannot appear more than once on the same bom."));

		} //end of if its not a recursive bom
		else
			display_error(_('The selected component is a parent of the current item. Recursive BOMs are not allowed.'));
	}
}

//--------------------------------------------------------------------------------------------------

if ($Mode == 'Delete') {
	if (delete_bom($selected_id,get_post('stock_id'))) {
		display_notification(_('The component item has been deleted from this bom'));
		$Mode = 'RESET';
	} else display_error(_('The BOM component could not be deleted. No changes were saved.'));
}
if ($Mode == 'RESET') {
	$selected_id = -1;
	unset($_POST['quantity']);
}

//--------------------------------------------------------------------------------------------------

if (list_updated('new_stock_id')) {
	if (copy_bom_items($_POST['stock_id'], $_POST['new_stock_id'])) {
	$item = stock_master_entity::find($_POST['new_stock_id']);
	$_POST['stock_id'] = $_POST['new_stock_id'];
	$Ajax->activate('_page_body');
	display_notification(_('BOM copied to ').$item['description']);
	} else display_error(_('The BOM could not be copied. No changes were saved.'));
}

start_form();
start_table(TABLESTYLE_NOBORDER);
start_row();
stock_manufactured_items_list_cells(_('Select a manufacturable item:'), 'stock_id', null, false, true);
end_row();
if (list_updated('stock_id')) {
	$selected_id = -1;
	$Ajax->activate('_page_body');
}
end_table(1);

end_form();

//--------------------------------------------------------------------------------------------------

if (get_post('stock_id') != '') { //Parent Item selected so display bom or edit component
	$selected_parent = $_POST['stock_id'];
	if ($Mode=='ADD_ITEM' || $Mode=='UPDATE_ITEM')
		on_submit($selected_parent, $selected_id);
	
	start_form();
	display_bom_items($selected_parent);
	
	echo '<br>';

	start_table(TABLESTYLE2);

	if ($selected_id != -1) {
		if ($Mode == 'Edit') {
			$myrow = get_component_from_bom($selected_id);

			$_POST['loc_code'] = $myrow['loc_code'];
			$_POST['component'] = $myrow['component'];
			$_POST['workcentre_added']  = $myrow['workcentre_added'];
			$_POST['quantity'] = number_format2($myrow['quantity'], get_qty_dec($myrow['component']));
			label_row(_('Component:'), $myrow['component'].' - '.$myrow['description']);
		}
		hidden('selected_id', $selected_id);
	}
	else {
		start_row();
		label_cell(_('Component:'), "class='label'");
		stock_component_items_list_cells(null, 'component', $selected_parent, null, false, true);

		if (get_post('_component_update')) 
			$Ajax->activate('quantity');
		
		end_row();
	}

	locations_list_row(_('Location to Draw From:'), 'loc_code', null);
	workcenter_list_row(_('Work Centre Added:'), 'workcentre_added', null);
	$dec = get_qty_dec(get_post('component'));
	$_POST['quantity'] = number_format2(input_num('quantity',1), $dec);
	qty_row(_('Quantity:'), 'quantity', null, null, null, $dec);

	end_table(1);
	submit_add_or_update_center($selected_id == -1, '', 'both');
	end_form();
}

end_page();
