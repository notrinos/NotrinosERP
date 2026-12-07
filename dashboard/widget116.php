<?php

$widget = new Widget();
$widget->setTitle(_('Open Quotations'));
$widget->Start();

if ($widget->checkSecurity('SA_SALESDASHBOARD')) {
    // Count all open quotations (sales type 32), excluding those with matching
    // sales orders (type 30) that share the same reference or have been converted
    $value = dashboard_count_open_quotations();
    render_dashboard_small_stat_card(_('Open Quotes'), $value, 'file-text', 'info');
}

$widget->End();
