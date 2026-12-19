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
 * CRM Pipeline Analysis Report
 *
 * Shows pipeline value by stage, conversion rates, and velocity metrics.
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

page(_($help_context = 'CRM Pipeline Analysis'), false, false, '', $js);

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

//--------------------------------------------------------------------------
// Pipeline by Stage
//--------------------------------------------------------------------------

if (get_post('Refresh'))
    $Ajax->activate('_page_body');

$f_team = get_post('filter_team', 0);
$f_from = get_post('filter_from', '');
$f_to   = get_post('filter_to', '');

// Stage breakdown
$result = \Notrinos\Crm\CrmReportQueries::pipelineByStage($f_team, $f_from, $f_to);

display_heading(_('Pipeline by Stage'));
start_table(TABLESTYLE, "width='100%'");
$th = array(_('Stage'), _('Probability'), _('Count'), _('Total Value'), _('Weighted Value'), _('Avg Days in Stage'));
table_header($th);

$grand_total = 0;
$grand_weighted = 0;
$grand_count = 0;
$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    $style = '';
    if ((int)$row['probability'] >= 100) $style = " style='color:green; font-weight:bold;'";
    if ((int)$row['probability'] == 0 && $row['opp_count'] > 0) $style = " style='color:red;'";

    echo "<td$style>" . htmlspecialchars($row['name']) . "</td>";
    echo "<td align='right'>" . (int)$row['probability'] . "%</td>";
    echo "<td align='right'>" . (int)$row['opp_count'] . "</td>";
    amount_cell($row['total_revenue']);
    amount_cell($row['weighted_revenue']);
    echo "<td align='right'>" . round((float)$row['avg_days'], 1) . "</td>";
    end_row();

    $grand_total += (float)$row['total_revenue'];
    $grand_weighted += (float)$row['weighted_revenue'];
    $grand_count += (int)$row['opp_count'];
}

// Grand totals
$th = array(
    '<strong>' . _('TOTAL') . '</strong>',
    '',
    '<strong>' . $grand_count . '</strong>',
    '<strong>' . price_format($grand_total) . '</strong>',
    '<strong>' . price_format($grand_weighted) . '</strong>',
    ''
);
table_header($th);

end_table(1);

//--------------------------------------------------------------------------
// Conversion Funnel
//--------------------------------------------------------------------------

display_heading(_('Conversion Funnel'));

$funnel = \Notrinos\Crm\CrmReportQueries::pipelineFunnel($f_team, $f_from, $f_to);

start_outer_table();
table_section(1);
label_row(_('Total Leads:'), '<strong>' . (int)$funnel['total_leads'] . '</strong>');
label_row(_('Total Opportunities:'), '<strong>' . (int)$funnel['total_opportunities'] . '</strong>');
label_row(_('Won Deals:'), '<strong style="color:green;">' . (int)$funnel['won_deals'] . '</strong>');

table_section(2);
label_row(_('Lost Deals:'), '<strong style="color:red;">' . (int)$funnel['lost_deals'] . '</strong>');

$lead_to_opp = $funnel['total_leads'] > 0
    ? round(($funnel['total_opportunities'] / ($funnel['total_leads'] + $funnel['total_opportunities'])) * 100, 1) : 0;
$opp_to_won = $funnel['total_opportunities'] > 0
    ? round(($funnel['won_deals'] / $funnel['total_opportunities']) * 100, 1) : 0;

label_row(_('Lead â†’ Opportunity Rate:'), $lead_to_opp . '%');
label_row(_('Opportunity â†’ Won Rate:'), $opp_to_won . '%');
end_outer_table(1);

//--------------------------------------------------------------------------
// Pipeline Velocity
//--------------------------------------------------------------------------

display_heading(_('Pipeline Velocity'));

$velocity = \Notrinos\Crm\CrmReportQueries::pipelineVelocity($f_team, $f_from, $f_to);

start_outer_table();
table_section(1);
label_row(_('Average Sales Cycle (days):'), round((float)$velocity['avg_cycle_days'], 1));
table_section(2);
label_row(_('Average Deal Size:'), price_format((float)$velocity['avg_deal_size']));

// Pipeline velocity = (# deals * avg deal value * win rate) / avg cycle days
if ($velocity['avg_cycle_days'] > 0 && $opp_to_won > 0) {
    $pv = ($grand_count * (float)$velocity['avg_deal_size'] * ($opp_to_won / 100)) / (float)$velocity['avg_cycle_days'];
    label_row(_('Pipeline Velocity (daily):'), price_format($pv));
}
end_outer_table(1);

end_form();
end_page();

