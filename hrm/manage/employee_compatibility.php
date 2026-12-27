<?php
/** Company compatibility controls use existing authenticated HR administration. */
$page_security = 'SA_HRSETTINGS';
$path_to_root = '../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/employee_db.inc');
page(_($help_context = 'Employee Record Sync'));
if (!user_check_access('SA_EMPLOYEE')) {
    display_error(_('Employee maintenance access is also required.'));
    end_page(); exit;
}
if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    $result = false;
    if (isset($_POST['start_sync'])) {
        $result = hrm_employee_projection_start();
    } elseif (isset($_POST['rebuild'])) {
        $number = isset($_POST['employee_number']) ? (string)$_POST['employee_number'] : '';
        if (ctype_digit($number) && (int)$number > 0) $result = hrm_employee_projection_reconcile((int)$number,true);
    } elseif (isset($_POST['apply'])) {
        $result = hrm_employee_projection_control((string)get_post('projection_mode'),(int)get_post('policy_revision'));
    }
    if ($result === false) display_error(_('Record sync refused. Check the current revision, ownership, matching records and that the audit trail is available.'));
    else display_notification(_('Record sync completed.'));
}
$policy = hrm_employee_projection_policy();
if (!$policy) {
    display_error(_('The employee record sync of this company is not set up yet.'));
    if (!hrm_employee_projection_has_employees()) {
        display_note(_('The company has no employees yet, so it can be set up here. The HR pages open afterwards.'));
        start_form();
        submit_center('start_sync', _('Set Up Record Sync'));
        end_form();
    } else
        display_note(_('The company already has employee records. Installing the company update in Setup, Software Upgrade, sets the record sync up and links these records.'));
    end_page(); exit;
}
start_form();
start_table(TABLESTYLE2);
label_row(_('Current mode'), htmlspecialchars($policy['mode']));
label_row(_('Revision'), (int)$policy['revision']);
hidden('policy_revision',(int)$policy['revision']);
label_row(_('Requested mode'),array_selector('projection_mode',$policy['mode'],array('shadow'=>_('Shadow'),'active'=>_('Active'),'fallback'=>_('Fallback'))));
end_table(1);
submit_center('apply',_('Compare and Apply Mode'));
display_note(_('Active mode needs every employee record to match. Fallback mode keeps reading the older employee records; payroll still needs verified inputs.'));
start_table(TABLESTYLE2);
text_row(_('Employee number to rebuild'),'employee_number',null,12,12);
end_table(1);
submit_center('rebuild',_('Rebuild from Owners'));
end_form();
end_page();
