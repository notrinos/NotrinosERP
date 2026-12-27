<?php
$page_security='SA_HRM_EXECUTE_BENEFITS';
$path_to_root='../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_benefit_enrollment_db.inc');
page(_($help_context = 'Execute Reviewed Benefit Life Event'));
$refusals=array(
	'life_event_request_missing'=>_('There is no life event request with this ID.'),
	'distinct_life_event_executor_required'=>_('You requested this life event yourself. Another user must execute it.'),
	'approved_independent_life_event_review_required'=>_('Another user must approve this life event first. The user who approved it cannot execute it.'));
if(isset($_POST['execute_event'])){
	if(!check_csrf_token())display_error(_('Invalid CSRF token.'));
	else{
		$e=null;
		$r=hrm_ben_001_execute_life_event((int)$_POST['request_id'],$e);
		$r===false?display_error(_('Execution rejected: ').($refusals[$e]??$e)):display_notification(_('Life event executed under immutable receipt: ')
			.$r['life_event_sha256']);
	}
}
start_form();
hidden('_token',ensure_csrf_token());
start_table(TABLESTYLE2);
text_row_ex(_('Life Event Request ID:'),'request_id',12,12);
end_table(1);
submit_center('execute_event',_('Execute Reviewed Life Event'));
end_form();
display_note(_('For approval-required events the executor must be distinct from the requester and the approver.'));
end_page();
?>