<?php
/**
 * Governed append-only PAY-CORE-007 writers/readers. Retro plans are approved in the shared approval workflow.
 * Not loaded by payroll_engine.inc. No GL/payment/bank/statutory execution is present.
 */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once(dirname(dirname(__FILE__)).'/payroll/payroll_retro_contract.inc');
include_once(dirname(__FILE__).'/payroll_retro_schema_db.inc');
include_once(dirname(__FILE__).'/payroll_execution_governance_db.inc');
function hrm_pay_core_007_access($p){return function_exists('user_check_access')&&user_check_access($p);}
function hrm_pay_core_007_manage_transaction(){return empty($GLOBALS['transaction_level']);}
function hrm_pay_core_007_one($sql){$r=db_query($sql);if(!$r)return false;$x=db_fetch_assoc($r);if(!$x)return false;if(db_fetch_assoc($r))return false;return $x;}
function hrm_pay_core_007_sql_id($v){return $v===null?'NULL':(string)(int)$v;}
function hrm_pay_core_007_sql_token($v){return $v===null?'NULL':db_escape($v);}

/** Object-level scope/BOLA: relationship -> legal entity/worker/person/assignment must agree. */
function hrm_pay_core_007_assert_object_scope(array $scope,&$error=null)
{
    $error=null;$s=hrm_pay_core_007_scope($scope,$error);if($s===false)return false;
    $rel=hrm_pay_core_007_one('SELECT worker_id,legal_entity_id FROM '.TB_PREF.'hrm_payroll_relationships WHERE payroll_relationship_id='.(int)$s['payroll_relationship_id'].' LIMIT 2');if(!$rel){$error='payroll_relationship_missing';return false;}
    if((int)$rel['legal_entity_id']!==$s['legal_entity_id']){$error='legal_entity_scope_mismatch';return false;}$worker=(int)$rel['worker_id'];if($s['worker_id']!==null&&$worker!==$s['worker_id']){$error='worker_scope_mismatch';return false;}
    if($s['person_id']!==null){$w=hrm_pay_core_007_one('SELECT person_id FROM '.TB_PREF.'hrm_workers WHERE worker_id='.$worker.' LIMIT 2');if(!$w||(int)$w['person_id']!==$s['person_id']){$error='person_scope_mismatch';return false;}}
    if($s['assignment_id']!==null){$m=hrm_pay_core_007_one('SELECT relationship_member_id FROM '.TB_PREF.'hrm_payroll_relationship_members WHERE payroll_relationship_id='.$s['payroll_relationship_id'].' AND assignment_id='.$s['assignment_id'].' LIMIT 2');if(!$m){$error='assignment_scope_mismatch';return false;}}
    return $s;
}
function hrm_pay_core_007_event_scope_from_row(array $r){return array('legal_entity_id'=>(int)$r['legal_entity_id'],'payroll_relationship_id'=>(int)$r['payroll_relationship_id'],'worker_id'=>$r['worker_id']===null?null:(int)$r['worker_id'],'person_id'=>$r['person_id']===null?null:(int)$r['person_id'],'assignment_id'=>$r['assignment_id']===null?null:(int)$r['assignment_id']);}
function hrm_pay_core_007_event_from_row(array $r,&$error=null){
	$x=array_merge(hrm_pay_core_007_event_scope_from_row($r),array('source_family'=>$r['source_family'],'source_system'=>$r['source_system'],
		'source_type'=>$r['source_type'],'source_key'=>$r['source_key'],'source_sha256'=>$r['source_sha256'],'effective_from'=>$r['effective_from'],
		'effective_to'=>$r['effective_to'],'evidence_sha256'=>$r['evidence_sha256']));
	$e=hrm_pay_core_007_event($x,$error);
	if($e===false||!hash_equals((string)$r['event_sha256'],$e['event_sha256'])){
		$error=$e===false?$error:'event_hash_drift';
		return false;
	}
	return $e;
}

