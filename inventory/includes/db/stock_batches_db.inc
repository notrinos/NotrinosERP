<?php
require_once(__DIR__.'/../../../includes/value_helpers.inc');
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
require_once __DIR__ . '/traceability_tracking_db.inc';

/**
 * Today for expiry dates, as an SQL value.
 *
 * Every check of an expiry date uses the day of the application. The database server can be in another time zone.
 *
 * @return string
 */
function stock_expiry_day_sql()
{
	return "'" . date('Y-m-d') . "'";
}

/**
 * Batch/Lot CRUD, queries, FEFO/FIFO allocation, expiry management,
 * movement logging, merge/split operations.
 *
 * Tables: 0_stock_batches, 0_batch_movements
 * Dependencies: serial_batch_db.inc (for generate_batch_number())
 */

/**
 * Valid batch statuses.
 *
 * @return array Associative array of status_code => display_label
 */
function get_batch_statuses() {
	return array(
		'active'     => _('Active'),
		'quarantine' => _('Quarantine'),
		'recalled'   => _('Recalled'),
		'expired'    => _('Expired'),
		'consumed'   => _('Consumed'),
		'scrapped'   => _('Scrapped'),
	);
}

/**
 * Get a human-readable label for a batch status.
 *
 * @param string $status Status code
 * @return string Translated label
 */
function get_batch_status_label($status) {
	if ($status === 'voided')
		return _('Voided');
	$statuses = get_batch_statuses();
	return isset($statuses[$status]) ? $statuses[$status] : $status;
}

/**
 * Get a CSS color for a batch status.
 *
 * @param string $status Status code
 * @return string CSS color string
 */
function get_batch_status_color($status) {
	$colors = array(
		'active'     => '#28a745',
		'quarantine' => '#ffc107',
		'recalled'   => '#dc3545',
		'expired'    => '#6c757d',
		'consumed'   => '#17a2b8',
		'scrapped'   => '#343a40',
	);
	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Days before expiry at which a batch gets a warning, as set in Item Tracking Settings.
 *
 * @return int 30 when nothing is set, as the settings page shows; 0 warns on the last day only
 */
function get_batch_expiry_warning_days() {
	$days = get_company_pref('expiry_warning_days');
	return is_numeric($days) ? max(0, (int)$days) : 30;
}

/**
 * Days before expiry at which a batch is critical: 30, or the whole warning period when that is shorter.
 *
 * @param int|null $warning_days Warning period; null for the company setting
 * @return int
 */
function get_batch_expiry_critical_days($warning_days = null) {
	return min(30, $warning_days === null ? get_batch_expiry_warning_days() : (int)$warning_days);
}

/**
 * Get a CSS color representing the expiry urgency of a batch.
 *
 * @param string|null $expiry_date SQL date string (Y-m-d) or null
 * @return string CSS color string — green (ok), yellow (warning), orange (soon), red (expired), grey (no expiry)
 */
function get_batch_expiry_color($expiry_date) {
	if (!$expiry_date)
		return '#999';

	$today = date('Y-m-d');
	if ($expiry_date < $today)
		return '#dc3545'; // red — expired

	$days_left = (int)((strtotime($expiry_date) - strtotime($today)) / 86400);
	$warning_days = get_batch_expiry_warning_days();

	if ($days_left <= get_batch_expiry_critical_days($warning_days))
		return '#fd7e14'; // orange — critical
	if ($days_left <= $warning_days)
		return '#ffc107'; // yellow — approaching expiry
	return '#28a745'; // green — ok
}

//----------------------------------------------------------------------
// CRUD Operations
//----------------------------------------------------------------------

/** Match the five-digit batch expiry field, including blank and explicit zero. */
function stock_batch_shelf_life_is_valid($days)
{
	return $days === null || $days === '' || ((is_string($days) || is_int($days))
		&& preg_match('/^[0-9]{1,5}$/D', trim((string)$days)));
}

/** Check optional company-format dates before converting or generating any lots. */
function stock_batch_dates_are_valid($manufactured, $expiry, $best_before = null, $retest = null)
{
	foreach (array($manufactured, $expiry, $best_before, $retest) as $date) {
		if ($date === null || $date === '')
			continue;
		if (!is_string($date) || !is_date($date))
			return false;
	}
	return !$manufactured || !$expiry || date2sql($manufactured) <= date2sql($expiry);
}

/**
 * Add a new batch record.
 *
 * @param string $batch_no           Batch/Lot number string
 * @param string $stock_id           Item code (FK to stock_master)
 * @param string $status             Initial status (default 'active')
 * @param string $manufacturing_date Manufacturing date
 * @param string $expiry_date        Expiry date
 * @param string $best_before_date   Best-before date
 * @param string $retest_date        Retest date
 * @param int    $shelf_life_days    Shelf life in days
 * @param int    $supplier_id        Supplier id
 * @param string $supplier_batch_no  Supplier's own batch number
 * @param int    $grn_id             GRN id that received this batch
 * @param int    $work_order_id      Work order that produced this batch
 * @param float  $initial_qty        Initial quantity received/produced
 * @param string $country_of_origin  Country of origin
 * @param string $certification      Quality certifications
 * @param string $notes              Notes
 * @return int The inserted batch id
 */
function add_stock_batch($batch_no, $stock_id, $status = 'active',
	$manufacturing_date = null, $expiry_date = null, $best_before_date = null,
	$retest_date = null, $shelf_life_days = null, $supplier_id = null,
	$supplier_batch_no = null, $grn_id = null, $work_order_id = null,
	$initial_qty = 0, $country_of_origin = null, $certification = null,
	$notes = null)
{
	if (!is_numeric($initial_qty) || !is_finite((float)$initial_qty) || $initial_qty < 0)
		return false;
	if (!stock_batch_shelf_life_is_valid($shelf_life_days)
		|| !stock_batch_dates_are_valid($manufacturing_date, $expiry_date, $best_before_date, $retest_date))
		return false;

	$sql = "INSERT INTO " . TB_PREF . "stock_batches (
		batch_no, stock_id, status, manufacturing_date, expiry_date,
		best_before_date, retest_date, shelf_life_days, supplier_id,
		supplier_batch_no, grn_id, work_order_id, initial_qty,
		country_of_origin, certification, notes, created_by, created_at
	) VALUES (
		" . db_escape($batch_no) . ",
		" . db_escape($stock_id) . ",
		" . db_escape($status) . ",
		" . ($manufacturing_date ? db_escape(date2sql($manufacturing_date)) : 'NULL') . ",
		" . ($expiry_date ? db_escape(date2sql($expiry_date)) : 'NULL') . ",
		" . ($best_before_date ? db_escape(date2sql($best_before_date)) : 'NULL') . ",
		" . ($retest_date ? db_escape(date2sql($retest_date)) : 'NULL') . ",
		" . ($shelf_life_days !== null && $shelf_life_days !== '' ? (int)$shelf_life_days : 'NULL') . ",
		" . ($supplier_id !== null && $supplier_id !== '' ? (int)$supplier_id : 'NULL') . ",
		" . db_escape($supplier_batch_no) . ",
		" . ($grn_id !== null && $grn_id !== '' ? (int)$grn_id : 'NULL') . ",
		" . ($work_order_id !== null && $work_order_id !== '' ? (int)$work_order_id : 'NULL') . ",
		" . (float)$initial_qty . ",
		" . db_escape($country_of_origin) . ",
		" . db_escape($certification) . ",
		" . db_escape($notes) . ",
		" . (int)$_SESSION['wa_current_user']->user . ",
		NOW()
	)";
		return traceability_dimension_guard('stock_batches', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'could not add stock batch') ? db_insert_id() : false;
	});
}

/**
 * Update an existing batch record.
 *
 * @param int    $id                 Batch record id
 * @param string $batch_no           Batch number string
 * @param string $status             Status
 * @param string $manufacturing_date Manufacturing date
 * @param string $expiry_date        Expiry date
 * @param string $best_before_date   Best-before date
 * @param string $retest_date        Retest date
 * @param int    $shelf_life_days    Shelf life days
 * @param int    $supplier_id        Supplier id
 * @param string $supplier_batch_no  Supplier batch number
 * @param int    $grn_id             GRN id
 * @param int    $work_order_id      Work order id
 * @param float  $initial_qty        Initial quantity
 * @param string $country_of_origin  Country
 * @param string $certification      Certifications
 * @param string $notes              Notes
 */
