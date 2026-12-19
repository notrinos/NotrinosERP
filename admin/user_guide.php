<?php

// The guide contains only general instructions. Each workflow link has its own access requirements.
$page_security = 'SA_OPEN';
$path_to_root = '..';
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');

use Notrinos\Navigation\ModuleGuides;
use Notrinos\Payroll\PayrollPro;

add_access_extensions();
$applications = $_SESSION['App']->applications ?? array();
$guide = $_GET['guide'] ?? null;
$showPayrollPro = $guide === 'store' && isset($applications['store']) && PayrollPro::available();
$showCountryPacks = $showPayrollPro && (int)user_company() === 0 && PayrollPro::countryPacksEnabled();
$guides = array_intersect_key(ModuleGuides::catalog($showPayrollPro, $showCountryPacks), $applications);
foreach ($applications as $application_id => $application) {
	$module_guide = ModuleGuides::registeredGuide($application);
	if ($module_guide !== null)
		$guides[$application_id] = $module_guide;
}
$current = is_string($guide) ? ($guides[$guide] ?? null) : null;
if (!is_array($current))
	$current = null;

if ($guide !== null && $current === null)
	http_response_code(404);

$help_context = $current ? match ($guide) {
	'orders' => 'Quote to Cash',
	'AP' => 'Purchase to Payment',
	'stock' => 'Inventory Operations',
	'manuf' => 'Manufacturing',
	'assets' => 'Fixed Assets',
	'hrm' => 'Human Resources',
	'crm' => 'CRM',
	'system' => 'Setup',
	'store' => 'App Store',
	'GL' => 'General Ledger',
	default => 'Help',
} : 'Help';
$translate = ModuleGuides::translator();
page($current ? sprintf($translate(_('%s User Guide')), $translate($current[0])) : $translate(_('User Guides')));

if ($guide !== null && $current === null)
	display_note($translate(_('This guide is unavailable for the current company.')));

if ($current) {
	display_note(html_specials_encode($translate($current[1])));
	echo '<h3>'.html_specials_encode($translate(_('Workflow'))).'</h3><ul>';
	foreach ($current[2] as [$label, $target, $areas, $instruction]) {
		$link = html_specials_encode($translate($label));
		if (!array_filter((array)$areas, static fn($area) => !user_check_access($area))) {
			$href = $path_to_root.'/'.$target.(strpos($target, '?') === false ? '?' : '&').'sel_app='.rawurlencode($guide);
			$link = "<a href='".html_specials_encode($href)."'>".$link.'</a>';
		}
		echo '<li><strong>'.$link.'</strong><p>'.html_specials_encode($translate($instruction)).'</p></li>';
	}
	echo '</ul>';
} else {
	display_note($translate(_('Choose an application to see its workflow and links to the pages you can open.')));
}

echo '<h3>'.html_specials_encode($translate(_('Application guides'))).'</h3><ul>';
foreach ($applications as $application_id => $application) {
	if (!isset($guides[$application_id]))
		continue;
	$module_guide = $guides[$application_id];
	if (is_string($module_guide)) {
		echo "<li><a href='".html_specials_encode($path_to_root.'/'.$module_guide)."'>"
			.html_specials_encode($translate(access_string($application->name, true))).'</a></li>';
	} elseif ($application_id === $guide && $current) {
		echo "<li aria-current='page'>".html_specials_encode($translate($current[0])).'</li>';
	} else {
		echo "<li><a href='user_guide.php?guide=".rawurlencode($application_id)."'>"
			.html_specials_encode($translate($module_guide[0])).'</a></li>';
	}
}
echo '</ul>';

end_page();
