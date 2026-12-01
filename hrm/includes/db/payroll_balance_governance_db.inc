<?php
/**
 * Governed append-only PAY-CORE-006 balance writers/readers.
 * Deliberately not loaded by payroll_engine.inc: no production calculation,
 * GL, payment, bank-file or statutory authority is acquired here.
 */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once(dirname(dirname(__FILE__)).'/payroll/payroll_balance_contract.inc');
include_once(dirname(__FILE__).'/payroll_balance_schema_db.inc');

function hrm_pay_core_006_access($p){return function_exists('user_check_access')&&user_check_access($p);}
function hrm_pay_core_006_manage_transaction(){return empty($GLOBALS['transaction_level']);}
function hrm_pay_core_006_one($sql){$r=db_query($sql);if(!$r)return false;$x=db_fetch_assoc($r);if(!$x)return false;if(db_fetch_assoc($r))return false;return $x;}
function hrm_pay_core_006_sql_nullable_id($v){return $v===null?'NULL':(string)(int)$v;}
function hrm_pay_core_006_sql_nullable_token($v){return $v===null?'NULL':db_escape($v);}
function hrm_pay_core_006_sql_null_match($column,$value){return $value===null?$column.' IS NULL':$column.'='.(int)$value;}
function hrm_pay_core_006_sql_null_token_match($column,$value){return $value===null?$column.' IS NULL':$column.'='.db_escape($value);}

function hrm_pay_core_006_assert_object_scope(array $scope,&$error=null)
{
    $error=null;$s=hrm_pay_core_006_scope($scope,$error);if($s===false)return false;
    $rel=hrm_pay_core_006_one('SELECT worker_id,legal_entity_id FROM '.TB_PREF.'hrm_payroll_relationships WHERE payroll_relationship_id='.(int)$s['payroll_relationship_id'].' LIMIT 2');
    if(!$rel){$error='payroll_relationship_missing';return false;}
    if((int)$rel['legal_entity_id']!==(int)$s['legal_entity_id']){$error='legal_entity_scope_mismatch';return false;}
    if($s['worker_id']!==null&&(int)$rel['worker_id']!==(int)$s['worker_id']){$error='worker_scope_mismatch';return false;}
    $worker_id=$s['worker_id']!==null?$s['worker_id']:(int)$rel['worker_id'];
    if($s['person_id']!==null){$w=hrm_pay_core_006_one('SELECT person_id FROM '.TB_PREF.'hrm_workers WHERE worker_id='.(int)$worker_id.' LIMIT 2');if(!$w||(int)$w['person_id']!==(int)$s['person_id']){$error='person_scope_mismatch';return false;}}
    if($s['assignment_id']!==null){$m=hrm_pay_core_006_one('SELECT relationship_member_id FROM '.TB_PREF.'hrm_payroll_relationship_members WHERE payroll_relationship_id='.(int)$s['payroll_relationship_id'].' AND assignment_id='.(int)$s['assignment_id'].' LIMIT 2');if(!$m){$error='assignment_scope_mismatch';return false;}}
    return $s;
}

function hrm_pay_core_006_definition_from_row(array $row,&$error=null)
{
    $input=array('balance_code'=>$row['balance_code'],'version_no'=>$row['version_no'],'unit_code'=>$row['unit_code'],'currency_code'=>$row['currency_code'],
      'dimensions'=>$row['dimension_mask']===''?array():explode(',',$row['dimension_mask']),'accumulators'=>$row['accumulator_mask']===''?array():explode(',',
      $row['accumulator_mask']),'reset_policy'=>$row['reset_policy'],'reset_month'=>$row['reset_month'],'reset_day'=>$row['reset_day'],
      'expiry_policy'=>$row['expiry_policy'],'expiry_date'=>$row['expiry_date'],'expiry_days'=>$row['expiry_days'],'carry_forward_allowed'=>!empty($row['carry_forward_allowed']),
      'effective_from'=>$row['effective_from'],'effective_to'=>$row['effective_to']);
    $d=hrm_pay_core_006_definition($input,$error);if($d===false)return false;if(!hash_equals((string)$row['definition_sha256'],$d['definition_sha256'])){$error='definition_hash_drift';return false;}return $d;
}

