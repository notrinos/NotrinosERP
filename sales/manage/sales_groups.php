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
$page_security = 'SA_SALESGROUP';
$path_to_root = '../..';
$help_context = 'Sales'; // Help on access denial, before the page selects its own topic.
include($path_to_root . '/includes/session.inc');

page(_($help_context = 'Sales Groups'));

include($path_to_root . '/includes/ui.inc');

simple_page_mode(true);

if ($Mode=='ADD_ITEM' || $Mode=='UPDATE_ITEM')  {

	$input_error = 0;

	if (strlen($_POST['description']) == 0) {
		$input_error = 1;
		display_error(_('The sales group description cannot be empty.'));
		set_focus('description');
	}

	if ($input_error != 1) {
		if ($selected_id != -1) {
			sales_group_entity::modify($selected_id, array('description' => $_POST['description']));
			$note = _('Selected sales group has been updated');
		} 
		else {
			sales_group_entity::create(array('description' => $_POST['description']));
			$note = _('New sales group has been added');
		}
	
		display_notification($note);    	
		$Mode = 'RESET';
	}
} 

if ($Mode == 'Delete') {

	$cancel_delete = 0;

	// PREVENT DELETES IF DEPENDENT RECORDS IN 'debtors_master'

	if (key_in_foreign_table($selected_id, 'cust_branch', 'group_no')) {
		$cancel_delete = 1;
		display_error(_('Cannot delete this group because customers have been created using this group.'));
	} 
	if ($cancel_delete == 0) {
		sales_group_entity::remove($selected_id);
		display_notification(_('Selected sales group has been deleted'));
	} //end if Delete group
	$Mode = 'RESET';
} 

if ($Mode == 'RESET') {
	$selected_id = -1;
	$sav = get_post('show_inactive');
	unset($_POST);
	if ($sav) $_POST['show_inactive'] = 1;
}

//-------------------------------------------------------------------------------------------------

$result = sales_group_entity::all_db_resource(check_value('show_inactive') ? '' : '!inactive', 'description');

start_form();
start_table(TABLESTYLE, "width='30%'");
$th = array(_('ID'), _('Group Name'), '', '');
inactive_control_column($th);

table_header($th);
$k = 0; 

while ($myrow = db_fetch($result)) {
	
	alt_table_row_color($k);
		
	label_cell($myrow['id'], "nowrap align='right'");
	label_cell($myrow['description']);
	inactive_control_cell($myrow['id'], $myrow['inactive'], 'groups', 'id');
	edit_button_cell('Edit'.$myrow['id'], _('Edit'));
	delete_button_cell('Delete'.$myrow['id'], _('Delete'));
	end_row();
}

inactive_control_row($th);
end_table(1);

//-------------------------------------------------------------------------------------------------

start_table(TABLESTYLE2);

if ($selected_id != -1) {
	if ($Mode == 'Edit') {
		//editing an existing group
		$myrow = sales_group_entity::find($selected_id);
		$_POST['description']  = $myrow['description'];
	}
	hidden('selected_id', $selected_id);
	label_row(_('ID'), $myrow['id']);
} 

text_row_ex(_('Group Name:'), 'description', 30); 

end_table(1);

submit_add_or_update_center($selected_id == -1, '', 'both');

end_form();

end_page();
