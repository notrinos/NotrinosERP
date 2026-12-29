<?php
/** HRM-CMP-001 governed base compensation commands and PAY-CORE-003 handoff. */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once(dirname(__FILE__).'/../compensation/hrm_compensation_contract.inc');
include_once(dirname(__FILE__).'/hrm_compensation_legacy_guard_db.inc');
include_once(dirname(__FILE__).'/employee_salary_db.inc');
include_once(dirname(__FILE__).'/../hrm_constants.inc');
include_once(dirname(__FILE__).'/payroll_element_governance_db.inc');
include_once(dirname(__FILE__).'/hrm_time_governance_db.inc');

function hrm_cmp_001_tables_ready(){return db_table_exists('hrm_comp_salary_ranges')&&db_table_exists('hrm_comp_award_receipts')&&db_table_exists('hrm_comp_cutover_receipts');}
function hrm_cmp_001_insert_idempotent($table,$id_col,$sha_col,$sha,$sql,&$error){
	$q=db_query('SELECT '.$id_col.','.$sha_col.' FROM '.TB_PREF.$table.' WHERE '.$sha_col.'='.db_escape($sha).' LIMIT 2 FOR UPDATE');
	if(!$q||db_num_rows($q)>1){
		$error='idempotency_state_invalid';
		return false;
	}
	if(db_num_rows($q)===1){
		$r=db_fetch_assoc($q);
		return (int)$r[$id_col];
	}
	if(!db_query($sql,'could not append HRM-CMP-001 custody')){
		$error='insert_failed';
		return false;
	}
	return (int)db_insert_id();
}

/** Server-derived Worker/Employment/Assignment/Legal Entity scope; caller scope is never authoritative. */
function hrm_cmp_001_resolve_employee_scope($employee_id,$as_of,$for_update=false,&$error=null)
{
    $error=null;$date=hrm_cmp_001_date($as_of);$employee_id=trim((string)$employee_id);
    if($employee_id===''||strlen($employee_id)>20||$date===false){$error='employee_scope_invalid';return false;}
    $de=db_escape($date);$sql='SELECT m.worker_id,m.employee_id,m.employee_number,h.employment_id,h.legal_entity_id,a.assignment_id,a.grade_id,a.legacy_grade_id,a.legacy_position_id,e.personal_salary '
        .'FROM '.TB_PREF.'hrm_employee_worker_map m INNER JOIN '.TB_PREF.'hrm_employments h ON h.worker_id=m.worker_id INNER JOIN '.TB_PREF.'hrm_assignments a ON a.employment_id=h.employment_id INNER JOIN '.TB_PREF.'employees e ON e.employee_number=m.employee_number '
        .'WHERE m.employee_id='.db_escape($employee_id).' AND m.retired_at IS NULL AND (h.start_date IS NULL OR h.start_date<='.$de.') AND (h.end_date IS NULL OR h.end_date>='.$de.') AND (a.effective_from IS NULL OR a.effective_from<='.$de.') AND (a.effective_to IS NULL OR a.effective_to>='.$de.') AND a.primary_flag=1 LIMIT 2'.($for_update?' FOR UPDATE':'');
    $q=db_query($sql,'could not resolve HRM-CMP-001 employee scope');if(!$q||db_num_rows($q)!==1){$error='employee_scope_ambiguous_or_missing';return false;}$r=db_fetch_assoc($q);
    $cq=db_query('SELECT a.assignment_id FROM '.TB_PREF.'hrm_assignments a INNER JOIN '.TB_PREF.'hrm_employments h ON h.employment_id=a.employment_id WHERE h.worker_id='
      .(int)$r['worker_id'].' AND (h.start_date IS NULL OR h.start_date<='.$de.') AND (h.end_date IS NULL OR h.end_date>='
      .$de.') AND (a.effective_from IS NULL OR a.effective_from<='.$de.') AND (a.effective_to IS NULL OR a.effective_to>='
      .$de.') LIMIT 2'.($for_update?' FOR UPDATE':''));
    if(!$cq||db_num_rows($cq)!==1){
      $error='concurrent_assignment_compensation_ambiguous';
      return false;
    }
    foreach(array('worker_id','employee_number','employment_id','legal_entity_id','assignment_id') as $k)if((int)$r[$k]<=0){$error='employee_scope_incomplete';return false;}
    $grade=!empty($r['grade_id'])?(int)$r['grade_id']:(!empty($r['legacy_grade_id'])?(int)$r['legacy_grade_id']:0);if($grade<=0){$error='grade_scope_missing';return false;}
    return array('worker_id'=>(int)$r['worker_id'],'employee_id'=>(string)$r['employee_id'],'employee_number'=>(int)$r['employee_number'],
      'employment_id'=>(int)$r['employment_id'],'assignment_id'=>(int)$r['assignment_id'],'legal_entity_id'=>(int)$r['legal_entity_id'],
      'grade_id'=>$grade,'position_id'=>empty($r['legacy_position_id'])?0:(int)$r['legacy_position_id'],'personal_salary'=>(int)$r['personal_salary']);
}
/**
 * Pay element that holds the base salary: the active element of the category Basic Salary. With several of them, or with
 * none, the element with the code HRM_ELEM_BASIC counts.
 *
 * @param string|null $error Reason of a refusal
 * @return array|false
 */
function hrm_cmp_001_basic_element(&$error=null){
	$error=null;
	$q=db_query("SELECT element_id,element_code,element_category,inactive,amount_type FROM ".TB_PREF."pay_elements WHERE element_category="
		.HRM_ELEM_BASIC." OR element_code='HRM_ELEM_BASIC' ORDER BY element_id");
	$coded=null;
	$basic=array();
	while($q&&($r=db_fetch_assoc($q))){
		if($r['element_code']==='HRM_ELEM_BASIC')$coded=$r;
		if((int)$r['inactive']===0&&(int)$r['element_category']===HRM_ELEM_BASIC)$basic[]=$r;
	}
	if($coded&&(int)$coded['inactive']===0)return $coded;
	if(count($basic)===1)return $basic[0];
	$error=!$basic&&$coded?'basic_element_inactive':'basic_element_ambiguous_or_missing';
	return false;
}

/**
 * Words for the refusals that a person can solve in Manage Pay Elements. Other codes stay as they are.
 *
 * @param string|null $error Refusal code
 * @return string
 */
function hrm_cmp_001_refusal_text($error){
	if($error==='basic_element_ambiguous_or_missing')
		return _('There must be one active pay element with the category Basic Salary. Check Manage Pay Elements. With several of them, the element with the code HRM_ELEM_BASIC counts.');
	if($error==='basic_element_inactive')
		return _('The pay element with the code HRM_ELEM_BASIC is inactive. Add an active one with the category Basic Salary in Manage Pay Elements.');
	if($error==='legal_entity_unknown')
		return _('There is no active legal entity with this ID.');
	if($error==='mapping_invalid')
		return _('Check the currency with three letters, the pay basis, the dates, and the IDs of the payroll element version and the input definition.');
	if($error==='opening_review_workflow_missing'||$error==='go_live_workflow_missing'){
		$type=$error==='go_live_workflow_missing'?ST_HRM_COMPENSATION_GO_LIVE:ST_HRM_COMPENSATION_OPENING_REVIEW;
		return \Notrinos\Core\ApprovalGuidance::submissionRefusal($type)
			?:_('The approval rule must always need a second person. Switch off self approval and the automatic approval up to an amount in Approval Rules.');
	}
	return (string)$error;
}

/** Read exactly one legacy base source as opening evidence; no currency or basis is invented. */
function hrm_cmp_001_legacy_base_source(array $scope,$as_of,$for_update=false,&$error=null)
{
    $error=null;$date=hrm_cmp_001_date($as_of);$basic=hrm_cmp_001_basic_element($error);if($date===false||$basic===false)return false;$lock=$for_update?' FOR UPDATE':'';
    if((int)$scope['personal_salary']===1){
      $sql='SELECT salary_id AS row_id,amount,effective_from,effective_to,formula,reference FROM '.TB_PREF.'employee_salary WHERE employee_id='
        .db_escape($scope['employee_id']).' AND element_id='.(int)$basic['element_id'].' AND is_active=1 AND effective_from<='
        .db_escape($date).' AND (effective_to IS NULL OR effective_to=\'0000-00-00\' OR effective_to>='.db_escape($date).') ORDER BY effective_from DESC,salary_id DESC LIMIT 2'
        .$lock;
      $q=db_query($sql,'could not read legacy employee base salary');
      if(!$q||db_num_rows($q)!==1){
        $error='legacy_personal_base_ambiguous_or_missing';
        return false;
      }
      $r=db_fetch_assoc($q);
      $kind='employee_salary';
    } else {
    $sql='SELECT structure_id AS row_id,pay_amount AS amount,effective_from,effective_to,formula FROM '.TB_PREF.'salary_structure WHERE position_id='
      .(int)$scope['position_id'].' AND grade_id='.(int)$scope['grade_id'].' AND element_id='.(int)$basic['element_id'].' AND is_active=1 AND effective_from<='
      .db_escape($date).' AND (effective_to IS NULL OR effective_to=\'0000-00-00\' OR effective_to>='.db_escape($date).') ORDER BY effective_from DESC,structure_id DESC LIMIT 2'
      .$lock;
    $q=db_query($sql,'could not read legacy structured base salary');
    if(!$q||db_num_rows($q)!==1){
      $error='legacy_structured_base_ambiguous_or_missing';
      return false;
    }
    $r=db_fetch_assoc($q);
    $kind='salary_structure';
    }
    $amount=hrm_cmp_001_decimal($r['amount']);
    if($amount===false){
      $error='legacy_base_amount_invalid';
      return false;
    }
    $sha=hrm_cmp_001_hash(array('source_kind'=>$kind,'row_id'=>(int)$r['row_id'],'employee_id'=>$scope['employee_id'],'assignment_id'=>$scope['assignment_id'],
      'element_id'=>(int)$basic['element_id'],'amount'=>$amount,'effective_from'=>$r['effective_from'],'effective_to'=>$r['effective_to'],
      'formula'=>isset($r['formula'])?(string)$r['formula']:'','reference'=>isset($r['reference'])?(string)$r['reference']:''));
    return array('source_kind'=>$kind,'row_id'=>(int)$r['row_id'],'source_sha256'=>$sha,'amount'=>$amount,'basic_element_id'=>(int)$basic['element_id']);
}

