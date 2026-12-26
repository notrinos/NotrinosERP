<?php

namespace Notrinos\Banking;

final class CashFlow
{
    private const TAGS = [
        'cash-flow:operating' => 'operating',
        'cash-flow:investing' => 'investing',
        'cash-flow:financing' => 'financing',
    ];

    /** Build the company-currency statement from posted GL bank accounts. */
    public static function statement(string $from, string $through): array
    {
        $opening = self::bookCash($from, false);
        $groups = array_fill_keys(['operating', 'investing', 'financing', 'unclassified', 'exchange'], [0.0, 0.0]);
        $tags = self::accountClasses();
        $gain = (string) get_company_pref('exchange_diff_act');
        $loss = (string) get_company_pref('exchange_loss_act');
        $cash = self::bankAccounts();
        $sql = 'SELECT cash.type, cash.type_no, cash.tran_date, cash.net,
                       IFNULL(entry.account, \'\') AS counterpart, SUM(entry.amount) AS amount,
                       EXISTS (SELECT 1 FROM '.TB_PREF.'bank_trans bt
                           WHERE bt.type=cash.type AND bt.trans_no=cash.type_no
                           AND bt.trans_date=cash.tran_date AND bt.amount<>0) AS has_bank_movement
                FROM (SELECT g.type, g.type_no, g.tran_date, SUM(g.amount) AS net
                      FROM '.TB_PREF.'gl_trans g INNER JOIN ('.$cash.') bank ON bank.account_code=g.account
                      WHERE g.tran_date BETWEEN '.db_escape($from).' AND '.db_escape($through).'
                      GROUP BY g.type, g.type_no, g.tran_date) cash
                LEFT JOIN '.TB_PREF.'gl_trans entry ON entry.type=cash.type AND entry.type_no=cash.type_no
                     AND entry.tran_date=cash.tran_date AND entry.amount<>0
                     AND entry.account NOT IN ('.$cash.')
                GROUP BY cash.tran_date, cash.type, cash.type_no, cash.net, counterpart
                ORDER BY cash.tran_date, cash.type, cash.type_no';
        $result = db_query($sql, 'Could not read cash flow from the ledger');
        $transaction = null;
        $counterparts = [];
        while ($row = db_fetch_assoc($result)) {
            $identity = [$row['tran_date'], $row['type'], $row['type_no']];
            if ($transaction !== null && $identity !== $transaction['identity']) {
                self::classify($groups, $transaction, $counterparts, $tags, self::exchangeAccounts($transaction, $gain, $loss));
                $counterparts = [];
            }
            $transaction = $row + ['identity' => $identity];
            if ($row['counterpart'] !== '') {
                $counterparts[$row['counterpart']] = (float) $row['amount'];
            }
        }
        if ($transaction !== null) {
            self::classify($groups, $transaction, $counterparts, $tags, self::exchangeAccounts($transaction, $gain, $loss));
        }

        return ['opening' => $opening, 'groups' => $groups, 'closing' => self::bookCash($through, true)];
    }

    /** Forecast up to 13 weeks of open invoice receipts and payments at posted exchange rates. */
    public static function forecast(string $asOf, int $weeks): array
    {
        if ($weeks < 1 || $weeks > 13) {
            throw new \InvalidArgumentException('Choose a horizon of 1 to 13 weeks.');
        }
        $firstDay = new \DateTimeImmutable($asOf);
        $lastDay = $firstDay->modify('+'.($weeks * 7 - 1).' days');
        $days = array_fill(0, $weeks, ['receipts' => 0.0, 'payments' => 0.0]);
        $unvalued = 0;
        $sources = [
            'receipts' => ['debtor_trans', ST_SALESINVOICE,
                'IF(invoice.prep_amount<>0, invoice.prep_amount,
                invoice.ov_amount+invoice.ov_discount+invoice.ov_gst+invoice.ov_freight+invoice.ov_freight_tax)'],
            'payments' => ['supp_trans', ST_SUPPINVOICE, '(invoice.ov_amount+invoice.ov_discount+invoice.ov_gst)'],
        ];
        foreach ($sources as $direction => [$table, $type, $total]) {
            $sql = 'SELECT GREATEST(invoice.due_date, '.db_escape($asOf).') AS due,
                           SUM(IF(invoice.rate>0, ('.$total.'-invoice.alloc)*invoice.rate, 0)) AS amount,
                           SUM(IF(invoice.rate>0,0,1)) AS unvalued
                    FROM '.TB_PREF.$table.' invoice
                    WHERE invoice.type='.(int) $type.' AND invoice.tran_date<='.db_escape($asOf).'
                      AND invoice.due_date<='.db_escape($lastDay->format('Y-m-d')).'
                      AND ROUND('.$total.'-invoice.alloc, 6)>0
                      AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'voided v
                          WHERE v.type=invoice.type AND v.id=invoice.trans_no)
                    GROUP BY due';
            $result = db_query($sql, 'Could not read forecast from open invoices');
            while ($row = db_fetch_assoc($result)) {
                $index = intdiv((int) $firstDay->diff(new \DateTimeImmutable($row['due']))->days, 7);
                $days[$index][$direction] += (float) $row['amount'];
                $unvalued += (int) $row['unvalued'];
            }
        }
        $opening = $balance = self::bookCash($asOf, true);
        foreach ($days as $index => &$week) {
            $balance += $week['receipts'] - $week['payments'];
            $week['from'] = $firstDay->modify('+'.($index * 7).' days')->format('Y-m-d');
            $week['through'] = $firstDay->modify('+'.($index * 7 + 6).' days')->format('Y-m-d');
            $week['closing'] = $balance;
        }
        unset($week);

        return ['opening' => $opening, 'weeks' => $days, 'unvalued' => $unvalued];
    }

