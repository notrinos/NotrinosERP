<?php

namespace Notrinos\Inventory;

/**
 * Opposite drug (DSCSA) and food (FSMA 204) records for goods that come back or go back.
 *
 * The first records always stay. A correction depends on them and not on today's settings.
 */
final class RegulatedCorrections
{
    /** Reference of a food event that belongs to goods returned to the supplier, by transaction type. */
    private const RETURNS = array(ST_SUPPCREDIT => 'supplier_credit', ST_INVADJUST => 'supplier_return');

    /**
     * Correct what a voided or changed delivery no longer ships. Call it after its goods went back to stock.
     *
     * @param int $delivery_no Delivery number
     */
    public static function delivery($delivery_no): void
    {
        $no = (int)$delivery_no;
        $note = sprintf(_('Delivery %d voided or changed.'), $no);
        $last = array();
        foreach (self::rows("SELECT * FROM ".TB_PREF."dscsa_transactions WHERE delivery_id=".$no." AND transaction_type IN ('sale','return') ORDER BY id") as $row)
            $last[(int)$row['serial_id'].'/'.(int)$row['batch_id']] = $row;
        foreach ($last as $row) {
            if ($row['transaction_type'] !== 'sale')
                continue;
            $shipped = $row['serial_id'] ? "SELECT 1 AS found FROM ".TB_PREF."serial_numbers WHERE id=".(int)$row['serial_id']." AND delivery_id=".$no
                : "SELECT 1 AS found FROM ".TB_PREF."batch_movements WHERE trans_type=".ST_CUSTDELIVERY." AND trans_no=".$no." AND batch_id=".(int)$row['batch_id']
                    ." HAVING SUM(quantity)<-0.000001";
            if (!self::rows($shipped))
                self::drug($row, 'return', $note);
        }
        foreach (self::foodBalances('shipping', 'delivery', $no) as $row) {
            $shipped = self::rows("SELECT COALESCE(-SUM(quantity),0) AS quantity FROM ".TB_PREF."batch_movements WHERE trans_type=".ST_CUSTDELIVERY
                ." AND trans_no=".$no." AND batch_id=".(int)$row['batch_id']);
            $too_much = round($row['balance'] - $shipped[0]['quantity'], 6);
            if ($too_much > 0)
                self::food($row, -$too_much, 'delivery', $no, $note);
        }
    }

    /**
     * Record goods that went back to their supplier. The lots and serial numbers come from the movements of the document.
     *
     * @param int $trans_type ST_SUPPCREDIT for a supplier credit, ST_INVADJUST for a completed supplier return
     * @param int $trans_no   Document number
     */
    public static function returnToSupplier($trans_type, $trans_no): void
    {
        $no = (int)$trans_no;
        $text = (int)$trans_type === ST_SUPPCREDIT ? _('Returned to the supplier with credit %d.') : _('Returned to the supplier with adjustment %d.');
        foreach (self::units($trans_type, $no) as $serial_id)
            if (($row = self::lastReceipt('serial_id='.$serial_id)) && $row['transaction_type'] === 'sale')
                self::drug($row, 'return', sprintf($text, $no));
        foreach (self::lots($trans_type, $no) as $batch_id => $quantity) {
            if ($quantity >= 0)
                continue;
            if ($row = self::lastReceipt('serial_id IS NULL AND batch_id='.$batch_id." AND transaction_type='sale'"))
                self::drug($row, 'return', sprintf($text, $no).' '.sprintf(_('Quantity: %s'), -$quantity));
            $received = self::rows("SELECT * FROM ".TB_PREF."fsma_tracking_events WHERE event_type='receiving' AND reference_type='grn' AND quantity>0 AND batch_id=".$batch_id
                ." ORDER BY id DESC LIMIT 1");
            if ($received)
                self::food($received[0], $quantity, self::RETURNS[(int)$trans_type], $no, sprintf($text, $no));
        }
    }

    /**
     * Take the records of a supplier credit back when the credit is voided.
     *
     * @param int $credit_no Supplier credit number
     */
    public static function supplierCreditVoided($credit_no): void
    {
        $no = (int)$credit_no;
        $note = sprintf(_('Supplier credit %d voided.'), $no);
        foreach (self::units(ST_SUPPCREDIT, $no) as $serial_id)
            if (($row = self::lastReceipt('serial_id='.$serial_id)) && $row['transaction_type'] === 'return')
                self::drug($row, 'sale', $note);
        foreach (self::lots(ST_SUPPCREDIT, $no) as $batch_id => $quantity)
            if ($quantity < 0 && ($row = self::lastReceipt('serial_id IS NULL AND batch_id='.$batch_id)) && $row['transaction_type'] === 'return')
                self::drug($row, 'sale', $note);
        foreach (self::foodBalances('receiving', self::RETURNS[ST_SUPPCREDIT], $no) as $row)
            self::food($row, -$row['balance'], self::RETURNS[ST_SUPPCREDIT], $no, $note);
    }

