<?php
/**********************************************************************
    Copyright (C) NotrinosERP.
    Released under the terms of the GNU General Public License, GPL,
    as published by the Free Software Foundation, either version 3
    of the License, or (at your option) any later version.
    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
    See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/

include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/data_checks.inc');
include_once($path_to_root.'/includes/db/comments_db.inc');
include_once($path_to_root.'/includes/db/audit_trail_db.inc');
include_once($path_to_root.'/gl/includes/db/gl_db_accounts.inc');
include_once($path_to_root.'/gl/includes/db/gl_db_trans.inc');

include_once($path_to_root.'/hrm/includes/hrm_constants.inc');
include_once($path_to_root.'/hrm/includes/hrm_hooks.inc');
include_once($path_to_root.'/hrm/includes/hrm_class.inc');
include_once($path_to_root.'/hrm/includes/db/employee_db.inc');
include_once($path_to_root.'/hrm/includes/db/job_positions_entity.inc');
include_once($path_to_root.'/hrm/includes/db/attendance_db.inc');
include_once($path_to_root.'/hrm/includes/db/attendance_deduction_rules_entity.inc');
include_once($path_to_root.'/hrm/includes/db/payslip_db.inc');
include_once($path_to_root.'/hrm/includes/db/payroll_db.inc');
include_once($path_to_root.'/hrm/includes/db/payroll_result_approval_governance_db.inc');
include_once($path_to_root.'/hrm/includes/db/leave_balance_db.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_leave_governance_db.inc');
include_once($path_to_root.'/hrm/includes/db/leave_type_db.inc');
include_once($path_to_root.'/hrm/includes/db/overtime_type_db.inc');
include_once($path_to_root.'/hrm/includes/db/loan_db.inc');
include_once($path_to_root.'/hrm/includes/db/hr_settings_db.inc');
include_once($path_to_root.'/hrm/includes/db/lifecycle_suspension_payroll_consumer_db.inc');
include_once($path_to_root.'/hrm/includes/db/payroll_country_activation_runtime_db.inc');
// B05: load the inverse-copy lock authority with the engine rather than from inside the command, so the
// exact-inverse path remains includable by the focused storage-compatibility harness (no behavior change).
include_once($path_to_root.'/hrm/includes/db/pay_tracking_reference_authority_db.inc');
include_once($path_to_root.'/hrm/includes/payroll_formula_policy.inc');

if (!defined('HRM_LEGACY_PAYROLL_CONTRACT_ID'))
    define('HRM_LEGACY_PAYROLL_CONTRACT_ID', 'notrinoserp.hrm.payroll.legacy');
if (!defined('HRM_LEGACY_PAYROLL_CONTRACT_VERSION'))
    define('HRM_LEGACY_PAYROLL_CONTRACT_VERSION', '1.0.780');

/**
 * A payroll formula that is blocked under decision D-05. calculate_employee_payslip_read_only() turns it into a
 * refused calculation with the message, which names the pay element and never the formula text or an amount.
 */
class payroll_formula_blocked_exception extends RuntimeException {
}

/**
 * Evaluate one payroll formula on includes/formula, the one formula engine (decision D-05).
 *
 * The formula must pass hrm_payroll_formula_engine_check(). Variable values keep the 14 significant digits that
 * payroll formulas have always used, so a runnable formula pays what it paid before. Payroll refuses, instead of
 * paying a different amount, where the old engine paid 0: a variable whose value prints in exponent form (at least
 * 1e15 or below 0.0001), a negative value written straight after "-" (read as "--") and a division by zero.
 * A Formula Designer formula (it starts with "=") is new syntax with no old result to keep, so only the division by
 * zero and a result that is not a finite number refuse it; it runs on hrm_payroll_designer_formula_engine().
 *
 * @param string $formula Stored formula text.
 * @param array $variables Payroll variables by name.
 * @param string $element_name Pay element name for the message.
 * @return float
 * @throws payroll_formula_blocked_exception
 */
function payroll_evaluate_formula_on_engine($formula, array $variables, $element_name = '') {
    global $path_to_root;
    static $runtime = null;
    static $compiler = null;
    static $compiled = array();

    $label = trim((string)$element_name) !== '' ? trim((string)$element_name) : _('Formula');
    $check = hrm_payroll_formula_engine_check($formula);
    if (!$check['runnable'])
        throw new payroll_formula_blocked_exception(sprintf(_('Pay element "%s": %s'), $label,
            sprintf(_('This formula is blocked and payroll will not calculate it until it is rewritten: %s'),
                hrm_payroll_formula_block_reason_message($check['reason']))));
    $engine_formula = $check['engine_formula'];
    $designer = isset($check['syntax']) && $check['syntax'] === 'designer';

    $values = array();
    foreach ($variables as $name => $value)
        $values[strtoupper(trim((string)$name))] = (string)(float)$value;
    foreach ($values as $name => $text) {
        $values[$name] = (float)$text;
        if ($designer || !preg_match('/\b'.preg_quote($name, '/').'\b/', $engine_formula))
            continue;
        if (preg_match('/[EN]/', $text))
            throw new payroll_formula_blocked_exception(sprintf(_('Pay element "%s": %s'), $label,
                _('payroll will not calculate this formula because a variable it uses is too large or too small for this employee.')));
        if ($text[0] === '-' && preg_match('/-'.preg_quote($name, '/').'\b/', $engine_formula))
            throw new payroll_formula_blocked_exception(sprintf(_('Pay element "%s": %s'), $label,
                _('payroll will not calculate this formula because a variable written straight after "-" is negative for this employee; write a space after the "-" or check the employee data.')));
    }

    if ($runtime === null) {
        require_once($path_to_root.'/includes/formula/formula_bootstrap.inc');
        $functions = new Formula_Registry_FunctionRegistry();
        $variables_registry = new Formula_Registry_VariableRegistry();
        $known = array_keys(hrm_legacy_formula_variable_catalog());
        $runtime = new Formula_Runtime_FormulaRuntime($functions, $variables_registry, $known);
        // No optimizer passes: every part of the formula is evaluated as written, so a division by zero inside
        // "0 * (...)" refuses the formula as before instead of being simplified away. The parser depth allows every
        // formula the policy admits: eight grammar levels per parenthesis plus one per sign.
        $compiler = new Formula_Compiler_FormulaCompiler($functions, $variables_registry, array(), array(),
            8 * (HRM_LEGACY_FORMULA_MAX_DEPTH + 1) + HRM_LEGACY_FORMULA_MAX_TOKENS, FORMULA_MAX_SOURCE_LENGTH, $known);
    }

    try {
        $context = Formula_Context_FormulaContextBuilder::create()
            ->withVariables($values)
            ->withBusinessData('payroll', $values)
            ->withCompatibilityMode(false)
            ->build();
        if ($designer) {
            // Formula Designer syntax ("=" marker): the designer engine knows only its payroll functions and fields.
            $designer_engine = hrm_payroll_designer_formula_engine();
            $key = '='.$engine_formula;
            if (!isset($compiled[$key]))
                $compiled[$key] = $designer_engine['compiler']->compile($engine_formula);
            $result = $designer_engine['runtime']->execute($compiled[$key], $context);
        } else {
            if (!isset($compiled[$engine_formula]))
                $compiled[$engine_formula] = $compiler->compile($engine_formula);
            $result = $runtime->execute($compiled[$engine_formula], $context);
        }
    } catch (Formula_Exceptions_DivideByZeroException $e) {
        throw new payroll_formula_blocked_exception(sprintf(_('Pay element "%s": %s'), $label,
            _('payroll will not calculate this formula because it divides by zero for this employee.')));
    } catch (Throwable $e) {
        throw new payroll_formula_blocked_exception(sprintf(_('Pay element "%s": %s'), $label,
            _('the formula could not be calculated.')));
    }

    if ((!is_int($result) && !is_float($result)) || !is_finite((float)$result))
        throw new payroll_formula_blocked_exception(sprintf(_('Pay element "%s": %s'), $label,
            _('the formula did not give a finite number.')));
    return (float)$result;
}

/**
 * Return the active legacy payroll compatibility contract metadata.
 *
 * This identifier is intentionally available without database access so
 * calculation, posting, and regression evidence can name the exact legacy
 * behavior being exercised.
 *
 * @return array
 */
function hrm_legacy_payroll_contract_metadata() {
    return array(
        'contract_id' => HRM_LEGACY_PAYROLL_CONTRACT_ID,
        'version' => HRM_LEGACY_PAYROLL_CONTRACT_VERSION,
        'entrypoint' => 'calculate_employee_payslip',
        'implementation' => 'calculate_employee_payslip_legacy_v1'
    );
}

/**
 * Calculate an employee payslip through the frozen legacy v1 contract.
 *
 * @param array  $employee Employee row (or minimum with employee_id)
 * @param string $from_date User date format
 * @param string $to_date User date format
 * @param int    $period_id Payroll period id
 * @param array  $context Optional preloaded runtime context.
 * @return payslip_doc|false
 */
function calculate_employee_payslip($employee, $from_date, $to_date, $period_id=0, $context=array()) {
    return calculate_employee_payslip_legacy_v1($employee, $from_date, $to_date, $period_id, $context);
}


/**
 * Check whether the legacy calculator is inside its rollback-only boundary.
 *
 * The flag is intentionally process-local. It prevents the known posting
 * adapter from being invoked by a calculation hook while the calculation
 * transaction is active. Database writes attempted by legacy hooks are rolled
 * back when the boundary closes.
 *
 * @return bool
 */
function payroll_calculation_read_only_active() {
    return !empty($GLOBALS['hrm_payroll_calculation_read_only_depth']);
}

/** Return the most recent Suspension-readiness decision from this process. */
function payroll_suspension_readiness_last_result() {
    return isset($GLOBALS['hrm_payroll_suspension_readiness_last_result'])
        && is_array($GLOBALS['hrm_payroll_suspension_readiness_last_result'])
        ? $GLOBALS['hrm_payroll_suspension_readiness_last_result'] : null;
}

/** Stable non-sensitive presentation for a fail-closed Suspension decision. */
function payroll_suspension_readiness_denial_message($result=null) {
    if ($result === null)
        $result = payroll_suspension_readiness_last_result();
    if (!is_array($result) || !empty($result['can_use_legacy_calculation']))
        return '';
    if (isset($result['decision'])
        && (string)$result['decision'] === 'deny_suspension_pay_treatment_unconfigured')
        return _('Payroll calculation is blocked because Suspension pay treatment is not configured for the selected period.');
    if (isset($result['decision'])
        && strpos((string)$result['decision'], 'deny_country_pack_runtime') === 0)
        return _('Payroll calculation is blocked because the selected country-pack runtime binding is not currently executable.');
    return _('Payroll calculation is blocked because Suspension service-state custody could not be verified for the selected period.');
}

/** Resolve PAY-CTRY-002 before the legacy calculator is allowed to run. */
function payroll_country_runtime_readiness_for_update($employee, $from_date, $to_date) {
    $company = function_exists('user_company') ? (int)user_company() : -1;
    $legal = is_array($employee) && isset($employee['legal_entity_id']) && $employee['legal_entity_id'] !== ''
        ? (int)$employee['legal_entity_id'] : null;
    if ($company < 0)
        return array('can_use_legacy_calculation'=>false, 'decision'=>'deny_country_pack_runtime_company_scope');
    $from = function_exists('date2sql') ? date2sql($from_date) : (string)$from_date;
    $to = function_exists('date2sql') ? date2sql($to_date) : (string)$to_date;
    $error = null;
    $resolved = pay_ctry_002_runtime_resolution_for_update($company, $legal, null, $from, time(), true, $error);
    if ($resolved === false)
        return array('can_use_legacy_calculation'=>false, 'decision'=>'deny_country_pack_runtime_'.($error ?: 'unavailable'));
    if ((string)$resolved['status'] === 'governed')
        return array('can_use_legacy_calculation'=>false, 'decision'=>'deny_country_pack_runtime_adapter_unavailable', 'binding_id'=>(int)$resolved['binding_id']);
    return array('can_use_legacy_calculation'=>true, 'decision'=>'allow_legacy_country_pack_runtime', 'runtime_state'=>(string)$resolved['status']);
}

/** Guard one valid calculation request inside the caller-owned transaction. */
function payroll_suspension_readiness_for_update($employee, $from_date, $to_date) {
    if (!is_array($employee) || empty($employee['employee_id'])
        || !is_date($from_date) || !is_date($to_date)
        || date1_greater_date2($from_date, $to_date))
        return null;
    include_once(dirname(__FILE__).'/db/employee_projection_control_db.inc');
    if (!hrm_employee_projection_payroll_ready($employee['employee_id']))
        return array('can_use_legacy_calculation'=>false,'decision'=>'deny_employee_projection_drift');
    $country_runtime = payroll_country_runtime_readiness_for_update($employee, $from_date, $to_date);
    if (empty($country_runtime['can_use_legacy_calculation']))
        return $country_runtime;
    if (!function_exists('get_hrm_fnd_005_suspension_payroll_calculation_readiness_for_update'))
        return array('can_use_legacy_calculation'=>false, 'decision'=>'deny_service_state_dependency_unavailable');
    $days = \Notrinos\Payroll\PartMonth::employedDays($employee, date2sql($from_date), date2sql($to_date));
    return get_hrm_fnd_005_suspension_payroll_calculation_readiness_for_update($employee['employee_id'], $days[0], $days[1]);
}

/** Revalidate one calculated document before any persistence mutation. */
function payroll_suspension_revalidate_document_for_update($payslip_doc) {
    if (!is_object($payslip_doc) || empty($payslip_doc->employee_id)
        || empty($payslip_doc->from_date) || empty($payslip_doc->to_date))
        return array('can_use_legacy_calculation'=>false, 'decision'=>'deny_invalid_readiness_request');
    $country_runtime = payroll_country_runtime_readiness_for_update($payslip_doc->employee, $payslip_doc->from_date, $payslip_doc->to_date);
    if (empty($country_runtime['can_use_legacy_calculation']))
        return $country_runtime;
    if (!function_exists('get_hrm_fnd_005_suspension_payroll_calculation_readiness_for_update'))
        return array('can_use_legacy_calculation'=>false, 'decision'=>'deny_service_state_dependency_unavailable');
    $days = \Notrinos\Payroll\PartMonth::employedDays(array('employee_id' => $payslip_doc->employee_id) + (array)$payslip_doc->employee,
        date2sql($payslip_doc->from_date), date2sql($payslip_doc->to_date));
    return get_hrm_fnd_005_suspension_payroll_calculation_readiness_for_update($payslip_doc->employee_id, $days[0], $days[1]);
}

/**
 * Calculate one payslip inside a rollback-only database boundary.
 *
 * This is the production entrypoint for manual and batch payroll preparation.
 * It preserves the frozen calculator result and hook order, but always rolls
 * back the database transaction before returning the in-memory payslip result.
 * The caller may subsequently invoke the separately controlled legacy posting
 * adapter. An existing outer transaction is rejected because rollback would
 * otherwise cancel unrelated work.
 *
 * @param array  $employee Employee row (or minimum with employee_id)
 * @param string $from_date User date format
 * @param string $to_date User date format
 * @param int    $period_id Payroll period id
 * @param array  $context Optional preloaded runtime context
 * @return payslip_doc|false
 */
function calculate_employee_payslip_read_only($employee, $from_date, $to_date, $period_id=0, $context=array()) {
    global $transaction_level;

    if (!empty($transaction_level)) {
        if (function_exists('display_error'))
            display_error(_('Payroll calculation cannot run inside another database transaction.'));
        return false;
    }

    if (!isset($GLOBALS['hrm_payroll_calculation_read_only_depth']))
        $GLOBALS['hrm_payroll_calculation_read_only_depth'] = 0;

    $GLOBALS['hrm_payroll_suspension_readiness_last_result'] = null;
    $GLOBALS['hrm_payroll_calculation_read_only_depth']++;
    begin_transaction();

    try {
        $readiness = payroll_suspension_readiness_for_update($employee, $from_date, $to_date);
        if (is_array($readiness)) {
            $GLOBALS['hrm_payroll_suspension_readiness_last_result'] = $readiness;
            if (empty($readiness['can_use_legacy_calculation']))
                return false;
        }
        $result = calculate_employee_payslip(
            $employee,
            $from_date,
            $to_date,
            $period_id,
            $context
        );
    } catch (payroll_formula_blocked_exception $e) {
        if (function_exists('display_error'))
            display_error($e->getMessage());
        $result = false;
    } finally {
        cancel_transaction();
        $GLOBALS['hrm_payroll_calculation_read_only_depth']--;
    }

    return $result;
}

/**
 * Implement the frozen legacy v1 employee payslip calculation behavior.
 *
 * Keep the public `calculate_employee_payslip()` entrypoint for all existing
 * callers. Changes to this implementation require a new contract version and
 * updated golden evidence.
 *
 * @param array  $employee Employee row (or minimum with employee_id)
 * @param string $from_date User date format
 * @param string $to_date User date format
 * @param int    $period_id Payroll period id
 * @param array  $context Optional preloaded runtime context.
 * @return payslip_doc|false
 */
