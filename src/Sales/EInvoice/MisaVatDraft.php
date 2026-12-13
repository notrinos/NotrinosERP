<?php

namespace Notrinos\Sales\EInvoice;

use DateTimeImmutable;
use DateTimeZone;
use DomainException;
use InvalidArgumentException;

/** Build a MISA original VAT invoice draft from a reconciled posted invoice snapshot. */
final class MisaVatDraft
{
    private const VAT_RATES = [-5, -4, -3, -1, 0, 5, 8, 10];

    /** Build a single invoice payload for invoiceweb/insert, retaining all posted totals. */
    public static function build(array $invoice, array $template, string $reference, DateTimeImmutable $created): array
    {
        $date = $invoice['date'];
        if ($invoice['currency'] !== 'VND' || $invoice['voided'] || $invoice['type'] !== 'original_vat'
            || !self::uuid($reference) || !self::uuid($template['id'])
            || !preg_match('/\A1[A-Z][0-9]{2}[A-Z0-9]{3}\z/', $template['series'])
            || !in_array($invoice['payment_method'], ['TM', 'CK', 'TM/CK'], true)) {
            throw new DomainException(_('This posted invoice or template is outside the supported MISA VAT draft scope.'));
        }
        $zone = new DateTimeZone('Asia/Ho_Chi_Minh');
        $localDate = DateTimeImmutable::createFromFormat('!Y-m-d', $date, $zone);
        if ($localDate === false || $localDate->format('Y-m-d') !== $date
            || trim($invoice['buyer_name']) === '' || trim($invoice['buyer_address']) === '') {
            throw new InvalidArgumentException(_('The invoice needs a valid posting date, buyer name and buyer address.'));
        }

        $details = [];
        $sales = $discounts = $taxes = 0;
        $taxesByRate = [];
        foreach ($invoice['lines'] as $line) {
            $detail = self::detail($line, count($details) + 1);
            $sales += $detail['AmountOC'];
            $discounts += $detail['DiscountAmountOC'];
            $taxes += $detail['VATAmountOC'];
            $rate = $detail['VATRate'];
            $taxesByRate[$rate] = ($taxesByRate[$rate] ?? 0) + $detail['VATAmountOC'];
            $details[] = $detail;
        }
        $total = $sales - $discounts + $taxes;
        $postedTaxByRate = $invoice['vat_totals_by_rate'];
        ksort($postedTaxByRate);
        ksort($taxesByRate);
        if ($details === [] || $total <= 0 || $total !== self::dong($invoice['gross_total'])
            || $taxes !== self::dong($invoice['vat_total'])
            || $taxesByRate !== array_map([self::class, 'dong'], $postedTaxByRate)) {
            throw new DomainException(_('The draft does not reconcile to the posted invoice and VAT totals.'));
        }

        $timestamp = $created->setTimezone($zone)->format(DATE_ATOM);
        return [
            'RefID' => $reference,
            'InvoiceTemplateID' => $template['id'],
            'InvSeries' => $template['series'],
            'InvDate' => $localDate->format(DATE_ATOM),
            'AccountObjectName' => $invoice['buyer_name'],
            'AccountObjectAddress' => $invoice['buyer_address'],
            'AccountObjectTaxCode' => $invoice['buyer_tax_id'],
            'PaymentMethod' => $invoice['payment_method'],
            'CurrencyCode' => 'VND',
            'CurrencyID' => 'VND',
            'DiscountRate' => 0,
            'ExchangeRate' => 1,
            'TotalSaleAmountOC' => $sales,
            'TotalSaleAmount' => $sales,
            'TotalDiscountAmountOC' => $discounts,
            'TotalDiscountAmount' => $discounts,
            'TotalVATAmountOC' => $taxes,
            'TotalVATAmount' => $taxes,
            'TotalAmountOC' => $total,
            'TotalAmount' => $total,
            'CreatedDate' => $timestamp,
            'ModifiedDate' => $timestamp,
            'EInvoiceStatus' => 1,
            'InvoiceDetails' => $details,
        ];
    }

    /** Match original VAT lines to the provider's taxable-basis and amount fields. */
    private static function detail(array $line, int $sequence): array
    {
        $rate = $line['vat_rate'];
        $quantity = (float)$line['quantity'];
        $price = (float)$line['pretax_price'];
        $discountRate = (float)$line['discount_percent'];
        if (!in_array($rate, self::VAT_RATES, true) || !is_finite($quantity) || $quantity <= 0
            || !is_finite($price) || $price < 0 || !is_finite($discountRate) || $discountRate < 0 || $discountRate > 100
            || trim($line['description']) === '' || trim($line['unit']) === '') {
            throw new DomainException(_('Each draft line needs an item, unit, positive quantity, price and supported VAT class.'));
        }

        $amount = self::dong($line['pretax_amount']);
        $discount = self::dong($line['discount_amount']);
        $tax = self::dong($line['vat_amount']);
        if ($amount !== self::roundedDong($price * $quantity)
            || $discount !== self::roundedDong($amount * $discountRate / 100)
            || $tax !== self::roundedDong(($amount - $discount) * max(0, $rate) / 100)) {
            throw new DomainException(_('A draft line does not reconcile to its posted price, discount and VAT.'));
        }

        return [
            'InventoryItemType' => 0,
            'InventoryItemCode' => $line['code'],
            'Description' => $line['description'],
            'SortOrder' => $sequence,
            'SortOrderView' => $sequence,
            'UnitName' => $line['unit'],
            'Quantity' => $quantity,
            'UnitPrice' => $price,
            'AmountOC' => $amount,
            'Amount' => $amount,
            'DiscountRate' => $discountRate,
            'DiscountAmountOC' => $discount,
            'DiscountAmount' => $discount,
            'VATRate' => $rate,
            'VATAmountOC' => $tax,
            'VATAmount' => $tax,
        ];
    }

    /** Require currency amounts already recorded at whole-dong precision. */
    private static function dong(int|float|string $amount): int
    {
        if (!is_numeric($amount) || (float)$amount !== (float)self::roundedDong((float)$amount)) {
            throw new DomainException(_('The posted VND amounts must reconcile at whole-dong precision.'));
        }
        return (int)$amount;
    }

    /** Match the provider's whole-dong display precision, preserving an exact JSON integer. */
    private static function roundedDong(float $amount): int
    {
        if (!is_finite($amount) || $amount < 0 || $amount >= 9007199254740991) {
            throw new DomainException(_('The posted amount is outside the supported invoice range.'));
        }
        return (int)round($amount, 0, PHP_ROUND_HALF_UP);
    }

    /** Validate opaque provider and local reference identifiers before composing the payload. */
    private static function uuid(string $value): bool
    {
        return preg_match('/\A[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}\z/i', $value) === 1;
    }
}
