<?php

namespace Notrinos\Core;

/** Protect maintenance forms against overwriting another editor's changes. */
final class MaintenanceRevision
{
    private const KEYS = [
        'item_units' => 'abbr',
        'exchange_rates' => 'id',
        'recurrent_invoices' => 'id',
        'debtors_master' => 'debtor_no',
        'quality_parameters' => 'id',
        'sales_discount_programs' => 'id',
        'quick_entries' => 'id',
        'credit_status' => 'id',
        'payment_terms' => 'terms_indicator',
        'tax_types' => 'id',
        'vendor_evaluation_criteria' => 'id',
        'wh_replenishment_rules' => 'rule_id',
        'wh_vmi_levels' => 'id',
        'purch_data' => 'supplier_id',
        'prices' => 'id',
        'sales_types' => 'id',
        'suppliers' => 'supplier_id',
        'deduction_codes' => 'deduction_id',
        'serial_numbers' => 'id',
        'stock_batches' => 'id',
        'sales_commission_plans' => 'id',
        'sales_commission_tiers' => 'id',
        'sales_commission_assignments' => 'id',
    ];

    /** Compare named columns only, irrespective of the DB driver's numeric aliases. */
    public static function token(string $table, array $row, bool $locking = false): string
    {
        $fields = array_filter($row, 'is_string', ARRAY_FILTER_USE_KEY);
        if ($table === 'quality_parameters')
            unset($fields['parameter_id'], $fields['item_description'], $fields['category_description']);
        if ($table === 'quick_entries') {
            $lines = db_query('SELECT * FROM '.TB_PREF.'quick_entry_lines WHERE qid='.(int)$row['id']
                .' ORDER BY id'.($locking ? ' FOR UPDATE' : ''));
            $fields['lines'] = [];
            while ($line = db_fetch_assoc($lines))
                $fields['lines'][] = $line;
        }
        if ($table === 'tax_types')
            unset($fields['SalesAccountName'], $fields['PurchasingAccountName']);
        if ($table === 'payment_terms')
            unset($fields['cash_sale']);
        // The list and editor join descriptions that are not part of the stored record.
        if ($table === 'wh_vmi_levels')
            unset($fields['item_name'], $fields['units'], $fields['supplier_name'], $fields['current_on_hand'], $fields['current_value']);
        if ($table === 'purch_data')
            unset($fields['supp_name'], $fields['curr_code']);
        if ($table === 'prices')
            unset($fields['sales_type']);
        if ($table === 'serial_numbers' || $table === 'stock_batches')
            unset($fields['item_description'], $fields['item_units'], $fields['location_name'],
                $fields['supplier_name'], $fields['customer_name'], $fields['days_until_expiry']);
        if ($table === 'sales_commission_assignments')
            unset($fields['plan_name'], $fields['salesman_name']);
        if ($table === 'wh_replenishment_rules')
            unset($fields['item_description'], $fields['item_units'], $fields['category_name'],
                $fields['warehouse_name'], $fields['bin_name'], $fields['bin_code'],
                $fields['supply_warehouse_name'], $fields['supplier_name'], $fields['effective_supplier_id']);
        if ($table === 'vendor_evaluation_criteria')
            unset($fields['usage_count']);
        ksort($fields);
        return hash('sha256', serialize([TB_PREF, $table, $fields]));
    }

    /** Preserve the original version through validation errors and Ajax refreshes. */
    public static function editor(string $table, $row = null): void
    {
        $token = $row ? self::token($table, $row) : get_post('edit_revision');
        hidden('edit_revision', is_string($token) && preg_match('/^[a-f0-9]{64}$/D', $token) ? $token : '');
    }

    /** Keep the comparison and the native mutation in the same transaction. */
    public static function change(string $table, int|string $id, bool $fromList, callable $write): bool
    {
        if (!self::beginChange($table, $id, $fromList))
            return false;
        try {
            if ($write() !== false && commit_transaction())
                return true;
        } catch (\Throwable $failure) {
            cancel_transaction();
            throw $failure;
        }
        cancel_transaction();
        display_error(_('The change could not be saved. Check dependencies and retained classifications.'));
        return false;
    }

    /** Apply only intentional list transitions before rendering fresh rows. */
    public static function changeStatuses(string $table): void
    {
        if (!check_value('show_inactive') || !is_array($_POST['LInact'] ?? null))
            return;
        foreach ($_POST['LInact'] as $id => $original) {
            $id = $table === 'item_units' ? (string)$id : (int)$id;
            $inactive = check_value('Inactive'.$id);
            if ((get_post('_Inactive'.$id.'_update') || get_post('Update')) && $inactive != $original)
                self::change($table, $id, true,
                    fn() => $table === 'item_units'
                        ? \item_units_entity::modify($id, ['inactive' => $inactive])
                        : update_record_status($id, $inactive, $table, self::KEYS[$table]));
        }
        unset($_POST['LInact']);
    }

    /** Start a transaction only for a current form. The caller finishes it after the write. */
    public static function beginChange(string $table, int|string $id, bool $deleting, ?string $stockId = null): bool
    {
        $key = self::KEYS[$table];
        $suffix = $table === 'item_units' ? hash('sha256', \Notrinos\Inventory\UnitCode::html($id)) : $id;
        $token = get_post($deleting ? 'delete_revision_'.$suffix : 'edit_revision');
        if (begin_transaction()) {
            $where = $key.'='.($table === 'item_units' ? \Notrinos\Inventory\UnitCode::sql($id) : (int)$id);
            if ($table === 'purch_data' || $table === 'prices')
                $where .= ' AND stock_id='.db_escape($stockId);
            $result = db_query('SELECT * FROM '.TB_PREF.$table.' WHERE '.$where.' FOR UPDATE');
            $row = $result ? db_fetch_assoc($result) : false;
            if ($row && is_string($token) && hash_equals(self::token($table, $row, true), $token))
                return true;
            cancel_transaction();
        }
        display_error(_('The record has changed or was removed. Reopen it before making changes.'));
        return false;
    }
}
