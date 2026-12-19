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
$page_security = 'SA_DEPTCOST';
$path_to_root = "../..";
include_once($path_to_root . '/includes/db_pager.inc');
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root . "/includes/session.inc");
include_once($path_to_root.'/hrm/includes/db/employee_projection_control_db.inc');
hrm_employee_projection_require_readable();
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/hrm/includes/db/payslip_db.inc');

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page(_($help_context = "Department Costs"), false, false, '', $js);

if (!isset($_POST['from_date']))
    $_POST['from_date'] = begin_month(Today());
if (!isset($_POST['to_date']))
    $_POST['to_date'] = end_month(Today());

start_form();
start_table(TABLESTYLE_NOBORDER);
start_row();
date_cells(_('From Date:'), 'from_date');
date_cells(_('To Date:'), 'to_date');
submit_cells('Search', _('Apply Filter'));
end_row();
end_table(1);

$table = payslip_header_table();

if (!$table) {
    display_note(_('No payslip records found.'), 0, 1);
    end_form();
    end_page();
    return;
}

$sql = get_sql_for_department_cost($table, $_POST['from_date'], $_POST['to_date']);
if ($sql === false) {
    display_error(_('Department cost inquiry cannot run because required payslip columns are missing.'));
    end_form();
    end_page();
    return;
}

$cols = array(
    _('Department') => array('name' => 'department_name', 'ord' => 'asc'),
    _('Gross Total') => array('name' => 'gross_total', 'type' => 'amount'),
    _('Deductions Total') => array('name' => 'deductions_total', 'type' => 'amount'),
    _('Net Total') => array('name' => 'net_total', 'type' => 'amount')
);

$table =& new_db_pager('department_cost_tbl', $sql, $cols);
$table->width = '100%';
display_db_pager($table);
end_form();

end_page();