function calculate_employee_payslip_legacy_v1($employee, $from_date, $to_date, $period_id=0, $context=array()) {
    if (!is_array($employee) || empty($employee['employee_id']))
        return false;

    if (!is_date($from_date) || !is_date($to_date))
        return false;

    if (date1_greater_date2($from_date, $to_date))
        return false;

    if (function_exists('hrm_has_hook') && hrm_has_hook('before_calculate_payslip'))
        hrm_fire_hook('before_calculate_payslip', $employee, $from_date, $to_date);

    $employee_full = _payroll_get_employee_full_row($employee['employee_id'], $employee);

    $doc = new payslip_doc();
    $doc->payroll_period_id = (int)$period_id;
    $doc->employee_id = $employee_full['employee_id'];
    $doc->employee = $employee_full;
    $doc->from_date = $from_date;
    $doc->to_date = $to_date;
    $doc->tran_date = $to_date;
    $doc->currency_code = isset($employee_full['contract_currency']) ? trim((string)$employee_full['contract_currency']) : '';
    $doc->exchange_rate = (isset($employee_full['contract_ex_rate']) && (float)$employee_full['contract_ex_rate'] > 0)
        ? (float)$employee_full['contract_ex_rate']
        : 1;

    // Who starts or leaves during the period is paid for the days of employment, in working days of the whole period.
    list($first_day, $last_day) = \Notrinos\Payroll\PartMonth::employedDays($employee_full, date2sql($from_date), date2sql($to_date));
    $leaves = $last_day !== date2sql($to_date);
    $part_month = $leaves || $first_day !== date2sql($from_date);
    $attendance = get_attendance_summary($doc->employee_id, $part_month ? sql2date($first_day) : $from_date, $leaves ? sql2date($last_day) : $to_date);
    $paid_share = 1.0;
    if ($part_month) {
        $employed_days = (float)$attendance['working_days'];
        $attendance['working_days'] = (float)get_working_days_in_period($from_date, $to_date);
        $paid_share = \Notrinos\Payroll\PartMonth::share($employed_days, $attendance['working_days']);
    }
    $doc->working_days = $attendance['working_days'];
    $doc->worked_days = $attendance['worked_days'];
    $doc->leave_days = $attendance['leave_days'];
    $doc->absent_days = $attendance['absent_days'];
    $doc->extra_absent_days = isset($attendance['extra_absent_days']) ? (float)$attendance['extra_absent_days'] : 0.0;
    $doc->overtime_hours = $attendance['overtime_hours'];
    $doc->regular_hours = isset($attendance['regular_hours']) ? (float)$attendance['regular_hours'] : 0.0;
    $doc->paid_leave_days = isset($attendance['paid_leave_days']) ? (float)$attendance['paid_leave_days'] : 0.0;
    $doc->unpaid_leave_days = isset($attendance['unpaid_leave_days']) ? (float)$attendance['unpaid_leave_days'] : (float)$doc->absent_days;
    $doc->payable_days = isset($attendance['payable_days']) ? (float)$attendance['payable_days'] : (float)$doc->worked_days;
    $doc->leave_breakdown = isset($attendance['leave_breakdown']) && is_array($attendance['leave_breakdown'])
        ? $attendance['leave_breakdown']
        : array();
    $doc->overtime_breakdown = isset($attendance['overtime_breakdown']) && is_array($attendance['overtime_breakdown'])
        ? $attendance['overtime_breakdown']
        : array();

    // A new position or grade is paid from the month after the change.
    $salary_components = array();
    if (function_exists('get_employee_salary_components'))
        $salary_components = \Notrinos\Payroll\PartMonth::salaryComponents($employee_full, date2sql($from_date), date2sql($to_date),
            $context['salary_components'][$doc->employee_id] ?? null);
    $employee_full = $doc->employee = \Notrinos\Payroll\PartMonth::position($employee_full, date2sql($from_date)) + $employee_full;

    if (!is_array($salary_components))
        $salary_components = array();

    $basic = _payroll_get_basic_salary($salary_components, $employee_full);
    $doc->basic_salary = $basic;

    $working_days = max((float)$doc->working_days, 1.0);
    $worked_days = min(max((float)$doc->payable_days, 0.0), $working_days);
    if (!$part_month && $worked_days <= 0 && (float)$doc->unpaid_leave_days <= 0)
        $worked_days = $working_days;

    $daily_rate = $basic / $working_days;
    $hourly_rate = $daily_rate / 8;

    $formula_variables = array(
        'BASIC' => $basic,
        'GROSS' => $basic,
        'DAYS_WORKED' => $worked_days,
        'PAYABLE_DAYS' => $worked_days,
        'WORKING_DAYS' => $working_days,
        'DAYS_IN_MONTH' => $working_days,
        'LEAVE_DAYS' => (float)$doc->leave_days,
        'PAID_LEAVE_DAYS' => (float)$doc->paid_leave_days,
        'ABSENT_DAYS' => (float)$doc->absent_days,
        'OVERTIME_HOURS' => (float)$doc->overtime_hours,
        'UNPAID_LEAVE_DAYS' => (float)$doc->unpaid_leave_days,
        'HOURLY_RATE' => $hourly_rate
    );

    if (function_exists('hrm_has_hook') && hrm_has_hook('after_calculate_basic'))
        hrm_fire_hook('after_calculate_basic', $doc, $employee_full);

    foreach ($salary_components as $component) {
        $amount = _payroll_calculate_component_amount($component, $formula_variables, $basic, $doc);
        $is_deduction = !empty($component['is_deduction']) ? 1 : 0;

        $doc->add_line(
            @$component['element_id'],
            @$component['element_name'],
            isset($component['element_category']) ? $component['element_category'] : 0,
            $is_deduction,
            isset($component['amount_type']) ? $component['amount_type'] : 0,
            isset($component['amount']) ? $component['amount'] : 0,
            0,
            $amount,
            $amount,
            isset($component['account_code']) ? $component['account_code'] : '',
            empty($component['formula']) ? null : $component['formula'],
            empty($component['is_taxable']) ? 0 : 1,
            empty($component['display_order']) ? 0 : $component['display_order']
        );
        \Notrinos\Payroll\EmployerContribution::complete($doc, $component);

        $formula_variables['GROSS'] = $basic + _payroll_doc_total_earnings($doc);
    }

    if ($part_month)
        \Notrinos\Payroll\PartMonth::reduce($doc, $paid_share);

    if (function_exists('hrm_has_hook') && hrm_has_hook('after_calculate_earnings'))
        hrm_fire_hook('after_calculate_earnings', $doc, $employee_full);

    $attendance_deduction = calculate_attendance_deductions($doc->employee_id, $from_date, $to_date, $daily_rate, $attendance);
    if (floatcmp($attendance_deduction, 0) != 0) {
        $deduction_account = _payroll_resolve_synthetic_account('attendance_deduction', $salary_components);
        $doc->add_line(0, _('Attendance Deduction'), HRM_ELEM_DEDUCTION, 1, HRM_AMTTYPE_ATTENDANCE,
            $attendance_deduction, 0, $attendance_deduction, $attendance_deduction, $deduction_account, null, 0, 9000);
    }

    if (function_exists('hrm_has_hook') && hrm_has_hook('before_calculate_deductions'))
        hrm_fire_hook('before_calculate_deductions', $doc, $employee_full);

    $taxable_income = max(_payroll_doc_total_taxable_income($doc), 0);
    $income_tax = calculate_income_tax($taxable_income, $to_date);
    if (floatcmp($income_tax, 0) != 0) {
        $tax_account = _payroll_resolve_synthetic_account('income_tax', $salary_components);
        $doc->add_line(0, _('Income Tax'), HRM_ELEM_STATUTORY_DEDUCTION, 1, HRM_AMTTYPE_FIXED,
            $income_tax, 0, $income_tax, $income_tax, $tax_account, null, 0, 9100);
    }

    $statutory = calculate_statutory_deductions($doc->basic_salary, max(_payroll_doc_total_earnings($doc), $doc->basic_salary), $to_date);
    foreach ($statutory as $entry) {
        $emp_amt = (float)$entry['employee_amount'];
        $employer_amt = (float)$entry['employer_amount'];

        if (floatcmp($emp_amt, 0) != 0) {
            $doc->add_line(0, $entry['name'], HRM_ELEM_STATUTORY_DEDUCTION, 1, HRM_AMTTYPE_FIXED,
                $emp_amt, 0, $emp_amt, $emp_amt, $entry['employee_account'], null, 0, 9200);
        }

        if (floatcmp($employer_amt, 0) != 0)
            $doc->employer_contributions += $employer_amt;
    }

    $doc->employer_contributions += \Notrinos\Payroll\EmployerContribution::total($doc);

    $loan_deduction = 0.0;
    $loan_account = '';
    if (function_exists('get_total_due_loan_deduction')) {
        $loan_deduction = get_total_due_loan_deduction($doc->employee_id, $from_date, $to_date);
        if (function_exists('get_due_loan_deduction_account'))
            $loan_account = get_due_loan_deduction_account($doc->employee_id, $from_date, $to_date);
    }

    $doc->recalculate_totals();
    $loan_deduction = loan_deduction_within_pay($loan_deduction, _payroll_round($doc->net_salary));

    if (floatcmp($loan_deduction, 0) != 0) {
        $doc->loan_deduction = (float)$loan_deduction;
        $doc->add_line(0, _('Loan Repayment'), HRM_ELEM_DEDUCTION, 1, HRM_AMTTYPE_FIXED,
            $loan_deduction, 0, $loan_deduction, $loan_deduction, $loan_account, null, 0, 9300);
    }

    $doc->recalculate_totals();
    $doc->net_salary_home = $doc->exchange_rate > 0 ? ($doc->net_salary * $doc->exchange_rate) : $doc->net_salary;

    if (function_exists('hrm_has_hook') && hrm_has_hook('after_calculate_payslip'))
        hrm_fire_hook('after_calculate_payslip', $doc, $employee_full);

    return \Notrinos\Hrm\DepartmentSalaryAccount::apply($doc);
}

/**
 * Get the next payslip transaction number, accounting for partial writes.
 *
 * Payslip posting writes GL, references and comments before the payslip header
 * exists, so relying on the header table alone can reuse a failed transaction
 * number on retry.
 *
 * @return int
 */
function payroll_get_next_payslip_trans_no() {
    $next_trans_no = (int)get_next_trans_no(ST_PAYSLIP);
    $queries = array(
        "SELECT MAX(type_no) AS last_no FROM ".TB_PREF."gl_trans WHERE type = ".db_escape(ST_PAYSLIP),
        "SELECT MAX(id) AS last_no FROM ".TB_PREF."comments WHERE type = ".db_escape(ST_PAYSLIP),
        "SELECT MAX(id) AS last_no FROM ".TB_PREF."refs WHERE type = ".db_escape(ST_PAYSLIP),
        "SELECT MAX(trans_no) AS last_no FROM ".TB_PREF."audit_trail WHERE type = ".db_escape(ST_PAYSLIP)
    );

    foreach ($queries as $sql) {
        $result = db_query($sql);
        if (!$result)
            continue;

        $row = db_fetch($result);
        $last_no = isset($row['last_no']) ? (int)$row['last_no'] : 0;
        if ($last_no >= $next_trans_no)
            $next_trans_no = $last_no + 1;
    }

    return $next_trans_no;
}

/**
 * Build the validated legacy GL posting plan without writing business rows.
 *
 * @param payslip_doc $payslip_doc
 * @return array
 */
function payroll_build_legacy_posting_plan(&$payslip_doc) {
    $plan = array(
        'ok' => false,
        'reason' => 'invalid_payslip',
        'message' => _('Cannot post an invalid payslip result.'),
        'gl_totals' => array(),
        'total' => 0.0,
        'payable_account' => '',
    );

    if (!is_object($payslip_doc) || empty($payslip_doc->employee_id))
        return $plan;

    if (!isset($payslip_doc->lines) || !is_array($payslip_doc->lines)) {
        $plan['reason'] = 'invalid_payslip_lines';
        $plan['message'] = _('Cannot post payslip. The calculated pay element result is invalid.');
        return $plan;
    }

    $total = 0.0;
    $gl_totals = array();
    $invalid_accounts = array();
    foreach ($payslip_doc->lines as $line) {
        if (!is_object($line)
            || !isset($line->final_amount)
            || !is_numeric($line->final_amount)
            || !property_exists($line, 'account_code')
            || (!is_string($line->account_code) && !is_numeric($line->account_code))
            || !isset($line->element_name)
            || (!is_string($line->element_name) && !is_numeric($line->element_name))
            || !property_exists($line, 'is_deduction')
        ) {
            $plan['reason'] = 'invalid_payslip_lines';
            $plan['message'] = _('Cannot post payslip. The calculated pay element result is invalid.');
            return $plan;
        }

        if (floatcmp($line->final_amount, 0) == 0)
            continue;

        if (empty($line->account_code)) {
            $invalid_accounts[] = $line->element_name;
            continue;
        }

        if (!_payroll_is_valid_gl_account($line->account_code)) {
            $invalid_accounts[] = $line->element_name.' ('.$line->account_code.')';
            continue;
        }

        $amount = (float)$line->final_amount;
        if (!empty($line->is_deduction))
            $amount = -abs($amount);
        else
            $amount = abs($amount);

        $total += $amount;
        if (!isset($gl_totals[$line->account_code]))
            $gl_totals[$line->account_code] = 0.0;
        $gl_totals[$line->account_code] += $amount;
    }

    if (!empty($invalid_accounts)) {
        $plan['reason'] = 'invalid_element_accounts';
        $plan['message'] = sprintf(
            _('Cannot post payslip. The following pay elements have missing or invalid GL accounts: %s. Please correct them in Pay Elements setup.'),
            implode(', ', $invalid_accounts)
        );
        return $plan;
    }

    // Deductions can use up the whole pay. Then nothing is payable, but the cost and the deductions are posted.
    if (!array_filter($gl_totals, function($amount) { return floatcmp($amount, 0) != 0; })) {
        $plan['reason'] = 'empty_gl_plan';
        $plan['message'] = _('Cannot post payslip. No valid GL account lines were found.');
        return $plan;
    }

    $payable_account = get_company_pref('payroll_payable_act');
    if (empty($payable_account)) {
        $plan['reason'] = 'missing_payable_account';
        $plan['message'] = _('Payroll Payable GL account is not configured. Please set it in System Preferences.');
        return $plan;
    }

    if (!_payroll_is_valid_gl_account($payable_account)) {
        $plan['reason'] = 'invalid_payable_account';
        $plan['message'] = sprintf(
            _('Payroll Payable GL account (%s) is invalid. Please correct it in System Preferences.'),
            $payable_account
        );
        return $plan;
    }

    $plan['ok'] = true;
    $plan['reason'] = '';
    $plan['message'] = '';
    $plan['gl_totals'] = $gl_totals;
    $plan['total'] = $total;
    $plan['payable_account'] = $payable_account;
    return $plan;
}

/**
 * Persist the legacy payslip result and allocate its posting identity.
 *
 * The caller must already own the surrounding transaction. This stage writes
 * only the payslip header/details and generated identity. The transaction
 * reference is reserved in the same transaction so concurrent preparation
 * cannot reuse approval-bound evidence; no GL, comment, core audit-trail,
 * loan, or leave row is written.
 *
 * @param payslip_doc $payslip_doc
 * @return array|false
 */
function payroll_persist_legacy_payslip_result(&$payslip_doc) {
    global $Refs, $transaction_level;

    if (empty($transaction_level)
        || !is_object($payslip_doc)
        || empty($payslip_doc->employee_id)
    ) {
        return false;
    }

    $allocation_lock_sql = "SELECT name FROM ".TB_PREF."sys_prefs"
        ." WHERE name = 'coy_name' FOR UPDATE";
    if (!db_query($allocation_lock_sql, 'could not lock payslip transaction allocation'))
        return false;

    $employee_lock_sql = "SELECT employee_id FROM ".TB_PREF."employees"
        ." WHERE employee_id = ".db_escape($payslip_doc->employee_id)." FOR UPDATE";
    if (!db_query($employee_lock_sql, 'could not lock employee for payslip posting'))
        return false;

    if (payslip_exists_for_period(
        $payslip_doc->employee_id,
        $payslip_doc->from_date,
        $payslip_doc->to_date
    )) {
        if (function_exists('display_error'))
            display_error(_('A non-voided payslip already overlaps the selected employee and period.'));
        return false;
    }

    $trans_no = payroll_get_next_payslip_trans_no();
    $tran_date = empty($payslip_doc->tran_date) ? Today() : $payslip_doc->tran_date;
    $reference = empty($payslip_doc->reference)
        ? _payroll_get_reference(ST_PAYSLIP, $tran_date)
        : $payslip_doc->reference;

    $payslip_doc->reference = $reference;
    $payslip_doc->gl_trans_no = $trans_no;
    if (!function_exists('add_payslip'))
        return false;

    $payslip_id = add_payslip($payslip_doc);
    if (!$payslip_id)
        return false;

    $payslip_doc->payslip_id = $payslip_id;
    if ($reference === ''
        || !isset($Refs)
        || !is_object($Refs)
        || !method_exists($Refs, 'save')
    ) {
        return false;
    }
    $Refs->save(ST_PAYSLIP, $trans_no, $reference);

    return array(
        'payslip_id' => (int)$payslip_id,
        'trans_no' => (int)$trans_no,
        'tran_date' => $tran_date,
        'reference' => $reference,
    );
}

/**
 * Apply the legacy GL/comment/audit-trail posting stage.
 *
 * The caller must already own the surrounding transaction and must have
 * persisted the result through payroll_persist_legacy_payslip_result().
 *
 * @param payslip_doc $payslip_doc
 * @param array $plan Validated posting plan
 * @param array $result_context Persisted result identity
 * @return bool
 */
function payroll_apply_legacy_gl_side_effects(&$payslip_doc, $plan, $result_context) {
    global $transaction_level, $path_to_root;

    // PAY-GL-001 is the sole posting authority after an explicitly approved
    // scoped cutover. Compatibility calculation/read paths remain available,
    // but a second ST_PAYSLIP GL side effect must fail closed.
    $pay_gl_runtime = dirname(__FILE__).'/db/payroll_journal_runtime_db.inc';
    if (is_file($pay_gl_runtime))
        include_once($pay_gl_runtime);
    $pay_gl_legal = is_object($payslip_doc) && isset($payslip_doc->employee)
        && is_array($payslip_doc->employee) && !empty($payslip_doc->employee['legal_entity_id'])
        ? (int)$payslip_doc->employee['legal_entity_id'] : 0;
    $pay_gl_group = is_object($payslip_doc) && isset($payslip_doc->payroll_group_id)
        ? (int)$payslip_doc->payroll_group_id : 0;
    $pay_gl_date = isset($result_context['tran_date']) && function_exists('date2sql')
        ? date2sql($result_context['tran_date']) : date('Y-m-d');
    if ($pay_gl_legal > 0
        && function_exists('pay_gl_001_legacy_posting_authority_active')
        && pay_gl_001_legacy_posting_authority_active($pay_gl_legal, $pay_gl_group, $pay_gl_date)
    ) {
        display_error(_('Direct payroll posting refused: this payroll posts to the GL only through its reconciled payroll journal.'));
        return false;
    }

    if (empty($transaction_level)
        || empty($plan['ok'])
        || empty($result_context['trans_no'])
    ) {
        return false;
    }

    $trans_no = (int)$result_context['trans_no'];
    $cart = new hrm_cart(ST_PAYSLIP, $trans_no);
    $cart->trans_no = $trans_no;
    $cart->order_id = $trans_no;
    $cart->tran_date = $result_context['tran_date'];
    $cart->reference = $result_context['reference'];
    $cart->set_employee(
        $payslip_doc->employee_id,
        _payroll_get_employee_name($payslip_doc->employee)
    );

    foreach ($plan['gl_totals'] as $account_code => $amount) {
        if (floatcmp($amount, 0) == 0)
            continue;
        $cart->add_gl_item(
            $account_code,
            0,
            0,
            $amount,
            _('Payroll Element'),
            null,
            null,
            $cart->tran_date
        );
    }

    if (floatcmp($plan['total'], 0) != 0) {
        $cart->add_gl_item(
            $plan['payable_account'],
            0,
            0,
            -$plan['total'],
            _('Payroll Payable'),
            null,
            null,
            $cart->tran_date
        );
    }

    $cart->write_gl(true);

    $comment = trim(isset($payslip_doc->comments) ? $payslip_doc->comments : '');
    if ($comment === '')
        $comment = _('Payroll generated');

    if (function_exists('delete_comments'))
        delete_comments(ST_PAYSLIP, $trans_no);
    add_comments(ST_PAYSLIP, $trans_no, $cart->tran_date, $comment);
    add_audit_trail(ST_PAYSLIP, $trans_no, $cart->tran_date);
    return true;
}

/**
 * Apply the legacy loan and leave balance side-effect stage.
 *
 * The caller must already own the surrounding transaction. The functions are
 * retained exactly as legacy compatibility effects. Batch payroll invokes
 * them only from the verified post-after-approval command; manual payslips
 * keep the established atomic adapter.
 *
 * @param payslip_doc $payslip_doc
 * @return bool
 */
function payroll_apply_legacy_balance_side_effects(&$payslip_doc) {
    global $transaction_level;

    if (empty($transaction_level)
        || !is_object($payslip_doc)
        || empty($payslip_doc->employee_id)
        || empty($payslip_doc->payslip_id)
    ) {
        return false;
    }

    // The engine creates one synthetic deduction line in slot 9300. Its translated
    // label is not an identity. Reconcile it with both the header and locked schedule.
    $deduction = (float)($payslip_doc->loan_deduction ?? 0);
    $loan_account = '';
    $line_amount = 0.0;
    $net = 0.0;
    foreach ($payslip_doc->lines as $line) {
        $amount = (float)$line->final_amount;
        $net += !empty($line->is_deduction) ? -abs($amount) : abs($amount);
        if ((int)($line->display_order ?? 0) !== 9300 || !empty($line->element_id))
            continue;
        if (empty($line->is_deduction) || $amount <= 0 || $loan_account !== '' || empty($line->account_code))
            return false;
        $line_amount = $amount;
        $loan_account = (string)$line->account_code;
    }
    if (abs($line_amount - $deduction) > 0.000001
        || ($deduction > 0 && (!isset($payslip_doc->net_salary)
            || abs($net - $payslip_doc->net_salary) > 0.000001)))
        return false;

    $paid = mark_loan_repayments_paid_by_payslip(
        $payslip_doc->employee_id,
        $payslip_doc->from_date,
        $payslip_doc->to_date,
        $payslip_doc->payslip_id,
        $deduction,
        $loan_account,
        $net <= 0.000001
    );
    if ($paid === false || abs($paid - $deduction) > 0.000001)
        return false;

    payroll_sync_leave_balances_for_period(
        $payslip_doc->employee_id,
        $payslip_doc->from_date,
        $payslip_doc->to_date
    );
    return true;
}

/**
 * Return the bounded reason-code vocabulary for linked payroll reversal.
 *
 * @return array
 */
function payroll_linked_reversal_reason_codes() {
    return array(
        'POSTING_ERROR' => _('Posting error'),
        'CONFIGURATION_ERROR' => _('Configuration error'),
        'APPROVAL_ERROR' => _('Approval error'),
        'DUPLICATE_RUN' => _('Duplicate payroll run'),
        'OTHER_CONTROLLED' => _('Other controlled reason'),
    );
}

/**
 * Validate one minimized linked-reversal reason code.
 *
 * @param string $reason_code
 * @return bool
 */
function payroll_linked_reversal_reason_valid($reason_code) {
    $codes = payroll_linked_reversal_reason_codes();
    return isset($codes[strtoupper(trim((string)$reason_code))]);
}

/**
 * Canonicalize nested evidence values for deterministic JSON hashing.
 *
 * @param mixed $value
 * @return mixed
 */
function payroll_reversal_canonical_value($value) {
    if (!is_array($value))
        return $value;

    $is_list = array_keys($value) === range(0, count($value) - 1);
    if ($is_list) {
        $result = array();
        foreach ($value as $item)
            $result[] = payroll_reversal_canonical_value($item);
        return $result;
    }

    ksort($value, SORT_STRING);
    foreach ($value as $key => $item)
        $value[$key] = payroll_reversal_canonical_value($item);
    return $value;
}

/**
 * Encode one reversible state in canonical JSON.
 *
 * @param array $state
 * @return string|false
 */
function payroll_reversal_encode_state($state) {
    if (!is_array($state))
        return false;
    return json_encode(
        payroll_reversal_canonical_value($state),
        JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE
    );
}

/**
 * Decode one stored reversible state.
 *
 * @param string $encoded
 * @return array|false
 */
function payroll_reversal_decode_state($encoded) {
    if (!is_string($encoded) || $encoded === '')
        return false;
    $decoded = json_decode($encoded, true);
    return is_array($decoded) ? $decoded : false;
}

/**
 * Hash one canonical reversible state.
 *
 * @param array $state
 * @return string|false
 */
function payroll_reversal_state_hash($state) {
    $encoded = payroll_reversal_encode_state($state);
    return $encoded === false ? false : hash('sha256', $encoded);
}

