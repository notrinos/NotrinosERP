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
$page_security = 'SA_USERS';
$path_to_root = '..';
$help_context = 'Setup'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');

page(_($help_context = 'Users'));

include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/ui.inc');

include_once($path_to_root.'/admin/db/users_db.inc');

simple_page_mode(true);

//-------------------------------------------------------------------------------------------------

function can_process($new) {

	if (strlen($_POST['login_id']) < 4) {
		display_error( _('The user login entered must be at least 4 characters long.'));
		set_focus('login_id');
		return false;
	}
	$password = get_post('password');
	if ($new || $password !== '') {
		if (!is_string($password) || strlen($password) < 4) {
			display_error( _('The password entered must be at least 4 characters long.'));
			set_focus('password');
			return false;
		}
		$storage_error = password_storage_error($password);
		if ($storage_error !== '') {
			display_error($storage_error);
			set_focus('password');
			return false;
		}
		if (strstr($password, $_POST['login_id']) != false) {
			display_error( _('The password cannot contain the user login.'));
			set_focus('password');
			return false;
		}
	}
	if($new && key_in_foreign_table($_POST['login_id'], 'users', 'login_id')) {
		display_error(_('Duplicated Login ID found. Please select another Login ID'));
		set_focus('login_id');
		return false;
	}

	return true;
}

/**
 * Render and process the user-specific active-status control.
 *
 * Status mutation uses the authenticated-session revocation boundary instead
 * of the generic record helper used by non-security tables.
 *
 * @param int $id
 * @param bool $value
 * @return void
 */
function user_inactive_control_cell($id, $value) {
	$name = 'Inactive'.$id;
	$value = $value ? 1 : 0;
	if (check_value('show_inactive')) {
		if (isset($_POST['LInact'][$id])
			&& (get_post('_Inactive'.$id.'_update') || get_post('Update'))
			&& check_value('Inactive'.$id) != $value) {
			if (update_user_inactive($id, !$value))
				$value = !$value;
			else
				display_error(_('The user status could not be updated securely.'));
		}
		echo '<td align="center">'.checkbox(null, $name, $value, true, '')
			.hidden("LInact[$id]", $value, false).'</td>';
	}
}

//-------------------------------------------------------------------------------------------------

if (($Mode=='ADD_ITEM' || $Mode=='UPDATE_ITEM') && check_csrf_token()) {

	$is_new_user = $selected_id == -1;
	if (can_process($is_new_user)) {
		if ($is_new_user !== ($Mode == 'ADD_ITEM')) {
			display_error(_('The selected user does not match the requested action. Please reload the page.'));
		}
		elseif (!$is_new_user) {
			$updated = update_user_prefs($selected_id, get_post(array('login_id', 'real_name', 'phone', 'email', 'role_id', 'language', 'print_profile', 'rep_popup' => 0, 'pos')));

			if ($updated && get_post('password') !== '')
				$updated = administrator_reset_user_password(user_company(), $selected_id, $_POST['login_id'], $_POST['password']) !== false;

			if ($updated) {
				display_notification_centered(_('The selected user has been updated.'));
				$Mode = 'RESET';
			}
			else
				display_error(_('The selected user could not be updated securely. No further changes were attempted.'));
		} 
		else {
			add_user($_POST['login_id'], $_POST['real_name'], password_hash($_POST['password'], PASSWORD_DEFAULT), $_POST['phone'], $_POST['email'], $_POST['role_id'], $_POST['language'], $_POST['print_profile'], check_value('rep_popup'), $_POST['pos']);
			$id = db_insert_id();
			// use current user display preferences as start point for new user
			$prefs = $_SESSION['wa_current_user']->prefs->get_all();
			
			// ... but not where the administrator starts: a new user starts on the start page of the role
			$prefs['startup_tab'] = '';

			update_user_prefs($id, array_merge($prefs, get_post(array('print_profile', 'rep_popup' => 0, 'language'))));

			display_notification_centered(_('A new user has been added.'));
			$Mode = 'RESET';
		}
	}
}

//-------------------------------------------------------------------------------------------------