function hrm_cmp_001_create_salary_range(array $x,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    if($actor<=0||!current_user_has_access('SA_HRM_MANAGE_COMPENSATION')){
      $error='access_denied';
      return false;
    }
    if(!hrm_cmp_001_validate_range($x)){
      $error='range_invalid';
      return false;
    }
    $pred=empty($x['predecessor_range_version_id'])?null:(int)$x['predecessor_range_version_id'];
    begin_transaction();
    if($pred!==null){
      $q=db_query('SELECT legal_entity_id,grade_id,range_code,currency_code,pay_basis FROM '.TB_PREF.'hrm_comp_salary_ranges WHERE range_version_id='
        .$pred.' LIMIT 2 FOR UPDATE');
      $p=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
      if(!$p||(int)$p['legal_entity_id']!==(int)$x['legal_entity_id']||(int)$p['grade_id']!==(int)$x['grade_id']||$p['range_code']!==$x['range_code']||$p['currency_code']!==strtoupper($x['currency_code'])||$p['pay_basis']!==$x['pay_basis']){
        cancel_transaction();
        $error='range_predecessor_scope_mismatch';
        return false;
      }
      $q=db_query('SELECT range_version_id FROM '.TB_PREF.'hrm_comp_salary_ranges WHERE predecessor_range_version_id='.$pred
        .' LIMIT 2 FOR UPDATE');
      if(!$q||db_num_rows($q)>0){
        cancel_transaction();
        $error='range_predecessor_already_superseded';
        return false;
      }
    }
    $payload=array('legal_entity_id'=>(int)$x['legal_entity_id'],'grade_id'=>(int)$x['grade_id'],'range_code'=>$x['range_code'],
      'version_token'=>$x['version_token'],'effective_from'=>$x['effective_from'],'effective_to'=>empty($x['effective_to'])?null:$x['effective_to'],
      'currency_code'=>strtoupper($x['currency_code']),'pay_basis'=>$x['pay_basis'],'minimum_amount'=>hrm_cmp_001_decimal($x['minimum_amount']),
      'midpoint_amount'=>hrm_cmp_001_decimal($x['midpoint_amount']),'maximum_amount'=>hrm_cmp_001_decimal($x['maximum_amount']),
      'source_kind'=>$x['source_kind'],'source_ref'=>isset($x['source_ref'])?substr(trim((string)$x['source_ref']),0,160):'',
      'source_evidence_sha256'=>strtolower($x['source_evidence_sha256']),'predecessor_range_version_id'=>$pred,'created_by'=>$actor);
    $sha=hrm_cmp_001_hash($payload);
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_salary_ranges (legal_entity_id,grade_id,range_code,version_token,effective_from,effective_to,currency_code,pay_basis,minimum_amount,midpoint_amount,maximum_amount,source_kind,source_ref,source_evidence_sha256,predecessor_range_version_id,range_sha256,created_by) VALUES ('
      .$payload['legal_entity_id'].','.$payload['grade_id'].','.db_escape($payload['range_code']).','.db_escape($payload['version_token'])
      .','.db_escape($payload['effective_from']).','.($payload['effective_to']===null?'NULL':db_escape($payload['effective_to']))
      .','.db_escape($payload['currency_code']).','.db_escape($payload['pay_basis']).','.db_escape($payload['minimum_amount'])
      .','.db_escape($payload['midpoint_amount']).','.db_escape($payload['maximum_amount']).','.db_escape($payload['source_kind'])
      .','.db_escape($payload['source_ref']).','.db_escape($payload['source_evidence_sha256']).','.($pred===null?'NULL':$pred)
      .','.db_escape($sha).','.$actor.')';
    $id=hrm_cmp_001_insert_idempotent('hrm_comp_salary_ranges','range_version_id','range_sha256',$sha,$sql,$error);
    if($id===false){
      cancel_transaction();
      return false;
    }
    commit_transaction();
    return array('range_version_id'=>$id,'range_sha256'=>$sha);
}

function hrm_cmp_001_create_review_cycle(array $x,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    foreach(array('legal_entity_id','cycle_code','version_token','open_date','close_date','award_effective_from','award_effective_to',
      'status_token','purpose_code','evidence_sha256') as $k)if(!isset($x[$k])){
      $error='cycle_field_missing';
      return false;
    }
    if($actor<=0||!current_user_has_access('SA_HRM_MANAGE_COMPENSATION')){
      $error='access_denied';
      return false;
    }
    $o=hrm_cmp_001_date($x['open_date']);
    $c=hrm_cmp_001_date($x['close_date']);
    $a=hrm_cmp_001_date($x['award_effective_from']);
    $b=hrm_cmp_001_date($x['award_effective_to']);
    $status=(string)$x['status_token'];
    $pred=empty($x['predecessor_review_cycle_id'])?null:(int)$x['predecessor_review_cycle_id'];
    if((int)$x['legal_entity_id']<=0||hrm_cmp_001_token($x['cycle_code'],64)===false||hrm_cmp_001_token($x['version_token'],
      64)===false||$o===false||$c===false||$c<$o||$a===false||$b===false||$b<$a||!in_array($status,array('planned','open',
      'closed'),true)||hrm_cmp_001_token($x['purpose_code'],64)===false||hrm_cmp_001_sha256($x['evidence_sha256'])===false){
      $error='cycle_invalid';
      return false;
    }
    begin_transaction();
    if($pred!==null){
      $q=db_query('SELECT legal_entity_id,cycle_code FROM '.TB_PREF.'hrm_comp_review_cycles WHERE review_cycle_id='.$pred
        .' LIMIT 2 FOR UPDATE');
      $p=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
      if(!$p||(int)$p['legal_entity_id']!==(int)$x['legal_entity_id']||$p['cycle_code']!==$x['cycle_code']){
        cancel_transaction();
        $error='cycle_predecessor_scope_mismatch';
        return false;
      }
      $q=db_query('SELECT review_cycle_id FROM '.TB_PREF.'hrm_comp_review_cycles WHERE predecessor_review_cycle_id='.$pred
        .' LIMIT 2 FOR UPDATE');
      if(!$q||db_num_rows($q)>0){
        cancel_transaction();
        $error='cycle_predecessor_already_superseded';
        return false;
      }
    }
    $payload=array('legal_entity_id'=>(int)$x['legal_entity_id'],'cycle_code'=>$x['cycle_code'],'version_token'=>$x['version_token'],
      'open_date'=>$o,'close_date'=>$c,'award_effective_from'=>$a,'award_effective_to'=>$b,'status_token'=>$status,'purpose_code'=>$x['purpose_code'],
      'evidence_sha256'=>strtolower($x['evidence_sha256']),'predecessor_review_cycle_id'=>$pred,'created_by'=>$actor);
    $sha=hrm_cmp_001_hash($payload);
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_review_cycles (legal_entity_id,cycle_code,version_token,open_date,close_date,award_effective_from,award_effective_to,status_token,purpose_code,evidence_sha256,predecessor_review_cycle_id,cycle_sha256,created_by) VALUES ('
      .$payload['legal_entity_id'].','.db_escape($payload['cycle_code']).','.db_escape($payload['version_token']).','.db_escape($o)
      .','.db_escape($c).','.db_escape($a).','.db_escape($b).','.db_escape($status).','.db_escape($payload['purpose_code'])
      .','.db_escape($payload['evidence_sha256']).','.($pred===null?'NULL':$pred).','.db_escape($sha).','.$actor.')';
    $id=hrm_cmp_001_insert_idempotent('hrm_comp_review_cycles','review_cycle_id','cycle_sha256',$sha,$sql,$error);
    if($id===false){
      cancel_transaction();
      return false;
    }
    commit_transaction();
    return array('review_cycle_id'=>$id,'cycle_sha256'=>$sha);
}

function hrm_cmp_001_create_budget(array $x,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    foreach(array('review_cycle_id','currency_code','budget_amount','evidence_sha256') as $k)if(!isset($x[$k])){
      $error='budget_field_missing';
      return false;
    }
    if($actor<=0||!current_user_has_access('SA_HRM_MANAGE_COMPENSATION')){
      $error='access_denied';
      return false;
    }
    $amount=hrm_cmp_001_decimal($x['budget_amount']);
    $currency=hrm_cmp_001_currency($x['currency_code']);
    $pred=empty($x['predecessor_budget_version_id'])?null:(int)$x['predecessor_budget_version_id'];
    if((int)$x['review_cycle_id']<=0||$amount===false||$currency===false||hrm_cmp_001_sha256($x['evidence_sha256'])===false){
      $error='budget_invalid';
      return false;
    }
    begin_transaction();
    $q=db_query('SELECT legal_entity_id FROM '.TB_PREF.'hrm_comp_review_cycles WHERE review_cycle_id='.(int)$x['review_cycle_id']
      .' LIMIT 2 FOR UPDATE');
    $cycle=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$cycle){
      cancel_transaction();
      $error='review_cycle_missing';
      return false;
    }
    if($pred!==null){
      $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_budgets WHERE budget_version_id='
        .$pred.' LIMIT 2 FOR UPDATE');
      $p=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
      if(!$p||(int)$p['review_cycle_id']!==(int)$x['review_cycle_id']||(int)$p['legal_entity_id']!==(int)$cycle['legal_entity_id']||$p['currency_code']!==$currency){
        cancel_transaction();
        $error='budget_predecessor_scope_mismatch';
        return false;
      }
      $q=db_query('SELECT budget_version_id FROM '.TB_PREF.'hrm_comp_budgets WHERE predecessor_budget_version_id='.$pred.' LIMIT 2 FOR UPDATE');
      if(!$q||db_num_rows($q)>0){
        cancel_transaction();
        $error='budget_predecessor_already_superseded';
        return false;
      }
      if(hrm_cmp_001_decimal_compare($p['budget_amount'],$amount)===0&&$p['evidence_sha256']===strtolower($x['evidence_sha256'])){
        commit_transaction();
        return array('budget_version_id'=>$pred,'budget_sha256'=>$p['budget_sha256'],'unchanged'=>true);
      }
    }
    $payload=array('review_cycle_id'=>(int)$x['review_cycle_id'],'legal_entity_id'=>(int)$cycle['legal_entity_id'],'currency_code'=>$currency,
      'budget_amount'=>$amount,'evidence_sha256'=>strtolower($x['evidence_sha256']),'predecessor_budget_version_id'=>$pred,
      'created_by'=>$actor);
    $sha=hrm_cmp_001_hash($payload);
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_budgets (review_cycle_id,legal_entity_id,currency_code,budget_amount,evidence_sha256,predecessor_budget_version_id,budget_sha256,created_by) VALUES ('
      .$payload['review_cycle_id'].','.$payload['legal_entity_id'].','.db_escape($currency).','.db_escape($amount).','.db_escape($payload['evidence_sha256'])
      .','.($pred===null?'NULL':$pred).','.db_escape($sha).','.$actor.')';
    $id=hrm_cmp_001_insert_idempotent('hrm_comp_budgets','budget_version_id','budget_sha256',$sha,$sql,$error);
    if($id===false){
      cancel_transaction();
      return false;
    }
    commit_transaction();
    return array('budget_version_id'=>$id,'budget_sha256'=>$sha);
}

function hrm_cmp_001_inventory_opening($employee_id,$as_of,$currency_code,$pay_basis,$evidence_sha256,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $date=hrm_cmp_001_date($as_of);
    $currency=hrm_cmp_001_currency($currency_code);
    $basis=hrm_cmp_001_pay_basis($pay_basis);
    $evidence=hrm_cmp_001_sha256($evidence_sha256);
    if($actor<=0||!current_user_has_access('SA_HRM_MIGRATE_COMPENSATION')){
      $error='access_denied';
      return false;
    }
    if($date===false||$currency===false||$basis===false||$evidence===false){
      $error='opening_input_invalid';
      return false;
    }
    if(!hrm_cmp_001_workflow_ready(ST_HRM_COMPENSATION_OPENING_REVIEW)){
      $error='opening_review_workflow_missing';
      return false;
    }
    begin_transaction();
    $scope=hrm_cmp_001_resolve_employee_scope($employee_id,$date,true,$error);
    $legacy=$scope?hrm_cmp_001_legacy_base_source($scope,$date,true,$error):false;
    if($legacy===false){
      cancel_transaction();
      return false;
    }
    $payload=array('worker_id'=>$scope['worker_id'],'employment_id'=>$scope['employment_id'],'assignment_id'=>$scope['assignment_id'],
      'legal_entity_id'=>$scope['legal_entity_id'],'employee_id'=>$scope['employee_id'],'as_of_date'=>$date,'legacy_source_kind'=>$legacy['source_kind'],
      'legacy_source_row_id'=>$legacy['row_id'],'legacy_source_sha256'=>$legacy['source_sha256'],'base_amount'=>$legacy['amount'],
      'currency_code'=>$currency,'pay_basis'=>$basis,'basic_element_id'=>$legacy['basic_element_id'],'evidence_sha256'=>$evidence,
      'inventoried_by'=>$actor);
    $sha=hrm_cmp_001_hash($payload);
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_opening_inventory (worker_id,employment_id,assignment_id,legal_entity_id,employee_id,as_of_date,legacy_source_kind,legacy_source_row_id,legacy_source_sha256,base_amount,currency_code,pay_basis,basic_element_id,evidence_sha256,inventory_sha256,inventoried_by) VALUES ('
      .$payload['worker_id'].','.$payload['employment_id'].','.$payload['assignment_id'].','.$payload['legal_entity_id'].','
      .db_escape($payload['employee_id']).','.db_escape($date).','.db_escape($legacy['source_kind']).','.$legacy['row_id']
      .','.db_escape($legacy['source_sha256']).','.db_escape($legacy['amount']).','.db_escape($currency).','.db_escape($basis)
      .','.$legacy['basic_element_id'].','.db_escape($evidence).','.db_escape($sha).','.$actor.')';
    $id=hrm_cmp_001_insert_idempotent('hrm_comp_opening_inventory','opening_inventory_id','inventory_sha256',$sha,$sql,$error);
    $review=$id===false?false:compensation_go_live_submit(ST_HRM_COMPENSATION_OPENING_REVIEW,'opening_inventory_id',$id,$sha,
      $payload['employee_id'],$error);
    if($review===false){
      cancel_transaction();
      return false;
    }
    commit_transaction();
    return array('opening_inventory_id'=>$id,'inventory_sha256'=>$sha,'approval_draft_id'=>$review['approval_draft_id'],
      'approval_status'=>$review['status']);
}
/**
 * Evidence digest that binds a go-live decision row to the shared approval draft that decided it.
 *
 * @param int $trans_type ST_HRM_COMPENSATION_OPENING_REVIEW or ST_HRM_COMPENSATION_GO_LIVE
 * @param int $draft_id Shared approval draft id
 * @param string $subject_sha256 Digest of the decided opening inventory or cutover plan
 * @return string|false SHA-256 hex digest
 */
function compensation_go_live_approval_evidence($trans_type,$draft_id,$subject_sha256)
{
    return hrm_cmp_001_hash(array('trans_type'=>(int)$trans_type,'approval_draft_id'=>(int)$draft_id,
      'subject_sha256'=>(string)$subject_sha256));
}

/**
 * Submit one opening inventory or cutover plan to the shared approval workflow, once. A record decided before the
 * shared workflow took over keeps that decision; an open (pending, delegated or approved) draft is returned as it is;
 * after a rejected or cancelled draft the record can be submitted again. Runs inside the caller's transaction.
 *
 * @param int $trans_type ST_HRM_COMPENSATION_OPENING_REVIEW or ST_HRM_COMPENSATION_GO_LIVE
 * @param string $key Draft data key of the record: opening_inventory_id or cutover_plan_id
 * @param int $record_id Opening inventory or cutover plan id
 * @param string $subject_sha256 Digest of that record
 * @param string $employee_id Employee the record belongs to, for the approval summary
 * @param string|null $error Failure token
 * @return array|false approval_draft_id and status (pending, approved or decided), or false
 */
function compensation_go_live_submit($trans_type,$key,$record_id,$subject_sha256,$employee_id,&$error=null)
{
    $error=null;
    $opening=(int)$trans_type===(int)ST_HRM_COMPENSATION_OPENING_REVIEW;
    $decisions=$opening?'hrm_comp_opening_reviews':'hrm_comp_cutover_approvals';
    $q=db_query('SELECT '.$key.' FROM '.TB_PREF.$decisions.' WHERE '.$key.'='.(int)$record_id.' LIMIT 1 FOR UPDATE');
    if(!$q){
      $error='go_live_decision_state_invalid';
      return false;
    }
    if(db_num_rows($q)===1)
      return array('approval_draft_id'=>0,'status'=>'decided');
    $q=db_query('SELECT id,status,draft_data FROM '.TB_PREF.'approval_drafts WHERE trans_type='.(int)$trans_type.' AND status IN ('
      .APPROVAL_STATUS_PENDING.','.APPROVAL_STATUS_APPROVED.','.APPROVAL_STATUS_DELEGATED.') ORDER BY id FOR UPDATE');
    if(!$q){
      $error='go_live_draft_state_invalid';
      return false;
    }
    while($draft=db_fetch_assoc($q)){
      // Draft data is stored HTML-encoded by db_escape(); decode it as the approval engine does.
      $data=json_decode(html_entity_decode((string)$draft['draft_data'],ENT_QUOTES,'UTF-8'),true);
      if(is_array($data)&&isset($data[$key])&&(int)$data[$key]===(int)$record_id)
        return array('approval_draft_id'=>(int)$draft['id'],
          'status'=>(int)$draft['status']===APPROVAL_STATUS_APPROVED?'approved':'pending');
    }
    $data=array($key=>(int)$record_id,($opening?'inventory_sha256':'plan_sha256')=>(string)$subject_sha256,
      'employee_id'=>(string)$employee_id);
    $summary=($opening?_('Compensation opening review: '):_('Compensation go-live: ')).$employee_id;
    $result=get_approval_workflow_service()->submit($trans_type,$data,0,array('summary'=>$summary));
    if(!is_array($result)||empty($result['draft_id'])||$result['status']!=='pending'){
      $error=$opening?'opening_review_submission_failed':'go_live_submission_failed';
      return false;
    }
    return array('approval_draft_id'=>(int)$result['draft_id'],'status'=>'pending');
}

/**
 * Shared-workflow executor of a compensation opening review. On final approval it records the approved review of the
 * opening inventory, with the final approver as reviewer; the maker of the inventory can never review it. Runs inside
 * the approval transaction.
 *
 * @param array $draft_data Draft payload: opening_inventory_id and inventory_sha256
 * @param int $reserved_trans_no Reserved approval number (not used)
 * @param int $draft_id Shared approval draft id
 * @return int|false Opening review id, or false to refuse the approval
 */
function execute_approved_compensation_opening_review($draft_data,$reserved_trans_no,$draft_id)
{
    $actor=current_user_id_or_zero();
    if($actor<=0||!current_user_has_access('SA_HRM_REVIEW_COMPENSATION')||!is_array($draft_data)
      ||empty($draft_data['opening_inventory_id'])||!isset($draft_data['inventory_sha256']))
      return false;
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_opening_inventory WHERE opening_inventory_id='
      .(int)$draft_data['opening_inventory_id'].' LIMIT 2 FOR UPDATE');
    $inv=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$inv||$actor===(int)$inv['inventoried_by']||!hash_equals((string)$inv['inventory_sha256'],
      (string)$draft_data['inventory_sha256']))
      return false;
    $evidence=compensation_go_live_approval_evidence(ST_HRM_COMPENSATION_OPENING_REVIEW,$draft_id,$inv['inventory_sha256']);
    $sha=hrm_cmp_001_hash(array('opening_inventory_id'=>(int)$inv['opening_inventory_id'],'inventory_sha256'=>$inv['inventory_sha256'],
      'decision_token'=>'approved','evidence_sha256'=>$evidence,'reviewed_by'=>$actor));
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_opening_reviews (opening_inventory_id,inventory_sha256,decision_token,evidence_sha256,review_sha256,reviewed_by) VALUES ('
      .(int)$inv['opening_inventory_id'].','.db_escape($inv['inventory_sha256']).",'approved',".db_escape($evidence)
      .','.db_escape($sha).','.$actor.')';
    $error=null;
    return hrm_cmp_001_insert_idempotent('hrm_comp_opening_reviews','opening_review_id','review_sha256',$sha,$sql,$error);
}
function hrm_cmp_001_plan_cutover($opening_review_id,$request_key,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $key=hrm_cmp_001_token($request_key,128);
    if($actor<=0||!current_user_has_access('SA_HRM_MIGRATE_COMPENSATION')||$key===false){
      $error='access_or_request_key_invalid';
      return false;
    }
    if(!hrm_cmp_001_workflow_ready(ST_HRM_COMPENSATION_GO_LIVE)){
      $error='go_live_workflow_missing';
      return false;
    }
    begin_transaction();
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_cutover_plans WHERE request_key='.db_escape($key).' LIMIT 2 FOR UPDATE');
    if(!$q||db_num_rows($q)>1){
      cancel_transaction();
      $error='cutover_request_key_state_invalid';
      return false;
    }
    if(db_num_rows($q)===1){
      $old=db_fetch_assoc($q);
      if((int)$old['opening_review_id']!==(int)$opening_review_id||(int)$old['maker_id']!==$actor){
        cancel_transaction();
        $error='cutover_request_key_replay_mismatch';
        return false;
      }
      $approval=compensation_go_live_submit(ST_HRM_COMPENSATION_GO_LIVE,'cutover_plan_id',(int)$old['cutover_plan_id'],
        $old['plan_sha256'],$old['employee_id'],$error);
      if($approval===false){
        cancel_transaction();
        return false;
      }
      commit_transaction();
      return array_merge($old,array('approval_draft_id'=>$approval['approval_draft_id'],'approval_status'=>$approval['status']));
    }
    $q=db_query('SELECT r.opening_review_id,r.review_sha256,r.reviewed_by,i.* FROM '.TB_PREF.'hrm_comp_opening_reviews r INNER JOIN '
      .TB_PREF.'hrm_comp_opening_inventory i ON i.opening_inventory_id=r.opening_inventory_id AND i.inventory_sha256=r.inventory_sha256 WHERE r.opening_review_id='
      .(int)$opening_review_id." AND r.decision_token='approved' LIMIT 2 FOR UPDATE");
    $x=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$x||$actor===(int)$x['reviewed_by']||$actor===(int)$x['inventoried_by']){
      cancel_transaction();
      $error='cutover_maker_separation_required';
      return false;
    }
    $scope=hrm_cmp_001_resolve_employee_scope($x['employee_id'],$x['as_of_date'],true,$error);
    $legacy=$scope?hrm_cmp_001_legacy_base_source($scope,$x['as_of_date'],true,$error):false;
    if(!$scope||!$legacy||!hash_equals($x['legacy_source_sha256'],$legacy['source_sha256'])||hrm_cmp_001_decimal_compare($x['base_amount'],
      $legacy['amount'])!==0){
      cancel_transaction();
      $error='opening_source_changed';
      return false;
    }
    $sha=hrm_cmp_001_hash(array('opening_review_id'=>(int)$x['opening_review_id'],'opening_inventory_id'=>(int)$x['opening_inventory_id'],
      'assignment_id'=>(int)$x['assignment_id'],'employee_id'=>$x['employee_id'],'effective_date'=>$x['as_of_date'],'request_key'=>$key,
      'opening_review_sha256'=>$x['review_sha256'],'maker_id'=>$actor));
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_cutover_plans (opening_review_id,opening_inventory_id,assignment_id,employee_id,effective_date,request_key,opening_review_sha256,plan_sha256,maker_id) VALUES ('
      .(int)$x['opening_review_id'].','.(int)$x['opening_inventory_id'].','.(int)$x['assignment_id'].','.db_escape($x['employee_id'])
      .','.db_escape($x['as_of_date']).','.db_escape($key).','.db_escape($x['review_sha256']).','.db_escape($sha).','.$actor
      .')';
    $id=hrm_cmp_001_insert_idempotent('hrm_comp_cutover_plans','cutover_plan_id','plan_sha256',$sha,$sql,$error);
    $approval=$id===false?false:compensation_go_live_submit(ST_HRM_COMPENSATION_GO_LIVE,'cutover_plan_id',$id,$sha,
      $x['employee_id'],$error);
    if($approval===false){
      cancel_transaction();
      return false;
    }
    commit_transaction();
    return array('cutover_plan_id'=>$id,'plan_sha256'=>$sha,'approval_draft_id'=>$approval['approval_draft_id'],
      'approval_status'=>$approval['status']);
}
/**
 * Shared-workflow executor of a compensation go-live approval. On final approval it records the approval of the
 * cutover plan, with the final approver as checker; the plan maker can never approve it. Runs inside the approval
 * transaction. Executing the cutover stays a separate step for a third user.
 *
 * @param array $draft_data Draft payload: cutover_plan_id and plan_sha256
 * @param int $reserved_trans_no Reserved approval number (not used)
 * @param int $draft_id Shared approval draft id
 * @return int|false Cutover approval id, or false to refuse the approval
 */
function execute_approved_compensation_go_live($draft_data,$reserved_trans_no,$draft_id)
{
    $actor=current_user_id_or_zero();
    if($actor<=0||!current_user_has_access('SA_HRM_REVIEW_COMPENSATION')||!is_array($draft_data)
      ||empty($draft_data['cutover_plan_id'])||!isset($draft_data['plan_sha256']))
      return false;
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_cutover_plans WHERE cutover_plan_id='.(int)$draft_data['cutover_plan_id']
      .' LIMIT 2 FOR UPDATE');
    $p=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$p||$actor===(int)$p['maker_id']||!hash_equals((string)$p['plan_sha256'],(string)$draft_data['plan_sha256']))
      return false;
    $evidence=compensation_go_live_approval_evidence(ST_HRM_COMPENSATION_GO_LIVE,$draft_id,$p['plan_sha256']);
    $sha=hrm_cmp_001_hash(array('cutover_plan_id'=>(int)$p['cutover_plan_id'],'plan_sha256'=>$p['plan_sha256'],'decision_token'=>'approved',
      'evidence_sha256'=>$evidence,'checker_id'=>$actor));
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_cutover_approvals (cutover_plan_id,plan_sha256,decision_token,evidence_sha256,approval_sha256,checker_id) VALUES ('
      .(int)$p['cutover_plan_id'].','.db_escape($p['plan_sha256']).",'approved',".db_escape($evidence).','.db_escape($sha)
      .','.$actor.')';
    $error=null;
    return hrm_cmp_001_insert_idempotent('hrm_comp_cutover_approvals','cutover_approval_id','approval_sha256',$sha,$sql,$error);
}