/**
 * Normalize a legacy double for stable evidence and exact restoration.
 *
 * @param mixed $value
 * @return string
 */
function payroll_reversal_decimal($value) {
    return number_format((float)$value, 6, '.', '');
}

/**
 * Project one loan-repayment row to the exact mutable state used by posting.
 *
 * @param array $row
 * @return array
 */
function payroll_reversal_project_repayment($row) {
    return array(
        'repayment_id' => (int)$row['repayment_id'],
        'loan_id' => (int)$row['loan_id'],
        'paid_amount' => payroll_reversal_decimal($row['paid_amount']),
        'paid_date' => empty($row['paid_date']) ? null : (string)$row['paid_date'],
        'payslip_id' => empty($row['payslip_id']) ? null : (int)$row['payslip_id'],
        'status' => (int)$row['status'],
    );
}

/**
 * Project one employee-loan summary row to the exact mutable state.
 *
 * @param array $row
 * @return array
 */
function payroll_reversal_project_employee_loan($row) {
    return array(
        'loan_id' => (int)$row['loan_id'],
        'outstanding_amount' => payroll_reversal_decimal($row['outstanding_amount']),
        'status' => (int)$row['status'],
    );
}

/**
 * Project one leave-balance row, including the pre-post absence case.
 *
 * @param array|false $row
 * @param int $leave_id
 * @param int $fiscal_year
 * @return array
 */
function payroll_reversal_project_leave_balance($row, $leave_id, $fiscal_year) {
    if (!$row) {
        return array(
            'exists' => false,
            'balance_id' => null,
            'leave_id' => (int)$leave_id,
            'fiscal_year' => (int)$fiscal_year,
        );
    }

    return array(
        'exists' => true,
        'balance_id' => (int)$row['balance_id'],
        'leave_id' => (int)$row['leave_id'],
        'fiscal_year' => (int)$row['fiscal_year'],
        'entitled' => payroll_reversal_decimal($row['entitled']),
        'carried_forward' => payroll_reversal_decimal($row['carried_forward']),
        'taken' => payroll_reversal_decimal($row['taken']),
        'pending' => payroll_reversal_decimal($row['pending']),
        'adjusted' => payroll_reversal_decimal($row['adjusted']),
    );
}

/**
 * Fetch one repayment row with a row lock.
 *
 * @param int $repayment_id
 * @return array|false
 */
function payroll_reversal_get_repayment_for_update($repayment_id) {
    $repayment_id = (int)$repayment_id;
    if ($repayment_id <= 0)
        return false;

    $sql = get_payroll_reversal_repayment_state_sql($repayment_id);
    if ($sql === false)
        return false;
    $result = db_query($sql, 'could not lock loan repayment reversal state');
    return $result ? db_fetch_assoc($result) : false;
}

/**
 * Fetch one employee-loan row with a row lock.
 *
 * @param int $loan_id
 * @return array|false
 */
function payroll_reversal_get_employee_loan_for_update($loan_id) {
    $loan_id = (int)$loan_id;
    if ($loan_id <= 0)
        return false;

    $sql = get_payroll_reversal_employee_loan_state_sql($loan_id);
    if ($sql === false)
        return false;
    $result = db_query($sql, 'could not lock employee loan reversal state');
    return $result ? db_fetch_assoc($result) : false;
}

/**
 * Fetch one leave-balance row with a row lock.
 *
 * @param string $employee_id
 * @param int $leave_id
 * @param int $fiscal_year
 * @return array|false
 */
function payroll_reversal_get_leave_balance_for_update($employee_id, $leave_id, $fiscal_year) {
    $employee_id = (string)$employee_id;
    $leave_id = (int)$leave_id;
    $fiscal_year = (int)$fiscal_year;
    if ($employee_id === '' || $leave_id <= 0 || $fiscal_year <= 0)
        return false;

    $sql = get_payroll_reversal_leave_balance_state_sql($employee_id, $leave_id, $fiscal_year);
    if ($sql === false)
        return false;
    $result = db_query($sql, 'could not lock leave balance reversal state');
    if (!$result)
        return null;
    $row = db_fetch_assoc($result);
    return $row ? $row : false;
}

/**
 * Capture all exact loan and leave pre-state touched by legacy batch posting.
 *
 * @param payslip_doc $payslip_doc
 * @return array|false
 */
function payroll_capture_posting_reversal_snapshot(&$payslip_doc) {
    if (!payroll_reversal_evidence_table_ready()
        || !db_table_exists('loan_repayments')
        || !db_table_exists('employee_loans')
        || !db_table_exists('leave_balances')
        || !db_table_exists('leave_requests')
    ) {
        return false;
    }

    $employee_id = (string)$payslip_doc->employee_id;
    $from_sql = date2sql($payslip_doc->from_date);
    $to_sql = date2sql($payslip_doc->to_date);
    $loan_sql = get_payroll_reversal_loan_repayment_snapshot_sql(
        $employee_id,
        $from_sql,
        $to_sql
    );
    if ($loan_sql === false)
        return false;
    $loan_rows = payroll_approval_binding_fetch_rows(
        $loan_sql,
        'could not capture loan repayment reversal pre-state'
    );
    if ($loan_rows === false)
        return false;

    $repayments = array();
    $employee_loans = array();
    foreach ($loan_rows as $row) {
        $repayments[(int)$row['repayment_id']] = payroll_reversal_project_repayment($row);
        $loan_id = (int)$row['loan_id'];
        if (!isset($employee_loans[$loan_id])) {
            $employee_loans[$loan_id] = array(
                'loan_id' => $loan_id,
                'outstanding_amount' => payroll_reversal_decimal($row['outstanding_amount']),
                'status' => (int)$row['loan_status'],
            );
        }
    }

    $fiscal_year = get_leave_balance_fiscal_year_for_date($to_sql);
    list($year_start, $year_end) = _payroll_get_year_bounds($fiscal_year);
    $request_sql = get_payroll_reversal_leave_request_state_sql(
        $employee_id,
        $year_start,
        $year_end
    );
    if ($request_sql === false)
        return false;
    $request_rows = payroll_approval_binding_fetch_rows(
        $request_sql,
        'could not capture leave-request reversal controls'
    );
    if ($request_rows === false)
        return false;

    $leave_ids = array();
    foreach ($request_rows as $row)
        $leave_ids[(int)$row['leave_id']] = true;
    ksort($leave_ids, SORT_NUMERIC);

    $leave_balances = array();
    // HRM-LVE-001: governed leave custody is append-only; payroll reversal may not capture it for mutable restoration.
    $capture_legacy_leave_balances = !function_exists('hrm_lve_001_tables_ready') || !hrm_lve_001_tables_ready();
    foreach (array_keys($leave_ids) as $leave_id) {
        $row = payroll_reversal_get_leave_balance_for_update(
            $employee_id,
            $leave_id,
            $fiscal_year
        );
        if ($row === null)
            return false;
        $leave_balances[$leave_id] = payroll_reversal_project_leave_balance(
            $row,
            $leave_id,
            $fiscal_year
        );
    }

    return array(
        'repayments' => $repayments,
        'employee_loans' => $employee_loans,
        'leave_balances' => $leave_balances,
    );
}

/**
 * Apply legacy balance effects and append exact immutable reversal snapshots.
 *
 * @param payslip_doc $payslip_doc
 * @param int $period_id
 * @param array $identity
 * @return array|false
 */
function payroll_apply_balance_effects_with_reversal_evidence(
    &$payslip_doc,
    $period_id,
    $identity
) {
    $snapshot = payroll_capture_posting_reversal_snapshot($payslip_doc);
    if ($snapshot === false
        || !payroll_apply_legacy_balance_side_effects($payslip_doc)
    ) {
        return false;
    }

    $period_id = (int)$period_id;
    $payslip_id = (int)$identity['payslip_id'];
    $original_trans_no = (int)$identity['trans_no'];
    $effective_date = (string)$identity['tran_date'];
    $actor_id = payroll_side_effect_control_actor_id();

    // When the pay is used up, an instalment can stay open in part or in full.
    $pay_used_up = (float)$payslip_doc->net_salary <= 0.000001;
    $repayment_count = 0;
    foreach ($snapshot['repayments'] as $repayment_id => $before) {
        $current = payroll_reversal_get_repayment_for_update($repayment_id);
        if (!$current)
            return false;
        $after = payroll_reversal_project_repayment($current);
        if ($pay_used_up && payroll_reversal_state_hash($after) === payroll_reversal_state_hash($before))
            continue;
        if ((int)$current['payslip_id'] !== $payslip_id || ((int)$current['status'] !== 1 && !$pay_used_up))
            return false;
        $repayment_count++;
        if (!insert_payroll_reversal_evidence(array(
            'payroll_period_id' => $period_id,
            'payslip_id' => $payslip_id,
            'original_trans_no' => $original_trans_no,
            'evidence_type' => 'loan_repayment',
            'target_id' => (int)$repayment_id,
            'before_state' => payroll_reversal_encode_state($before),
            'after_state_hash' => payroll_reversal_state_hash($after),
            'actor_id' => $actor_id,
            'effective_date' => $effective_date,
        ))) {
            return false;
        }
    }

    foreach ($snapshot['employee_loans'] as $loan_id => $before) {
        $current = payroll_reversal_get_employee_loan_for_update($loan_id);
        if (!$current
            || !insert_payroll_reversal_evidence(array(
                'payroll_period_id' => $period_id,
                'payslip_id' => $payslip_id,
                'original_trans_no' => $original_trans_no,
                'evidence_type' => 'employee_loan',
                'target_id' => (int)$loan_id,
                'before_state' => payroll_reversal_encode_state($before),
                'after_state_hash' => payroll_reversal_state_hash(
                    payroll_reversal_project_employee_loan($current)
                ),
                'actor_id' => $actor_id,
                'effective_date' => $effective_date,
            ))
        ) {
            return false;
        }
    }

    foreach ($snapshot['leave_balances'] as $leave_id => $before) {
        $current = payroll_reversal_get_leave_balance_for_update(
            $payslip_doc->employee_id,
            $leave_id,
            $before['fiscal_year']
        );
        if (!$current
            || !insert_payroll_reversal_evidence(array(
                'payroll_period_id' => $period_id,
                'payslip_id' => $payslip_id,
                'original_trans_no' => $original_trans_no,
                'evidence_type' => 'leave_balance',
                'target_id' => (int)$leave_id,
                'before_state' => payroll_reversal_encode_state($before),
                'after_state_hash' => payroll_reversal_state_hash(
                    payroll_reversal_project_leave_balance(
                        $current,
                        $leave_id,
                        $before['fiscal_year']
                    )
                ),
                'actor_id' => $actor_id,
                'effective_date' => $effective_date,
            ))
        ) {
            return false;
        }
    }

    $counts = array(
        'loan_repayment_count' => $repayment_count,
        'employee_loan_count' => count($snapshot['employee_loans']),
        'leave_balance_count' => count($snapshot['leave_balances']),
    );
    $marker = array(
        'period_id' => $period_id,
        'payslip_id' => $payslip_id,
        'original_trans_no' => $original_trans_no,
        'loan_repayment_count' => $counts['loan_repayment_count'],
        'employee_loan_count' => $counts['employee_loan_count'],
        'leave_balance_count' => $counts['leave_balance_count'],
    );
    if (!insert_payroll_reversal_evidence(array(
        'payroll_period_id' => $period_id,
        'payslip_id' => $payslip_id,
        'original_trans_no' => $original_trans_no,
        'evidence_type' => 'posting',
        'target_id' => 0,
        'before_state' => null,
        'after_state_hash' => payroll_reversal_state_hash($marker),
        'actor_id' => $actor_id,
        'effective_date' => $effective_date,
    ))) {
        return false;
    }

    return $counts;
}

/**
 * Whether a payslip that still counts took something from a loan after a given posting.
 *
 * @param int $loan_id
 * @param int $payslip_id Payslip of the given posting
 * @param int $evidence_id Loan evidence of the given posting
 * @return bool True also when it could not be read
 */
function payroll_reversal_loan_used_by_later_payslip($loan_id, $payslip_id, $evidence_id) {
    $result = db_query(
        "SELECT (SELECT COUNT(*) FROM ".TB_PREF."loan_repayments"
            ." WHERE loan_id = ".(int)$loan_id." AND payslip_id > ".(int)$payslip_id.")"
            ." + (SELECT COUNT(*) FROM ".TB_PREF."payroll_reversal_evidence e"
            ." JOIN ".TB_PREF."payslips p ON p.payslip_id = e.payslip_id"
            ." WHERE e.evidence_type = 'employee_loan' AND e.target_id = ".(int)$loan_id
            ." AND e.payslip_id <> ".(int)$payslip_id
            ." AND e.evidence_id > ".(int)$evidence_id." AND p.status <> 6) AS later",
        'could not check later payslips of a loan'
    );
    $row = $result ? db_fetch_assoc($result) : false;
    return !$row || (int)$row['later'] !== 0;
}

/**
 * Whether the open amount and status of a loan follow from its instalments.
 *
 * @param array $loan Locked loan state
 * @return bool
 */
function payroll_reversal_loan_matches_instalments($loan) {
    $rows = payroll_approval_binding_fetch_rows(
        "SELECT total_amount,paid_amount,status FROM ".TB_PREF."loan_repayments"
            ." WHERE loan_id = ".(int)$loan['loan_id']." ORDER BY repayment_id FOR UPDATE",
        'could not check the instalments of a loan'
    );
    if (!$rows)
        return false;
    $open = 0.0;
    foreach ($rows as $row) {
        $rest = (float)$row['total_amount'] - (float)$row['paid_amount'];
        if ($rest < -0.000001 || ((int)$row['status'] === 1) !== ($rest <= 0.000001))
            return false;
        $open += $rest;
    }
    return abs($open - (float)$loan['outstanding_amount']) <= 0.000001
        && (int)$loan['status'] === ($open <= 0.000001 ? 2 : 1);
}

/**
 * Whether an instalment differs from a known state only by a later payment by hand.
 *
 * Loan Repayment adds to the paid amount and keeps the payslip of the instalment.
 *
 * @param array $known Known state
 * @param array $current Locked current state
 * @return bool
 */
function payroll_reversal_repayment_paid_by_hand($known, $current) {
    $result = db_query(
        "SELECT total_amount FROM ".TB_PREF."loan_repayments WHERE repayment_id = ".(int)$known['repayment_id'],
        'could not read the instalment amount'
    );
    $row = $result ? db_fetch_assoc($result) : false;
    if (!$row || $current['loan_id'] !== $known['loan_id'] || $current['payslip_id'] !== $known['payslip_id'])
        return false;
    $rest = (float)$row['total_amount'] - (float)$current['paid_amount'];
    return (float)$current['paid_amount'] - (float)$known['paid_amount'] > 0.000001
        && $rest >= -0.000001
        && ($rest <= 0.000001 ? $current['status'] === 1 : in_array($current['status'], array(0, $known['status']), true));
}

/**
 * Check the loans of a posted payslip and find out what the payslip took from each instalment.
 *
 * Instalments and loans must be as the posting left them. The one exception is a later payment by hand on Loan
 * Repayment, because the rest of an instalment that did not fit into the pay is paid there. The state that the posting
 * left is then calculated from the approved loan deduction and must match its evidence. The payment by hand stays.
 *
 * @param array $groups Evidence by type
 * @param array $payslip
 * @return array ok, code, taken by instalment, and the locked states of the instalments and loans that were paid by hand
 */
function payroll_verify_posted_loan_states($groups, $payslip) {
    $result = array('ok' => false, 'code' => 'loan_repayment_post_state_drift', 'taken' => array(),
        'loans' => array(), 'by_hand' => array(), 'loans_by_hand' => array());
    $changed = array();
    $taken_total = 0.0;
    foreach (isset($groups['loan_repayment']) ? $groups['loan_repayment'] : array() as $row) {
        $id = (int)$row['target_id'];
        $before = payroll_reversal_decode_state($row['before_state']);
        $current = payroll_reversal_get_repayment_for_update($id);
        if (!$before || !$current)
            return $result;
        $state = payroll_reversal_project_repayment($current);
        $result['loans'][$id] = (int)$before['loan_id'];
        if (hash_equals((string)$row['after_state_hash'], payroll_reversal_state_hash($state))) {
            $result['taken'][$id] = (float)$state['paid_amount'] - (float)$before['paid_amount'];
            $taken_total += $result['taken'][$id];
        } else {
            $changed[$id] = array($row, $before, $state);
        }
    }
    // The pay runs out in one instalment only. All others were paid in full and nothing can be added to them.
    if (count($changed) > 1)
        return $result;
    foreach ($changed as $id => $entry) {
        list($row, $before, $state) = $entry;
        if (!isset($payslip['loan_deduction'], $payslip['to_date']))
            return $result;
        $taken = (float)$payslip['loan_deduction'] - $taken_total;
        $posted = array('paid_amount' => payroll_reversal_decimal((float)$before['paid_amount'] + $taken),
            'paid_date' => (string)$payslip['to_date'], 'payslip_id' => (int)$payslip['payslip_id'],
            'status' => 0) + $before;
        $posted = payroll_reversal_project_repayment($posted);
        if ($taken <= 0.000001
            || !hash_equals((string)$row['after_state_hash'], payroll_reversal_state_hash($posted))
            || !payroll_reversal_repayment_paid_by_hand($posted, $state))
            return $result;
        $result['taken'][$id] = $taken;
        $result['by_hand'][$id] = $state;
    }

    $result['code'] = 'employee_loan_post_state_drift';
    foreach (isset($groups['employee_loan']) ? $groups['employee_loan'] : array() as $row) {
        $loan_id = (int)$row['target_id'];
        $before = payroll_reversal_decode_state($row['before_state']);
        $current = payroll_reversal_get_employee_loan_for_update($loan_id);
        if (!$before || !$current)
            return $result;
        $state = payroll_reversal_project_employee_loan($current);
        if (hash_equals((string)$row['after_state_hash'], payroll_reversal_state_hash($state)))
            continue;
        $open = (float)$before['outstanding_amount'];
        foreach ($result['loans'] as $id => $loan)
            if ($loan === $loan_id)
                $open -= $result['taken'][$id];
        $open = max($open, 0.0);
        $posted = payroll_reversal_project_employee_loan(array('loan_id' => $loan_id,
            'outstanding_amount' => $open, 'status' => $open <= 0.000001 ? 2 : 1));
        if (!hash_equals((string)$row['after_state_hash'], payroll_reversal_state_hash($posted))
            || (float)$state['outstanding_amount'] >= (float)$posted['outstanding_amount']
            || payroll_reversal_loan_used_by_later_payslip($loan_id, $payslip['payslip_id'], $row['evidence_id'])
            || !payroll_reversal_loan_matches_instalments($state))
            return $result;
        $result['loans_by_hand'][$loan_id] = $state;
    }
    // A payment by hand always changes the loan as well.
    foreach ($result['by_hand'] as $id => $unused)
        if (empty($result['loans_by_hand'][$result['loans'][$id]]))
            return $result;

    $result['ok'] = true;
    $result['code'] = 'loan_states_verified';
    return $result;
}

/**
 * Verify the immutable posting snapshot against the current post-state.
 *
 * @param int $period_id
 * @param array $payslip
 * @param bool $lock
 * @param bool $allow_gl_reversal
 * @return array
 */
function payroll_verify_posting_reversal_snapshot(
    $period_id,
    $payslip,
    $lock=true,
    $allow_gl_reversal=false
) {
    $failed = array('ok' => false, 'code' => 'reversal_evidence_missing');
    if (!is_array($payslip)
        || empty($payslip['payslip_id'])
        || empty($payslip['trans_no'])
        || !payroll_reversal_evidence_table_ready()
    ) {
        return $failed;
    }

    $rows = get_payroll_reversal_evidence_rows(
        (int)$period_id,
        (int)$payslip['payslip_id'],
        '',
        $lock
    );
    if ($rows === false || empty($rows))
        return $failed;

    $groups = array();
    foreach ($rows as $row) {
        if ((int)$row['original_trans_no'] !== (int)$payslip['trans_no']) {
            $failed['code'] = 'reversal_evidence_identity_drift';
            return $failed;
        }
        $type = (string)$row['evidence_type'];
        if (!isset($groups[$type]))
            $groups[$type] = array();
        $groups[$type][] = $row;
    }
    if (empty($groups['posting']) || count($groups['posting']) !== 1) {
        $failed['code'] = 'posting_marker_missing';
        return $failed;
    }
    if (!$allow_gl_reversal && !empty($groups['gl_reversal'])) {
        $failed['code'] = 'unexpected_existing_reversal';
        return $failed;
    }

    $loan_states = payroll_verify_posted_loan_states($groups, $payslip);
    if (!$loan_states['ok']) {
        $failed['code'] = $loan_states['code'];
        return $failed;
    }
    if (!function_exists('hrm_lve_001_tables_ready') || !hrm_lve_001_tables_ready()) foreach (isset($groups['leave_balance']) ? $groups['leave_balance'] : array() as $row) {
        $before = payroll_reversal_decode_state($row['before_state']);
        if (!$before || !isset($before['fiscal_year'])) {
            $failed['code'] = 'leave_reversal_evidence_malformed';
            return $failed;
        }
        $current = payroll_reversal_get_leave_balance_for_update(
            $payslip['employee_id'],
            (int)$row['target_id'],
            (int)$before['fiscal_year']
        );
        if ($current === null) {
            $failed['code'] = 'leave_balance_post_state_read_failed';
            return $failed;
        }
        $state = payroll_reversal_project_leave_balance(
            $current,
            (int)$row['target_id'],
            (int)$before['fiscal_year']
        );
        if (!hash_equals((string)$row['after_state_hash'], payroll_reversal_state_hash($state))) {
            $failed['code'] = 'leave_balance_post_state_drift';
            return $failed;
        }
    }

    $counts = array(
        'loan_repayment_count' => isset($groups['loan_repayment'])
            ? count($groups['loan_repayment']) : 0,
        'employee_loan_count' => isset($groups['employee_loan'])
            ? count($groups['employee_loan']) : 0,
        'leave_balance_count' => isset($groups['leave_balance'])
            ? count($groups['leave_balance']) : 0,
    );
    $marker = array(
        'period_id' => (int)$period_id,
        'payslip_id' => (int)$payslip['payslip_id'],
        'original_trans_no' => (int)$payslip['trans_no'],
        'loan_repayment_count' => $counts['loan_repayment_count'],
        'employee_loan_count' => $counts['employee_loan_count'],
        'leave_balance_count' => $counts['leave_balance_count'],
    );
    if (!hash_equals(
        (string)$groups['posting'][0]['after_state_hash'],
        payroll_reversal_state_hash($marker)
    )) {
        $failed['code'] = 'posting_marker_count_drift';
        return $failed;
    }

    return array(
        'ok' => true,
        'code' => 'reversal_snapshot_verified',
        'groups' => $groups,
        'counts' => $counts,
        'loan_states' => $loan_states,
    );
}

