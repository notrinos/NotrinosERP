<?php
/**
 * PAY-CORE-010 governed approval, legacy projection, parity and cutover service.
 *
 * The legacy payslip tables remain a compatibility read model.  This service
 * never calculates payroll, posts GL, executes payment, reads bank secrets, or
 * files statutory returns.
 */
require_once(__DIR__.'/../../../includes/db/query_rows.inc');
require_once(__DIR__.'/../../../includes/value_helpers.inc');
require_once(__DIR__.'/../../../src/Payroll/PayrollPro.php');
include_once(dirname(dirname(__FILE__)).'/payroll/payroll_result_approval_contract.inc');
include_once(dirname(__FILE__).'/payroll_result_approval_schema_db.inc');
include_once(dirname(__FILE__).'/payroll_db.inc');
include_once(dirname(__FILE__).'/payroll_element_governance_db.inc');

function hrm_pay_core_010_one($sql,$message='PAY-CORE-010 row lookup failed'){$q=db_query($sql,$message);if(!$q||db_num_rows($q)!==1)return false;return db_fetch_assoc($q);}
function hrm_pay_core_010_table_ready(){return function_exists('hrm_migration_table_exists')&&hrm_migration_table_exists('hrm_pay_core_010_cutover_transitions');}

/** Resolve one legacy payroll period through the accepted PAY-CORE-002 mapping chain. */
function hrm_pay_core_010_period_scope($period_id,$for_update=false,&$error=null)
{
    $error=null;$period_id=(int)$period_id;if($period_id<=0){$error='period_scope_invalid';return false;}
    $sql='SELECT p.period_id,p.period_name,p.from_date,p.to_date,p.status,p.created_by,'
        .'r.calendar_period_id,mp.group_version_id,mp.legal_entity_id,gv.payroll_group_id,cp.period_sha256,mp.mapping_plan_sha256,r.conversion_sha256 '
        .'FROM '.TB_PREF.'payroll_periods p '
        .'INNER JOIN '.TB_PREF.'hrm_payroll_legacy_period_conversion_receipts r ON r.legacy_period_id=p.period_id '
        .'INNER JOIN '.TB_PREF.'hrm_payroll_legacy_period_mapping_plans mp ON mp.mapping_plan_id=r.mapping_plan_id AND mp.legacy_period_id=r.legacy_period_id '
        .'INNER JOIN '.TB_PREF.'hrm_payroll_calendar_periods cp ON cp.calendar_period_id=r.calendar_period_id AND cp.calendar_version_id=mp.calendar_version_id '
        .'INNER JOIN '.TB_PREF.'hrm_payroll_group_versions gv ON gv.group_version_id=mp.group_version_id AND gv.calendar_version_id=mp.calendar_version_id '
        .'INNER JOIN '.TB_PREF.'hrm_payroll_groups g ON g.payroll_group_id=gv.payroll_group_id AND g.legal_entity_id=mp.legal_entity_id '
        .'WHERE p.period_id='.$period_id.' AND EXISTS (SELECT 1 FROM '.TB_PREF.'hrm_payroll_legacy_period_reconciliations rr '
        .'WHERE rr.conversion_receipt_id=r.conversion_receipt_id AND rr.status_token=\'reconciled\' '
        .'AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'hrm_payroll_legacy_period_reconciliations newer WHERE newer.conversion_receipt_id=rr.conversion_receipt_id AND newer.reconciliation_id>rr.reconciliation_id)) '
        .'LIMIT 2'.($for_update?' FOR UPDATE':'');
    $q=db_query($sql,'could not resolve PAY-CORE-010 payroll-period scope');if(!$q){$error='period_scope_lookup_failed';return false;}if(db_num_rows($q)!==1){$error='period_scope_ambiguous_or_missing';return false;}$r=db_fetch_assoc($q);
    foreach(array('calendar_period_id','group_version_id','legal_entity_id','payroll_group_id') as $k)if((int)$r[$k]<=0){$error='period_scope_incomplete';return false;}
    return $r;
}

/** Read the latest append-only cutover state. Absence is the explicit legacy state. */
function hrm_pay_core_010_state_for_scope(array $scope,$for_update=false,&$error=null)
{
    $error=null;$s=hrm_pay_core_010_scope($scope,$se);if($s===false){$error=$se;return false;}
    if(!hrm_pay_core_010_table_ready())return array('state'=>'legacy','sequence_no'=>0,'transition_id'=>null,'transition_sha256'=>null,'actor_id'=>null,'parity_id'=>null)+$s;
    $q=db_query('SELECT transition_id,sequence_no,from_state,to_state,parity_id,transition_sha256,actor_id FROM '.TB_PREF.'hrm_pay_core_010_cutover_transitions WHERE payroll_group_id='.$s['payroll_group_id'].' AND legal_entity_id='.$s['legal_entity_id'].' ORDER BY sequence_no DESC,transition_id DESC LIMIT 2'.($for_update?' FOR UPDATE':''),'could not read PAY-CORE-010 cutover state');
    if(!$q){
      $error='cutover_state_lookup_failed';
      return false;
    }
    if(db_num_rows($q)===0)return array('state'=>'legacy','sequence_no'=>0,'transition_id'=>null,'transition_sha256'=>null,
      'actor_id'=>null,'parity_id'=>null)+$s;
    if(db_num_rows($q)>1){
      $a=db_fetch_assoc($q);
      $b=db_fetch_assoc($q);
      if((int)$a['sequence_no']===(int)$b['sequence_no']){
        $error='cutover_state_ambiguous';
        return false;
      }
      $r=$a;
    }else $r=db_fetch_assoc($q);
    if(!in_array($r['to_state'],hrm_pay_core_010_states(),true)||!is_sha256_hex($r['transition_sha256'])){$error='cutover_state_invalid';return false;}
    return array('state'=>$r['to_state'],'sequence_no'=>(int)$r['sequence_no'],'transition_id'=>(int)$r['transition_id'],'transition_sha256'=>$r['transition_sha256'],'actor_id'=>(int)$r['actor_id'],'parity_id'=>$r['parity_id']===null?null:(int)$r['parity_id'])+$s;
}
/** Resolve the result writer while preserving existing and retained company cutover controls. */
function hrm_pay_core_010_state_for_period($period_id, $for_update=false, &$error=null)
{
    $error = null;
    $legacy = array('state' => 'legacy', 'sequence_no' => 0, 'transition_sha256' => null);
    $periodQuery = 'SELECT period_id FROM '.TB_PREF.'payroll_periods WHERE period_id='.(int)$period_id;
    $lock = $for_update ? ' FOR UPDATE' : '';
    if (!hrm_pay_core_010_table_ready()) {
        if (\Notrinos\Payroll\PayrollPro::coreWithoutResultGovernance()
            && hrm_pay_core_010_one($periodQuery.$lock)) return $legacy;
        $error = 'result_governance_schema_unavailable';
        return false;
    }
    $period = hrm_pay_core_010_period_scope($period_id, $for_update, $error);
    if ($period === false) {
        if ($error !== 'period_scope_ambiguous_or_missing') return false;
        // A run opened in Core keeps its original writer after package installation.
        // A conversion receipt or an existing cutover always requires full scope verification.
        $sql = $periodQuery." AND EXISTS (SELECT 1 FROM ".TB_PREF."hrm_pay_core_009_runs"
            ." WHERE payroll_period_id=".(int)$period_id." AND country_pack_check='core')"
            ." AND NOT EXISTS (SELECT 1 FROM ".TB_PREF."hrm_payroll_legacy_period_conversion_receipts"
            ." WHERE legacy_period_id=".(int)$period_id.")"
            ." AND NOT EXISTS (SELECT 1 FROM ".TB_PREF."hrm_pay_core_010_cutover_transitions)";
        if (!hrm_pay_core_010_one($sql.$lock)) return false;
        $error = null;
        return $legacy;
    }
    return hrm_pay_core_010_state_for_scope(array('payroll_group_id' => $period['payroll_group_id'],
        'legal_entity_id' => $period['legal_entity_id']), $for_update, $error);
}
function hrm_pay_core_010_legacy_writer_allowed($period_id,&$error=null){$error=null;$s=hrm_pay_core_010_state_for_period($period_id,false,$error);if($s===false)return false;if($s['state']==='active_new'){$error='pay_core_010_active_new_denies_legacy_writer';return false;}return true;}