/** Three-party activation: maker, checker and executor must all differ. */
function hrm_cmp_001_execute_cutover($cutover_plan_id,&$error=null)
{
    global $path_to_root; // the employee data layer loads here, on first use, and may read it
    require_once(__DIR__.'/employee_db.inc');
    $error=null;
    $actor=current_user_id_or_zero();
    if($actor<=0||!current_user_has_access('SA_HRM_EXECUTE_COMPENSATION')){
      $error='access_denied';
      return false;
    }
    begin_transaction();
    $q=db_query('SELECT p.*,a.cutover_approval_id,a.approval_sha256,a.checker_id,i.*,r.reviewed_by FROM '.TB_PREF.'hrm_comp_cutover_plans p INNER JOIN '
      .TB_PREF."hrm_comp_cutover_approvals a ON a.cutover_plan_id=p.cutover_plan_id AND a.plan_sha256=p.plan_sha256 AND a.decision_token='approved' INNER JOIN "
      .TB_PREF.'hrm_comp_opening_inventory i ON i.opening_inventory_id=p.opening_inventory_id INNER JOIN '.TB_PREF."hrm_comp_opening_reviews r ON r.opening_review_id=p.opening_review_id AND r.decision_token='approved' WHERE p.cutover_plan_id="
      .(int)$cutover_plan_id.' LIMIT 2 FOR UPDATE');
    $x=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$x||$actor===(int)$x['maker_id']||$actor===(int)$x['checker_id']||(int)$x['maker_id']===(int)$x['checker_id']){
      cancel_transaction();
      $error='three_party_separation_required';
      return false;
    }
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_cutover_receipts WHERE cutover_plan_id='.(int)$cutover_plan_id.' LIMIT 2 FOR UPDATE');
    if(!$q||db_num_rows($q)>1){
      cancel_transaction();
      $error='cutover_receipt_state_invalid';
      return false;
    }
    if(db_num_rows($q)===1){
      $old=db_fetch_assoc($q);
      if((int)$old['executor_id']!==$actor){
        cancel_transaction();
        $error='cutover_replay_executor_mismatch';
        return false;
      }
      commit_transaction();
      return $old;
    }
    $scope=hrm_cmp_001_resolve_employee_scope($x['employee_id'],$x['effective_date'],true,$error);
    $legacy=$scope?hrm_cmp_001_legacy_base_source($scope,$x['effective_date'],true,$error):false;
    if(!$scope||!$legacy||(int)$scope['assignment_id']!==(int)$x['assignment_id']||!hash_equals($x['legacy_source_sha256'],
      $legacy['source_sha256'])||hrm_cmp_001_decimal_compare($x['base_amount'],$legacy['amount'])!==0){
      cancel_transaction();
      $error='cutover_source_changed';
      return false;
    }
    $salary_id=null;
    if((int)$scope['personal_salary']!==1){
      $employee_id=$scope['employee_id'];
      $assignment_id=$scope['assignment_id'];
      $basic=(int)$x['basic_element_id'];
      $amount=$x['base_amount'];
      $date=$x['effective_date'];
      $salary_id=hrm_cmp_001_with_projection_context($employee_id,$assignment_id,function() use($employee_id,$assignment_id,
        $basic,$amount,$date){if(!function_exists('update_employee')||!update_employee($employee_id,array('personal_salary'=>1),
        null,0))return false;return add_employee_salary($employee_id,$basic,$amount,$date,'','','CMP-001 opening projection');});
      if($salary_id===false){
        cancel_transaction();
        $error='legacy_projection_cutover_failed';
        return false;
      }
    }else $salary_id=(int)$x['legacy_source_row_id'];
    $sha=hrm_cmp_001_hash(array('cutover_plan_id'=>(int)$x['cutover_plan_id'],'cutover_approval_id'=>(int)$x['cutover_approval_id'],
      'opening_inventory_id'=>(int)$x['opening_inventory_id'],'assignment_id'=>(int)$scope['assignment_id'],'worker_id'=>(int)$scope['worker_id'],
      'employment_id'=>(int)$scope['employment_id'],'legal_entity_id'=>(int)$scope['legal_entity_id'],'employee_id'=>$scope['employee_id'],
      'effective_date'=>$x['effective_date'],'projection_salary_id'=>$salary_id,'executor_id'=>$actor));
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_cutover_receipts (cutover_plan_id,cutover_approval_id,opening_inventory_id,assignment_id,worker_id,employment_id,legal_entity_id,employee_id,effective_date,projection_salary_id,cutover_sha256,executor_id) VALUES ('
      .(int)$x['cutover_plan_id'].','.(int)$x['cutover_approval_id'].','.(int)$x['opening_inventory_id'].','.(int)$scope['assignment_id']
      .','.(int)$scope['worker_id'].','.(int)$scope['employment_id'].','.(int)$scope['legal_entity_id'].','.db_escape($scope['employee_id'])
      .','.db_escape($x['effective_date']).','.($salary_id===null?'NULL':(int)$salary_id).','.db_escape($sha).','.$actor.')';
    if(!db_query($sql)){
      cancel_transaction();
      $error='cutover_receipt_insert_failed';
      return false;
    }
    $id=(int)db_insert_id();
    commit_transaction();
    return array('cutover_receipt_id'=>$id,'cutover_sha256'=>$sha);
}

