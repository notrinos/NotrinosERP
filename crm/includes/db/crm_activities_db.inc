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
 * CRM Activities Database Layer
 *
 * Complex query functions for CRM activities (calls, emails,
 * meetings, to-dos) linked to leads, contacts, or customers.
 *
 * Simple CRUD operations have been migrated to crm_activities_entity.
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

include_once($path_to_root . '/crm/includes/db/crm_activities_entity.inc');

/** Read the latest state before deciding whether a transition is still available. */
function lock_crm_activity($id)
{
    $rows = db_query("SELECT * FROM ".TB_PREF."crm_activities WHERE id=".db_escape($id)." FOR UPDATE");
    return $rows ? db_fetch_assoc($rows) : false;
}

/** Finish only an open activity, including its automatic successor in the same write. */
function finish_crm_activity($id, $data)
{
    if (!begin_transaction())
        return false;
    $activity = lock_crm_activity($id);
    if (!$activity || !in_array($activity['status'], array(CRM_ACTIVITY_PLANNED, CRM_ACTIVITY_OVERDUE), true)
        || $activity['next_activity_id'] || !crm_activities_entity::modify($id, $data)) {
        cancel_transaction();
        return false;
    }
    $next = $data['status'] === CRM_ACTIVITY_DONE ? get_crm_chained_activity($activity, CRM_CHAIN_TRIGGER) : null;
    if ((!$next || create_crm_activity_with_link($next, $id)) && commit_transaction())
        return true;
    cancel_transaction();
    return false;
}

/** Create the successor and record it on the locked source or fail the caller's transaction. */
function create_crm_activity_with_link($data, $source_id)
{
    if (!lock_crm_activity_type($data['activity_type_id']) || !crm_activities_entity::create($data))
        return false;
    $id = db_insert_id();
    return $id && (!$source_id || crm_activities_entity::modify($source_id, array('next_activity_id' => $id)));
}

/** Refuse previously accepted offers instead of creating an unlinked task on replay. */
function schedule_crm_activity($data, $source_id)
{
    if ($source_id) {
        $source = lock_crm_activity($source_id);
        $offer = $source ? get_crm_suggested_follow_up($source_id, $source) : null;
        if (!$offer || $offer['entity_type'] !== $data['entity_type'] || (int)$offer['entity_id'] !== $data['entity_id'])
            return false;
    }
    return create_crm_activity_with_link($data, $source_id);
}

/**
 * Mark an activity as done.
 *
 * Uses crm_activities_entity for CRUD and handles activity chaining.
 *
 * @param int    $id
 * @param string $outcome  Optional outcome note.
 * @return bool
 */
function complete_crm_activity($id, $outcome = null)
{
    $data = array(
        'status' => CRM_ACTIVITY_DONE,
        'date_completed' => \Notrinos\Crm\CrmLookups::databaseTime(),
    );
    if ($outcome !== null) {
        $data['outcome'] = $outcome;
    }

    return finish_crm_activity($id, $data);
}

/**
 * The next step that the type of an activity names.
 *
 * @param array  $activity       Activity row
 * @param string $chaining_type  CRM_CHAIN_TRIGGER or CRM_CHAIN_SUGGEST
 * @return array|null  Data of the next activity, null when the type has no such step
 */
function get_crm_chained_activity($activity, $chaining_type)
{
    $type = $activity['activity_type_id'] ? get_crm_activity_type($activity['activity_type_id']) : false;
    if (!$type || $type['chaining_type'] !== $chaining_type || !$type['chained_activity_type_id']) {
        return null;
    }
    $schedule_from = ($type['schedule_type'] === 'deadline') ? $activity['date_scheduled'] : date('Y-m-d H:i:s');

    return array(
        'entity_type' => $activity['entity_type'],
        'entity_id' => $activity['entity_id'],
        'activity_type_id' => $type['chained_activity_type_id'],
        'summary' => $type['default_summary'] ?: _('Follow-up'),
        'date_scheduled' => date('Y-m-d H:i:s', strtotime($schedule_from . ' +' . (int)$type['schedule_days'] . ' days')),
        'assigned_to' => $activity['assigned_to'],
        'created_by' => $activity['created_by'],
        'status' => CRM_ACTIVITY_PLANNED,
    );
}

/**
 * The follow-up to offer after an activity of a type with Chaining set to Suggest.
 *
 * @param int $id  Activity that is done
 * @return array|null  Data of the next activity with its type_name, null when there is nothing to offer
 */
