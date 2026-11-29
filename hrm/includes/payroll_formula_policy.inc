<?php
/**********************************************************************
    Copyright (C) NotrinosERP.
    Released under the terms of the GNU General Public License, GPL,
    as published by the Free Software Foundation, either version 3
    of the License, or (at your option) any later version.
***********************************************************************/

if (!defined('HRM_LEGACY_FORMULA_POLICY_ID'))
    define('HRM_LEGACY_FORMULA_POLICY_ID', 'notrinoserp.hrm.payroll.legacy_formula_policy');
if (!defined('HRM_LEGACY_FORMULA_POLICY_VERSION'))
    define('HRM_LEGACY_FORMULA_POLICY_VERSION', '1.0.0');
if (!defined('HRM_LEGACY_FORMULA_MAX_LENGTH'))
    define('HRM_LEGACY_FORMULA_MAX_LENGTH', 1000);
if (!defined('HRM_LEGACY_FORMULA_MAX_TOKENS'))
    define('HRM_LEGACY_FORMULA_MAX_TOKENS', 256);
if (!defined('HRM_LEGACY_FORMULA_MAX_DEPTH'))
    define('HRM_LEGACY_FORMULA_MAX_DEPTH', 32);

/**
 * Return the fixed legacy payroll-formula source catalog.
 *
 * No request value is ever accepted as a table or column identifier.
 *
 * @return array
 */
function hrm_legacy_formula_source_catalog() {
    return array(
        'pay_elements.formula' => array('table' => 'pay_elements', 'column' => 'formula'),
        'salary_structure.formula' => array('table' => 'salary_structure', 'column' => 'formula'),
        'employee_salary.formula' => array('table' => 'employee_salary', 'column' => 'formula')
    );
}

/**
 * Return variables supported by the frozen legacy evaluator.
 *
 * @return array
 */
function hrm_legacy_formula_variable_catalog() {
    return array(
        'BASIC' => true,
        'GROSS' => true,
        'DAYS_WORKED' => true,
        'PAYABLE_DAYS' => true,
        'WORKING_DAYS' => true,
        'DAYS_IN_MONTH' => true,
        'LEAVE_DAYS' => true,
        'PAID_LEAVE_DAYS' => true,
        'ABSENT_DAYS' => true,
        'OVERTIME_HOURS' => true,
        'UNPAID_LEAVE_DAYS' => true,
        'HOURLY_RATE' => true
    );
}

/**
 * Normalize only transport-level surrounding whitespace.
 *
 * Inner bytes are retained because the legacy formula source is frozen.
 *
 * @param mixed $formula
 * @return string
 */
function hrm_legacy_formula_normalize($formula) {
    return trim((string)$formula);
}

/**
 * Classify one formula without executing it or invoking FormulaFacade.
 *
 * @param mixed $formula
 * @return array
 */
