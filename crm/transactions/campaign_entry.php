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
 * CRM Campaign Entry - Create / Edit Campaign
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_CAMPAIGN';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/crm/includes/crm_constants.inc');
include_once($path_to_root . '/crm/includes/db/crm_settings_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_leads_entity.inc');
include_once($path_to_root . '/crm/includes/db/crm_campaigns_entity.inc');
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');

$js = '';
if (user_use_date_picker())
    $js .= get_js_date_picker();

//--------------------------------------------------------------------------
// Determine mode
//--------------------------------------------------------------------------

$campaign_id = 0;
$is_new      = true;
$campaign    = null;

$raw_id = isset($_GET['CampaignID']) ? $_GET['CampaignID'] : (isset($_GET['id']) ? $_GET['id'] : get_post('CampaignID', 0));
if ((int)$raw_id > 0) {
    $campaign_id = (int)$raw_id;
    $campaign = crm_campaigns_entity::find($campaign_id);
    if (!$campaign) {
        display_error(_('Campaign not found.'));
        hyperlink_params($path_to_root . '/crm/manage/campaigns.php', _('Back to Campaigns'), 'sel_app=crm');
        end_page();
        exit;
    }
    $is_new = false;
}

$page_title = $is_new ? _('New Campaign') : sprintf(_('Edit Campaign: %s'), $campaign['name']);
page(_($help_context = 'CRM Campaign Entry'), false, false, '', $js);
crm_show_forwarded_message();

//--------------------------------------------------------------------------
// Handle Save
//--------------------------------------------------------------------------

if (isset($_POST['Save'])) {
    $input_error = 0;

    // Campaign name validation
    $campaign_name = trim(html_entity_decode($_POST['campaign_name'], ENT_QUOTES, 'UTF-8'));
    if (mb_strlen($campaign_name, 'UTF-8') < 1) {
        display_error(_('Campaign name is required.'));
        set_focus('campaign_name');
        $input_error = 1;
    } elseif (mb_strlen($campaign_name, 'UTF-8') > 100) {
        display_error(_('Campaign name is too long (max 100 chars).'));
        set_focus('campaign_name');
        $input_error = 1;
    } elseif (preg_match('/[<>]/', $campaign_name)) {
        display_error(_('Campaign name cannot contain < or > characters.'));
        set_focus('campaign_name');
        $input_error = 1;
    }

    // Budget validation
    $budget = get_post('budget') === '' ? 0 : \Notrinos\Core\UserAmount::parse(get_post('budget'));
    if ($budget === false || round($budget, 2) != $budget) {
        display_error(_('Budget must be a numeric value.'));
        set_focus('budget');
        $input_error = 1;
    } elseif ($budget < 0) {
        display_error(_('Budget cannot be negative.'));
        set_focus('budget');
        $input_error = 1;
    } elseif ($budget > 1000000000) {
        display_error(_('Budget is unrealistically large.'));
        set_focus('budget');
        $input_error = 1;
    }

    // Description validation (strip tags, limit length)
    $description = trim(html_entity_decode($_POST['description'], ENT_QUOTES, 'UTF-8'));
    if (preg_match('/[<>]/', $description)) {
        display_error(_('Description cannot contain < or > characters.'));
        set_focus('description');
        $input_error = 1;
    }
    if (mb_strlen($description, 'UTF-8') > 1000) {
        display_error(_('Description is too long (max 1000 chars).'));
        set_focus('description');
        $input_error = 1;
    }

    // Date validation
    foreach (array('start_date', 'end_date') as $field) {
        $date = get_post($field);
        if (!is_string($date) || ($date !== '' && !is_date($date))) {
            display_error($field === 'start_date' ? _('Enter a valid start date.') : _('Enter a valid end date.'));
            set_focus($field);
            $input_error = 1;
        }
    }
    $start_date = !$input_error && get_post('start_date') !== '' ? date2sql($_POST['start_date']) : null;
    $end_date = !$input_error && get_post('end_date') !== '' ? date2sql($_POST['end_date']) : null;
    if ($start_date && $end_date && $end_date < $start_date) {
        display_error(_('End date cannot be before start date.'));
        set_focus('end_date');
        $input_error = 1;
    }

    if ($input_error == 0) {
        $data = array(
            'name'          => $campaign_name,
            'campaign_type' => $_POST['campaign_type'],
            'status'        => $_POST['status'],
            'start_date'    => $start_date,
            'end_date'      => $end_date,
            'budget'        => $budget,
            'description'   => $description,
        );

        $saved = begin_transaction();
        if ($saved && $is_new) {
            $data['created_by'] = $_SESSION['wa_current_user']->user;
            $campaign_id = crm_campaigns_entity::create($data);
            $saved = $campaign_id > 0;
        } elseif ($saved) {
            $saved = crm_campaigns_entity::modify($campaign_id, $data, get_post('edit_revision'));
        }
        if ($saved && commit_transaction()) {
            $saved_message = $is_new ? _('Campaign has been created.') : _('Campaign has been updated.');
            crm_forward_with_message($_SERVER['PHP_SELF'], 'CampaignID=' . $campaign_id . crm_sel_app_param(), $saved_message);
        } else {
            cancel_transaction();
            display_error(_('The campaign could not be saved. Reopen the campaign and check for changes.'));
        }
    }
}

