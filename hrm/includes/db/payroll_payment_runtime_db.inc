<?php
/**
 * PAY-PMT-001 governed payment lifecycle runtime.
 *
 * This service turns current, approved PAY-CORE results into immutable payment
 * intent custody, governs maker/checker release, binds a declarative PAY-CTRY
 * bank-file renderer, records transmission evidence, forward-only failures and
 * reissues, and independently reconciles settlement.  It never reads raw bank
 * secrets, executes legacy bank transactions, posts GL, opens network sockets, or
 * executes country-pack PHP callbacks.
 */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once($path_to_root.'/includes/payroll_payment_contract.inc');
include_once($path_to_root.'/hrm/includes/db/payroll_result_approval_governance_db.inc');
include_once($path_to_root.'/hrm/includes/db/person_bank_account_payment_instruction_binding_db.inc');
include_once($path_to_root.'/hrm/includes/db/payroll_country_activation_runtime_db.inc');
include_once($path_to_root.'/includes/payroll_country_capability_contract.inc');
include_once($path_to_root.'/includes/db/domain_audit_db.inc');

function pay_pmt_001_runtime_fail(&$error,$code){$error=$code;return false;}
function pay_pmt_001_current_company(){return isset($_SESSION['wa_current_user']->company)?(int)$_SESSION['wa_current_user']->company:-1;}
function pay_pmt_001_require_access($permission,&$error){return current_user_has_access($permission)?true:pay_pmt_001_runtime_fail($error,'permission_denied');}
function pay_pmt_001_now(){return gmdate('Y-m-d H:i:s');}
function pay_pmt_001_db_one($sql){$q=db_query($sql);if(!$q||db_num_rows($q)!==1)return false;return db_fetch_assoc($q);}
function pay_pmt_001_db_rows($sql){$q=db_query($sql);if(!$q)return false;$rows=array();while($r=db_fetch_assoc($q))$rows[]=$r;return $rows;}
function pay_pmt_001_assert_company($company,&$error){return (int)$company===pay_pmt_001_current_company()?true:pay_pmt_001_runtime_fail($error,'company_scope_denied');}
function pay_pmt_001_begin_owned_transaction(&$error){global $transaction_level;if(!empty($transaction_level))return pay_pmt_001_runtime_fail($error,'owned_transaction_required');begin_transaction();return true;}
function pay_pmt_001_sql_nullable($v){return $v===null?'NULL':db_escape($v);}

/** Return one latest approved PAY-CORE decision and prove it still binds current result/projection custody. */
function pay_pmt_001_current_approval($period_id,$for_update=false,&$error=null){
 $error=null;
 $period_id=(int)$period_id;
 $results=hrm_pay_core_010_result_set_for_period($period_id,$for_update,$error);
 if($results===false)return false;
 $scope=$results['scope'];
 $state=hrm_pay_core_010_state_for_scope(array('payroll_group_id'=>(int)$scope['payroll_group_id'],'legal_entity_id'=>(int)$scope['legal_entity_id']),
   $for_update,$se);
 if($state===false||$state['state']!=='active_new'||!is_sha256_hex($state['transition_sha256']))return pay_pmt_001_runtime_fail($error,
   $se?:'pay_core_010_not_active_new');
 $sql="SELECT a.approval_id,a.approval_intent_id,a.payroll_period_id,a.result_set_sha256,a.projection_set_sha256,a.intent_sha256,a.approval_draft_id,a.decision_token,a.approver_id,a.approval_sha256,i.maker_id FROM "
   .TB_PREF."hrm_pay_core_010_approvals a JOIN ".TB_PREF."hrm_pay_core_010_approval_intents i ON i.approval_intent_id=a.approval_intent_id WHERE a.payroll_period_id="
   .$period_id." AND i.payroll_group_id=".(int)$scope['payroll_group_id']." AND i.legal_entity_id=".(int)$scope['legal_entity_id']
   ." AND LOWER(a.decision_token)='approved' ORDER BY a.approval_id DESC LIMIT 2".($for_update?' FOR UPDATE':'');
 $rows=pay_pmt_001_db_rows($sql);if($rows===false||count($rows)<1)return pay_pmt_001_runtime_fail($error,'approved_payroll_result_missing');$a=$rows[0];if(!hash_equals((string)$results['set']['result_set_sha256'],(string)$a['result_set_sha256']))return pay_pmt_001_runtime_fail($error,'stale_or_superseded_payroll_result');
 $proof=hrm_pay_core_010_approval(array('intent_id'=>(int)$a['approval_intent_id'],'payroll_period_id'=>$period_id,'result_set_sha256'=>$a['result_set_sha256'],
   'projection_set_sha256'=>$a['projection_set_sha256'],'intent_sha256'=>$a['intent_sha256'],'approval_draft_id'=>(int)$a['approval_draft_id'],
   'decision_token'=>'approved','approver_id'=>(int)$a['approver_id'],'maker_id'=>(int)$a['maker_id']),$ae);
 if($proof===false||!hash_equals((string)$proof['approval_sha256'],(string)$a['approval_sha256']))return pay_pmt_001_runtime_fail($error,
   'approval_hash_mismatch');
 $projectionRows=pay_pmt_001_db_rows('SELECT result_id,result_sha256,projection_sha256 FROM '.TB_PREF.'hrm_pay_core_010_projections WHERE payroll_period_id='
   .$period_id.' ORDER BY result_id');
 $projection=$projectionRows===false?false:hrm_pay_core_010_projection_set($projectionRows,$pe);
 if($projection===false||!hash_equals((string)$projection['projection_set_sha256'],(string)$a['projection_set_sha256'])||(int)$projection['projection_count']!==(int)$results['set']['result_count'])return pay_pmt_001_runtime_fail($error,
   'current_projection_custody_mismatch');
 return array('scope'=>$scope,'state'=>$state,'results'=>$results,'approval'=>$a);
}

/** Require one independently reviewed PAY-GL journal for the exact approved result set/currency. */
function pay_pmt_001_current_gl_journal(array $core,$currency,&$error=null){
 $error=null;
 $currency=pay_pmt_001_currency($currency);
 if($currency===false)return pay_pmt_001_runtime_fail($error,'currency_invalid');
 $s=$core['scope'];
 $a=$core['approval'];
 $r=$core['results'];
 $sql="SELECT j.journal_intent_id,j.company_id,j.legal_entity_id,j.payroll_group_id,j.payroll_period_id,j.result_set_sha256,j.approval_sha256,j.currency_code,j.debit_minor,j.credit_minor,j.journal_sha256,rc.reconciliation_id,rc.status reconciliation_status,rv.review_id,rv.decision review_decision FROM "
   .TB_PREF."hrm_pay_gl_001_journal_intents j JOIN ".TB_PREF."hrm_pay_gl_001_reconciliations rc ON rc.journal_intent_id=j.journal_intent_id AND rc.journal_sha256=j.journal_sha256 JOIN "
   .TB_PREF."hrm_pay_gl_001_reviews rv ON rv.reconciliation_id=rc.reconciliation_id WHERE j.payroll_period_id=".(int)$s['period_id']
   ." AND j.payroll_group_id=".(int)$s['payroll_group_id']." AND j.legal_entity_id=".(int)$s['legal_entity_id']." AND j.result_set_sha256="
   .db_escape($r['set']['result_set_sha256'])." AND j.approval_sha256=".db_escape($a['approval_sha256'])." AND j.currency_code="
   .db_escape($currency)." AND rc.status='reconciled' AND rv.decision='approved' ORDER BY rv.review_id DESC LIMIT 2";
 $rows=pay_pmt_001_db_rows($sql);
 if($rows===false||count($rows)!==1)return pay_pmt_001_runtime_fail($error,'pay_gl_reconciliation_binding_missing_or_ambiguous');
 $j=$rows[0];
 if((int)$j['company_id']!==pay_pmt_001_current_company()||(int)$j['debit_minor']!==(int)$j['credit_minor']||!is_sha256_hex($j['journal_sha256']))return pay_pmt_001_runtime_fail($error,
   'pay_gl_reconciliation_binding_invalid');
 return $j;
}

/** Resolve the canonical Person for one immutable result without touching legacy bank fields. */
function pay_pmt_001_person_for_result(array $result,&$error=null){
 $error=null;
 $relationship=(int)$result['payroll_relationship_id'];
 if($relationship<=0)return pay_pmt_001_runtime_fail($error,'payroll_relationship_missing');
 $row=pay_pmt_001_db_one('SELECT w.person_id,pr.worker_id FROM '.TB_PREF.'hrm_payroll_relationships pr JOIN '.TB_PREF.'hrm_workers w ON w.worker_id=pr.worker_id WHERE pr.payroll_relationship_id='
   .$relationship.' LIMIT 2');
 if(!$row||(int)$row['person_id']<=0)return pay_pmt_001_runtime_fail($error,'person_scope_ambiguous_or_missing');
 return (int)$row['person_id'];
}

/** Deny duplicate execution if the same result has PAY-PMT custody or a historical paid legacy effect. */
function pay_pmt_001_assert_result_unpaid(array $result,$period_id,&$error=null){
 $error=null;$sha=(string)$result['result_sha256'];$q=db_query('SELECT payment_item_id FROM '.TB_PREF.'hrm_pay_pmt_001_payment_items WHERE source_result_sha256='.db_escape($sha).' LIMIT 1');if(!$q)return pay_pmt_001_runtime_fail($error,'payment_duplicate_check_failed');if(db_num_rows($q)>0)return pay_pmt_001_runtime_fail($error,'duplicate_payment_effect_denied');
 $period=hrm_pay_core_010_period_scope((int)$period_id,false,$pe);
 $employee=$period===false?false:hrm_pay_core_010_employee_for_result($result,$period,$ee);
 if($employee!==false){
   $table=function_exists('payslip_header_table')?payslip_header_table():'payslips';
   $sql='SELECT payslip_id,status,payment_trans_no FROM '.TB_PREF.$table.' WHERE payroll_period_id='.(int)$period_id.' AND employee_id='
     .db_escape($employee['employee_id']).' AND (status=3 OR payment_trans_no IS NOT NULL AND payment_trans_no<>0) LIMIT 1';
   $legacy=db_query($sql);
   if(!$legacy)return pay_pmt_001_runtime_fail($error,'legacy_payment_duplicate_check_failed');
   if(db_num_rows($legacy)>0)return pay_pmt_001_runtime_fail($error,'legacy_already_paid_effect_denied');
 }
 return true;
}

