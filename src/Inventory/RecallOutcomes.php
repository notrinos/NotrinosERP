<?php

namespace Notrinos\Inventory;

/**
 * Outcomes of recalled items.
 *
 * Every item of a recall needs an outcome before the campaign can close or be cancelled. The outcome is requested on
 * the campaign and takes effect only when the shared approval workflow approves it, by someone other than the
 * people who ran the recall. Released goods go to quarantine with a pending inspection; only a pass frees them.
 */
final class RecallOutcomes
{
    /** Load the inventory functions these methods call. */
    private static function load(): void
    {
        global $path_to_root;
        require_once $path_to_root.'/inventory/includes/db/warranty_recall_db.inc';
        require_once $path_to_root.'/inventory/includes/db/serial_batch_db.inc';
        require_once $path_to_root.'/inventory/includes/db/serial_numbers_db.inc';
        require_once $path_to_root.'/inventory/includes/db/stock_batches_db.inc';
        require_once $path_to_root.'/inventory/includes/db/quality_inspection_db.inc';
        require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_config_tracking_db.inc';
    }

    /**
     * Where a recalled item is, which decides the outcomes it can get.
     *
     * @param array $item Recall item row
     * @return string 'site' for goods we hold, 'customer' for goods a customer holds, 'gone' for a scrapped serial
     */
    public static function position($item)
    {
        self::load();
        if (!$item['serial_id'])
            return $item['customer_id'] ? 'customer' : 'site';
        $serial = db_fetch(db_query("SELECT status FROM ".TB_PREF."serial_numbers WHERE id=".(int)$item['serial_id'],
            'could not locate recalled serial'));
        if (!$serial || $serial['status'] === 'scrapped')
            return 'gone';
        if ($serial['status'] !== 'recalled')
            return in_array($serial['status'], array('delivered', 'in_repair'), true) ? 'customer' : 'site';
        $previous = self::previousStatus($item['serial_id']);
        if ($previous === '')
            return $item['customer_id'] ? 'customer' : 'site';
        return in_array($previous, array('delivered', 'in_repair'), true) ? 'customer' : 'site';
    }

    /**
     * Status a serial had before it was recalled.
     *
     * @param int $serial_id Serial ID
     * @return string Status code, or an empty string when the recall left no movement
     */
    private static function previousStatus($serial_id)
    {
        $row = db_fetch(db_query("SELECT from_status FROM ".TB_PREF."serial_movements WHERE serial_id=".(int)$serial_id
            ." AND to_status='recalled' AND from_status<>'recalled' ORDER BY id DESC LIMIT 1", 'could not read recall movement'));
        return $row ? (string)$row['from_status'] : '';
    }

    /**
     * Outcomes that can be requested for one recalled item.
     *
     * @param array $item Recall item row
     * @return array Outcome code => label
     */
    public static function choices($item)
    {
        self::load();
        if (!in_array($item['status'], recall_undecided_statuses(), true))
            return array();
        $position = self::position($item);
        if ($position === 'gone')
            return array('scrapped' => _('Already scrapped'));
        if ($position === 'customer')
            return array(
                'released'    => _('Release to the customer'),
                'repaired'    => _('Repaired'),
                'replaced'    => _('Replaced'),
                'refunded'    => _('Refunded'),
                'unreachable' => _('Unreachable'),
            );
        return array(
            'released'        => _('Release to quarantine for inspection'),
            'scrapped'        => _('Scrap'),
            'supplier_return' => _('Return to supplier'),
        );
    }

