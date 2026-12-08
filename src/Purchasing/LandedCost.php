<?php

namespace Notrinos\Purchasing;

use DomainException;
use RuntimeException;
use Throwable;

final class LandedCost
{
    /** Calculate a receipt-value allocation of a posted supplier invoice's clearing debit. */
    public static function preview(int $invoice, int $receipt, string $account, bool $reverse = false, bool $lock = false): array
    {
        $charge = self::charge($invoice, $account, $lock);
        $goods = self::receipt($receipt, $lock);
        $date = Today();
        if (!is_date_in_fiscalyear($date) || is_date_closed($date)
            || max($goods['delivery_date'], $charge['tran_date']) > date2sql($date)) {
            throw new DomainException(_('The source documents must be posted by today and today must be in an open fiscal period.'));
        }

        $prefix = 'LC:'.$invoice.':'.$receipt.':'.$charge['counter'].':';
        $posted = self::posted($invoice, $charge['counter']);
        if (!$reverse && $posted) {
            throw new DomainException(_('This charge has already been allocated.'));
        }
        if ($reverse && (!$posted || array_filter($posted, static fn ($entry) => !str_starts_with($entry['source_ref'], $prefix)
            || $entry['reversed']))) {
            throw new DomainException(_('There is no unreversed allocation for this charge and receipt.'));
        }

        $sql = 'SELECT line.id, line.item_code, line.qty_recd, detail.unit_price, item.description, item.mb_flag, item.material_cost,
                       item.inventory_account, item.track_by, item.has_serial_no, item.has_batch_no,
                       line.batch_id, line.serial_numbers_json
                FROM '.TB_PREF.'grn_items line INNER JOIN '.TB_PREF.'purch_order_details detail
                    ON detail.po_detail_item=line.po_detail_item
                INNER JOIN '.TB_PREF.'stock_master item ON item.stock_id=line.item_code
                WHERE line.grn_batch_id='.$receipt.' AND line.qty_recd>0
                ORDER BY line.item_code, line.id'.($lock ? ' FOR UPDATE' : '');
        $rows = self::rows($sql);
        $lines = [];
        $weight = 0.0;
        foreach ($rows as $row) {
            if (!has_stock_holding($row['mb_flag'])) {
                continue;
            }
            if (!is_purchased($row['mb_flag']) || $row['track_by'] !== 'none' || $row['has_serial_no']
                || $row['has_batch_no'] || $row['batch_id'] || !in_array($row['serial_numbers_json'], [null, '', '[]'], true)
                || $row['inventory_account'] === $account || (float) $row['unit_price'] <= 0) {
                throw new DomainException(_('Use a receipt of ordinary purchased stock with positive order values and a separate inventory account.'));
            }
            $row['weight'] = (float) $row['qty_recd'] * (float) $row['unit_price'];
            $row['qoh'] = self::availableStock($row['item_code'], $receipt, $goods['delivery_date'], $date, $lock);
            if ($row['qoh'] + 0.000001 < (float) $row['qty_recd']) {
                throw new DomainException(_('The stock from this receipt must still be on hand.'));
            }
            $lines[(int) $row['id']] = $row;
            $weight += $row['weight'];
        }
        if (!$lines) {
            throw new DomainException(_('The receipt has no eligible inventory lines.'));
        }

        if ($reverse) {
            $reversal = [];
            foreach ($posted as $entry) {
                $id = (int) substr($entry['source_ref'], strlen($prefix));
                $row = $lines[$id] ?? null;
                if (!$row || (string) $entry['inventory_account'] !== $row['inventory_account']) {
                    throw new DomainException(_('The original allocation account or item has changed.'));
                }
                $reversal[$id] = $row + ['amount' => -(float) $entry['amount'], 'source' => 'LR:'.$entry['trans_no'],
                    'original_axes' => [(int) $entry['dimension_id'], (int) $entry['dimension2_id']]];
            }
            $lines = $reversal;
        } else {
            $decimalPlaces = user_price_dec();
            $remaining = round2((float) $charge['amount'], $decimalPlaces);
            if (abs($remaining - (float) $charge['amount']) > 0.000001) {
                throw new DomainException(_('Set the price precision to match the posted clearing amount before allocating.'));
            }
            $lastId = array_key_last($lines);
            foreach ($lines as $id => &$row) {
                $amount = $id === $lastId ? $remaining : round2($remaining * $row['weight'] / $weight, $decimalPlaces);
                $row['amount'] = $amount;
                $row['source'] = $prefix.$id;
                $remaining = round2($remaining - $amount, $decimalPlaces);
                $weight -= $row['weight'];
            }
            unset($row);
            $lines = array_filter($lines, static fn ($row) => $row['amount'] > 0);
            if (!$lines) {
                throw new DomainException(_('The charge is below the posting precision.'));
            }
        }

        foreach ($lines as $row) {
            if (abs(round2($row['amount'], user_price_dec()) - $row['amount']) > 0.000001) {
                throw new DomainException(_('Set the price precision to match the original allocation before reversing.'));
            }
        }

        $plan = ['invoice' => $invoice, 'receipt' => $receipt, 'date' => $date, 'charge' => $charge, 'lines' => $lines];
        $plan['signature'] = hash('sha256', serialize($plan));
        return $plan;
    }

