<?php
/** HRM-CMP-001 reconciliation and forward-only recovery evidence route. */
$page_security='SA_HRM_RECOVER_COMPENSATION';
$path_to_root='../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_compensation_governance_db.inc');
page(_($help_context = 'Compensation Reconciliation and Recovery'));
$a=isset($_POST['cmp_action'])?(string)$_POST['cmp_action']:'';
if($a!==''&&!check_csrf_token())display_error(_('Invalid CSRF token.'));
elseif($a==='reconcile'){
	$e=null;
	$pred=empty($_POST['predecessor_reconciliation_id'])?null:(int)$_POST['predecessor_reconciliation_id'];
	$r=hrm_cmp_001_reconcile_assignment((int)$_POST['assignment_id'],is_date($_POST['as_of_date'])?date2sql($_POST['as_of_date']):'',
		(string)$_POST['status_token'],trim((string)$_POST['evidence_sha256']),$pred,$e);
	$r===false?display_error(_('Reconciliation rejected: ').$e):display_notification(_('Reconciliation recorded: ').$r['reconciliation_sha256']);
}elseif($a==='recover'){
	$e=null;
	$r=hrm_cmp_001_record_recovery((int)$_POST['reconciliation_id'],trim((string)$_POST['action_token']),trim((string)$_POST['evidence_sha256']),
		$e);
	$r===false?display_error(_('Recovery evidence rejected: ').$e):display_notification(_('Recovery evidence recorded: ').$r['recovery_sha256']);
}
start_form();
hidden('_token',ensure_csrf_token());
hidden('cmp_action','reconcile');
start_table(TABLESTYLE2);
text_row_ex(_('Assignment ID:'),'assignment_id',12,12);
date_row(_('As-of Date:'),'as_of_date');
array_selector_row(_('Status:'),'status_token','match',array('match'=>_('Match'),'mismatch'=>_('Mismatch'),'quarantined'=>_('Quarantined'),
	'recovered'=>_('Recovered')));
text_row_ex(_('Predecessor Reconciliation ID:'),'predecessor_reconciliation_id',12,12);
text_row_ex(_('Evidence SHA-256:'),'evidence_sha256',68,64);
end_table(1);
submit_center('reconcile',_('Record Reconciliation'));
end_form();
start_form();
hidden('_token',ensure_csrf_token());
hidden('cmp_action','recover');
start_table(TABLESTYLE2);
text_row_ex(_('Reconciliation ID:'),'reconciliation_id',12,12);
text_row_ex(_('Forward Recovery Action Token:'),'action_token',40,48);
text_row_ex(_('Evidence SHA-256:'),'evidence_sha256',68,64);
end_table(1);
submit_center('recover',_('Record Recovery Evidence'));
end_form();
end_page();
?>