//--------------------------------------------------------------------------
// Handle Lead Enrollment
//--------------------------------------------------------------------------

if (isset($_POST['EnrollLead']) && !$is_new) {
    $enroll_lead_id = filter_var(get_post('enroll_lead_id'), FILTER_VALIDATE_INT);
    if ($enroll_lead_id > 0 && begin_transaction()
        && crm_campaigns_entity::enroll_lead($campaign_id, $enroll_lead_id) && commit_transaction()) {
        crm_forward_with_message($_SERVER['PHP_SELF'], 'CampaignID=' . $campaign_id . crm_sel_app_param(), _('Lead enrolled in campaign.'));
    } else {
        cancel_transaction();
        display_error(_('Select an active lead that is not already enrolled.'));
    }
}

if (isset($_POST['UnenrollLead']) && !$is_new) {
    $unenroll_lead_id = (int)$_POST['UnenrollLead'];
    if ($unenroll_lead_id > 0) {
        begin_transaction();
        crm_campaigns_entity::unenroll_lead($campaign_id, $unenroll_lead_id);
        commit_transaction();
        crm_forward_with_message($_SERVER['PHP_SELF'], 'CampaignID=' . $campaign_id . crm_sel_app_param(), _('Lead removed from campaign.'));
    } else {
        display_error(_('Invalid lead selected for removal.'));
    }
}

//--------------------------------------------------------------------------
// Handle Email Schedule
//--------------------------------------------------------------------------

if (isset($_POST['AddEmail']) && !$is_new) {
    $template_id = filter_var(get_post('email_template_id'), FILTER_VALIDATE_INT);
    $send_day = \Notrinos\Core\UserAmount::whole(get_post('send_day'));

    if ($template_id <= 0) {
        display_error(_('Please select an email template.'));
    } elseif ($send_day === false) {
        display_error(_('Send day must be a non-negative whole number.'));
    } elseif (begin_transaction() && crm_campaigns_entity::create_campaign_email($campaign_id, $template_id, $send_day)
        && commit_transaction()) {
        crm_forward_with_message($_SERVER['PHP_SELF'], 'CampaignID=' . $campaign_id . crm_sel_app_param(), _('Email added to schedule.'));
    } else {
        cancel_transaction();
        display_error(_('Choose an active template that is not already scheduled for this day.'));
    }
}

if (isset($_POST['DeleteEmail']) && !$is_new) {
    $delete_email_id = (int)$_POST['DeleteEmail'];
    if ($delete_email_id > 0) {
        begin_transaction();
        crm_campaigns_entity::remove_campaign_email($delete_email_id, $campaign_id);
        commit_transaction();
        crm_forward_with_message($_SERVER['PHP_SELF'], 'CampaignID=' . $campaign_id . crm_sel_app_param(), _('Email removed from schedule.'));
    } else {
        display_error(_('Invalid email schedule row selected for removal.'));
    }
}

//--------------------------------------------------------------------------
// Load data into POST
//--------------------------------------------------------------------------

if (!$is_new && !isset($_POST['Save'])) {
    $_POST['campaign_name'] = $campaign['name'];
    $_POST['campaign_type'] = $campaign['campaign_type'];
    $_POST['status']        = $campaign['status'];
    $_POST['start_date']    = $campaign['start_date'] ? sql2date($campaign['start_date']) : '';
    $_POST['end_date']      = $campaign['end_date'] ? sql2date($campaign['end_date']) : '';
    $_POST['budget']        = number_format2($campaign['budget'], 2);
    $_POST['description']   = $campaign['description'];
}

//--------------------------------------------------------------------------
// Display Form
//--------------------------------------------------------------------------

$form_action = $_SERVER['PHP_SELF'] . '?';
if (!$is_new) {
    $form_action .= 'CampaignID=' . $campaign_id . crm_sel_app_param();
} else {
    $form_action .= ltrim(crm_sel_app_param(), '&');
}
start_form(false, false, $form_action);

if (!$is_new) {
    hidden('CampaignID', $campaign_id);
    hidden('edit_revision', isset($_POST['Save']) ? (is_string(get_post('edit_revision')) ? htmlspecialchars(get_post('edit_revision'), ENT_QUOTES) : '')
        : hash('sha256', serialize($campaign)));
}

