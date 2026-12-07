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
$page_security = 'SA_CREATEMODULES';
$path_to_root = '..';
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/packages.inc');

if ($_SERVER['REQUEST_METHOD'] != 'POST' && (!isset($_GET['legacy']) || $_GET['legacy'] != 'manage')) {
	header('Location: '.get_notrinos_store_url('extension'));
	exit;
}

if ($SysPrefs->use_popup_windows)
	$js = get_js_open_window(900, 500);

page(_($help_context = 'Manage Local/Manual Extensions'), false, false, '', $js);

include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/admin/db/company_db.inc');
include_once($path_to_root.'/admin/db/maintenance_db.inc');
include_once($path_to_root.'/includes/ui.inc');

simple_page_mode(true);

//---------------------------------------------------------------------------------------------

/**
 * Rebuild active hooks and application switcher model for current session.
 *
 * This ensures extension activation/deactivation in company setup is reflected
 * immediately in the sidebar application switcher without requiring re-login.
 *
 * @return void
 */
function refresh_current_session_application_switcher() {
	global $installed_extensions;

	if (!isset($_SESSION['App']))
		return;

	$selected_application_id = isset($_SESSION['App']->selected_application)
		? $_SESSION['App']->selected_application
		: '';

	install_hooks();
	$_SESSION['App']->init();

	// Update the signature so session.inc does not re-run init() on the
	// next page load before SysPrefs are available.
	$_SESSION['installed_extensions_signature'] = md5(serialize($installed_extensions));

	if ($selected_application_id != '' && $_SESSION['App']->get_application($selected_application_id))
		$_SESSION['App']->selected_application = $selected_application_id;
	else
		$_SESSION['App']->selected_application = user_startup_tab();
}

//---------------------------------------------------------------------------------------------

function local_extension($id) {
	global $next_extension_id, $Ajax, $path_to_root;

	$exts = get_company_extensions();
	$exts[$next_extension_id++] = array(
		'package' => $id,
		'name' => $id,
		'version' => '-',
		'available' => '',
		'type' => 'extension',
		'path' => 'modules/'.$id,
		'active' => false
	);

	$local_module_path = $path_to_root.'/modules/'.clean_file_name($id);
	$local_config_file = $local_module_path.'/_init/config';

	if (file_exists($local_config_file)) {
		$ctrl = get_control_file($local_config_file);
		if (key_exists('Name', $ctrl)) $exts[$next_extension_id-1]['name'] = $ctrl['Name'];
		if (key_exists('Version', $ctrl)) $exts[$next_extension_id-1]['version'] = $ctrl['Version'];
	}
	// A hooks.php that would redeclare a name already taken is not loaded: the extension is not installed.
	$local_extension = array('package' => $id, 'path' => 'modules/'.clean_file_name($id));
	$local_hook_file = \Notrinos\Core\Extension\ExtensionIsolation::admit($local_extension, $path_to_root);
	if ($local_hook_file !== null)
		include_once($local_hook_file);
	elseif (\Notrinos\Core\Extension\ExtensionIsolation::isRefused($id)) {
		$refused = \Notrinos\Core\Extension\ExtensionIsolation::refused();
		display_error(sprintf(_('Extension %s cannot be installed: %s.'), $id, implode('; ', $refused[$id])));
		return false;
	}

	$hooks_class = 'hooks_'.$id;
	if (class_exists($hooks_class, false)) {
		$hooks = new $hooks_class;
		$hooks->install_extension(false);
	}
	$Ajax->activate('ext_tbl'); // refresh settings display
	if (!update_extensions($exts))
		return false;
	return true;
}

function handle_delete($id) {
	global $path_to_root;
	
	$extensions = get_company_extensions();
	$ext = $extensions[$id];
	if ($ext['version'] != '-') {
		if (!uninstall_package($ext['package']))
			return false;
	}
	else {
		$hooks_file = \Notrinos\Core\Extension\ExtensionIsolation::admit($ext, $path_to_root);
		if ($hooks_file !== null)
			include_once($hooks_file);
		$hooks_class = 'hooks_'.$ext['package'];
		if (class_exists($hooks_class)) {
			$hooks = new $hooks_class;
			$hooks->uninstall_extension(false);
		}
	}
	unset($extensions[$id]);
	if (update_extensions($extensions))
		display_notification(_("Selected extension has been successfully deleted"));
	
	return true;
}

