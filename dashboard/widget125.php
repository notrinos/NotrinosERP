<?php

include_once($path_to_root.'/sales/includes/db/sales_analytics_db.inc');

$widget = new Widget();
$widget->setTitle(_('Revenue Trend (6 Months)'));
$widget->Start();

if ($widget->checkSecurity('SA_SALESDASHBOARD')) {
    $trend = get_revenue_trend('monthly', 6);

    if (count($trend) > 0) {
        echo "<table class='dashboard-mini-table'>";
        echo "<thead><tr><th>"._('Period')."</th><th>"._('Revenue')."</th><th>"._('Invoices')."</th></tr></thead>";
        echo "<tbody>";
        foreach ($trend as $row) {
            echo "<tr>";
            echo "<td>".htmlspecialchars($row['period'], ENT_QUOTES, 'UTF-8')."</td>";
            echo "<td class='right'>".price_format($row['revenue'])."</td>";
            echo "<td class='right'>".number_format($row['count'], 0)."</td>";
            echo "</tr>";
        }
        echo "</tbody></table>";
    } else {
        echo "<div class='no-data'>"._('No revenue in the last 6 months.')."</div>";
    }
}

$widget->End();
