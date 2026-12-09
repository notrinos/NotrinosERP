<?php

namespace Notrinos\Banking;

use DOMDocument;
use DOMXPath;
use InvalidArgumentException;
use Notrinos\Import\CsvExchange;

/** Read posted bank statement entries for reconciliation in an existing bank account. */
final class BankStatementImport
{
    public const MAX_BYTES = 2 * 1024 * 1024;
    public const MAX_ENTRIES = 1000;

    /** @return array<int,array{date:string,amount:string,reference:string}> */
    public static function parse(string $contents, string $format, string $currency): array
    {
        if ($contents === '' || strlen($contents) > self::MAX_BYTES || str_contains($contents, "\0")) {
            throw new InvalidArgumentException('Invalid statement file size or encoding.');
        }
        $contents = preg_replace('/^\xEF\xBB\xBF/', '', $contents);
        $entries = match ($format) {
            'csv' => self::csv($contents, $currency),
            'ofx' => self::ofx($contents, $currency),
            'camt' => self::camt($contents, $currency),
            'mt940' => self::mt940($contents, $currency),
            default => throw new InvalidArgumentException('Unknown statement format.'),
        };
        if (!$entries || count($entries) > self::MAX_ENTRIES) {
            throw new InvalidArgumentException('A statement must contain between 1 and 1000 posted entries.');
        }
        return $entries;
    }

    /** Match unique reference, date and amount first, then allow a unique date and amount on both sides. */
    public static function matches(array $entries, array $transactions): array
    {
        $statementGroups = [];
        $bankGroups = [];
        foreach ($entries as $index => $entry) {
            $statementGroups[$entry['date'].'/'.$entry['amount']][$index] = $entry['reference'];
        }
        foreach ($transactions as $id => $transaction) {
            $key = $transaction['trans_date'].'/'.number_format((float)$transaction['amount'], 6, '.', '');
            $bankGroups[$key][$id] = trim($transaction['ref'] ?? '');
        }

        $matches = [];
        foreach ($statementGroups as $key => $statement) {
            $bank = $bankGroups[$key] ?? [];
            if (count($statement) === 1 && count($bank) === 1) {
                $matches[array_key_first($statement)] = array_key_first($bank);
                continue;
            }
            $statementReferences = self::uniqueReferences($statement);
            $bankReferences = self::uniqueReferences($bank);
            foreach (array_intersect_key($statementReferences, $bankReferences) as $reference => $index) {
                $matches[$index] = $bankReferences[$reference];
            }
        }
        return $matches;
    }

    /** Index only nonempty references that occur once inside a date and amount group. */
    private static function uniqueReferences(array $references): array
    {
        $counts = array_count_values($references);
        return array_flip(array_filter($references, static fn ($reference) => $reference !== '' && $counts[$reference] === 1));
    }

    /** Read CSV with a header and ISO dates. The account supplies the currency when the column is absent. */
    private static function csv(string $contents, string $currency): array
    {
        $stream = fopen('php://memory', 'r+');
        try {
            fwrite($stream, $contents);
            rewind($stream);
            $columns = array_map(static fn ($value) => strtolower(trim((string)$value)), CsvExchange::header($stream, ',', ''));
            $fields = array_flip($columns);
            if (!isset($fields['date'], $fields['amount']) || count($fields) !== count($columns)) {
                throw new InvalidArgumentException('CSV requires unique Date and Amount column headings.');
            }
            $entries = [];
            while (($row = CsvExchange::row($stream, ',', '')) !== false) {
                if ($row === [null]) {
                    continue;
                }
                if (count($row) !== count($columns) || count($entries) === self::MAX_ENTRIES) {
                    throw new InvalidArgumentException('Invalid CSV statement row or too many entries.');
                }
                if (isset($fields['currency'])) {
                    self::requireCurrency($row[$fields['currency']], $currency);
                }
                $entries[] = self::entry($row[$fields['date']], $row[$fields['amount']],
                    isset($fields['reference']) ? $row[$fields['reference']] : '');
            }
            return $entries;
        } finally {
            fclose($stream);
        }
    }