/** Convert one approved result to a deterministic payment item + version-bound bank allocations. */
function pay_pmt_001_build_item(array $result,$period_id,$value_at_utc,$item_no,&$error=null){
 $error=null;
 $currency=pay_pmt_001_currency($result['currency']);
 $minor=pay_pmt_001_decimal_to_minor($result['net_amount'],$me);
 if($currency===false||$minor===false)return pay_pmt_001_runtime_fail($error,$currency===false?'currency_invalid':$me);
 if(!pay_pmt_001_assert_result_unpaid($result,$period_id,$error))return false;
 $person=pay_pmt_001_person_for_result($result,$error);
 if($person===false)return false;
 $binding=get_hrm_person_bank_payment_instruction_binding($person,$currency,$value_at_utc);
 if(!is_array($binding)||!is_sha256_hex($binding['allocation_hash']))return pay_pmt_001_runtime_fail($error,'approved_bank_election_binding_missing');
 $percent=array();
 foreach($binding['allocations'] as $row)$percent[]=$row['allocation_value'];
 $weights=pay_pmt_001_normalize_percentage_weights($percent,$we);
 if($weights===false)return pay_pmt_001_runtime_fail($error,$we);
 $split=pay_pmt_001_split_minor($minor,$weights,$se);
 if($split===false)return pay_pmt_001_runtime_fail($error,$se);
 $item=pay_pmt_001_validate_item(array('beneficiary_subject_sha256'=>hash('sha256','person:'.$person),'source_result_sha256'=>$result['result_sha256'],
   'source_line_key'=>'pay-core-result:'.(int)$result['result_id'],'currency_code'=>$currency,'amount_minor'=>$minor,'payment_election_id'=>(int)$binding['payment_election_id'],
   'payment_election_row_version'=>(int)$binding['payment_election_row_version'],'bank_allocation_sha256'=>$binding['allocation_hash']),
   $ie);
 if($item===false)return pay_pmt_001_runtime_fail($error,$ie);
 $alloc=array();
 foreach(array_values($binding['allocations']) as $i=>$row){
   $token=pay_pmt_001_hash(array('person_id'=>$person,'payment_election_id'=>(int)$binding['payment_election_id'],'payment_election_row_version'=>(int)$binding['payment_election_row_version'],
     'payment_allocation_id'=>(int)$row['payment_allocation_id'],'person_bank_account_id'=>(int)$row['person_bank_account_id'],
     'bank_account_row_version'=>(int)$row['bank_account_row_version']));
   $alloc[]=array('allocation_no'=>$i+1,'person_bank_account_id'=>(int)$row['person_bank_account_id'],'bank_account_row_version'=>(int)$row['bank_account_row_version'],
     'allocation_weight_ppm'=>(int)$weights[$i],'allocated_amount_minor'=>(int)$split[$i],'beneficiary_token_sha256'=>$token);
 }
 $alloc=pay_pmt_001_validate_allocations($alloc,$minor,$ae);
 if($alloc===false)return pay_pmt_001_runtime_fail($error,$ae);
 return array('item_no'=>(int)$item_no,'person_id'=>$person,'item'=>$item,'allocations'=>$alloc,'binding'=>$binding);
}

/** Create one immutable intent per currency for the exact current approved result set. */
function pay_pmt_001_create_payment_intents_for_period($period_id,$value_at_utc,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_PREPARE_PERMISSION,$error))return false;
 $actor=current_user_id_or_zero();
 if($actor<=0||pay_pmt_001_time($value_at_utc)===false)return pay_pmt_001_runtime_fail($error,'intent_input_invalid');
 $core=pay_pmt_001_current_approval($period_id,false,$error);
 if($core===false||!pay_pmt_001_assert_company(pay_pmt_001_current_company(),$error))return false;
 $scope=$core['scope'];
 $groups=array();
 foreach($core['results']['rows'] as $r){
   $c=pay_pmt_001_currency($r['currency']);
   if($c===false)return pay_pmt_001_runtime_fail($error,'result_currency_invalid');
   $groups[$c][]=$r;
 }
 if(!pay_pmt_001_begin_owned_transaction($error))return false;
 $out=array();
 $ok=false;
 do{
   foreach($groups as $currency=>$rows){
     $existingByApproval=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_payment_intents WHERE result_set_sha256='
       .db_escape($core['results']['set']['result_set_sha256']).' AND approval_sha256='.db_escape($core['approval']['approval_sha256'])
       .' AND currency_code='.db_escape($currency).' LIMIT 2');
     if($existingByApproval){
       if(!pay_pmt_001_revalidate_intent($existingByApproval,$value_at_utc,$error))break 2;
       $out[]=$existingByApproval;
       continue;
     }
     $gl=pay_pmt_001_current_gl_journal($core,$currency,$error);
     if($gl===false)break 2;
     $items=array();
     $allAlloc=array();
     $total=0;
     $n=1;
     foreach($rows as $r){
       $built=pay_pmt_001_build_item($r,$period_id,$value_at_utc,$n++,$error);
       if($built===false)break 3;
       $items[]=$built;
       $total+=(int)$built['item']['amount_minor'];
       foreach($built['allocations'] as $a)$allAlloc[]=$a['allocation_sha256'];
     }
     $itemHashes=array();
     foreach($items as $x)$itemHashes[]=$x['item']['item_sha256'];
     sort($itemHashes,SORT_STRING);
     sort($allAlloc,SORT_STRING);
     $basis=array('company_id'=>pay_pmt_001_current_company(),'legal_entity_id'=>(int)$scope['legal_entity_id'],'payroll_group_id'=>(int)$scope['payroll_group_id'],
       'payroll_period_id'=>(int)$period_id,'result_set_sha256'=>$core['results']['set']['result_set_sha256'],'approval_sha256'=>$core['approval']['approval_sha256'],
       'pay_gl_journal_sha256'=>$gl['journal_sha256'],'currency_code'=>$currency,'total_minor'=>$total,'item_set_sha256'=>pay_pmt_001_hash($itemHashes),
       'allocation_set_sha256'=>pay_pmt_001_hash($allAlloc));
     $intentSha=pay_pmt_001_intent_sha256($basis);
     if($intentSha===false){
       $error='intent_hash_failed';
       break 2;
     }
     $existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_payment_intents WHERE intent_sha256='.db_escape($intentSha)
       .' LIMIT 2');
     if($existing){
       $out[]=$existing;
       continue;
     }
     $at=pay_pmt_001_now();
     $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_payment_intents (company_id,legal_entity_id,payroll_group_id,payroll_period_id,result_set_sha256,approval_sha256,pay_gl_journal_sha256,currency_code,total_minor,item_set_sha256,allocation_set_sha256,intent_sha256,prepared_by,prepared_at,created_at) VALUES ('
       .implode(',',array_map('db_escape',array($basis['company_id'],$basis['legal_entity_id'],$basis['payroll_group_id'],
       $basis['payroll_period_id'],$basis['result_set_sha256'],$basis['approval_sha256'],$basis['pay_gl_journal_sha256'],
       $basis['currency_code'],$basis['total_minor'],$basis['item_set_sha256'],$basis['allocation_set_sha256'],$intentSha,
       $actor,$at,$at))).')';
     if(!db_query($sql)){
       $error='intent_insert_failed';
       break 2;
     }
     $intentId=(int)db_insert_id();
     foreach($items as $x){
       $it=$x['item'];
       $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_payment_items (payment_intent_id,item_no,beneficiary_subject_sha256,source_result_sha256,source_line_key,currency_code,amount_minor,payment_election_id,payment_election_row_version,bank_allocation_sha256,item_sha256,created_at) VALUES ('
         .implode(',',array_map('db_escape',array($intentId,$x['item_no'],$it['beneficiary_subject_sha256'],$it['source_result_sha256'],
         $it['source_line_key'],$it['currency_code'],$it['amount_minor'],$it['payment_election_id'],$it['payment_election_row_version'],
         $it['bank_allocation_sha256'],$it['item_sha256'],$at))).')';
       if(!db_query($sql)){
         $error='payment_item_insert_failed';
         break 3;
       }
       $itemId=(int)db_insert_id();
       foreach($x['allocations'] as $a){
         $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_item_allocations (payment_item_id,allocation_no,person_bank_account_id,bank_account_row_version,allocation_weight_ppm,allocated_amount_minor,beneficiary_token_sha256,allocation_sha256,created_at) VALUES ('
           .implode(',',array_map('db_escape',array($itemId,$a['allocation_no'],$a['person_bank_account_id'],$a['bank_account_row_version'],
           $a['allocation_weight_ppm'],$a['allocated_amount_minor'],$a['beneficiary_token_sha256'],$a['allocation_sha256'],
           $at))).')';
         if(!db_query($sql)){
           $error='payment_allocation_insert_failed';
           break 4;
         }
       }
     }
     $out[]=array('payment_intent_id'=>$intentId,'intent_sha256'=>$intentSha,'currency_code'=>$currency,'total_minor'=>$total);
   }
   $ok=true;
 }while(false);
 if($ok)commit_transaction();
 else cancel_transaction();
 return $ok?$out:false;
}

/** Revalidate result approval and every bank/election version captured by an intent. */
function pay_pmt_001_revalidate_intent($intent,$value_at_utc,&$error=null){
 $error=null;
 if(!is_array($intent)||pay_pmt_001_time($value_at_utc)===false)return pay_pmt_001_runtime_fail($error,'intent_revalidation_input_invalid');
 $core=pay_pmt_001_current_approval((int)$intent['payroll_period_id'],false,$error);
 if($core===false||!hash_equals((string)$core['results']['set']['result_set_sha256'],(string)$intent['result_set_sha256'])||!hash_equals((string)$core['approval']['approval_sha256'],
   (string)$intent['approval_sha256']))return pay_pmt_001_runtime_fail($error,'stale_or_superseded_approval_denied');
 $current=array();
 foreach($core['results']['rows'] as $r)$current[$r['result_sha256']]=$r;
 $items=pay_pmt_001_db_rows('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_payment_items WHERE payment_intent_id='.(int)$intent['payment_intent_id']
   .' ORDER BY item_no');
 if($items===false||!count($items))return pay_pmt_001_runtime_fail($error,'payment_items_missing');
 foreach($items as $it){
   if(!isset($current[$it['source_result_sha256']]))return pay_pmt_001_runtime_fail($error,'stale_result_member_denied');
   $person=pay_pmt_001_person_for_result($current[$it['source_result_sha256']],$error);
   if($person===false)return false;
   $binding=get_hrm_person_bank_payment_instruction_binding($person,$it['currency_code'],$value_at_utc);
   if(!is_array($binding)||(int)$binding['payment_election_id']!==(int)$it['payment_election_id']||(int)$binding['payment_election_row_version']!==(int)$it['payment_election_row_version']||!hash_equals((string)$binding['allocation_hash'],
     (string)$it['bank_allocation_sha256']))return pay_pmt_001_runtime_fail($error,'stale_bank_or_election_denied');
 }
 $gl=pay_pmt_001_current_gl_journal($core,$intent['currency_code'],$error);
 if($gl===false||!hash_equals((string)$gl['journal_sha256'],(string)$intent['pay_gl_journal_sha256']))return pay_pmt_001_runtime_fail($error,
   'pay_gl_binding_stale');
 return true;
}

