<?php

namespace Notrinos\Accounting;

use InvalidArgumentException;

/** Export a current-company trial balance through the native ledger balance reader. */
final class GroupTrialBalanceSource
{
    /** Build rows for the selected company using the same dates and opening balance as Trial Balance. */
    public static function stream(string $company, string $from, string $to)
    {
        if (!user_check_access('SA_GLANALYTIC') || !is_date($from) || !is_date($to) || date1_greater_date2($from, $to)
            || !preg_match('/\A[A-Za-z0-9][A-Za-z0-9_.-]{0,49}\z/', $company)) {
            throw new InvalidArgumentException(_('Select a valid period and enter the company code used for group reporting.'));
        }

        require_once __DIR__.'/../../includes/db/query_rows.inc';
        $stream = fopen('php://temp', 'w+');
        fwrite($stream, "\xEF\xBB\xBF");
        fputcsv($stream, GroupTrialBalance::TRIAL_COLUMNS, ',', '"', '');

        try {
            if (db_transaction_is_open() || !db_query('SET TRANSACTION ISOLATION LEVEL REPEATABLE READ, READ ONLY')
                || !begin_transaction()) {
                throw new \RuntimeException(_('The ledger snapshot could not be opened.'));
            }
            try {
                $currency = get_company_currency();
                $begin = get_fiscalyear_begin_for_date($from);
                if (date1_greater_date2($begin, $from)) {
                    $begin = $from;
                }
                $begin = add_days($begin, -1);
                $first = date2sql($from);
                $last = date2sql($to);
                foreach (\chart_master_entity::all_with_types() as $account) {
                    $code = $account['account_code'];
                    $opening = get_balance($code, 0, 0, $begin, $from, false, false);
                    $movement = get_balance($code, 0, 0, $from, $to, true, true);
                    if (!is_array($opening) || !is_array($movement)) {
                        throw new \RuntimeException(_('A ledger balance could not be read.'));
                    }
                    $row = [$company, $currency, $first, $last, GroupTrialBalance::spreadsheetText($code), GroupTrialBalance::spreadsheetText($account['account_name']),
                        self::decimal($opening['balance']), self::decimal($movement['debit']), self::decimal($movement['credit'])];
                    fputcsv($stream, $row, ',', '"', '');
                }
                if (!commit_transaction()) {
                    throw new \RuntimeException(_('The ledger snapshot did not complete.'));
                }
            } finally {
                if (db_transaction_is_open()) {
                    cancel_transaction();
                }
            }

            rewind($stream);
            GroupTrialBalance::readCompany($stream);
            rewind($stream);
            return $stream;
        } catch (\Throwable $error) {
            fclose($stream);
            throw $error;
        }
    }

    /** Format the signed native amount to the exchange precision. */
    private static function decimal($amount): string
    {
        return number_format((float)$amount, 6, '.', '');
    }
}
