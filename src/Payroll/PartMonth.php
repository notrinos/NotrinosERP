<?php

namespace Notrinos\Payroll;

/**
 * Pay for part of a payroll period, for a person whose employment starts after its first day or ends before its last day.
 *
 * The share is the number of working days of employment out of the working days of the period. The payslip shows both as
 * payable and working days.
 */
final class PartMonth
{
    /** Formula names that already count days or hours. Such an amount is not reduced a second time. */
    private const COUNTS_TIME = '/\b(DAYS_WORKED|PAYABLE_DAYS|LEAVE_DAYS|PAID_LEAVE_DAYS|ABSENT_DAYS|UNPAID_LEAVE_DAYS|OVERTIME_HOURS|HOURLY_RATE)\b/i';

    /**
     * First and last day to pay in a period. The current employment decides, because a rehire keeps the first hire date.
     *
     * @param array $employee Employee row
     * @param string $from First day of the period, SQL date
     * @param string $to Last day of the period, SQL date
     * @return array Two SQL dates, the days of the period unless the employment starts or ends in it
     */
    public static function employedDays($employee, $from, $to)
    {
        $employment = false;
        if (db_table_exists('hrm_employments') && db_table_exists('hrm_employee_worker_map')) {
            $result = db_query('SELECT h.start_date,h.end_date FROM '.TB_PREF.'hrm_employee_worker_map m INNER JOIN '.TB_PREF.'hrm_employments h'
                .' ON h.worker_id=m.worker_id AND h.legacy_employee_number=m.employee_number AND h.legacy_current=1 WHERE m.employee_id='
                .db_escape($employee['employee_id']).' AND m.retired_at IS NULL LIMIT 1', 'could not read the employment');
            $employment = $result ? db_fetch_assoc($result) : false;
        }
        $start = (string)($employment && $employment['start_date'] ? $employment['start_date'] : ($employee['hire_date'] ?? ''));
        $end = (string)($employment ? $employment['end_date'] : ($employee['released_date'] ?? ''));
        return [$start > $from && $start <= $to ? $start : $from, $end >= $from && $end < $to ? $end : $to];
    }

    /**
     * Whether a person who starts or leaves during a period has a working day in it. Everybody else has.
     *
     * A payslip of nothing cannot be posted and would stop the payroll of everybody else.
     *
     * @param array $employee Employee row
     * @param string $from_date First day of the period, user date format
     * @param string $to_date Last day of the period, user date format
     * @return bool
     */
    public static function hasWorkingDay($employee, $from_date, $to_date)
    {
        $period = [date2sql($from_date), date2sql($to_date)];
        $days = self::employedDays($employee, $period[0], $period[1]);
        return $days === $period || get_working_days_in_period(sql2date($days[0]), sql2date($days[1])) > 0;
    }

    /**
     * Assignment that the pay of a period follows. A new position or grade counts from the month after the change.
     *
     * This is the assignment in force on the first day of the month, or on the first day of employment in that month.
     *
     * @param string $employee_id Employee code
     * @param string $from First day of the period, SQL date
     * @return array|false Assignment number, position and grade, or false when no assignment is recorded for that day
     */
    public static function assignment($employee_id, $from)
    {
        if (!db_table_exists('hrm_assignments') || !db_table_exists('hrm_employee_worker_map')) {
            return false;
        }
        $day = self::assignmentDay($from);
        $result = db_query('SELECT a.assignment_id,a.legacy_position_id position_id,a.legacy_grade_id grade_id FROM '.TB_PREF.'hrm_employee_worker_map m INNER JOIN '
            .TB_PREF.'hrm_employments h ON h.worker_id=m.worker_id AND h.legacy_employee_number=m.employee_number AND h.legacy_current=1 INNER JOIN '
            .TB_PREF."hrm_assignments a ON a.employment_id=h.employment_id AND a.primary_flag=1 AND a.assignment_type_code='legacy_primary'"
            .' AND (a.legacy_current=1 OR a.effective_to IS NOT NULL) WHERE m.employee_id='.db_escape($employee_id).' AND m.retired_at IS NULL'
            .' AND (a.effective_from IS NULL OR a.effective_from<='.$day.') AND (a.effective_to IS NULL OR a.effective_to>='.$day.') ORDER BY a.assignment_id DESC LIMIT 1',
            'could not read the assignment of the payroll period');
        return $result ? db_fetch_assoc($result) : false;
    }