function update_stock_batch($id, $batch_no, $status = null,
	$manufacturing_date = null, $expiry_date = null, $best_before_date = null,
	$retest_date = null, $shelf_life_days = null, $supplier_id = null,
	$supplier_batch_no = null, $grn_id = null, $work_order_id = null,
	$initial_qty = null, $country_of_origin = null, $certification = null,
	$notes = null)
{
	if ($initial_qty !== null && (!is_numeric($initial_qty) || !is_finite((float)$initial_qty) || $initial_qty < 0))
		return false;
	if (!stock_batch_shelf_life_is_valid($shelf_life_days)
		|| !stock_batch_dates_are_valid($manufacturing_date, $expiry_date, $best_before_date, $retest_date))
		return false;

	$sets = array();
	$sets[] = "batch_no=" . db_escape($batch_no);

	if ($status !== null)
		$sets[] = "status=" . db_escape($status);

	// Null arguments omit a field. A submitted empty value explicitly clears it.
	// Date fields
	if ($manufacturing_date !== null)
		$sets[] = "manufacturing_date=" . ($manufacturing_date ? db_escape(date2sql($manufacturing_date)) : 'NULL');
	if ($expiry_date !== null)
		$sets[] = "expiry_date=" . ($expiry_date ? db_escape(date2sql($expiry_date)) : 'NULL');
	if ($best_before_date !== null)
		$sets[] = "best_before_date=" . ($best_before_date ? db_escape(date2sql($best_before_date)) : 'NULL');
	if ($retest_date !== null)
		$sets[] = "retest_date=" . ($retest_date ? db_escape(date2sql($retest_date)) : 'NULL');

	// Nullable integer fields
	if ($shelf_life_days !== null)
		$sets[] = "shelf_life_days=" . ($shelf_life_days !== '' ? (int)$shelf_life_days : 'NULL');
	if ($supplier_id !== null)
		$sets[] = "supplier_id=" . ($supplier_id !== '' ? (int)$supplier_id : 'NULL');
	if ($grn_id !== null)
		$sets[] = "grn_id=" . ($grn_id !== '' ? (int)$grn_id : 'NULL');
	if ($work_order_id !== null)
		$sets[] = "work_order_id=" . ($work_order_id !== '' ? (int)$work_order_id : 'NULL');

	// Other fields
	if ($supplier_batch_no !== null)
		$sets[] = "supplier_batch_no=" . db_escape($supplier_batch_no);
	if ($initial_qty !== null)
		$sets[] = "initial_qty=" . (float)$initial_qty;
	if ($country_of_origin !== null)
		$sets[] = "country_of_origin=" . db_escape($country_of_origin);
	if ($certification !== null)
		$sets[] = "certification=" . db_escape($certification);
	if ($notes !== null)
		$sets[] = "notes=" . db_escape($notes);

	$sql = "UPDATE " . TB_PREF . "stock_batches SET "
		. implode(', ', $sets)
		. " WHERE id=" . (int)$id;
		return traceability_dimension_write('stock_batches', (int)$id, array(), function() use ($sql, $id, $status, $manufacturing_date, $expiry_date) {
		// A partial edit must also respect the omitted date on the locked lot.
		if (($manufacturing_date === null) !== ($expiry_date === null)) {
			$dates = db_fetch_assoc(db_query("SELECT manufacturing_date, expiry_date FROM ".TB_PREF
				."stock_batches WHERE id=".(int)$id." FOR UPDATE"));
			if (!$dates || !stock_batch_dates_are_valid(
				$manufacturing_date ?? ($dates['manufacturing_date'] ? sql2date($dates['manufacturing_date']) : null),
				$expiry_date ?? ($dates['expiry_date'] ? sql2date($dates['expiry_date']) : null)))
				return false;
		}
		// Only an approved recall outcome takes a lot out of Recalled, and only a passed inspection frees it after that.
		if ($status !== null) {
			$current = db_fetch_assoc(db_query("SELECT status FROM ".TB_PREF."stock_batches WHERE id=".(int)$id, 'could not read batch status'));
			if ($status === 'active')
				require_once $GLOBALS['path_to_root'].'/inventory/includes/db/serial_batch_db.inc';
			if (!$current || $current['status'] === 'voided')
				return false;
			if ($current['status'] !== $status && ($current['status'] === 'recalled'
				|| ($status === 'active' && (tracking_has_open_recall(null, $id) || recall_release_not_passed(null, $id)))))
				return false;
		}
		return db_query($sql, 'could not update stock batch') ? true : false;
	}) ? true : false;
}

/**
 * Get a single batch record by id.
 *
 * @param int $id Batch record id
 * @return array|false Row array or false
 */
function get_stock_batch($id) {
	$sql = "SELECT b.*, sm.description AS item_description, sm.units AS item_units,
			COALESCE(sup.supp_name, '') AS supplier_name
		FROM " . TB_PREF . "stock_batches b
		LEFT JOIN " . TB_PREF . "stock_master sm ON b.stock_id = sm.stock_id
		LEFT JOIN " . TB_PREF . "suppliers sup ON b.supplier_id = sup.supplier_id
		WHERE b.id=" . (int)$id;
	$result = db_query($sql, 'could not get stock batch');
	return db_fetch($result);
}

/**
 * Get a batch by its batch_no string and stock_id.
 *
 * @param string $batch_no The batch number string
 * @param string $stock_id The item code
 * @return array|false Row array or false
 */
function get_stock_batch_by_code($batch_no, $stock_id=null) {
	$sql = "SELECT * FROM " . TB_PREF . "stock_batches
		WHERE batch_no=" . db_escape($batch_no);
	if ($stock_id !== null && $stock_id !== '')
		$sql .= " AND stock_id=" . db_escape($stock_id);
	$result = db_query($sql, 'could not get batch by code');
	return db_fetch($result);
}

/**
 * Every lot with this number. Different items can use the same lot number.
 *
 * @param string $batch_no Lot number as scanned or typed
 * @return array Rows with item_description and track_by, active lots first
 */
