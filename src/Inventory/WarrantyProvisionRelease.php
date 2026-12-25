<?php

namespace Notrinos\Inventory;

/**
 * Warranty provisions that are no longer needed. A user reviews the list and posts the release as one journal entry.
 * Nothing is posted without that review.
 */
final class WarrantyProvisionRelease
{
    /** Claim states that end the work on a claimed unit. */
    private const DONE = array('resolved', 'replaced', 'closed');

    /** Claim states with work and cost still to come. */
    private const OPEN = array('open', 'acknowledged', 'in_repair');

    /**
     * List the provisions that are due on a date.
     *
     * The whole rest of a provision is due after the last day of the cover, unless a covered claim is still open.
     * Before that day, a covered claim that is done makes the share of one unit due, once.
     *
     * @param string $date        Release date (display format)
     * @param int    $customer_id Customer, 0 for all
     * @param string $stock_id    Item, '' for all
     * @return array Rows by key (E and the accrual, or C and the claim). The field waiting names an open claim.
     */
    public static function due($date, $customer_id = 0, $stock_id = ''): array
    {
        $day = date2sql($date);
        $claims = self::claims($customer_id, $stock_id);
        $released = self::releasedClaims();
        $rows = $running = array();
        foreach (self::outstanding($day, $customer_id, $stock_id) as $accrual) {
            if ($accrual['cover_end'] === null || $accrual['cover_end'] >= $day) {
                $running[] = $accrual;
                continue;
            }
            $waiting = '';
            foreach ($claims as $claim)
                if ($waiting === '' && in_array($claim['status'], self::OPEN, true) && self::concerns($claim, $accrual))
                    $waiting = $claim['reference'];
            $rows['E'.$accrual['id']] = self::row($accrual, $accrual['left'], $waiting, null);
        }
        foreach ($claims as $claim) {
            $finished = $claim['resolution_date'] ?: $claim['claim_date'];
            if (!in_array($claim['status'], self::DONE, true) || $finished > $day || isset($released['claims'][$claim['id']])
                // A closed claim without a resolution may have been rejected.
                || ($claim['status'] === 'closed' && !$claim['resolution_date']))
                continue;
            $matches = array();
            foreach ($running as $index => $accrual)
                if (self::concerns($claim, $accrual))
                    $matches[$accrual['trans_no']][] = $index;
            // Without a serial number the goods must come from a single delivery, otherwise the expiry releases them.
            if (count($matches) !== 1)
                continue;
            foreach (reset($matches) as $index) {
                $unit = $claim['serial_id'] ? $running[$index]['trans_no'].'/'.$claim['serial_id'] : '';
                $amount = min(self::unitShare($running[$index]), $running[$index]['left']);
                if ($amount <= 0 || ($unit !== '' && isset($released['units'][$unit])))
                    continue;
                $rows['C'.$claim['id']] = self::row($running[$index], $amount, '', $claim);
                $running[$index]['left'] = round($running[$index]['left'] - $amount, 6);
                if ($unit !== '')
                    $released['units'][$unit] = true;
                break;
            }
        }
        return $rows;
    }

    /**
     * Check the rows that a user picked against the list as it is now.
     *
     * @param array  $picked Reviewed amount by row key
     * @param string $date   Release date (display format)
     * @return array rows, and error with the reason to refuse or ''
     */
    public static function review($picked, $date): array
    {
        $answer = array('rows' => array(), 'error' => '');
        if (!is_date($date) || date1_greater_date2($date, Today()))
            $answer['error'] = _('Enter a release date that is not in the future.');
        elseif (!is_date_in_fiscalyear($date))
            $answer['error'] = _('The entered date is out of fiscal year or is closed for further data entry.');
        elseif (!$picked)
            $answer['error'] = _('Tick at least one provision to release.');
        if ($answer['error'] !== '')
            return $answer;
        $due = self::due($date);
        foreach ($picked as $key => $amount) {
            if (!isset($due[$key]) || $due[$key]['waiting'] !== '' || abs($due[$key]['amount'] - (float)$amount) > 0.000001) {
                $answer['error'] = _('The list has changed since you opened it. Nothing was posted. Review the list and post again.');
                return $answer;
            }
            // The ledger rounds to the decimals of the user, so fewer decimals would leave a rest or release too much.
            if (abs(round2($due[$key]['amount'], user_price_dec()) - $due[$key]['amount']) > 0.000001) {
                $answer['error'] = sprintf(_('The provision of delivery %s has more decimals than you post with. Nothing was posted. Raise the decimals for prices in your Preferences and post again.'), $due[$key]['trans_no']);
                return $answer;
            }
            $answer['rows'][$key] = $due[$key];
        }
        return $answer;
    }

