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
$page_security = 'SA_EMPLOYEEREP';
$path_to_root = "../..";
include_once($path_to_root . '/includes/db_pager.inc');
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root . "/includes/session.inc");
include_once($path_to_root.'/hrm/includes/db/employee_projection_control_db.inc');
hrm_employee_projection_require_readable();
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/hrm/includes/hrm_db.inc');
include_once($path_to_root . '/hrm/includes/hrm_security.inc');
include_once($path_to_root . '/hrm/includes/db/employee_person_worker_db.inc');

page(_($help_context = "Employee Directory"));

/**
 * Format inactive flag for pager output.
 *
 * @param array $row
 * @param string $cell
 * @return string
 */
function employee_directory_inactive_label($row, $cell) {
    return ((int)$cell) ? _('Yes') : _('No');
}

/**
 * Resolve the authoritative current display name for one directory row.
 *
 * The pager SQL remains the established least-data legacy projection. Missing,
 * denied, unavailable, ambiguous, tampered, or unlinked Person/Worker evidence
 * returns the exact legacy name cell. Only accepted canonical-link evidence may
 * replace that cell with the canonical Person name.
 *
 * @param array $row
 * @param string $cell
 * @return string
 */
function employee_directory_authoritative_name($row, $cell) {
    global $employee_directory_as_of;
    global $employee_directory_name_batch;
    $legacy_name = (string)$cell;
    if (!is_array($row) || !isset($row['employee_id'])
        || trim((string)$row['employee_id']) === '')
        return $legacy_name;

    $as_of = $employee_directory_as_of;
    $identity = $as_of === false
        ? false
        : get_hrm_person_worker_report_name_as_of($row['employee_id'], $as_of, $employee_directory_name_batch);
    if (!is_array($identity) || empty($identity['canonical_linked']))
        return $legacy_name;

    $first_name = isset($identity['first_name']) ? trim((string)$identity['first_name']) : '';
    $middle_name = isset($identity['middle_name']) ? trim((string)$identity['middle_name']) : '';
    $last_name = isset($identity['last_name']) ? trim((string)$identity['last_name']) : '';
    $canonical_name = trim($first_name.' '.($middle_name !== '' ? $middle_name.' ' : '').$last_name);

    return $canonical_name !== '' ? $canonical_name : $legacy_name;
}

if (!isset($_POST['show_inactive']))
    $_POST['show_inactive'] = 0;

start_form();
start_table(TABLESTYLE_NOBORDER);
start_row();
// text_cells(_('Search:'), 'search_text', get_post('search_text', ''), 30, 100);
ref_cells(_('Search:'), 'search_text', '', null, _('Enter fragment or leave empty'));
check_cells(_('Show Inactive:'), 'show_inactive');
submit_cells('Search', _('Apply Filter'));
end_row();
end_table(1);

$search = trim((string)get_post('search_text', ''));
$sql = get_employee_directory_projection_sql(check_value('show_inactive'), $search);
hrm_log_restricted_employee_projection('employee_directory');

$cols = array(
    _('Employee ID') => array('name' => 'employee_id', 'ord' => 'asc'),
    _('Employee Name') => array('name' => 'employee_name', 'fun' => 'employee_directory_authoritative_name', 'ord' => ''),
    _('Department') => array('name' => 'department_name', 'ord' => ''),
    _('Position') => array('name' => 'position_name', 'ord' => ''),
    _('Grade') => array('name' => 'grade_name', 'ord' => ''),
    _('Email') => array('name' => 'email', 'ord' => ''),
    _('Mobile') => array('name' => 'mobile', 'ord' => ''),
    _('Inactive') => array('name' => 'inactive', 'fun' => 'employee_directory_inactive_label', 'ord' => '')
);

$employee_directory_as_of = hrm_person_worker_utc_now();
$employee_directory_name_batch = false;
$table =& new_db_pager('employee_directory_tbl', $sql, $cols);
$table->width = '100%';
display_db_pager($table, array('fields' => array('employee_id'), 'as_of' => $employee_directory_as_of, 'target' => 'employee_directory_name_batch'));
end_form();

end_page();