/** Prepare deterministic batch membership. Preparation never releases or transmits. */
function pay_pmt_001_prepare_batch(array $intent_ids,$payment_date,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_PREPARE_PERMISSION,$error))return false;
 $actor=current_user_id_or_zero();
 $payment_date=pay_pmt_001_date($payment_date);
 if($actor<=0||$payment_date===false||empty($intent_ids))return pay_pmt_001_runtime_fail($error,'batch_input_invalid');
 $ids=array_values(array_unique(array_map('intval',$intent_ids)));
 sort($ids,SORT_NUMERIC);
 if(count($ids)!==1)return pay_pmt_001_runtime_fail($error,'batch_requires_single_currency_intent');
 foreach($ids as $id)if($id<=0)return pay_pmt_001_runtime_fail($error,'batch_intent_invalid');
 $rows=pay_pmt_001_db_rows('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_payment_intents WHERE payment_intent_id IN ('.implode(',',
   $ids).') ORDER BY payment_intent_id');
 if($rows===false||count($rows)!==count($ids))return pay_pmt_001_runtime_fail($error,'batch_intent_missing');
 $first=$rows[0];
 if(!pay_pmt_001_assert_company((int)$first['company_id'],$error))return false;
 $itemRows=array();
 $total=0;
 $intentHashes=array();
 foreach($rows as $intent){
   foreach(array('company_id','legal_entity_id','payroll_group_id','payroll_period_id','currency_code') as $k)if((string)$intent[$k]!== (string)$first[$k])return pay_pmt_001_runtime_fail($error,
     'batch_scope_mixed');
   if(!pay_pmt_001_revalidate_intent($intent,$payment_date.' 12:00:00',$error))return false;
   $intentHashes[]=$intent['intent_sha256'];
   $its=pay_pmt_001_db_rows('SELECT payment_item_id,item_sha256,amount_minor FROM '.TB_PREF.'hrm_pay_pmt_001_payment_items WHERE payment_intent_id='
     .(int)$intent['payment_intent_id'].' ORDER BY payment_item_id');
   if($its===false||!count($its))return pay_pmt_001_runtime_fail($error,'batch_item_missing');
   foreach($its as $it){
     $itemRows[]=$it;
     $total+=(int)$it['amount_minor'];
   }
 }
 sort($intentHashes,SORT_STRING);
 $itemHashes=array_column($itemRows,'item_sha256');
 sort($itemHashes,SORT_STRING);
 $basis=array('company_id'=>(int)$first['company_id'],'legal_entity_id'=>(int)$first['legal_entity_id'],'payroll_group_id'=>(int)$first['payroll_group_id'],
   'payroll_period_id'=>(int)$first['payroll_period_id'],'payment_date'=>$payment_date,'currency_code'=>$first['currency_code'],
   'intent_set_sha256'=>pay_pmt_001_hash($intentHashes),'item_set_sha256'=>pay_pmt_001_hash($itemHashes),'total_minor'=>$total);
 $sha=pay_pmt_001_batch_sha256($basis);
 if($sha===false)return pay_pmt_001_runtime_fail($error,'batch_hash_failed');
 $existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_batches WHERE batch_sha256='.db_escape($sha).' LIMIT 2');
 if($existing)return $existing;
 if(!pay_pmt_001_begin_owned_transaction($error))return false;
 $at=pay_pmt_001_now();
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_batches (company_id,legal_entity_id,payroll_group_id,payroll_period_id,payment_date,currency_code,intent_set_sha256,item_set_sha256,total_minor,batch_sha256,prepared_by,prepared_at,created_at) VALUES ('
   .implode(',',array_map('db_escape',array($basis['company_id'],$basis['legal_entity_id'],$basis['payroll_group_id'],$basis['payroll_period_id'],
   $basis['payment_date'],$basis['currency_code'],$basis['intent_set_sha256'],$basis['item_set_sha256'],$basis['total_minor'],
   $sha,$actor,$at,$at))).')';
 if(!db_query($sql)){
   cancel_transaction();
   return pay_pmt_001_runtime_fail($error,'batch_insert_failed');
 }
 $batchId=(int)db_insert_id();
 $n=1;
 foreach($itemRows as $it){
   $bi=pay_pmt_001_hash(array('payment_batch_id'=>$batchId,'payment_item_id'=>(int)$it['payment_item_id'],'batch_item_no'=>$n,
     'payment_item_sha256'=>$it['item_sha256']));
   $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_batch_items (payment_batch_id,payment_item_id,batch_item_no,payment_item_sha256,batch_item_sha256,created_at) VALUES ('
     .implode(',',array_map('db_escape',array($batchId,$it['payment_item_id'],$n,$it['item_sha256'],$bi,$at))).')';
   if(!db_query($sql)){
     cancel_transaction();
     return pay_pmt_001_runtime_fail($error,'batch_item_insert_failed');
   }
   $n++;
 }
 commit_transaction();
 return array('payment_batch_id'=>$batchId,'batch_sha256'=>$sha,'total_minor'=>$total,'prepared_by'=>$actor);
}

/** Release or reject one batch with explicit maker/checker separation and assurance evidence. */
function pay_pmt_001_release_batch($batch_id,$decision,$assurance_event_sha256,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_RELEASE_PERMISSION,$error)||!pay_pmt_001_require_access(PAY_PMT_001_REVIEW_PERMISSION,
   $error))return false;
 $decision=strtolower(trim((string)$decision));
 $actor=current_user_id_or_zero();
 if(!in_array($decision,array('approved','rejected'),true)||!is_sha256_hex($assurance_event_sha256)||$actor<=0)return pay_pmt_001_runtime_fail($error,
   'release_input_invalid');
 $batch=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_batches WHERE payment_batch_id='.(int)$batch_id.' LIMIT 2');
 if(!$batch||!pay_pmt_001_assert_company((int)$batch['company_id'],$error))return pay_pmt_001_runtime_fail($error,$error?:'batch_missing');
 if((int)$batch['prepared_by']===$actor)return pay_pmt_001_runtime_fail($error,'maker_checker_separation_required');
 $items=pay_pmt_001_db_rows('SELECT DISTINCT pi.* FROM '.TB_PREF.'hrm_pay_pmt_001_batch_items bi JOIN '.TB_PREF.'hrm_pay_pmt_001_payment_items it ON it.payment_item_id=bi.payment_item_id JOIN '
   .TB_PREF.'hrm_pay_pmt_001_payment_intents pi ON pi.payment_intent_id=it.payment_intent_id WHERE bi.payment_batch_id='.(int)$batch_id
   .' ORDER BY pi.payment_intent_id');
 if($items===false||!count($items))return pay_pmt_001_runtime_fail($error,'batch_intent_custody_missing');
 foreach($items as $intent)if(!pay_pmt_001_revalidate_intent($intent,$batch['payment_date'].' 12:00:00',$error))return false;
 $basis=array('payment_batch_id'=>(int)$batch_id,'batch_sha256'=>$batch['batch_sha256'],'maker_id'=>(int)$batch['prepared_by'],
   'checker_id'=>$actor,'assurance_event_sha256'=>$assurance_event_sha256,'decision'=>$decision);
 $sha=pay_pmt_001_release_sha256($basis);
 $existing=pay_pmt_001_db_rows('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_batch_releases WHERE payment_batch_id='.(int)$batch_id
   .' ORDER BY batch_release_id DESC LIMIT 2');
 if($existing===false)return pay_pmt_001_runtime_fail($error,'release_lookup_failed');
 if(count($existing)){
   if(hash_equals((string)$existing[0]['release_sha256'],$sha))return $existing[0];
   return pay_pmt_001_runtime_fail($error,'batch_already_decided');
 }
 $at=pay_pmt_001_now();
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_batch_releases (payment_batch_id,batch_sha256,maker_id,checker_id,assurance_event_sha256,decision,release_sha256,released_at,created_at) VALUES ('
   .implode(',',array_map('db_escape',array($batch_id,$batch['batch_sha256'],$batch['prepared_by'],$actor,$assurance_event_sha256,
   $decision,$sha,$at,$at))).')';
 if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'release_insert_failed');
 return array('batch_release_id'=>(int)db_insert_id(),'release_sha256'=>$sha,'decision'=>$decision,'checker_id'=>$actor);
}

/** Resolve an accepted declarative bank-file artifact for the active country-pack binding. */
function pay_pmt_001_country_renderer_contract(array $batch,array $renderer,&$error=null){
 $error=null;
 $resolution=pay_ctry_002_runtime_resolution_for_update((int)$batch['company_id'],(int)$batch['legal_entity_id'],null,$batch['payment_date'],
   time(),false,$re);
 if($resolution===false||$resolution['status']!=='governed'||empty($resolution['pack_version_id']))return pay_pmt_001_runtime_fail($error,
   $re?:'governed_country_pack_required');
 $pack=(int)$resolution['pack_version_id'];
 $sql="SELECT ac.*,d.capability_code,d.artifact_type definition_artifact_type,d.host_adapter definition_host_adapter,d.host_version definition_host_version,v.status registry_status,h.status adapter_status FROM "
   .TB_PREF."pay_ctry_pack_artifact_contracts ac JOIN ".TB_PREF."pay_ctry_capability_contract_definitions d ON d.capability_definition_id=ac.capability_definition_id JOIN "
   .TB_PREF."pay_ctry_capability_contract_versions v ON v.registry_version_id=ac.registry_version_id JOIN ".TB_PREF."pay_ctry_host_adapters h ON h.adapter_code=ac.host_adapter AND h.adapter_version=ac.host_version WHERE ac.pack_version_id="
   .$pack." AND d.capability_code='jurisdiction.bank_files' AND ac.host_adapter='bank-files.renderer.v1' AND ac.host_version='1.0' ORDER BY ac.ordinal_no,ac.artifact_contract_id LIMIT 2";
 $rows=pay_pmt_001_db_rows($sql);
 if($rows===false||count($rows)!==1)return pay_pmt_001_runtime_fail($error,'bank_renderer_contract_missing_or_ambiguous');
 $c=$rows[0];
 $claim=array('pack_version_id'=>$pack,'artifact_id'=>(int)$c['artifact_id'],'capability_code'=>$c['capability_code'],'artifact_type'=>$c['artifact_type'],
   'media_type'=>$c['media_type'],'host_adapter'=>$c['host_adapter'],'host_version'=>$c['host_version'],'payload_sha256'=>$c['payload_sha256'],
   'contract_sha256'=>$c['contract_sha256'],'ordinal_no'=>(int)$c['ordinal_no']);
 if(!pay_ctry_003_validate_artifact_contract($claim,$ce)||$c['registry_status']!=='active'||$c['adapter_status']!=='active')return pay_pmt_001_runtime_fail($error,
   $ce?:'bank_renderer_contract_inactive');
 if(isset($renderer['country_pack_version_id'])&&(int)$renderer['country_pack_version_id']!==$pack)return pay_pmt_001_runtime_fail($error,
   'country_pack_version_mismatch');
 return $c;
}

