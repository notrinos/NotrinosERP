<?php
/** HRM-CMP-001 distinct approved-award executor route. */
$page_security='SA_HRM_EXECUTE_COMPENSATION';
$path_to_root='../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_compensation_governance_db.inc');
page(_($help_context = 'Execute Approved Compensation Award'));
if(isset($_POST['execute_award'])){
	if(!check_csrf_token())display_error(_('Invalid CSRF token.'));
	else{
		$e=null;
		$r=hrm_cmp_001_execute_award((int)$_POST['award_command_id'],trim((string)$_POST['execution_key']),$e);
		$r===false?display_error(_('Award execution rejected: ').$e):display_notification(_('Award executed under immutable receipt: ')
			.$r['receipt_sha256']);
	}
}
start_form();
hidden('_token',ensure_csrf_token());
start_table(TABLESTYLE2);
text_row_ex(_('Approved Award Command ID:'),'award_command_id',12,12);
text_row_ex(_('Execution Idempotency Key:'),'execution_key',50,128);
end_table(1);
submit_center('execute_award',_('Execute Approved Award'));
end_form();
end_page();
?>