//---------------------------------------------------------------------------------------------
//
// Display list of all extensions - installed and available from repository
//
function display_extensions($mods) {
	global $installed_extensions;
	
	div_start('ext_tbl');
	start_table(TABLESTYLE);

	$th = array(_("Extension"), _("Installed"), _("Available"), _("Price"), _("Downloads"),  "", "");
	table_header($th);

	$k = 0;

	foreach($mods as $pkg_name => $ext) {
		$available = @$ext['available'];
		$installed = isset($ext['version']) ? $ext['version'] : '';
		$id = @$ext['local_id'];

		alt_table_row_color($k);

		label_cell($available ? get_package_view_str($pkg_name, $ext['name']) : $ext['name']);
		label_cell($id === null ? _('None') : (($installed && ($installed != '-' || $installed != '')) ? $installed : _('Unknown')));
		label_cell($available ? $available : _('Unknown'));
		label_cell(get_package_price_label($ext, '-'));
		label_cell(get_package_download_count_label($ext, '-'));

		if (!$available && $ext['type'] == 'extension')	{// third-party plugin
			if (!$installed)
				button_cell('Local'.$ext['package'], _("Install"), _('Install third-party extension.'), ICON_DOWN);
			else
				label_cell('');
		}
		elseif (check_pkg_upgrade($installed, $available)) // outdated or not installed extension in repo
			button_cell('Update'.$pkg_name, $installed ? _('Update') : _('Install'), _('Upload and install latest extension package'), ICON_DOWN);
		else
			label_cell('');

		if ($id !== null) {
			delete_button_cell('Delete'.$id, _('Delete'));
			submit_js_confirm('Delete'.$id, 
				sprintf(_("You are about to remove package \'%s\'.\nDo you want to continue ?"), $ext['name']));
		}
		else
			label_cell('');

		end_row();
	}

	end_table(1);

	submit_center_first('Refresh', _("Update"), '', null);

	div_end();
}

//---------------------------------------------------------------------------------
//
// Get all installed extensions and display
// with current status stored in company directory.
//
function company_extensions($id) {
	start_table(TABLESTYLE);
	
	$th = array(_("Extension"), _("Version"), _("Path"), _("Active"));
	
	$mods = get_company_extensions();
	$exts = get_company_extensions($id);
	foreach($mods as $key => $ins) {
		foreach($exts as $ext)
			if ($ext['name'] == $ins['name']) {
				$mods[$key]['active'] = @$ext['active'];
				continue 2;
			}
	}
	$mods = array_natsort($mods, null, 'name');
	table_header($th);
	$k = 0;
	foreach($mods as $i => $mod) {
		if ($mod['type'] != 'extension')
			continue;
		alt_table_row_color($k);
		label_cell($mod['name']);
		label_cell($mod['version']);
		label_cell($mod['path']);
		check_cells(null, 'Active'.$i, @$mod['active'] ? 1:0, false, false, "align='center'");

		end_row();
	}

	end_table(1);
	submit_center('Refresh', _('Update'), true, false, 'default');
}

//---------------------------------------------------------------------------------------------

if ($Mode == 'Delete') {
	handle_delete($selected_id);
	$Mode = 'RESET';
}

if (get_post('Refresh')) {
	$comp = get_post('extset');
	$exts = get_company_extensions($comp);

	$result = true;
	foreach($exts as $i => $ext) {
		if ($ext['package'] && ($ext['active'] ^ check_value('Active'.$i))) {
			if (check_value('Active'.$i) && !check_src_ext_version($ext['version'])) {
				display_warning(sprintf(_("Package '%s' is incompatible with current application version and cannot be activated.\n")._('Check the App Store for a newer package version.'), $ext['name']));
				continue;
			}
			$activated = activate_hooks($ext['package'], $comp, !$ext['active']);	// change active state

			if ($activated !== null)
				$result &= $activated;
			if ($activated || ($activated === null))
				$exts[$i]['active'] = check_value('Active'.$i);
		}
	}
	write_extensions($exts, get_post('extset'));
	if (get_post('extset') == user_company()) {
		$installed_extensions = $exts;
		refresh_current_session_application_switcher();
	}
	
	if(!$result) {
		display_error(_('Status change for some extensions failed.'));
		$Ajax->activate('ext_tbl'); // refresh settings display
	}
	else
		display_notification(_('Current active extensions set has been saved.'));
}

if ($id = find_submit('Update', false))
	install_extension($id);
if ($id = find_submit('Local', false))
	local_extension($id);

if ($Mode == 'RESET') {
	$selected_id = -1;
	unset($_POST);
}

//---------------------------------------------------------------------------------------------

start_form(true);
if (list_updated('extset'))
	$Ajax->activate('_page_body');

$set = get_post('extset', -1);

echo '<center>' . _('Extensions:') . '&nbsp;&nbsp;';
echo extset_list('extset', null, true);
echo '</center><br>';

display_note(_('Remote catalog browsing and repository installs now live in Notrinos Store. Use this page for local/manual extension activation and deletion.'), 0, 1);
foreach (\Notrinos\Core\Extension\ExtensionIsolation::refused() as $refused_package => $refused_reasons)
	display_warning(sprintf(_('Extension %s is not loaded because its hooks.php would redeclare a name: %s.'),
		$refused_package, implode('; ', $refused_reasons)));

if ($set == -1) {
	$mods = get_local_extensions_list('extension');
	if (!$mods)
		display_note(_('No optional extension module is currently available.'));
	else
		display_extensions($mods);
}
else 
	company_extensions($set);

end_form();
end_page();
