<?php
namespace Notrinos\Payroll;

/** Words for a payroll period that could not be posted or reversed, with the loan or payslip that stopped it. */
final class PostingRefusal
{
	/**
	 * Why an approved payroll period was not posted.
	 *
	 * @param array $posting Result of post_approved_payroll_period()
	 * @param int $period_id Payroll period
	 * @return string
	 */
	public static function posting(array $posting, $period_id)
	{
		$message = isset($posting['message']) ? $posting['message'] : _('The approved payroll period could not be posted.');
		$code = isset($posting['code']) ? $posting['code'] : '';
		// The approval covers the open loans too, so a loan that changed is found before anything is posted.
		$changed = $message === _('The approved payroll evidence has changed. Nothing was posted.');
		if (!$changed && $message !== _('The approved payroll period could not be posted.'))
			return $message;
		$loans = $changed || $code === 'financial_effect_or_reversal_evidence_stage_failed' ? self::changedLoans($period_id) : array();
		if ($loans)
			return $message.' '._('The loan instalments changed after the approval:').' '.implode(' ', $loans).' '
				._('Correct the loan, or cancel the approved payroll and prepare it again.');
		if ($changed)
			return $message.' '._('Cancel the approved payroll and prepare it again.').' '.self::support($code);
		return $message.' '.self::support($code);
	}

	/**
	 * Why a posted payroll period was not reversed.
	 *
	 * @param array $reversal Result of reverse_posted_payroll_period()
	 * @return string
	 */
	public static function reversal(array $reversal)
	{
		$message = isset($reversal['message']) ? $reversal['message'] : _('The posted payroll period could not be reversed.');
		$code = isset($reversal['code']) ? $reversal['code'] : 'reversal_failed';
		if ($message !== _('The posted payroll period could not be reversed.'))
			return $message;
		switch ($code) {
			case 'posted_payslip_not_reversible':
			case 'invalid_posted_payslip_state':
				return $message.' '._('A payslip of this period is already paid or was voided. Void its payment first.');
			case 'loan_repayment_post_state_drift':
			case 'employee_loan_post_state_drift':
				return $message.' '._('A loan changed after this payroll was posted. If a later payroll took an instalment of it, reverse the later payroll first.');
			case 'leave_balance_post_state_drift':
				return $message.' '._('A leave balance changed after this payroll was posted. If a later payroll used it, reverse the later payroll first.');
		}
		return $message.' '.self::support($code);
	}

	/** Code of a cause that has no words here. */
	private static function support($code)
	{
		return $code === '' ? '' : sprintf(_('Code for support: %s'), htmlspecialchars($code, ENT_QUOTES, 'UTF-8'));
	}

	/** One sentence for each person whose open instalments are no longer the approved loan deduction. */
	private static function changedLoans($period_id)
	{
		$period = get_payroll_period($period_id);
		if (!$period)
			return array();
		$from = sql2date($period['from_date']);
		$to = sql2date($period['to_date']);
		$sentences = array();
		$payslips = db_query('SELECT slip.*, TRIM(CONCAT(COALESCE(person.first_name,\'\'),\' \',COALESCE(person.last_name,\'\'))) AS person_name
			FROM '.TB_PREF.'payslips slip LEFT JOIN '.TB_PREF.'employees person ON person.employee_id=slip.employee_id
			WHERE slip.payroll_period_id='.(int)$period_id.' ORDER BY slip.payslip_id', 'could not read the payslips of the period');
		while ($payslip = db_fetch($payslips)) {
			$due = 0.0;
			$numbers = array();
			$instalments = get_due_loan_repayments($payslip['employee_id'], $from, $to);
			while ($instalment = db_fetch($instalments)) {
				$due += (float)$instalment['total_amount'] - (float)$instalment['paid_amount'];
				$numbers[(int)$instalment['loan_id']] = '#'.(int)$instalment['loan_id'];
			}
			$deducted = (float)$payslip['loan_deduction'];
			// A deduction below the instalment is normal when the pay is used up.
			if (abs($due - $deducted) <= 0.000001 || ($due > $deducted && (float)$payslip['net_salary'] <= 0.000001))
				continue;
			$sentences[] = sprintf(_('%s: open instalments %s%s, approved deduction %s.'), $payslip['person_name'], price_format($due),
				$numbers ? ' ('.sprintf(_('loan %s'), implode(', ', $numbers)).')' : '', price_format($deducted));
		}
		return $sentences;
	}
}