/** Render a deterministic command descriptor only; no file or network side effect occurs here. */
/*
function pay_pmt_001_render_released_batch($batch_release_id,array $renderer,&$error=null){
 $error=null;if(!pay_pmt_001_require_access(PAY_PMT_001_RELEASE_PERMISSION,$error))return false;foreach(array('renderer_id','renderer_version','provider_id','provider_config_sha256','media_type','external_object_ref_sha256') as $k)if(!isset($renderer[$k]))return pay_pmt_001_runtime_fail($error,'renderer_input_missing');if(pay_pmt_001_token($renderer['renderer_id'],96)===false||pay_pmt_001_token($renderer['renderer_version'],24)===false||pay_pmt_001_token($renderer['provider_id'],96)===false||!is_sha256_hex($renderer['provider_config_sha256'])||!is_sha256_hex($renderer['external_object_ref_sha256']))return pay_pmt_001_runtime_fail($error,'renderer_input_invalid');$rel=pay_pmt_001_db_one('SELECT br.*,b.* FROM '.TB_PREF.'hrm_pay_pmt_001_batch_releases br JOIN '.TB_PREF.'hrm_pay_pmt_001_batches b ON b.payment_batch_id=br.payment_batch_id WHERE br.batch_release_id='.(int)$batch_release_id.' LIMIT 2');if(!$rel||$rel['decision']!=='approved'||!pay_pmt_001_assert_company((int)$rel['company_id'],$error))return pay_pmt_001_runtime_fail($error,$error?:'approved_release_missing');$contract=pay_pmt_001_country_renderer_contract($rel,$renderer,$error);if($contract===false)return false;if($renderer['media_type']!==$contract['media_type'])return pay_pmt_001_runtime_fail($error,'renderer_media_type_mismatch');$rows=pay_pmt_001_db_rows('SELECT bi.batch_item_no,it.payment_item_id,it.item_sha256,it.currency_code,it.amount_minor,a.allocation_no,a.allocated_amount_minor,a.beneficiary_token_sha256,a.allocation_sha256 FROM '.TB_PREF.'hrm_pay_pmt_001_batch_items bi JOIN '.TB_PREF.'hrm_pay_pmt_001_payment_items it ON it.payment_item_id=bi.payment_item_id JOIN '.TB_PREF.'hrm_pay_pmt_001_item_allocations a ON a.payment_item_id=it.payment_item_id WHERE bi.payment_batch_id='.(int)$rel['payment_batch_id'].' ORDER BY bi.batch_item_no,a.allocation_no');if($rows===false||!count($rows))return pay_pmt_001_runtime_fail($error,'renderer_batch_members_missing');$payloadRows=array();$sum=array();$items=array();foreach($rows as $r){$payloadRows[]=array('batch_item_no'=>(int)$r['batch_item_no'],'item_sha256'=>$r['item_sha256'],'currency_code'=>$r['currency_code'],'amount_minor'=>(int)$r['amount_minor'],'allocation_no'=>(int)$r['allocation_no'],'allocated_amount_minor'=>(int)$r['allocated_amount_minor'],'beneficiary_token_sha256'=>$r['beneficiary_token_sha256'],'allocation_sha256'=>$r['allocation_sha256']);$sum[(int)$r['payment_item_id']]=isset($sum[(int)$r['payment_item_id']])?$sum[(int)$r['payment_item_id']]+(int)$r['allocated_amount_minor']:(int)$r['allocated_amount_minor'];$items[(int)$r['payment_item_id']]=(int)$r['amount_minor'];}foreach($items as $id=>$amt)if(!isset($sum[$id])||$sum[$id]!==$amt)return pay_pmt_001_runtime_fail($error,'renderer_allocation_reconciliation_failed');$payload=pay_pmt_001_hash(array('contract_sha256'=>$contract['contract_sha256'],'batch_sha256'=>$rel['batch_sha256'],'rows'=>$payloadRows));$basis=array('release_sha256'=>$rel['release_sha256'],'source_batch_sha256'=>$rel['batch_sha256'],'country_pack_version_id'=>(int)$contract['pack_version_id'],'renderer_id'=>$renderer['renderer_id'],'renderer_version'=>$renderer['renderer_version'],'provider_id'=>$renderer['provider_id'],'provider_config_sha256'=>$renderer['provider_config_sha256'],'media_type'=>$renderer['media_type'],'payload_sha256'=>$payload,'total_minor'=>(int)$rel['total_minor'],'item_count'=>count($items));$sha=pay_pmt_001_artifact_sha256($basis);$existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_artifacts WHERE artifact_sha256='.db_escape($sha).' LIMIT 2');if($existing)return $existing;$at=pay_pmt_001_now();$sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_artifacts (batch_release_id,release_sha256,source_batch_sha256,country_pack_version_id,renderer_id,renderer_version,provider_id,provider_config_sha256,media_type,payload_sha256,artifact_sha256,external_object_ref_sha256,total_minor,item_count,rendered_by,rendered_at,created_at) VALUES ('.implode(',',array_map('db_escape',array($batch_release_id,$basis['release_sha256'],$basis['source_batch_sha256'],$basis['country_pack_version_id'],$basis['renderer_id'],$basis['renderer_version'],$basis['provider_id'],$basis['provider_config_sha256'],$basis['media_type'],$basis['payload_sha256'],$sha,$renderer['external_object_ref_sha256'],$basis['total_minor'],$basis['item_count'],current_user_id_or_zero(),$at,$at))).')';if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'artifact_insert_failed');return array('payment_artifact_id'=>(int)db_insert_id(),'artifact_sha256'=>$sha,'payload_sha256'=>$payload,'total_minor'=>(int)$rel['total_minor'],'item_count'=>count($items),'external_object_ref_sha256'=>$renderer['external_object_ref_sha256']);
}

*/
/** Render a deterministic command descriptor only; no file or network side effect occurs here. */
function pay_pmt_001_render_released_batch($batch_release_id,array $renderer,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_RELEASE_PERMISSION,$error))return false;
 $actor=current_user_id_or_zero();
 if($actor<=0)return pay_pmt_001_runtime_fail($error,'renderer_actor_missing');
 foreach(array('renderer_id','renderer_version','provider_id','provider_config_sha256','media_type','external_object_ref_sha256') as $k)if(!isset($renderer[$k]))return pay_pmt_001_runtime_fail($error,
   'renderer_input_missing');
 if(pay_pmt_001_token($renderer['renderer_id'],96)===false||pay_pmt_001_token($renderer['renderer_version'],24)===false||pay_pmt_001_token($renderer['provider_id'],
   96)===false||!is_sha256_hex($renderer['provider_config_sha256'])||!is_sha256_hex($renderer['external_object_ref_sha256']))return pay_pmt_001_runtime_fail($error,
   'renderer_input_invalid');
 $rel=pay_pmt_001_db_one('SELECT br.*,b.* FROM '.TB_PREF.'hrm_pay_pmt_001_batch_releases br JOIN '.TB_PREF.'hrm_pay_pmt_001_batches b ON b.payment_batch_id=br.payment_batch_id WHERE br.batch_release_id='
   .(int)$batch_release_id.' LIMIT 2');
 if(!$rel||$rel['decision']!=='approved'||!pay_pmt_001_assert_company((int)$rel['company_id'],$error))return pay_pmt_001_runtime_fail($error,
   $error?:'approved_release_missing');
 $releaseSha=pay_pmt_001_release_sha256(array('payment_batch_id'=>(int)$rel['payment_batch_id'],'batch_sha256'=>$rel['batch_sha256'],
   'maker_id'=>(int)$rel['maker_id'],'checker_id'=>(int)$rel['checker_id'],'assurance_event_sha256'=>$rel['assurance_event_sha256'],
   'decision'=>$rel['decision']));
 if($releaseSha===false||!hash_equals((string)$rel['release_sha256'],$releaseSha))return pay_pmt_001_runtime_fail($error,
   'release_custody_mismatch');
 $contract=pay_pmt_001_country_renderer_contract($rel,$renderer,$error);
 if($contract===false)return false;
 if((string)$renderer['renderer_id']!==(string)$contract['host_adapter']||(string)$renderer['renderer_version']!==(string)$contract['host_version'])return pay_pmt_001_runtime_fail($error,
   'renderer_contract_binding_mismatch');
 if($renderer['media_type']!==$contract['media_type'])return pay_pmt_001_runtime_fail($error,'renderer_media_type_mismatch');
 $rows=pay_pmt_001_db_rows('SELECT bi.batch_item_no,bi.payment_item_sha256,bi.batch_item_sha256,it.payment_item_id,it.item_sha256,it.currency_code,it.amount_minor,a.allocation_no,a.person_bank_account_id,a.bank_account_row_version,a.allocation_weight_ppm,a.allocated_amount_minor,a.beneficiary_token_sha256,a.allocation_sha256 FROM '
   .TB_PREF.'hrm_pay_pmt_001_batch_items bi JOIN '.TB_PREF.'hrm_pay_pmt_001_payment_items it ON it.payment_item_id=bi.payment_item_id JOIN '
   .TB_PREF.'hrm_pay_pmt_001_item_allocations a ON a.payment_item_id=it.payment_item_id WHERE bi.payment_batch_id='.(int)$rel['payment_batch_id']
   .' ORDER BY bi.batch_item_no,a.allocation_no');
 if($rows===false||!count($rows))return pay_pmt_001_runtime_fail($error,'renderer_batch_members_missing');
 $membership=pay_pmt_001_validate_batch_membership($rel,$rows,$error);
 if($membership===false)return false;
 $payloadRows=array();
 $sum=array();
 $items=array();
 foreach($rows as $r){
   $payloadRows[]=array('batch_item_no'=>(int)$r['batch_item_no'],'item_sha256'=>$r['item_sha256'],'currency_code'=>$r['currency_code'],
     'amount_minor'=>(int)$r['amount_minor'],'allocation_no'=>(int)$r['allocation_no'],'allocated_amount_minor'=>(int)$r['allocated_amount_minor'],
     'beneficiary_token_sha256'=>$r['beneficiary_token_sha256'],'allocation_sha256'=>$r['allocation_sha256']);
   $sum[(int)$r['payment_item_id']]=isset($sum[(int)$r['payment_item_id']])?$sum[(int)$r['payment_item_id']]+(int)$r['allocated_amount_minor']:(int)$r['allocated_amount_minor'];
   $items[(int)$r['payment_item_id']]=(int)$r['amount_minor'];
 }
 $payload=pay_pmt_001_hash(array('contract_sha256'=>$contract['contract_sha256'],'batch_sha256'=>$rel['batch_sha256'],'rows'=>$payloadRows));
 $basis=array('release_sha256'=>$rel['release_sha256'],'source_batch_sha256'=>$rel['batch_sha256'],'country_pack_version_id'=>(int)$contract['pack_version_id'],
   'renderer_id'=>$renderer['renderer_id'],'renderer_version'=>$renderer['renderer_version'],'provider_id'=>$renderer['provider_id'],
   'provider_config_sha256'=>$renderer['provider_config_sha256'],'media_type'=>$renderer['media_type'],'payload_sha256'=>$payload,
   'total_minor'=>(int)$rel['total_minor'],'item_count'=>(int)$membership['item_count']);
 $sha=pay_pmt_001_artifact_sha256($basis);
 $existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_artifacts WHERE artifact_sha256='.db_escape($sha)
   .' LIMIT 2');
 if($existing)return $existing;
 $at=pay_pmt_001_now();
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_artifacts (batch_release_id,release_sha256,source_batch_sha256,country_pack_version_id,renderer_id,renderer_version,provider_id,provider_config_sha256,media_type,payload_sha256,artifact_sha256,external_object_ref_sha256,total_minor,item_count,rendered_by,rendered_at,created_at) VALUES ('
   .implode(',',array_map('db_escape',array($batch_release_id,$basis['release_sha256'],$basis['source_batch_sha256'],$basis['country_pack_version_id'],
   $basis['renderer_id'],$basis['renderer_version'],$basis['provider_id'],$basis['provider_config_sha256'],$basis['media_type'],
   $basis['payload_sha256'],$sha,$renderer['external_object_ref_sha256'],$basis['total_minor'],$basis['item_count'],$actor,
   $at,$at))).')';
 if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'artifact_insert_failed');
 return array('payment_artifact_id'=>(int)db_insert_id(),'artifact_sha256'=>$sha,'payload_sha256'=>$payload,'total_minor'=>(int)$rel['total_minor'],
   'item_count'=>(int)$membership['item_count'],'external_object_ref_sha256'=>$renderer['external_object_ref_sha256']);
}