/**
 * Restore loan and leave state after current-state evidence was verified.
 *
 * Of a loan that was also paid by hand since, only the part that the payslip took is given back.
 *
 * @param array $payslip
 * @param array $snapshot_verification
 * @return bool
 */
function payroll_restore_posting_reversal_snapshot($payslip, $snapshot_verification) {
    if (empty($snapshot_verification['ok']) || empty($snapshot_verification['groups']))
        return false;
    $groups = $snapshot_verification['groups'];
    $loan_states = $snapshot_verification['loan_states'];

    foreach (isset($groups['loan_repayment']) ? $groups['loan_repayment'] : array() as $row) {
        $before = payroll_reversal_decode_state($row['before_state']);
        if (!$before || (int)$before['repayment_id'] !== (int)$row['target_id'])
            return false;
        if (!empty($loan_states['by_hand'][(int)$row['target_id']])) {
            $current = $loan_states['by_hand'][(int)$row['target_id']];
            $before['paid_amount'] = payroll_reversal_decimal(
                (float)$current['paid_amount'] - $loan_states['taken'][(int)$row['target_id']]);
            $before['paid_date'] = $current['paid_date'];
        }
        $sql = "UPDATE ".TB_PREF."loan_repayments SET"
            ." paid_amount = ".db_escape($before['paid_amount'])
            .", paid_date = ".($before['paid_date'] === null ? 'NULL' : db_escape($before['paid_date']))
            .", payslip_id = ".($before['payslip_id'] === null ? 'NULL' : db_escape((int)$before['payslip_id']))
            .", status = ".db_escape((int)$before['status'])
            ." WHERE repayment_id = ".db_escape((int)$row['target_id']);
        if (!db_query($sql, 'could not restore loan repayment pre-state'))
            return false;
        $current = payroll_reversal_get_repayment_for_update((int)$row['target_id']);
        if (!$current
            || payroll_reversal_state_hash(payroll_reversal_project_repayment($current))
                !== payroll_reversal_state_hash($before)
        ) {
            return false;
        }
    }

    foreach (isset($groups['employee_loan']) ? $groups['employee_loan'] : array() as $row) {
        $before = payroll_reversal_decode_state($row['before_state']);
        if (!$before || (int)$before['loan_id'] !== (int)$row['target_id'])
            return false;
        if (!empty($loan_states['loans_by_hand'][(int)$row['target_id']])) {
            $open = (float)$loan_states['loans_by_hand'][(int)$row['target_id']]['outstanding_amount'];
            foreach ($loan_states['loans'] as $repayment_id => $loan_id)
                if ($loan_id === (int)$row['target_id'])
                    $open += $loan_states['taken'][$repayment_id];
            $before['outstanding_amount'] = payroll_reversal_decimal($open);
            $before['status'] = $open <= 0.000001 ? 2 : 1;
        }
        $sql = "UPDATE ".TB_PREF."employee_loans SET"
            ." outstanding_amount = ".db_escape($before['outstanding_amount'])
            .", status = ".db_escape((int)$before['status'])
            ." WHERE loan_id = ".db_escape((int)$row['target_id']);
        if (!db_query($sql, 'could not restore employee loan pre-state'))
            return false;
        $current = payroll_reversal_get_employee_loan_for_update((int)$row['target_id']);
        if (!$current
            || payroll_reversal_state_hash(payroll_reversal_project_employee_loan($current))
                !== payroll_reversal_state_hash($before)
        ) {
            return false;
        }
    }

    if (!function_exists('hrm_lve_001_tables_ready') || !hrm_lve_001_tables_ready()) foreach (isset($groups['leave_balance']) ? $groups['leave_balance'] : array() as $row) {
        $before = payroll_reversal_decode_state($row['before_state']);
        if (!$before
            || (int)$before['leave_id'] !== (int)$row['target_id']
            || !isset($before['exists'])
        ) {
            return false;
        }
        if (!empty($before['exists'])) {
            $sql = "UPDATE ".TB_PREF."leave_balances SET"
                ." entitled = ".db_escape($before['entitled'])
                .", carried_forward = ".db_escape($before['carried_forward'])
                .", taken = ".db_escape($before['taken'])
                .", pending = ".db_escape($before['pending'])
                .", adjusted = ".db_escape($before['adjusted'])
                ." WHERE balance_id = ".db_escape((int)$before['balance_id'])
                ." AND employee_id = ".db_escape((string)$payslip['employee_id'])
                ." AND leave_id = ".db_escape((int)$before['leave_id'])
                ." AND fiscal_year = ".db_escape((int)$before['fiscal_year']);
            if (!db_query($sql, 'could not restore leave balance pre-state'))
                return false;
        } else {
            $sql = "DELETE FROM ".TB_PREF."leave_balances"
                ." WHERE employee_id = ".db_escape((string)$payslip['employee_id'])
                ." AND leave_id = ".db_escape((int)$before['leave_id'])
                ." AND fiscal_year = ".db_escape((int)$before['fiscal_year']);
            if (!db_query($sql, 'could not remove posting-created leave balance'))
                return false;
        }
        $current = payroll_reversal_get_leave_balance_for_update(
            $payslip['employee_id'],
            (int)$before['leave_id'],
            (int)$before['fiscal_year']
        );
        if ($current === null)
            return false;
        $projected = payroll_reversal_project_leave_balance(
            $current,
            (int)$before['leave_id'],
            (int)$before['fiscal_year']
        );
        if (payroll_reversal_state_hash($projected) !== payroll_reversal_state_hash($before))
            return false;
    }

    return true;
}

/**
 * Fetch canonical GL line projections for one ST_PAYSLIP transaction.
 *
 * @param int $trans_no
 * @param bool $lock
 * @return array|false
 */
function payroll_reversal_gl_lines($trans_no, $lock=true) {
    $trans_no = (int)$trans_no;
    if ($trans_no <= 0)
        return false;

    $sql = get_payroll_reversal_gl_lines_sql($trans_no, $lock);
    if ($sql === false)
        return false;
    $rows = payroll_approval_binding_fetch_rows(
        $sql,
        'could not read payroll GL reversal evidence'
    );
    if ($rows === false)
        return false;

    $projected = array();
    foreach ($rows as $row) {
        $projected[] = array(
            'tran_date' => (string)$row['tran_date'],
            'account' => (string)$row['account'],
            'memo' => (string)$row['memo_'],
            'amount' => payroll_reversal_decimal($row['amount']),
            'dimension_id' => (int)$row['dimension_id'],
            'dimension2_id' => (int)$row['dimension2_id'],
            'person_type_id' => $row['person_type_id'] === null
                ? null : (int)$row['person_type_id'],
            'person_id_hex' => strtoupper((string)$row['person_id_hex']),
            'custom_data' => (string)$row['custom_data'],
        );
    }
    return $projected;
}

/**
 * Verify one reversing GL transaction is the exact opposite of the original.
 *
 * @param array $original
 * @param array $reversal
 * @return bool
 */
function payroll_reversal_gl_is_exact_opposite($original, $reversal) {
    if (!is_array($original)
        || !is_array($reversal)
        || count($original) < 2
        || count($original) !== count($reversal)
    ) {
        return false;
    }

    $original_balance = 0.0;
    $reversal_balance = 0.0;
    $expected = array();
    $actual = array();
    foreach ($original as $line) {
        $original_balance += (float)$line['amount'];
        $signature = payroll_reversal_encode_state(array(
            'account' => $line['account'],
            'memo' => $line['memo'],
            'amount' => payroll_reversal_decimal(-(float)$line['amount']),
            'dimension_id' => $line['dimension_id'],
            'dimension2_id' => $line['dimension2_id'],
            'person_type_id' => $line['person_type_id'],
            'person_id_hex' => $line['person_id_hex'],
            'custom_data' => $line['custom_data'],
        ));
        if ($signature === false)
            return false;
        $expected[$signature] = isset($expected[$signature]) ? $expected[$signature] + 1 : 1;
    }
    foreach ($reversal as $line) {
        $reversal_balance += (float)$line['amount'];
        $signature = payroll_reversal_encode_state(array(
            'account' => $line['account'],
            'memo' => $line['memo'],
            'amount' => payroll_reversal_decimal($line['amount']),
            'dimension_id' => $line['dimension_id'],
            'dimension2_id' => $line['dimension2_id'],
            'person_type_id' => $line['person_type_id'],
            'person_id_hex' => $line['person_id_hex'],
            'custom_data' => $line['custom_data'],
        ));
        if ($signature === false)
            return false;
        $actual[$signature] = isset($actual[$signature]) ? $actual[$signature] + 1 : 1;
    }
    ksort($expected, SORT_STRING);
    ksort($actual, SORT_STRING);

    return $expected === $actual
        && abs($original_balance) <= 0.000001
        && abs($reversal_balance) <= 0.000001;
}

/**
 * Create and evidence one exact opposite GL transaction.
 *
 * @param int $period_id
 * @param array $payslip
 * @param string $reason_code
 * @param string $reversal_date User date
 * @return array|false
 */
function payroll_create_linked_gl_reversal(
    $period_id,
    $payslip,
    $reason_code,
    $reversal_date
) {
    global $Refs, $path_to_root;

    $original_trans_no = (int)$payslip['trans_no'];
    $original = payroll_reversal_gl_lines($original_trans_no, true);
    if ($original === false || count($original) < 2)
        return false;
    $original_hash = payroll_reversal_state_hash(array('lines' => $original));
    if ($original_hash === false)
        return false;
    // B05: the exact inverse copies the original's historical coordinates (closed
    // or orphan included) without re-validating them, but must hold their masters
    // so a concurrent close or delete-side recheck serializes with it.
    if (!function_exists('pay_dimension_inverse_copy_lock'))
        require_once $path_to_root.'/hrm/includes/db/pay_tracking_reference_authority_db.inc';
    if (!pay_dimension_inverse_copy_lock($original))
        return false;

    $reversal_trans_no = payroll_get_next_payslip_trans_no();
    $reversal_sql_date = date2sql($reversal_date);
    $reference = _payroll_get_reference(ST_PAYSLIP, $reversal_date);
    if ($reversal_trans_no <= 0
        || $reference === ''
        || !isset($Refs)
        || !is_object($Refs)
        || !method_exists($Refs, 'save')
    ) {
        return false;
    }

    $sql = "INSERT INTO ".TB_PREF."gl_trans"
        ." (type,type_no,tran_date,account,memo_,amount,dimension_id,dimension2_id,"
        ."person_type_id,person_id,custom_data)"
        ." SELECT type,".db_escape($reversal_trans_no).",".db_escape($reversal_sql_date)
        .",account,memo_,-amount,dimension_id,dimension2_id,person_type_id,person_id,custom_data"
        ." FROM ".TB_PREF."gl_trans"
        ." WHERE type = ".db_escape(ST_PAYSLIP)
        ." AND type_no = ".db_escape($original_trans_no)
        ." AND ABS(amount) > 0.000001 ORDER BY counter";
    if (!db_query($sql, 'could not create exact payroll reversing GL')
        || db_num_affected_rows() !== count($original)
    ) {
        return false;
    }
    $Refs->save(ST_PAYSLIP, $reversal_trans_no, $reference);
    add_comments(
        ST_PAYSLIP,
        $reversal_trans_no,
        $reversal_date,
        sprintf(_('Linked payroll reversal of transaction %d (%s)'), $original_trans_no, $reason_code)
    );
    add_audit_trail(
        ST_PAYSLIP,
        $reversal_trans_no,
        $reversal_date,
        sprintf(_('Reversal of payroll transaction %d'), $original_trans_no)
    );

    $reversal = payroll_reversal_gl_lines($reversal_trans_no, true);
    if ($reversal === false || !payroll_reversal_gl_is_exact_opposite($original, $reversal))
        return false;

    $after = array(
        'original_trans_no' => $original_trans_no,
        'reversal_trans_no' => $reversal_trans_no,
        'effective_date' => $reversal_sql_date,
        'original_gl_hash' => $original_hash,
        'reversal_gl_hash' => payroll_reversal_state_hash(array('lines' => $reversal)),
    );
    if (!insert_payroll_reversal_evidence(array(
        'payroll_period_id' => (int)$period_id,
        'payslip_id' => (int)$payslip['payslip_id'],
        'original_trans_no' => $original_trans_no,
        'evidence_type' => 'gl_reversal',
        'target_id' => $original_trans_no,
        'linked_trans_no' => $reversal_trans_no,
        'before_state' => payroll_reversal_encode_state(array(
            'original_gl_hash' => $original_hash,
        )),
        'after_state_hash' => payroll_reversal_state_hash($after),
        'reason_code' => $reason_code,
        'actor_id' => payroll_side_effect_control_actor_id(),
        'effective_date' => $reversal_sql_date,
    ))) {
        return false;
    }

    return array(
        'reversal_trans_no' => $reversal_trans_no,
        'gl_line_count' => count($reversal),
    );
}

/**
 * Verify one stored GL reversal row and immutable original GL.
 *
 * @param array $evidence
 * @param bool $lock
 * @return bool
 */
function payroll_verify_linked_gl_reversal_evidence($evidence, $lock=true) {
    if (!is_array($evidence)
        || (string)$evidence['evidence_type'] !== 'gl_reversal'
        || empty($evidence['linked_trans_no'])
    ) {
        return false;
    }
    $before = payroll_reversal_decode_state($evidence['before_state']);
    // Older immutable GL-link rows were stored through the UI-text SQL encoder.
    // Decode that single legacy envelope only here; retain stored bytes and the
    // strict general state decoder. Exact original/after hashes below still bind
    // every admitted link, so this grants no new posting or inverse authority.
    if ($before === false && is_string($evidence['before_state']))
        $before = payroll_reversal_decode_state(html_entity_decode(
            $evidence['before_state'], ENT_QUOTES, 'UTF-8'
        ));
    if (!$before || empty($before['original_gl_hash']))
        return false;

    $original = payroll_reversal_gl_lines((int)$evidence['original_trans_no'], $lock);
    $reversal = payroll_reversal_gl_lines((int)$evidence['linked_trans_no'], $lock);
    if ($original === false
        || $reversal === false
        || !payroll_reversal_gl_is_exact_opposite($original, $reversal)
    ) {
        return false;
    }
    foreach ($reversal as $line) {
        if ((string)$line['tran_date'] !== (string)$evidence['effective_date'])
            return false;
    }
    $original_hash = payroll_reversal_state_hash(array('lines' => $original));
    if (!hash_equals((string)$before['original_gl_hash'], $original_hash))
        return false;

    $after = array(
        'original_trans_no' => (int)$evidence['original_trans_no'],
        'reversal_trans_no' => (int)$evidence['linked_trans_no'],
        'effective_date' => (string)$evidence['effective_date'],
        'original_gl_hash' => $original_hash,
        'reversal_gl_hash' => payroll_reversal_state_hash(array('lines' => $reversal)),
    );
    return hash_equals(
        (string)$evidence['after_state_hash'],
        payroll_reversal_state_hash($after)
    );
}

/**
 * Verify all loan/leave states have been restored to their recorded pre-state.
 *
 * A payment by hand on Loan Repayment, before or after the reversal, is not a difference.
 *
 * @param array $payslip
 * @param array $groups
 * @return bool
 */
function payroll_verify_restored_snapshot_states($payslip, $groups) {
    foreach (isset($groups['loan_repayment']) ? $groups['loan_repayment'] : array() as $row) {
        $before = payroll_reversal_decode_state($row['before_state']);
        $current = payroll_reversal_get_repayment_for_update((int)$row['target_id']);
        if (!$before || !$current)
            return false;
        $state = payroll_reversal_project_repayment($current);
        if (payroll_reversal_state_hash($before) !== payroll_reversal_state_hash($state)
            && !payroll_reversal_repayment_paid_by_hand($before, $state)
        ) {
            return false;
        }
    }
    foreach (isset($groups['employee_loan']) ? $groups['employee_loan'] : array() as $row) {
        $before = payroll_reversal_decode_state($row['before_state']);
        $current = payroll_reversal_get_employee_loan_for_update((int)$row['target_id']);
        if (!$before || !$current)
            return false;
        $state = payroll_reversal_project_employee_loan($current);
        if (payroll_reversal_state_hash($before) !== payroll_reversal_state_hash($state)
            && ((float)$state['outstanding_amount'] >= (float)$before['outstanding_amount']
                || payroll_reversal_loan_used_by_later_payslip($row['target_id'], $payslip['payslip_id'], $row['evidence_id'])
                || !payroll_reversal_loan_matches_instalments($state))
        ) {
            return false;
        }
    }
    if (!function_exists('hrm_lve_001_tables_ready') || !hrm_lve_001_tables_ready()) foreach (isset($groups['leave_balance']) ? $groups['leave_balance'] : array() as $row) {
        $before = payroll_reversal_decode_state($row['before_state']);
        if (!$before)
            return false;
        $current = payroll_reversal_get_leave_balance_for_update(
            $payslip['employee_id'],
            (int)$before['leave_id'],
            (int)$before['fiscal_year']
        );
        if ($current === null
            || payroll_reversal_state_hash($before)
            !== payroll_reversal_state_hash(payroll_reversal_project_leave_balance(
                $current,
                (int)$before['leave_id'],
                (int)$before['fiscal_year']
            ))
        ) {
            return false;
        }
    }
    return true;
}

/**
 * Persist a complete payroll-period result set for approval without effects.
 *
 * Every calculated document is validated before the transaction starts. The
 * transaction then locks the Draft period, persists every payslip/detail and
 * reserves its reference identity, reconciles totals, promotes the period to
 * Calculated, and appends minimized PAY-AUD evidence. No GL, comment, core
 * audit-trail, loan, or leave mutation is permitted in this command.
 *
 * @param int $period_id
 * @param array $payslip_documents
 * @return array
 */