    /**
     * Post the picked provisions as one journal entry, or nothing at all.
     *
     * @param array  $picked    Reviewed amount by row key
     * @param string $date      Release date (display format)
     * @param string $memo      Memo of the journal entry
     * @param string $reference Reference reserved by an approval request, or ''
     * @return array trans_no, 0 when nothing was posted, and error with the reason or ''
     */
    public static function post($picked, $date, $memo = '', $reference = ''): array
    {
        global $Refs;

        if (!begin_transaction())
            return array('trans_no' => 0, 'error' => _('The release could not be posted.'));
        // One release at a time: the list, the entry number and the reference are read under this lock.
        db_query('SELECT id FROM '.TB_PREF.'reflines WHERE trans_type='.ST_JOURNAL.' ORDER BY id FOR UPDATE', 'could not lock journal numbering');
        $review = self::review($picked, $date);
        if ($review['error'] !== '') {
            cancel_transaction();
            return array('trans_no' => 0, 'error' => $review['error']);
        }
        if ($reference === '' || db_num_rows(db_query('SELECT trans_no FROM '.TB_PREF.'journal WHERE type='.ST_JOURNAL
                .' AND reference='.db_escape($reference).' FOR UPDATE', 'could not check journal reference')))
            $reference = $Refs->get_next(ST_JOURNAL, null, $date);
        $trans_no = get_next_trans_no(ST_JOURNAL);
        $total = 0;
        foreach ($review['rows'] as $row) {
            $note = $row['claim_id'] ? 'claim '.$row['claim_id'].' ('.$row['claim'].')' : 'cover ended '.$row['cover_end'];
            try {
                $done = !($row['claim_id'] && self::isReleased($row['claim_id']))
                    && release_warranty_provision(ST_JOURNAL, $trans_no, $date, html_entity_decode($row['stock_id'], ENT_QUOTES), $row['customer_id'],
                        $row['amount'], $row['serial_id'], $row['batch_id'], $note, 0, 0, $row['accrual_id']);
            } catch (\DimensionFinancialReferenceWriteException $exception) {
                $done = false;
            }
            if (!$done) {
                cancel_transaction();
                return array('trans_no' => 0, 'error' => sprintf(
                    _('The provision of delivery %s for item %s could not be released. Nothing was posted. Check that its accounts are active and its tracking values are open.'),
                    $row['trans_no'], $row['stock_id']));
            }
            $total += $row['amount'];
        }
        add_journal(ST_JOURNAL, $trans_no, $total, $date, get_company_currency(), $reference, '', 1, $date, $date);
        $Refs->save(ST_JOURNAL, $trans_no, $reference);
        add_comments(ST_JOURNAL, $trans_no, $date, $memo === '' ? _('Warranty provision release') : $memo);
        add_audit_trail(ST_JOURNAL, $trans_no, $date);
        if (!commit_transaction()) {
            cancel_transaction();
            return array('trans_no' => 0, 'error' => _('The release could not be posted.'));
        }
        return array('trans_no' => (int)$trans_no, 'error' => '');
    }

    /**
     * Describe the release as a journal for the approval workflow. The approval posts it through post().
     *
     * @param array  $picked Reviewed amount by row key
     * @param array  $rows   Reviewed rows
     * @param string $date   Release date (display format)
     * @param string $memo   Memo of the journal entry
     * @return array Draft data
     */
    public static function draft($picked, $rows, $date, $memo): array
    {
        global $Refs;

        $cart = new \items_cart(ST_JOURNAL);
        $cart->tran_date = $cart->doc_date = $cart->event_date = $date;
        $cart->reference = $Refs->get_next(ST_JOURNAL, null, $date);
        $cart->memo_ = $memo === '' ? _('Warranty provision release') : $memo;
        $cart->currency = get_company_currency();
        $cart->rate = 1;
        $cart->tax_info = false;
        foreach ($rows as $row)
            foreach (array(array($row['provision_account'], $row['amount']), array($row['expense_account'], -$row['amount'])) as list($account, $amount))
                $cart->add_gl_item($account, $row['dimension_id'], $row['dimension2_id'], $amount, _('Warranty provision release'));
        $draft = collect_items_cart_data($cart);
        $draft['warranty_provision_release'] = array('picked' => $picked, 'date' => date2sql($date));
        return $draft;
    }