if ($Mode == 'Delete' && check_csrf_token()) {
	$cancel_delete = 0;
	if (key_in_foreign_table($selected_id, 'audit_trail', 'user')) {
		$cancel_delete = 1;
		display_error(_('Cannot delete this user because entries are associated with this user.'));
	}
	elseif (key_in_foreign_table($selected_id, 'user_federation_external_subject_links', 'user_id')) {
		$cancel_delete = 1;
		display_error(_('Cannot delete this user because the user has or had a Federated login link. Make the user inactive instead.'));
	}
	if ($cancel_delete == 0) {
		if (delete_user($selected_id))
			display_notification_centered(_('User has been deleted.'));
		else
			display_error(_('The user could not be deleted securely.'));
	}
	$Mode = 'RESET';
}

//-------------------------------------------------------------------------------------------------

if ($Mode == 'RESET') {
	$selected_id = -1;
	$sav = get_post('show_inactive', null);
	unset($_POST);	// clean all input fields
	$_POST['show_inactive'] = $sav;
}

$result = get_users(check_value('show_inactive'));
start_form();
start_table(TABLESTYLE);

$th = array(_('User login ID'), _('Full Name'), _('Phone'), _('E-mail'), _('Last Visit'), _('Access Level'), '', '');

inactive_control_column($th);
table_header($th);	

$k = 0; //row colour counter

while ($myrow = db_fetch($result)) {

	alt_table_row_color($k);

	$time_format = (user_date_format() == 0 ? 'h:i a' : 'H:i');
	
	if(empty($myrow['last_visit_date']))
		$last_visit_date = '';
	else
		$last_visit_date = sql2date($myrow['last_visit_date']).' '.date($time_format, strtotime($myrow['last_visit_date']));

	/*The security_headings array is defined in config.php */
	$not_me = strcasecmp($myrow['login_id'], $_SESSION['wa_current_user']->username);

	label_cell($myrow['login_id']);
	label_cell($myrow['real_name']);
	label_cell($myrow['phone']);
	email_cell($myrow['email']);
	label_cell($last_visit_date, 'nowrap');
	label_cell($myrow['role']);
	
	if ($not_me)
		user_inactive_control_cell($myrow['id'], $myrow['inactive']);
	elseif (check_value('show_inactive'))
		label_cell('');

	edit_button_cell('Edit'.$myrow['id'], _('Edit'));
	if ($not_me)
		delete_button_cell('Delete'.$myrow['id'], _('Delete'));
	else
		label_cell('');
	end_row();
}

inactive_control_row($th);
end_table(1);

//-------------------------------------------------------------------------------------------------

start_outer_table();

table_section(1);

$_POST['email'] = '';
if ($selected_id != -1) {
	if ($Mode == 'Edit') {
		//editing an existing User
		$myrow = get_user($selected_id);

		$_POST['id'] = $myrow['id'];
		$_POST['login_id'] = $myrow['login_id'];
		$_POST['real_name'] = $myrow['real_name'];
		$_POST['phone'] = $myrow['phone'];
		$_POST['email'] = $myrow['email'];
		$_POST['role_id'] = $myrow['role_id'];
		$_POST['language'] = $myrow['language'];
		$_POST['print_profile'] = $myrow['print_profile'];
		$_POST['rep_popup'] = $myrow['rep_popup'];
		$_POST['pos'] = $myrow['pos'];
	}
	hidden('selected_id', $selected_id);
	hidden('login_id');
	
	label_row(_('User login ID:'), $_POST['login_id']);
} 
else { //end of if $selected_id only do the else when a new record is being entered
	text_row(_('User Login:'), 'login_id',  null, 22, 20);
	$_POST['language'] = user_language();
	$_POST['print_profile'] = user_print_profile();
	$_POST['rep_popup'] = user_rep_popup();
	$_POST['pos'] = user_pos();
}
$_POST['password'] = '';
password_row(_('Password:'), 'password', $_POST['password']);

if ($selected_id != -1)
	table_section_title(_('Enter a new password to change, leave empty to keep current.'));

text_row_ex(_('Full Name').':', 'real_name',  50);
text_row_ex(_('Telephone No.:'), 'phone', 30);
email_row_ex(_('Email Address:'), 'email', 50);

table_section(2);

security_roles_list_row(_('Access Level:'), 'role_id', null); 
languages_list_row(_('Language:'), 'language', null);
pos_list_row(_("User's POS"). ':', 'pos', null);
print_profiles_list_row(_('Printing profile').':', 'print_profile', null, _('Browser printing support'));
check_row(_('Use popup window for reports:'), 'rep_popup', $_POST['rep_popup'], false, _('Set this option to on if your browser directly supports pdf files'));

end_outer_table(1);

submit_add_or_update_center($selected_id == -1, '', 'both');

end_form();
end_page();
