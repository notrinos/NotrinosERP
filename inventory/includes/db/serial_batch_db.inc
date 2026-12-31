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

/**
 * Get the supported item tracking modes.
 *
 * @return array
 */
function get_supported_tracking_modes() {
	return array('none', 'serial', 'batch', 'serial_batch');
}

/**
 * Normalize and validate an item tracking mode value.
 *
 * @param mixed  $value   Raw posted value
 * @param string $default Default mode when blank
 * @return string|false Normalized mode or false when invalid
 */
function normalize_tracking_mode($value, $default = 'none') {
	if (!is_scalar($value) && $value !== null)
		return false;

	$mode = trim((string)$value);
	if ($mode === '')
		$mode = $default;

	return in_array($mode, get_supported_tracking_modes(), true) ? $mode : false;
}

/**
 * Normalize an optional tracking prefix.
 *
 * Blank or whitespace-only values are converted to null so generation can
 * fall back to the stock-based default prefix.
 *
 * @param mixed  $value      Raw prefix value
 * @param int    $max_length Maximum allowed length
 * @param string $label      Field label for error text
 * @param string &$normalized Normalized output value
 * @return string|null Validation error or null when valid
 */
function normalize_tracking_prefix($value, $max_length, $label, &$normalized) {
	$normalized = null;

	if ($value === null || $value === '')
		return null;
	if (!is_scalar($value))
		return $label . ' must be a valid text value.';

	$trimmed = trim((string)$value);
	if ($trimmed === '')
		return null;
	if (strlen($trimmed) > $max_length)
		return $label . ' cannot be longer than ' . (int)$max_length . ' characters.';

	$normalized = $trimmed;
	return null;
}

/**
 * Normalize an optional non-negative integer tracking field.
 *
 * @param mixed  $value       Raw posted value
 * @param string $label       Field label for error text
 * @param int|null &$normalized Normalized integer output
 * @return string|null Validation error or null when valid
 */
function normalize_tracking_non_negative_int($value, $label, &$normalized) {
	$normalized = null;

	if ($value === null || $value === '')
		return null;
	if (!is_scalar($value))
		return $label . ' must be a whole number.';

	$trimmed = trim((string)$value);
	if ($trimmed === '')
		return $label . ' cannot contain only whitespace.';
	if (!preg_match('/^\d+$/', $trimmed))
		return $label . ' must be a non-negative whole number.';

	$normalized = (int)$trimmed;
	return null;
}

/**
 * Validate a generated serial or batch number format.
 *
 * Allowed tokens: {PREFIX} {YYYY} {YY} {MM} {DD} {SEQ:n}
 *
 * @param mixed  $format Raw format value
 * @param string $label  Field label for error text
 * @return string|null Validation error or null when valid
 */
function validate_tracking_number_format($format, $label) {
	if ($format === null || $format === '')
		return null;
	if (!is_scalar($format))
		return $label . ' must be a valid text value.';

	$trimmed = trim((string)$format);
	if ($trimmed === '')
		return null;
	if (!preg_match('/\{SEQ:\d+\}/', $trimmed))
		return $label . ' must contain a {SEQ:n} token for sequential numbering.';

	$remainder = preg_replace('/\{PREFIX\}|\{YYYY\}|\{YY\}|\{MM\}|\{DD\}|\{SEQ:\d+\}/', '', $trimmed);
	if (strpos($remainder, '{') !== false || strpos($remainder, '}') !== false)
		return $label . ' contains unsupported or malformed tokens. Allowed tokens: {PREFIX} {YYYY} {YY} {MM} {DD} {SEQ:n}.';

	return null;
}

/**
 * Resolve a stored/generated number format, falling back to a safe default
 * when the configured value is blank or malformed.
 *
 * @param mixed  $format         Raw format value
 * @param string $default_format Safe fallback format
 * @return string
 */