    /**
     * People who ran a recall: its creator and everyone who executed it. They cannot approve its outcomes.
     *
     * @param int $campaign_id Campaign ID
     * @return int[] User IDs
     */
    public static function operators($campaign_id)
    {
        self::load();
        $campaign_id = (int)$campaign_id;
        $reference = db_escape('RC-'.$campaign_id);
        $rows = db_query("SELECT created_by FROM ".TB_PREF."recall_campaigns WHERE id=".$campaign_id."
            UNION SELECT m.created_by FROM ".TB_PREF."serial_movements m JOIN ".TB_PREF."recall_items i ON i.serial_id=m.serial_id
                WHERE i.recall_id=".$campaign_id." AND m.trans_type=0 AND m.reference=".$reference."
            UNION SELECT m.created_by FROM ".TB_PREF."batch_movements m JOIN ".TB_PREF."recall_items i ON i.batch_id=m.batch_id
                WHERE i.recall_id=".$campaign_id." AND m.trans_type=0 AND m.reference=".$reference, 'could not read recall operators');
        $users = array();
        while ($row = db_fetch($rows))
            if ($row['created_by'])
                $users[] = (int)$row['created_by'];
        return $users;
    }

    /**
     * Items whose outcome waits for approval.
     *
     * @return array|false Recall item ID => approval draft ID, or false when a pending request cannot be read
     */
    public static function pending()
    {
        self::load();
        $rows = db_query("SELECT id,draft_data FROM ".TB_PREF."approval_drafts WHERE trans_type=".ST_RECALL_OUTCOME
            ." AND status=".APPROVAL_STATUS_PENDING." ORDER BY id", 'could not read pending recall outcomes');
        if (!$rows)
            return false;
        $pending = array();
        while ($row = db_fetch($rows)) {
            $data = get_approval_workflow_service()->decodeStoredDraftData($row['draft_data']);
            if (!is_array($data) || !isset($data['items']) || !is_array($data['items']))
                return false;
            foreach ($data['items'] as $item)
                $pending[(int)$item['item_id']] = (int)$row['id'];
        }
        return $pending;
    }

    /**
     * Quantity of a lot at each site that still holds some.
     *
     * @param int $batch_id Lot ID
     * @return array Location code => quantity
     */
    private static function lotSites($batch_id)
    {
        $rows = db_query("SELECT loc_code,SUM(quantity) AS qty FROM ".TB_PREF."batch_movements WHERE batch_id=".(int)$batch_id
            ." AND loc_code<>'' GROUP BY loc_code ORDER BY loc_code", 'could not read recalled lot quantity');
        $sites = array();
        while ($row = db_fetch($rows))
            if (round($row['qty'], 4) > 0)
                $sites[$row['loc_code']] = round($row['qty'], 4);
        return $sites;
    }

    /**
     * Give the stock on site its own item when a lot was recalled before such items were recorded.
     *
     * @param int $campaign_id Campaign ID
     * @return int Number of items added
     */
    public static function addMissingSiteItems($campaign_id)
    {
        self::load();
        $rows = db_query("SELECT batch_id,MAX(customer_id IS NULL) AS has_site FROM ".TB_PREF."recall_items WHERE recall_id="
            .(int)$campaign_id." AND serial_id IS NULL AND batch_id IS NOT NULL GROUP BY batch_id", 'could not read recalled lots');
        $lots = array();
        while ($row = db_fetch($rows))
            if (!$row['has_site'])
                $lots[] = (int)$row['batch_id'];
        $added = 0;
        foreach ($lots as $batch_id)
            if (self::lotSites($batch_id)) {
                add_recall_item($campaign_id, null, $batch_id, null, _('Stock on site'));
                $added++;
            }
        return $added;
    }

    /**
     * Request outcomes for items of a running recall. Nothing changes until the request is approved.
     *
     * @param int    $campaign_id Campaign ID
     * @param array  $outcomes    Recall item ID => outcome code
     * @param string $reason      Reason shown to the approver
     * @return bool|string True when the request waits for approval, otherwise the refusal to display
     */
    public static function submit($campaign_id, $outcomes, $reason)
    {
        self::load();
        // Page input and stored titles are HTML-encoded. The request keeps plain text.
        $reason = trim(html_entity_decode($reason, ENT_QUOTES, 'UTF-8'));
        if (!$outcomes)
            return _('Choose an outcome for at least one item.');
        if ($reason === '')
            return _('Enter the reason for these outcomes.');
        if (!begin_transaction())
            return _('Could not save the request.');
        db_query("SELECT id FROM ".TB_PREF."recall_campaigns WHERE id=".(int)$campaign_id." FOR UPDATE", 'could not lock recall');
        $campaign = get_recall_campaign($campaign_id);
        $pending = self::pending();
        $refusal = '';
        if (!$campaign || !in_array($campaign['status'], array('active', 'in_progress'), true))
            $refusal = _('Outcomes can be requested only while the recall is active.');
        elseif ($pending === false)
            $refusal = _('Another request could not be read. Ask an administrator to check the approval queue.');
        $lines = array();
        $value = 0;
        foreach ($refusal === '' ? $outcomes : array() as $item_id => $outcome) {
            $item = db_fetch(db_query("SELECT * FROM ".TB_PREF."recall_items WHERE id=".(int)$item_id
                ." AND recall_id=".(int)$campaign_id." FOR UPDATE", 'could not lock recall item'));
            $choices = $item ? self::choices($item) : array();
            if (!isset($choices[$outcome]) || isset($pending[(int)$item_id])) {
                $refusal = sprintf(_('Item #%d cannot get this outcome. It may already be decided or waiting for approval.'), $item_id);
                break;
            }
            $quantity = 0;
            if (self::position($item) === 'site')
                $quantity = $item['serial_id'] ? 1 : array_sum(self::lotSites($item['batch_id']));
            $value += $quantity * get_unit_cost($campaign['stock_id']);
            $lines[] = array('item_id' => (int)$item_id, 'outcome' => $outcome, 'outcome_label' => $choices[$outcome],
                'serial_id' => (int)$item['serial_id'], 'batch_id' => (int)$item['batch_id'], 'customer_id' => (int)$item['customer_id'],
                'quantity' => $quantity);
        }
        if ($refusal === '') {
            $result = get_approval_workflow_service()->submit(ST_RECALL_OUTCOME, array(
                    'recall_id' => (int)$campaign_id, 'reference' => $campaign['reference'], 'title' => html_entity_decode($campaign['title'], ENT_QUOTES, 'UTF-8'),
                    'stock_id' => $campaign['stock_id'], 'items' => $lines, 'reason' => $reason),
                round2($value, user_price_dec()), array('recall_id' => (int)$campaign_id, 'currency' => get_company_pref('curr_default'),
                    'summary' => sprintf(_('Recall %s, items: %d'), $campaign['reference'], count($lines))));
            if (in_array($result['status'], array('no_workflow', 'no_approvers'), true))
                $refusal = _('Nobody can approve this request yet. In Setup, Approval Workflows, add a rule for Recall Outcome with an approver who does not run recalls.');
            elseif ($result['status'] !== 'pending')
                $refusal = _('Could not save the request.');
        }
        if ($refusal === '' && commit_transaction())
            return true;
        cancel_transaction();
        return $refusal !== '' ? $refusal : _('Could not save the request.');
    }

    /**
     * Approval check: nobody who ran the recall may approve its outcomes. The workflow itself refuses the requester.
     *
     * @param string     $action   Workflow action
     * @param array      $data     Request data
     * @param array|null $draft    Approval draft
     * @param array      $actor    user_id and role_id of the person acting
     * @param string     $comments Comments
     * @return bool
     */
    public static function validate($action, $data, $draft, $actor, $comments)
    {
        self::load();
        if (!is_array($data) || empty($data['recall_id']) || empty($data['items']) || !is_array($data['items']))
            return false;
        if ($action !== 'approve' || !in_array((int)$actor['user_id'], self::operators($data['recall_id']), true))
            return true;
        display_error(_('You ran this recall. Someone else must approve its outcomes.'));
        return false;
    }

    /**
     * Apply an approved request. Runs inside the approval transaction, so one refusal leaves every item undecided.
     *
     * @param array $data Request data
     * @return int|false Campaign ID, or false when refused
     */
    public static function apply($data)
    {
        self::load();
        $campaign_id = (int)$data['recall_id'];
        if (empty($GLOBALS['transaction_level']))
            return false;
        db_query("SELECT id FROM ".TB_PREF."recall_campaigns WHERE id=".$campaign_id." FOR UPDATE", 'could not lock recall');
        $campaign = get_recall_campaign($campaign_id);
        if (!$campaign || !in_array($campaign['status'], array('active', 'in_progress'), true)) {
            display_error(_('The recall is no longer active.'));
            return false;
        }
        foreach ($data['items'] as $line) {
            $item = db_fetch(db_query("SELECT * FROM ".TB_PREF."recall_items WHERE id=".(int)$line['item_id']
                ." AND recall_id=".$campaign_id." FOR UPDATE", 'could not lock recall item'));
            $choices = $item ? self::choices($item) : array();
            if (!isset($choices[$line['outcome']])) {
                display_error(sprintf(_('Item #%d changed after this request was made. Reject the request and ask for a new one.'), $line['item_id']));
                return false;
            }
            $position = self::position($item);
            db_query("UPDATE ".TB_PREF."recall_items SET status=".db_escape($line['outcome']).",resolution_date=CURDATE(),notes="
                .db_escape($data['reason'])." WHERE id=".(int)$item['id'], 'could not save recall outcome');
            $applied = true;
            if ($position === 'site')
                $applied = self::applyOnSite($campaign, $item, $line['outcome']);
            elseif ($position === 'customer' && $item['serial_id'])
                $applied = self::applyToCustomer($campaign, $item, $line['outcome']);
            if (!$applied) {
                display_error(sprintf(_('Item #%d could not be processed. No outcome was applied.'), $item['id']));
                return false;
            }
            if ($item['serial_id'] && $item['batch_id'])
                self::liftSerialLot($item['batch_id']);
        }
        update_recall_campaign_totals($campaign_id);
        return $campaign_id;
    }

    /**
     * Apply the outcome of a serial that a customer holds. A unit judged safe or repaired returns to its former status.
     * Replaced, refunded and unreachable units stay recalled, so that they cannot come back into use.
     *
     * @param array  $campaign Campaign row
     * @param array  $item     Recall item row
     * @param string $outcome  Outcome code
     * @return bool
     */
    private static function applyToCustomer($campaign, $item, $outcome)
    {
        $serial = get_serial_number($item['serial_id']);
        $keep_recalled = !in_array($outcome, array('released', 'repaired'), true)
            || tracking_has_open_recall($item['serial_id'], $item['batch_id']);
        if ($keep_recalled)
            $status = $serial['status'] === 'delivered' ? 'recalled' : $serial['status'];
        else
            $status = $serial['status'] === 'recalled' ? (self::previousStatus($serial['id']) ?: 'delivered') : $serial['status'];
        if ($status !== $serial['status'])
            update_serial_status($serial['id'], $status, 0, 0, $serial['loc_code'], null, null, $campaign['reference'],
                sprintf(_('Recall outcome: %s'), get_recall_item_status_label($outcome)));
        return true;
    }

    /**
     * Apply the outcome of goods on site.
     *
     * @param array  $campaign Campaign row
     * @param array  $item     Recall item row
     * @param string $outcome  released, scrapped or supplier_return
     * @return bool
     */
    private static function applyOnSite($campaign, $item, $outcome)
    {
        // Another recall that still waits for its decision keeps the goods. Its own release opens the inspection.
        $other_recall = tracking_has_open_recall($item['serial_id'], $item['batch_id']);
        if ($outcome === 'released')
            return $other_recall || self::release($campaign, $item);
        if ($other_recall && $outcome === 'scrapped') {
            display_error(_('These goods also belong to another open recall. Release them there first, or scrap them there.'));
            return false;
        }
        if (!$other_recall)
            self::failOpenInspections($item);
        if ($outcome === 'supplier_return')
            return self::keepForSupplier($campaign, $item);
        return $item['serial_id'] ? self::scrapSerial($campaign, $item) : self::scrapLot($campaign, $item);
    }

    /**
     * Put released goods in quarantine with a pending inspection. Goods held for another reason keep that hold.
     *
     * @param array $campaign Campaign row
     * @param array $item     Recall item row
     * @return bool
     */
    private static function release($campaign, $item)
    {
        $note = sprintf(_('Released from recall %s. Inspect before use.'), $campaign['reference']);
        $identity = $item['serial_id'] ? "serial_id=".(int)$item['serial_id'] : "serial_id IS NULL AND batch_id=".(int)$item['batch_id'];
        $pending = db_num_rows(db_query("SELECT id FROM ".TB_PREF."quality_inspections WHERE inspection_type='recall' AND result='pending' AND "
            .$identity." FOR UPDATE", 'could not check recall inspections')) > 0;
        if ($item['serial_id']) {
            $serial = get_serial_number($item['serial_id']);
            $open_return = db_num_rows(db_query("SELECT l.line_id FROM ".TB_PREF."wh_return_order_lines l JOIN ".TB_PREF."wh_return_orders o
                ON o.return_id=l.return_id WHERE o.status IN ('received','inspected') AND o.return_type='customer' AND l.serial_id="
                .(int)$item['serial_id'], 'could not check open returns')) > 0;
            // A return that is still open inspects its goods itself. A quarantine for another reason stays as it is.
            if ($pending || in_array($serial['status'], array('quarantine', 'expired'), true) || ($serial['status'] === 'returned' && $open_return))
                return true;
            // Goods on the move keep their status. The pending inspection stops them at their next step.
            if (in_array($serial['status'], array('recalled', 'available', 'returned'), true))
                update_serial_status($serial['id'], 'quarantine', 0, 0, $serial['loc_code'], null, null, $campaign['reference'], $note);
            hold_recalled_bin_stock($serial['stock_id'], $serial['id'], null);
            add_quality_inspection($serial['stock_id'], 'recall', ST_RECALL_OUTCOME, $item['id'], 1, $serial['loc_code'],
                $serial['batch_id'], $serial['id'], $note);
            return true;
        }
        $lot = get_stock_batch($item['batch_id']);
        if ($pending || !in_array($lot['status'], array('recalled', 'active'), true))
            return true;
        $sites = self::lotSites($lot['id']);
        if (!$sites) {
            // Nothing left to inspect here. Units that customers bring back are inspected by their return.
            update_batch_status($lot['id'], 'active');
            return true;
        }
        update_batch_status($lot['id'], 'quarantine');
        hold_recalled_bin_stock($lot['stock_id'], null, $lot['id']);
        foreach ($sites as $site => $quantity)
            add_quality_inspection($lot['stock_id'], 'recall', ST_RECALL_OUTCOME, $item['id'], $quantity, $site, $lot['id'], null, $note);
        return true;
    }

    /**
     * Keep goods recalled until they leave with a supplier return.
     *
     * @param array $campaign Campaign row
     * @param array $item     Recall item row
     * @return bool
     */
    private static function keepForSupplier($campaign, $item)
    {
        $note = sprintf(_('Return to supplier, recall %s'), $campaign['reference']);
        if ($item['serial_id']) {
            $serial = get_serial_number($item['serial_id']);
            if (!self::serialCanLeave($serial))
                return false;
            if ($serial['status'] !== 'recalled')
                update_serial_status($serial['id'], 'recalled', 0, 0, $serial['loc_code'], null, null, $campaign['reference'], $note);
            hold_recalled_bin_stock($serial['stock_id'], $serial['id'], null);
            return true;
        }
        $lot = get_stock_batch($item['batch_id']);
        if ($lot['status'] !== 'recalled')
            update_batch_status($lot['id'], 'recalled');
        hold_recalled_bin_stock($lot['stock_id'], null, $lot['id']);
        return true;
    }

    /** Goods that another document is moving must finish that movement before they are scrapped or sent back. */
    private static function serialCanLeave($serial)
    {
        if (in_array($serial['status'], array('recalled', 'available', 'quarantine', 'returned', 'expired'), true))
            return true;
        display_error(sprintf(_('Serial %s is %s. Finish or cancel that movement first.'), $serial['serial_no'],
            get_serial_status_label($serial['status'])));
        return false;
    }

    /**
     * Scrap one recalled serial with its stock movement and ledger entries.
     *
     * @param array $campaign Campaign row
     * @param array $item     Recall item row
     * @return bool
     */
    private static function scrapSerial($campaign, $item)
    {
        $serial = get_serial_number($item['serial_id']);
        return self::serialCanLeave($serial)
            && self::scrapQuantity($campaign, $serial['stock_id'], 1, $serial['loc_code'], $serial['wh_loc_id'], $serial['id'], $serial['batch_id']);
    }

    /**
     * Scrap everything left of one recalled lot, bin by bin, at every site.
     *
     * @param array $campaign Campaign row
     * @param array $item     Recall item row
     * @return bool
     */
    private static function scrapLot($campaign, $item)
    {
        $lot = get_stock_batch($item['batch_id']);
        foreach (self::lotSites($lot['id']) as $site => $quantity) {
            $rows = db_query("SELECT s.wh_loc_id,s.qty_on_hand FROM ".TB_PREF."wh_bin_stock s JOIN ".TB_PREF."wh_locations b ON b.loc_id=s.wh_loc_id
                WHERE b.warehouse_loc_code=".db_escape($site)." AND s.batch_id=".(int)$lot['id']." AND s.serial_id IS NULL AND s.qty_on_hand>0
                ORDER BY s.id FOR UPDATE", 'could not lock recalled bins');
            $bins = array();
            while ($row = db_fetch($rows))
                $bins[] = $row;
            foreach ($bins as $bin) {
                if (!self::scrapQuantity($campaign, $lot['stock_id'], $bin['qty_on_hand'], $site, $bin['wh_loc_id'], null, $lot['id']))
                    return false;
                $quantity = round($quantity - $bin['qty_on_hand'], 4);
            }
            if ($quantity > 0 && !self::scrapQuantity($campaign, $lot['stock_id'], $quantity, $site, null, null, $lot['id']))
                return false;
        }
        // Units still with customers keep the lot recalled for when they come back.
        $customers = db_query("SELECT id FROM ".TB_PREF."recall_items WHERE recall_id=".(int)$campaign['id']." AND batch_id=".(int)$lot['id']
            ." AND customer_id IS NOT NULL", 'could not check recalled customers');
        update_batch_status($lot['id'], db_num_rows($customers) ? 'recalled' : 'scrapped');
        return true;
    }

    /**
     * Post one scrap entry for recalled goods. The recall approval stands in for a separate scrap approval.
     *
     * @param array    $campaign Campaign row
     * @param string   $stock_id Item code
     * @param float    $quantity Quantity
     * @param string   $site     Location code
     * @param int|null $bin      Bin ID
     * @param int|null $serial   Serial ID
     * @param int|null $batch    Lot ID
     * @return bool
     */
    private static function scrapQuantity($campaign, $stock_id, $quantity, $site, $bin, $serial, $batch)
    {
        global $path_to_root;
        require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_scrap_db.inc';
        return add_scrap_entry($stock_id, $quantity, $site, Today(), 'recall', $campaign['reference'], $bin ?: null, null, $serial,
            $batch ?: null, sprintf(_('Scrapped by recall %s'), $campaign['reference']), (int)$_SESSION['wa_current_user']->user) ? true : false;
    }

    /** An outcome that takes the goods away ends an inspection left open by an earlier release. */
    private static function failOpenInspections($item)
    {
        $rows = db_query("SELECT id,inspected_qty FROM ".TB_PREF."quality_inspections WHERE inspection_type='recall' AND result='pending' AND "
            .($item['serial_id'] ? "serial_id=".(int)$item['serial_id'] : "serial_id IS NULL AND batch_id=".(int)$item['batch_id']),
            'could not read recall inspections');
        $open = array();
        while ($row = db_fetch($rows))
            $open[] = $row;
        foreach ($open as $inspection)
            complete_quality_inspection($inspection['id'], 'fail', 0, $inspection['inspected_qty'], _('Ended by a recall outcome'), true);
    }

    /** A lot recalled together with its serials is free again once every serial has its outcome. Each serial keeps its own hold. */
    private static function liftSerialLot($batch_id)
    {
        $lot = get_stock_batch($batch_id);
        if (!$lot || $lot['status'] !== 'recalled' || tracking_has_open_recall(null, $batch_id))
            return;
        $open = db_query("SELECT i.id FROM ".TB_PREF."recall_items i JOIN ".TB_PREF."recall_campaigns c ON c.id=i.recall_id
            WHERE c.status IN ('active','in_progress') AND i.batch_id=".(int)$batch_id." AND i.serial_id IS NOT NULL
            AND i.status IN ('".implode("','", recall_undecided_statuses())."')", 'could not check recalled serials');
        if (!db_num_rows($open))
            update_batch_status($batch_id, 'active');
    }

    /**
     * Free released goods after their inspection. A lot becomes active when its last inspection is done and some of it passed.
     *
     * @param array $inspection Completed inspection row
     * @param float $accepted   Accepted quantity
     * @return void
     */
    public static function freeInspected($inspection, $accepted)
    {
        self::load();
        $note = sprintf(_('Passed inspection %s after a recall'), $inspection['reference']);
        if ($inspection['serial_id']) {
            $serial = get_serial_number($inspection['serial_id']);
            if ($accepted > 0 && $serial['status'] === 'quarantine') {
                update_serial_status($serial['id'], 'available', 0, 0, $serial['loc_code'], null, null, $inspection['reference'], $note);
                self::freeBins("serial_id=".(int)$serial['id'], $serial['loc_code'], 1);
            }
            return;
        }
        $lot = get_stock_batch($inspection['batch_id']);
        $rows = db_query("SELECT loc_code,result,accepted_qty FROM ".TB_PREF."quality_inspections WHERE inspection_type='recall' AND trans_no="
            .(int)$inspection['trans_no']." AND serial_id IS NULL AND batch_id=".(int)$lot['id']." FOR UPDATE", 'could not read recall inspections');
        $sites = array();
        while ($row = db_fetch($rows)) {
            if ($row['result'] === 'pending')
                return;
            if ($row['accepted_qty'] > 0)
                $sites[] = $row['loc_code'];
        }
        if (!$sites || $lot['status'] !== 'quarantine')
            return;
        update_batch_status($lot['id'], 'active');
        foreach ($sites as $site) {
            add_batch_movement($lot['id'], 0, 0, $site, null, 0, null, $inspection['reference'], $note);
            self::freeBins("serial_id IS NULL AND batch_id=".(int)$lot['id'], $site, batch_dispatch_quantity($lot['id'], $site));
        }
    }

    /** Make up to the given quantity available again in the bins a recall put on hold. Rejected units stay unavailable. */
    private static function freeBins($identity, $site, $quantity)
    {
        $rows = db_query("SELECT id,qty_on_hand FROM ".TB_PREF."wh_bin_stock WHERE ".$identity." AND stock_status='on_hold' AND qty_on_hand>0
            AND wh_loc_id IN (SELECT loc_id FROM ".TB_PREF."wh_locations WHERE warehouse_loc_code=".db_escape($site).") ORDER BY id FOR UPDATE",
            'could not lock recalled bins');
        $bins = array();
        while ($row = db_fetch($rows))
            $bins[] = $row;
        foreach ($bins as $bin) {
            $free = min($quantity, (float)$bin['qty_on_hand']);
            $quantity = round($quantity - $free, 4);
            warehouse_config_dimension_update_where('wh_bin_stock', "id=".(int)$bin['id'],
                "stock_status='available',qty_available=GREATEST(0,".$free."-qty_reserved)", 'could not free inspected bins');
        }
    }
}