/** Return exact current, integrity-verified, unsuperseded PAY-CORE results for one governed period/group. */
function hrm_pay_core_010_result_set_for_period($period_id,$for_update=false,&$error=null)
{
    $error=null;$scope=hrm_pay_core_010_period_scope($period_id,$for_update,$error);if($scope===false)return false;
    $sql='SELECT r.result_id,r.result_sha256,r.gross_amount,r.deduction_amount,r.net_amount,r.currency,r.snapshot_id,s.snapshot_sha256,s.snapshot_payload_json,s.payroll_relationship_id,s.assignment_id,s.calendar_period_id,s.legal_entity_id '
        .'FROM '.TB_PREF.'hrm_pay_core_004_results r INNER JOIN '.TB_PREF.'hrm_pay_core_004_snapshots s ON s.snapshot_id=r.snapshot_id '
        .'INNER JOIN '.TB_PREF.'hrm_pay_core_004_integrity_evidence i ON i.result_id=r.result_id AND i.result_sha256=r.result_sha256 AND i.snapshot_sha256=s.snapshot_sha256 '
        .'INNER JOIN '.TB_PREF.'hrm_payroll_group_enrollments ge ON ge.payroll_relationship_id=s.payroll_relationship_id AND ge.group_version_id='.(int)$scope['group_version_id'].' '
        .'WHERE s.calendar_period_id='.(int)$scope['calendar_period_id'].' AND s.legal_entity_id='.(int)$scope['legal_entity_id'].' AND i.verification_status=\'verified\' '
        .'AND i.integrity_evidence_id=(SELECT MAX(i2.integrity_evidence_id) FROM '.TB_PREF.'hrm_pay_core_004_integrity_evidence i2 WHERE i2.result_id=r.result_id) '
        .'AND ge.effective_from<='.db_escape($scope['from_date']).' AND (ge.effective_to IS NULL OR ge.effective_to>='.db_escape($scope['to_date']).') '
        .'AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'hrm_pay_core_004_correction_lineage cl WHERE cl.predecessor_result_id=r.result_id) '
        .'ORDER BY s.payroll_relationship_id,r.result_id'.($for_update?' FOR UPDATE':'');
    $q=db_query($sql,'could not read PAY-CORE-010 immutable result set');if(!$q){$error='result_set_lookup_failed';return false;}$rows=array();$relationships=array();while($r=db_fetch_assoc($q)){if(isset($relationships[(int)$r['payroll_relationship_id']])){$error='current_result_ambiguous';return false;}$relationships[(int)$r['payroll_relationship_id']]=true;$rows[]=$r;}
    $set=hrm_pay_core_010_result_set($rows,$error);if($set===false)return false;return array('scope'=>$scope,'rows'=>$rows,'set'=>$set);
}

/** Reverse exact normalized relationship/assignment scope to one legacy employee identity. */
function hrm_pay_core_010_employee_for_result(array $result_scope,array $period_scope,&$error=null)
{
    $error=null;$sql='SELECT m.employee_id,m.employee_number,a.legacy_department_id department_id,a.legacy_position_id position_id,a.legacy_grade_id grade_id FROM '.TB_PREF.'hrm_employee_worker_map m '
        .'INNER JOIN '.TB_PREF.'hrm_workers w ON w.worker_id=m.worker_id '
        .'INNER JOIN '.TB_PREF.'hrm_employments h ON h.worker_id=m.worker_id AND h.legacy_employee_number=m.employee_number '
        .'INNER JOIN '.TB_PREF.'hrm_assignments a ON a.employment_id=h.employment_id AND a.assignment_id='.(int)$result_scope['assignment_id'].' '
        .'INNER JOIN '.TB_PREF.'hrm_payroll_relationships pr ON pr.worker_id=m.worker_id AND pr.employment_id=h.employment_id AND pr.payroll_relationship_id='.(int)$result_scope['payroll_relationship_id'].' '
        .'INNER JOIN '.TB_PREF.'hrm_payroll_relationship_members rm ON rm.payroll_relationship_id=pr.payroll_relationship_id AND rm.assignment_id=a.assignment_id '
        .'WHERE m.retired_at IS NULL AND pr.legal_entity_id='.(int)$period_scope['legal_entity_id'].' '
        .'AND pr.effective_from<='.db_escape($period_scope['from_date']).' AND (pr.effective_to IS NULL OR pr.effective_to>='.db_escape($period_scope['to_date']).') '
        .'AND rm.effective_from<='.db_escape($period_scope['from_date']).' AND (rm.effective_to IS NULL OR rm.effective_to>='.db_escape($period_scope['to_date']).') LIMIT 2';
    $q=db_query($sql,'could not reverse PAY-CORE-010 employee scope');if(!$q||db_num_rows($q)!==1){$error=$q?'employee_scope_ambiguous_or_missing':'employee_scope_lookup_failed';return false;}return db_fetch_assoc($q);
}

/** Compatibility context must be content-addressed inside the sealed snapshot source/configuration identity set. */
function hrm_pay_core_010_validate_projection_context($snapshot_payload_json,array $context,array $employee,array $period,&$error=null)
{
    $error=null;$payload=json_decode((string)$snapshot_payload_json,true);if(!is_array($payload)||!isset($payload['identity_sets'])||!is_array($payload['identity_sets'])){$error='snapshot_payload_invalid';return false;}
    $required=array('context_version','employee_id','from_date','to_date','tran_date','working_days','worked_days','overtime_hours','leave_days','absent_days','leaves','deductable_leaves','loan_deduction');foreach($required as $k)if(!array_key_exists($k,$context)){$error='projection_context_missing_'.$k;return false;}
    if($context['context_version']!==HRM_PAY_CORE_010_PROJECTION_CONTRACT_VERSION||(string)$context['employee_id']!==(string)$employee['employee_id']||(string)$context['from_date']!==(string)$period['from_date']||(string)$context['to_date']!==(string)$period['to_date']){$error='projection_context_scope_mismatch';return false;}
    foreach(array('from_date','to_date','tran_date') as $k){$d=DateTimeImmutable::createFromFormat('!Y-m-d',(string)$context[$k]);if(!$d||$d->format('Y-m-d')!==(string)$context[$k]){$error='projection_context_date_invalid';return false;}}
    foreach(array('working_days','worked_days','overtime_hours','leave_days','absent_days','loan_deduction') as $k)if(hrm_pay_core_010_decimal($context[$k])===false){
      $error='projection_context_decimal_invalid';
      return false;
    }
    foreach(array('leaves','deductable_leaves') as $k)if(filter_var($context[$k],FILTER_VALIDATE_INT)===false||(int)$context[$k]<0){
      $error='projection_context_integer_invalid';
      return false;
    }
    $hash=hrm_pay_core_010_hash($context);$allowed=array();foreach(array('source_events','configuration') as $set)if(isset($payload['identity_sets'][$set])&&is_array($payload['identity_sets'][$set]))$allowed=array_merge($allowed,$payload['identity_sets'][$set]);if($hash===false||!in_array($hash,$allowed,true)){$error='projection_context_not_bound_to_snapshot';return false;}
    return array('context'=>$context,'context_sha256'=>$hash);
}