function resolve_tracking_number_format($format, $default_format) {
	if (validate_tracking_number_format($format, 'Tracking format') !== null)
		return $default_format;

	$trimmed = trim((string)$format);
	return $trimmed === '' ? $default_format : $trimmed;
}

/**
 * Render a serial or batch number from a validated format.
 *
 * @param string   $format    Format string
 * @param string   $prefix    Prefix value
 * @param int      $seq       Sequence number
 * @param int|null $timestamp Optional unix timestamp
 * @return string
 */
function render_tracking_number_format($format, $prefix, $seq, $timestamp = null) {
	$timestamp = $timestamp === null ? time() : $timestamp;

	$result = $format;
	$result = str_replace('{PREFIX}', $prefix, $result);
	$result = str_replace('{YYYY}', date('Y', $timestamp), $result);
	$result = str_replace('{YY}', date('y', $timestamp), $result);
	$result = str_replace('{MM}', date('m', $timestamp), $result);
	$result = str_replace('{DD}', date('d', $timestamp), $result);

	return preg_replace_callback('/\{SEQ:(\d+)\}/', function ($matches) use ($seq) {
		$pad_length = (int)$matches[1];
		return str_pad($seq, $pad_length, '0', STR_PAD_LEFT);
	}, $result);
}

/**
 * Build a unique generated serial or batch identifier for an item. Save it before asking for the next one.
 *
 * Inside a transaction the item stays locked until the end, so two users never get the same number.
 *
 * @param string   $stock_id        Item code
 * @param mixed    $format          Stored format value
 * @param string   $default_format  Safe fallback format
 * @param string   $prefix_field    Item column holding the prefix
 * @param string   $default_prefix  Safe fallback prefix
 * @param callable $sequence_getter Callback returning the starting sequence
 * @param string   $table           serial_numbers or stock_batches
 * @param string   $column          Column that holds the number
 * @return string
 */
function generate_tracking_identifier($stock_id, $format, $default_format, $prefix_field,
	$default_prefix, $sequence_getter, $table, $column) {
	db_query("SELECT stock_id FROM ".TB_PREF."stock_master WHERE stock_id=".db_escape($stock_id)." FOR UPDATE",
		'could not lock the item for a new number');
	$item = stock_master_entity::find($stock_id);
	$resolved_format = resolve_tracking_number_format($format, $default_format);
	$normalized_prefix = null;
	$prefix_value = isset($item[$prefix_field]) ? $item[$prefix_field] : null;
	normalize_tracking_prefix($prefix_value, 20, 'Tracking prefix', $normalized_prefix);
	if ($normalized_prefix === null)
		$normalized_prefix = $default_prefix;

	$start_seq = max(1, (int)call_user_func($sequence_getter, $stock_id));
	for ($offset = 0; $offset < 1000; $offset++) {
		$candidate = render_tracking_number_format($resolved_format, $normalized_prefix, $start_seq + $offset);
		// A locking read also sees numbers that another user saved after this transaction began.
		$used = db_query("SELECT id FROM ".TB_PREF.$table." WHERE ".$column."=".db_escape($candidate)." AND stock_id=".db_escape($stock_id)
			." FOR UPDATE", 'could not check the generated number');
		if (!db_num_rows($used))
			return $candidate;
	}

	return render_tracking_number_format($default_format, $normalized_prefix, $start_seq + 1000).'-'.strtoupper(bin2hex(random_bytes(3)));
}

/**
 * Generate the next serial number for a given stock item.
 *
 * Supports format tokens:
 *   {PREFIX}  — replaced with item's serial_no_prefix
 *   {YYYY}    — 4-digit year
 *   {YY}      — 2-digit year
 *   {MM}      — 2-digit month
 *   {DD}      — 2-digit day
 *   {SEQ:n}   — zero-padded sequential number with n digits
 *
 * @param string $stock_id  The item code
 * @param string $format    Format pattern (null = use system default from sys_prefs)
 * @return string The generated serial number
 */
