<?php

include_once($path_to_root.'/sales/includes/db/sales_analytics_db.inc');

$widget = new Widget();
$widget->setTitle(_('Top Products (MTD)'));
$widget->Start();

if ($widget->checkSecurity('SA_SALESDASHBOARD')) {
    $month_start = date('Y-m-01');
    $month_end   = date('Y-m-t');
    $top_products = get_top_products($month_start, $month_end, 5);

    if (count($top_products) > 0) {
        echo "<table class='dashboard-mini-table'>";
        echo "<thead><tr><th>"._('Product')."</th><th>"._('Qty')."</th><th>"._('Revenue')."</th></tr></thead>";
        echo "<tbody>";
        foreach ($top_products as $product) {
            echo "<tr>";
            echo "<td>".htmlspecialchars($product['name'], ENT_QUOTES, 'UTF-8')."</td>";
            echo "<td class='right'>".number_format($product['qty'], 2)."</td>";
            echo "<td class='right'>".price_format($product['revenue'])."</td>";
            echo "</tr>";
        }
        echo "</tbody></table>";
    } else {
        echo "<div class='no-data'>"._('No product sales this month.')."</div>";
    }
}

$widget->End();
