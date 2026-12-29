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
$page_security = 'SA_HRM_MANAGE_TIME_CONNECTOR';
$path_to_root = '../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_overtime_governance_db.inc');

use Notrinos\Core\WaitingDocument;
use Notrinos\Hrm\SetupForms;
use Notrinos\Hrm\SetupRecords;

$js = user_use_date_picker() ? get_js_date_picker() : '';
page(_($help_context = 'Attendance Import Sources'), false, false, '', $js);

//--------------------------------------------------------------------------------------------------

if (isset($_POST['save_source'])) {
	$versions = array_values(array_filter(SetupRecords::attendanceSources(), function ($source) { return strcasecmp($source['connector_key'], trim((string)get_post('connector_key'))) === 0; }));
	$latest = $versions[0] ?? null;
	$refusal = SetupForms::sourceRefusal($latest);
	$error = null;
	if ($refusal === '' && hrm_tim_002_create_import_connector(array(
			'connector_key' => $latest ? $latest['connector_key'] : trim($_POST['connector_key']),
			'connector_version' => 'v'.(count($versions) + 1),
			'legal_entity_id' => (int)$_POST['legal_entity_id'],
			'source_system' => trim($_POST['source_system']),
			'channel_kind' => 'csv',
			'auth_mode' => 'manual_upload',
			'max_bytes' => (int)round(input_num('max_megabytes') * 1048576),
			'max_items' => (int)input_num('max_items'),
			'allowed_mime' => 'text/csv',
			'effective_from' => date2sql($_POST['effective_from']),
			'effective_to' => trim((string)get_post('effective_to')) === '' ? null : date2sql($_POST['effective_to']),
			'predecessor_connector_id' => $latest ? (int)$latest['connector_id'] : null,
		), $error) === false)
		$refusal = _('The source was not saved. Load the page again and check the list.');
	if ($refusal !== '')
		display_error($refusal);
	else {
		display_notification($latest ? _('The new version of the source is saved.') : _('The source is saved. Import/Export Attendance offers it from its first day.'));
		unset($_POST['connector_key'], $_POST['source_system'], $_POST['effective_to'], $_POST['effective_from'], $_POST['max_megabytes'], $_POST['max_items']);
		$Ajax->activate('_page_body');
	}
}

$changed = find_submit('Change');
if ($changed > 0)
	foreach (SetupRecords::attendanceSources() as $source)
		if ((int)$source['connector_id'] === $changed) {
			foreach (array('connector_key', 'source_system', 'legal_entity_id') as $field)
				$_POST[$field] = $source[$field];
			$_POST['max_megabytes'] = number_format2($source['max_bytes'] / 1048576, 3);
			$_POST['max_items'] = number_format2($source['max_items'], 0);
			$_POST['effective_from'] = date1_greater_date2(Today(), sql2date($source['effective_from'])) ? Today() : add_days(sql2date($source['effective_from']), 1);
			$_POST['effective_to'] = empty($source['effective_to']) ? '' : sql2date($source['effective_to']);
			$Ajax->activate('_page_body');
		}

//--------------------------------------------------------------------------------------------------

start_form();

start_table(TABLESTYLE, "width='90%'");
table_header(array(_('Name'), _('Version'), _('Clock or program'), _('Legal entity'), _('Largest file (MB)'), _('Most rows'), _('First day'), _('Last day'), ''));
$k = 0;
foreach (SetupRecords::attendanceSources() as $source) {
	alt_table_row_color($k);
	label_cell(WaitingDocument::text($source['connector_key']));
	label_cell(WaitingDocument::text($source['connector_version']));
	label_cell(WaitingDocument::text($source['source_system']));
	label_cell(WaitingDocument::text($source['entity_code']));
	label_cell(number_format2($source['max_bytes'] / 1048576, 3), 'align=right');
	label_cell(number_format2($source['max_items'], 0), 'align=right');
	label_cell(sql2date($source['effective_from']));
	label_cell(empty($source['effective_to']) ? '' : sql2date($source['effective_to']));
	if (!$source['replaced'] && $source['channel_kind'] === 'csv')
		edit_button_cell('Change'.$source['connector_id'], _('New version'));
	else
		label_cell('');
	end_row();
}
end_table(1);

foreach (array('max_megabytes' => number_format2(5, 3), 'max_items' => number_format2(10000, 0), 'effective_from' => Today(), 'effective_to' => '') as $field => $value)
	if (!isset($_POST[$field]))
		$_POST[$field] = $value;

start_table(TABLESTYLE2);
text_row(_('Name:'), 'connector_key', null, 30, 64);
text_row(_('Clock or program:'), 'source_system', null, 30, 64);
array_selector_row(_('Legal entity:'), 'legal_entity_id', null, SetupRecords::legalEntities());
text_row(_('Largest file (MB):'), 'max_megabytes', null, 10, 10);
text_row(_('Most rows:'), 'max_items', null, 10, 10);
date_row(_('First day:'), 'effective_from');
date_row(_('Last day (optional):'), 'effective_to', null, null, 0, 0, 1001); // 1001: an empty end date stays empty
end_table(1);
display_note(_('A saved source cannot be changed or deleted. To change it, or to end it, save a new version with the same name. It replaces the earlier one from its first day.'), 0, 1);
submit_center('save_source', _('Save Source'), true, false, 'default');

end_form();
end_page();
