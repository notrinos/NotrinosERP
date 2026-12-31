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
 * CRM Bulk Operations on Leads/Opportunities
 *
 * Supports: bulk assign, bulk tag, bulk status change, bulk delete
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_LEAD';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/admin/db/tags_db.inc');
include_once($path_to_root . '/crm/includes/crm_constants.inc');
include_once($path_to_root . '/crm/includes/db/crm_settings_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_leads_entity.inc');
include_once($path_to_root . '/crm/includes/db/crm_leads_db.inc');
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');

page(_($help_context = 'CRM Bulk Operations'));

//--------------------------------------------------------------------------
// Handle Bulk Actions
//--------------------------------------------------------------------------

if (isset($_POST['ApplyBulk'])) {
    $action = get_post('bulk_action');
    $ids = array();
    foreach ($_POST as $key => $val) {
        if (preg_match('/^sel_([0-9]+)$/D', $key, $match) && $val)
            $ids[] = filter_var($match[1], FILTER_VALIDATE_INT, array('options' => array('min_range' => 1)));
    }
    $bulk_messages = array(
        'assign' => _('%d lead(s) assigned.'),
        'status' => _('%d lead(s) status updated.'),
        'tag' => _('Tag applied to %d lead(s).'),
        'delete' => _('%d lead(s) deleted.')
    );
    $assign_to = get_post('bulk_assign_to');
    $tag_id = get_post('bulk_tag_id');
    $status = get_post('bulk_status');
    if (!$ids) {
        display_error(_('No leads selected.'));
    } elseif (!is_string($action) || !isset($bulk_messages[$action])) {
        display_error(_('Please select an action.'));
    } else {
        sort($ids, SORT_NUMERIC);
        $saved = begin_transaction() && crm_lock_bulk_selection($ids, $action, $assign_to, $tag_id, $status);
        foreach ($ids as $id) {
            if (!$saved)
                break;
            if ($action === 'assign')
                $saved = assign_crm_lead($id, $assign_to);
            elseif ($action === 'status')
                $saved = set_crm_lead_status($id, $status);
            elseif ($action === 'tag') {
                $record_id = CRM_ENTITY_LEAD . ':' . (int)$id;
                $saved = add_crm_record_tag($record_id, $tag_id);
            } else
                $saved = crm_leads_entity::delete_cascade($id, false);
        }
        if ($saved && commit_transaction())
            display_notification(sprintf($bulk_messages[$action], count($ids)));
        else {
            cancel_transaction();
            display_error(_('Check the selected leads and action details. No changes were saved.'));
        }
    }
}

//--------------------------------------------------------------------------
// Filters
//--------------------------------------------------------------------------

start_form();

start_table(TABLESTYLE_NOBORDER);
start_row();

crm_lead_status_list_cells(null, 'filter_status', null, true);
crm_lead_source_list_cells(null, 'filter_source', null, true, _('All Sources'));
crm_sales_team_list_cells(null, 'filter_team', null, true, _('All Teams'));

$show_opps = array(0 => _('Leads Only'), 1 => _('Opportunities Only'), 2 => _('All'));
crm_filter_array_list_cells(null, 'filter_type', $show_opps, null, true, _('All'), 2);

submit_cells('RefreshList', _('Apply Filter'), '', _('Apply filter'), 'default');

end_row();
end_table(1);

//--------------------------------------------------------------------------
// Bulk Action Bar
//--------------------------------------------------------------------------

display_heading(_('Bulk Action'));
start_table(TABLESTYLE_NOBORDER);
start_row();

$actions = array(
    ''       => _('-- Select Action --'),
    'assign' => _('Assign To'),
    'status' => _('Change Status'),
    'tag'    => _('Apply Tag'),
    'delete' => _('Delete (soft)'),
);
crm_filter_array_list_cells(_('Action'), 'bulk_action', $actions, get_post('bulk_action', ''));

// Assign To
crm_assignee_list_cells(_('Assign To'), 'bulk_assign_to', get_post('bulk_assign_to', 0), false, _('-- User --'));

// Status
crm_filter_array_list_cells(_('Status'), 'bulk_status', crm_lead_statuses(), get_post('bulk_status', ''),
    false, _('-- Status --'), '');

// Tag
$tag_items = array();
$tags_result = get_tags(TAG_CRM);
while ($t = db_fetch($tags_result)) {
    $tag_items[(int)$t['id']] = $t['name'];
}
crm_filter_array_list_cells(_('Tag'), 'bulk_tag_id', $tag_items, get_post('bulk_tag_id', 0),
    false, _('-- Tag --'), 0);

submit_cells('ApplyBulk', _('Apply'), '', '', 'default');

end_row();
end_table(1);

//--------------------------------------------------------------------------
// Lead List with Checkboxes
//--------------------------------------------------------------------------

$filters = array();
$f_status = get_post('filter_status', '');
$f_source = get_post('filter_source', '');
$f_team   = get_post('filter_team', '');
$f_type   = (int)get_post('filter_type', 0);

if ($f_status !== '' && $f_status != -1) $filters['lead_status'] = $f_status;
if ($f_source !== '' && $f_source != 0)  $filters['lead_source_id'] = (int)$f_source;
if ($f_team !== '' && $f_team != 0)      $filters['sales_team_id'] = (int)$f_team;
if ($f_type == 0) $filters['is_opportunity'] = 0;
elseif ($f_type == 1) $filters['is_opportunity'] = 1;

start_table(TABLESTYLE, "width='100%'");
$th = array('', _('Ref'), _('Name'), _('Organization'), _('Source'), _('Status'), _('Priority'), _('Assigned To'));
table_header($th);

$result = crm_leads_entity::get_all_joined($filters, 200, 0);
$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    check_cells(null, 'sel_' . $row['id'], false);
    label_cell($row['lead_ref']);
    label_cell($row['title']);
    label_cell($row['company_name']);
    label_cell($row['source_name']);
    label_cell(crm_status_badge($row['lead_status'], crm_lead_statuses()));
    label_cell(crm_priority_badge($row['priority']));
    label_cell(@$row['assigned_name'] ?: '-');
    end_row();
}
end_table(1);

end_form();
crm_page_scripts();
end_page();

