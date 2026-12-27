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
$page_security = 'SA_ATTENDANCE';
$path_to_root = "../..";
include($path_to_root . "/includes/session.inc");

$js = '';
if ($SysPrefs->use_popup_windows)
    $js .= get_js_open_window(900, 500);
if (user_use_date_picker())
    $js .= get_js_date_picker();

include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/hrm_db.inc');
include_once($path_to_root.'/hrm/includes/hrm_ui.inc');
include_once($path_to_root.'/hrm/includes/hrm_security.inc');
include_once($path_to_root.'/hrm/includes/db/employee_person_worker_db.inc');
include_once($path_to_root.'/hrm/includes/db/lifecycle_attendance_mutation_guard_db.inc');
include_once($path_to_root.'/hrm/includes/db/lifecycle_attendance_entry_consumer_db.inc');

/**
 * Resolve one Attendance Entry Employee selector label at the page-level instant.
 *
 * Attendance Entry remains authorized by SA_ATTENDANCE, which does not grant
 * Person/Worker identity-read access. Canonical naming is additive only when
 * the same principal independently holds an approved identity-read capability.
 * The submitted employee_id, department filter and all attendance write values
 * remain exact legacy values; this helper changes selector presentation only.
 *
 * @param array $row
 * @return string
 */
function attendance_authoritative_employee_list($row) {
    global $attendance_selector_as_of;
    global $attendance_selector_name_batch;

    $legacy_label = _format_employee_list($row);
    if (!is_array($row) || !isset($row[0]) || trim((string)$row[0]) === ''
        || $attendance_selector_as_of === false)
        return $legacy_label;

    $identity = get_hrm_person_worker_report_name_as_of(
        $row[0], $attendance_selector_as_of, $attendance_selector_name_batch
    );
    if (!is_array($identity) || empty($identity['canonical_linked']))
        return $legacy_label;

    $first_name = isset($identity['first_name']) ? trim((string)$identity['first_name']) : '';
    $middle_name = isset($identity['middle_name']) ? trim((string)$identity['middle_name']) : '';
    $last_name = isset($identity['last_name']) ? trim((string)$identity['last_name']) : '';
    $canonical_name = trim($first_name.' '.($middle_name !== '' ? $middle_name.' ' : '').$last_name);
    if ($canonical_name === '')
        return $legacy_label;

    return (user_show_codes() ? ((string)$row[0].' - ') : '').$canonical_name;
}


/**
 * Resolve one Attendance Entry roster Employee Name cell at the page-level instant.
 *
 * The roster SQL/cohort, Employee ID column, submitted employee_id/department_id,
 * attendance validation and every write key remain authoritative. The exact
 * employee_name returned by hrm_get_filtered_employees() is the fail-closed
 * fallback. Canonical naming is presentation-only and additive only when the
 * SA_ATTENDANCE principal independently holds approved Person/Worker read access.
 *
 * @param array $row
 * @return string
 */
function attendance_authoritative_roster_employee_name($row) {
    global $attendance_selector_as_of;
    global $attendance_selector_name_batch;

    $employee_id = is_array($row) && isset($row['employee_id'])
        ? trim((string)$row['employee_id']) : '';
    $legacy_name = is_array($row) && isset($row['employee_name'])
        ? (string)$row['employee_name'] : '';

    if ($employee_id === '' || $attendance_selector_as_of === false)
        return $legacy_name;

    $identity = get_hrm_person_worker_report_name_as_of(
        $employee_id, $attendance_selector_as_of, $attendance_selector_name_batch
    );
    if (!is_array($identity) || empty($identity['canonical_linked']))
        return $legacy_name;

    $first_name = isset($identity['first_name']) ? trim((string)$identity['first_name']) : '';
    $middle_name = isset($identity['middle_name']) ? trim((string)$identity['middle_name']) : '';
    $last_name = isset($identity['last_name']) ? trim((string)$identity['last_name']) : '';
    $canonical_name = trim($first_name.' '.($middle_name !== '' ? $middle_name.' ' : '').$last_name);

    return $canonical_name !== '' ? $canonical_name : $legacy_name;
}

