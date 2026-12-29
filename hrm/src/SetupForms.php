<?php
namespace Notrinos\Hrm;

/** Entries of the setup pages for attendance sources and custom fields: what the form says, and what is wrong with it. */
final class SetupForms
{
	/** What is wrong with the entered source, or an empty string. */
	public static function sourceRefusal($latest) {
		$megabytes = input_num('max_megabytes');
		$rows = input_num('max_items');
		if (hrm_tim_002_source_key(get_post('connector_key'), 64) === false)
			return _('Enter a name of letters, digits and the characters . _ : / - without spaces.');
		if (hrm_tim_002_token(get_post('source_system'), 64) === false)
			return _('Enter the clock or program with letters, digits and the characters . _ : / - without spaces.');
		if (!isset(SetupRecords::legalEntities()[get_post('legal_entity_id')]))
			return _('Select the legal entity.');
		if ($latest && (int)$latest['legal_entity_id'] !== (int)get_post('legal_entity_id'))
			return _('This name belongs to another legal entity. Choose another name.');
		if (!check_num('max_megabytes', 0.001, 50) || !check_num('max_items', 1, 100000) || $rows != (int)$rows)
			return _('A file can have up to 50 MB and 100,000 rows.');
		if (!is_date(get_post('effective_from')))
			return _('Enter the first day.');
		if (trim((string)get_post('effective_to')) !== '' && (!is_date($_POST['effective_to']) || date1_greater_date2($_POST['effective_from'], $_POST['effective_to'])))
			return _('The last day must be a date on or after the first day.');
		if ($latest && date2sql($_POST['effective_from']) <= $latest['effective_from'])
			return sprintf(_('This source has a version from %s. A new version must start later.'), sql2date($latest['effective_from']));
		return '';
	}

	/** The newest version of a custom field, by its id. */
	public static function fieldVersion($version_id) {
		foreach (SetupRecords::customFields() as $field)
			if ((int)$field['definition_version_id'] === (int)$version_id)
				return $field;
		return null;
	}

	/** Rules of a value from the form, as the definition stores them. */
	public static function fieldRules($value_type) {
		$rules = array();
		$values = array_values(array_filter(array_map('trim', preg_split('/\R/', (string)get_post('allowed_values'))), 'strlen'));
		if ($values && $value_type !== 'boolean')
			$rules['allowedValues'] = $values;
		if (in_array($value_type, array('text', 'code'), true) && trim((string)get_post('longest')) !== '')
			$rules['maxLength'] = ctype_digit(trim($_POST['longest'])) ? (int)$_POST['longest'] : -1;
		if ($value_type === 'decimal' && trim((string)get_post('decimals')) !== '')
			$rules['scale'] = ctype_digit(trim($_POST['decimals'])) ? (int)$_POST['decimals'] : -1;
		if (in_array($value_type, array('integer', 'decimal'), true) && trim((string)get_post('unit')) !== '')
			$rules['unit'] = trim($_POST['unit']);
		return json_encode((object)$rules, JSON_UNESCAPED_SLASHES);
	}

	/** How a value of each type is typed, for the page that saves the values. */
	public static function valueFormats() {
		return array('text' => _('Any text.'), 'integer' => _('A whole number without separators, for example 1500.'), 'decimal' => _('A number with a point, for example 1250.50.'),
			'boolean' => _('Yes or No.'), 'date' => _('Year-month-day, for example 2026-12-24.'), 'datetime' => _('Day and time in UTC, for example 2026-12-24T08:30:00Z.'),
			'code' => _('Letters, digits and the characters . _ : - without spaces.'));
	}

	/** A typed value as the custom field stores it. Yes and No are read in the language of the user, too. */
	public static function enteredValue($value_type, $value) {
		if ($value_type !== 'boolean')
			return $value;
		$word = mb_strtolower(trim($value), 'UTF-8');
		foreach (array('1' => array('yes', 'true', mb_strtolower(_('Yes'), 'UTF-8')), '0' => array('no', 'false', mb_strtolower(_('No'), 'UTF-8'))) as $stored => $words)
			if (in_array($word, $words, true))
				return (string)$stored;
		return trim($value);
	}

	/** What is wrong with the entered field, or an empty string. */
	public static function fieldRefusal($field, $earlier) {
		require_once(__DIR__.'/../../includes/value_helpers.inc');
		if (preg_match('/^[a-z][a-z0-9_.-]{2,63}$/D', $field['attribute_code']) !== 1)
			return _('The code needs 3 to 64 small letters, digits and the characters . _ - and starts with a letter.');
		if (!is_date(get_post('effective_from')))
			return _('Enter the first day.');
		if (trim((string)get_post('effective_to')) !== '' && (!is_date($_POST['effective_to']) || date1_greater_date2($_POST['effective_from'], $_POST['effective_to'])))
			return _('The last day must be a date on or after the first day.');
		if (hrm_typed_attribute_definition_validation_json($field['value_type'], $field['validation_json']) === false)
			return _('Check the allowed values, the longest text, the decimals and the unit. Each allowed value must fit the type and appear once. Numbers are written with a point, dates as year-month-day.');
		foreach (SetupRecords::customFields() as $other)
			if ($other['attribute_code'] === $field['attribute_code'] && (!$earlier || $earlier['definition_version_id'] !== $other['definition_version_id']))
				return _('This code exists already. Use New version in its row.');
		if ($earlier && $earlier['definition_status'] === 'draft' && (int)$earlier['created_by'] !== current_user_id_or_zero())
			return _('Only the person who entered this draft can change it.');
		if ($earlier && $earlier['definition_status'] === 'active' && $field['effective_from'] <= $earlier['effective_from'])
			return sprintf(_('This field is in use from %s. A new version must start later.'), sql2date($earlier['effective_from']));
		return '';
	}
}
