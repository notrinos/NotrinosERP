<?php
/** PAY-API-001 claim-bound webhook delivery, bounded retry and immutable evidence writers. */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once(dirname(__FILE__).'/payroll_api_webhook_runtime_db.inc');
include_once($path_to_root.'/includes/payroll_api_webhook_transport.inc');

/** Check one exact delivery-stage authority against the current company database version. */
function pay_api_001_webhook_delivery_runtime_enabled($kind)
{
    $v=pay_api_001_runtime_database_version();if($v===false)return false;
    if($kind==='attempt')return pay_api_001_webhook_delivery_attempt_writer_allowed_for_database_version($v);
    if($kind==='response')return pay_api_001_webhook_provider_response_writer_allowed_for_database_version($v);
    if($kind==='delivery')return pay_api_001_webhook_delivery_executor_allowed_for_database_version($v);
    if($kind==='retry_decision')return pay_api_001_webhook_retry_decision_writer_allowed_for_database_version($v);
    if($kind==='retry')return pay_api_001_webhook_retry_executor_allowed_for_database_version($v);
    return false;
}

/** Validate minimized transport evidence and derive immutable persistence hashes. */
function pay_api_001_webhook_delivery_result_evidence(array $result,&$error=null)
{
    $error=null;$keys=array('classification','retry_safe','http_status','response_headers_sha256','response_body_sha256','response_body_bytes','response_content_type_sha256','error_code');
    if(array_keys($result)!==$keys||!in_array($result['classification'],array('pre_send_failure','delivery_uncertain','delivered','provider_retryable','provider_rejected'),true)
        ||!is_bool($result['retry_safe'])||!is_int($result['http_status'])||$result['http_status']<0||$result['http_status']>599
        ||!is_sha256_hex($result['response_headers_sha256'])||!is_sha256_hex($result['response_body_sha256'])||!is_int($result['response_body_bytes'])||$result['response_body_bytes']<0||$result['response_body_bytes']>PAY_API_001_WEBHOOK_MAX_RESPONSE_BYTES
        ||!is_sha256_hex($result['response_content_type_sha256'])||!is_string($result['error_code'])||strlen($result['error_code'])>64||preg_match('/^[A-Za-z0-9_.:-]*$/D',$result['error_code'])!==1){$error='webhook_delivery_result_invalid';return false;}
    $definite=in_array($result['classification'],array('delivered','provider_retryable','provider_rejected'),true);
    if($definite&&($result['http_status']<100||$result['http_status']>599)){$error='webhook_provider_response_status_invalid';return false;}
    if(!$definite&&$result['classification']==='pre_send_failure'&&($result['http_status']!==0||$result['retry_safe']!==true)){$error='webhook_pre_send_result_invalid';return false;}
    if($result['classification']!=='pre_send_failure'&&$result['retry_safe']!==false){$error='webhook_post_send_retry_flag_invalid';return false;}
    return array('outcome_code'=>$result['classification'],'http_status_code'=>$result['http_status']>0?$result['http_status']:null,
      'error_code'=>$result['error_code']===''?null:$result['error_code'],'definite_provider_response'=>$definite,'response_headers_sha256'=>$result['response_headers_sha256'],
      'response_body_sha256'=>$result['response_body_sha256'],'response_body_bytes'=>$result['response_body_bytes'],'response_content_type_sha256'=>$result['response_content_type_sha256']);
}

/** Resolve only an endpoint path from an opaque approved endpoint reference. */
function pay_api_001_webhook_resolve_endpoint(array $target,$resolver,&$error=null)
{
    $error=null;if(!isset($target['company_id'],$target['endpoint_config_ref_sha256'])||pay_api_001_uint_value($target['company_id'],true,4294967295)===false||!is_sha256_hex($target['endpoint_config_ref_sha256'])||!is_callable($resolver)){$error='webhook_endpoint_resolver_invalid';return false;}
    $request=array('company_id'=>(int)$target['company_id'],'event_type'=>PAY_API_001_WEBHOOK_EVENT_TYPE,'endpoint_config_ref_sha256'=>(string)$target['endpoint_config_ref_sha256']);
    try{$endpoint=call_user_func($resolver,$request);}catch(Throwable $t){$error='webhook_endpoint_resolver_failed';return false;}
    if(!is_array($endpoint)||array_keys($endpoint)!==array('endpoint_config_ref_sha256','path')){$error='webhook_endpoint_resolver_invalid';return false;}
    return pay_api_001_webhook_endpoint_material($target,$endpoint,$error);
}

/** Load one exact active claim-bound immutable delivery context without exposing secrets. */
function pay_api_001_webhook_claimed_delivery_context($company_id,$webhook_outbox_id,$claim_token_sha256,&$error=null)
{
    $error=null;$actor=current_user_id_or_zero();$company=pay_api_001_uint_value($company_id,true,4294967295);$outbox=pay_api_001_positive_id($webhook_outbox_id);$token=pay_api_001_webhook_claim_token($claim_token_sha256);
    if($actor<=0||!pay_api_001_runtime_access('SA_HRM_EXECUTE_PAY_API')||$company===false||$outbox===false||$token===false||!pay_api_001_webhook_delivery_runtime_enabled('delivery')){$error='webhook_delivery_access_or_version_denied';return false;}
    if(!pay_api_001_runtime_require_company($company,$error))return false;$now=pay_api_001_runtime_now();$manage=pay_api_001_runtime_manage_transaction();if($manage)begin_transaction();
    $o=pay_api_001_runtime_one('SELECT o.*,e.company_id,e.event_type,e.payload_json,e.payload_sha256 event_payload_sha256,t.endpoint_config_ref_sha256,t.signing_key_ref_sha256,t.webhook_target_id target_id FROM '
      .TB_PREF.'hrm_pay_api_001_webhook_outbox o INNER JOIN '.TB_PREF.'hrm_pay_api_001_webhook_events e ON e.webhook_event_id=o.webhook_event_id INNER JOIN '
      .TB_PREF.'hrm_pay_api_001_webhook_targets t ON t.webhook_target_id=o.webhook_target_id WHERE o.webhook_outbox_id='.$outbox
      .' LIMIT 2 FOR UPDATE','could not lock PAY-API-001 claimed delivery outbox');
    if(!$o||(int)$o['company_id']!==$company||(string)$o['event_type']!==PAY_API_001_WEBHOOK_EVENT_TYPE||!hash_equals((string)$o['payload_sha256'],(string)$o['event_payload_sha256'])){if($manage)cancel_transaction();$error='webhook_delivery_scope_or_payload_invalid';return false;}
    $claim=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_claim_leases WHERE webhook_outbox_id='.$outbox.' AND claim_token_sha256='.db_escape($token).' LIMIT 2 FOR UPDATE','could not lock PAY-API-001 delivery claim');
    if(!$claim||(int)$claim['claimed_by']!==$actor||strcmp((string)$claim['expires_at'],$now)<=0){if($manage)cancel_transaction();$error='webhook_delivery_claim_invalid_or_expired';return false;}
    $target=pay_api_001_webhook_active_target((int)$o['target_id'],$company,$now,$error);$cfg=$target?pay_api_001_webhook_runtime_configuration((int)$o['target_id'],$company,$now,$error):false;if(!$target||!$cfg){if($manage)cancel_transaction();return false;}
    if((int)$claim['webhook_delivery_policy_id']!==(int)$cfg['delivery_policy']['webhook_delivery_policy_id']||!hash_equals((string)$target['signing_key_ref_sha256'],(string)$cfg['signing_profile']['secret_ref_sha256'])){if($manage)cancel_transaction();$error='webhook_delivery_configuration_mismatch';return false;}
    $dead=db_query('SELECT webhook_dead_letter_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_dead_letters WHERE webhook_outbox_id='
      .$outbox.' LIMIT 1 FOR UPDATE');
    $attempt=db_query('SELECT webhook_delivery_attempt_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts WHERE webhook_outbox_id='
      .$outbox.' LIMIT 1 FOR UPDATE');
    $defense=db_query('SELECT webhook_replay_defense_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_replay_defenses WHERE webhook_outbox_id='
      .$outbox.' LIMIT 1 FOR UPDATE');
    if(!$dead||!$attempt||!$defense||db_num_rows($dead)>0||db_num_rows($attempt)>0||db_num_rows($defense)>0){if($manage)cancel_transaction();$error='webhook_delivery_initial_dispatch_not_available';return false;}
    if($manage)commit_transaction();return array('company_id'=>$company,'actor_id'=>$actor,'outbox'=>$o,'claim'=>$claim,'target'=>$target,'delivery_policy'=>$cfg['delivery_policy'],'tls_policy'=>$cfg['tls_policy'],'signing_profile'=>$cfg['signing_profile'],'claim_token_sha256'=>$token,'loaded_at'=>$now);
}

