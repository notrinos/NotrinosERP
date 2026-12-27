<?php
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
$page_security='SA_HRM_MANAGE_BENEFIT_PACK';$path_to_root='../..';include($path_to_root.'/includes/session.inc');include_once($path_to_root.'/includes/ui.inc');include_once($path_to_root.'/hrm/includes/db/hrm_benefit_plan_db.inc');
page(_($help_context = 'Benefit Pack and Provider Adapter Contracts'));
$a=isset($_POST['ben_action'])?(string)$_POST['ben_action']:'';
if($a!==''&&!check_csrf_token())display_error(_('Invalid CSRF token.'));
elseif($a==='adapter'){
	$kind=(string)$_POST['adapter_kind'];
	$e=null;
	$r=hrm_ben_001_append_adapter_version($kind,array('adapter_code'=>trim((string)$_POST['adapter_code']),'version_token'=>trim((string)$_POST['version_token']),
		'effective_from'=>is_date($_POST['effective_from'])?date2sql($_POST['effective_from']):'','effective_to'=>empty($_POST['effective_to'])?null:(is_date($_POST['effective_to'])?date2sql($_POST['effective_to']):'invalid'),
		'capability_json'=>(string)$_POST['capability_json'],'data_contract_sha256'=>trim((string)$_POST['data_contract_sha256']),
		'mapping_sha256'=>trim((string)$_POST['mapping_sha256']),'minimization_sha256'=>trim((string)$_POST['minimization_sha256']),
		'predecessor_adapter_version_id'=>empty($_POST['predecessor_adapter_version_id'])?null:(int)$_POST['predecessor_adapter_version_id']),
		$e);
	$r===false?display_error(_('Adapter version rejected: ').$e):display_notification(sprintf($r['replay']
		?_('This adapter version is already saved with ID %d. Nothing was added.'):_('Adapter version %d created.'),
		$r[$kind==='pack'?'pack_adapter_version_id':'provider_adapter_version_id']));
}
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','adapter');
start_table(TABLESTYLE2);
array_selector_row(_('Adapter Kind:'),'adapter_kind','pack',array('pack'=>_('Pack'),'provider'=>_('Provider')));
text_row_ex(_('Adapter Code:'),'adapter_code',36,64);
text_row_ex(_('Version Token:'),'version_token',36,64);
date_row(_('Effective From:'),'effective_from');
date_row(_('Effective To:'),'effective_to');
textarea_row(_('Capability JSON:'),'capability_json',null,60,5);
text_row_ex(_('Data Contract SHA-256:'),'data_contract_sha256',68,64);
text_row_ex(_('Mapping SHA-256:'),'mapping_sha256',68,64);
text_row_ex(_('Provider Minimization SHA-256:'),'minimization_sha256',68,64);
text_row_ex(_('Predecessor Adapter Version ID:'),'predecessor_adapter_version_id',12,12);
end_table(1);
submit_center('adapter_submit',_('Append Adapter Version'));
end_form();
display_note(_('Provider adapters receive only hashed participant and dependant references and the plan and effective-date data.'));
end_page();
?>