/** Validate that released batch membership, item/allocation custody and totals are exact. */
function pay_pmt_001_validate_batch_membership(array $batch,array $rows,&$error=null){
 $error=null;
 $items=array();
 $itemNos=array();
 $itemHashes=array();
 $allocationNos=array();
 $allocationTotals=array();
 $allocationWeights=array();
 $total=0;
 foreach($rows as $row){
   $itemId=(int)$row['payment_item_id'];
   $itemNo=(int)$row['batch_item_no'];
   $allocationNo=(int)$row['allocation_no'];
   if($itemId<=0||$itemNo<=0||$allocationNo<=0||!is_sha256_hex($row['item_sha256'])||!is_sha256_hex($row['payment_item_sha256'])||!is_sha256_hex($row['batch_item_sha256'])||!is_sha256_hex($row['allocation_sha256'])||!is_sha256_hex($row['beneficiary_token_sha256'])||$row['payment_item_sha256']!==$row['item_sha256']||$row['currency_code']!==$batch['currency_code'])return pay_pmt_001_runtime_fail($error,
     'batch_item_custody_mismatch');
   if(isset($itemNos[$itemNo])&&$itemNos[$itemNo]!==$itemId)return pay_pmt_001_runtime_fail($error,'batch_item_number_mismatch');
   $itemNos[$itemNo]=$itemId;
   if(!isset($items[$itemId])){
     $items[$itemId]=array('item_no'=>$itemNo,'item_sha256'=>$row['item_sha256'],'amount_minor'=>(int)$row['amount_minor']);
     $itemHashes[]=$row['item_sha256'];
     $total+=(int)$row['amount_minor'];
   }elseif($items[$itemId]['item_no']!==$itemNo||$items[$itemId]['item_sha256']!==$row['item_sha256']||$items[$itemId]['amount_minor']!==(int)$row['amount_minor'])return pay_pmt_001_runtime_fail($error,
     'batch_item_projection_mismatch');
   $expectedBatchItem=pay_pmt_001_hash(array('payment_batch_id'=>(int)$batch['payment_batch_id'],'payment_item_id'=>$itemId,
     'batch_item_no'=>$itemNo,'payment_item_sha256'=>$row['item_sha256']));
   if($expectedBatchItem===false||!hash_equals((string)$row['batch_item_sha256'],$expectedBatchItem))return pay_pmt_001_runtime_fail($error,
     'batch_item_hash_mismatch');
   if(isset($allocationNos[$itemId][$allocationNo]))return pay_pmt_001_runtime_fail($error,'batch_allocation_number_mismatch');
   $allocationNos[$itemId][$allocationNo]=true;
   $weight=pay_pmt_001_posint($row['allocation_weight_ppm']);
   $amount=pay_pmt_001_uint($row['allocated_amount_minor']);
   if($weight===false||$amount===false||$weight>1000000)return pay_pmt_001_runtime_fail($error,'batch_allocation_invalid');
   $expectedAllocation=pay_pmt_001_hash(array('allocation_no'=>$allocationNo,'person_bank_account_id'=>(int)$row['person_bank_account_id'],
     'bank_account_row_version'=>(int)$row['bank_account_row_version'],'allocation_weight_ppm'=>$weight,'allocated_amount_minor'=>$amount,
     'beneficiary_token_sha256'=>$row['beneficiary_token_sha256']));
   if($expectedAllocation===false||!hash_equals((string)$row['allocation_sha256'],$expectedAllocation))return pay_pmt_001_runtime_fail($error,
     'batch_allocation_hash_mismatch');
   $allocationTotals[$itemId]=isset($allocationTotals[$itemId])?$allocationTotals[$itemId]+$amount:$amount;
   $allocationWeights[$itemId]=isset($allocationWeights[$itemId])?$allocationWeights[$itemId]+$weight:$weight;
 }
 $expectedNos=count($items)?range(1,count($items)):array();
 $actualNos=array_keys($itemNos);
 sort($actualNos,SORT_NUMERIC);
 if($actualNos!==$expectedNos)return pay_pmt_001_runtime_fail($error,'batch_item_membership_mismatch');
 sort($itemHashes,SORT_STRING);
 $itemSet=pay_pmt_001_hash($itemHashes);
 if($itemSet===false||!hash_equals((string)$batch['item_set_sha256'],$itemSet))return pay_pmt_001_runtime_fail($error,'batch_item_set_mismatch');
 if($total!==(int)$batch['total_minor'])return pay_pmt_001_runtime_fail($error,'batch_total_mismatch');
 foreach($items as $itemId=>$item){
   if(!isset($allocationTotals[$itemId])||$allocationTotals[$itemId]!==$item['amount_minor']||!isset($allocationWeights[$itemId])||$allocationWeights[$itemId]!==1000000)return pay_pmt_001_runtime_fail($error,
     'batch_allocation_reconciliation_failed');
 }
 $expectedBatch=pay_pmt_001_batch_sha256(array('company_id'=>(int)$batch['company_id'],'legal_entity_id'=>(int)$batch['legal_entity_id'],
   'payroll_group_id'=>(int)$batch['payroll_group_id'],'payroll_period_id'=>(int)$batch['payroll_period_id'],'payment_date'=>$batch['payment_date'],
   'currency_code'=>$batch['currency_code'],'intent_set_sha256'=>$batch['intent_set_sha256'],'item_set_sha256'=>$batch['item_set_sha256'],
   'total_minor'=>(int)$batch['total_minor']));
 if($expectedBatch===false||!hash_equals((string)$batch['batch_sha256'],$expectedBatch))return pay_pmt_001_runtime_fail($error,
   'batch_checksum_mismatch');
 return array('item_count'=>count($items));
}

/** Authorize a durable transmission outbox entry; provider I/O remains outside this runtime. */
function pay_pmt_001_authorize_transmission($payment_artifact_id,$transmission_kind,$assurance_event_sha256,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_TRANSMIT_PERMISSION,$error))return false;
 $actor=current_user_id_or_zero();
 $kind=pay_pmt_001_token($transmission_kind,32);
 if($actor<=0||$kind===false||!is_sha256_hex($assurance_event_sha256))return pay_pmt_001_runtime_fail($error,'transmission_input_invalid');
 $a=pay_pmt_001_db_one('SELECT a.*,b.company_id,b.prepared_by,br.checker_id FROM '.TB_PREF.'hrm_pay_pmt_001_artifacts a JOIN '
   .TB_PREF.'hrm_pay_pmt_001_batch_releases br ON br.batch_release_id=a.batch_release_id JOIN '.TB_PREF.'hrm_pay_pmt_001_batches b ON b.payment_batch_id=br.payment_batch_id WHERE a.payment_artifact_id='
   .(int)$payment_artifact_id.' AND br.decision=\'approved\' LIMIT 2');
 if(!$a||!pay_pmt_001_assert_company((int)$a['company_id'],$error))return pay_pmt_001_runtime_fail($error,$error?:'artifact_missing');
 if($actor===(int)$a['prepared_by'])return pay_pmt_001_runtime_fail($error,'batch_maker_cannot_transmit');
 $basis=array('artifact_sha256'=>$a['artifact_sha256'],'provider_id'=>$a['provider_id'],'provider_config_sha256'=>$a['provider_config_sha256'],
   'transmission_kind'=>$kind);
 $key=pay_pmt_001_outbox_key($basis);
 $existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_outbox WHERE idempotency_key_sha256='.db_escape($key)
   .' LIMIT 2');
 if($existing)return $existing;
 $at=pay_pmt_001_now();
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_outbox (payment_artifact_id,artifact_sha256,provider_id,provider_config_sha256,transmission_kind,idempotency_key_sha256,authorized_by,assurance_event_sha256,authorized_at,created_at) VALUES ('
   .implode(',',array_map('db_escape',array($payment_artifact_id,$a['artifact_sha256'],$a['provider_id'],$a['provider_config_sha256'],
   $kind,$key,$actor,$assurance_event_sha256,$at,$at))).')';
 if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'outbox_insert_failed');
 return array('outbox_id'=>(int)db_insert_id(),'idempotency_key_sha256'=>$key,'artifact_sha256'=>$a['artifact_sha256']);
}