function generate_serial_number($stock_id, $format = null) {
	if ($format === null)
		$format = get_tracking_setting('serial_number_format');

	return generate_tracking_identifier(
		$stock_id,
		$format,
		'{PREFIX}{YYYY}{MM}{SEQ:6}',
		'serial_no_prefix',
		strtoupper(substr($stock_id, 0, 3)),
		'get_next_serial_sequence',
		'serial_numbers',
		'serial_no'
	);
}

/**
 * Generate the next batch number for a given stock item.
 *
 * Supports same format tokens as generate_serial_number().
 *
 * @param string $stock_id  The item code
 * @param string $format    Format pattern (null = use system default from sys_prefs)
 * @return string The generated batch number
 */
function generate_batch_number($stock_id, $format = null) {
	if ($format === null)
		$format = get_tracking_setting('batch_number_format');

	return generate_tracking_identifier(
		$stock_id,
		$format,
		'{PREFIX}{YYYY}{MM}{SEQ:5}',
		'batch_no_prefix',
		'LOT',
		'get_next_batch_sequence',
		'stock_batches',
		'batch_no'
	);
}

/**
 * Get the next sequential number for serial number generation for an item.
 *
 * @param string $stock_id The item code
 * @return int The next sequence number
 */
function get_next_serial_sequence($stock_id) {
	$sql = "SELECT COUNT(*) + 1 AS next_seq FROM ".TB_PREF."serial_numbers 
		WHERE stock_id=".db_escape($stock_id);
	$result = db_query($sql, 'could not get serial sequence');
	$row = db_fetch_row($result);
	return (int)$row[0];
}

/**
 * Get the next sequential number for batch number generation for an item.
 *
 * @param string $stock_id  The item code
 * @return int The next sequence number
 */
function get_next_batch_sequence($stock_id) {
	$sql = "SELECT COUNT(*) + 1 AS next_seq FROM ".TB_PREF."stock_batches 
		WHERE stock_id=".db_escape($stock_id);
	$result = db_query($sql, 'could not get batch sequence');
	$row = db_fetch_row($result);
	return (int)$row[0];
}

/**
 * Check if an item has any stock movements (used to determine if track_by can be changed).
 *
 * @param string $stock_id  The item code
 * @return bool True if the item has stock movements
 */
function item_has_stock_movements($stock_id) {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."stock_moves WHERE stock_id=".db_escape($stock_id);
	$result = db_query($sql, 'could not check stock movements');
	$row = db_fetch_row($result);
	return $row[0] > 0;
}

/**
 * Get a tracking setting from sys_prefs.
 * Returns the value or the default if not set.
 *
 * @param string $name     Setting name
 * @param mixed  $default  Default value
 * @return mixed
 */
function get_tracking_setting($name, $default = null) {
	$val = get_company_pref($name);
	return ($val !== null && $val !== '') ? $val : $default;
}

/** Read exactly the preference set rendered by this form, optionally for update. */
function read_tracking_form_settings($lock = false)
{
	$settings = array(
		'serial_number_format' => '{PREFIX}{YYYY}{MM}{SEQ:6}',
		'batch_number_format' => '{PREFIX}{YYYY}{MM}{SEQ:5}',
		'expiry_warning_days' => '30',
		'enforce_fefo' => '0',
		'barcode_format' => 'code128',
		'auto_generate_serial' => '1',
		'auto_generate_batch' => '1',
	);
	$names = array_map('db_escape', array_keys($settings));
	$rows = db_query('SELECT name, value FROM '.TB_PREF.'sys_prefs WHERE name IN ('
		.implode(',', $names).') ORDER BY name'.($lock ? ' FOR UPDATE' : ''));
	if (!$rows)
		return false;
	while ($row = db_fetch_assoc($rows))
		if ($row['value'] !== null && $row['value'] !== '')
			$settings[$row['name']] = $row['value'];
	return $settings;
}