function get_crm_suggested_follow_up($id, $activity = null)
{
    $activity = $activity ?? crm_activities_entity::find($id);
    if (!$activity || $activity['status'] !== CRM_ACTIVITY_DONE || $activity['next_activity_id']) {
        return null;
    }
    $next = get_crm_chained_activity($activity, CRM_CHAIN_SUGGEST);
    $type = $next ? get_crm_activity_type($next['activity_type_id']) : false;

    return $type && $type['active'] ? $next + array('type_name' => $type['name']) : null;
}

/**
 * Cancel an activity.
 *
 * @param int $id
 * @return bool
 */
function cancel_crm_activity($id)
{
    return finish_crm_activity($id, array('status' => CRM_ACTIVITY_CANCELLED));
}

/**
 * Delete an activity.
 *
 * @param int $id
 * @return bool
 */
function delete_crm_activity($id)
{
    return crm_activities_entity::remove($id);
}

/**
 * Retrieve a single activity by ID (with JOINs for type info).
 *
 * @param int $id
 * @return array|false
 */
function get_crm_activity($id)
{
    $sql = "SELECT a.*, at.name AS type_name, at.category AS type_category,
                   at.icon AS type_icon
            FROM " . TB_PREF . "crm_activities a
            LEFT JOIN " . TB_PREF . "crm_activity_types at ON a.activity_type_id = at.id
            WHERE a.id = " . db_escape($id);
    $result = db_query($sql, "Could not get CRM activity");
    return db_fetch($result);
}

/**
 * Conditions of an activity list. The query names activities a and their types at.
 *
 * @param array $filters
 * @return string
 */
function crm_activity_filter_sql($filters)
{
    $sql = '';
    if (!empty($filters['entity_type'])) {
        $sql .= " AND a.entity_type = " . db_escape($filters['entity_type']);
    }
    if (!empty($filters['entity_id'])) {
        $sql .= " AND a.entity_id = " . db_escape($filters['entity_id']);
    }
    if (!empty($filters['activity_type_id'])) {
        $sql .= " AND a.activity_type_id = " . db_escape($filters['activity_type_id']);
    }
    if (!empty($filters['assigned_to'])) {
        $sql .= " AND a.assigned_to = " . db_escape($filters['assigned_to']);
    }
    if (!empty($filters['status'])) {
        $sql .= " AND a.status = " . db_escape($filters['status']);
    }
    if (isset($filters['priority'])) {
        $sql .= " AND a.priority = " . db_escape($filters['priority']);
    }
    if (!empty($filters['date_from'])) {
        $sql .= " AND a.date_scheduled >= " . db_escape($filters['date_from']);
    }
    if (!empty($filters['date_to'])) {
        $sql .= " AND a.date_scheduled <= " . db_escape($filters['date_to'] . ' 23:59:59');
    }
    if (!empty($filters['category'])) {
        $sql .= " AND at.category = " . db_escape($filters['category']);
    }

    return $sql;
}

/**
 * Count the activities of a list by status.
 *
 * @param array $filters Filters of the list. Its status is ignored.
 * @return array status => count
 */
