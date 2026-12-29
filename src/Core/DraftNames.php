<?php
namespace Notrinos\Core;

/**
 * Names for the numbers that a waiting document keeps, so that the approver reads who and what the request is about.
 */
final class DraftNames
{
	/** Fields that only the program needs: record numbers of the request itself and check values. */
	private static $internal = array('lifecycle_command_id', 'command_row_version', 'worker_id', 'employment_id', 'assignment_id', 'salary_row_id');

	/**
	 * How a saved field is shown.
	 *
	 * @param string $field Name of the field
	 * @param mixed $value Saved value
	 * @param bool $may_name Whether the reader takes part in the approval and may see the name of the employee
	 * @return array|bool Label and text, false when the field is left out, or true when it is shown as it is
	 */
	public static function field($field, $value, $may_name)
	{
		if (in_array($field, self::$internal, true) || preg_match('/_(hash|fingerprint)$/', $field))
			return false;
		if ($field === 'employee_number' || $field === 'manager_employee_number') {
			$label = $field === 'employee_number' ? _('Employee') : _('Manager');
			return array($label, (int)$value > 0 ? self::employee((int)$value, $may_name) : '-');
		}
		if (is_string($value) && (preg_match('/_date$/', $field) || in_array($field, array('period_from', 'period_to'), true)) && preg_match('/^\d{4}-\d\d-\d\d$/', $value))
			return array(self::dateLabel($field), sql2date($value));
		$source = self::source($field);
		if (!$source)
			return true;
		$name = (int)$value > 0 ? self::name($field, $value) : '';
		// A record that was deleted in the meantime keeps its number.
		return array($source[0], $name !== '' ? $name : ((int)$value > 0 ? '#'.(int)$value : '-'));
	}

	/**
	 * Name of the record behind a saved number.
	 *
	 * @param string $field Name of the field
	 * @param mixed $value Saved number or code
	 * @return string Name, or an empty string when there is none
	 */
	public static function name($field, $value)
	{
		$source = self::source($field);
		if (!$source || (string)$value === '' || (string)$value === '0')
			return '';
		$row = db_fetch_row(db_query('SELECT '.$source[3].' FROM '.TB_PREF.$source[1].' WHERE '.$source[2].'='.db_escape($value),
			'could not read the name of a waiting document'));
		return $row ? (string)$row[0] : '';
	}

	/** Label, table, number and name of the record behind a field, or null. */
	private static function source($field)
	{
		switch ($field) {
			case 'new_department_id': return array(_('New Department'), 'departments', 'department_id', 'department_name');
			case 'new_position_id': return array(_('New Position'), 'positions', 'position_id', 'position_name');
			case 'new_grade_id': return array(_('New Grade'), 'pay_grades', 'grade_id', 'grade_name');
			case 'new_job_id': return array(_('New Job'), 'hrm_jobs', 'job_id', 'job_name');
			case 'new_work_location_id': return array(_('New Work Location'), 'hrm_work_locations', 'work_location_id', 'work_location_name');
			case 'course_id': return array(_('Course'), 'training_courses', 'course_id', 'course_name');
			case 'basic_element_id': return array(_('Pay Element'), 'pay_elements', 'element_id', 'element_name');
			case 'serial_id': return array(_('Serial Number'), 'serial_numbers', 'id', 'serial_no');
			case 'batch_id': return array(_('Batch / Lot'), 'stock_batches', 'id', 'batch_no');
			case 'from_bin_id': return array(_('Source Bin'), 'wh_locations', 'loc_id', 'loc_code');
			case 'scrap_loc_id': return array(_('Scrap Bin'), 'wh_locations', 'loc_id', 'loc_code');
			case 'loc_code': return array(_('Warehouse'), 'locations', 'loc_code', 'location_name');
		}
		return null;
	}

	/** Training status labels shared by entry, history and approval. */
	public static function trainingStatuses()
	{
		return array(0 => _('Planned'), 1 => _('In Progress'), 2 => _('Completed'), 3 => _('Cancelled'));
	}

	/** Label of a date field. */
	private static function dateLabel($field)
	{
		switch ($field) {
			case 'period_from': return _('Period From');
			case 'period_to': return _('Period To');
			case 'effective_date': return _('Effective Date');
			case 'training_date': return _('Training Date');
			case 'completion_date': return _('Completion Date');
		}
		return ucwords(str_replace('_', ' ', $field));
	}

	/** Code and name of an employee, as the leave and overtime approvals show them. The number is the one of the record. */
	private static function employee($number, $may_name)
	{
		$record = db_fetch(db_query('SELECT employee_id FROM '.TB_PREF.'employees WHERE employee_number='.(int)$number, 'could not read the employee of a waiting document'));
		if (!$record)
			return '#'.(int)$number;
		return $may_name && module_installed('hrm') ? \Notrinos\Hrm\EmployeeNames::withCode($record['employee_id']) : (string)$record['employee_id'];
	}
}
