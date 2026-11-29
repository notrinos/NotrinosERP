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

/**
 * HRM Module Formula Provider.
 *
 * Registers the payroll fields (Payroll.* namespace), the payroll
 * templates and the payroll palette limits with the Visual Formula
 * Designer via the provider bridge. The 'hrm' designer is used by the
 * payroll formula pages, so it offers only what payroll calculates.
 *
 * This file is auto-discovered by {@see formula_designer_autodiscover_providers()}
 * when the designer bootstrap loads during a full NotrinosERP session.
 *
 * @package HRM
 * @since   2.0.0
 */

// ---------------------------------------------------------------------------
// Field provider registration
// ---------------------------------------------------------------------------

/**
 * Register HRM fields with the designer field registry.
 *
 * Called by {@see formula_designer_invoke_field_providers()} when the
 * designer builds its field palette for the 'hrm' module.
 *
 * @param FormulaDesigner_Registry_DesignerFieldRegistry $registry
 * @param string                                         $module
 * @return void
 */
function hrm_formula_designer_register_fields(
    FormulaDesigner_Registry_DesignerFieldRegistry $registry,
    $module
) {
    if ($module !== 'hrm') {
        return;
    }

    // Only the fields payroll calculates for every payslip (hrm_payroll_designer_formula_fields()): a payroll
    // formula naming any other field is refused on save and by payroll, so the palette does not offer one.
    $fields = array(
        array('namespace' => 'Payroll',  'name' => 'Basic',           'label' => 'Basic Salary',            'type' => 'number',  'description' => 'Basic salary of the employee for the period (BASIC).'),
        array('namespace' => 'Payroll',  'name' => 'Gross',           'label' => 'Gross Salary',            'type' => 'number',  'description' => 'Gross salary of the employee for the period (GROSS).'),
        array('namespace' => 'Payroll',  'name' => 'DaysWorked',      'label' => 'Days Worked',             'type' => 'number',  'description' => 'Days worked in the period (DAYS_WORKED).'),
        array('namespace' => 'Payroll',  'name' => 'PayableDays',     'label' => 'Payable Days',            'type' => 'number',  'description' => 'Payable days in the period (PAYABLE_DAYS).'),
        array('namespace' => 'Payroll',  'name' => 'WorkingDays',     'label' => 'Working Days',            'type' => 'number',  'description' => 'Configured working days in the period (WORKING_DAYS).'),
        array('namespace' => 'Payroll',  'name' => 'DaysInMonth',     'label' => 'Days In Month',           'type' => 'number',  'description' => 'Days in the month of the period (DAYS_IN_MONTH).'),
        array('namespace' => 'Payroll',  'name' => 'LeaveDays',       'label' => 'Leave Days',              'type' => 'number',  'description' => 'Leave days taken in the period (LEAVE_DAYS).'),
        array('namespace' => 'Payroll',  'name' => 'PaidLeaveDays',   'label' => 'Paid Leave Days',         'type' => 'number',  'description' => 'Paid leave days in the period (PAID_LEAVE_DAYS).'),
        array('namespace' => 'Payroll',  'name' => 'AbsentDays',      'label' => 'Absent Days',             'type' => 'number',  'description' => 'Absent days in the period (ABSENT_DAYS).'),
        array('namespace' => 'Payroll',  'name' => 'OvertimeHours',   'label' => 'Overtime Hours',          'type' => 'number',  'description' => 'Overtime hours worked in the period (OVERTIME_HOURS).'),
        array('namespace' => 'Payroll',  'name' => 'UnpaidLeaveDays', 'label' => 'Unpaid Leave Days',       'type' => 'number',  'description' => 'Unpaid leave days in the period (UNPAID_LEAVE_DAYS).'),
        array('namespace' => 'Payroll',  'name' => 'HourlyRate',      'label' => 'Hourly Rate',             'type' => 'number',  'description' => 'Hourly rate calculated from the basic salary (HOURLY_RATE).'),
    );

    foreach ($fields as $field) {
        if (!$registry->has($field['namespace'] . '.' . $field['name'])) {
            $registry->register(new FormulaDesigner_Registry_DesignerFieldMetadata($field));
        }
    }
}

