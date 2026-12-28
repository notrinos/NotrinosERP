<?php

namespace Notrinos\Sales;

/**
 * Tax on the price after a promotion or coupon.
 *
 * A discount that is applied now lowers the amount that is taxed. Every discount stores this rule, because documents that
 * were made before it, and the deliveries, invoices and credits that follow them, keep the tax they were approved with.
 */
final class PromotionTax
{
    /** Name of the mark in a stored discount. */
    public const MARK = 'tax_after_discount';

    /**
     * Part of the stored discounts that lowers the taxed amount.
     *
     * @param array $discounts Stored discounts of a document
     * @return float
     */
    public static function amount($discounts)
    {
        $amount = 0.0;
        foreach ((array)$discounts as $discount) {
            if (!empty($discount[self::MARK])) {
                $amount += (float)$discount['discount_amount'];
            }
        }
        return $amount;
    }

    /**
     * Line amounts to calculate the tax from. Each discount is spread over its lines by their amount.
     *
     * The rounded parts always add up to the discount. A discount can name its source lines, for an invoice of several
     * deliveries. Without them it counts for all lines.
     *
     * @param array $amounts Line amounts after the line discount
     * @param array $discounts Stored discounts of the document
     * @param int $decimals Price decimals
     * @param array $sources Source line of each amount, with the same keys
     * @return array The amounts with the same keys
     */
    public static function taxedAmounts($amounts, $discounts, $decimals, $sources = [])
    {
        foreach ((array)$discounts as $discount) {
            if (empty($discount[self::MARK])) {
                continue;
            }
            $keys = [];
            foreach ($amounts as $key => $amount) {
                if ($amount > 0 && (empty($discount['source_lines']) || in_array((int)($sources[$key] ?? 0), $discount['source_lines'], true))) {
                    $keys[] = $key;
                }
            }
            $basis = 0.0;
            foreach ($keys as $key) {
                $basis += $amounts[$key];
            }
            $total = min((float)$discount['discount_amount'], $basis);
            $seen = $spread = 0.0;
            foreach ($keys as $key) {
                $seen += $amounts[$key];
                $part = round($total * $seen / $basis, $decimals) - $spread;
                $spread += $part;
                $amounts[$key] = round($amounts[$key] - $part, $decimals);
            }
        }
        return $amounts;
    }

    /**
     * Stored discounts for the share of a source document that is delivered, invoiced or credited, with the rule of that source.
     *
     * @param float $share Discount of this document
     * @param array $discounts Stored discounts of the source document
     * @param array $entry Fields that every result gets
     * @param int $decimals Price decimals
     * @return array One discount, or two when the source mixes both rules
     */
    public static function follow($share, $discounts, $entry, $decimals)
    {
        $total = array_sum(array_map('floatval', array_column((array)$discounts, 'discount_amount')));
        $after = $total > 0 ? round($share * self::amount($discounts) / $total, $decimals) : 0.0;
        $result = [];
        foreach ([[$after, true], [round($share - $after, $decimals), false]] as [$amount, $marked]) {
            if ($amount > 0) {
                $result[] = ['discount_amount' => $amount] + ($marked ? [self::MARK => true] : []) + $entry;
            }
        }
        return $result;
    }
}
