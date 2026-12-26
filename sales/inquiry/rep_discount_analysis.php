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

/*
    Phase 7: Discount Effectiveness Report.
    Shows discount program usage, amounts, and ROI.
    Uses HTML page pattern (consistent with other custom reports in this codebase).
*/

$page_security = 'SA_SALESREPORT';
$path_to_root = '../..';

$help_context = 'Sales'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/sales/includes/db/sales_analytics_db.inc');

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page(_($help_context = 'Discount Effectiveness'), false, false, '', $js);

// The fields show the period of the report from the first call on.
if (!isset($_POST['date_from']))
	$_POST['date_from'] = begin_fiscalyear();
if (!isset($_POST['date_to']))
	$_POST['date_to'] = Today();
$date_from = $_POST['date_from'];
$date_to   = $_POST['date_to'];

$data = array();
$period_valid = is_date($date_from) && is_date($date_to) && !date1_greater_date2($date_from, $date_to);
if ($period_valid)
	$data = get_discount_effectiveness_report(date2sql($date_from), date2sql($date_to));
else
	display_error(_('Enter a valid date range.'));
if (isset($_POST['RefreshDiscount']))
	$Ajax->activate('_page_body');

start_form();

start_table(TABLESTYLE_NOBORDER);
start_row();
date_cells(_('From:'), 'date_from');
date_cells(_('To:'), 'date_to');
submit_cells('RefreshDiscount', _('Apply Filter'), '', _('Refresh discount analysis'), 'default');
end_row();
end_table(1);

display_heading(_('Discount Effectiveness'));

if (empty($data)) {
    if ($period_valid)
        display_note(_('No discount programs found. Enable discount programs (Phase 4) to see usage data.'));
} else {
    start_table(TABLESTYLE, "width='100%'");
    table_header(array(_('Program Name'), _('Type'), _('Usage Count'), _('Total Discount'), _('Avg Discount')));

    $total_usage    = 0;
    $total_discount = 0;
    $k = 0;
    foreach ($data as $row) {
        alt_table_row_color($k);
        label_cell($row['program_name']);
        label_cell(ucfirst($row['program_type']));
        label_cell((int)$row['usage_count'], 'align=right');
        amount_cell($row['total_discount']);
        $avg = $row['usage_count'] > 0 ? $row['total_discount'] / $row['usage_count'] : 0;
        amount_cell($avg);
        end_row();
        $total_usage    += $row['usage_count'];
        $total_discount += $row['total_discount'];
    }

    // Totals row
    start_row();
    label_cell('<strong>'._('Total').'</strong>');
    label_cell('');
    label_cell('<strong>'.(int)$total_usage.'</strong>', 'align=right');
    amount_cell($total_discount);
    $grand_avg = $total_usage > 0 ? $total_discount / $total_usage : 0;
    amount_cell($grand_avg);
    end_row();

    end_table(1);
}

end_form();
end_page();
