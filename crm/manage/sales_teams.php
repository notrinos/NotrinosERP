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
 * CRM Sales Teams Management
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_TEAM';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/crm/includes/crm_constants.inc');
include_once($path_to_root . '/crm/includes/db/crm_settings_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_sales_teams_entity.inc');
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');

page(_($help_context = 'CRM Sales Teams'));

simple_page_mode(false);

//--------------------------------------------------------------------------
// Handle Add/Update team
//--------------------------------------------------------------------------
if ($Mode == 'ADD_ITEM' || $Mode == 'UPDATE_ITEM') {
    $target = get_post('invoicing_target') === '' ? 0 : \Notrinos\Core\UserAmount::parse(get_post('invoicing_target'));
    if (empty(trim($_POST['name']))) {
        display_error(_('Team name cannot be empty.'));
        set_focus('name');
    } elseif ($target === false || abs($target) >= 1000000000000 || round($target, 2) != $target) {
        display_error(_('Enter a valid target with up to two decimal places.'));
        set_focus('invoicing_target');
    } else {
        $data = array(
            'name' => $_POST['name'],
            'team_leader_id' => !empty($_POST['team_leader_id']) ? $_POST['team_leader_id'] : null,
            'email_alias' => $_POST['email_alias'],
            'invoicing_target' => $target,
            'use_leads' => check_value('use_leads')
        );
        $saved = $selected_id != ''
            ? crm_sales_teams_entity::modify($selected_id, $data + array('active' => check_value('active')))
            : crm_sales_teams_entity::create($data);
        if ($saved) {
            display_notification($selected_id != '' ? _('Sales team has been updated.') : _('New sales team has been added.'));
            $Mode = 'RESET';
        } else {
            display_error(_('The sales team could not be saved.'));
        }
    }
}

if ($Mode == 'Delete') {
    // Check if team is assigned to any leads
    if (\Notrinos\Crm\CrmLookups::countLeadsInTeam($selected_id) > 0) {
        display_error(_('This team has assigned leads and cannot be deleted.'));
    } else {
        crm_sales_teams_entity::remove($selected_id);
        display_notification(_('Sales team has been deleted.'));
    }
    $Mode = 'RESET';
}

//--------------------------------------------------------------------------
// Handle Add/Remove team member
//--------------------------------------------------------------------------
if (isset($_POST['AddMember']) && !empty($_POST['new_member_id']) && !empty($_POST['editing_team_id'])) {
    $limit = \Notrinos\Core\UserAmount::whole(get_post('member_max_leads'), -2147483648);
    if ($limit === false) {
        display_error(_('Enter a whole number for the maximum leads.'));
        set_focus('member_max_leads');
    } else {
        crm_sales_teams_entity::add_member($_POST['editing_team_id'], $_POST['new_member_id'],
            $limit, check_value('member_skip_auto_assign'));
        unset($_POST['new_member_id'], $_POST['member_max_leads'], $_POST['member_skip_auto_assign']);
        display_notification(_('Team member saved.'));
    }
}

foreach ($_POST as $key => $val) {
    if (strpos($key, 'RemoveMember_') === 0 && !empty($_POST['editing_team_id'])) {
        $remove_uid = (int)substr($key, 13);
        if ($remove_uid > 0) {
            crm_sales_teams_entity::remove_member($_POST['editing_team_id'], $remove_uid);
            display_notification(_('Team member removed.'));
        }
        break;
    }
}

if ($Mode == 'RESET') {
    $selected_id = '';
    $_POST['name'] = '';
    $_POST['team_leader_id'] = '';
    $_POST['email_alias'] = '';
    $_POST['invoicing_target'] = '0';
    $_POST['use_leads'] = 1;
    unset($_POST['editing_team_id']);
}

//--------------------------------------------------------------------------
// Team listing
//--------------------------------------------------------------------------

start_form();

start_table(TABLESTYLE, "width='80%'");

