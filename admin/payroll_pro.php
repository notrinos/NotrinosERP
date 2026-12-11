<?php

use Notrinos\Payroll\PayrollPro;

$page_security = 'SA_CREATEMODULES';
$path_to_root = '..';
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/admin/db/maintenance_db.inc');
include_once($path_to_root.'/includes/db/domain_audit_db.inc');

if (!PayrollPro::available()) {
    http_response_code(404);
    header('Cache-Control: no-store');
    exit;
}

$action = get_post('payroll_pro_action');
if ($_SERVER['REQUEST_METHOD'] === 'POST' && in_array($action, ['activate', 'deactivate'], true)) {
    if (!check_csrf_token()) {
        display_error(_('The request expired. Reload this page and try again.'));
    } elseif (PayrollPro::change($action === 'activate', $db_connections[user_company()])) {
        $_SESSION['App']->init();
        display_notification($action === 'activate' ? _('Payroll-Pro is active.') : _('Payroll-Pro is deactivated.'));
    } else {
        display_error(_('The Payroll-Pro state could not be changed. Verify the package and try again.'));
    }
}

page(_($help_context = 'Payroll-Pro'));
$active = PayrollPro::countryPacksEnabled() && PayrollPro::apiEnabled();
display_note($active ? _('Payroll-Pro is active for this company.') : _('Payroll-Pro is inactive for this company.'));
display_note(_('Payroll-Pro adds staged native payroll, advanced payroll governance, signed country packs and the machine payroll API. Deactivation retains payroll data, audit history and country-pack bindings.'));
start_form();
hidden('_token', ensure_csrf_token());
hidden('payroll_pro_action', $active ? 'deactivate' : 'activate');
submit_center('change_payroll_pro', $active ? _('Deactivate Payroll-Pro') : _('Activate Payroll-Pro'));
end_form();
end_page();
