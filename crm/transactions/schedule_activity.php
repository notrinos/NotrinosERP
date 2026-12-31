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
 * CRM Schedule Activity - Create/Edit a CRM activity
 *
 * Can be linked to a lead, opportunity, customer, or standalone.
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_ACTIVITY';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/crm/includes/crm_constants.inc');
include_once($path_to_root . '/crm/includes/db/crm_settings_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_activities_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_activities_entity.inc');
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');

$js = '';
if (user_use_date_picker())
    $js .= get_js_date_picker();

// Seed first-load defaults from the incoming context.
$entity_type = isset($_GET['entity_type']) ? $_GET['entity_type'] : '';
$entity_id   = isset($_GET['entity_id']) && is_string($_GET['entity_id']) ? $_GET['entity_id'] : 0;
$activity_id = isset($_GET['activity_id']) ? (int)$_GET['activity_id'] : (isset($_GET['selected_id']) ? (int)$_GET['selected_id'] : 0);

// The suggested next step of an activity that is done fills in a new activity.
$follow_up_of = isset($_GET['follow_up_of']) ? (int)$_GET['follow_up_of'] : 0;
$follow_up = $follow_up_of > 0 && !isset($_POST['subject']) ? get_crm_suggested_follow_up($follow_up_of) : null;
if ($follow_up) {
    $entity_type = $follow_up['entity_type'];
    $entity_id = (int)$follow_up['entity_id'];
    $_POST['follow_up_of'] = $follow_up_of;
    $_POST['activity_type_id'] = $follow_up['activity_type_id'];
    $_POST['subject'] = $follow_up['summary'];
    $_POST['due_date'] = sql2date(substr($follow_up['date_scheduled'], 0, 10));
    $_POST['due_time'] = substr($follow_up['date_scheduled'], 11, 5);
    $_POST['assigned_to'] = $follow_up['assigned_to'];
}

if (!isset($_POST['entity_type']) && $entity_type !== '')
    $_POST['entity_type'] = $entity_type;
if (!isset($_POST['entity_id']) && $entity_id > 0)
    $_POST['entity_id'] = $entity_id;
if (!isset($_POST['activity_type_id']))
    $_POST['activity_type_id'] = 0;
if (!isset($_POST['subject']))
    $_POST['subject'] = '';
if (!isset($_POST['description']))
    $_POST['description'] = '';
if (!isset($_POST['due_date']))
    $_POST['due_date'] = Today();
if (!isset($_POST['due_time']))
    $_POST['due_time'] = '09:00';
if (!isset($_POST['assigned_to']))
    $_POST['assigned_to'] = $_SESSION['wa_current_user']->user;
if (!isset($_POST['priority']))
    $_POST['priority'] = CRM_PRIORITY_MEDIUM;
if (!isset($_POST['selected_id'])) {
    if (isset($_GET['selected_id'])) {
        $_POST['selected_id'] = $_GET['selected_id'];
        $_POST['Edit' . $_GET['selected_id']] = true;
    } elseif ($activity_id > 0) {
        $_POST['selected_id'] = $activity_id;
        $_POST['Edit' . $activity_id] = true;
    }
}

page(_($help_context = 'Schedule CRM Activity'), false, false, '', $js);

simple_page_mode(false);

if ($activity_id > 0 && $Mode === '') {
    $selected_id = $activity_id;
    $Mode = 'Edit';
}

//--------------------------------------------------------------------------
// Handle Save
//--------------------------------------------------------------------------

if ($Mode == 'ADD_ITEM' || $Mode == 'UPDATE_ITEM') {
    $input_error = 0;

    if (strlen(trim($_POST['subject'])) < 1) {
        display_error(_('Subject is required.'));
        set_focus('subject');
        $input_error = 1;
    }
    if ((int)$_POST['activity_type_id'] <= 0) {
        display_error(_('Activity type is required.'));
        set_focus('activity_type_id');
        $input_error = 1;
    }
    if (!is_date($_POST['due_date'])) {
        display_error(_('Due date is required.'));
        $input_error = 1;
    }

    if (!$input_error && (!begin_transaction() || !crm_optional_link_valid(get_post('entity_type'), get_post('entity_id')))) {
        cancel_transaction();
        display_error(_('Choose an existing lead or customer, or clear both link fields.'));
        set_focus('entity_id');
        $input_error = 1;
    }

    if ($input_error == 0) {
        // Combine date + time for date_scheduled column
        $scheduled = date2sql($_POST['due_date']);
        if (!empty($_POST['due_time'])) {
            $scheduled .= ' ' . $_POST['due_time'] . ':00';
        }

        $data = array(
            'activity_type_id' => (int)$_POST['activity_type_id'],
            'entity_type'      => $_POST['entity_type'],
            'entity_id'        => (int)$_POST['entity_id'],
            'summary'          => $_POST['subject'],
            'description'      => $_POST['description'],
            'date_scheduled'   => $scheduled,
            'assigned_to'      => (int)$_POST['assigned_to'],
            'priority'         => (int)$_POST['priority'],
        );

        if ($selected_id != '') {
            $saved = crm_activities_entity::lock_revision($selected_id, get_post('activity_revision'))
                && lock_crm_activity_type($data['activity_type_id']) && crm_activities_entity::modify($selected_id, $data);
        } else {
            $data['created_by'] = $_SESSION['wa_current_user']->user;
            $data['status'] = CRM_ACTIVITY_PLANNED;
            $saved = schedule_crm_activity($data, (int)get_post('follow_up_of'));
        }
        if ($saved && commit_transaction()) {
            display_notification($selected_id != '' ? _('Activity has been updated.') : _('Activity has been scheduled.'));
            $Mode = 'RESET';
        } else {
            cancel_transaction();
            display_error(_('The activity could not be saved. Reopen the activity to check its schedule, status and follow-up.'));
        }
    }
}

