<?php
/** HRM-BEN-001 enrollment, dependant-consent and life-event commands. Life events that need approval are decided in the shared approval workflow. */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once(dirname(__FILE__).'/hrm_benefit_plan_db.inc');
function hrm_ben_001_record_consent(array $x,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	foreach(array('assignment_id','as_of','purpose_code','decision_token','effective_from','evidence_sha256') as $k)if(!isset($x[$k])){
		$error='consent_field_missing';
		return false;
	}
	$scope=hrm_ben_001_resolve_assignment_scope((int)$x['assignment_id'],$x['as_of'],false,$error);
	$d=empty($x['dependent_id'])?null:(int)$x['dependent_id'];
	$from=hrm_ben_001_date($x['effective_from']);
	$to=empty($x['effective_to'])?null:hrm_ben_001_date($x['effective_to']);
	if($a<=0||!current_user_has_access('SA_HRM_MANAGE_BENEFIT_PRIVATE')||$scope===false||parse_reference_token($x['purpose_code'],64)===false||!in_array($x['decision_token'],
		array('granted','withdrawn'),true)||$from===false||($to!==null&&($to===false||$to<$from))||hrm_ben_001_sha256($x['evidence_sha256'])===false){
		$error=$error?:'consent_invalid_or_unauthorized';
		return false;
	}
	if($d!==null&&hrm_ben_001_resolve_dependent($d,$scope,false,$error)===false)return false;
	$pred=empty($x['predecessor_consent_id'])?null:(int)$x['predecessor_consent_id'];
	$p=array('worker_id'=>$scope['worker_id'],'dependent_id'=>$d,'purpose_code'=>$x['purpose_code'],'decision_token'=>$x['decision_token'],
		'effective_from'=>$from,'effective_to'=>$to,'evidence_sha256'=>strtolower($x['evidence_sha256']),'predecessor_consent_id'=>$pred);
	$sha=hrm_ben_001_hash($p);
	begin_transaction();
	if($pred!==null){
		$q=db_query('SELECT worker_id,dependent_id,effective_from FROM '.TB_PREF.'hrm_ben_consents WHERE consent_id='.$pred.' LIMIT 2 FOR UPDATE');
		$old=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
		if(!$old||(int)$old['worker_id']!==$scope['worker_id']||(int)$old['dependent_id']!==(int)$d||$from<=(string)$old['effective_from']){
			cancel_transaction();
			$error='consent_predecessor_scope_or_order_mismatch';
			return false;
		}
	}
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_consents (worker_id,dependent_id,purpose_code,decision_token,effective_from,effective_to,evidence_sha256,predecessor_consent_id,consent_sha256,recorded_by) VALUES ('
		.$scope['worker_id'].','.($d===null?'NULL':$d).','.db_escape($p['purpose_code']).','.db_escape($p['decision_token']).','
		.db_escape($from).','.($to===null?'NULL':db_escape($to)).','.db_escape($p['evidence_sha256']).','.($pred===null?'NULL':$pred)
		.','.db_escape($sha).','.$a.')';
	$id=hrm_ben_001_insert_idempotent('hrm_ben_consents','consent_id','consent_sha256',$sha,$sql,$error);
	if($id===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('consent_id'=>$id,'consent_sha256'=>$sha);
}
function hrm_ben_001_enroll(array $x,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	foreach(array('assignment_id','plan_id','effective_from','window_id','enrollment_state','qualifying_basis_code','election_evidence_sha256',
		'idempotency_key') as $k)if(!isset($x[$k])){
		$error='enrollment_field_missing';
		return false;
	}
	$d=hrm_ben_001_date($x['effective_from']);
	$to=empty($x['effective_to'])?null:hrm_ben_001_date($x['effective_to']);
	$idem=parse_reference_token($x['idempotency_key'],160);
	if($a<=0||!current_user_has_access('SA_HRM_ENROLL_BENEFITS')||$d===false||($to!==null&&($to===false||$to<$d))||$idem===false||!in_array($x['enrollment_state'],
		array('enrolled','waived','terminated'),true)||parse_reference_token($x['qualifying_basis_code'],64)===false||hrm_ben_001_sha256($x['election_evidence_sha256'])===false){
		$error='enrollment_invalid_or_unauthorized';
		return false;
	}
	begin_transaction();
	$ih=hash('sha256',$idem);
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_ben_enrollments WHERE idempotency_hash='.db_escape($ih).' LIMIT 2 FOR UPDATE');
	if(!$q||db_num_rows($q)>1){
		cancel_transaction();
		$error='enrollment_idempotency_state_invalid';
		return false;
	}
	if(db_num_rows($q)===1){
		$old=db_fetch_assoc($q);
		if((int)$old['assignment_id']!==(int)$x['assignment_id']||(int)$old['plan_id']!==(int)$x['plan_id']||(string)$old['effective_from']!==$d||(string)$old['enrollment_state']!==(string)$x['enrollment_state']){
			cancel_transaction();
			$error='enrollment_replay_mismatch';
			return false;
		}
		commit_transaction();
		return $old;
	}
	$scope=hrm_ben_001_resolve_assignment_scope((int)$x['assignment_id'],$d,true,$error);
	$pv=$scope?hrm_ben_001_resolve_plan_version((int)$x['plan_id'],$d,true,$error):false;
	if(!$scope||!$pv){
		cancel_transaction();
		return false;
	}
	if((int)$pv['legal_entity_id']!==$scope['legal_entity_id']){
		cancel_transaction();
		$error='plan_legal_entity_scope_denied';
		return false;
	}
	$elig=hrm_ben_001_resolve_eligibility($scope,(int)$pv['plan_version_id'],$d,true,$error);
	if(!$elig){
		cancel_transaction();
		return false;
	}
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_ben_enrollment_windows WHERE window_id='.(int)$x['window_id'].' AND plan_version_id='
		.(int)$pv['plan_version_id'].' LIMIT 2 FOR UPDATE');
	$win=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$win||$d<$win['window_start']||$d>$win['window_end']||$win['qualifying_basis_code']!==$x['qualifying_basis_code']){
		cancel_transaction();
		$error='enrollment_window_denied';
		return false;
	}
	$pred=empty($x['predecessor_enrollment_id'])?null:(int)$x['predecessor_enrollment_id'];
	$q=db_query('SELECT enrollment_id,effective_from,enrollment_state FROM '.TB_PREF.'hrm_ben_enrollments WHERE worker_id='.$scope['worker_id']
		.' AND plan_id='.(int)$x['plan_id'].' ORDER BY effective_from DESC,enrollment_id DESC LIMIT 1 FOR UPDATE');
	$latest=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(($latest===false&&$pred!==null)||($latest!==false&&$pred!==(int)$latest['enrollment_id'])){
		cancel_transaction();
		$error='duplicate_or_stale_enrollment_predecessor';
		return false;
	}
	if($latest!==false&&$d<=(string)$latest['effective_from']){
		cancel_transaction();
		$error='enrollment_effective_order_invalid';
		return false;
	}
	$p=array('worker_id'=>$scope['worker_id'],'employment_id'=>$scope['employment_id'],'assignment_id'=>$scope['assignment_id'],
		'legal_entity_id'=>$scope['legal_entity_id'],'plan_id'=>(int)$x['plan_id'],'plan_version_id'=>(int)$pv['plan_version_id'],
		'eligibility_version_id'=>(int)$elig['eligibility_version_id'],'window_id'=>(int)$win['window_id'],'enrollment_state'=>$x['enrollment_state'],
		'effective_from'=>$d,'effective_to'=>$to,'qualifying_basis_code'=>$x['qualifying_basis_code'],'election_evidence_sha256'=>strtolower($x['election_evidence_sha256']),
		'predecessor_enrollment_id'=>$pred,'idempotency_hash'=>$ih);
	$sha=hrm_ben_001_hash($p);
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_enrollments (worker_id,employment_id,assignment_id,legal_entity_id,plan_id,plan_version_id,eligibility_version_id,window_id,enrollment_state,effective_from,effective_to,qualifying_basis_code,election_evidence_sha256,predecessor_enrollment_id,idempotency_hash,enrollment_sha256,recorded_by) VALUES ('
		.$p['worker_id'].','.$p['employment_id'].','.$p['assignment_id'].','.$p['legal_entity_id'].','.$p['plan_id'].','.$p['plan_version_id']
		.','.$p['eligibility_version_id'].','.$p['window_id'].','.db_escape($p['enrollment_state']).','.db_escape($d).','.($to===null?'NULL':db_escape($to))
		.','.db_escape($p['qualifying_basis_code']).','.db_escape($p['election_evidence_sha256']).','.($pred===null?'NULL':$pred)
		.','.db_escape($ih).','.db_escape($sha).','.$a.')';
	if(!db_query($sql)){
		cancel_transaction();
		$error='enrollment_insert_failed';
		return false;
	}
	$id=(int)db_insert_id();
	commit_transaction();
	return array('enrollment_id'=>$id,'enrollment_sha256'=>$sha);
}
function hrm_ben_001_bind_dependent(array $x,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	foreach(array('enrollment_id','dependent_id','consent_id','coverage_relation_code','privacy_classification','effective_from',
		'relationship_evidence_sha256') as $k)if(!isset($x[$k])){
		$error='dependent_binding_field_missing';
		return false;
	}
	$from=hrm_ben_001_date($x['effective_from']);
	$to=empty($x['effective_to'])?null:hrm_ben_001_date($x['effective_to']);
	if($a<=0||!current_user_has_access('SA_HRM_MANAGE_BENEFIT_PRIVATE')||$from===false||($to!==null&&($to===false||$to<$from))||parse_reference_token($x['coverage_relation_code'],
		64)===false||!in_array($x['privacy_classification'],array('restricted','sensitive'),true)||hrm_ben_001_sha256($x['relationship_evidence_sha256'])===false){
		$error='dependent_binding_invalid_or_unauthorized';
		return false;
	}
	begin_transaction();
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_ben_enrollments WHERE enrollment_id='.(int)$x['enrollment_id'].' LIMIT 2 FOR UPDATE');
	$e=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$e){
		cancel_transaction();
		$error='enrollment_missing';
		return false;
	}
	$scope=hrm_ben_001_resolve_assignment_scope((int)$e['assignment_id'],$from,true,$error);
	if(!$scope||(int)$scope['worker_id']!==(int)$e['worker_id']||(int)$scope['legal_entity_id']!==(int)$e['legal_entity_id']||hrm_ben_001_resolve_dependent((int)$x['dependent_id'],
		$scope,true,$error)===false){
		cancel_transaction();
		return false;
	}
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_ben_consents WHERE consent_id='.(int)$x['consent_id'].' AND worker_id='.(int)$e['worker_id']
		.' AND dependent_id='.(int)$x['dependent_id'].' AND decision_token=\'granted\' AND effective_from<='.db_escape($from).' AND (effective_to IS NULL OR effective_to>='
		.db_escape($from).') LIMIT 2 FOR UPDATE');
	$c=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$c){
		cancel_transaction();
		$error='dependent_consent_missing_or_withdrawn';
		return false;
	}
	$p=array('enrollment_id'=>(int)$x['enrollment_id'],'dependent_id'=>(int)$x['dependent_id'],'consent_id'=>(int)$x['consent_id'],
		'coverage_relation_code'=>$x['coverage_relation_code'],'privacy_classification'=>$x['privacy_classification'],'effective_from'=>$from,
		'effective_to'=>$to,'relationship_evidence_sha256'=>strtolower($x['relationship_evidence_sha256']));
	$sha=hrm_ben_001_hash($p);
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_enrollment_dependants (enrollment_id,dependent_id,consent_id,coverage_relation_code,privacy_classification,effective_from,effective_to,relationship_evidence_sha256,binding_sha256,recorded_by) VALUES ('
		.$p['enrollment_id'].','.$p['dependent_id'].','.$p['consent_id'].','.db_escape($p['coverage_relation_code']).','.db_escape($p['privacy_classification'])
		.','.db_escape($from).','.($to===null?'NULL':db_escape($to)).','.db_escape($p['relationship_evidence_sha256']).','.db_escape($sha)
		.','.$a.')';
	$id=hrm_ben_001_insert_idempotent('hrm_ben_enrollment_dependants','enrollment_dependant_id','binding_sha256',$sha,$sql,$error);
	if($id===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('enrollment_dependant_id'=>$id,'binding_sha256'=>$sha);
}
/**
 * Reason why a new version of a life event type does not fit the versions of its plan, or null.
 *
 * The first version of an event type of a plan has no predecessor. Every later one names the version it follows, starts
 * after it, and is its only successor. Call it inside the transaction that adds the version: the plan stays locked.
 *
 * @param array $version Checked values of the new version
 * @return string|null Reason code
 */
function hrm_ben_001_life_event_type_lineage_refusal(array $version){
	$q=db_query('SELECT v.plan_id FROM '.TB_PREF.'hrm_ben_plan_versions v INNER JOIN '.TB_PREF.'hrm_ben_plans p ON p.plan_id=v.plan_id WHERE v.plan_version_id='
		.(int)$version['plan_version_id'].' FOR UPDATE');
	$plan=$q?db_fetch_assoc($q):false;
	if(!$plan)
		return 'life_event_type_plan_missing';
	$types='SELECT t.life_event_type_version_id,t.effective_from FROM '.TB_PREF.'hrm_ben_life_event_type_versions t INNER JOIN '.TB_PREF
		.'hrm_ben_plan_versions v ON v.plan_version_id=t.plan_version_id WHERE v.plan_id='.(int)$plan['plan_id'].' AND t.event_type_code='
		.db_escape($version['event_type_code']);
	$predecessor=$version['predecessor_event_type_version_id'];
	if($predecessor===null){
		$q=db_query($types.' LIMIT 1 FOR UPDATE');
		return $q&&db_num_rows($q)===0?null:'life_event_type_predecessor_required';
	}
	$q=db_query($types.' AND t.life_event_type_version_id='.(int)$predecessor.' FOR UPDATE');
	$row=$q?db_fetch_assoc($q):false;
	if(!$row||$row['effective_from']>=$version['effective_from'])
		return 'life_event_type_predecessor_invalid';
	$q=db_query('SELECT 1 FROM '.TB_PREF.'hrm_ben_life_event_type_versions WHERE predecessor_event_type_version_id='.(int)$predecessor.' FOR UPDATE');
	return $q&&db_num_rows($q)===0?null:'life_event_type_predecessor_superseded';
}
function hrm_ben_001_append_life_event_type(array $x,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	foreach(array('plan_version_id','event_type_code','effective_from','approval_required','configuration_sha256') as $k)if(!isset($x[$k])){
		$error='life_event_type_field_missing';
		return false;
	}
	$from=hrm_ben_001_date($x['effective_from']);
	$to=empty($x['effective_to'])?null:hrm_ben_001_date($x['effective_to']);
	if($a<=0||!current_user_has_access('SA_HRM_MANAGE_BENEFITS')||parse_reference_token($x['event_type_code'],64)===false||$from===false||($to!==null&&($to===false||$to<$from))||!in_array((int)$x['approval_required'],
		array(0,1),true)||hrm_ben_001_sha256($x['configuration_sha256'])===false){
		$error='life_event_type_invalid_or_unauthorized';
		return false;
	}
	$pred=empty($x['predecessor_event_type_version_id'])?null:(int)$x['predecessor_event_type_version_id'];
	$p=array('plan_version_id'=>(int)$x['plan_version_id'],'event_type_code'=>$x['event_type_code'],'effective_from'=>$from,
		'effective_to'=>$to,'approval_required'=>(int)$x['approval_required'],'configuration_sha256'=>strtolower($x['configuration_sha256']),
		'predecessor_event_type_version_id'=>$pred);
	$sha=hrm_ben_001_hash($p);
	begin_transaction();
	// The same entry sent again returns the saved version, so only a new one is checked.
	$q=db_query('SELECT 1 FROM '.TB_PREF.'hrm_ben_life_event_type_versions WHERE event_type_sha256='.db_escape($sha).' FOR UPDATE');
	$error=!$q?'idempotency_state_invalid':(db_num_rows($q)?null:hrm_ben_001_life_event_type_lineage_refusal($p));
	if($error!==null){
		cancel_transaction();
		return false;
	}
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_life_event_type_versions (plan_version_id,event_type_code,effective_from,effective_to,approval_required,configuration_sha256,predecessor_event_type_version_id,event_type_sha256,created_by) VALUES ('
		.$p['plan_version_id'].','.db_escape($p['event_type_code']).','.db_escape($from).','.($to===null?'NULL':db_escape($to))
		.','.$p['approval_required'].','.db_escape($p['configuration_sha256']).','.($pred===null?'NULL':$pred).','.db_escape($sha)
		.','.$a.')';
	$id=hrm_ben_001_insert_idempotent('hrm_ben_life_event_type_versions','life_event_type_version_id','event_type_sha256',$sha,
		$sql,$error);
	if($id===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('life_event_type_version_id'=>$id,'event_type_sha256'=>$sha);
}
function hrm_ben_001_request_life_event(array $x,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	foreach(array('assignment_id','life_event_type_version_id','occurrence_date','effective_date','event_evidence_sha256','idempotency_key') as $k)if(!isset($x[$k])){
		$error='life_event_field_missing';
		return false;
	}
	$occ=hrm_ben_001_date($x['occurrence_date']);
	$eff=hrm_ben_001_date($x['effective_date']);
	$idem=parse_reference_token($x['idempotency_key'],160);
	if($a<=0||!current_user_has_access('SA_HRM_ENROLL_BENEFITS')||$occ===false||$eff===false||$idem===false||hrm_ben_001_sha256($x['event_evidence_sha256'])===false){
		$error='life_event_invalid_or_unauthorized';
		return false;
	}
	begin_transaction();
	$scope=hrm_ben_001_resolve_assignment_scope((int)$x['assignment_id'],$eff,true,$error);
	if(!$scope){
		cancel_transaction();
		return false;
	}
	$q=db_query('SELECT t.*,p.plan_id,b.legal_entity_id FROM '.TB_PREF.'hrm_ben_life_event_type_versions t INNER JOIN '.TB_PREF
		.'hrm_ben_plan_versions p ON p.plan_version_id=t.plan_version_id INNER JOIN '.TB_PREF.'hrm_ben_plans b ON b.plan_id=p.plan_id WHERE t.life_event_type_version_id='
		.(int)$x['life_event_type_version_id'].' AND t.effective_from<='.db_escape($eff).' AND (t.effective_to IS NULL OR t.effective_to>='
		.db_escape($eff).') LIMIT 2 FOR UPDATE');
	$t=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$t||(int)$t['legal_entity_id']!==$scope['legal_entity_id']){
		cancel_transaction();
		$error='life_event_type_missing_or_scope_denied';
		return false;
	}
	$needs_approval=(int)$t['approval_required']===1;
	if($needs_approval&&!(defined('ST_HRM_BENEFIT_LIFE_EVENT')&&function_exists('approval_workflow_needs_checker')
		&&approval_workflow_needs_checker(ST_HRM_BENEFIT_LIFE_EVENT))){
		cancel_transaction();
		$error='life_event_workflow_missing';
		return false;
	}
	foreach(array('enrollment_before_id','enrollment_after_id') as $k)if(!empty($x[$k])){
		$q=db_query('SELECT worker_id,legal_entity_id,plan_id FROM '.TB_PREF.'hrm_ben_enrollments WHERE enrollment_id='.(int)$x[$k]
			.' LIMIT 2 FOR UPDATE');
		$z=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
		if(!$z||(int)$z['worker_id']!==$scope['worker_id']||(int)$z['legal_entity_id']!==$scope['legal_entity_id']||(int)$z['plan_id']!==(int)$t['plan_id']){
			cancel_transaction();
			$error='life_event_enrollment_scope_denied';
			return false;
		}
	}
	$ih=hash('sha256',$idem);
	$p=array('worker_id'=>$scope['worker_id'],'employment_id'=>$scope['employment_id'],'assignment_id'=>$scope['assignment_id'],
		'legal_entity_id'=>$scope['legal_entity_id'],'life_event_type_version_id'=>(int)$x['life_event_type_version_id'],'enrollment_before_id'=>empty($x['enrollment_before_id'])?null:(int)$x['enrollment_before_id'],
		'enrollment_after_id'=>empty($x['enrollment_after_id'])?null:(int)$x['enrollment_after_id'],'occurrence_date'=>$occ,'effective_date'=>$eff,
		'event_evidence_sha256'=>strtolower($x['event_evidence_sha256']),'idempotency_hash'=>$ih,'requested_by'=>$a);
	$sha=hrm_ben_001_hash($p);
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_life_event_requests (worker_id,employment_id,assignment_id,legal_entity_id,life_event_type_version_id,enrollment_before_id,enrollment_after_id,occurrence_date,effective_date,event_evidence_sha256,idempotency_hash,request_sha256,requested_by) VALUES ('
		.$p['worker_id'].','.$p['employment_id'].','.$p['assignment_id'].','.$p['legal_entity_id'].','.$p['life_event_type_version_id']
		.','.($p['enrollment_before_id']===null?'NULL':$p['enrollment_before_id']).','.($p['enrollment_after_id']===null?'NULL':$p['enrollment_after_id'])
		.','.db_escape($occ).','.db_escape($eff).','.db_escape($p['event_evidence_sha256']).','.db_escape($ih).','.db_escape($sha)
		.','.$a.')';
	$id=hrm_ben_001_insert_idempotent('hrm_ben_life_event_requests','life_event_request_id','request_sha256',$sha,$sql,$error);
	if($id===false){
		cancel_transaction();
		return false;
	}
	$approval=$needs_approval?benefit_life_event_submit($id,$sha,$error):array('approval_draft_id'=>0,'status'=>'not_required');
	if($approval===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('life_event_request_id'=>$id,'request_sha256'=>$sha,'approval_required'=>(int)$t['approval_required'],
		'approval_draft_id'=>$approval['approval_draft_id'],'approval_status'=>$approval['status']);
}
/**
 * Evidence digest that binds a life-event review to the shared approval draft that decided it.
 *
 * @param int $draft_id Shared approval draft id
 * @param string $request_sha256 Digest of the decided life-event request
 * @return string SHA-256 hex digest
 */
function benefit_life_event_approval_evidence($draft_id,$request_sha256){
	return hrm_ben_001_hash(array('trans_type'=>(int)ST_HRM_BENEFIT_LIFE_EVENT,'approval_draft_id'=>(int)$draft_id,
		'request_sha256'=>(string)$request_sha256));
}
/**
 * Submit one life-event request whose type needs approval to the shared approval workflow, once. A request reviewed
 * before the shared workflow took over keeps that decision; an open (pending, delegated or approved) draft is returned
 * as it is; after a rejected or cancelled draft the request can be submitted again. Runs inside the caller's
 * transaction.
 *
 * @param int $request_id Life-event request id
 * @param string $request_sha256 Digest of that request
 * @param string|null $error Failure token
 * @return array|false approval_draft_id and status (pending, approved or decided), or false
 */
function benefit_life_event_submit($request_id,$request_sha256,&$error=null){
	$error=null;
	$q=db_query('SELECT life_event_review_id FROM '.TB_PREF.'hrm_ben_life_event_reviews WHERE life_event_request_id='.(int)$request_id
		.' LIMIT 1 FOR UPDATE');
	if(!$q){
		$error='life_event_review_state_invalid';
		return false;
	}
	if(db_num_rows($q)===1)
		return array('approval_draft_id'=>0,'status'=>'decided');
	$q=db_query('SELECT id,status,draft_data FROM '.TB_PREF.'approval_drafts WHERE trans_type='.(int)ST_HRM_BENEFIT_LIFE_EVENT
		.' AND status IN ('.APPROVAL_STATUS_PENDING.','.APPROVAL_STATUS_APPROVED.','.APPROVAL_STATUS_DELEGATED.') ORDER BY id FOR UPDATE');
	if(!$q){
		$error='life_event_draft_state_invalid';
		return false;
	}
	while($draft=db_fetch_assoc($q)){
		// Draft data is stored HTML-encoded by db_escape(); decode it as the approval engine does.
		$data=json_decode(html_entity_decode((string)$draft['draft_data'],ENT_QUOTES,'UTF-8'),true);
		if(is_array($data)&&isset($data['life_event_request_id'])&&(int)$data['life_event_request_id']===(int)$request_id)
			return array('approval_draft_id'=>(int)$draft['id'],
				'status'=>(int)$draft['status']===APPROVAL_STATUS_APPROVED?'approved':'pending');
	}
	$data=array('life_event_request_id'=>(int)$request_id,'request_sha256'=>(string)$request_sha256);
	$result=get_approval_workflow_service()->submit(ST_HRM_BENEFIT_LIFE_EVENT,$data,0,
		array('summary'=>sprintf(_('Benefit life event request %d'),(int)$request_id)));
	if(!is_array($result)||empty($result['draft_id'])||$result['status']!=='pending'){
		$error='life_event_submission_failed';
		return false;
	}
	return array('approval_draft_id'=>(int)$result['draft_id'],'status'=>'pending');
}
/**
 * Shared-workflow executor of a benefit life-event approval. On final approval it records the approved review of the
 * request, with the final approver as reviewer; the requester can never review it. Executing the life event stays a
 * separate step for a third user. Runs inside the approval transaction.
 *
 * @param array $draft_data Draft payload: life_event_request_id and request_sha256
 * @param int $reserved_trans_no Reserved approval number (not used)
 * @param int $draft_id Shared approval draft id
 * @return int|false Life-event review id, or false to refuse the approval
 */
function execute_approved_benefit_life_event($draft_data,$reserved_trans_no,$draft_id){
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_REVIEW_BENEFITS')||!is_array($draft_data)||empty($draft_data['life_event_request_id'])
		||!isset($draft_data['request_sha256']))
		return false;
	$q=db_query('SELECT r.life_event_request_id,r.request_sha256,r.requested_by,t.approval_required FROM '.TB_PREF
		.'hrm_ben_life_event_requests r INNER JOIN '.TB_PREF.'hrm_ben_life_event_type_versions t ON t.life_event_type_version_id='
		.'r.life_event_type_version_id WHERE r.life_event_request_id='.(int)$draft_data['life_event_request_id'].' LIMIT 2 FOR UPDATE');
	$r=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$r||(int)$r['approval_required']!==1||$actor===(int)$r['requested_by']||!hash_equals((string)$r['request_sha256'],
		(string)$draft_data['request_sha256']))
		return false;
	$evidence=benefit_life_event_approval_evidence($draft_id,$r['request_sha256']);
	$p=array('life_event_request_id'=>(int)$r['life_event_request_id'],'request_sha256'=>$r['request_sha256'],'decision_token'=>'approved',
		'evidence_sha256'=>$evidence,'reviewed_by'=>$actor);
	$sha=hrm_ben_001_hash($p);
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_life_event_reviews (life_event_request_id,request_sha256,decision_token,evidence_sha256,'
		.'review_sha256,reviewed_by) VALUES ('.(int)$r['life_event_request_id'].','.db_escape($r['request_sha256']).",'approved',"
		.db_escape($evidence).','.db_escape($sha).','.$actor.')';
	$error=null;
	return hrm_ben_001_insert_idempotent('hrm_ben_life_event_reviews','life_event_review_id','review_sha256',$sha,$sql,$error);
}
function hrm_ben_001_execute_life_event($request_id,&$error=null){
	$error=null;
	$a=current_user_id_or_zero();
	if($a<=0||!current_user_has_access('SA_HRM_EXECUTE_BENEFITS')){
		$error='life_event_execute_unauthorized';
		return false;
	}
	begin_transaction();
	$q=db_query('SELECT r.*,t.approval_required FROM '.TB_PREF.'hrm_ben_life_event_requests r INNER JOIN '.TB_PREF.'hrm_ben_life_event_type_versions t ON t.life_event_type_version_id=r.life_event_type_version_id WHERE r.life_event_request_id='
		.(int)$request_id.' LIMIT 2 FOR UPDATE');
	$r=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$r){
		cancel_transaction();
		$error='life_event_request_missing';
		return false;
	}
	if($a===(int)$r['requested_by']){
		cancel_transaction();
		$error='distinct_life_event_executor_required';
		return false;
	}
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_ben_life_events WHERE life_event_request_id='.(int)$request_id.' LIMIT 2 FOR UPDATE');
	if(!$q||db_num_rows($q)>1){
		cancel_transaction();
		$error='life_event_receipt_state_invalid';
		return false;
	}
	if(db_num_rows($q)===1){
		$old=db_fetch_assoc($q);
		commit_transaction();
		return $old;
	}
	$review=null;
	if((int)$r['approval_required']===1){
		$q=db_query('SELECT * FROM '.TB_PREF.'hrm_ben_life_event_reviews WHERE life_event_request_id='.(int)$request_id.' LIMIT 2 FOR UPDATE');
		$review=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
		if(!$review||$review['decision_token']!=='approved'||$a===(int)$review['reviewed_by']||!hash_equals($r['request_sha256'],
			$review['request_sha256'])){
			cancel_transaction();
			$error='approved_independent_life_event_review_required';
			return false;
		}
	}
	$rid=$review?(int)$review['life_event_review_id']:null;
	$rsha=$review?$review['review_sha256']:null;
	$p=array('life_event_request_id'=>(int)$request_id,'life_event_review_id'=>$rid,'worker_id'=>(int)$r['worker_id'],'employment_id'=>(int)$r['employment_id'],
		'assignment_id'=>(int)$r['assignment_id'],'legal_entity_id'=>(int)$r['legal_entity_id'],'life_event_type_version_id'=>(int)$r['life_event_type_version_id'],
		'enrollment_before_id'=>empty($r['enrollment_before_id'])?null:(int)$r['enrollment_before_id'],'enrollment_after_id'=>empty($r['enrollment_after_id'])?null:(int)$r['enrollment_after_id'],
		'occurrence_date'=>$r['occurrence_date'],'effective_date'=>$r['effective_date'],'event_evidence_sha256'=>$r['event_evidence_sha256'],
		'request_sha256'=>$r['request_sha256'],'review_sha256'=>$rsha,'executed_by'=>$a);
	$sha=hrm_ben_001_hash($p);
	$sql='INSERT INTO '.TB_PREF.'hrm_ben_life_events (life_event_request_id,life_event_review_id,worker_id,employment_id,assignment_id,legal_entity_id,life_event_type_version_id,enrollment_before_id,enrollment_after_id,occurrence_date,effective_date,event_evidence_sha256,request_sha256,review_sha256,life_event_sha256,executed_by) VALUES ('
		.(int)$request_id.','.($rid===null?'NULL':$rid).','.$p['worker_id'].','.$p['employment_id'].','.$p['assignment_id'].','
		.$p['legal_entity_id'].','.$p['life_event_type_version_id'].','.($p['enrollment_before_id']===null?'NULL':$p['enrollment_before_id'])
		.','.($p['enrollment_after_id']===null?'NULL':$p['enrollment_after_id']).','.db_escape($p['occurrence_date']).','.db_escape($p['effective_date'])
		.','.db_escape($p['event_evidence_sha256']).','.db_escape($p['request_sha256']).','.($rsha===null?'NULL':db_escape($rsha))
		.','.db_escape($sha).','.$a.')';
	if(!db_query($sql)){
		cancel_transaction();
		$error='life_event_receipt_insert_failed';
		return false;
	}
	$id=(int)db_insert_id();
	commit_transaction();
	return array('life_event_id'=>$id,'life_event_sha256'=>$sha);
}
?>
