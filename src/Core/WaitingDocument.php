<?php
namespace Notrinos\Core;

/**
 * A document that waits for approval and is posted later, by another user and without its open form.
 *
 * What the user typed and the writers read from the form is saved with the document. Dates are saved without the date
 * format of the user, because the approver can use another one.
 */
final class WaitingDocument
{
	/** Typed fields that hold a date, saved as year-month-day. */
	private const DATE_FIELDS = '/^(batch_expiry_|batch_mfg_|produce_batch_expiry)/';

	/**
	 * Collect typed fields of numbered lines, renumbered from zero like the restored lines.
	 *
	 * @param array $prefixes Field names up to the line number
	 * @param array $line_keys Line numbers of the open form, in order
	 * @return array Field name => value, only fields that are filled in
	 */
	public static function typedLines(array $prefixes, array $line_keys)
	{
		$typed = array();
		foreach (array_values($line_keys) as $position => $key)
			foreach ($prefixes as $prefix)
				$typed += self::filled($prefix.$key, $prefix.$position);
		return $typed;
	}

	/**
	 * Collect single typed fields.
	 *
	 * @param array $names Field names
	 * @return array Field name => value, only fields that are filled in
	 */
	public static function typedFields(array $names)
	{
		$typed = array();
		foreach ($names as $name)
			$typed += self::filled($name, $name);
		return $typed;
	}

	/** One field of the form under its new name, or an empty array. */
	private static function filled($name, $new_name)
	{
		$value = $_POST[$name] ?? '';
		if (!is_scalar($value) || trim((string)$value) === '')
			return array();
		return array($new_name => preg_match(self::DATE_FIELDS, $name) && is_date(trim($value)) ? date2sql(trim($value)) : (string)$value);
	}

	/** The typed fields with their dates in the date format of the current user. */
	private static function inUserFormat(array $typed)
	{
		foreach ($typed as $name => $value)
			if (preg_match(self::DATE_FIELDS, $name) && preg_match('/^\d{4}-\d{2}-\d{2}$/D', $value))
				$typed[$name] = sql2date($value);
		return $typed;
	}

	/**
	 * Post a document with the fields its user typed. The form of the approver is left as it was.
	 *
	 * @param array $typed Saved fields
	 * @param callable $post Posts the document
	 * @return mixed Result of the posting, or false when a writer refused it
	 */
	public static function post(array $typed, callable $post)
	{
		$form = $_POST;
		$_POST = self::inUserFormat($typed);
		try {
			return $post();
		} catch (\DimensionFinancialReferenceWriteException $refusal) {
			return self::refuse($refusal->getMessage());
		} finally {
			$_POST = $form;
		}
	}

	/**
	 * Add a copy of the given dates that does not depend on the date format of the user.
	 *
	 * @param array $data Saved document
	 * @param array $fields Names of date fields
	 * @return array
	 */
	public static function saveDates(array $data, array $fields)
	{
		foreach ($fields as $field)
			if (!empty($data[$field]) && is_date($data[$field]))
				$data['sql_dates'][$field] = date2sql($data[$field]);
		return $data;
	}

	/** Put the saved dates back in the date format of the current user. */
	public static function restoreDates(array $data)
	{
		foreach ($data['sql_dates'] ?? array() as $field => $date)
			$data[$field] = sql2date($date);
		return $data;
	}

	/**
	 * Refuse a date that was closed while the document waited.
	 *
	 * @param string $date Date in the format of the current user
	 * @return bool True when the date can be posted
	 */
	public static function dateIsOpen($date)
	{
		if (is_date($date) && is_date_in_fiscalyear($date))
			return true;
		return self::refuse(_('The date of this document is out of the fiscal year or is closed for further data entry. Reject it, so that it can be entered again.'));
	}

	/**
	 * The typed reference, or the next one when another document took it in the meantime.
	 *
	 * @param int $type Document type
	 * @param string $reference Typed reference
	 * @param string $date Document date
	 * @param array $context More parts of the reference
	 * @return string
	 */
	public static function reference($type, $reference, $date, array $context = array())
	{
		global $Refs;
		if (trim((string)$reference) !== '' && is_new_reference($reference, $type))
			return $reference;
		return $Refs->get_next($type, null, array('date' => $date) + $context);
	}

	/**
	 * Tell the approver why the document cannot be posted.
	 *
	 * @param string $message Reason
	 * @return bool Always false
	 */
	public static function refuse($message)
	{
		\ApprovalWorkflow::explainRefusal($message);
		return false;
	}

	/**
	 * Text for the approver. What came from a form is encoded already, so it is not encoded a second time.
	 *
	 * @param mixed $value Name, note or other text
	 * @return string HTML
	 */
	public static function text($value)
	{
		return htmlspecialchars((string)$value, ENT_QUOTES, 'UTF-8', false);
	}

	/**
	 * Facts of the document for the approver, without the empty ones.
	 *
	 * @param array $fields Pairs of label and plain text
	 * @return string HTML
	 */
	public static function fieldsView(array $fields)
	{
		$html = '<table class="tablestyle" width="100%">';
		foreach ($fields as $field)
			if (trim((string)$field[1]) !== '')
				$html .= '<tr><td width="200"><b>'.$field[0].'</b></td><td>'.nl2br(htmlspecialchars((string)$field[1], ENT_QUOTES, 'UTF-8', false))."</td></tr>\n";
		return $html."</table>\n";
	}

	/**
	 * Serial numbers, lots and other typed fields for the approver.
	 *
	 * @param array $typed Saved fields
	 * @param array $labels Field name up to the line number => label
	 * @return string HTML, empty when nothing was typed
	 */
	public static function typedView(array $typed, array $labels)
	{
		$rows = '';
		foreach (self::inUserFormat($typed) as $name => $value)
			foreach ($labels as $prefix => $label)
				if ($name === $prefix || preg_match('/^'.preg_quote($prefix, '/').'(\d+)$/', $name, $line))
					$rows .= '<tr><td width="200"><b>'.$label.(isset($line[1]) && $name !== $prefix ? ' ('.sprintf(_('line %d'), $line[1] + 1).')' : '').'</b></td><td>'
						.htmlspecialchars(implode(', ', preg_split('/[\r\n]+/', trim($value))), ENT_QUOTES, 'UTF-8', false)."</td></tr>\n";
		return $rows === '' ? '' : '<br><table class="tablestyle" width="100%">'.$rows."</table>\n";
	}
}