function hrm_cmp_001_current_base($assignment_id,$as_of,$for_update=false,&$error=null)
{
    $error=null;
    $date=hrm_cmp_001_date($as_of);
    if((int)$assignment_id<=0||$date===false){
      $error='current_base_scope_invalid';
      return false;
    }
    $lock=$for_update?' FOR UPDATE':'';
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_cutover_receipts WHERE assignment_id='.(int)$assignment_id.' AND effective_date<='
      .db_escape($date).' LIMIT 2'.$lock);
    $cut=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$cut){
      $error='compensation_cutover_missing';
      return false;
    }
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_award_receipts WHERE assignment_id='.(int)$assignment_id.' AND effective_date<='
      .db_escape($date).' ORDER BY effective_date DESC,award_receipt_id DESC LIMIT 2'.$lock);
    if($q&&db_num_rows($q)>=1){
      $r=db_fetch_assoc($q);
      if(db_num_rows($q)>1){
        $r2=db_fetch_assoc($q);
        if($r2['effective_date']===$r['effective_date']){
          $error='current_base_ambiguous';
          return false;
        }
      }
      return array('amount'=>$r['new_amount'],'currency_code'=>$r['currency_code'],'pay_basis'=>$r['pay_basis'],'predecessor_award_receipt_id'=>(int)$r['award_receipt_id'],
        'source_sha256'=>$r['receipt_sha256'],'employee_id'=>$cut['employee_id'],'basic_element_id'=>null);
    }
    $q=db_query('SELECT i.* FROM '.TB_PREF.'hrm_comp_opening_inventory i INNER JOIN '.TB_PREF."hrm_comp_opening_reviews r ON r.opening_inventory_id=i.opening_inventory_id AND r.inventory_sha256=i.inventory_sha256 AND r.decision_token='approved' WHERE i.opening_inventory_id="
      .(int)$cut['opening_inventory_id'].' LIMIT 2'.$lock);
    $i=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$i){
      $error='reviewed_opening_missing';
      return false;
    }
    return array('amount'=>$i['base_amount'],'currency_code'=>$i['currency_code'],'pay_basis'=>$i['pay_basis'],'predecessor_award_receipt_id'=>null,
      'source_sha256'=>$i['inventory_sha256'],'employee_id'=>$i['employee_id'],'basic_element_id'=>(int)$i['basic_element_id']);
}