$th = array(_('ID'), _('Team Name'), _('Leader'), _('Members'), _('Invoicing Target'), _('Active'), _('Edit'), _('Member'), _('Delete'));
table_header($th);

$result = crm_sales_teams_entity::all_with_counts();
$k = 0;
while ($myrow = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($myrow['id']);
    label_cell($myrow['name']);
    label_cell($myrow['leader_name'] ?: '-');
    label_cell($myrow['member_count'], "align='center'");
    amount_cell($myrow['invoicing_target']);
    label_cell($myrow['active'] ? _('Yes') : _('No'));
    edit_button_cell('Edit' . $myrow['id'], _('Edit'));
    button_cell('Members' . $myrow['id'], _('Members'), '', ICON_GL);
    delete_button_cell('Delete' . $myrow['id'], _('Delete'));
    end_row();
}
end_table(1);

//--------------------------------------------------------------------------
// Team edit form
//--------------------------------------------------------------------------

start_table(TABLESTYLE2);

if ($selected_id != '') {
    if ($Mode == 'Edit') {
        $myrow = crm_sales_teams_entity::find($selected_id);
        $_POST['name'] = $myrow['name'];
        $_POST['team_leader_id'] = $myrow['team_leader_id'];
        $_POST['email_alias'] = $myrow['email_alias'];
        $_POST['invoicing_target'] = number_format2($myrow['invoicing_target'], 2);
        $_POST['use_leads'] = $myrow['use_leads'];
        $_POST['active'] = $myrow['active'];
    }
    hidden('selected_id', $selected_id);
}

text_row_ex(_('Team Name:'), 'name', 40, 100);

// User selector for team leader
crm_team_leader_list_row(_('Team Leader:'), 'team_leader_id');

text_row_ex(_('Email Alias:'), 'email_alias', 40, 100);
amount_row(_('Invoicing Target:'), 'invoicing_target', null, null, '', 2);
check_row(_('Use Leads:'), 'use_leads', null);

if ($selected_id != '') {
    check_row(_('Active:'), 'active', null);
}

end_table(1);

submit_add_or_update_center($selected_id == '', _('Add New Team'), 'both');

//--------------------------------------------------------------------------
// Team members section (shown when "Members" button clicked)
//--------------------------------------------------------------------------

// Detect Members button click
foreach ($_POST as $key => $val) {
    if (strpos($key, 'Members') === 0) {
        $_POST['editing_team_id'] = substr($key, 7);
        $Ajax->activate('_page_body');
        break;
    }
}

if (!empty($_POST['editing_team_id'])) {
    $team_id = $_POST['editing_team_id'];
    $team = crm_sales_teams_entity::find($team_id);

    echo "<br>";
    display_heading(sprintf(_('Members of Team: %s'), $team['name']));

    hidden('editing_team_id', $team_id);

    start_table(TABLESTYLE, "width='60%'");
    $th = array(_('User'), _('Max Leads/30d'), _('Skip Auto-Assign'), '');
    table_header($th);

    $members = crm_sales_teams_entity::get_members($team_id);
    $k = 0;
    while ($member = db_fetch($members)) {
        alt_table_row_color($k);
        label_cell($member['real_name']);
        label_cell($member['max_leads_30days'], "align='center'");
        label_cell($member['skip_auto_assign'] ? _('Yes') : _('No'), "align='center'");
        echo "<td>";
        submit('RemoveMember_' . $member['user_id'], _('Remove'), true, '', 'default');
        echo "</td>";
        end_row();
    }
    end_table(1);

    // Add member form
    start_table(TABLESTYLE2);
    crm_active_user_list_row(_('Add User:'), 'new_member_id', _('-- Select User --'));
    text_row_ex(_('Max Leads (30 days):'), 'member_max_leads', 10, 10, null, '30');
    check_row(_('Skip Auto-Assign:'), 'member_skip_auto_assign', null);
    end_table(1);
    display_note(_('Add a user again to change the limit or the automatic assignment.'), 0, 1);
    submit_center('AddMember', _('Add Member'), true, '', 'default');
}

end_form();
end_page();

