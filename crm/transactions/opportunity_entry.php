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
 * CRM Opportunity Entry - Create / Edit Opportunity
 *
 * Opportunities are leads promoted via convert_lead.php or created directly.
 * They track the sales pipeline with stages, probabilities and expected close dates.
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_OPPORTUNITY';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/crm/includes/crm_constants.inc');
include_once($path_to_root . '/crm/includes/db/crm_settings_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_leads_entity.inc');
include_once($path_to_root . '/crm/includes/db/crm_activities_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_communication_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_conversion_classification_db.inc');
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');

$js = '';
if (user_use_date_picker())
    $js .= get_js_date_picker();

//--------------------------------------------------------------------------
// Determine mode
//--------------------------------------------------------------------------

$lead_id = 0;
$is_new  = true;
$opp     = null;

$raw_lead_id = isset($_GET['LeadID']) ? (int)$_GET['LeadID'] : (int)get_post('LeadID', 0);
if ($raw_lead_id > 0) {
    $lead_id = $raw_lead_id;
    $opp = crm_leads_entity::find_joined($lead_id);
    if (!$opp || !$opp['is_opportunity']) {
        display_error(_('Opportunity not found.'));
        hyperlink_params($path_to_root . '/crm/manage/opportunities.php', _('Back to Opportunities'), 'sel_app=crm');
        end_page();
        exit;
    }
    $is_new = false;
}

$page_title = $is_new ? _('New Opportunity') : sprintf(_('Edit Opportunity #%s'), $opp['lead_ref']);
page(_($help_context = 'CRM Opportunity Entry'), false, false, '', $js);
crm_show_forwarded_message();

//--------------------------------------------------------------------------
// Handle Won / Lost actions
//--------------------------------------------------------------------------

if (isset($_POST['MarkWon']) && !$is_new) {
    $customer_id = (int)$_POST['won_customer_id'];
    if ($customer_id <= 0) {
        display_error(_('Please select a customer for the won opportunity.'));
    } else {
        // DIM-CRM-001: the won customer is an explicit CRM link; a customer established by the lead
        // conversion cannot be replaced and no category is copied from the customer.
        $current_links = crm_opportunity_attribution_current($lead_id);
        begin_transaction();
        try {
            $links = crm_opportunity_validate_links($lead_id, $customer_id, $current_links['customer_id'] == $customer_id ? $current_links['agreement_id'] : 0);
            crm_leads_entity::mark_won($lead_id, $customer_id);
            crm_opportunity_record_attribution($lead_id, 'opportunity_won', $links['customer_id'], $links['agreement_id'],
                $opp['lead_source_id'], $opp['sales_team_id']);
            commit_transaction();
            display_notification(_('Opportunity marked as WON!'));
        } catch (DimensionFinancialReferenceWriteException $exception) {
            cancel_transaction();
            display_error($exception->getMessage());
        }
        $opp = crm_leads_entity::find_joined($lead_id);
    }
}

if (isset($_POST['MarkLost']) && !$is_new) {
    $reason_id = (int)$_POST['lost_reason_id'];
    begin_transaction();
    crm_leads_entity::mark_lost($lead_id, $reason_id, $_POST['lost_notes']);
    commit_transaction();
    display_notification(_('Opportunity marked as LOST.'));
    $opp = crm_leads_entity::find_joined($lead_id);
}

//--------------------------------------------------------------------------
// Handle Save
//--------------------------------------------------------------------------

