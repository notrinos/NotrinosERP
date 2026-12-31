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
 * CRM Activity Plans Management
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_SETTINGS';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');

include_crm_files();

page(_($help_context = 'CRM Activity Plans'));

simple_page_mode(false);

/**
 * Units of the time between the start of a plan and a step.
 *
 * @return array
 */
function crm_plan_interval_units()
{
    return array('days' => _('days'), 'weeks' => _('weeks'), 'months' => _('months'));
}

if ($Mode == 'ADD_ITEM' || $Mode == 'UPDATE_ITEM') {
    if (empty(trim($_POST['plan_name']))) {
        display_error(_('Plan name cannot be empty.'));
        set_focus('plan_name');
    } else {
        if ($selected_id != '') {
            update_crm_activity_plan($selected_id, $_POST['plan_name'],
                $_POST['description'], check_value('active'));
            display_notification(_('Activity plan has been updated.'));
        } else {
            add_crm_activity_plan($_POST['plan_name'], $_POST['description']);
            display_notification(_('New activity plan has been added.'));
        }
        $Mode = 'RESET';
    }
}

if ($Mode == 'Delete') {
    if (key_in_foreign_table($selected_id, 'crm_activity_plan_lines', 'plan_id')) {
        display_error(_('Cannot delete this plan — it has plan line(s). Remove them first.'));
    } else {
        delete_crm_activity_plan($selected_id);
        display_notification(_('Activity plan has been deleted.'));
    }
    $Mode = 'RESET';
}

// Steps of the plan that is open.
$plan_id = (int)get_post('plan_id');
if ($plan_id && isset($_POST['AddStep'])) {
    $units = crm_plan_interval_units();
    if ((int)get_post('step_type') <= 0) {
        display_error(_('Activity type is required.'));
        set_focus('step_type');
    } elseif (($interval = \Notrinos\Core\UserAmount::whole(get_post('step_interval'))) === false || $interval > 999 || !isset($units[get_post('step_unit')])) {
        display_error(_('Enter a whole number from 0 to 999.'));
        set_focus('step_interval');
    } else {
        $step_user = (int)get_post('step_user');
        $added = append_crm_activity_plan_line($plan_id, array(
            'activity_type_id' => (int)get_post('step_type'),
            'summary' => trim(get_post('step_summary')),
            'assignment' => $step_user ? 'default_user' : 'ask_at_launch',
            'assigned_to' => $step_user,
            'interval_value' => $interval,
            'interval_unit' => get_post('step_unit'),
        ));
        if ($added) {
            display_notification(_('The step has been added.'));
            unset($_POST['step_type'], $_POST['step_summary'], $_POST['step_user'], $_POST['step_interval'], $_POST['step_unit']);
        } else {
            display_error(_('Choose an available activity type.'));
        }
    }
    $selected_id = $plan_id;
    $Ajax->activate('_page_body');
}
$step_id = find_submit('RemoveStep');
if ($plan_id && $step_id > 0) {
    delete_crm_activity_plan_line($plan_id, $step_id);
    display_notification(_('The step has been removed.'));
    $selected_id = $plan_id;
    $Ajax->activate('_page_body');
}

if ($Mode == 'RESET') {
    $selected_id = '';
    $_POST['plan_name'] = '';
    $_POST['description'] = '';
}

//--------------------------------------------------------------------------

start_form();

start_table(TABLESTYLE, "width='70%'");

$th = array(_('ID'), _('Plan Name'), _('Description'), _('Active'), '', '');
table_header($th);

$result = get_crm_activity_plans(true);
$k = 0;
while ($myrow = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($myrow['id']);
    label_cell($myrow['plan_name']);
    label_cell($myrow['description'] ?: '-');
    label_cell($myrow['active'] ? _('Yes') : _('No'));
    edit_button_cell('Edit' . $myrow['id'], _('Edit'));
    delete_button_cell('Delete' . $myrow['id'], _('Delete'));
    end_row();
}
end_table(1);

start_table(TABLESTYLE2);

if ($selected_id != '') {
    if ($Mode == 'Edit') {
        $myrow = get_crm_activity_plan($selected_id);
        $_POST['plan_name'] = $myrow['plan_name'];
        $_POST['description'] = $myrow['description'];
        $_POST['active'] = $myrow['active'];
    }
    hidden('selected_id', $selected_id);
}

text_row_ex(_('Plan Name:'), 'plan_name', 40, 100);
text_row_ex(_('Description:'), 'description', 60, 255);

if ($selected_id != '') {
    check_row(_('Active:'), 'active', null);
}

end_table(1);

submit_add_or_update_center($selected_id == '', '', 'both');

if ($selected_id != '') {
    $plan = get_crm_activity_plan($selected_id);
    $units = crm_plan_interval_units();
    $users = array(0 => _('The user chosen at the start'));
    $users_result = \Notrinos\Crm\CrmLookups::assignableUsers();
    while ($user = db_fetch($users_result))
        $users[$user['id']] = $user['real_name'];

    hidden('plan_id', $selected_id);
    display_heading(_('Steps of the Plan'));
    start_table(TABLESTYLE, "width='70%'");
    table_header(array(_('Activity Type'), _('Subject'), _('Days or weeks after the start'), _('Assigned To'), ''));
    $k = 0;
    foreach ($plan['lines'] as $line) {
        alt_table_row_color($k);
        label_cell($line['type_name']);
        label_cell($line['summary'] ?: '-');
        label_cell((int)$line['interval_value'] . ' ' . (isset($units[$line['interval_unit']]) ? $units[$line['interval_unit']] : $line['interval_unit']));
        label_cell($line['assignment'] === 'default_user' && isset($users[$line['assigned_to']]) ? $users[$line['assigned_to']] : $users[0]);
        delete_button_cell('RemoveStep' . $line['id'], _('Delete'), _('Remove this step'));
        end_row();
    }
    end_table(1);

    start_table(TABLESTYLE2);
    crm_activity_type_list_row(_('Activity Type:'), 'step_type', null);
    text_row_ex(_('Subject:'), 'step_summary', 50, 255);
    text_row_ex(_('Interval after the start:'), 'step_interval', 5, 3, null, get_post('step_interval', '0'));
    array_selector_row(_('Unit:'), 'step_unit', null, $units);
    array_selector_row(_('Assigned To:'), 'step_user', null, $users);
    end_table(1);
    submit_center('AddStep', _('Add Step'), true, '', true);
    display_note(_('Start the plan on a lead, opportunity or customer with Schedule Activity.'), 1);
}

end_form();
end_page();