function prepare_payroll_period_results_for_approval($period_id, $payslip_documents) {
    global $path_to_root;

    $result = array(
        'ok' => false,
        'code' => 'invalid_preparation_request',
        'message' => _('Payroll results could not be prepared for approval.'),
        'payslip_count' => 0,
    );
    $period_id = (int)$period_id;
    if ($period_id <= 0 || !is_array($payslip_documents) || empty($payslip_documents))
        return $result;
    if (function_exists('user_check_access') && !user_check_access('SA_PAYROLL')) {
        $result['code'] = 'unauthorized';
        $result['message'] = _('You do not have permission to prepare payroll results.');
        return $result;
    }
    if (payroll_calculation_read_only_active()) {
        $result['code'] = 'read_only_boundary_active';
        return $result;
    }
    $pay_core_010_error = null;
    if (function_exists('hrm_pay_core_010_legacy_writer_allowed')
        && !hrm_pay_core_010_legacy_writer_allowed($period_id, $pay_core_010_error)
    ) {
        $result['code'] = $pay_core_010_error ?: 'pay_core_010_legacy_writer_denied';
        $result['message'] = _('The legacy payroll result writer is not authoritative for this payroll group.');
        return $result;
    }

    // Validate the complete result set before any persistence begins.
    $expected_detail_count = 0;
    foreach ($payslip_documents as $payslip_doc) {
        if (!is_object($payslip_doc)
            || (int)$payslip_doc->payroll_period_id !== $period_id
            || empty($payslip_doc->employee_id)
        ) {
            $result['code'] = 'invalid_payslip_result';
            return $result;
        }
        $plan = payroll_build_legacy_posting_plan($payslip_doc);
        if (empty($plan['ok'])) {
            $result['code'] = isset($plan['reason']) ? $plan['reason'] : 'invalid_posting_plan';
            $result['message'] = isset($plan['message']) ? $plan['message'] : $result['message'];
            return $result;
        }
        $expected_detail_count += count($payslip_doc->lines);
    }

    include_once($path_to_root.'/includes/db/domain_audit_db.inc');
    begin_transaction();
    try {
        $period_before = get_payroll_period_for_update($period_id);
        if (!$period_before || (int)$period_before['status'] !== 0) {
            cancel_transaction();
            $result['code'] = 'period_not_draft';
            $result['message'] = _('Only a Draft payroll period can receive prepared results.');
            return $result;
        }

        $actor_id = function_exists('payroll_side_effect_control_actor_id')
            ? payroll_side_effect_control_actor_id() : 0;
        if ($actor_id <= 0
            || !isset($period_before['created_by'])
            || (int)$period_before['created_by'] !== $actor_id
        ) {
            cancel_transaction();
            $result['code'] = 'period_owner_mismatch';
            $result['message'] = _('The Draft payroll period is not owned by the current operator.');
            return $result;
        }

        $existing_sql = get_payroll_period_existing_payslip_ids_sql($period_id);
        if ($existing_sql === false) {
            cancel_transaction();
            $result['code'] = 'existing_result_check_failed';
            return $result;
        }
        $existing = payroll_approval_binding_fetch_rows(
            $existing_sql,
            'could not lock existing payroll-period results'
        );
        if ($existing === false) {
            cancel_transaction();
            $result['code'] = 'existing_result_check_failed';
            return $result;
        }
        if (!empty($existing)) {
            cancel_transaction();
            $result['code'] = 'period_results_already_exist';
            $result['message'] = _('The payroll period already contains persisted results.');
            return $result;
        }

        // Revalidate every calculated employee while this persistence transaction
        // holds the lifecycle serialization locks and before the first result write.
        foreach ($payslip_documents as $payslip_doc) {
            $readiness = payroll_suspension_revalidate_document_for_update($payslip_doc);
            if (!is_array($readiness) || empty($readiness['can_use_legacy_calculation'])) {
                cancel_transaction();
                $result['code'] = is_array($readiness) && isset($readiness['decision'])
                    ? (string)$readiness['decision'] : 'deny_invalid_or_ambiguous_service_state';
                $result['message'] = payroll_suspension_readiness_denial_message($readiness);
                return $result;
            }
        }

        $persisted = array();
        foreach ($payslip_documents as $payslip_doc) {
            $identity = payroll_persist_legacy_payslip_result($payslip_doc);
            if ($identity === false) {
                cancel_transaction();
                $result['code'] = 'payslip_persistence_failed';
                return $result;
            }
            $persisted[] = $identity;
        }

        if (!update_payroll_period_totals($period_id)
            || !update_payroll_period_status($period_id, 1, 0)
        ) {
            cancel_transaction();
            $result['code'] = 'period_reconciliation_failed';
            return $result;
        }

        $period_after = get_payroll_period_for_update($period_id);
        if (!$period_after
            || (int)$period_after['status'] !== 1
            || count($persisted) !== count($payslip_documents)
        ) {
            cancel_transaction();
            $result['code'] = 'prepared_state_verification_failed';
            return $result;
        }

        $prepared_binding = build_payroll_period_approval_binding(
            $period_after,
            true,
            '1.1.0'
        );
        if (empty($prepared_binding['ok'])
            || (int)$prepared_binding['payslip_count'] !== count($persisted)
            || (int)$prepared_binding['detail_count'] !== $expected_detail_count
        ) {
            cancel_transaction();
            $result['code'] = empty($prepared_binding['code'])
                ? 'prepared_result_set_mismatch' : $prepared_binding['code'];
            $result['message'] = _(
                'The persisted payroll result set could not be verified. '
                .'No partial payroll result was committed.'
            );
            return $result;
        }

        $audit_result = function_exists('append_domain_audit_event')
            ? append_domain_audit_event(array(
                'legal_entity_id' => 0,
                'entity_type' => 'payroll_period',
                'entity_key' => array('period_id' => $period_id),
                'action' => 'payroll_period.calculated',
                'reason_code' => 'prepared_result_persistence',
                'before' => array(
                    'period_id' => $period_id,
                    'status' => isset($period_before['status']) ? (int)$period_before['status'] : null,
                ),
                'after' => array(
                    'period_id' => $period_id,
                    'status' => (int)$period_after['status'],
                ),
                'restricted_diff' => array(
                    'changed_fields' => array(
                        'status', 'total_gross', 'total_deductions',
                        'total_net', 'total_employer_cost', 'payslip_results',
                    ),
                    'mutation_kind' => 'calculated',
                    'payslip_count' => count($persisted),
                    'financial_side_effects_created' => false,
                    'restricted_values_stored' => false,
                ),
            )) : false;
        if ($audit_result === false) {
            cancel_transaction();
            $result['code'] = 'audit_append_failed';
            $result['message'] = _('Payroll preparation audit could not be recorded. No results were committed.');
            return $result;
        }
        if (function_exists('hrm_pay_core_010_record_legacy_writer_usage')
            && !hrm_pay_core_010_record_legacy_writer_usage($period_id, 'legacy_prepare_results', $pay_core_010_usage_error)
        ) {
            cancel_transaction();
            $result['code'] = $pay_core_010_usage_error ?: 'pay_core_010_legacy_usage_evidence_failed';
            $result['message'] = _('Payroll preparation usage evidence could not be recorded. No results were committed.');
            return $result;
        }

        commit_transaction();
        return array(
            'ok' => true,
            'code' => 'prepared',
            'message' => _('Payroll results were prepared for approval.'),
            'payslip_count' => count($persisted),
        );
    } catch (Exception $e) {
        cancel_transaction();
        $result['code'] = 'preparation_exception';
        return $result;
    }
}

/**
 * Rehydrate one immutable prepared payslip result for legacy effect posting.
 *
 * @param array $row Locked payslip header row
 * @return payslip_doc|false
 */
function payroll_rehydrate_prepared_payslip($row) {
    if (!is_array($row)
        || empty($row['payslip_id'])
        || empty($row['employee_id'])
        || empty($row['trans_no'])
        || (int)$row['status'] !== 0
    ) {
        return false;
    }

    $doc = new payslip_doc();
    $doc->payslip_id = (int)$row['payslip_id'];
    $doc->payroll_period_id = isset($row['payroll_period_id']) ? (int)$row['payroll_period_id'] : 0;
    $doc->employee_id = $row['employee_id'];
    $doc->employee = _payroll_get_employee_full_row($row['employee_id'], array(
        'employee_id' => $row['employee_id'],
        'department_id' => isset($row['department_id']) ? $row['department_id'] : null,
        'position_id' => isset($row['position_id']) ? $row['position_id'] : null,
        'grade_id' => isset($row['grade_id']) ? $row['grade_id'] : null,
    ));
    $doc->from_date = isset($row['from_date']) ? sql2date($row['from_date']) : '';
    $doc->to_date = isset($row['to_date']) ? sql2date($row['to_date']) : '';
    $doc->tran_date = isset($row['tran_date']) ? sql2date($row['tran_date']) : '';
    $doc->reference = isset($row['reference']) ? $row['reference'] : '';
    $doc->gl_trans_no = (int)$row['trans_no'];
    $doc->comments = isset($row['notes']) ? $row['notes'] : '';

    foreach (array(
        'basic_salary', 'total_earnings', 'gross_salary', 'total_deductions',
        'net_salary', 'employer_contributions', 'total_cost', 'working_days',
        'worked_days', 'overtime_hours', 'leave_days', 'absent_days',
        'loan_deduction', 'exchange_rate', 'net_salary_home',
    ) as $field) {
        if (array_key_exists($field, $row))
            $doc->$field = (float)$row[$field];
    }
    if (isset($row['currency_code']))
        $doc->currency_code = $row['currency_code'];

    $details = get_payslip_details($doc->payslip_id);
    if (!$details)
        return false;
    while ($line = db_fetch_assoc($details)) {
        $doc->add_line(
            isset($line['element_id']) ? (int)$line['element_id'] : 0,
            isset($line['element_name']) ? $line['element_name'] : '',
            isset($line['element_category']) ? (int)$line['element_category'] : 0,
            !empty($line['is_deduction']),
            isset($line['amount_type']) ? (int)$line['amount_type'] : 0,
            isset($line['base_amount']) ? (float)$line['base_amount'] : 0,
            isset($line['rate']) ? (float)$line['rate'] : 0,
            isset($line['calculated_amount']) ? (float)$line['calculated_amount'] : 0,
            isset($line['final_amount']) ? (float)$line['final_amount'] : 0,
            isset($line['account_code']) ? $line['account_code'] : '',
            isset($line['formula_used']) ? $line['formula_used'] : null,
            !isset($line['is_taxable']) || !empty($line['is_taxable']),
            isset($line['display_order']) ? (int)$line['display_order'] : 0
        );
    }

    return !empty($doc->lines) && trim((string)$doc->reference) !== '' ? $doc : false;
}

/**
 * Verify durable evidence for a Posted payroll period without writing rows.
 *
 * @param array $period
 * @param array $draft_data Approved binding metadata
 * @param bool $lock
 * @return array
 */
function verify_posted_payroll_period_evidence($period, $draft_data, $lock=true) {
    $failed = array('ok' => false, 'code' => 'invalid_posted_period');
    if (!is_array($period)
        || empty($period['period_id'])
        || (int)$period['status'] !== 3
        || !is_array($draft_data)
        || payroll_period_approval_binding_draft_state($draft_data) !== 'well_formed'
        || !isset($draft_data['period_id'])
        || (int)$draft_data['period_id'] !== (int)$period['period_id']
    ) {
        return $failed;
    }

    $period_id = (int)$period['period_id'];
    $suffix = $lock ? ' FOR UPDATE' : '';
    $rows = payroll_approval_binding_fetch_rows(
        "SELECT payslip_id,payroll_period_id,trans_no,reference,status,payment_trans_no"
            ." FROM ".TB_PREF."payslips WHERE payroll_period_id = ".db_escape($period_id)
            ." ORDER BY payslip_id".$suffix,
        'could not verify posted payroll-period payslips'
    );
    if ($rows === false
        || count($rows) !== (int)$draft_data['approval_payslip_count']
        || empty($rows)
    ) {
        $failed['code'] = 'posted_payslip_count_mismatch';
        return $failed;
    }

    $trans_nos = array();
    $references = array();
    foreach ($rows as $row) {
        $trans_no = isset($row['trans_no']) ? (int)$row['trans_no'] : 0;
        if ((int)$row['payroll_period_id'] !== $period_id
            || (int)$row['status'] !== 2
            || !empty($row['payment_trans_no'])
            || $trans_no <= 0
            || trim((string)$row['reference']) === ''
            || isset($references[$trans_no])
        ) {
            $failed['code'] = 'invalid_posted_payslip_state';
            return $failed;
        }
        $trans_nos[] = $trans_no;
        $references[$trans_no] = (string)$row['reference'];
    }

    $trans_sql = implode(',', array_map('intval', $trans_nos));
    $ref_rows = payroll_approval_binding_fetch_rows(
        "SELECT type,id,reference FROM ".TB_PREF."refs"
            ." WHERE type = ".db_escape(ST_PAYSLIP)
            ." AND id IN (".$trans_sql.") ORDER BY id".$suffix,
        'could not verify posted payroll-period references'
    );
    if ($ref_rows === false || count($ref_rows) !== count($trans_nos)) {
        $failed['code'] = 'posted_reference_count_mismatch';
        return $failed;
    }
    $seen_refs = array();
    foreach ($ref_rows as $row) {
        $id = isset($row['id']) ? (int)$row['id'] : 0;
        if (!isset($references[$id])
            || isset($seen_refs[$id])
            || !hash_equals($references[$id], (string)$row['reference'])
        ) {
            $failed['code'] = 'posted_reference_drift';
            return $failed;
        }
        $seen_refs[$id] = true;
    }

    $void_rows = payroll_approval_binding_fetch_rows(
        "SELECT type,id FROM ".TB_PREF."voided"
            ." WHERE type = ".db_escape(ST_PAYSLIP)
            ." AND id IN (".$trans_sql.") ORDER BY id".$suffix,
        'could not verify posted payroll-period void evidence'
    );
    if ($void_rows === false || !empty($void_rows)) {
        $failed['code'] = 'posted_result_voided';
        return $failed;
    }

    $gl_rows = payroll_approval_binding_fetch_rows(
        "SELECT type_no,amount FROM ".TB_PREF."gl_trans"
            ." WHERE type = ".db_escape(ST_PAYSLIP)
            ." AND type_no IN (".$trans_sql.") ORDER BY type_no,counter".$suffix,
        'could not verify posted payroll-period GL evidence'
    );
    if ($gl_rows === false) {
        $failed['code'] = 'posted_gl_read_failed';
        return $failed;
    }
    $counts = array();
    $balances = array();
    foreach ($gl_rows as $row) {
        $trans_no = isset($row['type_no']) ? (int)$row['type_no'] : 0;
        if (!isset($references[$trans_no]) || !isset($row['amount']) || !is_numeric($row['amount'])) {
            $failed['code'] = 'invalid_posted_gl_state';
            return $failed;
        }
        if (abs((float)$row['amount']) <= 0.000001)
            continue;
        if (!isset($counts[$trans_no])) {
            $counts[$trans_no] = 0;
            $balances[$trans_no] = 0.0;
        }
        $counts[$trans_no]++;
        $balances[$trans_no] += (float)$row['amount'];
    }
    foreach ($trans_nos as $trans_no) {
        if (empty($counts[$trans_no])
            || $counts[$trans_no] < 2
            || abs($balances[$trans_no]) > 0.000001
        ) {
            $failed['code'] = 'unreconciled_posted_gl';
            return $failed;
        }
    }

    return array(
        'ok' => true,
        'code' => 'posted_evidence_verified',
        'payslip_count' => count($rows),
        'reference_count' => count($ref_rows),
        'gl_line_count' => array_sum($counts),
    );
}

/**
 * Post one approved payroll period exactly once.
 *
 * Contract 1.1.0 consumes prepared, side-effect-free results. Historical
 * contract 1.0.0 is compatibility-only: its already committed GL/balance
 * effects are never duplicated. A successful retry verifies durable evidence
 * and performs no write or audit append.
 *
 * @param int $period_id
 * @return array
 */
function post_approved_payroll_period($period_id) {
    global $path_to_root;

    $result = array(
        'ok' => false,
        'code' => 'invalid_post_request',
        'message' => _('The approved payroll period could not be posted.'),
    );
    $period_id = (int)$period_id;
    if ($period_id <= 0)
        return $result;
    if (function_exists('user_check_access') && !user_check_access('SA_PAYROLLPOST')) {
        $result['code'] = 'unauthorized';
        $result['message'] = _('You do not have permission to post approved payroll.');
        return $result;
    }
    if (payroll_calculation_read_only_active()) {
        $result['code'] = 'read_only_boundary_active';
        return $result;
    }
    if ((function_exists('hrm_has_hook') && hrm_has_hook('before_post_payslip'))
        || (function_exists('hrm_has_hook') && hrm_has_hook('after_post_payslip'))
    ) {
        $result['code'] = 'unreviewed_posting_hook';
        $result['message'] = _('Payroll posting is blocked until registered posting extensions are recertified.');
        return $result;
    }

    include_once($path_to_root.'/includes/db/domain_audit_db.inc');
    begin_transaction();
    try {
        $period = get_payroll_period_for_update($period_id);
        if (!$period) {
            cancel_transaction();
            $result['code'] = 'period_not_found';
            return $result;
        }

        $approved_draft = get_payroll_period_approval_draft($period_id, 1, true);
        if (!$approved_draft || empty($approved_draft['decoded_data'])) {
            cancel_transaction();
            $result['code'] = 'approved_binding_missing';
            return $result;
        }
        $draft_data = $approved_draft['decoded_data'];

        // Idempotent replay: verification only, no mutation and no new audit.
        if ((int)$period['status'] === 3) {
            $verification = verify_posted_payroll_period_evidence($period, $draft_data, true);
            if (empty($verification['ok'])) {
                cancel_transaction();
                $result['code'] = $verification['code'];
                return $result;
            }
            commit_transaction();
            return array(
                'ok' => true,
                'code' => 'already_posted_verified',
                'message' => _('The payroll period was already posted and its evidence was verified.'),
                'payslip_count' => $verification['payslip_count'],
            );
        }

        if ((int)$period['status'] !== 2) {
            cancel_transaction();
            $result['code'] = 'period_not_approved';
            $result['message'] = _('Only an Approved payroll period can be posted.');
            return $result;
        }

        $binding_version = isset($draft_data['approval_binding_version'])
            ? (string)$draft_data['approval_binding_version'] : '';
        if (!payroll_period_approval_binding_version_supported($binding_version)) {
            cancel_transaction();
            $result['code'] = 'unsupported_binding_version';
            return $result;
        }
        $binding_period = $period;
        $binding_period['status'] = 1;
        $binding = build_payroll_period_approval_binding(
            $binding_period,
            true,
            $binding_version
        );
        if (!payroll_period_approval_binding_matches_draft($draft_data, $binding)) {
            cancel_transaction();
            $result['code'] = isset($binding['code']) ? $binding['code'] : 'approval_binding_drift';
            $result['message'] = _('The approved payroll evidence has changed. Nothing was posted.');
            return $result;
        }

        // PAY-SEC-004 live assurance integration. Local-password and accepted
        // external-hook sessions preserve their existing posting behavior. A
        // federated OIDC session must consume one fresh action-bound level-two
        // assurance event inside this same posting transaction, after locked
        // approval revalidation and before any financial effect is written.
        $auth_method = isset($_SESSION['wa_current_user']) && is_object($_SESSION['wa_current_user'])
            && isset($_SESSION['wa_current_user']->auth_method)
            ? (string)$_SESSION['wa_current_user']->auth_method : '';
        if ($auth_method === 'federated_oidc') {
            include_once($path_to_root.'/includes/identity/federation_assurance_consumer.inc');
            $company = function_exists('user_company') ? (int)user_company() : -1;
            $assurance = $company >= 0 && function_exists('federation_consume_payroll_post_assurance')
                ? federation_consume_payroll_post_assurance($company, $period_id, (int)$approved_draft['id'], $binding)
                : false;
            if (!is_array($assurance)) {
                cancel_transaction();
                $result['code'] = 'federated_assurance_required';
                $result['message'] = _('Fresh federated reauthentication is required before this approved payroll period can be posted.');
                return $result;
            }
        } elseif (!in_array($auth_method, array('local_password', 'external_hook'), true)) {
            cancel_transaction();
            $result['code'] = 'authentication_context_invalid';
            $result['message'] = _('The authenticated session could not be validated for payroll posting.');
            return $result;
        }

        $payslip_rows = payroll_approval_binding_fetch_rows(
            "SELECT * FROM ".TB_PREF."payslips"
                ." WHERE payroll_period_id = ".db_escape($period_id)
                ." ORDER BY payslip_id FOR UPDATE",
            'could not lock approved payroll results for posting'
        );
        if ($payslip_rows === false
            || count($payslip_rows) !== (int)$draft_data['approval_payslip_count']
            || empty($payslip_rows)
        ) {
            cancel_transaction();
            $result['code'] = 'approved_result_count_mismatch';
            return $result;
        }

        $reversal_evidence_counts = array(
            'posting_marker_count' => 0,
            'loan_repayment_count' => 0,
            'employee_loan_count' => 0,
            'leave_balance_count' => 0,
        );
        foreach ($payslip_rows as $row) {
            if ((int)$row['status'] !== 0) {
                cancel_transaction();
                $result['code'] = 'prepared_payslip_status_drift';
                return $result;
            }

            if ($binding_version === '1.1.0') {
                $payslip_doc = payroll_rehydrate_prepared_payslip($row);
                if ($payslip_doc === false) {
                    cancel_transaction();
                    $result['code'] = 'prepared_payslip_rehydration_failed';
                    return $result;
                }
                $plan = payroll_build_legacy_posting_plan($payslip_doc);
                if (empty($plan['ok'])) {
                    cancel_transaction();
                    $result['code'] = isset($plan['reason']) ? $plan['reason'] : 'posting_plan_failed';
                    return $result;
                }
                $identity = array(
                    'payslip_id' => (int)$row['payslip_id'],
                    'trans_no' => (int)$row['trans_no'],
                    'tran_date' => sql2date($row['tran_date']),
                    'reference' => $row['reference'],
                );
                $balance_evidence = false;
                if (payroll_apply_legacy_gl_side_effects($payslip_doc, $plan, $identity)) {
                    $balance_evidence = payroll_apply_balance_effects_with_reversal_evidence(
                        $payslip_doc,
                        $period_id,
                        $identity
                    );
                }
                if ($balance_evidence === false) {
                    cancel_transaction();
                    $result['code'] = 'financial_effect_or_reversal_evidence_stage_failed';
                    return $result;
                }
                $reversal_evidence_counts['posting_marker_count']++;
                foreach (array('loan_repayment_count', 'employee_loan_count', 'leave_balance_count') as $count_key)
                    $reversal_evidence_counts[$count_key] += (int)$balance_evidence[$count_key];
            }

            if (!update_payslip_status_compare_and_set((int)$row['payslip_id'], 0, 2)) {
                cancel_transaction();
                $result['code'] = 'payslip_status_compare_and_set_failed';
                return $result;
            }
        }

        if (!update_payroll_period_status($period_id, 3, 2)) {
            cancel_transaction();
            $result['code'] = 'period_status_compare_and_set_failed';
            return $result;
        }
        $period_after = get_payroll_period_for_update($period_id);
        $verification = verify_posted_payroll_period_evidence($period_after, $draft_data, true);
        if (empty($verification['ok'])) {
            cancel_transaction();
            $result['code'] = $verification['code'];
            return $result;
        }
        if ($binding_version === '1.1.0') {
            foreach ($payslip_rows as $row) {
                $snapshot_verification = payroll_verify_posting_reversal_snapshot(
                    $period_id,
                    $row,
                    true,
                    false
                );
                if (empty($snapshot_verification['ok'])) {
                    cancel_transaction();
                    $result['code'] = $snapshot_verification['code'];
                    return $result;
                }
            }
        }

        $audit_result = function_exists('append_domain_audit_event')
            ? append_domain_audit_event(array(
                'legal_entity_id' => 0,
                'entity_type' => 'payroll_period',
                'entity_key' => array('period_id' => $period_id),
                'action' => 'payroll_period.posted',
                'reason_code' => 'approved_post_command',
                'legacy_source' => 'approval_drafts',
                'legacy_id' => isset($approved_draft['id']) ? (int)$approved_draft['id'] : null,
                'before' => array('period_id' => $period_id, 'status' => 2),
                'after' => array('period_id' => $period_id, 'status' => 3),
                'restricted_diff' => array(
                    'changed_fields' => array('status', 'payslip_status', 'financial_effects'),
                    'mutation_kind' => 'posted',
                    'approval_binding_contract' => $binding['contract'],
                    'approval_binding_version' => $binding['version'],
                    'approval_hash_verified' => true,
                    'payslip_count' => $verification['payslip_count'],
                    'reference_count' => $verification['reference_count'],
                    'gl_line_count' => $verification['gl_line_count'],
                    'financial_side_effects_created' => $binding_version === '1.1.0',
                    'linked_reversal_evidence_created' => $binding_version === '1.1.0',
                    'posting_marker_count' => $reversal_evidence_counts['posting_marker_count'],
                    'loan_repayment_evidence_count' => $reversal_evidence_counts['loan_repayment_count'],
                    'employee_loan_evidence_count' => $reversal_evidence_counts['employee_loan_count'],
                    'leave_balance_evidence_count' => $reversal_evidence_counts['leave_balance_count'],
                    'restricted_values_stored' => false,
                ),
            )) : false;
        if ($audit_result === false) {
            cancel_transaction();
            $result['code'] = 'audit_append_failed';
            return $result;
        }

        commit_transaction();
        return array(
            'ok' => true,
            'code' => 'posted',
            'message' => _('The approved payroll period was posted successfully.'),
            'payslip_count' => $verification['payslip_count'],
        );
    } catch (Exception $e) {
        cancel_transaction();
        $result['code'] = 'posting_exception';
        return $result;
    }
}


