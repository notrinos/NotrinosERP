<?php

namespace Notrinos\Inventory;

/** What a warranty claim must fulfil before it is saved: the goods exist, belong together and went to this customer. */
final class WarrantyClaimRules
{
    /**
     * Check the identity of the claimed goods.
     *
     * @param string $stock_id    Item code
     * @param int    $customer_id Customer who claims
     * @param string $claim_date  Claim date as the user typed it
     * @param string $serial_no   Printed serial number, or ''
     * @param string $batch_no    Printed lot number, or ''
     * @param bool   $covered     Whether the claim is marked as covered by the warranty
     * @return array serial_id and batch_id to save, null when not given, and error with the reason to refuse or ''
     */
    public static function check($stock_id, $customer_id, $claim_date, $serial_no, $batch_no, $covered): array
    {
        $answer = array('serial_id' => null, 'batch_id' => null, 'error' => '');
        if (!is_date($claim_date)) {
            $answer['error'] = _('Enter a valid claim date.');
            return $answer;
        }
        $found = TrackedNumbers::find($stock_id, $serial_no, $batch_no);
        $answer['error'] = $found['error'];
        if ($answer['error'] !== '')
            return $answer;
        $serial = $found['serial'];
        if ($serial) {
            if ((int)$serial['customer_id'] !== (int)$customer_id)
                $answer['error'] = sprintf(_('Serial number %s was not delivered to this customer.'), $serial['serial_no']);
            elseif ($serial['status'] === 'scrapped')
                $answer['error'] = sprintf(_('Serial number %s is scrapped.'), $serial['serial_no']);
            elseif ($serial['delivery_date'] && date2sql($claim_date) < $serial['delivery_date'])
                $answer['error'] = sprintf(_('Serial number %s was delivered on %s, after the claim date.'),
                    $serial['serial_no'], sql2date($serial['delivery_date']));
            elseif ($covered) {
                $cover = check_warranty_validity($serial['id'], $claim_date);
                if ($cover['warranty_end'] !== null && !$cover['valid'])
                    $answer['error'] = sprintf(_('The warranty of serial number %s does not cover %s. Clear Warranty Valid, or correct the claim date.'),
                        $serial['serial_no'], $claim_date);
            }
            $answer['serial_id'] = (int)$serial['id'];
        } elseif ($found['batch'] && !self::lotWentTo($found['batch']['id'], $customer_id))
            $answer['error'] = sprintf(_('Lot number %s was not delivered to this customer.'), $found['batch']['batch_no']);
        if ($found['batch'])
            $answer['batch_id'] = (int)$found['batch']['id'];
        return $answer;
    }

    /** Whether a claim can still be edited. */
    public static function isEditable($claim): bool
    {
        return $claim && in_array($claim['status'], array('open', 'acknowledged'), true);
    }

    /** Whether repair parts of a claim can still change. */
    public static function partsAreOpen($claim): bool
    {
        return $claim && in_array($claim['status'], array('open', 'acknowledged', 'in_repair'), true);
    }

    /** Claim that a repair part belongs to, 0 when the part does not exist. */
    public static function claimOfPart($part_id): int
    {
        $part = db_fetch(db_query("SELECT claim_id FROM ".TB_PREF."warranty_claim_parts WHERE id=".(int)$part_id, 'could not find repair part'));
        return $part ? (int)$part['claim_id'] : 0;
    }

    /** Whether a customer received goods from a lot. */
    private static function lotWentTo($batch_id, $customer_id): bool
    {
        require_once $GLOBALS['path_to_root'].'/inventory/includes/db/serial_audit_db.inc';
        foreach (trace_batch_forward_to_customers($batch_id) as $shipment)
            if ((int)$shipment['customer_id'] === (int)$customer_id)
                return true;
        return false;
    }
}
