<?php
/** HRM-LVE-001 append-only leave ledger and effective-dated policy contract. */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once(dirname(__FILE__).'/../time/hrm_time_contract.inc');
if(!defined('HRM_LVE_001_CONTRACT_VERSION')) define('HRM_LVE_001_CONTRACT_VERSION','1.0');
if(!defined('HRM_LVE_001_PAYROLL_ADAPTER_VERSION')) define('HRM_LVE_001_PAYROLL_ADAPTER_VERSION','leave-pay-core-003-v1');
if(!defined('HRM_LVE_001_PAYROLL_CALC_AUTHORITY_ALLOWED')) define('HRM_LVE_001_PAYROLL_CALC_AUTHORITY_ALLOWED',false);
if(!defined('HRM_LVE_001_PAYMENT_AUTHORITY_ALLOWED')) define('HRM_LVE_001_PAYMENT_AUTHORITY_ALLOWED',false);
if(!defined('HRM_LVE_001_GL_AUTHORITY_ALLOWED')) define('HRM_LVE_001_GL_AUTHORITY_ALLOWED',false);
if(!defined('HRM_LVE_001_TAX_AUTHORITY_ALLOWED')) define('HRM_LVE_001_TAX_AUTHORITY_ALLOWED',false);
if(!defined('HRM_LVE_001_COUNTRY_DEFAULT_AUTHORITY_ALLOWED')) define('HRM_LVE_001_COUNTRY_DEFAULT_AUTHORITY_ALLOWED',false);
/** Leave units as text without the zeros that end the decimals: 20 stays 20, and 20.50 is 20.5. */
function hrm_lve_001_decimal($v,$scale=6){
	if(!is_numeric($v))return false;
	$scale=(int)$scale;
	if($scale<0||$scale>6)return false;
	$s=number_format((float)$v,$scale,'.','');
	if($scale>0)$s=rtrim(rtrim($s,'0'),'.');
	return $s===''||$s==='-0'?'0':$s;
}
function hrm_lve_001_bool($v){return $v===0||$v==='0'||$v===false?0:($v===1||$v==='1'||$v===true?1:false);}
function hrm_lve_001_allowed_source_kind($v){return in_array($v,array('employer','pack','collective','legacy_migration'),true)?$v:false;}
function hrm_lve_001_allowed_unit($v){return in_array($v,array('days','hours','minutes'),true)?$v:false;}
function hrm_lve_001_allowed_cycle($v){return in_array($v,array('fiscal','anniversary'),true)?$v:false;}
function hrm_lve_001_allowed_entitlement_mode($v){return in_array($v,array('front_load','accrual'),true)?$v:false;}
function hrm_lve_001_allowed_accrual_period($v){return in_array($v,array('monthly','quarterly'),true)?$v:false;}
function hrm_lve_001_allowed_proration($v){return in_array($v,array('none','service_fraction','work_schedule_fraction'),true)?$v:false;}
function hrm_lve_001_allowed_movement($v){return in_array($v,array('opening','grant','accrual','carryover','reservation','release','consumption','expiry','correction','reversal','donation_out','donation_in','cashout'),true)?$v:false;}
function hrm_lve_001_business_fields_explicit(array $x,array $fields,&$error){foreach($fields as $k)if(!array_key_exists($k,$x)){$error='policy_business_field_missing:'.$k;return false;}return true;}
/**
 * Check the original value before a cast can alter the immutable policy.
 * Rank is signed. Optional references may be absent, but must identify a row when given.
 */
function leave_policy_integer_valid($field, $value)
{
    $optional = in_array($field, ['employment_type','grade_id','assignment_id','work_location_id',
        'reference_cycle_minutes','expiry_days','predecessor_policy_version_id'], true);
    if ($optional && ($value === null || $value === ''))
        return true;
    if ((!is_int($value) && !is_string($value)) || !preg_match('/^-?[0-9]+$/D', (string)$value))
        return false;
    if ($field === 'priority_rank')
        return $value >= -2147483648 && $value <= 2147483647;
    $minimum = in_array($field, ['waiting_days','expiry_days','rounding_scale'], true) ? 0 : 1;
    $maximum = match ($field) {
        'rounding_scale' => 6,
        'employment_type' => 2147483647,
        'assignment_id','work_location_id','predecessor_policy_version_id' => PHP_INT_MAX,
        default => 4294967295,
    };
    return $value >= $minimum && $value <= $maximum;
}

