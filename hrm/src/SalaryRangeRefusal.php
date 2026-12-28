<?php
namespace Notrinos\Hrm;

/** Words for a salary range that cannot be saved. */
final class SalaryRangeRefusal
{
	/**
	 * Explain why a salary range was refused.
	 *
	 * @param string|null $code Code of the refusal
	 * @param array $range Entered range, as it was given to hrm_cmp_001_create_salary_range()
	 * @return string
	 */
	public static function text($code, array $range)
	{
		if ($code === 'access_denied')
			return _('Your role cannot manage compensation.');
		if ($code === 'range_predecessor_scope_mismatch')
			return _('This range code already exists for another grade, currency or pay basis. Use the same ones, or a new range code.');
		if ($code === 'range_predecessor_already_superseded')
			return _('Somebody saved a newer version of this range in the meantime. Open the page again.');
		if ($code !== 'range_invalid')
			return sprintf(_('The salary range could not be saved. Code for support: %s'), $code);
		$fields = self::wrongFields($range);
		if ($fields)
			return sprintf(_('Check these fields: %s.'), implode(', ', $fields));
		return _('The minimum must not be above the midpoint, and the midpoint not above the maximum.');
	}

	/** Labels of the fields without a usable value. */
	private static function wrongFields(array $range)
	{
		require_once __DIR__.'/../includes/compensation/hrm_compensation_contract.inc';
		$from = hrm_cmp_001_date($range['effective_from']);
		$to = empty($range['effective_to']) ? null : hrm_cmp_001_date($range['effective_to']);
		$right = array(
			_('Legal Entity ID') => (int)$range['legal_entity_id'] > 0,
			_('Grade ID') => (int)$range['grade_id'] > 0,
			_('Range Code') => hrm_cmp_001_token($range['range_code'], 64) !== false,
			_('Version Token') => hrm_cmp_001_token($range['version_token'], 64) !== false,
			_('Effective From') => $from !== false,
			_('Effective To') => $to === null || ($to !== false && ($from === false || $to >= $from)),
			_('Currency') => hrm_cmp_001_currency($range['currency_code']) !== false,
			_('Pay Basis') => hrm_cmp_001_pay_basis($range['pay_basis']) !== false,
			_('Minimum') => hrm_cmp_001_decimal($range['minimum_amount']) !== false,
			_('Midpoint') => hrm_cmp_001_decimal($range['midpoint_amount']) !== false,
			_('Maximum') => hrm_cmp_001_decimal($range['maximum_amount']) !== false,
			_('Evidence SHA-256') => hrm_cmp_001_sha256($range['source_evidence_sha256']) !== false,
		);
		return array_keys(array_diff($right, array(true)));
	}
}