/** Resolve one accepted PAY-CORE-003 legacy pay-element mapping for a governed element version. */
function hrm_pay_core_010_legacy_element_for_version($element_version_id,&$error=null)
{
    $error=null;$element_version_id=(int)$element_version_id;if($element_version_id<=0){$error='element_version_invalid';return false;}
    $sql='SELECT c.conversion_receipt_id,c.source_row_id,c.source_sha256,c.target_set_json FROM '.TB_PREF.'hrm_pay_core_003_legacy_conversion_receipts c '
        .'WHERE c.source_kind=\'pay_element\' AND c.target_kind=\'element_version_bundle\' '
        .'AND CAST(JSON_UNQUOTE(JSON_EXTRACT(c.target_set_json,\'$.element_version_id\')) AS UNSIGNED)='.$element_version_id.' '
        .'AND EXISTS (SELECT 1 FROM '.TB_PREF.'hrm_pay_core_003_legacy_conversion_reconciliations rr WHERE rr.conversion_receipt_id=c.conversion_receipt_id AND rr.status_token=\'reconciled\' AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'hrm_pay_core_003_legacy_conversion_reconciliations newer WHERE newer.conversion_receipt_id=rr.conversion_receipt_id AND newer.reconciliation_id>rr.reconciliation_id)) '
        .'AND EXISTS (SELECT 1 FROM '.TB_PREF.'hrm_pay_core_003_compatibility_parity_evidence pe WHERE pe.conversion_receipt_id=c.conversion_receipt_id AND pe.status_token=\'match\') LIMIT 2';
    $q=db_query($sql,'could not resolve PAY-CORE-010 legacy element mapping');
    if(!$q||db_num_rows($q)!==1){
      $error=$q?'legacy_element_mapping_missing_or_ambiguous':'legacy_element_mapping_lookup_failed';
      return false;
    }
    $m=db_fetch_assoc($q);
    $legacy=hrm_pay_core_003_read_legacy_source('pay_element',(int)$m['source_row_id'],false);
    $sha=$legacy?hrm_pay_core_003_legacy_source_sha256('pay_element',$legacy):false;
    if($sha===false||!hash_equals((string)$m['source_sha256'],$sha)){
      $error='legacy_element_source_drift';
      return false;
    }
    $legacy['conversion_receipt_id']=(int)$m['conversion_receipt_id'];
    return $legacy;
}

/** Build a read-model candidate.  This function does not write legacy payroll. */
function hrm_pay_core_010_projection_candidate(array $result,array $period,array $context,&$error=null)
{
    global $path_to_root;$error=null;if(!class_exists('payslip_doc'))include_once($path_to_root.'/hrm/includes/hrm_class.inc');
    $employee=hrm_pay_core_010_employee_for_result($result,$period,$error);if($employee===false)return false;$bound=hrm_pay_core_010_validate_projection_context($result['snapshot_payload_json'],$context,$employee,$period,$error);if($bound===false)return false;
    $q=db_query('SELECT result_line_id,line_no,element_version_id,line_kind,currency,amount,quantity,rate,source_sha256,line_sha256 FROM '.TB_PREF.'hrm_pay_core_004_result_lines WHERE result_id='.(int)$result['result_id'].' ORDER BY line_no,result_line_id','could not read PAY-CORE-010 result lines');if(!$q){$error='result_line_read_failed';return false;}
    $doc=new payslip_doc();
    $doc->payroll_period_id=(int)$period['period_id'];
    $doc->employee_id=(string)$employee['employee_id'];
    $doc->employee=array('employee_id'=>$employee['employee_id'],'department_id'=>$employee['department_id'],'position_id'=>$employee['position_id'],
      'grade_id'=>$employee['grade_id']);
    $doc->from_date=function_exists('sql2date')?sql2date($period['from_date']):$period['from_date'];
    $doc->to_date=function_exists('sql2date')?sql2date($period['to_date']):$period['to_date'];
    $doc->tran_date=function_exists('sql2date')?sql2date($context['tran_date']):$context['tran_date'];
    $doc->comments='PAY-CORE-010 immutable result projection';
    $doc->gross_salary=(float)$result['gross_amount'];$doc->total_deductions=(float)$result['deduction_amount'];$doc->net_salary=(float)$result['net_amount'];$doc->total_earnings=0.0;$doc->basic_salary=0.0;$doc->employer_contributions=0.0;
    foreach(array('working_days','worked_days','overtime_hours','leave_days','absent_days','loan_deduction') as $k)$doc->$k=(float)$context[$k];$doc->leaves=(int)$context['leaves'];$doc->deductable_leaves=(int)$context['deductable_leaves'];
    $detail_payload=array();
    $compat_detail_payload=array();
    $mapped=array();
    while($line=db_fetch_assoc($q)){
      $legacy=hrm_pay_core_010_legacy_element_for_version((int)$line['element_version_id'],$me);
      if($legacy===false){
        $error=$me;
        return false;
      }
      $amount=(float)$line['amount'];
      $is_deduction=!empty($legacy['is_deduction'])||$line['line_kind']==='deduction';
      if($line['line_kind']==='employer_contribution')$doc->employer_contributions+=$amount;
      elseif($line['line_kind']==='earning')$doc->total_earnings+=$amount;
      if((int)$legacy['element_category']===0)$doc->basic_salary+=$amount;
        $doc->add_line((int)$legacy['element_id'],(string)$legacy['element_name'],(int)$legacy['element_category'],$is_deduction?1:0,(int)$legacy['amount_type'],$amount,(float)$line['rate'],$amount,$amount,(string)$legacy['account_code'],null,!empty($legacy['is_taxable']),isset($legacy['display_order'])?(int)$legacy['display_order']:(int)$line['line_no']);
        $compat=array('element_id'=>(int)$legacy['element_id'],'element_name'=>(string)$legacy['element_name'],'element_category'=>(int)$legacy['element_category'],
          'is_deduction'=>$is_deduction?1:0,'amount_type'=>(int)$legacy['amount_type'],'base_amount'=>number_format($amount,
          6,'.',''),'rate'=>number_format((float)$line['rate'],6,'.',''),'calculated_amount'=>number_format($amount,6,'.',
          ''),'final_amount'=>number_format($amount,6,'.',''),'account_code'=>(string)$legacy['account_code'],'is_taxable'=>!empty($legacy['is_taxable'])?1:0,
          'display_order'=>isset($legacy['display_order'])?(int)$legacy['display_order']:(int)$line['line_no']);
        $d=array('line_no'=>(int)$line['line_no'],'legacy_element_id'=>(int)$legacy['element_id'],'element_version_id'=>(int)$line['element_version_id'],
          'line_kind'=>$line['line_kind'],'amount'=>(string)$line['amount'],'quantity'=>(string)$line['quantity'],'rate'=>(string)$line['rate'],
          'line_sha256'=>$line['line_sha256'],'mapping_receipt_id'=>(int)$legacy['conversion_receipt_id'],'compatibility'=>$compat);
        $d['detail_sha256']=hrm_pay_core_010_hash($d);
        $detail_payload[]=$d;
        $compat_detail_payload[]=$compat;
        $mapped[]=(int)$legacy['element_id'];
        }
    if(empty($detail_payload)){$error='projection_detail_empty';return false;}$doc->total_cost=$doc->gross_salary+$doc->employer_contributions;
    $header=array('payroll_period_id'=>(int)$period['period_id'],'employee_id_sha256'=>hash('sha256',(string)$employee['employee_id']),
      'from_date'=>$period['from_date'],'to_date'=>$period['to_date'],'tran_date'=>$context['tran_date'],'department_id'=>$employee['department_id']===null?null:(int)$employee['department_id'],
      'position_id'=>$employee['position_id']===null?null:(int)$employee['position_id'],'grade_id'=>$employee['grade_id']===null?null:(int)$employee['grade_id'],
      'basic_salary'=>number_format($doc->basic_salary,6,'.',''),'total_earnings'=>number_format($doc->total_earnings,6,'.',
      ''),'gross_salary'=>number_format($doc->gross_salary,6,'.',''),'total_deductions'=>number_format($doc->total_deductions,
      6,'.',''),'net_salary'=>number_format($doc->net_salary,6,'.',''),'employer_contributions'=>number_format($doc->employer_contributions,
      6,'.',''),'total_cost'=>number_format($doc->total_cost,6,'.',''),'working_days'=>number_format((float)$context['working_days'],
      6,'.',''),'worked_days'=>number_format((float)$context['worked_days'],6,'.',''),'overtime_hours'=>number_format((float)$context['overtime_hours'],
      6,'.',''),'leave_days'=>number_format((float)$context['leave_days'],6,'.',''),'absent_days'=>number_format((float)$context['absent_days'],
      6,'.',''),'leaves'=>(int)$context['leaves'],'deductable_leaves'=>(int)$context['deductable_leaves'],'loan_deduction'=>number_format((float)$context['loan_deduction'],
      6,'.',''),'payable_amount'=>number_format($doc->net_salary,6,'.',''),'salary_amount'=>number_format($doc->gross_salary,
      6,'.',''),'source_result_sha256'=>$result['result_sha256'],'context_sha256'=>$bound['context_sha256']);
    $compat_header=$header;unset($compat_header['source_result_sha256'],$compat_header['context_sha256']);
    usort($compat_detail_payload,function($a,$b){$c=((int)$a['display_order'])<=>((int)$b['display_order']);return $c!==0?$c:(((int)$a['element_id'])<=>((int)$b['element_id']));});
    $detail_set=hrm_pay_core_010_hash($detail_payload);
    $header_sha=hrm_pay_core_010_hash($header);
    $compat_header_sha=hrm_pay_core_010_hash($compat_header);
    $compat_detail_sha=hrm_pay_core_010_hash($compat_detail_payload);
    if($detail_set===false||$header_sha===false||$compat_header_sha===false||$compat_detail_sha===false){
      $error='projection_hash_failed';
      return false;
    }
    $pd=hrm_pay_core_010_projection_descriptor(array('payroll_period_id'=>$period['period_id'],'calendar_period_id'=>$period['calendar_period_id'],
      'payroll_group_id'=>$period['payroll_group_id'],'group_version_id'=>$period['group_version_id'],'legal_entity_id'=>$period['legal_entity_id'],
      'payroll_relationship_id'=>$result['payroll_relationship_id'],'assignment_id'=>$result['assignment_id'],'employee_id_sha256'=>hash('sha256',
      (string)$employee['employee_id']),'result_id'=>$result['result_id'],'result_sha256'=>$result['result_sha256'],'header_sha256'=>$header_sha,
      'detail_set_sha256'=>$detail_set),$error);
    if($pd===false)return false;
    return array('document'=>$doc,'header'=>$header,'details'=>$detail_payload,'descriptor'=>$pd,'context_sha256'=>$bound['context_sha256'],'compat_header_sha256'=>$compat_header_sha,'compat_detail_set_sha256'=>$compat_detail_sha);
}