function hrm_legacy_formula_classify($formula) {
    $formula = hrm_legacy_formula_normalize($formula);
    $base = array(
        'classification' => 'unsupported',
        'reason' => 'invalid_syntax',
        'formula_hash' => hash('sha256', $formula),
        'token_count' => 0,
        'variable_count' => 0
    );

    if ($formula === '') {
        $base['classification'] = 'empty';
        $base['reason'] = 'empty';
        return $base;
    }
    if (strlen($formula) > HRM_LEGACY_FORMULA_MAX_LENGTH) {
        $base['reason'] = 'length_limit';
        return $base;
    }
    if (preg_match('/[\x00-\x1F\x7F]/', $formula)) {
        $base['reason'] = 'control_character';
        return $base;
    }

    $length = strlen($formula);
    $offset = 0;
    $depth = 0;
    $expect_value = true;
    $variables = array();
    $tokens = 0;
    $allowed_variables = hrm_legacy_formula_variable_catalog();

    while ($offset < $length) {
        if (preg_match('/\G\s+/A', $formula, $match, 0, $offset)) {
            $offset += strlen($match[0]);
            continue;
        }

        $token = '';
        $type = '';
        if (preg_match('/\G(?:\d+(?:\.\d*)?|\.\d+)/A', $formula, $match, 0, $offset)) {
            $token = $match[0];
            $type = 'number';
        } elseif (preg_match('/\G[A-Za-z_][A-Za-z0-9_]*/A', $formula, $match, 0, $offset)) {
            $token = strtoupper($match[0]);
            $type = 'identifier';
        } elseif (preg_match('/\G[+\-*\/%()]/A', $formula, $match, 0, $offset)) {
            $token = $match[0];
            $type = 'symbol';
        } else {
            $base['reason'] = 'hostile_or_unknown_token';
            return $base;
        }

        $offset += strlen($match[0]);
        $tokens++;
        if ($tokens > HRM_LEGACY_FORMULA_MAX_TOKENS) {
            $base['reason'] = 'token_limit';
            return $base;
        }

        if ($type === 'number' || $type === 'identifier') {
            if (!$expect_value) {
                $base['reason'] = 'missing_operator';
                return $base;
            }
            if ($type === 'identifier') {
                if (!isset($allowed_variables[$token])) {
                    $base['reason'] = 'unsupported_identifier';
                    return $base;
                }
                $variables[$token] = true;
            }
            $expect_value = false;
            continue;
        }

        if ($token === '(') {
            if (!$expect_value) {
                $base['reason'] = 'missing_operator';
                return $base;
            }
            $depth++;
            if ($depth > HRM_LEGACY_FORMULA_MAX_DEPTH) {
                $base['reason'] = 'depth_limit';
                return $base;
            }
            $expect_value = true;
            continue;
        }

        if ($token === ')') {
            if ($expect_value || $depth <= 0) {
                $base['reason'] = 'unbalanced_parenthesis';
                return $base;
            }
            $depth--;
            $expect_value = false;
            continue;
        }

        if ($expect_value) {
            if ($token !== '+' && $token !== '-') {
                $base['reason'] = 'operator_without_value';
                return $base;
            }
            continue;
        }
        $expect_value = true;
    }

    if ($expect_value) {
        $base['reason'] = 'trailing_operator';
        return $base;
    }
    if ($depth !== 0) {
        $base['reason'] = 'unbalanced_parenthesis';
        return $base;
    }

    $base['classification'] = 'legacy_compatible';
    $base['reason'] = 'accepted_legacy_subset';
    $base['token_count'] = $tokens;
    $base['variable_count'] = count($variables);
    return $base;
}

/**
 * Write leading and trailing decimal points in the form includes/formula reads (".5" as "0.5", "5." as "5.0").
 *
 * Identifiers, operators, precedence and variable bindings are not changed.
 *
 * @param string $formula
 * @return string
 */
function hrm_legacy_formula_normalize_decimal_points($formula) {
    $formula = preg_replace_callback(
        '/(^|[^0-9.])\.(\d+)/',
        function($match) { return $match[1].'0.'.$match[2]; },
        (string)$formula
    );
    return preg_replace('/(\d+)\.(?!\d)/', '$1.0', $formula);
}

/**
 * Return a payroll formula as the user typed it.
 *
 * Formulas are saved through db_escape(), which stores & < > " and ' as HTML entities, so a stored Formula Designer
 * formula holds "&gt;" where the user typed ">". The other payroll formulas cannot contain these characters (they
 * are refused), so decoding changes none of them.
 *
 * @param mixed $formula Stored or posted formula text.
 * @return string
 */
function hrm_payroll_formula_typed_text($formula) {
    return html_entity_decode(hrm_legacy_formula_normalize($formula), ENT_QUOTES | ENT_HTML401, 'UTF-8');
}

/**
 * Return the Formula Designer functions a payroll formula may call: the pure, deterministic math and financial
 * functions of includes/formula. Date functions (TODAY and NOW change with the clock, and payroll passes no dates)
 * and ERP functions (they read the database) are not offered. IF, AND, OR and NOT are part of the formula syntax.
 *
 * @return string[] Upper-case function names.
 */