/** Append one replay-defense dispatch reservation before the irreversible network side effect. */
function pay_api_001_webhook_reserve_initial_dispatch(array $context,array $request,&$error=null)
{
    $error=null;
    $company=pay_api_001_uint_value($context['company_id']??null,true,4294967295);
    $actor=pay_api_001_positive_id($context['actor_id']??null);
    $outbox=pay_api_001_positive_id($context['outbox']['webhook_outbox_id']??null);
    $claim=pay_api_001_positive_id($context['claim']['webhook_claim_lease_id']??null);
    $token=pay_api_001_webhook_claim_token($context['claim_token_sha256']??null);
    $session_actor=current_user_id_or_zero();
    if($company===false||$actor===false||$outbox===false||$claim===false||$token===false||$session_actor!==$actor||!pay_api_001_runtime_access('SA_HRM_EXECUTE_PAY_API')||!pay_api_001_webhook_delivery_runtime_enabled('delivery')||!pay_api_001_webhook_curl_request_valid($request)||$request['webhook_outbox_id']!==$outbox||!hash_equals((string)$context['outbox']['payload_sha256'],
      (string)$request['payload_sha256'])||!hash_equals((string)$context['outbox']['queue_key_sha256'],(string)$request['queue_key_sha256'])||strtolower((string)($context['tls_policy']['destination_host']??''))!==$request['host']||(string)($context['tls_policy']['minimum_tls_version']??'')!==$request['minimum_tls_version']){
      $error='webhook_dispatch_reservation_input_invalid';
      return false;
    }
    if(!pay_api_001_runtime_require_company($company,$error))return false;
    $now=pay_api_001_runtime_now();$manage=pay_api_001_runtime_manage_transaction();if($manage)begin_transaction();
    $c=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_claim_leases WHERE webhook_claim_lease_id='.$claim.' AND webhook_outbox_id='.$outbox.' AND claim_token_sha256='.db_escape($token).' LIMIT 2 FOR UPDATE','could not relock PAY-API-001 dispatch claim');
    if(!$c||(int)$c['claimed_by']!==$actor||strcmp((string)$c['expires_at'],$now)<=0){if($manage)cancel_transaction();$error='webhook_dispatch_claim_expired';return false;}
    $current_target=pay_api_001_webhook_active_target((int)($context['target']['webhook_target_id']??0),$company,$now,$error);$current_cfg=$current_target?pay_api_001_webhook_runtime_configuration((int)$current_target['webhook_target_id'],$company,$now,$error):false;
    if(!$current_target||!$current_cfg||!hash_equals((string)($context['target']['target_sha256']??''),(string)$current_target['target_sha256'])||
      (int)($context['delivery_policy']['webhook_delivery_policy_id']??0)!==(int)$current_cfg['delivery_policy']['webhook_delivery_policy_id']||
      (int)($context['tls_policy']['webhook_egress_tls_policy_id']??0)!==(int)$current_cfg['tls_policy']['webhook_egress_tls_policy_id']||
      (int)($context['signing_profile']['webhook_signing_profile_id']??0)!==(int)$current_cfg['signing_profile']['webhook_signing_profile_id']||
      !hash_equals((string)($context['signing_profile']['secret_ref_sha256']??''),
      (string)$current_cfg['signing_profile']['secret_ref_sha256'])){
      if($manage)cancel_transaction();
      $error=$error?:'webhook_dispatch_configuration_changed';
      return false;
    }
    if((int)$c['webhook_delivery_policy_id']!==(int)$current_cfg['delivery_policy']['webhook_delivery_policy_id']){if($manage)cancel_transaction();$error='webhook_dispatch_claim_policy_changed';return false;}
    $existing=db_query('SELECT webhook_replay_defense_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_replay_defenses WHERE webhook_outbox_id='.$outbox.' LIMIT 1 FOR UPDATE');$attempt=db_query('SELECT webhook_delivery_attempt_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts WHERE webhook_outbox_id='.$outbox.' LIMIT 1 FOR UPDATE');
    if(!$existing||!$attempt||db_num_rows($existing)>0||db_num_rows($attempt)>0){if($manage)cancel_transaction();$error='webhook_dispatch_already_reserved_or_attempted';return false;}
    $replay_key=pay_api_001_provisioning_hash(array('webhook_outbox_id'=>$outbox,'webhook_claim_lease_id'=>$claim,'claim_token_sha256'=>$token,'request_sha256'=>$request['request_sha256'],'payload_sha256'=>$request['payload_sha256']));
    $defense_sha=pay_api_001_provisioning_hash(array('webhook_outbox_id'=>$outbox,'replay_key_sha256'=>$replay_key,'payload_sha256'=>$request['payload_sha256'],'valid_until'=>$c['expires_at'],'recorded_by'=>$actor,'recorded_at'=>$now));
    if($replay_key===false||$defense_sha===false){if($manage)cancel_transaction();$error='webhook_dispatch_reservation_hash_failed';return false;}
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_api_001_webhook_replay_defenses (webhook_outbox_id,replay_key_sha256,payload_sha256,valid_until,defense_sha256,recorded_by,recorded_at,created_at) VALUES ('.$outbox.','.db_escape($replay_key).','.db_escape($request['payload_sha256']).','.db_escape($c['expires_at']).','.db_escape($defense_sha).','.$actor.','.db_escape($now).','.db_escape($now).')';
    if(!db_query($sql)){if($manage)cancel_transaction();$error='webhook_dispatch_reservation_insert_failed';return false;}$id=(int)db_insert_id();if($manage)commit_transaction();return array('webhook_replay_defense_id'=>$id,'replay_key_sha256'=>$replay_key,'valid_until'=>$c['expires_at']);
}