    /** Revalidate the reviewed plan under locks, then post all corrections or roll back all of them. */
    public static function apply(int $invoice, int $receipt, string $account, bool $reverse, string $signature): array
    {
        if (!user_check_access('SA_STANDARDCOST') || !user_check_access('SA_SUPPTRANSVIEW')) {
            throw new DomainException(_('You are not authorized to allocate landed cost.'));
        }
        if (!begin_transaction()) {
            throw new RuntimeException('Could not start landed cost posting.');
        }
        try {
            $plan = self::preview($invoice, $receipt, $account, $reverse, true);
            if (!hash_equals($plan['signature'], $signature)) {
                throw new DomainException(_('The source documents or stock changed. Preview the allocation again.'));
            }
            $journals = [];
            foreach ($plan['lines'] as $row) {
                $journals[] = self::write($plan, $row);
            }
            if (!commit_transaction()) {
                throw new RuntimeException('Could not commit landed cost posting.');
            }
            return $journals;
        } catch (Throwable $exception) {
            cancel_transaction();
            throw $exception;
        }
    }

    /** Lock a source document before checking whether a posted allocation prevents its void. */
    public static function blocksVoid(int $type, int $number): bool
    {
        if ($type === ST_SUPPINVOICE) {
            self::rows('SELECT trans_no FROM '.TB_PREF.'supp_trans WHERE type='.ST_SUPPINVOICE.' AND trans_no='.$number.' FOR UPDATE');
            $condition = 'original.source_ref LIKE '.db_escape('LC:'.$number.':%');
        } else {
            self::rows('SELECT id FROM '.TB_PREF.'grn_batch WHERE id='.$number.' FOR UPDATE');
            $condition = 'original.source_ref LIKE '.db_escape('LC:%:'.$number.':%:%');
        }
        return (bool) self::rows('SELECT original.trans_no FROM '.TB_PREF.'journal original
            WHERE original.type='.ST_COSTUPDATE.' AND '.$condition.' AND NOT EXISTS (
                SELECT 1 FROM '.TB_PREF.'journal reversal WHERE reversal.type=original.type
                    AND reversal.source_ref=CONCAT(\'LR:\',original.trans_no)) LIMIT 1 FOR UPDATE');
    }

    /** Find the one positive clearing debit and hold its parent invoice against concurrent voids. */
    private static function charge(int $invoice, string $account, bool $lock): array
    {
        $invoiceRow = self::rows('SELECT trans_no, tran_date, reference FROM '.TB_PREF.'supp_trans
            WHERE type='.ST_SUPPINVOICE.' AND trans_no='.$invoice.($lock ? ' FOR UPDATE' : ''));
        $rows = self::rows('SELECT g.counter, g.account, g.amount, g.dimension_id, g.dimension2_id
            FROM '.TB_PREF.'gl_trans g INNER JOIN '.TB_PREF.'chart_master account ON account.account_code=g.account
            INNER JOIN '.TB_PREF.'tag_associations link ON link.record_id=g.account
            INNER JOIN '.TB_PREF.'tags tag ON tag.id=link.tag_id
            WHERE g.type='.ST_SUPPINVOICE.' AND g.type_no='.$invoice.' AND g.account='.db_escape($account).'
            AND tag.type='.TAG_ACCOUNT.' AND tag.name=\'landed-cost-clearing\' AND tag.inactive=0
            AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'bank_accounts b WHERE b.account_code=g.account)
            AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'stock_master s WHERE s.inventory_account=g.account)
            AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'cust_branch b WHERE b.receivables_account=g.account)
            AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'suppliers s WHERE s.payable_account=g.account)
            AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'voided v WHERE v.type=g.type AND v.id=g.type_no)');
        if (count($invoiceRow) !== 1 || count($rows) !== 1 || (float) $rows[0]['amount'] <= 0) {
            throw new DomainException(_('The invoice must have one positive debit on the selected landed cost clearing account.'));
        }
        return $rows[0] + $invoiceRow[0];
    }

    /** Find a retained, posted goods receipt in the active company. */
    private static function receipt(int $receipt, bool $lock): array
    {
        $rows = self::rows('SELECT id, delivery_date FROM '.TB_PREF.'grn_batch receipt WHERE receipt.id='.$receipt.'
            AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'voided v WHERE v.type='.ST_SUPPRECEIVE.' AND v.id=receipt.id)'
            .($lock ? ' FOR UPDATE' : ''));
        if (!$rows) {
            throw new DomainException(_('The goods receipt was not found or has been voided.'));
        }
        return $rows[0];
    }

    /** Read stock under the same movement range lock used to admit the posting. */
    private static function availableStock(string $item, int $receipt, string $receivedOn, string $today, bool $lock): float
    {
        $quantity = $received = 0.0;
        $result = db_query('SELECT qty, trans_no, type, tran_date FROM '.TB_PREF.'stock_moves
            WHERE stock_id='.db_escape($item).' ORDER BY trans_id'.($lock ? ' FOR UPDATE' : ''), 'Could not read stock movement history');
        while ($move = db_fetch_assoc($result)) {
            $units = (float) $move['qty'];
            if ($units != 0.0 && ($move['tran_date'] > date2sql($today) || ($units < 0 && $move['tran_date'] >= $receivedOn))) {
                throw new DomainException(_('The receipt has subsequent stock issues or the item has future movements. Review its valuation separately.'));
            }
            if ((int) $move['type'] === ST_SUPPRECEIVE && (int) $move['trans_no'] === $receipt) {
                $received += $units;
            }
            $quantity += $units;
        }
        if ($received <= 0 || $quantity + 0.000001 < $received) {
            throw new DomainException(_('Stock from the receipt is no longer available for landed cost.'));
        }
        return $quantity;
    }

    /** Read posted allocation journals and their linked reversals using the existing source reference. */
    private static function posted(int $invoice, int $counter): array
    {
        return self::rows('SELECT j.trans_no, j.source_ref, j.amount, g.account AS inventory_account, g.dimension_id, g.dimension2_id,
            EXISTS (SELECT 1 FROM '.TB_PREF.'journal reversal WHERE reversal.type=j.type
                AND reversal.source_ref=CONCAT(\'LR:\',j.trans_no)) AS reversed
            FROM '.TB_PREF.'journal j INNER JOIN '.TB_PREF.'gl_trans g ON g.type=j.type AND g.type_no=j.trans_no AND g.amount>0
            WHERE j.type='.ST_COSTUPDATE.' AND j.source_ref LIKE '.db_escape('LC:'.$invoice.':%:'.$counter.':%').'
            ORDER BY j.trans_no');
    }

    /** Apply the value change through average material cost and the audited cost-update journal path. */
    private static function write(array $plan, array $row): int
    {
        global $Refs;
        $date = $plan['date'];
        $charge = $plan['charge'];
        $item = $row['item_code'];
        $current = get_unit_cost($item);
        if ($current + $row['amount'] / $row['qoh'] < 0) {
            throw new DomainException(_('The correction would make the item material cost negative.'));
        }
        $parent = purchasing_receipt_grn_line_parent($row['id']);
        $snapshot = purchasing_receipt_read_snapshot(ST_SUPPRECEIVE, $parent['document_key'], 'line', $parent['line_key']);
        $axes = $snapshot['revision']['axes'] ?? null;
        $pair = $axes ? [1 => (int) $axes[1]['value'], 2 => (int) $axes[2]['value']] : null;
        $cost = update_average_material_cost(null, $item, $row['amount'], 1, $date, true);
        $classification = inventory_classification_resolve_correction(ST_COSTUPDATE, $item, $pair, [
            'cost_source' => 'landed_cost', 'old_unit_cost' => inventory_classification_amount_text($current),
            'new_unit_cost' => inventory_classification_amount_text($cost), 'source_ref' => $row['source'],
            'value_change' => inventory_classification_amount_text($row['amount']),
        ]);
        if ($classification !== null && !$classification['ok']) {
            throw new DomainException(implode(' ', $classification['errors']));
        }
        $stock = get_stock_gl_code($item);
        $dim1 = (int) ($classification['axes'][1]['value'] ?? $pair[1] ?? $stock['dimension_id']);
        $dim2 = (int) ($classification['axes'][2]['value'] ?? $pair[2] ?? $stock['dimension2_id']);
        if (isset($row['original_axes']) && $row['original_axes'] !== [$dim1, $dim2]) {
            throw new DomainException(_('The original tracking classification is no longer available for this reversal.'));
        }
        $cart = new \items_cart(ST_COSTUPDATE);
        $cart->tran_date = $cart->doc_date = $cart->event_date = $date;
        $cart->reference = $Refs->get_next(ST_COSTUPDATE, null, $date);
        $cart->source_ref = $row['source'];
        $cart->memo_ = sprintf(_('Landed cost for item %s, supplier invoice %d, receipt %d'), $item, $plan['invoice'], $plan['receipt']);
        $cart->add_gl_item($row['inventory_account'], $dim1, $dim2, $row['amount']);
        $cart->add_gl_item($charge['account'], (int) $charge['dimension_id'], (int) $charge['dimension2_id'], -$row['amount']);
        $journal = write_journal_entries($cart);
        if (!$journal) {
            throw new RuntimeException('Could not write landed cost journal.');
        }
        if ($classification !== null) {
            inventory_classification_record_correction(ST_COSTUPDATE, $journal, $date, $classification, $row['qoh']);
        }
        return $journal;
    }

    /** Read a bounded document lookup from the active company without swallowing database errors. */
    private static function rows(string $sql): array
    {
        $result = db_query($sql, 'Could not read landed cost records');
        if ($result === false) {
            throw new RuntimeException('Could not read landed cost records.');
        }
        $rows = [];
        while ($row = db_fetch_assoc($result)) {
            $rows[] = $row;
        }
        return $rows;
    }
}