function hrm_pay_core_010_existing_projection_set($period_id,&$error=null)
{
    $error=null;
    $q=db_query('SELECT result_id,projection_sha256 FROM '.TB_PREF.'hrm_pay_core_010_projections WHERE payroll_period_id='
      .(int)$period_id.' ORDER BY result_id','could not read PAY-CORE-010 projection set');
    if(!$q){
      $error='projection_set_lookup_failed';
      return false;
    }
    $rows=array();
    while($r=db_fetch_assoc($q))$rows[]=$r;
    $set=hrm_pay_core_010_projection_set($rows,$error);
    if($set===false)return false;
    $set['rows']=$rows;
    return $set;
}

/** Active-new writer: one atomic projection of immutable PAY-CORE results into legacy read tables. */
function hrm_pay_core_010_project_period($period_id,array $contexts,$command_key,&$error=null)
{
    global $path_to_root;
    if(!function_exists('payroll_persist_legacy_payslip_result'))include_once($path_to_root.'/hrm/includes/payroll_engine.inc');
    $error=null;$actor=current_user_id_or_zero();$cmd=hrm_pay_core_010_token($command_key,128);if($actor<=0||!current_user_has_access('SA_HRM_EXECUTE_PAY_CORE_PROJECTION')||$cmd===false){$error='projection_access_or_command_invalid';return false;}$manage=!db_transaction_is_open();if($manage)begin_transaction();
    $scope=hrm_pay_core_010_period_scope($period_id,true,$error);$state=$scope!==false?hrm_pay_core_010_state_for_scope(array('payroll_group_id'=>$scope['payroll_group_id'],'legal_entity_id'=>$scope['legal_entity_id']),true,$error):false;if($state===false||$state['state']!=='active_new'){if($manage)cancel_transaction();$error=$error?:'projection_authority_not_active';return false;}
    $period=get_payroll_period_for_update((int)$period_id);if(!$period){if($manage)cancel_transaction();$error='payroll_period_missing';return false;}
    if((int)$period['status']===1){
      $existing=hrm_pay_core_010_existing_projection_set($period_id,$pe);
      $rs=hrm_pay_core_010_result_set_for_period($period_id,false,$re);
      $current_ids=array();
      if($rs!==false)foreach($rs['rows'] as $row)$current_ids[]=(int)$row['result_id'];
      $projection_ids=array();
      if($existing!==false&&isset($existing['rows']))foreach($existing['rows'] as $row)$projection_ids[]=(int)$row['result_id'];
      if($existing!==false&&$rs!==false&&$existing['projection_count']===$rs['set']['result_count']&&$projection_ids===$current_ids){
        if($manage)commit_transaction();
        return array('ok'=>true,'replayed'=>true,'payslip_count'=>$existing['projection_count'],'projection_set_sha256'=>$existing['projection_set_sha256'],
          'result_set_sha256'=>$rs['set']['result_set_sha256']);
      }
      if($manage)cancel_transaction();
      $error='projection_replay_state_mismatch';
      return false;
    }
    if((int)$period['status']!==0){if($manage)cancel_transaction();$error='projection_period_not_draft';return false;}
    $rs=hrm_pay_core_010_result_set_for_period($period_id,false,$error);if($rs===false){if($manage)cancel_transaction();return false;}$existing_q=db_query('SELECT payslip_id FROM '.TB_PREF.'payslips WHERE payroll_period_id='.(int)$period_id.' LIMIT 1 FOR UPDATE');if(!$existing_q||db_num_rows($existing_q)>0){if($manage)cancel_transaction();$error='legacy_result_already_exists';return false;}
    $projection_rows=array();
    foreach($rs['rows'] as $r){
      $rid=(int)$r['result_id'];
      if(!isset($contexts[$rid])||!is_array($contexts[$rid])){
        if($manage)cancel_transaction();
        $error='projection_context_missing_for_result';
        return false;
      }
      $candidate=hrm_pay_core_010_projection_candidate($r,$rs['scope'],$contexts[$rid],$ce);
      if($candidate===false){
        if($manage)cancel_transaction();
        $error=$ce;
        return false;
      }
      $identity=payroll_persist_legacy_payslip_result($candidate['document']);
      if($identity===false){
        if($manage)cancel_transaction();
        $error='legacy_projection_write_failed';
        return false;
      }
      $d=$candidate['descriptor'];
      $command_sha=hrm_pay_core_010_hash(array('command_key'=>$cmd,'result_id'=>$rid,'result_sha256'=>$r['result_sha256'],
        'projection_sha256'=>$d['projection_sha256'],'transition_sha256'=>$state['transition_sha256']));
      $sql='INSERT INTO '.TB_PREF.'hrm_pay_core_010_projections (payroll_period_id,calendar_period_id,payroll_group_id,group_version_id,legal_entity_id,payroll_relationship_id,assignment_id,employee_id_sha256,result_id,result_sha256,projection_contract_version,legacy_payslip_id,header_sha256,detail_set_sha256,command_key,command_sha256,projection_sha256,projected_by) VALUES ('
        .(int)$period_id.','.(int)$rs['scope']['calendar_period_id'].','.(int)$rs['scope']['payroll_group_id'].','.(int)$rs['scope']['group_version_id']
        .','.(int)$rs['scope']['legal_entity_id'].','.(int)$r['payroll_relationship_id'].','.(int)$r['assignment_id'].','
        .db_escape($d['employee_id_sha256']).','.$rid.','.db_escape($r['result_sha256']).','.db_escape(HRM_PAY_CORE_010_PROJECTION_CONTRACT_VERSION)
        .','.(int)$identity['payslip_id'].','.db_escape($d['header_sha256']).','.db_escape($d['detail_set_sha256']).','.db_escape($cmd)
        .','.db_escape($command_sha).','.db_escape($d['projection_sha256']).','.$actor.')';
      if(!db_query($sql,'could not append PAY-CORE-010 projection evidence')){
        if($manage)cancel_transaction();
        $error='projection_evidence_failed';
        return false;
      }
      $projection_rows[]=array('result_id'=>$rid,'projection_sha256'=>$d['projection_sha256']);
    }
    if(!update_payroll_period_totals($period_id)||!update_payroll_period_status($period_id,1,0)){
      if($manage)cancel_transaction();
      $error='projection_period_reconciliation_failed';
      return false;
    }
    $ps=hrm_pay_core_010_projection_set($projection_rows,$pe);
    $after=get_payroll_period_for_update($period_id);
    if($ps===false||!$after||(int)$after['status']!==1||abs((float)$after['total_gross']-(float)$rs['set']['gross_amount'])>0.000001||abs((float)$after['total_deductions']-(float)$rs['set']['deduction_amount'])>0.000001||abs((float)$after['total_net']-(float)$rs['set']['net_amount'])>0.000001){
      if($manage)cancel_transaction();
      $error=$pe?:'projection_total_mismatch';
      return false;
    }
    if(!hrm_pay_core_010_record_usage_locked($rs['scope'],'legacy_payslip_projector','active_new','pay_core_004_result_set',
      $period_id,$actor,$ue)){
      if($manage)cancel_transaction();
      $error=$ue;
      return false;
    }
    if($manage)commit_transaction();
    return array('ok'=>true,'replayed'=>false,'payslip_count'=>count($projection_rows),'projection_set_sha256'=>$ps['projection_set_sha256'],
      'result_set_sha256'=>$rs['set']['result_set_sha256']);
}