function hrm_cmp_001_resolve_range_db(array $scope,$currency,$basis,$date,$for_update,&$error)
{
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_salary_ranges WHERE legal_entity_id='.(int)$scope['legal_entity_id'].' AND grade_id='
      .(int)$scope['grade_id'].' AND currency_code='.db_escape($currency).' AND pay_basis='.db_escape($basis).' AND effective_from<='
      .db_escape($date).' AND (effective_to IS NULL OR effective_to>='.db_escape($date).') AND range_version_id NOT IN (SELECT predecessor_range_version_id FROM '
      .TB_PREF.'hrm_comp_salary_ranges WHERE predecessor_range_version_id IS NOT NULL AND effective_from<='.db_escape($date)
      .') ORDER BY effective_from DESC,range_version_id DESC LIMIT 2'.($for_update?' FOR UPDATE':''));
    if(!$q||db_num_rows($q)!==1){
      $error='salary_range_ambiguous_or_missing';
      return false;
    }
    return db_fetch_assoc($q);
}
function hrm_cmp_001_resolve_cycle_budget($cycle_id,array $scope,$currency,$date,$for_update,&$error)
{
    $lock=$for_update?' FOR UPDATE':'';
    $q=db_query('SELECT * FROM '.TB_PREF."hrm_comp_review_cycles WHERE review_cycle_id=".(int)$cycle_id." AND legal_entity_id="
      .(int)$scope['legal_entity_id']." AND status_token='open' AND award_effective_from<=".db_escape($date).' AND award_effective_to>='
      .db_escape($date).' AND review_cycle_id NOT IN (SELECT predecessor_review_cycle_id FROM '.TB_PREF.'hrm_comp_review_cycles WHERE predecessor_review_cycle_id IS NOT NULL) LIMIT 2'
      .$lock);
    $cycle=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$cycle){
      $error='review_cycle_not_open_or_scope_invalid';
      return false;
    }
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_budgets WHERE review_cycle_id='.(int)$cycle_id.' AND legal_entity_id='
      .(int)$scope['legal_entity_id'].' AND currency_code='.db_escape($currency).' AND budget_version_id NOT IN (SELECT predecessor_budget_version_id FROM '
      .TB_PREF.'hrm_comp_budgets WHERE predecessor_budget_version_id IS NOT NULL) ORDER BY budget_version_id DESC LIMIT 2'
      .$lock);
    $budget=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$budget){
      $error='budget_ambiguous_or_missing';
      return false;
    }
    return array($cycle,$budget);
}
function hrm_cmp_001_budget_spent(array $budget,&$error=null)
{
    $error=null;
    $ids=array();
    $current=(int)$budget['budget_version_id'];
    $guard=0;
    while($current>0&&$guard++<100){
      if(isset($ids[$current])){
        $error='budget_lineage_cycle';
        return false;
      }
      $ids[$current]=true;
      $q=db_query('SELECT predecessor_budget_version_id FROM '.TB_PREF.'hrm_comp_budgets WHERE budget_version_id='.$current
        .' LIMIT 2 FOR UPDATE');
      $r=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
      if(!$r){
        $error='budget_lineage_missing';
        return false;
      }
      $current=empty($r['predecessor_budget_version_id'])?0:(int)$r['predecessor_budget_version_id'];
    }
    if($guard>=100){
      $error='budget_lineage_too_deep';
      return false;
    }
    $spent='0.000000';
    $q=db_query('SELECT budget_impact FROM '.TB_PREF.'hrm_comp_award_receipts WHERE budget_version_id IN ('.implode(',',array_keys($ids))
      .') FOR UPDATE');
    if(!$q){
      $error='budget_spend_unreadable';
      return false;
    }while($r=db_fetch_assoc($q)){
      $spent=hrm_cmp_001_decimal_add($spent,$r['budget_impact']);
      if($spent===false){
        $error='budget_spend_invalid';
        return false;
      }
    }
    return $spent;
}

/**
 * Whether a compensation approval type has a usable shared workflow: registered, active, no self-approval, and at
 * least one active level without an automatic-approval threshold.
 *
 * @param int|null $trans_type Compensation approval type; the base award when omitted
 * @return bool True when a submission waits for an independent approver
 */
/**
 * Whether a compensation approval type (the base award by default) has a shared workflow that always needs a checker.
 *
 * @param int|null $trans_type ST_HRM_COMPENSATION_* type, or null for the base award
 * @return bool True when the workflow is ready
 */
function hrm_cmp_001_workflow_ready($trans_type=null){
	if($trans_type===null)$trans_type=defined('ST_HRM_COMPENSATION_AWARD')?ST_HRM_COMPENSATION_AWARD:0;
	return function_exists('approval_workflow_needs_checker')&&approval_workflow_needs_checker($trans_type);
}
function submit_hrm_cmp_001_base_award($employee_id,$review_cycle_id,$new_amount,$award_kind,$effective_date,$purpose_code,$evidence_sha256,$idempotency_key,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $date=hrm_cmp_001_date($effective_date);
    $new=hrm_cmp_001_decimal($new_amount);
    $kind=hrm_cmp_001_award_kind($award_kind);
    $purpose=hrm_cmp_001_token($purpose_code,64);
    $evidence=hrm_cmp_001_sha256($evidence_sha256);
    $idem=hrm_cmp_001_token($idempotency_key,128);
    if($actor<=0||!current_user_has_access('SA_HRM_MANAGE_COMPENSATION')||$date===false||$new===false||$kind===false||$purpose===false||$evidence===false||$idem===false||!hrm_cmp_001_workflow_ready()||!function_exists('get_approval_workflow_service')){
      $error='award_request_invalid_or_unauthorized';
      return false;
    }
    begin_transaction();
    $idem_hash=hash('sha256',$idem);
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_award_commands WHERE idempotency_hash='.db_escape($idem_hash).' LIMIT 2 FOR UPDATE');
    if(!$q||db_num_rows($q)>1){
      cancel_transaction();
      $error='award_idempotency_state_invalid';
      return false;
    }
    if(db_num_rows($q)===1){
      $old=db_fetch_assoc($q);
      if((string)$old['employee_id']!==(string)$employee_id||(int)$old['review_cycle_id']!==(int)$review_cycle_id||hrm_cmp_001_decimal_compare($old['new_amount'],
        $new)!==0||(string)$old['award_kind']!==$kind||(string)$old['effective_date']!==$date||(string)$old['purpose_code']!==$purpose||!hash_equals((string)$old['evidence_sha256'],
        $evidence)||(int)$old['requested_by']!==$actor){
        cancel_transaction();
        $error='award_idempotency_replay_mismatch';
        return false;
      }
      commit_transaction();
      return $old;
    }
    $scope=hrm_cmp_001_resolve_employee_scope($employee_id,$date,true,$error);
    $current=$scope?hrm_cmp_001_current_base($scope['assignment_id'],$date,true,$error):false;
    if(!$scope||!$current){
      cancel_transaction();
      return false;
    }
    $range=hrm_cmp_001_resolve_range_db($scope,$current['currency_code'],$current['pay_basis'],$date,true,$error);
    $cb=$range?hrm_cmp_001_resolve_cycle_budget($review_cycle_id,$scope,$current['currency_code'],$date,true,$error):false;
    if(!$range||!$cb){
      cancel_transaction();
      return false;
    }
    list($cycle,$budget)=$cb;
    if($cycle['purpose_code']!==$purpose){
      cancel_transaction();
      $error='pay_equity_purpose_mismatch';
      return false;
    }
    $validated=hrm_cmp_001_validate_base_award($current['amount'],$new,$range);
    if($validated===false){
      cancel_transaction();
      $error='award_outside_range_or_not_increase';
      return false;
    }
    $spent=hrm_cmp_001_budget_spent($budget,$error);
    $remaining=$spent===false?false:hrm_cmp_001_decimal_subtract($budget['budget_amount'],$spent);
    if($remaining===false||hrm_cmp_001_decimal_compare($validated['budget_impact'],$remaining)>0){
      cancel_transaction();
      $error='budget_insufficient_or_invalid';
      return false;
    }
    $request=array('worker_id'=>$scope['worker_id'],'employment_id'=>$scope['employment_id'],'assignment_id'=>$scope['assignment_id'],
      'legal_entity_id'=>$scope['legal_entity_id'],'employee_id'=>$scope['employee_id'],'review_cycle_id'=>(int)$cycle['review_cycle_id'],
      'cycle_sha256'=>$cycle['cycle_sha256'],'range_version_id'=>(int)$range['range_version_id'],'range_sha256'=>$range['range_sha256'],
      'budget_version_id'=>(int)$budget['budget_version_id'],'budget_sha256'=>$budget['budget_sha256'],'current_source_sha256'=>$current['source_sha256'],
      'award_kind'=>$kind,'effective_date'=>$date,'old_amount'=>$validated['old_amount'],'new_amount'=>$validated['new_amount'],
      'currency_code'=>$current['currency_code'],'pay_basis'=>$current['pay_basis'],'budget_impact'=>$validated['budget_impact'],
      'purpose_code'=>$purpose,'evidence_sha256'=>$evidence,'idempotency_hash'=>$idem_hash,'requested_by'=>$actor);
    $request_sha=hrm_cmp_001_hash($request);
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_award_commands (worker_id,employment_id,assignment_id,legal_entity_id,employee_id,review_cycle_id,range_version_id,budget_version_id,award_kind,effective_date,old_amount,new_amount,currency_code,pay_basis,budget_impact,purpose_code,evidence_sha256,idempotency_hash,request_sha256,command_status,row_version,requested_by) VALUES ('
      .$scope['worker_id'].','.$scope['employment_id'].','.$scope['assignment_id'].','.$scope['legal_entity_id'].','.db_escape($scope['employee_id'])
      .','.(int)$cycle['review_cycle_id'].','.(int)$range['range_version_id'].','.(int)$budget['budget_version_id'].','.db_escape($kind)
      .','.db_escape($date).','.db_escape($validated['old_amount']).','.db_escape($validated['new_amount']).','.db_escape($current['currency_code'])
      .','.db_escape($current['pay_basis']).','.db_escape($validated['budget_impact']).','.db_escape($purpose).','.db_escape($evidence)
      .','.db_escape($idem_hash).','.db_escape($request_sha).",'pending',1,".$actor.')';
    if(!db_query($sql)){
      cancel_transaction();
      $error='award_command_insert_failed';
      return false;
    }
    $id=(int)db_insert_id();
    $draft=$request;
    $draft['award_command_id']=$id;
    $draft['request_sha256']=$request_sha;
    $approval=get_approval_workflow_service();
    $result=$approval->submit(ST_HRM_COMPENSATION_AWARD,$draft,0,array('currency'=>$current['currency_code'],'person_type'=>PT_EMPLOYEE,
      'person_id'=>$scope['employee_id'],'summary'=>'HRM-CMP-001 base award'));
    if(!is_array($result)||empty($result['draft_id'])||$result['status']==='no_workflow'){
      cancel_transaction();
      $error='approval_submission_failed';
      return false;
    }
    if(!db_query('UPDATE '.TB_PREF.'hrm_comp_award_commands SET approval_draft_id='.(int)$result['draft_id'].' WHERE award_command_id='
      .$id." AND command_status='pending' AND row_version=1 AND approval_draft_id IS NULL")){
      cancel_transaction();
      $error='approval_binding_failed';
      return false;
    }
    commit_transaction();
    return array('award_command_id'=>$id,'approval_draft_id'=>(int)$result['draft_id'],'request_sha256'=>$request_sha,'status'=>'pending');
}

/** Central workflow final approval seals the command; a distinct executor applies it. */
function execute_approved_hrm_cmp_001_award($draft_data,$reserved_trans_no,$draft_id)
{
    $actor=current_user_id_or_zero();
    if($actor<=0||!current_user_has_access('SA_HRM_REVIEW_COMPENSATION')||!is_array($draft_data)||empty($draft_data['award_command_id'])||empty($draft_data['request_sha256']))return false;
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_award_commands WHERE award_command_id='.(int)$draft_data['award_command_id']
      .' AND approval_draft_id='.(int)$draft_id." AND command_status='pending' AND row_version=1 LIMIT 2 FOR UPDATE");
    $c=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$c||$actor===(int)$c['requested_by']||!hash_equals($c['request_sha256'],$draft_data['request_sha256']))return false;
    return (bool)db_query('UPDATE '.TB_PREF.'hrm_comp_award_commands SET command_status=\'approved\',row_version=2,approved_by='
      .$actor.',approved_at=NOW() WHERE award_command_id='.(int)$c['award_command_id']." AND command_status='pending' AND row_version=1");
}
function hrm_cmp_001_terminalize_award($draft_data,$draft_id,$status,$maker_only)
{
    if(!is_array($draft_data)||empty($draft_data['award_command_id']))return false;
    $actor=current_user_id_or_zero();
    $q=db_query('SELECT requested_by FROM '.TB_PREF.'hrm_comp_award_commands WHERE award_command_id='.(int)$draft_data['award_command_id']
      .' AND approval_draft_id='.(int)$draft_id." AND command_status='pending' AND row_version=1 LIMIT 2 FOR UPDATE");
    $c=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$c||($maker_only&&$actor!==(int)$c['requested_by']))return false;
    return (bool)db_query('UPDATE '.TB_PREF.'hrm_comp_award_commands SET command_status='.db_escape($status).',row_version=2 WHERE award_command_id='
      .(int)$draft_data['award_command_id']." AND command_status='pending' AND row_version=1");
}
function reject_hrm_cmp_001_award_draft($draft_data,$draft_id,$comments){return hrm_cmp_001_terminalize_award($draft_data,$draft_id,'rejected',false);}
function cancel_hrm_cmp_001_award_draft($draft_data,$draft_id,$comments){return hrm_cmp_001_terminalize_award($draft_data,$draft_id,'cancelled',true);}

