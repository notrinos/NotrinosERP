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
$page_security = 'SA_EMPLOYEE';
$path_to_root = '../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
require_once(__DIR__.'/../../includes/value_helpers.inc');
include_once($path_to_root.'/hrm/includes/db/typed_attribute_definition_publish_db.inc');

use Notrinos\Core\WaitingDocument;
use Notrinos\Hrm\SetupForms;
use Notrinos\Hrm\SetupRecords;

$js = user_use_date_picker() ? get_js_date_picker() : '';
page(_($help_context = 'Custom Fields'), false, false, '', $js);

$can_draft = user_check_access('SA_HRM_MANAGE_TYPED_ATTRIBUTE_DEFINITION');
$can_publish = user_check_access('SA_HRM_APPROVE_TYPED_ATTRIBUTE_DEFINITION');
if (!$can_draft && !$can_publish) {
	display_error(sprintf(_('This page also needs access to one of these: %s, %s.'), $security_areas['SA_HRM_MANAGE_TYPED_ATTRIBUTE_DEFINITION'][1],
		$security_areas['SA_HRM_APPROVE_TYPED_ATTRIBUTE_DEFINITION'][1]));
	end_page();
	exit;
}

$value_types = array('text' => _('Text'), 'integer' => _('Whole number'), 'decimal' => _('Decimal number'), 'boolean' => _('Yes or no'), 'date' => _('Date'),
	'datetime' => _('Date and time (UTC)'), 'code' => _('Code'));
$subjects = array('worker' => _('Worker'), 'person' => _('Person'), 'employment' => _('Employment'), 'assignment' => _('Assignment'));
$sensitivities = array('standard' => _('Standard'), 'confidential' => _('Confidential'), 'restricted' => _('Restricted'));
$owners = array('hr' => _('Human Resources'), 'payroll' => _('Payroll'), 'security' => _('Security'), 'localization' => _('Country rules'));

//--------------------------------------------------------------------------------------------------

if (isset($_POST['save_draft']) && $can_draft) {
	$earlier = get_post('earlier_id') ? SetupForms::fieldVersion($_POST['earlier_id']) : null;
	$field = array(
		'attribute_code' => $earlier ? $earlier['attribute_code'] : trim((string)get_post('attribute_code')),
		'value_type' => (string)get_post('value_type'),
		'allowed_subject' => (string)get_post('allowed_subject'),
		'sensitivity' => (string)get_post('sensitivity'),
		'owner_scope' => (string)get_post('owner_scope'),
		'validation_json' => SetupForms::fieldRules(get_post('value_type')),
		'effective_from' => is_date(get_post('effective_from')) ? date2sql($_POST['effective_from']) : '',
		'effective_to' => is_date(get_post('effective_to')) ? date2sql($_POST['effective_to']) : null,
		'predecessor_id' => $earlier ? (int)$earlier['definition_version_id'] : null,
	);
	$refusal = get_post('earlier_id') && !$earlier ? _('Another version was saved in the meantime. Check the list.') : SetupForms::fieldRefusal($field, $earlier);
	if ($refusal === '' && hrm_typed_attribute_definition_append_draft($field) === false)
		$refusal = _('The field was not saved. Load the page again and check the list.');
	if ($refusal !== '')
		display_error($refusal);
	else {
		display_notification(_('The draft is saved. Another person must publish it before it can be used.'));
		foreach (array('earlier_id', 'attribute_code', 'allowed_values', 'longest', 'decimals', 'unit', 'effective_from', 'effective_to') as $name)
			unset($_POST[$name]);
		$Ajax->activate('_page_body');
	}
}

$published = find_submit('Publish');
if ($published > 0 && $can_publish) {
	$field = SetupForms::fieldVersion($published);
	if (!$field || $field['definition_status'] !== 'draft')
		display_error(_('This draft does not wait any more.'));
	elseif ((int)$field['created_by'] === current_user_id_or_zero())
		display_error(_('You entered this draft, so another person must publish it.'));
	elseif (hrm_typed_attribute_definition_publish($published) === false)
		display_error(_('The field was not published. Load the page again and check the list.'));
	else
		display_notification(sprintf(_('The field %s is published. Employee Custom Fields offers it from its first day.'), WaitingDocument::text($field['attribute_code'])));
	$Ajax->activate('_page_body');
}