    /** Read each GL account once, including inactive bank accounts with retained history. */
    private static function bankAccounts(): string
    {
        return 'SELECT DISTINCT account_code FROM '.TB_PREF.'bank_accounts';
    }

    /** Read the company-currency cash balance at a statement boundary. */
    private static function bookCash(string $date, bool $inclusive): float
    {
        $operator = $inclusive ? '<=' : '<';
        $result = db_query('SELECT COALESCE(SUM(amount), 0) AS total FROM '.TB_PREF.'gl_trans
            WHERE account IN ('.self::bankAccounts().') AND tran_date'.$operator.db_escape($date),
            'Could not read the cash balance');

        return (float) db_fetch_assoc($result)['total'];
    }

    /** Read explicit operating, investing and financing classes from existing GL account tags. */
    private static function accountClasses(): array
    {
        $result = db_query('SELECT a.record_id, t.name FROM '.TB_PREF.'tag_associations a
            INNER JOIN '.TB_PREF.'tags t ON t.id=a.tag_id WHERE t.type='.(int) TAG_ACCOUNT.' AND t.inactive=0',
            'Could not read cash-flow account tags');
        $classes = [];
        while ($row = db_fetch_assoc($result)) {
            $category = self::TAGS[strtolower($row['name'])] ?? null;
            if ($category !== null) {
                $classes[$row['record_id']][$category] = true;
            }
        }

        return $classes;
    }

    /**
     * Accounts that hold exchange differences in one transaction, as array keys. The loss account can also hold other
     * finance costs, so it counts only where the system posts exchange differences by itself: revaluation journals,
     * which move no bank amount, transfers and payments.
     */
    private static function exchangeAccounts(array $transaction, string $gain, string $loss): array
    {
        $accounts = [$gain => true];
        $type = (int) $transaction['type'];
        if (in_array($type, [ST_BANKTRANSFER, ST_CUSTPAYMENT, ST_SUPPAYMENT], true)
            || ($type === ST_JOURNAL && !$transaction['has_bank_movement'])) {
            $accounts[$loss] = true;
        }

        return $accounts;
    }

    /** Exclude internal cash movements and use explicit account classes where present. */
    private static function classify(array &$groups, array $transaction, array $counterparts, array $tags, array $exchange): void
    {
        $net = (float) $transaction['net'];
        $type = (int) $transaction['type'];
        $counterparts = array_filter($counterparts, static fn ($value) => abs($value) > 0.000001);
        if (abs($net) < 0.000001 && !$counterparts) {
            return;
        }
        $exchangeAmount = -array_sum(array_intersect_key($counterparts, $exchange));
        if ($type === ST_BANKTRANSFER) {
            self::record($groups, 'exchange', $exchangeAmount);
            self::record($groups, 'operating', $net - $exchangeAmount);
            return;
        }
        if ($type === ST_JOURNAL && !$transaction['has_bank_movement']
            && $counterparts && !array_diff_key($counterparts, $exchange)) {
            self::record($groups, 'exchange', $net);
            return;
        }
        $fallback = in_array($type, [ST_CUSTPAYMENT, ST_SUPPAYMENT, ST_EMPPAYMENT], true)
            ? 'operating' : 'unclassified';
        foreach ($counterparts as $account => $amount) {
            if (isset($exchange[$account])) {
                continue;
            }
            $classes = $tags[$account] ?? [];
            $category = count($classes) === 1 ? key($classes) : ($classes ? 'unclassified' : $fallback);
            self::record($groups, $category, -$amount);
            $net += $amount;
        }
        self::record($groups, $fallback, $net);
    }

    /** Accumulate receipts and payments without hiding one in the other. */
    private static function record(array &$groups, string $category, float $amount): void
    {
        $groups[$category][$amount < 0 ? 1 : 0] += $amount;
    }
}