    /**
     * SQL for the day whose assignment counts. The query must name the employment h.
     *
     * @param string $from First day of the period, SQL date
     * @return string
     */
    public static function assignmentDay($from)
    {
        $month = db_escape(substr($from, 0, 8).'01');
        return 'GREATEST('.$month.',COALESCE(h.start_date,'.$month.'))';
    }

    /**
     * Position and grade that the pay of a period follows. Without a recorded position the present one counts.
     *
     * @param array $employee Employee row
     * @param string $from First day of the period, SQL date
     * @return array position_id and grade_id
     */
    public static function position($employee, $from)
    {
        $assignment = self::assignment($employee['employee_id'], $from);
        $source = $assignment && (int)$assignment['position_id'] > 0 ? $assignment : $employee;
        return ['position_id' => (int)($source['position_id'] ?? 0), 'grade_id' => (int)($source['grade_id'] ?? 0)];
    }

    /**
     * Salary components of a period: of the position held at the start of the month, in force on the last paid day.
     *
     * @param array $employee Employee row with the present position and grade
     * @param string $from First day of the period, SQL date
     * @param string $to Last day of the period, SQL date
     * @param array|null $loaded Components of the present position on the last day of the period, when already read
     * @return array
     */
    public static function salaryComponents($employee, $from, $to, $loaded = null)
    {
        $last = self::employedDays($employee, $from, $to)[1];
        $position = self::position($employee, $from);
        $present = $position['position_id'] === (int)($employee['position_id'] ?? 0) && $position['grade_id'] === (int)($employee['grade_id'] ?? 0);
        if ($present && $last === $to && is_array($loaded)) {
            return $loaded;
        }
        require_once(__DIR__.'/../../hrm/includes/db/employee_db.inc');
        return get_employee_salary_components($employee['employee_id'], $last, $present ? null : $position);
    }

    /**
     * Share of the period that is paid.
     *
     * @param float $employed_days Working days of employment in the period
     * @param float $working_days Working days of the period
     * @return float From 0 to 1
     */
    public static function share($employed_days, $working_days)
    {
        return $working_days > 0 ? (float)min(max($employed_days / $working_days, 0), 1) : 0.0;
    }

    /**
     * Reduce the salary lines of a payslip that were calculated for the whole period.
     *
     * Basic salary, allowances and employer contributions are reduced, and every percentage follows the salary. Fixed
     * deductions, bonuses and reimbursements stay whole. Amounts that count days or hours are already right.
     *
     * @param object $payslip Payslip document with its salary lines
     * @param float $share Share of the period that is paid
     * @return void
     */
    public static function reduce($payslip, $share)
    {
        require_once(__DIR__.'/../../hrm/includes/hrm_constants.inc');
        $payslip->basic_salary = _payroll_round($payslip->basic_salary * $share);
        foreach ($payslip->lines as $line) {
            $type = (int)$line->amount_type;
            if ($type === HRM_AMTTYPE_FORMULA) {
                $reduce = !preg_match(self::COUNTS_TIME, (string)$line->formula_used);
            } elseif ($type === HRM_AMTTYPE_FIXED) {
                $reduce = in_array((int)$line->element_category, [HRM_ELEM_BASIC, HRM_ELEM_ALLOWANCE, HRM_ELEM_EMPLOYER_CONTRIB], true);
            } else {
                $reduce = $type !== HRM_AMTTYPE_ATTENDANCE;
            }
            if ($reduce) {
                $line->calculated_amount = _payroll_round($line->calculated_amount * $share);
                $line->final_amount = _payroll_round($line->final_amount * $share);
            }
        }
    }
}