if (isset($_POST['Save'])) {
    $input_error = 0;

    if (strlen(trim($_POST['lead_name'])) < 1) {
        display_error(_('Opportunity name is required.'));
        set_focus('lead_name');
        $input_error = 1;
    }

    $revenue = get_post('expected_revenue') === '' ? 0 : \Notrinos\Core\UserAmount::parse(get_post('expected_revenue'));
    if ($revenue === false || $revenue < 0 || $revenue >= 1000000000000 || round($revenue, 2) != $revenue) {
        display_error(_('Expected revenue must be numeric.'));
        set_focus('expected_revenue');
        $input_error = 1;
    }

    if (get_post('expected_close') != '' && !is_date($_POST['expected_close'])) {
        display_error(_('The expected close date is invalid. Enter a date or leave it empty.'));
        set_focus('expected_close');
        $input_error = 1;
    }

    // DIM-CRM-001: explicit customer / Sales agreement links are validated before anything is saved.
    $posted_agreement_id = (int)get_post('agreement_id', 0);
    if ($input_error == 0) {
        try {
            crm_opportunity_validate_links($is_new ? 0 : $lead_id, (int)$_POST['customer_id'], $posted_agreement_id);
        } catch (DimensionFinancialReferenceWriteException $exception) {
            display_error($exception->getMessage());
            set_focus('customer_id');
            $input_error = 1;
        }
    }

    if ($input_error == 0) {
        $data = array(
            'title'              => $_POST['lead_name'],
            'company_name'       => $_POST['organization'],
            'email'              => $_POST['email'],
            'phone'              => $_POST['phone'],
            'mobile'             => $_POST['mobile'],
            'website'            => $_POST['website'],
            'address'            => $_POST['address'],
            'city'               => $_POST['city'],
            'state'              => $_POST['state'],
            'country'            => $_POST['country'],
            'postal_code'        => $_POST['postal_code'],
            'lead_source_id'     => (int)$_POST['source_id'],
            'stage_id'           => get_post('stage_id') === '' ? 0 : get_post('stage_id'),
            'priority'           => (int)$_POST['priority'],
            'assigned_to'        => (int)$_POST['assigned_to'],
            'sales_team_id'      => (int)$_POST['team_id'],
            'expected_revenue'   => $revenue,
            'expected_close_date'=> $_POST['expected_close'] ? date2sql($_POST['expected_close']) : null,
            'linked_customer_id' => (int)$_POST['customer_id'],
            'notes'              => $_POST['notes'],
            'is_opportunity'     => 1,
        );

        $started = begin_transaction();
        if (!$started || (!$is_new && !crm_leads_entity::lock_revision($lead_id, get_post('edit_revision')))) {
            cancel_transaction();
            display_error(_('This record changed. Reopen it before saving your changes.'));
            $input_error = 1;
        } elseif (!crm_leads_entity::lock_choices(get_post('source_id'), get_post('team_id'), $is_new ? null : $opp)) {
            cancel_transaction();
            display_error(_('Choose a current lead source and sales team or clear the selection.'));
            $input_error = 1;
        } elseif (!in_array($data['stage_id'], array(0, '0'), true) && !crm_leads_entity::lock_stage($data['stage_id'])) {
            cancel_transaction();
            display_error(_('Select a current pipeline stage or leave it empty.'));
            set_focus('stage_id');
            $input_error = 1;
        }
    }

    if (!$input_error) {
        if ($is_new) {
            $data['lead_ref']   = crm_next_opportunity_ref();
            $data['created_by'] = $_SESSION['wa_current_user']->user;
            $data['lead_status']= CRM_LEAD_QUALIFIED;
            $saved = crm_leads_entity::create($data);
            $lead_id = db_insert_id();

            // Update stage probability
            if ($data['stage_id'] > 0) {
                $saved = $saved && crm_leads_entity::update_stage($lead_id, $data['stage_id']);
            }
            $saved_message = _('Opportunity has been created.');
        } else {
            $saved = crm_leads_entity::modify($lead_id, $data);

            // Update stage
            if ($data['stage_id'] > 0 && $data['stage_id'] != $opp['stage_id']) {
                $saved = $saved && crm_leads_entity::update_stage($lead_id, $data['stage_id']);
            }
            \Notrinos\Crm\StaleOpportunities::recordChange($lead_id, _('Opportunity updated'));
            $saved_message = _('Opportunity has been updated.');
        }

        // Tags
        if ($lead_id) {
            $tag_ids = array();
            if (!empty($_POST['tags']) && is_array($_POST['tags'])) {
                foreach ($_POST['tags'] as $tid) {
                    $tag_ids[] = (int)$tid;
                }
            }
            $saved = $saved && crm_leads_entity::update_tags($lead_id, $tag_ids);
        }

        try {
            if (!$saved || !$lead_id)
                throw new DimensionFinancialReferenceWriteException(_('The opportunity could not be saved.'));
            crm_opportunity_record_attribution($lead_id, 'opportunity_link', (int)$data['linked_customer_id'], $posted_agreement_id,
                $data['lead_source_id'], $data['sales_team_id']);
            $edit_saved = commit_transaction();
            if (!$edit_saved)
                throw new DimensionFinancialReferenceWriteException(_('The opportunity could not be saved.'));
            display_notification($saved_message);
        } catch (DimensionFinancialReferenceWriteException $exception) {
            cancel_transaction();
            display_error($exception->getMessage());
            // Nothing was saved: keep the posted values, do not reload a rolled-back identity.
            $lead_id = $is_new ? 0 : $lead_id;
            $attribution_failed = true;
        }

        if ($is_new && empty($attribution_failed)) {
            crm_forward_with_message($_SERVER['PHP_SELF'], 'LeadID=' . $lead_id . crm_sel_app_param(), $saved_message);
        }
        // Reload data
        if ($lead_id > 0) {
            $opp = crm_leads_entity::find_joined($lead_id);
        }
    }
}

