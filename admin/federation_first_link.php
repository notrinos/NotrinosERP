<?php
/**********************************************************************
    PAY-SEC-004 explicit first-link administration page.
***********************************************************************/
$page_security = 'SA_USERS';
$path_to_root = '..';
$help_context = 'Setup'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/identity/federation_first_link_administration.inc');

page(_($help_context = 'Federated Identity Links'));

$decision_value = get_post('verifier_decision_id', '');
$user_value = get_post('federation_user_id', '');

if (isset($_POST['CreateFederationLink']) && check_csrf_token()) {
    $request = federation_first_link_administration_request($decision_value, $user_value);
    if ($request === false) {
        display_error(_('Enter a valid numeric link request ID and explicitly select one active local user.'));
    } else {
        $result = federation_first_link_administration_create(
            user_company(),
            $request['verifier_decision_id'],
            $request['user_id']
        );
        if (is_array($result) && isset($result['external_subject_link_id'])) {
            display_notification_centered(
                _('The explicit federated identity link has been created. The user must start Federated login again; this page does not create or adopt a login session.')
            );
            $decision_value = '';
            $user_value = '';
        } else {
            display_error(_('The federated identity link could not be created. The request may have expired or been used before, this user or this provider account may already be linked, or the user or role is inactive. Ask the user to start Federated login again for a new request ID.'));
        }
    }
}

$links = new \Notrinos\Security\FederatedLoginLinks(user_company());
$remove_link_id = find_submit('RemoveFederationLink');
if ($remove_link_id > 0 && check_csrf_token()) {
    try {
        display_notification(sprintf(_('The link has been removed. Sessions ended: %d. The user can still sign in with a password.'), $links->remove($remove_link_id)));
    } catch (RuntimeException $problem) {
        display_error(htmlspecialchars($problem->getMessage(), ENT_QUOTES));
    }
}

start_form();
start_table(TABLESTYLE2);
table_section_title(_('Explicit first-link creation'));
text_row(_('Link request ID:'), 'verifier_decision_id', $decision_value, 20, 20);

$options = federation_first_link_administration_user_options();
echo '<tr><td class="label">'._('Local user:').'</td><td>';
if (is_array($options) && count($options) > 0) {
    echo array_selector('federation_user_id', $user_value, $options, array(
        'spec_option'=>_('Select active local user'),
        'spec_id'=>'',
        'async'=>false
    ));
} else {
    echo htmlspecialchars(_('No active local users are available.'));
}
echo '</td></tr>';

label_row(_('Linking policy:'), _('Use only the numeric request shown to the federated user and explicitly select the intended existing local account. Do not infer or match accounts by email, display name, login profile claim, or other identity-provider profile data.'));
end_table(1);
if (is_array($options) && count($options) > 0)
    submit_center('CreateFederationLink', _('Create explicit federation link'), true, '', 'default');

display_heading(_('Linked users'));
start_table(TABLESTYLE);
table_header(array(_('User login'), _('Full Name'), _('Provider'), _('Linked'), _('Last sign-in'), _('Status'), ''));
$row_color = 0;
$linked_users = $links->all();
foreach ($linked_users as $link) {
    alt_table_row_color($row_color);
    label_cell(htmlspecialchars($link['login_id'], ENT_QUOTES, 'UTF-8', false));
    label_cell(htmlspecialchars($link['real_name'], ENT_QUOTES, 'UTF-8', false));
    label_cell(htmlspecialchars($link['provider'], ENT_QUOTES));
    label_cell($link['linked_at'].' UTC');
    label_cell($link['last_sign_in'] === null ? _('Never') : $link['last_sign_in'].' UTC');
    label_cell($link['active'] ? _('Active') : sprintf(_('Removed %s UTC'), $link['removed_at']));
    if ($link['active']) {
        $remove_button = 'RemoveFederationLink'.$link['id'];
        submit_cells($remove_button, _('Remove'), '', _('Remove this link and end its sessions'), false);
        submit_js_confirm($remove_button, _('Remove this link? Sessions opened with it end at once.'));
    } else
        label_cell('');
    end_row();
}
if (!$linked_users)
    label_row('', _('No user is linked yet.'), "colspan='7'");
end_table(1);
end_form();

end_page();
