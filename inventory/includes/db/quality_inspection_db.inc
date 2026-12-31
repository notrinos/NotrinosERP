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
require_once __DIR__ . '/quality_tracking_db.inc';
require_once __DIR__ . '/../../warehouse/includes/db/warehouse_config_tracking_db.inc';

$serial_batch_db_path = dirname(__FILE__) . '/serial_batch_db.inc';
if (file_exists($serial_batch_db_path))
	include_once($serial_batch_db_path);

/**
 * Quality Inspection Database Layer.
 *
 * CRUD operations for quality parameters, inspections, and readings.
 * Handles inspection lifecycle: pending -> pass/fail/partial.
 * Integration with GRN 3-step receipt flow (QC is step 2 of 3).
 *
 * Actual DB columns:
 *   0_quality_parameters: id, name, description, parameter_type, unit,
 *       min_value, max_value, acceptable_values, stock_id, category_id,
 *       mandatory, sort_order, inactive
 *   0_quality_inspections: id, reference, stock_id, inspection_type,
 *       trans_type, trans_no, batch_id, serial_id, loc_code,
 *       inspected_qty, accepted_qty, rejected_qty, result,
 *       inspector_id, inspection_date, completion_date, notes,
 *       custom_data, created_by, created_at, updated_at
 *   0_quality_inspection_readings: id, inspection_id, parameter_id,
 *       reading_value, result, notes
 *
 * @package NotrinosERP
 * @subpackage Inventory/QualityInspection
 */

// =====================================================================
// STATUS / TYPE HELPERS
// =====================================================================

/**
 * Get available inspection result statuses.
 *
 * @return array Associative array of status_code => display_label
 */
function get_qc_result_statuses()
{
	return array(
		'pending'  => _('Pending'),
		'pass'     => _('Pass'),
		'fail'     => _('Fail'),
		'partial'  => _('Partial'),
	);
}

/**
 * Get the display label for a QC result status.
 *
 * @param string $status Status code
 * @return string Translated display label
 */
function get_qc_result_label($status)
{
	$statuses = get_qc_result_statuses();
	return isset($statuses[$status]) ? $statuses[$status] : $status;
}

/**
 * Get the color associated with a QC result status.
 *
 * @param string $status Status code
 * @return string CSS color hex code
 */
