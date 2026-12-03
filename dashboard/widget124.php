<?php

include_once($path_to_root.'/sales/includes/db/sales_analytics_db.inc');

$widget = new Widget();
$widget->setTitle(_('Revenue vs Last Month'));
$widget->Start();

if ($widget->checkSecurity('SA_SALESDASHBOARD')) {
    $change = get_month_to_date_revenue_change();
    if ($change['previous'] > 0)
        $value = ($change['change_pct'] >= 0 ? '+' : '').number_format($change['change_pct'], 1).'%';
    else
        $value = '-';
    render_dashboard_small_stat_card(_('Same Days Last Month'), $value,
        $change['change_pct'] >= 0 ? 'trending-up' : 'trending-down', $change['change_pct'] >= 0 ? 'success' : 'danger');
}

$widget->End();