//--------------------------------------------------------------------------
// Handle Complete / Cancel
//--------------------------------------------------------------------------

if (isset($_POST['Complete']) && $selected_id != '') {
    $completed = begin_transaction() && crm_activities_entity::lock_revision($selected_id, get_post('activity_revision'))
        && complete_crm_activity($selected_id) && commit_transaction();
    if (!$completed)
        cancel_transaction();
    if ($completed)
        display_notification(_('Activity marked as done.'));
    else
        display_error(_('The activity could not be completed. Check its current status.'));
    $follow_up = $completed ? get_crm_suggested_follow_up($selected_id) : null;
    if ($follow_up)
        hyperlink_params('schedule_activity.php', sprintf(_('Schedule the suggested follow-up %s for %s'), $follow_up['type_name'],
            sql2date(substr($follow_up['date_scheduled'], 0, 10))), 'follow_up_of=' . (int)$selected_id . crm_sel_app_param());
    $Mode = 'RESET';
    $Ajax->activate('_page_body');
}

if (isset($_POST['CancelActivity']) && $selected_id != '') {
    if (begin_transaction() && crm_activities_entity::lock_revision($selected_id, get_post('activity_revision'))
        && cancel_crm_activity($selected_id) && commit_transaction())
        display_notification(_('Activity cancelled.'));
    else {
        cancel_transaction();
        display_error(_('The activity could not be cancelled. Check its current status.'));
    }
    $Mode = 'RESET';
    $Ajax->activate('_page_body');
}

//--------------------------------------------------------------------------
// Start an activity plan
//--------------------------------------------------------------------------

if (isset($_POST['StartPlan'])) {
    $plan_entity_type = get_post('entity_type');
    $plan_entity_id = get_post('entity_id');
    if (!(int)get_post('plan_id')) {
        display_error(_('Choose an activity plan.'));
        set_focus('plan_id');
    } elseif (!crm_activity_entity_exists($plan_entity_type, $plan_entity_id)) {
        display_error(_('Enter the lead or customer for the plan under Linked Entity.'));
        set_focus('entity_id');
    } else {
        $planned = launch_crm_activity_plan((int)get_post('plan_id'), $plan_entity_type, $plan_entity_id,
            (int)get_post('assigned_to') ?: null, $_SESSION['wa_current_user']->user);
        if ($planned) {
            display_notification(sprintf(_('The plan has scheduled %d activities.'), count($planned)));
            $_POST['plan_id'] = '';
        } else
            display_error(_('The plan is inactive or has no steps. Nothing was scheduled.'));
    }
    $entity_type = $plan_entity_type;
    $entity_id = $plan_entity_id;
    $Ajax->activate('_page_body');
}

//--------------------------------------------------------------------------
// Handle Delete
//--------------------------------------------------------------------------

if ($Mode == 'Delete') {
    if (begin_transaction() && crm_activities_entity::lock_revision($selected_id, get_post('remove_activity_'.$selected_id))
        && crm_activities_entity::remove($selected_id) && commit_transaction())
        display_notification(_('Activity has been deleted.'));
    else {
        cancel_transaction();
        display_error(_('Check the current activity before deleting it.'));
    }
    $Mode = 'RESET';
}

//--------------------------------------------------------------------------
// Reset
//--------------------------------------------------------------------------

if ($Mode == 'RESET') {
    $selected_id = '';
    $_POST['selected_id'] = '';
    unset($_POST['follow_up_of']);
    $_POST['activity_type_id'] = 0;
    $_POST['entity_type'] = $entity_type;
    $_POST['entity_id'] = $entity_id;
    $_POST['subject'] = '';
    $_POST['description'] = '';
    $_POST['due_date'] = Today();
    $_POST['due_time'] = '09:00';
    $_POST['assigned_to'] = $_SESSION['wa_current_user']->user;
    $_POST['priority'] = CRM_PRIORITY_MEDIUM;
}

//--------------------------------------------------------------------------
// Edit mode: load data
//--------------------------------------------------------------------------

