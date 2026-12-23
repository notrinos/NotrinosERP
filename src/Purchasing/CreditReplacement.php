<?php

namespace Notrinos\Purchasing;

/** A supplier credit whose goods will be replaced leaves its purchase order open for the replacement. */
final class CreditReplacement
{
    /** The choice as the credit note header keeps it. MySQL and MariaDB both return this exact text. */
    private const MARK = '{"replacement_expected": true}';

    /** Keep the choice with a new credit note, so that voiding it takes back the same quantities. */
    public static function remember(int $credit, int $supplier): void
    {
        $sql = 'UPDATE '.TB_PREF."supp_trans SET custom_data='".self::MARK."' WHERE type=".ST_SUPPCREDIT
            .' AND trans_no='.$credit.' AND supplier_id='.$supplier;
        dimension_financial_reference_write(
            'supp_trans',
            ['type' => ST_SUPPCREDIT, 'trans_no' => $credit, 'supplier_id' => $supplier],
            ['custom_data' => self::MARK],
            static fn () => db_query($sql, 'The replacement choice of the credit note could not be saved') !== false
        );
    }

    /** Whether a stored credit note expects a replacement. */
    public static function isExpected(?string $customData): bool
    {
        $values = json_decode((string) $customData, true);

        return is_array($values) && !empty($values['replacement_expected']);
    }

    /**
     * Explain why a credit note that expects a replacement cannot be taken back, or return null.
     * The credited goods count as received again, so the order needs that much open quantity.
     * Call it inside the voiding transaction: the order lines stay locked until it ends.
     */
    public static function voidRefusal(int $credit): ?string
    {
        $returned = [];
        $lines = db_query('SELECT po_detail_item_id, quantity FROM '.TB_PREF.'supp_invoice_items WHERE supp_trans_type='
            .ST_SUPPCREDIT.' AND supp_trans_no='.$credit.' AND grn_item_id>0 ORDER BY po_detail_item_id', 'The credited lines could not be read');
        while ($line = db_fetch_assoc($lines)) {
            $id = (int) $line['po_detail_item_id'];
            $returned[$id] = ($returned[$id] ?? 0) - (float) $line['quantity'];
        }
        foreach ($returned as $id => $quantity) {
            $order = db_fetch_assoc(db_query('SELECT order_no, item_code, quantity_ordered, quantity_received FROM '.TB_PREF
                .'purch_order_details WHERE po_detail_item='.$id.' FOR UPDATE', 'The order line of the credited goods could not be read'));
            if ($order && floatcmp((float) $order['quantity_received'] + $quantity, (float) $order['quantity_ordered']) > 0) {
                return sprintf(
                    _('This credit note cannot be voided or changed. Item %s on purchase order %s has too little open quantity, because its replacement was received or the order was reduced. Void that delivery or raise the ordered quantity first.'),
                    $order['item_code'],
                    $order['order_no']
                );
            }
        }

        return null;
    }
}