function count_crm_activities($filters)
{
    unset($filters['status']);
    $result = db_query("SELECT a.status, COUNT(*) AS cnt FROM " . TB_PREF . "crm_activities a
            LEFT JOIN " . TB_PREF . "crm_activity_types at ON a.activity_type_id = at.id
            WHERE 1=1" . crm_activity_filter_sql($filters) . " GROUP BY a.status", "Could not count CRM activities");
    $counts = array();
    while ($row = db_fetch($result)) {
        $counts[$row['status']] = (int)$row['cnt'];
    }
    return $counts;
}

/**
 * Retrieve activities with optional filtering.
 *
 * @param array $filters
 * @param int   $limit
 * @param int   $offset
 * @return resource
 */
function get_crm_activities($filters = array(), $limit = 0, $offset = 0)
{
    $sql = "SELECT a.*, at.name AS type_name, at.category AS type_category,
                   at.icon AS type_icon, u.real_name AS assigned_name
            FROM " . TB_PREF . "crm_activities a
            LEFT JOIN " . TB_PREF . "crm_activity_types at ON a.activity_type_id = at.id
            LEFT JOIN " . TB_PREF . "users u ON a.assigned_to = u.id
            WHERE 1=1";

    $sql .= crm_activity_filter_sql($filters);

    $sql .= " ORDER BY a.date_scheduled ASC";

    if ($limit > 0) {
        $sql .= " LIMIT " . (int)$offset . ", " . (int)$limit;
    }

    return db_query($sql, "Could not get CRM activities");
}

/**
 * Get upcoming activities (for dashboard / reminders).
 *
 * @param int    $user_id  Filter to specific user.
 * @param int    $days     Look-ahead days.
 * @param int    $limit
 * @return resource
 */
function get_upcoming_crm_activities($user_id = null, $days = 7, $limit = 20)
{
    $sql = "SELECT a.*, at.name AS type_name, at.category AS type_category,
                   at.icon AS type_icon,
                   l.title AS lead_title
            FROM " . TB_PREF . "crm_activities a
            LEFT JOIN " . TB_PREF . "crm_activity_types at ON a.activity_type_id = at.id
            LEFT JOIN " . TB_PREF . "crm_leads l ON (a.entity_type = 'lead' AND a.entity_id = l.id)
            WHERE a.status IN ('planned', 'overdue')
              AND a.date_scheduled <= DATE_ADD(NOW(), INTERVAL " . (int)$days . " DAY)";

    if ($user_id) {
        $sql .= " AND a.assigned_to = " . db_escape($user_id);
    }

    $sql .= " ORDER BY a.date_scheduled ASC LIMIT " . (int)$limit;

    return db_query($sql, "Could not get upcoming activities");
}

/**
 * Get overdue activities and mark them.
 *
 * @return int  Number of activities marked overdue.
 */
function mark_overdue_crm_activities()
{
    $sql = "UPDATE " . TB_PREF . "crm_activities SET status = 'overdue'
            WHERE status = 'planned' AND date_scheduled < NOW()";
    db_query($sql, "Could not mark overdue activities");
    return db_num_affected_rows();
}

/**
 * Count activities by status for an entity.
 *
 * @param string $entity_type
 * @param int    $entity_id
 * @return array  status => count
 */
function count_crm_activities_by_status($entity_type, $entity_id)
{
    $sql = "SELECT status, COUNT(*) as cnt
            FROM " . TB_PREF . "crm_activities
            WHERE entity_type = " . db_escape($entity_type)
        . " AND entity_id = " . db_escape($entity_id)
        . " GROUP BY status";
    $result = db_query($sql, "Could not count activities");
    $counts = array();
    while ($row = db_fetch($result)) {
        $counts[$row['status']] = (int)$row['cnt'];
    }
    return $counts;
}

// ================================================================
// ACTIVITY TYPES
// ================================================================

/**
 * Get all activity types.
 *
 * @param bool $include_inactive
 * @return resource
 */
function get_crm_activity_types($include_inactive = false)
{
    $sql = "SELECT * FROM " . TB_PREF . "crm_activity_types";
    if (!$include_inactive) {
        $sql .= " WHERE active = 1";
    }
    $sql .= " ORDER BY name";
    return db_query($sql, "Could not get activity types");
}

/** Hold a type while a chain, step or activity starts using it. */
function lock_crm_activity_type($id, $active = true)
{
    if (!is_scalar($id) || !preg_match('/^[1-9][0-9]*$/D', (string)$id))
        return false;
    $rows = db_query('SELECT active FROM '.TB_PREF.'crm_activity_types WHERE id='.db_escape($id).' FOR UPDATE');
    $row = $rows ? db_fetch_assoc($rows) : false;
    return $row && (!$active || $row['active']);
}

/** Commit a reference and its type check together, including nested plan edits. */
function write_crm_activity_reference($type_id, $sql, $insert)
{
    if (!begin_transaction())
        return false;
    if (($type_id === null || lock_crm_activity_type($type_id)) && db_query($sql, 'Could not save activity settings')) {
        $result = $insert ? db_insert_id() : true;
        if ($result && commit_transaction())
            return $result;
    }
    cancel_transaction();
    return false;
}

/**
 * Get a single activity type.
 *
 * @param int $id
 * @return array|false
 */
function get_crm_activity_type($id)
{
    $sql = "SELECT * FROM " . TB_PREF . "crm_activity_types WHERE id = " . db_escape($id);
    return db_fetch(db_query($sql, "Could not get activity type"));
}

/**
 * Add an activity type.
 *
 * @param string $name
 * @param string $category
 * @param string $icon
 * @param string $chaining_type
 * @param int    $chained_activity_type_id
 * @param int    $schedule_days
 * @param string $schedule_type
 * @return int
 */
function add_crm_activity_type($name, $category, $icon = null, $chaining_type = 'none',
    $chained_activity_type_id = null, $schedule_days = 0, $schedule_type = 'completion')
{
    $sql = "INSERT INTO " . TB_PREF . "crm_activity_types
            (name, category, icon, chaining_type, chained_activity_type_id,
             schedule_days, schedule_type) VALUES ("
        . db_escape($name) . ", "
        . db_escape($category) . ", "
        . db_escape($icon) . ", "
        . db_escape($chaining_type) . ", "
        . ($chained_activity_type_id ? db_escape($chained_activity_type_id) : "NULL") . ", "
        . db_escape($schedule_days) . ", "
        . db_escape($schedule_type) . ")";
    return write_crm_activity_reference($chained_activity_type_id, $sql, true);
}

/**
 * Update an activity type.
 *
 * @param int    $id
 * @param string $name
 * @param string $category
 * @param string $icon
 * @param string $chaining_type
 * @param int    $chained_activity_type_id
 * @param int    $schedule_days
 * @param string $schedule_type
 * @param int    $active
 * @return bool
 */
function update_crm_activity_type($id, $name, $category, $icon, $chaining_type,
    $chained_activity_type_id, $schedule_days, $schedule_type, $active)
{
    $sql = "UPDATE " . TB_PREF . "crm_activity_types SET "
        . "name = " . db_escape($name) . ", "
        . "category = " . db_escape($category) . ", "
        . "icon = " . db_escape($icon) . ", "
        . "chaining_type = " . db_escape($chaining_type) . ", "
        . "chained_activity_type_id = " . ($chained_activity_type_id ? db_escape($chained_activity_type_id) : "NULL") . ", "
        . "schedule_days = " . db_escape($schedule_days) . ", "
        . "schedule_type = " . db_escape($schedule_type) . ", "
        . "active = " . db_escape($active)
        . " WHERE id = " . db_escape($id);
    return write_crm_activity_reference($chained_activity_type_id, $sql, false);
}

/**
 * Delete an activity type.
 *
 * @param int $id
 * @return bool
 */
function delete_crm_activity_type($id)
{
    if (!begin_transaction())
        return false;
    $unused = lock_crm_activity_type($id, false);
    foreach (array('crm_activity_types' => 'chained_activity_type_id', 'crm_activity_plan_lines' => 'activity_type_id',
        'crm_activities' => 'activity_type_id') as $table => $field) {
        $rows = db_query('SELECT 1 FROM '.TB_PREF.$table.' WHERE '.$field.'='.db_escape($id).' LIMIT 1 FOR UPDATE');
        if (!$rows || db_num_rows($rows)) {
            $unused = false;
            break;
        }
    }
    if ($unused && db_query('DELETE FROM '.TB_PREF.'crm_activity_types WHERE id='.db_escape($id)) && commit_transaction())
        return true;
    cancel_transaction();
    return false;
}

// ================================================================
// ACTIVITY PLANS
// ================================================================

/**
 * Get all activity plans.
 *
 * @param bool $include_inactive
 * @return resource
 */
function get_crm_activity_plans($include_inactive = false)
{
    $sql = "SELECT * FROM " . TB_PREF . "crm_activity_plans";
    if (!$include_inactive) {
        $sql .= " WHERE active = 1";
    }
    $sql .= " ORDER BY plan_name";
    return db_query($sql, "Could not get activity plans");
}

/**
 * Get the active plans that have at least one step.
 *
 * @return resource  Rows with id, plan_name and steps
 */
function get_crm_startable_activity_plans()
{
    return db_query("SELECT p.id, p.plan_name, COUNT(*) AS steps
            FROM " . TB_PREF . "crm_activity_plans p
            INNER JOIN " . TB_PREF . "crm_activity_plan_lines l ON l.plan_id = p.id
            WHERE p.active = 1 GROUP BY p.id, p.plan_name ORDER BY p.plan_name", "Could not get activity plans");
}

/**
 * Get a single plan with its lines.
 *
 * @param int $id
 * @return array|false
 */
function get_crm_activity_plan($id)
{
    $sql = "SELECT * FROM " . TB_PREF . "crm_activity_plans WHERE id = " . db_escape($id);
    $plan = db_fetch(db_query($sql, "Could not get activity plan"));
    if ($plan) {
        $sql = "SELECT pl.*, at.name AS type_name
                FROM " . TB_PREF . "crm_activity_plan_lines pl
                LEFT JOIN " . TB_PREF . "crm_activity_types at ON pl.activity_type_id = at.id
                WHERE pl.plan_id = " . db_escape($id) . " ORDER BY pl.sequence";
        $result = db_query($sql, "Could not get plan lines");
        $plan['lines'] = array();
        while ($row = db_fetch($result)) {
            $plan['lines'][] = $row;
        }
    }
    return $plan;
}

/**
 * Add an activity plan.
 *
 * @param string $plan_name
 * @param string $description
 * @param array  $lines  Array of line arrays.
 * @return int
 */
function add_crm_activity_plan($plan_name, $description, $lines = array())
{
    begin_transaction();

    $sql = "INSERT INTO " . TB_PREF . "crm_activity_plans (plan_name, description)
            VALUES (" . db_escape($plan_name) . ", " . db_escape($description) . ")";
    db_query($sql, "Could not add activity plan");
    $plan_id = db_insert_id();

    foreach ($lines as $seq => $line) {
        if (!add_crm_activity_plan_line($plan_id, $line, $seq)) {
            cancel_transaction();
            return false;
        }
    }

    commit_transaction();
    return $plan_id;
}

/**
 * Add a single plan line.
 *
 * @param int   $plan_id
 * @param array $line
 * @param int   $sequence
 * @return int
 */
function add_crm_activity_plan_line($plan_id, $line, $sequence = 0)
{
    $sql = "INSERT INTO " . TB_PREF . "crm_activity_plan_lines
            (plan_id, activity_type_id, summary, assignment, assigned_to,
             interval_value, interval_unit, trigger_timing, sequence) VALUES ("
        . db_escape($plan_id) . ", "
        . db_escape($line['activity_type_id']) . ", "
        . db_escape(@$line['summary']) . ", "
        . db_escape(@$line['assignment'] ?: 'ask_at_launch') . ", "
        . (@$line['assigned_to'] ? db_escape($line['assigned_to']) : "NULL") . ", "
        . db_escape(@$line['interval_value'] ?: 0) . ", "
        . db_escape(@$line['interval_unit'] ?: 'days') . ", "
        . db_escape(@$line['trigger_timing'] ?: 'after') . ", "
        . db_escape($sequence) . ")";
    return write_crm_activity_reference($line['activity_type_id'] ?? 0, $sql, true);
}

/**
 * Add a step at the end of a plan.
 *
 * @param int   $plan_id
 * @param array $line  See add_crm_activity_plan_line()
 * @return int  Step ID
 */
function append_crm_activity_plan_line($plan_id, $line)
{
    $last = db_fetch(db_query("SELECT MAX(sequence) FROM " . TB_PREF . "crm_activity_plan_lines
            WHERE plan_id = " . db_escape($plan_id), "Could not get plan lines"));
    return add_crm_activity_plan_line($plan_id, $line, $last[0] === null ? 0 : $last[0] + 1);
}

/**
 * Remove one step of a plan. Activities that the plan already created stay.
 *
 * @param int $plan_id
 * @param int $line_id
 * @return void
 */
function delete_crm_activity_plan_line($plan_id, $line_id)
{
    db_query("DELETE FROM " . TB_PREF . "crm_activity_plan_lines WHERE id = " . db_escape($line_id)
        . " AND plan_id = " . db_escape($plan_id), "Could not delete plan line");
}

/**
 * Tell whether the lead or customer of an activity exists.
 *
 * @param string $entity_type
 * @param int    $entity_id
 * @return bool
 */
function crm_activity_entity_exists($entity_type, $entity_id, $lock = false)
{
    if (!is_scalar($entity_id) || !preg_match('/^[0-9]+$/D', (string)$entity_id) || (int)$entity_id <= 0)
        return false;
    if ($entity_type === CRM_ENTITY_LEAD) {
        $sql = "SELECT 1 FROM " . TB_PREF . "crm_leads WHERE id = " . (int)$entity_id;
    } elseif ($entity_type === CRM_ENTITY_CUSTOMER) {
        $sql = "SELECT 1 FROM " . TB_PREF . "debtors_master WHERE debtor_no = " . (int)$entity_id;
    } else {
        return false;
    }
    $rows = db_query($sql . ($lock ? ' FOR UPDATE' : ''), "Could not check the linked record");
    return $rows && db_num_rows($rows) === 1;
}

/** An unlinked appointment or task has neither a type nor a record number. */
function crm_optional_link_valid($type, $id)
{
    return $type === '' ? in_array($id, array('', '0', 0, null), true)
        : crm_activity_entity_exists($type, $id, true);
}

/**
 * Update an activity plan.
 *
 * @param int    $id
 * @param string $plan_name
 * @param string $description
 * @param int    $active
 * @param array  $lines  Replace all lines.
 * @return bool
 */
function update_crm_activity_plan($id, $plan_name, $description, $active, $lines = null)
{
    begin_transaction();

    $sql = "UPDATE " . TB_PREF . "crm_activity_plans SET "
        . "plan_name = " . db_escape($plan_name) . ", "
        . "description = " . db_escape($description) . ", "
        . "active = " . db_escape($active)
        . " WHERE id = " . db_escape($id);
    $ret = db_query($sql, "Could not update activity plan");

    if ($ret && $lines !== null) {
        $sql = "DELETE FROM " . TB_PREF . "crm_activity_plan_lines
                WHERE plan_id = " . db_escape($id);
        db_query($sql, "Could not delete old plan lines");

        foreach ($lines as $seq => $line) {
            if (!add_crm_activity_plan_line($id, $line, $seq)) {
                cancel_transaction();
                return false;
            }
        }
    }

    commit_transaction();
    return $ret;
}

/**
 * Delete an activity plan and its lines.
 *
 * @param int $id
 * @return bool
 */
function delete_crm_activity_plan($id)
{
    begin_transaction();
    $sql = "DELETE FROM " . TB_PREF . "crm_activity_plan_lines
            WHERE plan_id = " . db_escape($id);
    db_query($sql, "Could not delete plan lines");

    $sql = "DELETE FROM " . TB_PREF . "crm_activity_plans WHERE id = " . db_escape($id);
    $ret = db_query($sql, "Could not delete activity plan");
    commit_transaction();
    return $ret;
}

/**
 * Launch an activity plan for an entity, creating scheduled activities.
 *
 * @param int    $plan_id
 * @param string $entity_type
 * @param int    $entity_id
 * @param int    $default_assigned_to  User to assign when line says ask_at_launch.
 * @param int    $created_by  User who starts the plan.
 * @return array  Created activity IDs.
 */
function launch_crm_activity_plan($plan_id, $entity_type, $entity_id, $default_assigned_to = null, $created_by = null)
{
    $plan = get_crm_activity_plan($plan_id);
    if (!$plan || !$plan['active'] || empty($plan['lines'])) {
        return array();
    }

    $created_ids = array();
    $base_date = date('Y-m-d H:i:s');

    if (!begin_transaction() || !crm_activity_entity_exists($entity_type, $entity_id, true)) {
        cancel_transaction();
        return array();
    }

    foreach ($plan['lines'] as $line) {
        $interval = (int)$line['interval_value'];
        $unit = $line['interval_unit'];
        $timing = $line['trigger_timing'];

        if ($timing === 'before') {
            $schedule_date = date('Y-m-d H:i:s', strtotime("$base_date -$interval $unit"));
        } else {
            $schedule_date = date('Y-m-d H:i:s', strtotime("$base_date +$interval $unit"));
        }

        $assigned = ($line['assignment'] === 'default_user' && $line['assigned_to'])
            ? $line['assigned_to']
            : $default_assigned_to;

        $created = lock_crm_activity_type($line['activity_type_id']) && crm_activities_entity::create(array(
            'entity_type' => $entity_type,
            'entity_id' => $entity_id,
            'activity_type_id' => $line['activity_type_id'],
            'summary' => $line['summary'] ?: $line['type_name'],
            'date_scheduled' => $schedule_date,
            'assigned_to' => $assigned,
            'created_by' => $created_by,
            'status' => CRM_ACTIVITY_PLANNED,
        ));

        // All steps or none.
        if (!$created) {
            cancel_transaction();
            return array();
        }
        $created_ids[] = db_insert_id();
    }

    commit_transaction();
    return $created_ids;
}