/**
 * Get attendance status options keyed by DB integer code.
 *
 * @return array<int,string>
 */
function hrm_attendance_status_options() {
    return array(
        0 => _('Present'),
        1 => _('Absent'),
        2 => _('Half Day'),
        3 => _('On Leave'),
        4 => _('Holiday'),
        5 => _('Weekend'),
    );
}

/**
 * Validate hours text input.
 *
 * Accepts HH:MM or numeric (0..24).
 *
 * @param string $value
 * @return bool
 */
function hrm_is_valid_hours_value($value) {
    return hrm_validate_hours_value($value);
}

/**
 * Validate optional time input in HH:MM format.
 *
 * @param string $value
 * @return bool
 */
function hrm_is_valid_clock_time($value) {
    return hrm_validate_clock_time($value);
}

/**
 * Return whether date has approved payroll for employee.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return bool
 */
function hrm_has_paid_date_in_range($employee_id, $from_date, $to_date) {
    $from = DateTime::createFromFormat('Y-m-d', date2sql($from_date));
    $to = DateTime::createFromFormat('Y-m-d', date2sql($to_date));

    if (!$from || !$to)
        return false;

    $to->modify('+1 day');
    $period = new DatePeriod($from, DateInterval::createFromDateString('1 day'), $to);

    foreach ($period as $dt) {
        if (check_date_paid($employee_id, sql2date($dt->format('Y-m-d'))))
            return true;
    }

    return false;
}

/**
 * Validate attendance submit payload.
 *
 * @param array<int,array> $employees
 * @return bool
 */
function hrm_can_process_attendance($employees) {
    if (!is_date($_POST['from_date'])) {
        display_error(_('From Date is invalid.'));
        set_focus('from_date');
        return false;
    }

    if (!is_date($_POST['to_date'])) {
        display_error(_('To Date is invalid.'));
        set_focus('to_date');
        return false;
    }

    if (date_comp($_POST['from_date'], $_POST['to_date']) > 0) {
        display_error(_('From Date cannot be greater than To Date.'));
        set_focus('from_date');
        return false;
    }

    if (date_comp($_POST['from_date'], Today()) > 0 || date_comp($_POST['to_date'], Today()) > 0) {
        display_error(_('Attendance cannot be entered for future dates.'));
        set_focus('from_date');
        return false;
    }

    foreach ($employees as $employee) {
        $employee_id = $employee['employee_id'];

        if (!hrm_is_valid_hours_value(get_post($employee_id.'-regular'))) {
            display_error(_('Regular hours must be numeric (0..24) or HH:MM format.'));
            set_focus($employee_id.'-regular');
            return false;
        }

        if (!hrm_is_valid_hours_value(get_post($employee_id.'-ot_hours'))) {
            display_error(_('Overtime hours must be numeric (0..24) or HH:MM format.'));
            set_focus($employee_id.'-ot_hours');
            return false;
        }

        if (!hrm_is_valid_clock_time(get_post($employee_id.'-clock_in'))) {
            display_error(_('Clock In must be in HH:MM format.'));
            set_focus($employee_id.'-clock_in');
            return false;
        }

        if (!hrm_is_valid_clock_time(get_post($employee_id.'-clock_out'))) {
            display_error(_('Clock Out must be in HH:MM format.'));
            set_focus($employee_id.'-clock_out');
            return false;
        }

        if (get_post($employee_id.'-ot_hours') !== '' && (int)get_post($employee_id.'-ot_type') <= 0) {
            display_error(_('Overtime type is required when overtime hours are entered.'));
            set_focus($employee_id.'-ot_type');
            return false;
        }

        if ((int)get_post($employee_id.'-status') === 3 && (int)get_post($employee_id.'-leave') <= 0) {
            display_error(_('Leave type is required when status is On Leave.'));
            set_focus($employee_id.'-leave');
            return false;
        }

        if (get_post($employee_id.'-regular') === '' && get_post($employee_id.'-ot_hours') === ''
            && (int)get_post($employee_id.'-leave') <= 0 && trim((string)get_post($employee_id.'-clock_in')) === ''
            && trim((string)get_post($employee_id.'-clock_out')) === '' && trim((string)get_post($employee_id.'-notes')) === '') {
            continue;
        }

        if (hrm_has_paid_date_in_range($employee_id, $_POST['from_date'], $_POST['to_date'])) {
            display_error(sprintf(_('Employee %s has payroll-approved date(s) in selected range.'), $employee_id));
            set_focus('from_date');
            return false;
        }
    }

    return true;
}

