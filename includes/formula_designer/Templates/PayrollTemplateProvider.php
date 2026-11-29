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
 * PayrollTemplateProvider — built-in formula templates for the HRM/Payroll module.
 *
 * Each template implements the DesignerTemplateInterface contract so the
 * designer can discover, filter, and insert template formulas.
 *
 * @package FormulaDesigner\Templates
 * @since   2.0.0
 */
class FormulaDesigner_Templates_PayrollTemplateProvider
    implements FormulaDesigner_Contracts_DesignerTemplateInterface
{
    /**
     * Internal template data array.
     *
     * @var array
     */
    private $data = array();

    /**
     * Construct a single payroll template.
     *
     * @param array $data Template metadata array.
     */
    public function __construct(array $data = array())
    {
        $this->data = $data;
    }

    /**
     * Get the unique template identifier.
     *
     * @return string
     */
    public function getId()
    {
        return isset($this->data['id']) ? (string)$this->data['id'] : '';
    }

    /**
     * Get the template formula text (NFX).
     *
     * @return string
     */
    public function getFormula()
    {
        return isset($this->data['formula']) ? (string)$this->data['formula'] : '';
    }

    /**
     * Get template metadata for rendering and filtering.
     *
     * @return array
     */
    public function getMetadata()
    {
        return array(
            'id'          => $this->getId(),
            'module'      => isset($this->data['module']) ? (string)$this->data['module'] : 'hrm',
            'label'       => isset($this->data['label']) ? (string)$this->data['label'] : '',
            'description' => isset($this->data['description']) ? (string)$this->data['description'] : '',
            'formula'     => $this->getFormula(),
            'category'    => isset($this->data['category']) ? (string)$this->data['category'] : 'Payroll',
            'tags'        => isset($this->data['tags']) && is_array($this->data['tags']) ? $this->data['tags'] : array(),
            'difficulty'  => isset($this->data['difficulty']) ? (string)$this->data['difficulty'] : 'beginner',
        );
    }

    // -----------------------------------------------------------------------
    // Static factory: all 10 payroll templates
    // -----------------------------------------------------------------------

    /**
     * Return the complete set of payroll formula templates.
     *
     * Each template uses only what payroll calculates: the Payroll fields of
     * hrm_payroll_designer_formula_fields() and the functions of
     * hrm_payroll_designer_formula_functions() plus IF, AND, OR and NOT
     * (tests/php/test_payroll_designer_formula.php checks each one).
     *
     * @return FormulaDesigner_Templates_PayrollTemplateProvider[]
     */
    public static function all()
    {
        return array(
            // 1. Daily Basic Salary
            new self(array(
                'id'          => 'payroll.basic_salary_calc',
                'module'      => 'hrm',
                'label'       => 'Daily Basic Salary',
                'description' => 'Calculate the daily basic salary: basic salary divided by the working days of the period.',
                'formula'     => 'ROUND(Payroll.Basic / Payroll.WorkingDays, 2)',
                'category'    => 'Salary Components',
                'tags'        => array('salary', 'basic', 'daily'),
                'difficulty'  => 'beginner',
            )),

            // 2. Full Attendance Bonus
            new self(array(
                'id'          => 'payroll.full_attendance_bonus',
                'module'      => 'hrm',
                'label'       => 'Full Attendance Bonus',
                'description' => 'Pay a fixed bonus of 500 when the employee has no absent or unpaid leave days in the period.',
                'formula'     => 'IF(Payroll.AbsentDays + Payroll.UnpaidLeaveDays > 0, 0, 500)',
                'category'    => 'Bonus',
                'tags'        => array('attendance', 'bonus', 'condition'),
                'difficulty'  => 'intermediate',
            )),

            // 3. Overtime Pay
            new self(array(
                'id'          => 'payroll.overtime_pay',
                'module'      => 'hrm',
                'label'       => 'Overtime Pay',
                'description' => 'Calculate overtime pay: hourly rate × 1.5 × overtime hours.',
                'formula'     => 'ROUND(Payroll.HourlyRate * 1.5 * Payroll.OvertimeHours, 2)',
                'category'    => 'Salary Components',
                'tags'        => array('overtime', 'hourly', 'rate'),
                'difficulty'  => 'beginner',
            )),

            // 4. Absent Deduction
            new self(array(
                'id'          => 'payroll.absent_deduction',
                'module'      => 'hrm',
                'label'       => 'Absent Deduction (Pro-Rata)',
                'description' => 'Deduct salary proportionally for absent days.',
                'formula'     => 'ROUND(Payroll.Basic / Payroll.WorkingDays * Payroll.AbsentDays, 2)',
                'category'    => 'Deductions',
                'tags'        => array('absent', 'deduction', 'pro-rata'),
                'difficulty'  => 'beginner',
            )),

            // 5. Unpaid Leave Deduction
            new self(array(
                'id'          => 'payroll.unpaid_leave_deduction',
                'module'      => 'hrm',
                'label'       => 'Unpaid Leave Deduction',
                'description' => 'Deduct the daily basic salary for each unpaid leave day in the period.',
                'formula'     => 'ROUND(Payroll.Basic / Payroll.WorkingDays * Payroll.UnpaidLeaveDays, 2)',
                'category'    => 'Leave',
                'tags'        => array('leave', 'unpaid', 'deduction', 'daily'),
                'difficulty'  => 'beginner',
            )),

            // 6. Housing Allowance
            new self(array(
                'id'          => 'payroll.housing_allowance',
                'module'      => 'hrm',
                'label'       => 'Housing Allowance (Percentage of Basic)',
                'description' => 'Pay a housing allowance of 25% of the basic salary; change 0.25 to your rate.',
                'formula'     => 'ROUND(Payroll.Basic * 0.25, 2)',
                'category'    => 'Salary Components',
                'tags'        => array('housing', 'allowance', 'percentage'),
                'difficulty'  => 'beginner',
            )),

            // 7. Flat Rate Tax
            new self(array(
                'id'          => 'payroll.monthly_tax_flat',
                'module'      => 'hrm',
                'label'       => 'Monthly Tax (Flat Rate)',
                'description' => 'Calculate a simple monthly tax of 10% of the gross salary; change 0.10 to your rate.',
                'formula'     => 'ROUND(Payroll.Gross * 0.10, 2)',
                'category'    => 'Tax',
                'tags'        => array('tax', 'flat', 'monthly'),
                'difficulty'  => 'beginner',
            )),

            // 8. Employer Contribution
            new self(array(
                'id'          => 'payroll.employer_contribution',
                'module'      => 'hrm',
                'label'       => 'Employer Contribution (Percentage of Basic)',
                'description' => 'Calculate an employer contribution of 13% of the basic salary; change 0.13 to your rate.',
                'formula'     => 'ROUND(Payroll.Basic * 0.13, 2)',
                'category'    => 'Contributions',
                'tags'        => array('employer', 'contribution', 'provident'),
                'difficulty'  => 'beginner',
            )),

            // 9. Bonus Calculation
            new self(array(
                'id'          => 'payroll.annual_bonus',
                'module'      => 'hrm',
                'label'       => 'Annual Bonus (Percentage of Basic)',
                'description' => 'Calculate an annual bonus of 150% of the basic salary; change 1.5 to your rate.',
                'formula'     => 'ROUND(Payroll.Basic * 1.5, 2)',
                'category'    => 'Bonus',
                'tags'        => array('bonus', 'annual', 'percentage'),
                'difficulty'  => 'intermediate',
            )),

            // 10. Prorated Salary (Mid-Month Joining)
            new self(array(
                'id'          => 'payroll.prorated_salary',
                'module'      => 'hrm',
                'label'       => 'Prorated Salary (Mid-Month Join)',
                'description' => 'Calculate the salary for a partial month from the days worked.',
                'formula'     => 'ROUND(Payroll.Basic / Payroll.DaysInMonth * Payroll.DaysWorked, 2)',
                'category'    => 'Salary Components',
                'tags'        => array('prorated', 'join', 'partial', 'month'),
                'difficulty'  => 'beginner',
            )),
        );
    }
}