function hrm_cmp_001_execute_award($award_command_id,$execution_key,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $key=hrm_cmp_001_token($execution_key,128);
    if($actor<=0||!current_user_has_access('SA_HRM_EXECUTE_COMPENSATION')||$key===false){
      $error='access_or_execution_key_invalid';
      return false;
    }
    begin_transaction();
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_award_commands WHERE award_command_id='.(int)$award_command_id." AND command_status IN ('approved','completed') AND row_version IN (2,3) LIMIT 2 FOR UPDATE");
    $c=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$c||$actor===(int)$c['requested_by']||$actor===(int)$c['approved_by']||(int)$c['requested_by']===(int)$c['approved_by']){
      cancel_transaction();
      $error='three_party_award_separation_required';
      return false;
    }
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_award_receipts WHERE award_command_id='.(int)$award_command_id.' LIMIT 2 FOR UPDATE');
    if(!$q||db_num_rows($q)>1){
      cancel_transaction();
      $error='award_receipt_state_invalid';
      return false;
    }
    if(db_num_rows($q)===1){
      $old=db_fetch_assoc($q);
      if((string)$c['command_status']!=='completed'||(int)$c['row_version']!==3||(int)$old['executed_by']!==$actor||!hash_equals((string)$old['execution_key_hash'],
        hash('sha256',$key))){
        cancel_transaction();
        $error='award_execution_replay_mismatch';
        return false;
      }
      commit_transaction();
      unset($old['projection_salary_id'], $old['projection_element_id'], $old['projection_employee_id']);
      return $old;
    }
    if((string)$c['command_status']!=='approved'||(int)$c['row_version']!==2){
      cancel_transaction();
      $error='award_command_not_executable';
      return false;
    }
    $scope=hrm_cmp_001_resolve_employee_scope($c['employee_id'],$c['effective_date'],true,$error);
    $current=$scope?hrm_cmp_001_current_base($scope['assignment_id'],$c['effective_date'],true,$error):false;
    $range=$scope?hrm_cmp_001_resolve_range_db($scope,$c['currency_code'],$c['pay_basis'],$c['effective_date'],true,$error):false;
    $cb=$scope?hrm_cmp_001_resolve_cycle_budget((int)$c['review_cycle_id'],$scope,$c['currency_code'],$c['effective_date'],
      true,$error):false;
    if(!$scope||!$current||!$range||!$cb){
      cancel_transaction();
      return false;
    }
    list($cycle,$budget)=$cb;
    $dq=db_query('SELECT award_receipt_id FROM '.TB_PREF.'hrm_comp_award_receipts WHERE assignment_id='.(int)$c['assignment_id']
      .' AND effective_date='.db_escape($c['effective_date']).' LIMIT 1 FOR UPDATE');
    if(!$dq){
      cancel_transaction();
      $error='award_effective_date_conflict_check_failed';
      return false;
    }
    if(db_num_rows($dq)>0){
      cancel_transaction();
      $error='award_effective_date_conflict';
      return false;
    }
    if((int)$scope['assignment_id']!==(int)$c['assignment_id']||(int)$range['range_version_id']!==(int)$c['range_version_id']||(int)$budget['budget_version_id']!==(int)$c['budget_version_id']||hrm_cmp_001_decimal_compare($current['amount'],
      $c['old_amount'])!==0){
      cancel_transaction();
      $error='award_stale_state_rejected';
      return false;
    }
    $v=hrm_cmp_001_validate_base_award($current['amount'],$c['new_amount'],$range);
    $spent=hrm_cmp_001_budget_spent($budget,$error);
    $remaining=$spent===false?false:hrm_cmp_001_decimal_subtract($budget['budget_amount'],$spent);
    if($v===false||$remaining===false||hrm_cmp_001_decimal_compare($v['budget_impact'],$remaining)>0||hrm_cmp_001_decimal_compare($v['budget_impact'],
      $c['budget_impact'])!==0){
      cancel_transaction();
      $error='award_budget_or_range_revalidation_failed';
      return false;
    }
    $pred=$current['predecessor_award_receipt_id'];
    $receipt_sha=hrm_cmp_001_hash(array('award_command_id'=>(int)$c['award_command_id'],'assignment_id'=>(int)$c['assignment_id'],
      'review_cycle_id'=>(int)$c['review_cycle_id'],'range_version_id'=>(int)$c['range_version_id'],'budget_version_id'=>(int)$c['budget_version_id'],
      'award_kind'=>$c['award_kind'],'effective_date'=>$c['effective_date'],'old_amount'=>$c['old_amount'],'new_amount'=>$c['new_amount'],
      'currency_code'=>$c['currency_code'],'pay_basis'=>$c['pay_basis'],'budget_impact'=>$c['budget_impact'],'purpose_code'=>$c['purpose_code'],
      'request_sha256'=>$c['request_sha256'],'predecessor_award_receipt_id'=>$pred,'execution_key_hash'=>hash('sha256',$key),
      'executed_by'=>$actor));
    $basic=hrm_cmp_001_basic_element($error);
    if(!$basic){
      cancel_transaction();
      return false;
    }
    $employee_id=$c['employee_id'];
    $assignment_id=(int)$c['assignment_id'];
    $amount=$c['new_amount'];
    $date=$c['effective_date'];
    // Only the exact projection of the approved predecessor may end. Never
    // guess between overlapping historical rows or displace a future award.
    $source = $pred === null
        ? 'hrm_comp_cutover_receipts WHERE assignment_id='.$assignment_id
        : 'hrm_comp_award_receipts WHERE assignment_id='.$assignment_id.' AND award_receipt_id='.(int)$pred;
    $prior = db_query('SELECT projection_salary_id FROM '.TB_PREF.$source.' LIMIT 2 FOR UPDATE',
        'Could not lock the previous base projection');
    $previous = $prior && db_num_rows($prior) === 1 ? db_fetch_assoc($prior) : false;
    $salary_id = hrm_cmp_001_with_projection_context($employee_id, $assignment_id,
        function() use ($employee_id, $basic, $amount, $date, $previous, $c) {
            if (!$previous || !hrm_cmp_001_legacy_salary_write_allowed($employee_id))
                return false;
            $rows = db_query("SELECT salary_id,amount,effective_from,effective_to FROM ".TB_PREF."employee_salary
                WHERE employee_id=".db_escape($employee_id)." AND element_id=".(int)$basic['element_id']."
                AND is_active=1 AND (effective_to IS NULL OR effective_to='0000-00-00'
                    OR effective_to>=".db_escape($date).") LIMIT 2 FOR UPDATE",
                'Could not verify the current base salary interval');
            $row = $rows && db_num_rows($rows) === 1 ? db_fetch_assoc($rows) : false;
            if (!$row || (int)$row['salary_id'] !== (int)$previous['projection_salary_id']
                || $row['effective_from'] >= $date || hrm_cmp_001_decimal_compare($row['amount'], $c['old_amount']) !== 0)
                return false;
            $end = $row['effective_to'] === '0000-00-00' ? '' : (string)$row['effective_to'];
            if (!db_query("UPDATE ".TB_PREF."employee_salary SET effective_to=DATE_SUB(".db_escape($date).",
                    INTERVAL 1 DAY) WHERE salary_id=".(int)$row['salary_id'], 'Could not end prior salary interval')
                || db_num_affected_rows() !== 1)
                return false;
            return add_employee_salary($employee_id, (int)$basic['element_id'], $amount, $date, $end, '',
                'CMP-001 award projection');
        });
    if((int)$salary_id<=0){
      cancel_transaction();
      $error='legacy_projection_insert_failed';
      return false;
    }
    $link = \Notrinos\Core\Audit\ArchivedBusinessRow::sourceLink('hrm_comp_legacy_projection_receipts', (string)$salary_id);
    $historical = $link === false ? false : db_query('SELECT 1 FROM '.TB_PREF.'domain_audit_events'
      ." WHERE legacy_source='hrm_comp_legacy_projection_receipts' AND correlation_id=".db_escape($link).' LIMIT 1');
    if(!$historical || db_num_rows($historical)!==0){
      cancel_transaction();
      $error='legacy_projection_salary_conflict';
      return false;
    }
    // Bind the successful legacy salary projection in the same immutable award receipt.
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_award_receipts (award_command_id,assignment_id,review_cycle_id,'
      .'range_version_id,budget_version_id,award_kind,effective_date,old_amount,new_amount,currency_code,'
      .'pay_basis,budget_impact,purpose_code,request_sha256,predecessor_award_receipt_id,execution_key_hash,'
      .'receipt_sha256,executed_by,projection_salary_id,projection_element_id,projection_employee_id) VALUES ('
      .(int)$c['award_command_id'].','.(int)$c['assignment_id'].','.(int)$c['review_cycle_id'].','.(int)$c['range_version_id']
      .','.(int)$c['budget_version_id'].','.db_escape($c['award_kind']).','.db_escape($c['effective_date']).','.db_escape($c['old_amount'])
      .','.db_escape($c['new_amount']).','.db_escape($c['currency_code']).','.db_escape($c['pay_basis']).','.db_escape($c['budget_impact'])
      .','.db_escape($c['purpose_code']).','.db_escape($c['request_sha256']).','.($pred===null?'NULL':(int)$pred).','.db_escape(hash('sha256',
      $key)).','.db_escape($receipt_sha).','.$actor.','.(int)$salary_id.','.(int)$basic['element_id'].','.db_escape($employee_id).')';
    if(!db_query($sql)){
      cancel_transaction();
      $error='award_receipt_insert_failed';
      return false;
    }
    $receipt_id=(int)db_insert_id();
    $projection_sha=hrm_cmp_001_hash(array('award_receipt_id'=>$receipt_id,'employee_id'=>$employee_id,'basic_element_id'=>(int)$basic['element_id'],
      'employee_salary_id'=>(int)$salary_id,'effective_date'=>$date,'amount'=>$amount,'source_sha256'=>$receipt_sha,'created_by'=>$actor));
    if($projection_sha===false){
      cancel_transaction();
      $error='projection_digest_failed';
      return false;
    }
    if(!db_query('UPDATE '.TB_PREF.'hrm_comp_award_commands SET command_status=\'completed\',row_version=3,executed_by='.$actor
      .',completed_at=NOW() WHERE award_command_id='.(int)$award_command_id." AND command_status='approved' AND row_version=2")){
      cancel_transaction();
      $error='award_command_completion_race';
      return false;
    }
    if(!commit_transaction()){
      cancel_transaction();
      $error='award_execution_commit_failed';
      return false;
    }
    return array('award_receipt_id'=>$receipt_id,'receipt_sha256'=>$receipt_sha,'projection_salary_id'=>(int)$salary_id,'projection_sha256'=>$projection_sha);
}

