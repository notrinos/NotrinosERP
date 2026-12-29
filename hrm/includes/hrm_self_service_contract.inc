<?php
/** HRM-ESS-002 experience/orchestration contract. No upstream workforce authority is duplicated here. */
if (!defined('HRM_ESS_002_CONTRACT_VERSION')) define('HRM_ESS_002_CONTRACT_VERSION', '1.0.1');
if (!defined('HRM_ESS_002_FINAL_DB_VERSION')) define('HRM_ESS_002_FINAL_DB_VERSION', '1.0.758');
if (!defined('HRM_ESS_002_SOURCE_CUSTODY_VERSION')) define('HRM_ESS_002_SOURCE_CUSTODY_VERSION', '1.0.451');
if (!defined('HRM_ESS_002_BUILD')) define('HRM_ESS_002_BUILD', 'hrm-ess-002-completion-v1-20260923');
function hrm_ess_002_domains(){return array('requests','time','leave','benefits','pay','documents','team','notifications');}
function hrm_ess_002_proxy_capabilities(){return array('team_view','team_request_review','team_time_approve','team_leave_approve','team_benefit_review');}
function hrm_ess_002_capability_valid($c){return is_string($c)&&in_array($c,hrm_ess_002_proxy_capabilities(),true);}
/** Return a localized label for an allowed narrowed delegation capability. */
function hrm_ess_002_capability_label($capability){$labels=array('team_view'=>_('View team'),'team_request_review'=>_('Review team requests'),'team_time_approve'=>_('Approve team time'),'team_leave_approve'=>_('Approve team leave'),'team_benefit_review'=>_('Review team benefits'));return isset($labels[$capability])?$labels[$capability]:_('Unknown capability');}
function hrm_ess_002_sha256($v){return is_string($v)&&preg_match('/^[a-f0-9]{64}$/D',strtolower($v))===1?strtolower($v):false;}
function hrm_ess_002_token($v,$max=64){$v=trim((string)$v);return $v!==''&&strlen($v)<=$max&&preg_match('/^[A-Za-z0-9_.:\/-]+$/D',$v)===1?$v:false;}
function hrm_ess_002_date($d){$d=trim((string)$d);if(preg_match('/^(\d{4})-(\d{2})-(\d{2})$/D',$d,$m)!==1||!checkdate((int)$m[2],(int)$m[3],(int)$m[1]))return false;return $d;}
function hrm_ess_002_today(){if(function_exists('Today')&&function_exists('date2sql')){$d=date2sql(Today());if(hrm_ess_002_date($d)!==false)return $d;}return date('Y-m-d');}
/** Check the fixed-size token format before looking up a durable replay receipt. */
function hrm_ess_002_action_nonce_format_valid($nonce){return is_string($nonce)&&preg_match('/^[a-f0-9]{48}$/D',$nonce)===1;}
/** Generate strong nonce bytes on supported PHP versions without a weak fallback. */
function hrm_ess_002_random_bytes($length){
	$length=(int)$length;
	if($length<=0)return false;
	$bytes=false;
	if(function_exists('random_bytes')){
		try{
			$bytes=random_bytes($length);
		}catch(Exception $e){
			$bytes=false;
		}
	}
	if($bytes===false&&function_exists('openssl_random_pseudo_bytes')){
		$strong=false;
		$bytes=openssl_random_pseudo_bytes($length,$strong);
		if(!$strong)$bytes=false;
	}
	return is_string($bytes)&&strlen($bytes)===$length?$bytes:false;
}
function hrm_ess_002_issue_action_nonce($scope){
	$scope=hrm_ess_002_token($scope,32);
	if($scope===false)return false;
	if(!isset($_SESSION['hrm_ess_002_action_nonces'])||!is_array($_SESSION['hrm_ess_002_action_nonces']))$_SESSION['hrm_ess_002_action_nonces']=array();
	if(!isset($_SESSION['hrm_ess_002_action_nonces'][$scope])||!is_array($_SESSION['hrm_ess_002_action_nonces'][$scope]))$_SESSION['hrm_ess_002_action_nonces'][$scope]=array();
	$bytes=hrm_ess_002_random_bytes(24);
	if($bytes===false)return false;
	$n=bin2hex($bytes);
	array_unshift($_SESSION['hrm_ess_002_action_nonces'][$scope],$n);
	$_SESSION['hrm_ess_002_action_nonces'][$scope]=array_slice(array_values(array_unique($_SESSION['hrm_ess_002_action_nonces'][$scope])),
		0,5);
	return $n;
}
function hrm_ess_002_validate_action_nonce($scope,$nonce){
	$scope=hrm_ess_002_token($scope,32);
	$nonce=hrm_ess_002_token($nonce,64);
	if($scope===false||$nonce===false||empty($_SESSION['hrm_ess_002_action_nonces'][$scope])||!is_array($_SESSION['hrm_ess_002_action_nonces'][$scope]))return false;
	foreach($_SESSION['hrm_ess_002_action_nonces'][$scope] as $known)if(is_string($known)&&hash_equals($known,$nonce))return true;
	return false;
}
function hrm_ess_002_consume_action_nonce($scope,$nonce){if(!hrm_ess_002_validate_action_nonce($scope,$nonce))return false;$known=&$_SESSION['hrm_ess_002_action_nonces'][$scope];$known=array_values(array_filter($known,function($v)use($nonce){return !is_string($v)||!hash_equals($v,$nonce);}));return true;}
function hrm_ess_002_actor_id(){if(!isset($_SESSION['wa_current_user']))return 0;$u=$_SESSION['wa_current_user'];if(isset($u->user)&&is_numeric($u->user))return (int)$u->user;if(isset($u->id)&&is_numeric($u->id))return (int)$u->id;return 0;}
/** Map internal error tokens to safe, localized employee-facing text. */
function hrm_ess_002_safe_error($error){
	$error=is_string($error)?$error:'';
	if(strncmp($error,'leave_overlap:',14)===0)return substr($error,14);
	if($error==='insufficient_governed_leave_balance')return _('You do not have enough leave left for these dates. Check your balance or request fewer days.');
	if($error==='policy_ambiguous')return _('More than one leave policy applies. Ask HR to check the policies for these dates.');
	if($error==='leave_no_scheduled_days')return _('You are not scheduled to work on any of these days.');
	if(strpos($error,'unauthorized')!==false||strpos($error,'scope_denied')!==false||strpos($error,'authority_denied')!==false)return _('You are not authorized to complete this action in the current scope.');
	if(strpos($error,'stale')!==false||strpos($error,'missing')!==false||strpos($error,'ambiguous')!==false||strpos($error,'state_invalid')!==false||strpos($error,
		'not_pending')!==false)return _('The record or approval state changed. Reload and review it before trying again.');
	if(strpos($error,'invalid')!==false||strpos($error,'mismatch')!==false||strpos($error,'window')!==false)return _('Some required details are invalid. Check the form and try again.');
	if(strpos($error,'workflow')!==false||strpos($error,'approval')!==false||strpos($error,'insert_failed')!==false||strpos($error,
		'execution')!==false)return _('The approval workflow could not complete this action. Contact HR support if the problem persists.');
	return _('This action could not be completed. Try again or contact HR support.');
}
?>