/**
 * Text of the Recorded column: what the period already holds for one employee.
 *
 * @param array|null $recorded Row of get_recorded_attendance_days(), or null without a record.
 * @param int $period_days Number of days in the period.
 * @return string
 */
function hrm_attendance_recorded_text($recorded, $period_days) {
    if (!$recorded)
        return '-';
    if ($period_days > 1)
        return sprintf(_('%d of %d days'), $recorded['days'], $period_days);

    $statuses = hrm_attendance_status_options();
    $text = (isset($statuses[(int)$recorded['status']]) ? $statuses[(int)$recorded['status']].', ' : '')
        .sprintf(_('%s h'), number_format2($recorded['regular_hours'], 2));
    if ($recorded['overtime_hours'] > 0)
        $text .= ' + '.sprintf(_('%s h overtime'), number_format2($recorded['overtime_hours'], 2));

    return $text;
}

/**
 * Refuse a save that would replace recorded attendance unless the user asked for it.
 *
 * @param array $recorded Rows of get_recorded_attendance_days() for the listed employees.
 * @return bool
 */
function hrm_attendance_replacement_confirmed($recorded) {
    $names = array();
    foreach ($recorded as $employee_id => $row)
        if (check_value('selected_'.$employee_id))
            $names[] = $employee_id;
    if (!$names || check_value('replace_recorded'))
        return true;

    display_error(sprintf(_('Nothing was saved. This period already has attendance for: %s. Tick Replace Recorded Attendance to overwrite it, or clear Select for these employees.'),
        implode(', ', array_slice($names, 0, 10)).(count($names) > 10 ? ', ...' : '')));
    set_focus('replace_recorded');

    return false;
}

page(_($help_context = 'Attendance Entry'), false, false, '', $js);

if (!isset($_POST['from_date']))
    $_POST['from_date'] = Today();
if (!isset($_POST['to_date']))
    $_POST['to_date'] = Today();
if (!isset($_POST['department_id']))
    $_POST['department_id'] = 0;
if (!isset($_POST['employee_id']))
    $_POST['employee_id'] = '';

// When a department is selected, clear any previously selected employee that
// no longer belongs to that department so the filters stay consistent.
$dept_id = (int)get_post('department_id');
$emp_id  = get_post('employee_id');
if ($dept_id > 0 && $emp_id !== '') {
    if (!employee_in_department($emp_id, $dept_id)) {
        $_POST['employee_id'] = '';
        $emp_id = '';
    }
}

$employees = hrm_get_filtered_employees($dept_id, $emp_id);

if (isset($_POST['bulk_regular'])) {
    $from_sql = date2sql($_POST['from_date']);
    $dow = (int)date('w', strtotime($from_sql));
    $wd_row = get_working_day($dow);
    $bulk_hours = ($wd_row && !empty($wd_row['work_hours'])) ? $wd_row['work_hours'] : 8;
    foreach ($employees as $employee) {
        if (check_value('selected_'.$employee['employee_id']))
            $_POST[$employee['employee_id'].'-regular'] = $bulk_hours;
    }
    $Ajax->activate('_page_body');
}

$employee_ids = array();
foreach ($employees as $employee)
    $employee_ids[] = $employee['employee_id'];
$period_is_valid = is_date($_POST['from_date']) && is_date($_POST['to_date']);