/**
 * Save a tracking setting to sys_prefs.
 *
 * @param string $name   Setting name
 * @param string $value  Setting value
 */
function set_tracking_setting($name, $value) {
	return set_company_pref($name, 'inventory.tracking', 'varchar', 60, $value);
}

/**
 * Decode GRN serial JSON into raw array entries.
 *
 * Accepts HTML-encoded JSON because older writes may have passed through
 * db_escape() before persistence.
 *
 * @param mixed $serial_numbers_json Stored JSON payload.
 * @return array
 */
function decode_grn_serial_numbers_json($serial_numbers_json) {
	if (!is_scalar($serial_numbers_json))
		return array();

	$raw_json = trim((string)$serial_numbers_json);
	if ($raw_json === '')
		return array();

	$decoded_json = html_entity_decode($raw_json, ENT_QUOTES, 'UTF-8');
	$entries = json_decode($decoded_json, true);

	return is_array($entries) ? $entries : array();
}

/**
 * Resolve stored GRN serial JSON to serial number strings.
 *
 * Supports current string payloads and legacy integer-id payloads.
 *
 * @param mixed $serial_numbers_json Stored JSON payload.
 * @return array
 */
function get_grn_serial_numbers_from_json($serial_numbers_json) {
	$entries = decode_grn_serial_numbers_json($serial_numbers_json);
	if (empty($entries))
		return array();

	$serial_numbers = array();
	$seen_serials = array();
	$serial_numbers_db_path = dirname(__FILE__) . '/serial_numbers_db.inc';
	if (file_exists($serial_numbers_db_path))
		include_once($serial_numbers_db_path);

	foreach ($entries as $entry) {
		$serial_number = '';

		if (is_int($entry) || is_float($entry)) {
			if (function_exists('get_serial_number')) {
				$serial_row = get_serial_number((int)$entry);
				if ($serial_row && !empty($serial_row['serial_no']))
					$serial_number = trim((string)$serial_row['serial_no']);
			}
		} elseif (is_scalar($entry)) {
			$serial_number = trim((string)$entry);
		}

		if ($serial_number === '')
			continue;

		$serial_key = strtoupper($serial_number);
		if (isset($seen_serials[$serial_key]))
			continue;

		$seen_serials[$serial_key] = true;
		$serial_numbers[] = $serial_number;
	}

	return $serial_numbers;
}

/**
 * Resolve stored GRN serial JSON to serial record ids.
 *
 * Supports current string payloads and legacy integer-id payloads.
 *
 * @param mixed  $serial_numbers_json Stored JSON payload.
 * @param string $stock_id            Item code for string lookups.
 * @return array
 */
function get_grn_serial_ids_from_json($serial_numbers_json, $stock_id = '') {
	$entries = decode_grn_serial_numbers_json($serial_numbers_json);
	if (empty($entries))
		return array();

	$serial_ids = array();
	$seen_ids = array();
	$serial_numbers_db_path = dirname(__FILE__) . '/serial_numbers_db.inc';
	if (file_exists($serial_numbers_db_path))
		include_once($serial_numbers_db_path);

	foreach ($entries as $entry) {
		$serial_id = 0;

		if (is_int($entry) || is_float($entry)) {
			$serial_id = (int)$entry;
		} elseif (is_scalar($entry) && function_exists('get_serial_number_by_code')) {
			$serial_number = trim((string)$entry);
			if ($serial_number !== '') {
				$serial_row = get_serial_number_by_code($serial_number, $stock_id);
				if ($serial_row)
					$serial_id = (int)$serial_row['id'];
			}
		}

		if ($serial_id <= 0 || isset($seen_ids[$serial_id]))
			continue;

		$seen_ids[$serial_id] = true;
		$serial_ids[] = $serial_id;
	}

	return $serial_ids;
}

/**
 * Get the tracking mode for an item.
 *
 * @param string $stock_id The item code
 * @return string 'none'|'serial'|'batch'|'serial_batch'
 */
