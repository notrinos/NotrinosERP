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
 * CRM Lead Entry - Create / Edit Lead
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_LEAD';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/crm/includes/crm_constants.inc');
include_once($path_to_root . '/crm/includes/db/crm_settings_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_leads_entity.inc');
include_once($path_to_root . '/crm/includes/db/crm_activities_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_communication_db.inc');
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');

$js = '';
if (user_use_date_picker())
    $js .= get_js_date_picker();

//--------------------------------------------------------------------------
// Determine mode: New or Edit
//--------------------------------------------------------------------------

$lead_id   = 0;
$is_new    = true;
$lead_data = null;

$raw_lead_id = isset($_GET['LeadID']) ? (int)$_GET['LeadID'] : (int)get_post('LeadID', 0);
if ($raw_lead_id > 0) {
    $lead_id = $raw_lead_id;
    $lead_data = crm_leads_entity::find_joined($lead_id);
    if (!$lead_data) {
        display_error(_('Lead not found.'));
        hyperlink_params('lead_entry.php', _('Create New Lead'), 'sel_app=crm');
        end_page();
        exit;
    }
    $is_new = false;
}

$page_title = $is_new ? _('New Lead') : sprintf(_('Edit Lead #%s'), $lead_data['lead_ref']);
page(_($help_context = 'CRM Lead Entry'), false, false, '', $js);
crm_show_forwarded_message();

//--------------------------------------------------------------------------
// Handle Save / Update
//--------------------------------------------------------------------------

// A new lead form is saved once. Sending the same form again opens the lead it created.
$lead_form = get_post('lead_form');
if (!is_string($lead_form) || !preg_match('/^f[0-9a-f]{32}$/D', $lead_form)) {
    $lead_form = 'f' . bin2hex(random_bytes(16));
}
if (isset($_POST['Save']) && $is_new && isset($_SESSION['crm_saved_lead_forms'][$lead_form])) {
    crm_forward_with_message($_SERVER['PHP_SELF'],
        'LeadID=' . $_SESSION['crm_saved_lead_forms'][$lead_form] . crm_sel_app_param(),
        _('This lead was already saved. No second lead was created.'));
    exit;
}

