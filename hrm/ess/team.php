<?php
require_once(__DIR__.'/../../includes/value_helpers.inc');
$page_security='SA_HRM_ESS_VIEW_TEAM';
$path_to_root='../..';
$help_context = 'Employee Self Service'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once(__DIR__.'/_common.inc');
page(_($help_context = 'My Team'));
$as_of=hrm_ess_002_today();
$rows=get_hrm_ess_002_current_manager_scope($as_of,'team_view');
hrm_ess_002_emit_shell_start('team');
echo '<p>'._('Team access is evaluated for the current effective date. Direct and delegated membership is resolved from effective-dated Assignment reporting relationships; historical or future manager scope is not accepted by this interactive route. Delegated rows require an explicit unrevoked capability for the same Legal Entity.')
	.'</p>';
hrm_ess_002_ui_table(_('Scoped team'),array(_('Worker'),_('Assignment'),_('Legal Entity'),_('Scope')),is_array($rows)?$rows:array(),
	array('worker_id','assignment_id','legal_entity_id','scope_origin'));
if(version_compare((string)get_company_pref('version_id',true),'1.0.950','>=')&&current_user_has_access('SA_HRM_ESS_VIEW_TEAM'))echo '<p><a href="team_talent.php">'
	._('View scoped team skills & certifications').'</a></p>';
if(current_user_has_access('SA_HRM_ESS_APPROVE_TEAM'))echo '<p><a href="team_approvals.php">'._('Open scoped team approvals')
	.'</a></p>';
hrm_ess_002_emit_shell_end();
end_page();
?>