function get_item_tracking_mode($stock_id) {
	$item = stock_master_entity::find($stock_id);
	return isset($item['track_by']) ? $item['track_by'] : 'none';
}

/**
 * Check if an item requires serial number tracking.
 *
 * @param string $stock_id The item code
 * @return bool
 */
function item_has_serial_tracking($stock_id) {
	$mode = get_item_tracking_mode($stock_id);
	return $mode === 'serial' || $mode === 'serial_batch';
}

/**
 * Check if an item requires batch/lot tracking.
 *
 * @param string $stock_id The item code
 * @return bool
 */
function item_has_batch_tracking($stock_id) {
	$mode = get_item_tracking_mode($stock_id);
	return $mode === 'batch' || $mode === 'serial_batch';
}

/**
 * Preview what a generated number would look like given a format and sample prefix.
 *
 * @param string $format    The format pattern
 * @param string $prefix    The prefix to use
 * @param int    $seq       The sequence number to use
 * @return string The preview string
 */
function preview_number_format($format, $prefix = 'ABC', $seq = 1) {
	return render_tracking_number_format(resolve_tracking_number_format($format, '{PREFIX}{YYYY}{MM}{SEQ:6}'), $prefix, $seq);
}

/**
 * The serial and batch ids a document line moved, from its stock moves (at most 50 moves).
 *
 * @param int $type Document type
 * @param int $trans_no Document number
 * @param string $stock_id Item code
 * @return resource Rows with serial_id and batch_id
 */
function get_document_line_tracking_ids($type, $trans_no, $stock_id)
{
	$track_sql = "SELECT serial_id, batch_id FROM " . TB_PREF . "stock_moves "
		. "WHERE type=" . (int)$type
		. " AND trans_no=" . db_escape($trans_no)
		. " AND stock_id=" . db_escape($stock_id)
		. " AND (serial_id IS NOT NULL AND serial_id > 0 OR batch_id IS NOT NULL AND batch_id > 0)"
		. " LIMIT 50";
	return db_query($track_sql, 'could not get tracking data');
}

/**
 * Serial numbers a customer delivery delivered for one item.
 *
 * @param int $trans_no Delivery number
 * @param string $stock_id Item code
 * @return resource Rows with serial_no, status, warranty_start and warranty_end
 */
function get_delivery_serials($trans_no, $stock_id)
{
	$sn_sql = "SELECT sn.serial_no, sn.status, sn.warranty_start, sn.warranty_end "
		. "FROM " . TB_PREF . "serial_movements sm "
		. "INNER JOIN " . TB_PREF . "serial_numbers sn ON sm.serial_id = sn.id "
		. "WHERE sm.trans_type = " . ST_CUSTDELIVERY
		. " AND sm.trans_no = " . (int)$trans_no
		. " AND sn.stock_id = " . db_escape($stock_id)
		. " AND sm.to_status = 'delivered'";
	return db_query($sn_sql, 'could not get delivery serials');
}

/**
 * Batches a customer delivery took one item from.
 *
 * @param int $trans_no Delivery number
 * @param string $stock_id Item code
 * @return resource Rows with batch_id, batch_no, qty and expiry_date
 */
function get_delivery_batches($trans_no, $stock_id)
{
	$bt_sql = "SELECT bm.batch_id, sb.batch_no, ABS(bm.quantity) as qty, sb.expiry_date "
		. "FROM " . TB_PREF . "batch_movements bm "
		. "INNER JOIN " . TB_PREF . "stock_batches sb ON bm.batch_id = sb.id "
		. "WHERE bm.trans_type = " . ST_CUSTDELIVERY
		. " AND bm.trans_no = " . (int)$trans_no
		. " AND sb.stock_id = " . db_escape($stock_id)
		. " AND bm.quantity < 0";
	return db_query($bt_sql, 'could not get delivery batches');
}

