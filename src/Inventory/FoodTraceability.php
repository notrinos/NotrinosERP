<?php

namespace Notrinos\Inventory;

/** Shipping events of deliveries with food items under FSMA 204. */
final class FoodTraceability
{
    /**
     * Record what a delivery ships from each lot. After a change of the delivery only the difference is recorded.
     *
     * @param int    $delivery_no Delivery number
     * @param string $date        Delivery date in database format
     * @param int    $customer_id Customer
     * @param string $loc_code    Location the goods leave
     */
    public static function recordDelivery($delivery_no, $date, $customer_id, $loc_code): void
    {
        $lots = db_query("SELECT b.stock_id, b.id AS batch_id, b.batch_no, i.units, -SUM(m.quantity) AS shipped,
                (SELECT COALESCE(SUM(e.quantity), 0) FROM ".TB_PREF."fsma_tracking_events e WHERE e.event_type='shipping'
                    AND e.reference_type='delivery' AND e.reference_id=m.trans_no AND e.batch_id=b.id) AS recorded
            FROM ".TB_PREF."batch_movements m JOIN ".TB_PREF."stock_batches b ON b.id=m.batch_id
            JOIN ".TB_PREF."stock_master i ON i.stock_id=b.stock_id
            WHERE m.trans_type=".ST_CUSTDELIVERY." AND m.trans_no=".(int)$delivery_no."
            GROUP BY b.stock_id, b.id, b.batch_no, i.units, m.trans_no ORDER BY b.id", 'could not read the lots of the delivery');
        while ($lot = db_fetch($lots)) {
            $quantity = round($lot['shipped'] - $lot['recorded'], 6);
            if ($quantity != 0)
                auto_fsma_shipping_event($delivery_no, $lot['stock_id'], $lot['batch_id'], $lot['batch_no'], $quantity, $lot['units'],
                    $customer_id, $loc_code, $date);
        }
    }
}