function hrm_pay_core_010_legacy_projection_set($period_id,&$error=null)
{
    $error=null;
    $h=db_query('SELECT payslip_id,employee_id,from_date,`to_date`,tran_date,department_id,position_id,grade_id,basic_salary,total_earnings,gross_salary,total_deductions,net_salary,employer_contributions,total_cost,working_days,worked_days,overtime_hours,leave_days,absent_days,leaves,deductable_leaves,loan_deduction,payable_amount,salary_amount FROM '
      .TB_PREF.'payslips WHERE payroll_period_id='.(int)$period_id.' ORDER BY employee_id,payslip_id','could not read legacy projection headers');
    if(!$h){
      $error='legacy_projection_header_read_failed';
      return false;
    }
    $items=array();
    while($row=db_fetch_assoc($h)){
        $header=array('payroll_period_id'=>(int)$period_id,'employee_id_sha256'=>hash('sha256',(string)$row['employee_id']),
          'from_date'=>$row['from_date'],'to_date'=>$row['to_date'],'tran_date'=>$row['tran_date'],'department_id'=>$row['department_id']===null?null:(int)$row['department_id'],
          'position_id'=>$row['position_id']===null?null:(int)$row['position_id'],'grade_id'=>$row['grade_id']===null?null:(int)$row['grade_id'],
          'basic_salary'=>number_format((float)$row['basic_salary'],6,'.',''),'total_earnings'=>number_format((float)$row['total_earnings'],
          6,'.',''),'gross_salary'=>number_format((float)$row['gross_salary'],6,'.',''),'total_deductions'=>number_format((float)$row['total_deductions'],
          6,'.',''),'net_salary'=>number_format((float)$row['net_salary'],6,'.',''),'employer_contributions'=>number_format((float)$row['employer_contributions'],
          6,'.',''),'total_cost'=>number_format((float)$row['total_cost'],6,'.',''),'working_days'=>number_format((float)$row['working_days'],
          6,'.',''),'worked_days'=>number_format((float)$row['worked_days'],6,'.',''),'overtime_hours'=>number_format((float)$row['overtime_hours'],
          6,'.',''),'leave_days'=>number_format((float)$row['leave_days'],6,'.',''),'absent_days'=>number_format((float)$row['absent_days'],
          6,'.',''),'leaves'=>(int)$row['leaves'],'deductable_leaves'=>(int)$row['deductable_leaves'],'loan_deduction'=>number_format((float)$row['loan_deduction'],
          6,'.',''),'payable_amount'=>number_format((float)$row['payable_amount'],6,'.',''),'salary_amount'=>number_format((float)$row['salary_amount'],
          6,'.',''));
        $dq=db_query('SELECT element_id,element_name,element_category,is_deduction,amount_type,base_amount,rate,calculated_amount,final_amount,account_code,is_taxable,display_order FROM '
          .TB_PREF.'payslip_details WHERE payslip_id='.(int)$row['payslip_id'].' ORDER BY display_order,detail_id','could not read legacy projection details');
        if(!$dq){
          $error='legacy_projection_detail_read_failed';
          return false;
        }
        $details=array();
        while($d=db_fetch_assoc($dq))$details[]=array('element_id'=>(int)$d['element_id'],'element_name'=>(string)$d['element_name'],
          'element_category'=>(int)$d['element_category'],'is_deduction'=>!empty($d['is_deduction'])?1:0,'amount_type'=>(int)$d['amount_type'],
          'base_amount'=>number_format((float)$d['base_amount'],6,'.',''),'rate'=>number_format((float)$d['rate'],6,'.',''),
          'calculated_amount'=>number_format((float)$d['calculated_amount'],6,'.',''),'final_amount'=>number_format((float)$d['final_amount'],
          6,'.',''),'account_code'=>(string)$d['account_code'],'is_taxable'=>!empty($d['is_taxable'])?1:0,'display_order'=>(int)$d['display_order']);
        usort($details,function($a,$b){$c=$a['display_order']<=>$b['display_order'];return $c!==0?$c:($a['element_id']<=>$b['element_id']);});
        $items[]=array('employee_id_sha256'=>$header['employee_id_sha256'],'header_sha256'=>hrm_pay_core_010_hash($header),'detail_set_sha256'=>hrm_pay_core_010_hash($details));
    }if(empty($items)){$error='legacy_projection_empty';return false;}usort($items,function($a,$b){return strcmp($a['employee_id_sha256'],$b['employee_id_sha256']);});return array('count'=>count($items),'set_sha256'=>hrm_pay_core_010_hash($items),'items'=>$items);
}