if (isset($_POST['Save'])) {

    // Validation
    $input_error = 0;

    if (strlen(trim($_POST['lead_name'])) < 1) {
        display_error(_('Lead name is required.'));
        set_focus('lead_name');
        $input_error = 1;
    }

    if ($_POST['email'] != '' && !preg_match('/^[^@\s]+@[^@\s]+\.[^@\s]+$/', $_POST['email'])) {
        display_error(_('Please enter a valid email address.'));
        set_focus('email');
        $input_error = 1;
    }

    $revenue = get_post('expected_revenue') === '' ? 0 : \Notrinos\Core\UserAmount::parse(get_post('expected_revenue'));
    if ($revenue === false || $revenue < 0 || $revenue >= 1000000000000 || round($revenue, 2) != $revenue) {
        display_error(_('Expected revenue must be numeric.'));
        set_focus('expected_revenue');
        $input_error = 1;
    }

    if ($input_error == 0) {
        $data = array(
            'title'            => $_POST['lead_name'],
            'company_name'     => $_POST['organization'],
            'email'            => $_POST['email'],
            'phone'            => $_POST['phone'],
            'mobile'           => $_POST['mobile'],
            'website'          => $_POST['website'],
            'address'          => $_POST['address'],
            'city'             => $_POST['city'],
            'state'            => $_POST['state'],
            'country'          => $_POST['country'],
            'postal_code'      => $_POST['postal_code'],
            'lead_source_id'   => (int)$_POST['source_id'],
            'lead_status'      => !empty($_POST['status']) ? $_POST['status'] : CRM_LEAD_NEW,
            'priority'         => (int)$_POST['priority'],
            'assigned_to'      => (int)$_POST['assigned_to'],
            'sales_team_id'    => (int)$_POST['team_id'],
            'expected_revenue' => $revenue,
            'notes'            => $_POST['notes'],
        );

        if (!$is_new && (!begin_transaction() || !crm_leads_entity::lock_revision($lead_id, get_post('edit_revision')))) {
            cancel_transaction();
            display_error(_('This record changed. Reopen it before saving your changes.'));
            $input_error = 1;
        }
    }

    if (!$input_error) {
        if ($is_new) {
            $data['lead_ref']   = crm_next_lead_ref();
            $data['created_by'] = $_SESSION['wa_current_user']->user;
            $saved_message = _('Lead has been created successfully.');
            $assign_next = !$data['assigned_to'] && \Notrinos\Crm\LeadAssignment::automatic();
            begin_transaction();
            // The choice comes first in the transaction: an earlier read would hide a lead that another user just saved.
            if ($assign_next) {
                $data['assigned_to'] = \Notrinos\Crm\LeadAssignment::nextUser($data['sales_team_id']);
                $assigned_user = $data['assigned_to'] ? \Notrinos\Crm\CrmLookups::userRealName($data['assigned_to']) : null;
                $saved_message .= ' ' . ($assigned_user ? sprintf(_('It is assigned to %s.'), $assigned_user['real_name'])
                    : _('No team member can take another lead, so it is not assigned.'));
            }
        }
        if (empty($GLOBALS['transaction_level']) || !crm_leads_entity::lock_choices(get_post('source_id'), get_post('team_id'), $lead_data)) {
            cancel_transaction();
            display_error(_('Choose a current lead source and sales team or clear the selection.'));
            $input_error = 1;
        }
    }

    if (!$input_error) {
        if ($is_new) {
            $saved = crm_leads_entity::create($data);
            $lead_id = db_insert_id();
        } else {
            $saved = crm_leads_entity::modify($lead_id, $data);
            $lead_data = crm_leads_entity::find_joined($lead_id); // reload after update
        }

        // Save tags
        if ($saved && $lead_id) {
            $tag_ids = array();
            if (!empty($_POST['tags']) && is_array($_POST['tags'])) {
                foreach ($_POST['tags'] as $tid) {
                    $tag_ids[] = (int)$tid;
                }
            }
            $saved = crm_leads_entity::update_tags($lead_id, $tag_ids);
        }

        $edit_saved = $saved && $lead_id && commit_transaction();
        if (!$edit_saved) {
            cancel_transaction();
            display_error(_('The lead could not be saved.'));
        } elseif (!$is_new) {
            display_notification(_('Lead has been updated.'));
        } else {
            $_SESSION['crm_saved_lead_forms'][$lead_form] = $lead_id;
            $_SESSION['crm_saved_lead_forms'] = array_slice($_SESSION['crm_saved_lead_forms'], -50, null, true);
            crm_forward_with_message($_SERVER['PHP_SELF'], 'LeadID=' . $lead_id . crm_sel_app_param(),
                $saved_message);
        }
    }
}

//--------------------------------------------------------------------------
// Handle Delete
//--------------------------------------------------------------------------

if (isset($_POST['Delete']) && !$is_new) {
    crm_leads_entity::delete_cascade($lead_id, false); // soft delete
    crm_forward_with_message($path_to_root . '/crm/manage/leads.php', 'sel_app=crm', _('Lead has been deleted.'));
    exit;
}

//--------------------------------------------------------------------------
// Load existing lead data into POST for form
//--------------------------------------------------------------------------

if (!$is_new && !isset($_POST['Save'])) {
    $_POST['lead_name']        = $lead_data['title'];
    $_POST['organization']     = $lead_data['company_name'];
    $_POST['email']            = $lead_data['email'];
    $_POST['phone']            = $lead_data['phone'];
    $_POST['mobile']           = $lead_data['mobile'];
    $_POST['website']          = $lead_data['website'];
    $_POST['address']          = $lead_data['address'];
    $_POST['city']             = $lead_data['city'];
    $_POST['state']            = $lead_data['state'];
    $_POST['country']          = $lead_data['country'];
    $_POST['postal_code']      = $lead_data['postal_code'];
    $_POST['source_id']        = $lead_data['lead_source_id'];
    $_POST['status']           = $lead_data['lead_status'];
    $_POST['priority']         = $lead_data['priority'];
    $_POST['assigned_to']      = $lead_data['assigned_to'];
    $_POST['team_id']          = $lead_data['sales_team_id'];
    $_POST['expected_revenue'] = number_format2($lead_data['expected_revenue'], 2);
    $_POST['notes']            = $lead_data['notes'];
}