    /** Read an OFX 1.x SGML or OFX 2.x bank/credit-card statement with transaction-level currency checks. */
    private static function ofx(string $contents, string $currency): array
    {
        if (!preg_match_all('~<(?:STMTRS|CCSTMTRS)\b[^>]*>(.*?)</(?:STMTRS|CCSTMTRS)>~is', $contents, $statements)
            || count($statements[1]) !== 1 || preg_match('/<!\s*(?:DOCTYPE|ENTITY)\b/i', $contents)) {
            throw new InvalidArgumentException('Expected exactly one OFX bank or credit-card statement.');
        }
        self::requireCurrency(self::ofxField($statements[1][0], 'CURDEF'), $currency);
        preg_match_all('~<STMTTRN\b[^>]*>(.*?)</STMTTRN>~is', $statements[1][0], $transactions);
        if (preg_match_all('/<STMTTRN\b/i', $statements[1][0]) !== count($transactions[1])) {
            throw new InvalidArgumentException('The OFX statement has an incomplete transaction.');
        }
        $entries = [];
        foreach ($transactions[1] as $transaction) {
            if (preg_match('/<(?:CURRENCY|ORIGCURRENCY|CORRECTFITID)\b/i', $transaction)) {
                throw new InvalidArgumentException('OFX entries with currency conversion or corrections require manual reconciliation.');
            }
            $reference = self::ofxField($transaction, 'REFNUM');
            if ($reference === '') {
                $reference = self::ofxField($transaction, 'CHECKNUM');
            }
            if ($reference === '') {
                $reference = self::ofxField($transaction, 'FITID');
            }
            $posted = self::ofxField($transaction, 'DTPOSTED');
            if (!preg_match('/^(\d{8})(?:\d{6}(?:\.\d+)?(?:\[[^\]\r\n]+\])?)?$/D', $posted, $date)) {
                throw new InvalidArgumentException('Invalid OFX posting date.');
            }
            $entries[] = self::entry(self::compactDate($date[1]), self::ofxField($transaction, 'TRNAMT'), $reference);
        }
        return $entries;
    }

    /** Read one leaf value from OFX, including the unclosed leaves used by SGML statements. */
    private static function ofxField(string $body, string $name): string
    {
        preg_match('~<'.$name.'>\s*([^<>\r\n]*)~i', $body, $value);
        return trim(html_entity_decode($value[1] ?? '', ENT_QUOTES | ENT_XML1, 'UTF-8'));
    }

    /** Read booked entries from one ISO 20022 camt.053 statement. */
    private static function camt(string $contents, string $currency): array
    {
        if (!extension_loaded('dom')) {
            throw new InvalidArgumentException('CAMT.053 import requires the PHP DOM extension.');
        }
        if (preg_match('/<!\s*(?:DOCTYPE|ENTITY)\b/i', $contents)) {
            throw new InvalidArgumentException('XML type declarations are forbidden in a statement.');
        }
        $document = new DOMDocument();
        if (!$document->loadXML($contents, LIBXML_NONET | LIBXML_NOERROR | LIBXML_NOWARNING)
            || !preg_match('/^urn:iso:std:iso:20022:tech:xsd:camt\.053\.\d{3}\.\d{2}$/D', (string)$document->documentElement->namespaceURI)) {
            throw new InvalidArgumentException('Expected a CAMT.053 document.');
        }
        $xpath = new DOMXPath($document);
        $xpath->registerNamespace('c', $document->documentElement->namespaceURI);
        $statements = $xpath->query('/c:Document/c:BkToCstmrStmt/c:Stmt');
        if ($statements->length !== 1) {
            throw new InvalidArgumentException('Expected exactly one CAMT statement.');
        }
        $entries = [];
        foreach ($xpath->query('c:Ntry', $statements->item(0)) as $transaction) {
            $status = trim($xpath->evaluate('string(c:Sts/c:Cd | c:Sts[not(*)])', $transaction));
            if ($status !== 'BOOK') {
                continue;
            }
            self::requireCurrency($xpath->evaluate('string(c:Amt/@Ccy)', $transaction), $currency);
            $direction = trim($xpath->evaluate('string(c:CdtDbtInd)', $transaction));
            $amount = trim($xpath->evaluate('string(c:Amt)', $transaction));
            if (!in_array($direction, ['CRDT', 'DBIT'], true) || !preg_match('/^\d+(?:\.\d+)?$/D', $amount)) {
                throw new InvalidArgumentException('Invalid CAMT entry amount or direction.');
            }
            $date = trim($xpath->evaluate('string(c:BookgDt/c:Dt | c:BookgDt/c:DtTm)', $transaction));
            $reference = trim($xpath->evaluate('string(c:AcctSvcrRef)', $transaction));
            if ($reference === '') {
                $reference = $xpath->evaluate('string(c:NtryRef)', $transaction);
            }
            $entries[] = self::entry(explode('T', $date, 2)[0], ($direction === 'DBIT' ? '-' : '').$amount, $reference);
        }
        return $entries;
    }

