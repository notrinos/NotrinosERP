<?php
/**
 * Result, text and number helpers shared by the Tracking authorities (allocation, allocation drivers, budget versions,
 * commitments and forecasts, hierarchy, budget alerts and budget availability) and their pages.
 *
 * Every mutating or answering call of those authorities returns the same result shape:
 * `array('ok' => bool, 'errors' => string[], 'codes' => string[]) + extra keys`. It starts ok, and every refusal goes
 * through dimension_fail(), which records one stable reason code once and its readable text.
 *
 * PHP 5.6 compatible syntax.
 */

/**
 * A fresh result for a mutating or answering call. It starts ok; every refusal goes through dimension_fail().
 *
 * @param array $extra Extra keys of the result
 * @return array Result with ok, errors and codes
 */
function dimension_result($extra = array())
{
	return array_merge(array('ok' => true, 'errors' => array(), 'codes' => array()), $extra);
}

/**
 * Record one stable reason code (once) and its readable text on a result.
 *
 * @param array $result Result built by dimension_result(), changed in place
 * @param string $code Stable reason code
 * @param string $text Readable text
 * @return array The changed result
 */
function dimension_fail(&$result, $code, $text)
{
	$result['ok'] = false;
	if (!in_array($code, $result['codes'], true))
		$result['codes'][] = $code;
	$result['errors'][] = $text;
	return $result;
}

/**
 * Quote free text for the Tracking evidence tables as an SQL literal.
 *
 * The generic `db_escape()` helper HTML-encodes quotes and ampersands for page safety, which would corrupt a JSON
 * payload or a digest input; the evidence tables store the exact bytes.
 *
 * @param mixed $value Text to store
 * @return string Quoted SQL literal
 */
function dimension_sql_literal($value)
{
	return "'".db_escape_function((string)$value)."'";
}

/**
 * Canonical text of an amount (six decimals, no negative zero), used by every digest and statement.
 *
 * @param mixed $amount Amount
 * @return string Fixed-point text
 */
function dimension_amount_text($amount)
{
	$amount = round((float)$amount, 6);
	return sprintf('%.6F', $amount == 0 ? 0.0 : $amount);
}

/**
 * Parse a non-negative integer (an integer or a canonical digit string).
 *
 * @param mixed $value Candidate
 * @param int $max Largest accepted value
 * @return int|false
 */
function dimension_parse_uint($value, $max)
{
	if (is_string($value) && preg_match('/^(0|[1-9][0-9]{0,15})$/D', $value))
		$value = (int)$value;
	if (!is_int($value) || $value < 0 || $value > $max)
		return false;
	return $value;
}

/** Does the current user write thousands with a point (1.250)? @return bool */
function dimension_user_groups_by_point()
{
	global $SysPrefs;
	return function_exists('user_tho_sep') && isset($SysPrefs->thoseps[user_tho_sep()]) && $SysPrefs->thoseps[user_tho_sep()] === '.';
}

/**
 * Split the text of a change box into lines of values, and refuse every line that could mean something else.
 *
 * Values stand on one line, separated by spaces, commas or semicolons. An amount typed as 1,250 would fall apart into two
 * values, and 1.250 would become 1.25 for a user who writes thousands with a point. Such lines, and lines with a missing
 * or an additional value, are reported instead of being read in part.
 *
 * @param mixed $text Text of the box
 * @param int $min Fewest values of a line
 * @param int $max Most values of a line
 * @param int $amount Position of the amount in the line (0 is the first value), or -1
 * @param array $errors Readable errors, one for each refused line
 * @return array Values of the accepted lines
 */
function dimension_change_lines($text, $min, $max, $amount, &$errors)
{
	$rows = array();
	$errors = array();
	foreach (preg_split('/\r\n|\n|\r/', is_string($text) ? $text : '') as $index => $line) {
		$line = rtrim(trim($line), ' ,;');
		if ($line === '')
			continue;
		$values = preg_split('/[\s,;]+/', $line);
		// A comma right before three digits, in a line that also separates its values otherwise, is a thousands separator.
		$grouped = preg_match('/\d,\d{3}(?!\d)/', $line) && preg_match('/[\s;]/', $line)
			|| isset($values[$amount]) && dimension_user_groups_by_point() && preg_match('/^-?\d{1,3}(\.\d{3})+$/D', $values[$amount]);
		if (count($values) < $min || count($values) > $max)
			$errors[] = ($min === $max ? sprintf(_('Line %d needs exactly %d values.'), $index + 1, $min) : sprintf(_('Line %d needs %d to %d values.'), $index + 1, $min, $max))
				.($amount < 0 ? '' : ' '._('Write amounts without a thousands separator, for example 1250.50.'));
		elseif ($grouped)
			$errors[] = sprintf(_('Line %d contains a thousands separator. Write the amount without it, for example 1250.50.'), $index + 1);
		else
			$rows[] = $values;
	}
	return $rows;
}

/**
 * HTML-escape one text for a Tracking panel or page.
 *
 * @param mixed $text Text
 * @return string Escaped text
 */
function dimension_html_text($text)
{
	return htmlspecialchars((string)$text, ENT_QUOTES, 'UTF-8');
}

/**
 * One amount in the user's price format, or plain decimals when the format helper is not loaded; '-' when there is none.
 *
 * @param mixed $amount Amount or null
 * @return string Amount text
 */
function dimension_money_text($amount)
{
	if ($amount === null)
		return '-';
	return function_exists('price_format') ? price_format($amount) : number_format((float)$amount, 2, '.', ',');
}

/**
 * Show the errors of a refused call, or its success note.
 *
 * @param array $result Result built by dimension_result()
 * @param string $success_text Note shown when the call succeeded
 * @return void
 */
function dimension_page_show_result($result, $success_text)
{
	if (!$result['ok']) {
		foreach ($result['errors'] as $error)
			display_error($error);
		return;
	}
	display_notification($success_text);
}
