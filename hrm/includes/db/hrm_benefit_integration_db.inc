<?php
/** HRM-BEN-001 governed PAY-CORE and provider-neutral integration boundaries. */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
require_once(__DIR__.'/../../../includes/db/json_sql.inc');
include_once(dirname(__FILE__).'/hrm_benefit_contribution_db.inc');
function hrm_ben_001_create_payroll_mapping(array $x,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	foreach(array('legal_entity_id','plan_version_id','portion_code','effective_from','element_version_id','input_definition_id',
		'unit_code') as $k)if(!isset($x[$k])){
		$error='payroll_mapping_field_missing';
		return false;
	}
	$f=hrm_ben_001_date($x['effective_from']);
	$t=empty($x['effective_to'])?null:hrm_ben_001_date($x['effective_to']);
	$u=parse_reference_token($x['unit_code'],32);
	if($a<=0||!current_user_has_access('SA_HRM_MAP_BENEFIT_PAYROLL')||!in_array($x['portion_code'],array('employee','employer'),true)||(int)$x['legal_entity_id']<=0||(int)$x['plan_version_id']<=0||$f===false||($t!==null&&($t===false||$t<$f))||(int)$x['element_version_id']<=0||(int)$x['input_definition_id']<=0||$u===false){
		$error='payroll_mapping_invalid_or_unauthorized';
		return false;
	}
	$pred=empty($x['predecessor_mapping_id'])?null:(int)$x['predecessor_mapping_id'];
	$p=array('legal_entity_id'=>(int)$x['legal_entity_id'],'plan_version_id'=>(int)$x['plan_version_id'],'portion_code'=>$x['portion_code'],
		'effective_from'=>$f,'effective_to'=>$t,'element_version_id'=>(int)$x['element_version_id'],'input_definition_id'=>(int)$x['input_definition_id'],
		'unit_code'=>$u,'predecessor_mapping_id'=>$pred);
	$sha=hrm_ben_001_hash($p);
	begin_transaction();
	$q=db_query('SELECT p.plan_id,b.legal_entity_id FROM '.TB_PREF.'hrm_ben_plan_versions p INNER JOIN '.TB_PREF.'hrm_ben_plans b ON b.plan_id=p.plan_id WHERE p.plan_version_id='
		.$p['plan_version_id'].' LIMIT 2 FOR UPDATE');
	$pv=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$pv||(int)$pv['legal_entity_id']!==$p['legal_entity_id']){
		cancel_transaction();
		$error='payroll_mapping_plan_scope_mismatch';
		return false;
	}
	$error=payroll_mapping_target_refusal($p['element_version_id'],$p['input_definition_id'],$f,$t);
	if($error!==''){
		cancel_transaction();
		return false;
	}
	$error=null;
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_payroll_mappings (legal_entity_id,plan_version_id,portion_code,effective_from,effective_to,element_version_id,input_definition_id,unit_code,predecessor_mapping_id,mapping_sha256,created_by) VALUES ('
		.$p['legal_entity_id'].','.$p['plan_version_id'].','.db_escape($p['portion_code']).','.db_escape($f).','.($t===null?'NULL':db_escape($t))
		.','.$p['element_version_id'].','.$p['input_definition_id'].','.db_escape($u).','.($pred===null?'NULL':$pred).','.db_escape($sha)
		.','.$a.')';
	$id=hrm_ben_001_insert_idempotent('hrm_ben_payroll_mappings','mapping_id','mapping_sha256',$sha,$sql,$error);
	if($id===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('mapping_id'=>$id,'mapping_sha256'=>$sha);
}
function hrm_ben_001_send_contribution_to_payroll($receipt_id,$portion_code,$payroll_period_id,$command_key,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	$cmd=parse_reference_token($command_key,160);
	if($a<=0||!current_user_has_access('SA_HRM_EXECUTE_BENEFIT_PAYROLL')||!in_array($portion_code,array('employee','employer'),true)||$cmd===false){
		$error='payroll_handoff_invalid_or_unauthorized';
		return false;
	}
	begin_transaction();
	$q=db_query('SELECT r.*,e.assignment_id,e.legal_entity_id,e.plan_version_id,e.election_evidence_sha256 FROM '.TB_PREF.'hrm_ben_contribution_receipts r INNER JOIN '
		.TB_PREF.'hrm_ben_enrollments e ON e.enrollment_id=r.enrollment_id WHERE r.contribution_receipt_id='.(int)$receipt_id.' LIMIT 2 FOR UPDATE');
	$r=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$r){
		cancel_transaction();
		$error='contribution_receipt_missing';
		return false;
	}
	$amount=$portion_code==='employee'?$r['employee_amount']:$r['employer_amount'];
	$rel=hrm_ben_001_resolve_payroll_relationship((int)$r['assignment_id'],$r['effective_date'],true,$error);
	if(!$rel){
		cancel_transaction();
		return false;
	}
	$q=db_query('SELECT c.calendar_period_id FROM '.TB_PREF.'payroll_periods lp INNER JOIN '.TB_PREF.'hrm_payroll_legacy_period_conversion_receipts c ON c.legacy_period_id=lp.period_id WHERE lp.period_id='
		.(int)$payroll_period_id.' AND lp.from_date<='.db_escape($r['effective_date']).' AND lp.to_date>='.db_escape($r['effective_date'])
		.' LIMIT 2 FOR UPDATE');
	$per=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$per){
		cancel_transaction();
		$error='payroll_period_out_of_scope';
		return false;
	}
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_ben_payroll_mappings WHERE legal_entity_id='.(int)$r['legal_entity_id'].' AND plan_version_id='
		.(int)$r['plan_version_id'].' AND portion_code='.db_escape($portion_code).' AND effective_from<='.db_escape($r['effective_date'])
		.' AND (effective_to IS NULL OR effective_to>='.db_escape($r['effective_date']).') ORDER BY effective_from DESC LIMIT 2 FOR UPDATE');
	$map=$q&&db_num_rows($q)>=1?db_fetch_assoc($q):false;
	if(!$map||$map['unit_code']!==$r['unit_code']){
		cancel_transaction();
		$error='benefit_payroll_mapping_ambiguous_or_missing';
		return false;
	}
	$source=hrm_ben_001_hash(array('receipt_sha256'=>$r['receipt_sha256'],'mapping_sha256'=>$map['mapping_sha256'],'portion_code'=>$portion_code,
		'adapter_version'=>HRM_BEN_001_PAYROLL_ADAPTER_VERSION));
	$candidate=array('payroll_relationship_id'=>(int)$rel['payroll_relationship_id'],'assignment_id'=>(int)$r['assignment_id'],
		'element_version_id'=>(int)$map['element_version_id'],'input_definition_id'=>(int)$map['input_definition_id'],'effective_date'=>$r['effective_date'],
		'value_type'=>'decimal','value'=>hrm_ben_001_decimal($amount),'source_kind'=>'hrm_ben_001_optional_benefit','source_event_id'=>$receipt_id
		.':'.$portion_code,'source_sha256'=>$source,'approval_evidence_sha256'=>$r['election_evidence_sha256']);
	$pc3=hrm_pay_core_003_write_approved_input($candidate,$error);
	if($pc3===false){
		cancel_transaction();
		return false;
	}
	$sha=hrm_ben_001_hash(array('receipt_id'=>(int)$receipt_id,'portion_code'=>$portion_code,'mapping_id'=>(int)$map['mapping_id'],
		'payroll_relationship_id'=>(int)$rel['payroll_relationship_id'],'payroll_period_id'=>(int)$payroll_period_id,'calendar_period_id'=>(int)$per['calendar_period_id'],
		'approved_input_sha256'=>$pc3['input_sha256'],'command_key'=>$cmd,'executed_by'=>$a));
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_payroll_handoffs (contribution_receipt_id,mapping_id,portion_code,payroll_relationship_id,payroll_period_id,calendar_period_id,assignment_id,amount,approved_input_id,approved_input_sha256,adapter_version,command_key,handoff_sha256,executed_by) VALUES ('
		.(int)$receipt_id.','.(int)$map['mapping_id'].','.db_escape($portion_code).','.(int)$rel['payroll_relationship_id'].','
		.(int)$payroll_period_id.','.(int)$per['calendar_period_id'].','.(int)$r['assignment_id'].','.db_escape(hrm_ben_001_decimal($amount))
		.','.(int)$pc3['approved_input_id'].','.db_escape($pc3['input_sha256']).','.db_escape(HRM_BEN_001_PAYROLL_ADAPTER_VERSION)
		.','.db_escape($cmd).','.db_escape($sha).','.$a.')';
	if(!db_query($sql)){
		cancel_transaction();
		$error='payroll_handoff_insert_failed_or_replayed';
		return false;
	}
	$id=(int)db_insert_id();
	commit_transaction();
	return array('handoff_id'=>$id,'handoff_sha256'=>$sha,'approved_input_id'=>(int)$pc3['approved_input_id']);
}
function hrm_ben_001_create_balance_mapping(array $x,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	foreach(array('legal_entity_id','plan_version_id','portion_code','effective_from','balance_definition_id') as $k)if(!isset($x[$k])){
		$error='balance_mapping_field_missing';
		return false;
	}
	$f=hrm_ben_001_date($x['effective_from']);
	$t=empty($x['effective_to'])?null:hrm_ben_001_date($x['effective_to']);
	if($a<=0||!current_user_has_access('SA_HRM_MAP_BENEFIT_PAYROLL')||!in_array($x['portion_code'],array('employee','employer'),true)||(int)$x['legal_entity_id']<=0||(int)$x['plan_version_id']<=0||(int)$x['balance_definition_id']<=0||$f===false||($t!==null&&($t===false||$t<$f))){
		$error='balance_mapping_invalid_or_unauthorized';
		return false;
	}
	$pred=empty($x['predecessor_balance_mapping_id'])?null:(int)$x['predecessor_balance_mapping_id'];
	$p=array('legal_entity_id'=>(int)$x['legal_entity_id'],'plan_version_id'=>(int)$x['plan_version_id'],'portion_code'=>$x['portion_code'],
		'effective_from'=>$f,'effective_to'=>$t,'balance_definition_id'=>(int)$x['balance_definition_id'],'predecessor_balance_mapping_id'=>$pred);
	$sha=hrm_ben_001_hash($p);
	begin_transaction();
	$q=db_query('SELECT legal_entity_id FROM '.TB_PREF.'hrm_pay_balance_definitions WHERE balance_definition_id='.(int)$x['balance_definition_id']
		.' LIMIT 2 FOR UPDATE');
	$bd=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$bd||(int)$bd['legal_entity_id']!==(int)$x['legal_entity_id']){
		cancel_transaction();
		$error='pay_core_006_balance_definition_scope_mismatch';
		return false;
	}
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_balance_mappings (legal_entity_id,plan_version_id,portion_code,effective_from,effective_to,balance_definition_id,predecessor_balance_mapping_id,mapping_sha256,created_by) VALUES ('
		.$p['legal_entity_id'].','.$p['plan_version_id'].','.db_escape($p['portion_code']).','.db_escape($f).','.($t===null?'NULL':db_escape($t))
		.','.$p['balance_definition_id'].','.($pred===null?'NULL':$pred).','.db_escape($sha).','.$a.')';
	$id=hrm_ben_001_insert_idempotent('hrm_ben_balance_mappings','balance_mapping_id','mapping_sha256',$sha,$sql,$error);
	if($id===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('balance_mapping_id'=>$id,'mapping_sha256'=>$sha);
}
function hrm_ben_001_record_pay_core_006_handoff($arrears_id,$mapping_id,$movement_id,$movement_sha256,$command_key,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	$cmd=parse_reference_token($command_key,160);
	if($a<=0||!current_user_has_access('SA_HRM_EXECUTE_BENEFIT_PAYROLL')||(int)$movement_id<=0||hrm_ben_001_sha256($movement_sha256)===false||$cmd===false){
		$error='balance_handoff_invalid_or_unauthorized';
		return false;
	}
	begin_transaction();
	$q=db_query('SELECT a.*,r.enrollment_id,e.legal_entity_id,e.plan_version_id FROM '.TB_PREF.'hrm_ben_arrears a INNER JOIN '
		.TB_PREF.'hrm_ben_contribution_receipts r ON r.contribution_receipt_id=a.contribution_receipt_id INNER JOIN '.TB_PREF.'hrm_ben_enrollments e ON e.enrollment_id=r.enrollment_id WHERE a.arrears_id='
		.(int)$arrears_id.' LIMIT 2 FOR UPDATE');
	$arr=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_ben_balance_mappings WHERE balance_mapping_id='.(int)$mapping_id.' LIMIT 2 FOR UPDATE');
	$map=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$arr||!$map||(int)$arr['legal_entity_id']!==(int)$map['legal_entity_id']||(int)$arr['plan_version_id']!==(int)$map['plan_version_id']||$arr['portion_code']!==$map['portion_code']){
		cancel_transaction();
		$error='balance_handoff_scope_mismatch';
		return false;
	}
	$q=db_query('SELECT movement_id,balance_definition_id,legal_entity_id,movement_sha256 FROM '.TB_PREF.'hrm_pay_balance_movements WHERE movement_id='
		.(int)$movement_id.' LIMIT 2 FOR UPDATE');
	$movement=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$movement||(int)$movement['balance_definition_id']!==(int)$map['balance_definition_id']||(int)$movement['legal_entity_id']!==(int)$map['legal_entity_id']||!hash_equals(strtolower((string)$movement['movement_sha256']),
		strtolower((string)$movement_sha256))){
		cancel_transaction();
		$error='pay_core_006_movement_identity_mismatch';
		return false;
	}
	$sha=hrm_ben_001_hash(array('arrears_id'=>(int)$arrears_id,'mapping_sha256'=>$map['mapping_sha256'],'pay_core_movement_id'=>(int)$movement_id,
		'pay_core_movement_sha256'=>strtolower($movement_sha256),'boundary_version'=>HRM_BEN_001_BALANCE_BOUNDARY_VERSION,'command_key'=>$cmd));
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_balance_handoffs (arrears_id,balance_mapping_id,pay_core_movement_id,pay_core_movement_sha256,boundary_version,command_key,handoff_sha256,recorded_by) VALUES ('
		.(int)$arrears_id.','.(int)$mapping_id.','.(int)$movement_id.','.db_escape(strtolower($movement_sha256)).','.db_escape(HRM_BEN_001_BALANCE_BOUNDARY_VERSION)
		.','.db_escape($cmd).','.db_escape($sha).','.$a.')';
	if(!db_query($sql)){
		cancel_transaction();
		$error='balance_handoff_insert_failed_or_replayed';
		return false;
	}
	$id=(int)db_insert_id();
	commit_transaction();
	return array('balance_handoff_id'=>$id,'handoff_sha256'=>$sha);
}
function hrm_ben_001_record_provider_attempt(array $x,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	foreach(array('enrollment_id','provider_adapter_version_id','operation_code','effective_date','idempotency_key','attempt_no',
		'response_status','reconciliation_state','retry_state','recovery_state') as $k)if(!isset($x[$k])){
		$error='provider_operation_field_missing';
		return false;
	}
	if($a<=0||!current_user_has_access('SA_HRM_EXECUTE_BENEFIT_PROVIDER')){
		$error='access_denied';
		return false;
	}
	begin_transaction();
	$q=db_query('SELECT e.*,p.plan_code,v.version_token,v.provider_adapter_version_id FROM '.TB_PREF.'hrm_ben_enrollments e INNER JOIN '
		.TB_PREF.'hrm_ben_plans p ON p.plan_id=e.plan_id INNER JOIN '.TB_PREF.'hrm_ben_plan_versions v ON v.plan_version_id=e.plan_version_id WHERE e.enrollment_id='
		.(int)$x['enrollment_id'].' LIMIT 2 FOR UPDATE');
	$e=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$e||(int)$e['provider_adapter_version_id']!==(int)$x['provider_adapter_version_id']){
		cancel_transaction();
		$error='provider_adapter_scope_mismatch';
		return false;
	}
	$participant=hrm_ben_001_hash(array('worker_id'=>(int)$e['worker_id'],'legal_entity_id'=>(int)$e['legal_entity_id'],'provider_adapter_version_id'=>(int)$x['provider_adapter_version_id']));
	$deps=array();
	$q=db_query('SELECT dependent_id,binding_sha256 FROM '.TB_PREF.'hrm_ben_enrollment_dependants WHERE enrollment_id='.(int)$x['enrollment_id']
		.' ORDER BY dependent_id FOR UPDATE');
	if(!$q){
		cancel_transaction();
		$error='provider_dependant_scope_unreadable';
		return false;
	}while($d=db_fetch_assoc($q))$deps[]=hrm_ben_001_hash(array('dependent_id'=>(int)$d['dependent_id'],'binding_sha256'=>$d['binding_sha256'],
		'provider_adapter_version_id'=>(int)$x['provider_adapter_version_id']));
	$payload=hrm_ben_001_minimized_provider_payload(array('operation_code'=>$x['operation_code'],'participant_reference_sha256'=>$participant,
		'dependant_reference_sha256s'=>$deps,'plan_code'=>$e['plan_code'],'plan_version_token'=>$e['version_token'],'effective_date'=>$x['effective_date']));
	if($payload===false){
		cancel_transaction();
		$error='provider_minimized_payload_invalid';
		return false;
	}
	$json=json_encode($payload,JSON_UNESCAPED_SLASHES);
	$request_sha=hash('sha256',$json);
	$idem=parse_reference_token($x['idempotency_key'],160);
	$resp=empty($x['response_sha256'])?null:hrm_ben_001_sha256($x['response_sha256']);
	$ack=empty($x['acknowledgement_ref_sha256'])?null:hrm_ben_001_sha256($x['acknowledgement_ref_sha256']);
	if($idem===false||parse_reference_token($x['operation_code'],64)===false||hrm_ben_001_date($x['effective_date'])===false||(int)$x['attempt_no']<=0||!in_array($x['response_status'],
		array('pending','acknowledged','rejected','timeout','unknown'),true)||!in_array($x['reconciliation_state'],array('pending',
		'matched','mismatch','unknown'),true)||!in_array($x['retry_state'],array('none','retryable','exhausted'),true)||!in_array($x['recovery_state'],
		array('none','required','recovered','quarantined'),true)||$resp===false||$ack===false||($x['response_status']==='acknowledged'&&($resp===null||$ack===null))){
		cancel_transaction();
		$error='provider_response_evidence_invalid';
		return false;
	}
	$ih=hash('sha256',$idem);
	$p=array('enrollment_id'=>(int)$x['enrollment_id'],'provider_adapter_version_id'=>(int)$x['provider_adapter_version_id'],
		'operation_code'=>$x['operation_code'],'participant_reference_sha256'=>$participant,'dependant_scope_sha256'=>hrm_ben_001_hash($deps),
		'request_payload_json'=>$json,'request_sha256'=>$request_sha,'idempotency_hash'=>$ih,'attempt_no'=>(int)$x['attempt_no'],
		'response_status'=>$x['response_status'],'response_sha256'=>$resp,'acknowledgement_ref_sha256'=>$ack,'reconciliation_state'=>$x['reconciliation_state'],
		'retry_state'=>$x['retry_state'],'recovery_state'=>$x['recovery_state']);
	$sha=hrm_ben_001_hash($p);
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_provider_operations (enrollment_id,provider_adapter_version_id,operation_code,participant_reference_sha256,dependant_scope_sha256,request_payload_json,request_sha256,idempotency_hash,attempt_no,response_status,response_sha256,acknowledgement_ref_sha256,reconciliation_state,retry_state,recovery_state,operation_sha256,recorded_by) VALUES ('
		.$p['enrollment_id'].','.$p['provider_adapter_version_id'].','.db_escape($p['operation_code']).','.db_escape($participant)
		.','.db_escape($p['dependant_scope_sha256']).','.db_escape_json($json).','.db_escape($request_sha).','.db_escape($ih).','.$p['attempt_no']
		.','.db_escape($p['response_status']).','.($resp===null?'NULL':db_escape($resp)).','.($ack===null?'NULL':db_escape($ack))
		.','.db_escape($p['reconciliation_state']).','.db_escape($p['retry_state']).','.db_escape($p['recovery_state']).','.db_escape($sha)
		.','.$a.')';
	if(!db_query($sql)){
		cancel_transaction();
		$error='provider_operation_insert_failed_or_duplicate_attempt';
		return false;
	}
	$id=(int)db_insert_id();
	commit_transaction();
	return array('provider_operation_id'=>$id,'operation_sha256'=>$sha,'request_payload'=>$payload,'request_sha256'=>$request_sha);
}
function hrm_ben_001_reconcile_provider(array $x,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	foreach(array('provider_operation_id','expected_sha256','status_token','evidence_sha256') as $k)if(!isset($x[$k])){
		$error='provider_reconciliation_field_missing';
		return false;
	}
	$exp=hrm_ben_001_sha256($x['expected_sha256']);
	$obs=empty($x['observed_sha256'])?null:hrm_ben_001_sha256($x['observed_sha256']);
	if($a<=0||!current_user_has_access('SA_HRM_RECONCILE_BENEFIT_PROVIDER')||$exp===false||hrm_ben_001_sha256($x['evidence_sha256'])===false||!in_array($x['status_token'],
		array('matched','mismatch','unknown','quarantined','recovered'),true)||$obs===false||($x['status_token']!=='unknown'&&$obs===null)){
		$error='provider_reconciliation_invalid_or_unauthorized';
		return false;
	}
	$pred=empty($x['predecessor_reconciliation_id'])?null:(int)$x['predecessor_reconciliation_id'];
	begin_transaction();
	$q=db_query('SELECT operation_sha256,response_status FROM '.TB_PREF.'hrm_ben_provider_operations WHERE provider_operation_id='
		.(int)$x['provider_operation_id'].' LIMIT 2 FOR UPDATE');
	$op=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$op||!hash_equals(strtolower((string)$op['operation_sha256']),$exp)) {
		cancel_transaction();
		$error='provider_expected_identity_mismatch';
		return false;
	}
	if($x['status_token']==='matched'&&!hash_equals($exp,$obs)){
		cancel_transaction();
		$error='provider_matched_hash_mismatch';
		return false;
	}
	$p=array('provider_operation_id'=>(int)$x['provider_operation_id'],'expected_sha256'=>$exp,'observed_sha256'=>$obs,'status_token'=>$x['status_token'],
		'evidence_sha256'=>strtolower($x['evidence_sha256']),'predecessor_reconciliation_id'=>$pred);
	$sha=hrm_ben_001_hash($p);
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_provider_reconciliations (provider_operation_id,expected_sha256,observed_sha256,status_token,evidence_sha256,predecessor_reconciliation_id,reconciliation_sha256,reviewed_by) VALUES ('
		.$p['provider_operation_id'].','.db_escape($exp).','.($obs===null?'NULL':db_escape($obs)).','.db_escape($p['status_token'])
		.','.db_escape($p['evidence_sha256']).','.($pred===null?'NULL':$pred).','.db_escape($sha).','.$a.')';
	$id=hrm_ben_001_insert_idempotent('hrm_ben_provider_reconciliations','provider_reconciliation_id','reconciliation_sha256',
		$sha,$sql,$error);
	if($id===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('provider_reconciliation_id'=>$id,'reconciliation_sha256'=>$sha);
}
?>
