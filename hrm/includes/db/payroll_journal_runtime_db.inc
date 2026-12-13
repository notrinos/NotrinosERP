<?php
/**
 * PAY-GL-001 governed runtime.
 *
 * This is the sole production authority for PAY-GL-001 mapping publication,
 * journal intent creation, independent reconciliation, GL posting and recovery.
 * The finance review of a reconciled journal is decided in the shared approval workflow.
 * No payment, bank or statutory filing authority is provided here.
 */
require_once(__DIR__.'/../../../includes/db/query_rows.inc');
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once($path_to_root.'/hrm/includes/payroll/payroll_journal_contract.inc');
include_once($path_to_root.'/hrm/includes/db/payroll_result_approval_governance_db.inc');
include_once($path_to_root.'/hrm/includes/db/migration_readiness_db.inc');
include_once($path_to_root.'/includes/db/audit_trail_db.inc');
include_once($path_to_root.'/includes/db/domain_audit_db.inc');
include_once($path_to_root.'/gl/includes/db/gl_db_trans.inc');
include_once($path_to_root.'/gl/includes/db/gl_journal.inc');
include_once($path_to_root.'/admin/db/transactions_db.inc');
include_once($path_to_root.'/includes/tracking/tracking_values_db.inc');
include_once($path_to_root.'/hrm/includes/db/pay_tracking_reference_authority_db.inc');
include_once($path_to_root.'/hrm/includes/db/pay_native_classification_validation_db.inc');
include_once($path_to_root.'/includes/date_functions.inc');

function pay_gl_001_runtime_fail(&$error,$code){$error=$code;return false;}
function pay_gl_001_current_company(){return isset($_SESSION['wa_current_user']->company)?(int)$_SESSION['wa_current_user']->company:0;}
/** Check the actor's journal permission and whether the company has activated advanced payroll. */
function pay_gl_001_require_access($permission, &$error)
{
    if (!current_user_has_access($permission))
        return pay_gl_001_runtime_fail($error, 'permission_denied');
    if (!\Notrinos\Payroll\PayrollPro::connectionAllowsFeatures())
        return pay_gl_001_runtime_fail($error, 'payroll_pro_unavailable');
    return true;
}
function pay_gl_001_now(){return date('Y-m-d H:i:s');}
function pay_gl_001_minor_decimal($minor){return number_format(((int)$minor)/100,2,'.','');}
function pay_gl_001_scope_lock($company){$q=db_query("SELECT value FROM ".TB_PREF."sys_prefs WHERE name='coy_name' AND category='setup.company' FOR UPDATE");return $q!==false&&db_num_rows($q)===1;}
function pay_gl_001_assert_scope($company,&$error){return (int)$company===pay_gl_001_current_company()?true:pay_gl_001_runtime_fail($error,'company_scope_denied');}
function pay_gl_001_account_exists($account){$q=db_query("SELECT account_code FROM ".TB_PREF."chart_master WHERE account_code=".db_escape($account)." LIMIT 2");return $q&&db_num_rows($q)===1;}
function pay_gl_001_dimension_open($id){$id=(int)$id;return $id===0||(!dimension_is_closed($id));}

/** Convert an immutable PAY-CORE decimal amount to an exact two-decimal minor amount. */
function pay_gl_001_decimal_to_minor($value,&$error=null){
 $error=null;
 $s=trim((string)$value);
 if(!preg_match('/^[0-9]+(?:\.[0-9]+)?$/D',$s))return pay_gl_001_runtime_fail($error,'payroll_amount_invalid');
 $parts=explode('.',$s,2);
 $fraction=isset($parts[1])?$parts[1]:'';
 if(strlen($fraction)>2&&trim(substr($fraction,2),'0')!=='')return pay_gl_001_runtime_fail($error,'payroll_amount_precision_unsupported');
 $fraction=str_pad(substr($fraction,0,2),2,'0');
 $minor=(int)($parts[0].$fraction);
 return $minor>0?$minor:pay_gl_001_runtime_fail($error,'payroll_amount_not_positive');
}

/** Persist one maker preparation through the existing append-only PAY-AUD chain. */
function pay_gl_001_stage_event($kind,$company,$legal,$payloadSha,&$error=null){
 $error=null;$actor=current_user_id_or_zero();if($actor<=0||!is_sha256_hex($payloadSha)||!function_exists('append_domain_audit_event'))return pay_gl_001_runtime_fail($error,'maker_evidence_unavailable');
 $event=append_domain_audit_event(array('company_id'=>(int)$company,'legal_entity_id'=>(int)$legal,'entity_type'=>'pay-gl-001-'
   .$kind,'entity_key'=>$payloadSha,'action'=>'prepared','reason_code'=>$kind.'-prepared','restricted_diff'=>array('stage_sha256'=>$payloadSha,
   'maker_id'=>$actor),'security_context'=>array('actor_user_id'=>$actor,'company_id'=>(int)$company,'role_id'=>0,'role_set'=>array(),
   'auth_method'=>'system')));
 if(!is_array($event)||!isset($event['event_hash']))return pay_gl_001_runtime_fail($error,'maker_evidence_append_failed');return array('maker_id'=>$actor,'stage_sha256'=>$payloadSha,'event_hash'=>$event['event_hash']);
}

/** Resolve one immutable maker preparation from PAY-AUD evidence. */
function pay_gl_001_require_stage_event($kind,$company,$legal,$payloadSha,&$error=null){
 $error=null;
 if(!is_sha256_hex($payloadSha)||!function_exists('append_domain_audit_event'))return pay_gl_001_runtime_fail($error,'maker_evidence_unavailable');
 $rows=db_query_rows("SELECT actor_user_id,restricted_diff,event_hash FROM ".TB_PREF."domain_audit_events WHERE company_id="
   .db_escape((int)$company)." AND legal_entity_id=".db_escape((int)$legal)." AND entity_type=".db_escape('pay-gl-001-'.$kind)
   ." AND action='prepared' AND reason_code=".db_escape($kind.'-prepared')." ORDER BY event_id DESC LIMIT 2");
 if($rows===false||!count($rows))return pay_gl_001_runtime_fail($error,'maker_evidence_missing');
 foreach($rows as $r){
   $diff=json_decode((string)$r['restricted_diff'],true);
   if(is_array($diff)&&isset($diff['stage_sha256'])&&hash_equals((string)$diff['stage_sha256'],$payloadSha)&&(int)$r['actor_user_id']>0)return array('maker_id'=>(int)$r['actor_user_id'],
     'stage_sha256'=>$payloadSha,'event_hash'=>$r['event_hash']);
 }
 return pay_gl_001_runtime_fail($error,'maker_evidence_mismatch');
}

/** Canonicalize a mapping draft before maker evidence is staged. */
function pay_gl_001_mapping_draft(array $spec,&$error=null){
 $error=null;
 $company=(int)((isset($spec['company_id'])?$spec['company_id']:-1));
 $legal=(int)((isset($spec['legal_entity_id'])?$spec['legal_entity_id']:0));
 $key=(string)((isset($spec['mapping_key'])?$spec['mapping_key']:''));
 $from=(string)((isset($spec['effective_from'])?$spec['effective_from']:''));
 $to=array_key_exists('effective_to',$spec)?$spec['effective_to']:null;
 $rules=isset($spec['rules'])?$spec['rules']:array();
 if($company<0||$legal<=0||!pay_gl_001_token($key,96)||!pay_gl_001_date($from)||($to!==null&&!pay_gl_001_date($to))||!is_array($rules)||
   !count($rules))return pay_gl_001_runtime_fail($error,'mapping_scope_invalid');
 $canon=array();
 foreach(array_values($rules) as $r){
   if(!is_array($r))return pay_gl_001_runtime_fail($error,'mapping_rule_invalid');
   $x=array('company_id'=>$company,'legal_entity_id'=>$legal,'mapping_key'=>$key,'effective_from'=>$from,'effective_to'=>$to,
     'source_kind'=>isset($r['source_kind'])?$r['source_kind']:'','source_key'=>isset($r['source_key'])?$r['source_key']:'',
     'entry_side'=>isset($r['entry_side'])?$r['entry_side']:'','account_code'=>isset($r['account_code'])?$r['account_code']:'',
     'dimension1_axis_code'=>array_key_exists('dimension1_axis_code',$r)?$r['dimension1_axis_code']:null,'dimension2_axis_code'=>array_key_exists('dimension2_axis_code',
     $r)?$r['dimension2_axis_code']:null,'suspense_allowed'=>!empty($r['suspense_allowed'])?1:0,'maker_id'=>1,'checker_id'=>2);
   if(!pay_gl_001_validate_mapping_rule($x,$error))return false;
   unset($x['maker_id'],$x['checker_id']);
   $x['rule_no']=count($canon)+1;
   $canon[]=$x;
 }
 return array('company_id'=>$company,'legal_entity_id'=>$legal,'mapping_key'=>$key,'effective_from'=>$from,'effective_to'=>$to,
   'rules'=>$canon);
}

/** Return the stable digest for one governed mapping draft. */
function pay_gl_001_mapping_draft_sha256(array $draft){return pay_gl_001_hash(array('company_id'=>(int)$draft['company_id'],'legal_entity_id'=>(int)$draft['legal_entity_id'],'mapping_key'=>(string)$draft['mapping_key'],'effective_from'=>(string)$draft['effective_from'],'effective_to'=>$draft['effective_to'],'rules'=>$draft['rules']));}

/** Stage a governed mapping as an authenticated maker action. */
function pay_gl_001_prepare_mapping(array $spec,&$error=null){
 $error=null;
 if(!pay_gl_001_require_access(PAY_GL_001_REVIEW_PERMISSION,$error))return false;
 $actor=current_user_id_or_zero();
 $draft=pay_gl_001_mapping_draft($spec,$error);
 if($draft===false||!pay_gl_001_assert_scope($draft['company_id'],$error)||$actor<=0)return false;
 $sha=pay_gl_001_mapping_draft_sha256($draft);
 $existing=pay_gl_001_require_stage_event('mapping',(int)$draft['company_id'],(int)$draft['legal_entity_id'],$sha,$existingError);
 if($existing!==false)return array('mapping_preparation_sha256'=>$sha,'maker_id'=>(int)$existing['maker_id'],'maker_evidence'=>$existing['event_hash'],
   'idempotent'=>true);
 $stage=pay_gl_001_stage_event('mapping',(int)$draft['company_id'],(int)$draft['legal_entity_id'],$sha,$error);
 if($stage===false)return false;
 return array('mapping_preparation_sha256'=>$sha,'maker_id'=>$actor,'maker_evidence'=>$stage['event_hash'],'idempotent'=>false);
}

/** Derive immutable PAY-CORE source-line facts for the exact approved result set. */
function pay_gl_001_core_line_facts(array $p,array $results,&$error=null){
 if(isset($GLOBALS['pay_glb_001_native_finance_owner']))return pay_glb_001_native_finance_line_facts($p,$results,$error);
 $error=null;
 $facts=array();
 $seen=array();
 foreach($results['rows'] as $result){
   $rid=(int)$result['result_id'];
   $resultSha=(string)$result['result_sha256'];
   if(!function_exists('hrm_pay_core_004_recompute_integrity'))return pay_gl_001_runtime_fail($error,'core_010_line_integrity_unavailable');
   $integrity=hrm_pay_core_004_recompute_integrity($rid,$integrityError);
   if($integrity===false||!hash_equals($resultSha,(string)$integrity['result_sha256']))return pay_gl_001_runtime_fail($error,
     'core_010_line_integrity_mismatch');
   $rows=db_query_rows("SELECT result_line_id,line_no,element_version_id,line_kind,amount,line_sha256 FROM ".TB_PREF
     ."hrm_pay_core_004_result_lines WHERE result_id=".db_escape($rid)." ORDER BY line_no,result_line_id");
   if($rows===false||!count($rows))return pay_gl_001_runtime_fail($error,'core_010_result_lines_missing');
   foreach($rows as $line){
     $minor=pay_gl_001_decimal_to_minor($line['amount'],$amountError);
     if($minor===false)return pay_gl_001_runtime_fail($error,$amountError);
     $sourceKey='element_version:'.(int)$line['element_version_id'];
     $lineKey='result:'.$rid.'-line:'.(int)$line['line_no'];
     $memo='pc10-'.substr($resultSha,0,16).'-'.(int)$line['line_no'];
     $identity=$resultSha.'|'.$lineKey;
     if(isset($seen[$identity]))return pay_gl_001_runtime_fail($error,'core_010_line_identity_duplicate');
     $seen[$identity]=true;
     $facts[$identity]=array('source_result_sha256'=>$resultSha,'source_line_key'=>$lineKey,'source_kind'=>'element','source_key'=>$sourceKey,
       'amount_minor'=>$minor,'memo_code'=>$memo,'result_line_id'=>(int)$line['result_line_id'],'line_no'=>(int)$line['line_no']);
   }
 }
 return $facts;
}

