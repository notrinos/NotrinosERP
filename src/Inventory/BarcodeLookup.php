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
namespace Notrinos\Inventory;

/**
 * Finds the items, serial numbers and lots a scanned code stands for. Reads only.
 *
 * The caller loads the serial number, lot, item and GS1 helpers of the inventory module.
 */
final class BarcodeLookup
{
	/** Most items listed for a part of a name. */
	const SEARCH_ROWS = 5;

	/**
	 * Look a scanned code up: a GS1 code by its parts, then a serial number, a lot, an item code, another code of an
	 * item and at last a part of an item name.
	 *
	 * @param string $scan Scanned text, encoded like every posted text
	 * @return array 'success', 'type', 'scan', 'matches' and, without a match, 'error'
	 */
	public static function find($scan)
	{
		$found = array('success' => false, 'type' => 'unknown', 'matches' => array(), 'scan' => self::plain($scan));
		$code = identify_barcode_data($scan);
		if ($code['type'] !== 'unknown')
			$found['type'] = $code['type'];

		if ($code['type'] === 'gs1')
			$found['matches'] = self::gs1_matches($code['data']);
		if (!$found['matches']) {
			$sources = array(
				'serial' => function () use ($scan) { return self::serials($scan); },
				'batch' => function () use ($scan) { return self::batches($scan); },
				'item' => function () use ($scan) { return self::items_by_code(array($scan)); },
				'ean' => function () use ($scan) { return self::items_by_code(self::gtin_forms($scan)); },
				'item_search' => function () use ($scan) { return self::items_by_text($scan); },
			);
			foreach ($sources as $type => $source)
				if ($found['matches'] = $source()) {
					$found['type'] = $type;
					break;
				}
		}
		$found['success'] = (bool)$found['matches'];
		if (!$found['success'])
			$found['error'] = sprintf(_('No match found for "%s"'), $found['scan']);

		return $found;
	}

	/**
	 * What the parts of a GS1 code stand for. When its item is known, a serial number or lot of another item is left out.
	 *
	 * @param array $parts GS1 parts by application identifier
	 * @return array Matches
	 */
	private static function gs1_matches($parts)
	{
		$items = isset($parts['01']) ? self::items_by_code(self::gtin_forms($parts['01'])) : array();
		$numbers = array_merge(isset($parts['21']) ? self::serials($parts['21']) : array(),
			isset($parts['10']) ? self::batches($parts['10']) : array());
		if ($items) {
			$codes = array_column($items, 'stock_id');
			$numbers = array_values(array_filter($numbers, function ($match) use ($codes) {
				return in_array($match['stock_id'], $codes, true);
			}));
		}

		return array_merge($items, $numbers);
	}

	/**
	 * Serial numbers with exactly this number, one for each item that uses it.
	 *
	 * @param string $number Serial number
	 * @return array Matches
	 */
	private static function serials($number)
	{
		return array_map(function ($row) {
			return self::match('serial', $row, array('serial_no' => self::plain($row['serial_no']),
				'status' => get_serial_status_label($row['status'])));
		}, get_serial_numbers_by_code($number));
	}

	/**
	 * Lots with exactly this number, one for each item that uses it.
	 *
	 * @param string $number Lot number
	 * @return array Matches
	 */
	private static function batches($number)
	{
		return array_map(function ($row) {
			return self::match('batch', $row, array('batch_no' => self::plain($row['batch_no']),
				'status' => get_batch_status_label($row['status'])));
		}, get_stock_batches_by_code($number));
	}

	/**
	 * Active items with one of these codes, as item code or as another code of the item.
	 *
	 * @param string[] $codes Codes
	 * @return array Matches
	 */
	private static function items_by_code($codes)
	{
		$list = implode(',', array_map('db_escape', $codes));

		return self::items('item.stock_id IN ('.$list.') OR item.stock_id IN (SELECT code.stock_id FROM '.TB_PREF.'item_codes code
			WHERE code.inactive=0 AND code.item_code IN ('.$list.'))');
	}

	/**
	 * Active items with this text in the code or the description.
	 *
	 * @param string $text Text
	 * @return array Matches
	 */
	private static function items_by_text($text)
	{
		$like = db_escape('%'.addcslashes($text, '\\%_').'%');

		return self::items('item.description LIKE '.$like.' OR item.stock_id LIKE '.$like);
	}

	/**
	 * Active items for a condition.
	 *
	 * @param string $where SQL condition on the item
	 * @return array Matches
	 */
	private static function items($where)
	{
		$result = db_query('SELECT item.stock_id, item.description AS item_description FROM '.TB_PREF.'stock_master item
			WHERE item.inactive=0 AND ('.$where.') ORDER BY item.stock_id LIMIT '.self::SEARCH_ROWS, 'could not look up the scanned code');
		$matches = array();
		while ($row = db_fetch($result))
			$matches[] = self::match('item', $row, array());

		return $matches;
	}

	/**
	 * The same article number with and without the leading zeros of its 8, 12, 13 and 14 digit forms.
	 *
	 * @param string $code Article number
	 * @return string[] Codes to look for
	 */
	private static function gtin_forms($code)
	{
		$forms = array($code);
		$digits = ltrim($code, '0');
		if ($digits !== '' && ctype_digit($code))
			foreach (array(8, 12, 13, 14) as $length)
				if (strlen($digits) <= $length)
					$forms[] = str_pad($digits, $length, '0', STR_PAD_LEFT);

		return array_values(array_unique($forms));
	}

	/**
	 * One match in the form the scanner test shows.
	 *
	 * @param string $type  serial, batch or item
	 * @param array  $row   Row with stock_id and item_description
	 * @param array  $extra Number and status
	 * @return array Match
	 */
	private static function match($type, $row, $extra)
	{
		return array('match_type' => $type, 'stock_id' => self::plain($row['stock_id']),
			'description' => self::plain($row['item_description'])) + $extra;
	}

	/**
	 * Stored text without HTML codes. The page encodes it when it shows it.
	 *
	 * @param mixed $text Stored text
	 * @return string
	 */
	private static function plain($text)
	{
		return html_entity_decode((string)$text, ENT_QUOTES, 'UTF-8');
	}
}
