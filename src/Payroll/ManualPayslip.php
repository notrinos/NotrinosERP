<?php
namespace Notrinos\Payroll;

use Notrinos\Core\WaitingDocument;

/** A payslip that is entered by hand and waits for approval. Payslips of a payroll period wait with their period. */
final class ManualPayslip
{
	/**
	 * A calculated manual payslip as it waits for approval.
	 *
	 * @param payslip_doc $payslip Calculated payslip
	 * @return array Data for the approval draft
	 */
	public static function fromPayslip($payslip)
	{
		$data = array(
			'employee_id' => $payslip->employee_id,
			'employee_name' => trim(($payslip->employee['first_name'] ?? '').' '.($payslip->employee['last_name'] ?? '')) ?: $payslip->employee_id,
			'from_date' => $payslip->from_date,
			'to_date' => $payslip->to_date,
			'tran_date' => $payslip->tran_date,
			'reference' => $payslip->reference,
			'comments' => $payslip->comments,
			'amounts' => self::amounts($payslip),
		);
		return WaitingDocument::saveDates($data, array('from_date', 'to_date', 'tran_date'));
	}

	/** Amounts that the approver sees and that must still be the same when the payslip is posted. */
	private static function amounts($payslip)
	{
		$amounts = array();
		foreach (array('gross_salary', 'total_deductions', 'net_salary', 'employer_contributions', 'total_cost', 'loan_deduction') as $field)
			$amounts[$field] = round((float)$payslip->$field, user_price_dec());
		return $amounts;
	}

	/**
	 * Post an approved manual payslip. It is calculated again, and refused when the result is no longer what was approved.
	 *
	 * @param array $draft_data Saved payslip
	 * @param int $reserved_trans_no Reserved number
	 * @param int $draft_id Approval draft
	 * @return int|false Payslip transaction number
	 */
	public static function post($draft_data, $reserved_trans_no, $draft_id)
	{
		global $path_to_root;
		include_once($path_to_root . '/hrm/includes/hrm_class.inc');
		include_once($path_to_root . '/hrm/includes/db/payslip_db.inc');
		include_once($path_to_root . '/hrm/includes/db/employee_db.inc');
		include_once($path_to_root . '/hrm/includes/payroll_engine.inc');

		$draft_data = WaitingDocument::restoreDates($draft_data);
		if (!WaitingDocument::dateIsOpen($draft_data['tran_date']))
			return false;
		$existing = get_overlapping_payslip($draft_data['employee_id'], $draft_data['from_date'], $draft_data['to_date']);
		if ($existing)
			return WaitingDocument::refuse(sprintf(_('This employee already has payslip #%d for a part of this period.'), $existing['payslip_id']));
		$employee = get_employee_by_code($draft_data['employee_id']);
		if (!$employee)
			return WaitingDocument::refuse(_('Selected employee was not found.'));
		$payslip = self::calculateAgain($employee, $draft_data['from_date'], $draft_data['to_date']);
		if (!$payslip)
			return false;
		if (self::amounts($payslip) != $draft_data['amounts'])
			return WaitingDocument::refuse(_('The calculated amounts changed while this payslip waited. Reject it, so that it can be calculated again.'));
		$payslip->tran_date = $draft_data['tran_date'];
		$payslip->comments = $draft_data['comments'];
		$payslip->reference = WaitingDocument::reference(ST_PAYSLIP, $draft_data['reference'], $draft_data['tran_date']);
		$number = post_payslip_to_gl($payslip);
		return $number ? (int)$number : false;
	}

	/**
	 * Calculate the payslip inside the transaction that posts it.
	 *
	 * The calculation itself writes nothing, exactly as in calculate_employee_payslip_read_only(), which the entry page
	 * uses and which cannot run inside a transaction.
	 *
	 * @param array $employee Employee row
	 * @param string $from_date First day
	 * @param string $to_date Last day
	 * @return payslip_doc|false
	 */
	private static function calculateAgain($employee, $from_date, $to_date)
	{
		$components = PartMonth::salaryComponents($employee, date2sql($from_date), date2sql($to_date));
		$GLOBALS['hrm_payroll_calculation_read_only_depth'] = ($GLOBALS['hrm_payroll_calculation_read_only_depth'] ?? 0) + 1;
		try {
			$readiness = payroll_suspension_readiness_for_update($employee, $from_date, $to_date);
			if (is_array($readiness)) {
				$GLOBALS['hrm_payroll_suspension_readiness_last_result'] = $readiness;
				if (empty($readiness['can_use_legacy_calculation']))
					return WaitingDocument::refuse(payroll_suspension_readiness_denial_message($readiness) ?: _('Could not calculate payslip.'));
			}
			return calculate_employee_payslip($employee, $from_date, $to_date, 0, array('salary_components' => array($employee['employee_id'] => $components)))
				?: WaitingDocument::refuse(_('Could not calculate payslip.'));
		} catch (\payroll_formula_blocked_exception $refusal) {
			return WaitingDocument::refuse($refusal->getMessage());
		} finally {
			$GLOBALS['hrm_payroll_calculation_read_only_depth']--;
		}
	}

	/** Cost of a saved manual payslip. */
	public static function amount($draft_data)
	{
		return max((float)$draft_data['amounts']['total_cost'], (float)$draft_data['amounts']['gross_salary']);
	}

	/** Render a saved manual payslip for the approver. */
	public static function show($draft_data)
	{
		$draft_data = WaitingDocument::restoreDates($draft_data);
		return WaitingDocument::fieldsView(array(
			array(_('Employee'), $draft_data['employee_id'].' '.$draft_data['employee_name']),
			array(_('From'), $draft_data['from_date']),
			array(_('To'), $draft_data['to_date']),
			array(_('Posting Date'), $draft_data['tran_date']),
			array(_('Reference'), $draft_data['reference']),
			array(_('Gross Salary'), price_format($draft_data['amounts']['gross_salary'])),
			array(_('Total Deductions'), price_format($draft_data['amounts']['total_deductions'])),
			array(_('Net Salary'), price_format($draft_data['amounts']['net_salary'])),
			array(_('Employer Contributions'), price_format($draft_data['amounts']['employer_contributions'])),
			array(_('Comments'), $draft_data['comments']),
		));
	}
}