/** Persist the immutable first delivery attempt; optional provider response is atomic with it. */
function pay_api_001_record_initial_webhook_delivery($company_id,$webhook_outbox_id,$replay_key_sha256,array $result,&$error=null)
{
    $error=null;$actor=current_user_id_or_zero();$company=pay_api_001_uint_value($company_id,true,4294967295);$outbox=pay_api_001_positive_id($webhook_outbox_id);$evidence=pay_api_001_webhook_delivery_result_evidence($result,$error);
    if($actor<=0||!pay_api_001_runtime_access('SA_HRM_EXECUTE_PAY_API')||$company===false||$outbox===false||!is_sha256_hex($replay_key_sha256)||$evidence===false||!pay_api_001_webhook_delivery_runtime_enabled('attempt')){$error=$error?:'webhook_delivery_attempt_access_or_version_denied';return false;}
    if($evidence['definite_provider_response']&&!pay_api_001_webhook_delivery_runtime_enabled('response')){$error='webhook_provider_response_writer_not_enabled';return false;}if(!pay_api_001_runtime_require_company($company,$error))return false;$now=pay_api_001_runtime_now();
    $manage=pay_api_001_runtime_manage_transaction();
    if($manage)begin_transaction();
    $o=pay_api_001_runtime_one('SELECT o.webhook_outbox_id,e.company_id,o.payload_sha256 FROM '.TB_PREF.'hrm_pay_api_001_webhook_outbox o INNER JOIN '
      .TB_PREF.'hrm_pay_api_001_webhook_events e ON e.webhook_event_id=o.webhook_event_id WHERE o.webhook_outbox_id='.$outbox
      .' LIMIT 2 FOR UPDATE','could not lock PAY-API-001 delivery evidence outbox');
    $d=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_replay_defenses WHERE webhook_outbox_id='
      .$outbox.' AND replay_key_sha256='.db_escape($replay_key_sha256).' LIMIT 2 FOR UPDATE','could not lock PAY-API-001 replay defense');
    $existing=db_query('SELECT webhook_delivery_attempt_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts WHERE webhook_outbox_id='
      .$outbox.' LIMIT 1 FOR UPDATE');
    if(!$o||(int)$o['company_id']!==$company||!$d||!hash_equals((string)$d['payload_sha256'],(string)$o['payload_sha256'])||!$existing||db_num_rows($existing)>0){if($manage)cancel_transaction();$error='webhook_delivery_evidence_lineage_invalid';return false;}
    $response_sha=null;
    if($evidence['definite_provider_response']){
      $response_sha=pay_api_001_provisioning_hash(array('webhook_outbox_id'=>$outbox,'attempt_no'=>1,'http_status_code'=>$evidence['http_status_code'],
        'provider_reference_sha256'=>null,'response_headers_sha256'=>$evidence['response_headers_sha256'],'response_body_sha256'=>$evidence['response_body_sha256'],
        'response_body_bytes'=>$evidence['response_body_bytes']));
      if($response_sha===false){
        if($manage)cancel_transaction();
        $error='webhook_provider_response_hash_failed';
        return false;
      }
    }
    $attempt_sha=pay_api_001_provisioning_hash(array('webhook_outbox_id'=>$outbox,'attempt_no'=>1,'outcome_code'=>$evidence['outcome_code'],
      'http_status_code'=>$evidence['http_status_code'],'response_sha256'=>$response_sha,'error_code'=>$evidence['error_code'],
      'replay_key_sha256'=>$replay_key_sha256,'attempted_by'=>$actor,'attempted_at'=>$now));
    if($attempt_sha===false){
      if($manage)cancel_transaction();
      $error='webhook_delivery_attempt_hash_failed';
      return false;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts (webhook_outbox_id,attempt_no,outcome_code,http_status_code,provider_reference_sha256,response_sha256,error_code,attempt_sha256,attempted_by,attempted_at,created_at) VALUES ('
      .$outbox.',1,'.db_escape($evidence['outcome_code']).','.($evidence['http_status_code']===null?'NULL':(int)$evidence['http_status_code'])
      .',NULL,'.($response_sha===null?'NULL':db_escape($response_sha)).','.($evidence['error_code']===null?'NULL':db_escape($evidence['error_code']))
      .','.db_escape($attempt_sha).','.$actor.','.db_escape($now).','.db_escape($now).')';
    if(!db_query($sql)){if($manage)cancel_transaction();$error='webhook_delivery_attempt_insert_failed';return false;}$attempt_id=(int)db_insert_id();$response_id=null;
    if($evidence['definite_provider_response']){
      $sql='INSERT INTO '.TB_PREF.'hrm_pay_api_001_webhook_provider_responses (webhook_delivery_attempt_id,http_status_code,provider_reference_sha256,response_headers_sha256,response_body_sha256,response_body_bytes,response_sha256,recorded_at,created_at) VALUES ('
        .$attempt_id.','.(int)$evidence['http_status_code'].',NULL,'.db_escape($evidence['response_headers_sha256']).','.db_escape($evidence['response_body_sha256'])
        .','.(int)$evidence['response_body_bytes'].','.db_escape($response_sha).','.db_escape($now).','.db_escape($now).')';
      if(!db_query($sql)){
        if($manage)cancel_transaction();
        $error='webhook_provider_response_insert_failed';
        return false;
      }
      $response_id=(int)db_insert_id();
    }
    if($manage)commit_transaction();return array('webhook_delivery_attempt_id'=>$attempt_id,'webhook_provider_response_id'=>$response_id,'classification'=>$evidence['outcome_code'],'http_status'=>$evidence['http_status_code'],'response_sha256'=>$response_sha);
}

/** Execute exactly one initial claim-bound delivery; never retries, reprocesses, or receives. */
function pay_api_001_deliver_claimed_webhook_outbox($company_id,$webhook_outbox_id,$claim_token_sha256,$endpoint_resolver,$secret_resolver,&$error=null)
{
    $error=null;if(!is_callable($endpoint_resolver)||!is_callable($secret_resolver)||!pay_api_001_webhook_delivery_runtime_enabled('delivery')){$error='webhook_delivery_executor_input_or_version_denied';return false;}
    if(!pay_api_001_runtime_manage_transaction()){$error='webhook_delivery_outer_transaction_denied';return false;}$t=time();
    $context=pay_api_001_webhook_claimed_delivery_context($company_id,$webhook_outbox_id,$claim_token_sha256,$error);if($context===false)return false;
    $endpoint=pay_api_001_webhook_resolve_endpoint($context['target'],$endpoint_resolver,$error);if($endpoint===false)return false;
    $secret_ref=array('company_id'=>$context['company_id'],'ref_kind'=>(string)$context['signing_profile']['ref_kind'],'provider_key'=>(string)$context['signing_profile']['provider_key'],'provider_reference_sha256'=>(string)$context['signing_profile']['provider_reference_sha256'],'secret_ref_sha256'=>(string)$context['signing_profile']['secret_ref_sha256']);
    $secret=pay_api_001_webhook_resolve_signing_secret($secret_ref,$secret_resolver,$error);if($secret===false)return false;
    $delivery=array('webhook_outbox_id'=>(int)$context['outbox']['webhook_outbox_id'],'event_type'=>(string)$context['outbox']['event_type'],'payload_json'=>(string)$context['outbox']['payload_json'],'payload_sha256'=>(string)$context['outbox']['payload_sha256'],'queue_key_sha256'=>(string)$context['outbox']['queue_key_sha256']);
    $request=pay_api_001_webhook_signed_request($delivery,$context['tls_policy'],$context['signing_profile'],$context['target'],$endpoint,$secret,$t,$error);$secret='';if($request===false)return false;
    $reservation=pay_api_001_webhook_reserve_initial_dispatch($context,$request,$error);if($reservation===false)return false;
    $result=pay_api_001_webhook_curl_transport($request);if(!is_array($result)){$error='webhook_delivery_transport_result_invalid';return false;}
    $persist=pay_api_001_record_initial_webhook_delivery($context['company_id'],$request['webhook_outbox_id'],$reservation['replay_key_sha256'],$result,$error);
    if($persist===false){$error='webhook_delivery_evidence_persistence_failed_after_dispatch_reservation'.($error?':'.$error:'');return false;}
    return array('webhook_replay_defense_id'=>$reservation['webhook_replay_defense_id'],'webhook_delivery_attempt_id'=>$persist['webhook_delivery_attempt_id'],'webhook_provider_response_id'=>$persist['webhook_provider_response_id'],'classification'=>$persist['classification'],'http_status'=>$persist['http_status'],'retry_executed'=>false,'reprocess_executed'=>false);
}


/** Compute bounded exponential retry backoff after the supplied completed attempt number. */
function pay_api_001_webhook_retry_backoff_seconds($attempt_no,$initial_backoff_seconds,$max_backoff_seconds)
{
    $attempt=pay_api_001_uint_value($attempt_no,true,10);$initial=pay_api_001_uint_value($initial_backoff_seconds,true,86400);$max=pay_api_001_uint_value($max_backoff_seconds,true,604800);
    if($attempt===false||$attempt<1||$initial===false||$initial<1||$max===false||$max<$initial)return false;
    $backoff=$initial;for($i=1;$i<$attempt&&$backoff<$max;$i++)$backoff=min($max,$backoff>intdiv($max,2)?$max:$backoff*2);
    return $backoff;
}

/** Derive the next retry/dead-letter decision from immutable attempt evidence and the approved policy. */
function pay_api_001_webhook_retry_decision(array $attempt,array $policy,$unix_time=null,&$error=null)
{
    $error=null;$now=$unix_time===null?time():pay_api_001_uint_value($unix_time,true,PHP_INT_MAX);$attempt_no=pay_api_001_uint_value($attempt['attempt_no']??null,true,10);$max_attempts=pay_api_001_uint_value($policy['max_attempts']??null,true,10);
    $initial=pay_api_001_uint_value($policy['initial_backoff_seconds']??null,true,86400);$max_backoff=pay_api_001_uint_value($policy['max_backoff_seconds']??null,true,604800);$outcome=$attempt['outcome_code']??null;$attempted_at=$attempt['attempted_at']??null;
    if($now===false||$attempt_no===false||$attempt_no<1||$max_attempts===false||$max_attempts<1||$attempt_no>$max_attempts||$initial===false||$initial<1||$max_backoff===false||$max_backoff<$initial||!is_string($outcome)||!is_string($attempted_at)){$error='webhook_retry_decision_input_invalid';return false;}
    $attempted_ts=strtotime($attempted_at.' UTC');if($attempted_ts===false||gmdate('Y-m-d H:i:s',$attempted_ts)!==$attempted_at){$error='webhook_retry_attempt_time_invalid';return false;}
    if($outcome==='delivered')return array('action'=>'none','reason_code'=>'delivered','next_attempt_no'=>null,'backoff_seconds'=>0,'eligible_at'=>null,'due'=>false);
    if($outcome==='delivery_uncertain'||$outcome==='provider_rejected')return array('action'=>'dead_letter','reason_code'=>$outcome,'next_attempt_no'=>null,'backoff_seconds'=>0,'eligible_at'=>null,'due'=>false);
    if(!in_array($outcome,array('pre_send_failure','provider_retryable'),true)){$error='webhook_retry_outcome_invalid';return false;}
    if($attempt_no>=$max_attempts)return array('action'=>'dead_letter','reason_code'=>'attempt_budget_exhausted','next_attempt_no'=>null,'backoff_seconds'=>0,'eligible_at'=>null,'due'=>false);
    $backoff=pay_api_001_webhook_retry_backoff_seconds($attempt_no,$initial,$max_backoff);if($backoff===false){$error='webhook_retry_backoff_invalid';return false;}$eligible_ts=$attempted_ts+$backoff;if($eligible_ts<$attempted_ts){$error='webhook_retry_time_overflow';return false;}$eligible=gmdate('Y-m-d H:i:s',$eligible_ts);
    return array('action'=>'retry','reason_code'=>$outcome,'next_attempt_no'=>$attempt_no+1,'backoff_seconds'=>$backoff,'eligible_at'=>$eligible,'due'=>$now>=$eligible_ts);
}

/** Lock the latest attempt and either return retry timing or append immutable terminal dead-letter evidence. */
function pay_api_001_finalize_webhook_retry_state($company_id,$webhook_outbox_id,$unix_time=null,&$error=null)
{
    $error=null;$actor=current_user_id_or_zero();$company=pay_api_001_uint_value($company_id,true,4294967295);$outbox=pay_api_001_positive_id($webhook_outbox_id);$t=$unix_time===null?time():pay_api_001_uint_value($unix_time,true,PHP_INT_MAX);
    if($actor<=0||!pay_api_001_runtime_access('SA_HRM_EXECUTE_PAY_API')||$company===false||$outbox===false||$t===false||!pay_api_001_webhook_delivery_runtime_enabled('retry_decision')){$error='webhook_retry_decision_access_or_version_denied';return false;}
    if(!pay_api_001_runtime_require_company($company,$error))return false;$now=gmdate('Y-m-d H:i:s',$t);$manage=pay_api_001_runtime_manage_transaction();if($manage)begin_transaction();
    $o=pay_api_001_runtime_one('SELECT o.webhook_outbox_id,t.webhook_target_id target_id,e.company_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_outbox o INNER JOIN '
      .TB_PREF.'hrm_pay_api_001_webhook_events e ON e.webhook_event_id=o.webhook_event_id INNER JOIN '.TB_PREF.'hrm_pay_api_001_webhook_targets t ON t.webhook_target_id=o.webhook_target_id WHERE o.webhook_outbox_id='
      .$outbox.' LIMIT 2 FOR UPDATE','could not lock PAY-API-001 retry outbox');
    if(!$o||(int)$o['company_id']!==$company){if($manage)cancel_transaction();$error='webhook_retry_scope_invalid';return false;}$target=pay_api_001_webhook_active_target((int)$o['target_id'],$company,$now,$error);$cfg=$target?pay_api_001_webhook_runtime_configuration((int)$o['target_id'],$company,$now,$error):false;if(!$target||!$cfg){if($manage)cancel_transaction();return false;}
    $dead=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_dead_letters WHERE webhook_outbox_id='.$outbox.' LIMIT 2 FOR UPDATE','could not read PAY-API-001 dead letter');if($dead){if($manage)commit_transaction();return array('action'=>'dead_letter','webhook_dead_letter_id'=>(int)$dead['webhook_dead_letter_id'],'reason_code'=>(string)$dead['reason_code'],'replayed'=>true);}
    $attempt=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts WHERE webhook_outbox_id='.$outbox.' ORDER BY attempt_no DESC LIMIT 1 FOR UPDATE','could not read PAY-API-001 latest delivery attempt');if(!$attempt){if($manage)cancel_transaction();$error='webhook_retry_attempt_missing';return false;}
    $decision=pay_api_001_webhook_retry_decision($attempt,$cfg['delivery_policy'],$t,$error);if($decision===false){if($manage)cancel_transaction();return false;}if($decision['action']!=='dead_letter'){if($manage)commit_transaction();return $decision+array('webhook_delivery_attempt_id'=>(int)$attempt['webhook_delivery_attempt_id'],'replayed'=>false);}
    $evidence=pay_api_001_provisioning_hash(array('webhook_outbox_id'=>$outbox,'last_attempt_id'=>(int)$attempt['webhook_delivery_attempt_id'],
      'attempt_sha256'=>(string)$attempt['attempt_sha256'],'policy_sha256'=>(string)$cfg['delivery_policy']['policy_sha256'],
      'reason_code'=>$decision['reason_code']));
    $dead_sha=pay_api_001_provisioning_hash(array('evidence_sha256'=>$evidence,'recorded_by'=>$actor,'recorded_at'=>$now));
    if($evidence===false||$dead_sha===false){
      if($manage)cancel_transaction();
      $error='webhook_dead_letter_hash_failed';
      return false;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_api_001_webhook_dead_letters (webhook_outbox_id,last_attempt_id,reason_code,evidence_sha256,dead_letter_sha256,recorded_by,recorded_at,created_at) VALUES ('
      .$outbox.','.(int)$attempt['webhook_delivery_attempt_id'].','.db_escape($decision['reason_code']).','.db_escape($evidence)
      .','.db_escape($dead_sha).','.$actor.','.db_escape($now).','.db_escape($now).')';
    if(!db_query($sql)){
      if($manage)cancel_transaction();
      $error='webhook_dead_letter_insert_failed';
      return false;
    }
    $id=(int)db_insert_id();
    if($manage)commit_transaction();
    return array('action'=>'dead_letter','webhook_dead_letter_id'=>$id,'reason_code'=>$decision['reason_code'],'replayed'=>false);
}

/** Load one due retry context bound to a fresh claim created no earlier than the policy eligibility time. */
function pay_api_001_webhook_claimed_retry_context($company_id,$webhook_outbox_id,$claim_token_sha256,$unix_time=null,&$error=null)
{
    $error=null;$actor=current_user_id_or_zero();$company=pay_api_001_uint_value($company_id,true,4294967295);$outbox=pay_api_001_positive_id($webhook_outbox_id);$token=pay_api_001_webhook_claim_token($claim_token_sha256);$t=$unix_time===null?time():pay_api_001_uint_value($unix_time,true,PHP_INT_MAX);
    if($actor<=0||!pay_api_001_runtime_access('SA_HRM_EXECUTE_PAY_API')||$company===false||$outbox===false||$token===false||$t===false||!pay_api_001_webhook_delivery_runtime_enabled('retry')){
      $error='webhook_retry_access_or_version_denied';
      return false;
    }
    if(!pay_api_001_runtime_require_company($company,$error))return false;
    $now=gmdate('Y-m-d H:i:s',$t);
    $manage=pay_api_001_runtime_manage_transaction();
    if($manage)begin_transaction();
    $o=pay_api_001_runtime_one('SELECT o.*,e.company_id,e.event_type,e.payload_json,e.payload_sha256 event_payload_sha256,t.endpoint_config_ref_sha256,t.signing_key_ref_sha256,t.webhook_target_id target_id FROM '
      .TB_PREF.'hrm_pay_api_001_webhook_outbox o INNER JOIN '.TB_PREF.'hrm_pay_api_001_webhook_events e ON e.webhook_event_id=o.webhook_event_id INNER JOIN '
      .TB_PREF.'hrm_pay_api_001_webhook_targets t ON t.webhook_target_id=o.webhook_target_id WHERE o.webhook_outbox_id='.$outbox
      .' LIMIT 2 FOR UPDATE','could not lock PAY-API-001 retry outbox');
    if(!$o||(int)$o['company_id']!==$company||(string)$o['event_type']!==PAY_API_001_WEBHOOK_EVENT_TYPE||!hash_equals((string)$o['payload_sha256'],(string)$o['event_payload_sha256'])){if($manage)cancel_transaction();$error='webhook_retry_scope_or_payload_invalid';return false;}
    $claim=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_claim_leases WHERE webhook_outbox_id='
      .$outbox.' AND claim_token_sha256='.db_escape($token).' LIMIT 2 FOR UPDATE','could not lock PAY-API-001 retry claim');
    if(!$claim||(int)$claim['claimed_by']!==$actor||strcmp((string)$claim['expires_at'],$now)<=0){
      if($manage)cancel_transaction();
      $error='webhook_retry_claim_invalid_or_expired';
      return false;
    }
    $target=pay_api_001_webhook_active_target((int)$o['target_id'],$company,$now,$error);
    $cfg=$target?pay_api_001_webhook_runtime_configuration((int)$o['target_id'],$company,$now,$error):false;
    if(!$target||!$cfg){
      if($manage)cancel_transaction();
      return false;
    }
    if((int)$claim['webhook_delivery_policy_id']!==(int)$cfg['delivery_policy']['webhook_delivery_policy_id']||!hash_equals((string)$target['signing_key_ref_sha256'],
      (string)$cfg['signing_profile']['secret_ref_sha256'])){
      if($manage)cancel_transaction();
      $error='webhook_retry_configuration_mismatch';
      return false;
    }
    $dead=db_query('SELECT webhook_dead_letter_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_dead_letters WHERE webhook_outbox_id='
      .$outbox.' LIMIT 1 FOR UPDATE');
    $delivered=db_query('SELECT webhook_delivery_attempt_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts WHERE webhook_outbox_id='
      .$outbox.' AND outcome_code=\'delivered\' LIMIT 1 FOR UPDATE');
    if(!$dead||!$delivered||db_num_rows($dead)>0||db_num_rows($delivered)>0){
      if($manage)cancel_transaction();
      $error='webhook_retry_terminal_state';
      return false;
    }
    $attempt=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts WHERE webhook_outbox_id='
      .$outbox.' ORDER BY attempt_no DESC LIMIT 1 FOR UPDATE','could not lock PAY-API-001 retry predecessor attempt');
    if(!$attempt){
      if($manage)cancel_transaction();
      $error='webhook_retry_predecessor_attempt_missing';
      return false;
    }
    $decision=pay_api_001_webhook_retry_decision($attempt,$cfg['delivery_policy'],$t,$error);
    if($decision===false||$decision['action']!=='retry'||!$decision['due']){
      if($manage)cancel_transaction();
      $error=$error?:'webhook_retry_not_due_or_eligible';
      return false;
    }
    if(strcmp((string)$claim['claimed_at'],(string)$decision['eligible_at'])<0){
      if($manage)cancel_transaction();
      $error='webhook_retry_claim_predates_eligibility';
      return false;
    }
    $reservation=db_query('SELECT webhook_retry_dispatch_reservation_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_retry_dispatch_reservations WHERE webhook_outbox_id='
      .$outbox.' AND attempt_no='.(int)$decision['next_attempt_no'].' LIMIT 1 FOR UPDATE');
    $next_attempt=db_query('SELECT webhook_delivery_attempt_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts WHERE webhook_outbox_id='
      .$outbox.' AND attempt_no='.(int)$decision['next_attempt_no'].' LIMIT 1 FOR UPDATE');
    if(!$reservation||!$next_attempt||db_num_rows($reservation)>0||db_num_rows($next_attempt)>0){
      if($manage)cancel_transaction();
      $error='webhook_retry_already_reserved_or_attempted';
      return false;
    }
    if($manage)commit_transaction();return array('company_id'=>$company,'actor_id'=>$actor,'outbox'=>$o,'claim'=>$claim,'target'=>$target,'delivery_policy'=>$cfg['delivery_policy'],'tls_policy'=>$cfg['tls_policy'],'signing_profile'=>$cfg['signing_profile'],'previous_attempt'=>$attempt,'decision'=>$decision,'claim_token_sha256'=>$token,'loaded_at'=>$now,'unix_time'=>$t);
}

/** Append an immutable retry dispatch reservation before the irreversible network side effect. */
function pay_api_001_webhook_reserve_retry_dispatch(array $context,array $request,&$error=null)
{
    $error=null;
    $company=pay_api_001_uint_value($context['company_id']??null,true,4294967295);
    $actor=pay_api_001_positive_id($context['actor_id']??null);
    $outbox=pay_api_001_positive_id($context['outbox']['webhook_outbox_id']??null);
    $claim_id=pay_api_001_positive_id($context['claim']['webhook_claim_lease_id']??null);
    $prev_id=pay_api_001_positive_id($context['previous_attempt']['webhook_delivery_attempt_id']??null);
    $attempt_no=pay_api_001_uint_value($context['decision']['next_attempt_no']??null,true,10);
    $token=pay_api_001_webhook_claim_token($context['claim_token_sha256']??null);
    $session_actor=current_user_id_or_zero();
    $t=time();
    if($company===false||$actor===false||$outbox===false||$claim_id===false||$prev_id===false||$attempt_no===false||$attempt_no<2||
      $token===false||$t===false||$session_actor!==$actor||!pay_api_001_runtime_access('SA_HRM_EXECUTE_PAY_API')||!pay_api_001_webhook_delivery_runtime_enabled('retry')||
      !pay_api_001_webhook_curl_request_valid($request)||$request['webhook_outbox_id']!==$outbox||!hash_equals((string)($context['outbox']['payload_sha256']??''),
      (string)$request['payload_sha256'])||!hash_equals((string)($context['outbox']['queue_key_sha256']??''),(string)$request['queue_key_sha256'])||strtolower((string)($context['tls_policy']['destination_host']??''))!==$request['host']||(string)($context['tls_policy']['minimum_tls_version']??'')!==$request['minimum_tls_version']){
      $error='webhook_retry_reservation_input_invalid';
      return false;
    }
    if(!pay_api_001_runtime_require_company($company,$error))return false;
    $now=gmdate('Y-m-d H:i:s',$t);
    $manage=pay_api_001_runtime_manage_transaction();
    if($manage)begin_transaction();
    $claim=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_claim_leases WHERE webhook_claim_lease_id='
      .$claim_id.' AND webhook_outbox_id='.$outbox.' AND claim_token_sha256='.db_escape($token).' LIMIT 2 FOR UPDATE','could not relock PAY-API-001 retry claim');
    if(!$claim||(int)$claim['claimed_by']!==$actor||strcmp((string)$claim['expires_at'],$now)<=0){
      if($manage)cancel_transaction();
      $error='webhook_retry_reservation_claim_invalid';
      return false;
    }
    $current_target=pay_api_001_webhook_active_target((int)($context['target']['webhook_target_id']??0),$company,$now,$error);
    $current_cfg=$current_target?pay_api_001_webhook_runtime_configuration((int)$current_target['webhook_target_id'],$company,
      $now,$error):false;
    if(!$current_target||!$current_cfg||!hash_equals((string)($context['target']['target_sha256']??''),(string)$current_target['target_sha256'])||
      (int)($context['delivery_policy']['webhook_delivery_policy_id']??0)!==(int)$current_cfg['delivery_policy']['webhook_delivery_policy_id']||
      (int)($context['tls_policy']['webhook_egress_tls_policy_id']??0)!==(int)$current_cfg['tls_policy']['webhook_egress_tls_policy_id']||
      (int)($context['signing_profile']['webhook_signing_profile_id']??0)!==(int)$current_cfg['signing_profile']['webhook_signing_profile_id']||
      !hash_equals((string)($context['signing_profile']['secret_ref_sha256']??''),
      (string)$current_cfg['signing_profile']['secret_ref_sha256'])){
      if($manage)cancel_transaction();
      $error=$error?:'webhook_retry_reservation_configuration_changed';
      return false;
    }
    if((int)$claim['webhook_delivery_policy_id']!==(int)$current_cfg['delivery_policy']['webhook_delivery_policy_id']){
      if($manage)cancel_transaction();
      $error='webhook_retry_reservation_claim_policy_changed';
      return false;
    }
    $attempt=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts WHERE webhook_outbox_id='
      .$outbox.' ORDER BY attempt_no DESC LIMIT 1 FOR UPDATE','could not relock PAY-API-001 retry predecessor');
    if(!$attempt||(int)$attempt['webhook_delivery_attempt_id']!==$prev_id){
      if($manage)cancel_transaction();
      $error='webhook_retry_reservation_predecessor_changed';
      return false;
    }
    $decision=pay_api_001_webhook_retry_decision($attempt,$current_cfg['delivery_policy'],$t,$error);
    if($decision===false||$decision['action']!=='retry'||!$decision['due']||(int)$decision['next_attempt_no']!==$attempt_no||strcmp((string)$claim['claimed_at'],
      (string)$decision['eligible_at'])<0){
      if($manage)cancel_transaction();
      $error=$error?:'webhook_retry_reservation_not_due';
      return false;
    }
    $existing=db_query('SELECT webhook_retry_dispatch_reservation_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_retry_dispatch_reservations WHERE webhook_outbox_id='
      .$outbox.' AND attempt_no='.$attempt_no.' LIMIT 1 FOR UPDATE');
    $dead=db_query('SELECT webhook_dead_letter_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_dead_letters WHERE webhook_outbox_id='
      .$outbox.' LIMIT 1 FOR UPDATE');
    if(!$existing||!$dead||db_num_rows($existing)>0||db_num_rows($dead)>0){
      if($manage)cancel_transaction();
      $error='webhook_retry_reservation_terminal_or_existing';
      return false;
    }
    $replay=pay_api_001_provisioning_hash(array('webhook_outbox_id'=>$outbox,'previous_attempt_id'=>$prev_id,'webhook_claim_lease_id'=>$claim_id,
      'attempt_no'=>$attempt_no,'claim_token_sha256'=>$token,'request_sha256'=>$request['request_sha256'],'payload_sha256'=>$request['payload_sha256']));
    $reservation_sha=pay_api_001_provisioning_hash(array('replay_key_sha256'=>$replay,'eligible_at'=>$decision['eligible_at'],
      'reserved_by'=>$actor,'reserved_at'=>$now));
    if($replay===false||$reservation_sha===false){
      if($manage)cancel_transaction();
      $error='webhook_retry_reservation_hash_failed';
      return false;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_api_001_webhook_retry_dispatch_reservations (webhook_outbox_id,previous_attempt_id,webhook_claim_lease_id,attempt_no,eligible_at,request_sha256,replay_key_sha256,reservation_sha256,reserved_by,reserved_at,created_at) VALUES ('
      .$outbox.','.$prev_id.','.$claim_id.','.$attempt_no.','.db_escape($decision['eligible_at']).','.db_escape($request['request_sha256'])
      .','.db_escape($replay).','.db_escape($reservation_sha).','.$actor.','.db_escape($now).','.db_escape($now).')';
    if(!db_query($sql)){
      if($manage)cancel_transaction();
      $error='webhook_retry_reservation_insert_failed';
      return false;
    }
    $id=(int)db_insert_id();
    if($manage)commit_transaction();
    return array('webhook_retry_dispatch_reservation_id'=>$id,'attempt_no'=>$attempt_no,'replay_key_sha256'=>$replay,'eligible_at'=>$decision['eligible_at']);
}

/** Persist one retry attempt and optional minimized provider response against its immutable reservation. */
function pay_api_001_record_retry_webhook_delivery($company_id,$webhook_retry_dispatch_reservation_id,array $result,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $company=pay_api_001_uint_value($company_id,true,4294967295);
    $reservation_id=pay_api_001_positive_id($webhook_retry_dispatch_reservation_id);
    if($actor<=0||!pay_api_001_runtime_access('SA_HRM_EXECUTE_PAY_API')||$company===false||$reservation_id===false||!pay_api_001_webhook_delivery_runtime_enabled('retry')){
      $error='webhook_retry_record_access_or_version_denied';
      return false;
    }
    $evidence=pay_api_001_webhook_delivery_result_evidence($result,$error);
    if($evidence===false)return false;
    if(!pay_api_001_runtime_require_company($company,$error))return false;
    $now=pay_api_001_runtime_now();
    $manage=pay_api_001_runtime_manage_transaction();
    if($manage)begin_transaction();
    $r=pay_api_001_runtime_one('SELECT r.*,e.company_id FROM '.TB_PREF.'hrm_pay_api_001_webhook_retry_dispatch_reservations r INNER JOIN '
      .TB_PREF.'hrm_pay_api_001_webhook_outbox o ON o.webhook_outbox_id=r.webhook_outbox_id INNER JOIN '.TB_PREF.'hrm_pay_api_001_webhook_events e ON e.webhook_event_id=o.webhook_event_id WHERE r.webhook_retry_dispatch_reservation_id='
      .$reservation_id.' LIMIT 2 FOR UPDATE','could not lock PAY-API-001 retry reservation');
    if(!$r||(int)$r['company_id']!==$company||(int)$r['reserved_by']!==$actor){
      if($manage)cancel_transaction();
      $error='webhook_retry_record_scope_invalid';
      return false;
    }
    $existing=pay_api_001_runtime_one('SELECT * FROM '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts WHERE webhook_outbox_id='
      .(int)$r['webhook_outbox_id'].' AND attempt_no='.(int)$r['attempt_no'].' LIMIT 2 FOR UPDATE','could not read PAY-API-001 retry attempt replay');
    if($existing){
      if($manage)commit_transaction();
      return array('webhook_delivery_attempt_id'=>(int)$existing['webhook_delivery_attempt_id'],'webhook_provider_response_id'=>null,
        'classification'=>(string)$existing['outcome_code'],'http_status'=>$existing['http_status_code']===null?null:(int)$existing['http_status_code'],
        'replayed'=>true);
    }
    $response_sha=$evidence['definite_provider_response']?pay_api_001_provisioning_hash(array('webhook_outbox_id'=>(int)$r['webhook_outbox_id'],
      'attempt_no'=>(int)$r['attempt_no'],'http_status_code'=>$evidence['http_status_code'],'response_headers_sha256'=>$evidence['response_headers_sha256'],
      'response_body_sha256'=>$evidence['response_body_sha256'],'response_body_bytes'=>$evidence['response_body_bytes'],'response_content_type_sha256'=>$evidence['response_content_type_sha256'])):null;
    $attempt_sha=pay_api_001_provisioning_hash(array('webhook_outbox_id'=>(int)$r['webhook_outbox_id'],'attempt_no'=>(int)$r['attempt_no'],
      'retry_reservation_sha256'=>(string)$r['reservation_sha256'],'outcome_code'=>$evidence['outcome_code'],'http_status_code'=>$evidence['http_status_code'],
      'response_sha256'=>$response_sha,'error_code'=>$evidence['error_code'],'attempted_by'=>$actor,'attempted_at'=>$now));
    if($attempt_sha===false||($evidence['definite_provider_response']&&$response_sha===false)){
      if($manage)cancel_transaction();
      $error='webhook_retry_evidence_hash_failed';
      return false;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_api_001_webhook_delivery_attempts (webhook_outbox_id,attempt_no,outcome_code,http_status_code,provider_reference_sha256,response_sha256,error_code,attempt_sha256,attempted_by,attempted_at,created_at) VALUES ('
      .(int)$r['webhook_outbox_id'].','.(int)$r['attempt_no'].','.db_escape($evidence['outcome_code']).','.($evidence['http_status_code']===null?'NULL':(int)$evidence['http_status_code'])
      .',NULL,'.($response_sha===null?'NULL':db_escape($response_sha)).','.($evidence['error_code']===null?'NULL':db_escape($evidence['error_code']))
      .','.db_escape($attempt_sha).','.$actor.','.db_escape($now).','.db_escape($now).')';
    if(!db_query($sql)){
      if($manage)cancel_transaction();
      $error='webhook_retry_attempt_insert_failed';
      return false;
    }
    $attempt_id=(int)db_insert_id();
    $response_id=null;
    if($evidence['definite_provider_response']){
      $sql='INSERT INTO '.TB_PREF.'hrm_pay_api_001_webhook_provider_responses (webhook_delivery_attempt_id,http_status_code,provider_reference_sha256,response_headers_sha256,response_body_sha256,response_body_bytes,response_sha256,recorded_at,created_at) VALUES ('
        .$attempt_id.','.(int)$evidence['http_status_code'].',NULL,'.db_escape($evidence['response_headers_sha256']).','.db_escape($evidence['response_body_sha256'])
        .','.(int)$evidence['response_body_bytes'].','.db_escape($response_sha).','.db_escape($now).','.db_escape($now).')';
      if(!db_query($sql)){
        if($manage)cancel_transaction();
        $error='webhook_retry_provider_response_insert_failed';
        return false;
      }
      $response_id=(int)db_insert_id();
    }
    if($manage)commit_transaction();return array('webhook_delivery_attempt_id'=>$attempt_id,'webhook_provider_response_id'=>$response_id,'classification'=>$evidence['outcome_code'],'http_status'=>$evidence['http_status_code'],'replayed'=>false);
}

/** Execute exactly one due claim-bound retry; never loops, sleeps, reprocesses a dead letter, or receives inbound webhooks. */
function pay_api_001_retry_claimed_webhook_outbox($company_id,$webhook_outbox_id,$claim_token_sha256,$endpoint_resolver,$secret_resolver,&$error=null)
{
    $error=null;
    if(!is_callable($endpoint_resolver)||!is_callable($secret_resolver)||!pay_api_001_webhook_delivery_runtime_enabled('retry')){
      $error='webhook_retry_executor_input_or_version_denied';
      return false;
    }
    if(!pay_api_001_runtime_manage_transaction()){
      $error='webhook_retry_outer_transaction_denied';
      return false;
    }
    $t=time();
    $context=pay_api_001_webhook_claimed_retry_context($company_id,$webhook_outbox_id,$claim_token_sha256,$t,$error);
    if($context===false)return false;
    $endpoint=pay_api_001_webhook_resolve_endpoint($context['target'],$endpoint_resolver,$error);
    if($endpoint===false)return false;
    $secret_ref=array('company_id'=>$context['company_id'],'ref_kind'=>(string)$context['signing_profile']['ref_kind'],'provider_key'=>(string)$context['signing_profile']['provider_key'],
      'provider_reference_sha256'=>(string)$context['signing_profile']['provider_reference_sha256'],'secret_ref_sha256'=>(string)$context['signing_profile']['secret_ref_sha256']);
    $secret=pay_api_001_webhook_resolve_signing_secret($secret_ref,$secret_resolver,$error);
    if($secret===false)return false;
    $delivery=array('webhook_outbox_id'=>(int)$context['outbox']['webhook_outbox_id'],'event_type'=>(string)$context['outbox']['event_type'],
      'payload_json'=>(string)$context['outbox']['payload_json'],'payload_sha256'=>(string)$context['outbox']['payload_sha256'],
      'queue_key_sha256'=>(string)$context['outbox']['queue_key_sha256']);
    $t=time();
    $request=pay_api_001_webhook_signed_request($delivery,$context['tls_policy'],$context['signing_profile'],$context['target'],
      $endpoint,$secret,$t,$error);
    $secret='';
    if($request===false)return false;
    $reservation=pay_api_001_webhook_reserve_retry_dispatch($context,$request,$error);
    if($reservation===false)return false;
    $result=pay_api_001_webhook_curl_transport($request);
    if(!is_array($result)){
      $error='webhook_retry_transport_result_invalid';
      return false;
    }
    $persist=pay_api_001_record_retry_webhook_delivery($context['company_id'],$reservation['webhook_retry_dispatch_reservation_id'],
      $result,$error);
    if($persist===false){
      $error='webhook_retry_evidence_persistence_failed_after_dispatch_reservation'.($error?':'.$error:'');
      return false;
    }
    $decision_error=null;
    $decision=pay_api_001_finalize_webhook_retry_state($context['company_id'],$request['webhook_outbox_id'],null,$decision_error);
    if($decision===false){
      $error='webhook_retry_post_attempt_decision_failed'.($decision_error?':'.$decision_error:'');
      return false;
    }
    return array('webhook_retry_dispatch_reservation_id'=>$reservation['webhook_retry_dispatch_reservation_id'],'webhook_delivery_attempt_id'=>$persist['webhook_delivery_attempt_id'],
      'webhook_provider_response_id'=>$persist['webhook_provider_response_id'],'attempt_no'=>$reservation['attempt_no'],'classification'=>$persist['classification'],
      'http_status'=>$persist['http_status'],'post_attempt_action'=>$decision['action'],'next_eligible_at'=>$decision['action']==='retry'?$decision['eligible_at']:null,
      'reprocess_executed'=>false);
}
?>