if ($selected_id != '' && $Mode == 'Edit') {
    $activity = get_crm_activity($selected_id);
    if ($activity) {
        $_POST['activity_revision'] = crm_activities_entity::edit_revision($activity);
        $_POST['activity_type_id'] = $activity['activity_type_id'];
        $_POST['entity_type']      = $activity['entity_type'];
        $_POST['entity_id']        = $activity['entity_id'];
        $_POST['subject']          = $activity['summary'];
        $_POST['description']      = $activity['description'];
        $_POST['due_date']         = sql2date(substr($activity['date_scheduled'], 0, 10));
        $_POST['due_time']         = substr($activity['date_scheduled'], 11, 5);
        $_POST['assigned_to']      = $activity['assigned_to'];
        $_POST['priority']         = $activity['priority'];
    } else {
        display_error(_('Activity not found.'));
        $selected_id = '';
        $_POST['selected_id'] = '';
        $Mode = 'RESET';
    }
}

//--------------------------------------------------------------------------
// Display Form
//--------------------------------------------------------------------------

start_form();

display_heading(_('Activity Details'));
start_outer_table();

table_section(1);
crm_activity_type_list_row(_('Activity Type:'), 'activity_type_id', null);

text_row(_('Subject:'), 'subject', null, 60, 200);
textarea_row(_('Description:'), 'description', null, 60, 3);

table_section(2);
date_row(_('Due Date:'), 'due_date');

$due_time = get_post('due_time', '09:00');
label_row(null, _('Due Time:')." <input type='time' name='due_time' value='" . htmlspecialchars($due_time) . "'>");

crm_priority_list_row(_('Priority:'), 'priority', null);

// Assigned To
$users_result = \Notrinos\Crm\CrmLookups::assignableUsers();
$user_options = array(0 => _('-- Unassigned --'));
while ($u = db_fetch($users_result)) {
    $user_options[$u['id']] = $u['real_name'];
}
array_selector_row(_('Assigned To:'), 'assigned_to', null, $user_options);

end_outer_table(1);

// -- Linked Entity -------------------------------------------------------
display_heading(_('Linked Entity'));
start_outer_table();

$entity_types = array(
    ''              => _('-- None --'),
    CRM_ENTITY_LEAD     => _('Lead'),
    CRM_ENTITY_CUSTOMER => _('Customer'),
);
table_section(1);
array_selector_row(_('Entity Type:'), 'entity_type', null, $entity_types);
table_section(2);
text_row(_('Entity ID:'), 'entity_id', null, 10, 10);

end_outer_table(1);

// -- Buttons -------------------------------------------------------------
if (get_post('follow_up_of'))
    hidden('follow_up_of', (int)get_post('follow_up_of'));
if ($selected_id != '')
    hidden('selected_id', $selected_id); // Also after a refusal, so that the correction changes the same record.
hidden('activity_revision', is_string(get_post('activity_revision')) ? htmlspecialchars(get_post('activity_revision'), ENT_QUOTES) : '');
submit_add_or_update_center($selected_id == '', '', 'both');
br();

// -- Activity plan ---------------------------------------------------------
$plan_options = array('' => _('-- Select Plan --'));
$plans = get_crm_startable_activity_plans();
while ($plan = db_fetch($plans))
    $plan_options[$plan['id']] = sprintf(_('%s (%d steps)'), $plan['plan_name'], $plan['steps']);
if ($selected_id == '' && count($plan_options) > 1) {
    display_heading(_('Start an Activity Plan'));
    start_table(TABLESTYLE2);
    array_selector_row(_('Activity Plan:'), 'plan_id', null, $plan_options);
    end_table();
    display_note(_('Schedules every step of the plan for the linked lead or customer, counted from today. Steps without a fixed user go to Assigned To.'), 0, 1);
    submit_center('StartPlan', _('Start Plan'), true, '', true);
    br();
}

if ($selected_id != '') {
    echo "<center>";
    submit('Complete', _('Mark Done'), true, '', 'default');
    echo " &nbsp; ";
    submit('CancelActivity', _('Cancel Activity'), true, '', 'cancel');
    echo "</center><br>";
}

//--------------------------------------------------------------------------
// Activity List (filtered by entity if coming from lead/customer page)
//--------------------------------------------------------------------------

display_heading(_('Recent Activities'));

$filters = array();
if ($entity_type && $entity_id) {
    $filters['entity_type'] = $entity_type;
    $filters['entity_id']   = $entity_id;
}

start_table(TABLESTYLE, "width='95%'");
$th = array(_('ID'), _('Type'), _('Subject'), _('Due Date'), _('Priority'), _('Status'), _('Assigned To'), '', '');
table_header($th);

$result = get_crm_activities($filters, 50, 0);
$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['id']);
    label_cell($row['type_name']);
    label_cell($row['summary']);
    label_cell(sql2date(substr($row['date_scheduled'], 0, 10)));
    label_cell(crm_priority_badge($row['priority']));
    label_cell(crm_activity_status_badge($row['status']));
    label_cell(@$row['assigned_name'] ?: '-');

    if ($row['status'] == CRM_ACTIVITY_PLANNED) {
        edit_button_cell('Edit' . $row['id'], _('Edit'));
        hidden('remove_activity_'.$row['id'], crm_activities_entity::edit_revision($row));
        delete_button_cell('Delete' . $row['id'], _('Delete'));
    } else {
        label_cell('');
        label_cell('');
    }
    end_row();
}
end_table(1);

end_form();
crm_page_scripts(true);
end_page();