    /** Read one SWIFT MT940 statement with booking dates when supplied by the bank. */
    private static function mt940(string $contents, string $currency): array
    {
        preg_match_all('/^:60[FM]:[CD]\d{6}([A-Z]{3})/m', $contents, $opening);
        preg_match_all('/^:62[FM]:[CD]\d{6}([A-Z]{3})/m', $contents, $closing);
        if (count($opening[1]) !== 1 || count($closing[1]) !== 1) {
            throw new InvalidArgumentException('Expected exactly one MT940 statement.');
        }
        self::requireCurrency($opening[1][0], $currency);
        self::requireCurrency($closing[1][0], $currency);
        preg_match_all('/^:61:([^\r\n]*)/m', $contents, $transactions);
        $entries = [];
        foreach ($transactions[1] as $transaction) {
            if (!preg_match('/^(\d{6})(\d{4})?(RD|RC|D|C)[A-Z]?(\d+,\d*)[A-Z][A-Z0-9]{3}(.*)$/D', $transaction, $parts)) {
                throw new InvalidArgumentException('Invalid MT940 statement entry.');
            }
            $year = 2000 + (int)substr($parts[1], 0, 2);
            $valueDate = substr($parts[1], 2);
            $bookingDate = $parts[2] !== '' ? $parts[2] : $valueDate;
            if ($valueDate >= '1201' && $bookingDate <= '0131') {
                ++$year;
            } elseif ($valueDate <= '0131' && $bookingDate >= '1201') {
                --$year;
            }
            $references = explode('//', trim($parts[5]), 2);
            $reference = $references[0] === 'NONREF' ? ($references[1] ?? '') : $references[0];
            $sign = in_array($parts[3], ['D', 'RC'], true) ? '-' : '';
            $amount = str_replace(',', '.', $parts[4]);
            $entries[] = self::entry(self::compactDate($year.$bookingDate), $sign.rtrim($amount, '.'), $reference);
        }
        return $entries;
    }

    /** Convert YYYYMMDD to the common ISO date form. */
    private static function compactDate(string $date): string
    {
        return substr($date, 0, 4).'-'.substr($date, 4, 2).'-'.substr($date, 6, 2);
    }

    /** Enforce the selected ERP bank account's currency. */
    private static function requireCurrency(string $actual, string $expected): void
    {
        if (strtoupper(trim($actual)) !== $expected) {
            throw new InvalidArgumentException('The statement currency differs from the selected bank account.');
        }
    }

    /** Normalize a checked, nonzero decimal amount and validate the booking date. */
    private static function entry(string $date, string $amount, string $reference): array
    {
        $date = trim($date);
        if (!preg_match('/^(\d{4})-(\d{2})-(\d{2})$/D', $date, $parts)
            || !checkdate((int)$parts[2], (int)$parts[3], (int)$parts[1])
            || !preg_match('/^([+-]?)(\d{1,9})(?:\.(\d{1,6})0*)?$/D', trim($amount), $number)) {
            throw new InvalidArgumentException('Invalid statement date or signed decimal amount.');
        }
        $whole = (int)$number[2];
        $fraction = str_pad($number[3] ?? '', 6, '0');
        if ($whole === 0 && $fraction === '000000') {
            throw new InvalidArgumentException('A posted statement entry must have a nonzero amount.');
        }
        return ['date' => $date, 'amount' => ($number[1] === '-' ? '-' : '').$whole.'.'.$fraction,
            'reference' => substr(trim($reference), 0, 128)];
    }
}
