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
$page_security = 'SA_ASSETCLASS';
$path_to_root = '..';
$help_context = 'Fixed Assets'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');

include_once($path_to_root.'/includes/ui.inc');

include_once($path_to_root.'/fixed_assets/includes/fixed_assets_db.inc');
include_once($path_to_root.'/fixed_assets/includes/db/stock_fa_class_entity.inc');

page(_($help_context = 'Fixed asset classes'));

simple_page_mode(true);

if ($Mode=='ADD_ITEM' || $Mode=='UPDATE_ITEM') {
	
	$input_error = 0;

	if($Mode=='ADD_ITEM' && stock_fa_class_entity::find($_POST['fa_class_id'])) {
		$input_error = 1;
		display_error(_('Duplicate Class ID found.'));
		set_focus('fa_class_id');
	}
	if (!is_string(get_post('depreciation_rate')) || trim(get_post('depreciation_rate')) === '' || !check_num('depreciation_rate', 0, 100)) {
		$input_error = 1;
		display_error(_('The depreciation rate must be a number from 0 to 100%.'));
		set_focus('depreciation_rate');
	}

	if ($input_error != 1) {
		if ($selected_id != -1) {
			stock_fa_class_entity::modify($selected_id, array(
				'parent_id' => $_POST['parent_id'],
				'description' => $_POST['description'],
				'long_description' => $_POST['long_description'],
				'depreciation_rate' => input_num('depreciation_rate')
			));
			display_notification(_('Selected fixed asset class has been updated'));
		} 
		else {
			stock_fa_class_entity::create(array(
				'fa_class_id' => $_POST['fa_class_id'],
				'parent_id' => $_POST['parent_id'],
				'description' => $_POST['description'],
				'long_description' => $_POST['long_description'],
				'depreciation_rate' => input_num('depreciation_rate')
			));
			display_notification(_('New fixed asset class has been added'));
		}

		$Mode = 'RESET';
	}
} 

function can_delete($selected_id) {
	if (key_in_foreign_table($selected_id, 'stock_master', 'fa_class_id')) {
		display_error(_('Cannot delete this class because it is used by some fixed asset items.'));
		return false;
	}
	return true;
}

//----------------------------------------------------------------------------------

if ($Mode == 'Delete') {

	if (can_delete($selected_id)) {
		stock_fa_class_entity::remove($selected_id);
		display_notification(_('Selected fixed asset class has been deleted'));
	}
	$Mode = 'RESET';
}

if ($Mode == 'RESET') {
	$selected_id = -1;
	unset($_POST);
}

$rows = stock_fa_class_entity::all();

start_form();
start_table(TABLESTYLE);
$th = array(_('Fixed asset class'), _('Description'), _('Basic Depreciation Rate'), '', '');
inactive_control_column($th);
table_header($th);
$k = 0;
foreach ($rows as $myrow) {
	alt_table_row_color($k);
	
	label_cell($myrow['fa_class_id']);
	label_cell($myrow['description']);
	label_cell($myrow['depreciation_rate'].'%');
	inactive_control_cell($myrow['fa_class_id'], $myrow['inactive'], 'stock_fa_classes', 'fa_class_id');
	edit_button_cell('Edit'.$myrow['fa_class_id'], _('Edit'));
	delete_button_cell('Delete'.$myrow['fa_class_id'], _('Delete'));
	end_row();
}
inactive_control_row($th);
end_table(1);

echo '<br>';

start_form(true);
div_start('par_tbl');
start_table(TABLESTYLE2);

if ($selected_id != -1) {
	if ($Mode == 'Edit') {
		$myrow = stock_fa_class_entity::find($selected_id);

		$_POST['fa_class_id'] = $myrow['fa_class_id'];
		$_POST['parent_id'] = $myrow['parent_id'];
		$_POST['description']  = $myrow['description'];
		$_POST['long_description']  = $myrow['long_description'];
		$_POST['depreciation_rate'] = percent_format($myrow['depreciation_rate']);
	}
	hidden('selected_id', $selected_id);
	hidden('fa_class_id');
	hidden('parent_id');
	label_row(_('Parent class:'), $_POST['parent_id']);
	label_row(_('Fixed asset class:'), $_POST['fa_class_id']);
} 
else {
	text_row(_('Parent class:'), 'parent_id', null, 3, 3);
	text_row(_('Fixed asset class:'), 'fa_class_id', null, 3, 3);
}

text_row(_('Description:'), 'description', null, 42, 200);
textarea_row(_('Long description:'), 'long_description', null, 42, 3);
small_amount_row(_('Basic Depreciation Rate').':', 'depreciation_rate', null, null, '%', user_percent_dec());

end_table(1);
div_end();

submit_add_or_update_center($selected_id == -1, '', 'both');

end_form();

end_page();
