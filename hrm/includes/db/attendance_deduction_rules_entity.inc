<?php
/**
 * Entity class for attendance_deduction_rules.
 *
 * Single-table CRUD via static API: ::find(), ::all(), ::create(), ::modify(), ::remove().
 * PK: rule_id (int), fields match the actual DB schema.
 */
include_once($path_to_root . '/includes/db/class.entity.inc');
include_once($path_to_root . '/hrm/includes/hrm_constants.inc');

class attendance_deduction_rules_entity extends Entity {
	function __construct() {
		parent::__construct(
			'attendance_deduction_rules',
			array('rule_id', 'rule_type', 'from_value', 'to_value',
				'deduction_rate', 'day_of_week', 'work_hours', 'inactive'),
			'rule_id'
		);
	}

	/**
	 * Days of salary to deduct for absences: the rates of all absence rules that include the number of days, or the
	 * absence itself when no rule does. Nobody loses pay without an absence, and a rate of zero deducts nothing.
	 *
	 * @param float $absence_days
	 * @param array $rules Active rules, where an upper limit of zero means no limit
	 * @return float
	 */
	static function deduction_days($absence_days, array $rules) {
		if ($absence_days <= 0)
			return 0.0;
		$days = null;
		foreach ($rules as $rule) {
			if ((int)$rule['rule_type'] === HRM_DEDTYPE_ABSENCE && $absence_days >= (float)$rule['from_value']
				&& ((float)$rule['to_value'] <= 0 || $absence_days <= (float)$rule['to_value']))
				$days += (float)$rule['deduction_rate'];
		}
		return $days === null ? (float)$absence_days : $days;
	}

	/**
	 * Why an absence rule from one number of days to another cannot be saved, or an empty string. Rules that share a
	 * number of days would both deduct.
	 *
	 * @param float $from
	 * @param float $to Zero for no limit
	 * @param int|string $rule_id The rule that is changed, or empty for a new one
	 * @return string
	 */
	static function range_refusal($from, $to, $rule_id = '') {
		if ($to > 0 && $to < $from)
			return _('To value cannot be less than from value.');
		$result = db_query("SELECT rule_id, from_value, to_value FROM ".TB_PREF."attendance_deduction_rules
			WHERE inactive = 0 AND rule_type = ".HRM_DEDTYPE_ABSENCE." AND rule_id <> ".(int)$rule_id
			." AND (to_value <= 0 OR to_value >= ".(float)$from.")".($to > 0 ? " AND from_value <= ".(float)$to : ''),
			'Could not compare attendance deduction rules');
		$other = db_fetch_assoc($result);
		return $other ? sprintf(_('Rule %d already applies to some of these days. Both would be deducted.'), $other['rule_id']) : '';
	}
}