//--------------------------------------------------------------------------
// Load data into POST
//--------------------------------------------------------------------------

if (!$is_new && !isset($_POST['Save'])) {
    $_POST['lead_name']        = $opp['title'];
    $_POST['organization']     = $opp['company_name'];
    $_POST['email']            = $opp['email'];
    $_POST['phone']            = $opp['phone'];
    $_POST['mobile']           = $opp['mobile'];
    $_POST['website']          = $opp['website'];
    $_POST['address']          = $opp['address'];
    $_POST['city']             = $opp['city'];
    $_POST['state']            = $opp['state'];
    $_POST['country']          = $opp['country'];
    $_POST['postal_code']      = $opp['postal_code'];
    $_POST['source_id']        = $opp['lead_source_id'];
    $_POST['stage_id']         = $opp['stage_id'];
    $_POST['priority']         = $opp['priority'];
    $_POST['assigned_to']      = $opp['assigned_to'];
    $_POST['team_id']          = $opp['sales_team_id'];
    $_POST['expected_revenue'] = number_format2($opp['expected_revenue'], 2);
    $_POST['expected_close']   = $opp['expected_close_date'] ? sql2date($opp['expected_close_date']) : '';
    $_POST['customer_id']      = $opp['linked_customer_id'];
    $_POST['notes']            = $opp['notes'];
    $attribution_now           = crm_opportunity_attribution_current($lead_id);
    $_POST['agreement_id']     = $attribution_now['customer_id'] == $opp['linked_customer_id'] ? $attribution_now['agreement_id'] : 0;
}

//--------------------------------------------------------------------------
// Display Form
//--------------------------------------------------------------------------

start_form();