function get_stock_batches_by_code($batch_no) {
	$result = db_query("SELECT b.*, item.description AS item_description, item.track_by
		FROM " . TB_PREF . "stock_batches b
		LEFT JOIN " . TB_PREF . "stock_master item ON item.stock_id=b.stock_id
		WHERE b.batch_no=" . db_escape($batch_no) . " ORDER BY b.inactive, b.stock_id", 'could not get lots by code');
	$batches = array();
	while ($row = db_fetch($result))
		$batches[] = $row;
	return $batches;
}

/**
 * Search batches with flexible filters.
 *
 * @param string $stock_id     Filter by item ('' for all)
 * @param string $status       Filter by status ('' for all)
 * @param string $batch_like   Search batch_no with LIKE ('' for all)
 * @param bool   $show_inactive Include inactive records
 * @param string $expiry_filter 'expired'|'expiring_soon'|'ok'|'' for all
 * @param int    $supplier_id  Filter by supplier (0 for all)
 * @param int    $limit        Max rows (0 = unlimited)
 * @param int    $offset       Pagination offset
 * @return resource DB result
 */
function get_stock_batches($stock_id = '', $status = '', $batch_like = '',
	$show_inactive = false, $expiry_filter = '', $supplier_id = 0, $limit = 0, $offset = 0)
{
	$where = array();

	if ($stock_id !== '' && $stock_id !== null)
		$where[] = "b.stock_id=" . db_escape($stock_id);
	if ($status !== '' && $status !== null)
		$where[] = "b.status=" . db_escape($status);
	if ($batch_like !== '' && $batch_like !== null)
		$where[] = "b.batch_no LIKE " . db_escape('%' . $batch_like . '%');
	if (!$show_inactive)
		$where[] = "b.inactive=0";
	if ($supplier_id > 0)
		$where[] = "b.supplier_id=" . (int)$supplier_id;

	// Expiry filter
	if ($expiry_filter === 'expired')
		$where[] = "b.expiry_date IS NOT NULL AND b.expiry_date < " . stock_expiry_day_sql();
	elseif ($expiry_filter === 'expiring_soon')
		$where[] = "b.expiry_date IS NOT NULL AND b.expiry_date >= " . stock_expiry_day_sql() . " AND b.expiry_date <= DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL " . get_batch_expiry_warning_days() . " DAY)";
	elseif ($expiry_filter === 'ok')
		$where[] = "(b.expiry_date IS NULL OR b.expiry_date > DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL " . get_batch_expiry_warning_days() . " DAY))";

	$sql = "SELECT b.*, sm.description AS item_description,
			COALESCE(sup.supp_name, '') AS supplier_name,
			DATEDIFF(b.expiry_date, " . stock_expiry_day_sql() . ") AS days_until_expiry
		FROM " . TB_PREF . "stock_batches b
		LEFT JOIN " . TB_PREF . "stock_master sm ON b.stock_id = sm.stock_id
		LEFT JOIN " . TB_PREF . "suppliers sup ON b.supplier_id = sup.supplier_id";

	if (count($where) > 0)
		$sql .= " WHERE " . implode(' AND ', $where);

	$sql .= " ORDER BY b.expiry_date ASC, b.created_at DESC, b.id DESC";

	if ($limit > 0)
		$sql .= " LIMIT " . (int)$offset . ", " . (int)$limit;

	return db_query($sql, 'could not get stock batches');
}

/**
 * Count batches matching filters (for pagination).
 *
 * @param string $stock_id     Filter by item
 * @param string $status       Filter by status
 * @param string $batch_like   Search term
 * @param bool   $show_inactive Include inactive
 * @param string $expiry_filter Expiry filter
 * @param int    $supplier_id  Filter by supplier
 * @return int Total count
 */
function count_stock_batches($stock_id = '', $status = '', $batch_like = '',
	$show_inactive = false, $expiry_filter = '', $supplier_id = 0)
{
	$where = array();

	if ($stock_id !== '' && $stock_id !== null)
		$where[] = "stock_id=" . db_escape($stock_id);
	if ($status !== '' && $status !== null)
		$where[] = "status=" . db_escape($status);
	if ($batch_like !== '' && $batch_like !== null)
		$where[] = "batch_no LIKE " . db_escape('%' . $batch_like . '%');
	if (!$show_inactive)
		$where[] = "inactive=0";
	if ($supplier_id > 0)
		$where[] = "supplier_id=" . (int)$supplier_id;

	if ($expiry_filter === 'expired')
		$where[] = "expiry_date IS NOT NULL AND expiry_date < " . stock_expiry_day_sql();
	elseif ($expiry_filter === 'expiring_soon')
		$where[] = "expiry_date IS NOT NULL AND expiry_date >= " . stock_expiry_day_sql() . " AND expiry_date <= DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL " . get_batch_expiry_warning_days() . " DAY)";
	elseif ($expiry_filter === 'ok')
		$where[] = "(expiry_date IS NULL OR expiry_date > DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL " . get_batch_expiry_warning_days() . " DAY))";

	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "stock_batches";
	if (count($where) > 0)
		$sql .= " WHERE " . implode(' AND ', $where);

	$result = db_query($sql, 'could not count stock batches');
	$row = db_fetch_row($result);
	return (int)$row[0];
}

/**
 * Check if a batch number string already exists for an item.
 *
 * @param string $batch_no  Batch number string
 * @param string $stock_id  Item code
 * @param int    $exclude_id Exclude this record id (for updates)
 * @return bool True if duplicate exists
 */
function is_batch_number_duplicate($batch_no, $stock_id, $exclude_id = 0) {
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "stock_batches
		WHERE batch_no=" . db_escape($batch_no) . " AND stock_id=" . db_escape($stock_id);
	if ($exclude_id > 0)
		$sql .= " AND id<>" . (int)$exclude_id;
	$result = db_query($sql, 'could not check batch duplicate');
	$row = db_fetch_row($result);
	return $row[0] > 0;
}

/**
 * Check if a batch can be deleted (no movements exist).
 *
 * @param int $id Batch record id
 * @return bool|string True if deletable, error message string if not
 */
function can_delete_stock_batch($id) {
	// Check batch_movements
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "batch_movements WHERE batch_id=" . (int)$id;
	$result = db_query($sql, 'could not check batch movements');
	$row = db_fetch_row($result);
	if ($row[0] > 0)
		return _('Cannot delete this batch because it has movement history.');

	// Check serial numbers linked to this batch
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "serial_numbers WHERE batch_id=" . (int)$id;
	$result = db_query($sql, 'could not check batch serials');
	$row = db_fetch_row($result);
	if ($row[0] > 0)
		return _('Cannot delete this batch because it has serial numbers linked to it.');

	return true;
}

/**
 * Delete a batch record.
 *
 * @param int $id Batch record id
 */
function delete_stock_batch($id) {
	$sql = "DELETE FROM " . TB_PREF . "stock_batches WHERE id=" . (int)$id;
		return traceability_dimension_write('stock_batches', (int)$id, array(), function() use ($sql) {
		return db_query($sql, 'could not delete stock batch') ? true : false;
	}, true) ? true : false;
}

//----------------------------------------------------------------------
// Bulk operations
//----------------------------------------------------------------------

/**
 * Bulk-create batch numbers for an item using auto-generation.
 *
 * @param string $stock_id         Item code
 * @param int    $count            Number of batches to generate
 * @param string $status           Initial status
 * @param string $manufacturing_date Manufacturing date (shared)
 * @param string $expiry_date      Expiry date (shared, if null uses shelf_life auto-calc)
 * @param int    $supplier_id      Supplier id
 * @param float  $initial_qty      Initial quantity per batch
 * @param string $notes            Notes for all generated batches
 * @return array Array of generated batch_no strings
 */
function bulk_create_stock_batches($stock_id, $count, $status = 'active',
	$manufacturing_date = null, $expiry_date = null, $supplier_id = null,
	$initial_qty = 0, $notes = null)
{
	$count = parse_positive_integer_strict($count);
	if ($count === false || $count > 1000)
		return [];
	if (!is_numeric($initial_qty) || !is_finite((float)$initial_qty) || $initial_qty < 0)
		return array();
	if (!stock_batch_dates_are_valid($manufacturing_date, $expiry_date))
		return array();

	$generated = array();

	// Auto-calculate expiry from shelf_life if not provided
	if (!$expiry_date && $manufacturing_date) {
		$expiry_date = calculate_expiry_from_shelf_life($stock_id, $manufacturing_date);
	}

	begin_transaction();

	for ($i = 0; $i < $count; $i++) {
		$batch_no = generate_batch_number($stock_id);

		// Safety: ensure no duplicate
		$attempts = 0;
		while (is_batch_number_duplicate($batch_no, $stock_id) && $attempts < 10) {
			$batch_no = generate_batch_number($stock_id);
			$attempts++;
		}

		if (is_batch_number_duplicate($batch_no, $stock_id))
			$batch_no .= '-' . strtoupper(substr(md5(uniqid('', true)), 0, 4));

		if (!add_stock_batch($batch_no, $stock_id, $status,
			$manufacturing_date, $expiry_date, null, null, null,
			$supplier_id, null, null, null, $initial_qty, null, null, $notes)) {
			cancel_transaction();
			return array();
		}

		$generated[] = $batch_no;
	}

	commit_transaction();
	return $generated;
}

/**
 * Import batch numbers from a text string (one batch per line or comma-separated).
 *
 * @param string $stock_id     Item code
 * @param string $csv_text     Text with batch numbers
 * @param string $status       Initial status
 * @param string $expiry_date  Shared expiry date (optional)
 * @param int    $supplier_id  Supplier id
 * @param float  $initial_qty  Initial quantity per batch
 * @return array ['imported' => count, 'duplicates' => array, 'errors' => array]
 */
function import_stock_batches($stock_id, $csv_text, $status = 'active',
	$expiry_date = null, $supplier_id = null, $initial_qty = 0)
{
	if (!is_numeric($initial_qty) || !is_finite((float)$initial_qty) || $initial_qty < 0)
		return array('imported' => 0, 'duplicates' => array(), 'errors' => array(_('Enter a valid initial quantity.')));
	if (!stock_batch_dates_are_valid(null, $expiry_date))
		return array('imported' => 0, 'duplicates' => array(), 'errors' => array(_('Enter a valid expiry date.')));

	$result = array('imported' => 0, 'duplicates' => array(), 'errors' => array());

	$lines = preg_split('/[\r\n,]+/', $csv_text);

	begin_transaction();

	foreach ($lines as $line) {
		$batch_no = trim($line);
		if ($batch_no === '')
			continue;

		if (strlen($batch_no) > 100) {
			$result['errors'][] = sprintf(_('Batch "%s" exceeds maximum 100 characters.'), substr($batch_no, 0, 20) . '...');
			continue;
		}

		if (is_batch_number_duplicate($batch_no, $stock_id)) {
			$result['duplicates'][] = $batch_no;
			continue;
		}

		if (!add_stock_batch($batch_no, $stock_id, $status,
			null, $expiry_date, null, null, null,
			$supplier_id, null, null, null, $initial_qty, null, null, null)) {
			cancel_transaction();
			$result['imported'] = 0;
			$result['errors'][] = _('Could not import the batches.');
			return $result;
		}
		$result['imported']++;
	}

	commit_transaction();
	return $result;
}

//----------------------------------------------------------------------
// Status management
//----------------------------------------------------------------------

/**
 * Update batch status and optionally log a movement.
 *
 * @param int    $batch_id   Batch record id
 * @param string $new_status New status
 * @param string $notes      Notes
 */
function update_batch_status($batch_id, $new_status, $notes = '') {
	$sql = "UPDATE " . TB_PREF . "stock_batches SET status=" . db_escape($new_status)
		. " WHERE id=" . (int)$batch_id;
		traceability_dimension_update('stock_batches', $batch_id, $sql, 'could not update batch status');
}

/**
 * Mark reviewed batches as expired when they are still active and past their expiry date, with an entry in their history.
 *
 * @param array $batch_ids Ids of the batches that the user saw and confirmed
 * @return int Number of batches expired
 */
function auto_expire_batches($batch_ids) {
	$ids = implode(',', array_filter(array_map('intval', (array)$batch_ids)));
	// Each batch is expired under the writer fence; one refusal unwinds the whole sweep (it throws).
	if ($ids === '' || !begin_transaction())
		return 0;
	$rows = db_query("SELECT id FROM " . TB_PREF . "stock_batches
		WHERE id IN (" . $ids . ") AND status='active' AND inactive=0 AND expiry_date IS NOT NULL AND expiry_date < " . stock_expiry_day_sql() . " ORDER BY id FOR UPDATE",
		'could not find expired batches');
	$expired = array();
	while ($rows && ($row = db_fetch_assoc($rows)))
		$expired[] = (int)$row['id'];
	foreach ($expired as $expired_id) {
		traceability_dimension_update('stock_batches', $expired_id,
			"UPDATE " . TB_PREF . "stock_batches SET status='expired' WHERE id=" . $expired_id,
			'could not auto-expire batches');
		add_batch_movement($expired_id, 0, 0, '', null, 0, Today(), '', sprintf(_('Status changed from %s to %s'),
			get_batch_status_label('active'), get_batch_status_label('expired')));
	}
	if (!commit_transaction()) {
		cancel_transaction();
		return 0;
	}

	return count($expired);
}

//----------------------------------------------------------------------
// Movement logging
//----------------------------------------------------------------------

/**
 * Add a batch movement record.
 *
 * @param int    $batch_id      Batch record id
 * @param int    $trans_type    Transaction type
 * @param int    $trans_no      Transaction number
 * @param string $loc_code      Location code
 * @param int    $wh_loc_id     Bin location id
 * @param float  $quantity      Quantity moved (+inbound, -outbound)
 * @param string $tran_date     Movement date
 * @param string $reference     Reference string
 * @param string $notes         Notes
 * @param int    $stock_move_id FK to stock_moves.trans_id
 * @return int Inserted movement id
 */
function add_batch_movement($batch_id, $trans_type, $trans_no, $loc_code,
	$wh_loc_id = null, $quantity = 0, $tran_date = null, $reference = '',
	$notes = '', $stock_move_id = null)
{
	if ($tran_date === null)
		$tran_date = Today();

	$sql = "INSERT INTO " . TB_PREF . "batch_movements (
		batch_id, trans_type, trans_no, loc_code, wh_loc_id,
		quantity, tran_date, reference, notes,
		stock_move_id, created_by, created_at
	) VALUES (
		" . (int)$batch_id . ",
		" . (int)$trans_type . ",
		" . (int)$trans_no . ",
		" . db_escape($loc_code) . ",
		" . ($wh_loc_id !== null ? (int)$wh_loc_id : 'NULL') . ",
		" . (float)$quantity . ",
		" . db_escape(date2sql($tran_date)) . ",
		" . db_escape($reference) . ",
		" . db_escape($notes) . ",
		" . ($stock_move_id !== null ? (int)$stock_move_id : 'NULL') . ",
		" . (int)$_SESSION['wa_current_user']->user . ",
		NOW()
	)";
	db_query($sql, 'could not add batch movement');
	return db_insert_id();
}

