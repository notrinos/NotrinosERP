<?php

namespace Notrinos\Accounting;

/**
 * Optional accounting methods of a company. National practices differ, so each method is a free choice that is not tied
 * to a country. A missing or empty setting keeps the standard method. A choice applies to later postings only.
 */
final class AccountingMethods
{
    /** Company settings of the optional methods and their category in the company settings. */
    private const SETTINGS = [
        'exchange_loss_act' => 'glsetup.general',
        'stock_shortage_act' => 'glsetup.items',
        'stock_surplus_act' => 'glsetup.items',
    ];

    /**
     * Account of one exchange difference. A loss (debit) goes to the exchange loss account when the company uses one.
     * Rounding differences are not exchange differences and stay on the exchange variances account.
     *
     * @param float $amount Amount to post on the difference account; a debit is positive
     */
    public static function exchangeDifferenceAccount($amount): string
    {
        $loss = self::account('exchange_loss_act');

        return $loss !== '' && floatcmp($amount, 0) > 0 ? $loss : self::account('exchange_diff_act');
    }

    /**
     * Account of a stock count difference: a shortage or a surplus waits on its own account until someone decides, when
     * the company uses one. Only stock counts and manual adjustments ask for it. Scrap, returns to a supplier, asset
     * disposals and cost corrections have a known cause and keep the adjustment account of the item.
     *
     * @param float  $quantity          Difference in stock; a shortage is negative
     * @param string $adjustmentAccount Adjustment account of the item
     */
    public static function stockDifferenceAccount($quantity, $adjustmentAccount): string
    {
        $holding = $quantity < 0 ? self::account('stock_shortage_act') : self::account('stock_surplus_act');

        return $holding !== '' ? $holding : (string) $adjustmentAccount;
    }

    /**
     * Accounts that can hold the counterpart of an adjustment that took stock out, besides the item's own account.
     *
     * @return string[]
     */
    public static function stockShortageAccounts(): array
    {
        return array_values(array_filter([self::account('stock_shortage_act')], 'strlen'));
    }

    /**
     * Read the submitted settings, only the known names.
     *
     * @param array $input Submitted form values
     * @return array Setting name => account code
     */
    public static function read(array $input): array
    {
        $values = [];
        foreach (self::SETTINGS as $name => $category) {
            $values[$name] = trim((string) ($input[$name] ?? ''));
        }

        return $values;
    }

    /**
     * Check the chosen accounts before they are saved.
     *
     * @param array $values Setting name => account code
     * @return array Name of the setting to correct and the reason, or two empty strings
     */
    public static function problem(array $values): array
    {
        $loss = $values['exchange_loss_act'] ?? '';
        if ($loss !== '' && !self::isUsable($loss, false)) {
            return ['exchange_loss_act', _('The Exchange Loss Account must be an active profit and loss account.')];
        }
        foreach (['stock_shortage_act' => _('The Stock Shortage Account must be an active balance sheet account that is not a bank, inventory, receivable or payable account.'),
            'stock_surplus_act' => _('The Stock Surplus Account must be an active balance sheet account that is not a bank, inventory, receivable or payable account.')] as $name => $reason) {
            $holding = $values[$name] ?? '';
            if ($holding !== '' && (!self::isUsable($holding, true) || is_subledger_account($holding) || self::isInventoryAccount($holding))) {
                return [$name, $reason];
            }
        }

        return ['', ''];
    }

    /**
     * Store the settings. A company created before the setting existed gets its row here.
     *
     * @param array $values Setting name => account code
     */
    public static function save(array $values): bool
    {
        foreach (self::SETTINGS as $name => $category) {
            if (!array_key_exists($name, $values)) {
                continue;
            }
            if (!set_company_pref($name, $category, 'varchar', 15, $values[$name])) {
                return false;
            }
            $_SESSION['SysPrefs']->prefs[$name] = $values[$name];
        }

        return true;
    }

    /** Account code of one company setting, or an empty string. */
    private static function account(string $setting): string
    {
        return trim((string) get_company_pref($setting));
    }

    /** Whether an item or an item category keeps its stock value on the account. */
    private static function isInventoryAccount(string $account): bool
    {
        $code = db_escape($account);
        $result = db_query('SELECT 1 FROM '.TB_PREF.'stock_master WHERE inventory_account='.$code.'
            UNION SELECT 1 FROM '.TB_PREF.'stock_category WHERE dflt_inventory_act='.$code.' LIMIT 1',
            'could not read the inventory accounts');

        return db_num_rows($result) > 0;
    }

    /** Whether an account is active, not a bank account, and on the wanted side of the chart. */
    private static function isUsable(string $account, bool $balanceSheet): bool
    {
        $result = db_query('SELECT chart_class.ctype FROM '.TB_PREF.'chart_master chart
            INNER JOIN '.TB_PREF.'chart_types chart_type ON chart_type.id=chart.account_type
            INNER JOIN '.TB_PREF.'chart_class chart_class ON chart_class.cid=chart_type.class_id
            WHERE chart.inactive=0 AND chart.account_code='.db_escape($account).'
            AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'bank_accounts bank WHERE bank.account_code=chart.account_code)',
            'could not read the class of an account');
        $row = db_fetch($result);

        return $row && (int) $row['ctype'] > 0 && ((int) $row['ctype'] < CL_INCOME) === $balanceSheet;
    }
}