    /**
     * Write a drug record with sender and receiver of an earlier one exchanged.
     *
     * @param array  $row  Earlier record
     * @param string $type sale or return
     * @param string $note Reason
     */
    public static function drug(array $row, $type, $note): void
    {
        self::load();
        _create_dscsa_transaction($type, $row['delivery_id'], $row['grn_id'], $row['stock_id'], $row['serial_id'], $row['batch_id'], $row['ndc'], $row['serial_no'],
            $row['lot_number'], $row['expiry_date'], $row['receiver_name'], $row['receiver_license'], $row['sender_name'], $row['sender_license'], date('Y-m-d'), $note);
    }

    /**
     * Write a food event for the lot, place and partner of an earlier one.
     *
     * @param array  $row       Earlier event
     * @param float  $quantity  Signed quantity
     * @param string $reference Reference type
     * @param int    $no        Reference number
     * @param string $note      Reason
     */
    public static function food(array $row, $quantity, $reference, $no, $note): void
    {
        self::load();
        $data = array('quantity' => $quantity, 'reference_type' => $reference, 'reference_id' => $no, 'notes' => $note);
        foreach (array('unit_of_measure', 'trading_partner_type', 'trading_partner_id', 'trading_partner_name', 'loc_code', 'location_description', 'ship_date') as $field)
            $data[$field] = $row[$field];
        add_fsma_tracking_event($row['event_type'], $row['stock_id'], $row['batch_id'], $row['lot_code'], $data);
    }

    /** All rows of a query. */
    public static function rows($sql): array
    {
        $rows = array();
        $result = db_query($sql, 'could not read the regulatory records');
        while ($row = db_fetch($result))
            $rows[] = $row;
        return $rows;
    }

    /** Last event of each lot of one document whose recorded quantities do not add up to zero, with their sum as balance. */
    private static function foodBalances($event_type, $reference, $no): array
    {
        $lots = array();
        foreach (self::rows("SELECT * FROM ".TB_PREF."fsma_tracking_events WHERE event_type=".db_escape($event_type)." AND reference_type=".db_escape($reference)
            ." AND reference_id=".(int)$no." AND batch_id IS NOT NULL ORDER BY id") as $row)
            $lots[$row['batch_id']] = array('balance' => $row['quantity'] + ($lots[$row['batch_id']]['balance'] ?? 0)) + $row;
        return array_filter($lots, function($row) { return round($row['balance'], 6) != 0; });
    }

    /** Last purchase or supplier return of a unit or lot. */
    private static function lastReceipt($where)
    {
        $rows = self::rows("SELECT * FROM ".TB_PREF."dscsa_transactions WHERE ".$where." AND grn_id IS NOT NULL AND transaction_type IN ('sale','return') ORDER BY id DESC LIMIT 1");
        return $rows ? $rows[0] : null;
    }

    /** Serial numbers that a document moved. */
    private static function units($trans_type, $no): array
    {
        return array_map('intval', array_column(self::rows("SELECT DISTINCT serial_id FROM ".TB_PREF."serial_movements WHERE trans_type=".(int)$trans_type
            ." AND trans_no=".(int)$no." ORDER BY serial_id"), 'serial_id'));
    }

    /** Signed quantity of each lot that a document moved. */
    private static function lots($trans_type, $no): array
    {
        return array_map(function($quantity) { return round((float)$quantity, 6); }, array_column(self::rows("SELECT batch_id, SUM(quantity) AS quantity FROM ".TB_PREF
            ."batch_movements WHERE trans_type=".(int)$trans_type." AND trans_no=".(int)$no." GROUP BY batch_id ORDER BY batch_id"), 'quantity', 'batch_id'));
    }

    /** Load the writers of both record types. */
    public static function load(): void
    {
        $inventory = dirname(__DIR__, 2).'/inventory/includes/';
        foreach (array('db/regulatory_compliance_db', 'gs1_standards', 'regulatory_dscsa', 'regulatory_fsma204') as $file)
            include_once $inventory.$file.'.inc';
    }
}