/**
 * Serial numbers several customer deliveries delivered for one item, each once.
 *
 * @param array $delivery_numbers Delivery numbers (at least one)
 * @param string $stock_id Item code
 * @return resource Rows with id, serial_no, status and warranty_end, by serial number
 */
function get_deliveries_serials($delivery_numbers, $stock_id)
{
	$delivery_list = implode(',', array_map('intval', $delivery_numbers));
	$serial_sql = "SELECT DISTINCT sn.id, sn.serial_no, sn.status, sn.warranty_end"
		. " FROM " . TB_PREF . "serial_movements sm"
		. " INNER JOIN " . TB_PREF . "serial_numbers sn ON sn.id = sm.serial_id"
		. " WHERE sm.trans_type = " . ST_CUSTDELIVERY
		. " AND sm.trans_no IN (" . $delivery_list . ")"
		. " AND sn.stock_id = " . db_escape($stock_id)
		. " AND sm.to_status = 'delivered'"
		. " ORDER BY sn.serial_no";
	return db_query($serial_sql, 'could not get invoice serials');
}

/**
 * Batches several customer deliveries took one item from, each once.
 *
 * @param array $delivery_numbers Delivery numbers (at least one)
 * @param string $stock_id Item code
 * @return resource Rows with id, batch_no, qty and expiry_date, by batch number
 */
function get_deliveries_batches($delivery_numbers, $stock_id)
{
	$delivery_list = implode(',', array_map('intval', $delivery_numbers));
	$batch_sql = "SELECT DISTINCT sb.id, sb.batch_no, ABS(bm.quantity) AS qty, sb.expiry_date"
		. " FROM " . TB_PREF . "batch_movements bm"
		. " INNER JOIN " . TB_PREF . "stock_batches sb ON sb.id = bm.batch_id"
		. " WHERE bm.trans_type = " . ST_CUSTDELIVERY
		. " AND bm.trans_no IN (" . $delivery_list . ")"
		. " AND sb.stock_id = " . db_escape($stock_id)
		. " AND bm.quantity < 0"
		. " ORDER BY sb.batch_no";
	return db_query($batch_sql, 'could not get invoice batches');
}

/**
 * The serial, batch, expiry and inspection data each line of a goods receipt recorded.
 *
 * @param int $grn_batch_id Goods receipt number
 * @return resource Rows of grn_items tracking columns with batch_code
 */
function get_grn_tracking_rows($grn_batch_id)
{
	$tracking_sql = "SELECT gi.po_detail_item, gi.item_code, gi.serial_numbers_json, gi.batch_id, gi.expiry_date,
	gi.manufacturing_date, gi.inspection_status,
	sb.batch_no AS batch_code
	FROM " . TB_PREF . "grn_items gi
	LEFT JOIN " . TB_PREF . "stock_batches sb ON gi.batch_id = sb.id
	WHERE gi.grn_batch_id = " . db_escape($grn_batch_id);
	return db_query($tracking_sql, 'could not get tracking data');
}

/**
 * Serial numbers an inventory adjustment moved for one item, with the status each moved to.
 *
 * @param int $trans_no Adjustment number
 * @param string $stock_id Item code
 * @return resource Rows with id, serial_no and to_status, by serial number
 */
function get_adjustment_serials($trans_no, $stock_id)
{
	$serial_sql = "SELECT DISTINCT sn.id, sn.serial_no, sm.to_status"
		. " FROM " . TB_PREF . "serial_movements sm"
		. " INNER JOIN " . TB_PREF . "serial_numbers sn ON sn.id = sm.serial_id"
		. " WHERE sm.trans_type = " . ST_INVADJUST
		. " AND sm.trans_no = " . (int)$trans_no
		. " AND sn.stock_id = " . db_escape($stock_id)
		. " ORDER BY sn.serial_no";
	return db_query($serial_sql, 'could not get adjustment serials');
}

