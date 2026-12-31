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
 * CRM Module Settings
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_SETTINGS';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/crm/includes/crm_constants.inc');
include_once($path_to_root . '/crm/includes/db/crm_settings_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_leads_db.inc');

$js = '';
if (user_use_date_picker())
    $js .= get_js_date_picker();
page(_($help_context = 'CRM Settings'), false, false, '', $js);

//--------------------------------------------------------------------------

/**
 * Check the values of the form before anything is saved.
 *
 * @param array $factors Rows of the scoring factors
 * @return bool
 */
function can_save_crm_settings($factors)
{
    if (get_post('scoring_start_date') != '' && !is_date(get_post('scoring_start_date'))) {
        display_error(_('The start date of the scoring is invalid. Enter a date or leave it empty.'));
        set_focus('scoring_start_date');
        return false;
    }
    $probability = \Notrinos\Core\UserAmount::whole(get_post('default_probability'));
    if ($probability === false || $probability > 100) {
        display_error(_('Probability must be a whole number between 0 and 100.'));
        set_focus('default_probability');
        return false;
    }
    $days = \Notrinos\Core\UserAmount::whole(get_post('auto_close_days'));
    if ($days === false || $days > 3650) {
        display_error(_('Enter a whole number of days from 0 to 3650.'));
        set_focus('auto_close_days');
        return false;
    }
    if (check_value('auto_close_enabled') && !$days) {
        display_error(_('Enter the number of days after which a stale opportunity is closed.'));
        set_focus('auto_close_days');
        return false;
    }
    foreach ($factors as $factor) {
        $weight = \Notrinos\Core\UserAmount::parse(get_post('weight_' . $factor['id']));
        if ($weight === false || $weight < 0 || $weight > 100 || round($weight, 2) != $weight) {
            display_error(_('Enter a weight from 0 to 100.'));
            set_focus('weight_' . $factor['id']);
            return false;
        }
    }
    $_POST['auto_close_days'] = (string)$days;
    $_POST['default_probability'] = (string)$probability;
    return true;
}

$scoring_factors = array();
$factor_names = \Notrinos\Crm\LeadScoring::factorNames();
$factor_result = get_crm_scoring_configs();
while ($factor = db_fetch($factor_result))
    if (isset($factor_names[$factor['variable_name']]))
        $scoring_factors[] = $factor;

if (isset($_POST['Save']) && can_save_crm_settings($scoring_factors)) {
    $settings_to_save = array(
        'auto_create_contact',
        'carry_forward_communication',
        'auto_close_days',
        'lead_ref_prefix',
        'opportunity_ref_prefix',
        'default_probability',
        'enable_lead_scoring',
        'assignment_mode',
    );

    begin_transaction();
    foreach ($settings_to_save as $key) {
        if (in_array($key, array('auto_create_contact', 'carry_forward_communication', 'enable_lead_scoring'))) {
            set_crm_setting($key, check_value($key) ? '1' : '0');
        } else {
            set_crm_setting($key, get_post($key, ''));
        }
    }
    set_crm_setting('scoring_start_date', get_post('scoring_start_date') ? date2sql(get_post('scoring_start_date')) : '');
    \Notrinos\Crm\StaleOpportunities::setEnabled(check_value('auto_close_enabled'));
    foreach ($scoring_factors as $factor)
        update_crm_scoring_config($factor['id'], input_num('weight_' . $factor['id']), check_value('active_' . $factor['id']));
    commit_transaction();

    display_notification(_('CRM settings have been saved.'));
}

//--------------------------------------------------------------------------
// Load settings
//--------------------------------------------------------------------------

$all_settings = get_all_crm_settings();

/**
 * Get a setting value with default fallback.
 *
 * @param string $key
 * @param string $default
 * @return string
 */
function _setting_val($key, $default = '')
{
    global $all_settings;
    return isset($all_settings[$key]) ? $all_settings[$key]['setting_value'] : $default;
}

//--------------------------------------------------------------------------

start_form();

display_heading(_('General Settings'));

start_table(TABLESTYLE2);

text_row(_('Lead Ref Prefix:'), 'lead_ref_prefix',
    _setting_val('lead_ref_prefix', 'LD'), 10, 10);

text_row(_('Opportunity Ref Prefix:'), 'opportunity_ref_prefix',
    _setting_val('opportunity_ref_prefix', 'OP'), 10, 10);

text_row(_('Default Probability (%):'), 'default_probability',
    _setting_val('default_probability', '10'), 10, 3);


end_table(1);

display_heading(_('Automation'));

start_table(TABLESTYLE2);

check_row(_('Auto-create Contact for New Leads:'), 'auto_create_contact',
    _setting_val('auto_create_contact', '1'));

check_row(_('Carry Forward Communication on Conversion:'), 'carry_forward_communication',
    _setting_val('carry_forward_communication', '1'));

check_row(_('Enable Lead Scoring:'), 'enable_lead_scoring',
    _setting_val('enable_lead_scoring', '0'));

$modes = array('manual' => _('Manual'), 'auto' => _('Auto (Round-Robin)'));
$current_mode = _setting_val('assignment_mode', 'manual');
$mode_html = "<select name='assignment_mode'>";
foreach ($modes as $key => $label) {
    $sel = ($current_mode === $key) ? ' selected' : '';
    $mode_html .= "<option value='$key'$sel>" . htmlspecialchars($label) . "</option>";
}
$mode_html .= "</select>";
label_row(_('Lead Assignment Mode:'), $mode_html);
label_row('', _('Auto gives a new lead without a person to the member of its sales team, or of any team that uses leads, whose latest lead is the oldest. Set the limits in Sales Teams.'));

end_table(1);

display_heading(_('Lead Scoring'));
display_note(_('Leads and Lead Entry show a score from 0 to 100, the weighted average of these factors. Source, country and tags count how many finished leads with the same value were won. Email and phone count whether the lead can be reached. The probability and the forecasts do not change.'), 0, 1);

start_table(TABLESTYLE);
table_header(array(_('Factor'), _('Weight'), _('Use')));
$k = 0;
foreach ($scoring_factors as $factor) {
    alt_table_row_color($k);
    label_cell($factor_names[$factor['variable_name']]);
    amount_cells(null, 'weight_' . $factor['id'], number_format2($factor['weight'], 2), null, null, 2);
    check_cells(null, 'active_' . $factor['id'], $factor['active']);
    end_row();
}
end_table();

start_table(TABLESTYLE2);
if (!isset($_POST['scoring_start_date']))
    $_POST['scoring_start_date'] = _setting_val('scoring_start_date') ? sql2date(_setting_val('scoring_start_date')) : '';
// 1001 years keep an empty date empty.
date_row(_('Count leads created from (empty = all):'), 'scoring_start_date', '', null, 0, 0, 1001);
end_table(1);

display_heading(_('Stale Opportunities'));
start_table(TABLESTYLE2);
check_row(_('Close Stale Opportunities Automatically:'), 'auto_close_enabled',
    \Notrinos\Crm\StaleOpportunities::enabled() ? 1 : 0);
text_row(_('Close after days without activity:'), 'auto_close_days',
    _setting_val('auto_close_days', '90'), 10, 5);
end_table();
display_note(_('Opportunities without a change, activity, appointment, communication or later close date for this time are marked as lost when Opportunities or the Pipeline is opened. The days count from the day you switch this on. Choose another stage to reopen one.'), 0, 1);

submit_center('Save', _('Save Settings'), true, '', 'default');

end_form();
end_page();

