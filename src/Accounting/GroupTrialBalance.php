<?php

namespace Notrinos\Accounting;

use InvalidArgumentException;
use Notrinos\Import\CsvExchange;

/** Combine reconciled trial-balance inputs and balanced adjustments without writing to company ledgers. */
final class GroupTrialBalance
{
    public const TRIAL_COLUMNS = ['company', 'currency', 'from', 'to', 'account', 'name', 'opening', 'debit', 'credit'];
    public const ELIMINATION_COLUMNS = ['reference', 'company', 'account', 'opening', 'debit', 'credit'];

    private const SCALE = 1000000;

    /** Read a complete trial-balance exchange file with exactly one row per account. */
    public static function readCompany($stream): array
    {
        $rows = self::records($stream, self::TRIAL_COLUMNS);
        $metadata = null;
        $accounts = [];
        foreach ($rows as $row) {
            $company = self::identifier($row['company']);
            $current = [$company, $row['currency'], $row['from'], $row['to']];
            if ($metadata === null) {
                if (!preg_match('/\A[A-Z]{3}\z/', $row['currency']) || !self::date($row['from'])
                    || !self::date($row['to']) || $row['from'] > $row['to']) {
                    throw new InvalidArgumentException(_('The company file has an invalid reporting currency or period.'));
                }
                $metadata = $current;
            }
            if ($current !== $metadata) {
                throw new InvalidArgumentException(_('All rows in a company file must use the same company, currency and period.'));
            }
            $account = self::accountCode(self::restoreSpreadsheetText($row['account']));
            $name = self::restoreSpreadsheetText($row['name']);
            if (isset($accounts[$account]) || trim($name) === '') {
                throw new InvalidArgumentException(_('A company file needs one named row per account.'));
            }
            $accounts[$account] = ['name' => $name] + self::amounts($row);
        }
        if ($metadata === null) {
            throw new InvalidArgumentException(_('The company file has no trial balance rows.'));
        }
        self::checkBalance($accounts, _('The company file has an unbalanced opening balance or period movement.'));
        return ['company'=>$metadata[0], 'currency'=>$metadata[1], 'from'=>$metadata[2], 'to'=>$metadata[3], 'accounts'=>$accounts];
    }

    /** Read optional reviewer-prepared consolidation entries, preserving their source references. */
    public static function readEliminations($stream): array
    {
        $entries = [];
        foreach (self::records($stream, self::ELIMINATION_COLUMNS) as $row) {
            $reference = self::identifier($row['reference']);
            $company = self::identifier($row['company']);
            $account = self::accountCode($row['account']);
            $key = $company.'/'.$account;
            if (isset($entries[$reference][$key])) {
                throw new InvalidArgumentException(_('An elimination reference repeats a company and account.'));
            }
            $entries[$reference][$key] = ['company'=>$company, 'account'=>$account] + self::amounts($row);
        }
        return $entries;
    }

    /** Aggregate accounts from distinct same-currency companies after reconciling each source file. */
    public static function compile(array $companies, array $entries): array
    {
        if (count($companies) < 2) {
            throw new InvalidArgumentException(_('Upload trial balances for at least two companies.'));
        }
        $source = [];
        $accounts = [];
        $period = [$companies[0]['currency'], $companies[0]['from'], $companies[0]['to']];
        foreach ($companies as $company) {
            if ([$company['currency'], $company['from'], $company['to']] !== $period) {
                throw new InvalidArgumentException(_('Every company must use the same reporting currency and period.'));
            }
            $code = $company['company'];
            if (isset($source[$code])) {
                throw new InvalidArgumentException(_('The same company appears in more than one upload.'));
            }
            $source[$code] = $company['accounts'];
            foreach ($company['accounts'] as $account => $row) {
                $accounts[$account] ??= ['name'=>$row['name'], 'opening'=>0, 'debit'=>0, 'credit'=>0,
                    'eliminate_opening'=>0, 'eliminate_movement'=>0];
                if ($accounts[$account]['name'] !== $row['name']) {
                    throw new InvalidArgumentException(_('A shared account code has different names. Align the group chart before consolidating.'));
                }
                foreach (['opening', 'debit', 'credit'] as $field) {
                    $accounts[$account][$field] = self::add($accounts[$account][$field], $row[$field]);
                }
            }
        }

        foreach ($entries as $journal) {
            self::checkBalance($journal, _('An elimination reference is out of balance.'));
            if (count(array_unique(array_column($journal, 'company'))) < 2) {
                throw new InvalidArgumentException(_('An intercompany elimination must identify at least two uploaded companies.'));
            }
            foreach ($journal as $line) {
                $account = $line['account'];
                if (!isset($source[$line['company']][$account])) {
                    throw new InvalidArgumentException(_('An elimination line names a company and account absent from the uploads.'));
                }
                $accounts[$account]['eliminate_opening'] = self::add($accounts[$account]['eliminate_opening'], $line['opening']);
                $accounts[$account]['eliminate_movement'] = self::add($accounts[$account]['eliminate_movement'], $line['debit'] - $line['credit']);
            }
        }
        foreach ($accounts as &$row) {
            $row['movement'] = $row['debit'] - $row['credit'];
            $row['closing'] = self::add(self::add($row['opening'], $row['movement']),
                self::add($row['eliminate_opening'], $row['eliminate_movement']));
        }
        unset($row);
        ksort($accounts, SORT_NATURAL);
        return ['currency'=>$period[0], 'from'=>$period[1], 'to'=>$period[2], 'companies'=>array_keys($source),
            'accounts'=>$accounts, 'eliminations'=>array_keys($entries)];
    }

