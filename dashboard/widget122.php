<?php

include_once($path_to_root.'/sales/includes/db/sales_analytics_db.inc');

$widget = new Widget();
$widget->setTitle(_('Commission Payable'));
$widget->Start();

if ($widget->checkSecurity('SA_SALESDASHBOARD')) {
    render_dashboard_small_stat_card(_('Commission Payable'), price_format(get_commission_payable()), 'user-check', 'default');
}

$widget->End();
