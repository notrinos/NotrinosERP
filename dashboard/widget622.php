<?php
/**
 * DIM-BUD-004: dashboard tile with the number of cost budgets at or above their warning threshold (below the limit).
 */
include_once dirname(__DIR__).'/includes/tracking/tracking_budget_alert.inc';

$widget = new Widget();
$widget->setTitle(_('Budgets at the warning level'));
$widget->Start();

if ($widget->checkSecurity('SA_DIMTRANSVIEW')) {
	$alerts = dimension_alert_evaluate(0);
	Widget::$refused = $alerts['state'] === 'denied';
	if ($alerts['state'] === 'available')
		render_dashboard_small_stat_card(_('Budgets at the warning level'), (int)$alerts['counts']['warning'], 'activity', 'warning');
	else
		echo '<p>'.dimension_html_text(dimension_alert_state_note($alerts)).'</p>';
}

$widget->End();
