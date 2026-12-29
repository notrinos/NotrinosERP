<?php
/** HRM-CMP-001 base-award request route. */
$page_security='SA_HRM_MANAGE_COMPENSATION';
$path_to_root='../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_compensation_governance_db.inc');
page(_($help_context = 'Base Compensation Award'));
if(isset($_POST['submit_award'])){
	if(!check_csrf_token())display_error(_('Invalid CSRF token.'));
	else{
		$e=null;
		$r=submit_hrm_cmp_001_base_award(trim((string)$_POST['employee_id']),(int)$_POST['review_cycle_id'],\Notrinos\Hrm\EnteredAmount::fromForm('new_amount'),
			(string)$_POST['award_kind'],is_date($_POST['effective_date'])?date2sql($_POST['effective_date']):'',trim((string)$_POST['purpose_code']),
			trim((string)$_POST['evidence_sha256']),trim((string)$_POST['idempotency_key']),$e);
		if ($r === false && $e === 'award_outside_range_or_not_increase')
			$e = _('Enter an amount above the current base pay and within the applicable pay range.');
		$r===false?display_error(_('Award request rejected: ').$e):display_notification(_('Award submitted to central approval workflow. Command ID: ')
			.$r['award_command_id']);
	}
}
start_form();
hidden('_token',ensure_csrf_token());
start_table(TABLESTYLE2);
text_row_ex(_('Employee ID:'),'employee_id',24,20);
text_row_ex(_('Review Cycle ID:'),'review_cycle_id',12,12);
amount_row(_('New Base Amount:'),'new_amount');
array_selector_row(_('Award Kind:'),'award_kind','base_merit',array('base_merit'=>_('Base Merit'),'base_promotion'=>_('Base Promotion'),
	'base_adjustment'=>_('Base Adjustment')));
date_row(_('Effective Date:'),'effective_date');
text_row_ex(_('Pay-equity Purpose Code:'),'purpose_code',30,64);
text_row_ex(_('Evidence SHA-256:'),'evidence_sha256',68,64);
text_row_ex(_('Idempotency Key:'),'idempotency_key',50,128);
end_table(1);
submit_center('submit_award',_('Submit for Approval'));
end_form();
display_note(_('Final approval only seals the command. A different executor must apply the award; payroll calculation/posting/payment authority is not granted here.'));
end_page();
?>