//--------------------------------------------------------------------------
// Display Form
//--------------------------------------------------------------------------

start_form();

if ($is_new) {
    hidden('lead_form', $lead_form);
} else {
    hidden('LeadID', $lead_id);
    hidden('edit_revision', isset($_POST['Save']) && empty($edit_saved)
        ? (is_string(get_post('edit_revision')) ? htmlspecialchars(get_post('edit_revision'), ENT_QUOTES) : '') : crm_leads_entity::edit_revision($lead_data));
    // Status bar
    echo "<div style='margin-bottom:10px;'>";
    echo crm_status_badge($lead_data['lead_status'], crm_lead_statuses());
    echo " &nbsp; ";
    echo crm_priority_badge($lead_data['priority']);
    if ($lead_data['probability'] > 0) {
        echo " &nbsp; <strong>" . _('Probability') . ":</strong> " . (int)$lead_data['probability'] . '%';
    }
    $scoring = \Notrinos\Crm\LeadScoring::enabled() ? new \Notrinos\Crm\LeadScoring() : null;
    if ($scoring && ($lead_score = $scoring->score($lead_data))) {
        $factor_names = \Notrinos\Crm\LeadScoring::factorNames();
        $score_parts = array();
        foreach ($lead_score['parts'] as $factor => $part)
            $score_parts[] = $factor_names[$factor] . ' ' . $part;
        echo " &nbsp; <strong>" . _('Score') . ":</strong> " . $lead_score['score'] . ' (' . implode(', ', $score_parts) . ')';
    }
    echo "</div>";
}

// -----------------------------------------------------------------------
// Section grid: 2 columns on wide screens, 1 on narrow
// -----------------------------------------------------------------------
echo "<style>
.crm-form-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 0 24px; align-items: stretch; margin-bottom: 8px; }
@media (max-width: 900px) { .crm-form-grid { grid-template-columns: 1fr; } }
.crm-section-block { min-width: 0; display: flex; flex-direction: column; }
.crm-section-block .form-table { flex: 1; }
</style>";
echo "<div class='crm-form-grid'>";

// -- Basic Information ---------------------------------------------------
echo "<div class='crm-section-block'>";
display_heading(_('Basic Information'));
start_table(TABLESTYLE2);

text_row(_('Lead Name:'), 'lead_name', null, 60, 100);
text_row(_('Organization:'), 'organization', null, 60, 100);
text_row(_('Email:'), 'email', null, 60, 100);
text_row(_('Phone:'), 'phone', null, 30, 30);
text_row(_('Mobile:'), 'mobile', null, 30, 30);
text_row(_('Website:'), 'website', null, 60, 200);

end_table(1);
echo "</div>";

// -- Address -------------------------------------------------------------
echo "<div class='crm-section-block'>";
display_heading(_('Address'));
start_table(TABLESTYLE2);

text_row(_('Address:'), 'address', null, 60, 200);
text_row(_('City:'), 'city', null, 40, 60);
text_row(_('State/Province:'), 'state', null, 40, 60);
text_row(_('Country:'), 'country', null, 40, 60);
text_row(_('Postal Code:'), 'postal_code', null, 15, 15);

end_table(1);
echo "</div>";

// -- Classification ------------------------------------------------------
echo "<div class='crm-section-block'>";
display_heading(_('Classification'));
start_table(TABLESTYLE2);

crm_lead_source_list_row(_('Lead Source:'), 'source_id', $lead_data['lead_source_id'] ?? null);
crm_lead_status_list_row(_('Status:'), 'status', null);
crm_priority_list_row(_('Priority:'), 'priority', null);
crm_sales_team_list_row(_('Sales Team:'), 'team_id', $lead_data['sales_team_id'] ?? null, true);

