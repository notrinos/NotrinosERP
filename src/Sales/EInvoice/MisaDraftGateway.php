<?php

namespace Notrinos\Sales\EInvoice;

use Closure;
use DOMDocument;
use JsonException;
use RuntimeException;

/** Exchange one original VAT invoice with the configured MISA tenant. */
final class MisaDraftGateway
{
    private const MAX_RESPONSE_BYTES = 16777216;
    private Closure $post;
    private array $headers;
    private string $baseUrl;

    /** Bind the company-specific MISA endpoint and its short-lived access token. */
    public function __construct(
        string $baseUrl,
        string $clientId,
        string $taxCode,
        #[\SensitiveParameter] string $accessToken,
        private bool $invoiceWithCode,
        ?callable $post = null
    ) {
        if (!in_array(rtrim($baseUrl, '/'), [
            'https://developer.misa.vn/apis/itg/meinvoice',
            'https://testapi.meinvoice.vn/api/v3',
        ], true)
            || !self::uuid($clientId) || !preg_match('/\A[0-9]{10}(?:-[0-9]{3})?\z/', $taxCode)
            || !preg_match('/\A[A-Za-z0-9._~+\/-]{1,8192}={0,2}\z/D', $accessToken)) {
            throw new RuntimeException(_('The MISA company connection settings are invalid.'));
        }
        $this->baseUrl = rtrim($baseUrl, '/');
        $this->headers = [
            'Accept: application/json',
            'Content-Type: application/json',
            'ClientID: '.$clientId,
            'TaxCode: '.$taxCode,
            'Authorization: Bearer '.$accessToken,
        ];
        $this->post = $post === null ? Closure::fromCallable([self::class, 'httpsPost']) : Closure::fromCallable($post);
    }

    /** Generate an unchanging UUID for a posted invoice within a configured installation namespace. */
    public static function reference(string $companyNamespace, int $invoiceNumber): string
    {
        if (!self::uuid($companyNamespace) || $invoiceNumber <= 0) {
            throw new RuntimeException(_('A stable MISA invoice reference could not be assigned.'));
        }
        $namespace = hex2bin(str_replace('-', '', $companyNamespace));
        $hash = sha1($namespace.'notrinos.erp.sales.invoice/'.$invoiceNumber);
        $hash[12] = '5';
        $hash[16] = dechex((hexdec($hash[16]) & 0x3) | 0x8);
        return sprintf('%s-%s-%s-%s-%s', substr($hash, 0, 8), substr($hash, 8, 4), substr($hash, 12, 4),
            substr($hash, 16, 4), substr($hash, 20, 12));
    }

    /** Find a previously submitted draft by its original reference. */
    public function find(string $reference): ?array
    {
        if (!self::uuid($reference)) {
            throw new RuntimeException(_('The MISA invoice reference is invalid.'));
        }
        $list = $this->records('/invoiceweb/getlist?'.$this->codeParameter(), [$reference]);
        if (!$list) {
            return null;
        }
        if (count($list) !== 1 || strcasecmp($this->field($list[0], 'RefID'), $reference) !== 0) {
            throw new RuntimeException(_('MISA returned an ambiguous or unrelated invoice reference.'));
        }
        return $list[0];
    }

    /** Send an unsigned draft once. Confirm its recorded totals through the independent lookup. */
    public function submitDraft(array $payload): array
    {
        $remote = $this->reconcile($payload);
        if ($remote === null) {
            $this->request('/invoiceweb/insert', [$payload]);
            $remote = $this->reconcile($payload);
            if ($remote === null) {
                throw new RuntimeException(_('MISA has not confirmed the draft. Check its status before retrying.'));
            }
        }
        return $remote;
    }

