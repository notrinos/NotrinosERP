<?php

namespace Notrinos\Manufacturing;

use RuntimeException;

/** Read planning data within the current ERP company and maintain item routing metadata. */
final class MaterialPlanData
{
    /** Open stock, sales demand, purchase receipts, and released manufacturing orders. */
    public static function run(string $today, string $through, array $capacity): array
    {
        $items = [];
        foreach (self::rows('SELECT stock_id, mb_flag, inactive, lead_time_days, custom_data FROM '.TB_PREF
            ."stock_master WHERE mb_flag IN ('B','M')") as $row) {
            $items[$row['stock_id']] = [
                'type' => $row['mb_flag'], 'inactive' => (bool) $row['inactive'],
                'lead' => max(0, (int) $row['lead_time_days']), 'routing' => self::routing($row['custom_data']),
            ];
        }
        $bom = [];
        foreach (self::rows('SELECT parent, component item, loc_code location, quantity FROM '.TB_PREF
            .'bom WHERE quantity > 0 ORDER BY parent, id') as $row) {
            $bom[$row['parent']][] = $row;
        }
        $stock = [];
        $orders = [];
        foreach (self::rows('SELECT m.stock_id item, m.loc_code location, GREATEST(m.tran_date, ?) date,
            SUM(m.qty) quantity FROM '.TB_PREF.'stock_moves m LEFT JOIN '.TB_PREF.'voided v
                ON v.type=m.type AND v.id=m.trans_no
            WHERE v.id IS NULL AND m.tran_date <= ?
            GROUP BY m.stock_id, m.loc_code, GREATEST(m.tran_date, ?)', [$today, $through, $today]) as $row) {
            $quantity = (float) $row['quantity'];
            if ($row['date'] === $today) {
                $stock[$row['item']][$row['location']] = $quantity;
            } elseif ($quantity !== 0.0) {
                $orders[] = ['quantity' => abs($quantity), 'kind' => $quantity < 0 ? 'demand' : 'receipt'] + $row;
            }
        }
        foreach (self::rows('SELECT d.stk_code item, s.from_stk_loc location, s.delivery_date date,
                SUM(d.quantity-d.qty_sent) quantity FROM '.TB_PREF.'sales_order_details d
            JOIN '.TB_PREF.'sales_orders s ON s.order_no=d.order_no AND s.trans_type=d.trans_type
            WHERE s.trans_type=? AND s.delivery_date <= ? AND d.quantity > d.qty_sent AND d.drop_ship=0
            GROUP BY d.stk_code, s.from_stk_loc, s.delivery_date', [ST_SALESORDER, $through]) as $row) {
            $orders[] = ['kind' => 'demand'] + $row;
        }
        foreach (self::rows('SELECT d.item_code item, p.into_stock_location location, d.delivery_date date,
                SUM(d.quantity_ordered-d.quantity_received) quantity FROM '.TB_PREF.'purch_order_details d
            JOIN '.TB_PREF.'purch_orders p ON p.order_no=d.order_no
            WHERE d.delivery_date <= ? AND d.quantity_ordered > d.quantity_received AND p.drop_ship=0
            GROUP BY d.item_code, p.into_stock_location, d.delivery_date', [$through]) as $row) {
            $orders[] = ['kind' => 'receipt'] + $row;
        }
        foreach (self::rows('SELECT stock_id item, loc_code location, required_by date, units_reqd-units_issued quantity,
                units_issued FROM '.TB_PREF.'workorders
            WHERE required_by <= ? AND released AND NOT closed AND units_reqd > units_issued', [$through]) as $row) {
            $orders[] = ['kind' => 'work', 'setup' => (float) $row['units_issued'] <= 0] + $row;
        }
        foreach (self::rows('SELECT r.stock_id item, r.loc_code location, w.released_date date,
                SUM(r.units_req*w.units_reqd-r.units_issued) quantity FROM '.TB_PREF.'wo_requirements r
            JOIN '.TB_PREF.'workorders w ON w.id=r.workorder_id
            WHERE w.released AND NOT w.closed AND w.released_date <= ? AND r.units_req*w.units_reqd > r.units_issued
            GROUP BY r.stock_id, r.loc_code, w.released_date', [$through]) as $row) {
            $orders[] = ['kind' => 'demand'] + $row;
        }
        return MaterialPlan::calculate($today, $through, $items, $bom, $stock, $orders, $capacity);
    }

    /** Return the current work centres for routing entry and capacity review. */
    public static function centres(): array
    {
        return iterator_to_array(self::rows('SELECT id, name, inactive FROM '.TB_PREF.'workcentres ORDER BY name, id'));
    }

    /** Load planning operations for an active manufactured item. */
    public static function itemRouting(string $code): array
    {
        foreach (self::rows('SELECT custom_data FROM '.TB_PREF."stock_master WHERE stock_id=? AND mb_flag='M' AND NOT inactive", [$code]) as $row) {
            return self::routing($row['custom_data']);
        }
        return [];
    }

    /** Store validated operations atomically in the item metadata, preserving the other owners' fields. */
    public static function saveRouting(string $code, array $operations, string $revision): bool
    {
        if (!begin_transaction()) {
            return false;
        }
        try {
            $item = db_query_params('SELECT custom_data FROM '.TB_PREF
                ."stock_master WHERE stock_id=? AND mb_flag='M' AND NOT inactive FOR UPDATE", [$code]);
            $current = $item ? db_fetch_assoc($item) : false;
            $currentRoute = self::routing($current['custom_data'] ?? '{}');
            if (!$current || !hash_equals(self::revision($currentRoute), $revision)) {
                return false;
            }
            if (!db_query('UPDATE '.TB_PREF.'stock_master SET custom_data=JSON_SET(custom_data,
                \'$.manufacturing_routing\', JSON_EXTRACT('.db_escape_json($operations).', \'$\')) WHERE stock_id='.db_escape($code))) {
                return false;
            }
            if (!commit_transaction()) {
                return false;
            }
            $committed = true;
            return true;
        } finally {
            if (empty($committed)) {
                cancel_transaction();
            }
        }
    }

    /** Produce a revision token from the displayed operations. */
    public static function revision(array $route): string
    {
        return hash('sha256', json_encode($route, JSON_THROW_ON_ERROR));
    }

    /** Decode the planning-only item metadata owned by Manufacturing. */
    private static function routing(string $metadata): array
    {
        $data = json_decode($metadata, true, 32, JSON_THROW_ON_ERROR);
        return $data['manufacturing_routing'] ?? [];
    }

    /** Use the native company connection and fail the plan if any source read fails. */
    private static function rows(string $sql, array $parameters = []): iterable
    {
        $result = db_query_params($sql, $parameters);
        if (!$result) {
            throw new RuntimeException('Material plan source could not be read.');
        }
        while ($row = db_fetch_assoc($result)) {
            yield $row;
        }
    }
}
