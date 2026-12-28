<?php

namespace Notrinos\Payroll;

/**
 * Employer contributions of a payslip, such as a pension part that the employer pays on top of the salary.
 *
 * They are a cost of the employer and never part of the pay. A payslip holds two lines for each of them: the cost on
 * the account of the pay element and the same amount owed on its employer account. Payslips from before this rule have
 * the first line only. There the amount was paid to the employee, so they are still shown that way.
 */
final class EmployerContribution
{
    /** Whether a payslip line belongs to an employer contribution. */
    public static function isLine($line): bool
    {
        require_once __DIR__.'/../../hrm/includes/hrm_constants.inc';
        return (int)(((array)$line)['element_category'] ?? -1) === HRM_ELEM_EMPLOYER_CONTRIB;
    }

    /**
     * Complete the line of a salary component that was just added to a payslip.
     *
     * An element of this category that is marked as a deduction reduces the pay, so it counts as a deduction. Any other
     * one gets its second line.
     *
     * @param object $payslip Payslip document
     * @param array $component Salary component of the last line
     * @return void
     */
    public static function complete($payslip, $component)
    {
        require_once __DIR__.'/../../hrm/includes/hrm_constants.inc';
        $line = end($payslip->lines);
        if (!$line || !self::isLine($line)) {
            return;
        }
        if ($line->is_deduction) {
            $line->element_category = HRM_ELEM_DEDUCTION;
            return;
        }
        $payslip->add_line($line->element_id, sprintf(_('%s (employer account)'), $line->element_name), $line->element_category, 1,
            $line->amount_type, $line->base_amount, $line->rate, $line->calculated_amount, $line->final_amount,
            trim((string)($component['employer_account'] ?? '')), $line->formula_used, 0, $line->display_order);
    }

    /**
     * Total of the employer contributions on a payslip.
     *
     * @param object $payslip Payslip document
     * @return float
     */
    public static function total($payslip)
    {
        $total = 0.0;
        foreach ($payslip->lines as $line) {
            if (self::isLine($line) && !$line->is_deduction) {
                $total += (float)$line->final_amount;
            }
        }
        return $total;
    }

    /**
     * Lines of a payslip in the way a person reads them. The second line of a contribution is left out and the first one
     * is marked, so it is not taken for pay.
     *
     * @param iterable $lines Payslip lines, as objects or rows
     * @return array Pairs of a line and whether it is an employer contribution
     */
    public static function readable($lines): array
    {
        $rows = [];
        $owed = [];
        foreach ($lines as $line) {
            $row = (array)$line;
            if (self::isLine($line) && !empty($row['is_deduction'])) {
                $owed[(int)$row['element_id']] = true;
            } else {
                $rows[] = $line;
            }
        }
        return array_map(function ($line) use ($owed) {
            return [$line, self::isLine($line) && isset($owed[(int)((array)$line)['element_id']])];
        }, $rows);
    }
}