    /** Whether a journal entry released warranty provisions. It can be voided, but not edited. */
    public static function isReleaseJournal($trans_no): bool
    {
        return (bool)db_num_rows(db_query('SELECT id FROM '.TB_PREF.'warranty_provision_log WHERE trans_type='.ST_JOURNAL
            .' AND trans_no='.(int)$trans_no." AND provision_type='release' LIMIT 1", 'could not check warranty releases'));
    }

    /** One line of the list. */
    private static function row($accrual, $amount, $waiting, $claim): array
    {
        return array('accrual_id' => (int)$accrual['id'], 'amount' => (float)$amount, 'waiting' => $waiting,
            'claim_id' => $claim ? (int)$claim['id'] : 0, 'claim' => $claim ? $claim['reference'] : '',
            'serial_id' => $claim ? $claim['serial_id'] : null, 'batch_id' => $claim ? $claim['batch_id'] : null,
            'serial_no' => $claim ? $claim['serial_no'] : '', 'batch_no' => $claim ? $claim['batch_no'] : '') + $accrual;
    }

    /** Posted accruals with an amount left: those past their cover, and those of a customer with a claim for the item. */
    private static function outstanding($day, $customer_id, $stock_id): array
    {
        $prefix = 'Provision release: accrual ';
        $sql = "SELECT * FROM (SELECT a.id, a.trans_type, a.trans_no, a.stock_id, a.customer_id, a.amount AS accrued, a.tran_date, a.dimension_id, a.dimension2_id,
                IFNULL(r.released, 0) AS released, ROUND(a.amount - IFNULL(r.released, 0), 6) AS `left`,
                GREATEST(a.warranty_end, IFNULL(s.warranty_end, a.warranty_end)) AS cover_end, a.warranty_end,
                sm.description AS item_description, dm.name AS customer_name, g.account AS expense_account,
                (SELECT p.account FROM ".TB_PREF."gl_trans p WHERE p.type=g.type AND p.type_no=g.type_no AND p.counter>g.counter
                    AND p.amount=-g.amount ORDER BY p.counter LIMIT 1) AS provision_account
            FROM ".TB_PREF."warranty_provision_log a
            JOIN ".TB_PREF."gl_trans g ON g.counter=a.gl_trans_id AND g.amount>0
            LEFT JOIN (SELECT CAST(SUBSTRING_INDEX(SUBSTRING(l.notes, ".(strlen($prefix) + 1)."), ';', 1) AS UNSIGNED) AS accrual, SUM(l.amount) AS released
                FROM ".TB_PREF."warranty_provision_log l WHERE l.provision_type='release' AND l.notes LIKE ".db_escape($prefix.'%')."
                AND ".warranty_provision_log_is_current('l')." GROUP BY 1) r ON r.accrual=a.id
            LEFT JOIN (SELECT delivery_id, stock_id, MAX(warranty_end) AS warranty_end FROM ".TB_PREF."serial_numbers
                WHERE delivery_id IS NOT NULL AND warranty_end IS NOT NULL GROUP BY delivery_id, stock_id) s
                ON a.trans_type=".ST_CUSTDELIVERY." AND s.delivery_id=a.trans_no AND s.stock_id=a.stock_id
            LEFT JOIN ".TB_PREF."stock_master sm ON sm.stock_id=a.stock_id
            LEFT JOIN ".TB_PREF."debtors_master dm ON dm.debtor_no=a.customer_id
            WHERE a.provision_type='accrual' AND a.tran_date<=".db_escape($day)
            .($customer_id > 0 ? ' AND a.customer_id='.(int)$customer_id : '')
            .($stock_id !== '' ? ' AND a.stock_id='.db_escape($stock_id) : '').") due
            WHERE `left`>0 AND (cover_end<".db_escape($day)." OR EXISTS (SELECT 1 FROM ".TB_PREF."warranty_claims c
                WHERE c.customer_id=due.customer_id AND c.stock_id=due.stock_id AND c.warranty_valid=1))
            ORDER BY cover_end, id";
        $rows = array();
        $result = db_query($sql, 'could not list warranty provisions');
        while ($row = db_fetch_assoc($result))
            $rows[] = $row;
        return $rows;
    }

