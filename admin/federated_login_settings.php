<?php
/**********************************************************************
	Copyright (C) NotrinosERP.
	Released under the terms of the GNU General Public License, GPL,
	as published by the Free Software Foundation, either version 3
	of the License, or (at your option) any later version.
	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
	See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/
// Sign-in with Google or another OpenID Connect provider for this company: save, test, turn on and off.
$page_security = 'SA_USERS';
$path_to_root = '..';
$help_context = 'Setup'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');

page(_($help_context = 'Federated Login Settings'));

include_once($path_to_root.'/includes/ui.inc');

use Notrinos\Security\FederatedLoginSettings;

// session.inc encodes every request value for HTML, which would change a client secret with a special character.
$typed = fn($name) => isset($_POST[$name]) && is_string($_POST[$name]) ? htmlspecialchars_decode($_POST[$name], ENT_QUOTES) : '';
$base_path = substr((string)$_SERVER['SCRIPT_NAME'], 0, -strlen('/admin/federated_login_settings.php'));
$tests = array();
try {
	$login = new FederatedLoginSettings(user_company());
	if (isset($_POST['SaveFederatedLogin']) && check_csrf_token()) {
		$login->save($typed('provider'), $typed('issuer'), $typed('callback'),
			$typed('client_id'), $typed('client_secret'), $base_path);
		display_notification(_('The settings have been saved. Choose Test Connection next.'));
		unset($_POST['provider'], $_POST['issuer'], $_POST['callback'], $_POST['client_id']);
	} elseif (isset($_POST['TestFederatedLogin']) && check_csrf_token()) {
		$tests = $login->test($base_path, session_transport_is_https());
	} elseif (isset($_POST['TurnOnFederatedLogin']) && check_csrf_token()) {
		$login->turnOn($base_path);
		display_notification(_('Federated login is on. Each user must still be linked once in Federated Identity Links.'));
	} elseif (isset($_POST['TurnOffFederatedLogin']) && check_csrf_token()) {
		display_notification(sprintf(_('Federated login is off. Sessions ended: %d. Users sign in with their password.'), $login->turnOff()));
	}
} catch (RuntimeException $problem) {
	display_error(htmlspecialchars($problem->getMessage(), ENT_QUOTES));
}
unset($_POST['client_secret']);
if (!isset($login)) {
	end_page();
	exit;
}

$state = $login->state();
$settings = $state['settings'];
$proposed = FederatedLoginSettings::callbackAddress(isset($_SERVER['HTTP_HOST']) ? (string)$_SERVER['HTTP_HOST'] : '', $base_path);

if ($tests) {
	display_heading(_('Test result'));
	start_table(TABLESTYLE, "width='60%'");
	table_header(array(_('Result'), _('Check')));
	$k = 0;
	foreach ($tests as $test) {
		alt_table_row_color($k);
		label_cell($test['ok'] === null ? _('Not checked') : ($test['ok'] ? _('OK') : _('Problem')));
		label_cell(htmlspecialchars($test['text'], ENT_QUOTES));
		end_row();
	}
	end_table(1);
}

start_form();

start_table(TABLESTYLE2);
table_section_title(_('Status'));
label_row(_('Federated login:'), $state['on'] ? ($state['complete'] ? _('On') : _('On, but the settings are not complete. Nobody can use it.'))
	: ($state['complete'] ? _('Off') : _('Not set up')));
if ($state['complete'])
	label_row(_('Signing keys of the provider checked:'), gmdate('Y-m-d H:i', $settings['keys_checked_at']).' UTC');

table_section_title(_('Identity provider'));
array_selector_row(_('Provider:'), 'provider', get_post('provider', $settings === null ? FederatedLoginSettings::GOOGLE : $settings['provider']),
	array(FederatedLoginSettings::GOOGLE => 'Google', FederatedLoginSettings::OTHER => _('Other OpenID Connect provider')));
text_row(_('Issuer, only for another provider:'), 'issuer', get_post('issuer', $settings !== null && $settings['provider'] === FederatedLoginSettings::OTHER
	? htmlspecialchars($settings['issuer'], ENT_QUOTES) : ''), 60, 255);

table_section_title(_('Callback address'));
text_row(_('Copy to the provider:'), 'callback', get_post('callback', htmlspecialchars($settings === null ? $proposed : $settings['callback'], ENT_QUOTES)), 60, 512);
if ($settings !== null && $proposed !== '' && $proposed !== $settings['callback'])
	label_row('', sprintf(_('You opened this site as %s. The saved address must be the one your users open.'), htmlspecialchars($proposed, ENT_QUOTES)));

table_section_title(_('Client from the provider'));
text_row(_('Client ID:'), 'client_id', get_post('client_id', $settings === null ? '' : htmlspecialchars($settings['client_id'], ENT_QUOTES)), 60, 256);
password_row(_('Client secret:'), 'client_secret', '');
label_row('', $state['complete'] ? _('A secret is saved and is never shown. Leave the field empty to keep it.')
	: _('The secret is saved outside the web folder and is never shown again.'));
end_table(1);

submit_center_first('SaveFederatedLogin', _('Save'), _('Check the provider and save the settings'), 'default nonajax');
submit('TestFederatedLogin', _('Test Connection'), true, _('Check the saved settings without a sign-in'));
if ($state['on'])
	submit_center_last('TurnOffFederatedLogin', _('Turn off'), _('Turn Federated login off and end its sessions'));
else
	submit_center_last('TurnOnFederatedLogin', _('Turn on'), _('Let linked users sign in with this provider'));
if ($state['on'])
	submit_js_confirm('TurnOffFederatedLogin', _('Turn Federated login off? Users who signed in with it are signed out at once.'));

end_form();
end_page();