    /** Compare the recorded invoice with the posted ERP document before status or file retrieval. */
    public function reconcile(array $payload): ?array
    {
        $remote = $this->find($this->field($payload, 'RefID'));
        if ($remote === null) {
            return null;
        }
        foreach (['CurrencyCode', 'InvSeries', 'PaymentMethod', 'AccountObjectName', 'AccountObjectTaxCode', 'AccountObjectAddress'] as $name) {
            if (trim($this->field($payload, $name)) !== trim($this->field($remote, $name))) {
                throw new RuntimeException(_('The existing MISA draft does not match the posted invoice.'));
            }
        }
        if (substr($this->field($payload, 'InvDate'), 0, 10) !== substr($this->field($remote, 'InvDate'), 0, 10)) {
            throw new RuntimeException(_('The existing MISA draft has a different invoice date.'));
        }
        foreach (['TotalSaleAmountOC', 'TotalDiscountAmountOC', 'TotalVATAmountOC', 'TotalAmountOC'] as $name) {
            if (!$this->sameDong($payload[$name] ?? null, $remote[$name] ?? null)) {
                throw new RuntimeException(_('The existing MISA draft does not reconcile to the posted invoice amounts.'));
            }
        }
        if (isset($payload['InvoiceDetails'])) {
            $details = $remote['InvoiceDetails'] ?? null;
            if (!is_array($details) || !array_is_list($details) || count($details) !== count($payload['InvoiceDetails'])) {
                throw new RuntimeException(_('MISA did not return the original invoice lines for review.'));
            }
            foreach ($payload['InvoiceDetails'] as $index => $expected) {
                $actual = $details[$index];
                foreach (['InventoryItemCode', 'Description', 'UnitName'] as $field) {
                    if (!is_array($actual) || ($actual[$field] ?? null) !== $expected[$field]) {
                        throw new RuntimeException(_('MISA returned different invoice items.'));
                    }
                }
                foreach (['Quantity', 'UnitPrice', 'DiscountRate', 'VATRate', 'AmountOC', 'DiscountAmountOC', 'VATAmountOC'] as $field) {
                    if (!is_numeric($actual[$field] ?? null) || (float)$actual[$field] !== (float)$expected[$field]) {
                        throw new RuntimeException(_('MISA returned different invoice quantities or amounts.'));
                    }
                }
            }
        }
        return $remote;
    }

    /** Confirm publication by the signing operator in MISA and return the issued transaction. */
    public function issuedStatus(array $record): ?array
    {
        if ((string)($record['PublishStatus'] ?? '') !== '1') {
            return null;
        }
        $transaction = $this->transaction($record);
        $list = $this->records('/invoice/status?inputType=1&invoiceCalcu=false&'.$this->codeParameter(), [$transaction]);
        if (trim($this->field($record, 'InvNo')) === '' || count($list) !== 1
            || $this->transaction($list[0]) !== $transaction
            || $this->field($list[0], 'InvNo') !== $this->field($record, 'InvNo')) {
            throw new RuntimeException(_('MISA returned an unrelated issued invoice status.'));
        }
        if ((string)($list[0]['PublishStatus'] ?? '') !== '1') {
            return null;
        }
        return $list[0];
    }

    /** Fetch the original XML for a confirmed issued transaction and reject malformed documents. */
    public function downloadIssuedXml(array $issued): string
    {
        if ((string)($issued['PublishStatus'] ?? '') !== '1') {
            throw new RuntimeException(_('MISA has not confirmed publication of this invoice.'));
        }
        $transaction = $this->transaction($issued);
        $list = $this->records('/invoice/Download?downloadDataType=Xml&invoiceCalcu=false&'.$this->codeParameter(), [$transaction]);
        if (count($list) !== 1 || $this->transaction($list[0]) !== $transaction) {
            throw new RuntimeException(_('MISA returned an unrelated invoice file.'));
        }
        $data = $this->field($list[0], 'Data') ?: $this->field($list[0], 'FileData');
        $xml = str_starts_with(ltrim($data), '<') ? $data : base64_decode($data, true);
        if (!is_string($xml) || trim($xml) === '' || preg_match('/<!DOCTYPE/i', $xml)) {
            throw new RuntimeException(_('MISA returned invalid invoice XML.'));
        }
        $document = new DOMDocument();
        if (!$document->loadXML($xml, LIBXML_NONET | LIBXML_NOERROR | LIBXML_NOWARNING)
            || $document->getElementsByTagNameNS('http://www.w3.org/2000/09/xmldsig#', 'Signature')->length === 0) {
            throw new RuntimeException(_('The original MISA XML has no readable digital signature.'));
        }
        return $xml;
    }

