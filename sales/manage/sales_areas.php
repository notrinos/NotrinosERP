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
$page_security = 'SA_SALESAREA';
$path_to_root = '../..';
$help_context = 'Sales'; // Help on access denial, before the page selects its own topic.
include($path_to_root . '/includes/session.inc');

page(_($help_context = 'Sales Areas'));

include($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/sales/includes/db/areas_entity.inc');

simple_page_mode(true);

if ($Mode=='ADD_ITEM' || $Mode=='UPDATE_ITEM') {

	$input_error = 0;

	if (strlen($_POST['description']) == 0) {
		$input_error = 1;
		display_error(_('The area description cannot be empty.'));
		set_focus('description');
	}

	if ($input_error != 1) {
		if ($selected_id != -1) {
			$saved=areas_entity::modify($selected_id, array('description' => $_POST['description']));
			$note = _('Selected sales area has been updated');
		} 
		else {
			$saved=areas_entity::create(array('description' => $_POST['description']));
			$note = _('New sales area has been added');
		}
	
		if($saved!==false){display_notification($note);$Mode='RESET';}
        else display_error(_('Cannot save this area because its retained classification could not be verified.'));
	}
} 

if ($Mode == 'Delete') {

	$cancel_delete = 0;

	// PREVENT DELETES IF DEPENDENT RECORDS IN 'debtors_master'

	if (key_in_foreign_table($selected_id, 'cust_branch', 'area')) {
		$cancel_delete = 1;
		display_error(_('Cannot delete this area because customer branches have been created using this area.'));
	} 
	if ($cancel_delete == 0) {
		if(areas_entity::remove($selected_id)){display_notification(_('Selected sales area has been deleted'));$Mode='RESET';}
        else display_error(_('Cannot delete this area because retained classification history must be preserved.'));
	}
}

if ($Mode == 'RESET') {
	$selected_id = -1;
	$sav = get_post('show_inactive');
	unset($_POST);
	$_POST['show_inactive'] = $sav;
}

//-------------------------------------------------------------------------------------------------

$result = areas_entity::all_db_resource(check_value('show_inactive') ? '' : '!inactive');

start_form();
start_table(TABLESTYLE, "width='50%'");

$th = array(_('ID'), _('Area Name'), '', '');
inactive_control_column($th);

table_header($th);
$k = 0; 

while ($myrow = db_fetch($result)) {
	
	alt_table_row_color($k);
	
	label_cell($myrow['area_code']);
	label_cell($myrow['description']);
	
	inactive_control_cell($myrow['area_code'], $myrow['inactive'], 'areas', 'area_code');

	edit_button_cell('Edit'.$myrow['area_code'], _('Edit'));
	delete_button_cell('Delete'.$myrow['area_code'], _('Delete'));
	end_row();
}
	
inactive_control_row($th);
end_table();
echo '<br>';

//-------------------------------------------------------------------------------------------------

start_table(TABLESTYLE2);

if ($selected_id != -1) {
	if ($Mode == 'Edit') {
		//editing an existing area
		$myrow = areas_entity::find($selected_id);

		$_POST['description']  = $myrow['description'];
	}
	hidden('selected_id', $selected_id);
} 

text_row_ex(_('Area Name:'), 'description', 30); 

end_table(1);

submit_add_or_update_center($selected_id == -1, '', 'both');

end_form();

end_page();
