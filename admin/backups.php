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
$page_security = 'SA_BACKUP';

$path_to_root = '..';
$help_context = 'Setup'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/admin/db/maintenance_db.inc');

/** Keep the session's HTML formatter out of SQL previews and binary downloads. */
function prepare_backup_response() {
	while (ob_get_level())
		ob_end_clean();
	header('Cache-Control: private, no-store, max-age=0');
	header('X-Content-Type-Options: nosniff');
}

if (!get_post('check_zip') && get_post('view')) {
	if (!get_post('backups'))
		display_error(_('Select backup file first.'));
	else {
		$filename = $SysPrefs->backup_dir().clean_file_name(get_post('backups'));
		if (in_ajax()) 
			$Ajax->popup($filename);
		else {
			prepare_backup_response();
			header('Content-type: text/plain');
			header('Content-Disposition: inline; filename='.basename($filename));

			if (substr($filename, -3, 3) == '.gz')
				header('Content-Encoding: gzip');
			if (str_ends_with(strtolower($filename), '.zip')) {
				$sql = db_unzip('', $filename);
				if ($sql === false) {
					http_response_code(422);
					exit(_('The ZIP backup could not be read.'));
				}
				header('Content-Length: '.strlen($sql));
				echo $sql;
			} else {
				header('Content-Length: '.filesize($filename));
				readfile($filename);
			}
			exit();
		}
	}
}

if (!get_post('check_zip') && get_post('download')) {
	if (get_post('backups')) {
		download_file($SysPrefs->backup_dir().clean_file_name(get_post('backups')));
		exit;
	}
	else
		display_error(_('Select backup file first.'));
}

page(_($help_context = 'Backup and Restore Database'));

check_paths();

function check_paths() {
	global $SysPrefs;

	if (!file_exists($SysPrefs->backup_dir())) {
		display_error (_('Backup paths have not been set correctly.')._('Please contact System Administrator.').'<br>'. _('cannot find backup directory').' - '.$SysPrefs->backup_dir().'<br>');
		end_page();
		exit;
	}
}

function generate_backup($conn, $ext='no', $comm='') {
	global $SysPrefs;

	$filename = db_backup($conn, $ext, $comm, $SysPrefs->backup_dir());
	if ($filename)
		display_notification(_('Backup successfully generated.').' '._('Filename').': '.$filename);
	else
		display_error(_('Database backup failed.'));

	return $filename;
}

function get_backup_file_combo() {
	global $path_to_root, $Ajax, $SysPrefs;
	
	$ar_files = array();
	default_focus('backups');
	$dh = opendir($SysPrefs->backup_dir());
	while (($file = readdir($dh)) !== false)
		$ar_files[] = $file;
	closedir($dh);

	rsort($ar_files);
	$opt_files = '';
	foreach ($ar_files as $file)
		if (preg_match("/.sql(.zip|.gz)?$/", $file))
			$opt_files .= "<option value='".$file."'>".$file."</option>";

	$selector = "<select class='nosearch' name='backups' size=2 style='height:160px;min-width:235px'>".$opt_files."</select>";

	$Ajax->addUpdate('backups', '_backups_sel', $selector);
	$selector = "<span id='_backups_sel'>".$selector."</span>\n";

	return $selector;
}

function compress_list_row($label, $name, $value=null) {
	$ar_comps = array('no'=>_('No'));

	if (class_exists('ZipArchive'))
		$ar_comps['zip'] = 'zip';
	if (function_exists('gzopen'))
		$ar_comps['gzip'] = 'gzip';

	echo "<tr><td class='label'>".$label.'</td><td>';
	echo array_selector('comp', $value, $ar_comps);
	echo '</td></tr>';
}

function download_file($filename) {
	if (empty($filename) || !file_exists($filename)) {
		display_error(_('Select backup file first.'));
		return false;
	}
	$saveasname = basename($filename);
	prepare_backup_response();
	header('Content-type: application/octet-stream');
	header('Content-Length: '.filesize($filename));
	header('Content-Disposition: attachment; filename="'.$saveasname.'"');
	readfile($filename);

	return true;
}

$conn = $db_connections[user_company()];
$backup_name = clean_file_name(get_post('backups'));
$backup_path = $SysPrefs->backup_dir().$backup_name;

