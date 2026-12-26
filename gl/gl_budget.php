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
$page_security = 'SA_BUDGETENTRY';
$path_to_root = '..';
$help_context = 'General Ledger'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');

add_js_file('budget.js');

page(_($help_context = 'Budget Entry'));

include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/gl/includes/gl_db.inc');
include_once($path_to_root.'/includes/tracking/tracking_budget_basis.inc');
include_once($path_to_root.'/includes/data_checks.inc');
include_once($path_to_root.'/admin/db/fiscalyears_db.inc');
include_once($path_to_root.'/admin/db/fiscal_years_entity.inc');

check_db_has_gl_account_groups(_('There are no account groups defined. Please define at least one account group before entering accounts.'));

// DIM-BUD-001: same-scope drilldown from the reports pre-selects the account, fiscal year and exact coordinates.
foreach (array('account', 'fyear', 'dim1', 'dim2') as $drill_key)
	if (!isset($_POST[$drill_key]) && isset($_GET[$drill_key]) && is_string($_GET[$drill_key]) && preg_match('/^[A-Za-z0-9_.-]{1,15}$/D', $_GET[$drill_key]))
		$_POST[$drill_key] = $_GET[$drill_key];

// A code that is not in the chart selects no account: say so, instead of showing or saving the first account.
if (isset($_POST['account']) && $_POST['account'] !== '' && !isset($_POST['delete'])
	&& (!is_string($_POST['account']) || !chart_master_entity::find($_POST['account']))) {
	display_error(sprintf(_('The ledger account %s does not exist. Nothing was saved.'), is_string($_POST['account']) ? htmlspecialchars($_POST['account']) : ''));
	unset($_POST['account'], $_POST['add'], $_POST['update']);
	$Ajax->activate('_page_body');
}

//-------------------------------------------------------------------------------------

if (isset($_POST['add']) || isset($_POST['delete'])) {
	$budget_saved = is_string(get_post('begin')) && is_string(get_post('end'))
		&& is_date($_POST['begin']) && is_date($_POST['end'])
		&& date1_greater_date2($_POST['end'], $_POST['begin']) && begin_transaction();

	for ($i = 0, $da = $_POST['begin']; $budget_saved && date1_greater_date2($_POST['end'], $da); $i++) {
		if (isset($_POST['add']))
			$budget_saved = add_update_gl_budget_trans($da, $_POST['account'], $_POST['dim1'], $_POST['dim2'], input_num('amount'.$i));
		else
			$budget_saved = delete_gl_budget_trans($da, $_POST['account'], $_POST['dim1'], $_POST['dim2']);
		$da = add_months($da, 1);
	}
	if ($budget_saved) $budget_saved = commit_transaction();
	if (!$budget_saved) {
		cancel_transaction();
		display_error(_('The Budget could not be saved or deleted. Reload and check the selected tracking values and retained history.'));
	}

	elseif (isset($_POST['add']))
		display_notification_centered(_('The Budget has been saved.'));
	else
		display_notification_centered(_('The Budget has been deleted.'));

	$Ajax->activate('budget_tbl');
}
if (isset($_POST['submit']) || isset($_POST['update']))
	$Ajax->activate('budget_tbl');

//-------------------------------------------------------------------------------------

start_form();

if (db_has_gl_accounts()) {
	$dim = get_company_pref('use_dimension');
	start_table(TABLESTYLE2);
	fiscalyears_list_row(_('Fiscal Year:'), 'fyear', null);
	gl_all_accounts_list_row(_('Account Code:'), 'account', null);
	if (!isset($_POST['dim1']))
		$_POST['dim1'] = 0;
	if (!isset($_POST['dim2']))
		$_POST['dim2'] = 0;
	if ($dim == 2) {
		dimensions_list_row(dimension_axis_label_html(1), 'dim1', $_POST['dim1'], true, null, false, 1);
		dimensions_list_row(dimension_axis_label_html(2), 'dim2', $_POST['dim2'], true, null, false, 2);
	}
	elseif ($dim == 1) {
		dimensions_list_row(dimension_axis_label_html(1), 'dim1', $_POST['dim1'], true, null, false, 1);
		hidden('dim2', 0);
	}
	else {
		hidden('dim1', 0);
		hidden('dim2', 0);
	}
	submit_row('submit', _('Get'), true, '', '', true);
	end_table(1);
	// DIM-BUD-002: this page edits the live budget only; say so when the reports compare against an approved version.
	$fyear_note = fiscal_year_entity::find($_POST['fyear']);
	if ($fyear_note)
		foreach (dimension_budget_version_source_labels($fyear_note['begin'], $fyear_note['end']) as $label)
			display_note($label.' '._('Changes made here affect the live budget entry only.'), 0, 1);
	div_start('budget_tbl');
	start_table(TABLESTYLE);
	$showdims = (($dim == 1 && $_POST['dim1'] == 0) ||
		($dim == 2 && $_POST['dim1'] == 0 && $_POST['dim2'] == 0));
	if ($showdims)
		$th = array(_('Period'), _('Amount'), _('Dim. incl.'), _('Last Year'));
	else
		$th = array(_('Period'), _('Amount'), _('Last Year'));
	table_header($th);
	$year = $_POST['fyear'];
	if (get_post('update') == '') {
		$fyear = fiscal_year_entity::find($year);
		$_POST['begin'] = sql2date($fyear['begin']);
		$_POST['end'] = sql2date($fyear['end']);
	}
	hidden('begin');
	hidden('end');
	$total = $btotal = $ltotal = 0;
	for ($i = 0, $date_ = $_POST['begin']; date1_greater_date2($_POST['end'], $date_); $i++) {
		start_row();
		if (get_post('update') == '' && (!isset($budget_saved) || $budget_saved))
			$_POST['amount'.$i] = number_format2(get_only_budget_trans_from_to(
				$date_, $date_, $_POST['account'], $_POST['dim1'], $_POST['dim2']), 0);

		label_cell($date_);
		amount_cells(null, 'amount'.$i, null, 15, null, 0);
		if ($showdims) {
			// DIM-BUD-001: the all-Dimensions month basis never adds a company aggregate and its detail rows.
			$month_begin = substr(date2sql($date_), 0, 8).'01';
			$all_dims = dimension_budget_report_amount($_POST['account'], 0, 0, $month_begin, dimension_budget_month_end($month_begin));
			label_cell($all_dims['available'] ? number_format2($all_dims['amount'], 0) : '-', 'nowrap align=right');
			$btotal += $all_dims['amount'];
		}
		$lamount = get_gl_trans_from_to(add_years($date_, -1), add_years(end_month($date_), -1), $_POST['account'], $_POST['dim1'], $_POST['dim2']);
		$total += input_num('amount'.$i);
		$ltotal += $lamount;
		label_cell(number_format2($lamount, 0), 'nowrap align=right');
		$date_ = add_months($date_, 1);
		end_row();
	}
	start_row();
	label_cell('<b>'._('Total').'</b>');
	label_cell(number_format2($total, 0), 'align=right style="font-weight:bold"', 'Total');
	if ($showdims)
		label_cell('<b>'.number_format2($btotal, 0).'</b>', 'nowrap align=right');
	label_cell('<b>'.number_format2($ltotal, 0).'</b>', 'nowrap align=right');
	end_row();
	end_table(1);
	div_end();
	submit_center_first('update', _('Update'), '', null);
	submit('add', _('Save'), true, '', 'default');
	submit_center_last('delete', _('Delete'), '', true);
}
end_form();

end_page();

