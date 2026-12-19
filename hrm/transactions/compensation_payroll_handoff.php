<?php
/** HRM-CMP-001 approved award to PAY-CORE-003 handoff route. */
$page_security='SA_HRM_EXECUTE_COMPENSATION_PAYROLL';
$path_to_root='../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_compensation_governance_db.inc');
page(_($help_context = 'Compensation Payroll Handoff'));
if(isset($_POST['send_payroll'])){
	if(!check_csrf_token())display_error(_('Invalid CSRF token.'));
	else{
		$e=null;
		$r=hrm_cmp_001_send_award_to_payroll((int)$_POST['award_receipt_id'],(int)$_POST['payroll_period_id'],trim((string)$_POST['command_key']),
			$e);
		$r===false?display_error(_('Payroll handoff rejected: ').$e):display_notification(_('Approved payroll input recorded: ')
			.$r['approved_input_sha256']);
	}
}
start_form();
hidden('_token',ensure_csrf_token());
start_table(TABLESTYLE2);
text_row_ex(_('Award Receipt ID:'),'award_receipt_id',12,12);
text_row_ex(_('Payroll Period ID:'),'payroll_period_id',12,12);
text_row_ex(_('Handoff Idempotency Key:'),'command_key',50,128);
end_table(1);
submit_center('send_payroll',_('Send Approved Base Award to Payroll'));
end_form();
display_note(_('This route does not calculate payroll, post payroll, create GL entries, execute payments, or calculate tax.'));
end_page();
?>
