<?php
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
$page_security='SA_HRM_EXECUTE_BENEFIT_COSTING';$path_to_root='../..';include($path_to_root.'/includes/session.inc');include_once($path_to_root.'/includes/ui.inc');include_once($path_to_root.'/hrm/includes/db/hrm_benefit_contribution_db.inc');
$help_context = 'Benefit Contributions';
page(_('Benefit Contributions, Arrears and Continuation'));
$a=isset($_POST['ben_action'])?(string)$_POST['ben_action']:'';if($a!==''&&!check_csrf_token())display_error(_('Invalid CSRF token.'));
elseif($a==='version'){
	$e=null;
	$r=hrm_ben_001_append_contribution_version(array('plan_version_id'=>(int)$_POST['plan_version_id'],'effective_from'=>is_date($_POST['effective_from'])?date2sql($_POST['effective_from']):'',
		'effective_to'=>empty($_POST['effective_to'])?null:(is_date($_POST['effective_to'])?date2sql($_POST['effective_to']):'invalid'),
		'currency_code'=>trim((string)$_POST['currency_code']),'unit_code'=>trim((string)$_POST['unit_code']),'calculation_kind'=>'fixed_amount',
		'employee_fixed_amount'=>trim((string)$_POST['employee_fixed_amount']),'employer_fixed_amount'=>trim((string)$_POST['employer_fixed_amount']),
		'costing_adapter_version_id'=>empty($_POST['costing_adapter_version_id'])?null:(int)$_POST['costing_adapter_version_id'],
		'rounding_contract_sha256'=>trim((string)$_POST['rounding_contract_sha256']),'source_evidence_sha256'=>trim((string)$_POST['source_evidence_sha256']),
		'predecessor_contribution_version_id'=>empty($_POST['predecessor_contribution_version_id'])?null:(int)$_POST['predecessor_contribution_version_id']),
		$e);
	$r===false?display_error(_('Contribution version rejected: ').$e):display_notification(_('Contribution version recorded: ')
		.$r['contribution_sha256']);
}
elseif($a==='cost'){
	$e=null;
	$r=hrm_ben_001_create_contribution_receipt((int)$_POST['enrollment_id'],is_date($_POST['coverage_start'])?date2sql($_POST['coverage_start']):'',
		is_date($_POST['coverage_end'])?date2sql($_POST['coverage_end']):'',is_date($_POST['cost_effective_date'])?date2sql($_POST['cost_effective_date']):'',
		trim((string)$_POST['idempotency_key']),$e);
	$r===false?display_error(_('Costing rejected: ').$e):display_notification(_('Server-derived contribution receipt recorded: ')
		.$r['receipt_sha256']);
}
elseif($a==='arrears'){$e=null;$r=hrm_ben_001_open_arrears((int)$_POST['contribution_receipt_id'],(string)$_POST['portion_code'],trim((string)$_POST['reason_code']),trim((string)$_POST['source_obligation_sha256']),$e);$r===false?display_error(_('Arrears rejected: ').$e):display_notification(_('Arrears obligation recorded: ').$r['arrears_sha256']);}
elseif($a==='movement'){
	$e=null;
	$r=hrm_ben_001_append_arrears_movement((int)$_POST['arrears_id'],(string)$_POST['movement_kind'],trim((string)$_POST['movement_amount']),
		is_date($_POST['movement_date'])?date2sql($_POST['movement_date']):'',trim((string)$_POST['movement_source_sha256']),empty($_POST['predecessor_movement_id'])?null:(int)$_POST['predecessor_movement_id'],
		$e);
	$r===false?display_error(_('Arrears movement rejected: ').$e):display_notification(_('Arrears movement recorded: ').$r['movement_sha256']);
}
elseif($a==='continuation'){
	$e=null;
	$r=hrm_ben_001_append_continuation(array('enrollment_id'=>(int)$_POST['enrollment_id'],'pack_adapter_version_id'=>(int)$_POST['pack_adapter_version_id'],
		'effective_from'=>is_date($_POST['continuation_from'])?date2sql($_POST['continuation_from']):'','effective_to'=>is_date($_POST['continuation_to'])?date2sql($_POST['continuation_to']):'',
		'status_change_evidence_sha256'=>trim((string)$_POST['status_change_evidence_sha256']),'entitlement_evidence_sha256'=>trim((string)$_POST['entitlement_evidence_sha256']),
		'predecessor_continuation_id'=>empty($_POST['predecessor_continuation_id'])?null:(int)$_POST['predecessor_continuation_id']),
		$e);
	$r===false?display_error(_('Continuation rejected: ').$e):display_notification(_('Continuation evidence recorded: ').$r['continuation_sha256']);
}
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','version');
start_table(TABLESTYLE2);
text_row_ex(_('Plan Version ID:'),'plan_version_id',12,12);
date_row(_('Effective From:'),'effective_from');
date_row(_('Effective To:'),'effective_to');
text_row_ex(_('Currency:'),'currency_code',5,3);
text_row_ex(_('Unit Code:'),'unit_code',24,32);
text_row_ex(_('Employee Fixed Amount:'),'employee_fixed_amount',24,24);
text_row_ex(_('Employer Fixed Amount:'),'employer_fixed_amount',24,24);
text_row_ex(_('Costing Adapter Version ID:'),'costing_adapter_version_id',12,12);
text_row_ex(_('Rounding Contract SHA-256:'),'rounding_contract_sha256',68,64);
text_row_ex(_('Source Evidence SHA-256:'),'source_evidence_sha256',68,64);
text_row_ex(_('Predecessor Contribution Version ID:'),'predecessor_contribution_version_id',12,12);
end_table(1);
submit_center('version_submit',_('Append Contribution Version'));
end_form();
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','cost');
start_table(TABLESTYLE2);
text_row_ex(_('Enrollment ID:'),'enrollment_id',12,12);
date_row(_('Coverage Start:'),'coverage_start');
date_row(_('Coverage End:'),'coverage_end');
date_row(_('Effective Date:'),'cost_effective_date');
text_row_ex(_('Idempotency Key:'),'idempotency_key',50,128);
end_table(1);
submit_center('cost_submit',_('Derive Contribution Receipt'));
end_form();
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','arrears');
start_table(TABLESTYLE2);
text_row_ex(_('Contribution Receipt ID:'),'contribution_receipt_id',12,12);
array_selector_row(_('Portion:'),'portion_code','employee',array('employee'=>_('Employee'),'employer'=>_('Employer')));
text_row_ex(_('Reason Code:'),'reason_code',36,64);
text_row_ex(_('Source Obligation SHA-256:'),'source_obligation_sha256',68,64);
end_table(1);
submit_center('arrears_submit',_('Open Arrears'));
end_form();
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','movement');
start_table(TABLESTYLE2);
text_row_ex(_('Arrears ID:'),'arrears_id',12,12);
array_selector_row(_('Movement Kind:'),'movement_kind','recovery',array('recovery'=>_('Recovery'),'recovery_reversal'=>_('Recovery Reversal')));
text_row_ex(_('Amount:'),'movement_amount',24,24);
date_row(_('Effective Date:'),'movement_date');
text_row_ex(_('Source SHA-256:'),'movement_source_sha256',68,64);
text_row_ex(_('Predecessor Movement ID:'),'predecessor_movement_id',12,12);
end_table(1);
submit_center('movement_submit',_('Append Arrears Movement'));
end_form();
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','continuation');
start_table(TABLESTYLE2);
text_row_ex(_('Enrollment ID:'),'enrollment_id',12,12);
text_row_ex(_('Pack Adapter Version ID:'),'pack_adapter_version_id',12,12);
date_row(_('Effective From:'),'continuation_from');
date_row(_('Effective To:'),'continuation_to');
text_row_ex(_('Status Change Evidence SHA-256:'),'status_change_evidence_sha256',68,64);
text_row_ex(_('Entitlement Evidence SHA-256:'),'entitlement_evidence_sha256',68,64);
text_row_ex(_('Predecessor Continuation ID:'),'predecessor_continuation_id',12,12);
end_table(1);
submit_center('continuation_submit',_('Append Configured Continuation'));
end_form();
display_note(_('All monetary arithmetic is exact fixed-point. Rates, matches and continuation periods are not invented by BEN core.'));
end_page();
?>