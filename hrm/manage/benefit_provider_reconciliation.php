<?php
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
$page_security='SA_HRM_RECONCILE_BENEFIT_PROVIDER';$path_to_root='../..';include($path_to_root.'/includes/session.inc');include_once($path_to_root.'/includes/ui.inc');include_once($path_to_root.'/hrm/includes/db/hrm_benefit_integration_db.inc');
page(_($help_context = 'Benefit Provider Operation and Reconciliation'));
$a=isset($_POST['ben_action'])?(string)$_POST['ben_action']:'';
if($a!==''&&!check_csrf_token())display_error(_('Invalid CSRF token.'));
elseif($a==='attempt'){
	$e=null;
	$r=hrm_ben_001_record_provider_attempt(array('enrollment_id'=>(int)$_POST['enrollment_id'],'provider_adapter_version_id'=>(int)$_POST['provider_adapter_version_id'],
		'operation_code'=>trim((string)$_POST['operation_code']),'effective_date'=>is_date($_POST['effective_date'])?date2sql($_POST['effective_date']):'',
		'idempotency_key'=>trim((string)$_POST['idempotency_key']),'attempt_no'=>(int)$_POST['attempt_no'],'response_status'=>(string)$_POST['response_status'],
		'response_sha256'=>trim((string)$_POST['response_sha256']),'acknowledgement_ref_sha256'=>trim((string)$_POST['acknowledgement_ref_sha256']),
		'reconciliation_state'=>(string)$_POST['reconciliation_state'],'retry_state'=>(string)$_POST['retry_state'],'recovery_state'=>(string)$_POST['recovery_state']),
		$e);
	$r===false?display_error(_('Provider operation rejected: ').$e):display_notification(_('Minimized provider operation recorded: ')
		.$r['operation_sha256']);
}elseif($a==='reconcile'){
	$e=null;
	$r=hrm_ben_001_reconcile_provider(array('provider_operation_id'=>(int)$_POST['provider_operation_id'],'expected_sha256'=>trim((string)$_POST['expected_sha256']),
		'observed_sha256'=>trim((string)$_POST['observed_sha256']),'status_token'=>(string)$_POST['status_token'],'evidence_sha256'=>trim((string)$_POST['evidence_sha256']),
		'predecessor_reconciliation_id'=>empty($_POST['predecessor_reconciliation_id'])?null:(int)$_POST['predecessor_reconciliation_id']),
		$e);
	$r===false?display_error(_('Provider reconciliation rejected: ').$e):display_notification(_('Provider reconciliation recorded: ')
		.$r['reconciliation_sha256']);
}
if(user_check_access('SA_HRM_EXECUTE_BENEFIT_PROVIDER')){
	start_form();
	hidden('_token',ensure_csrf_token());
	hidden('ben_action','attempt');
	start_table(TABLESTYLE2);
	text_row_ex(_('Enrollment ID:'),'enrollment_id',12,12);
	text_row_ex(_('Provider Adapter Version ID:'),'provider_adapter_version_id',12,12);
	text_row_ex(_('Operation Code:'),'operation_code',36,64);
	date_row(_('Effective Date:'),'effective_date');
	text_row_ex(_('Idempotency Key:'),'idempotency_key',50,128);
	text_row_ex(_('Attempt Number:'),'attempt_no',6,6);
	array_selector_row(_('Response Status:'),'response_status','pending',array('pending'=>_('Pending'),'acknowledged'=>_('Acknowledged'),
		'rejected'=>_('Rejected'),'timeout'=>_('Timeout'),'unknown'=>_('Unknown')));
	text_row_ex(_('Response SHA-256:'),'response_sha256',68,64);
	text_row_ex(_('Acknowledgement Ref SHA-256:'),'acknowledgement_ref_sha256',68,64);
	array_selector_row(_('Reconciliation State:'),'reconciliation_state','pending',array('pending'=>_('Pending'),'matched'=>_('Matched'),
		'mismatch'=>_('Mismatch'),'unknown'=>_('Unknown')));
	array_selector_row(_('Retry State:'),'retry_state','none',array('none'=>_('None'),'retryable'=>_('Retryable'),'exhausted'=>_('Exhausted')));
	array_selector_row(_('Recovery State:'),'recovery_state','none',array('none'=>_('None'),'required'=>_('Required'),'recovered'=>_('Recovered'),
		'quarantined'=>_('Quarantined')));
	end_table(1);
	submit_center('attempt_submit',_('Record Provider Attempt'));
	end_form();
}
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','reconcile');
start_table(TABLESTYLE2);
text_row_ex(_('Provider Operation ID:'),'provider_operation_id',12,12);
text_row_ex(_('Expected Operation SHA-256:'),'expected_sha256',68,64);
text_row_ex(_('Observed SHA-256:'),'observed_sha256',68,64);
array_selector_row(_('Status:'),'status_token','matched',array('matched'=>_('Matched'),'mismatch'=>_('Mismatch'),'unknown'=>_('Unknown'),
	'quarantined'=>_('Quarantined'),'recovered'=>_('Recovered')));
text_row_ex(_('Evidence SHA-256:'),'evidence_sha256',68,64);
text_row_ex(_('Predecessor Reconciliation ID:'),'predecessor_reconciliation_id',12,12);
end_table(1);
submit_center('reconcile_submit',_('Record Independent Reconciliation'));
end_form();
display_note(_('Unknown provider outcomes never become success automatically. Provider payloads are minimized before hashing/persistence.'));
end_page();
?>