/**
 * Load and validate the immutable evidence envelope for a reversed payslip.
 *
 * @param int $period_id
 * @param array $payslip
 * @param bool $lock
 * @return array
 */
function payroll_load_reversed_snapshot_evidence($period_id, $payslip, $lock=true) {
    $failed = array('ok' => false, 'code' => 'reversal_evidence_missing');
    $rows = get_payroll_reversal_evidence_rows(
        (int)$period_id,
        (int)$payslip['payslip_id'],
        '',
        $lock
    );
    if ($rows === false || empty($rows))
        return $failed;

    $groups = array();
    foreach ($rows as $row) {
        if ((int)$row['original_trans_no'] !== (int)$payslip['trans_no']) {
            $failed['code'] = 'reversal_evidence_identity_drift';
            return $failed;
        }
        $type = (string)$row['evidence_type'];
        if (!isset($groups[$type]))
            $groups[$type] = array();
        $groups[$type][] = $row;
    }
    if (empty($groups['posting'])
        || count($groups['posting']) !== 1
        || empty($groups['gl_reversal'])
        || count($groups['gl_reversal']) !== 1
    ) {
        $failed['code'] = 'linked_reversal_envelope_incomplete';
        return $failed;
    }

    $counts = array(
        'loan_repayment_count' => isset($groups['loan_repayment'])
            ? count($groups['loan_repayment']) : 0,
        'employee_loan_count' => isset($groups['employee_loan'])
            ? count($groups['employee_loan']) : 0,
        'leave_balance_count' => isset($groups['leave_balance'])
            ? count($groups['leave_balance']) : 0,
    );
    $marker = array(
        'period_id' => (int)$period_id,
        'payslip_id' => (int)$payslip['payslip_id'],
        'original_trans_no' => (int)$payslip['trans_no'],
        'loan_repayment_count' => $counts['loan_repayment_count'],
        'employee_loan_count' => $counts['employee_loan_count'],
        'leave_balance_count' => $counts['leave_balance_count'],
    );
    if (!hash_equals(
        (string)$groups['posting'][0]['after_state_hash'],
        payroll_reversal_state_hash($marker)
    )) {
        $failed['code'] = 'posting_marker_count_drift';
        return $failed;
    }

    return array(
        'ok' => true,
        'code' => 'reversed_snapshot_loaded',
        'groups' => $groups,
        'counts' => $counts,
    );
}

/**
 * Verify durable evidence for a linked reversed payroll period without writes.
 *
 * @param array $period
 * @param array $draft_data
 * @param bool $lock
 * @return array
 */
function verify_reversed_payroll_period_evidence($period, $draft_data, $lock=true) {
    $failed = array('ok' => false, 'code' => 'invalid_reversed_period');
    if (!is_array($period)
        || empty($period['period_id'])
        || (int)$period['status'] !== 6
        || !is_array($draft_data)
        || payroll_period_approval_binding_draft_state($draft_data) !== 'well_formed'
        || (int)$draft_data['period_id'] !== (int)$period['period_id']
        || !payroll_reversal_evidence_table_ready()
    ) {
        return $failed;
    }

    $period_id = (int)$period['period_id'];
    $suffix = $lock ? ' FOR UPDATE' : '';
    $payslips = payroll_approval_binding_fetch_rows(
        "SELECT payslip_id,payroll_period_id,trans_no,reference,employee_id,status,payment_trans_no"
            ." FROM ".TB_PREF."payslips"
            ." WHERE payroll_period_id = ".db_escape($period_id)
            ." ORDER BY payslip_id".$suffix,
        'could not verify reversed payroll-period payslips'
    );
    if ($payslips === false
        || empty($payslips)
        || count($payslips) !== (int)$draft_data['approval_payslip_count']
    ) {
        $failed['code'] = 'reversed_payslip_count_mismatch';
        return $failed;
    }

    $reversal_count = 0;
    $gl_line_count = 0;
    $balance_evidence_count = 0;
    foreach ($payslips as $payslip) {
        if ((int)$payslip['payroll_period_id'] !== $period_id
            || (int)$payslip['status'] !== 6
            || !empty($payslip['payment_trans_no'])
            || (int)$payslip['trans_no'] <= 0
            || trim((string)$payslip['reference']) === ''
        ) {
            $failed['code'] = 'invalid_reversed_payslip_state';
            return $failed;
        }

        $ref_sql = "SELECT reference FROM ".TB_PREF."refs"
            ." WHERE type = ".db_escape(ST_PAYSLIP)
            ." AND id = ".db_escape((int)$payslip['trans_no']).$suffix;
        $ref_result = db_query($ref_sql, 'could not verify original payroll reference after reversal');
        $ref_row = $ref_result ? db_fetch_assoc($ref_result) : false;
        if (!$ref_row || !hash_equals((string)$payslip['reference'], (string)$ref_row['reference'])) {
            $failed['code'] = 'original_reference_drift_after_reversal';
            return $failed;
        }

        $snapshot = payroll_load_reversed_snapshot_evidence($period_id, $payslip, $lock);
        if (empty($snapshot['ok']))
            return $snapshot;
        if (!payroll_verify_restored_snapshot_states($payslip, $snapshot['groups'])) {
            $failed['code'] = 'restored_balance_state_drift';
            return $failed;
        }
        $gl_evidence = $snapshot['groups']['gl_reversal'][0];
        if (!payroll_verify_linked_gl_reversal_evidence($gl_evidence, $lock)) {
            $failed['code'] = 'linked_reversing_gl_drift';
            return $failed;
        }

        $reverse_ref_sql = "SELECT reference FROM ".TB_PREF."refs"
            ." WHERE type = ".db_escape(ST_PAYSLIP)
            ." AND id = ".db_escape((int)$gl_evidence['linked_trans_no']).$suffix;
        $reverse_ref_result = db_query(
            $reverse_ref_sql,
            'could not verify linked payroll reversal reference'
        );
        $reverse_ref = $reverse_ref_result ? db_fetch_assoc($reverse_ref_result) : false;
        if (!$reverse_ref || trim((string)$reverse_ref['reference']) === '') {
            $failed['code'] = 'linked_reversal_reference_missing';
            return $failed;
        }

        $reversal_lines = payroll_reversal_gl_lines(
            (int)$gl_evidence['linked_trans_no'],
            $lock
        );
        if ($reversal_lines === false) {
            $failed['code'] = 'linked_reversal_gl_read_failed';
            return $failed;
        }
        $reversal_count++;
        $gl_line_count += count($reversal_lines);
        $balance_evidence_count += (int)$snapshot['counts']['loan_repayment_count']
            + (int)$snapshot['counts']['employee_loan_count']
            + (int)$snapshot['counts']['leave_balance_count'];
    }

    return array(
        'ok' => true,
        'code' => 'reversed_evidence_verified',
        'payslip_count' => count($payslips),
        'reversal_count' => $reversal_count,
        'reversal_gl_line_count' => $gl_line_count,
        'balance_evidence_count' => $balance_evidence_count,
    );
}

/**
 * Reverse one Posted payroll period exactly once through linked evidence.
 *
 * Original GL, references, comments, audit trail, payslips, details, approval,
 * and domain-audit evidence remain immutable. The command appends exact
 * opposite GL transactions, restores only snapshot-proven loan/leave state,
 * and terminates the linked payroll rows in status 6. Paid/Closed payroll and
 * historical Posted payroll without 1.0.43 posting snapshots fail closed.
 *
 * @param int $period_id
 * @param string $reason_code
 * @param bool $verify_only Never create a reversal from the Verify action.
 * @return array
 */
function reverse_posted_payroll_period($period_id, $reason_code, $verify_only=false) {
    global $path_to_root;

    $result = array(
        'ok' => false,
        'code' => 'invalid_reversal_request',
        'message' => _('The posted payroll period could not be reversed.'),
    );
    $period_id = (int)$period_id;
    $reason_code = strtoupper(trim((string)$reason_code));
    if ($period_id <= 0 || !payroll_linked_reversal_reason_valid($reason_code)) {
        $result['code'] = 'invalid_reason_code';
        $result['message'] = _('Select a valid controlled reversal reason.');
        return $result;
    }
    if (!function_exists('user_check_access') || !user_check_access('SA_PAYROLLREVERSE')) {
        $result['code'] = 'unauthorized';
        $result['message'] = _('You do not have permission to reverse posted payroll.');
        return $result;
    }
    if (payroll_calculation_read_only_active()) {
        $result['code'] = 'read_only_boundary_active';
        return $result;
    }
    if (!payroll_reversal_evidence_table_ready()) {
        $result['code'] = 'reversal_evidence_repository_missing';
        return $result;
    }

    $reversal_date = Today();
    if (!$verify_only && !is_date_in_fiscalyear($reversal_date)) {
        $result['code'] = 'reversal_date_closed_or_outside_fiscal_year';
        $result['message'] = _('Payroll reversal requires an open date in the active fiscal year.');
        return $result;
    }

    include_once($path_to_root.'/includes/db/domain_audit_db.inc');
    begin_transaction();
    try {
        $period = get_payroll_period_for_update($period_id);
        if (!$period) {
            cancel_transaction();
            $result['code'] = 'period_not_found';
            return $result;
        }
        $approved_draft = get_payroll_period_approval_draft($period_id, 1, true);
        if (!$approved_draft || empty($approved_draft['decoded_data'])) {
            cancel_transaction();
            $result['code'] = 'approved_binding_missing';
            return $result;
        }
        $draft_data = $approved_draft['decoded_data'];

        if ((int)$period['status'] === 6) {
            $verification = verify_reversed_payroll_period_evidence(
                $period,
                $draft_data,
                true
            );
            if (empty($verification['ok'])) {
                cancel_transaction();
                $result['code'] = $verification['code'];
                return $result;
            }
            commit_transaction();
            return array(
                'ok' => true,
                'code' => 'already_reversed_verified',
                'message' => _('The payroll period was already reversed and its linked evidence was verified.'),
                'payslip_count' => $verification['payslip_count'],
            );
        }
        if ($verify_only || (int)$period['status'] !== 3) {
            cancel_transaction();
            $result['code'] = 'period_not_posted';
            $result['message'] = _('Only a Posted and unpaid payroll period can be reversed.');
            return $result;
        }

        $posted_verification = verify_posted_payroll_period_evidence(
            $period,
            $draft_data,
            true
        );
        if (empty($posted_verification['ok'])) {
            cancel_transaction();
            $result['code'] = $posted_verification['code'];
            return $result;
        }

        $payslips = payroll_approval_binding_fetch_rows(
            "SELECT * FROM ".TB_PREF."payslips"
                ." WHERE payroll_period_id = ".db_escape($period_id)
                ." ORDER BY payslip_id FOR UPDATE",
            'could not lock posted payroll results for linked reversal'
        );
        if ($payslips === false
            || empty($payslips)
            || count($payslips) !== (int)$draft_data['approval_payslip_count']
        ) {
            cancel_transaction();
            $result['code'] = 'posted_result_count_mismatch';
            return $result;
        }

        $snapshots = array();
        foreach ($payslips as $payslip) {
            if ((int)$payslip['status'] !== 2 || !empty($payslip['payment_trans_no'])) {
                cancel_transaction();
                $result['code'] = 'posted_payslip_not_reversible';
                return $result;
            }
            $snapshot = payroll_verify_posting_reversal_snapshot(
                $period_id,
                $payslip,
                true,
                false
            );
            if (empty($snapshot['ok'])) {
                cancel_transaction();
                $result['code'] = $snapshot['code'];
                return $result;
            }
            $snapshots[(int)$payslip['payslip_id']] = $snapshot;
        }

        $allocation_lock_sql = "SELECT name FROM ".TB_PREF."sys_prefs"
            ." WHERE name = 'coy_name' FOR UPDATE";
        if (!db_query($allocation_lock_sql, 'could not lock payroll reversal transaction allocation')) {
            cancel_transaction();
            $result['code'] = 'reversal_allocation_lock_failed';
            return $result;
        }

        $reversal_gl_line_count = 0;
        $restored_balance_evidence_count = 0;
        foreach ($payslips as $payslip) {
            $payslip_id = (int)$payslip['payslip_id'];
            $gl_result = payroll_create_linked_gl_reversal(
                $period_id,
                $payslip,
                $reason_code,
                $reversal_date
            );
            if ($gl_result === false
                || !payroll_restore_posting_reversal_snapshot(
                    $payslip,
                    $snapshots[$payslip_id]
                )
                || !update_payslip_status_for_linked_reversal($payslip_id)
            ) {
                cancel_transaction();
                $result['code'] = 'linked_reversal_stage_failed';
                return $result;
            }
            $reversal_gl_line_count += (int)$gl_result['gl_line_count'];
            $counts = $snapshots[$payslip_id]['counts'];
            $restored_balance_evidence_count += (int)$counts['loan_repayment_count']
                + (int)$counts['employee_loan_count']
                + (int)$counts['leave_balance_count'];
        }

        if (!update_payroll_period_status_for_linked_reversal($period_id)) {
            cancel_transaction();
            $result['code'] = 'period_reversal_compare_and_set_failed';
            return $result;
        }
        $period_after = get_payroll_period_for_update($period_id);
        $verification = verify_reversed_payroll_period_evidence(
            $period_after,
            $draft_data,
            true
        );
        if (empty($verification['ok'])) {
            cancel_transaction();
            $result['code'] = $verification['code'];
            return $result;
        }

        $audit_result = function_exists('append_domain_audit_event')
            ? append_domain_audit_event(array(
                'legal_entity_id' => 0,
                'entity_type' => 'payroll_period',
                'entity_key' => array('period_id' => $period_id),
                'action' => 'payroll_period.reversed',
                // Audit tokens are lowercase. Reversal evidence retains the controlled uppercase code.
                'reason_code' => strtolower($reason_code),
                'legacy_source' => 'approval_drafts',
                'legacy_id' => isset($approved_draft['id'])
                    ? (int)$approved_draft['id'] : null,
                'before' => array('period_id' => $period_id, 'status' => 3),
                'after' => array('period_id' => $period_id, 'status' => 6),
                'restricted_diff' => array(
                    'changed_fields' => array(
                        'status',
                        'payslip_status',
                        'linked_reversing_gl',
                        'loan_leave_restoration',
                    ),
                    'mutation_kind' => 'linked_financial_reversal',
                    'approval_binding_version' => (string)$draft_data['approval_binding_version'],
                    'posted_evidence_verified' => true,
                    'payslip_count' => $verification['payslip_count'],
                    'reversal_transaction_count' => $verification['reversal_count'],
                    'reversal_gl_line_count' => $reversal_gl_line_count,
                    'restored_balance_evidence_count' => $restored_balance_evidence_count,
                    'historical_rows_rewritten' => false,
                    'restricted_values_stored' => false,
                ),
            )) : false;
        if ($audit_result === false) {
            cancel_transaction();
            $result['code'] = 'audit_append_failed';
            return $result;
        }

        commit_transaction();
        return array(
            'ok' => true,
            'code' => 'reversed',
            'message' => _('The Posted payroll period was reversed through linked financial evidence.'),
            'payslip_count' => $verification['payslip_count'],
        );
    } catch (Throwable $e) {
        cancel_transaction();
        $result['code'] = 'reversal_exception';
        return $result;
    }
}

/**
 * Reasons for cancelling an approved payroll that was never posted.
 *
 * @return array Reason code => text
 */
function payroll_cancellation_reason_codes() {
    return array(
        'CALCULATION_ERROR' => _('Wrong amounts or employee data'),
        'CONFIGURATION_ERROR' => _('Configuration error'),
        'APPROVAL_ERROR' => _('Approval error'),
        'DUPLICATE_RUN' => _('Duplicate payroll run'),
        'OTHER_CONTROLLED' => _('Other controlled reason'),
    );
}

/**
 * Cancel one Approved payroll period that was never posted, with its payslips.
 *
 * Nothing was booked, so no ledger entry, loan or leave balance changes. Payslips keep their figures and reserved
 * numbers and only become void, so the same employees and dates can be calculated again under another period name. The
 * approval stays in the history. A period with any ledger entry, payment or posting evidence is refused.
 *
 * @param int $period_id
 * @param string $reason_code One code of payroll_cancellation_reason_codes()
 * @return array Result with ok, code and message
 */