function hrm_lve_001_policy_descriptor(array $x,&$error=null){
 $error=null;
 $required=array('legal_entity_id','policy_code','version_token','leave_id','source_kind','source_ref','source_evidence_sha256',
   'effective_from','priority_rank','unit_code','cycle_basis','entitlement_mode','entitlement_units','accrual_period','waiting_days',
   'proration_mode','reference_cycle_minutes','carryover_enabled','carryover_cap_units','expiry_days','carryover_consumption_order',
   'negative_balance_limit_units','donation_allowed','cashout_allowed','min_request_units','rounding_scale','created_by');
 if(!hrm_lve_001_business_fields_explicit($x,$required,$error))return false;
 foreach (['legal_entity_id','leave_id','employment_type','grade_id','assignment_id','work_location_id',
           'priority_rank','waiting_days','expiry_days','reference_cycle_minutes','rounding_scale',
           'predecessor_policy_version_id','created_by'] as $field) {
     if (!leave_policy_integer_valid($field, $x[$field] ?? null)) {
         $error = 'policy_integer_invalid:'.$field;
         return false;
     }
 }
 $from=hrm_tim_001_date($x['effective_from']);
 $to=empty($x['effective_to'])?null:hrm_tim_001_date($x['effective_to']);
 $code=hrm_tim_001_token($x['policy_code'],64);
 $ver=hrm_tim_001_token($x['version_token'],64);
 $kind=hrm_lve_001_allowed_source_kind($x['source_kind']);
 $ref=trim((string)$x['source_ref']);
 $unit=hrm_lve_001_allowed_unit($x['unit_code']);
 $cycle=hrm_lve_001_allowed_cycle($x['cycle_basis']);
 $mode=hrm_lve_001_allowed_entitlement_mode($x['entitlement_mode']);
 $pror=hrm_lve_001_allowed_proration($x['proration_mode']);
 if((int)$x['legal_entity_id']<=0||(int)$x['leave_id']<=0||(int)$x['created_by']<=0||$code===false||$ver===false||$kind===false||$ref===''||strlen($ref)>160||!is_sha256_hex($x['source_evidence_sha256'])||$from===false||($to!==null&&($to===false||$to<$from))||$unit===false||$cycle===false||$mode===false||$pror===false){$error='policy_identity_invalid';return false;}
 $round=(int)$x['rounding_scale'];
 if($round<0||$round>6){
   $error='policy_rounding_invalid';
   return false;
 }
 $ent=$x['entitlement_units']===null||$x['entitlement_units']===''?null:hrm_lve_001_decimal($x['entitlement_units'],$round);
 $accr=$x['accrual_period']===null||$x['accrual_period']===''?null:hrm_lve_001_allowed_accrual_period($x['accrual_period']);
 if($mode==='front_load'&&$ent===null){
   $error='front_load_entitlement_missing';
   return false;
 }
 if($mode==='accrual'&&($ent===null||$accr===false||$accr===null)){
   $error='accrual_definition_missing';
   return false;
 }
 $carry=hrm_lve_001_bool($x['carryover_enabled']);
 $donate=hrm_lve_001_bool($x['donation_allowed']);
 $cash=hrm_lve_001_bool($x['cashout_allowed']);
 if($carry===false||$donate===false||$cash===false){
   $error='policy_boolean_invalid';
   return false;
 }
 $cap=$x['carryover_cap_units']===null||$x['carryover_cap_units']===''?null:hrm_lve_001_decimal($x['carryover_cap_units'],
   $round);
 $min=$x['min_request_units']===null||$x['min_request_units']===''?null:hrm_lve_001_decimal($x['min_request_units'],$round);
 $neg=hrm_lve_001_decimal($x['negative_balance_limit_units'],$round);
 if($neg===false||(float)$neg>0){
   $error='negative_balance_limit_invalid';
   return false;
 }
 if($carry===0&&$cap!==null){
   $error='carryover_cap_without_carryover';
   return false;
 }
 $waiting=(int)$x['waiting_days'];
 $expiry=$x['expiry_days']===null||$x['expiry_days']===''?null:(int)$x['expiry_days'];
 $reference=$x['reference_cycle_minutes']===null||$x['reference_cycle_minutes']===''?null:(int)$x['reference_cycle_minutes'];
 $order=$x['carryover_consumption_order']===null||$x['carryover_consumption_order']===''?null:(string)$x['carryover_consumption_order'];
 if($waiting<0||($expiry!==null&&$expiry<0)||($pror==='work_schedule_fraction'&&($reference===null||$reference<=0))||($expiry!==null&&!in_array($order,
   array('carryover_first','current_first'),true))){
   $error='policy_time_rule_invalid';
   return false;
 }
 $p=array('legal_entity_id'=>(int)$x['legal_entity_id'],'policy_code'=>$code,'version_token'=>$ver,'leave_id'=>(int)$x['leave_id'],
   'source_kind'=>$kind,'source_ref'=>$ref,'source_evidence_sha256'=>$x['source_evidence_sha256'],'employment_type'=>isset($x['employment_type'])&&$x['employment_type']!==''?(int)$x['employment_type']:null,
   'grade_id'=>isset($x['grade_id'])&&$x['grade_id']!==''?(int)$x['grade_id']:null,'assignment_id'=>isset($x['assignment_id'])&&$x['assignment_id']!==''?(int)$x['assignment_id']:null,
   'work_location_id'=>isset($x['work_location_id'])&&$x['work_location_id']!==''?(int)$x['work_location_id']:null,'effective_from'=>$from,
   'effective_to'=>$to,'priority_rank'=>(int)$x['priority_rank'],'unit_code'=>$unit,'cycle_basis'=>$cycle,'entitlement_mode'=>$mode,
   'entitlement_units'=>$ent,'accrual_period'=>$accr,'waiting_days'=>$waiting,'proration_mode'=>$pror,'reference_cycle_minutes'=>$reference,
   'carryover_enabled'=>$carry,'carryover_cap_units'=>$cap,'expiry_days'=>$expiry,'carryover_consumption_order'=>$order,'negative_balance_limit_units'=>$neg,
   'donation_allowed'=>$donate,'cashout_allowed'=>$cash,'min_request_units'=>$min,'rounding_scale'=>$round,'predecessor_policy_version_id'=>empty($x['predecessor_policy_version_id'])?null:(int)$x['predecessor_policy_version_id'],
   'created_by'=>(int)$x['created_by']);
 $p['policy_sha256']=hrm_tim_001_hash($p);
 return $p;
}
function hrm_lve_001_policy_specificity(array $p){$n=0;foreach(array('employment_type','grade_id','assignment_id','work_location_id') as $k)if(isset($p[$k])&&$p[$k]!==null&&$p[$k]!=='')$n++;return $n;}
function hrm_lve_001_resolve_policy_candidates(array $rows,&$error=null){
	$error=null;
	if(count($rows)===0){
		$error='policy_not_configured';
		return false;
	}
	usort($rows,function($a,$b){$pa=(int)$a['priority_rank'];$pb=(int)$b['priority_rank'];if($pa!==$pb)return $pa>$pb?-1:1;$sa=hrm_lve_001_policy_specificity($a);$sb=hrm_lve_001_policy_specificity($b);if($sa!==$sb)return $sa>$sb?-1:1;return strcmp((string)$a['policy_sha256'],
		(string)$b['policy_sha256']);});
	$first=$rows[0];
	$tied=array_values(array_filter($rows,function($r)use($first){return (int)$r['priority_rank']===(int)$first['priority_rank']&&hrm_lve_001_policy_specificity($r)===hrm_lve_001_policy_specificity($first);}));
	if(count($tied)===1)return $first;
	/* A later version of the same policy replaces the earlier ones from its first day. Different policies stay ambiguous. */
	usort($tied,function($a,$b){return strcmp((string)($b['effective_from']??''),(string)($a['effective_from']??''));});
	$codes=array_unique(array_map(function($r){return (int)($r['legal_entity_id']??0).':'.(string)($r['policy_code']??'');},$tied));
	if(count($codes)!==1||(string)($tied[0]['policy_code']??'')===''||(string)$tied[0]['effective_from']===(string)$tied[1]['effective_from']){
		$error='policy_ambiguous';
		return false;
	}
	return $tied[0];
}
function hrm_lve_001_cycle_bounds($basis,$effective_date,$employment_start,$fiscal_start,$fiscal_end,&$error=null){
	$error=null;
	$d=hrm_tim_001_date($effective_date);
	if($d===false){
		$error='cycle_date_invalid';
		return false;
	}
	if($basis==='fiscal'){
		if(hrm_tim_001_date($fiscal_start)===false||hrm_tim_001_date($fiscal_end)===false||$d<$fiscal_start||$d>$fiscal_end){
			$error='fiscal_cycle_missing';
			return false;
		}
		return array($fiscal_start,$fiscal_end);
	}
	if($basis!=='anniversary'||hrm_tim_001_date($employment_start)===false){
		$error='anniversary_cycle_missing';
		return false;
	}
	$md=substr($employment_start,5,5);
	$year=(int)substr($d,0,4);
	$start=sprintf('%04d-%s',$year,$md);
	if($start>$d)$start=sprintf('%04d-%s',$year-1,$md);
	$dt=DateTimeImmutable::createFromFormat('!Y-m-d',$start,new DateTimeZone('UTC'));
	if(!$dt){
		$error='anniversary_cycle_invalid';
		return false;
	}
	$end=$dt->modify('+1 year -1 day')->format('Y-m-d');
	return array($start,$end);
}
function hrm_lve_001_entitlement_units(array $policy,array $context,&$error=null){
	$error=null;
	$scale=(int)$policy['rounding_scale'];
	$base=(float)$policy['entitlement_units'];
	$service=(int)($context['service_days']??-1);
	if($service<0){
		$error='service_days_missing';
		return false;
	}
	if($service<(int)$policy['waiting_days'])return hrm_lve_001_decimal(0,$scale);
	$factor=1.0;
	if($policy['proration_mode']==='service_fraction'){
		$eligible=(int)($context['eligible_days']??-1);
		$cycle=(int)($context['cycle_days']??-1);
		if($eligible<0||$cycle<=0||$eligible>$cycle){
			$error='service_proration_context_invalid';
			return false;
		}
		$factor=$eligible/$cycle;
	}elseif($policy['proration_mode']==='work_schedule_fraction'){
		$actual=(int)($context['scheduled_minutes']??-1);
		$reference=(int)($context['reference_minutes']??-1);
		if($actual<0||$reference<=0){
			$error='schedule_proration_context_invalid';
			return false;
		}
		$factor=$actual/$reference;
	}
	if($policy['entitlement_mode']==='accrual'){
		$elapsed=(int)($context['elapsed_periods']??-1);
		$periods=$policy['accrual_period']==='monthly'?12:($policy['accrual_period']==='quarterly'?4:0);
		if($elapsed<0||$periods<=0||$elapsed>$periods){
			$error='accrual_context_invalid';
			return false;
		}
		$base=$base*($elapsed/$periods);
	}
	return hrm_lve_001_decimal($base*$factor,$scale);
}
function hrm_lve_001_movement_effect($kind,$units,&$error=null){
	$error=null;
	$kind=hrm_lve_001_allowed_movement($kind);
	$u=(float)$units;
	if($kind===false||($u<0&&!in_array($kind,array('opening','correction','reversal'),true))){
		$error='movement_invalid';
		return false;
	}
	$e=array('gross'=>0.0,'reserved'=>0.0,'consumed'=>0.0,'accrued'=>0.0,'carried'=>0.0,'expired'=>0.0,'donated'=>0.0,'cashed_out'=>0.0);
	switch($kind){
		case'opening':case'grant':$e['gross']=$u;
		break;
		case'accrual':$e['gross']=$u;
		$e['accrued']=$u;
		break;
		case'carryover':$e['gross']=$u;
		$e['carried']=$u;
		break;
		case'reservation':$e['reserved']=$u;
		break;
		case'release':$e['reserved']=-$u;
		break;
		case'consumption':$e['gross']=-$u;
		$e['consumed']=$u;
		break;
		case'expiry':$e['gross']=-$u;
		$e['expired']=$u;
		break;
		case'donation_out':$e['gross']=-$u;
		$e['donated']=$u;
		break;
		case'donation_in':$e['gross']=$u;
		$e['donated']=-$u;
		break;
		case'cashout':$e['gross']=-$u;
		$e['cashed_out']=$u;
		break;
		case'correction':case'reversal':$e['gross']=$u;
		break;
	}
	return $e;
}
function hrm_lve_001_project_movements(array $movements,$scale=6,&$error=null){
	$error=null;
	$s=array('gross'=>0.0,'reserved'=>0.0,'consumed'=>0.0,'accrued'=>0.0,'carried'=>0.0,'expired'=>0.0,'donated'=>0.0,'cashed_out'=>0.0);
	$ids=array();
	foreach($movements as $m){
		$e=hrm_lve_001_movement_effect($m['movement_kind'],$m['units'],$error);
		if($e===false)return false;
		foreach($s as $k=>$v)$s[$k]+=$e[$k];
		if(isset($m['movement_sha256']))$ids[]=$m['movement_sha256'];
	}
	$out=array('available_units'=>hrm_lve_001_decimal($s['gross']-$s['reserved'],$scale),'reserved_units'=>hrm_lve_001_decimal($s['reserved'],
		$scale),'consumed_units'=>hrm_lve_001_decimal($s['consumed'],$scale),'accrued_units'=>hrm_lve_001_decimal($s['accrued'],
		$scale),'carried_units'=>hrm_lve_001_decimal($s['carried'],$scale),'expired_units'=>hrm_lve_001_decimal($s['expired'],$scale),
		'donated_units'=>hrm_lve_001_decimal($s['donated'],$scale),'cashed_out_units'=>hrm_lve_001_decimal($s['cashed_out'],$scale));
	sort($ids,SORT_STRING);
	$out['movement_set_sha256']=hrm_tim_001_hash($ids);
	return $out;
}
function hrm_lve_001_request_snapshot(array $x,&$error=null){
	$error=null;
	foreach(array('request_id','worker_id','employment_id','assignment_id','legal_entity_id','leave_id','requested_from','requested_to',
		'requested_units','unit_code','policy_set_sha256','schedule_sha256') as $k)if(!array_key_exists($k,$x)){
		$error='request_snapshot_field_missing';
		return false;
	}
	if((int)$x['request_id']<=0||(int)$x['worker_id']<=0||(int)$x['employment_id']<=0||(int)$x['assignment_id']<=0||(int)$x['legal_entity_id']<=0||
		(int)$x['leave_id']<=0||hrm_tim_001_date($x['requested_from'])===false||hrm_tim_001_date($x['requested_to'])===false||$x['requested_to']<$x['requested_from']||
		hrm_lve_001_allowed_unit($x['unit_code'])===false||!is_sha256_hex($x['policy_set_sha256'])||!is_sha256_hex($x['schedule_sha256'])){
		$error='request_snapshot_invalid';
		return false;
	}
	$u=hrm_lve_001_decimal($x['requested_units']);
	if($u===false||(float)$u<=0){
		$error='request_units_invalid';
		return false;
	}
	$p=$x;
	$p['requested_units']=$u;
	unset($p['doc_attachment'],$p['reason']);
	$p['request_snapshot_sha256']=hrm_tim_001_hash($p);
	return $p;
}
function hrm_lve_001_can_consume($available,$negative_limit,$units,&$error=null){$error=null;$a=(float)$available;$n=(float)$negative_limit;$u=(float)$units;if($n>0||$u<=0){$error='consumption_contract_invalid';return false;}return ($a-$u)>=($n-0.0000005);}
?>