// Assigned To â€“ simple user dropdown
$users_result = \Notrinos\Crm\CrmLookups::assignableUsers();
$user_options = array(0 => _('-- Unassigned --'));
while ($u = db_fetch($users_result)) {
    $user_options[$u['id']] = $u['real_name'];
}
array_selector_row(_('Assigned To:'), 'assigned_to', null, $user_options);

amount_row(_('Expected Revenue:'), 'expected_revenue', null, null, '', 2);

end_table(1);
echo "</div>";

// -- Tags ----------------------------------------------------------------
echo "<div class='crm-section-block'>";
display_heading(_('Tags'));
start_table(TABLESTYLE2);

$existing_tags = array();
if (!$is_new) {
    $et = crm_leads_entity::get_tags($lead_id);
    foreach ($et as $t) {
        $existing_tags[] = (int)$t['id'];
    }
}
crm_tag_checkboxes_row(_('Tags:'), 'tags', $existing_tags);

end_table(1);
echo "</div>";

echo "</div>"; // end .crm-form-grid

// -- Notes ---------------------------------------------------------------
display_heading(_('Notes'));
start_table(TABLESTYLE2);

textarea_row(_('Notes:'), 'notes', null, 70, 5);

end_table(1);

// -- Buttons -------------------------------------------------------------
echo "<center>";
if (!$is_new) {
    $convert_url = $path_to_root . '/crm/transactions/convert_lead.php?LeadID=' . $lead_id . crm_sel_app_param();
    echo "<a href='" . $convert_url . "' class='inputsubmit' style='display:inline-flex;align-items:center;gap:6px;padding:6px 14px;font-size:12px;border:1px solid var(--modern-color-primary);border-radius:var(--modern-radius-sm);font-weight:500;text-decoration:none;color:var(--modern-color-primary);background:transparent;margin-right:8px;'>" . _('Convert to Opportunity') . "</a>";
}
submit('Save', $is_new ? _('Create Lead') : _('Update Lead'), true, '', 'default');
if (!$is_new) {
    echo " &nbsp; ";
    submit('Delete', _('Delete Lead'), true, '', 'cancel');
}
echo "</center><br>";

//--------------------------------------------------------------------------
// Activities & Communication Log (only for existing leads)
//--------------------------------------------------------------------------

if (!$is_new) {
    // -- Recent Activities ---------------------------------------------------
    display_heading(_('Activities'));
    start_table(TABLESTYLE, "width='95%'");
    $th = array(_('Date'), _('Type'), _('Subject'), _('Status'), _('Assigned To'));
    table_header($th);

    $activities = get_crm_activities(array(
        'entity_type' => CRM_ENTITY_LEAD,
        'entity_id'   => $lead_id,
    ), 20, 0);
    $k = 0;
    while ($row = db_fetch($activities)) {
        alt_table_row_color($k);
        label_cell(sql2date(substr($row['date_scheduled'], 0, 10)));
        label_cell($row['type_name']);
        label_cell($row['summary']);
        label_cell(crm_activity_status_badge($row['status']));
        label_cell(@$row['assigned_name'] ?: '-');
        end_row();
    }
    end_table(1);

    hyperlink_params('schedule_activity.php', _('+ Schedule Activity'),
        'entity_type=' . CRM_ENTITY_LEAD . '&entity_id=' . $lead_id . crm_sel_app_param());

    echo '<br>';

    // -- Communication Log ---------------------------------------------------
    display_heading(_('Communication Log'));
    start_table(TABLESTYLE, "width='95%'");
    $th = array(_('Date'), _('Type'), _('Direction'), _('Subject'), _('From'));
    table_header($th);

    $comms = get_crm_communications(CRM_ENTITY_LEAD, $lead_id, 20, 0);
    $k = 0;
    while ($row = db_fetch($comms)) {
        alt_table_row_color($k);
        label_cell(sql2date(substr($row['date_time'], 0, 10)));
        label_cell($row['comm_type']);
        label_cell($row['direction']);
        label_cell($row['subject']);
        label_cell($row['created_by_name']);
        end_row();
    }
    end_table(1);
}

end_form();
crm_page_scripts();
end_page();

