<?php

namespace Notrinos\Core;

/** Protect maintenance forms against overwriting another editor's changes. */
final class MaintenanceRevision
{
    private const KEYS = [
        'vendor_evaluation_criteria' => 'id',
        'wh_replenishment_rules' => 'rule_id',
        'suppliers' => 'supplier_id',
        'deduction_codes' => 'deduction_id',
        'serial_numbers' => 'id',
        'stock_batches' => 'id',
        'sales_commission_plans' => 'id',
        'sales_commission_tiers' => 'id',
        'sales_commission_assignments' => 'id',
    ];

    /** Compare named columns only, irrespective of the DB driver's numeric aliases. */
    public static function token(string $table, array $row): string
    {
        $fields = array_filter($row, 'is_string', ARRAY_FILTER_USE_KEY);
        // The list and editor join descriptions that are not part of the stored record.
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

    /** Start a transaction only for a current form. The caller finishes it after the write. */
    public static function beginChange(string $table, int $id, bool $deleting): bool
    {
        $key = self::KEYS[$table];
        $token = get_post($deleting ? 'delete_revision_'.$id : 'edit_revision');
        if (begin_transaction()) {
            $result = db_query('SELECT * FROM '.TB_PREF.$table.' WHERE '.$key.'='.$id.' FOR UPDATE');
            $row = $result ? db_fetch_assoc($result) : false;
            if ($row && is_string($token) && hash_equals(self::token($table, $row), $token))
                return true;
            cancel_transaction();
        }
        display_error(_('The record has changed or was removed. Reopen it before making changes.'));
        return false;
    }
}