function cancel_approved_payroll_period($period_id, $reason_code) {
    global $path_to_root;

    $result = array(
        'ok' => false,
        'code' => 'invalid_cancellation_request',
        'message' => _('The approved payroll period could not be cancelled. Nothing was changed.'),
    );
    $period_id = (int)$period_id;
    $reason_code = strtoupper(trim((string)$reason_code));
    $reasons = payroll_cancellation_reason_codes();
    if ($period_id <= 0)
        return $result;
    if (!isset($reasons[$reason_code])) {
        $result['code'] = 'invalid_reason_code';
        $result['message'] = _('Select a reason before you cancel the payroll period.');
        return $result;
    }
    if (!function_exists('user_check_access') || !user_check_access('SA_PAYROLLREVERSE')) {
        $result['code'] = 'unauthorized';
        $result['message'] = _('You do not have permission to cancel approved payroll.');
        return $result;
    }
    if (payroll_calculation_read_only_active()) {
        $result['code'] = 'read_only_boundary_active';
        return $result;
    }

    if (!function_exists('append_domain_audit_event'))
        include_once($path_to_root.'/includes/db/domain_audit_db.inc');
    begin_transaction();
    try {
        // Posting locks the same row first, so only one of the two can act on an Approved period.
        $period = get_payroll_period_for_update($period_id);
        if (!$period || (int)$period['status'] !== 2) {
            cancel_transaction();
            $result['code'] = $period ? 'period_not_approved' : 'period_not_found';
            $result['message'] = $period && (int)$period['status'] === 3
                ? _('This payroll period is already posted. Use Reverse instead.')
                : _('Only an Approved payroll period that was not posted can be cancelled.');
            return $result;
        }

        // Results of the new payroll core have their own journals and payments, which this command does not see.
        $draft = get_payroll_period_approval_draft($period_id, 1, true);
        $draft_data = $draft && !empty($draft['decoded_data']) ? $draft['decoded_data'] : array();
        if (isset($draft_data['pay_core_010_approval_intent_id']) || isset($draft_data['pay_glb_001_native_approval_schema'])
            || isset($draft_data['pay_core_010_projection_contract_version'])
        ) {
            cancel_transaction();
            $result['code'] = 'separate_payroll_core';
            $result['message'] = _('This payroll period belongs to the new payroll core and cannot be cancelled here.');
            return $result;
        }

        $payslips = payroll_approval_binding_fetch_rows(
            "SELECT * FROM ".TB_PREF."payslips"
                ." WHERE payroll_period_id = ".db_escape($period_id)
                ." ORDER BY payslip_id FOR UPDATE",
            'could not lock approved payroll results for cancellation'
        );
        $posting_evidence = get_payroll_reversal_evidence_rows($period_id, 0, '', true);
        $denial = '';
        if ($payslips === false || $posting_evidence === false)
            $denial = 'evidence_unavailable';
        elseif (empty($payslips))
            $denial = 'payslips_missing';
        elseif (!empty($period['gl_trans_no']) || !empty($posting_evidence))
            $denial = 'posting_evidence_exists';
        $denied_payslip = 0;
        if ($denial === '') {
            foreach ($payslips as $payslip) {
                $effects = payroll_payslip_financial_side_effects($payslip, true);
                // A reserved number alone is no booking. Every other trace of posting or payment refuses.
                if ((int)$payslip['status'] !== 0
                    || (!$effects['safe'] && ($effects['code'] !== 'linked_payroll_gl_side_effect'
                        || $effects['evidence'] !== array('payroll_gl_link')))
                ) {
                    $denial = $effects['safe'] ? 'payslip_status_changed' : $effects['code'];
                    $denied_payslip = (int)$payslip['payslip_id'];
                    break;
                }
            }
        }
        if ($denial !== '') {
            payroll_side_effect_control_log_denial('payroll_period_cancel', $denial, $period_id, $denied_payslip, 'payroll_reversal');
            cancel_transaction();
            $result['code'] = $denial;
            $result['message'] = _('This payroll period has ledger entries, payments or payslips that are already processed, '
                .'or they could not be checked. It was not cancelled.');
            return $result;
        }

        foreach ($payslips as $payslip) {
            if (!update_payslip_status_compare_and_set((int)$payslip['payslip_id'], 0, 6)) {
                cancel_transaction();
                $result['code'] = 'payslip_status_compare_and_set_failed';
                return $result;
            }
        }
        if (!update_payroll_period_status_for_cancellation($period_id)) {
            cancel_transaction();
            $result['code'] = 'period_status_compare_and_set_failed';
            return $result;
        }

        $audit_result = function_exists('append_domain_audit_event')
            ? append_domain_audit_event(array(
                'legal_entity_id' => 0,
                'entity_type' => 'payroll_period',
                'entity_key' => array('period_id' => $period_id),
                'action' => 'payroll_period.approved_cancelled',
                'reason_code' => strtolower($reason_code),
                'legacy_source' => 'payroll_periods',
                'legacy_id' => $period_id,
                'before' => array('period_id' => $period_id, 'status' => 2),
                'after' => array('period_id' => $period_id, 'status' => 6),
                'restricted_diff' => array(
                    'changed_fields' => array('status', 'payslip_status'),
                    'mutation_kind' => 'approved_cancelled',
                    'approval_draft_id' => $draft ? (int)$draft['id'] : 0,
                    'payslip_count' => count($payslips),
                    'financial_side_effects_present' => false,
                    'restricted_values_stored' => false,
                ),
            )) : false;
        if ($audit_result === false) {
            cancel_transaction();
            $result['code'] = 'audit_append_failed';
            return $result;
        }

        commit_transaction();
        return array(
            'ok' => true,
            'code' => 'cancelled',
            'message' => _('The approved payroll period was cancelled. Nothing was booked. '
                .'To calculate it again, use Payroll Processing with another period name.'),
            'payslip_count' => count($payslips),
        );
    } catch (Throwable $e) {
        cancel_transaction();
        error_log('PAY-CORE-011: payroll-period cancellation failed: '.$e->getMessage());
        $result['code'] = 'cancellation_exception';
        return $result;
    }
}

/**
 * Post a calculated payslip through the separated legacy posting stages.
 *
 * The public adapter remains backward compatible and atomic. It intentionally
 * still executes result persistence, reference reservation, GL, loan, and
 * leave stages in one transaction for manual payslips outside payroll-period
 * approval sets. Batch payroll uses the separate approved post command.
 *
 * @param payslip_doc $payslip_doc
 * @return int|false GL transaction number on success, false on failure
 */
function post_payslip_to_gl(&$payslip_doc) {
    if (!is_object($payslip_doc) || empty($payslip_doc->employee_id))
        return false;

    if (payroll_calculation_read_only_active()) {
        if (function_exists('display_error'))
            display_error(_('Payroll posting is not permitted inside the read-only calculation boundary.'));
        return false;
    }

    begin_transaction();
    try {
        $pay_core_010_usage_error = null;
        if (function_exists('hrm_pay_core_010_record_legacy_writer_usage')
            && !hrm_pay_core_010_record_legacy_writer_usage(
                (int)$payslip_doc->payroll_period_id,
                'manual_post_payslip',
                $pay_core_010_usage_error
            )
        ) {
            if (function_exists('display_error'))
                display_error(_('The legacy payslip writer is not authoritative for this payroll group.'));
            cancel_transaction();
            return false;
        }

        $readiness = payroll_suspension_revalidate_document_for_update($payslip_doc);
        if (!is_array($readiness) || empty($readiness['can_use_legacy_calculation'])) {
            if (function_exists('display_error'))
                display_error(payroll_suspension_readiness_denial_message($readiness));
            cancel_transaction();
            return false;
        }

        if (function_exists('hrm_has_hook') && hrm_has_hook('before_post_payslip'))
            hrm_fire_hook('before_post_payslip', $payslip_doc);

        $plan = payroll_build_legacy_posting_plan($payslip_doc);
        if (empty($plan['ok'])) {
            if (function_exists('display_error'))
                display_error($plan['message']);
            cancel_transaction();
            return false;
        }

        $result_context = payroll_persist_legacy_payslip_result($payslip_doc);
        if ($result_context === false) {
            cancel_transaction();
            return false;
        }

        if (!payroll_apply_legacy_gl_side_effects(
            $payslip_doc,
            $plan,
            $result_context
        )) {
            cancel_transaction();
            return false;
        }

        if (!payroll_apply_legacy_balance_side_effects($payslip_doc)) {
            cancel_transaction();
            return false;
        }

        if (function_exists('hrm_has_hook') && hrm_has_hook('after_post_payslip'))
            hrm_fire_hook(
                'after_post_payslip',
                $payslip_doc->payslip_id,
                $result_context['trans_no']
            );

        commit_transaction();
        return (int)$result_context['trans_no'];
    } catch (Exception $e) {
        cancel_transaction();
        throw $e;
    }
}

/**
 * Synchronize leave balances from approved and pending leave requests.
 *
 * Called during payroll posting to keep leave balances aligned with latest requests.
 *
 * @param string $employee_id
 * @param string $from_date User date format
 * @param string $to_date User date format
 * @return void
 */
function payroll_sync_leave_balances_for_period($employee_id, $from_date, $to_date) {
    if (!db_table_exists('leave_balances')) return;
    $to_sql = date2sql($to_date);
    $fiscal_year = get_leave_balance_fiscal_year_for_date($to_sql);
    if (function_exists('hrm_lve_001_tables_ready') && hrm_lve_001_tables_ready()) {
        $lve_error = null;
        $scope = hrm_lve_001_resolve_employee_scope($employee_id, $to_sql, false, $lve_error);
        if ($scope === false) { error_log('HRM-LVE-001 payroll projection scope failed: '.$lve_error); return; }
        $q = db_query('SELECT DISTINCT leave_id FROM '.TB_PREF.'hrm_leave_entitlements WHERE worker_id='.(int)$scope['worker_id'].' AND cycle_start<='.db_escape($to_sql).' AND cycle_end>='.db_escape($to_sql));
        while ($q && $row = db_fetch_assoc($q)) {
            if (!hrm_lve_001_sync_legacy_projection($employee_id, (int)$row['leave_id'], $fiscal_year, $to_sql, $lve_error)) error_log('HRM-LVE-001 payroll leave projection failed: '.$lve_error);
        }
        return;
    }
    if (!db_table_exists('leave_requests')) return;
    list($year_start, $year_end) = _payroll_get_year_bounds($fiscal_year);
    $approved = array(); $pending = array();
    $approved_res = db_query("SELECT leave_id, SUM(days) total_days FROM ".TB_PREF."leave_requests WHERE employee_id = ".db_escape($employee_id)." AND status = 1 AND from_date >= ".db_escape($year_start)." AND from_date <= ".db_escape($year_end)." GROUP BY leave_id", 'Could not summarize approved leave requests');
    while ($row = db_fetch_assoc($approved_res)) $approved[(int)$row['leave_id']] = (float)$row['total_days'];
    $pending_res = db_query("SELECT leave_id, SUM(days) total_days FROM ".TB_PREF."leave_requests WHERE employee_id = ".db_escape($employee_id)." AND status = 0 AND from_date >= ".db_escape($year_start)." AND from_date <= ".db_escape($year_end)." GROUP BY leave_id", 'Could not summarize pending leave requests');
    while ($row = db_fetch_assoc($pending_res)) $pending[(int)$row['leave_id']] = (float)$row['total_days'];
    foreach (array_unique(array_merge(array_keys($approved), array_keys($pending))) as $leave_id) {
        ensure_leave_balance_entitlement($employee_id, $leave_id, $fiscal_year, $to_date); $existing=get_leave_balance($employee_id,$leave_id,$fiscal_year);
        save_leave_balance($employee_id,$leave_id,$fiscal_year,$existing?(float)$existing['entitled']:0,$existing?(float)$existing['carried_forward']:0,isset($approved[$leave_id])?(float)$approved[$leave_id]:0,isset($pending[$leave_id])?(float)$pending[$leave_id]:0,$existing?(float)$existing['adjusted']:0);
    }
}

/**
 * Calculate progressive income tax.
 *
 * @param float $taxable_income
 * @param string $as_of_date User date format
 * @return float
 */
function calculate_income_tax($taxable_income, $as_of_date) {
    static $tax_bracket_cache = array();

    $taxable_income = max((float)$taxable_income, 0.0);
    if (floatcmp($taxable_income, 0) == 0)
        return 0.0;

    $sql_date = date2sql($as_of_date);
    if (!isset($tax_bracket_cache[$sql_date])) {
        $sql = "SELECT * FROM ".TB_PREF."tax_brackets
            WHERE effective_from <= ".db_escape($sql_date)."
            AND (effective_to IS NULL OR effective_to >= ".db_escape($sql_date).")
            ORDER BY from_amount ASC";
        $result = db_query($sql, 'Could not get tax brackets');
        $tax_bracket_cache[$sql_date] = array();
        while ($row = db_fetch_assoc($result))
            $tax_bracket_cache[$sql_date][] = $row;
    }

    $tax = 0.0;
    foreach ($tax_bracket_cache[$sql_date] as $row) {
        $from = (float)$row['from_amount'];
        $to = isset($row['to_amount']) ? (float)$row['to_amount'] : 0.0;
        $rate = (float)$row['rate'];
        $fixed = (float)$row['fixed_amount'];

        if ($taxable_income < $from)
            continue;

        if (empty($row['to_amount']) || $to <= 0 || $taxable_income <= $to) {
            $tax += $fixed + (($taxable_income - $from) * $rate / 100);
            break;
        }
    }

    return _payroll_round($tax);
}

/**
 * Calculate statutory deductions and employer contributions.
 *
 * @param float $base_salary
 * @param float $gross_salary
 * @param string $as_of_date User date format
 * @return array
 */
function calculate_statutory_deductions($base_salary, $gross_salary, $as_of_date) {
    static $statutory_cache = array();

    $sql_date = date2sql($as_of_date);
    if (!isset($statutory_cache[$sql_date])) {
        $sql = "SELECT * FROM ".TB_PREF."statutory_deductions
            WHERE inactive = 0
            AND effective_from <= ".db_escape($sql_date)."
            AND (effective_to IS NULL OR effective_to >= ".db_escape($sql_date).")";
        $result = db_query($sql, 'Could not get statutory deductions');
        $statutory_cache[$sql_date] = array();
        while ($row = db_fetch_assoc($result))
            $statutory_cache[$sql_date][] = $row;
    }

    $rows = array();
    foreach ($statutory_cache[$sql_date] as $row) {
        $base = ((int)$row['calculation_base'] === HRM_STAT_BASE_GROSS) ? (float)$gross_salary : (float)$base_salary;

        if (!empty($row['ceiling_amount']))
            $base = min($base, (float)$row['ceiling_amount']);
        if (!empty($row['floor_amount']))
            $base = max($base, (float)$row['floor_amount']);

        $employee_amount = ((float)$row['employee_fixed']) + ($base * (float)$row['employee_rate'] / 100);
        $employer_amount = ((float)$row['employer_fixed']) + ($base * (float)$row['employer_rate'] / 100);

        $rows[] = array(
            'statutory_id' => $row['statutory_id'],
            'name' => $row['statutory_name'],
            'employee_amount' => _payroll_round($employee_amount),
            'employer_amount' => _payroll_round($employer_amount),
            'employee_account' => $row['employee_account'],
            'employer_account' => $row['employer_account']
        );
    }

    return $rows;
}

/** Unpaid closures on scheduled work days. Use company working days for employees without a work pattern. */
function payroll_unpaid_holiday_dates($employee_id, array $holidays) {
    $dates = array();
    foreach ($holidays as $date => $paid) {
        if ($paid)
            continue;
        $scope = hrm_lve_001_resolve_employee_scope($employee_id, $date);
        $schedule = $scope ? hrm_lve_001_schedule_range($scope['assignment_id'], $date, $date) : false;
        $working = $schedule ? $schedule['days'][0]['scheduled_minutes'] > 0
            : _payroll_is_working_day((int)date('w', strtotime($date)));
        if ($working)
            $dates[] = $date;
    }
    return $dates;
}

/**
 * Get attendance summary for employee within period.
 *
 * @param string $employee_id
 * @param string $from_date User date format
 * @param string $to_date User date format
 * @return array
 */
function get_attendance_summary($employee_id, $from_date, $to_date) {
    static $attendance_cache = array();

    $deduct_holidays = (bool)get_company_pref('payroll_deduct_unpaid_holidays');
    $cache_key = user_company().'|'.(int)$deduct_holidays.'|'.$employee_id.'|'.$from_date.'|'.$to_date;
    if (isset($attendance_cache[$cache_key]))
        return $attendance_cache[$cache_key];

    $from_sql = date2sql($from_date);
    $to_sql = date2sql($to_date);

    $holidays = $deduct_holidays ? get_holiday_dates($from_sql, $to_sql, true) : array();
    $unpaid_dates = payroll_unpaid_holiday_dates($employee_id, $holidays);
    // Replace, rather than add to, any full or half absence already recorded on the holiday.
    $holiday_case = $holidays ? 'WHEN date IN ('.implode(',', array_map('db_escape', array_keys($holidays))).') THEN 0 ' : '';
    $sql = "SELECT
            COUNT(*) as records_count,
            SUM(CASE ".$holiday_case."WHEN status = 1 THEN 1 WHEN status = 2 THEN 0.5 ELSE 0 END) as absent_days,
            SUM(CASE WHEN status = 0 THEN 1 WHEN status = 2 THEN 0.5 ELSE 0 END) as worked_days,
            SUM(IFNULL(overtime_hours, 0)) as overtime_hours,
            SUM(IFNULL(regular_hours, 0)) as regular_hours
        FROM ".TB_PREF."attendance
        WHERE employee_id = ".db_escape($employee_id)."
        AND date >= ".db_escape($from_sql)."
        AND date <= ".db_escape($to_sql);
    $result = db_query($sql, 'Could not get attendance summary');
    $row = db_fetch_assoc($result);

    $working_days = get_working_days_in_period($from_date, $to_date);
    $worked_days = (float)@$row['worked_days'];
    $absent_days = (float)@$row['absent_days'];

    $leave_summary = _payroll_get_leave_summary($employee_id, $from_sql, $to_sql);
    $leave_days = (float)$leave_summary['leave_days'];
    $paid_leave_days = (float)$leave_summary['paid_leave_days'];
    $leave_unpaid_days = (float)$leave_summary['unpaid_leave_days'];
    $overtime_breakdown = _payroll_get_overtime_breakdown($employee_id, $from_sql, $to_sql);

    if ($worked_days <= 0 && $absent_days <= 0)
        $worked_days = max($working_days - $leave_days, 0.0);

    // Calculate extra absent days: count non-working days that fall between
    // consecutive absent working days (e.g. absent Thu + Mon → Fri/Sat/Sun
    // also count as absent).
    $extra_absent_days = 0.0;
    if ($absent_days > 0 && !empty(get_hr_setting_value('calculate_extra_absent_days', 0))) {
        $extra_absent_days = _calculate_extra_absent_days($employee_id, $from_sql, $to_sql, $holidays);
    }

    // The holiday calendar already excludes these dates from days worked. Apply the normal absence rule once.
    $absent_days += count($unpaid_dates);
    $payable_days = $worked_days + $paid_leave_days;
    if ($payable_days > $working_days)
        $payable_days = (float)$working_days;

    $unpaid_leave_days = $leave_unpaid_days + $absent_days + $extra_absent_days;

    $attendance_cache[$cache_key] = array(
        'working_days' => (float)$working_days,
        'worked_days' => (float)$worked_days,
        'leave_days' => (float)$leave_days,
        'absent_days' => (float)$absent_days + $extra_absent_days,
        'extra_absent_days' => $extra_absent_days,
        'overtime_hours' => (float)@$row['overtime_hours'],
        'regular_hours' => (float)@$row['regular_hours'],
        'late_minutes' => 0.0,
        'paid_leave_days' => (float)$paid_leave_days,
        'unpaid_leave_days' => (float)$unpaid_leave_days,
        'payable_days' => (float)$payable_days,
        'leave_breakdown' => isset($leave_summary['breakdown']) && is_array($leave_summary['breakdown'])
            ? $leave_summary['breakdown']
            : array(),
        'overtime_breakdown' => $overtime_breakdown
    );

    return $attendance_cache[$cache_key];
}

/**
 * Get effective leave day totals for the requested period.
 *
 * Clips overlapping leave rows to the payslip window, ignores non-approved
 * requests, and converts leave payability into paid/unpaid day equivalents.
 *
 * @param string $employee_id
 * @param string $from_sql SQL date Y-m-d
 * @param string $to_sql SQL date Y-m-d
 * @return array
 */
