<?php
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
$page_security='SA_HRM_ENROLL_BENEFITS';$path_to_root='../..';include($path_to_root.'/includes/session.inc');include_once($path_to_root.'/includes/ui.inc');include_once($path_to_root.'/hrm/includes/db/hrm_benefit_enrollment_db.inc');page(_($help_context = 'Benefit Life Event Request'));
$type_refusals=array(
	'life_event_type_plan_missing'=>_('This plan version does not exist.'),
	'life_event_type_predecessor_required'=>_('This plan already has this event type. Enter the version ID that the new version follows.'),
	'life_event_type_predecessor_invalid'=>_('The predecessor must be an earlier version of the same event type and plan.'),
	'life_event_type_predecessor_superseded'=>_('Another version already follows this predecessor. Enter the latest version ID.'));
$a=isset($_POST['ben_action'])?(string)$_POST['ben_action']:'';
$approval_text=array('pending'=>_('waiting for approval in the Approval Dashboard'),'approved'=>_('approved'),
	'decided'=>_('already reviewed'),'not_required'=>_('no approval needed'));
if($a!==''&&!check_csrf_token())display_error(_('Invalid CSRF token.'));
elseif($a==='type'&&user_check_access('SA_HRM_MANAGE_BENEFITS')){
	$e=null;
	$r=hrm_ben_001_append_life_event_type(array('plan_version_id'=>(int)$_POST['plan_version_id'],'event_type_code'=>trim((string)$_POST['event_type_code']),
		'effective_from'=>is_date($_POST['type_from'])?date2sql($_POST['type_from']):'','effective_to'=>empty($_POST['type_to'])?null:(is_date($_POST['type_to'])?date2sql($_POST['type_to']):'invalid'),
		'approval_required'=>isset($_POST['approval_required'])?1:0,'configuration_sha256'=>trim((string)$_POST['configuration_sha256']),
		'predecessor_event_type_version_id'=>empty($_POST['predecessor_event_type_version_id'])?null:(int)$_POST['predecessor_event_type_version_id']),
		$e);
	$r===false?display_error(_('Life-event type rejected: ').($type_refusals[$e]??$e)):display_notification(sprintf(_('Configured event type version %d recorded: %s'),
		$r['life_event_type_version_id'],$r['event_type_sha256']));
}elseif($a==='request'){
	$e=null;
	$r=hrm_ben_001_request_life_event(array('assignment_id'=>(int)$_POST['assignment_id'],'life_event_type_version_id'=>(int)$_POST['life_event_type_version_id'],
		'enrollment_before_id'=>empty($_POST['enrollment_before_id'])?null:(int)$_POST['enrollment_before_id'],'enrollment_after_id'=>empty($_POST['enrollment_after_id'])?null:(int)$_POST['enrollment_after_id'],
		'occurrence_date'=>is_date($_POST['occurrence_date'])?date2sql($_POST['occurrence_date']):'','effective_date'=>is_date($_POST['event_effective_date'])?date2sql($_POST['event_effective_date']):'',
		'event_evidence_sha256'=>trim((string)$_POST['event_evidence_sha256']),'idempotency_key'=>trim((string)$_POST['idempotency_key'])),
		$e);
	$r===false?display_error(_('Life-event request rejected: ').$e):display_notification(sprintf(_('Life-event request %d recorded, %s.'),
		$r['life_event_request_id'],$approval_text[$r['approval_status']]));
}
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','request');
start_table(TABLESTYLE2);
text_row_ex(_('Assignment ID:'),'assignment_id',12,12);
text_row_ex(_('Configured Life Event Type Version ID:'),'life_event_type_version_id',12,12);
text_row_ex(_('Enrollment Before ID:'),'enrollment_before_id',12,12);
text_row_ex(_('Enrollment After ID:'),'enrollment_after_id',12,12);
date_row(_('Occurrence Date:'),'occurrence_date');
date_row(_('Effective Date:'),'event_effective_date');
text_row_ex(_('Event Evidence SHA-256:'),'event_evidence_sha256',68,64);
text_row_ex(_('Idempotency Key:'),'idempotency_key',50,128);
end_table(1);
submit_center('request_submit',_('Request Life Event'));
end_form();
if(user_check_access('SA_HRM_MANAGE_BENEFITS')){
	start_form();
	hidden('_token',ensure_csrf_token());
	hidden('ben_action','type');
	start_table(TABLESTYLE2);
	text_row_ex(_('Plan Version ID:'),'plan_version_id',12,12);
	text_row_ex(_('Configured Event Type Code:'),'event_type_code',36,64);
	date_row(_('Effective From:'),'type_from');
	date_row(_('Effective To:'),'type_to',null,null,0,0,1001); // 1001: an empty end date stays empty
	check_row(_('Independent Approval Required:'),'approval_required',1);
	text_row_ex(_('Configuration SHA-256:'),'configuration_sha256',68,64);
	text_row_ex(_('Predecessor Event Type Version ID:'),'predecessor_event_type_version_id',12,12);
	end_table(1);
	submit_center('type_submit',_('Append Configured Event Type'));
	end_form();
}
display_note(_('Benefits defines no national qualifying life events itself; event types must be set up explicitly.'));
display_note(_('A life event whose type needs approval is approved by another user in the Approval Dashboard.'));end_page();
?>