<?php

include_once($path_to_root.'/sales/includes/db/sales_analytics_db.inc');

$widget = new Widget();
$widget->setTitle(_('Quote Conversion'));
$widget->Start();

if ($widget->checkSecurity('SA_SALESDASHBOARD')) {
    $month_start = date('Y-m-01');
    $month_end   = date('Y-m-t');
    $conversion = get_quote_conversion_rate($month_start, $month_end);
    render_dashboard_small_stat_card(_('Quotes Converted (MTD)'), number_format($conversion['rate'], 1).'%', 'check-circle', 'success');
}

$widget->End();