display_heading(_('Campaign Details'));
start_outer_table();

table_section(1);
text_row(_('Campaign Name:'), 'campaign_name', null, 60, 100);

$types = array('email' => _('Email'), 'social' => _('Social Media'), 'event' => _('Event'), 'other' => _('Other'));
array_selector_row(_('Type:'), 'campaign_type', null, $types);

$statuses = array(
    CRM_CAMPAIGN_DRAFT     => _('Draft'),
    CRM_CAMPAIGN_ACTIVE    => _('Active'),
    CRM_CAMPAIGN_COMPLETED => _('Completed'),
    CRM_CAMPAIGN_CANCELLED => _('Cancelled'),
);
array_selector_row(_('Status:'), 'status', null, $statuses);

date_row(_('Start Date:'), 'start_date', '', null, 0, 0, 1001);

table_section(2);
date_row(_('End Date:'), 'end_date', '', null, 0, 0, 1001);
amount_row(_('Budget:'), 'budget', null, null, '', 2);
textarea_row(_('Description:'), 'description', null, 60, 4, 1000);

end_outer_table(1);

echo "<center>";
submit('Save', $is_new ? _('Create Campaign') : _('Update Campaign'), true, '', 'default');
echo "</center><br>";

//--------------------------------------------------------------------------
// Campaign Stats, Leads, Email Schedule (existing only)
//--------------------------------------------------------------------------

if (!$is_new) {

    // -- Stats ---------------------------------------------------------------
    $stats = crm_campaigns_entity::stats($campaign_id);
    if ($stats) {
        display_heading(_('Campaign Statistics'));
        start_table(TABLESTYLE2);
        label_row(_('Total Leads:'), (int)$stats['total_leads']);
        label_row(_('Converted:'), (int)$stats['converted']);
        label_row(_('Total Revenue:'), price_format($stats['total_revenue']));
        end_table(1);
    }

    // -- Enrolled Leads ------------------------------------------------------
    display_heading(_('Enrolled Leads'));
    start_table(TABLESTYLE, "width='95%'");
    $th = array(_('Lead Name'), _('Organization'), _('Status'), _('Enrolled Date'), '');
    table_header($th);

    $enrolled = crm_campaigns_entity::enrolled_leads($campaign_id);
    $k = 0;
    while ($row = db_fetch($enrolled)) {
        alt_table_row_color($k);
        label_cell($row['title']);
        label_cell($row['company_name']);
        label_cell($row['lead_status']);
        label_cell(sql2date(substr($row['enrolled_date'], 0, 10)));
        echo '<td>';
        echo "<button type='submit' name='UnenrollLead' value='" . (int)$row['lead_id'] . "' class='ajaxsubmit'>"
            . _('Remove') . "</button>";
        echo '</td>';
        end_row();
    }
    end_table(1);

    // Enroll new lead
    start_table(TABLESTYLE2);
    // Simple lead selector
    $leads_res = \Notrinos\Crm\CrmLookups::leadsNotInCampaign($campaign_id);
    $lead_options = array(0 => _('-- Select Lead --'));
    while ($l = db_fetch($leads_res)) {
        $lead_options[$l['id']] = $l['label'];
    }
    array_selector_row(_('Enroll Lead:'), 'enroll_lead_id', null, $lead_options);
    end_table(1);

    echo "<center>";
    submit('EnrollLead', _('Enroll Lead'), true);
    echo "</center><br>";

    // -- Email Schedule ------------------------------------------------------
    display_heading(_('Email Schedule'));
    start_table(TABLESTYLE, "width='95%'");
    $th = array(_('Day'), _('Template'), _('Subject'), '');
    table_header($th);

    $emails = crm_campaigns_entity::campaign_emails($campaign_id);
    $k = 0;
    while ($row = db_fetch($emails)) {
        alt_table_row_color($k);
        label_cell(_('Day') . ' ' . (int)$row['day_offset']);
        label_cell($row['template_name']);
        label_cell($row['subject']);
        echo '<td>';
        echo "<button type='submit' name='DeleteEmail' value='" . (int)$row['id'] . "' class='ajaxsubmit'>"
            . _('Remove') . "</button>";
        echo '</td>';
        end_row();
    }
    end_table(1);

    // Add email to schedule
    start_table(TABLESTYLE2);
    crm_email_template_list_row(_('Email Template:'), 'email_template_id', null);
    text_row(_('Send on Day:'), 'send_day', '0', 5, 5);
    end_table(1);

    echo "<center>";
    submit('AddEmail', _('Add to Schedule'), true);
    echo "</center><br>";
}

end_form();
end_page();