function get_qc_result_color($status)
{
	$colors = array(
		'pending'  => '#ffc107',
		'pass'     => '#28a745',
		'fail'     => '#dc3545',
		'partial'  => '#fd7e14',
	);
	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Render an HTML badge for a QC result status.
 *
 * @param string $status Status code
 * @return string HTML span element with colored badge
 */
function qc_result_badge($status)
{
	$label = get_qc_result_label($status);
	$color = get_qc_result_color($status);
	return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;'
		. 'background:' . $color . ';color:#fff;font-size:11px;font-weight:600;">'
		. $label . '</span>';
}

/**
 * Get available inspection types.
 *
 * @return array Associative array of type_code => display_label
 */
function get_qc_inspection_types()
{
	return array(
		'incoming'   => _('Incoming (GRN)'),
		'outgoing'   => _('Outgoing (Delivery)'),
		'in_process' => _('In-Process'),
		'periodic'   => _('Periodic'),
		'recall'     => _('Recall Release'),
	);
}

/**
 * Get the display label for a QC inspection type.
 *
 * @param string $type Type code
 * @return string Translated display label
 */
function get_qc_type_label($type)
{
	$types = get_qc_inspection_types();
	return isset($types[$type]) ? $types[$type] : $type;
}

/**
 * Get the color associated with a QC inspection type.
 *
 * @param string $type Type code
 * @return string CSS color hex code
 */
function get_qc_type_color($type)
{
	$colors = array(
		'incoming'   => '#17a2b8',
		'outgoing'   => '#6f42c1',
		'in_process' => '#fd7e14',
		'periodic'   => '#20c997',
		'recall'     => '#b02a37',
	);
	return isset($colors[$type]) ? $colors[$type] : '#6c757d';
}

/**
 * Render an HTML badge for a QC inspection type.
 *
 * @param string $type Type code
 * @return string HTML span element with colored badge
 */
function qc_type_badge($type)
{
	$label = get_qc_type_label($type);
	$color = get_qc_type_color($type);
	return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;'
		. 'background:' . $color . ';color:#fff;font-size:11px;font-weight:600;">'
		. $label . '</span>';
}

/**
 * Get available parameter types.
 *
 * @return array Associative array of type_code => display_label
 */
function get_qc_parameter_types()
{
	return array(
		'numeric' => _('Numeric'),
		'text'    => _('Text'),
		'boolean' => _('Pass / Fail'),
		'list'    => _('Selection List'),
	);
}

/**
 * Get the display label for a parameter type.
 *
 * @param string $type Parameter type code
 * @return string Translated display label
 */
function get_qc_parameter_type_label($type)
{
	$types = get_qc_parameter_types();
	return isset($types[$type]) ? $types[$type] : $type;
}

/**
 * Check a parameter definition before it is saved.
 *
 * @param string     $name              Parameter name
 * @param string     $parameter_type    Type code
 * @param mixed      $min_value         Number, null for no limit, or false for an entry that is not a number
 * @param mixed      $max_value         Same as $min_value
 * @param array      $acceptable_values Values of a selection list
 * @param string     $sequence          Display sequence as entered, blank for 0
 * @return array Form field => error message; empty when the definition is valid
 */
function validate_quality_parameter($name, $parameter_type, $min_value, $max_value, $acceptable_values, $sequence)
{
	$errors = array();
	if (trim($name) === '')
		$errors['param_name'] = _('Parameter name cannot be empty.');
	if (!array_key_exists($parameter_type, get_qc_parameter_types()))
		$errors['parameter_type'] = _('Select a parameter type.');
	elseif ($parameter_type === 'numeric') {
		foreach (array('min_value' => $min_value, 'max_value' => $max_value) as $field => $limit)
			if ($limit === false || ($limit !== null && !is_finite((float)$limit)))
				$errors[$field] = $field === 'min_value' ? _('Minimum value must be a number.') : _('Maximum value must be a number.');
		if (!isset($errors['min_value']) && !isset($errors['max_value'])
			&& $min_value !== null && $max_value !== null && $min_value > $max_value)
			$errors['min_value'] = _('Minimum value cannot be greater than maximum value.');
	} elseif ($parameter_type === 'list' && !$acceptable_values)
		$errors['acceptable_values'] = _('Enter at least one acceptable value.');
	if (!preg_match('/^\d{0,9}$/D', trim($sequence)))
		$errors['sequence'] = _('Display sequence must be a whole number.');
	return $errors;
}

// =====================================================================
// QUALITY PARAMETERS CRUD
// =====================================================================

/**
 * Add a new quality parameter definition.
 *
 * @param string      $name             Parameter name
 * @param string      $parameter_type   numeric|text|boolean|list
 * @param string|null $stock_id         Item code (NULL for global)
 * @param int|null    $category_id      Item category (NULL for all)
 * @param float|null  $min_value        Minimum acceptable value (numeric type)
 * @param float|null  $max_value        Maximum acceptable value (numeric type)
 * @param string|null $unit             Unit (e.g., mm, kg, C)
 * @param string|null $acceptable_values JSON for list type
 * @param int         $mandatory        1=required, 0=optional
 * @param int         $sort_order       Display order
 * @param string|null $description      Description/instructions
 * @return int|false  New parameter ID or false on failure
 */
function add_quality_parameter($name, $parameter_type, $stock_id = null, $category_id = null,
	$min_value = null, $max_value = null, $unit = null, $acceptable_values = null,
	$mandatory = 1, $sort_order = 0, $description = null)
{
	$sql = "INSERT INTO " . TB_PREF . "quality_parameters ("
		. "name, parameter_type, stock_id, category_id, "
		. "min_value, max_value, unit, acceptable_values, "
		. "mandatory, sort_order, description, inactive"
		. ") VALUES ("
		. db_escape($name) . ", "
		. db_escape($parameter_type) . ", "
		. ($stock_id ? db_escape($stock_id) : "NULL") . ", "
		. ($category_id ? (int)$category_id : "NULL") . ", "
		. ($min_value !== null && $min_value !== '' ? (float)$min_value : "NULL") . ", "
		. ($max_value !== null && $max_value !== '' ? (float)$max_value : "NULL") . ", "
		. ($unit ? db_escape($unit) : "NULL") . ", "
		. ($acceptable_values ? db_escape($acceptable_values) : "NULL") . ", "
		. (int)$mandatory . ", "
		. (int)$sort_order . ", "
		. ($description ? db_escape($description) : "NULL") . ", "
		. "0)";

	if (!db_query($sql, 'could not add quality parameter'))
		return false;
	return db_insert_id();
}

/**
 * Update an existing quality parameter.
 *
 * @param int         $parameter_id     Parameter ID (maps to column `id`)
 * @param string      $name             Parameter name
 * @param string      $parameter_type   numeric|text|boolean|list
 * @param string|null $stock_id         Item code (NULL for global)
 * @param int|null    $category_id      Item category (NULL for all)
 * @param float|null  $min_value        Minimum acceptable value
 * @param float|null  $max_value        Maximum acceptable value
 * @param string|null $unit             Unit
 * @param string|null $acceptable_values JSON for list type
 * @param int         $mandatory        1=required, 0=optional
 * @param int         $sort_order       Display order
 * @param string|null $description      Description/instructions
 * @return bool Whether the update or revision was committed
 */
function update_quality_parameter($parameter_id, $name, $parameter_type, $stock_id = null,
	$category_id = null, $min_value = null, $max_value = null, $unit = null,
	$acceptable_values = null, $mandatory = 1, $sort_order = 0, $description = null)
{
	// A reading's parameter ID is its historical specification. Retire a used
	// specification and create a new active one without touching old readings.
	if (!begin_transaction())
		return false;
	$parameter = db_fetch(db_query("SELECT inactive FROM ".TB_PREF."quality_parameters WHERE id="
		.(int)$parameter_id." FOR UPDATE", 'could not lock quality parameter'));
	if (!$parameter || $parameter['inactive']) {
		cancel_transaction();
		return false;
	}
	$usage = db_query("SELECT id FROM ".TB_PREF."quality_inspection_readings WHERE parameter_id="
		.(int)$parameter_id." LIMIT 1 FOR UPDATE", 'could not check parameter readings');
	if (!$usage) {
		cancel_transaction();
		return false;
	}
	if (db_num_rows($usage)) {
		$retired = db_query("UPDATE ".TB_PREF."quality_parameters SET inactive=1 WHERE id=".(int)$parameter_id,
			'could not retire used quality parameter');
		$revision = $retired && add_quality_parameter($name, $parameter_type, $stock_id, $category_id,
			$min_value, $max_value, $unit, $acceptable_values, $mandatory, $sort_order, $description);
		if (!$revision || !commit_transaction()) {
			cancel_transaction();
			return false;
		}
		return true;
	}

	$sql = "UPDATE " . TB_PREF . "quality_parameters SET "
		. "name=" . db_escape($name) . ", "
		. "parameter_type=" . db_escape($parameter_type) . ", "
		. "stock_id=" . ($stock_id ? db_escape($stock_id) : "NULL") . ", "
		. "category_id=" . ($category_id ? (int)$category_id : "NULL") . ", "
		. "min_value=" . ($min_value !== null && $min_value !== '' ? (float)$min_value : "NULL") . ", "
		. "max_value=" . ($max_value !== null && $max_value !== '' ? (float)$max_value : "NULL") . ", "
		. "unit=" . ($unit ? db_escape($unit) : "NULL") . ", "
		. "acceptable_values=" . ($acceptable_values ? db_escape($acceptable_values) : "NULL") . ", "
		. "mandatory=" . (int)$mandatory . ", "
		. "sort_order=" . (int)$sort_order . ", "
		. "description=" . ($description ? db_escape($description) : "NULL")
		. " WHERE id=" . (int)$parameter_id;

	if (!db_query($sql, 'could not update quality parameter') || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return true;
}

/**
 * Get a single quality parameter by ID.
 *
 * @param int $parameter_id Parameter ID
 * @return array|false Parameter row (with `parameter_id` alias) or false
 */
function get_quality_parameter($parameter_id)
{
	$sql = "SELECT *, id AS parameter_id FROM " . TB_PREF . "quality_parameters"
		. " WHERE id=" . (int)$parameter_id;
	$result = db_query($sql, 'could not get quality parameter');
	return db_fetch($result);
}

/**
 * Get quality parameters with optional filters.
 *
 * @param string|null $stock_id    Filter by item (also returns global params)
 * @param int|null    $category_id Filter by category
 * @param string|null $type        Filter by parameter_type
 * @param bool        $show_inactive Include inactive params
 * @return resource   DB result set
 */
function get_quality_parameters($stock_id = null, $category_id = null, $type = null, $show_inactive = false)
{
	$sql = "SELECT qp.*, qp.id AS parameter_id, "
		. "IFNULL(sm.description, " . db_escape(_('Global')) . ") AS item_description, "
		. "IFNULL(sc.description, " . db_escape(_('All Categories')) . ") AS category_description "
		. "FROM " . TB_PREF . "quality_parameters qp "
		. "LEFT JOIN " . TB_PREF . "stock_master sm ON qp.stock_id = sm.stock_id "
		. "LEFT JOIN " . TB_PREF . "stock_category sc ON qp.category_id = sc.category_id "
		. "WHERE 1=1";

	if (!$show_inactive)
		$sql .= " AND qp.inactive=0";

	if ($stock_id)
		$sql .= " AND (qp.stock_id=" . db_escape($stock_id) . " OR qp.stock_id IS NULL)";

	if ($category_id)
		$sql .= " AND (qp.category_id=" . (int)$category_id . " OR qp.category_id IS NULL)";

	if ($type)
		$sql .= " AND qp.parameter_type=" . db_escape($type);

	$sql .= " ORDER BY qp.sort_order, qp.name";

	return db_query($sql, 'could not get quality parameters');
}

/**
 * Get parameters applicable to a specific item (item-specific + global + category match).
 *
 * @param string $stock_id Item code
 * @return resource DB result set
 */
function get_quality_parameters_for_item($stock_id)
{
	$item = stock_master_entity::find($stock_id);
	$category_id = $item ? $item['category_id'] : 0;

	$sql = "SELECT *, id AS parameter_id FROM " . TB_PREF . "quality_parameters "
		. "WHERE inactive=0 AND ("
		. "stock_id=" . db_escape($stock_id)
		. " OR (stock_id IS NULL AND category_id=" . (int)$category_id . ")"
		. " OR (stock_id IS NULL AND (category_id IS NULL OR category_id <= 0))"
		. ") ORDER BY sort_order, name";

	return db_query($sql, 'could not get parameters for item');
}

/**
 * Count applicable parameters for a specific item.
 *
 * @param string $stock_id Item code
 * @return int Number of applicable parameters
 */
function count_quality_parameters_for_item($stock_id)
{
	$result = get_quality_parameters_for_item($stock_id);
	$count = 0;
	while (db_fetch($result))
		$count++;
	return $count;
}

/**
 * Check if a quality parameter can be deleted (not referenced by readings).
 *
 * @param int $parameter_id Parameter ID
 * @return bool True if safe to delete
 */
function can_delete_quality_parameter($parameter_id)
{
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "quality_inspection_readings"
		. " WHERE parameter_id=" . (int)$parameter_id;
	$result = db_query($sql, 'could not check parameter usage');
	$row = db_fetch($result);
	return ($row['cnt'] == 0);
}

/**
 * Delete a quality parameter.
 *
 * @param int $parameter_id Parameter ID
 * @return void
 */
function delete_quality_parameter($parameter_id)
{
	$sql = "DELETE FROM " . TB_PREF . "quality_parameters"
		. " WHERE id=" . (int)$parameter_id;
	return db_query($sql, 'could not delete quality parameter');
}

/**
 * Set quality parameter inactive/active status.
 *
 * @param int $parameter_id Parameter ID
 * @param int $inactive     1=inactive, 0=active
 * @return void
 */
function set_quality_parameter_inactive($parameter_id, $inactive)
{
	$sql = "UPDATE " . TB_PREF . "quality_parameters SET inactive=" . (int)$inactive
		. " WHERE id=" . (int)$parameter_id;
	return db_query($sql, 'could not set parameter inactive status');
}

// =====================================================================
// QUALITY INSPECTIONS CRUD
// =====================================================================

/**
 * Generate the next inspection reference number (QCI-NNNNNN).
 *
 * @return string Reference string
 */
function get_next_inspection_reference()
{
	$sql = "SELECT MAX(id) AS max_id FROM " . TB_PREF . "quality_inspections";
	$result = db_query($sql, 'could not get max inspection id');
	$row = db_fetch($result);
	$next = ($row && $row['max_id']) ? (int)$row['max_id'] + 1 : 1;
	return 'QCI-' . str_pad($next, 6, '0', STR_PAD_LEFT);
}

/**
 * Create a new quality inspection record.
 *
 * @param string      $stock_id        Item code
 * @param string      $inspection_type incoming|outgoing|in_process|periodic
 * @param int|null    $trans_type      Source transaction type (e.g. ST_SUPPRECEIVE)
 * @param int|null    $trans_no        Source transaction number (e.g. GRN#)
 * @param float       $inspected_qty   Quantity to inspect
 * @param string|null $loc_code        Warehouse location code
 * @param int|null    $batch_id        Batch FK
 * @param int|null    $serial_id       Serial FK
 * @param string|null $notes           Inspector notes
 * @return int|false  New inspection ID or false on failure
 */
function add_quality_inspection($stock_id, $inspection_type, $trans_type = null, $trans_no = null,
	$inspected_qty = 0, $loc_code = null, $batch_id = null, $serial_id = null, $notes = null)
{
	$reference = get_next_inspection_reference();

	$sql = "INSERT INTO " . TB_PREF . "quality_inspections ("
		. "reference, stock_id, inspection_type, trans_type, trans_no, "
		. "inspected_qty, accepted_qty, rejected_qty, "
		. "loc_code, batch_id, serial_id, "
		. "result, inspection_date, inspector_id, notes, "
		. "created_by, created_at"
		. ") VALUES ("
		. db_escape($reference) . ", "
		. db_escape($stock_id) . ", "
		. db_escape($inspection_type) . ", "
		. ($trans_type !== null ? (int)$trans_type : "NULL") . ", "
		. ($trans_no !== null ? (int)$trans_no : "NULL") . ", "
		. (float)$inspected_qty . ", "
		. "0, 0, "
		. ($loc_code ? db_escape($loc_code) : "NULL") . ", "
		. ($batch_id ? (int)$batch_id : "NULL") . ", "
		. ($serial_id ? (int)$serial_id : "NULL") . ", "
		. "'pending', "
		. "CURDATE(), "
		. (int)$_SESSION['wa_current_user']->user . ", "
		. ($notes ? db_escape($notes) : "NULL") . ", "
		. (int)$_SESSION['wa_current_user']->user . ", "
		. "NOW()"
		. ")";

		// The native birth writes no metadata (NULL). Receipt flows ignore the result, so a refusal throws.
	return quality_dimension_guard('quality_inspections', null, array('custom_data' => null), function() use ($sql) {
		return db_query($sql, 'could not add quality inspection') ? db_insert_id() : false;
	});
}

/**
 * Update a quality inspection header.
 *
 * @param int         $inspection_id Inspection ID
 * @param float       $inspected_qty Quantity inspected
 * @param string|null $notes         Notes
 * @return void
 */
function update_quality_inspection($inspection_id, $inspected_qty, $notes = null)
{
	$sql = "UPDATE " . TB_PREF . "quality_inspections SET "
		. "inspected_qty=" . (float)$inspected_qty . ", "
		. "notes=" . ($notes ? db_escape($notes) : "NULL") . ", "
		. "updated_at=NOW()"
		. " WHERE id=" . (int)$inspection_id;

		return quality_dimension_write('quality_inspections', (int)$inspection_id, array(), function() use ($sql) {
		return db_query($sql, 'could not update quality inspection') ? true : false;
	}) ? true : false;
}

/**
 * Get a single inspection by ID with joined data.
 *
 * @param int $inspection_id Inspection ID
 * @return array|false Inspection row (with `inspection_id` alias) or false
 */
function get_quality_inspection($inspection_id)
{
	$sql = "SELECT qi.*, qi.id AS inspection_id, "
		. "sm.description AS item_description, "
		. "sm.units, "
		. "IFNULL(sb.batch_no, '') AS batch_no, "
		. "IFNULL(sn.serial_no, '') AS serial_no, "
		. "u.real_name AS inspector_name "
		. "FROM " . TB_PREF . "quality_inspections qi "
		. "LEFT JOIN " . TB_PREF . "stock_master sm ON qi.stock_id = sm.stock_id "
		. "LEFT JOIN " . TB_PREF . "stock_batches sb ON qi.batch_id = sb.id "
		. "LEFT JOIN " . TB_PREF . "serial_numbers sn ON qi.serial_id = sn.id "
		. "LEFT JOIN " . TB_PREF . "users u ON qi.inspector_id = u.id "
		. "WHERE qi.id=" . (int)$inspection_id;

	$result = db_query($sql, 'could not get quality inspection');
	return db_fetch($result);
}

/**
 * Get inspections with optional filters and pagination.
 *
 * @param array $filters  Associative filter array
 * @param int   $limit    Max rows
 * @param int   $offset   Offset
 * @return resource DB result set
 */
function get_quality_inspections($filters = array(), $limit = 50, $offset = 0)
{
	$sql = "SELECT qi.*, qi.id AS inspection_id, "
		. "sm.description AS item_description, "
		. "sm.units, "
		. "IFNULL(sb.batch_no, '') AS batch_no, "
		. "IFNULL(sn.serial_no, '') AS serial_no, "
		. "u.real_name AS inspector_name "
		. "FROM " . TB_PREF . "quality_inspections qi "
		. "LEFT JOIN " . TB_PREF . "stock_master sm ON qi.stock_id = sm.stock_id "
		. "LEFT JOIN " . TB_PREF . "stock_batches sb ON qi.batch_id = sb.id "
		. "LEFT JOIN " . TB_PREF . "serial_numbers sn ON qi.serial_id = sn.id "
		. "LEFT JOIN " . TB_PREF . "users u ON qi.inspector_id = u.id "
		. "WHERE 1=1";

	if (!empty($filters['stock_id']))
		$sql .= " AND qi.stock_id=" . db_escape($filters['stock_id']);

	if (!empty($filters['result']))
		$sql .= " AND qi.result=" . db_escape($filters['result']);

	if (!empty($filters['inspection_type']))
		$sql .= " AND qi.inspection_type=" . db_escape($filters['inspection_type']);

	if (!empty($filters['trans_type']))
		$sql .= " AND qi.trans_type=" . (int)$filters['trans_type'];

	if (!empty($filters['trans_no']))
		$sql .= " AND qi.trans_no=" . (int)$filters['trans_no'];

	if (!empty($filters['loc_code']))
		$sql .= " AND qi.loc_code=" . db_escape($filters['loc_code']);

	if (!empty($filters['date_from']))
		$sql .= " AND qi.inspection_date >= " . db_escape($filters['date_from']);

	if (!empty($filters['date_to']))
		$sql .= " AND qi.inspection_date <= " . db_escape($filters['date_to']);

	$sql .= " ORDER BY qi.inspection_date DESC, qi.id DESC";

	if ($limit > 0)
		$sql .= " LIMIT " . (int)$offset . ", " . (int)$limit;

	return db_query($sql, 'could not get quality inspections');
}

/**
 * Count inspections matching filters.
 *
 * @param array $filters Associative filter array
 * @return int Count
 */
function count_quality_inspections($filters = array())
{
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "quality_inspections qi WHERE 1=1";

	if (!empty($filters['stock_id']))
		$sql .= " AND qi.stock_id=" . db_escape($filters['stock_id']);

	if (!empty($filters['result']))
		$sql .= " AND qi.result=" . db_escape($filters['result']);

	if (!empty($filters['inspection_type']))
		$sql .= " AND qi.inspection_type=" . db_escape($filters['inspection_type']);

	if (!empty($filters['trans_type']))
		$sql .= " AND qi.trans_type=" . (int)$filters['trans_type'];

	if (!empty($filters['trans_no']))
		$sql .= " AND qi.trans_no=" . (int)$filters['trans_no'];

	$result = db_query($sql, 'could not count quality inspections');
	$row = db_fetch($result);
	return (int)$row['cnt'];
}

/**
 * Check if an inspection can be deleted.
 *
 * @param int $inspection_id Inspection ID
 * @return bool True if pending (no completed readings)
 */
function can_delete_quality_inspection($inspection_id)
{
	$insp = get_quality_inspection($inspection_id);
	if (!$insp) return false;
	// The inspection of goods released from a recall is their only way out of quarantine.
	return $insp['result'] === 'pending' && !($insp['inspection_type'] === 'recall' && $insp['trans_no']);
}

/**
 * Delete a quality inspection and its readings.
 *
 * @param int $inspection_id Inspection ID
 * @return void
 */
function delete_quality_inspection($inspection_id)
{
		// Refused (and the readings removal rolled back) while the inspection retains a Dimension reference.
	return quality_dimension_remove_with_children('quality_inspections', $inspection_id,
		"DELETE FROM " . TB_PREF . "quality_inspection_readings WHERE inspection_id=" . (int)$inspection_id,
		"DELETE FROM " . TB_PREF . "quality_inspections WHERE id=" . (int)$inspection_id);
}

/**
 * Get inspections for a GRN (by trans_type=ST_SUPPRECEIVE and trans_no).
 *
 * @param int $grn_no GRN number
 * @return resource DB result set
 */
function get_inspections_for_grn($grn_no)
{
	return get_quality_inspections(array(
		'trans_type' => ST_SUPPRECEIVE,
		'trans_no'   => $grn_no,
	), 100);
}

/**
 * Get inspection status summary (counts by result).
 *
 * @return array Associative array of result => count
 */
function get_inspection_status_summary()
{
	$sql = "SELECT result, COUNT(*) AS cnt FROM " . TB_PREF . "quality_inspections"
		. " GROUP BY result";
	$result = db_query($sql, 'could not get inspection status summary');

	$summary = array('pending' => 0, 'pass' => 0, 'fail' => 0, 'partial' => 0);
	while ($row = db_fetch($result)) {
		$summary[$row['result']] = (int)$row['cnt'];
	}
	return $summary;
}

// =====================================================================
// QUALITY INSPECTION READINGS
// =====================================================================

/**
 * Result of a reading by its specification, before anybody overrides it.
 *
 * @param array  $parameter     Quality parameter
 * @param string $reading_value The measured/observed value
 * @return string|false 'pass', 'fail', or false when a numeric parameter got something else than a number
 */
function evaluate_inspection_reading($parameter, $reading_value)
{
	switch ($parameter['parameter_type']) {
		case 'numeric':
			return is_numeric($reading_value) && is_finite((float)$reading_value)
				? evaluate_numeric_reading($reading_value, $parameter['min_value'], $parameter['max_value']) : false;
		case 'boolean':
			return $reading_value === '1' || strtolower($reading_value) === 'pass' ? 'pass' : 'fail';
		case 'list':
			return evaluate_list_reading($reading_value, $parameter['acceptable_values']);
	}
	return 'pass'; // Text is informational.
}

/**
 * Whether the current user may decide something else than the readings say.
 *
 * @return bool
 */
function can_override_inspection_result()
{
	return (bool)$_SESSION['wa_current_user']->can_access('SA_QC_OVERRIDE');
}

/**
 * Whether somebody set the result of a saved reading by hand. Such a reading has a note with the reason.
 *
 * @param array       $parameter Quality parameter
 * @param array|false $reading   Saved reading
 * @return bool
 */
function is_overridden_inspection_reading($parameter, $reading)
{
	return $reading && trim((string)$reading['notes']) !== ''
		&& $reading['result'] !== evaluate_inspection_reading($parameter, html_entity_decode($reading['reading_value'], ENT_QUOTES, 'UTF-8'));
}

/**
 * Names of the required parameters of an item that an inspection has no reading for.
 *
 * @param int    $inspection_id Inspection ID
 * @param string $stock_id      Item code
 * @return array
 */
function get_missing_required_readings($inspection_id, $stock_id)
{
	$recorded = array();
	$readings = db_query("SELECT parameter_id FROM ".TB_PREF."quality_inspection_readings WHERE inspection_id=".(int)$inspection_id
		." AND TRIM(reading_value)<>''", 'could not read inspection readings');
	while ($row = db_fetch($readings))
		$recorded[(int)$row['parameter_id']] = true;
	$missing = array();
	$parameters = get_quality_parameters_for_item($stock_id);
	while ($row = db_fetch($parameters))
		if ($row['mandatory'] && !isset($recorded[(int)$row['parameter_id']]))
			$missing[] = $row['name'];
	return $missing;
}

/**
 * Record a reading for an inspection parameter (upsert).
 * Setting a result by hand, or replacing such a reading, needs the right to override results.
 *
 * @param int         $inspection_id Inspection ID
 * @param int         $parameter_id  Parameter ID
 * @param string      $reading_value The measured/observed value
 * @param string      $result        pass|fail
 * @param string|null $notes         Reading notes, required when the result differs from the specification
 * @return bool
 */
function record_inspection_reading($inspection_id, $parameter_id, $reading_value, $result, $notes = null)
{
	if (!begin_transaction())
		return false;
	$inspection = db_fetch(db_query("SELECT result FROM ".TB_PREF."quality_inspections WHERE id=".(int)$inspection_id
		." FOR UPDATE", 'could not check inspection status'));
	if (!$inspection || $inspection['result'] !== 'pending') {
		cancel_transaction();
		return false;
	}
	$parameter = db_fetch(db_query("SELECT * FROM ".TB_PREF."quality_parameters WHERE id="
		.(int)$parameter_id." FOR UPDATE", 'could not lock reading specification'));
	$evaluated = $parameter ? evaluate_inspection_reading($parameter, $reading_value) : false;
	if (!$parameter || $parameter['inactive'] || $evaluated === false
		|| ($result !== $evaluated && trim((string)$notes) === '')) {
		cancel_transaction();
		return false;
	}
	$sql = "SELECT * FROM " . TB_PREF . "quality_inspection_readings"
		. " WHERE inspection_id=" . (int)$inspection_id
		. " AND parameter_id=" . (int)$parameter_id;
	$existing = db_query($sql, 'could not check existing reading');
	$row = db_fetch($existing);
	if (($result !== $evaluated || is_overridden_inspection_reading($parameter, $row)) && !can_override_inspection_result()) {
		cancel_transaction();
		return false;
	}

	if ($row) {
		$sql = "UPDATE " . TB_PREF . "quality_inspection_readings SET "
			. "reading_value=" . db_escape($reading_value) . ", "
			. "result=" . db_escape($result) . ", "
			. "notes=" . ($notes ? db_escape($notes) : "NULL")
			. " WHERE id=" . (int)$row['id'];
	} else {
		$sql = "INSERT INTO " . TB_PREF . "quality_inspection_readings ("
			. "inspection_id, parameter_id, reading_value, result, notes"
			. ") VALUES ("
			. (int)$inspection_id . ", "
			. (int)$parameter_id . ", "
			. db_escape($reading_value) . ", "
			. db_escape($result) . ", "
			. ($notes ? db_escape($notes) : "NULL")
			. ")";
	}

	if (!db_query($sql, 'could not record inspection reading') || !commit_transaction()) {
		cancel_transaction();
		return false;
	}
	return true;
}

/**
 * Get all readings for an inspection, joined with parameter details.
 *
 * @param int $inspection_id Inspection ID
 * @return resource DB result set
 */
function get_inspection_readings($inspection_id)
{
	$sql = "SELECT r.*, r.parameter_id, "
		. "p.name AS parameter_name, "
		. "p.parameter_type, "
		. "p.min_value, "
		. "p.max_value, "
		. "p.unit, "
		. "p.acceptable_values, "
		. "p.mandatory "
		. "FROM " . TB_PREF . "quality_inspection_readings r "
		. "JOIN " . TB_PREF . "quality_parameters p ON r.parameter_id = p.id "
		. "WHERE r.inspection_id=" . (int)$inspection_id
		. " ORDER BY p.sort_order, p.name";

	return db_query($sql, 'could not get inspection readings');
}

/**
 * Count readings for an inspection.
 *
 * @param int $inspection_id Inspection ID
 * @return array Array with 'total', 'pass', 'fail' counts
 */
function count_inspection_readings($inspection_id)
{
	$sql = "SELECT "
		. "COUNT(*) AS total, "
		. "SUM(IF(result='pass',1,0)) AS pass_count, "
		. "SUM(IF(result='fail',1,0)) AS fail_count "
		. "FROM " . TB_PREF . "quality_inspection_readings "
		. "WHERE inspection_id=" . (int)$inspection_id;

	$result = db_query($sql, 'could not count inspection readings');
	$row = db_fetch($result);
	return array(
		'total' => (int)$row['total'],
		'pass'  => (int)$row['pass_count'],
		'fail'  => (int)$row['fail_count'],
	);
}

// =====================================================================
// INSPECTION WORKFLOW / LIFECYCLE
// =====================================================================

/**
 * Auto-evaluate a reading result for a numeric parameter.
 *
 * @param float      $value     Reading value
 * @param float|null $min_value Minimum acceptable (NULL = no min)
 * @param float|null $max_value Maximum acceptable (NULL = no max)
 * @return string 'pass' or 'fail'
 */
function evaluate_numeric_reading($value, $min_value, $max_value)
{
	if ($min_value !== null && $min_value !== '' && (float)$value < (float)$min_value)
		return 'fail';
	if ($max_value !== null && $max_value !== '' && (float)$value > (float)$max_value)
		return 'fail';
	return 'pass';
}

/**
 * Auto-evaluate a reading result for a list parameter.
 *
 * @param string      $value             Reading value
 * @param string|null $acceptable_values  JSON array of acceptable values
 * @return string 'pass' or 'fail'
 */
function evaluate_list_reading($value, $acceptable_values)
{
	if (!$acceptable_values)
		return 'pass';

	$decoded = html_entity_decode($acceptable_values, ENT_QUOTES, 'UTF-8');
	$list = json_decode($decoded, true);
	if (!is_array($list))
		return 'pass';

	$trimmed_list = array_map('trim', $list);
	return in_array(trim($value), $trimmed_list) ? 'pass' : 'fail';
}

function update_quality_tracking_bin_stock_status($stock_id, $stock_status, $batch_id = null, $serial_id = null)
{
	$where = array(
		"stock_id=" . db_escape($stock_id),
		"qty_on_hand > 0",
	);

	if ($serial_id)
		$where[] = "serial_id=" . (int)$serial_id;
	elseif ($batch_id)
		$where[] = "batch_id=" . (int)$batch_id;
	else
		return;

	$qty_available_sql = $stock_status === 'available' ? 'qty_on_hand' : '0';
	$sql = "UPDATE " . TB_PREF . "wh_bin_stock SET "
		. "stock_status=" . db_escape($stock_status) . ", "
		. "qty_available=" . $qty_available_sql
		. " WHERE " . implode(' AND ', $where);
		warehouse_config_dimension_update_statement('wh_bin_stock', $sql, 'could not update QC tracking bin stock status');
}

/**
 * Complete an inspection: determine overall result, update accepted/rejected quantities,
 * update GRN inspection_status, and handle batch/serial status changes.
 *
 * @param int    $inspection_id Inspection ID
 * @param string $result        'pass', 'fail' or 'partial' (or auto-determined if empty)
 * @param float  $accepted_qty  Accepted quantity
 * @param float  $rejected_qty  Rejected quantity
 * @param string $reason        Why the result differs from the readings, kept in the notes
 * @param bool   $decided       An approved outcome decided already, so the user needs no right to override
 * @return array Result array with 'success', 'result', 'message'
 */
function complete_quality_inspection($inspection_id, $result = '', $accepted_qty = 0, $rejected_qty = 0, $reason = '', $decided = false)
{
	$return = array('success' => false, 'result' => '', 'message' => '');

	$return['message'] = _('Choose a pending inspection.');
	if (!begin_transaction())
		return $return;
	// Serialize sibling decisions on the receipt before locking any individual inspection.
	$source = get_quality_inspection($inspection_id);
	if ($source && $source['trans_type'] == ST_SUPPRECEIVE && $source['trans_no'])
		db_query("SELECT id FROM ".TB_PREF."grn_batch WHERE id=".(int)$source['trans_no']." FOR UPDATE", 'could not lock receipt');
	$insp = db_fetch(db_query("SELECT * FROM ".TB_PREF."quality_inspections WHERE id=".(int)$inspection_id
		." FOR UPDATE", 'could not lock inspection'));
	if (!$insp || $insp['result'] !== 'pending') {
		cancel_transaction();
		return $return;
	}
	$recall_release = $insp['inspection_type'] === 'recall' && $insp['trans_no'];
	if ($recall_release) {
		if (tracking_has_open_recall($insp['serial_id'], $insp['batch_id'])) {
			cancel_transaction();
			$return['message'] = _('These goods belong to another open recall. Its outcome comes first.');
			return $return;
		}
	}
	$incoming = $insp['inspection_type'] === 'incoming' && $insp['trans_type'] == ST_SUPPRECEIVE && $insp['trans_no'];

	// The readings decide, unless somebody gives a reason for another result.
	$counts = count_inspection_readings($inspection_id);
	$measured = !$counts['total'] ? '' : ($counts['fail'] ? ($counts['pass'] ? 'partial' : 'fail') : 'pass');
	if (empty($result)) {
		if ($measured === '') {
			cancel_transaction();
			$return['message'] = _('No readings recorded. Enter at least one reading before completing.');
			return $return;
		}
		$result = $measured;
	}
	$forced = $result !== $measured && count_quality_parameters_for_item($insp['stock_id']) > 0;
	// Rejecting goods without any reading overrides nothing.
	if ($forced && ($measured !== '' || $result !== 'fail') && !$decided && !can_override_inspection_result()) {
		cancel_transaction();
		$return['message'] = _('The chosen result differs from the readings. This needs the right to override quality inspection results.');
		return $return;
	}
	if ($forced && trim((string)$reason) === '') {
		cancel_transaction();
		$return['message'] = _('The chosen result differs from the readings. Enter the reason.');
		return $return;
	}
	if ($result !== 'fail') {
		$missing = get_missing_required_readings($inspection_id, $insp['stock_id']);
		if ($missing) {
			cancel_transaction();
			$return['message'] = sprintf(_('Goods cannot be accepted without the required readings: %s.'), implode(', ', $missing));
			return $return;
		}
	}

	$total = (float)$insp['inspected_qty'];
	if (is_numeric($accepted_qty) && is_numeric($rejected_qty) && $accepted_qty == 0 && $rejected_qty == 0) {
		$accepted_qty = $result === 'pass' ? $total : 0;
		$rejected_qty = $result === 'fail' ? $total : 0;
	}
	if (!is_numeric($accepted_qty) || !is_numeric($rejected_qty) || !is_finite((float)$accepted_qty)
		|| !is_finite((float)$rejected_qty) || $total <= 0 || $accepted_qty < 0 || $rejected_qty < 0
		|| round($accepted_qty, 4) != $accepted_qty || round($rejected_qty, 4) != $rejected_qty
		|| round($accepted_qty + $rejected_qty, 4) != $total
		|| $result !== ($accepted_qty == 0 ? 'fail' : ($rejected_qty == 0 ? 'pass' : 'partial'))
		|| ($insp['serial_id'] && ($total != 1 || $result === 'partial'))) {
		cancel_transaction();
		$return['message'] = _('Enter accepted and rejected quantities matching the result and the full inspected quantity.');
		return $return;
	}

	if ($incoming) {
		$grn = (int)$insp['trans_no'];
		$waiting = db_query("SELECT op_id FROM ".TB_PREF."wh_operations WHERE source_doc_type=".ST_SUPPRECEIVE
			." AND source_doc_no=".$grn." AND op_type='receipt' AND op_status<>'done' FOR UPDATE", 'could not check receipt progress');
		if (db_num_rows($waiting)) {
			cancel_transaction();
			$return['message'] = _('Finish receiving the goods before completing inspection.');
			return $return;
		}
	}

	// Update inspection record
	$sql = "UPDATE " . TB_PREF . "quality_inspections SET "
		. "result=" . db_escape($result) . ", "
		. "accepted_qty=" . (float)$accepted_qty . ", "
		. "rejected_qty=" . (float)$rejected_qty . ", "
		. ($forced ? "notes=" . db_escape(trim($insp['notes'] . "\n" . sprintf(_('Result set to %s by %s: %s'), get_qc_result_label($result),
			$_SESSION['wa_current_user']->loginname ?? '#' . (int)$_SESSION['wa_current_user']->user, trim($reason)))) . ", " : '')
		. "completion_date=CURDATE(), "
		. "updated_at=NOW()"
		. " WHERE id=" . (int)$inspection_id;
		// Completion runs inside receipt/inspection flows: a refusal throws so the whole completion unwinds.
	quality_dimension_guard('quality_inspections', (int)$inspection_id, array(), function() use ($sql) {
		return db_query($sql, 'could not complete inspection') ? true : false;
	});


	// Update GRN inspection_status if this is an incoming inspection
	if ($incoming) {
		$grn_status = receipt_inspection_status($insp);
		$sql = "UPDATE " . TB_PREF . "grn_items SET inspection_status=" . db_escape($grn_status)
			. " WHERE grn_batch_id=" . (int)$insp['trans_no']
			. " AND item_code=" . db_escape($insp['stock_id'])
			. " AND batch_id <=> ".($insp['batch_id'] ? (int)$insp['batch_id'] : "NULL");
		require_once $GLOBALS['path_to_root'].'/purchasing/includes/db/purchase_document_tracking_db.inc';
		// Every receipt line selected by the native batch/item predicate keeps its retained metadata.
		purchase_grn_item_dimension_group($insp['trans_no'], (string)$insp['stock_id'], function() use ($sql) {
			return db_query($sql, 'could not update grn inspection status');
		});
	}

	// A passing sample cannot lift an existing hold.
	if ($result === 'fail' && ($insp['serial_id'] || $insp['batch_id'])) {
		$serial = $insp['serial_id'];
		$batch = $insp['batch_id'];
		$stock = $insp['stock_id'];
		if (tracking_can_release($stock, $serial, $batch)) {
			if ($serial) {
				require_once $GLOBALS['path_to_root'].'/inventory/includes/db/serial_numbers_db.inc';
				update_serial_status($serial, 'quarantine', (int)$insp['trans_type'], (int)$insp['trans_no'],
					null, null, Today(), $insp['reference'], _('Failed quality inspection'));
			} else {
				require_once $GLOBALS['path_to_root'].'/inventory/includes/db/stock_batches_db.inc';
				update_batch_status($batch, 'quarantine');
			}
		}
		$where = "stock_id=".db_escape($stock)." AND qty_on_hand>0 AND stock_status='available' AND "
			.($serial ? "serial_id=".(int)$serial : "batch_id=".(int)$batch);
		warehouse_config_dimension_update_where('wh_bin_stock', $where,
			"stock_status='quarantine',qty_available=0", 'could not quarantine inspected stock');
	}

	if ($incoming)
		apply_receipt_quality_quantities($insp, $accepted_qty);
	if ($recall_release)
		\Notrinos\Inventory\RecallOutcomes::freeInspected($insp, $accepted_qty);

	if (!commit_transaction()) {
		cancel_transaction();
		$return['message'] = _('Could not save the inspection.');
		return $return;
	}

	$return['success'] = true;
	$return['result'] = $result;
	$return['message'] = sprintf(_('Inspection #%d completed with result: %s'),
		$inspection_id, get_qc_result_label($result));

	return $return;
}

/**
 * Auto-create inspections from a GRN for items that require QC.
 *
 * @param int    $grn_no    GRN batch ID
 * @param string $loc_code  Warehouse location code
 * @return array Created inspection IDs
 */
function auto_create_inspections_from_grn($grn_no, $loc_code)
{
	$created = array();

	$sql = "SELECT gi.id AS grn_item_id, gi.item_code, gi.qty_recd, "
		. "gi.batch_id, gi.serial_numbers_json, "
		. "sm.quality_inspection_required, sm.track_by "
		. "FROM " . TB_PREF . "grn_items gi "
		. "JOIN " . TB_PREF . "stock_master sm ON gi.item_code = sm.stock_id "
		. "WHERE gi.grn_batch_id=" . (int)$grn_no
		. " AND sm.quality_inspection_required=1";

	$result = db_query($sql, 'could not get GRN items for QC');

	while ($row = db_fetch($result)) {
		$batch_id = !empty($row['batch_id']) ? (int)$row['batch_id'] : null;
		// Distinct lots on the same receipt have independent inspections.
		$check_sql = "SELECT id FROM " . TB_PREF . "quality_inspections "
			. "WHERE trans_type=" . ST_SUPPRECEIVE
			. " AND trans_no=" . (int)$grn_no
			. " AND stock_id=" . db_escape($row['item_code'])
			. " AND batch_id <=> ".($batch_id ?: "NULL");
		$existing = db_query($check_sql, 'could not check existing inspection');
		if (db_fetch($existing))
			continue;

		require_once $GLOBALS['path_to_root'].'/purchasing/includes/db/purchase_document_tracking_db.inc';
		purchase_grn_item_dimension_group($grn_no, (string)$row['item_code'], function() use ($row) {
			return db_query("UPDATE ".TB_PREF."grn_items SET inspection_status='pending' WHERE id=".(int)$row['grn_item_id'],
				'could not mark receipt as pending inspection');
		});

		// For serial-tracked items, create one inspection per serial
		if (in_array($row['track_by'], array('serial', 'serial_batch')) && !empty($row['serial_numbers_json'])) {
			$serial_ids = function_exists('get_grn_serial_ids_from_json')
				? get_grn_serial_ids_from_json($row['serial_numbers_json'], $row['item_code'])
				: array();
			if (is_array($serial_ids)) {
				foreach ($serial_ids as $sid) {
					$insp_id = add_quality_inspection(
						$row['item_code'],
						'incoming',
						ST_SUPPRECEIVE,
						$grn_no,
						1,
						$loc_code,
						$batch_id,
						(int)$sid
					);
					if ($insp_id)
						$created[] = $insp_id;
				}
				continue;
			}
		}

		// Non-serial: one inspection for the full quantity
		$insp_id = add_quality_inspection(
			$row['item_code'],
			'incoming',
			ST_SUPPRECEIVE,
			$grn_no,
			$row['qty_recd'],
			$loc_code,
			$batch_id
		);
		if ($insp_id)
			$created[] = $insp_id;
	}

	return $created;
}

/**
 * Get pending inspections count (for dashboard/badge display).
 *
 * @return int Number of pending inspections
 */
function get_pending_inspections_count()
{
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "quality_inspections"
		. " WHERE result='pending'";
	$result = db_query($sql, 'could not count pending inspections');
	$row = db_fetch($result);
	return (int)$row['cnt'];
}

/**
 * Get quality inspection data formatted for Certificate of Analysis PDF.
 *
 * @param int $inspection_id Inspection ID
 * @return array|false COA data array or false
 */
function get_coa_data($inspection_id)
{
	$insp = get_quality_inspection($inspection_id);
	if (!$insp) return false;

	$readings = get_inspection_readings($inspection_id);
	$reading_list = array();
	while ($r = db_fetch($readings))
		$reading_list[] = $r;

	$counts = count_inspection_readings($inspection_id);

	// Get supplier info if GRN-based
	$supplier_name = '';
	if ($insp['trans_type'] == ST_SUPPRECEIVE && $insp['trans_no']) {
		$sql = "SELECT s.supp_name "
			. "FROM " . TB_PREF . "grn_batch gb "
			. "JOIN " . TB_PREF . "suppliers s ON gb.supplier_id = s.supplier_id "
			. "WHERE gb.id=" . (int)$insp['trans_no'];
		$sup_result = db_query($sql, 'could not get supplier');
		$sup_row = db_fetch($sup_result);
		if ($sup_row) $supplier_name = $sup_row['supp_name'];
	}

	return array(
		'inspection'    => $insp,
		'readings'      => $reading_list,
		'counts'        => $counts,
		'supplier_name' => $supplier_name,
	);
}

/**
 * Supplier of the goods receipt batch an inspection came from.
 *
 * @param int $grn_batch_id Goods receipt batch id (the inspection's trans_no)
 * @return array|false Row with supp_name, or false when the receipt or supplier is missing
 */
function get_inspection_grn_supplier($grn_batch_id)
{
	$sql = "SELECT s.supp_name FROM " . TB_PREF . "grn_batch gb "
		. "JOIN " . TB_PREF . "suppliers s ON gb.supplier_id = s.supplier_id "
		. "WHERE gb.id=" . (int)$grn_batch_id;
	$sup_result = db_query($sql, 'could not get supplier');
	return db_fetch($sup_result);
}

/** Allocate the accepted quantity once across all destination bins for this receipt identity. */
function apply_receipt_quality_quantities($insp, $accepted)
{
	require_once $GLOBALS['path_to_root'].'/inventory/warehouse/includes/db/warehouse_operations_db.inc';
	$document = "source_doc_type=".ST_SUPPRECEIVE." AND source_doc_no=".(int)$insp['trans_no'];
	$identity = "stock_id=".db_escape($insp['stock_id'])
		." AND batch_id <=> ".($insp['batch_id'] ? (int)$insp['batch_id'] : "NULL")
		." AND serial_id <=> ".($insp['serial_id'] ? (int)$insp['serial_id'] : "NULL");
	$lines = db_query("SELECT l.* FROM ".TB_PREF."wh_operation_lines l JOIN ".TB_PREF."wh_operations o ON o.op_id=l.op_id
		WHERE ".$document." AND op_type='putaway' AND op_status IN ('draft','ready','in_progress')
		AND ".$identity." ORDER BY l.line_id FOR UPDATE", 'could not lock inspected putaway lines');
	$remaining = (float)$accepted;
	while ($line = db_fetch($lines)) {
		$qty = min($remaining, (float)$line['qty_planned']);
		$remaining = round($remaining - $qty, 4);
		if ($qty < $line['qty_done'])
			dimension_financial_reference_failure();
		warehouse_config_dimension_update('wh_operation_lines', $line['line_id'],
			"UPDATE ".TB_PREF."wh_operation_lines SET qty_planned=".$qty." WHERE line_id=".(int)$line['line_id'],
			'could not limit putaway to inspected stock');
	}

	// Only a completed direct-to-storage receipt has stock to release now.
	$stored = db_query("SELECT l.* FROM ".TB_PREF."wh_operation_lines l JOIN ".TB_PREF."wh_operations o ON o.op_id=l.op_id
		WHERE ".$document." AND op_type='receipt' AND op_status='done' AND next_op_id IS NULL
		AND ".$identity." ORDER BY l.line_id FOR UPDATE", 'could not read inspected storage lines');
	while ($remaining > 0 && ($line = db_fetch($stored))) {
		if (!tracking_can_release($insp['stock_id'], $insp['serial_id'], $insp['batch_id']))
			break;
		$qty = min($remaining, (float)$line['qty_done']);
		$remaining = round($remaining - $qty, 4);
		warehouse_config_dimension_update_where('wh_bin_stock', $identity." AND wh_loc_id=".(int)$line['to_loc_id']
			." AND stock_status='available' AND qty_reserved=0",
			"qty_available=LEAST(qty_on_hand,qty_available+".$qty.")", 'could not release inspected quantity');
	}

	$pending = db_query("SELECT id FROM ".TB_PREF."grn_items WHERE grn_batch_id=".(int)$insp['trans_no']
		." AND inspection_status='pending' FOR UPDATE", 'could not check sibling decisions');
	if (db_num_rows($pending))
		return;

	$open = db_query("SELECT l.line_id FROM ".TB_PREF."wh_operation_lines l JOIN ".TB_PREF."wh_operations o ON o.op_id=l.op_id
		WHERE ".$document." AND op_type='putaway' AND op_status IN ('draft','ready','in_progress')
		AND l.qty_planned>l.qty_done FOR UPDATE", 'could not check remaining putaway');
	$has_putaway = db_num_rows($open) > 0;
	$ops = db_query("SELECT op_id,op_type FROM ".TB_PREF."wh_operations WHERE ".$document."
		AND op_type IN ('quality_check','putaway') AND op_status IN ('draft','ready','in_progress') ORDER BY op_id FOR UPDATE",
		'could not check quality operations');
	while ($op = db_fetch($ops)) {
		if (!$has_putaway)
			cancel_wh_operation($op['op_id']);
		elseif ($op['op_type'] === 'quality_check')
			complete_wh_operation($op['op_id']);
		else
			update_wh_operation_status($op['op_id'], 'ready');
	}
}

/** A serial decision is one unit of its receipt line, never the whole line. */
function receipt_inspection_status($insp)
{
	$batch = $insp['batch_id'] ? (int)$insp['batch_id'] : 'NULL';
	$items = db_query("SELECT qty_recd FROM ".TB_PREF."grn_items WHERE grn_batch_id=".(int)$insp['trans_no']
		." AND item_code=".db_escape($insp['stock_id'])." AND batch_id <=> ".$batch." FOR UPDATE",
		'could not lock inspected receipt lines');
	$received = 0;
	while ($row = db_fetch($items))
		$received += $row['qty_recd'];

	$rows = db_query("SELECT result,accepted_qty,rejected_qty,serial_id FROM ".TB_PREF."quality_inspections
		WHERE inspection_type='incoming' AND trans_type=".ST_SUPPRECEIVE." AND trans_no=".(int)$insp['trans_no']
		." AND stock_id=".db_escape($insp['stock_id'])." AND batch_id <=> ".$batch." FOR UPDATE",
		'could not reconcile receipt inspections');
	$accepted = $rejected = 0;
	$seen = array();
	while ($row = db_fetch($rows)) {
		if ($row['result'] === 'pending' || ($row['serial_id'] && isset($seen[$row['serial_id']])))
			return 'pending';
		if ($row['serial_id'])
			$seen[$row['serial_id']] = true;
		$accepted += $row['accepted_qty'];
		$rejected += $row['rejected_qty'];
	}
	if ($received <= 0 || round($accepted + $rejected - $received, 4) != 0)
		return 'pending';
	return $rejected == 0 ? 'pass' : ($accepted == 0 ? 'fail' : 'partial');
}
