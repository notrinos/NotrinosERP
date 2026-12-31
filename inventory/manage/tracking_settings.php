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
$page_security = 'SA_TRACKINGSETTINGS';
$path_to_root = '../..';
$help_context = 'Inventory'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');

$_SESSION['page_title'] = _($help_context = 'Item Tracking Settings');

page($_SESSION['page_title']);

include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/admin/db/company_db.inc');
include_once($path_to_root.'/inventory/includes/db/serial_batch_db.inc');

//-------------------------------------------------------------------------------------

if (isset($_POST['update']) && $_POST['update'] != '') {

	$input_error = 0;

	// Validate serial number format
	$serial_fmt = get_post('serial_number_format');
	$serial_error = validate_tracking_number_format($serial_fmt, 'Serial number format');
	if ($serial_error !== null) {
		$input_error = 1;
		display_error(_($serial_error));
		set_focus('serial_number_format');
	}

	// Validate batch number format
	$batch_fmt = get_post('batch_number_format');
	$batch_error = validate_tracking_number_format($batch_fmt, 'Batch number format');
	if ($batch_error !== null) {
		$input_error = 1;
		display_error(_($batch_error));
		set_focus('batch_number_format');
	}

	// Validate expiry warning days
	$expiry_warn = null;
	$expiry_warn_error = normalize_tracking_non_negative_int(get_post('expiry_warning_days'), 'Expiry Warning Days', $expiry_warn);
	if ($expiry_warn_error !== null) {
		$input_error = 1;
		display_error(_($expiry_warn_error));
		set_focus('expiry_warning_days');
	}
	else {
		$_POST['expiry_warning_days'] = $expiry_warn === null ? '' : (string)$expiry_warn;
	}

	if ($input_error == 0) {
		$changes = array(
			'serial_number_format' => trim($serial_fmt),
			'batch_number_format' => trim($batch_fmt),
			'expiry_warning_days' => $_POST['expiry_warning_days'],
			'enforce_fefo' => check_value('enforce_fefo') ? '1' : '0',
			'barcode_format' => get_post('barcode_format'),
			'auto_generate_serial' => check_value('auto_generate_serial') ? '1' : '0',
			'auto_generate_batch' => check_value('auto_generate_batch') ? '1' : '0',
		);
		$started = begin_transaction();
		$current = $started ? read_tracking_form_settings(true) : false;
		$saved = $current && \Notrinos\Core\MaintenanceRevision::token('sys_prefs', $current) === get_post('edit_revision');
		if ($saved) {
			foreach ($changes as $name => $value) {
				if (!set_tracking_setting($name, $value)) {
					$saved = false;
					break;
				}
			}
		}
		if ($saved && commit_transaction())
			display_notification(_('Tracking settings have been updated.'));
		else {
			if ($started)
				cancel_transaction();
			display_error(_('The tracking settings changed or could not be saved. Review the current values and try again.'));
		}
		$SysPrefs->refresh();
		$Ajax->activate('_page_body');
	}
}

$settings = read_tracking_form_settings();
if (!$settings) {
	display_error(_('Could not load tracking settings.'));
	end_page();
	exit;
}

start_form();
\Notrinos\Core\MaintenanceRevision::editor('sys_prefs', $settings);

start_outer_table(TABLESTYLE2);

table_section(1);

table_section_title(_('Serial Number Settings'));

text_row(_('Serial Number Format:'), 'serial_number_format', $settings['serial_number_format'], 40, 100);
label_row(_('Preview:'), '<em>' . htmlspecialchars(preview_number_format($settings['serial_number_format'], 'SN', 1)) . '</em>');
label_row(_('Format tokens:'), '<small>{PREFIX} {YYYY} {YY} {MM} {DD} {SEQ:n}</small>');

check_row(_('Auto-generate serial numbers on receive:'), 'auto_generate_serial', $settings['auto_generate_serial']);

table_section_title(_('Batch/Lot Number Settings'));

text_row(_('Batch Number Format:'), 'batch_number_format', $settings['batch_number_format'], 40, 100);
label_row(_('Preview:'), '<em>' . htmlspecialchars(preview_number_format($settings['batch_number_format'], 'LOT', 1)) . '</em>');

check_row(_('Auto-generate batch numbers on receive:'), 'auto_generate_batch', $settings['auto_generate_batch']);

table_section(2);

table_section_title(_('Expiry & Compliance'));

text_row(_('Expiry Warning Days:'), 'expiry_warning_days', $settings['expiry_warning_days'], 10, 10);
label_row('', '<small>' . _('Number of days before expiry to show warnings') . '</small>');

check_row(_('Enforce FEFO (First Expiry First Out):'), 'enforce_fefo', $settings['enforce_fefo']);
label_row('', '<small>' . _('When enabled, system will enforce dispatching items with earliest expiry first') . '</small>');

table_section_title(_('Barcode Settings'));

$barcode_formats = array(
	'code128' => _('Code 128'),
	'code39' => _('Code 39'),
	'ean13' => _('EAN-13'),
	'ean8' => _('EAN-8'),
	'qrcode' => _('QR Code'),
	'datamatrix' => _('Data Matrix'),
);
array_selector_row(_('Default Barcode Format:'), 'barcode_format', $settings['barcode_format'], $barcode_formats);

end_outer_table(1);

submit_center('update', _('Update Settings'), true, '', 'default');

end_form();

end_page();