if (isset($_POST['save_attendance'])) {
    if (hrm_can_process_attendance($employees)
        && hrm_attendance_replacement_confirmed(get_recorded_attendance_days($employee_ids, $_POST['from_date'], $_POST['to_date']))) {
        $saved_rows = 0;
        $denied_rows = 0;
        $statuses = hrm_attendance_status_options();

        foreach ($employees as $employee) {
            $employee_id = $employee['employee_id'];
            if (!check_value('selected_'.$employee_id))
                continue;

            $regular = trim((string)get_post($employee_id.'-regular'));
            $ot_hours = trim((string)get_post($employee_id.'-ot_hours'));
            $ot_type = (int)get_post($employee_id.'-ot_type');
            $leave_id = (int)get_post($employee_id.'-leave');
            $status = (int)get_post($employee_id.'-status');
            $shift_id = (int)get_post($employee_id.'-shift');
            $clock_in = trim((string)get_post($employee_id.'-clock_in'));
            $clock_out = trim((string)get_post($employee_id.'-clock_out'));
            $notes = trim((string)get_post($employee_id.'-notes'));

            $from = DateTime::createFromFormat('Y-m-d', date2sql($_POST['from_date']));
            $to = DateTime::createFromFormat('Y-m-d', date2sql($_POST['to_date']));
            $to->modify('+1 day');
            $period = new DatePeriod($from, DateInterval::createFromDateString('1 day'), $to);

            foreach ($period as $dt) {
                $entry_date = sql2date($dt->format('Y-m-d'));

                if (!array_key_exists($status, $statuses))
                    $status = 0;

                $result = hrm_fnd_005_execute_attendance_entry_day(
                    $employee_id, $entry_date, $regular, $ot_hours, $ot_type,
                    $leave_id, $status, $shift_id, $clock_in, $clock_out, $notes
                );
                if (!is_array($result) || empty($result['saved'])) {
                    $denied_rows++;
                    continue;
                }
                $saved_rows++;
            }
        }

        if ($saved_rows > 0)
            display_notification(sprintf(_('%d attendance day(s) have been saved.'), $saved_rows));
        if ($denied_rows > 0)
            display_error(sprintf(_('%d attendance day(s) were not changed because lifecycle or payroll custody denied the mutation.'), $denied_rows));
        if ($saved_rows === 0 && $denied_rows === 0)
            display_notification(_('Nothing to save.'));

        unset($_POST['replace_recorded']);
    }
    $Ajax->activate('_page_body');
}
if (get_post('_from_date_changed') || get_post('_to_date_changed'))
    $Ajax->activate('_page_body');

$recorded = $period_is_valid ? get_recorded_attendance_days($employee_ids, $_POST['from_date'], $_POST['to_date']) : array();
$period_days = $period_is_valid ? date_diff2($_POST['to_date'], $_POST['from_date'], 'd') + 1 : 0;
// The boxes keep the user's choice while the period stays the same. For a new period the employees who already have
// attendance start without a tick.
$period_key = $_POST['from_date'].'|'.$_POST['to_date'];
$same_period = get_post('listed_period') === $period_key;

$attendance_selector_as_of = hrm_person_worker_utc_now();
$attendance_selector_name_batch = false;
hrm_log_restricted_employee_projection('attendance_selector');

start_form();

start_table(TABLESTYLE_NOBORDER);
start_row();
date_cells(_('From Date:'), 'from_date', _('Attendance start date'), null, 0, 0, 0, null, true);
date_cells(_('To Date:'), 'to_date', _('Attendance end date'), null, 0, 0, 0, null, true);
departments_list_cells(_('Department:'), 'department_id', get_post('department_id'), _('All departments'), true);

// Build employee dropdown options: always async=false so selecting an employee
// triggers a full _page_body refresh (same behaviour as department filter).
// When a department is active, restrict the dropdown to that department's employees.
$attendance_roster_refs = array();
foreach ($employees as $employee)
    $attendance_roster_refs[] = $employee['employee_id'];