if (!$is_new) {
    hidden('LeadID', $lead_id);
    hidden('edit_revision', isset($_POST['Save']) && empty($edit_saved)
        ? (is_string(get_post('edit_revision')) ? htmlspecialchars(get_post('edit_revision'), ENT_QUOTES) : '') : crm_leads_entity::edit_revision($opp));

    // Status bar
    echo "<div style='margin-bottom:10px;'>";
    if ($opp['stage_name']) {
        echo "<strong>" . _('Stage') . ":</strong> " . htmlspecialchars($opp['stage_name']);
        echo " &nbsp; ";
        echo crm_probability_bar((int)$opp['probability']);
    }
    echo " &nbsp; ";
    echo crm_priority_badge($opp['priority']);
    if ($opp['probability'] > 0) {
        echo " &nbsp; <strong>" . _('Probability') . ":</strong> " . (int)$opp['probability'] . '%';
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
display_heading(_('Opportunity Information'));
start_table(TABLESTYLE2);

text_row(_('Opportunity Name:'), 'lead_name', null, 60, 100);
text_row(_('Organization:'), 'organization', null, 60, 100);
text_row(_('Email:'), 'email', null, 60, 100);
text_row(_('Phone:'), 'phone', null, 30, 30);
text_row(_('Mobile:'), 'mobile', null, 30, 30);
text_row(_('Website:'), 'website', null, 60, 200);

end_table(1);
echo "</div>";

// -- Pipeline ------------------------------------------------------------
echo "<div class='crm-section-block'>";
display_heading(_('Pipeline'));
start_table(TABLESTYLE2);

crm_sales_stage_list_row(_('Sales Stage:'), 'stage_id', null);
crm_lead_source_list_row(_('Source:'), 'source_id', $opp['lead_source_id'] ?? null);
crm_priority_list_row(_('Priority:'), 'priority', null);
crm_sales_team_list_row(_('Sales Team:'), 'team_id', $opp['sales_team_id'] ?? null, true);

// Assigned To
$users_result = \Notrinos\Crm\CrmLookups::assignableUsers();
$user_options = array(0 => _('-- Unassigned --'));
while ($u = db_fetch($users_result)) {
    $user_options[$u['id']] = $u['real_name'];
}
array_selector_row(_('Assigned To:'), 'assigned_to', null, $user_options);

amount_row(_('Expected Revenue:'), 'expected_revenue', null, null, '', 2);
// 1001 years keep an empty date empty. Today would be a close date that nobody chose.
date_row(_('Expected Close Date:'), 'expected_close', '', null, 0, 0, 1001);

// Link to existing customer
$res = \Notrinos\Crm\CrmLookups::customerChoices();
$cust_options = array(0 => _('-- None --'));
while ($c = db_fetch($res)) {
    $cust_options[$c['debtor_no']] = $c['name'];
}
array_selector_row(_('Linked Customer:'), 'customer_id', null, $cust_options);

// Linked Sales agreement (an explicit CRM link of the linked customer; no category is implied).
$agreement_options = array(0 => _('-- None --'));
$linked_customer_now = (int)get_post('customer_id', 0);
if ($linked_customer_now > 0) {
    $agreement_res = \Notrinos\Crm\CrmLookups::customerOpenAgreements($linked_customer_now);
    while ($agreement = db_fetch($agreement_res)) {
        $agreement_options[$agreement['id']] = $agreement['reference'];
    }
}
array_selector_row(_('Linked Sales Agreement:'), 'agreement_id', null, $agreement_options);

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
submit('Save', $is_new ? _('Create Opportunity') : _('Update Opportunity'), true, '', 'default');

if (!$is_new) {
    // Won/Lost actions
    $won_stage = \Notrinos\Crm\CrmLookups::salesStageNamed('Won');
    $lost_stage = \Notrinos\Crm\CrmLookups::salesStageNamed('Lost');
    $won_stage_row = db_fetch($won_stage);
    $lost_stage_row = db_fetch($lost_stage);
    $is_won  = $won_stage_row && $opp['stage_id'] == $won_stage_row['id'];
    $is_lost = $lost_stage_row && $opp['stage_id'] == $lost_stage_row['id'];
    $is_open = (!$opp['stage_id'] || (!$is_won && !$is_lost));

    if ($is_open) {
        echo "</center><br>";

        // Won section
        display_heading(_('Mark as Won'));
        start_table(TABLESTYLE2);
        $cust_res = \Notrinos\Crm\CrmLookups::customerChoices();
        $won_cust = array(0 => _('-- Select Customer --'));
        while ($c = db_fetch($cust_res)) {
            $won_cust[$c['debtor_no']] = $c['name'];
        }
        array_selector_row(_('Customer:'), 'won_customer_id', null, $won_cust);
        end_table(1);
        echo "<center>";
        submit('MarkWon', _('Won'), true, '', 'default');
        echo "</center><br>";

        // Lost section
        display_heading(_('Mark as Lost'));
        start_table(TABLESTYLE2);
        crm_lost_reason_list_row(_('Lost Reason:'), 'lost_reason_id', null);
        textarea_row(_('Notes:'), 'lost_notes', '', 50, 2);
        end_table(1);
        echo "<center>";
        submit('MarkLost', _('Lost'), true, '', 'cancel');
        echo "</center>";
    }
    echo "<br>";
}
echo "</center><br>";

//--------------------------------------------------------------------------
// Activities & Communication (existing only)
//--------------------------------------------------------------------------

if (!$is_new) {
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
        label_cell(@$row['assigned_name']);
        end_row();
    }
    end_table(1);

    hyperlink_params('schedule_activity.php', _('+ Schedule Activity'),
        'entity_type=' . CRM_ENTITY_LEAD . '&entity_id=' . $lead_id . crm_sel_app_param());
    echo '<br>';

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