function hrm_pay_core_007_append_event(array $input,&$error=null)
{
    $error=null;$actor=current_user_id_or_zero();if($actor<=0||!hrm_pay_core_007_access('SA_HRM_MANAGE_PAY_CORE_RETRO')){$error='access_denied';return false;}$e=hrm_pay_core_007_event($input,$error);if($e===false)return false;$s=hrm_pay_core_007_assert_object_scope($e['scope'],$error);if($s===false)return false;
    $manage=hrm_pay_core_007_manage_transaction();
    if($manage)begin_transaction();
    $existing=hrm_pay_core_007_one('SELECT retro_event_id,event_sha256,source_sha256 FROM '.TB_PREF.'hrm_pay_retro_events WHERE payroll_relationship_id='
      .$s['payroll_relationship_id'].' AND source_family='.db_escape($e['source_family']).' AND source_system='.db_escape($e['source_system'])
      .' AND source_key='.db_escape($e['source_key']).' LIMIT 2 FOR UPDATE');
    if($existing){if(!hash_equals((string)$existing['event_sha256'],$e['event_sha256'])||!hash_equals((string)$existing['source_sha256'],$e['source_sha256'])){if($manage)cancel_transaction();$error='retro_source_conflict';return false;}$id=(int)$existing['retro_event_id'];if($manage)commit_transaction();return $id;}
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_events (legal_entity_id,payroll_relationship_id,worker_id,person_id,assignment_id,source_family,source_system,source_type,source_key,source_sha256,effective_from,effective_to,evidence_sha256,event_sha256,recorded_by) VALUES ('
      .$s['legal_entity_id'].','.$s['payroll_relationship_id'].','.hrm_pay_core_007_sql_id($s['worker_id']).','.hrm_pay_core_007_sql_id($s['person_id'])
      .','.hrm_pay_core_007_sql_id($s['assignment_id']).','.db_escape($e['source_family']).','.db_escape($e['source_system'])
      .','.db_escape($e['source_type']).','.db_escape($e['source_key']).','.db_escape($e['source_sha256']).','.db_escape($e['effective_from'])
      .','.hrm_pay_core_007_sql_token($e['effective_to']).','.db_escape($e['evidence_sha256']).','.db_escape($e['event_sha256'])
      .','.$actor.')';
    if(!db_query($sql)){
      if($manage)cancel_transaction();
      $error='retro_event_insert_failed';
      return false;
    }
    $id=(int)db_insert_id();
    if($manage)commit_transaction();
    return $id;
}

/** Deterministically discovers only immutable CORE-004 results whose period overlaps the event. */
function hrm_pay_core_007_discover_and_record_affected_results($retro_event_id,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $retro_event_id=(int)$retro_event_id;
    if($actor<=0||!hrm_pay_core_007_access('SA_HRM_REVIEW_PAY_CORE_RETRO')||$retro_event_id<=0){
      $error='access_denied';
      return false;
    }
    $row=hrm_pay_core_007_one('SELECT * FROM '.TB_PREF.'hrm_pay_retro_events WHERE retro_event_id='.$retro_event_id.' LIMIT 2');
    if(!$row){
      $error='retro_event_missing';
      return false;
    }
    $e=hrm_pay_core_007_event_from_row($row,$error);
    if($e===false||hrm_pay_core_007_assert_object_scope($e['scope'],$error)===false)return false;
    $q=db_query('SELECT r.result_id,r.result_sha256,r.snapshot_sha256,s.calendar_period_id,s.legal_entity_id,s.payroll_relationship_id,s.assignment_id,p.period_start,p.period_end FROM '
      .TB_PREF.'hrm_pay_core_004_results r INNER JOIN '.TB_PREF.'hrm_pay_core_004_snapshots s ON s.snapshot_id=r.snapshot_id INNER JOIN '
      .TB_PREF.'hrm_payroll_calendar_periods p ON p.calendar_period_id=s.calendar_period_id WHERE s.payroll_relationship_id='
      .$e['scope']['payroll_relationship_id'].' AND s.legal_entity_id='.$e['scope']['legal_entity_id']);
    if(!$q){
      $error='affected_result_read_failed';
      return false;
    }
    $c=array();
    while($x=db_fetch_assoc($q))$c[]=$x;
    $found=hrm_pay_core_007_discover_affected_results(array_merge($e['scope'],$e),$c,$error);
    if($found===false)return false;
    $manage=hrm_pay_core_007_manage_transaction();
    if($manage)begin_transaction();
    $ids=array();
    foreach($found as $d){
      $existing=hrm_pay_core_007_one('SELECT affected_result_id,discovery_sha256 FROM '.TB_PREF.'hrm_pay_retro_affected_results WHERE retro_event_id='
        .$retro_event_id.' AND original_result_id='.(int)$d['result_id'].' LIMIT 2 FOR UPDATE');
      if($existing){
        if(!hash_equals((string)$existing['discovery_sha256'],$d['discovery_sha256'])){
          if($manage)cancel_transaction();
          $error='affected_result_conflict';
          return false;
        }
        $ids[]=(int)$existing['affected_result_id'];
        continue;
      }
      $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_affected_results (retro_event_id,original_result_id,original_result_sha256,original_snapshot_sha256,calendar_period_id,period_start,period_end,discovery_sha256,discovered_by) VALUES ('
        .$retro_event_id.','.(int)$d['result_id'].','.db_escape($d['result_sha256']).','.db_escape($d['snapshot_sha256'])
        .','.(int)$d['calendar_period_id'].','.db_escape($d['period_start']).','.db_escape($d['period_end']).','.db_escape($d['discovery_sha256'])
        .','.$actor.')';
      if(!db_query($sql)){
        if($manage)cancel_transaction();
        $error='affected_result_insert_failed';
        return false;
      }
      $ids[]=(int)db_insert_id();
    }
    if($manage)commit_transaction();
    return $ids;
}

function hrm_pay_core_007_record_historical_context($affected_result_id,array $context,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $affected_result_id=(int)$affected_result_id;
    if($actor<=0||!hrm_pay_core_007_access('SA_HRM_REVIEW_PAY_CORE_RETRO')||$affected_result_id<=0){
      $error='access_denied';
      return false;
    }
    $a=hrm_pay_core_007_one('SELECT a.*,e.legal_entity_id,e.payroll_relationship_id,e.worker_id,e.person_id,e.assignment_id FROM '
      .TB_PREF.'hrm_pay_retro_affected_results a INNER JOIN '.TB_PREF.'hrm_pay_retro_events e ON e.retro_event_id=a.retro_event_id WHERE a.affected_result_id='
      .$affected_result_id.' LIMIT 2');
    if(!$a){
      $error='affected_result_missing';
      return false;
    }
    if(hrm_pay_core_007_assert_object_scope(hrm_pay_core_007_event_scope_from_row($a),$error)===false)return false;
    $snap=hrm_pay_core_007_one('SELECT s.*,r.result_sha256 FROM '.TB_PREF.'hrm_pay_core_004_results r INNER JOIN '.TB_PREF.'hrm_pay_core_004_snapshots s ON s.snapshot_id=r.snapshot_id WHERE r.result_id='.(int)$a['original_result_id'].' LIMIT 2');if(!$snap){$error='original_result_missing';return false;}
    $context['affected_result_id']=$affected_result_id;
    $context['original_result_id']=(int)$a['original_result_id'];
    $context['original_result_sha256']=$snap['result_sha256'];
    $context['original_snapshot_sha256']=$snap['snapshot_sha256'];
    foreach(array('approved_inputs_sha256','element_versions_sha256','eligibility_sha256','rule_artifacts_sha256','source_events_sha256',
      'configuration_sha256') as $k)$context[$k]=$snap[$k];
    $c=hrm_pay_core_007_historical_context($context,$error);if($c===false)return false;$payload=hrm_pay_core_005_canonical_json($c);$gaps=json_encode($c['gap_codes'],JSON_UNESCAPED_SLASHES);$recompute=$c['recompute_snapshot_material']===null?null:$c['recompute_snapshot_material']['snapshot_sha256'];
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_contexts (affected_result_id,original_result_id,original_result_sha256,'
      .'original_snapshot_sha256,approved_inputs_sha256,element_versions_sha256,eligibility_sha256,'
      .'rule_artifacts_sha256,jurisdiction_resolution_sha256,source_events_sha256,configuration_sha256,'
      .'recompute_snapshot_sha256,context_payload_json,provenance_state,gap_codes_json,context_sha256,'
      .'recorded_by) VALUES ('
      .$affected_result_id.','.$c['original_result_id'].','.db_escape($c['original_result_sha256']).','.db_escape($c['original_snapshot_sha256'])
      .','.db_escape($c['approved_inputs_sha256']).','.db_escape($c['element_versions_sha256']).','.db_escape($c['eligibility_sha256'])
      .','.db_escape($c['rule_artifacts_sha256']).','.db_escape($c['jurisdiction_resolution_sha256']).','.db_escape($c['source_events_sha256'])
      .','.db_escape($c['configuration_sha256']).','.hrm_pay_core_007_sql_token($recompute).','.hrm_pay_core_004_json_sql_literal($payload)
      .','.db_escape($c['provenance_state']).','.hrm_pay_core_004_json_sql_literal($gaps).','.db_escape($c['context_sha256'])
      .','.$actor.')';
    if(!db_query($sql)){
      $same=hrm_pay_core_007_one('SELECT context_id FROM '.TB_PREF.'hrm_pay_retro_contexts WHERE context_sha256='.db_escape($c['context_sha256'])
        .' LIMIT 2');
      if($same)return (int)$same['context_id'];
      $error='historical_context_insert_failed';
      return false;
    }
    return (int)db_insert_id();
}
function hrm_pay_core_007_context_from_row(array $r,&$error=null){$x=json_decode((string)$r['context_payload_json'],true);if(!is_array($x)){$error='context_payload_invalid';return false;}$c=hrm_pay_core_007_historical_context($x,$error);if($c===false||!hash_equals((string)$r['context_sha256'],$c['context_sha256'])){$error=$c===false?$error:'context_hash_drift';return false;}return $c;}

/** Recalculate from the bound historical snapshot and append deterministic deltas. */
function hrm_pay_core_007_compute_and_record_deltas($context_id,array $historical_plan,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $context_id=(int)$context_id;
    if($actor<=0||!hrm_pay_core_007_access('SA_HRM_EXECUTE_PAY_CORE_RETRO')||!hrm_pay_core_007_access('SA_HRM_EXECUTE_PAY_CORE_CALC')||$context_id<=0){
      $error='access_denied';
      return false;
    }
    $r=hrm_pay_core_007_one('SELECT * FROM '.TB_PREF.'hrm_pay_retro_contexts WHERE context_id='.$context_id.' LIMIT 2');
    if(!$r){
      $error='context_missing';
      return false;
    }
    $c=hrm_pay_core_007_context_from_row($r,$error);
    if($c===false)return false;
    $bundle=hrm_pay_core_007_recalculate($c,$historical_plan,$error);
    if($bundle===false)return false;
    $q=db_query('SELECT line_no,element_version_id,line_kind,currency,amount,quantity,rate,source_sha256 FROM '.TB_PREF.'hrm_pay_core_004_result_lines WHERE result_id='
      .(int)$c['original_result_id'].' ORDER BY line_no');
    if(!$q){
      $error='original_lines_read_failed';
      return false;
    }
    $old=array();
    while($x=db_fetch_assoc($q))$old[]=$x;
    $d=hrm_pay_core_007_compute_deltas($old,$bundle['lines'],$error);
    if($d===false)return false;
    $manage=hrm_pay_core_007_manage_transaction();
    if($manage)begin_transaction();
    foreach($d['rows'] as $x){
      $existing=hrm_pay_core_007_one('SELECT delta_sha256 FROM '.TB_PREF.'hrm_pay_retro_deltas WHERE context_id='.$context_id
        .' AND delta_key='.db_escape($x['delta_key']).' LIMIT 2 FOR UPDATE');
      if($existing){
        if(!hash_equals((string)$existing['delta_sha256'],$x['delta_sha256'])){
          if($manage)cancel_transaction();
          $error='delta_conflict';
          return false;
        }
        continue;
      }
      $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_deltas (affected_result_id,context_id,delta_key,element_version_id,line_kind,currency,original_amount,recomputed_amount,delta_amount,delta_sha256,computed_by) VALUES ('
        .(int)$c['affected_result_id'].','.$context_id.','.db_escape($x['delta_key']).','.(int)$x['element_version_id'].','
        .db_escape($x['line_kind']).','.db_escape($x['currency']).','.db_escape($x['original_amount']).','.db_escape($x['recomputed_amount'])
        .','.db_escape($x['delta_amount']).','.db_escape($x['delta_sha256']).','.$actor.')';
      if(!db_query($sql)){
        if($manage)cancel_transaction();
        $error='delta_insert_failed';
        return false;
      }
    }
    if($manage)commit_transaction();
    return array('bundle'=>$bundle,'deltas'=>$d);
}

function hrm_pay_core_007_open_arrears($affected_result_id,array $input,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    if($actor<=0||!hrm_pay_core_007_access('SA_HRM_EXECUTE_PAY_CORE_RETRO')){
      $error='access_denied';
      return false;
    }
    $a=hrm_pay_core_007_one('SELECT a.affected_result_id,e.legal_entity_id,e.payroll_relationship_id,e.worker_id,e.person_id,e.assignment_id FROM '
      .TB_PREF.'hrm_pay_retro_affected_results a INNER JOIN '.TB_PREF.'hrm_pay_retro_events e ON e.retro_event_id=a.retro_event_id WHERE a.affected_result_id='
      .(int)$affected_result_id.' LIMIT 2');
    if(!$a){
      $error='affected_result_missing';
      return false;
    }
    if(hrm_pay_core_007_assert_object_scope(hrm_pay_core_007_event_scope_from_row($a),$error)===false)return false;
    $input['legal_entity_id']=$a['legal_entity_id'];
    $input['payroll_relationship_id']=$a['payroll_relationship_id'];
    $o=hrm_pay_core_007_arrears_obligation($input,$error);
    if($o===false)return false;
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_arrears (affected_result_id,legal_entity_id,payroll_relationship_id,currency,direction,originating_delta_set_sha256,policy_evidence_sha256,initial_amount,arrears_sha256,opened_by) VALUES ('
      .(int)$affected_result_id.','.$o['legal_entity_id'].','.$o['payroll_relationship_id'].','.db_escape($o['currency'])
      .','.db_escape($o['direction']).','.db_escape($o['originating_delta_set_sha256']).','.db_escape($o['policy_evidence_sha256'])
      .','.db_escape($o['initial_amount']).','.db_escape($o['arrears_sha256']).','.$actor.')';
    if(!db_query($sql)){
      $same=hrm_pay_core_007_one('SELECT arrears_id FROM '.TB_PREF.'hrm_pay_retro_arrears WHERE arrears_sha256='.db_escape($o['arrears_sha256'])
        .' LIMIT 2');
      if($same)return (int)$same['arrears_id'];
      $error='arrears_insert_failed';
      return false;
    }
    return (int)db_insert_id();
}

function hrm_pay_core_007_append_arrears_movement($arrears_id,$kind,$amount,$source_sha256,$policy_evidence_sha256,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $arrears_id=(int)$arrears_id;
    if($actor<=0||!hrm_pay_core_007_access('SA_HRM_EXECUTE_PAY_CORE_RETRO')||$arrears_id<=0){
      $error='access_denied';
      return false;
    }
    $manage=hrm_pay_core_007_manage_transaction();
    if($manage)begin_transaction();
    $a=hrm_pay_core_007_one('SELECT * FROM '.TB_PREF.'hrm_pay_retro_arrears WHERE arrears_id='.$arrears_id.' LIMIT 2 FOR UPDATE');
    if(!$a){
      if($manage)cancel_transaction();
      $error='arrears_missing';
      return false;
    }
    $last=hrm_pay_core_007_one('SELECT remaining_amount FROM '.TB_PREF.'hrm_pay_retro_arrears_movements WHERE arrears_id='
      .$arrears_id.' ORDER BY arrears_movement_id DESC LIMIT 1 FOR UPDATE');
    $prior=$last?$last['remaining_amount']:$a['initial_amount'];
    $m=hrm_pay_core_007_arrears_movement($a,$kind,$amount,$prior,$source_sha256,$policy_evidence_sha256,$error);
    if($m===false){
      if($manage)cancel_transaction();
      return false;
    }
    $same=hrm_pay_core_007_one('SELECT arrears_movement_id FROM '.TB_PREF.'hrm_pay_retro_arrears_movements WHERE movement_sha256='
      .db_escape($m['movement_sha256']).' LIMIT 2 FOR UPDATE');
    if($same){
      $id=(int)$same['arrears_movement_id'];
      if($manage)commit_transaction();
      return $id;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_arrears_movements (arrears_id,movement_kind,amount,remaining_amount,source_sha256,policy_evidence_sha256,movement_sha256,executed_by) VALUES ('
      .$arrears_id.','.db_escape($m['movement_kind']).','.db_escape($m['amount']).','.db_escape($m['remaining_amount']).','
      .db_escape($m['source_sha256']).','.db_escape($m['policy_evidence_sha256']).','.db_escape($m['movement_sha256']).','
      .$actor.')';
    if(!db_query($sql)){
      if($manage)cancel_transaction();
      $error='arrears_movement_insert_failed';
      return false;
    }
    $id=(int)db_insert_id();
    if($manage)commit_transaction();
    return $id;
}

function hrm_pay_core_007_propose_plan(array $input,&$error=null)
{
    $error=null;
    $maker=current_user_id_or_zero();
    if($maker<=0||!hrm_pay_core_007_access('SA_HRM_MANAGE_PAY_CORE_RETRO')){
      $error='access_denied';
      return false;
    }
    $p=hrm_pay_core_007_plan($input,$error);
    if($p===false)return false;
    if(!(defined('ST_HRM_PAYROLL_RETRO_PLAN')&&function_exists('approval_workflow_needs_checker')
      &&approval_workflow_needs_checker(ST_HRM_PAYROLL_RETRO_PLAN))){
      $error='retro_plan_workflow_missing';
      return false;
    }
    $manage=hrm_pay_core_007_manage_transaction();
    if($manage)begin_transaction();
    $ctx=hrm_pay_core_007_one('SELECT provenance_state FROM '.TB_PREF.'hrm_pay_retro_contexts WHERE context_id='.$p['context_id']
      .' AND affected_result_id='.$p['affected_result_id'].' LIMIT 2');
    if(!$ctx||$ctx['provenance_state']!=='complete'){
      if($manage)cancel_transaction();
      $error='complete_historical_context_required';
      return false;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_plans (affected_result_id,context_id,plan_type,idempotency_key,reason_code,reason_evidence_sha256,historical_plan_sha256,delta_set_sha256,bring_forward_date,target_calendar_period_id,predecessor_result_sha256,plan_sha256,maker_id) VALUES ('
      .$p['affected_result_id'].','.$p['context_id'].','.db_escape($p['plan_type']).','.db_escape($p['idempotency_key']).','
      .db_escape($p['reason_code']).','.db_escape($p['reason_evidence_sha256']).','.db_escape($p['historical_plan_sha256'])
      .','.db_escape($p['delta_set_sha256']).','.hrm_pay_core_007_sql_token($p['bring_forward_date']).','.hrm_pay_core_007_sql_id($p['target_calendar_period_id'])
      .','.hrm_pay_core_007_sql_token($p['predecessor_result_sha256']).','.db_escape($p['plan_sha256']).','.$maker.')';
    $q=db_query('SELECT retro_plan_id,plan_sha256 FROM '.TB_PREF.'hrm_pay_retro_plans WHERE affected_result_id='
      .$p['affected_result_id'].' AND idempotency_key='.db_escape($p['idempotency_key']).' LIMIT 2 FOR UPDATE');
    $same=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if($same&&!hash_equals((string)$same['plan_sha256'],$p['plan_sha256'])){
      if($manage)cancel_transaction();
      $error='plan_idempotency_conflict';
      return false;
    }
    if($same)$id=(int)$same['retro_plan_id'];
    elseif($q&&db_query($sql))$id=(int)db_insert_id();
    else{
      if($manage)cancel_transaction();
      $error='plan_insert_failed';
      return false;
    }
    if(payroll_retro_plan_submit($id,$p['plan_sha256'],$error)===false){
      if($manage)cancel_transaction();
      return false;
    }
    if($manage)commit_transaction();
    return $id;
}
function hrm_pay_core_007_plan_from_row(array $r){
	return array('affected_result_id'=>(int)$r['affected_result_id'],'context_id'=>(int)$r['context_id'],'plan_type'=>$r['plan_type'],
		'idempotency_key'=>$r['idempotency_key'],'reason_code'=>$r['reason_code'],'reason_evidence_sha256'=>$r['reason_evidence_sha256'],
		'historical_plan_sha256'=>$r['historical_plan_sha256'],'delta_set_sha256'=>$r['delta_set_sha256'],'bring_forward_date'=>$r['bring_forward_date'],
		'target_calendar_period_id'=>$r['target_calendar_period_id']===null?null:(int)$r['target_calendar_period_id'],'predecessor_result_sha256'=>$r['predecessor_result_sha256'],
		'plan_sha256'=>$r['plan_sha256']);
}
/**
 * Evidence digest that binds a retro plan approval to the shared approval draft that decided it.
 *
 * @param int $draft_id Shared approval draft id
 * @param string $plan_sha256 Digest of the approved retro plan
 * @return string SHA-256 hex digest
 */
function payroll_retro_plan_approval_evidence($draft_id,$plan_sha256)
{
    return hrm_pay_core_007_hash(array('trans_type'=>(int)ST_HRM_PAYROLL_RETRO_PLAN,'approval_draft_id'=>(int)$draft_id,
      'plan_sha256'=>(string)$plan_sha256));
}
/**
 * Submit one retro plan to the shared approval workflow, once. A plan approved before the shared workflow took over
 * keeps that approval; an open (pending, delegated or approved) draft is returned as it is; after a rejected or
 * cancelled draft the plan can be submitted again. Runs inside the caller's transaction.
 *
 * @param int $retro_plan_id Retro plan id
 * @param string $plan_sha256 Digest of that plan
 * @param string|null $error Failure token
 * @return array|false approval_draft_id and status (pending, approved or decided), or false
 */
function payroll_retro_plan_submit($retro_plan_id,$plan_sha256,&$error=null)
{
    $error=null;
    $q=db_query('SELECT approval_id FROM '.TB_PREF.'hrm_pay_retro_approvals WHERE retro_plan_id='.(int)$retro_plan_id.' LIMIT 1 FOR UPDATE');
    if(!$q){
      $error='retro_plan_approval_state_invalid';
      return false;
    }
    if(db_num_rows($q)===1)
      return array('approval_draft_id'=>0,'status'=>'decided');
    $q=db_query('SELECT id,status,draft_data FROM '.TB_PREF.'approval_drafts WHERE trans_type='.(int)ST_HRM_PAYROLL_RETRO_PLAN
      .' AND status IN ('.APPROVAL_STATUS_PENDING.','.APPROVAL_STATUS_APPROVED.','.APPROVAL_STATUS_DELEGATED.') ORDER BY id FOR UPDATE');
    if(!$q){
      $error='retro_plan_draft_state_invalid';
      return false;
    }
    while($draft=db_fetch_assoc($q)){
      // Draft data is stored HTML-encoded by db_escape(); decode it as the approval engine does.
      $data=json_decode(html_entity_decode((string)$draft['draft_data'],ENT_QUOTES,'UTF-8'),true);
      if(is_array($data)&&isset($data['retro_plan_id'])&&(int)$data['retro_plan_id']===(int)$retro_plan_id)
        return array('approval_draft_id'=>(int)$draft['id'],
          'status'=>(int)$draft['status']===APPROVAL_STATUS_APPROVED?'approved':'pending');
    }
    $data=array('retro_plan_id'=>(int)$retro_plan_id,'plan_sha256'=>(string)$plan_sha256);
    $result=get_approval_workflow_service()->submit(ST_HRM_PAYROLL_RETRO_PLAN,$data,0,
      array('summary'=>sprintf(_('Payroll retro correction plan %d'),(int)$retro_plan_id)));
    if(!is_array($result)||empty($result['draft_id'])||$result['status']!=='pending'){
      $error='retro_plan_submission_failed';
      return false;
    }
    return array('approval_draft_id'=>(int)$result['draft_id'],'status'=>'pending');
}
/**
 * Record the approval of a payroll retro plan decided in the shared workflow. Called only by the registered executor
 * execute_approved_payroll_retro_plan() on final approval: it records the immutable approval of the plan, with the
 * final approver as checker; the plan maker can never approve it, and the approver needs the retro review area.
 * Materializing and executing the plan stay separate steps. Runs inside the approval transaction.
 *
 * @param array $draft_data Draft payload: retro_plan_id and plan_sha256
 * @param int $draft_id Shared approval draft id
 * @return int|false Retro approval id, or false to refuse the approval
 */
function payroll_retro_plan_record_approval($draft_data,$draft_id)
{
    $checker=current_user_id_or_zero();
    if($checker<=0||!hrm_pay_core_007_access('SA_HRM_REVIEW_PAY_CORE_RETRO')||!is_array($draft_data)||empty($draft_data['retro_plan_id'])
      ||!isset($draft_data['plan_sha256']))
      return false;
    $retro_plan_id=(int)$draft_data['retro_plan_id'];
    $p=hrm_pay_core_007_one('SELECT * FROM '.TB_PREF.'hrm_pay_retro_plans WHERE retro_plan_id='.$retro_plan_id.' LIMIT 2 FOR UPDATE');
    if(!$p||!hash_equals((string)$p['plan_sha256'],(string)$draft_data['plan_sha256']))
      return false;
    $error=null;
    $a=hrm_pay_core_007_approval(hrm_pay_core_007_plan_from_row($p),(int)$p['maker_id'],$checker,
      payroll_retro_plan_approval_evidence($draft_id,$p['plan_sha256']),$error);
    if($a===false)return false;
    $q=db_query('SELECT approval_id,approval_sha256 FROM '.TB_PREF.'hrm_pay_retro_approvals WHERE retro_plan_id='.$retro_plan_id
      .' LIMIT 2 FOR UPDATE');
    if(!$q||db_num_rows($q)>1)return false;
    if(db_num_rows($q)===1){
      $same=db_fetch_assoc($q);
      return hash_equals((string)$same['approval_sha256'],$a['approval_sha256'])?(int)$same['approval_id']:false;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_approvals (retro_plan_id,plan_sha256,approval_evidence_sha256,approval_sha256,checker_id) VALUES ('
      .$retro_plan_id.','.db_escape($a['plan_sha256']).','.db_escape($a['approval_evidence_sha256']).','.db_escape($a['approval_sha256'])
      .','.$checker.')';
    return db_query($sql)?(int)db_insert_id():false;
}

/** Executor materializes the exact approved deterministic plan; originals remain immutable. */
function hrm_pay_core_007_materialize_successor($retro_plan_id,array $historical_plan,&$error=null)
{
    $error=null;$executor=current_user_id_or_zero();$retro_plan_id=(int)$retro_plan_id;if($executor<=0||!hrm_pay_core_007_access('SA_HRM_EXECUTE_PAY_CORE_RETRO')||!hrm_pay_core_007_access('SA_HRM_EXECUTE_PAY_CORE_CALC')||!hrm_pay_core_007_access('SA_HRM_SEAL_PAY_CORE_RESULT')||!hrm_pay_core_007_access('SA_HRM_WRITE_PAY_CORE_RESULT')){$error='access_denied';return false;}
    $p=hrm_pay_core_007_one('SELECT p.*,a.approval_id,a.approval_sha256,a.approval_evidence_sha256,a.checker_id,c.context_payload_json FROM '
      .TB_PREF.'hrm_pay_retro_plans p INNER JOIN '.TB_PREF.'hrm_pay_retro_approvals a ON a.retro_plan_id=p.retro_plan_id INNER JOIN '
      .TB_PREF.'hrm_pay_retro_contexts c ON c.context_id=p.context_id WHERE p.retro_plan_id='.$retro_plan_id.' LIMIT 2');
    if(!$p){
      $error='approved_plan_missing';
      return false;
    }
    if($executor===(int)$p['maker_id']||$executor===(int)$p['checker_id']){
      $error='maker_checker_executor_separation_required';
      return false;
    }
    $v=hrm_pay_core_005_validate_plan($historical_plan,$error);
    if($v===false||!hash_equals((string)$p['historical_plan_sha256'],$v['plan_sha256'])){
      $error=$v===false?$error:'historical_plan_hash_mismatch';
      return false;
    }
    $ctx=json_decode($p['context_payload_json'],true);
    if(!is_array($ctx)){
      $error='context_payload_invalid';
      return false;
    }
    $bundle=hrm_pay_core_007_recalculate($ctx,$historical_plan,$error);
    if($bundle===false)return false;
    $manage=hrm_pay_core_007_manage_transaction();if($manage)begin_transaction();
    $material=$historical_plan['snapshot_material'];
    $snapshot_id=hrm_pay_core_004_seal_snapshot($material['descriptor'],$material['identity_sets'],$error);
    if($snapshot_id===false){
      if($manage)cancel_transaction();
      return false;
    }
    $totals=$bundle['result'];
    $result_id=hrm_pay_core_004_append_result($snapshot_id,$totals,$bundle['lines'],$bundle['traces'],$error);
    if($result_id===false){
      if($manage)cancel_transaction();
      return false;
    }
    $row=hrm_pay_core_007_one('SELECT result_sha256 FROM '.TB_PREF.'hrm_pay_core_004_results WHERE result_id='.(int)$result_id
      .' LIMIT 2');
    if(!$row||!hash_equals((string)$row['result_sha256'],$bundle['result']['result_sha256'])){
      if($manage)cancel_transaction();
      $error='successor_result_hash_mismatch';
      return false;
    }
    if($manage)commit_transaction();
    return array('snapshot_id'=>(int)$snapshot_id,'result_id'=>(int)$result_id,'result_sha256'=>$row['result_sha256'],'bundle'=>$bundle);
}

/** The independent checker binds CORE-004 correction/reversal lineage after materialization. */
function hrm_pay_core_007_finalize_lineage($retro_plan_id,$successor_result_id,&$error=null)
{
    $error=null;
    $checker=current_user_id_or_zero();
    if($checker<=0||!hrm_pay_core_007_access('SA_HRM_REVIEW_PAY_CORE_RETRO')||!hrm_pay_core_007_access('SA_HRM_REVIEW_PAY_CORE')){
      $error='access_denied';
      return false;
    }
    $p=hrm_pay_core_007_one('SELECT p.*,a.approval_evidence_sha256,a.checker_id,x.original_result_id FROM '.TB_PREF.'hrm_pay_retro_plans p INNER JOIN '
      .TB_PREF.'hrm_pay_retro_approvals a ON a.retro_plan_id=p.retro_plan_id INNER JOIN '.TB_PREF.'hrm_pay_retro_affected_results x ON x.affected_result_id=p.affected_result_id WHERE p.retro_plan_id='
      .(int)$retro_plan_id.' LIMIT 2');
    if(!$p||$checker!==(int)$p['checker_id']){
      $error='approved_checker_required';
      return false;
    }
    $kind=$p['plan_type']==='reversal'?'reversal':'correction';
    return hrm_pay_core_004_record_lineage((int)$p['original_result_id'],(int)$successor_result_id,$kind,$p['reason_code'],
      $p['approval_evidence_sha256'],$error);
}

/** Final execution receipt requires the same independent lineage plus the original calc executor. */
function hrm_pay_core_007_record_execution($retro_plan_id,$successor_result_id,$balance_movement_set_sha256=null,&$error=null)
{
    $error=null;
    $executor=current_user_id_or_zero();
    if($executor<=0||!hrm_pay_core_007_access('SA_HRM_EXECUTE_PAY_CORE_RETRO')){
      $error='access_denied';
      return false;
    }
    $p=hrm_pay_core_007_one('SELECT p.*,a.approval_id,a.approval_sha256,a.checker_id,x.original_result_id,r.snapshot_id successor_snapshot_id,r.result_sha256 successor_result_sha256,r.executor_id,l.lineage_id FROM '
      .TB_PREF.'hrm_pay_retro_plans p INNER JOIN '.TB_PREF.'hrm_pay_retro_approvals a ON a.retro_plan_id=p.retro_plan_id INNER JOIN '
      .TB_PREF.'hrm_pay_retro_affected_results x ON x.affected_result_id=p.affected_result_id INNER JOIN '.TB_PREF.'hrm_pay_core_004_results r ON r.result_id='
      .(int)$successor_result_id.' INNER JOIN '.TB_PREF.'hrm_pay_core_004_correction_lineage l ON l.predecessor_result_id=x.original_result_id AND l.successor_result_id=r.result_id WHERE p.retro_plan_id='
      .(int)$retro_plan_id.' LIMIT 2');
    if(!$p){
      $error='lineage_bound_successor_required';
      return false;
    }
    if($executor!==(int)$p['executor_id']||$executor===(int)$p['maker_id']||$executor===(int)$p['checker_id']){
      $error='execution_actor_mismatch';
      return false;
    }
    $plan=hrm_pay_core_007_plan_from_row($p);
    $approval=array('plan_sha256'=>$p['plan_sha256'],'approval_sha256'=>$p['approval_sha256'],'maker_id'=>(int)$p['maker_id'],
      'checker_id'=>(int)$p['checker_id']);
    $d=hrm_pay_core_007_execution_descriptor($plan,$approval,$executor,$p['original_result_id'],$successor_result_id,$p['successor_result_sha256'],
      $balance_movement_set_sha256,$error);
    if($d===false)return false;
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_executions (retro_plan_id,approval_id,original_result_id,successor_snapshot_id,successor_result_id,execution_kind,successor_result_sha256,delta_set_sha256,balance_movement_set_sha256,core004_lineage_id,execution_sha256,executor_id) VALUES ('
      .(int)$retro_plan_id.','.(int)$p['approval_id'].','.(int)$p['original_result_id'].','.(int)$p['successor_snapshot_id']
      .','.(int)$successor_result_id.','.db_escape($d['execution_kind']).','.db_escape($d['successor_result_sha256']).','
      .db_escape($d['delta_set_sha256']).','.hrm_pay_core_007_sql_token($d['balance_movement_set_sha256']).','.(int)$p['lineage_id']
      .','.db_escape($d['execution_sha256']).','.$executor.')';
    if(!db_query($sql)){
      $same=hrm_pay_core_007_one('SELECT execution_id,execution_sha256 FROM '.TB_PREF.'hrm_pay_retro_executions WHERE retro_plan_id='
        .(int)$retro_plan_id.' LIMIT 2');
      if($same&&hash_equals((string)$same['execution_sha256'],$d['execution_sha256']))return (int)$same['execution_id'];
      $error='execution_conflict';
      return false;
    }
    return (int)db_insert_id();
}

function hrm_pay_core_007_record_downstream_obligations($execution_id,array $states,$evidence_sha256,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $execution_id=(int)$execution_id;
    if($actor<=0||!hrm_pay_core_007_access('SA_HRM_EXECUTE_PAY_CORE_RETRO')||!is_sha256_hex($evidence_sha256)){
      $error='access_or_evidence_invalid';
      return false;
    }
    $x=hrm_pay_core_007_one('SELECT execution_sha256 FROM '.TB_PREF.'hrm_pay_retro_executions WHERE execution_id='.$execution_id
      .' LIMIT 2');
    if(!$x){
      $error='execution_missing';
      return false;
    }
    $rows=hrm_pay_core_007_downstream_obligations($x['execution_sha256'],$states,$error);
    if($rows===false)return false;
    $manage=hrm_pay_core_007_manage_transaction();
    if($manage)begin_transaction();
    $ids=array();
    foreach($rows as $r){
      $sha=hrm_pay_core_007_hash(array('obligation'=>$r,'evidence_sha256'=>$evidence_sha256));
      $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_downstream_obligations (execution_id,domain,obligation_kind,original_evidence_sha256,predecessor_obligation_id,obligation_state,evidence_sha256,obligation_sha256,recorded_by) VALUES ('
        .$execution_id.','.db_escape($r['domain']).','.db_escape($r['obligation_kind']).','.db_escape($r['original_evidence_sha256'])
        .',NULL,\'open\','.db_escape($evidence_sha256).','.db_escape($sha).','.$actor.')';
      if(!db_query($sql)){
        $same=hrm_pay_core_007_one('SELECT obligation_id FROM '.TB_PREF.'hrm_pay_retro_downstream_obligations WHERE obligation_sha256='
          .db_escape($sha).' LIMIT 2');
        if(!$same){
          if($manage)cancel_transaction();
          $error='downstream_obligation_insert_failed';
          return false;
        }
        $ids[]=(int)$same['obligation_id'];
      }else $ids[]=(int)db_insert_id();
    }
    if($manage)commit_transaction();
    return $ids;
}

function hrm_pay_core_007_record_reconciliation($execution_id,$source_sha256,$expected,$actual,$evidence_sha256,&$error=null)
{
    $error=null;
    $reviewer=current_user_id_or_zero();
    if($reviewer<=0||!hrm_pay_core_007_access('SA_HRM_REVIEW_PAY_CORE_RETRO')){
      $error='access_denied';
      return false;
    }
    $x=hrm_pay_core_007_one('SELECT execution_sha256,executor_id FROM '.TB_PREF.'hrm_pay_retro_executions WHERE execution_id='
      .(int)$execution_id.' LIMIT 2');
    if(!$x){
      $error='execution_missing';
      return false;
    }
    if($reviewer===(int)$x['executor_id']){
      $error='independent_reviewer_required';
      return false;
    }
    $r=hrm_pay_core_007_reconciliation($x['execution_sha256'],$source_sha256,$expected,$actual,$evidence_sha256,$error);
    if($r===false)return false;
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_reconciliations (execution_id,source_sha256,expected_delta_amount,actual_delta_amount,difference_amount,reconciliation_state,evidence_sha256,reconciliation_sha256,reviewed_by) VALUES ('
      .(int)$execution_id.','.db_escape($r['source_sha256']).','.db_escape($r['expected_delta_amount']).','.db_escape($r['actual_delta_amount'])
      .','.db_escape($r['difference_amount']).','.db_escape($r['reconciliation_state']).','.db_escape($r['evidence_sha256'])
      .','.db_escape($r['reconciliation_sha256']).','.$reviewer.')';
    if(!db_query($sql)){
      $same=hrm_pay_core_007_one('SELECT reconciliation_id FROM '.TB_PREF.'hrm_pay_retro_reconciliations WHERE reconciliation_sha256='
        .db_escape($r['reconciliation_sha256']).' LIMIT 2');
      if($same)return (int)$same['reconciliation_id'];
      $error='reconciliation_insert_failed';
      return false;
    }
    return (int)db_insert_id();
}
function hrm_pay_core_007_record_recovery($reconciliation_id,$action_token,$source_sha256,$evidence_sha256,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    if($actor<=0||!hrm_pay_core_007_access('SA_HRM_EXECUTE_PAY_CORE_RETRO')){
      $error='access_denied';
      return false;
    }
    $r=hrm_pay_core_007_one('SELECT reconciliation_sha256 FROM '.TB_PREF.'hrm_pay_retro_reconciliations WHERE reconciliation_id='
      .(int)$reconciliation_id.' LIMIT 2');
    if(!$r){
      $error='reconciliation_missing';
      return false;
    }
    $x=hrm_pay_core_007_recovery($r['reconciliation_sha256'],$action_token,$source_sha256,$evidence_sha256,$error);
    if($x===false)return false;
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_retro_recovery_evidence (reconciliation_id,action_token,source_sha256,evidence_sha256,recovery_sha256,executed_by) VALUES ('
      .(int)$reconciliation_id.','.db_escape($x['action_token']).','.db_escape($x['source_sha256']).','.db_escape($x['evidence_sha256'])
      .','.db_escape($x['recovery_sha256']).','.$actor.')';
    if(!db_query($sql)){
      $same=hrm_pay_core_007_one('SELECT recovery_evidence_id FROM '.TB_PREF.'hrm_pay_retro_recovery_evidence WHERE recovery_sha256='
        .db_escape($x['recovery_sha256']).' LIMIT 2');
      if($same)return (int)$same['recovery_evidence_id'];
      $error='recovery_insert_failed';
      return false;
    }
    return (int)db_insert_id();
}
?>