    /** Export the reviewed group totals with their period, member companies and elimination references. */
    public static function writeWorksheet($output, array $worksheet): void
    {
        fwrite($output, "\xEF\xBB\xBF");
        fputcsv($output, ['currency', 'from', 'to', 'companies', 'elimination_references', 'account', 'name',
            'opening', 'debit', 'credit', 'opening_eliminations', 'movement_eliminations', 'adjusted_closing'], ',', '"', '');
        $scope = [$worksheet['currency'], $worksheet['from'], $worksheet['to'],
            implode(' ', $worksheet['companies']), implode(' ', $worksheet['eliminations'])];
        foreach ($worksheet['accounts'] as $account => $row) {
            fputcsv($output, [...$scope, self::spreadsheetText((string)$account), self::spreadsheetText($row['name']),
                self::decimal($row['opening']), self::decimal($row['debit']), self::decimal($row['credit']),
                self::decimal($row['eliminate_opening']), self::decimal($row['eliminate_movement']),
                self::decimal($row['closing'])], ',', '"', '');
        }
    }

    /** Quote text that a spreadsheet could otherwise interpret as a formula. */
    public static function spreadsheetText(string $text): string
    {
        return str_starts_with($text, "'") || (!is_numeric($text) && preg_match('/^\s*[=+@-]|^[\t\r\n]/u', $text))
            ? "'".$text : $text;
    }

    /** Recover the original account code or name from its spreadsheet-safe exchange form. */
    private static function restoreSpreadsheetText(string $text): string
    {
        $original = substr($text, 1);
        return str_starts_with($text, "'") && self::spreadsheetText($original) === $text ? $original : $text;
    }

    /** Read an exchange row under the exact fixed-width schema. */
    private static function records($stream, array $columns): \Generator
    {
        if (CsvExchange::header($stream, ',', '') !== $columns) {
            throw new InvalidArgumentException(_('The CSV has an unexpected group trial-balance header.'));
        }
        while (($row = CsvExchange::row($stream, ',', '')) !== false) {
            if ($row === [null]) {
                continue;
            }
            if (count($row) !== count($columns) || preg_match('//u', implode('', $row)) !== 1) {
                throw new InvalidArgumentException(_('A group trial-balance CSV row has invalid columns or text.'));
            }
            yield array_combine($columns, $row);
        }
    }

    /** Resolve the three ledger amount fields in exact millionths of the reporting currency. */
    private static function amounts(array $row): array
    {
        $amounts = ['opening'=>self::money($row['opening']), 'debit'=>self::money($row['debit']), 'credit'=>self::money($row['credit'])];
        if ($amounts['debit'] < 0 || $amounts['credit'] < 0) {
            throw new InvalidArgumentException(_('Debit and credit columns must be nonnegative.'));
        }
        return $amounts;
    }

    /** Parse the exchange decimal without binary floating-point conversion. */
    private static function money(string $decimal): int
    {
        if (!preg_match('/\A(-?)([0-9]{1,12})(?:\.([0-9]{1,6}))?\z/', $decimal, $parts)) {
            throw new InvalidArgumentException(_('Enter a decimal amount with at most six fractional digits.'));
        }
        $amount = (int)$parts[2] * self::SCALE + (int)str_pad($parts[3] ?? '', 6, '0');
        return $parts[1] === '-' ? -$amount : $amount;
    }

    /** Format exact millionths as a machine-readable decimal for the preview and output file. */
    public static function decimal(int $amount): string
    {
        $whole = intdiv($amount, self::SCALE);
        $fraction = abs($amount % self::SCALE);
        return ($amount < 0 ? '-' : '').abs($whole).'.'.str_pad((string)$fraction, 6, '0', STR_PAD_LEFT);
    }

    /** Refuse totals outside the integer range before PHP converts them to floating point. */
    private static function add(int $left, int $right): int
    {
        $total = $left + $right;
        if (!is_int($total)) {
            throw new InvalidArgumentException(_('The trial balance exceeds the supported amount range.'));
        }
        return $total;
    }

    /** Verify independently balanced opening balances and movements. */
    private static function checkBalance(array $accounts, string $message): void
    {
        $opening = 0;
        $movement = 0;
        foreach ($accounts as $row) {
            $opening = self::add($opening, $row['opening']);
            $movement = self::add($movement, $row['debit'] - $row['credit']);
        }
        if ($opening !== 0 || $movement !== 0) {
            throw new InvalidArgumentException($message);
        }
    }

    /** Normalize identifiers used in the file, keeping them safe to export to spreadsheets. */
    private static function identifier(string $value): string
    {
        if (preg_match('/\A[A-Za-z0-9][A-Za-z0-9_.-]{0,49}\z/', $value) !== 1) {
            throw new InvalidArgumentException(_('Company, account and elimination codes need letters, digits, underscores, dots or hyphens.'));
        }
        return $value;
    }

    /** Preserve the account code from the company chart. */
    private static function accountCode(string $value): string
    {
        if (trim($value) === '' || preg_match('/\A[^\x00-\x1f\x7f]{1,15}\z/u', $value) !== 1) {
            throw new InvalidArgumentException(_('An account code is missing or invalid.'));
        }
        return $value;
    }

    /** Verify an ISO date in the exchange format. */
    private static function date(string $value): bool
    {
        return preg_match('/\A([0-9]{4})-([0-9]{2})-([0-9]{2})\z/', $value, $parts) === 1
            && checkdate((int)$parts[2], (int)$parts[3], (int)$parts[1]);
    }
}
