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
 * CRM Team Performance Report
 *
 * Analyzes sales team and individual salesperson performance metrics.
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_REPORT';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/crm/includes/crm_constants.inc');
include_once($path_to_root . '/crm/includes/db/crm_settings_db.inc');
include_once($path_to_root . '/crm/includes/db/crm_leads_entity.inc');
include_once($path_to_root . '/crm/includes/db/crm_activities_db.inc');
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');

$js = '';
if (user_use_date_picker())
    $js .= get_js_date_picker();

page(_($help_context = 'CRM Team Performance'), false, false, '', $js);

//--------------------------------------------------------------------------
// Filters
//--------------------------------------------------------------------------

start_form();
start_table(TABLESTYLE_NOBORDER);
start_row();

crm_sales_team_list_cells(null, 'filter_team', null, true, _('All Teams'));
date_cells(_('From:'), 'filter_from', _('From'), null, -90, 0, 0);
date_cells(_('To:'), 'filter_to', _('To'), null, 0, 0, 0);
submit_cells('Refresh', _('Apply Filter'), '', _('Apply filter'), 'default');

end_row();
end_table(1);

if (get_post('Refresh'))
    $Ajax->activate('_page_body');

$f_team = get_post('filter_team', 0);
$f_from = get_post('filter_from', '');
$f_to   = get_post('filter_to', '');

//--------------------------------------------------------------------------
// Team Summary
//--------------------------------------------------------------------------

display_heading(_('Team Performance Summary'));

$result = \Notrinos\Crm\CrmReportQueries::teamPerformance($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(
    _('Team'), _('Total Leads'), _('Opportunities'), _('Won'), _('Lost'),
    _('Win Rate'), _('Won Revenue'), _('Pipeline Value'), _('Avg Cycle (days)')
);
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['team_name']);
    label_cell((int)$row['total_leads'], 'align=right');
    label_cell((int)$row['opportunities'], 'align=right');
    label_cell((int)$row['won'], 'align=right');
    label_cell((int)$row['lost'], 'align=right');

    $conv_total = (int)$row['won'] + (int)$row['lost'];
    $rate = $conv_total > 0 ? round(((int)$row['won'] / $conv_total) * 100, 1) : 0;
    label_cell($rate . '%', 'align=right');

    amount_cell($row['won_revenue']);
    amount_cell($row['pipeline_value']);
    label_cell($row['avg_cycle'] ? round((float)$row['avg_cycle'], 1) : '-', 'align=right');
    end_row();
}
end_table(1);

//--------------------------------------------------------------------------
// Individual Performance
//--------------------------------------------------------------------------

display_heading(_('Individual Salesperson Performance'));

$result = \Notrinos\Crm\CrmReportQueries::salespersonPerformance($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(
    _('Salesperson'), _('Team'), _('Leads'), _('Opportunities'),
    _('Won'), _('Lost'), _('Win Rate'), _('Won Revenue'),
    _('Open Pipeline'), _('Avg Cycle (days)')
);
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['salesperson']);
    label_cell($row['team_name']);
    label_cell((int)$row['total_leads'], 'align=right');
    label_cell((int)$row['opportunities'], 'align=right');
    label_cell((int)$row['won'], 'align=right');
    label_cell((int)$row['lost'], 'align=right');

    $conv_total = (int)$row['won'] + (int)$row['lost'];
    $rate = $conv_total > 0 ? round(((int)$row['won'] / $conv_total) * 100, 1) : 0;
    label_cell($rate . '%', 'align=right');

    amount_cell($row['won_revenue']);
    amount_cell($row['open_pipeline']);
    label_cell($row['avg_cycle'] ? round((float)$row['avg_cycle'], 1) : '-', 'align=right');
    end_row();
}
end_table(1);

//--------------------------------------------------------------------------
// Activity Metrics by User
//--------------------------------------------------------------------------

display_heading(_('Activity Metrics by Salesperson'));

$result = \Notrinos\Crm\CrmReportQueries::activityPerformance($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(_('Salesperson'), _('Total Activities'), _('Completed'), _('Pending'), _('Overdue'), _('Completion Rate'));
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['salesperson']);
    label_cell((int)$row['total_activities'], 'align=right');
    label_cell((int)$row['completed'], 'align=right');
    label_cell((int)$row['pending'], 'align=right');

    $overdue = (int)$row['overdue'];
    $overdue_html = $overdue > 0
        ? '<span style="color:red;">' . $overdue . '</span>'
        : '0';
    label_cell($overdue_html, 'align=right');

    $completion_rate = $row['total_activities'] > 0
        ? round(((int)$row['completed'] / (int)$row['total_activities']) * 100, 1) : 0;
    label_cell($completion_rate . '%', 'align=right');
    end_row();
}
end_table(1);

end_form();
end_page();