/**
 * Batches an inventory adjustment moved for one item, with the quantity moved per batch.
 *
 * @param int $trans_no Adjustment number
 * @param string $stock_id Item code
 * @return resource Rows with id, batch_no, qty and expiry_date, by batch number
 */
function get_adjustment_batches($trans_no, $stock_id)
{
	$batch_sql = "SELECT sb.id, sb.batch_no, ABS(SUM(bm.quantity)) AS qty, sb.expiry_date"
		. " FROM " . TB_PREF . "batch_movements bm"
		. " INNER JOIN " . TB_PREF . "stock_batches sb ON sb.id = bm.batch_id"
		. " WHERE bm.trans_type = " . ST_INVADJUST
		. " AND bm.trans_no = " . (int)$trans_no
		. " AND sb.stock_id = " . db_escape($stock_id)
		. " GROUP BY sb.id, sb.batch_no, sb.expiry_date"
		. " ORDER BY sb.batch_no";
	return db_query($batch_sql, 'could not get adjustment batches');
}

/**
 * Serial numbers a location transfer moved for one item, with the status each moved to.
 *
 * @param int $trans_no Transfer number
 * @param string $stock_id Item code
 * @return resource Rows with id, serial_no and to_status, by serial number
 */
function get_transfer_serials($trans_no, $stock_id)
{
	$serial_sql = "SELECT DISTINCT sn.id, sn.serial_no, sm.to_status"
		. " FROM " . TB_PREF . "serial_movements sm"
		. " INNER JOIN " . TB_PREF . "serial_numbers sn ON sn.id = sm.serial_id"
		. " WHERE sm.trans_type = " . ST_LOCTRANSFER
		. " AND sm.trans_no = " . (int)$trans_no
		. " AND sn.stock_id = " . db_escape($stock_id)
		. " ORDER BY sn.serial_no";
	return db_query($serial_sql, 'could not get transfer serials');
}

/**
 * Batches a location transfer brought in for one item (the receiving movements).
 *
 * @param int $trans_no Transfer number
 * @param string $stock_id Item code
 * @return resource Rows with id, batch_no, qty and expiry_date, by batch number
 */
function get_transfer_batches($trans_no, $stock_id)
{
	$batch_sql = "SELECT DISTINCT sb.id, sb.batch_no, ABS(bm.quantity) AS qty, sb.expiry_date"
		. " FROM " . TB_PREF . "batch_movements bm"
		. " INNER JOIN " . TB_PREF . "stock_batches sb ON sb.id = bm.batch_id"
		. " WHERE bm.trans_type = " . ST_LOCTRANSFER
		. " AND bm.trans_no = " . (int)$trans_no
		. " AND sb.stock_id = " . db_escape($stock_id)
		. " AND bm.quantity > 0"
		. " ORDER BY sb.batch_no";
	return db_query($batch_sql, 'could not get transfer batches');
}

/**
 * Check the current campaign, including older executions with no physical hold. An item with an approved outcome no
 * longer counts. A lot on site waits for its own item; the items of its customers count only when it has none.
 */
function tracking_has_open_recall($serial_id, $batch_id)
{
	$matches = array();
	if ($serial_id)
		$matches[] = 'i.serial_id='.(int)$serial_id;
	if ($batch_id)
		$matches[] = '(i.serial_id IS NULL AND i.batch_id='.(int)$batch_id.' AND (i.customer_id IS NULL OR NOT EXISTS (SELECT s.id FROM '
			.TB_PREF.'recall_items s WHERE s.recall_id=i.recall_id AND s.batch_id=i.batch_id AND s.serial_id IS NULL AND s.customer_id IS NULL)))';
	if (!$matches)
		return false;
	$sql = "SELECT i.id FROM ".TB_PREF."recall_items i JOIN ".TB_PREF."recall_campaigns c ON c.id=i.recall_id
		WHERE c.status IN ('active','in_progress')
		AND i.status NOT IN ('released','scrapped','supplier_return','repaired','replaced','refunded','unreachable') AND (".implode(' OR ', $matches).") LIMIT 1 FOR UPDATE";
	$rows = db_query($sql, 'could not check recall holds');
	return !$rows || db_num_rows($rows) > 0;
}

