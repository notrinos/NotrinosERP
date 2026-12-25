<?php
/**
 * Entity class for work_shifts.
 *
 * Single-table CRUD via static API: ::find(), ::all(), ::create(), ::modify(), ::remove().
 */
include_once($path_to_root . '/includes/db/class.entity.inc');

class work_shifts_entity extends Entity {
	function __construct() {
		parent::__construct(
			'work_shifts',
			array(
				'shift_id',
				'shift_name',
				'start_time',
				'end_time',
				'break_duration',
				'work_hours',
				'is_night_shift',
				'inactive'
			),
			'shift_id'
		);
	}
}

/**
 * Read a time of day as HH:MM or HH:MM:SS.
 *
 * @param mixed $value
 * @return int|false Seconds after midnight
 */
function work_shift_time_seconds($value) {
	if (!preg_match('/^([01]?\d|2[0-3]):([0-5]\d)(?::([0-5]\d))?$/D', trim((string)$value), $part))
		return false;

	return (int)$part[1] * 3600 + (int)$part[2] * 60 + (isset($part[3]) ? (int)$part[3] : 0);
}

/**
 * Explain why the hours of a shift do not fit its times. A shift that ends at or before its start ends on the next day.
 *
 * @param mixed $start_time
 * @param mixed $end_time
 * @param float $break_minutes
 * @param float $work_hours
 * @return string Empty when the shift is possible
 */
function work_shift_refusal($start_time, $end_time, $break_minutes, $work_hours) {
	$start = work_shift_time_seconds($start_time);
	$end = work_shift_time_seconds($end_time);
	if ($start === false || $end === false)
		return _('Start and end times must be times of day, such as 08:00 or 08:00:00.');

	$available = ($end > $start ? $end - $start : $end - $start + 86400) / 3600 - (float)$break_minutes / 60;
	if ($available <= 0)
		return _('The break must be shorter than the time between start and end.');
	if ((float)$work_hours <= 0)
		return _('Work hours must be greater than zero.');
	if ((float)$work_hours - $available > 0.005)
		return sprintf(_('Work hours cannot be more than %s, the time between start and end without the break.'), number_format2($available, 2));

	return '';
}