/** Record provider-attempt evidence without performing provider I/O. */
function pay_pmt_001_record_transmission_attempt($outbox_id,$status,$result_evidence_sha256,$provider_reference_sha256=null,$uncertain=false,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_TRANSMIT_PERMISSION,$error))return false;
 $allowed=array('sent','acknowledged','rejected','timeout','uncertain');
 $status=strtolower((string)$status);
 if(!in_array($status,$allowed,true)||!is_sha256_hex($result_evidence_sha256)||($provider_reference_sha256!==null&&!is_sha256_hex($provider_reference_sha256)))return pay_pmt_001_runtime_fail($error,
   'transmission_evidence_invalid');
 $ob=pay_pmt_001_db_one('SELECT o.*,a.provider_id artifact_provider,a.provider_config_sha256 artifact_config FROM '.TB_PREF
   .'hrm_pay_pmt_001_outbox o JOIN '.TB_PREF.'hrm_pay_pmt_001_artifacts a ON a.payment_artifact_id=o.payment_artifact_id WHERE o.outbox_id='
   .(int)$outbox_id.' LIMIT 2');
 if(!$ob||$ob['provider_id']!==$ob['artifact_provider']||!hash_equals((string)$ob['provider_config_sha256'],(string)$ob['artifact_config']))return pay_pmt_001_runtime_fail($error,
   'provider_configuration_mismatch');
 $prior=pay_pmt_001_db_rows('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_transmission_attempts WHERE outbox_id='.(int)$outbox_id
   .' ORDER BY attempt_no DESC LIMIT 2');
 if($prior===false)return pay_pmt_001_runtime_fail($error,'attempt_lookup_failed');
 if(count($prior)){
   foreach($prior as $p)if(hash_equals((string)$p['result_evidence_sha256'],$result_evidence_sha256)&&$p['attempt_status']===$status)return $p;
   $last=$prior[0];
   if(in_array($last['attempt_status'],array('sent','acknowledged','uncertain'),true)||!empty($last['uncertain_result']))return pay_pmt_001_runtime_fail($error,
     'duplicate_or_uncertain_send_denied');
 }
 $n=count($prior)?(int)$prior[0]['attempt_no']+1:1;
 $at=pay_pmt_001_now();
 $flag=$uncertain||$status==='uncertain'?1:0;
 $attemptSha=pay_pmt_001_hash(array('idempotency_key_sha256'=>$ob['idempotency_key_sha256'],'attempt_no'=>$n,'attempt_status'=>$status,
   'provider_reference_sha256'=>$provider_reference_sha256,'result_evidence_sha256'=>$result_evidence_sha256,'uncertain_result'=>$flag));
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_transmission_attempts (outbox_id,attempt_no,attempt_status,provider_reference_sha256,result_evidence_sha256,uncertain_result,attempt_sha256,attempted_by,attempted_at,created_at) VALUES ('
   .(int)$outbox_id.','.$n.','.db_escape($status).','.pay_pmt_001_sql_nullable($provider_reference_sha256).','.db_escape($result_evidence_sha256)
   .','.$flag.','.db_escape($attemptSha).','.(int)current_user_id_or_zero().','.db_escape($at).','.db_escape($at).')';
 if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'attempt_insert_failed');
 return array('transmission_attempt_id'=>(int)db_insert_id(),'attempt_no'=>$n,'attempt_status'=>$status,'attempt_sha256'=>$attemptSha,
   'uncertain_result'=>$flag);
}

/** Append rejection/return/timeout evidence; original payment custody is never rewritten. */
function pay_pmt_001_record_failure($outbox_id,$failure_kind,$reason_code,$evidence_sha256,$affected_amount_minor,$affected_item_set_sha256,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_RECOVER_PERMISSION,$error))return false;
 $kind=strtolower((string)$failure_kind);
 $reason=pay_pmt_001_token($reason_code,64);
 $amount=pay_pmt_001_posint($affected_amount_minor);
 if(!in_array($kind,array('rejection','return','partial_return','timeout_uncertain'),true)||$reason===false||!is_sha256_hex($evidence_sha256)||$amount===false||!is_sha256_hex($affected_item_set_sha256))return pay_pmt_001_runtime_fail($error,
   'failure_input_invalid');
 $ob=pay_pmt_001_db_one('SELECT o.*,a.total_minor FROM '.TB_PREF.'hrm_pay_pmt_001_outbox o JOIN '.TB_PREF.'hrm_pay_pmt_001_artifacts a ON a.payment_artifact_id=o.payment_artifact_id WHERE o.outbox_id='
   .(int)$outbox_id.' LIMIT 2');
 if(!$ob||$amount>(int)$ob['total_minor'])return pay_pmt_001_runtime_fail($error,'failure_scope_invalid');
 $basis=array('outbox_id'=>(int)$outbox_id,'artifact_sha256'=>$ob['artifact_sha256'],'failure_kind'=>$kind,'reason_code'=>$reason,
   'evidence_sha256'=>$evidence_sha256,'affected_amount_minor'=>$amount,'affected_item_set_sha256'=>$affected_item_set_sha256);
 $sha=pay_pmt_001_failure_sha256($basis);
 $existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_failures WHERE failure_sha256='.db_escape($sha).' LIMIT 2');
 if($existing)return $existing;
 $at=pay_pmt_001_now();
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_failures (outbox_id,artifact_sha256,failure_kind,reason_code,evidence_sha256,affected_amount_minor,affected_item_set_sha256,failure_sha256,recorded_by,recorded_at,created_at) VALUES ('
   .implode(',',array_map('db_escape',array($outbox_id,$ob['artifact_sha256'],$kind,$reason,$evidence_sha256,$amount,$affected_item_set_sha256,
   $sha,current_user_id_or_zero(),$at,$at))).')';
 if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'failure_insert_failed');
 return array('payment_failure_id'=>(int)db_insert_id(),'failure_sha256'=>$sha,'failure_kind'=>$kind);
}

/** Link a new semantic payment effect to a failed predecessor using maker/checker recovery custody. */
/*
function pay_pmt_001_record_reissue($payment_failure_id,$predecessor_payment_item_id,$successor_payment_intent_id,$reason_code,$assurance_event_sha256,&$error=null){
 $error=null;if(!pay_pmt_001_require_access(PAY_PMT_001_RECOVER_PERMISSION,$error)||!pay_pmt_001_require_access(PAY_PMT_001_REVIEW_PERMISSION,$error))return false;$actor=current_user_id_or_zero();$reason=pay_pmt_001_token($reason_code,64);if($actor<=0||$reason===false||!is_sha256_hex($assurance_event_sha256))return pay_pmt_001_runtime_fail($error,'reissue_input_invalid');$row=pay_pmt_001_db_one('SELECT f.failure_sha256,p.payment_item_id,p.item_sha256,p.source_result_sha256 old_result,i.payment_intent_id,i.intent_sha256,i.prepared_by FROM '.TB_PREF.'hrm_pay_pmt_001_failures f JOIN '.TB_PREF.'hrm_pay_pmt_001_payment_items p ON p.payment_item_id='.(int)$predecessor_payment_item_id.' JOIN '.TB_PREF.'hrm_pay_pmt_001_payment_intents i ON i.payment_intent_id='.(int)$successor_payment_intent_id.' WHERE f.payment_failure_id='.(int)$payment_failure_id.' LIMIT 2');if(!$row)return pay_pmt_001_runtime_fail($error,'reissue_lineage_missing');if((int)$row['prepared_by']===$actor)return pay_pmt_001_runtime_fail($error,'reissue_maker_checker_required');$newItems=pay_pmt_001_db_rows('SELECT source_result_sha256 FROM '.TB_PREF.'hrm_pay_pmt_001_payment_items WHERE payment_intent_id='.(int)$successor_payment_intent_id);if($newItems===false||!count($newItems))return pay_pmt_001_runtime_fail($error,'reissue_successor_empty');foreach($newItems as $n)if(hash_equals((string)$n['source_result_sha256'],(string)$row['old_result']))return pay_pmt_001_runtime_fail($error,'reissue_requires_new_semantic_result');$basis=array('failure_sha256'=>$row['failure_sha256'],'predecessor_payment_item_sha256'=>$row['item_sha256'],'successor_payment_intent_sha256'=>$row['intent_sha256'],'maker_id'=>(int)$row['prepared_by'],'checker_id'=>$actor,'reason_code'=>$reason);$sha=pay_pmt_001_reissue_sha256($basis);$existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_reissues WHERE payment_failure_id='.(int)$payment_failure_id.' AND predecessor_payment_item_id='.(int)$predecessor_payment_item_id.' LIMIT 2');if($existing){if(hash_equals((string)$existing['reissue_sha256'],$sha))return $existing;return pay_pmt_001_runtime_fail($error,'reissue_duplicate_effect_denied');}$sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_reissues (payment_failure_id,failure_sha256,predecessor_payment_item_id,predecessor_payment_item_sha256,successor_payment_intent_id,successor_payment_intent_sha256,maker_id,checker_id,assurance_event_sha256,reason_code,reissue_sha256,created_at) VALUES ('.implode(',',array_map('db_escape',array($payment_failure_id,$row['failure_sha256'],$predecessor_payment_item_id,$row['item_sha256'],$successor_payment_intent_id,$row['intent_sha256'],$row['prepared_by'],$actor,$assurance_event_sha256,$reason,$sha,pay_pmt_001_now()))).')';if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'reissue_insert_failed');return array('payment_reissue_id'=>(int)db_insert_id(),'reissue_sha256'=>$sha,'predecessor_payment_item_id'=>(int)$predecessor_payment_item_id,'successor_payment_intent_id'=>(int)$successor_payment_intent_id);
}

*/
/** Link a new semantic payment effect to a failed predecessor using maker/checker recovery custody. */
function pay_pmt_001_record_reissue($payment_failure_id,$predecessor_payment_item_id,$successor_payment_intent_id,$reason_code,$assurance_event_sha256,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_RECOVER_PERMISSION,$error)||!pay_pmt_001_require_access(PAY_PMT_001_REVIEW_PERMISSION,
   $error))return false;
 $actor=current_user_id_or_zero();
 $reason=pay_pmt_001_token($reason_code,64);
 if($actor<=0||$reason===false||!is_sha256_hex($assurance_event_sha256))return pay_pmt_001_runtime_fail($error,'reissue_input_invalid');
 $row=pay_pmt_001_db_one('SELECT f.failure_sha256,f.artifact_sha256,b.company_id,b.legal_entity_id,b.payroll_group_id,b.payroll_period_id,b.currency_code,p.payment_item_id,p.item_sha256,p.source_result_sha256 old_result,i.payment_intent_id,i.intent_sha256,i.prepared_by FROM '
   .TB_PREF.'hrm_pay_pmt_001_failures f JOIN '.TB_PREF.'hrm_pay_pmt_001_outbox o ON o.outbox_id=f.outbox_id JOIN '.TB_PREF
   .'hrm_pay_pmt_001_artifacts a ON a.payment_artifact_id=o.payment_artifact_id AND a.artifact_sha256=f.artifact_sha256 JOIN '
   .TB_PREF.'hrm_pay_pmt_001_batch_releases br ON br.batch_release_id=a.batch_release_id AND br.decision=\'approved\' JOIN '
   .TB_PREF.'hrm_pay_pmt_001_batches b ON b.payment_batch_id=br.payment_batch_id JOIN '.TB_PREF.'hrm_pay_pmt_001_batch_items bi ON bi.payment_batch_id=b.payment_batch_id JOIN '
   .TB_PREF.'hrm_pay_pmt_001_payment_items p ON p.payment_item_id=bi.payment_item_id JOIN '.TB_PREF.'hrm_pay_pmt_001_payment_intents i ON i.payment_intent_id='
   .(int)$successor_payment_intent_id.' WHERE f.payment_failure_id='.(int)$payment_failure_id.' AND p.payment_item_id='.(int)$predecessor_payment_item_id
   .' AND i.company_id=b.company_id AND i.legal_entity_id=b.legal_entity_id AND i.payroll_group_id=b.payroll_group_id AND i.payroll_period_id=b.payroll_period_id AND i.currency_code=b.currency_code LIMIT 2');
 if(!$row)return pay_pmt_001_runtime_fail($error,'reissue_lineage_missing');
 if(!pay_pmt_001_assert_company((int)$row['company_id'],$error))return pay_pmt_001_runtime_fail($error,$error?:'cross_company_payment');
 if((int)$row['prepared_by']===$actor)return pay_pmt_001_runtime_fail($error,'reissue_maker_checker_required');
 $newItems=pay_pmt_001_db_rows('SELECT source_result_sha256 FROM '.TB_PREF.'hrm_pay_pmt_001_payment_items WHERE payment_intent_id='
   .(int)$successor_payment_intent_id);
 if($newItems===false||!count($newItems))return pay_pmt_001_runtime_fail($error,'reissue_successor_empty');
 foreach($newItems as $n)if(hash_equals((string)$n['source_result_sha256'],(string)$row['old_result']))return pay_pmt_001_runtime_fail($error,
   'reissue_requires_new_semantic_result');
 $basis=array('failure_sha256'=>$row['failure_sha256'],'predecessor_payment_item_sha256'=>$row['item_sha256'],'successor_payment_intent_sha256'=>$row['intent_sha256'],
   'maker_id'=>(int)$row['prepared_by'],'checker_id'=>$actor,'reason_code'=>$reason);
 $sha=pay_pmt_001_reissue_sha256($basis);
 $existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_reissues WHERE payment_failure_id='.(int)$payment_failure_id
   .' AND predecessor_payment_item_id='.(int)$predecessor_payment_item_id.' LIMIT 2');
 if($existing){
   if(hash_equals((string)$existing['reissue_sha256'],$sha))return $existing;
   return pay_pmt_001_runtime_fail($error,'reissue_duplicate_effect_denied');
 }
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_reissues (payment_failure_id,failure_sha256,predecessor_payment_item_id,predecessor_payment_item_sha256,successor_payment_intent_id,successor_payment_intent_sha256,maker_id,checker_id,assurance_event_sha256,reason_code,reissue_sha256,created_at) VALUES ('
   .implode(',',array_map('db_escape',array($payment_failure_id,$row['failure_sha256'],$predecessor_payment_item_id,$row['item_sha256'],
   $successor_payment_intent_id,$row['intent_sha256'],$row['prepared_by'],$actor,$assurance_event_sha256,$reason,$sha,pay_pmt_001_now())))
   .')';
 if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'reissue_insert_failed');
 return array('payment_reissue_id'=>(int)db_insert_id(),'reissue_sha256'=>$sha,'predecessor_payment_item_id'=>(int)$predecessor_payment_item_id,
   'successor_payment_intent_id'=>(int)$successor_payment_intent_id);
}