/** Record reviewed shadow parity. Contexts are snapshot-bound; no candidate legacy rows are written. */
function hrm_pay_core_010_record_shadow_parity($period_id,array $contexts,$evidence_sha256,&$error=null)
{
    $error=null;
    $reviewer=current_user_id_or_zero();
    if($reviewer<=0||!current_user_has_access('SA_HRM_REVIEW_PAY_CORE_PROJECTION')||!is_sha256_hex($evidence_sha256)){
      $error='parity_access_or_evidence_invalid';
      return false;
    }
    $scope=hrm_pay_core_010_period_scope($period_id,false,$error);
    if($scope===false)return false;
    $state=hrm_pay_core_010_state_for_scope(array('payroll_group_id'=>$scope['payroll_group_id'],'legal_entity_id'=>$scope['legal_entity_id']),
      false,$error);
    if($state===false||$state['state']!=='shadow'){
      $error='shadow_state_required';
      return false;
    }
    $rs=hrm_pay_core_010_result_set_for_period($period_id,false,$error);
    if($rs===false)return false;
    $candidate_items=array();
    foreach($rs['rows'] as $r){
      $rid=(int)$r['result_id'];
      if(!isset($contexts[$rid])){
        $error='shadow_context_missing';
        return false;
      }
      $c=hrm_pay_core_010_projection_candidate($r,$scope,$contexts[$rid],$ce);
      if($c===false){
        $error=$ce;
        return false;
      }
      $candidate_items[]=array('employee_id_sha256'=>$c['descriptor']['employee_id_sha256'],'header_sha256'=>$c['compat_header_sha256'],
        'detail_set_sha256'=>$c['compat_detail_set_sha256']);
    }
    usort($candidate_items,function($a,$b){return strcmp($a['employee_id_sha256'],$b['employee_id_sha256']);});
    $candidate_sha=hrm_pay_core_010_hash($candidate_items);
    $legacy=hrm_pay_core_010_legacy_projection_set($period_id,$le);
    if($legacy===false){
      $error=$le;
      return false;
    }
    $mismatch=0;
    $by=array();
    foreach($legacy['items'] as $x)$by[$x['employee_id_sha256']]=$x;
    foreach($candidate_items as $x){
      if(!isset($by[$x['employee_id_sha256']])||!hash_equals($x['header_sha256'],$by[$x['employee_id_sha256']]['header_sha256'])||!hash_equals($x['detail_set_sha256'],
        $by[$x['employee_id_sha256']]['detail_set_sha256']))$mismatch++;
      unset($by[$x['employee_id_sha256']]);
    }
    $mismatch+=count($by);
    $status=$mismatch===0?'match':'mismatch';
    $p=hrm_pay_core_010_parity(array('payroll_period_id'=>$period_id,'payroll_group_id'=>$scope['payroll_group_id'],'group_version_id'=>$scope['group_version_id'],
      'legal_entity_id'=>$scope['legal_entity_id'],'result_set_sha256'=>$rs['set']['result_set_sha256'],'candidate_projection_set_sha256'=>$candidate_sha,
      'legacy_projection_set_sha256'=>$legacy['set_sha256'],'parity_status'=>$status,'mismatch_count'=>$mismatch,'evidence_sha256'=>$evidence_sha256,
      'reviewer_id'=>$reviewer),$pe);
    if($p===false){
      $error=$pe;
      return false;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_core_010_parity_evidence (payroll_period_id,payroll_group_id,group_version_id,legal_entity_id,result_set_sha256,candidate_projection_set_sha256,legacy_projection_set_sha256,parity_status,mismatch_count,evidence_sha256,parity_sha256,reviewer_id) VALUES ('
      .(int)$period_id.','.(int)$scope['payroll_group_id'].','.(int)$scope['group_version_id'].','.(int)$scope['legal_entity_id']
      .','.db_escape($p['result_set_sha256']).','.db_escape($p['candidate_projection_set_sha256']).','.db_escape($p['legacy_projection_set_sha256'])
      .','.db_escape($status).','.$mismatch.','.db_escape($evidence_sha256).','.db_escape($p['parity_sha256']).','.$reviewer
      .')';
    if(!db_query($sql,'could not append PAY-CORE-010 parity evidence')){
      $q=db_query('SELECT parity_id,parity_sha256 FROM '.TB_PREF.'hrm_pay_core_010_parity_evidence WHERE parity_sha256='.db_escape($p['parity_sha256'])
        .' LIMIT 2');
      if(!$q||db_num_rows($q)!==1){
        $error='parity_insert_failed';
        return false;
      }
      $x=db_fetch_assoc($q);
      return array('parity_id'=>(int)$x['parity_id'],'status'=>$status,'mismatch_count'=>$mismatch,'parity_sha256'=>$x['parity_sha256'],
        'replayed'=>true);
    }
    return array('parity_id'=>(int)db_insert_id(),'status'=>$status,'mismatch_count'=>$mismatch,'parity_sha256'=>$p['parity_sha256'],
      'replayed'=>false);
}

function hrm_pay_core_010_transition_scope($payroll_group_id,$target,$expected_sequence_no,$command_key,$parity_id=null,&$error=null)
{
    $error=null;$actor=current_user_id_or_zero();$target=(string)$target;$expected_sequence_no=(int)$expected_sequence_no;$cmd=hrm_pay_core_010_token($command_key,128);
    if($actor<=0||$cmd===false||!in_array($target,hrm_pay_core_010_states(),true)){$error='transition_request_invalid';return false;}
    $access=array('shadow'=>'SA_HRM_MANAGE_PAY_CORE_PROJECTION','legacy'=>'SA_HRM_MANAGE_PAY_CORE_PROJECTION','cutover_ready'=>'SA_HRM_REVIEW_PAY_CORE_PROJECTION','active_new'=>'SA_HRM_ACTIVATE_PAY_CORE_PROJECTION','fallback'=>'SA_HRM_FALLBACK_PAY_CORE_PROJECTION');
    if(!isset($access[$target])||!current_user_has_access($access[$target])){$error='transition_access_denied';return false;}
    $manage=!db_transaction_is_open();if($manage)begin_transaction();
    $g=hrm_pay_core_010_one('SELECT payroll_group_id,legal_entity_id FROM '.TB_PREF.'hrm_payroll_groups WHERE payroll_group_id='.(int)$payroll_group_id.' LIMIT 2 FOR UPDATE','could not lock PAY-CORE-010 payroll group');
    if(!$g){if($manage)cancel_transaction();$error='transition_group_missing';return false;}
    $scope=array('payroll_group_id'=>(int)$g['payroll_group_id'],'legal_entity_id'=>(int)$g['legal_entity_id']);

    // An accepted command replays from its immutable original payload, not from today's state.
    $sameq=db_query('SELECT transition_id,sequence_no,from_state,to_state,expected_sequence_no,parity_id,command_sha256,predecessor_transition_sha256,transition_sha256,actor_id FROM '.TB_PREF.'hrm_pay_core_010_cutover_transitions WHERE payroll_group_id='.(int)$scope['payroll_group_id'].' AND command_key='.db_escape($cmd).' LIMIT 2 FOR UPDATE','could not read PAY-CORE-010 transition replay');
    if(!$sameq){if($manage)cancel_transaction();$error='transition_replay_lookup_failed';return false;}
    if(db_num_rows($sameq)>1){if($manage)cancel_transaction();$error='transition_replay_ambiguous';return false;}
    if(db_num_rows($sameq)===1){
        $same=db_fetch_assoc($sameq);$same_parity=$same['parity_id']===null?null:(int)$same['parity_id'];$asked_parity=$parity_id===null?null:(int)$parity_id;
        if((string)$same['to_state']!==$target||(int)$same['expected_sequence_no']!==$expected_sequence_no||$same_parity!==$asked_parity||(int)$same['actor_id']!==$actor){if($manage)cancel_transaction();$error='conflicting_duplicate_command';return false;}
        if($manage)commit_transaction();return array('transition_id'=>(int)$same['transition_id'],'transition_sha256'=>$same['transition_sha256'],'state'=>$same['to_state'],'sequence_no'=>(int)$same['sequence_no'],'replayed'=>true);
    }

    $state=hrm_pay_core_010_state_for_scope($scope,true,$se);if($state===false){if($manage)cancel_transaction();$error=$se;return false;}
    if($expected_sequence_no!==(int)$state['sequence_no']){if($manage)cancel_transaction();$error='stale_expected_sequence';return false;}

    $parity=false;$parity_sha=null;
    if(in_array($target,array('cutover_ready','active_new'),true)){
        $pq=db_query('SELECT parity_id,payroll_period_id,group_version_id,legal_entity_id,parity_status,parity_sha256,reviewer_id FROM '.TB_PREF.'hrm_pay_core_010_parity_evidence WHERE parity_id='.(int)$parity_id.' LIMIT 2 FOR UPDATE');
        $parity=$pq&&db_num_rows($pq)===1?db_fetch_assoc($pq):false;
        if(!$parity||(int)$parity['legal_entity_id']!==(int)$scope['legal_entity_id']||(string)$parity['parity_status']!=='match'||!is_sha256_hex($parity['parity_sha256'])){if($manage)cancel_transaction();$error='matching_parity_required';return false;}
        $period_scope=hrm_pay_core_010_period_scope((int)$parity['payroll_period_id'],false,$pe);
        if($period_scope===false||(int)$period_scope['payroll_group_id']!==(int)$scope['payroll_group_id']||(int)$period_scope['group_version_id']!==(int)$parity['group_version_id']){if($manage)cancel_transaction();$error='parity_scope_stale';return false;}
        $parity_sha=$parity['parity_sha256'];
        if((int)$parity['reviewer_id']===$actor){if($manage)cancel_transaction();$error='reviewer_executor_separation_required';return false;}
    }
    if($target==='active_new'&&$state['state']==='cutover_ready'&&(int)$state['actor_id']===$actor){if($manage)cancel_transaction();$error='checker_executor_separation_required';return false;}

    $descriptor=hrm_pay_core_010_transition(array('payroll_group_id'=>$scope['payroll_group_id'],'legal_entity_id'=>$scope['legal_entity_id'],
      'sequence_no'=>$expected_sequence_no+1,'from_state'=>$state['state'],'to_state'=>$target,'expected_sequence_no'=>$expected_sequence_no,
      'parity_sha256'=>$parity_sha,'command_key'=>$cmd,'predecessor_transition_sha256'=>$state['transition_sha256'],'actor_id'=>$actor),
      $de);
    if($descriptor===false){if($manage)cancel_transaction();$error=$de;return false;}
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_core_010_cutover_transitions (payroll_group_id,legal_entity_id,sequence_no,from_state,to_state,expected_sequence_no,result_contract_version,parity_id,command_key,command_sha256,predecessor_transition_sha256,transition_sha256,actor_id) VALUES ('
      .(int)$scope['payroll_group_id'].','.(int)$scope['legal_entity_id'].','.(int)$descriptor['sequence_no'].','.db_escape($descriptor['from_state'])
      .','.db_escape($descriptor['to_state']).','.(int)$descriptor['expected_sequence_no'].','.db_escape(HRM_PAY_CORE_010_CONTRACT_VERSION)
      .','.($parity?(int)$parity['parity_id']:'NULL').','.db_escape($cmd).','.db_escape($descriptor['command_sha256']).','
      .($descriptor['predecessor_transition_sha256']===null?'NULL':db_escape($descriptor['predecessor_transition_sha256']))
      .','.db_escape($descriptor['transition_sha256']).','.$actor.')';
    if(!db_query($sql,'could not append PAY-CORE-010 cutover transition')){if($manage)cancel_transaction();$error='transition_insert_failed';return false;}
    $id=(int)db_insert_id();if($manage)commit_transaction();return array('transition_id'=>$id,'transition_sha256'=>$descriptor['transition_sha256'],'state'=>$target,'sequence_no'=>(int)$descriptor['sequence_no'],'replayed'=>false);
}

function hrm_pay_core_010_projection_set_for_period($period_id,&$error=null){return hrm_pay_core_010_existing_projection_set($period_id,$error);}

/** Build and persist an immutable approval intent for an active-new projected period. */
function hrm_pay_core_010_prepare_approval_intent($period_id,$command_key,&$error=null)
{
    $error=null;
    $maker=current_user_id_or_zero();
    if($maker<=0||!current_user_has_access('SA_HRM_MANAGE_PAY_CORE_PROJECTION')){
      $error='approval_intent_access_denied';
      return false;
    }
    $scope=hrm_pay_core_010_period_scope($period_id,false,$error);
    if($scope===false)return false;
    $state=hrm_pay_core_010_state_for_scope(array('payroll_group_id'=>$scope['payroll_group_id'],'legal_entity_id'=>$scope['legal_entity_id']),
      false,$error);
    if($state===false||$state['state']!=='active_new'||!is_sha256_hex($state['transition_sha256'])){
      $error='active_projection_state_required';
      return false;
    }
    $rs=hrm_pay_core_010_result_set_for_period($period_id,false,$error);
    $ps=$rs!==false?hrm_pay_core_010_existing_projection_set($period_id,$error):false;
    if($rs===false||$ps===false||$ps['projection_count']!==$rs['set']['result_count']){
      $error=$error?:'projection_set_incomplete';
      return false;
    }
    $x=hrm_pay_core_010_approval_intent(array('payroll_period_id'=>$period_id,'calendar_period_id'=>$scope['calendar_period_id'],
      'payroll_group_id'=>$scope['payroll_group_id'],'group_version_id'=>$scope['group_version_id'],'legal_entity_id'=>$scope['legal_entity_id'],
      'result_set_sha256'=>$rs['set']['result_set_sha256'],'result_count'=>$rs['set']['result_count'],'gross_amount'=>$rs['set']['gross_amount'],
      'deduction_amount'=>$rs['set']['deduction_amount'],'net_amount'=>$rs['set']['net_amount'],'projection_set_sha256'=>$ps['projection_set_sha256'],
      'cutover_transition_sha256'=>$state['transition_sha256'],'command_key'=>$command_key,'maker_id'=>$maker),$ie);
    if($x===false){
      $error=$ie;
      return false;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_core_010_approval_intents (payroll_period_id,calendar_period_id,payroll_group_id,group_version_id,legal_entity_id,result_set_sha256,result_count,gross_amount,deduction_amount,net_amount,projection_contract_version,projection_set_sha256,cutover_transition_sha256,command_key,command_sha256,maker_id,intent_sha256) VALUES ('
      .(int)$period_id.','.(int)$scope['calendar_period_id'].','.(int)$scope['payroll_group_id'].','.(int)$scope['group_version_id']
      .','.(int)$scope['legal_entity_id'].','.db_escape($x['result_set_sha256']).','.(int)$x['result_count'].','.db_escape($x['gross_amount'])
      .','.db_escape($x['deduction_amount']).','.db_escape($x['net_amount']).','.db_escape(HRM_PAY_CORE_010_PROJECTION_CONTRACT_VERSION)
      .','.db_escape($x['projection_set_sha256']).','.db_escape($x['cutover_transition_sha256']).','.db_escape($x['command_key'])
      .','.db_escape($x['command_sha256']).','.$maker.','.db_escape($x['intent_sha256']).')';
    if(!db_query($sql,'could not append PAY-CORE-010 approval intent')){
      $q=db_query('SELECT approval_intent_id,command_sha256,intent_sha256 FROM '.TB_PREF.'hrm_pay_core_010_approval_intents WHERE payroll_group_id='
        .(int)$scope['payroll_group_id'].' AND command_key='.db_escape($x['command_key']).' LIMIT 2');
      if(!$q||db_num_rows($q)!==1){
        $error='approval_intent_insert_failed';
        return false;
      }
      $r=db_fetch_assoc($q);
      if(!hash_equals($r['command_sha256'],$x['command_sha256'])||!hash_equals($r['intent_sha256'],$x['intent_sha256'])){
        $error='approval_intent_conflicting_duplicate';
        return false;
      }
      $id=(int)$r['approval_intent_id'];
    }else $id=(int)db_insert_id();
    $x['approval_intent_id']=$id;
    return $x;
}
function hrm_pay_core_010_approval_draft_fields(array $intent){
	return array('pay_core_010_contract_version'=>HRM_PAY_CORE_010_CONTRACT_VERSION,'pay_core_010_projection_contract_version'=>HRM_PAY_CORE_010_PROJECTION_CONTRACT_VERSION,
		'pay_core_010_approval_intent_id'=>(int)$intent['approval_intent_id'],'pay_core_010_intent_sha256'=>$intent['intent_sha256'],
		'pay_core_010_result_set_sha256'=>$intent['result_set_sha256'],'pay_core_010_result_count'=>(int)$intent['result_count'],
		'pay_core_010_projection_set_sha256'=>$intent['projection_set_sha256'],'pay_core_010_cutover_transition_sha256'=>$intent['cutover_transition_sha256'],
		'pay_core_010_maker_id'=>(int)$intent['maker_id']);
}

/** Verify active-new draft binding and append immutable approval evidence in the caller transaction. */
function hrm_pay_core_010_verify_and_record_approval($period_id,array $draft_data,$draft_id,&$error=null)
{
    $error=null;$approver=current_user_id_or_zero();if($approver<=0||!current_user_has_access('SA_HRM_APPROVE_PAY_CORE_RESULT')){$error='pay_core_010_approval_access_denied';return false;}$state=hrm_pay_core_010_state_for_period($period_id,true,$error);if($state===false)return false;if($state['state']!=='active_new')return array('applicable'=>false);
    $required=array('pay_core_010_contract_version','pay_core_010_approval_intent_id','pay_core_010_intent_sha256','pay_core_010_result_set_sha256','pay_core_010_projection_set_sha256','pay_core_010_cutover_transition_sha256','pay_core_010_maker_id');foreach($required as $k)if(!isset($draft_data[$k])){$error='pay_core_010_approval_binding_missing';return false;}
    if($draft_data['pay_core_010_contract_version']!==HRM_PAY_CORE_010_CONTRACT_VERSION||(int)$draft_data['pay_core_010_maker_id']===$approver){$error=(int)$draft_data['pay_core_010_maker_id']===$approver?'pay_core_010_self_approval_denied':'pay_core_010_contract_mismatch';return false;}
    $intent=hrm_pay_core_010_one('SELECT * FROM '.TB_PREF.'hrm_pay_core_010_approval_intents WHERE approval_intent_id='.(int)$draft_data['pay_core_010_approval_intent_id'].' AND payroll_period_id='.(int)$period_id.' LIMIT 2 FOR UPDATE','could not lock PAY-CORE-010 approval intent');if(!$intent){$error='pay_core_010_approval_intent_missing';return false;}
    foreach(array('intent_sha256'=>'pay_core_010_intent_sha256','result_set_sha256'=>'pay_core_010_result_set_sha256','projection_set_sha256'=>'pay_core_010_projection_set_sha256','cutover_transition_sha256'=>'pay_core_010_cutover_transition_sha256') as $db=>$draft)if(!hash_equals((string)$intent[$db],(string)$draft_data[$draft])){$error='pay_core_010_stale_approval_intent';return false;}
    $rs=hrm_pay_core_010_result_set_for_period($period_id,false,$re);
    $ps=$rs!==false?hrm_pay_core_010_existing_projection_set($period_id,$pe):false;
    if($rs===false||$ps===false||!hash_equals($intent['result_set_sha256'],$rs['set']['result_set_sha256'])||!hash_equals($intent['projection_set_sha256'],
      $ps['projection_set_sha256'])||!hash_equals($intent['cutover_transition_sha256'],$state['transition_sha256'])){
      $error=$re?:($pe?:'pay_core_010_stale_result_or_projection');
      return false;
    }
    $a=hrm_pay_core_010_approval(array('intent_id'=>(int)$intent['approval_intent_id'],'payroll_period_id'=>$period_id,'result_set_sha256'=>$intent['result_set_sha256'],
      'projection_set_sha256'=>$intent['projection_set_sha256'],'intent_sha256'=>$intent['intent_sha256'],'approval_draft_id'=>(int)$draft_id,
      'decision_token'=>'approved','approver_id'=>$approver,'maker_id'=>(int)$intent['maker_id']),$ae);
    if($a===false){
      $error=$ae;
      return false;
    }
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_core_010_approvals (approval_intent_id,payroll_period_id,result_set_sha256,projection_set_sha256,intent_sha256,approval_draft_id,decision_token,approver_id,approval_sha256) VALUES ('
      .(int)$intent['approval_intent_id'].','.(int)$period_id.','.db_escape($a['result_set_sha256']).','.db_escape($a['projection_set_sha256'])
      .','.db_escape($a['intent_sha256']).','.(int)$draft_id.',\'approved\','.$approver.','.db_escape($a['approval_sha256'])
      .')';
    if(!db_query($sql,'could not append PAY-CORE-010 approval evidence')){
      $q=db_query('SELECT approval_id,approval_sha256 FROM '.TB_PREF.'hrm_pay_core_010_approvals WHERE approval_draft_id='
        .(int)$draft_id.' LIMIT 2');
      if(!$q||db_num_rows($q)!==1){
        $error='pay_core_010_approval_evidence_failed';
        return false;
      }
      $r=db_fetch_assoc($q);
      if(!hash_equals($r['approval_sha256'],$a['approval_sha256'])){
        $error='pay_core_010_conflicting_approval_replay';
        return false;
      }
      $id=(int)$r['approval_id'];
    }else $id=(int)db_insert_id();
    return array('applicable'=>true,'approval_id'=>$id,'approval_sha256'=>$a['approval_sha256'],'result_set_sha256'=>$a['result_set_sha256']);
}

function hrm_pay_core_010_record_usage_locked(array $scope,$consumer,$mode,$source,$period_id,$actor,&$error=null)
{
    $error=null;
    $consumer=hrm_pay_core_010_token($consumer,64);
    $source=hrm_pay_core_010_token($source,48);
    if($consumer===false||$source===false||!in_array($mode,hrm_pay_core_010_states(),true)||(int)$actor<=0){
      $error='usage_event_invalid';
      return false;
    }
    $payload=array('payroll_group_id'=>(int)$scope['payroll_group_id'],'legal_entity_id'=>(int)$scope['legal_entity_id'],
      'payroll_period_id'=>$period_id===null?null:(int)$period_id,'consumer_token'=>$consumer,'authority_mode'=>$mode,'source_token'=>$source,
      'recorded_by'=>(int)$actor);
    $sha=hrm_pay_core_010_hash($payload);
    $sql='INSERT INTO '.TB_PREF.'hrm_pay_core_010_usage_events (payroll_group_id,legal_entity_id,payroll_period_id,consumer_token,authority_mode,source_token,event_sha256,recorded_by) VALUES ('
      .(int)$scope['payroll_group_id'].','.(int)$scope['legal_entity_id'].','.($period_id===null?'NULL':(int)$period_id).','
      .db_escape($consumer).','.db_escape($mode).','.db_escape($source).','.db_escape($sha).','.(int)$actor.')';
    if(!db_query($sql,'could not append PAY-CORE-010 usage event')){
      $q=db_query('SELECT usage_event_id FROM '.TB_PREF.'hrm_pay_core_010_usage_events WHERE event_sha256='.db_escape($sha)
        .' LIMIT 2');
      if(!$q||db_num_rows($q)!==1){
        $error='usage_event_insert_failed';
        return false;
      }
      $r=db_fetch_assoc($q);
      return (int)$r['usage_event_id'];
    }
    return (int)db_insert_id();
}
function hrm_pay_core_010_record_usage($period_id,$consumer,$source,&$error=null){
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_VIEW_PAY_CORE_PROJECTION')){
		$error='usage_access_denied';
		return false;
	}
	$p=hrm_pay_core_010_period_scope($period_id,false,$error);
	if($p===false)return false;
	$s=hrm_pay_core_010_state_for_scope(array('payroll_group_id'=>$p['payroll_group_id'],'legal_entity_id'=>$p['legal_entity_id']),
		false,$error);
	if($s===false)return false;
	return hrm_pay_core_010_record_usage_locked($p,$consumer,$s['state'],$source,$period_id,$actor,$error);
}
function hrm_pay_core_010_record_legacy_writer_usage($period_id,$consumer,&$error=null){
	$error=null;
	if (!hrm_pay_core_010_table_ready()) {
        if (\Notrinos\Payroll\PayrollPro::coreWithoutResultGovernance()) return true;
        $error = 'result_governance_schema_unavailable';
        return false;
    }
	$actor=current_user_id_or_zero();
	if($actor<=0){
		$error='legacy_usage_actor_missing';
		return false;
	}
	$p=hrm_pay_core_010_period_scope($period_id,false,$pe);
	if($p===false){
		$error=null;
		return true;
	}
	$s=hrm_pay_core_010_state_for_scope(array('payroll_group_id'=>$p['payroll_group_id'],'legal_entity_id'=>$p['legal_entity_id']),
		false,$error);
	if($s===false)return false;
	if($s['state']==='active_new'){
		$error='pay_core_010_active_new_denies_legacy_writer';
		return false;
	}
	return hrm_pay_core_010_record_usage_locked($p,$consumer,$s['state'],'legacy_payslip_writer',$period_id,$actor,$error);
}
function hrm_pay_core_010_record_recovery($payroll_group_id,$period_id,$transition_id,$action,$evidence_sha256,&$error=null){
	$error=null;
	$reviewer=current_user_id_or_zero();
	$action=hrm_pay_core_010_token($action,64);
	if($reviewer<=0||!current_user_has_access('SA_HRM_RECOVER_PAY_CORE_PROJECTION')||$action===false||!is_sha256_hex($evidence_sha256)){
		$error='recovery_access_or_evidence_invalid';
		return false;
	}
	$g=hrm_pay_core_010_one('SELECT payroll_group_id,legal_entity_id FROM '.TB_PREF.'hrm_payroll_groups WHERE payroll_group_id='
		.(int)$payroll_group_id.' LIMIT 2');
	if(!$g){
		$error='recovery_scope_missing';
		return false;
	}
	$payload=array('payroll_group_id'=>(int)$g['payroll_group_id'],'legal_entity_id'=>(int)$g['legal_entity_id'],'payroll_period_id'=>$period_id===null?null:(int)$period_id,
		'transition_id'=>$transition_id===null?null:(int)$transition_id,'recovery_action'=>$action,'evidence_sha256'=>$evidence_sha256,
		'reviewer_id'=>$reviewer);
	$sha=hrm_pay_core_010_hash($payload);
	$sql='INSERT INTO '.TB_PREF.'hrm_pay_core_010_recovery_evidence (payroll_group_id,legal_entity_id,payroll_period_id,transition_id,recovery_action,evidence_sha256,recovery_sha256,reviewer_id) VALUES ('
		.(int)$g['payroll_group_id'].','.(int)$g['legal_entity_id'].','.($period_id===null?'NULL':(int)$period_id).','.($transition_id===null?'NULL':(int)$transition_id)
		.','.db_escape($action).','.db_escape($evidence_sha256).','.db_escape($sha).','.$reviewer.')';
	if(!db_query($sql,'could not append PAY-CORE-010 recovery evidence')){
		$error='recovery_evidence_failed';
		return false;
	}
	return (int)db_insert_id();
}
?>
