<?php

namespace Notrinos\Payroll;

/**
 * Payroll relationships: which employment, legal entity and assignments of a worker payroll pays.
 *
 * Payroll, overtime and the transfer of leave, benefits and awards to payroll read this relationship. It is created with
 * the assignment that a hire, transfer, promotion or rehire writes. Stored rows are never changed. A later assignment adds
 * a member, and the dates of the employment and of the assignment themselves say when each one ends.
 */
final class Relationships
{
    /** Start of a relationship when neither the employment nor the assignment has a start date. */
    private const UNKNOWN_START = '1900-01-01';

    /**
     * Make sure payroll can pay one assignment. Call it inside the transaction that creates or uses the assignment.
     *
     * More than one relationship for the same employment is left alone, because nobody can tell here which one counts.
     *
     * @param int $assignment_id Assignment
     * @return bool False when the relationship could not be written
     */
    public static function ensureAssignment($assignment_id)
    {
        if (!db_table_exists('hrm_payroll_relationships') || !db_table_exists('hrm_payroll_relationship_members')) {
            return true;
        }
        $scope = self::row('SELECT a.assignment_id,a.effective_from,h.employment_id,h.worker_id,h.legal_entity_id,h.legacy_employee_number,h.start_date FROM '
            .TB_PREF.'hrm_assignments a INNER JOIN '.TB_PREF.'hrm_employments h ON h.employment_id=a.employment_id WHERE a.assignment_id='.(int)$assignment_id.' FOR UPDATE');
        if (!$scope || (int)$scope['worker_id'] <= 0 || (int)$scope['legal_entity_id'] <= 0) {
            return false;
        }
        $found = db_query('SELECT payroll_relationship_id,effective_from FROM '.TB_PREF.'hrm_payroll_relationships WHERE worker_id='.(int)$scope['worker_id']
            .' AND employment_id='.(int)$scope['employment_id'].' AND legal_entity_id='.(int)$scope['legal_entity_id']
            .' ORDER BY payroll_relationship_id LIMIT 2 FOR UPDATE', 'could not read the payroll relationship');
        if (!$found) {
            return false;
        }
        if (db_num_rows($found) > 1) {
            return true;
        }
        $relationship = db_fetch_assoc($found);
        if (!$relationship) {
            $from = $scope['start_date'] ?: ($scope['effective_from'] ?: self::UNKNOWN_START);
            $key = 'EMPLOYMENT-'.(int)$scope['employment_id'];
            $fields = ['worker_id' => (int)$scope['worker_id'], 'employment_id' => (int)$scope['employment_id'],
                'legal_entity_id' => (int)$scope['legal_entity_id'], 'relationship_key' => $key, 'effective_from' => $from];
            $id = self::insert('hrm_payroll_relationships', $fields, 'relationship_sha256');
            if ($id <= 0 || !self::audit('created', $id, $scope, $fields)) {
                return false;
            }
            $relationship = ['payroll_relationship_id' => $id, 'effective_from' => $from];
        }
        $id = (int)$relationship['payroll_relationship_id'];
        if (self::row('SELECT relationship_member_id FROM '.TB_PREF.'hrm_payroll_relationship_members WHERE payroll_relationship_id='.$id
            .' AND assignment_id='.(int)$assignment_id.' LIMIT 1 FOR UPDATE')) {
            return true;
        }
        $fields = ['payroll_relationship_id' => $id, 'assignment_id' => (int)$assignment_id,
            'effective_from' => max($relationship['effective_from'], (string)$scope['effective_from'])];
        return self::insert('hrm_payroll_relationship_members', $fields, 'member_sha256') > 0
            && self::audit('assignment_added', $id, $scope, $fields);
    }

    /**
     * Make sure payroll can pay the current assignment of an employee, for people hired before relationships were created.
     *
     * An employee without a current assignment is left alone. The payroll run then names what is missing.
     *
     * @param string $employee_id Employee code
     * @param string|null $from First day of a payroll period, SQL date. After a promotion it can need an earlier assignment.
     * @return bool False when the relationship could not be written
     */
    public static function ensureEmployee($employee_id, $from = null)
    {
        $assignment = self::row('SELECT a.assignment_id FROM '.TB_PREF.'hrm_employee_worker_map m INNER JOIN '
            .TB_PREF.'hrm_employments h ON h.worker_id=m.worker_id AND h.legacy_employee_number=m.employee_number AND h.legacy_current=1 INNER JOIN '
            .TB_PREF."hrm_assignments a ON a.employment_id=h.employment_id AND a.legacy_current=1 AND a.primary_flag=1 AND a.assignment_type_code='legacy_primary'"
            .' WHERE m.employee_id='.db_escape($employee_id).' AND m.retired_at IS NULL LIMIT 1');
        $paid = $from === null ? false : PartMonth::assignment($employee_id, $from);
        return (!$assignment || self::ensureAssignment($assignment['assignment_id'])) && (!$paid || self::ensureAssignment($paid['assignment_id']));
    }

    /** First row of a query, or false. */
    private static function row($sql)
    {
        $result = db_query($sql, 'could not read the payroll relationship');
        return $result ? db_fetch_assoc($result) : false;
    }

    /** Insert one row with the hash of its content. Answer the new number, or 0. */
    private static function insert($table, array $fields, $hash_field)
    {
        $fields[$hash_field] = hash('sha256', $table."\n".json_encode($fields));
        require_once(__DIR__.'/../../includes/value_helpers.inc');
        $fields['created_by'] = current_user_id_or_zero();
        return db_query('INSERT INTO '.TB_PREF.$table.' ('.implode(',', array_keys($fields)).') VALUES ('.implode(',', array_map('db_escape', $fields)).')',
            'could not write the payroll relationship') ? (int)db_insert_id() : 0;
    }

    /** Record the change in the signed audit chain of the legal entity. */
    private static function audit($action, $id, array $scope, array $after)
    {
        return append_domain_audit_event([
            'company_id' => (int)user_company(), 'legal_entity_id' => (int)$scope['legal_entity_id'],
            'entity_type' => 'hrm_payroll_relationship',
            'entity_key' => ['payroll_relationship_id' => (int)$id, 'employee_number' => (int)$scope['legacy_employee_number']],
            'action' => 'hrm.payroll_relationship.'.$action, 'reason_code' => 'employee_assignment',
            'before' => null, 'after' => $after, 'restricted_diff' => [],
        ]) !== false;
    }
}