function hrm_cmp_001_create_payroll_mapping(array $x,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    foreach(array('legal_entity_id','currency_code','pay_basis','effective_from','element_version_id','input_definition_id') as $k)if(!isset($x[$k])){
      $error='mapping_field_missing';
      return false;
    }
    if($actor<=0||!current_user_has_access('SA_HRM_MAP_COMPENSATION_PAYROLL')){
      $error='access_denied';
      return false;
    }
    $currency=hrm_cmp_001_currency($x['currency_code']);
    $basis=hrm_cmp_001_pay_basis($x['pay_basis']);
    $from=hrm_cmp_001_date($x['effective_from']);
    $to=empty($x['effective_to'])?null:hrm_cmp_001_date($x['effective_to']);
    $pred=empty($x['predecessor_mapping_id'])?null:(int)$x['predecessor_mapping_id'];
    if((int)$x['legal_entity_id']<=0){
      $error='legal_entity_unknown';
      return false;
    }
    if($currency===false||$basis===false||$from===false||($to!==null&&($to===false||$to<$from))||(int)$x['element_version_id']<=0||(int)$x['input_definition_id']<=0){
      $error='mapping_invalid';
      return false;
    }
    begin_transaction();
    if($pred!==null){
      $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_payroll_mappings WHERE mapping_id='
        .$pred.' LIMIT 2 FOR UPDATE');
      $p=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
      if(!$p||(int)$p['legal_entity_id']!==(int)$x['legal_entity_id']||$p['currency_code']!==$currency||$p['pay_basis']!==$basis){
        cancel_transaction();
        $error='mapping_predecessor_scope_mismatch';
        return false;
      }
      $q=db_query('SELECT mapping_id FROM '.TB_PREF.'hrm_comp_payroll_mappings WHERE predecessor_mapping_id='.$pred.' LIMIT 2 FOR UPDATE');
      if(!$q||db_num_rows($q)>0){
        cancel_transaction();
        $error='mapping_predecessor_already_superseded';
        return false;
      }
      if($p['effective_from']===$from&&$p['effective_to']===$to&&(int)$p['element_version_id']===(int)$x['element_version_id']
        &&(int)$p['input_definition_id']===(int)$x['input_definition_id']){
        commit_transaction();
        return array('mapping_id'=>$pred,'mapping_sha256'=>$p['mapping_sha256'],'unchanged'=>true);
      }
    }
    $entity=db_query('SELECT legal_entity_id FROM '.TB_PREF.'hrm_legal_entities WHERE legal_entity_id='.(int)$x['legal_entity_id']." AND entity_status='active' LIMIT 1");
    if(!$entity||!db_num_rows($entity)){
      cancel_transaction();
      $error='legal_entity_unknown';
      return false;
    }
    $error=payroll_mapping_target_refusal($x['element_version_id'],$x['input_definition_id'],$from,$to);
    if($error!==''){
      cancel_transaction();
      return false;
    }
    $error=null;
    $payload=array('legal_entity_id'=>(int)$x['legal_entity_id'],'currency_code'=>$currency,'pay_basis'=>$basis,'effective_from'=>$from,
      'effective_to'=>$to,'element_version_id'=>(int)$x['element_version_id'],'input_definition_id'=>(int)$x['input_definition_id'],
      'predecessor_mapping_id'=>$pred,'created_by'=>$actor);
    $sha=hrm_cmp_001_hash($payload);
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_payroll_mappings (legal_entity_id,currency_code,pay_basis,effective_from,effective_to,element_version_id,input_definition_id,predecessor_mapping_id,mapping_sha256,created_by) VALUES ('
      .$payload['legal_entity_id'].','.db_escape($currency).','.db_escape($basis).','.db_escape($from).','.($to===null?'NULL':db_escape($to))
      .','.$payload['element_version_id'].','.$payload['input_definition_id'].','.($pred===null?'NULL':$pred).','.db_escape($sha)
      .','.$actor.')';
    $id=hrm_cmp_001_insert_idempotent('hrm_comp_payroll_mappings','mapping_id','mapping_sha256',$sha,$sql,$error);
    if($id===false){
      cancel_transaction();
      return false;
    }
    commit_transaction();
    return array('mapping_id'=>$id,'mapping_sha256'=>$sha);
}

/** PAY-CORE-003 is the only payroll value handoff. CMP cannot calculate/post/pay/tax. */
function hrm_cmp_001_send_award_to_payroll($award_receipt_id,$payroll_period_id,$command_key,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $cmd=hrm_cmp_001_token($command_key,128);
    if($actor<=0||!current_user_has_access('SA_HRM_EXECUTE_COMPENSATION_PAYROLL')||!current_user_has_access('SA_HRM_EXECUTE_PAY_CORE_INPUT')||$cmd===false){
      $error='access_or_command_invalid';
      return false;
    }
    begin_transaction();
    $q=db_query('SELECT a.*,c.legal_entity_id,c.employee_id FROM '.TB_PREF.'hrm_comp_award_receipts a INNER JOIN '.TB_PREF
      .'hrm_comp_award_commands c ON c.award_command_id=a.award_command_id WHERE a.award_receipt_id='.(int)$award_receipt_id
      .' LIMIT 2 FOR UPDATE');
    $a=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$a){
      cancel_transaction();
      $error='award_receipt_missing';
      return false;
    }
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_payroll_handoffs WHERE command_key='.db_escape($cmd).' LIMIT 2 FOR UPDATE');
    if(!$q||db_num_rows($q)>1){
      cancel_transaction();
      $error='handoff_command_state_invalid';
      return false;
    }
    if(db_num_rows($q)===1){
      $old=db_fetch_assoc($q);
      if((int)$old['award_receipt_id']!==(int)$award_receipt_id){
        cancel_transaction();
        $error='handoff_replay_mismatch';
        return false;
      }
      commit_transaction();
      return $old;
    }
    $rel=hrm_tim_001_resolve_payroll_relationship((int)$a['assignment_id'],$a['effective_date'],true,$error);
    if($rel===false){
      cancel_transaction();
      return false;
    }
    $q=db_query('SELECT c.calendar_period_id FROM '.TB_PREF.'payroll_periods lp INNER JOIN '.TB_PREF.'hrm_payroll_legacy_period_conversion_receipts c ON c.legacy_period_id=lp.period_id WHERE lp.period_id='
      .(int)$payroll_period_id.' AND lp.from_date<='.db_escape($a['effective_date']).' AND lp.to_date>='.db_escape($a['effective_date'])
      .' LIMIT 2 FOR UPDATE');
    $period=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$period){
      cancel_transaction();
      $error='payroll_period_out_of_scope';
      return false;
    }
    $q=db_query('SELECT * FROM '.TB_PREF.'hrm_comp_payroll_mappings WHERE legal_entity_id='.(int)$a['legal_entity_id'].' AND currency_code='
      .db_escape($a['currency_code']).' AND pay_basis='.db_escape($a['pay_basis']).' AND effective_from<='.db_escape($a['effective_date'])
      .' AND (effective_to IS NULL OR effective_to>='.db_escape($a['effective_date']).') AND mapping_id NOT IN (SELECT predecessor_mapping_id FROM '
      .TB_PREF.'hrm_comp_payroll_mappings WHERE predecessor_mapping_id IS NOT NULL AND effective_from<='.db_escape($a['effective_date'])
      .') ORDER BY effective_from DESC,mapping_id DESC LIMIT 2 FOR UPDATE');
    $map=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$map){
      cancel_transaction();
      $error='payroll_mapping_ambiguous_or_missing';
      return false;
    }
    $source=hrm_cmp_001_hash(array('receipt_sha256'=>$a['receipt_sha256'],'mapping_sha256'=>$map['mapping_sha256'],'adapter_version'=>HRM_CMP_001_PAYROLL_ADAPTER_VERSION));
    $candidate=array('payroll_relationship_id'=>(int)$rel['payroll_relationship_id'],'assignment_id'=>(int)$a['assignment_id'],
      'element_version_id'=>(int)$map['element_version_id'],'input_definition_id'=>(int)$map['input_definition_id'],'effective_date'=>$a['effective_date'],
      'value_type'=>'decimal','value'=>$a['new_amount'],'source_kind'=>'hrm_cmp_001_base_award','source_event_id'=>(string)$award_receipt_id,
      'source_sha256'=>$source,'approval_evidence_sha256'=>$a['request_sha256']);
    $pc3=hrm_pay_core_003_write_approved_input($candidate,$error);
    if($pc3===false){
      cancel_transaction();
      return false;
    }
    $sha=hrm_cmp_001_hash(array('award_receipt_id'=>(int)$award_receipt_id,'payroll_relationship_id'=>(int)$rel['payroll_relationship_id'],
      'payroll_period_id'=>(int)$payroll_period_id,'calendar_period_id'=>(int)$period['calendar_period_id'],'assignment_id'=>(int)$a['assignment_id'],
      'approved_input_id'=>(int)$pc3['approved_input_id'],'approved_input_sha256'=>$pc3['input_sha256'],'adapter_version'=>HRM_CMP_001_PAYROLL_ADAPTER_VERSION,
      'command_key'=>$cmd,'executed_by'=>$actor));
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_payroll_handoffs (award_receipt_id,payroll_relationship_id,payroll_period_id,calendar_period_id,assignment_id,approved_input_id,approved_input_sha256,adapter_version,command_key,handoff_sha256,executed_by) VALUES ('
      .(int)$award_receipt_id.','.(int)$rel['payroll_relationship_id'].','.(int)$payroll_period_id.','.(int)$period['calendar_period_id']
      .','.(int)$a['assignment_id'].','.(int)$pc3['approved_input_id'].','.db_escape($pc3['input_sha256']).','.db_escape(HRM_CMP_001_PAYROLL_ADAPTER_VERSION)
      .','.db_escape($cmd).','.db_escape($sha).','.$actor.')';
    if(!db_query($sql)){
      cancel_transaction();
      $error='payroll_handoff_insert_failed';
      return false;
    }
    $id=(int)db_insert_id();
    commit_transaction();
    return array('handoff_id'=>$id,'handoff_sha256'=>$sha,'approved_input_id'=>(int)$pc3['approved_input_id'],'approved_input_sha256'=>$pc3['input_sha256']);
}

