<?php

namespace Notrinos\Banking;

use DomainException;
use Throwable;

/** Verify and apply a reviewed bank statement through the existing bank reconciliation writer. */
final class BankStatementReconciliation
{
    /** Load the account in the current company, taking its reconciliation lock when applying a preview. */
    public static function account(int $accountId, bool $lock = false): array
    {
        $result = db_query('SELECT bank_curr_code, last_reconciled_date, ending_reconcile_balance FROM '.TB_PREF
            .'bank_accounts WHERE id='.db_escape($accountId).($lock ? ' FOR UPDATE' : ''));
        $account = $result ? db_fetch_assoc($result) : false;
        if (!$account) {
            throw new DomainException(_('Select a bank account in this company.'));
        }
        return $account;
    }

    /** Recompute candidate rows in the selected account. Previously reconciled rows still count toward ambiguity. */
    public static function matches(int $accountId, array $entries, bool $lock = false): array
    {
        $dates = array_unique(array_column($entries, 'date'));
        $result = db_query('SELECT id, type, trans_no, trans_date, ref, amount, reconciled FROM '.TB_PREF
            .'bank_trans WHERE bank_act='.db_escape($accountId).' AND trans_date IN ('
            .implode(',', array_map('db_escape', $dates)).') AND amount != 0 ORDER BY trans_date, id LIMIT 10001'
            .($lock ? ' FOR UPDATE' : ''));
        if (!$result || db_num_rows($result) > 10000) {
            throw new DomainException(_('Could not compare the statement with this account. Use a shorter statement or reconcile manually.'));
        }
        $transactions = [];
        while ($row = db_fetch_assoc($result)) {
            $transactions[(int)$row['id']] = $row;
        }
        $matches = [];
        foreach (BankStatementImport::matches($entries, $transactions) as $entry => $id) {
            $transaction = $transactions[$id];
            if ($transaction['reconciled'] === null && !is_closed_trans($transaction['type'], $transaction['trans_no'])) {
                $matches[$entry] = $transaction;
            }
        }
        return $matches;
    }

    /** Apply the exact reviewed matches in one transaction through the normal reconciliation and Tracking writer. */
    public static function apply(array $preview): int
    {
        if (!begin_transaction()) {
            throw new DomainException(_('Could not start bank reconciliation.'));
        }
        try {
            $accountId = $preview['account_id'];
            $account = self::account($accountId, true);
            $matches = self::matches($accountId, $preview['entries'], true);
            if ($account !== $preview['account'] || $matches !== $preview['matches'] || !$matches) {
                throw new DomainException(_('The account or matches changed. Preview the statement again.'));
            }

            $date = $preview['date'];
            $balance = $preview['balance'];
            $reconciled = db_escape(date2sql($date));
            foreach ($matches as $row) {
                update_reconciled_values($row['id'], $reconciled, $date, $balance, $accountId);
            }
            if (!commit_transaction()) {
                throw new DomainException(_('Could not finish bank reconciliation.'));
            }
            return count($matches);
        } catch (Throwable $exception) {
            cancel_transaction();
            throw $exception;
        }
    }
}
