<?php

namespace Notrinos\Sales\EInvoice;

use DomainException;

/** Admit posted, tax-exclusive VND sales rows that reconcile to recorded invoice and tax totals. */
final class MisaPostedInvoice
{
    /** Convert a consistent ledger snapshot into the provider-neutral input for the draft builder. */
    public static function snapshot(array $header, array $details, array $postedTax, string $paymentMethod): array
    {
        if ($header['curr_code'] !== 'VND' || (bool)$header['voided'] || (float)$header['rate'] !== 1.0
            || (bool)$header['tax_included'] || (float)$header['prep_amount'] !== 0.0
            || (float)$header['ov_freight'] !== 0.0 || (float)$header['ov_freight_tax'] !== 0.0
            || (float)$header['ov_discount'] !== 0.0) {
            throw new DomainException(_('Select a posted tax-exclusive VND invoice without freight, prepayment or document discounts.'));
        }
        $rates = [];
        foreach ($postedTax as $summary) {
            $rate = (int)$summary['rate'];
            if (!in_array($rate, [0, 5, 8, 10], true) || (float)$summary['rate'] !== (float)$rate
                || isset($rates[$rate]) || (float)$summary['ex_rate'] !== 1.0) {
                throw new DomainException(_('The posted VAT classifications are unsupported or ambiguous.'));
            }
            $rates[$rate] = ['basis' => self::wholeDong($summary['net_amount']), 'tax' => self::wholeDong($summary['amount'])];
        }
        $actual = array_fill_keys(array_keys($rates), ['basis' => 0, 'tax' => 0]);
        $lines = [];
        foreach ($details as $detail) {
            $quantity = (float)$detail['quantity'];
            $price = (float)$detail['unit_price'];
            if ($quantity === 0.0) {
                continue;
            }
            $discountRate = (float)$detail['discount_percent'];
            if (!is_finite($quantity) || $quantity < 0 || !is_finite($price) || $price <= 0
                || !is_finite($discountRate) || $discountRate < 0 || $discountRate >= 1) {
                throw new DomainException(_('The posted line quantity, price or discount cannot be represented in this VAT draft.'));
            }
            $basis = self::wholeDong(round($price * $quantity));
            $discount = self::wholeDong(round($basis * $discountRate));
            $storedTax = self::wholeDong(round($quantity * (float)$detail['unit_tax']));
            $matchingRates = array_filter(array_keys($rates), static fn (int $rate): bool =>
                self::wholeDong(round($basis * $rate / 100)) === $storedTax);
            if (count($matchingRates) !== 1) {
                throw new DomainException(_('The original VAT rate for a posted line cannot be verified.'));
            }
            $rate = reset($matchingRates);
            $net = $basis - $discount;
            $tax = self::wholeDong(round($net * $rate / 100));
            $actual[$rate]['basis'] += $net;
            $actual[$rate]['tax'] += $tax;
            $lines[] = [
                'code' => $detail['stock_id'], 'description' => $detail['description'], 'unit' => $detail['units'],
                'quantity' => $quantity, 'pretax_price' => $price, 'pretax_amount' => $basis,
                'discount_percent' => $discountRate * 100, 'discount_amount' => $discount,
                'vat_rate' => $rate, 'vat_amount' => $tax,
            ];
        }
        $net = self::wholeDong($header['ov_amount']);
        $vat = self::wholeDong($header['ov_gst']);
        if ($lines === [] || $actual !== $rates || array_sum(array_column($actual, 'basis')) !== $net
            || array_sum(array_column($actual, 'tax')) !== $vat) {
            throw new DomainException(_('The line amounts and VAT do not reconcile to the recorded invoice.'));
        }
        return [
            'currency' => 'VND', 'type' => 'original_vat', 'voided' => false, 'date' => $header['tran_date'],
            'buyer_name' => $header['DebtorName'], 'buyer_address' => $header['address'], 'buyer_tax_id' => $header['tax_id'],
            'payment_method' => $paymentMethod, 'vat_totals_by_rate' => array_map(static fn (array $row): int => $row['tax'], $actual),
            'gross_total' => $net + $vat, 'vat_total' => $vat, 'lines' => $lines,
        ];
    }

    /** Keep posted whole-dong amounts in the exact integer range of the exchange. */
    private static function wholeDong($value): int
    {
        $amount = (float)$value;
        if (!is_numeric($value) || !is_finite($amount) || $amount < 0 || $amount >= 9007199254740991 || floor($amount) !== $amount) {
            throw new DomainException(_('The posted amounts must reconcile at whole-dong precision.'));
        }
        return (int)$amount;
    }
}