/**
 * Whether goods released from a recall still wait for their inspection or failed it. Nobody can edit them back into use.
 *
 * @param int|null $serial_id Serial ID
 * @param int|null $batch_id Lot ID, for lots without serials
 * @return bool
 */
function recall_release_not_passed($serial_id, $batch_id)
{
	$row = db_fetch(db_query("SELECT SUM(result='pending') AS pending,SUM(accepted_qty) AS accepted,COUNT(*) AS checks FROM ".TB_PREF."quality_inspections
		WHERE inspection_type='recall' AND trans_no=(SELECT MAX(trans_no) FROM ".TB_PREF."quality_inspections WHERE inspection_type='recall' AND "
		.($serial_id ? 'serial_id='.(int)$serial_id : 'serial_id IS NULL AND batch_id='.(int)$batch_id).")", 'could not check recall inspections'));
	return $row && $row['checks'] > 0 && ($row['pending'] > 0 || $row['accepted'] <= 0);
}

/**
 * Whether a customer return may not put goods back into available stock because of a recall.
 *
 * @param int|null $serial_id   Serial ID
 * @param int|null $batch_id    Lot ID
 * @param int      $customer_id Customer of the return
 * @return bool
 */
function recall_blocks_restock($serial_id, $batch_id, $customer_id)
{
	if (!$serial_id && !$batch_id)
		return false;
	if (tracking_has_open_recall($serial_id, $batch_id))
		return true;
	$held = db_query($serial_id
		? "SELECT id FROM ".TB_PREF."serial_numbers WHERE status='recalled' AND id=".(int)$serial_id
		: "SELECT id FROM ".TB_PREF."stock_batches WHERE status='recalled' AND id=".(int)$batch_id, 'could not check recall hold');
	if (db_num_rows($held))
		return true;
	if ($serial_id)
		return false;
	$open = db_query("SELECT i.id FROM ".TB_PREF."recall_items i JOIN ".TB_PREF."recall_campaigns c ON c.id=i.recall_id
		WHERE c.status IN ('active','in_progress') AND i.serial_id IS NULL AND i.batch_id=".(int)$batch_id." AND i.customer_id=".(int)$customer_id."
		AND i.status NOT IN ('released','scrapped','supplier_return','repaired','replaced','refunded','unreachable')", 'could not check recalled customer lot');
	return db_num_rows($open) > 0;
}

/** Lock the tracked identity before releasing stock, even for a previously allocated task. */
function tracking_can_release($stock_id, $serial_id, $batch_id)
{
	if ($serial_id) {
		$serial = db_fetch(db_query("SELECT status,batch_id FROM ".TB_PREF."serial_numbers WHERE id=".(int)$serial_id
			." AND stock_id=".db_escape($stock_id)." AND inactive=0 FOR UPDATE", 'could not lock serial for release'));
		if (!$serial || $serial['status'] !== 'available' || ($batch_id && $serial['batch_id'] != $batch_id))
			return false;
		$pending = db_query("SELECT id FROM ".TB_PREF."quality_inspections WHERE serial_id=".(int)$serial_id
			." AND inspection_type IN ('incoming','recall') AND result='pending' FOR UPDATE", 'could not check serial inspection');
		if (db_num_rows($pending))
			return false;
		$batch_id = $serial['batch_id'];
	}
	if ($batch_id) {
		$batch = db_fetch(db_query("SELECT status FROM ".TB_PREF."stock_batches WHERE id=".(int)$batch_id
			." AND stock_id=".db_escape($stock_id)." AND inactive=0 FOR UPDATE", 'could not lock batch for release'));
		if (!$batch || $batch['status'] !== 'active')
			return false;
	}
	return !tracking_has_open_recall($serial_id, $batch_id);
}
