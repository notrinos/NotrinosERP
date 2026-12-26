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

$page_security = 'SA_PURCHREPORT';
$path_to_root = '../..';

$help_context = 'Purchases'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/purchasing/includes/purchasing_db.inc');

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page(_($help_context = 'Purchase Price Variance'), false, false, '', $js);

$period = \Notrinos\Purchasing\InquiryDates::period('date_from', 'date_to');
$variance_rows = $period['valid'] ? get_price_variance_report($period['from'], $period['to'], 0) : array();
$savings_summary = summarize_price_variance($variance_rows);
$variance_rows = array_slice($variance_rows, 0, 200);
if (isset($_POST['RefreshVariance']))
	$Ajax->activate('_page_body');

start_form();

start_table(TABLESTYLE_NOBORDER);
start_row();
date_cells(_('From:'), 'date_from');
date_cells(_('To:'), 'date_to');
submit_cells('RefreshVariance', _('Apply Filter'), '', _('Refresh purchase variance report'), 'default');
end_row();
end_table(1);

start_outer_table();
table_section(1);
label_row(_('Total Savings:'), price_format($savings_summary['total_savings']));
label_row(_('Total Overspend:'), price_format($savings_summary['total_overspend']));
table_section(2);
label_row(_('Net Variance:'), price_format($savings_summary['total_variance']));
label_row(_('Variance Lines:'), (int)$savings_summary['line_count']);
end_outer_table(2);

display_heading(_('Price Variance Details'));
display_note(_('Prices are averages weighted by quantity, in the currency of the supplier. Total variances are in the company currency at the rate of each invoice.'), 0, 1);
start_table(TABLESTYLE, "width='100%'");
table_header(array(
	_('Supplier'),
	_('Item'),
	_('Actual Avg Price'),
	_('Reference Avg Price'),
	_('Variance per Unit'),
	_('Variance %'),
	_('Quantity'),
	_('Total Variance')
));

$k = 0;
foreach ($variance_rows as $row) {
	alt_table_row_color($k);
	label_cell($row['supp_name'] . ($row['curr_code'] != '' ? ' (' . $row['curr_code'] . ')' : ''));
	label_cell($row['stock_id'] . ' - ' . $row['item_description']);
	amount_cell((float)$row['avg_actual_price']);
	amount_cell((float)$row['avg_reference_price']);
	amount_cell((float)$row['avg_variance_amount']);
	label_cell(number_format2((float)$row['avg_variance_pct'], 2) . '%', 'align=right');
	qty_cell((float)$row['total_quantity'], false, get_qty_dec($row['stock_id']));
	amount_cell((float)$row['total_variance']);
	end_row();
}
if ($period['valid'] && !$variance_rows)
	label_row('', _('No price variance rows were found for the selected period.'), 'colspan=8 align=center');
end_table(1);

end_form();
end_page();