$emp_list_opts = array(
    'async' => false,
    'format' => 'attendance_authoritative_employee_list',
    'employee_name_batch' => array('as_of' => $attendance_selector_as_of, 'target' => 'attendance_selector_name_batch', 'extra_refs' => $attendance_roster_refs)
);
if ($dept_id > 0)
    $emp_list_opts['where'] = array("e.department_id = ".db_escape($dept_id));

employees_list_cells(_('Employee:'), 'employee_id', $emp_id, _('All employees'), true, false, false, $emp_list_opts);
submit_cells('bulk_regular', _('Fill Default Hours'), '', _('Fill selected rows using company default work hours'), false);
end_row();
end_table(1);
hidden('listed_period', $period_key);

if (!db_has_employees()) {
    display_error(_('There are no employees available for attendance entry.'));
    end_form();
    end_page();
    return;
}

$overtime_result = get_all_overtime();
$overtime_options = array(0 => _('Select Overtime Type'));
while ($ot = db_fetch($overtime_result))
    $overtime_options[$ot['overtime_id']] = $ot['overtime_name'];

$status_options = hrm_attendance_status_options();

start_table(TABLESTYLE, "width='99%'");
$th = array(
    _('Select'),
    _('Employee ID'),
    _('Employee Name'),
    _('Recorded'),
    _('Shift'),
    _('Status'),
    _('Clock In'),
    _('Clock Out'),
    _('Regular Hrs'),
    _('OT Type'),
    _('OT Hrs'),
    _('Leave Type'),
    _('Notes')
);
table_header($th);

foreach ($employees as $employee) {
    $employee_id = $employee['employee_id'];

    if (!$same_period || !get_post('listed_'.$employee_id))
        $_POST['selected_'.$employee_id] = isset($recorded[$employee_id]) ? 0 : 1;
    else
        $_POST['selected_'.$employee_id] = check_value('selected_'.$employee_id);
    hidden('listed_'.$employee_id, 1);
    if (!isset($_POST[$employee_id.'-status']))
        $_POST[$employee_id.'-status'] = 0;
    if (!isset($_POST[$employee_id.'-ot_type']))
        $_POST[$employee_id.'-ot_type'] = 0;

    start_row();
    check_cells('', 'selected_'.$employee_id, $_POST['selected_'.$employee_id]);
    label_cell($employee_id);
    label_cell(attendance_authoritative_roster_employee_name($employee));
    label_cell(hrm_attendance_recorded_text(isset($recorded[$employee_id]) ? $recorded[$employee_id] : null, $period_days));

    if (function_exists('work_shifts_list')) {
        echo "<td>";
        echo work_shifts_list($employee_id.'-shift', get_post($employee_id.'-shift'), true, false);
        echo "</td>";
    } else
        label_cell('-');

    echo "<td>";
    echo array_selector($employee_id.'-status', get_post($employee_id.'-status'), $status_options);
    echo "</td>";

    text_cells(null, $employee_id.'-clock_in', get_post($employee_id.'-clock_in'), 5, 5);
    text_cells(null, $employee_id.'-clock_out', get_post($employee_id.'-clock_out'), 5, 5);
    text_cells(null, $employee_id.'-regular', get_post($employee_id.'-regular'), 5, 8);

    echo "<td>";
    echo array_selector($employee_id.'-ot_type', get_post($employee_id.'-ot_type'), $overtime_options);
    echo "</td>";

    text_cells(null, $employee_id.'-ot_hours', get_post($employee_id.'-ot_hours'), 5, 8);

    echo "<td>";
    echo leave_types_list($employee_id.'-leave', get_post($employee_id.'-leave'), true, false);
    echo "</td>";

    text_cells(null, $employee_id.'-notes', get_post($employee_id.'-notes'), 20, 120);
    end_row();
}

end_table(1);

if ($recorded) {
    start_table(TABLESTYLE_NOBORDER);
    check_row(_('Replace Recorded Attendance:'), 'replace_recorded', null, false,
        _('Saving overwrites the attendance the selected employees already have in this period'));
    end_table(1);
}

submit_center('save_attendance', _('Save Attendance'), true, '', 'default');

end_form();
end_page();
