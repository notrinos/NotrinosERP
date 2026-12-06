<?php
/** Shared HRM-ESS-002 browser-route policy. */
require_once(__DIR__.'/../../includes/value_helpers.inc');
include_once($path_to_root.'/hrm/includes/hrm_self_service_contract.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_self_service_context_db.inc');
function hrm_ess_002_route_headers(){if(headers_sent())return;header('Cache-Control: private, no-store, max-age=0');header('Pragma: no-cache');header('Referrer-Policy: no-referrer');header('X-Content-Type-Options: nosniff');header('X-Frame-Options: DENY');}
function hrm_ess_002_route_post_valid(){return (isset($_SERVER['REQUEST_METHOD'])?$_SERVER['REQUEST_METHOD']:'')==='POST'&&function_exists('check_csrf_token')&&check_csrf_token();}
function hrm_ess_002_h($s){return htmlspecialchars((string)$s,ENT_QUOTES,'UTF-8');}
function hrm_ess_002_dir(){return isset($_SESSION['language']->dir)&&$_SESSION['language']->dir==='rtl'?'rtl':'ltr';}
function hrm_ess_002_require_self(){if(!current_user_has_access('SA_HRM_ESS_VIEW_SELF'))return false;return get_hrm_ess_002_current_self_context();}
/**
 * Start the body of an Employee Self Service page: the ESS section navigation and the ESS content area.
 *
 * The page renderer prints the page title, the skip link and the main region, as on every other page.
 *
 * @param string $active Key of the page being shown (dashboard, time, leave, benefits, pay, documents, inbox, team,
 *                       proxy); an empty string marks no link as current.
 * @return void
 */
function hrm_ess_002_emit_shell_start($active='dashboard'){
	hrm_ess_002_route_headers();
	$links=array('dashboard'=>array(_('Home'),'dashboard.php','SA_HRM_ESS_VIEW_SELF'),'time'=>array(_('Time'),'time.php','SA_HRM_ESS_VIEW_SELF'),
		'leave'=>array(_('Leave'),'leave.php','SA_HRM_ESS_VIEW_SELF'),'benefits'=>array(_('Benefits'),'benefits.php','SA_HRM_ESS_VIEW_SELF'),
		'pay'=>array(_('Pay'),'pay.php','SA_HRM_ESS_VIEW_PAY'),'documents'=>array(_('Documents'),'documents.php','SA_HRM_ESS_VIEW_DOCUMENTS'),
		'inbox'=>array(_('Action inbox'),'action_inbox.php','SA_HRM_ESS_VIEW_SELF'),'team'=>array(_('My team'),'team.php','SA_HRM_ESS_VIEW_TEAM'),
		'proxy'=>array(_('Delegation'),'delegation.php','SA_HRM_ESS_MANAGE_PROXY'));
	$allowed=array();
	foreach($links as $k=>$v){
		if(current_user_has_access($v[2]))$allowed[$k]=array($v[0],$v[1]);
	}
	section_navigation($allowed,$active,_('Employee self service'));
	echo '<div class="ess2-shell" dir="'.hrm_ess_002_dir().'">';
}

/**
 * Close the ESS content area opened by hrm_ess_002_emit_shell_start().
 *
 * @return void
 */
function hrm_ess_002_emit_shell_end(){echo '</div>';}
?>
