<?php

namespace Notrinos\Sales;

use Cart;
use RuntimeException;

/** Project time and costing, with billing submitted through the native Sales workflow. */
final class ProjectTimesheets
{
    /** Check the active actor before reading or writing company time records. */
    private static function actor(): int
    {
        require_once __DIR__.'/../../includes/db/query_rows.inc';
        $user = $_SESSION['wa_current_user'] ?? null;
        if (!$user || !$user->can_access('SA_PROJECTTIMESHEET')) {
            throw new RuntimeException(_('Project timesheet access is required.'));
        }
        return (int)$user->user;
    }

    /** Lock the current customer, branch, service and owning project. */
    private static function masters(int $project, int $customer, int $branch, string $service): array
    {
        require_once __DIR__.'/../../includes/tracking/tracking_reference_writer_fence.inc';
        $client = sales_order_source_row('debtors_master', 'debtor_no', $customer);
        $site = sales_order_source_row('cust_branch', 'branch_code', $branch);
        $item = sales_order_source_row('stock_master', 'stock_id', $service);
        $dimension = dimension_writer_lock_master($project);
        if (!$dimension || $dimension['closed'] || !in_array((int)$dimension['type_'], [1, 2], true) || $client['inactive']
            || $site['inactive'] || (int)$site['debtor_no'] !== $customer
            || $item['inactive'] || $item['no_sale'] || $item['mb_flag'] !== 'D') {
            throw new RuntimeException(_('Choose an open project, active customer branch and saleable service.'));
        }
        return [$client, $site, $dimension];
    }

