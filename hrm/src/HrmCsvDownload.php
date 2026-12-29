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
namespace Notrinos\Hrm;

/** CSV files for download from HR pages, the text cells in them, and files that come back from a spreadsheet. */
final class HrmCsvDownload
{
	/**
	 * Send a CSV file and end the request. The page must not have printed anything it wants to keep: a page heading
	 * in front of the column names makes the file unreadable.
	 *
	 * @param string $filename File name offered to the browser
	 * @param array $columns Column names for the first line
	 * @param iterable $rows Rows of cells, already prepared with text_cell() where they hold entered text
	 * @return never
	 */
	public static function send($filename, $columns, $rows)
	{
		while (ob_get_level())
			ob_end_clean();
		header('Content-Type: text/csv; charset=UTF-8');
		header('Content-Disposition: attachment; filename="'.$filename.'"');
		header('X-Content-Type-Options: nosniff');
		header('Cache-Control: no-store, private');
		$out = fopen('php://output', 'w');
		self::write($out, $columns, $rows);
		fclose($out);
		exit;
	}

	/**
	 * Write the column names and rows to a stream.
	 *
	 * @param resource $out Stream
	 * @param array $columns Column names
	 * @param iterable $rows Rows of cells
	 * @return void
	 */
	public static function write($out, $columns, $rows)
	{
		fputcsv($out, $columns, ',', '"', '\\');
		foreach ($rows as $row)
			fputcsv($out, $row, ',', '"', '\\');
	}

	/**
	 * Entered text as a cell: the stored HTML entities become characters again, and text that a spreadsheet would run
	 * as a formula gets an apostrophe in front.
	 *
	 * @param mixed $value Stored value
	 * @return string
	 */
	public static function text_cell($value)
	{
		$text = html_entity_decode((string)$value, ENT_QUOTES, 'UTF-8');

		return preg_match('/^[=+\-@\t\r]/', $text) === 1 ? "'".$text : $text;
	}

	/**
	 * Start reading an uploaded file. Spreadsheets put a hidden mark in front of the first column name, and in many
	 * countries they write semicolons or tabs between the columns.
	 *
	 * @param resource $in Uploaded file
	 * @return string Sign between the columns
	 */
	public static function start_reading($in)
	{
		rewind($in);
		$start = fread($in, 3) === "\xEF\xBB\xBF" ? 3 : 0;
		fseek($in, $start);
		$first_line = (string)fgets($in);
		fseek($in, $start);
		$found = array(',' => substr_count($first_line, ','), ';' => substr_count($first_line, ';'), "\t" => substr_count($first_line, "\t"));

		return (string)array_search(max($found), $found, true);
	}

	/**
	 * The text of an imported cell, without the apostrophe that text_cell() adds.
	 *
	 * @param mixed $cell Cell of the file
	 * @return string
	 */
	public static function cell_text($cell)
	{
		$text = trim((string)$cell);

		return preg_match("/^'[=+\\-@]/", $text) === 1 ? substr($text, 1) : $text;
	}
}
