<?php
$page_security='SA_HRM_MAP_BENEFIT_PAYROLL';
$path_to_root='../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_benefit_integration_db.inc');
page(_($help_context = 'Benefit Payroll and Balance Mapping'));
$a=isset($_POST['ben_action'])?(string)$_POST['ben_action']:'';
if($a!==''&&!check_csrf_token())display_error(_('Invalid CSRF token.'));
elseif($a==='payroll'){
	$e=null;
	$r=hrm_ben_001_create_payroll_mapping(array('legal_entity_id'=>(int)$_POST['legal_entity_id'],'plan_version_id'=>(int)$_POST['plan_version_id'],
		'portion_code'=>(string)$_POST['portion_code'],'effective_from'=>is_date($_POST['effective_from'])?date2sql($_POST['effective_from']):'',
		'effective_to'=>empty($_POST['effective_to'])?null:(is_date($_POST['effective_to'])?date2sql($_POST['effective_to']):'invalid'),
		'element_version_id'=>(int)$_POST['element_version_id'],'input_definition_id'=>(int)$_POST['input_definition_id'],'unit_code'=>trim((string)$_POST['unit_code']),
		'predecessor_mapping_id'=>empty($_POST['predecessor_mapping_id'])?null:(int)$_POST['predecessor_mapping_id']),$e);
	$r===false?display_error(_('Payroll mapping rejected: ').$e):display_notification(_('Payroll mapping created: ').$r['mapping_sha256']);
}elseif($a==='balance'){
	$e=null;
	$r=hrm_ben_001_create_balance_mapping(array('legal_entity_id'=>(int)$_POST['legal_entity_id'],'plan_version_id'=>(int)$_POST['plan_version_id'],
		'portion_code'=>(string)$_POST['portion_code'],'effective_from'=>is_date($_POST['effective_from'])?date2sql($_POST['effective_from']):'',
		'effective_to'=>empty($_POST['effective_to'])?null:(is_date($_POST['effective_to'])?date2sql($_POST['effective_to']):'invalid'),
		'balance_definition_id'=>(int)$_POST['balance_definition_id'],'predecessor_balance_mapping_id'=>empty($_POST['predecessor_balance_mapping_id'])?null:(int)$_POST['predecessor_balance_mapping_id']),
		$e);
	$r===false?display_error(_('Balance mapping rejected: ').$e):display_notification(_('Payroll balance mapping created: ')
		.$r['mapping_sha256']);
}
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','payroll');
start_table(TABLESTYLE2);
text_row_ex(_('Legal Entity ID:'),'legal_entity_id',12,12);
text_row_ex(_('Plan Version ID:'),'plan_version_id',12,12);
array_selector_row(_('Portion:'),'portion_code','employee',array('employee'=>_('Employee'),'employer'=>_('Employer')));
date_row(_('Effective From:'),'effective_from');
date_row(_('Effective To:'),'effective_to');
text_row_ex(_('Element Version ID:'),'element_version_id',12,12);
text_row_ex(_('Input Definition ID:'),'input_definition_id',12,12);
text_row_ex(_('Unit Code:'),'unit_code',24,32);
text_row_ex(_('Predecessor Mapping ID:'),'predecessor_mapping_id',12,12);
end_table(1);
submit_center('payroll_map',_('Create Payroll Input Mapping'));
end_form();
start_form();
hidden('_token',ensure_csrf_token());
hidden('ben_action','balance');
start_table(TABLESTYLE2);
text_row_ex(_('Legal Entity ID:'),'legal_entity_id',12,12);
text_row_ex(_('Plan Version ID:'),'plan_version_id',12,12);
array_selector_row(_('Portion:'),'portion_code','employee',array('employee'=>_('Employee'),'employer'=>_('Employer')));
date_row(_('Effective From:'),'effective_from');
date_row(_('Effective To:'),'effective_to');
text_row_ex(_('Payroll Balance Definition ID:'),'balance_definition_id',12,12);
text_row_ex(_('Predecessor Balance Mapping ID:'),'predecessor_balance_mapping_id',12,12);
end_table(1);
submit_center('balance_map',_('Create Payroll Balance Mapping'));
end_form();
display_note(_('BEN never calculates final payroll, posts payroll/GL, executes payments, or calculates statutory tax.'));
end_page();
?>