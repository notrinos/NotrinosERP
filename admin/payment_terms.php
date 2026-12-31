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
$page_security = 'SA_PAYTERMS';
$path_to_root = '..';
$help_context = 'Setup'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');

page(_($help_context = 'Payment Terms'));

include($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/admin/db/payment_terms_entity.inc');

simple_page_mode(true);

//-------------------------------------------------------------------------------------------

//	Helper to translate record content to more intuitive form
function term_days($myrow) {
	return $myrow["day_in_following_month"] != 0 ? $myrow["day_in_following_month"] : $myrow["days_before_due"];
}

function term_type($myrow) {
	if ($myrow["day_in_following_month"] != 0)
		return PTT_FOLLOWING;

	$days = $myrow["days_before_due"];

	return $days < 0 ? PTT_PRE : ($days ? PTT_DAYS : PTT_CASH);
}

//-------------------------------------------------------------------------------------------

if ($Mode=='ADD_ITEM' || $Mode=='UPDATE_ITEM') {

	$input_error = 0;

	$type = get_post('type');
	$days = get_post('DayNumber');
	if (!in_array($type, array_map('strval', [PTT_PRE, PTT_CASH, PTT_DAYS, PTT_FOLLOWING]), true)) {
		$input_error = 1;
		display_error(_('Select a payment type.'));
		set_focus('type');
	} elseif ($type == PTT_PRE || $type == PTT_CASH) {
		$days = $type == PTT_PRE ? -1 : 0;
	} elseif (!is_string($days) || !preg_match('/^[0-9]+$/D', $days)
		|| $days < 1 || $days > ($type == PTT_FOLLOWING ? 31 : 32767)) {
		$input_error = 1;
		display_error($type == PTT_FOLLOWING
			? _('Enter a whole day from 1 to 31 for the following month.')
			: _('Enter a whole number of days from 1 to 32767.'));
		set_focus('DayNumber');
	}

	if (!$input_error && (!is_string(get_post('terms')) || $_POST['terms'] === '')) {
		$input_error = 1;
		display_error( _('The Terms description must be entered.'));
		set_focus('terms');
	}

	if ($input_error != 1) {
		$from_now = ($type != PTT_FOLLOWING);
		$days = (int)$days;

		$data = array(
			'terms' => $_POST['terms'],
			'days_before_due' => $from_now ? $days : 0,
			'day_in_following_month' => $from_now ? 0 : $days
		);

		if ($selected_id != -1) {
			$saved = \Notrinos\Core\MaintenanceRevision::change('payment_terms', (int)$selected_id, false,
				fn() => payment_terms_entity::modify($selected_id, $data));
			$note = _('Selected payment terms have been updated');
		} 
		else {
			$saved = payment_terms_entity::create($data);
			$note = _('New payment terms have been added');
		}
		//run the sql from either of the above possibilites
		if ($saved)
			display_notification($note);
		$Mode = 'RESET';
	}
}

if ($Mode == 'Delete') {
	// PREVENT DELETES IF DEPENDENT RECORDS IN debtors_master
	if (key_in_foreign_table($selected_id, 'debtors_master', 'payment_terms'))
		display_error(_('Cannot delete this payment term, because customer accounts have been created referring to this term.'));
	else {
		if (key_in_foreign_table($selected_id, 'suppliers', 'payment_terms'))
			display_error(_('Cannot delete this payment term, because supplier accounts have been created referring to this term'));
		else {
			if (\Notrinos\Core\MaintenanceRevision::change('payment_terms', (int)$selected_id, true,
				fn() => payment_terms_entity::remove($selected_id)))
				display_notification(_('Selected payment terms have been deleted'));
			else
				display_error(_('Check whether a template, agreement or document still uses this payment term.'));
		}
	}
	//end if payment terms used in customer or supplier accounts
	$Mode = 'RESET';
}

\Notrinos\Core\MaintenanceRevision::changeStatuses('payment_terms');

if ($Mode == 'RESET') {
	$selected_id = -1;
	$sav = get_post('show_inactive');
	unset($_POST);
	$_POST['show_inactive'] = $sav;
}

//-------------------------------------------------------------------------------------------------

$result = payment_terms_entity::all_db_resource(check_value('show_inactive') ? '' : '!inactive');

start_form();
start_table(TABLESTYLE);
$th = array(_('Description'), _('Type'), _('Due After/Days'), '', '');
inactive_control_column($th);
table_header($th);

$k = 0; //row colour counter
while ($myrow = db_fetch($result)) {

	alt_table_row_color($k);
	$type = term_type($myrow);
	$days = term_days($myrow);
	label_cell($myrow['terms']);
	label_cell($pterm_types[$type]);
	label_cell($type == PTT_DAYS ? $days.' '._('days') : ($type == PTT_FOLLOWING ? $days : _('N/A')));
	hidden('delete_revision_'.$myrow['terms_indicator'], \Notrinos\Core\MaintenanceRevision::token('payment_terms', $myrow));
	inactive_control_cell($myrow['terms_indicator'], $myrow['inactive'], 'payment_terms', 'terms_indicator');
	edit_button_cell('Edit'.$myrow['terms_indicator'], _('Edit'));
	delete_button_cell('Delete'.$myrow['terms_indicator'], _('Delete'));
	end_row();
}

inactive_control_row($th);
end_table(1);

//-------------------------------------------------------------------------------------------------

if (list_updated('type'))
	$Ajax->activate('edits');

div_start('edits');

start_table(TABLESTYLE2);

$day_in_following_month = $days_before_due = 0;
if ($selected_id != -1) {
	if ($Mode == 'Edit') {
		//editing an existing payment terms
		$myrow = payment_terms_entity::find($selected_id);

		$_POST['terms']  = $myrow['terms'];
		$_POST['DayNumber'] = term_days($myrow);
		$_POST['type'] = term_type($myrow);
	}
	\Notrinos\Core\MaintenanceRevision::editor('payment_terms', $Mode == 'Edit' ? $myrow : null);
	hidden('selected_id', $selected_id);
}

text_row(_('Terms Description:'), 'terms', null, 40, 40);

payment_type_list_row(_('Payment type:'), 'type', null, true);

if ( in_array(get_post('type'), array(PTT_FOLLOWING, PTT_DAYS))) 
	text_row_ex(_('Days (Or Day In Following Month):'), 'DayNumber', 6, 20);
else
	hidden('DayNumber', 0);

end_table(1);
div_end();

submit_add_or_update_center($selected_id == -1, '', 'both');

end_form();
end_page();
