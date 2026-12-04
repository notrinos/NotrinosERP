<?php
/**********************************************************************
	Copyright (C) NotrinosERP.
	Released under the terms of the GNU General Public License, GPL,
	as published by the Free Software Foundation, either version 3
	of the License, or (at your option) any later version.
***********************************************************************/

/**
 * Collect standalone reports and analytical inquiries from the current company menus.
 * Each destination still enforces its own access and data scope.
 */
function report_catalog_page_groups($applications)
{
	// Include analytical pages that the menus classify as inquiries.
	$analytical_inquiries = array(
		'gl/inquiry/gl_trial_balance.php' => null,
		'gl/inquiry/balance_sheet.php' => null,
		'gl/inquiry/profit_loss.php' => null,
		'hrm/inquiry/attendance_inquiry.php' => null,
		'hrm/inquiry/leave_balance_inquiry.php' => null,
		'hrm/inquiry/payroll_summary.php' => null,
		'hrm/inquiry/headcount.php' => null,
		'hrm/inquiry/department_cost.php' => null,
		'hrm/inquiry/loan_report.php' => null,
		'purchasing/inquiry/rep_purchase_spend.php' => null,
		'purchasing/inquiry/rep_purchase_variance.php' => null,
		'purchasing/inquiry/rep_vendor_performance.php' => null,
		'tracking/inquiry/cost_profit_explorer.php' => 'dimension_tracking_workspace',
		'tracking/inquiry/customer_economics.php' => 'dimension_customer_economics',
		'tracking/inquiry/missing_or_invalid_tracking.php' => 'dimension_exception_workspace',
		'tracking/inquiry/budget_alerts.php' => null,
	);
	$aggregates = report_access_aggregate_map();
	$groups = array();
	$seen = array();
	foreach ($applications as $application) {
		if (!$application->enabled)
			continue;
		foreach ($application->modules as $module) {
			foreach (array_merge($module->lappfunctions, $module->rappfunctions) as $entry) {
				$path = explode('?', $entry->link, 2)[0];
				$link = rtrim($entry->link, '?');
				if ($entry->label === '' || isset($seen[$link]) || $path === 'reporting/reports_main.php'
					|| !preg_match('~^(?:[\w-]+/)*[\w-]+\.php$~D', $path)
					|| ($entry->category !== MENU_REPORT && !array_key_exists($path, $analytical_inquiries))
					|| !user_check_access($entry->access))
					continue;

				$aggregate = $analytical_inquiries[$path] ?? null;
				if ($aggregate !== null && !report_access_check_all($aggregates[$aggregate]['areas'], 'workspace')['allowed'])
					continue;

				$seen[$link] = true;
				$separator = strpos($link, '?') === false ? '?' : '&';
				$groups[$application->name][] = array($entry->label, '../'.$link.$separator.'sel_app='.rawurlencode($application->id));
			}
		}
	}
	return $groups;
}

/** Render one set of report links, grouped by report class or application. */
function display_report_catalog_groups($groups)
{
	echo '<div class="report-catalog-groups">';
	foreach ($groups as $name => $entries) {
		echo '<section><h3 class="report-class-title">'.html_specials_encode(access_string($name, true)).'</h3>';
		foreach ($entries as list($label, $link))
			echo '<a class="report-link" href="'.html_specials_encode($link).'">'.html_specials_encode(access_string($label, true)).'</a>';
		echo '</section>';
	}
	echo '</div>';
}

/** List reports from the native selector and standalone pages without executing them. */
function display_report_catalog($reports, $applications)
{
	$registered_reports = array();
	foreach ($reports->ar_classes as $class_id => $name) {
		foreach ($reports->accessibleReports($class_id) as $report) {
			$link = 'reports_main.php?Class='.rawurlencode((string)$class_id).'&REP_ID='.rawurlencode((string)$report->id);
			$registered_reports[$name][] = array($report->name, $link);
		}
	}
	$report_pages = report_catalog_page_groups($applications);
	if (!$registered_reports && !$report_pages)
		display_note(_('Your role has no available reports.'), 0, 1);

	if ($registered_reports) {
		display_heading(_('Printable Reports'));
		display_report_catalog_groups($registered_reports);
	}
	if ($report_pages) {
		display_heading(_('Report and Analysis Pages'));
		display_report_catalog_groups($report_pages);
	}
}