    /** Recover the list in the documented JSON response, including the encoded data variant. */
    private function records(string $endpoint, array $body): array
    {
        $result = $this->request($endpoint, $body);
        $data = $result['data'] ?? $result['Data'] ?? [];
        if (is_string($data)) {
            $data = json_decode($data, true, 32);
        }
        if (!is_array($data) || !array_is_list($data)) {
            throw new RuntimeException(_('MISA returned an invalid invoice list.'));
        }
        foreach ($data as $record) {
            if (!is_array($record)) {
                throw new RuntimeException(_('MISA returned an invalid invoice record.'));
            }
        }
        return $data;
    }

    /** Decode a request without exposing provider messages, invoice contents or credentials. */
    private function request(string $endpoint, array $body): array
    {
        try {
            $response = ($this->post)($this->baseUrl.$endpoint, $this->headers, json_encode($body, JSON_THROW_ON_ERROR));
            $result = json_decode($response, true, 32, JSON_THROW_ON_ERROR);
        } catch (JsonException) {
            throw new RuntimeException(_('MISA returned an invalid invoice response.'));
        }
        if (!is_array($result) || ($result['success'] ?? $result['Success'] ?? null) !== true) {
            throw new RuntimeException(_('MISA did not confirm the invoice request.'));
        }
        return $result;
    }

    /** Use bounded HTTPS with certificate verification and no redirect. */
    private static function httpsPost(string $url, #[\SensitiveParameter] array $headers, string $data): string
    {
        if (!is_callable('curl_init')) {
            throw new RuntimeException(_('The MISA connection requires PHP cURL.'));
        }
        $request = curl_init($url);
        if ($request === false) {
            throw new RuntimeException(_('The MISA connection could not be initialized.'));
        }
        $bytes = '';
        curl_setopt_array($request, [
            CURLOPT_POST => true, CURLOPT_POSTFIELDS => $data, CURLOPT_HTTPHEADER => $headers,
            CURLOPT_FOLLOWLOCATION => false, CURLOPT_SSL_VERIFYPEER => true, CURLOPT_SSL_VERIFYHOST => 2,
            CURLOPT_CONNECTTIMEOUT => 10, CURLOPT_TIMEOUT => 45,
            CURLOPT_WRITEFUNCTION => static function ($handle, string $chunk) use (&$bytes): int {
                if (strlen($chunk) > self::MAX_RESPONSE_BYTES - strlen($bytes)) {
                    return 0;
                }
                $bytes .= $chunk;
                return strlen($chunk);
            },
        ]);
        $ok = curl_exec($request);
        $status = curl_getinfo($request, CURLINFO_RESPONSE_CODE);
        if ($ok === false || $status < 200 || $status >= 300) {
            throw new RuntimeException(_('The MISA connection did not complete. Check invoice status before retrying.'));
        }
        return $bytes;
    }

    /** Select the configured invoice code mode. */
    private function codeParameter(): string
    {
        return 'invoiceWithCode='.($this->invoiceWithCode ? 'true' : 'false');
    }

    /** Validate a provider reference before a lookup. */
    private static function uuid(string $value): bool
    {
        return preg_match('/\A[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}\z/i', $value) === 1;
    }

    /** Require one bounded provider transaction identifier. */
    private function transaction(array $record): string
    {
        $value = $this->field($record, 'TransactionID');
        if (!preg_match('/\A[A-Za-z0-9_-]{1,120}\z/', $value)) {
            throw new RuntimeException(_('The MISA transaction reference is invalid.'));
        }
        return $value;
    }

    /** Read an optional provider text field without coercion. */
    private function field(array $row, string $key): string
    {
        return is_string($row[$key] ?? null) ? $row[$key] : '';
    }

    /** Compare whole-dong totals within the exact integer range. */
    private function sameDong($expected, $actual): bool
    {
        return is_int($expected) && abs($expected) < 9007199254740991 && is_numeric($actual)
            && (float)$expected === (float)$actual;
    }
}
