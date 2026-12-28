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

include_once($path_to_root.'/includes/ui/items_cart.inc');
include_once($path_to_root.'/hrm/includes/db/pay_native_classification_validation_db.inc');
require_once(__DIR__.'/hrm_constants.inc');

/**
 * HRM transaction cart.
 *
 * Extends core `items_cart` to reuse built-in GL line operations and provides
 * employee-aware posting for HRM transactions.
 */
class hrm_cart extends items_cart {
	/** @var string */
	public $employee_id = '';

	/** @var string */
	public $employee_name = '';

	/** @var payslip_doc|null */
	public $payslip_preview = null;

	/** @var string */
	public $Comments = '';

	/** @var int */
	public $trans_no = 0;

	/** @var mixed */
	public $cash_account;

	/**
	 * Constructor.
	 *
	 * @param int $type
	 * @param int $trans_no
	 */
	function __construct($type, $trans_no=0) {
		parent::__construct($type, $trans_no);
		$this->trans_no = $trans_no;
		$this->order_id = $trans_no;
	}

	/**
	 * Backward compatible element getter.
	 *
	 * @return array
	 */
	function get_elements() {
		return $this->line_items;
	}

	/**
	 * Set employee context for sub-ledger posting.
	 *
	 * @param int $employee_id
	 * @param string $employee_name
	 * @return void
	 */
	function set_employee($employee_id, $employee_name) {
		$this->employee_id = (string)$employee_id;
		$this->employee_name = $employee_name;
	}

	/**
	 * Write GL entries and force employee person type for HRM transactions.
	 *
	 * @param bool $check_balance
	 * @return int
	 */
	function write_gl($check_balance=true) {
		$journal_id = 0;
		$trans_no = $this->trans_no ? $this->trans_no : $this->order_id;

		// DIM-PAY-002: admit every native classification before the first row is written; an invalid or closed target refuses the
		// whole payroll cart and generated lines stay an explicit 0/0 (never an employee or department default).
		pay_native_classification_cart_require($this->gl_items);

		foreach ($this->gl_items as $line) {
			$line_date = isset($line->date) && $line->date ? $line->date : $this->tran_date;
			$journal_id += add_gl_trans(
				$this->trans_type,
				$trans_no,
				$line_date,
				$line->code_id,
				$line->dimension_id,
				$line->dimension2_id,
				$line->reference,
				$line->amount,
				null,
				PT_EMPLOYEE,
				$this->employee_id
			);
		}

		return $journal_id;
	}
}

/**
 * Payroll calculation document.
 *
 * Holds all calculated values and line details for one employee payslip.
 */
class payslip_doc {
	/** @var int */
	public $payslip_id = 0;

	/** @var int */
	public $payroll_period_id = 0;

	/** @var int */
	public $employee_id = 0;

	/** @var array */
	public $employee = array();

	/** @var string */
	public $from_date = '';

	/** @var string */
	public $to_date = '';

	/** @var string */
	public $tran_date = '';

	/** @var string */
	public $reference = '';

	/** @var int */
	public $gl_trans_no = 0;

	/** @var string */
	public $comments = '';

	/** @var float */
	public $basic_salary = 0;

	/** @var float */
	public $total_earnings = 0;

	/** @var float */
	public $gross_salary = 0;

	/** @var float */
	public $total_deductions = 0;

	/** @var float */
	public $net_salary = 0;

	/** @var float */
	public $employer_contributions = 0;

	/** @var float */
	public $total_cost = 0;

	/** @var float */
	public $working_days = 0;

	/** @var float */
	public $worked_days = 0;

	/** @var float */
	public $overtime_hours = 0;

	/** @var float */
	public $leave_days = 0;

	/** @var float */
	public $paid_leave_days = 0;

	/** @var float */
	public $unpaid_leave_days = 0;

	/** @var float */
	public $payable_days = 0;

	/** @var float */
	public $absent_days = 0;

	/** @var float */
	public $extra_absent_days = 0;

	/** @var float */
	public $regular_hours = 0;

	/** @var float */
	public $loan_deduction = 0;

	/** @var string */
	public $currency_code = '';

	/** @var float */
	public $exchange_rate = 1;

	/** @var float */
	public $net_salary_home = 0;

	/** @var array */
	public $lines = array();

	/** @var array */
	public $gl_entries = array();

	/** @var array */
	public $leave_breakdown = array();

	/** @var array */
	public $overtime_breakdown = array();

	/**
	 * Add one payslip element line.
	 *
	 * @param int $element_id
	 * @param string $element_name
	 * @param int $element_category
	 * @param bool $is_deduction
	 * @param int $amount_type
	 * @param float $base_amount
	 * @param float $rate
	 * @param float $calculated_amount
	 * @param float $final_amount
	 * @param string $account_code
	 * @param string|null $formula_used
	 * @param bool $is_taxable
	 * @param int $display_order  Render/sort order; lower values appear first.
	 *                            See {@see payslip_line::$display_order} for
	 *                            standard position assignments.
	 * @return void
	 */
	function add_line($element_id, $element_name, $element_category,
		$is_deduction, $amount_type, $base_amount, $rate,
		$calculated_amount, $final_amount, $account_code,
		$formula_used=null, $is_taxable=true, $display_order=0) {
		$this->lines[] = new payslip_line(
			$element_id,
			$element_name,
			$element_category,
			$is_deduction,
			$amount_type,
			$base_amount,
			$rate,
			$calculated_amount,
			$final_amount,
			$account_code,
			$formula_used,
			$is_taxable,
			$display_order
		);
	}