/**
 * Get movement history for a batch.
 *
 * @param int $batch_id Batch record id
 * @return resource DB result
 */
function get_batch_movements($batch_id) {
	$sql = "SELECT bm.*,
			COALESCE(loc.location_name, bm.loc_code) AS location_name
		FROM " . TB_PREF . "batch_movements bm
		LEFT JOIN " . TB_PREF . "locations loc ON bm.loc_code = loc.loc_code
		WHERE bm.batch_id=" . (int)$batch_id
		. " ORDER BY bm.tran_date DESC, bm.id DESC";
	return db_query($sql, 'could not get batch movements');
}

/**
 * Count movements for a batch.
 *
 * @param int $batch_id Batch record id
 * @return int
 */
function count_batch_movements($batch_id) {
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "batch_movements WHERE batch_id=" . (int)$batch_id;
	$result = db_query($sql, 'could not count batch movements');
	$row = db_fetch_row($result);
	return (int)$row[0];
}

/**
 * Get the current total quantity for a batch across all locations (from movements).
 *
 * @param int    $batch_id Batch record id
 * @param string $loc_code Location code ('' for all locations)
 * @return float Total quantity
 */
function get_batch_quantity_on_hand($batch_id, $loc_code = '') {
	$sql = "SELECT COALESCE(SUM(quantity), 0) FROM " . TB_PREF . "batch_movements
		WHERE batch_id=" . (int)$batch_id;
	if ($loc_code !== '' && $loc_code !== null)
		$sql .= " AND loc_code=" . db_escape($loc_code);
	$result = db_query($sql, 'could not get batch qty on hand');
	$row = db_fetch_row($result);
	return (float)$row[0];
}

/**
 * Get batch quantity breakdown by location.
 *
 * @param int $batch_id Batch record id
 * @return resource DB result with loc_code, location_name, qty
 */
function get_batch_location_breakdown($batch_id) {
	$sql = "SELECT bm.loc_code,
			COALESCE(loc.location_name, bm.loc_code) AS location_name,
			SUM(bm.quantity) AS qty
		FROM " . TB_PREF . "batch_movements bm
		LEFT JOIN " . TB_PREF . "locations loc ON bm.loc_code = loc.loc_code
		WHERE bm.batch_id=" . (int)$batch_id . "
		GROUP BY bm.loc_code
		HAVING qty <> 0
		ORDER BY loc.location_name";
	return db_query($sql, 'could not get batch location breakdown');
}

//----------------------------------------------------------------------
// FEFO / FIFO allocation
//----------------------------------------------------------------------

/**
 * Get batches available for allocation, ordered by FEFO (First Expiry, First Out).
 * Returns only active batches with qty > 0.
 *
 * @param string $stock_id  Item code
 * @param string $loc_code  Location code ('' for all)
 * @param float  $qty_needed Quantity needed (0 = return all)
 * @param bool   $include_expired Whether expired lots are listed too
 * @return array Array of [batch_id, batch_no, expiry_date, qty_available, days_until_expiry]
 */