function _payroll_get_leave_summary($employee_id, $from_sql, $to_sql) {
    static $leave_cache = array();

    $cache_key = $employee_id.'|'.$from_sql.'|'.$to_sql;
    if (isset($leave_cache[$cache_key]))
        return $leave_cache[$cache_key];

    $summary = array(
        'leave_days' => 0.0,
        'paid_leave_days' => 0.0,
        'unpaid_leave_days' => 0.0,
        'breakdown' => array(),
    );

    if (!db_table_exists('leave_details')) {
        $leave_cache[$cache_key] = $summary;
        return $leave_cache[$cache_key];
    }

    $has_leave_types = db_table_exists('leave_types');
    $select_pay_rate = ($has_leave_types && function_exists('leave_type_has_column') && leave_type_has_column('pay_rate'))
        ? 'lt.pay_rate'
        : 'NULL';
    $select_is_paid = ($has_leave_types && function_exists('leave_type_has_column') && leave_type_has_column('is_paid'))
        ? 'lt.is_paid'
        : 'NULL';
    $select_leave_name = $has_leave_types ? 'lt.leave_name' : 'NULL';
    $select_leave_code = $has_leave_types ? 'lt.leave_code' : 'NULL';
    $join_leave_types = $has_leave_types
        ? ' LEFT JOIN '.TB_PREF.'leave_types lt ON lt.leave_id = ld.leave_type_id'
        : '';

    $sql = "SELECT ld.leave_type_id, ld.from_date, ld.to_date, ld.days,
            ".$select_leave_name." AS leave_name, ".$select_leave_code." AS leave_code,
            ".$select_pay_rate." AS pay_rate, ".$select_is_paid." AS is_paid
        FROM ".TB_PREF."leave_details ld".$join_leave_types."
        WHERE ld.employee_id = ".db_escape($employee_id)."
        AND ld.from_date <= ".db_escape($to_sql)."
        AND ld.to_date >= ".db_escape($from_sql)."
        AND COALESCE(ld.approval_status, '') = ".db_escape(HRM_STATUS_APPROVED);
    $result = db_query($sql, 'Could not get leave summary');

    while ($row = db_fetch_assoc($result)) {
        $range_days = _payroll_count_days_inclusive($row['from_date'], $row['to_date']);
        if ($range_days <= 0)
            continue;

        $overlap_from = ($row['from_date'] > $from_sql) ? $row['from_date'] : $from_sql;
        $overlap_to = ($row['to_date'] < $to_sql) ? $row['to_date'] : $to_sql;
        $overlap_days = _payroll_count_days_inclusive($overlap_from, $overlap_to);
        if ($overlap_days <= 0)
            continue;

        $recorded_days = isset($row['days']) && is_numeric($row['days']) ? max((float)$row['days'], 0.0) : 0.0;
        $effective_days = $recorded_days > 0
            ? min($recorded_days, ($recorded_days * $overlap_days / $range_days))
            : (float)$overlap_days;

        $pay_ratio = _payroll_get_leave_pay_ratio($row);
        $paid_days = $effective_days * $pay_ratio;
        $leave_type_id = isset($row['leave_type_id']) ? (int)$row['leave_type_id'] : 0;
        $leave_name = isset($row['leave_name']) ? trim((string)$row['leave_name']) : '';
        $leave_code = isset($row['leave_code']) ? trim((string)$row['leave_code']) : '';
        $leave_label = $leave_name !== '' ? $leave_name : ($leave_code !== '' ? $leave_code : _('Unspecified Leave'));
        $breakdown_key = $leave_type_id.'|'.$leave_label;

        if (!isset($summary['breakdown'][$breakdown_key])) {
            $summary['breakdown'][$breakdown_key] = array(
                'leave_type_id' => $leave_type_id,
                'leave_name' => $leave_name,
                'leave_code' => $leave_code,
                'leave_label' => $leave_label,
                'leave_days' => 0.0,
                'paid_days' => 0.0,
                'unpaid_days' => 0.0,
            );
        }

        $summary['leave_days'] += $effective_days;
        $summary['paid_leave_days'] += $paid_days;
        $summary['unpaid_leave_days'] += max($effective_days - $paid_days, 0.0);
        $summary['breakdown'][$breakdown_key]['leave_days'] += $effective_days;
        $summary['breakdown'][$breakdown_key]['paid_days'] += $paid_days;
        $summary['breakdown'][$breakdown_key]['unpaid_days'] += max($effective_days - $paid_days, 0.0);
    }

    $summary['leave_days'] = _payroll_round($summary['leave_days']);
    $summary['paid_leave_days'] = _payroll_round($summary['paid_leave_days']);
    $summary['unpaid_leave_days'] = _payroll_round($summary['unpaid_leave_days']);
    foreach ($summary['breakdown'] as $breakdown_key => $breakdown_row) {
        $summary['breakdown'][$breakdown_key]['leave_days'] = _payroll_round($breakdown_row['leave_days']);
        $summary['breakdown'][$breakdown_key]['paid_days'] = _payroll_round($breakdown_row['paid_days']);
        $summary['breakdown'][$breakdown_key]['unpaid_days'] = _payroll_round($breakdown_row['unpaid_days']);
    }
    $summary['breakdown'] = _payroll_sort_breakdown_rows($summary['breakdown'], 'leave_label');

    $leave_cache[$cache_key] = $summary;
    return $leave_cache[$cache_key];
}

/**
 * Get overtime hour totals grouped by overtime type for a period.
 *
 * @param string $employee_id
 * @param string $from_sql SQL date Y-m-d
 * @param string $to_sql SQL date Y-m-d
 * @return array
 */
function _payroll_get_overtime_breakdown($employee_id, $from_sql, $to_sql) {
    static $overtime_cache = array();

    $cache_key = $employee_id.'|'.$from_sql.'|'.$to_sql;
    if (isset($overtime_cache[$cache_key]))
        return $overtime_cache[$cache_key];

    $rows = array();
    $overtime_table = function_exists('overtime_type_table') ? overtime_type_table() : 'overtime';
    $has_overtime_master = db_table_exists($overtime_table);
    $overtime_join = $has_overtime_master
        ? ' LEFT JOIN '.TB_PREF.$overtime_table.' ot ON ot.overtime_id = a.overtime_type_id'
        : '';
    $overtime_name_select = $has_overtime_master ? 'ot.overtime_name' : 'NULL';
    $overtime_rate_select = $has_overtime_master ? 'ot.pay_rate' : 'NULL';
    $sql = "SELECT a.overtime_type_id,
            SUM(IFNULL(a.overtime_hours, 0)) AS overtime_hours,
            MAX(IFNULL(a.rate, 0)) AS applied_rate,
            ".$overtime_name_select." AS overtime_name,
            ".$overtime_rate_select." AS pay_rate
        FROM ".TB_PREF."attendance a
        ".$overtime_join."
        WHERE a.employee_id = ".db_escape($employee_id)."
        AND a.date >= ".db_escape($from_sql)."
        AND a.date <= ".db_escape($to_sql)."
        AND IFNULL(a.overtime_hours, 0) > 0
        GROUP BY a.overtime_type_id, ".$overtime_name_select.", ".$overtime_rate_select."
        ORDER BY ".$overtime_name_select.", a.overtime_type_id";
    $result = db_query($sql, 'Could not get overtime summary');

    while ($row = db_fetch_assoc($result)) {
        $overtime_name = isset($row['overtime_name']) ? trim((string)$row['overtime_name']) : '';
        $rows[] = array(
            'overtime_type_id' => isset($row['overtime_type_id']) ? (int)$row['overtime_type_id'] : 0,
            'overtime_name' => $overtime_name !== '' ? $overtime_name : _('Unassigned Overtime'),
            'overtime_hours' => _payroll_round(isset($row['overtime_hours']) ? (float)$row['overtime_hours'] : 0.0),
            'pay_rate' => isset($row['pay_rate']) && is_numeric($row['pay_rate']) ? (float)$row['pay_rate'] : 0.0,
            'applied_rate' => isset($row['applied_rate']) && is_numeric($row['applied_rate']) ? (float)$row['applied_rate'] : 0.0,
        );
    }

    $overtime_cache[$cache_key] = _payroll_sort_breakdown_rows($rows, 'overtime_name');
    return $overtime_cache[$cache_key];
}

/**
 * Sort breakdown rows by one label field.
 *
 * @param array $rows
 * @param string $label_key
 * @return array
 */
function _payroll_sort_breakdown_rows($rows, $label_key) {
    $rows = array_values((array)$rows);
    usort($rows, function($left, $right) use ($label_key) {
        $left_label = isset($left[$label_key]) ? (string)$left[$label_key] : '';
        $right_label = isset($right[$label_key]) ? (string)$right[$label_key] : '';
        return strnatcasecmp($left_label, $right_label);
    });

    return $rows;
}

/**
 * Count inclusive calendar days between two SQL dates.
 *
 * @param string $from_sql SQL date Y-m-d
 * @param string $to_sql SQL date Y-m-d
 * @return int
 */
function _payroll_count_days_inclusive($from_sql, $to_sql) {
    if ($from_sql === '' || $to_sql === '')
        return 0;

    $from = new DateTime($from_sql);
    $to = new DateTime($to_sql);
    if ($from > $to)
        return 0;

    return (int)$from->diff($to)->days + 1;
}

/**
 * Resolve the payable portion of one leave row as a 0-1 ratio.
 *
 * @param array $leave_row
 * @return float
 */
function _payroll_get_leave_pay_ratio($leave_row) {
    $has_pay_rate = isset($leave_row['pay_rate']) && $leave_row['pay_rate'] !== null && $leave_row['pay_rate'] !== '' && is_numeric($leave_row['pay_rate']);
    $has_is_paid = isset($leave_row['is_paid']) && $leave_row['is_paid'] !== null && $leave_row['is_paid'] !== '';

    if ($has_is_paid && !(int)$leave_row['is_paid'] && (!$has_pay_rate || (float)$leave_row['pay_rate'] >= 100))
        $pay_rate = 0.0;
    elseif ($has_pay_rate)
        $pay_rate = (float)$leave_row['pay_rate'];
    elseif ($has_is_paid)
        $pay_rate = !empty($leave_row['is_paid']) ? 100.0 : 0.0;
    else
        $pay_rate = 100.0;

    if ($pay_rate < 0)
        $pay_rate = 0.0;
    if ($pay_rate > 100)
        $pay_rate = 100.0;

    return $pay_rate / 100;
}

/**
 * Get company working days count in a period.
 *
 * @param string $from_date User date format
 * @param string $to_date User date format
 * @return int
 */
function get_working_days_in_period($from_date, $to_date) {
    static $working_day_count_cache = array();

    $cache_key = $from_date.'|'.$to_date;
    if (isset($working_day_count_cache[$cache_key]))
        return $working_day_count_cache[$cache_key];

    $from = date2sql($from_date);
    $to = date2sql($to_date);

    $start = new DateTime($from);
    $end = new DateTime($to);
    $end->modify('+1 day');

    $days = 0;
    for ($date = clone $start; $date < $end; $date->modify('+1 day')) {
        $dow = (int)$date->format('w');
        if (!_payroll_is_working_day($dow))
            continue;
        if (_payroll_is_holiday($date->format('Y-m-d')))
            continue;
        $days++;
    }

    $working_day_count_cache[$cache_key] = $days;
    return $working_day_count_cache[$cache_key];
}

/**
 * Calculate attendance-based deductions using configured rules.
 *
 * @param string $employee_id
 * @param string $from_date User date format
 * @param string $to_date User date format
 * @param float $daily_rate
 * @param array|null $summary Optional preloaded attendance summary.
 * @return float
 */
function calculate_attendance_deductions($employee_id, $from_date, $to_date, $daily_rate, $summary=null) {
	static $rules_cache = null;

    $daily_rate = (float)$daily_rate;
    if (floatcmp($daily_rate, 0) <= 0)
        return 0.0;

    if (!is_array($summary))
        $summary = get_attendance_summary($employee_id, $from_date, $to_date);
    $absence_days = (float)$summary['absent_days'];

    if ($rules_cache === null) {
        $sql = "SELECT * FROM ".TB_PREF."attendance_deduction_rules
            WHERE inactive = 0
            ORDER BY rule_type, from_value";
        $result = db_query($sql, 'Could not get attendance deduction rules');
        $rules_cache = array();
        while ($row = db_fetch_assoc($result))
            $rules_cache[] = $row;
    }

    return _payroll_round(attendance_deduction_rules_entity::deduction_days($absence_days, $rules_cache) * $daily_rate);
}

/**
 * Get complete employee row with best available function.
 *
 * @param string $employee_id
 * @param array $fallback
 * @return array
 */
function _payroll_get_employee_full_row($employee_id, $fallback=array()) {
    if (function_exists('get_employee_by_code')) {
        $row = get_employee_by_code($employee_id);
        if (is_array($row) && !empty($row['employee_id']))
            return $row;
    }

    if (function_exists('get_employee_to_payslip')) {
        $row = get_employee_to_payslip($employee_id);
        if (is_array($row) && !empty($row['employee_id']))
            return array_merge($fallback, $row);
    }

    return $fallback;
}

/**
 * Determine basic salary from salary components or position setup.
 *
 * @param array $components
 * @param array $employee
 * @return float
 */
function _payroll_get_basic_salary($components, $employee) {
    foreach ((array)$components as $row) {
        $cat = isset($row['element_category']) ? (int)$row['element_category'] : -1;
        if ($cat === HRM_ELEM_BASIC)
            return _payroll_round(@$row['amount']);
    }

    if (!empty($employee['position_id']) && class_exists('job_positions_entity', false)) {
        $position = job_positions_entity::find($employee['position_id']);
        if (is_array($position) && isset($position['basic_amount']))
            return _payroll_round($position['basic_amount']);
    }

    return 0.0;
}

/**
 * Calculate a salary component amount.
 *
 * @param array $component
 * @param array $formula_variables Payroll formula variables by name.
 * @param float $basic
 * @param payslip_doc $doc
 * @return float
 */
function _payroll_calculate_component_amount($component, $formula_variables, $basic, $doc) {
    $amount_type = isset($component['amount_type']) ? (int)$component['amount_type'] : HRM_AMTTYPE_FIXED;
    $base_amount = isset($component['amount']) ? (float)$component['amount'] : 0.0;
    $rate = isset($component['rate']) ? (float)$component['rate'] : 0.0;

    if (floatcmp($rate, 0) == 0 && floatcmp($base_amount, 0) != 0)
        $rate = $base_amount;

    $gross = $basic + _payroll_doc_total_earnings($doc);

    switch ($amount_type) {
        case HRM_AMTTYPE_PCT_BASIC:
            $amount = $basic * $rate / 100;
            break;
        case HRM_AMTTYPE_PCT_GROSS:
            $amount = $gross * $rate / 100;
            break;
        case HRM_AMTTYPE_FORMULA:
            $formula_text = empty($component['formula']) ? '' : $component['formula'];
            $amount = payroll_evaluate_formula_on_engine($formula_text, $formula_variables,
                isset($component['element_name']) ? $component['element_name'] : '');
            break;
        case HRM_AMTTYPE_ATTENDANCE:
            $working = max((float)$doc->working_days, 1.0);
            $worked = isset($doc->payable_days) ? (float)$doc->payable_days : (float)$doc->worked_days;
            $worked = min(max($worked, 0.0), $working);
            $amount = $base_amount * ($worked / $working);
            break;
        case HRM_AMTTYPE_FIXED:
        default:
            $amount = $base_amount;
            break;
    }

    return _payroll_round($amount);
}

/**
 * Sum non-deduction lines.
 *
 * @param payslip_doc $doc
 * @return float
 */
function _payroll_doc_total_earnings($doc) {
	$basic_category = defined('HRM_ELEM_BASIC') ? HRM_ELEM_BASIC : 1;
    $total = 0.0;
    foreach ((array)$doc->lines as $line) {
		if (empty($line->is_deduction) && (int)$line->element_category !== (int)$basic_category
			&& !\Notrinos\Payroll\EmployerContribution::isLine($line))
            $total += (float)$line->final_amount;
    }
    return $total;
}

/**
 * Get taxable income from payslip lines.
 *
 * @param payslip_doc $doc
 * @return float
 */
function _payroll_doc_total_taxable_income($doc) {
    $total = 0.0;
    foreach ((array)$doc->lines as $line) {
        if (empty($line->is_taxable))
            continue;

        if (!empty($line->is_deduction))
            $total -= (float)$line->final_amount;
        else
            $total += (float)$line->final_amount;
    }
    return $total;
}

/**
 * Check if specific weekday is configured as working day.
 *
 * @param int $dow 0-6
 * @return bool
 */
function _payroll_is_working_day($dow) {
    static $working_day_cache = array();

    $dow = (int)$dow;
    if (isset($working_day_cache[$dow]))
        return $working_day_cache[$dow];

    $sql = "SELECT is_working FROM ".TB_PREF."working_days WHERE day_of_week = ".db_escape($dow);
    $result = db_query($sql, 'Could not get working day');
    $row = db_fetch_assoc($result);

    if (!$row) {
        $working_day_cache[$dow] = ($dow >= 1 && $dow <= 5);
        return $working_day_cache[$dow];
    }

    $working_day_cache[$dow] = !empty($row['is_working']);
    return $working_day_cache[$dow];
}

/**
 * Check if date is holiday.
 *
 * @param string $sql_date SQL date Y-m-d
 * @return bool
 */
function _payroll_is_holiday($sql_date) {
    static $holidays_of_year = array();

    $year = substr($sql_date, 0, 4);
    if (!isset($holidays_of_year[$year]))
        $holidays_of_year[$year] = get_holiday_dates($year.'-01-01', $year.'-12-31');

    return isset($holidays_of_year[$year][$sql_date]);
}

/**
 * Calculate extra absent days: non-working days that fall between consecutive
 * absent working days. For example if employee is absent on Thursday and
 * Monday, then Friday/Saturday/Sunday are counted as extra absent days.
 *
 * @param string $employee_id
 * @param string $from_sql SQL date Y-m-d
 * @param string $to_sql SQL date Y-m-d
 * @return float
 */
function _calculate_extra_absent_days($employee_id, $from_sql, $to_sql, $holidays=array()) {
    // Get all absent dates for this employee in the period
    $sql = "SELECT date FROM ".TB_PREF."attendance
        WHERE employee_id = ".db_escape($employee_id)."
        AND date >= ".db_escape($from_sql)."
        AND date <= ".db_escape($to_sql)."
        AND status = 1
        ORDER BY date";
    $result = db_query($sql, 'Could not get absent dates');

    $absent_dates = array();
    while ($row = db_fetch_assoc($result))
        if (!isset($holidays[$row['date']]))
            $absent_dates[] = $row['date'];

    if (count($absent_dates) < 2)
        return 0.0;

    $extra = 0.0;
    for ($i = 0; $i < count($absent_dates) - 1; $i++) {
        $current = new DateTime($absent_dates[$i]);
        $next = new DateTime($absent_dates[$i + 1]);
        $current->modify('+1 day');

        // Count non-working days between two consecutive absent dates
        $gap_non_working = 0;
        $all_non_working = true;
        for ($d = clone $current; $d < $next; $d->modify('+1 day')) {
            $dow = (int)$d->format('w');
            if (_payroll_is_working_day($dow) && !_payroll_is_holiday($d->format('Y-m-d'))) {
                $all_non_working = false;
                break;
            }
            if (!isset($holidays[$d->format('Y-m-d')]))
                $gap_non_working++;
        }

        // Only count if the gap contains only non-working days
        if ($all_non_working && $gap_non_working > 0)
            $extra += $gap_non_working;
    }

    return $extra;
}

/**
 * Get SQL year start/end bounds.
 *
 * @param int $year
 * @return array
 */
function _payroll_get_year_bounds($year) {
    $year = (int)$year;
    if (function_exists('get_leave_balance_fiscal_year_bounds'))
        return get_leave_balance_fiscal_year_bounds($year);

    return array($year.'-01-01', $year.'-12-31');
}

/**
 * Validate a GL account before payroll posting.
 *
 * @param string $account_code
 * @return bool
 */
function _payroll_is_valid_gl_account($account_code) {
    $account_code = trim((string)$account_code);
    if ($account_code === '')
        return false;

    if (function_exists('get_gl_account')) {
        $account = chart_master_entity::find($account_code);
        return is_array($account) && !empty($account);
    }

    return true;
}

/**
 * Get next transaction reference if reference manager is available.
 *
 * @param int $type
 * @param string $date
 * @return string
 */
function _payroll_get_reference($type, $date) {
    global $Refs;
    if (isset($Refs) && is_object($Refs) && method_exists($Refs, 'get_next'))
        return $Refs->get_next($type, null, $date);

    return '';
}

/**
 * Get employee display name.
 *
 * @param array $employee
 * @return string
 */
function _payroll_get_employee_name($employee) {
    if (!empty($employee['employee_name']))
        return $employee['employee_name'];

    $first = isset($employee['first_name']) ? $employee['first_name'] : '';
    $last = isset($employee['last_name']) ? $employee['last_name'] : '';
    $name = trim($first.' '.$last);

    if ($name === '' && !empty($employee['name']))
        $name = $employee['name'];

    return $name;
}

/**
 * Round payroll amounts by user price decimals.
 *
 * @param float|int $amount
 * @return float
 */
function _payroll_round($amount) {
    $dec = function_exists('user_price_dec') ? user_price_dec() : 2;
    return round2((float)$amount, $dec);
}

/**
 * Resolve a GL account for a synthetic pay element.
 *
 * Synthetic pay elements (Attendance Deduction, Income Tax) are generated
 * programmatically and don't have a fixed pay_element_id. This function
 * resolves their GL account using a priority chain:
 *
 *   1. Account chosen in HR Settings (payroll_deduct_act for absence, payroll_tax_act for income tax)
 *   2. First deduction element account from salary components
 *   3. Payroll payable account (last resort for balancing)
 *
 * @param string $type              Synthetic element type ('attendance_deduction', 'income_tax')
 * @param array  $salary_components Employee salary component rows
 * @return string A non-empty GL account code
 */
function _payroll_resolve_synthetic_account($type, $salary_components) {
    // Priority 1: Company preference
    $pref_key = ($type === 'income_tax')
        ? 'payroll_tax_act'
        : 'payroll_deduct_act';

    $pref_account = get_company_pref($pref_key);
    if (!empty($pref_account) && _payroll_is_valid_gl_account($pref_account)) {
        return $pref_account;
    }

    // Priority 2: First deduction element account from salary components
    if (is_array($salary_components)) {
        foreach ($salary_components as $component) {
            $cat = isset($component['element_category']) ? (int)$component['element_category'] : -1;
            $is_deduction = !empty($component['is_deduction']);
            if ($is_deduction && !empty($component['account_code'])
                && _payroll_is_valid_gl_account($component['account_code'])) {
                return $component['account_code'];
            }
            // Also match by category: HRM_ELEM_DEDUCTION or HRM_ELEM_STATUTORY_DEDUCTION
            if (($cat === HRM_ELEM_DEDUCTION || $cat === HRM_ELEM_STATUTORY_DEDUCTION)
                && !empty($component['account_code'])
                && _payroll_is_valid_gl_account($component['account_code'])) {
                return $component['account_code'];
            }
        }
    }

    // Priority 3: Fallback to payroll payable account
    $payable = get_company_pref('payroll_payable_act');
    if (!empty($payable) && _payroll_is_valid_gl_account($payable)) {
        return $payable;
    }

    // Absolute last resort: return empty string - will be caught by GL validation
    return '';
}
