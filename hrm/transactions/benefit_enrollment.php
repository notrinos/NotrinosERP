<?php
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
$page_security='SA_HRM_ENROLL_BENEFITS';$path_to_root='../..';include($path_to_root.'/includes/session.inc');include_once($path_to_root.'/includes/ui.inc');include_once($path_to_root.'/hrm/includes/db/hrm_benefit_enrollment_db.inc');page(_($help_context = 'Optional Benefit Enrollment'));
$a=isset($_POST['ben_action'])?(string)$_POST['ben_action']:'';if($a!==''&&!check_csrf_token())display_error(_('Invalid CSRF token.'));
elseif($a==='enroll'){
	$e=null;
	$r=hrm_ben_001_enroll(array('assignment_id'=>(int)$_POST['assignment_id'],'plan_id'=>(int)$_POST['plan_id'],'effective_from'=>is_date($_POST['effective_from'])?date2sql($_POST['effective_from']):'',
		'effective_to'=>empty($_POST['effective_to'])?null:(is_date($_POST['effective_to'])?date2sql($_POST['effective_to']):'invalid'),
		'window_id'=>(int)$_POST['window_id'],'enrollment_state'=>(string)$_POST['enrollment_state'],'qualifying_basis_code'=>trim((string)$_POST['qualifying_basis_code']),
		'election_evidence_sha256'=>trim((string)$_POST['election_evidence_sha256']),'predecessor_enrollment_id'=>empty($_POST['predecessor_enrollment_id'])?null:(int)$_POST['predecessor_enrollment_id'],
		'idempotency_key'=>trim((string)$_POST['idempotency_key'])),$e);
	$r===false?display_error(_('Enrollment rejected: ').$e):display_notification(sprintf(_('Enrollment %d recorded: %s'),
		$r['enrollment_id'],$r['enrollment_sha256']));
}
elseif($a==='consent'){
	$e=null;
	$r=hrm_ben_001_record_consent(array('assignment_id'=>(int)$_POST['assignment_id'],'as_of'=>is_date($_POST['as_of'])?date2sql($_POST['as_of']):'',
		'dependent_id'=>(int)$_POST['dependent_id'],'purpose_code'=>trim((string)$_POST['purpose_code']),'decision_token'=>(string)$_POST['decision_token'],
		'effective_from'=>is_date($_POST['consent_from'])?date2sql($_POST['consent_from']):'','effective_to'=>empty($_POST['consent_to'])?null:(is_date($_POST['consent_to'])?date2sql($_POST['consent_to']):'invalid'),
		'evidence_sha256'=>trim((string)$_POST['consent_evidence_sha256']),'predecessor_consent_id'=>empty($_POST['predecessor_consent_id'])?null:(int)$_POST['predecessor_consent_id']),
		$e);
	$r===false?display_error(_('Consent rejected: ').$e):display_notification(sprintf(_('Consent %d recorded: %s'),$r['consent_id'],
		$r['consent_sha256']));
}
elseif($a==='dependant'){
	$e=null;
	$r=hrm_ben_001_bind_dependent(array('enrollment_id'=>(int)$_POST['enrollment_id'],'dependent_id'=>(int)$_POST['dependent_id'],
		'consent_id'=>(int)$_POST['consent_id'],'coverage_relation_code'=>trim((string)$_POST['coverage_relation_code']),'privacy_classification'=>(string)$_POST['privacy_classification'],
		'effective_from'=>is_date($_POST['dependent_from'])?date2sql($_POST['dependent_from']):'','effective_to'=>empty($_POST['dependent_to'])?null:(is_date($_POST['dependent_to'])?date2sql($_POST['dependent_to']):'invalid'),
		'relationship_evidence_sha256'=>trim((string)$_POST['relationship_evidence_sha256'])),$e);
	$r===false?display_error(_('Dependant binding rejected: ').$e):display_notification(_('Dependant binding recorded: ').$r['binding_sha256']);
}
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','enroll');
start_table(TABLESTYLE2);
text_row_ex(_('Assignment ID:'),'assignment_id',12,12);
text_row_ex(_('Plan ID:'),'plan_id',12,12);
text_row_ex(_('Enrollment Window ID:'),'window_id',12,12);
date_row(_('Effective From:'),'effective_from');
date_row(_('Effective To:'),'effective_to');
array_selector_row(_('Election:'),'enrollment_state','enrolled',array('enrolled'=>_('Enroll'),'waived'=>_('Waive'),'terminated'=>_('Terminate')));
text_row_ex(_('Qualifying Basis Code:'),'qualifying_basis_code',36,64);
text_row_ex(_('Election Evidence SHA-256:'),'election_evidence_sha256',68,64);
text_row_ex(_('Predecessor Enrollment ID:'),'predecessor_enrollment_id',12,12);
text_row_ex(_('Idempotency Key:'),'idempotency_key',50,128);
end_table(1);
submit_center('enroll_submit',_('Record Election'));
end_form();
if(user_check_access('SA_HRM_MANAGE_BENEFIT_PRIVATE')){
	start_form();
	hidden('_token',ensure_csrf_token());
	hidden('ben_action','consent');
	start_table(TABLESTYLE2);
	text_row_ex(_('Assignment ID:'),'assignment_id',12,12);
	date_row(_('As-of Date:'),'as_of');
	text_row_ex(_('Authoritative Dependant ID:'),'dependent_id',12,12);
	text_row_ex(_('Purpose Code:'),'purpose_code',36,64);
	array_selector_row(_('Decision:'),'decision_token','granted',array('granted'=>_('Granted'),'withdrawn'=>_('Withdrawn')));
	date_row(_('Effective From:'),'consent_from');
	date_row(_('Effective To:'),'consent_to');
	text_row_ex(_('Consent Evidence SHA-256:'),'consent_evidence_sha256',68,64);
	text_row_ex(_('Predecessor Consent ID:'),'predecessor_consent_id',12,12);
	end_table(1);
	submit_center('consent_submit',_('Record Restricted Consent'));
	end_form();
	start_form();
	hidden('_token',ensure_csrf_token());
	hidden('ben_action','dependant');
	start_table(TABLESTYLE2);
	text_row_ex(_('Enrollment ID:'),'enrollment_id',12,12);
	text_row_ex(_('Authoritative Dependant ID:'),'dependent_id',12,12);
	text_row_ex(_('Consent ID:'),'consent_id',12,12);
	text_row_ex(_('Coverage Relation Code:'),'coverage_relation_code',36,64);
	array_selector_row(_('Privacy Classification:'),'privacy_classification','restricted',array('restricted'=>_('Restricted'),
		'sensitive'=>_('Sensitive')));
	date_row(_('Effective From:'),'dependent_from');
	date_row(_('Effective To:'),'dependent_to');
	text_row_ex(_('Relationship Evidence SHA-256:'),'relationship_evidence_sha256',68,64);
	end_table(1);
	submit_center('dependant_submit',_('Bind Authoritative Dependant'));
	end_form();
}
display_note(_('Eligibility, worker/employment/assignment scope and legal entity are resolved server-side. Dependant identity remains owned by the existing HR authority.'));end_page();
?>