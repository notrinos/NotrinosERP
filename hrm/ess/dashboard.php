<?php
require_once(__DIR__.'/../../includes/value_helpers.inc');
$page_security='SA_HRM_ESS_VIEW_SELF';
$path_to_root='../..';
$help_context = 'Employee Self Service'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once(__DIR__.'/_common.inc');
page(_($help_context = 'Employee Self Service'));
$c=hrm_ess_002_require_self();
if(!$c){
	display_error(_('Your self-service identity or active assignment is ambiguous or unavailable.'));
	end_page();
	exit;
}
hrm_ess_002_emit_shell_start('dashboard');
echo '<p>'._('Your identity, Employment, Assignment and Legal Entity scope are resolved from the signed-in account. No employee identifier from the browser is trusted.')
	.'</p><div class="ess2-grid">';
if(current_user_has_access('SA_HRM_ESS_REQUEST_SELF_PROFILE_CHANGE'))hrm_ess_002_ui_card_link('self_profile_change.php',_('Profile change'),
	_('Ask HR to change your personal data.'));
hrm_ess_002_ui_card_link('time.php',_('Time'),_('Reviewed and approved time, and overtime requests.'));
hrm_ess_002_ui_card_link('leave.php',_('Leave'),_('Leave balances and requests.'));
hrm_ess_002_ui_card_link('benefits.php',_('Benefits'),_('Optional benefits you can elect.'));
if(function_exists('get_company_pref')&&version_compare((string)get_company_pref('version_id',true),'1.0.947','>='))hrm_ess_002_ui_card_link('talent.php',
	_('Skills & Certifications'),_('Your skills and certifications (read only).'));
if(current_user_has_access('SA_HRM_ESS_VIEW_PAY'))hrm_ess_002_ui_card_link('pay.php',_('Pay'),_('Your scoped payslip history.'));
if(current_user_has_access('SA_HRM_ESS_VIEW_DOCUMENTS'))hrm_ess_002_ui_card_link('documents.php',_('Documents'),_('Protected access to your workforce documents.'));
hrm_ess_002_ui_card_link('action_inbox.php',_('Action inbox'),_('Current approval notifications without sensitive payload expansion.'));
if(current_user_has_access('SA_HRM_ESS_VIEW_TEAM'))hrm_ess_002_ui_card_link('team.php',_('My team'),_('As-of direct/delegated team experience.'));
echo '</div>';
hrm_ess_002_emit_shell_end();
end_page();
?>