/** Publish one immutable effective-dated mapping snapshot after maker/checker review. */
function pay_gl_001_publish_mapping(array $spec,&$error=null){
 $error=null;if(!pay_gl_001_require_access(PAY_GL_001_REVIEW_PERMISSION,$error))return false;
 $draft=pay_gl_001_mapping_draft($spec,$error);if($draft===false)return false;$company=(int)$draft['company_id'];$legal=(int)$draft['legal_entity_id'];$checker=current_user_id_or_zero();$prepSha=(string)((isset($spec['mapping_preparation_sha256'])?$spec['mapping_preparation_sha256']:''));
 if(!pay_gl_001_assert_scope($company,$error)||$checker<=0||!is_sha256_hex($prepSha))return pay_gl_001_runtime_fail($error,
   'mapping_preparation_required');
 $draftSha=pay_gl_001_mapping_draft_sha256($draft);
 if(!hash_equals($draftSha,$prepSha))return pay_gl_001_runtime_fail($error,'mapping_preparation_mismatch');
 $stage=pay_gl_001_require_stage_event('mapping',$company,$legal,$draftSha,$error);
 if($stage===false)return false;
 $maker=(int)$stage['maker_id'];
 if(isset($spec['maker_id'])&&(int)$spec['maker_id']!==$maker)return pay_gl_001_runtime_fail($error,'mapping_maker_evidence_mismatch');
 if($maker<=0||$maker===$checker)return pay_gl_001_runtime_fail($error,'mapping_maker_checker_invalid');
 $mapping_key=$draft['mapping_key'];
 $from=$draft['effective_from'];
 $to=$draft['effective_to'];
 $canon=array();
 foreach($draft['rules'] as $i=>$r){
   $r=array_merge($r,array('company_id'=>$company,'legal_entity_id'=>$legal,'mapping_key'=>$mapping_key,'effective_from'=>$from,
     'effective_to'=>$to,'maker_id'=>$maker,'checker_id'=>$checker));
   if(!pay_gl_001_validate_mapping_rule($r,$error))return false;
   $r['rule_sha256']=pay_gl_001_mapping_rule_sha256($r);
   $r['rule_no']=$i+1;
   $canon[]=$r;
 }
 $snapshot=pay_gl_001_mapping_snapshot($canon,$error);if($snapshot===false)return false;
 begin_transaction();if(!pay_gl_001_scope_lock($company)){cancel_transaction();return pay_gl_001_runtime_fail($error,'mapping_lock_failed');}
 $existing=db_query_single_row("SELECT mapping_version_id,mapping_snapshot_sha256 FROM ".TB_PREF."hrm_pay_gl_001_mapping_versions WHERE mapping_snapshot_sha256=".db_escape($snapshot)." LIMIT 2");
 if($existing){commit_transaction();return array('mapping_version_id'=>(int)$existing['mapping_version_id'],'mapping_snapshot_sha256'=>$snapshot,'idempotent'=>true);}
 $overlap=db_query_rows("SELECT mapping_version_id FROM ".TB_PREF."hrm_pay_gl_001_mapping_versions WHERE company_id=".db_escape($company)." AND legal_entity_id=".db_escape($legal)." AND mapping_key=".db_escape($mapping_key)." AND effective_from<=".db_escape($to===null?'9999-12-31':$to)." AND (effective_to IS NULL OR effective_to>=".db_escape($from).") FOR UPDATE");
 if($overlap===false||count($overlap)){cancel_transaction();return pay_gl_001_runtime_fail($error,'mapping_ambiguous');}
 $now=pay_gl_001_now();
 $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_mapping_versions (company_id,legal_entity_id,mapping_key,effective_from,effective_to,"
   ."maker_id,checker_id,approved_at,mapping_snapshot_sha256,created_at) VALUES (".db_escape($company).",".db_escape($legal)
   .",".db_escape($mapping_key).",".db_escape($from).",".($to===null?'NULL':db_escape($to)).",".db_escape($maker).",".db_escape($checker)
   .",".db_escape($now).",".db_escape($snapshot).",".db_escape($now).")";
 if(!db_query($sql)){cancel_transaction();return pay_gl_001_runtime_fail($error,'mapping_insert_failed');}$vid=(int)db_insert_id();
 foreach($canon as $r){
   $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_mapping_rules (mapping_version_id,rule_no,source_kind,source_key,entry_side,"
     ."account_code,dimension1_axis_code,dimension2_axis_code,suspense_allowed,rule_sha256,created_at) "
     ."VALUES (".db_escape($vid).",".db_escape($r['rule_no']).",".db_escape($r['source_kind']).",".db_escape($r['source_key'])
     .",".db_escape($r['entry_side']).",".db_escape($r['account_code']).",".($r['dimension1_axis_code']===null?'NULL':db_escape($r['dimension1_axis_code']))
     .",".($r['dimension2_axis_code']===null?'NULL':db_escape($r['dimension2_axis_code'])).",".db_escape(!empty($r['suspense_allowed'])?1:0)
     .",".db_escape($r['rule_sha256']).",".db_escape($now).")";
   if(!db_query($sql)){
     cancel_transaction();
     return pay_gl_001_runtime_fail($error,'mapping_rule_insert_failed');
   }
 }
 commit_transaction();return array('mapping_version_id'=>$vid,'mapping_snapshot_sha256'=>$snapshot,'idempotent'=>false);
}

/** Load and reconstitute the exact immutable mapping snapshot; ambiguity/missing is fail-closed. */
function pay_gl_001_load_mapping_snapshot($sha,$company,$legal,$date,&$error=null){
 $error=null;if(!is_sha256_hex($sha)||!pay_gl_001_date($date)||!pay_gl_001_assert_scope($company,$error))return false;
 $v=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_mapping_versions WHERE mapping_snapshot_sha256=".db_escape($sha)." AND company_id=".db_escape((int)$company)." AND legal_entity_id=".db_escape((int)$legal)." AND effective_from<=".db_escape($date)." AND (effective_to IS NULL OR effective_to>=".db_escape($date).") LIMIT 2");
 if(!$v)return pay_gl_001_runtime_fail($error,'mapping_missing_or_inactive');
 $rows=db_query_rows("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_mapping_rules WHERE mapping_version_id=".db_escape((int)$v['mapping_version_id'])." ORDER BY rule_no");
 if($rows===false||!count($rows))return pay_gl_001_runtime_fail($error,'mapping_missing');
 $rules=array();
 foreach($rows as $r){
   $x=array('company_id'=>(int)$company,'legal_entity_id'=>(int)$legal,'mapping_key'=>$v['mapping_key'],'effective_from'=>$v['effective_from'],
     'effective_to'=>$v['effective_to'],'source_kind'=>$r['source_kind'],'source_key'=>$r['source_key'],'entry_side'=>$r['entry_side'],
     'account_code'=>$r['account_code'],'dimension1_axis_code'=>$r['dimension1_axis_code'],'dimension2_axis_code'=>$r['dimension2_axis_code'],
     'suspense_allowed'=>(int)$r['suspense_allowed'],'maker_id'=>(int)$v['maker_id'],'checker_id'=>(int)$v['checker_id']);
   if(!pay_gl_001_validate_mapping_rule($x,$error)||!hash_equals(pay_gl_001_mapping_rule_sha256($x),$r['rule_sha256']))return pay_gl_001_runtime_fail($error,
     'mapping_rule_hash_mismatch');
   $x['rule_sha256']=$r['rule_sha256'];
   $rules[]=$x;
 }
 if(!hash_equals(pay_gl_001_mapping_snapshot($rules,$error),$sha))return pay_gl_001_runtime_fail($error,'mapping_snapshot_hash_mismatch');
 return array('version'=>$v,'rules'=>$rules);
}

/** Dispatch from an actual approval version; v2 requires the native outer owner and fresh source. */
function pay_gl_001_require_versioned_owner($action,array $p,&$error=null){
 $original=$p;
 if(!isset($p['approval_sha256'],$p['result_set_sha256'])){
  if(empty($p['journal_intent_id']))return pay_gl_001_runtime_fail($error,'actual_journal_custody_required');
  $p=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_journal_intents WHERE journal_intent_id=".(int)$p['journal_intent_id']." LIMIT 2");
  if(!$p)return pay_gl_001_runtime_fail($error,'actual_journal_custody_required');
 }
 $q=db_query("SELECT i.projection_contract_version FROM ".TB_PREF."hrm_pay_core_010_approvals a JOIN ".TB_PREF."hrm_pay_core_010_approval_intents i ON i.approval_intent_id=a.approval_intent_id WHERE a.approval_sha256=".db_escape($p['approval_sha256'])." AND a.result_set_sha256=".db_escape($p['result_set_sha256'])." LIMIT 2");
 if(!$q||db_num_rows($q)!==1)return pay_gl_001_runtime_fail($error,'actual_payroll_approval_version_required');$r=db_fetch_assoc($q);
 if($r['projection_contract_version']===HRM_PAY_CORE_010_PROJECTION_CONTRACT_VERSION)return true;
 if($r['projection_contract_version']!=='native-result-v2')return pay_gl_001_runtime_fail($error,'unsupported_payroll_approval_version');
 foreach($original as $field=>$value)if(isset($p[$field])){
  if(is_array($value)||is_array($p[$field])){
   if($value!==$p[$field])return pay_gl_001_runtime_fail($error,'native_journal_descriptor_mismatch');
  }elseif(!is_scalar($value)||!is_scalar($p[$field])||(string)$value!==(string)$p[$field])return pay_gl_001_runtime_fail($error,'native_journal_descriptor_mismatch');
 }
 if(!isset($GLOBALS['pay_glb_001_native_finance_owner']))return pay_gl_001_runtime_fail($error,'native_finance_owned_source_admission_required');
 global $path_to_root;require_once $path_to_root.'/hrm/includes/db/payroll_native_finance_db.inc';
 return pay_glb_001_native_finance_engine_guard($action,$p,$error);
}

/** Retain v1's period-wide custody; supply the complete selected v2 set only through its owned dispatch. */
function pay_gl_001_result_set_for_custody(array $p,&$error=null){
 if(!pay_gl_001_require_versioned_owner('gl_intent',$p,$error))return false;
 if(isset($GLOBALS['pay_glb_001_native_finance_owner']))return pay_glb_001_native_finance_results($p,$error);
 return hrm_pay_core_010_result_set_for_period((int)$p['payroll_period_id'],false,$error);
}

/** Verify an unsuperseded immutable PAY-CORE-010 approval for the exact result custody. */
function pay_gl_001_require_core_010_approval(array $p,&$error){
 $sql="SELECT a.approval_id,a.approval_intent_id,a.payroll_period_id approval_period_id,"
   ."a.result_set_sha256 approval_result_set_sha256,a.projection_set_sha256 "
   ."approval_projection_set_sha256,a.intent_sha256 approval_intent_sha256,a.approval_draft_id,"
   ."a.decision_token,a.approver_id,a.approval_sha256,i.payroll_period_id intent_period_id,"
   ."i.calendar_period_id,i.payroll_group_id,i.group_version_id,i.legal_entity_id,i.result_set_sha256 "
   ."intent_result_set_sha256,i.result_count,i.gross_amount,i.deduction_amount,i.net_amount,"
   ."i.projection_contract_version,i.projection_set_sha256 intent_projection_set_sha256,"
   ."i.cutover_transition_sha256,i.command_key,i.command_sha256,i.maker_id,i.intent_sha256 FROM ".TB_PREF."hrm_pay_core_010_approvals a JOIN "
   .TB_PREF."hrm_pay_core_010_approval_intents i ON i.approval_intent_id=a.approval_intent_id WHERE a.approval_sha256=".db_escape($p['approval_sha256'])
   ." AND a.result_set_sha256=".db_escape($p['result_set_sha256'])." AND i.result_set_sha256=".db_escape($p['result_set_sha256'])
   ." AND i.payroll_period_id=".db_escape((int)$p['payroll_period_id'])." AND i.payroll_group_id=".db_escape((int)$p['payroll_group_id'])
   ." AND i.legal_entity_id=".db_escape((int)$p['legal_entity_id'])." LIMIT 2";
 $a=db_query_single_row($sql);
 if(!$a||strtolower((string)$a['decision_token'])!=='approved'||(int)$a['approval_period_id']!==(int)$p['payroll_period_id']||
   (int)$a['intent_period_id']!==(int)$p['payroll_period_id']||(int)$a['payroll_group_id']!==(int)$p['payroll_group_id']||(int)$a['legal_entity_id']!==(int)$p['legal_entity_id']||
   !hash_equals((string)$a['approval_result_set_sha256'],(string)$a['intent_result_set_sha256'])||!hash_equals((string)$a['approval_projection_set_sha256'],
   (string)$a['intent_projection_set_sha256'])||!hash_equals((string)$a['approval_intent_sha256'],(string)$a['intent_sha256']))return pay_gl_001_runtime_fail($error,
   'core_010_approval_mismatch');
 if($a['projection_contract_version']==='native-result-v2'){if(!isset($GLOBALS['pay_glb_001_native_finance_owner']))return pay_gl_001_runtime_fail($error,'native_finance_owned_source_admission_required');global $path_to_root;require_once $path_to_root.'/hrm/includes/db/payroll_native_finance_db.inc';return pay_glb_001_native_finance_core_approval($p,$a,$error);}
 $intent=hrm_pay_core_010_approval_intent(array('payroll_period_id'=>(int)$a['intent_period_id'],'calendar_period_id'=>(int)$a['calendar_period_id'],
   'payroll_group_id'=>(int)$a['payroll_group_id'],'group_version_id'=>(int)$a['group_version_id'],'legal_entity_id'=>(int)$a['legal_entity_id'],
   'result_set_sha256'=>$a['intent_result_set_sha256'],'result_count'=>(int)$a['result_count'],'gross_amount'=>$a['gross_amount'],
   'deduction_amount'=>$a['deduction_amount'],'net_amount'=>$a['net_amount'],'projection_set_sha256'=>$a['intent_projection_set_sha256'],
   'cutover_transition_sha256'=>$a['cutover_transition_sha256'],'command_key'=>$a['command_key'],'maker_id'=>(int)$a['maker_id']),
   $intentError);
 if($intent===false||!hash_equals((string)$intent['command_sha256'],(string)$a['command_sha256'])||!hash_equals((string)$intent['intent_sha256'],(string)$a['intent_sha256'])||$a['projection_contract_version']!==HRM_PAY_CORE_010_PROJECTION_CONTRACT_VERSION)return pay_gl_001_runtime_fail($error,'core_010_intent_hash_mismatch');
 $proof=hrm_pay_core_010_approval(array('intent_id'=>(int)$a['approval_intent_id'],'payroll_period_id'=>(int)$a['approval_period_id'],
   'result_set_sha256'=>$a['approval_result_set_sha256'],'projection_set_sha256'=>$a['approval_projection_set_sha256'],'intent_sha256'=>$a['approval_intent_sha256'],
   'approval_draft_id'=>(int)$a['approval_draft_id'],'decision_token'=>$a['decision_token'],'approver_id'=>(int)$a['approver_id'],
   'maker_id'=>(int)$a['maker_id']),$approvalError);
 if($proof===false||!hash_equals((string)$proof['approval_sha256'],(string)$a['approval_sha256']))return pay_gl_001_runtime_fail($error,'core_010_approval_hash_mismatch');
 $scope=hrm_pay_core_010_period_scope((int)$p['payroll_period_id'],false,$scopeError);$state=$scope!==false?hrm_pay_core_010_state_for_scope(array('payroll_group_id'=>(int)$scope['payroll_group_id'],'legal_entity_id'=>(int)$scope['legal_entity_id']),false,$stateError):false;
 $results=$scope!==false?hrm_pay_core_010_result_set_for_period((int)$p['payroll_period_id'],false,$resultError):false;
 $projectionRows=$results!==false?db_query_rows("SELECT result_id,result_sha256,projection_sha256 FROM ".TB_PREF."hrm_pay_core_010_projections WHERE payroll_period_id=".db_escape((int)$p['payroll_period_id'])." ORDER BY result_id"):false;
 $projections=$projectionRows!==false?hrm_pay_core_010_projection_set($projectionRows,$projectionError):false;$projectionMembersMatch=$projectionRows!==false&&$results!==false&&count($projectionRows)===count($results['set']['results']);
 if($projectionMembersMatch)foreach($results['set']['results'] as $i=>$current){if((int)$projectionRows[$i]['result_id']!==(int)$current['result_id']||!hash_equals((string)$projectionRows[$i]['result_sha256'],(string)$current['result_sha256'])){$projectionMembersMatch=false;break;}}
 if($scope===false||$state===false||$results===false||$projectionRows===false||$projections===false||!$projectionMembersMatch||
   (int)$scope['payroll_group_id']!==(int)$p['payroll_group_id']||(int)$scope['legal_entity_id']!==(int)$p['legal_entity_id']||
   (int)$scope['calendar_period_id']!==(int)$a['calendar_period_id']||(int)$scope['group_version_id']!==(int)$a['group_version_id']||
   $state['state']!=='active_new'||!is_sha256_hex($state['transition_sha256'])||!hash_equals((string)$state['transition_sha256'],
   (string)$a['cutover_transition_sha256'])||!hash_equals((string)$results['set']['result_set_sha256'],(string)$a['intent_result_set_sha256'])||
   !hash_equals((string)$projections['projection_set_sha256'],(string)$a['intent_projection_set_sha256'])||(int)$projections['projection_count']!==(int)$results['set']['result_count']||
   (int)$a['result_count']!==(int)$results['set']['result_count']||!hash_equals((string)$results['set']['gross_amount'],(string)$a['gross_amount'])||
   !hash_equals((string)$results['set']['deduction_amount'],(string)$a['deduction_amount'])||!hash_equals((string)$results['set']['net_amount'],
   (string)$a['net_amount']))return pay_gl_001_runtime_fail($error,'core_010_current_custody_mismatch');
 $newer=db_query_rows("SELECT a2.approval_id FROM ".TB_PREF."hrm_pay_core_010_approvals a2 JOIN ".TB_PREF."hrm_pay_core_010_approval_intents i2 ON i2.approval_intent_id=a2.approval_intent_id WHERE i2.payroll_period_id="
   .db_escape((int)$p['payroll_period_id'])." AND i2.payroll_group_id=".db_escape((int)$p['payroll_group_id'])." AND i2.legal_entity_id="
   .db_escape((int)$p['legal_entity_id'])." AND a2.approval_id>".db_escape((int)$a['approval_id'])." AND LOWER(a2.decision_token)='approved' LIMIT 1");
 if($newer===false)return pay_gl_001_runtime_fail($error,'core_010_approval_check_failed');if(count($newer))return pay_gl_001_runtime_fail($error,'stale_or_superseded_payroll_result');
 return $a;
}

/**
 * Build and persist a deterministic journal intent from immutable approved result hashes.
 * source_lines are accounting facts only; employee-sensitive facts are deliberately not stored.
 */
function pay_gl_001_create_journal_intent(array $p,&$error=null){
 $error=null;if(!pay_gl_001_require_access(PAY_GL_001_PREPARE_PERMISSION,$error))return false;
 foreach(array('company_id','legal_entity_id','payroll_group_id','payroll_period_id','result_set_sha256','approval_sha256','journal_date','currency_code','mapping_snapshot_sha256','source_lines') as $k)if(!array_key_exists($k,$p))return pay_gl_001_runtime_fail($error,'journal_input_missing');
 if(!pay_gl_001_assert_scope((int)$p['company_id'],$error)||!is_sha256_hex($p['result_set_sha256'])||!is_sha256_hex($p['approval_sha256'])||!pay_gl_001_date($p['journal_date'])||!preg_match('/^[A-Z]{3}$/D',$p['currency_code'])||!is_sha256_hex($p['mapping_snapshot_sha256'])||!is_array($p['source_lines'])||!count($p['source_lines']))return pay_gl_001_runtime_fail($error,'journal_input_invalid');
 if(!pay_gl_001_require_versioned_owner('gl_intent',$p,$error))return false;
 $approval=pay_gl_001_require_core_010_approval($p,$error);if(!$approval)return false;
 $results=pay_gl_001_result_set_for_custody($p,$resultError);
 if($results===false||!isset($results['set']['result_set_sha256'])||!hash_equals((string)$p['result_set_sha256'],(string)$results['set']['result_set_sha256']))return pay_gl_001_runtime_fail($error,
   'core_010_result_set_mismatch');
 if(!isset($results['scope'])||(int)$results['scope']['payroll_group_id']!==(int)$p['payroll_group_id']||(int)$results['scope']['legal_entity_id']!==(int)$p['legal_entity_id'])return pay_gl_001_runtime_fail($error,
   'core_010_scope_mismatch');
 $facts=pay_gl_001_core_line_facts($p,$results,$error);
 if($facts===false)return false;
 $mapping=pay_gl_001_load_mapping_snapshot($p['mapping_snapshot_sha256'],(int)$p['company_id'],(int)$p['legal_entity_id'],$p['journal_date'],$error);if(!$mapping)return false;
 $prepared=current_user_id_or_zero();if($prepared<=0)return pay_gl_001_runtime_fail($error,'actor_missing');$at=pay_gl_001_now();
 $basis=array('company_id'=>(int)$p['company_id'],'legal_entity_id'=>(int)$p['legal_entity_id'],'payroll_group_id'=>(int)$p['payroll_group_id'],
   'payroll_period_id'=>(int)$p['payroll_period_id'],'result_set_sha256'=>$p['result_set_sha256'],'approval_sha256'=>$p['approval_sha256'],
   'journal_date'=>$p['journal_date'],'currency_code'=>$p['currency_code'],'mapping_snapshot_sha256'=>$p['mapping_snapshot_sha256'],
   'prepared_by'=>$prepared,'prepared_at'=>$at);
 $basisSha=pay_gl_001_journal_basis_sha256($basis);$lines=array();$allocs=array();$axesByAlloc=array();$debit=0;$credit=0;
 $source=array_values($p['source_lines']);
 $provided=array();
 foreach($source as $candidate){
   if(!is_array($candidate)||!isset($candidate['source_result_sha256'],$candidate['source_line_key']))return pay_gl_001_runtime_fail($error,
     'source_line_missing');
   $identity=(string)$candidate['source_result_sha256'].'|'.(string)$candidate['source_line_key'];
   if(isset($provided[$identity])||!isset($facts[$identity]))return pay_gl_001_runtime_fail($error,'source_line_fact_mismatch');
   $fact=$facts[$identity];
   $factKeys=array('source_result_sha256','source_line_key','source_kind','source_key','amount_minor','memo_code');
   if(isset($GLOBALS['pay_glb_001_native_finance_owner']))$factKeys[]='entry_side';
   foreach($factKeys as $factKey){
     if(!array_key_exists($factKey,$candidate)||((string)$candidate[$factKey]!== (string)$fact[$factKey]))return pay_gl_001_runtime_fail($error,
       'source_line_fact_mismatch');
   }
   $provided[$identity]=true;
 }
 if(count($provided)!==count($facts))return pay_gl_001_runtime_fail($error,'source_line_fact_set_mismatch');
 usort($source,function($a,$b){$c=strcmp((string)((isset($a['source_result_sha256'])?$a['source_result_sha256']:'')),(string)((isset($b['source_result_sha256'])?$b['source_result_sha256']:'')));return $c!==0?$c:strcmp((string)((isset($a['source_line_key'])?$a['source_line_key']:'')),(string)((isset($b['source_line_key'])?$b['source_line_key']:'')));});
 foreach($source as $li=>$src){
  foreach(array('source_result_sha256','source_line_key','source_kind','source_key','entry_side','amount_minor','memo_code','allocations') as $k)if(!array_key_exists($k,$src))return pay_gl_001_runtime_fail($error,'source_line_missing');
  if(!is_sha256_hex($src['source_result_sha256'])||!pay_gl_001_token($src['source_line_key'],96)||!in_array($src['entry_side'],array('debit','credit'),true)||(int)$src['amount_minor']<=0||!pay_gl_001_token($src['memo_code'],64)||!is_array($src['allocations'])||!count($src['allocations']))return pay_gl_001_runtime_fail($error,'source_line_invalid');
  if(!isset($GLOBALS['pay_glb_001_native_finance_owner'])){
    $member=db_query_single_row("SELECT projection_id FROM ".TB_PREF."hrm_pay_core_010_projections WHERE payroll_period_id="
      .db_escape((int)$p['payroll_period_id'])." AND payroll_group_id=".db_escape((int)$p['payroll_group_id'])." AND legal_entity_id="
      .db_escape((int)$p['legal_entity_id'])." AND result_sha256=".db_escape($src['source_result_sha256'])." LIMIT 2");
    if(!$member)return pay_gl_001_runtime_fail($error,'source_result_not_in_approved_core_010_scope');
  }
  $rule=pay_gl_001_resolve_mapping($mapping['rules'],(int)$p['company_id'],(int)$p['legal_entity_id'],$p['journal_date'],
    $src['source_kind'],$src['source_key'],$src['entry_side'],$error);
  if(!$rule)return false;
  if($rule['entry_side']==='either')return pay_gl_001_runtime_fail($error,'mapping_entry_side_unbound');
  if($rule['entry_side']!==$src['entry_side'])return pay_gl_001_runtime_fail($error,'mapping_entry_side_mismatch');
  if(!pay_gl_001_account_exists($rule['account_code']))return pay_gl_001_runtime_fail($error,'mapped_account_missing');
  $exception=null;
  $exceptionApprovedBy=null;
  if($src['source_kind']==='suspense'){
    if(empty($rule['suspense_allowed'])||!pay_gl_001_token((isset($src['exception_reason_code'])?$src['exception_reason_code']:''),
      64)||empty($src['suspense_approved_by'])||(int)$src['suspense_approved_by']===$prepared)return pay_gl_001_runtime_fail($error,
      'suspense_requires_explicit_approval');
    $exception=$src['exception_reason_code'];
    $exceptionApprovedBy=(int)$src['suspense_approved_by'];
  }
  $line=array('journal_basis_sha256'=>$basisSha,'source_result_sha256'=>$src['source_result_sha256'],'source_line_key'=>$src['source_line_key'],
    'line_no'=>$li+1,'account_code'=>$rule['account_code'],'entry_side'=>$src['entry_side'],'amount_minor'=>(int)$src['amount_minor'],
    'memo_code'=>$src['memo_code'],'exception_reason_code'=>$exception,'exception_approved_by'=>$exceptionApprovedBy,'mapping_rule_sha256'=>$rule['rule_sha256']);
  $line['canonical_line_sha256']=pay_gl_001_line_sha256($line);
  if(!pay_gl_001_validate_line($line,$error))return false;
  $lines[]=$line;
  if($line['entry_side']==='debit')$debit+=$line['amount_minor'];else$credit+=$line['amount_minor'];
  $weights=array();foreach($src['allocations'] as $a)$weights[]=(int)(isset($a['weight_ppm'])?$a['weight_ppm']:0);$parts=pay_gl_001_split_minor($line['amount_minor'],$weights,$error);if($parts===false)return false;
  foreach(array_values($src['allocations']) as $ai=>$a){
    $al=array('canonical_line_sha256'=>$line['canonical_line_sha256'],'allocation_no'=>$ai+1,'allocated_amount_minor'=>$parts[$ai],
      'allocation_weight_ppm'=>$weights[$ai]);
    $al['allocation_sha256']=pay_gl_001_allocation_sha256($al);
    $allocs[]=$al;
    $axisRows=array();
    $axes=(isset($a['axes'])?$a['axes']:array());
    if(!is_array($axes)||!count($axes))return pay_gl_001_runtime_fail($error,'allocation_axis_missing');
    $seen=array();
    foreach(array_values($axes) as $xi=>$x){
      $code=(string)((isset($x['axis_code'])?$x['axis_code']:''));
      $key=(string)((isset($x['axis_value_key'])?$x['axis_value_key']:''));
      if(isset($seen[$code]))return pay_gl_001_runtime_fail($error,'allocation_axis_duplicate');
      $seen[$code]=1;
      $valueSha=(string)((isset($x['axis_value_sha256'])?$x['axis_value_sha256']:pay_gl_001_hash(array('axis_code'=>$code,
        'axis_value_key'=>$key))));
      $slot=null;
      if($rule['dimension1_axis_code']===$code)$slot=1;
      if($rule['dimension2_axis_code']===$code)$slot=2;
      $ax=array('allocation_sha256'=>$al['allocation_sha256'],'axis_no'=>$xi+1,'axis_code'=>$code,'axis_value_key'=>$key,
        'axis_value_sha256'=>$valueSha,'core_slot_hint'=>$slot);
      $ax['axis_sha256']=pay_gl_001_axis_sha256($ax);
      if(!pay_gl_001_validate_axis($ax,$error))return false;
      $axisRows[]=$ax;
    }
    $axesByAlloc[$al['allocation_sha256']]=array('axes'=>$axisRows,'rule'=>$rule);
  }
  }
 if($debit!==$credit)return pay_gl_001_runtime_fail($error,'journal_unbalanced');
 $journal=$basis;$journal['line_set_sha256']=pay_gl_001_line_set_sha256($lines);$journal['allocation_set_sha256']=pay_gl_001_allocation_set_sha256($allocs);$journal['debit_minor']=$debit;$journal['credit_minor']=$credit;$journal['journal_sha256']=pay_gl_001_journal_sha256($journal);$recon=pay_gl_001_reconcile($journal,$lines,$allocs,$error);if(!$recon)return false;
 begin_transaction();if(!pay_gl_001_scope_lock((int)$p['company_id'])){cancel_transaction();return pay_gl_001_runtime_fail($error,'journal_lock_failed');}
 $existing=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_journal_intents WHERE result_set_sha256=".db_escape($p['result_set_sha256'])." AND approval_sha256=".db_escape($p['approval_sha256'])." LIMIT 2");
 if($existing){
   $same=(int)$existing['company_id']===(int)$p['company_id']&&(int)$existing['legal_entity_id']===(int)$p['legal_entity_id']&&
     (int)$existing['payroll_group_id']===(int)$p['payroll_group_id']&&(int)$existing['payroll_period_id']===(int)$p['payroll_period_id']&&
     $existing['journal_date']===$p['journal_date']&&$existing['currency_code']===$p['currency_code']&&hash_equals($existing['mapping_snapshot_sha256'],
     $p['mapping_snapshot_sha256'])&&hash_equals($existing['line_set_sha256'],$journal['line_set_sha256'])&&hash_equals($existing['allocation_set_sha256'],
     $journal['allocation_set_sha256'])&&hash_equals($existing['journal_sha256'],$journal['journal_sha256'])&&(int)$existing['debit_minor']===$debit&&
     (int)$existing['credit_minor']===$credit;
   if(!$same){
     cancel_transaction();
     return pay_gl_001_runtime_fail($error,'duplicate_intent_conflict');
   }
   commit_transaction();
   return array('journal_intent_id'=>(int)$existing['journal_intent_id'],'journal_sha256'=>$existing['journal_sha256'],'idempotent'=>true);
 }
 // B05: lock and admit every native Dimension the immutable axes will project onto (ascending, writer order).
 if(!pay_gl_001_dimension_writer_admit($axesByAlloc)){cancel_transaction();return pay_gl_001_runtime_fail($error,'allocation_dimension_admission_denied');}
 $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_journal_intents (company_id,legal_entity_id,payroll_group_id,payroll_period_id,"
   ."result_set_sha256,approval_sha256,journal_date,currency_code,mapping_snapshot_sha256,"
   ."line_set_sha256,allocation_set_sha256,debit_minor,credit_minor,journal_sha256,prepared_by,"
   ."prepared_at,created_at) VALUES (".implode(',',array_map('db_escape',array($journal['company_id'],$journal['legal_entity_id'],
   $journal['payroll_group_id'],$journal['payroll_period_id'],$journal['result_set_sha256'],$journal['approval_sha256'],$journal['journal_date'],
   $journal['currency_code'],$journal['mapping_snapshot_sha256'],$journal['line_set_sha256'],$journal['allocation_set_sha256'],
   $journal['debit_minor'],$journal['credit_minor'],$journal['journal_sha256'],$journal['prepared_by'],$journal['prepared_at'],
   $journal['prepared_at']))).")";
 if(!db_query($sql)){cancel_transaction();return pay_gl_001_runtime_fail($error,'journal_insert_failed');}$jid=(int)db_insert_id();$lineIds=array();$allocIds=array();
 foreach($lines as $l){
   $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_journal_lines (journal_intent_id,source_result_sha256,source_line_key,line_no,"
     ."account_code,entry_side,amount_minor,memo_code,exception_reason_code,exception_approved_by,"
     ."mapping_rule_sha256,canonical_line_sha256,created_at) VALUES (".db_escape($jid).",".db_escape($l['source_result_sha256'])
     .",".db_escape($l['source_line_key']).",".db_escape($l['line_no']).",".db_escape($l['account_code']).",".db_escape($l['entry_side'])
     .",".db_escape($l['amount_minor']).",".db_escape($l['memo_code']).",".($l['exception_reason_code']===null?'NULL':db_escape($l['exception_reason_code']))
     .",".($l['exception_approved_by']===null?'NULL':db_escape($l['exception_approved_by'])).",".db_escape($l['mapping_rule_sha256'])
     .",".db_escape($l['canonical_line_sha256']).",".db_escape($at).")";
   if(!db_query($sql)){
     cancel_transaction();
     return pay_gl_001_runtime_fail($error,'journal_line_insert_failed');
   }
   $lineIds[$l['canonical_line_sha256']]=(int)db_insert_id();
 }
 foreach($allocs as $a){
   $lid=$lineIds[$a['canonical_line_sha256']];
   $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_allocations (journal_line_id,allocation_no,allocated_amount_minor,allocation_weight_ppm,allocation_sha256,created_at) VALUES ("
     .db_escape($lid).",".db_escape($a['allocation_no']).",".db_escape($a['allocated_amount_minor']).",".db_escape($a['allocation_weight_ppm'])
     .",".db_escape($a['allocation_sha256']).",".db_escape($at).")";
   if(!db_query($sql)){
     cancel_transaction();
     return pay_gl_001_runtime_fail($error,'allocation_insert_failed');
   }
   $aid=(int)db_insert_id();
   $allocIds[$a['allocation_sha256']]=$aid;
   foreach($axesByAlloc[$a['allocation_sha256']]['axes'] as $x){
     $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_allocation_axes (allocation_id,axis_no,axis_code,axis_value_key,axis_value_sha256,core_slot_hint,axis_sha256,created_at) VALUES ("
       .db_escape($aid).",".db_escape($x['axis_no']).",".db_escape($x['axis_code']).",".db_escape($x['axis_value_key']).","
       .db_escape($x['axis_value_sha256']).",".($x['core_slot_hint']===null?'NULL':db_escape($x['core_slot_hint'])).",".db_escape($x['axis_sha256'])
       .",".db_escape($at).")";
     if(!db_query($sql)){
       cancel_transaction();
       return pay_gl_001_runtime_fail($error,'allocation_axis_insert_failed');
     }
   }
 }
 commit_transaction();return array('journal_intent_id'=>$jid,'journal_sha256'=>$journal['journal_sha256'],'idempotent'=>false);
}

/** Recompute journal, allocations and explicit two-slot projections independently before finance review. */
function pay_gl_001_reconcile_intent($journal_intent_id,&$error=null){
 $error=null;if(!pay_gl_001_require_access(PAY_GL_001_REVIEW_PERMISSION,$error))return false;$jid=(int)$journal_intent_id;
 $j=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_journal_intents WHERE journal_intent_id=".db_escape($jid)." LIMIT 2");if(!$j||!pay_gl_001_assert_scope((int)$j['company_id'],$error))return pay_gl_001_runtime_fail($error,'journal_missing_or_scope_denied');
 if(!pay_gl_001_require_versioned_owner('gl_reconcile',$j,$error))return false;
 if(!is_date_in_fiscalyear(sql2date($j['journal_date'])))return pay_gl_001_runtime_fail($error,'closed_or_invalid_fiscal_period');
 if(!pay_gl_001_require_core_010_approval($j,$error))return false;$mapping=pay_gl_001_load_mapping_snapshot($j['mapping_snapshot_sha256'],(int)$j['company_id'],(int)$j['legal_entity_id'],$j['journal_date'],$error);if(!$mapping)return false;
 $lr=db_query_rows("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_journal_lines WHERE journal_intent_id=".db_escape($jid)." ORDER BY line_no");
 if($lr===false||!count($lr))return pay_gl_001_runtime_fail($error,'journal_lines_missing');
 $lines=array();
 $lineById=array();
 foreach($lr as $r){
   $l=array('journal_basis_sha256'=>pay_gl_001_journal_basis_sha256($j),'source_result_sha256'=>$r['source_result_sha256'],
     'source_line_key'=>$r['source_line_key'],'line_no'=>(int)$r['line_no'],'account_code'=>$r['account_code'],'entry_side'=>$r['entry_side'],
     'amount_minor'=>(int)$r['amount_minor'],'memo_code'=>$r['memo_code'],'exception_reason_code'=>$r['exception_reason_code'],
     'exception_approved_by'=>$r['exception_approved_by']===null?null:(int)$r['exception_approved_by'],'mapping_rule_sha256'=>$r['mapping_rule_sha256'],
     'canonical_line_sha256'=>$r['canonical_line_sha256']);
   if(!pay_gl_001_validate_line($l,$error)||!pay_gl_001_account_exists($l['account_code']))return pay_gl_001_runtime_fail($error,
     'journal_line_integrity_failed');
   $lines[]=$l;
   $lineById[(int)$r['journal_line_id']]=$l;
 }
 $ar=db_query_rows("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_allocations a JOIN ".TB_PREF."hrm_pay_gl_001_journal_lines l ON l.journal_line_id=a.journal_line_id WHERE l.journal_intent_id=".db_escape($jid)." ORDER BY l.line_no,a.allocation_no");if($ar===false||!count($ar))return pay_gl_001_runtime_fail($error,'allocations_missing');$allocs=array();$projectionHashes=array();
 foreach($ar as $r){
   $line=$lineById[(int)$r['journal_line_id']];
   $a=array('canonical_line_sha256'=>$line['canonical_line_sha256'],'allocation_no'=>(int)$r['allocation_no'],'allocated_amount_minor'=>(int)$r['allocated_amount_minor'],
     'allocation_weight_ppm'=>(int)$r['allocation_weight_ppm'],'allocation_sha256'=>$r['allocation_sha256']);
   if(!pay_gl_001_validate_allocation($a,$error))return false;
   $allocs[]=$a;
   $xr=db_query_rows("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_allocation_axes WHERE allocation_id=".db_escape((int)$r['allocation_id'])
     ." ORDER BY axis_no");
   if($xr===false||!count($xr))return pay_gl_001_runtime_fail($error,'allocation_axes_missing');
   $axes=array();
   foreach($xr as $x){
     $ax=array('allocation_sha256'=>$a['allocation_sha256'],'axis_no'=>(int)$x['axis_no'],'axis_code'=>$x['axis_code'],'axis_value_key'=>$x['axis_value_key'],
       'axis_value_sha256'=>$x['axis_value_sha256'],'core_slot_hint'=>$x['core_slot_hint']===null?null:(int)$x['core_slot_hint'],
       'axis_sha256'=>$x['axis_sha256']);
     if(!pay_gl_001_validate_axis($ax,$error))return false;
     $axes[]=$ax;
   }
  $rule=false;
  foreach($mapping['rules'] as $mr)if(hash_equals($mr['rule_sha256'],$line['mapping_rule_sha256'])){
    $rule=$mr;
    break;
  }
  if(!$rule)return pay_gl_001_runtime_fail($error,'stale_mapping_snapshot');
  $proj=pay_gl_001_project_native_dimensions($axes,$rule,$error);
  if(!$proj||!pay_gl_001_dimension_open($proj['dimension_id'])||!pay_gl_001_dimension_open($proj['dimension2_id']))return pay_gl_001_runtime_fail($error,
    'mapped_dimension_closed_or_invalid');
  $projectionHashes[]=pay_gl_001_hash(array('allocation_sha256'=>$a['allocation_sha256'],'dimension_id'=>$proj['dimension_id'],
    'dimension2_id'=>$proj['dimension2_id'],'preserved_axis_sha256'=>$proj['preserved_axis_sha256']));
 }
 if(!hash_equals(pay_gl_001_journal_sha256($j),$j['journal_sha256']))return pay_gl_001_runtime_fail($error,'journal_hash_mismatch');
 $check=pay_gl_001_reconcile($j,$lines,$allocs,$error);
 if(!$check)return false;
 sort($projectionHashes,SORT_STRING);
 $projectionSet=pay_gl_001_hash($projectionHashes);
 $recSha=pay_gl_001_hash(array('journal_sha256'=>$j['journal_sha256'],'line_set_sha256'=>$j['line_set_sha256'],'allocation_set_sha256'=>$j['allocation_set_sha256'],
   'native_projection_set_sha256'=>$projectionSet,'debit_minor'=>(int)$j['debit_minor'],'credit_minor'=>(int)$j['credit_minor'],
   'status'=>'reconciled'));
 begin_transaction();
 $existing=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_reconciliations WHERE journal_intent_id=".db_escape($jid)
   ." LIMIT 2");
 if($existing){
   if(!hash_equals($existing['reconciliation_sha256'],$recSha)){
     cancel_transaction();
     return pay_gl_001_runtime_fail($error,'reconciliation_conflict');
   }
   if(payroll_gl_review_submit((int)$existing['reconciliation_id'],$existing['reconciliation_sha256'],$error)===false){
     cancel_transaction();
     return false;
   }
   commit_transaction();
   return $existing;
 }
 $actor=current_user_id_or_zero();
 $now=pay_gl_001_now();
 $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_reconciliations (journal_intent_id,journal_sha256,line_set_sha256,"
   ."allocation_set_sha256,native_projection_set_sha256,debit_minor,credit_minor,status,"
   ."reconciliation_sha256,created_by,created_at) VALUES (".implode(',',array_map('db_escape',array($jid,$j['journal_sha256'],
   $j['line_set_sha256'],$j['allocation_set_sha256'],$projectionSet,$j['debit_minor'],$j['credit_minor'],'reconciled',$recSha,
   $actor,$now))).")";
 if(!db_query($sql)){
   cancel_transaction();
   return pay_gl_001_runtime_fail($error,'reconciliation_insert_failed');
 }
 $id=(int)db_insert_id();
 if(payroll_gl_review_submit($id,$recSha,$error)===false){
   cancel_transaction();
   return false;
 }
 commit_transaction();
 return array('reconciliation_id'=>$id,'reconciliation_sha256'=>$recSha,'native_projection_set_sha256'=>$projectionSet);
}

/**
 * Payroll approval contract version of a journal (or a row joined to it): the PAY-CORE-010 version or the native v2
 * version. Unlike pay_gl_001_require_versioned_owner() it needs no native finance owner, so the shared approval
 * executor can use it; a native v2 review then still has to be bound inside the native finance step.
 *
 * @param array $p Row with approval_sha256 and result_set_sha256
 * @param string|null $error Failure token
 * @return string|false Contract version, or false
 */
function pay_gl_001_approval_contract_version(array $p,&$error=null){
 if(!isset($p['approval_sha256'],$p['result_set_sha256']))return pay_gl_001_runtime_fail($error,'actual_journal_custody_required');
 $q=db_query("SELECT i.projection_contract_version FROM ".TB_PREF."hrm_pay_core_010_approvals a JOIN ".TB_PREF."hrm_pay_core_010_approval_intents i ON i.approval_intent_id=a.approval_intent_id WHERE a.approval_sha256=".db_escape($p['approval_sha256'])." AND a.result_set_sha256=".db_escape($p['result_set_sha256'])." LIMIT 2");
 if(!$q||db_num_rows($q)!==1)return pay_gl_001_runtime_fail($error,'actual_payroll_approval_version_required');$r=db_fetch_assoc($q);
 if($r['projection_contract_version']===HRM_PAY_CORE_010_PROJECTION_CONTRACT_VERSION||$r['projection_contract_version']==='native-result-v2')return $r['projection_contract_version'];
 return pay_gl_001_runtime_fail($error,'unsupported_payroll_approval_version');
}

/**
 * Submit one reconciled payroll journal to the shared approval workflow for its finance review, once. A reconciliation
 * reviewed before keeps that review; an open (pending, delegated or approved) draft is returned as it is; after a
 * rejected or cancelled draft it is submitted again. A new draft is refused while no checker workflow exists. Runs
 * inside the caller's transaction.
 *
 * @param int $reconciliation_id Reconciliation id
 * @param string $reconciliation_sha256 Digest of that reconciliation
 * @param string|null $error Failure token
 * @return array|false approval_draft_id and status (pending, approved or decided), or false
 */
function payroll_gl_review_submit($reconciliation_id,$reconciliation_sha256,&$error=null){
 $q=db_query("SELECT review_id FROM ".TB_PREF."hrm_pay_gl_001_reviews WHERE reconciliation_id=".(int)$reconciliation_id." LIMIT 1 FOR UPDATE");
 if(!$q)return pay_gl_001_runtime_fail($error,'finance_review_state_invalid');
 if(db_num_rows($q)===1)return array('approval_draft_id'=>0,'status'=>'decided');
 if(!defined('ST_HRM_PAYROLL_GL_REVIEW')||!defined('APPROVAL_STATUS_PENDING'))return pay_gl_001_runtime_fail($error,'finance_review_workflow_missing');
 $q=db_query("SELECT id,status,draft_data FROM ".TB_PREF."approval_drafts WHERE trans_type=".(int)ST_HRM_PAYROLL_GL_REVIEW." AND status IN (".APPROVAL_STATUS_PENDING.",".APPROVAL_STATUS_APPROVED.",".APPROVAL_STATUS_DELEGATED.") ORDER BY id FOR UPDATE");
 if(!$q)return pay_gl_001_runtime_fail($error,'finance_review_draft_state_invalid');
 while($draft=db_fetch_assoc($q)){
  // Draft data is stored HTML-encoded by db_escape(); decode it as the approval engine does.
  $data=json_decode(html_entity_decode((string)$draft['draft_data'],ENT_QUOTES,'UTF-8'),true);
  if(is_array($data)&&isset($data['reconciliation_id'])&&(int)$data['reconciliation_id']===(int)$reconciliation_id)
   return array('approval_draft_id'=>(int)$draft['id'],'status'=>(int)$draft['status']===APPROVAL_STATUS_APPROVED?'approved':'pending');
 }
 if(!function_exists('approval_workflow_needs_checker')||!approval_workflow_needs_checker(ST_HRM_PAYROLL_GL_REVIEW))return pay_gl_001_runtime_fail($error,'finance_review_workflow_missing');
 $data=array('reconciliation_id'=>(int)$reconciliation_id,'reconciliation_sha256'=>(string)$reconciliation_sha256);
 $result=get_approval_workflow_service()->submit(ST_HRM_PAYROLL_GL_REVIEW,$data,0,array('summary'=>sprintf(_('Payroll journal finance review %d'),(int)$reconciliation_id)));
 if(!is_array($result)||empty($result['draft_id'])||$result['status']!=='pending')return pay_gl_001_runtime_fail($error,'finance_review_submission_failed');
 return array('approval_draft_id'=>(int)$result['draft_id'],'status'=>'pending');
}

/**
 * Record the finance review of a reconciled payroll journal decided in the shared workflow. Called only by the
 * registered executor execute_approved_payroll_gl_review() on final approval: the final approver becomes the reviewer,
 * needs the payroll GL review area and can be none of the journal preparer, the reconciler or the mapping maker and
 * checker. The review is immutable; posting authorization stays a separate step. Runs inside the approval transaction.
 *
 * @param array $draft_data Draft payload: reconciliation_id and reconciliation_sha256
 * @param int $draft_id Shared approval draft id
 * @return int|false Review id, or false to refuse the approval
 */
function payroll_gl_review_record_approval($draft_data,$draft_id){
 $error=null;$actor=current_user_id_or_zero();
 if($actor<=0||(int)$draft_id<=0||!pay_gl_001_require_access(PAY_GL_001_REVIEW_PERMISSION,$error)||!is_array($draft_data)||empty($draft_data['reconciliation_id'])||!isset($draft_data['reconciliation_sha256']))return false;
 $id=(int)$draft_data['reconciliation_id'];
 $r=db_query_single_row("SELECT rc.*,ji.company_id,ji.prepared_by,ji.approval_sha256,ji.result_set_sha256,mv.maker_id,mv.checker_id FROM "
   .TB_PREF."hrm_pay_gl_001_reconciliations rc JOIN ".TB_PREF."hrm_pay_gl_001_journal_intents ji ON ji.journal_intent_id=rc.journal_intent_id JOIN "
   .TB_PREF."hrm_pay_gl_001_mapping_versions mv ON mv.mapping_snapshot_sha256=ji.mapping_snapshot_sha256 WHERE rc.reconciliation_id="
   .db_escape($id)." LIMIT 2 FOR UPDATE");
 if(!$r||!hash_equals((string)$r['reconciliation_sha256'],(string)$draft_data['reconciliation_sha256'])||!pay_gl_001_assert_scope((int)$r['company_id'],$error)
  ||in_array($actor,array((int)$r['prepared_by'],(int)$r['created_by'],(int)$r['maker_id'],(int)$r['checker_id']),true)||pay_gl_001_approval_contract_version($r,$error)===false)return false;
 $ex=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_reviews WHERE reconciliation_id=".db_escape($id)." LIMIT 2 FOR UPDATE");
 if($ex)return $ex['decision']==='approved'&&(int)$ex['reviewer_id']===$actor?(int)$ex['review_id']:false;
 $at=pay_gl_001_now();$sha=pay_gl_001_hash(array('reconciliation_sha256'=>$r['reconciliation_sha256'],'decision'=>'approved','reviewer_id'=>$actor,'reviewed_at'=>$at));
 $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_reviews (reconciliation_id,decision,reviewer_id,reviewed_at,review_sha256,created_at) VALUES (".db_escape($id).",".db_escape('approved').",".db_escape($actor).",".db_escape($at).",".db_escape($sha).",".db_escape($at).")";
 return db_query($sql)?(int)db_insert_id():false;
}

/**
 * The finance review the shared workflow recorded for one reconciliation, for the reviewer who decided it. The native
 * payroll finance step binds it into native custody; this function writes nothing.
 *
 * @param int $reconciliation_id Reconciliation id
 * @param string|null $error Failure token
 * @return array|false review_id, review_sha256 and decision, or false
 */
function pay_gl_001_recorded_finance_review($reconciliation_id,&$error=null){
 $error=null;if(!pay_gl_001_require_access(PAY_GL_001_REVIEW_PERMISSION,$error))return false;$actor=current_user_id_or_zero();
 $r=db_query_single_row("SELECT rc.*,ji.company_id,ji.approval_sha256,ji.result_set_sha256 FROM ".TB_PREF."hrm_pay_gl_001_reconciliations rc JOIN ".TB_PREF."hrm_pay_gl_001_journal_intents ji ON ji.journal_intent_id=rc.journal_intent_id WHERE rc.reconciliation_id=".db_escape((int)$reconciliation_id)." LIMIT 2");
 if(!$r||!pay_gl_001_assert_scope((int)$r['company_id'],$error))return pay_gl_001_runtime_fail($error,'reconciliation_missing_or_scope_denied');
 if(!pay_gl_001_require_versioned_owner('gl_review',$r,$error))return false;
 $v=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_reviews WHERE reconciliation_id=".db_escape((int)$reconciliation_id)." LIMIT 2");
 if(!$v)return pay_gl_001_runtime_fail($error,'finance_review_not_decided');
 if((int)$v['reviewer_id']!==$actor)return pay_gl_001_runtime_fail($error,'review_sod_denied');
 if(!hash_equals(pay_gl_001_hash(array('reconciliation_sha256'=>$r['reconciliation_sha256'],'decision'=>$v['decision'],'reviewer_id'=>(int)$v['reviewer_id'],'reviewed_at'=>$v['reviewed_at'])),(string)$v['review_sha256']))return pay_gl_001_runtime_fail($error,'review_hash_mismatch');
 return array('review_id'=>(int)$v['review_id'],'review_sha256'=>$v['review_sha256'],'decision'=>$v['decision']);
}

/** Posting execution authorization is a distinct immutable command. */
function pay_gl_001_authorize_posting($journal_intent_id,$command_key,&$error=null){
 $error=null;if(!pay_gl_001_require_access(PAY_GL_001_POST_PERMISSION,$error))return false;if(!pay_gl_001_token($command_key,128))return pay_gl_001_runtime_fail($error,'posting_command_invalid');$executor=current_user_id_or_zero();
 $r=db_query_single_row("SELECT ji.*,rc.reconciliation_id,rv.review_id,rv.reviewer_id,rv.decision,rv.review_sha256,mv.maker_id,mv.checker_id FROM "
   .TB_PREF."hrm_pay_gl_001_journal_intents ji JOIN ".TB_PREF."hrm_pay_gl_001_reconciliations rc ON rc.journal_intent_id=ji.journal_intent_id JOIN "
   .TB_PREF."hrm_pay_gl_001_reviews rv ON rv.reconciliation_id=rc.reconciliation_id JOIN ".TB_PREF."hrm_pay_gl_001_mapping_versions mv ON mv.mapping_snapshot_sha256=ji.mapping_snapshot_sha256 WHERE ji.journal_intent_id="
   .db_escape((int)$journal_intent_id)." LIMIT 2");
 if(!$r||$r['decision']!=='approved'||!pay_gl_001_assert_scope((int)$r['company_id'],$error)||in_array($executor,array((int)$r['prepared_by'],(int)$r['reviewer_id'],(int)$r['maker_id'],(int)$r['checker_id']),true))return pay_gl_001_runtime_fail($error,'posting_sod_denied');
 if(!pay_gl_001_require_versioned_owner('gl_authorize',$r,$error))return false;
 $key=hash('sha256',$command_key);$at=pay_gl_001_now();$sha=pay_gl_001_hash(array('journal_sha256'=>$r['journal_sha256'],'reconciliation_id'=>(int)$r['reconciliation_id'],'review_sha256'=>$r['review_sha256'],'command_key_sha256'=>$key,'executor_id'=>$executor,'authorized_at'=>$at));
 begin_transaction();$ex=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_posting_authorities WHERE command_key_sha256=".db_escape($key)." LIMIT 2");if($ex){if((int)$ex['journal_intent_id']!==(int)$journal_intent_id||(int)$ex['executor_id']!==$executor){cancel_transaction();return pay_gl_001_runtime_fail($error,'posting_command_conflict');}commit_transaction();return $ex;}
 $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_posting_authorities (journal_intent_id,reconciliation_id,review_id,"
   ."command_key_sha256,executor_id,authorized_at,authority_sha256,created_at) VALUES (".implode(',',array_map('db_escape',
   array((int)$journal_intent_id,(int)$r['reconciliation_id'],(int)$r['review_id'],$key,$executor,$at,$sha,$at))).")";
 if(!db_query($sql)){
   cancel_transaction();
   return pay_gl_001_runtime_fail($error,'posting_authority_insert_failed');
 }
 $id=(int)db_insert_id();
 commit_transaction();
 return array('authority_id'=>$id,'authority_sha256'=>$sha);
}

/**
 * DIM-PAY-002: refuse an invalid mapped native target before the posting effect writes anything.
 * New events (post/repost) need an enabled, existing, open master on the correct axis; a reversal must equal the original posted pair exactly.
 */
function pay_gl_001_native_classification_preflight(array $j,$kind,$pred,&$error){
 $rows=db_query_rows("SELECT a.allocation_id,a.allocation_no,a.allocation_sha256,mr.dimension1_axis_code,mr.dimension2_axis_code FROM "
   .TB_PREF."hrm_pay_gl_001_journal_lines l JOIN ".TB_PREF."hrm_pay_gl_001_allocations a ON a.journal_line_id=l.journal_line_id JOIN "
   .TB_PREF."hrm_pay_gl_001_mapping_rules mr ON mr.rule_sha256=l.mapping_rule_sha256 WHERE l.journal_intent_id=".db_escape((int)$j['journal_intent_id'])
   ." ORDER BY l.line_no,a.allocation_no");
 if($rows===false||!count($rows))return pay_gl_001_runtime_fail($error,'posting_lines_missing');
 $entries=array();
 foreach($rows as $r){
  $xr=db_query_rows("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_allocation_axes WHERE allocation_id=".db_escape((int)$r['allocation_id'])." ORDER BY axis_no");
  if($xr===false||!count($xr))return pay_gl_001_runtime_fail($error,'posting_axes_missing');
  $axes=array();foreach($xr as $x)$axes[]=array('allocation_sha256'=>$r['allocation_sha256'],'axis_no'=>(int)$x['axis_no'],'axis_code'=>$x['axis_code'],'axis_value_key'=>$x['axis_value_key'],'axis_value_sha256'=>$x['axis_value_sha256'],'core_slot_hint'=>$x['core_slot_hint']===null?null:(int)$x['core_slot_hint'],'axis_sha256'=>$x['axis_sha256']);
  $entry=array('allocation_no'=>(int)$r['allocation_no'],'axes'=>$axes,'rule'=>array('dimension1_axis_code'=>$r['dimension1_axis_code'],'dimension2_axis_code'=>$r['dimension2_axis_code']),'predecessor_counter'=>null);
  if($kind==='reverse'){$pl=db_query_single_row("SELECT gl_counter FROM ".TB_PREF."hrm_pay_gl_001_gl_posting_lines WHERE posting_id=".db_escape((int)$pred['posting_id'])." AND allocation_id=".db_escape((int)$r['allocation_id'])." LIMIT 2");if(!$pl)return pay_gl_001_runtime_fail($error,'reversal_predecessor_line_missing');$entry['predecessor_counter']=(int)$pl['gl_counter'];}
  $entries[]=$entry;
 }
 return pay_native_classification_effect_preflight($kind,$entries,$error);
}

/** Internal immutable posting effect. Caller owns the transaction and semantic effect lock. */
function pay_gl_001_write_gl_effect(array $j,array $authority,$kind,$pred,$date,&$error){
 if(!pay_gl_001_require_versioned_owner($kind==='post'?'gl_post':'gl_recover',$j,$error))return false;
 if(!in_array($kind,array('post','reverse','repost'),true)||!is_date_in_fiscalyear(sql2date($date)))return pay_gl_001_runtime_fail($error,'closed_or_invalid_fiscal_period');
 $predEffect=$pred?((isset($pred['effect_key'])?$pred['effect_key']:null)):null;$effect=pay_gl_001_effect_key($kind,$j['journal_sha256'],$predEffect);$existing=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_gl_postings WHERE effect_key=".db_escape($effect)." LIMIT 2");if($existing)return $existing;
  if(!pay_gl_001_native_classification_preflight($j,$kind,$pred,$error))return false;
  $trans=(int)get_next_trans_no(ST_JOURNAL);$actor=current_user_id_or_zero();$at=pay_gl_001_now();$postSha=pay_gl_001_hash(array('effect_key'=>$effect,'journal_sha256'=>$j['journal_sha256'],'authority_sha256'=>$authority['authority_sha256'],'gl_type'=>ST_JOURNAL,'gl_trans_no'=>$trans,'journal_date'=>$date,'posted_by'=>$actor));
  $glCurrency=$j['currency_code'];
  $fxRate=0.0;
  if($kind==='reverse'){
    $glCurrency=null;
  }elseif(function_exists('get_company_currency')&&$j['currency_code']===get_company_currency()){
    $fxRate=1.0;
  }elseif(function_exists('get_last_exchange_rate')){
    $fx=get_last_exchange_rate($j['currency_code'],sql2date($date));
    if(!is_array($fx)||!isset($fx['rate_buy'])||!is_numeric($fx['rate_buy'])||(float)$fx['rate_buy']<=0)return pay_gl_001_runtime_fail($error,
      'posting_fx_rate_missing');
    $fxRate=(float)$fx['rate_buy'];
  }else{
    return pay_gl_001_runtime_fail($error,'posting_fx_rate_unavailable');
  }
 $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_gl_postings (journal_intent_id,authority_id,posting_kind,predecessor_posting_id,"
   ."effect_key,gl_type,gl_trans_no,journal_date,posting_sha256,posted_by,posted_at,created_at) VALUES (".db_escape((int)$j['journal_intent_id'])
   .",".db_escape((int)$authority['authority_id']).",".db_escape($kind).",".($pred?' '.db_escape((int)$pred['posting_id']):'NULL')
   .",".db_escape($effect).",".db_escape(ST_JOURNAL).",".db_escape($trans).",".db_escape($date).",".db_escape($postSha).","
   .db_escape($actor).",".db_escape($at).",".db_escape($at).")";
 if(!db_query($sql))return pay_gl_001_runtime_fail($error,'posting_effect_insert_failed');
 $pid=(int)db_insert_id();
 $rows=db_query_rows("SELECT l.*,a.allocation_id,a.allocation_no,a.allocated_amount_minor,a.allocation_sha256,"
   ."mr.dimension1_axis_code,mr.dimension2_axis_code,mv.mapping_version_id FROM ".TB_PREF."hrm_pay_gl_001_journal_lines l JOIN "
   .TB_PREF."hrm_pay_gl_001_allocations a ON a.journal_line_id=l.journal_line_id JOIN ".TB_PREF."hrm_pay_gl_001_mapping_rules mr ON mr.rule_sha256=l.mapping_rule_sha256 JOIN "
   .TB_PREF."hrm_pay_gl_001_mapping_versions mv ON mv.mapping_version_id=mr.mapping_version_id WHERE l.journal_intent_id="
   .db_escape((int)$j['journal_intent_id'])." ORDER BY l.line_no,a.allocation_no");
 if($rows===false||!count($rows))return pay_gl_001_runtime_fail($error,'posting_lines_missing');
 $journalAmount=0;
 foreach($rows as $r){
   $xr=db_query_rows("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_allocation_axes WHERE allocation_id=".db_escape((int)$r['allocation_id'])
     ." ORDER BY axis_no");
   if($xr===false||!count($xr))return pay_gl_001_runtime_fail($error,'posting_axes_missing');
   $axes=array();
   foreach($xr as $x)$axes[]=array('allocation_sha256'=>$r['allocation_sha256'],'axis_no'=>(int)$x['axis_no'],'axis_code'=>$x['axis_code'],
     'axis_value_key'=>$x['axis_value_key'],'axis_value_sha256'=>$x['axis_value_sha256'],'core_slot_hint'=>$x['core_slot_hint']===null?null:(int)$x['core_slot_hint'],
     'axis_sha256'=>$x['axis_sha256']);
   $rule=array('dimension1_axis_code'=>$r['dimension1_axis_code'],'dimension2_axis_code'=>$r['dimension2_axis_code']);
   $proj=pay_gl_001_project_native_dimensions($axes,$rule,$error);
   if(!$proj)return false;
   $minor=(int)$r['allocated_amount_minor'];
   $signed=($r['entry_side']==='debit'?1:-1)*$minor;
   $glAmountMinor=$signed;
   if($kind==='reverse'){
     $predecessorLine=db_query_single_row("SELECT home_amount_minor,gl_counter FROM ".TB_PREF."hrm_pay_gl_001_gl_posting_lines WHERE posting_id="
       .db_escape((int)$pred['posting_id'])." AND allocation_id=".db_escape((int)$r['allocation_id'])." LIMIT 2");
     if(!$predecessorLine)return pay_gl_001_runtime_fail($error,'reversal_predecessor_line_missing');
     $glAmountMinor=-(int)$predecessorLine['home_amount_minor'];
   }
   $decimal=pay_gl_001_minor_decimal($glAmountMinor);
   try{
     $home=add_gl_trans(ST_JOURNAL,$trans,sql2date($date),$r['account_code'],$proj['dimension_id'],$proj['dimension2_id'],
       'PAY-GL-001',$decimal,$glCurrency,null,null,'',$fxRate,$kind==='reverse'?(int)$predecessorLine['gl_counter']:null);
   }catch(DimensionFinancialReferenceWriteException $classificationRefused){
     return pay_gl_001_runtime_fail($error,'native_classification_target_denied');
   }
   $counter=(int)db_insert_id();
   $homeMinor=(int)round(((float)$home)*100);
   if(isset($GLOBALS['pay_glb_001_native_finance_owner']) && ($homeMinor!==$glAmountMinor || abs($glAmountMinor)>10000000000000))return pay_gl_001_runtime_fail($error,
     'native_finance_exact_ledger_transfer_failed');
   $projectionSha=pay_gl_001_hash(array('posting_sha256'=>$postSha,'allocation_sha256'=>$r['allocation_sha256'],'dimension_id'=>$proj['dimension_id'],
     'dimension2_id'=>$proj['dimension2_id'],'gl_counter'=>$counter,'source_amount_minor'=>$minor,'home_amount_minor'=>$homeMinor));
   $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_gl_posting_lines (posting_id,journal_line_id,allocation_id,core_dimension_id,"
     ."core_dimension2_id,gl_counter,source_amount_minor,home_amount_minor,projection_sha256,created_at) "
     ."VALUES (".implode(',',array_map('db_escape',array($pid,(int)$r['journal_line_id'],(int)$r['allocation_id'],$proj['dimension_id'],
     $proj['dimension2_id'],$counter,$minor,$homeMinor,$projectionSha,$at))).")";
   if(!db_query($sql))return pay_gl_001_runtime_fail($error,'posting_line_link_insert_failed');
   $journalAmount+=($r['entry_side']==='debit'?$minor:0);
   }
 $reference='PAYGL-'.substr($postSha,0,12);if(!add_journal(ST_JOURNAL,$trans,pay_gl_001_minor_decimal($journalAmount),sql2date($date),$j['currency_code'],$reference))return pay_gl_001_runtime_fail($error,'journal_header_insert_failed');if(function_exists('add_audit_trail'))add_audit_trail(ST_JOURNAL,$trans,sql2date($date),'PAY-GL-001 '.strtoupper($kind));
 return array('posting_id'=>$pid,'posting_sha256'=>$postSha,'effect_key'=>$effect,'gl_type'=>ST_JOURNAL,'gl_trans_no'=>$trans);
}

/** Sole canonical-line -> gl_trans bridge. Exactly one semantic post effect per immutable journal. */
function pay_gl_001_post_approved_intent($authority_id,&$error=null){
 $error=null;
 if(!pay_gl_001_require_access(PAY_GL_001_POST_PERMISSION,$error))return false;
 $a=db_query_single_row("SELECT pa.*,ji.* FROM ".TB_PREF."hrm_pay_gl_001_posting_authorities pa JOIN ".TB_PREF."hrm_pay_gl_001_journal_intents ji ON ji.journal_intent_id=pa.journal_intent_id WHERE pa.authority_id="
   .db_escape((int)$authority_id)." LIMIT 2");
 if(!$a||!pay_gl_001_assert_scope((int)$a['company_id'],$error)||current_user_id_or_zero()!==(int)$a['executor_id'])return pay_gl_001_runtime_fail($error,
   'posting_authority_denied');
 if(!pay_gl_001_require_versioned_owner('gl_post',$a,$error))return false;
 if(!pay_gl_001_require_core_010_approval($a,$error)||!pay_gl_001_load_mapping_snapshot($a['mapping_snapshot_sha256'],(int)$a['company_id'],(int)$a['legal_entity_id'],$a['journal_date'],$error))return false;
 begin_transaction();if(!pay_gl_001_scope_lock((int)$a['company_id'])){cancel_transaction();return pay_gl_001_runtime_fail($error,'posting_lock_failed');}$effect=pay_gl_001_effect_key('post',$a['journal_sha256'],null);$ex=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_gl_postings WHERE effect_key=".db_escape($effect)." LIMIT 2");if($ex){commit_transaction();return $ex;}
 $r=pay_gl_001_write_gl_effect($a,$a,'post',null,$a['journal_date'],$error);if(!$r){cancel_transaction();return false;}commit_transaction();return $r;
}

/** Resolve the immutable target and maker-stage payload for recovery. */
function pay_gl_001_recovery_stage_payload(array $spec,&$error=null){
 $error=null;
 $kind=(string)((isset($spec['command_kind'])?$spec['command_kind']:''));
 $date=(string)((isset($spec['recovery_date'])?$spec['recovery_date']:''));
 $reason=(string)((isset($spec['reason_code'])?$spec['reason_code']:''));
 $key=(string)((isset($spec['command_key'])?$spec['command_key']:''));
 $target=(int)((isset($spec['target_posting_id'])?$spec['target_posting_id']:0));
 if(!in_array($kind,array('reverse','repost'),true)||!pay_gl_001_date($date)||!pay_gl_001_token($reason,64)||!pay_gl_001_token($key,
   128)||$target<=0)return pay_gl_001_runtime_fail($error,'recovery_command_invalid');
 $p=db_query_single_row("SELECT gp.*,ji.company_id,ji.legal_entity_id,ji.journal_sha256,ji.approval_sha256,ji.result_set_sha256 FROM "
   .TB_PREF."hrm_pay_gl_001_gl_postings gp JOIN ".TB_PREF."hrm_pay_gl_001_journal_intents ji ON ji.journal_intent_id=gp.journal_intent_id WHERE gp.posting_id="
   .db_escape($target)." LIMIT 2");
 if(!$p||!pay_gl_001_assert_scope((int)$p['company_id'],$error)||(int)$p['legal_entity_id']<=0)return pay_gl_001_runtime_fail($error,
   'recovery_target_missing');
 if($kind==='reverse'&&$p['posting_kind']!=='post'&&$p['posting_kind']!=='repost')return pay_gl_001_runtime_fail($error,'reversal_target_invalid');if($kind==='repost'&&$p['posting_kind']!=='reverse')return pay_gl_001_runtime_fail($error,'repost_requires_reversal');
 $payload=array('company_id'=>(int)$p['company_id'],'journal_intent_id'=>(int)$p['journal_intent_id'],'target_posting_id'=>(int)$p['posting_id'],
   'command_kind'=>$kind,'recovery_date'=>$date,'command_key_sha256'=>hash('sha256',$key),'reason_code'=>$reason,'target_posting_kind'=>(string)$p['posting_kind']);
 return array('target'=>$p,'payload'=>$payload,'sha'=>pay_gl_001_hash(array('kind'=>'recovery','payload'=>$payload)));
}

/** Stage immutable, reviewed reversal/repost recovery command. No historical rows are edited. */
function pay_gl_001_prepare_recovery(array $spec,&$error=null){
 $error=null;
 if(!pay_gl_001_require_access(PAY_GL_001_REVERSE_PERMISSION,$error))return false;
 $stage=pay_gl_001_recovery_stage_payload($spec,$error);
 if($stage===false)return false;
 if(!pay_gl_001_require_versioned_owner('gl_recovery_prepare',$stage['target'],$error))return false;
 $maker=current_user_id_or_zero();
 if($maker<=0)return pay_gl_001_runtime_fail($error,'actor_missing');
 $existing=pay_gl_001_require_stage_event('recovery',(int)$stage['target']['company_id'],(int)$stage['target']['legal_entity_id'],
   $stage['sha'],$existingError);
 if($existing!==false)return array('recovery_preparation_sha256'=>$stage['sha'],'maker_id'=>(int)$existing['maker_id'],'maker_evidence'=>$existing['event_hash'],
   'idempotent'=>true);
 $row=pay_gl_001_stage_event('recovery',(int)$stage['target']['company_id'],(int)$stage['target']['legal_entity_id'],$stage['sha'],
   $error);
 if($row===false)return false;
 return array('recovery_preparation_sha256'=>$stage['sha'],'maker_id'=>$maker,'maker_evidence'=>$row['event_hash'],'idempotent'=>false);
}

/** Create an immutable, reviewed reversal/repost recovery command. */
function pay_gl_001_create_recovery_command(array $spec,&$error=null){
 $error=null;
 if(!pay_gl_001_require_access(PAY_GL_001_REVERSE_PERMISSION,$error))return false;
 $reviewer=current_user_id_or_zero();
 $stage=pay_gl_001_recovery_stage_payload($spec,$error);
 if($stage===false)return false;
 if(!pay_gl_001_require_versioned_owner('gl_recovery_review',$stage['target'],$error))return false;
 $prepSha=(string)((isset($spec['recovery_preparation_sha256'])?$spec['recovery_preparation_sha256']:''));
 if(!is_sha256_hex($prepSha)||!hash_equals($prepSha,$stage['sha']))return pay_gl_001_runtime_fail($error,'recovery_preparation_required');
 $makerEvidence=pay_gl_001_require_stage_event('recovery',(int)$stage['target']['company_id'],(int)$stage['target']['legal_entity_id'],
   $stage['sha'],$error);
 if($makerEvidence===false)return false;
 $maker=(int)$makerEvidence['maker_id'];
 if(isset($spec['maker_id'])&&(int)$spec['maker_id']!==$maker)return pay_gl_001_runtime_fail($error,'recovery_maker_evidence_mismatch');
 if($maker<=0||$maker===$reviewer)return pay_gl_001_runtime_fail($error,'recovery_maker_checker_invalid');
 $kind=(string)$stage['payload']['command_kind'];
 $date=(string)$stage['payload']['recovery_date'];
 $reason=(string)$stage['payload']['reason_code'];
 $key=(string)((isset($spec['command_key'])?$spec['command_key']:''));
 $p=$stage['target'];
 $keySha=hash('sha256',$key);$at=pay_gl_001_now();$cmdSha=pay_gl_001_hash(array('company_id'=>(int)$p['company_id'],'journal_intent_id'=>(int)$p['journal_intent_id'],'target_posting_id'=>(int)$p['posting_id'],'command_kind'=>$kind,'recovery_date'=>$date,'command_key_sha256'=>$keySha,'reason_code'=>$reason,'maker_id'=>$maker,'reviewer_id'=>$reviewer,'approved_at'=>$at));
 begin_transaction();
 $ex=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_recovery_commands WHERE command_key_sha256=".db_escape($keySha)
   ." LIMIT 2");
 if($ex){
   $same=(int)$ex['target_posting_id']===(int)$p['posting_id']&&$ex['command_kind']===$kind&&$ex['recovery_date']===$date&&
     $ex['reason_code']===$reason&&(int)$ex['maker_id']===$maker&&(int)$ex['reviewer_id']===$reviewer;
   if(!$same){
     cancel_transaction();
     return pay_gl_001_runtime_fail($error,'recovery_command_conflict');
   }
   commit_transaction();
   return $ex;
 }
 $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_recovery_commands (company_id,journal_intent_id,target_posting_id,command_kind,"
   ."recovery_date,command_key_sha256,reason_code,maker_id,reviewer_id,approved_at,command_sha256,"
   ."created_at) VALUES (".implode(',',array_map('db_escape',array((int)$p['company_id'],(int)$p['journal_intent_id'],(int)$p['posting_id'],
   $kind,$date,$keySha,$reason,$maker,$reviewer,$at,$cmdSha,$at))).")";
 if(!db_query($sql)){
   cancel_transaction();
   return pay_gl_001_runtime_fail($error,'recovery_command_insert_failed');
 }
 $id=(int)db_insert_id();
 commit_transaction();
 return array('recovery_command_id'=>$id,'command_sha256'=>$cmdSha);
}

/** Execute one recovery effect atomically. Duplicate reversal/repost is denied by semantic effect_key uniqueness. */
function pay_gl_001_execute_recovery($recovery_command_id,&$error=null){
 $error=null;
 if(!pay_gl_001_require_access(PAY_GL_001_REVERSE_PERMISSION,$error))return false;
 $c=db_query_single_row("SELECT gc.*,gp.effect_key predecessor_effect,gp.posting_kind predecessor_kind,gp.authority_id,ji.* FROM "
   .TB_PREF."hrm_pay_gl_001_recovery_commands gc JOIN ".TB_PREF."hrm_pay_gl_001_gl_postings gp ON gp.posting_id=gc.target_posting_id JOIN "
   .TB_PREF."hrm_pay_gl_001_journal_intents ji ON ji.journal_intent_id=gc.journal_intent_id WHERE gc.recovery_command_id="
   .db_escape((int)$recovery_command_id)." LIMIT 2");
 if(!$c||!pay_gl_001_assert_scope((int)$c['company_id'],$error)||current_user_id_or_zero()!==(int)$c['reviewer_id'])return pay_gl_001_runtime_fail($error,
   'recovery_authority_denied');
 if(!pay_gl_001_require_versioned_owner('gl_recover',$c,$error))return false;
 if(!is_date_in_fiscalyear(sql2date($c['recovery_date'])))return pay_gl_001_runtime_fail($error,'closed_or_invalid_fiscal_period');
 $authority=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_posting_authorities WHERE authority_id=".db_escape((int)$c['authority_id'])
   ." LIMIT 2");
 if(!$authority)return pay_gl_001_runtime_fail($error,'recovery_predecessor_authority_missing');
 $pred=array('posting_id'=>(int)$c['target_posting_id'],'effect_key'=>$c['predecessor_effect']);
 begin_transaction();
 if(!pay_gl_001_scope_lock((int)$c['company_id'])){
   cancel_transaction();
   return pay_gl_001_runtime_fail($error,'recovery_lock_failed');
 }
 $ex=db_query_single_row("SELECT rr.*,gp.* FROM ".TB_PREF."hrm_pay_gl_001_reversal_repost_links rr JOIN ".TB_PREF."hrm_pay_gl_001_gl_postings gp ON gp.posting_id=rr.successor_posting_id WHERE rr.recovery_command_id="
   .db_escape((int)$recovery_command_id)." LIMIT 2");
 if($ex){
   commit_transaction();
   return $ex;
 }
 $r=pay_gl_001_write_gl_effect($c,$authority,$c['command_kind'],$pred,$c['recovery_date'],$error);
 if(!$r){
   cancel_transaction();
   return false;
 }
 $evidence=pay_gl_001_hash(array('command_sha256'=>$c['command_sha256'],'predecessor_effect'=>$c['predecessor_effect'],'successor_posting_sha256'=>$r['posting_sha256'],
   'reason_code'=>$c['reason_code']));
 $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_reversal_repost_links (recovery_command_id,predecessor_posting_id,"
   ."successor_posting_id,link_kind,effect_key,evidence_sha256,created_at) VALUES (".implode(',',array_map('db_escape',array((int)$recovery_command_id,
   (int)$c['target_posting_id'],(int)$r['posting_id'],$c['command_kind'],$r['effect_key'],$evidence,pay_gl_001_now()))).")";
 if(!db_query($sql)){
   cancel_transaction();
   return pay_gl_001_runtime_fail($error,'recovery_link_insert_failed');
 }
 commit_transaction();
 return $r;
}

/** Resolve the stable cutover payload that the maker must prepare. */
function pay_gl_001_cutover_stage_payload(array $spec,&$error=null){
 $error=null;
 $company=(int)((isset($spec['company_id'])?$spec['company_id']:-1));
 $legal=(int)((isset($spec['legal_entity_id'])?$spec['legal_entity_id']:0));
 $group=(int)((isset($spec['payroll_group_id'])?$spec['payroll_group_id']:0));
 $from=(string)((isset($spec['effective_from'])?$spec['effective_from']:''));
 $map=(string)((isset($spec['mapping_snapshot_sha256'])?$spec['mapping_snapshot_sha256']:''));
 if(!pay_gl_001_assert_scope($company,$error)||$legal<=0||$group<0||!pay_gl_001_date($from)||!is_sha256_hex($map))return pay_gl_001_runtime_fail($error,
   'cutover_input_invalid');
 if(!pay_gl_001_load_mapping_snapshot($map,$company,$legal,$from,$error))return false;
 $payload=array('company_id'=>$company,'legal_entity_id'=>$legal,'payroll_group_id'=>$group,'effective_from'=>$from,'mapping_snapshot_sha256'=>$map);
 return array('payload'=>$payload,'sha'=>pay_gl_001_hash(array('kind'=>'cutover','payload'=>$payload)));
}

/** Stage cutover approval through persisted maker evidence. */
function pay_gl_001_prepare_cutover(array $spec,&$error=null){
 $error=null;
 if(!pay_gl_001_require_access(PAY_GL_001_POST_PERMISSION,$error)||!pay_gl_001_require_access(PAY_GL_001_REVIEW_PERMISSION,
   $error))return false;
 $stage=pay_gl_001_cutover_stage_payload($spec,$error);
 if($stage===false)return false;
 $maker=current_user_id_or_zero();
 if($maker<=0)return pay_gl_001_runtime_fail($error,'actor_missing');
 $existing=pay_gl_001_require_stage_event('cutover',(int)$stage['payload']['company_id'],(int)$stage['payload']['legal_entity_id'],
   $stage['sha'],$existingError);
 if($existing!==false)return array('cutover_preparation_sha256'=>$stage['sha'],'maker_id'=>(int)$existing['maker_id'],'maker_evidence'=>$existing['event_hash'],
   'idempotent'=>true);
 $row=pay_gl_001_stage_event('cutover',(int)$stage['payload']['company_id'],(int)$stage['payload']['legal_entity_id'],$stage['sha'],
   $error);
 if($row===false)return false;
 return array('cutover_preparation_sha256'=>$stage['sha'],'maker_id'=>$maker,'maker_evidence'=>$row['event_hash'],'idempotent'=>false);
}

/** Activate PAY-GL authority for an explicitly scoped governed flow; maker/checker is mandatory. */
function pay_gl_001_activate_cutover(array $spec,&$error=null){
 $error=null;
 if(!pay_gl_001_require_access(PAY_GL_001_POST_PERMISSION,$error)||!pay_gl_001_require_access(PAY_GL_001_REVIEW_PERMISSION,
   $error))return false;
 $stage=pay_gl_001_cutover_stage_payload($spec,$error);
 if($stage===false)return false;
 $prepSha=(string)((isset($spec['cutover_preparation_sha256'])?$spec['cutover_preparation_sha256']:''));
 if(!is_sha256_hex($prepSha)||!hash_equals($prepSha,$stage['sha']))return pay_gl_001_runtime_fail($error,'cutover_preparation_required');
 $makerEvidence=pay_gl_001_require_stage_event('cutover',(int)$stage['payload']['company_id'],(int)$stage['payload']['legal_entity_id'],
   $stage['sha'],$error);
 if($makerEvidence===false)return false;
 $company=(int)$stage['payload']['company_id'];
 $legal=(int)$stage['payload']['legal_entity_id'];
 $group=(int)$stage['payload']['payroll_group_id'];
 $from=(string)$stage['payload']['effective_from'];
 $map=(string)$stage['payload']['mapping_snapshot_sha256'];
 $approvedBy=(int)$makerEvidence['maker_id'];
 $reviewer=current_user_id_or_zero();
 if(isset($spec['approved_by'])&&(int)$spec['approved_by']!==$approvedBy)return pay_gl_001_runtime_fail($error,'cutover_maker_evidence_mismatch');
 if($approvedBy<=0||$approvedBy===$reviewer)return pay_gl_001_runtime_fail($error,'cutover_maker_checker_invalid');
 $at=pay_gl_001_now();
 $sha=pay_gl_001_hash(array('company_id'=>$company,'legal_entity_id'=>$legal,'payroll_group_id'=>$group,'effective_from'=>$from,
   'mapping_snapshot_sha256'=>$map,'approved_by'=>$approvedBy,'reviewer_id'=>$reviewer,'approved_at'=>$at));
 begin_transaction();
 if(!pay_gl_001_scope_lock($company)){
   cancel_transaction();
   return pay_gl_001_runtime_fail($error,'cutover_lock_failed');
 }
 $ex=db_query_single_row("SELECT * FROM ".TB_PREF."hrm_pay_gl_001_cutovers WHERE company_id=".db_escape($company)." AND legal_entity_id="
   .db_escape($legal)." AND payroll_group_id=".db_escape($group)." AND effective_from=".db_escape($from)." LIMIT 2");
 if($ex){
   if(!hash_equals($ex['mapping_snapshot_sha256'],$map)||(int)$ex['approved_by']!==$approvedBy||(int)$ex['reviewer_id']!==$reviewer){
     cancel_transaction();
     return pay_gl_001_runtime_fail($error,'cutover_conflict');
   }
   commit_transaction();
   return $ex;
 }
 $sql="INSERT INTO ".TB_PREF."hrm_pay_gl_001_cutovers (company_id,legal_entity_id,payroll_group_id,effective_from,"
   ."mapping_snapshot_sha256,approved_by,reviewer_id,approved_at,cutover_sha256,created_at) VALUES (".implode(',',array_map('db_escape',
   array($company,$legal,$group,$from,$map,$approvedBy,$reviewer,$at,$sha,$at))).")";
 if(!db_query($sql)){
   cancel_transaction();
   return pay_gl_001_runtime_fail($error,'cutover_insert_failed');
 }
 $id=(int)db_insert_id();
 commit_transaction();
 return array('cutover_id'=>$id,'cutover_sha256'=>$sha);
}

/** Fail-closed legacy posting guard. group=0 is an explicitly approved company/legal-entity wildcard. */
function pay_gl_001_legacy_posting_authority_active($legal_entity_id,$payroll_group_id=0,$date=null){
 if(!function_exists('hrm_migration_table_exists')||!hrm_migration_table_exists('hrm_pay_gl_001_cutovers'))return true;$company=pay_gl_001_current_company();$date=$date===null?date('Y-m-d'):$date;if(!pay_gl_001_date($date))return true;
 if(!pay_gl_001_scope_lock($company))return true;
 $q=db_query("SELECT cutover_id FROM ".TB_PREF."hrm_pay_gl_001_cutovers WHERE company_id=".db_escape($company)." AND legal_entity_id="
   .db_escape((int)$legal_entity_id)." AND (payroll_group_id=0 OR payroll_group_id=".db_escape((int)$payroll_group_id).") AND effective_from<="
   .db_escape($date)." ORDER BY effective_from DESC LIMIT 2");
 return !$q||db_num_rows($q)>0;
}

/** Privacy-minimized finance/audit drill-down: hashes, account/dimension projection and GL linkage only. */
function pay_gl_001_drilldown($journal_intent_id,&$error=null){
 $error=null;
 if(!pay_gl_001_require_access(PAY_GL_001_VIEW_PERMISSION,$error))return false;
 $j=db_query_single_row("SELECT journal_intent_id,company_id,legal_entity_id,payroll_group_id,payroll_period_id,"
   ."result_set_sha256,approval_sha256,journal_sha256,mapping_snapshot_sha256,line_set_sha256,"
   ."allocation_set_sha256,debit_minor,credit_minor,journal_date,currency_code FROM ".TB_PREF."hrm_pay_gl_001_journal_intents WHERE journal_intent_id="
   .db_escape((int)$journal_intent_id)." LIMIT 2");
 if(!$j||!pay_gl_001_assert_scope((int)$j['company_id'],$error))return pay_gl_001_runtime_fail($error,'drilldown_scope_denied');
 if(!pay_gl_001_require_versioned_owner('gl_view',$j,$error))return false;
 $rows=db_query_rows("SELECT l.line_no,l.account_code,l.entry_side,l.amount_minor,l.canonical_line_sha256,a.allocation_no,"
   ."a.allocated_amount_minor,a.allocation_sha256,ax.axis_no,ax.axis_code,ax.axis_value_sha256,"
   ."ax.core_slot_hint,gpl.core_dimension_id,gpl.core_dimension2_id,gpl.gl_counter,gp.gl_type,"
   ."gp.gl_trans_no,gp.posting_kind,gp.posting_sha256 FROM ".TB_PREF."hrm_pay_gl_001_journal_lines l JOIN ".TB_PREF."hrm_pay_gl_001_allocations a ON a.journal_line_id=l.journal_line_id JOIN "
   .TB_PREF."hrm_pay_gl_001_allocation_axes ax ON ax.allocation_id=a.allocation_id LEFT JOIN ".TB_PREF."hrm_pay_gl_001_gl_posting_lines gpl ON gpl.allocation_id=a.allocation_id LEFT JOIN "
   .TB_PREF."hrm_pay_gl_001_gl_postings gp ON gp.posting_id=gpl.posting_id WHERE l.journal_intent_id=".db_escape((int)$journal_intent_id)
   ." ORDER BY l.line_no,a.allocation_no,ax.axis_no,gp.posting_id");
 if($rows===false)return pay_gl_001_runtime_fail($error,'drilldown_query_failed');return array('journal'=>$j,'custody'=>$rows);
}
?>
