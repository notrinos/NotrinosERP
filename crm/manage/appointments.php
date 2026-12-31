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
/**
 * CRM Appointments Management (list view)
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

$page_security = 'SA_CRM_APPOINTMENT';
$path_to_root  = '../..';

$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/crm/includes/ui/crm_ui.inc');
include_once($path_to_root . '/crm/includes/db/crm_appointments_entity.inc');
include_once($path_to_root . '/crm/includes/db/crm_appointments_db.inc');

include_crm_files();

$js = '';
if (user_use_date_picker())
    $js .= get_js_date_picker();

page(_($help_context = 'CRM Appointments'), false, false, '', $js);

//--------------------------------------------------------------------------

// Deletion is state-changing and must never execute from a bookmarked or
// crafted GET request. Keep the old parameter as an explicit denial;
// deletion runs only from the CSRF-checked form submission below.
if (isset($_GET['delete']))
    display_error(_('Appointment removal requires a confirmed form submission.'));

$delete_id = find_submit('crm_delete');
if ($delete_id > 0) {
    if (begin_transaction() && crm_appointments_entity::lock_revision($delete_id, get_post('remove_appointment_'.$delete_id))
        && crm_appointments_entity::remove($delete_id) && commit_transaction())
        display_notification(_('Appointment has been deleted.'));
    else {
        cancel_transaction();
        display_error(_('Check the current appointment before deleting it.'));
    }
}

//--------------------------------------------------------------------------

start_form(false, false, $_SERVER['PHP_SELF']);

start_table(TABLESTYLE_NOBORDER);
start_row();

$statuses = crm_appointment_statuses();
crm_filter_array_list_cells(null, 'filter_status', $statuses, null, true, _('All Statuses'), '');

date_cells(_('From:'), 'filter_from', _('From'), null, -30, 0, 0);
date_cells(_('To:'), 'filter_to', _('To'), null, 0, 0, 0);

submit_cells('Search', _('Apply Filter'), '', _('Apply filter'), 'default');
submit_cells('Reset', _('Reset'), '', '', 'default');

end_row();
end_table();

if (isset($_POST['Reset'])) {
    meta_forward($_SERVER['PHP_SELF']);
}

//--------------------------------------------------------------------------

$filters = array();
if (!empty($_POST['filter_status'])) {
    $filters['status'] = $_POST['filter_status'];
}
if (!empty($_POST['filter_from'])) {
    $filters['date_from'] = date2sql($_POST['filter_from']);
}
if (!empty($_POST['filter_to'])) {
    $filters['date_to'] = date2sql($_POST['filter_to']);
}

$result = get_crm_appointments($filters);

div_start('appointments_result');

start_table(TABLESTYLE_DATA, 'class="extra-height-data-table"');

$th = array(
    _('ID'), _('Title'), _('Type'), _('Date/Time'), _('Duration'),
    _('Lead/Customer'), _('Status'), _('Location'), '', ''
);
table_header($th);

$k = 0;
while ($myrow = db_fetch($result)) {
    alt_table_row_color($k);
    label_cell($myrow['id']);
    label_cell($myrow['title']);
    label_cell($myrow['type_name'] ?: '-');
    label_cell(sql2date($myrow['date_time']) . ' ' . date('H:i', strtotime($myrow['date_time'])));
    label_cell($myrow['duration_minutes'] . ' ' . _('min'), "align='center'");
    label_cell($myrow['lead_title'] ?: ($myrow['customer_name'] ?: '-'));
    label_cell(crm_activity_status_badge($myrow['status']));
    label_cell($myrow['location'] ?: '-');
    hyperlink_params_td($path_to_root . '/crm/transactions/appointment_entry.php', _('Edit'), "AppointmentID=".$myrow['id'].crm_sel_app_param(), ICON_EDIT2);
    hidden('remove_appointment_'.$myrow['id'], crm_appointments_entity::edit_revision($myrow));
    // Delete button posts through the enclosing form so the CSRF token is checked.
    echo '<td>' . delete_button('crm_delete' . (int)$myrow['id'], '', _('Are you sure delete the selected appointment ?')) . '</td>';

    end_row();
}

end_table(1);

echo "<center><a href='" . $path_to_root . "/crm/transactions/appointment_entry.php?sel_app=crm' class='inputsubmit'>" . _('New Appointment') . "</a></center>";

div_end();

$Ajax->activate('appointments_result');

end_form();
crm_page_scripts();

end_page();

