<?php

namespace Notrinos\Hrm;

/**
 * Optional method: earnings are charged to the salary expense account of the employee's department instead of the
 * account of each pay element. Off by default. It works when a payslip is calculated, so the account is part of what is
 * approved and posted; payslips that already exist keep their accounts.
 */
final class DepartmentSalaryAccount
{
    /** Company setting that switches the method on. */
    public const SETTING = 'payroll_department_account';

    /** Whether the company charges earnings to departments. */
    public static function enabled(): bool
    {
        return (string) get_company_pref(self::SETTING) === '1';
    }

    /**
     * Put the department account on the earnings of a calculated payslip. A department without a usable account leaves
     * the accounts of the pay elements in place.
     *
     * @param object $payslip Calculated payslip document
     * @return object The same document
     */
    public static function apply($payslip)
    {
        if (!self::enabled()) {
            return $payslip;
        }
        global $path_to_root;
        include_once $path_to_root.'/hrm/includes/hrm_constants.inc';
        $account = self::account((int) ($payslip->employee['department_id'] ?? 0));
        if ($account === '') {
            return $payslip;
        }
        // Reimbursements and employer contributions are no salary cost and keep their own account.
        $earnings = [HRM_ELEM_BASIC, HRM_ELEM_ALLOWANCE, HRM_ELEM_BONUS];
        foreach ($payslip->lines as $line) {
            if (empty($line->is_deduction) && in_array((int) $line->element_category, $earnings, true)) {
                $line->account_code = $account;
            }
        }

        return $payslip;
    }

    /**
     * Reason why a department may not use a salary expense account, or an empty string. Production wages can be charged
     * to a work in progress account, so the department method also accepts balance sheet accounts.
     */
    public static function problem(string $account): string
    {
        if (!self::enabled()) {
            return is_account_balancesheet($account) ? _('Salary Expense Account should not be a balance account.') : '';
        }
        if (is_bank_account($account) || is_subledger_account($account)
            || $account === trim((string) get_company_pref('payroll_payable_act'))) {
            return _('Salary Expense Account should be a cost or work in progress account, not a bank, receivable or payable account.');
        }

        return '';
    }

    /** Active salary expense account of a department, or an empty string. */
    private static function account(int $departmentId): string
    {
        $result = db_query('SELECT chart.account_code FROM '.TB_PREF.'departments department
            INNER JOIN '.TB_PREF.'chart_master chart ON chart.account_code=department.payroll_expense_account
            WHERE chart.inactive=0 AND department.department_id='.$departmentId,
            'could not read the salary expense account of a department');
        $row = db_fetch_row($result);

        return $row ? (string) $row[0] : '';
    }
}