function hrm_payroll_designer_formula_functions() {
    return array(
        'ABS', 'ROUND', 'INT', 'SQRT', 'EXP', 'LN', 'LOG10', 'SIN', 'COS', 'TAN', 'ATAN', 'SIGN', 'MOD',
        'PV', 'FV', 'NPER', 'PMT', 'RATE', 'SLN', 'SYD', 'DDB'
    );
}

/**
 * Return the Formula Designer payroll fields a payroll formula may use, each mapped to the payroll variable it reads.
 *
 * The keys are the upper-case field names after "Payroll." (Payroll.DaysWorked is DAYSWORKED); only the fields
 * payroll calculates for every payslip are listed.
 *
 * @return array Field name => payroll variable name.
 */
function hrm_payroll_designer_formula_fields() {
    $fields = array();
    foreach (array_keys(hrm_legacy_formula_variable_catalog()) as $variable)
        $fields[str_replace('_', '', $variable)] = $variable;
    return $fields;
}

/**
 * Return the includes/formula compiler and runtime that read and calculate Formula Designer payroll formulas.
 *
 * Only the functions of hrm_payroll_designer_formula_functions() are registered and only the Payroll namespace is
 * known, so a formula naming any other function or namespace does not compile. No optimizer passes run, so a
 * division by zero anywhere in the formula refuses it, as it does for the other payroll formulas.
 *
 * @return array compiler (Formula_Compiler_FormulaCompiler) and runtime (Formula_Runtime_FormulaRuntime).
 */
function hrm_payroll_designer_formula_engine() {
    global $path_to_root;
    static $engine = null;
    if ($engine !== null)
        return $engine;

    require_once($path_to_root.'/includes/formula/formula_bootstrap.inc');
    // The parser reads IF(...) as a condition only when IF is registered.
    $allowed = array_flip(array_merge(hrm_payroll_designer_formula_functions(), array('IF')));
    $functions = new Formula_Registry_FunctionRegistry();
    foreach (formula_discover_provider_classes() as $class_name) {
        if (!class_exists($class_name, false))
            continue;
        $reflection = new ReflectionClass($class_name);
        if (!$reflection->isInstantiable()
            || !$reflection->implementsInterface('Formula_Contracts_FormulaFunctionInterface'))
            continue;
        $function = $reflection->newInstance();
        $name = strtoupper($function->getName());
        if (isset($allowed[$name]) && !$functions->has($name))
            $functions->register($function);
    }
    $functions->freeze();
    $variables = new Formula_Registry_VariableRegistry();
    $variables->register('Payroll', new Formula_Providers_PayrollVariableProvider());
    $variables->freeze();
    $known = array_keys(hrm_legacy_formula_variable_catalog());

    $engine = array(
        'compiler' => new Formula_Compiler_FormulaCompiler($functions, $variables, array(), array(),
            FORMULA_MAX_AST_DEPTH, HRM_LEGACY_FORMULA_MAX_LENGTH, $known),
        'runtime' => new Formula_Runtime_FormulaRuntime($functions, $variables, $known)
    );
    return $engine;
}

/**
 * Decide whether a Formula Designer payroll formula (the text after the leading "=") runs on includes/formula.
 *
 * The formula compiles (so every function it calls is one of hrm_payroll_designer_formula_functions()), and every
 * other part of it is a number, a true/false value, a payroll variable (BASIC or Payroll.Basic), an operator, a
 * comparison, IF, AND, OR or NOT.
 * Text, cell ranges, empty values and other fields are refused, because payroll pays a number.
 *
 * @param string $body Formula text without the leading "=".
 * @return array runnable (bool), reason (stable code), engine_formula (string, '' when blocked) and syntax.
 */
