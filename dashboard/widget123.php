<?php

include_once($path_to_root.'/sales/includes/db/sales_analytics_db.inc');

$widget = new Widget();
$widget->setTitle(_('Invoices This Month'));
$widget->Start();

if ($widget->checkSecurity('SA_SALESDASHBOARD')) {
    $month_start = date('Y-m-01');
    $month_end   = date('Y-m-t');
    render_dashboard_small_stat_card(_('Invoices (MTD)'), get_order_count($month_start, $month_end), 'file-text', 'primary');
}

$widget->End();