function get_fefo_batches($stock_id, $loc_code = '', $qty_needed = 0, $include_expired = true) {
	$where = "b.stock_id=" . db_escape($stock_id) . " AND b.status='active' AND b.inactive=0";
	if (!$include_expired)
		$where .= " AND (b.expiry_date IS NULL OR b.expiry_date >= " . db_escape(date('Y-m-d')) . ")";
	if ($loc_code !== '' && $loc_code !== null)
		$where .= " AND bm.loc_code=" . db_escape($loc_code);

	$sql = "SELECT b.id AS batch_id, b.batch_no, b.expiry_date,
			SUM(bm.quantity) AS qty_available,
			DATEDIFF(b.expiry_date, " . stock_expiry_day_sql() . ") AS days_until_expiry
		FROM " . TB_PREF . "stock_batches b
		INNER JOIN " . TB_PREF . "batch_movements bm ON b.id = bm.batch_id
		WHERE ".$where."
		GROUP BY b.id
		HAVING qty_available > 0
		ORDER BY CASE WHEN b.expiry_date IS NULL THEN 1 ELSE 0 END,
				 b.expiry_date ASC, b.created_at ASC, b.id ASC";

	$result = db_query($sql, 'could not get FEFO batches');
	$batches = array();
	$allocated = 0;

	while ($row = db_fetch($result)) {
		$batches[] = $row;
		$allocated += $row['qty_available'];
		if ($qty_needed > 0 && $allocated >= $qty_needed)
			break;
	}

	return $batches;
}

/**
 * Get batches available for allocation, ordered by FIFO (First In, First Out).
 *
 * @param string $stock_id  Item code
 * @param string $loc_code  Location code ('' for all)
 * @param float  $qty_needed Quantity needed (0 = return all)
 * @return array Array of batch rows ordered by creation date
 */
function get_fifo_batches($stock_id, $loc_code = '', $qty_needed = 0) {
	$where = "b.stock_id=" . db_escape($stock_id) . " AND b.status='active' AND b.inactive=0";
	if ($loc_code !== '' && $loc_code !== null)
		$where .= " AND bm.loc_code=" . db_escape($loc_code);

	$sql = "SELECT b.id AS batch_id, b.batch_no, b.expiry_date,
			SUM(bm.quantity) AS qty_available,
			DATEDIFF(b.expiry_date, " . stock_expiry_day_sql() . ") AS days_until_expiry
		FROM " . TB_PREF . "stock_batches b
		INNER JOIN " . TB_PREF . "batch_movements bm ON b.id = bm.batch_id
		WHERE ".$where."
		GROUP BY b.id
		HAVING qty_available > 0
		ORDER BY b.created_at ASC, b.id ASC";

	$result = db_query($sql, 'could not get FIFO batches');
	$batches = array();
	$allocated = 0;

	while ($row = db_fetch($result)) {
		$batches[] = $row;
		$allocated += $row['qty_available'];
		if ($qty_needed > 0 && $allocated >= $qty_needed)
			break;
	}

	return $batches;
}

/**
 * Get batches available for allocation, ordered by LIFO (Last In, First Out).
 *
 * @param string $stock_id  Item code
 * @param string $loc_code  Location code ('' for all)
 * @param float  $qty_needed Quantity needed (0 = return all)
 * @return array Array of batch rows ordered by reverse creation date
 */
function get_lifo_batches($stock_id, $loc_code = '', $qty_needed = 0) {
	$where = "b.stock_id=" . db_escape($stock_id) . " AND b.status='active' AND b.inactive=0";
	if ($loc_code !== '' && $loc_code !== null)
		$where .= " AND bm.loc_code=" . db_escape($loc_code);

	$sql = "SELECT b.id AS batch_id, b.batch_no, b.expiry_date,
			SUM(bm.quantity) AS qty_available,
			DATEDIFF(b.expiry_date, " . stock_expiry_day_sql() . ") AS days_until_expiry
		FROM " . TB_PREF . "stock_batches b
		INNER JOIN " . TB_PREF . "batch_movements bm ON b.id = bm.batch_id
		WHERE ".$where."
		GROUP BY b.id
		HAVING qty_available > 0
		ORDER BY b.created_at DESC, b.id DESC";

	$result = db_query($sql, 'could not get LIFO batches');
	$batches = array();
	$allocated = 0;

	while ($row = db_fetch($result)) {
		$batches[] = $row;
		$allocated += $row['qty_available'];
		if ($qty_needed > 0 && $allocated >= $qty_needed)
			break;
	}

	return $batches;
}

/**
 * Resolve the strategy used by batch allocation.
 *
 * @param string $stock_id Item code
 * @param string $loc_code Location code
 * @return string
 */
function resolve_batch_allocation_strategy($stock_id, $loc_code = '') {
	$removal_engine_path = dirname(dirname(dirname(__FILE__))) . '/warehouse/includes/removal_engine.inc';
	if (file_exists($removal_engine_path)) {
		include_once($removal_engine_path);
	}

	if (function_exists('resolve_removal_strategy') && $loc_code !== '' && $loc_code !== null) {
		$resolution = resolve_removal_strategy($stock_id, $loc_code);
		if (isset($resolution['strategy']) && function_exists('is_valid_removal_strategy')
			&& is_valid_removal_strategy($resolution['strategy'])) {
			return $resolution['strategy'];
		}
	}

	$item = stock_master_entity::find($stock_id);
	if (isset($item['removal_strategy']) && $item['removal_strategy']) {
		if (function_exists('is_valid_removal_strategy')) {
			return is_valid_removal_strategy($item['removal_strategy']) ? $item['removal_strategy'] : 'fefo';
		}
		return in_array($item['removal_strategy'], array('fifo', 'fefo', 'lifo')) ? $item['removal_strategy'] : 'fefo';
	}

	return 'fefo';
}

/**
 * When Enforce FEFO is on, name a lot that expires earlier and could be issued instead of the chosen ones.
 *
 * @param string $stock_id  Item code
 * @param string $loc_code  Location code
 * @param array  $chosen    Chosen quantity by lot id
 * @param float  $automatic Quantity of the same document that takes the earliest lots without a choice
 * @return string Reason to refuse the choice, or ''
 */
function get_fefo_refusal($stock_id, $loc_code, $chosen, $automatic = 0) {
	if (get_company_pref('enforce_fefo') != 1 || !$chosen)
		return '';
	$earlier = null; // First lot with units left. The lots are sorted, so every other date is later.
	foreach (get_fefo_batches($stock_id, $loc_code) as $batch) {
		if ($batch['expiry_date'] && $batch['expiry_date'] < date('Y-m-d'))
			continue;
		$taken = isset($chosen[$batch['batch_id']]) ? (float)$chosen[$batch['batch_id']] : 0;
		if ($taken > 0 && $earlier && $batch['expiry_date'] !== $earlier['expiry_date'])
			return sprintf(_('Lot %s of item %s expires before lot %s and still has stock at %s. Enforce FEFO is on, so issue it first.'),
				$earlier['batch_no'], $stock_id, $batch['batch_no'], $loc_code);
		if ($earlier)
			continue;
		$left = get_batch_issuable_quantity($batch['batch_id'], $loc_code) - $taken;
		$used = min(max(0, $left), $automatic);
		$automatic -= $used;
		if ($left - $used > 0.000001)
			$earlier = $batch;
	}
	return '';
}

