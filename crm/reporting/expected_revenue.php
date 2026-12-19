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
 * CRM Expected Revenue Report
 *
 * Forecasts revenue by close date, stage, and team.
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
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');

$js = '';
if (user_use_date_picker())
    $js .= get_js_date_picker();

page(_($help_context = 'CRM Expected Revenue'), false, false, '', $js);

//--------------------------------------------------------------------------
// Filters
//--------------------------------------------------------------------------

start_form();
start_table(TABLESTYLE_NOBORDER);
start_row();

crm_sales_team_list_cells(null, 'filter_team', null, true, _('All Teams'));
date_cells(_('From:'), 'filter_from', _('Close Date From'), null, 0, 0, 0);
date_cells(_('To:'), 'filter_to', _('To'), null, 90, 0, 0);
submit_cells('Refresh', _('Apply Filter'), '', _('Apply filter'), 'default');

end_row();
end_table(1);

if (get_post('Refresh'))
    $Ajax->activate('_page_body');

$f_team = get_post('filter_team', 0);
$f_from = get_post('filter_from', '');
$f_to   = get_post('filter_to', '');

//--------------------------------------------------------------------------
// Revenue by Month
//--------------------------------------------------------------------------

display_heading(_('Expected Revenue by Month'));

$result = \Notrinos\Crm\CrmReportQueries::expectedRevenueByMonth($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(_('Month'), _('Opportunities'), _('Total Revenue'), _('Weighted Revenue'));
table_header($th);

$grand_total = 0;
$grand_weighted = 0;
$grand_count = 0;
$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['close_month']);
    label_cell((int)$row['opp_count'], 'align=right');
    amount_cell($row['total_revenue']);
    amount_cell($row['weighted_revenue']);
    end_row();

    $grand_total += (float)$row['total_revenue'];
    $grand_weighted += (float)$row['weighted_revenue'];
    $grand_count += (int)$row['opp_count'];
}

$th = array(
    '<strong>' . _('TOTAL') . '</strong>',
    '<strong>' . $grand_count . '</strong>',
    '<strong>' . price_format($grand_total) . '</strong>',
    '<strong>' . price_format($grand_weighted) . '</strong>',
);
table_header($th);
end_table(1);

//--------------------------------------------------------------------------
// Revenue by Team
//--------------------------------------------------------------------------

display_heading(_('Expected Revenue by Team'));

$result = \Notrinos\Crm\CrmReportQueries::expectedRevenueByTeam($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(_('Team'), _('Opportunities'), _('Total Revenue'), _('Weighted Revenue'));
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['team_name']);
    label_cell((int)$row['opp_count'], 'align=right');
    amount_cell($row['total_revenue']);
    amount_cell($row['weighted_revenue']);
    end_row();
}
end_table(1);

//--------------------------------------------------------------------------
// Revenue by Salesperson
//--------------------------------------------------------------------------

display_heading(_('Expected Revenue by Salesperson'));

$result = \Notrinos\Crm\CrmReportQueries::expectedRevenueBySalesperson($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(_('Salesperson'), _('Opportunities'), _('Total Revenue'), _('Weighted Revenue'));
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['salesperson']);
    label_cell((int)$row['opp_count'], 'align=right');
    amount_cell($row['total_revenue']);
    amount_cell($row['weighted_revenue']);
    end_row();
}
end_table(1);

//--------------------------------------------------------------------------
// Detailed Opportunity List
//--------------------------------------------------------------------------

display_heading(_('Opportunity Details'));

$result = \Notrinos\Crm\CrmReportQueries::expectedRevenueDetails($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(_('Ref'), _('Name'), _('Organization'), _('Stage'), _('Probability'),
    _('Revenue'), _('Weighted'), _('Close Date'), _('Team'), _('Assigned'));
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['lead_ref']);
    label_cell($row['title']);
    label_cell($row['company_name']);
    label_cell($row['stage_name']);
    label_cell((int)$row['probability'] . '%', 'align=right');
    amount_cell($row['expected_revenue']);
    amount_cell((float)$row['expected_revenue'] * (int)$row['probability'] / 100);
    label_cell(sql2date($row['expected_close_date']));
    label_cell($row['team_name']);
    label_cell($row['assigned_name']);
    end_row();
}
end_table(1);

end_form();
end_page();

