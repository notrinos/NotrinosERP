<?php
/** PAY-CORE-009 authoritative mutable state plus immutable operational evidence. */
include_once(dirname(__FILE__).'/migration_readiness_db.inc');
function hrm_pay_core_009_state_columns(){return array(
'hrm_pay_core_009_runs'=>array('run_id','run_key','run_type','payroll_period_id','legal_entity_id','calendar_period_id','period_name','from_date','to_date','chunk_size','request_sha256','state','state_version','state_sha256','checkpoint_no','lease_worker_sha256','lease_token_sha256','lease_expires_at','heartbeat_at','created_by','created_at','updated_at'),
'hrm_pay_core_009_items'=>array('run_item_id','run_id','ordinal_no','employee_id','employee_id_sha256','legal_entity_id',
	'payroll_relationship_id','worker_id','person_id','assignment_id','calendar_period_id','object_scope_sha256','input_sha256',
	'item_state','state_version','item_state_sha256','attempt_no','result_sha256','result_payload_json','lease_token_sha256',
	'last_error_code','created_at','updated_at'));
}
// Operational history belongs to the signed domain audit chain.
function hrm_pay_core_009_event_columns(){return array();}
function hrm_pay_core_009_all_columns(){return hrm_pay_core_009_state_columns();}
function hrm_pay_core_009_trigger_codes(){return array();}
function hrm_pay_core_009_required_indexes(){return array(
'hrm_pay_core_009_runs'=>array('PRIMARY','uq_pc9_run_key','uq_pc9_request','uq_pc9_payroll_period','ix_pc9_run_state_lease','ix_pc9_run_scope'),
'hrm_pay_core_009_items'=>array('PRIMARY','uq_pc9_item_ordinal','uq_pc9_item_employee','ix_pc9_item_state','ix_pc9_item_scope'));
}
?>