    /** Claims that count as covered by the warranty, with the deliveries their goods came from when that is known. */
    private static function claims($customer_id, $stock_id): array
    {
        $sql = "SELECT c.id, c.reference, c.serial_id, c.batch_id, c.stock_id, c.customer_id, c.claim_date, c.status, c.resolution_date,
                s.serial_no, s.delivery_id, b.batch_no
            FROM ".TB_PREF."warranty_claims c LEFT JOIN ".TB_PREF."serial_numbers s ON s.id=c.serial_id
            LEFT JOIN ".TB_PREF."stock_batches b ON b.id=c.batch_id
            WHERE c.warranty_valid=1 AND c.status<>'rejected'"
            .($customer_id > 0 ? ' AND c.customer_id='.(int)$customer_id : '')
            .($stock_id !== '' ? ' AND c.stock_id='.db_escape($stock_id) : '').' ORDER BY c.id';
        $claims = array();
        $result = db_query($sql, 'could not list warranty claims');
        while ($claim = db_fetch_assoc($result)) {
            $claim['deliveries'] = null;
            if ($claim['delivery_id'])
                $claim['deliveries'] = array((int)$claim['delivery_id']);
            elseif ($claim['batch_id'])
                $claim['deliveries'] = self::deliveriesOfLot($claim['batch_id']);
            $claims[] = $claim;
        }
        return $claims;
    }

    /** Whether a claim is about goods that an accrual was made for. */
    private static function concerns($claim, $accrual): bool
    {
        return (int)$claim['customer_id'] === (int)$accrual['customer_id'] && $claim['stock_id'] === $accrual['stock_id']
            && $claim['claim_date'] >= $accrual['tran_date'] && $claim['claim_date'] <= $accrual['cover_end']
            && ($claim['deliveries'] === null || in_array((int)$accrual['trans_no'], $claim['deliveries'], true));
    }

    /** Deliveries that shipped a lot. */
    private static function deliveriesOfLot($batch_id): array
    {
        $found = array();
        $result = db_query('SELECT DISTINCT trans_no FROM '.TB_PREF.'batch_movements WHERE trans_type='.ST_CUSTDELIVERY
            .' AND batch_id='.(int)$batch_id, 'could not find the deliveries of a lot');
        while ($row = db_fetch($result))
            $found[] = (int)$row['trans_no'];
        return $found;
    }

    /** What the accruals of a delivery hold for one unit of the item. */
    private static function unitShare($accrual): float
    {
        $where = ' AND stock_id='.db_escape(html_entity_decode($accrual['stock_id'], ENT_QUOTES));
        $quantity = db_fetch(db_query('SELECT SUM(quantity) AS quantity FROM '.TB_PREF.'debtor_trans_details WHERE debtor_trans_type='
            .(int)$accrual['trans_type'].' AND debtor_trans_no='.(int)$accrual['trans_no'].$where, 'could not read the delivered quantity'));
        $accrued = db_fetch(db_query('SELECT SUM(l.amount) AS amount FROM '.TB_PREF.'warranty_provision_log l JOIN '.TB_PREF
            ."gl_trans g ON g.counter=l.gl_trans_id AND g.amount>0 WHERE l.provision_type='accrual' AND l.trans_type=".(int)$accrual['trans_type']
            .' AND l.trans_no='.(int)$accrual['trans_no'].$where, 'could not read the accrued amount'));
        return $quantity && $quantity['quantity'] > 0
            ? (float)round2($accrued['amount'] / max(1, (float)$quantity['quantity']), user_price_dec()) : 0.0;
    }

    /** Claims and units whose share was released by an entry that is still posted. */
    private static function releasedClaims(): array
    {
        $found = array('claims' => array(), 'units' => array());
        $result = db_query("SELECT l.serial_id, l.notes, a.trans_no FROM ".TB_PREF."warranty_provision_log l LEFT JOIN ".TB_PREF
            ."warranty_provision_log a ON a.id=CAST(SUBSTRING_INDEX(SUBSTRING(l.notes, 28), ';', 1) AS UNSIGNED)
            WHERE l.provision_type='release' AND l.notes LIKE 'Provision release: accrual %; claim %' AND "
            .warranty_provision_log_is_current('l'), 'could not list released claims');
        while ($row = db_fetch($result)) {
            $found['claims'][(int)substr($row['notes'], strpos($row['notes'], '; claim ') + 8)] = true;
            if ($row['serial_id'])
                $found['units'][$row['trans_no'].'/'.$row['serial_id']] = true;
        }
        return $found;
    }

    /** Whether the share of a claim is released, read from the current rows and not from an older view of the data. */
    private static function isReleased($claim_id): bool
    {
        $result = db_query("SELECT l.id FROM ".TB_PREF."warranty_provision_log l WHERE l.provision_type='release' AND l.notes LIKE "
            .db_escape('Provision release: accrual %; claim '.(int)$claim_id.' (%').' AND '.warranty_provision_log_is_current('l')
            .' FOR UPDATE', 'could not check a released claim');
        return (bool)db_num_rows($result);
    }
}