$changed = find_submit('Change');
if ($changed > 0 && $can_draft && ($field = SetupForms::fieldVersion($changed))) {
	$rules = json_decode($field['validation_json'], true) ?: array();
	foreach (array('attribute_code', 'value_type', 'allowed_subject', 'sensitivity', 'owner_scope') as $name)
		$_POST[$name] = $field[$name];
	$_POST['earlier_id'] = $changed;
	$_POST['allowed_values'] = implode("\n", $rules['allowedValues'] ?? array());
	$_POST['longest'] = $rules['maxLength'] ?? '';
	$_POST['decimals'] = $rules['scale'] ?? '';
	$_POST['unit'] = $rules['unit'] ?? '';
	$first_day = sql2date($field['effective_from']);
	$_POST['effective_from'] = $field['definition_status'] === 'draft' ? $first_day : (date1_greater_date2(Today(), $first_day) ? Today() : add_days($first_day, 1));
	$_POST['effective_to'] = empty($field['effective_to']) ? '' : sql2date($field['effective_to']);
	$Ajax->activate('_page_body');
}
if (isset($_POST['cancel_change'])) {
	foreach (array('earlier_id', 'attribute_code', 'allowed_values', 'longest', 'decimals', 'unit', 'effective_from', 'effective_to') as $name)
		unset($_POST[$name]);
	$Ajax->activate('_page_body');
}

//--------------------------------------------------------------------------------------------------

start_form();

$states = array('draft' => _('Draft'), 'active' => _('Published'), 'deprecated' => _('Not for new values'), 'retired' => _('Retired'));
start_table(TABLESTYLE, "width='95%'");
table_header(array(_('Code'), _('Type'), _('Belongs to'), _('Confidentiality'), _('Owner'), _('Allowed values'), _('First day'), _('Last day'), _('Entered by'), _('Status'), '', ''));
$k = 0;
foreach (SetupRecords::customFields() as $field) {
	alt_table_row_color($k);
	$rules = json_decode($field['validation_json'], true) ?: array();
	label_cell(WaitingDocument::text($field['attribute_code']));
	label_cell(($value_types[$field['value_type']] ?? $field['value_type']).(isset($rules['unit']) ? ' ('.WaitingDocument::text($rules['unit']).')' : ''));
	label_cell($subjects[$field['allowed_subject']] ?? '');
	label_cell($sensitivities[$field['sensitivity']] ?? '');
	label_cell($owners[$field['owner_scope']] ?? '');
	label_cell(WaitingDocument::text(implode(', ', $rules['allowedValues'] ?? array())));
	label_cell(sql2date($field['effective_from']));
	label_cell(empty($field['effective_to']) ? '' : sql2date($field['effective_to']));
	label_cell(WaitingDocument::text($field['maker']));
	label_cell($states[$field['definition_status']] ?? WaitingDocument::text($field['definition_status']));
	$is_own = (int)$field['created_by'] === current_user_id_or_zero();
	if ($can_draft && ($field['definition_status'] === 'active' || ($field['definition_status'] === 'draft' && $is_own)))
		edit_button_cell('Change'.$field['definition_version_id'], $field['definition_status'] === 'draft' ? _('Edit') : _('New version'));
	else
		label_cell('');
	if ($can_publish && $field['definition_status'] === 'draft' && !$is_own)
		submit_cells('Publish'.$field['definition_version_id'], _('Publish'), '', _('Allow the use of this field'), true);
	else
		label_cell('');
	end_row();
}
end_table(1);

if ($can_draft) {
	$earlier = get_post('earlier_id');
	if (!isset($_POST['effective_from']))
		$_POST['effective_from'] = Today();
	display_heading($earlier ? sprintf(_('New version of %s'), WaitingDocument::text(get_post('attribute_code'))) : _('New field'));
	start_table(TABLESTYLE2);
	if ($earlier) {
		hidden('earlier_id', $earlier);
		hidden('attribute_code');
	} else
		text_row(_('Code:'), 'attribute_code', null, 30, 64);
	array_selector_row(_('Type:'), 'value_type', null, $value_types, array('select_submit' => true));
	array_selector_row(_('Belongs to:'), 'allowed_subject', null, $subjects);
	array_selector_row(_('Confidentiality:'), 'sensitivity', null, $sensitivities);
	array_selector_row(_('Owner:'), 'owner_scope', null, $owners);
	$type = get_post('value_type', 'text');
	if ($type !== 'boolean')
		textarea_row(_('Allowed values (optional, one per line):'), 'allowed_values', null, 30, 4, 4000);
	if (in_array($type, array('text', 'code'), true))
		text_row(_('Longest text (optional):'), 'longest', null, 6, 4);
	if ($type === 'decimal')
		text_row(_('Decimals (optional):'), 'decimals', null, 4, 2);
	if (in_array($type, array('integer', 'decimal'), true))
		text_row(_('Unit (optional):'), 'unit', null, 10, 32);
	date_row(_('First day:'), 'effective_from');
	date_row(_('Last day (optional):'), 'effective_to', null, null, 0, 0, 1001); // 1001: an empty end date stays empty
	end_table(1);
	display_note(_('A published field cannot be changed or deleted. A new version replaces it from its first day, after another person has published that version.'), 0, 1);
	if ($earlier) {
		submit_center_first('save_draft', _('Save Draft'), '', 'default');
		submit_center_last('cancel_change', _('Cancel'), '', true);
	} else
		submit_center('save_draft', _('Save Draft'), true, false, 'default');
}
if (list_updated('value_type'))
	$Ajax->activate('_page_body');

end_form();
end_page();