	/**
	 * Get only earning lines.
	 *
	 * @return array
	 */
	function get_earnings() {
		$earnings = array();
		foreach ($this->lines as $line) {
			if (!$line->is_deduction)
				$earnings[] = $line;
		}
		return $earnings;
	}

	/**
	 * Get only deduction lines.
	 *
	 * @return array
	 */
	function get_deductions() {
		$deductions = array();
		foreach ($this->lines as $line) {
			if ($line->is_deduction)
				$deductions[] = $line;
		}
		return $deductions;
	}

	/**
	 * Recalculate aggregate totals from current lines.
	 *
	 * @return void
	 */
	function recalculate_totals() {
		$this->total_earnings = 0;
		$this->total_deductions = 0;
		$basic_category = defined('HRM_ELEM_BASIC') ? HRM_ELEM_BASIC : 1;
		$basic_lines_total = 0;

		foreach ($this->lines as $line) {
			if (\Notrinos\Payroll\EmployerContribution::isLine($line))
				continue; // a cost of the employer, not part of the pay
			if ($line->is_deduction)
				$this->total_deductions += $line->final_amount;
			elseif ((int)$line->element_category === (int)$basic_category)
				$basic_lines_total += $line->final_amount;
			else
				$this->total_earnings += $line->final_amount;
		}

		if ((float)$this->basic_salary == 0 && $basic_lines_total != 0)
			$this->basic_salary = $basic_lines_total;

		$this->gross_salary = $this->basic_salary + $this->total_earnings;
		$this->net_salary = $this->gross_salary - $this->total_deductions;
		if (abs($this->net_salary) < 0.000001) // no rest of the calculation when the deductions use up the pay
			$this->net_salary = 0;
		$this->total_cost = $this->net_salary + $this->employer_contributions;
		$this->net_salary_home = $this->exchange_rate > 0 ? ($this->net_salary * $this->exchange_rate) : $this->net_salary;
	}
}

/**
 * Single payslip element row.
 */
class payslip_line {
	/** @var int */
	public $element_id;

	/** @var string */
	public $element_name;

	/** @var int */
	public $element_category;

	/** @var bool */
	public $is_deduction;

	/** @var int */
	public $amount_type;

	/** @var float */
	public $base_amount;

	/** @var float */
	public $rate;

	/** @var float */
	public $calculated_amount;

	/** @var float */
	public $final_amount;

	/** @var string */
	public $account_code;

	/** @var string|null */
	public $formula_used;

	/** @var bool */
	public $is_taxable;

	/**
	 * Display/sort order for the payslip line item.
	 *
	 * Controls the sequence in which payslip element rows are rendered
	 * on the payslip view, report, and PDF output. Lower values appear
	 * first. Standard position assignments:
	 *   - 1xxx: Earning elements (salary, allowances, overtime)
	 *   - 9xxx: Deduction elements (attendance deductions, tax, statutory, loan)
	 *
	 * This value is set by the caller during line construction and is
	 * not auto-computed. The payslip detail table stores it as
	 * `display_order` for consistent ordering across all output formats.
	 *
	 * @var int
	 */
	public $display_order;

	/**
	 * Constructor.
	 *
	 * @param int $element_id
	 * @param string $element_name
	 * @param int $element_category
	 * @param bool $is_deduction
	 * @param int $amount_type
	 * @param float $base_amount
	 * @param float $rate
	 * @param float $calculated_amount
	 * @param float $final_amount
	 * @param string $account_code
	 * @param string|null $formula_used
	 * @param bool $is_taxable
	 * @param int $display_order  Render/sort order. See {@see payslip_line::$display_order}
	 *                            for position convention.
	 */
	function __construct($element_id, $element_name, $element_category,
		$is_deduction, $amount_type, $base_amount, $rate,
		$calculated_amount, $final_amount, $account_code,
		$formula_used=null, $is_taxable=true, $display_order=0) {
		$this->element_id = (int)$element_id;
		$this->element_name = $element_name;
		$this->element_category = (int)$element_category;
		$this->is_deduction = (bool)$is_deduction;
		$this->amount_type = (int)$amount_type;
		$this->base_amount = (float)$base_amount;
		$this->rate = (float)$rate;
		$this->calculated_amount = (float)$calculated_amount;
		$this->final_amount = (float)$final_amount;
		$this->account_code = $account_code;
		$this->formula_used = $formula_used;
		$this->is_taxable = (bool)$is_taxable;
		$this->display_order = (int)$display_order;
	}
}