function hrm_pay_core_006_create_definition(array $input,&$error=null)
{
    $error=null;if(!hrm_pay_core_006_access('SA_HRM_MANAGE_PAY_CORE_BALANCE')){$error='access_denied';return false;}$d=hrm_pay_core_006_definition($input,$error);if($d===false)return false;$actor=current_user_id_or_zero();if($actor<=0){$error='actor_invalid';return false;}
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_balance_definitions (balance_code,version_no,unit_code,currency_code,dimension_mask,accumulator_mask,reset_policy,reset_month,reset_day,expiry_policy,expiry_date,expiry_days,carry_forward_allowed,effective_from,effective_to,definition_sha256,status,created_by) VALUES ('
      .db_escape($d['balance_code']).','.(int)$d['version_no'].','.db_escape($d['unit_code']).','.hrm_pay_core_006_sql_nullable_token($d['currency_code'])
      .','.db_escape(implode(',',$d['dimensions'])).','.db_escape(implode(',',$d['accumulators'])).','.db_escape($d['reset_policy'])
      .','.hrm_pay_core_006_sql_nullable_id($d['reset_month']).','.hrm_pay_core_006_sql_nullable_id($d['reset_day']).','.db_escape($d['expiry_policy'])
      .','.hrm_pay_core_006_sql_nullable_token($d['expiry_date']).','.hrm_pay_core_006_sql_nullable_id($d['expiry_days'])
      .','.(!empty($d['carry_forward_allowed'])?1:0).','.db_escape($d['effective_from']).','.hrm_pay_core_006_sql_nullable_token($d['effective_to'])
      .','.db_escape($d['definition_sha256']).',\'active\','.$actor.')';
    if(!db_query($sql)){$same=hrm_pay_core_006_one('SELECT balance_definition_id FROM '.TB_PREF.'hrm_pay_balance_definitions WHERE definition_sha256='.db_escape($d['definition_sha256']).' LIMIT 2');if($same)return (int)$same['balance_definition_id'];$error='definition_insert_failed';return false;}return (int)db_insert_id();
}

function hrm_pay_core_006_append_movement($balance_definition_id,array $input,&$error=null)
{
    $error=null;if(!hrm_pay_core_006_access('SA_HRM_EXECUTE_PAY_CORE_BALANCE')){$error='access_denied';return false;}$m=hrm_pay_core_006_movement($input,$error);if($m===false)return false;$id=(int)$balance_definition_id;$actor=current_user_id_or_zero();if($id<=0||$actor<=0){$error='identity_invalid';return false;}
    $manage=hrm_pay_core_006_manage_transaction();if($manage)begin_transaction();
    $def=hrm_pay_core_006_one('SELECT * FROM '.TB_PREF.'hrm_pay_balance_definitions WHERE balance_definition_id='.$id.' LIMIT 2 FOR UPDATE');if(!$def){if($manage)cancel_transaction();$error='definition_missing';return false;}
    $normalized_def=hrm_pay_core_006_definition_from_row($def,$de);if($normalized_def===false||!hash_equals($normalized_def['definition_sha256'],$m['definition_sha256'])){if($manage)cancel_transaction();$error=$normalized_def===false?$de:'definition_mismatch';return false;}
    $s=hrm_pay_core_006_assert_object_scope($m['scope'],$se);if($s===false){if($manage)cancel_transaction();$error=$se;return false;}
    $existing=hrm_pay_core_006_one('SELECT movement_id,movement_sha256,source_event_sha256 FROM '.TB_PREF.'hrm_pay_balance_movements WHERE balance_definition_id='.$id.' AND payroll_relationship_id='.(int)$s['payroll_relationship_id'].' AND source_system='.db_escape($m['source_system']).' AND source_event_key='.db_escape($m['source_event_key']).' LIMIT 2 FOR UPDATE');
    if($existing){if(!hash_equals((string)$existing['movement_sha256'],$m['movement_sha256'])||!hash_equals((string)$existing['source_event_sha256'],$m['source_event_sha256'])){if($manage)cancel_transaction();$error='source_event_conflict';return false;}$same=(int)$existing['movement_id'];if($manage)commit_transaction();return $same;}
    $pred='NULL';$lineage=null;
    if($m['predecessor_movement_sha256']!==null){
      $p=hrm_pay_core_006_one('SELECT movement_id,amount,balance_definition_id,payroll_relationship_id FROM '.TB_PREF.'hrm_pay_balance_movements WHERE movement_sha256='
        .db_escape($m['predecessor_movement_sha256']).' LIMIT 2 FOR UPDATE');
      if(!$p){
        if($manage)cancel_transaction();
        $error='predecessor_missing';
        return false;
      }
      if((int)$p['balance_definition_id']!==$id||(int)$p['payroll_relationship_id']!==(int)$s['payroll_relationship_id']){
        if($manage)cancel_transaction();
        $error='predecessor_scope_mismatch';
        return false;
      }
      $pred=(int)$p['movement_id'];
      if($m['movement_kind']==='reversal'&&hrm_pay_core_006_compare($m['amount'],hrm_pay_core_006_negate((string)$p['amount']))!==0){
        if($manage)cancel_transaction();
        $error='reversal_amount_mismatch';
        return false;
      }
      $lineage=hrm_pay_core_006_hash(array($m['predecessor_movement_sha256'],$m['movement_sha256'],$m['movement_kind']));
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_balance_movements (balance_definition_id,legal_entity_id,payroll_relationship_id,person_id,'
      .'worker_id,assignment_id,calendar_period_id,jurisdiction_code,leave_type_id,loan_id,source_system,'
      .'source_type,source_event_key,source_event_sha256,movement_kind,effective_date,recognition_date,'
      .'currency_code,unit_code,amount,definition_sha256,predecessor_movement_id,lineage_sha256,'
      .'movement_sha256,created_by) VALUES ('
      .$id.','.(int)$s['legal_entity_id'].','.(int)$s['payroll_relationship_id'].','.hrm_pay_core_006_sql_nullable_id($s['person_id'])
      .','.hrm_pay_core_006_sql_nullable_id($s['worker_id']).','.hrm_pay_core_006_sql_nullable_id($s['assignment_id']).','
      .hrm_pay_core_006_sql_nullable_id($s['calendar_period_id']).','.hrm_pay_core_006_sql_nullable_token($s['jurisdiction_code'])
      .','.hrm_pay_core_006_sql_nullable_id($s['leave_type_id']).','.hrm_pay_core_006_sql_nullable_id($s['loan_id']).','.db_escape($m['source_system'])
      .','.db_escape($m['source_type']).','.db_escape($m['source_event_key']).','.db_escape($m['source_event_sha256']).','
      .db_escape($m['movement_kind']).','.db_escape($m['effective_date']).','.db_escape($m['recognition_date']).','.hrm_pay_core_006_sql_nullable_token($m['currency_code'])
      .','.db_escape($m['unit_code']).','.db_escape($m['amount']).','.db_escape($m['definition_sha256']).','.$pred.','.hrm_pay_core_006_sql_nullable_token($lineage)
      .','.db_escape($m['movement_sha256']).','.$actor.')';
    if(!db_query($sql)){if($manage)cancel_transaction();$error='movement_insert_failed';return false;}$new=(int)db_insert_id();if($manage)commit_transaction();return $new;
}

function hrm_pay_core_006_record_opening_inventory($balance_definition_id,array $input,&$error=null)
{
    $error=null;$reviewer=current_user_id_or_zero();if($reviewer<=0||!hrm_pay_core_006_access('SA_HRM_REVIEW_PAY_CORE_BALANCE')){$error='access_denied';return false;}$inventoried_by=(int)($input['inventoried_by']??0);if($inventoried_by<=0||$inventoried_by===$reviewer){$error='maker_checker_separation_required';return false;}
    $id=(int)$balance_definition_id;$scope=hrm_pay_core_006_assert_object_scope($input['scope']??array(),$se);if($id<=0||$scope===false){$error=$id<=0?'definition_identity_invalid':$se;return false;}
    $source_type=hrm_pay_core_006_token($input['legacy_source_type']??'',32);
    $source_id=hrm_pay_core_006_token($input['legacy_source_id']??'',128);
    $source_sha=$input['legacy_source_sha256']??'';
    $evidence_sha=$input['evidence_sha256']??'';
    $as=hrm_pay_core_006_date((string)($input['as_of_date']??''));
    $state=(string)($input['provenance_state']??'');
    $unit=(string)($input['unit_code']??'');
    $currency=array_key_exists('currency_code',$input)&&$input['currency_code']!==null?strtoupper((string)$input['currency_code']):null;
    if(!$source_type||!$source_id||!is_sha256_hex($source_sha)||!is_sha256_hex($evidence_sha)||!$as||!in_array($state,array('exact','aggregate_only','provenance_gap'),true)||!in_array($unit,hrm_pay_core_006_allowed_units(),true)){$error='opening_inventory_invalid';return false;}
    try{$amount=hrm_pay_core_006_decimal($input['amount']??'');}catch(Throwable $e){$error='opening_amount_invalid';return false;}
    $manage=hrm_pay_core_006_manage_transaction();
    if($manage)begin_transaction();
    $def=hrm_pay_core_006_one('SELECT * FROM '.TB_PREF.'hrm_pay_balance_definitions WHERE balance_definition_id='.$id.' LIMIT 2 FOR UPDATE');
    $d=$def?hrm_pay_core_006_definition_from_row($def,$de):false;
    if(!$d||$d['unit_code']!==$unit||$d['currency_code']!==$currency){
      if($manage)cancel_transaction();
      $error=$d===false?($de?:'definition_missing'):'opening_definition_unit_mismatch';
      return false;
    }
    $material=array('balance_definition_id'=>$id,'definition_sha256'=>$d['definition_sha256'],'scope'=>$scope,'legacy_source_type'=>$source_type,
      'legacy_source_id'=>$source_id,'legacy_source_sha256'=>$source_sha,'as_of_date'=>$as,'currency_code'=>$currency,'unit_code'=>$unit,
      'amount'=>$amount,'provenance_state'=>$state,'evidence_sha256'=>$evidence_sha,'inventoried_by'=>$inventoried_by,'reviewed_by'=>$reviewer);
    $sha=hrm_pay_core_006_hash($material);
    $existing=hrm_pay_core_006_one('SELECT opening_inventory_id,inventory_sha256 FROM '.TB_PREF.'hrm_pay_balance_opening_inventory WHERE balance_definition_id='
      .$id.' AND payroll_relationship_id='.(int)$scope['payroll_relationship_id'].' AND legacy_source_type='.db_escape($source_type)
      .' AND legacy_source_id='.db_escape($source_id).' AND legacy_source_sha256='.db_escape($source_sha).' LIMIT 2 FOR UPDATE');
    if($existing){
      if(!hash_equals((string)$existing['inventory_sha256'],$sha)){
        if($manage)cancel_transaction();
        $error='opening_source_conflict';
        return false;
      }
      $same=(int)$existing['opening_inventory_id'];
      if($manage)commit_transaction();
      return $same;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_balance_opening_inventory (balance_definition_id,legal_entity_id,payroll_relationship_id,'
      .'person_id,worker_id,assignment_id,calendar_period_id,jurisdiction_code,leave_type_id,loan_id,'
      .'legacy_source_type,legacy_source_id,legacy_source_sha256,as_of_date,currency_code,unit_code,amount,'
      .'provenance_state,evidence_sha256,inventory_sha256,inventoried_by,reviewed_by) VALUES ('
      .$id.','.(int)$scope['legal_entity_id'].','.(int)$scope['payroll_relationship_id'].','.hrm_pay_core_006_sql_nullable_id($scope['person_id'])
      .','.hrm_pay_core_006_sql_nullable_id($scope['worker_id']).','.hrm_pay_core_006_sql_nullable_id($scope['assignment_id'])
      .','.hrm_pay_core_006_sql_nullable_id($scope['calendar_period_id']).','.hrm_pay_core_006_sql_nullable_token($scope['jurisdiction_code'])
      .','.hrm_pay_core_006_sql_nullable_id($scope['leave_type_id']).','.hrm_pay_core_006_sql_nullable_id($scope['loan_id'])
      .','.db_escape($source_type).','.db_escape($source_id).','.db_escape($source_sha).','.db_escape($as).','.hrm_pay_core_006_sql_nullable_token($currency)
      .','.db_escape($unit).','.db_escape($amount).','.db_escape($state).','.db_escape($evidence_sha).','.db_escape($sha)
      .','.$inventoried_by.','.$reviewer.')';
    if(!db_query($sql)){if($manage)cancel_transaction();$error='opening_inventory_insert_failed';return false;}$new=(int)db_insert_id();if($manage)commit_transaction();return $new;
}

function hrm_pay_core_006_execute_opening_inventory($opening_inventory_id,&$error=null)
{
    $error=null;$executor=current_user_id_or_zero();if($executor<=0||!hrm_pay_core_006_access('SA_HRM_EXECUTE_PAY_CORE_BALANCE')){$error='access_denied';return false;}$oid=(int)$opening_inventory_id;if($oid<=0){$error='opening_inventory_identity_invalid';return false;}
    $manage=hrm_pay_core_006_manage_transaction();
    if($manage)begin_transaction();
    $r=hrm_pay_core_006_one('SELECT o.*,d.definition_sha256 FROM '.TB_PREF.'hrm_pay_balance_opening_inventory o INNER JOIN '
      .TB_PREF.'hrm_pay_balance_definitions d ON d.balance_definition_id=o.balance_definition_id WHERE o.opening_inventory_id='
      .$oid.' LIMIT 2 FOR UPDATE');
    if(!$r){
      if($manage)cancel_transaction();
      $error='opening_inventory_missing';
      return false;
    }
    if($executor===(int)$r['inventoried_by']||$executor===(int)$r['reviewed_by']){
      if($manage)cancel_transaction();
      $error='checker_executor_separation_required';
      return false;
    }
    $scope=array();
    foreach(array('legal_entity_id','payroll_relationship_id','person_id','worker_id','assignment_id','calendar_period_id',
      'jurisdiction_code','leave_type_id','loan_id') as $k)$scope[$k]=$r[$k];
    $movement=hrm_pay_core_006_opening_from_inventory(array('definition_sha256'=>$r['definition_sha256'],'scope'=>$scope,
      'source_type'=>$r['legacy_source_type'],'source_sha256'=>$r['legacy_source_sha256'],'inventory_sha256'=>$r['inventory_sha256'],
      'as_of_date'=>$r['as_of_date'],'currency_code'=>$r['currency_code'],'unit_code'=>$r['unit_code'],'amount'=>$r['amount'],
      'provenance_state'=>$r['provenance_state']),$me);
    if($movement===false){
      if($manage)cancel_transaction();
      $error=$me;
      return false;
    }
    $new=hrm_pay_core_006_append_movement((int)$r['balance_definition_id'],$movement,$error);if($new===false){if($manage)cancel_transaction();return false;}if($manage)commit_transaction();return $new;
}

function hrm_pay_core_006_scope_where(array $scope)
{
    $parts=array('legal_entity_id='.(int)$scope['legal_entity_id'],'payroll_relationship_id='.(int)$scope['payroll_relationship_id']);
    foreach(array('person_id','worker_id','assignment_id','calendar_period_id','leave_type_id','loan_id') as $k)$parts[]=hrm_pay_core_006_sql_null_match($k,
      $scope[$k]);
    $parts[]=hrm_pay_core_006_sql_null_token_match('jurisdiction_code',$scope['jurisdiction_code']);
    return implode(' AND ',$parts);
}

function hrm_pay_core_006_read_scope_movements($balance_definition_id,array $scope,$as_of_date,&$error=null)
{
    $error=null;if(!hrm_pay_core_006_access('SA_HRM_VIEW_PAY_CORE_BALANCE')){$error='access_denied';return false;}$id=(int)$balance_definition_id;$s=hrm_pay_core_006_assert_object_scope($scope,$se);$as=hrm_pay_core_006_date($as_of_date);if($id<=0||$s===false||!$as){$error=$id<=0||!$as?'object_scope_invalid':$se;return false;}
    $q=db_query('SELECT m.*,p.movement_sha256 predecessor_movement_sha256 FROM '.TB_PREF.'hrm_pay_balance_movements m LEFT JOIN '
      .TB_PREF.'hrm_pay_balance_movements p ON p.movement_id=m.predecessor_movement_id WHERE m.balance_definition_id='.$id
      .' AND '.str_replace(array('legal_entity_id','payroll_relationship_id','person_id','worker_id','assignment_id','calendar_period_id',
      'leave_type_id','loan_id','jurisdiction_code'),array('m.legal_entity_id','m.payroll_relationship_id','m.person_id',
      'm.worker_id','m.assignment_id','m.calendar_period_id','m.leave_type_id','m.loan_id','m.jurisdiction_code'),hrm_pay_core_006_scope_where($s))
      .' AND m.recognition_date<='.db_escape($as).' ORDER BY m.effective_date,m.recognition_date,m.source_system,m.source_type,m.source_event_key,m.movement_sha256');
    if(!$q){$error='movement_read_failed';return false;}$out=array();while($x=db_fetch_assoc($q))$out[]=$x;return $out;
}

function hrm_pay_core_006_row_to_movement(array $r,&$error=null)
{
    $scope=array();
    foreach(array('legal_entity_id','payroll_relationship_id','person_id','worker_id','assignment_id','calendar_period_id',
      'jurisdiction_code','leave_type_id','loan_id') as $k)$scope[$k]=$r[$k];
    return hrm_pay_core_006_movement(array('definition_sha256'=>$r['definition_sha256'],'scope'=>$scope,'source_system'=>$r['source_system'],
      'source_type'=>$r['source_type'],'source_event_key'=>$r['source_event_key'],'source_event_sha256'=>$r['source_event_sha256'],
      'movement_kind'=>$r['movement_kind'],'effective_date'=>$r['effective_date'],'recognition_date'=>$r['recognition_date'],
      'currency_code'=>$r['currency_code'],'unit_code'=>$r['unit_code'],'amount'=>$r['amount'],'predecessor_movement_sha256'=>$r['predecessor_movement_sha256']),
      $error);
}

function hrm_pay_core_006_build_snapshot($balance_definition_id,array $scope,$as_of_date,array $period,&$error=null)
{
    $error=null;
    $builder=current_user_id_or_zero();
    if($builder<=0||!hrm_pay_core_006_access('SA_HRM_EXECUTE_PAY_CORE_BALANCE')){
      $error='access_denied';
      return false;
    }
    $id=(int)$balance_definition_id;
    $s=hrm_pay_core_006_assert_object_scope($scope,$se);
    if($id<=0||$s===false){
      $error=$id<=0?'definition_identity_invalid':$se;
      return false;
    }
    $as=hrm_pay_core_006_date($as_of_date);
    $bounds=$as?hrm_pay_core_006_period_boundaries($as,$period,$pe):false;
    if(!$as||$bounds===false){
      $error=$pe?:'snapshot_period_invalid';
      return false;
    }
    $manage=hrm_pay_core_006_manage_transaction();if($manage)begin_transaction();$def=hrm_pay_core_006_one('SELECT * FROM '.TB_PREF.'hrm_pay_balance_definitions WHERE balance_definition_id='.$id.' LIMIT 2 FOR UPDATE');$d=$def?hrm_pay_core_006_definition_from_row($def,$de):false;if(!$d){if($manage)cancel_transaction();$error=$de?:'definition_missing';return false;}
    $rows=hrm_pay_core_006_read_scope_movements($id,$s,$as,$re);
    if($rows===false){
      if($manage)cancel_transaction();
      $error=$re;
      return false;
    }
    $movements=array();
    foreach($rows as $row){
      $m=hrm_pay_core_006_row_to_movement($row,$me);
      if($m===false){
        if($manage)cancel_transaction();
        $error=$me;
        return false;
      }
      $movements[]=$m;
    }
    $replay=hrm_pay_core_006_replay($movements,$as,$period,$rpe);
    if($replay===false){
      if($manage)cancel_transaction();
      $error=$rpe;
      return false;
    }
    $material=array('balance_definition_id'=>$id,'scope_sha256'=>$s['scope_sha256'],'definition_sha256'=>$d['definition_sha256'],
      'as_of_date'=>$as,'period_start'=>$period['period_start'],'period_end'=>$period['period_end'],'balances'=>$replay['balances'],
      'movement_set_sha256'=>$replay['movement_set_sha256']);
    $sha=hrm_pay_core_006_hash($material);
    $existing=hrm_pay_core_006_one('SELECT balance_snapshot_id,snapshot_sha256 FROM '.TB_PREF.'hrm_pay_balance_snapshots WHERE snapshot_sha256='
      .db_escape($sha).' LIMIT 2 FOR UPDATE');
    if($existing){
      $same=(int)$existing['balance_snapshot_id'];
      if($manage)commit_transaction();
      return $same;
    }
    $b=$replay['balances'];
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_balance_snapshots (balance_definition_id,legal_entity_id,payroll_relationship_id,person_id,worker_id,assignment_id,calendar_period_id,jurisdiction_code,leave_type_id,loan_id,as_of_date,period_start,period_end,ptd_amount,mtd_amount,qtd_amount,ytd_amount,lifetime_amount,movement_set_sha256,scope_sha256,definition_sha256,snapshot_sha256,built_by) VALUES ('
      .$id.','.(int)$s['legal_entity_id'].','.(int)$s['payroll_relationship_id'].','.hrm_pay_core_006_sql_nullable_id($s['person_id'])
      .','.hrm_pay_core_006_sql_nullable_id($s['worker_id']).','.hrm_pay_core_006_sql_nullable_id($s['assignment_id']).','
      .hrm_pay_core_006_sql_nullable_id($s['calendar_period_id']).','.hrm_pay_core_006_sql_nullable_token($s['jurisdiction_code'])
      .','.hrm_pay_core_006_sql_nullable_id($s['leave_type_id']).','.hrm_pay_core_006_sql_nullable_id($s['loan_id']).','.db_escape($as)
      .','.db_escape($period['period_start']).','.db_escape($period['period_end']).','.db_escape($b['ptd']).','.db_escape($b['mtd'])
      .','.db_escape($b['qtd']).','.db_escape($b['ytd']).','.db_escape($b['lifetime']).','.db_escape($replay['movement_set_sha256'])
      .','.db_escape($s['scope_sha256']).','.db_escape($d['definition_sha256']).','.db_escape($sha).','.$builder.')';
    if(!db_query($sql)){
      if($manage)cancel_transaction();
      $error='snapshot_insert_failed';
      return false;
    }
    $new=(int)db_insert_id();
    if($manage)commit_transaction();
    return $new;
}

function hrm_pay_core_006_record_reconciliation($balance_snapshot_id,$accumulator_kind,$source_type,$source_sha256,$expected_amount,$evidence_sha256,&$error=null)
{
    $error=null;
    $reviewer=current_user_id_or_zero();
    $sid=(int)$balance_snapshot_id;
    $kind=(string)$accumulator_kind;
    $source=hrm_pay_core_006_token($source_type,32);
    if($reviewer<=0||!hrm_pay_core_006_access('SA_HRM_REVIEW_PAY_CORE_BALANCE')||$sid<=0||!in_array($kind,hrm_pay_core_006_accumulator_kinds(),
      true)||!$source||!is_sha256_hex($source_sha256)||!is_sha256_hex($evidence_sha256)){
      $error='reconciliation_input_invalid';
      return false;
    }
    try{
      $expected=hrm_pay_core_006_decimal($expected_amount);
    }catch(Throwable $e){
      $error='reconciliation_amount_invalid';
      return false;
    }
    $manage=hrm_pay_core_006_manage_transaction();
    if($manage)begin_transaction();
    $snap=hrm_pay_core_006_one('SELECT '.$kind.'_amount actual_amount,built_by,snapshot_sha256 FROM '.TB_PREF.'hrm_pay_balance_snapshots WHERE balance_snapshot_id='
      .$sid.' LIMIT 2 FOR UPDATE');
    if(!$snap){
      if($manage)cancel_transaction();
      $error='snapshot_missing';
      return false;
    }
    if($reviewer===(int)$snap['built_by']){
      if($manage)cancel_transaction();
      $error='builder_reviewer_separation_required';
      return false;
    }
    $actual=hrm_pay_core_006_decimal($snap['actual_amount']);
    $difference=hrm_pay_core_006_sub($actual,$expected);
    $state=hrm_pay_core_006_compare($difference,'0')===0?'reconciled':'mismatch';
    $material=array('balance_snapshot_id'=>$sid,'snapshot_sha256'=>$snap['snapshot_sha256'],'accumulator_kind'=>$kind,'source_type'=>$source,
      'source_sha256'=>$source_sha256,'expected_amount'=>$expected,'actual_amount'=>$actual,'difference_amount'=>$difference,
      'reconciliation_state'=>$state,'evidence_sha256'=>$evidence_sha256,'reviewed_by'=>$reviewer);
    $sha=hrm_pay_core_006_hash($material);
    $existing=hrm_pay_core_006_one('SELECT reconciliation_id FROM '.TB_PREF.'hrm_pay_balance_reconciliations WHERE reconciliation_sha256='
      .db_escape($sha).' LIMIT 2 FOR UPDATE');
    if($existing){
      $same=(int)$existing['reconciliation_id'];
      if($manage)commit_transaction();
      return $same;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_balance_reconciliations (balance_snapshot_id,accumulator_kind,source_type,source_sha256,expected_amount,actual_amount,difference_amount,reconciliation_state,evidence_sha256,reconciliation_sha256,reviewed_by) VALUES ('
      .$sid.','.db_escape($kind).','.db_escape($source).','.db_escape($source_sha256).','.db_escape($expected).','.db_escape($actual)
      .','.db_escape($difference).','.db_escape($state).','.db_escape($evidence_sha256).','.db_escape($sha).','.$reviewer
      .')';
    if(!db_query($sql)){
      if($manage)cancel_transaction();
      $error='reconciliation_insert_failed';
      return false;
    }
    $new=(int)db_insert_id();
    if($manage)commit_transaction();
    return $new;
}

function hrm_pay_core_006_record_recovery($reconciliation_id,$action_token,$source_sha256,$evidence_sha256,&$error=null)
{
    $error=null;$executor=current_user_id_or_zero();$rid=(int)$reconciliation_id;$action=hrm_pay_core_006_token($action_token,64);if($executor<=0||!hrm_pay_core_006_access('SA_HRM_EXECUTE_PAY_CORE_BALANCE')||$rid<=0||!$action||!is_sha256_hex($source_sha256)||!is_sha256_hex($evidence_sha256)){$error='recovery_input_invalid';return false;}
    $manage=hrm_pay_core_006_manage_transaction();
    if($manage)begin_transaction();
    $recon=hrm_pay_core_006_one('SELECT reconciliation_state,reconciliation_sha256,reviewed_by FROM '.TB_PREF.'hrm_pay_balance_reconciliations WHERE reconciliation_id='
      .$rid.' LIMIT 2 FOR UPDATE');
    if(!$recon){
      if($manage)cancel_transaction();
      $error='reconciliation_missing';
      return false;
    }
    if($executor===(int)$recon['reviewed_by']){
      if($manage)cancel_transaction();
      $error='reviewer_executor_separation_required';
      return false;
    }
    if($recon['reconciliation_state']!=='mismatch'){
      if($manage)cancel_transaction();
      $error='recovery_requires_mismatch';
      return false;
    }
    $sha=hrm_pay_core_006_hash(array('reconciliation_id'=>$rid,'reconciliation_sha256'=>$recon['reconciliation_sha256'],'action_token'=>$action,
      'source_sha256'=>$source_sha256,'evidence_sha256'=>$evidence_sha256,'executed_by'=>$executor));
    $existing=hrm_pay_core_006_one('SELECT recovery_evidence_id FROM '.TB_PREF.'hrm_pay_balance_recovery_evidence WHERE recovery_sha256='
      .db_escape($sha).' LIMIT 2 FOR UPDATE');
    if($existing){
      $same=(int)$existing['recovery_evidence_id'];
      if($manage)commit_transaction();
      return $same;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_balance_recovery_evidence (reconciliation_id,action_token,source_sha256,evidence_sha256,recovery_sha256,executed_by) VALUES ('
      .$rid.','.db_escape($action).','.db_escape($source_sha256).','.db_escape($evidence_sha256).','.db_escape($sha).','.$executor
      .')';
    if(!db_query($sql)){
      if($manage)cancel_transaction();
      $error='recovery_insert_failed';
      return false;
    }
    $new=(int)db_insert_id();
    if($manage)commit_transaction();
    return $new;
}
?>