// ---------------------------------------------------------------------------
// Template provider registration
// ---------------------------------------------------------------------------

/**
 * Register HRM templates with the designer template registry.
 *
 * Called by {@see formula_designer_invoke_template_providers()} when the
 * designer builds its template browser for the 'hrm' module.
 *
 * @param FormulaDesigner_Registry_DesignerTemplateRegistry $registry
 * @param string                                            $module
 * @return void
 */
function hrm_formula_designer_register_templates(
    FormulaDesigner_Registry_DesignerTemplateRegistry $registry,
    $module
) {
    if ($module !== 'hrm') {
        return;
    }

    // Delegate to PayrollTemplateProvider, whose templates payroll can calculate.
    if (class_exists('FormulaDesigner_Templates_PayrollTemplateProvider')) {
        $templates = FormulaDesigner_Templates_PayrollTemplateProvider::all();
        foreach ($templates as $template) {
            if (!$registry->has($template->getId())) {
                $registry->register($template);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Palette limits
// ---------------------------------------------------------------------------

/**
 * Return what the 'hrm' designer palette may offer: the Payroll field namespace and the functions a payroll formula
 * may call (hrm_payroll_designer_formula_functions() plus IF, AND, OR and NOT). Other fields and functions are
 * refused on save and by payroll, so the palette does not offer them.
 *
 * Called by DesignerFacade when it builds the field and function palettes.
 *
 * @param string $module
 * @return array namespaces (string[]) and functions (string[]); empty array for other modules.
 */
function hrm_formula_designer_palette_limits($module)
{
    if ($module !== 'hrm') {
        return array();
    }

    require_once dirname(__FILE__) . '/payroll_formula_policy.inc';

    return array(
        'namespaces' => array('Payroll'),
        'functions'  => array_merge(hrm_payroll_designer_formula_functions(), array('IF', 'AND', 'OR', 'NOT')),
    );
}

// ---------------------------------------------------------------------------
// Provider registration with the designer bridge
// ---------------------------------------------------------------------------

// Register field provider callback
if (!isset($GLOBALS['formula_designer_provider_fields'])) {
    $GLOBALS['formula_designer_provider_fields'] = array();
}
$GLOBALS['formula_designer_provider_fields']['hrm'][] = 'hrm_formula_designer_register_fields';

// Register template provider callback
if (!isset($GLOBALS['formula_designer_provider_templates'])) {
    $GLOBALS['formula_designer_provider_templates'] = array();
}
$GLOBALS['formula_designer_provider_templates']['hrm'][] = 'hrm_formula_designer_register_templates';

// Register palette limit callback
if (!isset($GLOBALS['formula_designer_provider_palette_limits'])) {
    $GLOBALS['formula_designer_provider_palette_limits'] = array();
}
$GLOBALS['formula_designer_provider_palette_limits']['hrm'][] = 'hrm_formula_designer_palette_limits';

// Also tell the bridge where this file lives
if (function_exists('formula_designer_register_provider')) {
    $provider_file = __FILE__;
    if (!defined('FORMULA_DESIGNER_PROVIDER_TYPE_FIELDS')) {
        require_once dirname(dirname(dirname(__FILE__)))
            . '/includes/formula_designer/designer_bootstrap.inc';
    }
    formula_designer_register_provider(
        FORMULA_DESIGNER_PROVIDER_TYPE_FIELDS,
        'hrm',
        $provider_file
    );
    formula_designer_register_provider(
        FORMULA_DESIGNER_PROVIDER_TYPE_TEMPLATES,
        'hrm',
        $provider_file
    );
}