function hrm_payroll_designer_formula_check($body) {
    $body = trim((string)$body);
    $decision = array('runnable' => false, 'reason' => 'designer_syntax', 'engine_formula' => '', 'syntax' => 'designer');
    if ($body === '' || $body[0] === '=')
        return $decision;
    if (strlen($body) > HRM_LEGACY_FORMULA_MAX_LENGTH) {
        $decision['reason'] = 'length_limit';
        return $decision;
    }
    if (preg_match('/[\x00-\x08\x0B\x0C\x0E-\x1F\x7F]/', $body)) {
        $decision['reason'] = 'control_character';
        return $decision;
    }

    $engine = hrm_payroll_designer_formula_engine();
    try {
        $compiled = $engine['compiler']->compile($body);
    } catch (Formula_Exceptions_UnknownFunctionException $e) {
        $decision['reason'] = 'designer_function';
        return $decision;
    } catch (Formula_Exceptions_UnknownVariableException $e) {
        $decision['reason'] = 'designer_field';
        return $decision;
    } catch (Throwable $e) {
        return $decision;
    }

    $fields = hrm_payroll_designer_formula_fields();
    $variables = hrm_legacy_formula_variable_catalog();
    // A function call compiles only when its function is registered, and the designer engine registers only the
    // payroll functions.
    $operators = array(
        'Formula_Compiler_AST_FunctionNode' => true,
        'Formula_Compiler_AST_BinaryOperatorNode' => true,
        'Formula_Compiler_AST_ComparisonNode' => true,
        'Formula_Compiler_AST_ConditionalNode' => true,
        'Formula_Compiler_AST_LogicalNode' => true,
        'Formula_Compiler_AST_UnaryOperatorNode' => true
    );
    $pending = array($compiled->getAST());
    while (!empty($pending)) {
        $node = array_pop($pending);
        if ($node === null)
            continue;
        $class = get_class($node);
        if ($node instanceof Formula_Compiler_AST_VariableNode) {
            $name = strtoupper($node->identifier);
            $known = $node->namespace === '' ? isset($variables[$name])
                : (strcasecmp($node->namespace, 'Payroll') === 0 && isset($fields[$name]));
            if (!$known) {
                $decision['reason'] = 'designer_field';
                return $decision;
            }
        } elseif ($node instanceof Formula_Compiler_AST_LiteralNode) {
            if (!in_array($node->dataType, array('integer', 'decimal', 'boolean'), true)) {
                $decision['reason'] = 'designer_value';
                return $decision;
            }
        } elseif (!isset($operators[$class])) {
            $decision['reason'] = 'designer_value';
            return $decision;
        }
        foreach ((array)$node->getChildren() as $child)
            $pending[] = $child;
    }

    $decision['runnable'] = true;
    $decision['reason'] = 'runnable';
    $decision['engine_formula'] = $body;
    return $decision;
}

/**
 * Decide whether a payroll formula runs on includes/formula with the result payroll has always paid.
 *
 * Decision D-05: payroll formulas run on includes/formula. A formula is runnable only when it uses the shared
 * arithmetic subset (numbers, the payroll variables, + - * / and parentheses) and none of the legacy PHP readings
 * whose result includes/formula would change: an integer literal with a leading zero (PHP reads 010 as octal 8),
 * the "++" or "--" operators (PHP rejected the formula and paid 0) and "%" (PHP truncated both sides to integers).
 * Any other formula is blocked until a user rewrites it. The returned engine formula is upper-case with decimal
 * points written in full; the formula text itself is never logged.
 *
 * A formula that starts with "=" is a Formula Designer formula and is read with the includes/formula syntax by
 * hrm_payroll_designer_formula_check(). No formula starting with "=" ever ran (the old reader refused the "="), so
 * the marker changes the meaning of no stored formula.
 *
 * @param mixed $formula
 * @return array runnable (bool), reason (stable code), engine_formula (string, '' when blocked) and syntax
 *               ('payroll' or 'designer').
 */