function hrm_cmp_001_reconcile_assignment($assignment_id,$as_of,$status,$evidence_sha256,$predecessor_id=null,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $date=hrm_cmp_001_date($as_of);
    $evidence=hrm_cmp_001_sha256($evidence_sha256);
    if($actor<=0||!current_user_has_access('SA_HRM_RECOVER_COMPENSATION')||$date===false||$evidence===false||!in_array($status,
      array('match','mismatch','quarantined','recovered'),true)){
      $error='reconciliation_invalid_or_unauthorized';
      return false;
    }
    begin_transaction();
    $current=hrm_cmp_001_current_base((int)$assignment_id,$date,true,$error);
    if(!$current){
      cancel_transaction();
      return false;
    }
    $q=db_query('SELECT employee_id FROM '.TB_PREF.'hrm_comp_cutover_receipts WHERE assignment_id='.(int)$assignment_id.' LIMIT 2 FOR UPDATE');
    $cut=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    $scope=$cut?hrm_cmp_001_resolve_employee_scope($cut['employee_id'],$date,true,$error):false;
    $legacy=$scope?hrm_cmp_001_legacy_base_source($scope,$date,true,$error):false;
    if(!$legacy){
      cancel_transaction();
      return false;
    }
    $a=hrm_cmp_001_decimal($current['amount']);
    $b=hrm_cmp_001_decimal($legacy['amount']);
    $diff=hrm_cmp_001_decimal_compare($a,$b)>=0?hrm_cmp_001_decimal_subtract($a,$b):hrm_cmp_001_decimal_subtract($b,$a);
    if(($status==='match')!==($diff==='0.000000')){
      cancel_transaction();
      $error='reconciliation_status_mismatch';
      return false;
    }
    $pred=$predecessor_id===null?null:(int)$predecessor_id;
    $q=db_query('SELECT reconciliation_id FROM '.TB_PREF.'hrm_comp_reconciliations WHERE assignment_id='.(int)$assignment_id
      .' ORDER BY reconciliation_id DESC LIMIT 1 FOR UPDATE');
    $latest=$q&&db_num_rows($q)===1?(int)db_fetch_assoc($q)['reconciliation_id']:null;
    if(($latest===null&&$pred!==null)||($latest!==null&&$pred!==$latest)){
      cancel_transaction();
      $error='reconciliation_predecessor_mismatch';
      return false;
    }
    $sha=hrm_cmp_001_hash(array('assignment_id'=>(int)$assignment_id,'as_of_date'=>$date,'governed_amount'=>$a,'legacy_amount'=>$b,
      'difference_amount'=>$diff,'status_token'=>$status,'evidence_sha256'=>$evidence,'predecessor_reconciliation_id'=>$pred,
      'reviewed_by'=>$actor));
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_reconciliations (assignment_id,as_of_date,governed_amount,legacy_amount,difference_amount,status_token,evidence_sha256,predecessor_reconciliation_id,reconciliation_sha256,reviewed_by) VALUES ('
      .(int)$assignment_id.','.db_escape($date).','.db_escape($a).','.db_escape($b).','.db_escape($diff).','.db_escape($status)
      .','.db_escape($evidence).','.($pred===null?'NULL':$pred).','.db_escape($sha).','.$actor.')';
    $id=hrm_cmp_001_insert_idempotent('hrm_comp_reconciliations','reconciliation_id','reconciliation_sha256',$sha,$sql,$error);
    if($id===false){
      cancel_transaction();
      return false;
    }
    commit_transaction();
    return array('reconciliation_id'=>$id,'reconciliation_sha256'=>$sha);
}
function hrm_cmp_001_record_recovery($reconciliation_id,$action_token,$evidence_sha256,&$error=null)
{
    $error=null;
    $actor=current_user_id_or_zero();
    $action=hrm_cmp_001_token($action_token,48);
    $evidence=hrm_cmp_001_sha256($evidence_sha256);
    if($actor<=0||!current_user_has_access('SA_HRM_RECOVER_COMPENSATION')||$action===false||$evidence===false){
      $error='recovery_invalid_or_unauthorized';
      return false;
    }
    begin_transaction();
    $q=db_query('SELECT reconciliation_sha256,status_token,reviewed_by FROM '.TB_PREF.'hrm_comp_reconciliations WHERE reconciliation_id='
      .(int)$reconciliation_id.' LIMIT 2 FOR UPDATE');
    $r=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
    if(!$r||$actor===(int)$r['reviewed_by']||!in_array($r['status_token'],array('mismatch','quarantined'),true)){
      cancel_transaction();
      $error='distinct_recovery_executor_required';
      return false;
    }
    $sha=hrm_cmp_001_hash(array('reconciliation_id'=>(int)$reconciliation_id,'action_token'=>$action,'source_sha256'=>$r['reconciliation_sha256'],
      'evidence_sha256'=>$evidence,'executed_by'=>$actor));
    $sql='INSERT INTO '.TB_PREF.'hrm_comp_recovery_evidence (reconciliation_id,action_token,source_sha256,evidence_sha256,recovery_sha256,executed_by) VALUES ('
      .(int)$reconciliation_id.','.db_escape($action).','.db_escape($r['reconciliation_sha256']).','.db_escape($evidence)
      .','.db_escape($sha).','.$actor.')';
    $id=hrm_cmp_001_insert_idempotent('hrm_comp_recovery_evidence','recovery_evidence_id','recovery_sha256',$sha,$sql,$error);
    if($id===false){
      cancel_transaction();
      return false;
    }
    commit_transaction();
    return array('recovery_evidence_id'=>$id,'recovery_sha256'=>$sha);
}

/**
 * The newest salary range version of a range code in a legal entity: the predecessor of its next version.
 *
 * @param int $legal_entity_id Legal entity
 * @param string $range_code Range code
 * @return int|null The id, or null when there is none yet
 */
function hrm_compensation_latest_range_version_id($legal_entity_id, $range_code) {
	$q = db_query('SELECT range_version_id FROM '.TB_PREF.'hrm_comp_salary_ranges WHERE legal_entity_id='.(int)$legal_entity_id.' AND range_code='
		.db_escape($range_code).' ORDER BY effective_from DESC,range_version_id DESC LIMIT 1');
	if ($q && db_num_rows($q) === 1) {
		$row = db_fetch_assoc($q);
		return (int)$row['range_version_id'];
	}
	return null;
}

/**
 * The newest review cycle of a cycle code in a legal entity: the predecessor of its next version.
 *
 * @param int $legal_entity_id Legal entity
 * @param string $cycle_code Cycle code
 * @return int|null The id, or null when there is none yet
 */
function hrm_compensation_latest_review_cycle_id($legal_entity_id, $cycle_code) {
	$q = db_query('SELECT review_cycle_id FROM '.TB_PREF.'hrm_comp_review_cycles WHERE legal_entity_id='.(int)$legal_entity_id.' AND cycle_code='
		.db_escape($cycle_code).' ORDER BY review_cycle_id DESC LIMIT 1');
	if ($q && db_num_rows($q) === 1) {
		$row = db_fetch_assoc($q);
		return (int)$row['review_cycle_id'];
	}
	return null;
}

/**
 * The newest budget version of a review cycle in one currency: the predecessor of its next version.
 *
 * @param int $review_cycle_id Review cycle
 * @param string $currency_code Currency code
 * @return int|null The id, or null when there is none yet
 */
function hrm_compensation_latest_budget_version_id($review_cycle_id, $currency_code) {
	$q = db_query('SELECT budget_version_id FROM '.TB_PREF.'hrm_comp_budgets WHERE review_cycle_id='.(int)$review_cycle_id.' AND currency_code='
		.db_escape($currency_code).' ORDER BY budget_version_id DESC LIMIT 1');
	if ($q && db_num_rows($q) === 1) {
		$row = db_fetch_assoc($q);
		return (int)$row['budget_version_id'];
	}
	return null;
}

/**
 * The newest payroll mapping of a legal entity, currency and pay basis: the predecessor of its next version.
 *
 * @param int $legal_entity_id Legal entity
 * @param string $currency_code Currency code
 * @param string $pay_basis Pay basis
 * @return int|null The id, or null when there is none yet
 */
function hrm_compensation_latest_payroll_mapping_id($legal_entity_id, $currency_code, $pay_basis) {
	$q = db_query('SELECT mapping_id FROM '.TB_PREF.'hrm_comp_payroll_mappings WHERE legal_entity_id='.(int)$legal_entity_id.' AND currency_code='
		.db_escape($currency_code).' AND pay_basis='.db_escape($pay_basis).' ORDER BY mapping_id DESC LIMIT 1');
	if ($q && db_num_rows($q) === 1) {
		$row = db_fetch_assoc($q);
		return (int)$row['mapping_id'];
	}
	return null;
}
