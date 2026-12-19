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
 * CRM Win/Loss Report
 *
 * Analyzes won vs lost deals by period, source, stage, and reason.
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

page(_($help_context = 'CRM Win/Loss Report'), false, false, '', $js);

//--------------------------------------------------------------------------
// Filters
//--------------------------------------------------------------------------

start_form();
start_table(TABLESTYLE_NOBORDER);
start_row();

date_cells(_('From:'), 'filter_from', _('From'), null, -180, 0, 0);
date_cells(_('To:'), 'filter_to', _('To'), null, 0, 0, 0);
crm_sales_team_list_cells(null, 'filter_team', null, true, _('All Teams'));
submit_cells('Refresh', _('Apply Filter'), '', _('Apply filter'), 'default');

end_row();
end_table(1);

if (get_post('Refresh'))
    $Ajax->activate('_page_body');

$f_from = get_post('filter_from', '');
$f_to   = get_post('filter_to', '');
$f_team = get_post('filter_team', 0);

//--------------------------------------------------------------------------
// Win/Loss Summary
//--------------------------------------------------------------------------

display_heading(_('Win/Loss Summary'));

$summary = \Notrinos\Crm\CrmReportQueries::winLossSummary($f_team, $f_from, $f_to);

$won = (int)$summary['won_count'];
$lost = (int)$summary['lost_count'];
$total = $won + $lost;
$win_rate = $total > 0 ? round(($won / $total) * 100, 1) : 0;

start_outer_table();
table_section(1);
label_row(_('Won Deals:'), '<strong style="color:green;">' . $won . '</strong> (' . price_format($summary['won_revenue']) . ')');
label_row(_('Lost Deals:'), '<strong style="color:red;">' . $lost . '</strong> (' . price_format($summary['lost_revenue']) . ')');
label_row(_('Win Rate:'), '<strong>' . $win_rate . '%</strong>');

table_section(2);
label_row(_('Avg Days to Win:'), round((float)$summary['avg_won_days'], 1));
label_row(_('Avg Days to Lose:'), round((float)$summary['avg_lost_days'], 1));
end_outer_table(1);

//--------------------------------------------------------------------------
// Win/Loss by Source
//--------------------------------------------------------------------------

display_heading(_('Win/Loss by Lead Source'));

$result = \Notrinos\Crm\CrmReportQueries::winLossBySource($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(_('Source'), _('Won'), _('Lost'), _('Win Rate'), _('Won Revenue'), _('Lost Revenue'));
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['source_name'] ?: _('Unknown'));
    label_cell((int)$row['won'], 'align=right');
    label_cell((int)$row['lost'], 'align=right');
    $src_total = (int)$row['won'] + (int)$row['lost'];
    $rate = $src_total > 0 ? round(((int)$row['won'] / $src_total) * 100, 1) : 0;
    label_cell($rate . '%', 'align=right');
    amount_cell($row['won_rev']);
    amount_cell($row['lost_rev']);
    end_row();
}
end_table(1);

//--------------------------------------------------------------------------
// Lost Reasons Breakdown
//--------------------------------------------------------------------------

display_heading(_('Lost Reasons'));

$result = \Notrinos\Crm\CrmReportQueries::lossReasons($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(_('Reason'), _('Count'), _('% of Lost'), _('Revenue Lost'));
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['reason_name'] ?: _('No reason specified'));
    label_cell((int)$row['cnt'], 'align=right');
    $pct = $lost > 0 ? round(((int)$row['cnt'] / $lost) * 100, 1) : 0;
    label_cell($pct . '%', 'align=right');
    amount_cell($row['lost_rev']);
    end_row();
}
end_table(1);

//--------------------------------------------------------------------------
// Monthly Win/Loss Trend
//--------------------------------------------------------------------------

display_heading(_('Monthly Win/Loss Trend'));

$result = \Notrinos\Crm\CrmReportQueries::winLossTrend($f_team, $f_from, $f_to);

start_table(TABLESTYLE, "width='95%'");
$th = array(_('Month'), _('Won'), _('Lost'), _('Win Rate'), _('Won Revenue'), _('Lost Revenue'));
table_header($th);

$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['period']);
    label_cell((int)$row['won'], 'align=right');
    label_cell((int)$row['lost'], 'align=right');
    $m_total = (int)$row['won'] + (int)$row['lost'];
    $m_rate = $m_total > 0 ? round(((int)$row['won'] / $m_total) * 100, 1) : 0;
    label_cell($m_rate . '%', 'align=right');
    amount_cell($row['won_rev']);
    amount_cell($row['lost_rev']);
    end_row();
}
end_table(1);

end_form();
end_page();