/** Append bank/provider settlement evidence. */
function pay_pmt_001_record_settlement($outbox_id,$provider_reference_sha256,$currency_code,$settled_minor,$settlement_status,$evidence_sha256,$settled_at,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_RECOVER_PERMISSION,$error))return false;
 $currency=pay_pmt_001_currency($currency_code);
 $amount=pay_pmt_001_uint($settled_minor);
 $status=strtolower((string)$settlement_status);
 if(!is_sha256_hex($provider_reference_sha256)||$currency===false||$amount===false||!in_array($status,array('settled','partial',
   'rejected','returned'),true)||!is_sha256_hex($evidence_sha256)||pay_pmt_001_time($settled_at)===false)return pay_pmt_001_runtime_fail($error,
   'settlement_input_invalid');
 $ob=pay_pmt_001_db_one('SELECT o.*,a.total_minor,b.currency_code FROM '.TB_PREF.'hrm_pay_pmt_001_outbox o JOIN '.TB_PREF
   .'hrm_pay_pmt_001_artifacts a ON a.payment_artifact_id=o.payment_artifact_id JOIN '.TB_PREF.'hrm_pay_pmt_001_batch_releases br ON br.batch_release_id=a.batch_release_id JOIN '
   .TB_PREF.'hrm_pay_pmt_001_batches b ON b.payment_batch_id=br.payment_batch_id WHERE o.outbox_id='.(int)$outbox_id.' LIMIT 2');
 if(!$ob||$currency!==$ob['currency_code']||$amount>(int)$ob['total_minor'])return pay_pmt_001_runtime_fail($error,'settlement_scope_mismatch');
 $sha=pay_pmt_001_hash(array('outbox_id'=>(int)$outbox_id,'provider_reference_sha256'=>$provider_reference_sha256,'currency_code'=>$currency,
   'settled_minor'=>$amount,'settlement_status'=>$status,'evidence_sha256'=>$evidence_sha256,'settled_at'=>$settled_at));
 $existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_settlements WHERE settlement_sha256='.db_escape($sha)
   .' LIMIT 2');
 if($existing)return $existing;
 $at=pay_pmt_001_now();
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_settlements (outbox_id,provider_reference_sha256,currency_code,settled_minor,settlement_status,evidence_sha256,settlement_sha256,recorded_by,settled_at,created_at) VALUES ('
   .implode(',',array_map('db_escape',array($outbox_id,$provider_reference_sha256,$currency,$amount,$status,$evidence_sha256,
   $sha,current_user_id_or_zero(),$settled_at,$at))).')';
 if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'settlement_insert_failed');
 return array('payment_settlement_id'=>(int)db_insert_id(),'settlement_sha256'=>$sha,'settlement_status'=>$status);
}

