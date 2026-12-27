<?php
require_once(__DIR__.'/../../includes/value_helpers.inc');
$page_security='SA_HRM_ESS_VIEW_SELF';
$path_to_root='../..';
include($path_to_root.'/includes/session.inc');
include_once(__DIR__.'/_common.inc');
page(_($help_context = 'My Leave'));
$c=hrm_ess_002_require_self();
if(!$c){
	display_error(_('Self scope unavailable.'));
	end_page();
	exit;
}
$msg=null;
$err=false;
if(isset($_POST['ess2_leave'])){
	if(!hrm_ess_002_route_post_valid()){
		$msg=_('The request was rejected by CSRF protection.');
		$err=true;
	}else{
		$e=null;
		$res=hrm_ess_002_submit_leave((int)$_POST['leave_id'],$_POST['from_date'],$_POST['to_date'],(isset($_POST['half_day'])?$_POST['half_day']:'0'),
			(isset($_POST['reason'])?$_POST['reason']:''),(isset($_POST['request_nonce'])?$_POST['request_nonce']:''),$e);
		$msg=$res===false?hrm_ess_002_safe_error($e):_('Leave request submitted for approval.');
		$err=$res===false;
	}
}
$bal=hrm_ess_002_self_leave();
$req=hrm_ess_002_self_leave_requests();
hrm_ess_002_emit_shell_start('leave');
if($msg)hrm_ess_002_ui_status($msg,$err);
hrm_ess_002_ui_table(_('Leave balances'),array(_('Leave type'),_('Available'),_('Reserved'),_('Consumed'),_('Unit')),
	is_array($bal)?$bal:array(),array('leave_name','available_units','reserved_units','consumed_units','unit_code'));
hrm_ess_002_ui_table(_('Leave requests'),array(_('From'),_('To'),_('Days'),_('Status')),is_array($req)?$req:array(),array('from_date',
	'to_date','days','status'));
if(current_user_has_access('SA_HRM_ESS_REQUEST_LEAVE')){
	$n=hrm_ess_002_issue_action_nonce('leave');
	$options='<option value="">'._('Select a leave type').'</option>';
	foreach(hrm_ess_002_leave_types() as $leave_id=>$leave_name)
		$options.='<option value="'.$leave_id.'">'.hrm_ess_002_h($leave_name).'</option>';
	echo '<h2>'._('Request leave').'</h2><form class="ess2-form" method="post"><input type="hidden" name="_token" value="'.hrm_ess_002_h(ensure_csrf_token())
		.'"><input type="hidden" name="request_nonce" value="'.hrm_ess_002_h($n).'"><label>'._('Leave type').'<select name="leave_id" required>'.$options.'</select></label><label>'
		._('From').'<input type="date" name="from_date" required></label><label>'._('To').'<input type="date" name="to_date" required></label><label>'
		._('Day portion').'<select name="half_day"><option value="0">'._('Full day').'</option><option value="1">'._('First half')
		.'</option><option value="2">'._('Second half').'</option></select></label><label>'._('Reason').'<textarea name="reason" maxlength="1000"></textarea></label><button name="ess2_leave" value="1">'
		._('Submit leave request').'</button></form>';
}
hrm_ess_002_emit_shell_end();
end_page();
?>