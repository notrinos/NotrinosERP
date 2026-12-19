<?php
/*
	Headcount: active employees of the signed-in company on one date, shown on screen only,
	as the company total or by department, employment type or both. Each view runs its own
	bounded query (small groups hidden, every query logged); export and drill-down stay off.
	The four earlier headcount pages forward here with their view chosen.
*/
$page_security = 'SA_HRMREPORTS';
$path_to_root = '../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/hrm/includes/hrm_constants.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_analytics_headcount_db.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_analytics_department_headcount_db.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_analytics_employment_type_headcount_db.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_analytics_department_employment_type_headcount_db.inc');

/**
 * Lists the ways the headcount can be shown, keyed by the value of the Show by list.
 *
 * @return array<string,string> View key => translated label.
 */
function headcount_view_options() {
	return array(
		'total' => _('Company total'),
		'department' => _('Department'),
		'employment_type' => _('Employment type'),
		'department_employment_type' => _('Department and employment type'),
	);
}

/**
 * Returns the view the user asked for (posted list first, then the address), or the company total.
 *
 * @return string A key of headcount_view_options().
 */
function headcount_requested_view() {
	$requested = isset($_POST['show_by']) ? $_POST['show_by'] : (isset($_GET['show_by']) ? $_GET['show_by'] : '');
	return is_string($requested) && array_key_exists($requested, headcount_view_options()) ? $requested : 'total';
}

/**
 * Returns the translated name of a fixed HRM employment type code.
 *
 * @param string $code Employment type code from the headcount result.
 * @return string Display name, or the code itself when it is not a known code.
 */
function headcount_employment_type_name($code) {
	$names = array('permanent' => _('Permanent'), 'contract' => _('Contract'), 'probation' => _('Probation'), 'intern' => _('Intern'),
		'part_time' => _('Part-time'), 'other' => _('Other / legacy code'));
	return isset($names[$code]) ? $names[$code] : $code;
}

/**
 * Runs the bounded headcount query of one view. Export and drill-down are always requested as false.
 *
 * @param string      $view      A key of headcount_view_options().
 * @param string      $as_of_utc End of the chosen day, 'Y-m-d 23:59:59'.
 * @param string|null $error     Receives the refusal reason.
 * @return array|false The query result, or false when it was refused.
 */
function headcount_run_view($view, $as_of_utc, &$error) {
	if ($view === 'department')
		return hrm_anl_001_execute_department_headcount($as_of_utc, HRM_ANL_001_DEPARTMENT_HEADCOUNT_PURPOSE, false, false, $error);
	if ($view === 'employment_type')
		return hrm_anl_001_execute_employment_type_headcount($as_of_utc, HRM_ANL_001_EMPLOYMENT_TYPE_HEADCOUNT_PURPOSE, false, false, $error);
	if ($view === 'department_employment_type')
		return hrm_anl_001_execute_department_employment_type_headcount($as_of_utc, HRM_ANL_001_DEPARTMENT_EMPLOYMENT_TYPE_HEADCOUNT_PURPOSE, false, false,
			$error);
	return hrm_anl_001_execute_headcount_metric($as_of_utc, HRM_ANL_001_HEADCOUNT_PURPOSE, false, false, $error);
}

/**
 * Prints the result cells shared by every view: the count (or Suppressed), its unit and the suppression text.
 *
 * @param array  $row         One result row (or the company total result).
 * @param string $reason_key  Key of the suppression text in $row.
 * @return void
 */
function headcount_value_cells($row, $reason_key) {
	if (!empty($row['suppressed']))
		label_cell(_('Suppressed'));
	else
		label_cell(htmlspecialchars((string)$row['value'], ENT_QUOTES, 'UTF-8'));
	label_cell(htmlspecialchars((string)$row['unit_code'], ENT_QUOTES, 'UTF-8'));
	label_cell(htmlspecialchars((string)$row[$reason_key], ENT_QUOTES, 'UTF-8'));
}

page(_($help_context = 'Headcount'));
if (!function_exists('get_company_pref') || version_compare((string)get_company_pref('version_id', true), '1.0.926', '<')) {
	display_error(_('Headcount is not enabled until database version 1.0.926.'));
	end_page();
	exit;
}

$view = headcount_requested_view();
$result = false;
$error = null;
$action = isset($_POST['anl_action']) ? (string)$_POST['anl_action'] : '';
if ($action !== '' && !check_csrf_token()) {
	display_error(_('Invalid CSRF token.'));
} elseif ($action === 'run') {
	$as_at = isset($_POST['as_at_date']) ? (string)$_POST['as_at_date'] : '';
	if (!is_date($as_at)) {
		display_error(_('A valid as-at date is required.'));
	} else {
		$result = headcount_run_view($view, date2sql($as_at).' 23:59:59', $error);
		if ($result === false)
			display_error(_('The headcount query was refused: ').$error);
	}
}

display_note(_('Active employees of the signed-in company on the chosen date, shown on screen only. The counts use the headcount definition two users approved and are checked against the source records. A group smaller than five is hidden and every query is logged. Employee detail, export and drill-down are not available.'),
	0, 1);

start_form();
hidden('_token', ensure_csrf_token());
hidden('anl_action', 'run');
start_table(TABLESTYLE2);
date_row(_('As at date:'), 'as_at_date', isset($_POST['as_at_date']) ? $_POST['as_at_date'] : Today());
array_selector_row(_('Show by:'), 'show_by', $view, headcount_view_options());
end_table(1);
submit_center('run_headcount', _('Show Headcount'));
end_form();

if (is_array($result)) {
	if ($view === 'total') {
		start_table(TABLESTYLE, "width='70%'");
		table_header(array(_('Metric'), _('As of UTC'), _('Result'), _('Unit'), _('Suppression band')));
		start_row();
		label_cell(htmlspecialchars((string)$result['metric_key'], ENT_QUOTES, 'UTF-8'));
		label_cell(htmlspecialchars((string)$result['as_of_utc'], ENT_QUOTES, 'UTF-8'));
		headcount_value_cells($result, 'cohort_size_band_code');
		end_row();
		end_table(1);
	} else {
		$by_department = $view !== 'employment_type';
		$by_type = $view !== 'department';
		$headers = array();
		if ($by_department)
			$headers[] = _('Department');
		if ($by_type)
			$headers[] = _('Employment Type');
		start_table(TABLESTYLE, "width='85%'");
		table_header(array_merge($headers, array(_('Result'), _('Unit'), _('Suppression'))));
		foreach ($result['rows'] as $row) {
			start_row();
			if ($by_department)
				label_cell(htmlspecialchars((string)$row['department_name'], ENT_QUOTES, 'UTF-8'));
			if ($by_type)
				label_cell(htmlspecialchars(headcount_employment_type_name((string)$row['employment_type_code']), ENT_QUOTES, 'UTF-8'));
			headcount_value_cells($row, 'suppression_reason');
			end_row();
		}
		end_table(1);
		if ($view === 'department')
			display_note(_('Groups are hidden together when needed, so that no hidden count can be worked out from the total.'));
		elseif ($view === 'employment_type')
			display_note(_('The five employment types and Other add up to the company total.'));
		else
			display_note(_('If any cell is below five, every non-zero cell is hidden, so that no cell can be worked out from the others. Row and column totals are not shown.'));
	}
	display_note(sprintf(_('Logged under snapshot ID %d and query audit ID %d.'), (int)$result['snapshot_id'], (int)$result['query_audit_id']));
}

end_page();
