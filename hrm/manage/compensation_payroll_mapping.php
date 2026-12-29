<?php
/** HRM-CMP-001 explicit PAY-CORE-003 mapping administration. */
$page_security='SA_HRM_MAP_COMPENSATION_PAYROLL';
$path_to_root='../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_compensation_governance_db.inc');
page(_($help_context = 'Compensation Payroll Mapping'));
if(isset($_POST['create_mapping'])){
	if(!check_csrf_token())display_error(_('Invalid CSRF token.'));
	else{
		// A number like 1.5 is not read as 1.
		$id=function($field){return ctype_digit(trim((string)$_POST[$field]))?(int)$_POST[$field]:0;};
		$entity=$id('legal_entity_id');
		$currency=strtoupper(trim((string)$_POST['currency_code']));
		$basis=trim((string)$_POST['pay_basis']);
		$pred=hrm_compensation_latest_payroll_mapping_id($entity,$currency,$basis);
		$e=null;
		$r=hrm_cmp_001_create_payroll_mapping(array('legal_entity_id'=>$entity,'currency_code'=>$currency,'pay_basis'=>$basis,'effective_from'=>is_date($_POST['effective_from'])?date2sql($_POST['effective_from']):'',
			'effective_to'=>empty($_POST['effective_to'])?null:(is_date($_POST['effective_to'])?date2sql($_POST['effective_to']):'invalid'),
			'element_version_id'=>$id('element_version_id'),'input_definition_id'=>$id('input_definition_id'),'predecessor_mapping_id'=>$pred),
			$e);
		$r===false?display_error(_('Mapping rejected: ').hrm_cmp_001_refusal_text($e)):display_notification(empty($r['unchanged'])
			?_('Immutable payroll mapping created: ').$r['mapping_sha256']:_('This is already the current mapping. No new version was created.'));
	}
}
start_form();
hidden('_token',ensure_csrf_token());
start_table(TABLESTYLE2);
text_row_ex(_('Legal Entity ID:'),'legal_entity_id',12,12);
text_row_ex(_('Currency:'),'currency_code',5,3);
text_row_ex(_('Pay Basis:'),'pay_basis',20,24);
date_row(_('Effective From:'),'effective_from');
date_row(_('Effective To:'),'effective_to');
text_row_ex(_('Payroll Element Version ID:'),'element_version_id',14,14);
text_row_ex(_('Payroll Input Definition ID:'),'input_definition_id',14,14);
end_table(1);
submit_center('create_mapping',_('Create Mapping Successor'));
end_form();
end_page();
?>
