<?php

namespace Notrinos\Inventory;

/** The two ledger accounts of the warranty provision: a liability and the expense that builds it. */
final class WarrantyProvisionAccounts
{
    /**
     * Check a pair of accounts.
     *
     * @param string $provision Account that holds the provision
     * @param string $expense   Account that is charged
     * @param bool   $required  Whether both accounts are needed because the provision is switched on
     * @return array Name of the field to correct and the reason, or two empty strings
     */
    public static function problem($provision, $expense, $required): array
    {
        $provision = trim((string)$provision);
        $expense = trim((string)$expense);
        if ($required && ($provision === '' || $expense === ''))
            return array($provision === '' ? 'warranty_provision_account' : 'warranty_expense_account',
                _('Both warranty GL accounts must be selected before enabling automatic warranty provision.'));
        if ($provision !== '' && $provision === $expense)
            return array('warranty_expense_account', _('The warranty provision account and the warranty expense account must be different.'));
        if ($provision !== '' && !self::isOfClass($provision, array(CL_LIABILITIES)))
            return array('warranty_provision_account', _('The warranty provision account must be an active liability account.'));
        if ($expense !== '' && !self::isOfClass($expense, array(CL_COGS, CL_EXPENSE)))
            return array('warranty_expense_account', _('The warranty expense account must be an active expense or cost account.'));
        return array('', '');
    }

    /** Whether an account is active and belongs to one of these classes. */
    private static function isOfClass($account, $classes): bool
    {
        $row = db_fetch(db_query("SELECT c.ctype FROM ".TB_PREF."chart_master m JOIN ".TB_PREF."chart_types t ON t.id=m.account_type
            JOIN ".TB_PREF."chart_class c ON c.cid=t.class_id WHERE m.inactive=0 AND m.account_code=".db_escape($account),
            'could not read the class of a warranty account'));
        return $row && in_array((int)$row['ctype'], $classes, true);
    }
}