// A check request must never fall through to any other submitted maintenance action.
if (get_post('check_zip')) {
	$selection = get_post('backups');
	if (!is_string($selection) || !preg_match('/\.sql\.zip$/iD', $selection)
		|| $selection !== clean_file_name($selection) || strpbrk($selection, "/\\:") !== false)
		display_error(_('Select a ZIP backup first.'));
	else {
		$status = inspect_backup_zip($SysPrefs->backup_dir().$selection);
		if ($status === 'incomplete')
			display_error(_('Incomplete backup. Older ZIP exports may contain only the last part of the SQL. Do not restore this file. Obtain a complete backup.'));
		elseif ($status === 'markers_found')
			display_notification(_('The SQL header, table definitions and ending are present. Verify with a test restore before relying on this backup.'));
		else
			display_warning(_('Cannot verify this ZIP backup. It may be damaged or use a different format. Do not rely on it without a test restore.'));
	}
}
elseif (get_post('creat')) {
	generate_backup($conn, get_post('comp'), get_post('comments'));
	$Ajax->activate('backups');
	$SysPrefs->refresh(); // re-read system setup
}
elseif (get_post('restore')) {
	if ($backup_name) {
		if (db_import($backup_path, $conn, true, false, check_value('protect')))
			display_notification(_('Restore backup completed.'));
		$SysPrefs->refresh(); // re-read system setup
	}
	else
		display_error(_('Select backup file first.'));
}

elseif (get_post('deldump')) {
	if ($backup_name) {
		if (unlink($backup_path)) {
			display_notification(_('File successfully deleted.').' '._('Filename').': '.$backup_name);
			$Ajax->activate('backups');
		}
		else
			display_error(_("Can't delete backup file."));
	}
	else
		display_error(_('Select backup file first.'));
}

elseif (get_post('upload')) {
	$tmpname = $_FILES['uploadfile']['tmp_name'];
	$fname = trim(basename($_FILES['uploadfile']['name']));

	if ($fname) {
		if (!preg_match("/\.sql(\.zip|\.gz)?$/", $fname))
			display_error(_('You can only upload *.sql backup files'));
		elseif ($fname != clean_file_name($fname))
			display_error(_('Filename contains forbidden chars. Please rename file and try again.'));
		elseif (is_uploaded_file($tmpname)) {
			rename($tmpname, $SysPrefs->backup_dir().$fname);
			display_notification(_('File uploaded to backup directory'));
			$Ajax->activate('backups');
		}
		else
			display_error(_('File was not uploaded into the system.'));
	}
	else
		display_error(_('Select backup file first.'));

}

//-------------------------------------------------------------------------------

start_form(true);
start_outer_table(TABLESTYLE2, "id='backup-maintenance-grid'");
table_section(1);
table_section_title(_('Create backup'));
textarea_row(_('Comments:'), 'comments', null, 30, 9);
compress_list_row(_('Compression:'),'comp');
vertical_space("height='30px'");
submit_row('creat',_('Create Backup'), false, "colspan=2 align='center'", '', 'process');
table_section(2);
table_section_title(_('Backup scripts maintenance'));

start_row();
echo "<td style='padding-left:20px' align='left'>".get_backup_file_combo()."</td>";
echo "<td style='padding-left:20px' valign='top'>";
start_table();
submit_row('check_zip', _('Check ZIP Backup'), false, '', '', true);
submit_row('view',_('View Backup'), false, '', '', false);
submit_row('download',_('Download Backup'), false, '', '', 'download');
submit_row('restore',_('Restore Backup'), false, '', '', 'process');
submit_js_confirm('restore', _("You are about to restore database from backup file.\nDo you want to continue?"));

submit_row('deldump', _('Delete Backup'), false, '', '', true);
// don't use 'delete' name or IE js errors appear
submit_js_confirm('deldump', sprintf(_("You are about to remove selected backup file.\nDo you want to continue ?")));
end_table();
echo '</td>';
end_row();
start_row();
$protect_option = get_post('protect', 1);
echo "<td style='padding-left:20px' colspan=2>"
	."<div class='backup-protect-options'>"
	."<label class='backup-protect-option'><input type='radio' name='protect' value='0' ".((string)$protect_option === '0' ? 'checked' : '').">"._('Update security settings')."</label>"
	."<label class='backup-protect-option'><input type='radio' name='protect' value='1' ".((string)$protect_option !== '0' ? 'checked' : '').">"._('Protect security settings')."</label>"
	."</div>"
	.'</td>';
end_row();
start_row();
echo "<td style='padding-left:20px' align='left'><input name='uploadfile' type='file'></td>";
submit_cells('upload',_('Upload file'), '', '', true);
end_row();
end_outer_table();

end_form();

end_page();