function hrm_payroll_formula_engine_check($formula) {
    $formula = hrm_legacy_formula_normalize($formula);
    $decision = array('runnable' => false, 'reason' => 'empty', 'engine_formula' => '', 'syntax' => 'payroll');
    if ($formula === '')
        return $decision;
    if ($formula[0] === '=')
        return hrm_payroll_designer_formula_check(substr(hrm_payroll_formula_typed_text($formula), 1));

    $classification = hrm_legacy_formula_classify($formula);
    if ($classification['classification'] !== 'legacy_compatible') {
        $decision['reason'] = $classification['reason'];
        return $decision;
    }
    if (preg_match('/(?<![0-9.])0[0-9]/', $formula)) {
        $decision['reason'] = 'leading_zero_literal';
        return $decision;
    }
    if (preg_match('/\+\+|--/', $formula)) {
        $decision['reason'] = 'increment_operator';
        return $decision;
    }
    if (strpos($formula, '%') !== false) {
        $decision['reason'] = 'integer_remainder';
        return $decision;
    }

    $decision['runnable'] = true;
    $decision['reason'] = 'runnable';
    $decision['engine_formula'] = strtoupper(hrm_legacy_formula_normalize_decimal_points($formula));
    return $decision;
}

/**
 * Return the user message that flags a payroll formula which cannot run, or '' when it runs.
 *
 * @param mixed $formula
 * @return string
 */
function hrm_payroll_formula_block_message($formula) {
    $check = hrm_payroll_formula_engine_check($formula);
    if ($check['runnable'] || $check['reason'] === 'empty')
        return '';
    return sprintf(_('This formula is blocked and payroll will not calculate it until it is rewritten: %s'),
        hrm_payroll_formula_block_reason_message($check['reason']));
}

/**
 * Explain why a formula cannot run (one hrm_payroll_formula_engine_check() reason code) and the syntax payroll
 * formulas use.
 *
 * @param string $reason
 * @return string
 */
function hrm_payroll_formula_block_reason_message($reason) {
    $reasons = array(
        'leading_zero_literal' => _('a number starts with 0 (old payroll read 010 as 8)'),
        'increment_operator' => _('it contains "++" or "--" (old payroll paid 0 for it)'),
        'integer_remainder' => _('it uses "%" (old payroll cut both sides to whole numbers)'),
        'unsupported_identifier' => _('it uses a name that is not a payroll variable'),
        'hostile_or_unknown_token' => _('it uses a character or function payroll formulas do not support'),
        'designer_syntax' => _('the Formula Designer formula after "=" could not be read'),
        'designer_function' => _('it uses a function payroll formulas do not support'),
        'designer_field' => _('it uses a field that payroll does not calculate'),
        'designer_value' => _('it uses text, a cell range or an empty value where payroll needs a number')
    );
    $why = isset($reasons[$reason]) ? $reasons[$reason] : _('it is not a valid payroll formula');
    return sprintf(_('%s. Payroll formulas use numbers, the payroll variables (BASIC, GROSS, DAYS_WORKED, PAYABLE_DAYS, WORKING_DAYS, DAYS_IN_MONTH, LEAVE_DAYS, PAID_LEAVE_DAYS, ABSENT_DAYS, OVERTIME_HOURS, UNPAID_LEAVE_DAYS, HOURLY_RATE), + - * / and parentheses.'), $why)
        .' '.sprintf(_('A formula that starts with "=" is a Formula Designer formula: it can also use the Payroll fields (Payroll.Basic, Payroll.DaysWorked and the other payroll variables), comparisons, IF, AND, OR, NOT and the functions %s.'),
            implode(', ', hrm_payroll_designer_formula_functions()));
}

/**
 * Decide whether a payroll formula source change is admitted.
 *
 * Unchanged formulas remain usable and may accompany unrelated metadata edits.
 * Clearing a formula is allowed. A new or changed non-empty formula is admitted
 * only when it runs on includes/formula (hrm_payroll_formula_engine_check()),
 * which is how a blocked formula is rewritten (decision D-05).
 *
 * @param string $source
 * @param mixed $old_formula
 * @param mixed $new_formula
 * @return array
 */
