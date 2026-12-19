<?php
$page_security='SA_HRM_EXECUTE_BENEFIT_PAYROLL';
$path_to_root='../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_benefit_integration_db.inc');
page(_($help_context = 'Benefit Payroll and Balance Handoff'));
$a=isset($_POST['ben_action'])?(string)$_POST['ben_action']:'';
if($a!==''&&!check_csrf_token())display_error(_('Invalid CSRF token.'));
elseif($a==='payroll'){
	$e=null;
	$r=hrm_ben_001_send_contribution_to_payroll((int)$_POST['contribution_receipt_id'],(string)$_POST['portion_code'],(int)$_POST['payroll_period_id'],
		trim((string)$_POST['command_key']),$e);
	$r===false?display_error(_('Payroll handoff rejected: ').$e):display_notification(_('Payroll input handoff recorded: ').$r['handoff_sha256']);
}elseif($a==='balance'){
	$e=null;
	$r=hrm_ben_001_record_pay_core_006_handoff((int)$_POST['arrears_id'],(int)$_POST['balance_mapping_id'],(int)$_POST['movement_id'],
		trim((string)$_POST['movement_sha256']),trim((string)$_POST['command_key']),$e);
	$r===false?display_error(_('Balance handoff rejected: ').$e):display_notification(_('Payroll balance movement receipt recorded: ')
		.$r['handoff_sha256']);
}
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','payroll');
start_table(TABLESTYLE2);
text_row_ex(_('Contribution Receipt ID:'),'contribution_receipt_id',12,12);
array_selector_row(_('Portion:'),'portion_code','employee',array('employee'=>_('Employee'),'employer'=>_('Employer')));
text_row_ex(_('Payroll Period ID:'),'payroll_period_id',12,12);
text_row_ex(_('Command Key:'),'command_key',50,128);
end_table(1);
submit_center('payroll_handoff',_('Send Approved Input'));
end_form();
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','balance');
start_table(TABLESTYLE2);
text_row_ex(_('Arrears ID:'),'arrears_id',12,12);
text_row_ex(_('Balance Mapping ID:'),'balance_mapping_id',12,12);
text_row_ex(_('Payroll Balance Movement ID:'),'movement_id',12,12);
text_row_ex(_('Payroll Balance Movement SHA-256:'),'movement_sha256',68,64);
text_row_ex(_('Command Key:'),'command_key',50,128);
end_table(1);
submit_center('balance_handoff',_('Record Verified Balance Movement Boundary'));
end_form();
display_note(_('This records only a verified payroll balance movement; Benefits cannot create balance movements here.'));
end_page();
?>