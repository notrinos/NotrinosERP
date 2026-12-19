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
$page_security = 'SA_ATTDEDUCTRULE';
$path_to_root = "../..";
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root . "/includes/session.inc");
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/hrm/includes/db/attendance_deduction_rules_entity.inc');
page(_($help_context = 'Attendance Deduction Rules'));

simple_page_mode(false);

$rule_types = array(
    0 => _('Absence count based'),
    1 => _('Late minutes based')
);

$day_options = array(
    -1 => _('All Days'),
    0 => _('Sunday'),
    1 => _('Monday'),
    2 => _('Tuesday'),
    3 => _('Wednesday'),
    4 => _('Thursday'),
    5 => _('Friday'),
    6 => _('Saturday')
);

if ($Mode == 'ADD_ITEM' || $Mode == 'UPDATE_ITEM') {
    if (!check_num('from_value', 0)) {
        display_error(_('From value must be a valid number.'));
        set_focus('from_value');
    } elseif (!check_num('to_value', 0)) {
        display_error(_('To value must be a valid number.'));
        set_focus('to_value');
    } elseif (input_num('to_value') < input_num('from_value')) {
        display_error(_('To value cannot be less than from value.'));
        set_focus('to_value');
    } elseif (!check_num('deduction_rate', 0)) {
        display_error(_('Deduction rate must be a valid number.'));
        set_focus('deduction_rate');
    } elseif (input_num('work_hours') <= 0) {
        display_error(_('Work hours must be greater than zero.'));
        set_focus('work_hours');
    } else {
        $day_of_week = get_post('day_of_week', '');
        if ($day_of_week === -1)
            $day_of_week = null;
        elseif (!isset($day_options[(string)$day_of_week])) {
            display_error(_('Day of week selection is invalid.'));
            set_focus('day_of_week');
            return;
        }

        if ($selected_id != '') {
            attendance_deduction_rules_entity::modify($selected_id, array(
                'rule_type' => (int)$_POST['rule_type'],
                'from_value' => input_num('from_value'),
                'to_value' => input_num('to_value'),
                'deduction_rate' => input_num('deduction_rate'),
                'day_of_week' => $day_of_week,
                'work_hours' => input_num('work_hours'),
                'inactive' => 0
            ));
            display_notification(_('Attendance deduction rule has been updated.'));
        } else {
            attendance_deduction_rules_entity::create(array(
                'rule_type' => (int)$_POST['rule_type'],
                'from_value' => input_num('from_value'),
                'to_value' => input_num('to_value'),
                'deduction_rate' => input_num('deduction_rate'),
                'day_of_week' => $day_of_week,
                'work_hours' => input_num('work_hours')
            ));
            display_notification(_('Attendance deduction rule has been added.'));
        }
        $Mode = 'RESET';
    }
}

if ($Mode == 'Delete') {
    attendance_deduction_rules_entity::remove($selected_id);
    display_notification(_('Selected rule has been deleted.'));
    $Mode = 'RESET';
}

if ($Mode == 'RESET') {
    $selected_id = '';
    $_POST['selected_id'] = '';
    $_POST['rule_type'] = 0;
    $_POST['from_value'] = 0;
    $_POST['to_value'] = 0;
    $_POST['deduction_rate'] = 0;
    $_POST['day_of_week'] = -1;
    $_POST['work_hours'] = 8;
}

start_form();

start_table(TABLESTYLE, "width='95%'");
$th = array(_('ID'), _('Type'), _('From'), _('To'), _('Deduction Rate (days)'), _('Day'), _('Work Hours'), '', '');
table_header($th);
$result = attendance_deduction_rules_entity::all_db_resource(
    check_value('show_inactive') ? '' : '!inactive',
    array('rule_type', 'from_value')
);
$k = 0;
while ($row = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($row['rule_id']);
    label_cell($rule_types[(int)$row['rule_type']]);
    qty_cell($row['from_value']);
    qty_cell($row['to_value']);
    qty_cell($row['deduction_rate']);
    label_cell(isset($day_options[(string)$row['day_of_week']]) ? $day_options[(string)$row['day_of_week']] : $day_options[-1]);
    qty_cell($row['work_hours']);
    edit_button_cell('Edit' . $row['rule_id'], _('Edit'));
    delete_button_cell('Delete' . $row['rule_id'], _('Delete'));
    end_row();
}
end_table(1);

start_table(TABLESTYLE2);
if ($selected_id != '' && $Mode == 'Edit') {
    $myrow = attendance_deduction_rules_entity::find($selected_id);
    $_POST['rule_type'] = (int)$myrow['rule_type'];
    $_POST['from_value'] = qty_format($myrow['from_value']);
    $_POST['to_value'] = qty_format($myrow['to_value']);
    $_POST['deduction_rate'] = qty_format($myrow['deduction_rate']);
    $_POST['day_of_week'] = $myrow['day_of_week'];
    $_POST['work_hours'] = qty_format($myrow['work_hours']);
    hidden('selected_id', $selected_id);
}

array_selector_row(_('Rule Type:'), 'rule_type', null, $rule_types);
amount_row(_('From Value:'), 'from_value');
amount_row(_('To Value:'), 'to_value');
amount_row(_('Deduction Rate (days):'), 'deduction_rate');
array_selector_row(_('Day of Week:'), 'day_of_week', null, $day_options);
amount_row(_('Work Hours:'), 'work_hours');
end_table(1);
submit_add_or_update_center($selected_id == '', '', 'both');

end_form();

end_page();

