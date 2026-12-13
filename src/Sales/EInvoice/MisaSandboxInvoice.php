<?php

namespace Notrinos\Sales\EInvoice;

use DateTimeImmutable;
use RuntimeException;

/** Prepare and reconcile VAT drafts for an explicitly configured MISA sandbox company. */
final class MisaSandboxInvoice
{
    private const PAYMENT_METHODS = ['TM', 'CK', 'TM/CK'];

    /** Bind the application and the VAT template to the signed-in company's seller. */
    public function __construct(private array $settings, string $companyTaxCode, string $currency)
    {
        if (($settings['sandbox'] ?? null) !== true || $currency !== 'VND'
            || !is_string($settings['seller_tax_code'] ?? null)
            || trim($companyTaxCode) !== $settings['seller_tax_code']
            || !preg_match('/\A[0-9]{10}(?:-[0-9]{3})?\z/', $settings['seller_tax_code'])
            || !is_string($settings['company_namespace'] ?? null)
            || !is_string($settings['base_url'] ?? null)
            || !is_string($settings['client_id'] ?? null)
            || !is_string($settings['template_id'] ?? null)
            || !is_string($settings['series'] ?? null)
            || !is_bool($settings['invoice_with_code'] ?? null)) {
            throw new RuntimeException(_('This company has no verified MISA sandbox configuration.'));
        }
        MisaDraftGateway::reference($settings['company_namespace'], 1);
    }

    /** Build a draft from data captured inside a current-company read-only snapshot. */
    public function prepare(int $invoiceNumber, string $paymentMethod): array
    {
        if (!in_array($paymentMethod, self::PAYMENT_METHODS, true)) {
            throw new RuntimeException(_('Select the payment method printed on the invoice.'));
        }
        $posted = MisaPostedInvoiceSource::read($invoiceNumber, $paymentMethod);
        $reference = MisaDraftGateway::reference($this->settings['company_namespace'], $invoiceNumber);
        return MisaVatDraft::build($posted, ['id' => $this->settings['template_id'], 'series' => $this->settings['series']],
            $reference, new DateTimeImmutable());
    }

    /** Fingerprint the reviewed posted values without including submission timestamps. */
    public static function reviewHash(array $payload): string
    {
        unset($payload['CreatedDate'], $payload['ModifiedDate']);
        return hash('sha256', json_encode($payload, JSON_THROW_ON_ERROR | JSON_UNESCAPED_UNICODE));
    }

    /** Use a dedicated server-side environment variable for the company's current short-lived token. */
    public function gateway(): MisaDraftGateway
    {
        $suffix = strtoupper(str_replace('-', '', $this->settings['company_namespace']));
        $token = getenv('NOTRINOS_MISA_SANDBOX_TOKEN_'.$suffix);
        if ($token === false || $token === '') {
            throw new RuntimeException(_('The MISA sandbox token is unavailable.'));
        }
        return new MisaDraftGateway($this->settings['base_url'], $this->settings['client_id'],
            $this->settings['seller_tax_code'], $token, $this->settings['invoice_with_code']);
    }

    /** Write one signed company-scoped lifecycle event without buyer data or credentials. */
    public static function record(int $invoiceNumber, array $payload, string $stage, array $proof = []): void
    {
        require_once(__DIR__.'/../../../includes/value_helpers.inc');
        $company = user_company();
        $actor = current_user_id_or_zero();
        if ($actor <= 0 || !in_array($stage, ['draft_requested', 'draft_confirmed', 'issued_confirmed', 'xml_downloaded'], true)
            || append_domain_audit_event([
                'company_id' => $company,
                'legal_entity_id' => 0,
                'entity_type' => 'sales_vat_einvoice',
                'entity_key' => ['transaction_type' => ST_SALESINVOICE, 'transaction_no' => $invoiceNumber],
                'action' => 'sales.vat_einvoice.'.$stage,
                'reason_code' => 'misa_sandbox_vat_invoice',
                'before' => [],
                'after' => [
                    'review_sha256' => self::reviewHash($payload),
                    'provider_reference' => $payload['RefID'],
                ] + $proof,
                'restricted_diff' => ['actor_id' => $actor],
            ]) === false) {
            throw new RuntimeException(_('The MISA invoice audit record could not be saved.'));
        }
    }
}