/** Independently reconcile approved result -> intent -> batch -> artifact -> transmission -> settlement -> PAY-GL hash. */
function pay_pmt_001_reconcile_payment($outbox_id,$payment_settlement_id=null,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_REVIEW_PERMISSION,$error))return false;
 $actor=current_user_id_or_zero();
 $sql='SELECT o.outbox_id,o.payment_artifact_id,o.artifact_sha256,a.batch_release_id,a.total_minor artifact_minor,br.payment_batch_id,b.batch_sha256,b.total_minor batch_minor,b.currency_code,b.prepared_by,bi.payment_item_id,it.source_result_sha256,it.payment_intent_id,pi.intent_sha256,pi.total_minor intent_minor,pi.payroll_period_id,pi.result_set_sha256,pi.approval_sha256,pi.pay_gl_journal_sha256,pi.prepared_by intent_prepared_by FROM '
   .TB_PREF.'hrm_pay_pmt_001_outbox o JOIN '.TB_PREF.'hrm_pay_pmt_001_artifacts a ON a.payment_artifact_id=o.payment_artifact_id JOIN '
   .TB_PREF.'hrm_pay_pmt_001_batch_releases br ON br.batch_release_id=a.batch_release_id JOIN '.TB_PREF.'hrm_pay_pmt_001_batches b ON b.payment_batch_id=br.payment_batch_id JOIN '
   .TB_PREF.'hrm_pay_pmt_001_batch_items bi ON bi.payment_batch_id=b.payment_batch_id JOIN '.TB_PREF.'hrm_pay_pmt_001_payment_items it ON it.payment_item_id=bi.payment_item_id JOIN '
   .TB_PREF.'hrm_pay_pmt_001_payment_intents pi ON pi.payment_intent_id=it.payment_intent_id WHERE o.outbox_id='.(int)$outbox_id
   .' ORDER BY pi.payment_intent_id,bi.batch_item_no';
 $rows=pay_pmt_001_db_rows($sql);
 if($rows===false||!count($rows)||$actor<=0)return pay_pmt_001_runtime_fail($error,'reconciliation_scope_missing');
 $intentIds=array_values(array_unique(array_map(function($x){return (int)$x['payment_intent_id'];},$rows)));
 if(count($intentIds)!==1)return pay_pmt_001_runtime_fail($error,'reconciliation_requires_single_intent_batch');
 $r=$rows[0];
 if($actor===(int)$r['prepared_by']||$actor===(int)$r['intent_prepared_by'])return pay_pmt_001_runtime_fail($error,'independent_reviewer_required');

 /* Re-resolve the current approved immutable payroll result set rather than trusting PAY-PMT totals. */
 $core=pay_pmt_001_current_approval((int)$r['payroll_period_id'],false,$ce);
 if($core===false)return pay_pmt_001_runtime_fail($error,$ce?:'current_approved_result_missing');
 if(!hash_equals((string)$core['results']['set']['result_set_sha256'],(string)$r['result_set_sha256'])||!hash_equals((string)$core['approval']['approval_sha256'],(string)$r['approval_sha256']))return pay_pmt_001_runtime_fail($error,'reconciliation_payroll_custody_stale');
 $currentSource=array();$approved=0;
 foreach($core['results']['rows'] as $result){
  $currency=pay_pmt_001_currency($result['currency']);
  if($currency===false)return pay_pmt_001_runtime_fail($error,'reconciliation_currency_invalid');
  if($currency!==(string)$r['currency_code'])continue;
  $minor=pay_pmt_001_decimal_to_minor($result['net_amount'],$me);
  if($minor===false)return pay_pmt_001_runtime_fail($error,$me?:'reconciliation_approved_amount_invalid');
  $approved+=$minor;$currentSource[]=(string)$result['result_sha256'];
 }
 sort($currentSource,SORT_STRING);
 $custodySource=array_values(array_unique(array_map(function($x){return (string)$x['source_result_sha256'];},$rows)));
 sort($custodySource,SORT_STRING);
 if(empty($currentSource)||$currentSource!==$custodySource)return pay_pmt_001_runtime_fail($error,'reconciliation_result_membership_mismatch');
 $journal=pay_pmt_001_current_gl_journal($core,(string)$r['currency_code'],$ge);
 if($journal===false)return pay_pmt_001_runtime_fail($error,$ge?:'reconciliation_pay_gl_binding_missing');
 if(!hash_equals((string)$journal['journal_sha256'],(string)$r['pay_gl_journal_sha256']))return pay_pmt_001_runtime_fail($error,'reconciliation_pay_gl_binding_stale');

 $attempts=pay_pmt_001_db_rows('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_transmission_attempts WHERE outbox_id='.(int)$outbox_id.' ORDER BY attempt_no DESC LIMIT 1');
 if($attempts===false||count($attempts)!==1)return pay_pmt_001_runtime_fail($error,'transmission_evidence_missing');
 $attempt=$attempts[0];
 $settlement=null;$settled=0;$settleEvidence=null;
 if($payment_settlement_id!==null){
  $settlement=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_settlements WHERE payment_settlement_id='.(int)$payment_settlement_id.' AND outbox_id='.(int)$outbox_id.' LIMIT 2');
  if(!$settlement)return pay_pmt_001_runtime_fail($error,'settlement_evidence_missing');
  if((string)$settlement['currency_code']!==(string)$r['currency_code'])return pay_pmt_001_runtime_fail($error,'settlement_currency_mismatch');
  $settled=(int)$settlement['settled_minor'];$settleEvidence=$settlement['evidence_sha256'];
 }
 $status=($payment_settlement_id!==null&&$attempt['attempt_status']==='acknowledged'&&$approved===(int)$r['intent_minor']&&$approved===(int)$r['batch_minor']&&$approved===(int)$r['artifact_minor']&&$approved===$settled)?'reconciled':'discrepancy';
 $disc=$status==='reconciled'?null:'amount_or_evidence_mismatch';
 $basis=array('payment_intent_sha256'=>$r['intent_sha256'],'batch_sha256'=>$r['batch_sha256'],'artifact_sha256'=>$r['artifact_sha256'],
   'transmission_evidence_sha256'=>$attempt['result_evidence_sha256'],'settlement_evidence_sha256'=>$settleEvidence,'pay_gl_journal_sha256'=>$journal['journal_sha256'],
   'currency_code'=>$r['currency_code'],'approved_minor'=>$approved,'intent_minor'=>(int)$r['intent_minor'],'batch_minor'=>(int)$r['batch_minor'],
   'artifact_minor'=>(int)$r['artifact_minor'],'settled_minor'=>$settled,'status'=>$status);
 $sha=pay_pmt_001_reconciliation_sha256($basis);
 $existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_reconciliations WHERE reconciliation_sha256='.db_escape($sha).' LIMIT 2');
 if($existing)return $existing;
 $at=pay_pmt_001_now();
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_reconciliations (payment_intent_id,payment_batch_id,payment_artifact_id,outbox_id,payment_settlement_id,payment_intent_sha256,batch_sha256,artifact_sha256,transmission_evidence_sha256,settlement_evidence_sha256,pay_gl_journal_sha256,currency_code,approved_minor,intent_minor,batch_minor,artifact_minor,settled_minor,status,discrepancy_code,reconciliation_sha256,reviewer_id,reviewed_at,created_at) VALUES ('
   .(int)$r['payment_intent_id'].','.(int)$r['payment_batch_id'].','.(int)$r['payment_artifact_id'].','.(int)$outbox_id.','
   .($payment_settlement_id===null?'NULL':(int)$payment_settlement_id).','.db_escape($basis['payment_intent_sha256']).','
   .db_escape($basis['batch_sha256']).','.db_escape($basis['artifact_sha256']).','.db_escape($basis['transmission_evidence_sha256'])
   .','.pay_pmt_001_sql_nullable($basis['settlement_evidence_sha256']).','.db_escape($basis['pay_gl_journal_sha256']).','
   .db_escape($basis['currency_code']).','.$basis['approved_minor'].','.$basis['intent_minor'].','.$basis['batch_minor'].','
   .$basis['artifact_minor'].','.$basis['settled_minor'].','.db_escape($status).','.pay_pmt_001_sql_nullable($disc).','.db_escape($sha)
   .','.$actor.','.db_escape($at).','.db_escape($at).')';
 if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'reconciliation_insert_failed');
 return array('payment_reconciliation_id'=>(int)db_insert_id(),'reconciliation_sha256'=>$sha,'status'=>$status,'discrepancy_code'=>$disc);
}

/** Maker stage for final legacy payment cutover, persisted in existing PAY-AUD append-only custody. */
function pay_pmt_001_prepare_cutover($legal_entity_id,$payroll_group_id,$effective_from,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_RECOVER_PERMISSION,$error))return false;
 $actor=current_user_id_or_zero();
 $company=pay_pmt_001_current_company();
 $date=pay_pmt_001_date($effective_from);
 if($actor<=0||$company<0||(int)$legal_entity_id<=0||(int)$payroll_group_id<=0||$date===false)return pay_pmt_001_runtime_fail($error,
   'cutover_scope_invalid');
 $proposal=pay_pmt_001_hash(array('company_id'=>$company,'legal_entity_id'=>(int)$legal_entity_id,'payroll_group_id'=>(int)$payroll_group_id,
   'effective_from'=>$date,'maker_id'=>$actor));
 $event=append_domain_audit_event(array('company_id'=>$company,'legal_entity_id'=>(int)$legal_entity_id,'entity_type'=>'pay-pmt-001-cutover',
   'entity_key'=>$proposal,'action'=>'prepared','reason_code'=>'pay-pmt-001-cutover-prepared','restricted_diff'=>array('proposal_sha256'=>$proposal,
   'payroll_group_id'=>(int)$payroll_group_id,'effective_from'=>$date,'maker_id'=>$actor,'historical_payment_rows_rewritten'=>0)));
 if(!is_array($event)||empty($event['event_hash']))return pay_pmt_001_runtime_fail($error,'cutover_proposal_audit_failed');
 return array('proposal_sha256'=>$proposal,'maker_id'=>$actor,'maker_evidence_sha256'=>$event['event_hash']);
}

/** Checker approves cutover. No historical payment rows are rewritten. */
function pay_pmt_001_approve_cutover($legal_entity_id,$payroll_group_id,$effective_from,$proposal_sha256,$assurance_event_sha256,&$error=null){
 $error=null;
 if(!pay_pmt_001_require_access(PAY_PMT_001_RELEASE_PERMISSION,$error))return false;
 $actor=current_user_id_or_zero();
 $company=pay_pmt_001_current_company();
 $date=pay_pmt_001_date($effective_from);
 if($actor<=0||$date===false||!is_sha256_hex($proposal_sha256)||!is_sha256_hex($assurance_event_sha256))return pay_pmt_001_runtime_fail($error,
   'cutover_approval_input_invalid');
 $rows=pay_pmt_001_db_rows('SELECT actor_user_id,restricted_diff,event_hash FROM '.TB_PREF.'domain_audit_events WHERE company_id='
   .$company.' AND legal_entity_id='.(int)$legal_entity_id." AND entity_type='pay-pmt-001-cutover' AND action='prepared' AND reason_code='pay-pmt-001-cutover-prepared' ORDER BY event_id DESC LIMIT 10");
 if($rows===false)return pay_pmt_001_runtime_fail($error,'cutover_proposal_lookup_failed');
 $maker=0;
 foreach($rows as $r){
   $d=json_decode((string)$r['restricted_diff'],true);
   if(is_array($d)&&isset($d['proposal_sha256'])&&hash_equals((string)$d['proposal_sha256'],$proposal_sha256)){
     $maker=(int)$r['actor_user_id'];
     break;
   }
 }
 if($maker<=0||$maker===$actor)return pay_pmt_001_runtime_fail($error,'cutover_maker_checker_required');
 $basis=array('company_id'=>$company,'legal_entity_id'=>(int)$legal_entity_id,'payroll_group_id'=>(int)$payroll_group_id,
   'effective_from'=>$date,'proposal_sha256'=>$proposal_sha256,'maker_id'=>$maker,'checker_id'=>$actor,'assurance_event_sha256'=>$assurance_event_sha256);
 $sha=pay_pmt_001_cutover_sha256($basis);
 $existing=pay_pmt_001_db_one('SELECT * FROM '.TB_PREF.'hrm_pay_pmt_001_cutovers WHERE cutover_sha256='.db_escape($sha).' LIMIT 2');
 if($existing)return $existing;
 $sql='INSERT INTO '.TB_PREF.'hrm_pay_pmt_001_cutovers (company_id,legal_entity_id,payroll_group_id,effective_from,proposal_sha256,maker_id,checker_id,assurance_event_sha256,cutover_sha256,created_at) VALUES ('
   .implode(',',array_map('db_escape',array($company,$legal_entity_id,$payroll_group_id,$date,$proposal_sha256,$maker,$actor,
   $assurance_event_sha256,$sha,pay_pmt_001_now()))).')';
 if(!db_query($sql))return pay_pmt_001_runtime_fail($error,'cutover_insert_failed');
 return array('payment_cutover_id'=>(int)db_insert_id(),'cutover_sha256'=>$sha,'maker_id'=>$maker,'checker_id'=>$actor);
}

/** Shared compatibility guard used by the historical direct-bank payment path. */
function pay_pmt_001_legacy_payment_allowed($period_id,&$error=null){
 $error=null;
 $scope=hrm_pay_core_010_period_scope((int)$period_id,false,$error);
 if($scope===false)return false;
 if(!function_exists('hrm_migration_table_exists')||!hrm_migration_table_exists('hrm_pay_pmt_001_cutovers'))return true;
 $company=pay_pmt_001_current_company();
 $sql='SELECT payment_cutover_id,effective_from FROM '.TB_PREF.'hrm_pay_pmt_001_cutovers WHERE company_id='.$company.' AND legal_entity_id='
   .(int)$scope['legal_entity_id'].' AND payroll_group_id='.(int)$scope['payroll_group_id'].' AND effective_from<='.db_escape($scope['to_date'])
   .' ORDER BY effective_from DESC,payment_cutover_id DESC LIMIT 1';
 $q=db_query($sql);
 if(!$q)return pay_pmt_001_runtime_fail($error,'pay_pmt_cutover_lookup_failed');
 if(db_num_rows($q)>0)return pay_pmt_001_runtime_fail($error,'pay_pmt_active_denies_legacy_payment_writer');
 return true;
}
?>