/** Quantity of a lot that a document can take now. At a site with bins, goods that wait for putaway do not count. */
function get_batch_issuable_quantity($batch_id, $loc_code) {
	$quantity = batch_dispatch_quantity($batch_id, $loc_code);
	$bins = db_fetch(db_query("SELECT site.wh_enabled, (SELECT SUM(stock.qty_available) FROM ".TB_PREF."wh_bin_stock stock
			JOIN ".TB_PREF."wh_locations bin ON bin.loc_id=stock.wh_loc_id
			WHERE bin.warehouse_loc_code=site.loc_code AND stock.batch_id=".(int)$batch_id." AND stock.stock_status='available') AS qty
		FROM ".TB_PREF."locations site WHERE site.loc_code=".db_escape($loc_code), 'could not read lot quantity in bins'));
	return $bins && $bins['wh_enabled'] ? min($quantity, (float)$bins['qty']) : $quantity;
}

/**
 * Allocate batch quantities using the configured removal strategy hierarchy. Expired lots are left out by default.
 *
 * @param string $stock_id  Item code
 * @param float  $qty       Quantity to allocate
 * @param string $loc_code  Location code
 * @param bool   $include_expired Whether expired lots may be chosen
 * @return array Array of ['batch_id' => id, 'batch_no' => no, 'qty' => allocated_qty]
 */
function allocate_batches($stock_id, $qty, $loc_code = '', $include_expired = false) {
	if ((float)$qty <= 0)
		return array();

	$strategy = resolve_batch_allocation_strategy($stock_id, $loc_code);

	if ($strategy === 'fifo') {
		$available = get_fifo_batches($stock_id, $loc_code);
	} elseif ($strategy === 'lifo') {
		$available = get_lifo_batches($stock_id, $loc_code);
	} else {
		$available = get_fefo_batches($stock_id, $loc_code);
	}

	$allocations = array();
	$remaining = $qty;

	foreach ($available as $batch) {
		if ($remaining <= 0)
			break;
		if (!$include_expired && $batch['expiry_date'] && $batch['expiry_date'] < date('Y-m-d'))
			continue;

		if ($loc_code !== '')
			$batch['qty_available'] = min($batch['qty_available'], batch_dispatch_quantity($batch['batch_id'], $loc_code));
		$alloc = min($batch['qty_available'], $remaining);
		if ($alloc <= 0)
			continue;
		$allocations[] = array(
			'batch_id' => $batch['batch_id'],
			'batch_no' => $batch['batch_no'],
			'qty' => $alloc,
			'expiry_date' => $batch['expiry_date'],
		);
		$remaining -= $alloc;
	}

	return $allocations;
}

//----------------------------------------------------------------------
// Merge / Split operations
//----------------------------------------------------------------------

/**
 * Merge multiple batches into a target batch.
 * Moves all remaining quantities from source batches to the target batch.
 *
 * @param int   $target_batch_id  The batch to merge into
 * @param array $source_batch_ids Array of batch IDs to merge from
 * @param string $loc_code        Location code
 * @param string $notes           Merge notes
 * @return array ['merged_qty' => total, 'source_count' => count]
 */
function merge_batches($target_batch_id, $source_batch_ids, $loc_code, $notes = '') {
	$merged_qty = 0;
	$source_count = 0;

	begin_transaction();

	$target = get_stock_batch($target_batch_id);
	if (!$target) {
		commit_transaction();
		return array('merged_qty' => 0, 'source_count' => 0);
	}

	foreach ($source_batch_ids as $source_id) {
		$source_id = (int)$source_id;
		if ($source_id == $target_batch_id)
			continue;

		$source_qty = get_batch_quantity_on_hand($source_id, $loc_code);
		if ($source_qty <= 0)
			continue;

		// Move qty out of source
		add_batch_movement($source_id, 0, 0, $loc_code, null, -$source_qty,
			Today(), '', sprintf(_('Merged into batch #%d'), $target_batch_id));

		// Move qty into target
		add_batch_movement($target_batch_id, 0, 0, $loc_code, null, $source_qty,
			Today(), '', sprintf(_('Merged from batch #%d. %s'), $source_id, $notes));

		// Mark source as consumed if no qty left anywhere
		$total_remaining = get_batch_quantity_on_hand($source_id);
		if ($total_remaining <= 0)
			update_batch_status($source_id, 'consumed');

		$merged_qty += $source_qty;
		$source_count++;
	}

	commit_transaction();
	return array('merged_qty' => $merged_qty, 'source_count' => $source_count);
}

/** Identify the movement history shown on a split form so stale submissions can be refused. */
function batch_last_movement_id($batch_id) {
	$row = db_fetch(db_query("SELECT MAX(id) AS last_id FROM ".TB_PREF."batch_movements WHERE batch_id=".(int)$batch_id,
		'could not read latest batch movement'));
	return (int)$row['last_id'];
}

/**
 * Split a quantity from a source batch into a new batch.
 *
 * @param int    $source_batch_id Source batch id
 * @param float  $split_qty       Quantity to split off
 * @param string $new_batch_no    New batch number (null = auto-generate)
 * @param string $loc_code        Location code
 * @param string $notes           Split notes
 * @return int|false New batch id or false on failure
 */
function split_batch($source_batch_id, $split_qty, $new_batch_no = null, $loc_code = '', $notes = '', $expected_movement = null) {
	if (!is_numeric($split_qty) || !is_finite((float)$split_qty) || $split_qty <= 0 || round($split_qty, 4) != $split_qty
		|| !$loc_code || !begin_transaction())
		return false;

	$source = db_fetch(db_query("SELECT b.*, w.wh_enabled, m.track_by FROM ".TB_PREF."stock_batches b
		JOIN ".TB_PREF."stock_master m ON m.stock_id=b.stock_id
		JOIN ".TB_PREF."locations w ON w.loc_code=".db_escape($loc_code)." AND w.inactive=0
		WHERE b.id=".(int)$source_batch_id." AND b.inactive=0 AND b.status='active' FOR UPDATE", 'could not lock split batch'));
	if (!$source || in_array($source['track_by'], array('serial', 'both', 'serial_batch'), true)
		|| ($expected_movement !== null && (int)$expected_movement !== batch_last_movement_id($source_batch_id))) {
		cancel_transaction();
		return false;
	}
	$available = round(get_batch_quantity_on_hand($source_batch_id, $loc_code), 4);
	if ($split_qty > $available) {
		cancel_transaction();
		return false;
	}

	// Relabel free quantities in bin order. No physical move or change of occupied capacity.
	$plan = array();
	if ($source['wh_enabled']) {
		global $path_to_root;
		require_once $path_to_root.'/inventory/warehouse/includes/db/warehouse_config_tracking_db.inc';
		$bins = db_query("SELECT bs.*, b.is_active FROM ".TB_PREF."wh_bin_stock bs
			JOIN ".TB_PREF."wh_locations b ON b.loc_id=bs.wh_loc_id
			WHERE bs.batch_id=".(int)$source_batch_id." AND b.warehouse_loc_code=".db_escape($loc_code)."
			ORDER BY bs.wh_loc_id,bs.id FOR UPDATE", 'could not lock batch bins');
		$remaining = $split_qty;
		$total = 0;
		while ($bin = db_fetch($bins)) {
			if ($bin['serial_id'] || $bin['stock_id'] !== $source['stock_id'] || $bin['qty_on_hand'] < 0
				|| $bin['qty_reserved'] < 0 || $bin['qty_available'] < 0
				|| round($bin['qty_available'] + $bin['qty_reserved'], 4) > $bin['qty_on_hand']) {
				cancel_transaction();
				return false;
			}
			$total += $bin['qty_on_hand'];
			if (!$bin['is_active'] || $bin['stock_status'] !== 'available' || $bin['qty_available'] <= 0 || $remaining <= 0)
				continue;
			$take = min($remaining, (float)$bin['qty_available']);
			$plan[] = array($bin, $take);
			$remaining = round($remaining - $take, 4);
		}
		if ($remaining > 0 || round($total, 4) != $available) {
			cancel_transaction();
			return false;
		}
	}

	// Generate batch number if not provided
	if (!$new_batch_no) {
		include_once(dirname(__FILE__) . '/serial_batch_db.inc');
		$new_batch_no = generate_batch_number($source['stock_id']);
		$attempts = 0;
		while (is_batch_number_duplicate($new_batch_no, $source['stock_id']) && $attempts < 10) {
			$new_batch_no = generate_batch_number($source['stock_id']);
			$attempts++;
		}
	}

	if (!$new_batch_no || is_batch_number_duplicate($new_batch_no, $source['stock_id'])) {
		cancel_transaction();
		return false;
	}

	// Create new batch with same attributes as source
	$new_id = add_stock_batch(
		$new_batch_no,
		$source['stock_id'],
		$source['status'],
		$source['manufacturing_date'] ? sql2date($source['manufacturing_date']) : null,
		$source['expiry_date'] ? sql2date($source['expiry_date']) : null,
		$source['best_before_date'] ? sql2date($source['best_before_date']) : null,
		$source['retest_date'] ? sql2date($source['retest_date']) : null,
		$source['shelf_life_days'],
		$source['supplier_id'],
		$source['supplier_batch_no'],
		$source['grn_id'],
		$source['work_order_id'],
		$split_qty,
		$source['country_of_origin'],
		$source['certification'],
		sprintf(_('Split from batch %s. %s'), $source['batch_no'], $notes)
	);

	if (!$new_id) {
		cancel_transaction();
		return false;
	}
	if ($source['batch_cost'] !== null)
		traceability_dimension_update('stock_batches', $new_id, "UPDATE ".TB_PREF."stock_batches SET batch_cost="
			.(float)$source['batch_cost']." WHERE id=".(int)$new_id, 'could not copy batch cost');

	if (!$plan)
		$plan[] = array(null, $split_qty);
	foreach ($plan as list($bin, $qty)) {
		$bin_id = $bin['wh_loc_id'] ?? null;
		if ($bin) {
			warehouse_config_dimension_guard('wh_bin_stock', $bin['id'], array(), function() use ($bin, $qty) {
				return db_query("UPDATE ".TB_PREF."wh_bin_stock SET qty_on_hand=qty_on_hand-".(float)$qty
					.",qty_available=qty_available-".(float)$qty." WHERE id=".(int)$bin['id'], 'could not reduce source bin');
			});
			warehouse_config_dimension_guard('wh_bin_stock', null, array('custom_data'=>null), function() use ($bin, $qty, $new_id) {
				return db_query("INSERT INTO ".TB_PREF."wh_bin_stock (wh_loc_id,stock_id,batch_id,qty_on_hand,qty_available,expiry_date)
					SELECT wh_loc_id,stock_id,".(int)$new_id.",".(float)$qty.",".(float)$qty.",expiry_date
					FROM ".TB_PREF."wh_bin_stock WHERE id=".(int)$bin['id'], 'could not assign split bin');
			});
		}
		add_batch_movement($source_batch_id, 0, 0, $loc_code, $bin_id, -$qty,
			Today(), '', sprintf(_('Split to new batch #%d (%s)'), $new_id, $new_batch_no));
		add_batch_movement($new_id, 0, 0, $loc_code, $bin_id, $qty,
			Today(), '', sprintf(_('Split from batch #%d (%s)'), $source_batch_id, $source['batch_no']));
	}
	if (!commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return $new_id;
}

//----------------------------------------------------------------------
// Summary / statistics
//----------------------------------------------------------------------

/**
 * Get batch counts grouped by status for an item (or all items).
 *
 * @param string $stock_id Item code ('' for all items)
 * @return array Associative array of status => count
 */
function get_batch_status_summary($stock_id = '') {
	$where = '';
	if ($stock_id !== '' && $stock_id !== null)
		$where = " WHERE stock_id=" . db_escape($stock_id);

	$sql = "SELECT status, COUNT(*) AS cnt FROM " . TB_PREF . "stock_batches" . $where
		. " GROUP BY status ORDER BY FIELD(status, 'active', 'quarantine', 'recalled', 'expired', 'consumed', 'scrapped')";

	$result = db_query($sql, 'could not get batch status summary');
	$summary = array();
	while ($row = db_fetch($result))
		$summary[$row['status']] = (int)$row['cnt'];

	return $summary;
}

/**
 * Get expiry summary — counts of batches in each expiry category. Every active batch counts once.
 *
 * @param string $stock_id Item code ('' for all)
 * @return array ['expired' => int, 'critical' => int, 'warning' => int, 'ok' => int, 'no_expiry' => int]
 */
function get_batch_expiry_summary($stock_id = '') {
	$where_base = "status='active' AND inactive=0";
	if ($stock_id !== '' && $stock_id !== null)
		$where_base .= " AND stock_id=" . db_escape($stock_id);

	$summary = array('expired' => 0, 'critical' => 0, 'warning' => 0, 'ok' => 0, 'no_expiry' => 0);

	$warning_days = get_batch_expiry_warning_days();
	$critical_days = get_batch_expiry_critical_days($warning_days);

	// Expired
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "stock_batches WHERE ".$where_base." AND expiry_date IS NOT NULL AND expiry_date < " . stock_expiry_day_sql();
	$result = db_query($sql, 'expiry summary');
	$row = db_fetch_row($result);
	$summary['expired'] = (int)$row[0];

	// Critical
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "stock_batches WHERE ".$where_base." AND expiry_date IS NOT NULL AND expiry_date >= " . stock_expiry_day_sql() . " AND expiry_date <= DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL ".$critical_days." DAY)";
	$result = db_query($sql, 'expiry summary');
	$row = db_fetch_row($result);
	$summary['critical'] = (int)$row[0];

	// Warning (after critical_days, up to warning_days)
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "stock_batches WHERE ".$where_base." AND expiry_date IS NOT NULL AND expiry_date > DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL ".$critical_days." DAY) AND expiry_date <= DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL ".(int)$warning_days." DAY)";
	$result = db_query($sql, 'expiry summary');
	$row = db_fetch_row($result);
	$summary['warning'] = (int)$row[0];

	// OK (beyond warning_days)
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "stock_batches WHERE ".$where_base." AND expiry_date IS NOT NULL AND expiry_date > DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL ".(int)$warning_days." DAY)";
	$result = db_query($sql, 'expiry summary');
	$row = db_fetch_row($result);
	$summary['ok'] = (int)$row[0];

	// No expiry date
	$sql = "SELECT COUNT(*) FROM " . TB_PREF . "stock_batches WHERE ".$where_base." AND expiry_date IS NULL";
	$result = db_query($sql, 'expiry summary');
	$row = db_fetch_row($result);
	$summary['no_expiry'] = (int)$row[0];

	return $summary;
}

/**
 * Get batches that are expiring within a given number of days (for dashboard/alerts).
 *
 * @param int    $days     Number of days from today
 * @param string $stock_id Item code ('' for all)
 * @param int    $limit    Max rows
 * @return resource DB result
 */
function get_expiring_batches($days = 90, $stock_id = '', $limit = 50) {
	$where = "b.status='active' AND b.inactive=0 AND b.expiry_date IS NOT NULL
		AND b.expiry_date >= " . stock_expiry_day_sql() . " AND b.expiry_date <= DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL " . (int)$days . " DAY)";

	if ($stock_id !== '' && $stock_id !== null)
		$where .= " AND b.stock_id=" . db_escape($stock_id);

	$sql = "SELECT b.*, sm.description AS item_description,
			DATEDIFF(b.expiry_date, " . stock_expiry_day_sql() . ") AS days_until_expiry,
			COALESCE(sup.supp_name, '') AS supplier_name
		FROM " . TB_PREF . "stock_batches b
		LEFT JOIN " . TB_PREF . "stock_master sm ON b.stock_id = sm.stock_id
		LEFT JOIN " . TB_PREF . "suppliers sup ON b.supplier_id = sup.supplier_id
		WHERE ".$where."
		ORDER BY b.expiry_date ASC
		LIMIT " . (int)$limit;

	return db_query($sql, 'could not get expiring batches');
}

/**
 * Get already-expired batches still marked as active (candidates for auto-expire).
 *
 * @param string $stock_id Item code ('' for all)
 * @param int    $limit    Max rows
 * @return resource DB result
 */
function get_expired_active_batches($stock_id = '', $limit = 50) {
	$where = "b.status='active' AND b.inactive=0 AND b.expiry_date IS NOT NULL AND b.expiry_date < " . stock_expiry_day_sql();

	if ($stock_id !== '' && $stock_id !== null)
		$where .= " AND b.stock_id=" . db_escape($stock_id);

	$sql = "SELECT b.*, sm.description AS item_description,
			DATEDIFF(" . stock_expiry_day_sql() . ", b.expiry_date) AS days_past_expiry,
			COALESCE(sup.supp_name, '') AS supplier_name
		FROM " . TB_PREF . "stock_batches b
		LEFT JOIN " . TB_PREF . "stock_master sm ON b.stock_id = sm.stock_id
		LEFT JOIN " . TB_PREF . "suppliers sup ON b.supplier_id = sup.supplier_id
		WHERE ".$where."
		ORDER BY b.expiry_date ASC
		LIMIT " . (int)$limit;

	return db_query($sql, 'could not get expired active batches');
}

/**
 * Get batch-tracked items list (items with track_by = 'batch' or 'serial_batch').
 *
 * @return resource DB result
 */
function get_batch_tracked_items() {
	$sql = "SELECT stock_id, description, track_by, batch_no_prefix, shelf_life_days
		FROM " . TB_PREF . "stock_master
		WHERE track_by IN ('batch', 'serial_batch')
		ORDER BY description";
	return db_query($sql, 'could not get batch tracked items');
}

/**
 * Calculate the expiry date from a manufacturing date using item's shelf_life_days.
 *
 * @param string $stock_id          Item code
 * @param string $manufacturing_date Manufacturing date (display format)
 * @param int    $days               Shelf life of this batch in days; 0 uses the shelf life of the item
 * @return string|null Calculated expiry date (display format) or null
 */
function calculate_expiry_from_shelf_life($stock_id, $manufacturing_date, $days = 0) {
	if (!$manufacturing_date || !is_date($manufacturing_date))
		return null;

	if ($days <= 0) {
		$item = stock_master_entity::find($stock_id);
		$days = $item ? (int)$item['shelf_life_days'] : 0;
	}

	return $days > 0 ? add_days($manufacturing_date, $days) : null;
}

/**
 * Active batches per item by expiry band, for the batch aging analysis.
 *
 * @param int $warning_days Days ahead that still count as the warning band (past the critical days)
 * @param string|null $stock_id Item code to limit the analysis to; '' or null for every item
 * @return resource Rows with stock_id, description, expired_count, critical_count, warning_count, ok_count,
 *                  no_expiry_count and total_batches, most expired and critical first
 */
function get_batch_expiry_aging_by_item($warning_days, $stock_id = null)
{
	$warning_days = max(0, (int)$warning_days);
	$critical_days = get_batch_expiry_critical_days($warning_days);
	$aging_sql = "SELECT sm.stock_id, sm.description,
		SUM(CASE WHEN b.expiry_date IS NOT NULL AND b.expiry_date < " . stock_expiry_day_sql() . " THEN 1 ELSE 0 END) AS expired_count,
		SUM(CASE WHEN b.expiry_date IS NOT NULL AND b.expiry_date >= " . stock_expiry_day_sql() . " AND b.expiry_date <= DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL " . $critical_days . " DAY) THEN 1 ELSE 0 END) AS critical_count,
		SUM(CASE WHEN b.expiry_date IS NOT NULL AND b.expiry_date > DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL " . $critical_days . " DAY) AND b.expiry_date <= DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL " . $warning_days . " DAY) THEN 1 ELSE 0 END) AS warning_count,
		SUM(CASE WHEN b.expiry_date IS NOT NULL AND b.expiry_date > DATE_ADD(" . stock_expiry_day_sql() . ", INTERVAL " . $warning_days . " DAY) THEN 1 ELSE 0 END) AS ok_count,
		SUM(CASE WHEN b.expiry_date IS NULL THEN 1 ELSE 0 END) AS no_expiry_count,
		COUNT(*) AS total_batches
	FROM " . TB_PREF . "stock_batches b
	INNER JOIN " . TB_PREF . "stock_master sm ON b.stock_id = sm.stock_id
	WHERE b.status='active' AND b.inactive=0";

	if ($stock_id !== '' && $stock_id !== null)
		$aging_sql .= " AND b.stock_id=" . db_escape($stock_id);

	$aging_sql .= " GROUP BY b.stock_id ORDER BY expired_count DESC, critical_count DESC, sm.description";

	return db_query($aging_sql, 'could not get aging analysis');
}

/** Physical batch movements include quarantined goods, even outside a WMS warehouse. */
function batch_dispatch_quantity($batch_id, $location)
{
	$rows = db_query("SELECT quantity FROM ".TB_PREF."batch_movements WHERE batch_id=".(int)$batch_id
		." AND loc_code=".db_escape($location)." FOR UPDATE", 'could not check physical lot balance');
	$available = 0;
	while ($row = db_fetch($rows))
		$available += $row['quantity'];
	return max(0, round($available - batch_held_quantity($batch_id, $location), 4));
}

/** Quantity of a lot that inspections and customer returns hold, less the held units already returned to the supplier. */
function batch_held_quantity($batch_id, $location)
{
	$sent = db_fetch(db_query("SELECT SUM(l.qty_damaged) AS qty FROM ".TB_PREF."wh_return_order_lines l
		JOIN ".TB_PREF."wh_return_orders o ON o.return_id=l.return_id WHERE l.batch_id=".(int)$batch_id." AND l.serial_id IS NULL AND o.return_type='supplier'
		AND o.status='completed' AND o.warehouse_loc_code=".db_escape($location)." FOR UPDATE", 'could not check lot returned to supplier'));
	return max(0, round(batch_inspection_hold($batch_id, $location) + batch_return_hold($batch_id, $location) - $sent['qty'], 4));
}

/**
 * Received quantity that inspection has not accepted and that is still on site.
 * Rejected goods stop counting once they are credited to the supplier, voided with their
 * receipt or scrapped as a QC failure. Otherwise the accepted goods would stay blocked.
 */
function batch_inspection_hold($batch_id, $location)
{
	$checks = db_query("SELECT trans_no,result,inspected_qty,rejected_qty FROM ".TB_PREF."quality_inspections
		WHERE inspection_type='incoming' AND trans_type=".ST_SUPPRECEIVE." AND batch_id=".(int)$batch_id
		." AND loc_code=".db_escape($location)." FOR UPDATE", 'could not check lot quality holds');
	$inspected = $held = array();
	while ($check = db_fetch($checks)) {
		$grn = (int)$check['trans_no'];
		$inspected[$grn] = ($inspected[$grn] ?? 0) + $check['inspected_qty'];
		$held[$grn] = ($held[$grn] ?? 0) + ($check['result'] === 'pending' ? $check['inspected_qty'] : $check['rejected_qty']);
	}
	$total = 0;
	foreach ($held as $grn => $quantity) {
		$kept = db_fetch(db_query("SELECT COUNT(*) AS receipt_lines,SUM(qty_recd) AS qty FROM ".TB_PREF."grn_items
			WHERE grn_batch_id=".$grn." AND batch_id=".(int)$batch_id." FOR UPDATE", 'could not check the inspected receipt'));
		$returned = $kept['receipt_lines'] ? max(0, $inspected[$grn] - $kept['qty']) : 0;
		$total += max(0, $quantity - $returned);
	}
	// Goods released from a recall wait for their inspection in the same way.
	$checks = db_query("SELECT result,inspected_qty,rejected_qty FROM ".TB_PREF."quality_inspections WHERE inspection_type='recall'
		AND serial_id IS NULL AND batch_id=".(int)$batch_id." AND loc_code=".db_escape($location)." FOR UPDATE", 'could not check recall inspections');
	while ($check = db_fetch($checks))
		$total += $check['result'] === 'pending' ? $check['inspected_qty'] : $check['rejected_qty'];
	return $total > 0 ? max(0, $total - batch_scrapped_quantity($batch_id, $location, 'qc_fail')) : 0;
}

/** Customer returns still in quarantine: awaiting a decision, or kept as damaged. */
function batch_return_hold($batch_id, $location)
{
	$lines = db_query("SELECT o.status,l.qty_received,l.qty_damaged,l.qty_scrap FROM ".TB_PREF."wh_return_order_lines l
		JOIN ".TB_PREF."wh_return_orders o ON o.return_id=l.return_id WHERE l.batch_id=".(int)$batch_id."
		AND o.return_type='customer' AND o.warehouse_loc_code=".db_escape($location)."
		AND o.status IN ('received','inspected','completed') FOR UPDATE", 'could not check returned lot holds');
	$held = 0;
	while ($line = db_fetch($lines))
		$held += $line['status'] === 'completed' ? $line['qty_damaged'] + $line['qty_scrap'] : $line['qty_received'];
	return $held > 0 ? max(0, $held - batch_scrapped_quantity($batch_id, $location, 'customer_return')) : 0;
}

/** Quantity of a lot scrapped at one site for the given reason, without voided entries. */
function batch_scrapped_quantity($batch_id, $location, $reason)
{
	$row = db_fetch(db_query("SELECT SUM(s.qty) AS qty FROM ".TB_PREF."wh_scrap s
		JOIN ".TB_PREF."stock_moves m ON m.trans_id=s.stock_move_id AND m.qty<0
		WHERE s.batch_id=".(int)$batch_id." AND s.reason_code=".db_escape($reason)."
		AND m.loc_code=".db_escape($location)." FOR UPDATE", 'could not check scrapped lot quantity'));
	return (float)$row['qty'];
}
