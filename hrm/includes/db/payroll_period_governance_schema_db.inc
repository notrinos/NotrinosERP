<?php
/** PAY-CORE-002 successor immutable custody installer. */
include_once(dirname(__FILE__).'/payroll_period_schema_db.inc');
function hrm_pay_core_002_successor_expected_columns(){return array(
'hrm_payroll_seed_proposals'=>array('proposal_id','proposal_key','legal_entity_id','currency_code','calendar_code','calendar_name','group_code','group_name','frequency_token','timezone_name','effective_from','period_plan_json','period_plan_sha256','proposal_sha256','maker_id','created_at'),
'hrm_payroll_seed_approvals'=>array('approval_id','proposal_id','proposal_sha256','decision_token','evidence_sha256','approval_sha256','checker_id','approved_at'),
'hrm_payroll_seed_executions'=>array('execution_id','proposal_id','approval_id','calendar_id','calendar_version_id','payroll_group_id','group_version_id','currency_code','period_count','period_set_sha256','execution_sha256','executor_id','executed_at'),
'hrm_payroll_legacy_period_mapping_plans'=>array('mapping_plan_id','legacy_period_id','source_period_sha256','calendar_version_id','group_version_id','legal_entity_id','currency_code','period_key','period_start','period_end','cutoff_date','pay_date','post_date','file_date','mapping_plan_sha256','maker_id','created_at'),
'hrm_payroll_legacy_period_mapping_approvals'=>array('mapping_approval_id','mapping_plan_id','mapping_plan_sha256','evidence_sha256','approval_sha256','checker_id','approved_at'),
'hrm_payroll_legacy_period_conversion_receipts'=>array('conversion_receipt_id','mapping_plan_id','mapping_approval_id','legacy_period_id','source_period_sha256','calendar_period_id','conversion_sha256','executor_id','executed_at'),
'hrm_payroll_legacy_period_reconciliations'=>array('reconciliation_id','conversion_receipt_id','legacy_period_id','source_period_sha256','target_period_sha256','status_token','evidence_sha256','reconciliation_sha256','reviewer_id','created_at'),
'hrm_payroll_relationship_migration_plans'=>array('relationship_plan_id','worker_id','employment_id','assignment_id','legal_entity_id','group_version_id','effective_from','effective_to','source_identity_sha256','relationship_plan_sha256','maker_id','created_at'),
'hrm_payroll_relationship_migration_approvals'=>array('relationship_approval_id','relationship_plan_id','relationship_plan_sha256','evidence_sha256','approval_sha256','checker_id','approved_at'),
'hrm_payroll_relationship_migration_receipts'=>array('relationship_receipt_id','relationship_plan_id','relationship_approval_id','payroll_relationship_id','relationship_member_id','enrollment_id','receipt_sha256','executor_id','executed_at'));
}