    /** Record hours and rates as entered, binding the request to its authenticated timekeeper. */
    public static function record(string $key, string $date, int $project, int $customer, int $branch,
        string $service, string $description, float $hours, float $cost, float $price): void
    {
        $actor = self::actor();
        $description = trim($description);
        if (!preg_match('/^[a-f0-9]{32}$/D', $key) || !is_date($date) || date2sql($date) > date2sql(Today())
            || $description === '' || mb_strlen($description) > 200
            || !is_finite($hours) || $hours <= 0 || $hours > 24 || round($hours, 2) != $hours
            || !is_finite($cost) || !is_finite($price) || min($cost, $price) < 0
            || max($cost, $price) >= 1e12 || round($cost, 4) != $cost || round($price, 4) != $price) {
            throw new RuntimeException(_('Check the work date, description, hours and rates.'));
        }
        if (!begin_transaction()) {
            throw new RuntimeException(_('Could not start the timesheet transaction.'));
        }
        try {
            $existing = db_query_rows('SELECT id FROM '.TB_PREF.'project_timesheets WHERE user_id='.$actor
                .' AND entry_key='.db_escape($key).' FOR UPDATE');
            if ($existing === false || $existing) {
                throw new RuntimeException(_('This entry could not be recorded again. Check the saved timesheet.'));
            }
            [$client] = self::masters($project, $customer, $branch, $service);
            $values = [$key, $actor, date2sql($date), $project, $customer, $branch, $service, $description,
                $hours, $cost, get_company_currency(), $price, $client['curr_code']];
            $sql = 'INSERT INTO '.TB_PREF.'project_timesheets
                (entry_key,user_id,work_date,dimension_id,debtor_no,branch_code,stock_id,description,
                 hours,hourly_cost,cost_currency,hourly_price,billing_currency) VALUES ('
                .implode(',', array_map('db_escape', $values)).')';
            if (!db_query($sql) || !commit_transaction()) {
                throw new RuntimeException(_('Could not save the entry. Check the timesheet before trying again.'));
            }
        } catch (\Throwable $error) {
            cancel_transaction();
            throw $error;
        }
    }

    /** List the service items available to this company for hourly work. */
    public static function services(): array
    {
        self::actor();
        $rows = db_query_rows('SELECT stock_id,description FROM '.TB_PREF."stock_master
            WHERE mb_flag='D' AND inactive=0 AND no_sale=0 ORDER BY description,stock_id");
        return array_column($rows, 'description', 'stock_id');
    }

    /** Present recorded time, its extended cost, and the current native order or approval. */
    public static function entries(int $project): array
    {
        $actor = self::actor();
        $where = $_SESSION['wa_current_user']->can_access('SA_SALESORDER') ? '1=1' : 't.user_id='.$actor;
        return db_query_rows('SELECT t.*, d.name AS project_name, c.name AS customer_name, u.real_name AS timekeeper,
                ROUND(t.hours*t.hourly_cost, 2) AS cost_amount, ROUND(t.hours*t.hourly_price, 2) AS bill_amount,
                a.status AS draft_status, a.approved_trans_no
            FROM '.TB_PREF.'project_timesheets t
            LEFT JOIN '.TB_PREF.'dimensions d ON d.id=t.dimension_id
            LEFT JOIN '.TB_PREF.'debtors_master c ON c.debtor_no=t.debtor_no
            LEFT JOIN '.TB_PREF.'users u ON u.id=t.user_id
            LEFT JOIN '.TB_PREF.'approval_drafts a ON a.id=t.draft_id AND a.trans_type='.ST_SALESORDER
            .' WHERE '.$where.($project ? ' AND t.dimension_id='.$project : '')
            .' ORDER BY t.work_date DESC,t.id DESC');
    }

    /** Submit a time entry once, using native order approvals, taxes, currency and project classification. */
    public static function bill(int $id): array
    {
        self::actor();
        if (!sales_order_source_context() || !begin_transaction()) {
            throw new RuntimeException(_('Sales order authority is required to bill time.'));
        }
        try {
            $rows = db_query_rows('SELECT * FROM '.TB_PREF.'project_timesheets WHERE id='.$id.' FOR UPDATE');
            $time = $rows[0] ?? null;
            if (!$time || $time['order_no'] || (float)$time['hourly_price'] <= 0) {
                throw new RuntimeException(_('This entry is unavailable for billing.'));
            }
            if ($time['draft_id']) {
                $draft = get_approval_draft_for_update($time['draft_id']);
                if (!$draft || (int)$draft['trans_type'] !== ST_SALESORDER ||
                    !in_array((int)$draft['status'], [APPROVAL_STATUS_REJECTED, APPROVAL_STATUS_CANCELLED], true)) {
                    throw new RuntimeException(_('This entry already has a sales order or an approval request.'));
                }
            }
            [$client, $site, $dimension] = self::masters((int)$time['dimension_id'], (int)$time['debtor_no'],
                (int)$time['branch_code'], $time['stock_id']);
            if ($client['curr_code'] !== $time['billing_currency']) {
                throw new RuntimeException(_('The customer billing currency has changed.'));
            }
            $type = sales_order_source_row('sales_types', 'id', $client['sales_type']);
            $location = sales_order_source_row('locations', 'loc_code', $site['default_location']);
            $cart = new Cart(ST_SALESORDER);
            $cart->set_customer($client['debtor_no'], $client['name'], $client['curr_code'],
                $client['discount'], $client['payment_terms']);
            $cart->set_branch($site['branch_code'], $site['tax_group_id'], '');
            $cart->set_sales_type($type['id'], $type['sales_type'], $type['tax_included'], $type['factor']);
            $cart->set_location($location['loc_code'], $location['location_name']);
            $cart->set_delivery($site['default_ship_via'], $site['br_name'], $site['br_post_address'] ?: $site['br_address'], 0);
            $cart->salesman = $site['salesman'];
            $cart->dimension_id = (int)$dimension['type_'] === 1 ? (int)$dimension['id'] : 0;
            $cart->dimension2_id = (int)$dimension['type_'] === 2 ? (int)$dimension['id'] : 0;
            $cart->classification_intents = sales_classification_intents_from_values(
                $cart->dimension_id, $cart->dimension2_id, false, false, 'sales_header');
            $cart->due_date = $cart->document_date;
            $cart->Comments = sprintf(_('Project timesheet #%d'), $id);
            $cart->reference = $GLOBALS['Refs']->get_next(ST_SALESORDER, null,
                ['date'=>$cart->document_date, 'customer'=>$client['debtor_no']]);
            if (!$cart->add_to_cart(0, $time['stock_id'], (float)$time['hours'], (float)$time['hourly_price'],
                0, 0, (float)$time['hourly_cost'], htmlspecialchars_decode($time['description'], ENT_QUOTES))) {
                throw new RuntimeException(_('Could not create the service line.'));
            }
            if (!$GLOBALS['Refs']->is_valid($cart->reference, ST_SALESORDER)
                || !db_has_currency_rates($cart->customer_currency, $cart->document_date)) {
                throw new RuntimeException(_('Check the order reference and customer exchange rate.'));
            }
            if ($cart->payment_terms['cash_sale']) {
                if (!db_has_cash_accounts()) {
                    throw new RuntimeException(_('Set up a cash account for this sales point before billing.'));
                }
            } elseif (strlen(trim($cart->deliver_to)) < 2 || strlen(trim($cart->delivery_address)) < 2) {
                throw new RuntimeException(_('Set a delivery name and address on the customer branch before billing.'));
            } elseif ((int)$cart->payment_terms['days_before_due'] === -1) {
                $cart->prep_amount = $cart->get_trans_total();
            }
            if (get_company_pref('use_advanced_credit_control') && get_company_pref('credit_check_on_order')) {
                $credit = check_customer_credit($cart->customer_id, $cart->get_items_total(), 'order');
                if (!$credit['allowed']) {
                    throw new RuntimeException($credit['reason']);
                }
            }
            $result = submit_native_sales_order($cart);
            if (!$result || empty($result['trans_no'])) {
                throw new RuntimeException(_('Sales refused the timesheet order.'));
            }
            $draftId = (int)($result['draft_id'] ?? 0);
            $number = $result['status'] === 'pending' ? 'NULL' : (int)$result['trans_no'];
            if (!db_query('UPDATE '.TB_PREF.'project_timesheets SET order_no='.$number
                .', draft_id='.($draftId ?: 'NULL').' WHERE id='.$id) || !commit_transaction()) {
                throw new RuntimeException(_('Could not link the timesheet to its order.'));
            }
            return $result;
        } catch (\Throwable $error) {
            cancel_transaction();
            throw $error;
        }
    }
}
