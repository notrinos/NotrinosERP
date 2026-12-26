<?php

namespace Notrinos\Inventory;

/** Drug (DSCSA) and food (FSMA 204) records of goods receipts. */
final class RegulatedReceipts
{
    /**
     * Record what a new receipt brought in: one drug record per serial number or lot, one food event per lot.
     *
     * @param int    $grn_no      Goods receipt number
     * @param string $date        Receipt date in database format
     * @param int    $supplier_id Supplier
     * @param string $loc_code    Location the goods arrived at
     */
    public static function record($grn_no, $date, $supplier_id, $loc_code): void
    {
        $drugs = get_company_pref('dscsa_enabled');
        $food = get_company_pref('fsma204_enabled');
        if (!$drugs && !$food)
            return;
        self::load();
        if ($drugs)
            generate_dscsa_grn_transaction_info($grn_no, $date, $supplier_id);
        if (!$food)
            return;
        $lots = db_query("SELECT b.stock_id, b.id AS batch_id, b.batch_no, i.units, SUM(m.quantity) AS received
            FROM ".TB_PREF."batch_movements m JOIN ".TB_PREF."stock_batches b ON b.id=m.batch_id
            JOIN ".TB_PREF."stock_master i ON i.stock_id=b.stock_id
            WHERE m.trans_type=".ST_SUPPRECEIVE." AND m.trans_no=".(int)$grn_no."
            GROUP BY b.stock_id, b.id, b.batch_no, i.units ORDER BY b.id", 'could not read the lots of the receipt');
        while ($lot = db_fetch($lots))
            auto_fsma_receiving_event($grn_no, $lot['stock_id'], $lot['batch_id'], $lot['batch_no'], round($lot['received'], 6), $lot['units'],
                $supplier_id, $loc_code, $date);
    }

    /**
     * Correct the records of a receipt that is voided. The first records stay. This does not depend on today's settings.
     *
     * @param int $grn_no Goods receipt number
     */
    public static function reverse($grn_no): void
    {
        $no = (int)$grn_no;
        $drugs = self::rows("SELECT * FROM ".TB_PREF."dscsa_transactions WHERE grn_id=".$no." AND transaction_type='sale' ORDER BY id");
        $food = self::rows("SELECT * FROM ".TB_PREF."fsma_tracking_events WHERE event_type='receiving' AND reference_type='grn' AND reference_id=".$no." ORDER BY id");
        if (!$drugs && !$food)
            return;
        self::load();
        foreach ($drugs as $row)
            _create_dscsa_transaction('return', null, $no, $row['stock_id'], $row['serial_id'], $row['batch_id'], $row['ndc'], $row['serial_no'],
                $row['lot_number'], $row['expiry_date'], $row['receiver_name'], $row['receiver_license'], $row['sender_name'], $row['sender_license'], date('Y-m-d'));
        foreach ($food as $row)
            add_fsma_tracking_event('receiving', $row['stock_id'], $row['batch_id'], $row['lot_code'], array(
                'quantity' => -$row['quantity'],
                'unit_of_measure' => $row['unit_of_measure'],
                'reference_type' => 'grn',
                'reference_id' => $no,
                'trading_partner_type' => $row['trading_partner_type'],
                'trading_partner_id' => $row['trading_partner_id'],
                'trading_partner_name' => $row['trading_partner_name'],
                'loc_code' => $row['loc_code'],
                'location_description' => $row['location_description'],
                'notes' => _('Goods receipt voided.'),
            ));
    }

    /** All rows of a query. */
    private static function rows($sql): array
    {
        $rows = array();
        $result = db_query($sql, 'could not read the regulatory records of the receipt');
        while ($row = db_fetch($result))
            $rows[] = $row;
        return $rows;
    }

    /** Load the writers of both record types. */
    private static function load(): void
    {
        $inventory = dirname(__DIR__, 2).'/inventory/includes/';
        foreach (array('db/regulatory_compliance_db', 'gs1_standards', 'regulatory_dscsa', 'regulatory_fsma204') as $file)
            include_once $inventory.$file.'.inc';
    }
}