function hrm_legacy_formula_change_decision($source, $old_formula, $new_formula) {
    $catalog = hrm_legacy_formula_source_catalog();
    $old = hrm_legacy_formula_normalize($old_formula);
    $new = hrm_legacy_formula_normalize($new_formula);

    $decision = array(
        'allowed' => false,
        'reason' => 'unknown_source',
        'source' => (string)$source,
        'old_hash' => hash('sha256', $old),
        'new_hash' => hash('sha256', $new)
    );
    if (!isset($catalog[$source]))
        return $decision;

    if (hash_equals(hash('sha256', hrm_payroll_formula_typed_text($old)), hash('sha256', hrm_payroll_formula_typed_text($new)))) {
        $decision['allowed'] = true;
        $decision['reason'] = 'unchanged';
        return $decision;
    }
    if ($new === '') {
        $decision['allowed'] = true;
        $decision['reason'] = 'retired';
        return $decision;
    }

    $check = hrm_payroll_formula_engine_check($new);
    if ($check['runnable']) {
        $decision['allowed'] = true;
        $decision['reason'] = $old === '' ? 'new_engine_formula' : 'changed_engine_formula';
        return $decision;
    }
    $decision['reason'] = 'formula_not_runnable';
    $decision['engine_reason'] = $check['reason'];
    return $decision;
}

/**
 * Return a numeric actor id for minimized operational evidence.
 *
 * @return int
 */
function hrm_legacy_formula_actor_id() {
    if (!isset($_SESSION['wa_current_user']) || !is_object($_SESSION['wa_current_user']))
        return 0;
    $user = $_SESSION['wa_current_user'];
    return isset($user->user) && is_numeric($user->user) ? (int)$user->user : 0;
}

/**
 * Return the current numeric company id where available.
 *
 * @return int
 */
function hrm_legacy_formula_company_id() {
    if (!isset($_SESSION['wa_current_user']) || !is_object($_SESSION['wa_current_user']))
        return 0;
    $user = $_SESSION['wa_current_user'];
    if (isset($user->cur_con) && is_numeric($user->cur_con))
        return (int)$user->cur_con;
    return isset($user->company) && is_numeric($user->company) ? (int)$user->company : 0;
}

/**
 * Enforce and log the legacy formula change freeze.
 *
 * Formula text, employee identifiers, account values and amounts are never
 * written to the event. Record identity must be numeric or a numeric-only
 * composite supplied by a trusted database helper.
 *
 * @param string $source
 * @param mixed $record_identity
 * @param mixed $old_formula
 * @param mixed $new_formula
 * @return bool
 */
function hrm_legacy_formula_guard_change($source, $record_identity, $old_formula, $new_formula) {
    $decision = hrm_legacy_formula_change_decision($source, $old_formula, $new_formula);
    $GLOBALS['hrm_legacy_formula_last_decision'] = $decision;
    if (!empty($decision['allowed']))
        return true;

    $safe_identity = preg_replace('/[^0-9:.-]/', '', (string)$record_identity);
    error_log(json_encode(array(
        'contract' => HRM_LEGACY_FORMULA_POLICY_ID,
        'version' => HRM_LEGACY_FORMULA_POLICY_VERSION,
        'action' => 'legacy_formula_change_denied',
        'company' => hrm_legacy_formula_company_id(),
        'actor' => hrm_legacy_formula_actor_id(),
        'source' => isset(hrm_legacy_formula_source_catalog()[$source]) ? $source : 'unknown',
        'record' => $safe_identity,
        'reason' => $decision['reason'],
        'engine_reason' => isset($decision['engine_reason']) ? $decision['engine_reason'] : '',
        'old_hash' => $decision['old_hash'],
        'new_hash' => $decision['new_hash']
    )));
    return false;
}

/**
 * Return the most recent denial as a user message for UI/controller handling; it never contains formula text.
 *
 * @return string
 */
function hrm_legacy_formula_last_error() {
    if (empty($GLOBALS['hrm_legacy_formula_last_decision'])
        || !empty($GLOBALS['hrm_legacy_formula_last_decision']['allowed'])
        || empty($GLOBALS['hrm_legacy_formula_last_decision']['reason']))
        return '';
    $decision = $GLOBALS['hrm_legacy_formula_last_decision'];
    if ($decision['reason'] === 'formula_not_runnable' && !empty($decision['engine_reason']))
        return sprintf(_('The formula was not saved: %s'), hrm_payroll_formula_block_reason_message($decision['engine_reason']));
    return _('The payroll formula change was denied by policy.');
}
