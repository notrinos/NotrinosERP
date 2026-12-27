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
require_once __DIR__ . '/warehouse_config_tracking_db.inc';
require_once __DIR__ . '/../../../includes/db/inventory_event_classification_db.inc';

/**
 * Warehouse Counting DB Layer — Cycle Count Plans, Count Sessions, Count Lines
 *
 * Provides CRUD + lifecycle management for cycle counting programs.
 * Tables: 0_wh_cycle_count_plans, 0_wh_cycle_counts, 0_wh_cycle_count_lines
 */

//----------------------------------------------------------------------
// Status / type helpers
//----------------------------------------------------------------------

/**
 * Get all possible count statuses.
 *
 * @return array status_key => display_label
 */
function get_count_statuses() {
    return array(
        'draft'       => _('Draft'),
        'in_progress' => _('In Progress'),
        'review'      => _('Review'),
        'submitted'   => _('Submitted'),
        'approved'    => _('Approved'),
        'posted'      => _('Posted'),
    );
}

/**
 * Get color for a count status.
 *
 * @param string $status
 * @return string hex color
 */
function get_count_status_color($status) {
    $colors = array(
        'draft'       => '#6c757d',
        'in_progress' => '#17a2b8',
        'review'      => '#ffc107',
        'submitted'   => '#fd7e14',
        'approved'    => '#28a745',
        'posted'      => '#007bff',
    );
    return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Render a colored status badge.
 *
 * @param string $status
 * @return string HTML span
 */
function count_status_badge($status) {
    $statuses = get_count_statuses();
    $label = isset($statuses[$status]) ? $statuses[$status] : $status;
    $color = get_count_status_color($status);
    return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;color:#fff;'
        . 'background-color:' . $color . ';font-size:11px;font-weight:600;">'
        . $label . '</span>';
}

/**
 * Get count plan methods.
 *
 * @return array method_key => display_label
 */
function get_count_methods() {
    return array(
        'location_based' => _('Location Based'),
        'item_based'     => _('Item Based'),
        'abc_based'      => _('ABC Classification'),
        'full'           => _('Full Count'),
    );
}

/**
 * Get color for a count method.
 *
 * @param string $method
 * @return string hex color
 */
function get_count_method_color($method) {
    $colors = array(
        'location_based' => '#17a2b8',
        'item_based'     => '#6f42c1',
        'abc_based'      => '#fd7e14',
        'full'           => '#dc3545',
    );
    return isset($colors[$method]) ? $colors[$method] : '#6c757d';
}

/**
 * Render a colored method badge.
 *
 * @param string $method
 * @return string HTML span
 */
function count_method_badge($method) {
    $methods = get_count_methods();
    $label = isset($methods[$method]) ? $methods[$method] : $method;
    $color = get_count_method_color($method);
    return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;color:#fff;'
        . 'background-color:' . $color . ';font-size:11px;font-weight:600;">'
        . $label . '</span>';
}

//----------------------------------------------------------------------
// Cycle Count Plan CRUD
//----------------------------------------------------------------------

/**
 * Add a new cycle count plan.
 *
 * @param string      $plan_name
 * @param string      $count_method         location_based|item_based|abc_based|full
 * @param string|null $warehouse_loc_code   NULL for all warehouses
 * @param int         $frequency_days       Days between counts (default 30)
 * @param string|null $abc_class            A|B|C (for abc_based method)
 * @return int new plan_id
 */
function add_cycle_count_plan($plan_name, $count_method, $warehouse_loc_code = null,
    $frequency_days = 30, $abc_class = null) {

    $next_date = date('Y-m-d', strtotime('+' . intval($frequency_days) . ' days'));

    $sql = "INSERT INTO " . TB_PREF . "wh_cycle_count_plans
        (plan_name, count_method, warehouse_loc_code, frequency_days, abc_class, next_count_date, active)
        VALUES ("
        . db_escape($plan_name) . ", "
        . db_escape($count_method) . ", "
        . ($warehouse_loc_code ? db_escape($warehouse_loc_code) : "NULL") . ", "
        . db_escape(intval($frequency_days)) . ", "
        . ($abc_class ? db_escape($abc_class) : "NULL") . ", "
        . "'" . $next_date . "', 1)";

        return warehouse_config_dimension_write('wh_cycle_count_plans', null, array('custom_data' => null), function() use ($sql) {
        return db_query($sql, 'could not add cycle count plan') ? db_insert_id() : false;
    });
}

/**
 * Update an existing cycle count plan.
 *
 * @param int         $plan_id
 * @param string      $plan_name
 * @param string      $count_method
 * @param string|null $warehouse_loc_code
 * @param int         $frequency_days
 * @param string|null $abc_class
 * @param int         $active
 */
function update_cycle_count_plan($plan_id, $plan_name, $count_method, $warehouse_loc_code = null,
    $frequency_days = 30, $abc_class = null, $active = 1) {

    $sql = "UPDATE " . TB_PREF . "wh_cycle_count_plans SET "
        . "plan_name = " . db_escape($plan_name) . ", "
        . "count_method = " . db_escape($count_method) . ", "
        . "warehouse_loc_code = " . ($warehouse_loc_code ? db_escape($warehouse_loc_code) : "NULL") . ", "
        . "frequency_days = " . db_escape(intval($frequency_days)) . ", "
        . "abc_class = " . ($abc_class ? db_escape($abc_class) : "NULL") . ", "
        . "active = " . db_escape(intval($active))
        . " WHERE plan_id = " . db_escape(intval($plan_id));

        return warehouse_config_dimension_write('wh_cycle_count_plans', intval($plan_id), array(), function() use ($sql) {
        return db_query($sql, 'could not update cycle count plan') ? true : false;
    }) ? true : false;
}

/**
 * Get a single cycle count plan.
 *
 * @param int $plan_id
 * @return array|false
 */
function get_cycle_count_plan($plan_id) {
    $sql = "SELECT p.*, l.location_name
        FROM " . TB_PREF . "wh_cycle_count_plans p
        LEFT JOIN " . TB_PREF . "locations l ON p.warehouse_loc_code = l.loc_code
        WHERE p.plan_id = " . db_escape(intval($plan_id));
    $result = db_query($sql, 'could not get cycle count plan');
    return db_fetch($result);
}

/**
 * Get cycle count plans with optional filters.
 *
 * @param string|null $warehouse_loc_code
 * @param string|null $count_method
 * @param bool        $show_inactive
 * @return resource
 */
function get_cycle_count_plans($warehouse_loc_code = null, $count_method = null, $show_inactive = false) {
    $sql = "SELECT p.*, l.location_name,
            (SELECT COUNT(*) FROM " . TB_PREF . "wh_cycle_counts c WHERE c.plan_id = p.plan_id) AS total_counts
        FROM " . TB_PREF . "wh_cycle_count_plans p
        LEFT JOIN " . TB_PREF . "locations l ON p.warehouse_loc_code = l.loc_code
        WHERE 1=1";

    if ($warehouse_loc_code)
        $sql .= " AND p.warehouse_loc_code = " . db_escape($warehouse_loc_code);
    if ($count_method)
        $sql .= " AND p.count_method = " . db_escape($count_method);
    if (!$show_inactive)
        $sql .= " AND p.active = 1";

    $sql .= " ORDER BY p.plan_name";
    return db_query($sql, 'could not get cycle count plans');
}

/**
 * Check if a plan can be deleted (no associated counts).
 *
 * @param int $plan_id
 * @return bool
 */
function can_delete_cycle_count_plan($plan_id) {
    $sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "wh_cycle_counts
        WHERE plan_id = " . db_escape(intval($plan_id));
    $result = db_query($sql, 'could not check plan usage');
    $row = db_fetch($result);
    return ($row['cnt'] == 0);
}

/**
 * Delete a cycle count plan.
 *
 * @param int $plan_id
 */
function delete_cycle_count_plan($plan_id) {
    $sql = "DELETE FROM " . TB_PREF . "wh_cycle_count_plans
        WHERE plan_id = " . db_escape(intval($plan_id));
        // The no-sessions rule is repeated on the locked plan; retained Dimension history refuses removal.
    return warehouse_config_dimension_write('wh_cycle_count_plans', intval($plan_id), array(), function() use ($sql, $plan_id) {
        $used = db_query("SELECT count_id FROM " . TB_PREF . "wh_cycle_counts WHERE plan_id = " . db_escape(intval($plan_id)) . " LIMIT 1 FOR UPDATE", 'could not check plan usage');
        if (!$used || db_num_rows($used) > 0)
            return false;
        return db_query($sql, 'could not delete cycle count plan') ? true : false;
    }, true) ? true : false;
}

//----------------------------------------------------------------------
// Cycle Count Session CRUD
//----------------------------------------------------------------------

/**
 * Add a new cycle count session.
 *
 * @param string      $count_date           Display-format date
 * @param string      $warehouse_loc_code
 * @param int|null    $plan_id
 * @param string      $memo
 * @param bool        $blind                Hide the expected quantities from the counter
 * @return int new count_id
 */
function add_cycle_count($count_date, $warehouse_loc_code, $plan_id = null, $memo = '', $blind = false) {
    $custom_data = $blind ? '{"blind_count":true}' : null;

    $sql = "INSERT INTO " . TB_PREF . "wh_cycle_counts
        (count_date, status, warehouse_loc_code, plan_id, custom_data, memo)
        VALUES ("
        . "'" . date2sql($count_date) . "', "
        . "'draft', "
        . db_escape($warehouse_loc_code) . ", "
        . ($plan_id ? db_escape(intval($plan_id)) : "NULL") . ", "
        . ($blind ? db_escape_json($custom_data) : "NULL") . ", "
        . db_escape($memo) . ")";

    // Only a blind count writes metadata: the stored default of the others must stay NULL.
    return warehouse_config_dimension_write('wh_cycle_counts', null, array('custom_data' => $custom_data), function() use ($sql) {
        return db_query($sql, 'could not add cycle count') ? db_insert_id() : false;
    });
}

/**
 * Update a draft count session. Its lines are listed anew when the warehouse or the plan changes, so they always
 * belong to the site and the plan that the session shows.
 *
 * @param int         $count_id
 * @param string      $count_date
 * @param string      $warehouse_loc_code
 * @param int|null    $plan_id
 * @param string      $memo
 * @return bool False when the session is not a draft any more; nothing is written then
 */
function update_cycle_count($count_id, $count_date, $warehouse_loc_code, $plan_id = null, $memo = '') {
    if (!begin_transaction())
        return false;
    $draft = db_fetch(db_query("SELECT status, warehouse_loc_code, plan_id FROM " . TB_PREF . "wh_cycle_counts
        WHERE count_id = " . intval($count_id) . " FOR UPDATE", 'could not lock the cycle count'));
    if (!$draft || $draft['status'] != 'draft') {
        cancel_transaction();
        return false;
    }
    $new_scope = $draft['warehouse_loc_code'] != $warehouse_loc_code || (int)$draft['plan_id'] !== (int)$plan_id;

    $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET "
        . "count_date = '" . date2sql($count_date) . "', "
        . "warehouse_loc_code = " . db_escape($warehouse_loc_code) . ", "
        . "plan_id = " . ($plan_id ? db_escape(intval($plan_id)) : "NULL") . ", "
        . "memo = " . db_escape($memo)
        . " WHERE count_id = " . db_escape(intval($count_id));

    if (!warehouse_config_dimension_write('wh_cycle_counts', intval($count_id), array(), function() use ($sql) {
        return db_query($sql, 'could not update cycle count') ? true : false;
    })) {
        cancel_transaction();
        return false;
    }
    if ($new_scope) {
        db_query("DELETE FROM " . TB_PREF . "wh_cycle_count_lines WHERE count_id = " . intval($count_id), 'could not clear the count lines');
        generate_count_lines($count_id, $plan_id);
    }
    if (!commit_transaction()) {
        cancel_transaction();
        return false;
    }
    return true;
}

/**
 * Get a single cycle count with JOINs.
 *
 * @param int $count_id
 * @return array|false
 */
function get_cycle_count($count_id) {
    $sql = "SELECT c.*, l.location_name, p.plan_name,
            (SELECT COUNT(*) FROM " . TB_PREF . "wh_cycle_count_lines cl WHERE cl.count_id = c.count_id) AS total_lines,
            (SELECT COUNT(*) FROM " . TB_PREF . "wh_cycle_count_lines cl2
                WHERE cl2.count_id = c.count_id AND cl2.counted_qty IS NOT NULL) AS counted_lines,
            (SELECT COUNT(*) FROM " . TB_PREF . "wh_cycle_count_lines cl3
                WHERE cl3.count_id = c.count_id AND cl3.variance_qty <> 0 AND cl3.counted_qty IS NOT NULL) AS variance_lines
        FROM " . TB_PREF . "wh_cycle_counts c
        LEFT JOIN " . TB_PREF . "locations l ON c.warehouse_loc_code = l.loc_code
        LEFT JOIN " . TB_PREF . "wh_cycle_count_plans p ON c.plan_id = p.plan_id
        WHERE c.count_id = " . db_escape(intval($count_id));
    $result = db_query($sql, 'could not get cycle count');
    return db_fetch($result);
}

/**
 * Get cycle counts with optional filters.
 *
 * @param string|null $warehouse_loc_code
 * @param string|null $status
 * @param int|null    $plan_id
 * @param int         $limit
 * @param int         $offset
 * @return resource
 */
function get_cycle_counts($warehouse_loc_code = null, $status = null, $plan_id = null,
    $limit = 50, $offset = 0) {

    $sql = "SELECT c.*, l.location_name, p.plan_name,
            (SELECT COUNT(*) FROM " . TB_PREF . "wh_cycle_count_lines cl WHERE cl.count_id = c.count_id) AS total_lines,
            (SELECT COUNT(*) FROM " . TB_PREF . "wh_cycle_count_lines cl2
                WHERE cl2.count_id = c.count_id AND cl2.counted_qty IS NOT NULL) AS counted_lines
        FROM " . TB_PREF . "wh_cycle_counts c
        LEFT JOIN " . TB_PREF . "locations l ON c.warehouse_loc_code = l.loc_code
        LEFT JOIN " . TB_PREF . "wh_cycle_count_plans p ON c.plan_id = p.plan_id
        WHERE 1=1";

    if ($warehouse_loc_code)
        $sql .= " AND c.warehouse_loc_code = " . db_escape($warehouse_loc_code);

    if ($status) {
        if (is_array($status)) {
            $escaped = array();
            foreach ($status as $s) $escaped[] = db_escape($s);
            $sql .= " AND c.status IN (" . implode(',', $escaped) . ")";
        } else {
            $sql .= " AND c.status = " . db_escape($status);
        }
    }

    if ($plan_id)
        $sql .= " AND c.plan_id = " . db_escape(intval($plan_id));

    $sql .= " ORDER BY c.count_id DESC";
    $sql .= " LIMIT " . intval($limit) . " OFFSET " . intval($offset);

    return db_query($sql, 'could not get cycle counts');
}

/**
 * Count cycle count records (for pagination / summaries).
 *
 * @param string|null $warehouse_loc_code
 * @param string|null $status   Can be string or array
 * @return int
 */
function count_cycle_counts($warehouse_loc_code = null, $status = null) {
    $sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "wh_cycle_counts c WHERE 1=1";

    if ($warehouse_loc_code)
        $sql .= " AND c.warehouse_loc_code = " . db_escape($warehouse_loc_code);

    if ($status) {
        if (is_array($status)) {
            $escaped = array();
            foreach ($status as $s) $escaped[] = db_escape($s);
            $sql .= " AND c.status IN (" . implode(',', $escaped) . ")";
        } else {
            $sql .= " AND c.status = " . db_escape($status);
        }
    }

    $result = db_query($sql, 'could not count cycle counts');
    $row = db_fetch($result);
    return intval($row['cnt']);
}

/**
 * Check if a count can be deleted (only draft status).
 *
 * @param int $count_id
 * @return bool
 */
function can_delete_cycle_count($count_id) {
    $count = get_cycle_count($count_id);
    if (!$count) return false;
    return ($count['status'] == 'draft');
}

/**
 * Delete a cycle count and its lines (cascade via FK).
 *
 * @param int $count_id
 */
function delete_cycle_count($count_id) {
    $sql = "DELETE FROM " . TB_PREF . "wh_cycle_counts
        WHERE count_id = " . db_escape(intval($count_id));
        // Refused while the count retains a Dimension reference (closed/orphan included).
    return warehouse_config_dimension_write('wh_cycle_counts', intval($count_id), array(), function() use ($sql) {
        return db_query($sql, 'could not delete cycle count') ? true : false;
    }, true) ? true : false;
}

/**
 * SQL condition for a blind count that is still being counted. Its expected quantities and variances stay hidden.
 *
 * @param string $count Alias of wh_cycle_counts in the query
 * @return string
 */
function get_open_blind_count_condition($count = 'c') {
    return $count . ".status IN ('draft', 'in_progress') AND " . $count . ".custom_data LIKE '%\"blind_count\":true%'";
}

/**
 * Whether the expected quantities of a count are hidden: it was created blind and is not submitted for review yet.
 *
 * @param array|false $count Count header
 * @return bool
 */
function cycle_count_hides_expected($count) {
    if (!$count || !in_array($count['status'], array('draft', 'in_progress'), true))
        return false;
    $custom = json_decode((string)$count['custom_data'], true);
    return !empty($custom['blind_count']);
}

/**
 * Whether an open blind count includes a bin.
 *
 * @param int $wh_loc_id Bin location id
 * @return bool
 */
function bin_is_in_open_blind_count($wh_loc_id) {
    $result = db_query("SELECT c.count_id FROM " . TB_PREF . "wh_cycle_counts c
        INNER JOIN " . TB_PREF . "wh_cycle_count_lines l ON l.count_id = c.count_id
        WHERE l.wh_loc_id = " . intval($wh_loc_id) . " AND " . get_open_blind_count_condition() . " LIMIT 1", 'could not check blind counts');
    return db_num_rows($result) > 0;
}

/**
 * Record what a scanner counted in a bin of a session in progress. Goods that are not on the list get a line of their own.
 *
 * @param int      $count_id
 * @param string   $warehouse_loc_code Warehouse chosen on the scanner
 * @param int      $wh_loc_id          Bin location id
 * @param string   $stock_id
 * @param float    $counted_qty
 * @param int|null $batch_id
 * @param int|null $serial_id
 * @return array|false Saved line, or false when the session is not counted at this bin
 */
function record_cycle_count_scan($count_id, $warehouse_loc_code, $wh_loc_id, $stock_id, $counted_qty, $batch_id = null, $serial_id = null) {
    if (!begin_transaction())
        return false;
    $session = db_fetch(db_query("SELECT c.count_id FROM " . TB_PREF . "wh_cycle_counts c
        INNER JOIN " . TB_PREF . "wh_locations b ON b.warehouse_loc_code = c.warehouse_loc_code
        INNER JOIN " . TB_PREF . "wh_location_types t ON t.id = b.location_type_id
        WHERE c.count_id = " . intval($count_id) . " AND c.status = 'in_progress' AND c.warehouse_loc_code = " . db_escape($warehouse_loc_code) . "
        AND b.loc_id = " . intval($wh_loc_id) . " AND b.is_active = 1 AND t.can_store = 1 FOR UPDATE", 'could not lock the count session'));
    if (!$session) {
        cancel_transaction();
        return false;
    }
    $line = db_fetch(db_query("SELECT line_id, memo FROM " . TB_PREF . "wh_cycle_count_lines
        WHERE count_id = " . intval($count_id) . " AND wh_loc_id = " . intval($wh_loc_id) . " AND stock_id = " . db_escape($stock_id) . "
        AND COALESCE(batch_id, 0) = " . intval($batch_id) . " AND COALESCE(serial_id, 0) = " . intval($serial_id) . " ORDER BY line_id LIMIT 1", 'could not find the count line'));
    if ($line) {
        $line_id = $line['line_id'];
        record_count_line($line_id, $counted_qty, (string)$line['memo']);
    } else
        $line_id = add_manual_count_line($count_id, $wh_loc_id, $stock_id, $counted_qty, $batch_id, $serial_id, _('Manually added — unexpected item'));
    if (!commit_transaction()) {
        cancel_transaction();
        return false;
    }

    return get_cycle_count_line($line_id);
}

/**
 * Add a line for goods that the counter found although the session does not list them at that bin.
 *
 * @param int       $count_id
 * @param int       $wh_loc_id   Bin location id
 * @param string    $stock_id
 * @param float|bool $counted_qty Counted quantity, or false when the entry is not a number
 * @param string    $batch_no    Batch number, for an item tracked by batch
 * @param string    $serial_no   Serial number, for an item tracked by serial number
 * @return string Reason why the line was refused, or an empty string when it was added
 */
function add_unexpected_count_line($count_id, $wh_loc_id, $stock_id, $counted_qty, $batch_no = '', $serial_no = '') {
    global $path_to_root;
    include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
    include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');
    $item = $stock_id !== '' ? stock_master_entity::find($stock_id) : false;
    if (!$wh_loc_id || !$item || !empty($item['inactive']) || !in_array($item['mb_flag'], array('B', 'M'), true))
        return _('Please select both a bin and an item for the manual line.');
    if (!is_numeric($counted_qty) || !($counted_qty >= 0 && $counted_qty <= 99999999999) || round($counted_qty, 4) != $counted_qty)
        return _('Enter the counted quantity, 0 or more.');

    $batch_id = $serial_id = null;
    if (in_array($item['track_by'], array('batch', 'serial_batch', 'both'), true)) {
        $batch = trim($batch_no) !== '' ? get_stock_batch_by_code(trim($batch_no), $stock_id) : false;
        if (!$batch)
            return sprintf(_('Enter the batch number of item "%s".'), $stock_id);
        $batch_id = (int)$batch['id'];
    }
    if (in_array($item['track_by'], array('serial', 'serial_batch', 'both'), true)) {
        $serial = trim($serial_no) !== '' ? get_serial_number_by_code(trim($serial_no), $stock_id) : false;
        if (!$serial)
            return sprintf(_('Enter the serial number of item "%s".'), $stock_id);
        if ($counted_qty != 0 && $counted_qty != 1)
            return _('Count 1 for a serial number that is in the bin, or 0.');
        $serial_id = (int)$serial['id'];
    }

    if (!begin_transaction())
        return _('The count line could not be added.');
    $refusal = '';
    $session = db_fetch(db_query("SELECT status, warehouse_loc_code FROM " . TB_PREF . "wh_cycle_counts WHERE count_id = " . intval($count_id) . " FOR UPDATE", 'could not lock the count session'));
    $bin = db_fetch(db_query("SELECT b.warehouse_loc_code FROM " . TB_PREF . "wh_locations b INNER JOIN " . TB_PREF . "wh_location_types t ON t.id = b.location_type_id
        WHERE b.loc_id = " . intval($wh_loc_id) . " AND b.is_active = 1 AND t.can_store = 1", 'could not read the bin'));
    if (!$session || $session['status'] !== 'in_progress' || !$bin || $bin['warehouse_loc_code'] !== $session['warehouse_loc_code'])
        $refusal = _('Choose a count session in progress and a bin of its warehouse.');
    elseif (db_num_rows(db_query("SELECT line_id FROM " . TB_PREF . "wh_cycle_count_lines WHERE count_id = " . intval($count_id) . " AND wh_loc_id = " . intval($wh_loc_id) . "
        AND stock_id = " . db_escape($stock_id) . " AND COALESCE(batch_id, 0) = " . intval($batch_id) . " AND COALESCE(serial_id, 0) = " . intval($serial_id) . " LIMIT 1", 'could not find the count line')))
        $refusal = sprintf(_('Item "%s" is already listed at this bin. Enter its counted quantity on that line.'), $stock_id);
    if ($refusal !== '') {
        cancel_transaction();
        return $refusal;
    }
    add_manual_count_line($count_id, $wh_loc_id, $stock_id, $counted_qty, $batch_id, $serial_id, _('Manually added — unexpected item'));
    if (!commit_transaction()) {
        cancel_transaction();
        return _('The count line could not be added.');
    }
    return '';
}

/**
 * Take the expected quantity of every line from the bins. Goods may have moved since the session was created or last counted.
 *
 * @param int $count_id
 * @return bool
 */
function refresh_cycle_count_expected($count_id) {
    return db_query("UPDATE " . TB_PREF . "wh_cycle_count_lines l SET l.system_qty = (SELECT COALESCE(SUM(b.qty_on_hand), 0)
            FROM " . TB_PREF . "wh_bin_stock b WHERE b.wh_loc_id = l.wh_loc_id AND b.stock_id = l.stock_id
            AND COALESCE(b.batch_id, 0) = COALESCE(l.batch_id, 0) AND COALESCE(b.serial_id, 0) = COALESCE(l.serial_id, 0))
        WHERE l.count_id = " . intval($count_id), 'could not refresh the expected quantities') ? true : false;
}

//----------------------------------------------------------------------
// Cycle Count Line Operations
//----------------------------------------------------------------------

/**
 * Add a count line.
 *
 * @param int         $count_id
 * @param int         $wh_loc_id       Bin location id
 * @param string      $stock_id
 * @param float       $system_qty      Expected qty from system
 * @param int|null    $batch_id
 * @param int|null    $serial_id
 * @return int new line_id
 */
function add_cycle_count_line($count_id, $wh_loc_id, $stock_id, $system_qty,
    $batch_id = null, $serial_id = null) {

    $sql = "INSERT INTO " . TB_PREF . "wh_cycle_count_lines
        (count_id, wh_loc_id, stock_id, system_qty, batch_id, serial_id)
        VALUES ("
        . db_escape(intval($count_id)) . ", "
        . db_escape(intval($wh_loc_id)) . ", "
        . db_escape($stock_id) . ", "
        . db_escape($system_qty) . ", "
        . ($batch_id ? db_escape(intval($batch_id)) : "NULL") . ", "
        . ($serial_id ? db_escape(intval($serial_id)) : "NULL") . ")";

    db_query($sql, 'could not add cycle count line');
    return db_insert_id();
}

/**
 * Get lines for a count session with JOINs to item, location, batch, serial.
 *
 * @param int  $count_id
 * @param bool $only_variance  If true, only lines with variance
 * @return resource
 */
function get_cycle_count_lines($count_id, $only_variance = false) {
    $sql = "SELECT cl.*, sm.description AS item_description, sm.units,
            wl.loc_code AS bin_code, wl.loc_name AS bin_name,
            sb.batch_no, sb.expiry_date AS batch_expiry,
            sn.serial_no
        FROM " . TB_PREF . "wh_cycle_count_lines cl
        LEFT JOIN " . TB_PREF . "stock_master sm ON cl.stock_id = sm.stock_id
        LEFT JOIN " . TB_PREF . "wh_locations wl ON cl.wh_loc_id = wl.loc_id
        LEFT JOIN " . TB_PREF . "stock_batches sb ON cl.batch_id = sb.id
        LEFT JOIN " . TB_PREF . "serial_numbers sn ON cl.serial_id = sn.id
        WHERE cl.count_id = " . db_escape(intval($count_id));

    if ($only_variance)
        $sql .= " AND cl.counted_qty IS NOT NULL AND cl.variance_qty <> 0";

    $sql .= " ORDER BY wl.loc_code, cl.stock_id, cl.batch_id, cl.serial_id";
    return db_query($sql, 'could not get cycle count lines');
}

/**
 * Get a single count line.
 *
 * @param int $line_id
 * @return array|false
 */
function get_cycle_count_line($line_id) {
    $sql = "SELECT cl.*, sm.description AS item_description,
            wl.loc_code AS bin_code, wl.loc_name AS bin_name
        FROM " . TB_PREF . "wh_cycle_count_lines cl
        LEFT JOIN " . TB_PREF . "stock_master sm ON cl.stock_id = sm.stock_id
        LEFT JOIN " . TB_PREF . "wh_locations wl ON cl.wh_loc_id = wl.loc_id
        WHERE cl.line_id = " . db_escape(intval($line_id));
    $result = db_query($sql, 'could not get cycle count line');
    return db_fetch($result);
}

/**
 * Record a counted quantity for a line.
 *
 * @param int   $line_id
 * @param float $counted_qty
 * @param string $memo
 */
function record_count_line($line_id, $counted_qty, $memo = '') {
    $line = get_cycle_count_line($line_id);
    if (!$line) return;

    $variance = $counted_qty - $line['system_qty'];

    $sql = "UPDATE " . TB_PREF . "wh_cycle_count_lines SET "
        . "counted_qty = " . db_escape($counted_qty) . ", "
        . "variance_qty = " . db_escape($variance) . ", "
        . "memo = " . db_escape($memo)
        . " WHERE line_id = " . db_escape(intval($line_id));

    db_query($sql, 'could not record count line');
}

//----------------------------------------------------------------------
// Count Session Lifecycle
//----------------------------------------------------------------------

/**
 * Generate count lines from current bin stock for a count session.
 *
 * Populates count_lines based on the count's warehouse and optionally
 * a plan's method (location-based, item-based, ABC-based, or full).
 *
 * @param int      $count_id
 * @param int|null $plan_id   If provided, uses the plan's method to filter
 * @return int number of lines generated
 */
function generate_count_lines($count_id, $plan_id = null) {
    $count = get_cycle_count($count_id);
    if (!$count) return 0;

    $warehouse_loc_code = $count['warehouse_loc_code'];
    $method = 'full';
    $abc_class = null;

    if ($plan_id) {
        $plan = get_cycle_count_plan($plan_id);
        if ($plan) {
            $method = $plan['count_method'];
            $abc_class = $plan['abc_class'];
        }
    }

    // Build query to get current bin stock for the warehouse
    $sql = "SELECT bs.wh_loc_id, bs.stock_id, bs.qty_on_hand, bs.batch_id, bs.serial_id
        FROM " . TB_PREF . "wh_bin_stock bs
        INNER JOIN " . TB_PREF . "wh_locations wl ON bs.wh_loc_id = wl.loc_id
        WHERE wl.warehouse_loc_code = " . db_escape($warehouse_loc_code)
        . " AND wl.is_active = 1";

    // Method-specific filters
    if ($method == 'abc_based' && $abc_class) {
        $sql .= " AND EXISTS (SELECT 1 FROM " . TB_PREF . "stock_master sm2
            WHERE sm2.stock_id = bs.stock_id AND sm2.abc_class = " . db_escape($abc_class) . ")";
    }

    $sql .= " ORDER BY wl.loc_code, bs.stock_id";
    $result = db_query($sql, 'could not query bin stock for count generation');

    $lines_created = 0;
    while ($row = db_fetch($result)) {
        add_cycle_count_line(
            $count_id,
            $row['wh_loc_id'],
            $row['stock_id'],
            $row['qty_on_hand'],
            $row['batch_id'] ? $row['batch_id'] : null,
            $row['serial_id'] ? $row['serial_id'] : null
        );
        $lines_created++;
    }

    // For location-based or full count, also add lines for storable bins that have NO stock
    // (so counters can report unexpected items)
    if ($method == 'location_based' || $method == 'full') {
        $sql2 = "SELECT wl.loc_id
            FROM " . TB_PREF . "wh_locations wl
            INNER JOIN " . TB_PREF . "wh_location_types lt ON wl.location_type_id = lt.id
            WHERE wl.warehouse_loc_code = " . db_escape($warehouse_loc_code)
            . " AND lt.can_store = 1 AND wl.is_active = 1
            AND NOT EXISTS (SELECT 1 FROM " . TB_PREF . "wh_bin_stock bs WHERE bs.wh_loc_id = wl.loc_id)";
        $result2 = db_query($sql2, 'could not query empty bins');

        // Empty bins don't auto-generate lines; counters will add lines manually if they find items
    }

    return $lines_created;
}

/**
 * Start a count session (draft → in_progress).
 *
 * @param int $count_id
 * @return bool success
 */
function start_cycle_count($count_id) {
    $count = get_cycle_count($count_id);
    if (!$count || $count['status'] != 'draft') return false;

    $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET "
        . "status = 'in_progress', "
        . "counted_by = " . db_escape($_SESSION['wa_current_user']->user)
        . " WHERE count_id = " . db_escape(intval($count_id)) . " AND status = 'draft'";
    return warehouse_config_dimension_write('wh_cycle_counts', intval($count_id), array(), function() use ($sql, $count_id) {
        return db_query($sql, 'could not start cycle count') && db_num_affected_rows() === 1 && refresh_cycle_count_expected($count_id);
    }) ? true : false;
}

/**
 * Submit a count for review (in_progress → review).
 *
 * @param int $count_id
 * @return bool success
 */
function submit_cycle_count_for_review($count_id) {
    $count = get_cycle_count($count_id);
    if (!$count || $count['status'] != 'in_progress') return false;

    // Check all lines have been counted
    $sql = "SELECT COUNT(*) AS uncounted FROM " . TB_PREF . "wh_cycle_count_lines
        WHERE count_id = " . db_escape(intval($count_id)) . " AND counted_qty IS NULL";
    $result = db_query($sql, 'could not check uncounted lines');
    $row = db_fetch($result);
    if ($row['uncounted'] > 0) return false;

    $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET status = 'review'
        WHERE count_id = " . db_escape(intval($count_id));
        return warehouse_config_dimension_write('wh_cycle_counts', intval($count_id), array(), function() use ($sql) {
        return db_query($sql, 'could not submit cycle count for review') ? true : false;
    }) ? true : false;
}

/**
 * Calculate approval amount for a cycle count based on variance value.
 *
 * @param int $count_id
 * @return float
 */
function get_cycle_count_approval_amount($count_id)
{
    $lines = get_cycle_count_lines($count_id, true);
    $amount = 0;

    while ($line = db_fetch($lines)) {
        $variance = isset($line['variance_qty']) ? (float)$line['variance_qty'] : 0;
        if ($variance == 0)
            continue;

        $item = stock_master_entity::find($line['stock_id']);
        $cost = $item ? (float)$item['material_cost'] : 0;
        $amount += abs($variance * $cost);
    }

    return (float)$amount;
}

/**
 * DIM-INV-002: every variance line of one count in the stable posting order.
 *
 * Approval-time freezing and posting-time reading both use this single order, so the position of a line
 * is its identity in the frozen classification; the sealed evidence also names the native line id.
 *
 * @param int $count_id Count session
 * @return array Variance line rows
 */
function get_cycle_count_variance_rows($count_id)
{
    $rows = array();
    $result = get_cycle_count_lines($count_id, true);
    while ($row = db_fetch($result))
        $rows[] = $row;
    return $rows;
}

/**
 * DIM-INV-002: capture the pending classification revisions of a count that is submitted for approval.
 *
 * @param int $count_id Count session
 * @return array payload and context to merge into the approval submission (empty for a legacy install)
 * @throws DimensionFinancialReferenceWriteException
 */
function warehouse_cycle_count_classification_draft($count_id)
{
    $empty = array('payload' => array(), 'context' => array());
    if (!function_exists('inventory_event_classification_draft') || !inventory_event_classification_ready())
        return $empty;
    $count = get_cycle_count($count_id);
    $lines = array();
    foreach (get_cycle_count_variance_rows($count_id) as $row)
        $lines[] = inventory_event_classification_line($row['stock_id'], $row['variance_qty'], null,
            array('count_id' => (int)$count_id, 'count_line_id' => (int)$row['line_id']));
    if (!$count || !count($lines))
        return $empty;
    return inventory_event_classification_draft(ST_WH_CYCLE_COUNT, $lines, sql2date($count['count_date']),
        array('count_id' => (int)$count_id));
}

/**
 * DIM-INV-002: freeze the classification of a count once, at approval.
 *
 * The adjustment is posted by a later, separate action, so the pair is decided here. A sealed approval
 * draft is bound to the count identity; an auto-approved count resolves its lines as a new event.
 * An exact retry never re-resolves (the frozen anchor is kept).
 *
 * @param array      $count      Count header
 * @param array|null $draft_data Restored approval payload, or null for an auto-approved count
 * @return array|null Capture result, or null when nothing needed freezing
 * @throws DimensionFinancialReferenceWriteException
 */
function warehouse_cycle_count_freeze_classification($count, $draft_data)
{
    $count_id = (int)$count['count_id'];
    $rows = get_cycle_count_variance_rows($count_id);
    if (!count($rows) || inventory_event_classification_anchor_line(ST_WH_CYCLE_COUNT, $count_id, 1) !== null)
        return null;
    $carriers = is_array($draft_data) && isset($draft_data['classification_intents'])
        ? inventory_event_classification_carriers($draft_data, true) : null;
    if ($carriers !== null && count($carriers['lines']) !== count($rows)) {
        cancel_transaction();
        throw new DimensionFinancialReferenceWriteException(
            _('The sealed count classification does not match the lines of the count.'));
    }
    $lines = array();
    foreach ($rows as $index => $row) {
        $line = inventory_event_classification_line($row['stock_id'], $row['variance_qty'], null,
            array('count_id' => $count_id, 'count_line_id' => (int)$row['line_id']));
        if ($carriers !== null) {
            $carried = $carriers['lines'][$index];
            if ($carried->stock_id !== $row['stock_id']) {
                cancel_transaction();
                throw new DimensionFinancialReferenceWriteException(
                    _('The sealed count classification does not match the lines of the count.'));
            }
            if (isset($carried->classification_intents))
                $line->classification_intents = $carried->classification_intents;
            if (isset($carried->classification_token))
                $line->classification_token = $carried->classification_token;
        }
        $lines[] = $line;
    }
    return inventory_event_classification_capture(ST_WH_CYCLE_COUNT, $count_id, sql2date($count['count_date']),
        $lines, 'cycle_count_approval', array('count_id' => $count_id),
        $carriers !== null ? $carriers['header'] : null);
}

/**
 * Build cycle count draft payload for core approval.
 *
 * @param int $count_id
 * @return array|false
 */
function get_cycle_count_submission_data($count_id)
{
    $count = get_cycle_count($count_id);
    if (!$count)
        return false;

    $lines = get_cycle_count_lines($count_id, true);
    $line_data = array();

    while ($line = db_fetch($lines)) {
        $variance = isset($line['variance_qty']) ? (float)$line['variance_qty'] : 0;
        if ($variance == 0)
            continue;

        $item = stock_master_entity::find($line['stock_id']);
        $cost = $item ? (float)$item['material_cost'] : 0;

        $line_data[] = array(
            'line_id' => (int)$line['line_id'],
            'stock_id' => $line['stock_id'],
            'item_description' => isset($line['item_description']) ? $line['item_description'] : '',
            'system_qty' => (float)$line['system_qty'],
            'counted_qty' => (float)$line['counted_qty'],
            'variance_qty' => $variance,
            'unit_cost' => $cost,
            'variance_value' => $variance * $cost,
            'bin_code' => isset($line['bin_code']) ? $line['bin_code'] : '',
            'batch_no' => isset($line['batch_no']) ? $line['batch_no'] : '',
            'serial_no' => isset($line['serial_no']) ? $line['serial_no'] : '',
        );
    }

    $statuses = get_count_statuses();

    return array(
        'count_id' => (int)$count['count_id'],
        'count_date' => $count['count_date'],
        'warehouse_loc_code' => $count['warehouse_loc_code'],
        'warehouse_name' => isset($count['location_name']) ? $count['location_name'] : '',
        'status' => $count['status'],
        'status_label' => isset($statuses[$count['status']]) ? $statuses[$count['status']] : $count['status'],
        'plan_id' => $count['plan_id'] ? (int)$count['plan_id'] : 0,
        'plan_name' => isset($count['plan_name']) ? $count['plan_name'] : '',
        'memo' => $count['memo'] ? $count['memo'] : '',
        'variance_line_count' => count($line_data),
        'total_variance_value' => (float)get_cycle_count_approval_amount($count_id),
        'lines' => $line_data,
    );
}

/**
 * Submit a review-ready cycle count to core approval, or approve it when no approval is required.
 *
 * The status, the draft and its first decision are one unit: the count stays in review unless they are all saved.
 *
 * @param int $count_id
 * @return array|bool Approval result with its status, or false when the count is not in review
 */
function submit_cycle_count_for_core_approval($count_id)
{
    $count = get_cycle_count($count_id);
    if (!$count || $count['status'] != 'review')
        return false;

    $approval_registered = class_exists('ApprovalWorkflow') && ApprovalWorkflow::isRegistered(ST_WH_CYCLE_COUNT);
    $approval_amount = (float)get_cycle_count_approval_amount($count_id);
    $approval_required = false;
    $approval = null;

    if ($approval_registered) {
        $approval = get_approval_workflow_service();
        $approval_required = $approval->isApprovalRequired(ST_WH_CYCLE_COUNT, $approval_amount);
    }

    // DIM-INV-002: capture the reviewed pair before the count leaves review, so a refusal changes nothing.
    $classification = $approval_required ? warehouse_cycle_count_classification_draft($count_id) : null;

    if (!begin_transaction())
        return false;
    $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET "
        . "status = 'submitted'"
        . " WHERE count_id = " . db_escape((int)$count_id)
        . " AND status = 'review'";
    if (!warehouse_config_dimension_status_write('wh_cycle_counts', (int)$count_id, $sql, 'could not mark cycle count as submitted')) {
        cancel_transaction();
        return false;
    }

    if (!$approval_required) {
        if (!approve_cycle_count($count_id) || !commit_transaction()) {
            cancel_transaction();
            return false;
        }
        return array('status' => 'auto_approved', 'count_id' => (int)$count_id);
    }

    $reloaded = get_cycle_count($count_id);
    $draft_data = array_merge(get_cycle_count_submission_data($count_id), $classification['payload']);
    $result = $approval->submit(
        ST_WH_CYCLE_COUNT,
        $draft_data,
        $approval_amount,
        array_merge(array(
            'count_id' => (int)$count_id,
            'summary' => sprintf(_('Cycle Count #%d'), (int)$reloaded['count_id']),
            'currency' => get_company_pref('curr_default'),
            'person_type' => PT_MISC,
            'person_id' => $_SESSION['wa_current_user']->user,
            'loc_code' => $reloaded['warehouse_loc_code'],
        ), $classification['context'])
    );

    // Without a saved decision the count goes back to review.
    if (!is_array($result) || !in_array($result['status'], array('pending', 'auto_approved'), true) || !commit_transaction()) {
        cancel_transaction();
        return is_array($result) && !in_array($result['status'], array('pending', 'auto_approved'), true) ? $result : false;
    }

    return $result;
}

/**
 * Approve a count session (submitted → approved).
 *
 * @param int $count_id
 * @return bool success
 */
function approve_cycle_count($count_id, $draft_data = null) {
    $count = get_cycle_count($count_id);
    if (!$count || $count['status'] != 'submitted') return false;

    $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET "
        . "status = 'approved', "
        . "approved_by = " . db_escape($_SESSION['wa_current_user']->user)
        . " WHERE count_id = " . db_escape(intval($count_id));
    // DIM-INV-002: the count's classification is frozen in the same transaction as its approval.
    $freeze = function_exists('inventory_event_classification_ready') && inventory_event_classification_ready();
    if (!$freeze)
        return warehouse_config_dimension_status_write('wh_cycle_counts', intval($count_id), $sql, 'could not approve cycle count');
    if (!begin_transaction())
        return false;
    warehouse_cycle_count_freeze_classification($count, $draft_data);
    if (!warehouse_config_dimension_status_write('wh_cycle_counts', intval($count_id), $sql, 'could not approve cycle count')) {
        cancel_transaction();
        return false;
    }
    return commit_transaction();
}

/**
 * Reject a submitted cycle count back to review.
 *
 * @param int $count_id
 * @return bool
 */
function reject_cycle_count($count_id)
{
    $count = get_cycle_count($count_id);
    if (!$count || $count['status'] != 'submitted')
        return false;

    $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET "
        . "status = 'review'"
        . " WHERE count_id = " . db_escape((int)$count_id)
        . " AND status = 'submitted'";
        return warehouse_config_dimension_status_write('wh_cycle_counts', (int)$count_id, $sql, 'could not reject cycle count');
}

/**
 * Send an approved count back for recounting (approved → in_progress).
 *
 * @param int $count_id
 * @return bool success
 */
function recount_cycle_count($count_id) {
    $count = get_cycle_count($count_id);
    if (!$count || !in_array($count['status'], array('review', 'submitted', 'approved'))) return false;

        // The line reset and the count status change are one unit.
    if (!begin_transaction())
        return false;

    // Clear counted quantities so counter must re-enter
    $sql = "UPDATE " . TB_PREF . "wh_cycle_count_lines SET
        counted_qty = NULL, variance_qty = NULL
        WHERE count_id = " . db_escape(intval($count_id));
    db_query($sql, 'could not reset count lines');
    refresh_cycle_count_expected($count_id);

    $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET "
        . "status = 'in_progress', approved_by = NULL"
        . " WHERE count_id = " . db_escape(intval($count_id));
        if (!warehouse_config_dimension_write('wh_cycle_counts', intval($count_id), array(), function() use ($sql) {
        return db_query($sql, 'could not recount cycle count') ? true : false;
    }) || !commit_transaction()) {
        cancel_transaction();
        return false;
    }
    return true;
}

/**
 * Cancel a count session. Allowed from draft, in_progress, or review.
 *
 * @param int $count_id
 * @return bool success
 */
function cancel_cycle_count($count_id) {
    $count = get_cycle_count($count_id);
    if (!$count || in_array($count['status'], array('posted', 'submitted'))) return false;

    // Simply delete the count (cascade deletes lines via FK)
        return delete_cycle_count($count_id);
}

/**
 * Cancel a submitted cycle count from approval queue back to review.
 *
 * @param int $count_id
 * @return bool
 */
function cancel_cycle_count_submission($count_id)
{
    $count = get_cycle_count($count_id);
    if (!$count || $count['status'] != 'submitted')
        return false;

    $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET "
        . "status = 'review'"
        . " WHERE count_id = " . db_escape((int)$count_id)
        . " AND status = 'submitted'";
        return warehouse_config_dimension_status_write('wh_cycle_counts', (int)$count_id, $sql, 'could not cancel submitted cycle count');
}

/**
 * Post approved adjustments — create stock moves + GL entries for all variance lines.
 *
 * This is the MAIN posting function. It:
 * 1. Creates a single ST_INVADJUST transaction for the whole count
 * 2. For each line with variance, creates a stock_move + GL entries
 * 3. Updates bin stock quantities
 * 4. Updates the plan's last/next count dates
 * 5. Marks the count as 'posted'
 *
 * @param int $count_id
 * @return int|false adjustment transaction number, or false on failure
 */
function post_cycle_count_adjustments($count_id) {
    global $path_to_root, $Refs;

    $count = get_cycle_count($count_id);
    if (!$count || $count['status'] != 'approved') return false;

    // Another session may have posted or reopened the count since it was read.
    if (!begin_transaction())
        return false;
    $locked = db_fetch(db_query("SELECT status FROM " . TB_PREF . "wh_cycle_counts WHERE count_id = " . intval($count_id) . " FOR UPDATE", 'could not lock the cycle count'));
    if (!$locked || $locked['status'] != 'approved') {
        cancel_transaction();
        return false;
    }
    $has_variances = false;

    // Pre-check: any variances to post?
    $check_sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "wh_cycle_count_lines
        WHERE count_id = " . db_escape(intval($count_id))
        . " AND counted_qty IS NOT NULL AND variance_qty <> 0 AND adjustment_posted = 0";
    $check_result = db_query($check_sql, 'could not check variances');
    $check_row = db_fetch($check_result);

    if ($check_row['cnt'] == 0) {
        // No variances — just mark as posted
        $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET
            status = 'posted',
            posted_date = NOW()
            WHERE count_id = " . db_escape(intval($count_id));
        if (!warehouse_config_dimension_write('wh_cycle_counts', intval($count_id), array(), function() use ($sql) {
            return db_query($sql, 'could not mark count as posted') ? true : false;
        })) {
            cancel_transaction();
            return false;
        }

        // Update plan dates if plan-linked
        if ($count['plan_id'])
            update_plan_count_dates($count['plan_id']);

        if (!commit_transaction()) {
            cancel_transaction();
            return false;
        }

        return 0;
    }

    // Create an inventory adjustment transaction
    $adj_id = get_next_trans_no(ST_INVADJUST);
    $date_ = sql2date($count['count_date']);
    $reference = $Refs->get_next(ST_INVADJUST, null, $date_);
    $memo = sprintf(_("Cycle Count #%d adjustment"), $count_id);

    // DIM-INV-002: every unposted line posts the pair frozen at approval (the item default only classifies a
    // count approved before this capture existed). Position and native line id must both match the anchor.
    $captured = null;
    $capture_index = array();
    if (function_exists('inventory_event_classification_ready') && inventory_event_classification_ready()) {
        $capture_lines = array();
        foreach (get_cycle_count_variance_rows($count_id) as $position => $variance_row) {
            if ($variance_row['adjustment_posted'] || (float)$variance_row['variance_qty'] == 0)
                continue;
            $anchor = inventory_event_classification_anchor_line(ST_WH_CYCLE_COUNT, $count_id, $position + 1);
            if ($anchor !== null && (!isset($anchor['evidence']['count_line_id'])
                || (int)$anchor['evidence']['count_line_id'] !== (int)$variance_row['line_id'])) {
                cancel_transaction();
                throw new DimensionFinancialReferenceWriteException(
                    _('The frozen count classification does not match the line being posted.'));
            }
            $evidence = array('count_id' => (int)$count_id, 'count_line_id' => (int)$variance_row['line_id']);
            if ($anchor !== null) {
                $evidence['lineage'] = 'approved_count_snapshot';
                $evidence['anchor_revision'] = (int)$anchor['revision_id'];
            }
            $capture_index[(int)$variance_row['line_id']] = count($capture_lines);
            $capture_lines[] = inventory_event_classification_line($variance_row['stock_id'],
                $variance_row['variance_qty'], $anchor, $evidence);
        }
        try {
            $captured = inventory_event_classification_capture(ST_INVADJUST, $adj_id, $date_, $capture_lines,
                'cycle_count_posting', array('count_id' => (int)$count_id,
                    'location' => (string)$count['warehouse_loc_code']));
        } catch (DimensionFinancialReferenceWriteException $exception) {
            cancel_transaction();
            throw $exception;
        }
    }

    // Re-query variance lines for processing
    $var_lines = get_cycle_count_lines($count_id, true);
    $changed_bins = array();

    while ($line = db_fetch($var_lines)) {
        if ($line['adjustment_posted']) continue;

        $variance = $line['variance_qty'];
        if ($variance == 0) continue;

        $has_variances = true;

        // Get item standard cost
        $item_row = stock_master_entity::find($line['stock_id']);
        $standard_cost = $item_row ? $item_row['material_cost'] : 0;

        // Update average material cost for positive adjustments
        update_average_material_cost(null, $line['stock_id'], $standard_cost, $variance, $date_);

        // Create stock move
        add_stock_move(ST_INVADJUST, $line['stock_id'], $adj_id,
            $count['warehouse_loc_code'], $date_, $reference, $variance, $standard_cost);

        // GL entries (inventory + adjustment accounts)
        if ($standard_cost > 0) {
            $stock_gl = inventory_event_classification_apply_pair(get_stock_gl_code($line['stock_id']), $captured,
                isset($capture_index[(int)$line['line_id']]) ? $capture_index[(int)$line['line_id']] : -1);
            $inv_value = $standard_cost * $variance;
            $adj_value = $standard_cost * -($variance);

            add_gl_trans_std_cost(ST_INVADJUST, $adj_id, $date_,
                \Notrinos\Accounting\AccountingMethods::stockDifferenceAccount($variance, $stock_gl['adjustment_account']),
                $stock_gl['dimension_id'], $stock_gl['dimension2_id'],
                $memo, $adj_value);

            add_gl_trans_std_cost(ST_INVADJUST, $adj_id, $date_,
                $stock_gl['inventory_account'],
                $stock_gl['dimension_id'], $stock_gl['dimension2_id'],
                $memo, $inv_value);
        }

        // Update bin stock
        $update_bin_sql = "UPDATE " . TB_PREF . "wh_bin_stock SET
            qty_on_hand = qty_on_hand + " . db_escape($variance) . ",
            qty_available = qty_available + " . db_escape($variance)
            . " WHERE wh_loc_id = " . db_escape(intval($line['wh_loc_id']))
            . " AND stock_id = " . db_escape($line['stock_id']);

        if ($line['batch_id'])
            $update_bin_sql .= " AND batch_id = " . db_escape(intval($line['batch_id']));
        else
            $update_bin_sql .= " AND (batch_id IS NULL OR batch_id = 0)";

        if ($line['serial_id'])
            $update_bin_sql .= " AND serial_id = " . db_escape(intval($line['serial_id']));
        else
            $update_bin_sql .= " AND (serial_id IS NULL OR serial_id = 0)";

                warehouse_config_dimension_update_statement('wh_bin_stock', $update_bin_sql, 'could not update bin stock');

        // If variance is positive and no bin_stock row exists, insert one
        if ($variance > 0) {
            $exists_sql = "SELECT id FROM " . TB_PREF . "wh_bin_stock
                WHERE wh_loc_id = " . db_escape(intval($line['wh_loc_id']))
                . " AND stock_id = " . db_escape($line['stock_id']);
            if ($line['batch_id'])
                $exists_sql .= " AND batch_id = " . db_escape(intval($line['batch_id']));
            else
                $exists_sql .= " AND (batch_id IS NULL OR batch_id = 0)";
            if ($line['serial_id'])
                $exists_sql .= " AND serial_id = " . db_escape(intval($line['serial_id']));
            else
                $exists_sql .= " AND (serial_id IS NULL OR serial_id = 0)";

            $exists_result = db_query($exists_sql, 'could not check bin stock');
            if (db_num_rows($exists_result) == 0) {
                $ins_sql = "INSERT INTO " . TB_PREF . "wh_bin_stock
                    (wh_loc_id, stock_id, qty_on_hand, qty_available, batch_id, serial_id)
                    VALUES ("
                    . db_escape(intval($line['wh_loc_id'])) . ", "
                    . db_escape($line['stock_id']) . ", "
                    . db_escape($variance) . ", "
                    . db_escape($variance) . ", "
                    . ($line['batch_id'] ? db_escape(intval($line['batch_id'])) : "NULL") . ", "
                    . ($line['serial_id'] ? db_escape(intval($line['serial_id'])) : "NULL") . ")";
                                warehouse_config_dimension_guard('wh_bin_stock', null, array('custom_data' => null), function() use ($ins_sql) {
                    return db_query($ins_sql, 'could not insert bin stock') ? true : false;
                });
            }
        }

        $changed_bins[(int)$line['wh_loc_id']] = true;

        // Mark line as posted
        $sql = "UPDATE " . TB_PREF . "wh_cycle_count_lines SET adjustment_posted = 1
            WHERE line_id = " . db_escape(intval($line['line_id']));
        db_query($sql, 'could not mark line as posted');
    }

    // The weight, volume and units shown for a bin follow its counted stock.
    require_once $path_to_root . '/inventory/warehouse/includes/db/warehouse_locations_db.inc';
    foreach (array_keys($changed_bins) as $bin_id)
        recalculate_bin_capacity($bin_id);

    if ($has_variances) {
        add_comments(ST_INVADJUST, $adj_id, $date_, $memo);
        $Refs->save(ST_INVADJUST, $adj_id, $reference);
        add_audit_trail(ST_INVADJUST, $adj_id, $date_);
    }

    // Mark count as posted
    $sql = "UPDATE " . TB_PREF . "wh_cycle_counts SET
        status = 'posted',
        posted_date = NOW()
        WHERE count_id = " . db_escape(intval($count_id));
        // A refusal has already rolled the whole posting back (stock moves, GL and adjustments included).
    if (!warehouse_config_dimension_write('wh_cycle_counts', intval($count_id), array(), function() use ($sql) {
        return db_query($sql, 'could not mark count as posted') ? true : false;
    })) {
        cancel_transaction();
        return false;
    }

    // Update plan dates if plan-linked
    if ($count['plan_id'])
        update_plan_count_dates($count['plan_id']);

    commit_transaction();

    return $has_variances ? $adj_id : 0;
}

/**
 * Update a plan's last_count_date and next_count_date after a count is posted.
 *
 * @param int $plan_id
 */
function update_plan_count_dates($plan_id) {
    $plan = get_cycle_count_plan($plan_id);
    if (!$plan) return;

    $today = date('Y-m-d');
    $next = date('Y-m-d', strtotime('+' . intval($plan['frequency_days']) . ' days'));

    $sql = "UPDATE " . TB_PREF . "wh_cycle_count_plans SET
        last_count_date = '" . $today . "',
        next_count_date = '" . $next . "'
        WHERE plan_id = " . db_escape(intval($plan_id));
        // Called from count posting: a refusal throws so the posting unwinds as a whole.
    warehouse_config_dimension_write('wh_cycle_count_plans', intval($plan_id), array(), function() use ($sql) {
        return db_query($sql, 'could not update plan count dates') ? true : false;
    }) or dimension_financial_reference_failure();
}

//----------------------------------------------------------------------
// Auto-generate counts from plans
//----------------------------------------------------------------------

/**
 * Auto-generate count sessions for all plans that are due (next_count_date <= today).
 *
 * A plan stays due until a session of it is posted, so a warehouse that still has an open session of the plan gets no
 * second one. The plan is locked, so two users generating at the same time create one session.
 *
 * @param bool $blind   If true, generated counts use blind mode
 * @return int number of counts generated
 */
function auto_generate_due_counts($blind = false) {
    $due = "active = 1 AND next_count_date <= '" . date('Y-m-d') . "'";
    $result = db_query("SELECT plan_id FROM " . TB_PREF . "wh_cycle_count_plans WHERE " . $due . " ORDER BY plan_id", 'could not get due plans');
    $plans = array();
    while ($plan = db_fetch($result))
        $plans[] = intval($plan['plan_id']);

    $count = 0;
    foreach ($plans as $plan_id) {
        if (!begin_transaction())
            break;
        $plan = db_fetch(db_query("SELECT * FROM " . TB_PREF . "wh_cycle_count_plans WHERE plan_id = " . $plan_id . " AND " . $due . " FOR UPDATE", 'could not lock the due plan'));
        if (!$plan) {
            cancel_transaction();
            continue;
        }
        // A global plan covers each WMS-enabled warehouse.
        $sql = "SELECT l.loc_code FROM " . TB_PREF . "locations l WHERE "
            . ($plan['warehouse_loc_code'] ? "l.loc_code = " . db_escape($plan['warehouse_loc_code']) : "l.wh_enabled = 1")
            . " AND NOT EXISTS (SELECT 1 FROM " . TB_PREF . "wh_cycle_counts c WHERE c.plan_id = " . $plan_id
            . " AND c.warehouse_loc_code = l.loc_code AND c.status <> 'posted') ORDER BY l.loc_code";
        $wh_result = db_query($sql, 'could not get warehouses');
        $warehouses = array();
        while ($wh = db_fetch($wh_result))
            $warehouses[] = $wh['loc_code'];

        $created = 0;
        foreach ($warehouses as $wh_code) {
            $count_id = add_cycle_count(Today(), $wh_code, $plan_id, sprintf(_("Auto-generated from plan: %s"), $plan['plan_name']), $blind);
            if (!$count_id)
                break;
            generate_count_lines($count_id, $plan_id);
            $created++;
        }
        // A refused session has rolled back those of its plan.
        if ($created === count($warehouses) && commit_transaction())
            $count += $created;
        else
            cancel_transaction();
    }

    return $count;
}

//----------------------------------------------------------------------
// Summary / reporting helpers
//----------------------------------------------------------------------

/**
 * Get count status summary counts.
 *
 * @param string|null $warehouse_loc_code
 * @return array status => count
 */
function get_count_status_summary($warehouse_loc_code = null) {
    $sql = "SELECT status, COUNT(*) AS cnt FROM " . TB_PREF . "wh_cycle_counts";
    if ($warehouse_loc_code)
        $sql .= " WHERE warehouse_loc_code = " . db_escape($warehouse_loc_code);
    $sql .= " GROUP BY status";

    $result = db_query($sql, 'could not get count status summary');

    $summary = array('draft' => 0, 'in_progress' => 0, 'review' => 0, 'approved' => 0, 'posted' => 0);
    while ($row = db_fetch($result)) {
        $summary[$row['status']] = intval($row['cnt']);
    }
    return $summary;
}

/**
 * Get overall variance summary for a count.
 *
 * @param int $count_id
 * @return array with total_lines, counted_lines, variance_lines, total_variance_qty, total_variance_value
 */
function get_count_variance_summary($count_id) {
    $sql = "SELECT
        COUNT(*) AS total_lines,
        SUM(CASE WHEN cl.counted_qty IS NOT NULL THEN 1 ELSE 0 END) AS counted_lines,
        SUM(CASE WHEN cl.variance_qty <> 0 AND cl.counted_qty IS NOT NULL THEN 1 ELSE 0 END) AS variance_lines,
        SUM(ABS(COALESCE(cl.variance_qty, 0))) AS total_variance_qty,
        SUM(ABS(COALESCE(cl.variance_qty, 0)) * COALESCE(sm.material_cost, 0)) AS total_variance_value
        FROM " . TB_PREF . "wh_cycle_count_lines cl
        LEFT JOIN " . TB_PREF . "stock_master sm ON cl.stock_id = sm.stock_id
        WHERE cl.count_id = " . db_escape(intval($count_id));

    $result = db_query($sql, 'could not get variance summary');
    $row = db_fetch($result);

    return array(
        'total_lines'        => intval($row['total_lines']),
        'counted_lines'      => intval($row['counted_lines']),
        'variance_lines'     => intval($row['variance_lines']),
        'total_variance_qty' => floatval($row['total_variance_qty']),
        'total_variance_value' => floatval($row['total_variance_value']),
    );
}

/**
 * Get due plans summary (plans whose next_count_date is past or today).
 *
 * @return int count of due plans
 */
function get_due_plans_count() {
    $today = date('Y-m-d');
    $sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "wh_cycle_count_plans
        WHERE active = 1 AND next_count_date <= '" . $today . "'";
    $result = db_query($sql, 'could not get due plans count');
    $row = db_fetch($result);
    return intval($row['cnt']);
}

/**
 * Add a count line manually (for unexpected items found during counting).
 *
 * Use when counter finds an item in a bin that wasn't in the generated list.
 *
 * @param int    $count_id
 * @param int    $wh_loc_id
 * @param string $stock_id
 * @param float  $counted_qty
 * @param int|null $batch_id
 * @param int|null $serial_id
 * @param string $memo
 * @return int new line_id
 */
function add_manual_count_line($count_id, $wh_loc_id, $stock_id, $counted_qty,
    $batch_id = null, $serial_id = null, $memo = '') {

    // Usually 0, but the goods may have come into the bin after the session was started.
    $stock = db_fetch(db_query("SELECT COALESCE(SUM(qty_on_hand), 0) AS qty FROM " . TB_PREF . "wh_bin_stock WHERE wh_loc_id = " . intval($wh_loc_id)
        . " AND stock_id = " . db_escape($stock_id) . " AND COALESCE(batch_id, 0) = " . intval($batch_id) . " AND COALESCE(serial_id, 0) = " . intval($serial_id),
        'could not read the quantity in the bin'));
    $system_qty = (float)$stock['qty'];
    $variance = $counted_qty - $system_qty;

    $sql = "INSERT INTO " . TB_PREF . "wh_cycle_count_lines
        (count_id, wh_loc_id, stock_id, system_qty, counted_qty, variance_qty, batch_id, serial_id, memo)
        VALUES ("
        . db_escape(intval($count_id)) . ", "
        . db_escape(intval($wh_loc_id)) . ", "
        . db_escape($stock_id) . ", "
        . db_escape($system_qty) . ", "
        . db_escape($counted_qty) . ", "
        . db_escape($variance) . ", "
        . ($batch_id ? db_escape(intval($batch_id)) : "NULL") . ", "
        . ($serial_id ? db_escape(intval($serial_id)) : "NULL") . ", "
        . db_escape($memo) . ")";

    db_query($sql, 'could not add manual count line');
    return db_insert_id();
}

/**
 * Choice query for an active cycle count plan (combo_input source).
 *
 * @param int|null $chosen_plan_id Plan that stays in the list although it may be inactive
 * @return string SELECT of plan_id, plan_name and inactive
 */
function get_active_cycle_count_plan_choice_sql($chosen_plan_id = null)
{
    return "SELECT plan_id, plan_name, (1-active) AS inactive FROM " . TB_PREF . "wh_cycle_count_plans WHERE active = 1 OR plan_id = " . (int)$chosen_plan_id;
}
