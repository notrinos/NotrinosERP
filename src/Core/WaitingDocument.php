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

	/** Name of the stored dates. Only the stored document has it. */
	private const STORED_DATES = 'typed_dates';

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

	/**
	 * Add the dates of a document in a form that no date format changes. The workflow does this for every type that
	 * names its date fields, just before the document is stored.
	 *
	 * @param array $data Document
	 * @param array $paths Names of date fields. A part of a document is named with a point, and * stands for every line
	 * @return array
	 */
	public static function storeTypedDates(array $data, array $paths)
	{
		// This order keeps its dates as year-month-day already.
		if (isset($data['native_sales_order']))
			return $data;
		$dates = array();
		foreach ($paths as $path)
			$dates += self::datesAt($data, explode('.', $path), '');
		if ($dates)
			$data[self::STORED_DATES] = $dates;
		return $data;
	}

	/** Dates found at one path: full path => year-month-day. */
	private static function datesAt($node, array $path, $found)
	{
		$name = array_shift($path);
		if ($name === null)
			return is_string($node) && trim($node) !== '' && is_date(trim($node)) ? array($found => date2sql(trim($node))) : array();
		if (!is_array($node))
			return array();
		$dates = array();
		foreach ($name === '*' ? array_keys($node) : array($name) as $key)
			if (isset($node[$key]))
				$dates += self::datesAt($node[$key], $path, $found === '' ? (string)$key : $found.'.'.$key);
		return $dates;
	}

	/**
	 * Read a stored document: every date in the date format of the current user, and nothing added to the document.
	 *
	 * @param mixed $data Stored document
	 * @return mixed
	 */
	public static function readTypedDates($data)
	{
		if (!is_array($data) || !isset($data[self::STORED_DATES]) || !is_array($data[self::STORED_DATES]))
			return $data;
		$dates = $data[self::STORED_DATES];
		unset($data[self::STORED_DATES]);
		foreach ($dates as $path => $date) {
			$node = &$data;
			foreach (explode('.', (string)$path) as $key) {
				if (!is_array($node) || !array_key_exists($key, $node))
					continue 2;
				$node = &$node[$key];
			}
			// The text stays as it was typed when the current user reads it as the same day.
			if (!is_string($node) || !is_date(trim($node)) || date2sql(trim($node)) !== $date)
				$node = sql2date($date);
			unset($node);
		}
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
	 * Let approvals of the same kind of document post one after the other, so that the second one sees the reference and the
	 * number of the first. Call it as the first step of a transaction: later reads then start after the first approval.
	 *
	 * @param int $type Document type. Types without a reference of their own need no lock
	 */
	public static function lockNumbering($type)
	{
		if (in_array((int)$type, array(ST_BANKPAYMENT, ST_BANKDEPOSIT, ST_INVADJUST, ST_LOCTRANSFER, ST_WORKORDER, ST_MANUISSUE, ST_MANURECEIVE, ST_PURCHORDER, ST_SUPPRECEIVE,
			ST_SUPPINVOICE, ST_SUPPCREDIT, ST_SUPPAYMENT, ST_SALESQUOTE, ST_SALESINVOICE, ST_CUSTDELIVERY, ST_CUSTCREDIT, ST_CUSTPAYMENT), true))
			db_query('SELECT id FROM '.TB_PREF.'reflines WHERE trans_type='.(int)$type.' ORDER BY id FOR UPDATE', 'could not lock the numbering');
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
		self::lockNumbering($type);
		$taken = trim((string)$reference) === '' || !is_new_reference($reference, $type)
			|| db_num_rows(db_query('SELECT id FROM '.TB_PREF.'refs WHERE type='.(int)$type.' AND reference='.db_escape(trim((string)$reference))
				.' AND id NOT IN (SELECT id FROM '.TB_PREF.'voided WHERE type='.(int)$type.') LIMIT 1 LOCK IN SHARE MODE', 'could not check the reference'));
		return $taken ? $Refs->get_next($type, null, array('date' => $date) + $context) : $reference;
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
