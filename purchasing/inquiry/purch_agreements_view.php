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

$page_security = 'SA_PURCHAGREEMENT';
$path_to_root = '../..';

$help_context = 'Purchases'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/ui/ui_lists.inc');
include_once($path_to_root . '/purchasing/includes/purchasing_db.inc');
include_once($path_to_root . '/includes/agreement_rules.inc');

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page(_($help_context = 'Purchase Agreements Inquiry'), false, false, '', $js);

$filter_supplier = get_post('filter_supplier', 0);
$filter_status = get_post('filter_status', '');
$filter_type = get_post('filter_type', '');
$dates = \Notrinos\Purchasing\InquiryDates::read('filter_date_from', 'filter_date_to', add_days(Today(), -user_transaction_days()));
$valid_dates = $dates['valid'];
if (isset($_POST['SearchAgreements']) || list_updated('filter_supplier'))
	$Ajax->activate('_page_body');

$agreements = !$valid_dates ? false : get_purch_agreements(
	$filter_supplier == ALL_TEXT ? 0 : (int)$filter_supplier,
	$filter_status,
	false,
	$filter_type,
	$dates['from'] !== '' ? date2sql($dates['from']) : '',
	$dates['to'] !== '' ? date2sql($dates['to']) : ''
);

$rows = array();
$status_summary = array();
while ($agreements && ($row = db_fetch($agreements))) {
	$rows[] = $row;
	if (!isset($status_summary[$row['status']])) {
		$status_summary[$row['status']] = array(
			'count' => 0,
			'total_committed' => 0,
			'total_received' => 0,
		);
	}

	$status_summary[$row['status']]['count']++;
	$status_summary[$row['status']]['total_committed'] += (float)$row['total_committed'];
	$status_summary[$row['status']]['total_received'] += (float)$row['total_received'];
}

$statuses = array('' => _('All Statuses')) + get_agreement_statuses();
$types = array('' => _('All Types')) + get_agreement_types();

\Notrinos\Core\AgreementReminders::show(ST_PURCHAGREEMENT);

start_form();

start_table(TABLESTYLE_NOBORDER);
start_row();
supplier_list_cells(_('Supplier:'), 'filter_supplier', $filter_supplier, true, true);
echo '<td>'.array_selector('filter_status', $filter_status, $statuses, array('class' => array('nosearch'))).'</td>';
echo '<td>'.array_selector('filter_type', $filter_type, $types, array('class' => array('nosearch'))).'</td>';
end_row();

start_row();
\Notrinos\Purchasing\InquiryDates::cells('filter_date_from', 'filter_date_to');
submit_cells('SearchAgreements', _('Apply Filter'), '', _('Filter agreements'), 'default');
echo '<td>';
	hyperlink_params($path_to_root . '/purchasing/purch_agreement_entry.php', _('New Purchase Agreement'), 'New=1&sel_app=AP');
echo '</td>';
end_row();
end_table(1);

if (!empty($status_summary)) {
	echo '<div style="display:flex;gap:10px;flex-wrap:wrap;margin:12px 0;">';
	foreach ($status_summary as $status => $summary) {
		echo '<div style="background:#fff;border:1px solid #ddd;border-left:4px solid ' . agreement_status_color($status) . ';padding:8px 14px;border-radius:4px;min-width:200px;">';
		echo '<div style="font-size:13px;color:#666;">' . htmlspecialchars($statuses[$status]) . '</div>';
		echo '<div style="font-size:18px;font-weight:bold;">' . (int)$summary['count'] . '</div>';
		echo '<div style="font-size:12px;color:#666;">' . _('Committed: ') . price_format($summary['total_committed']) . '</div>';
		echo '<div style="font-size:12px;color:#666;">' . _('Received: ') . price_format($summary['total_received']) . '</div>';
		echo '</div>';
	}
	echo '</div>';
}

start_table(TABLESTYLE_DATA, 'class="extra-height-data-table"');
table_header(array(
	_('Reference'),
	_('Type'),
	_('Status'),
	_('Supplier'),
	_('Start Date'),
	_('End Date'),
	_('Lines'),
	_('Remaining Qty'),
	_('Committed Total'),
	_('Ordered Total'),
	_('Received Total'),
	''
));

$pending_drafts = get_pending_agreement_drafts(ST_PURCHAGREEMENT);
$k = 0;
foreach ($rows as $row) {
	alt_table_row_color($k);
	label_cell('<a href="' . $path_to_root . '/purchasing/purch_agreement_entry.php?agreement_id=' . (int)$row['id'] . '&amp;sel_app=AP">' . htmlspecialchars($row['reference']) . '</a>');
	label_cell($types[$row['agreement_type']]);
	label_cell(agreement_status_badge($row['status'], $row['status'] === 'draft' && isset($pending_drafts[(int)$row['id']])));
	label_cell($row['supp_name']);
	label_cell(sql2date($row['date_start']));
	label_cell($row['date_end'] ? sql2date($row['date_end']) : '-');
	label_cell((int)$row['line_count'], 'align=right');
	qty_cell($row['remaining_qty']);
	amount_cell($row['total_committed']);
	amount_cell($row['total_ordered']);
	amount_cell($row['total_received']);
	echo '<td nowrap>';
	echo '<a href="' . $path_to_root . '/purchasing/purch_agreement_entry.php?agreement_id=' . (int)$row['id'] . '&amp;sel_app=AP">' . _('Open') . '</a>';
	echo '</td>';
	end_row();
}

if ($valid_dates && !$rows)
	label_row('', _('No purchase agreements matched the selected filters.'), 'colspan=12 align=center');

end_table(1);

end_form();
end_page();
