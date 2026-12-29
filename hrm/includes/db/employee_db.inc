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

include_once(__DIR__.'/../../../admin/db/attachments_db.inc');
include_once(__DIR__.'/../../../includes/attachment_service.inc');
include_once(__DIR__.'/../hrm_security.inc');
include_once(__DIR__.'/employee_domain_audit.inc');
include_once(__DIR__.'/employee_person_worker_db.inc');
include_once(__DIR__.'/legal_entity_db.inc');
include_once(__DIR__.'/organization_unit_db.inc');
include_once(__DIR__.'/employee_employment_db.inc');
include_once(__DIR__.'/employee_contract_db.inc');
include_once(__DIR__.'/employee_assignment_db.inc');
include_once(__DIR__.'/employee_person_sensitive_db.inc');
include_once(__DIR__.'/employee_person_bank_db.inc');
include_once(__DIR__.'/employee_person_private_profile_db.inc');
include_once(__DIR__.'/employee_employment_rehire_db.inc');
include_once(__DIR__.'/employee_projection_command_db.inc');
include_once(__DIR__.'/employee_projection_control_db.inc');
include_once(__DIR__.'/hrm_tracking_reference_writer_db.inc');

/**
 * Enhanced Employee CRUD
 * Supports comprehensive employee profile with all fields from the enhanced 0_employees table.
 */

/**
 * Normalize user or SQL date to SQL date format.
 *
 * @param string $date_value
 * @return string
 */
function employee_to_sql_date($date_value) {
	$date_value = trim((string)$date_value);
	if ($date_value === '')
		return '';

	if (preg_match('/^\d{4}-\d{2}-\d{2}$/', $date_value))
		return $date_value;

	return date2sql($date_value);
}

/**
 * Resolve employee WHERE condition by code or numeric id.
 *
 * @param mixed $employee_ref
 * @return string
 */
function employee_where_condition($employee_ref) {
	if (is_numeric($employee_ref))
		return "employee_number = ".db_escape($employee_ref);

	return "employee_id = ".db_escape($employee_ref);
}

function db_has_employees() {
	return check_empty_result("SELECT COUNT(*) FROM ".TB_PREF."employees");
}

/**
 * Add a new employee using associative array.
 * @param array $data Associative array of employee fields
 * @return int|false The new employee_number or false on error
 */
function add_employee($data, $hire_command_id = 0) {
	if (!is_array($data))
		return false;
	if (!hrm_employee_projection_hire_authority($data, $hire_command_id))
		return false;

	// Required fields
	$employee_id  = isset($data['employee_id']) ? trim($data['employee_id']) : '';
	$first_name   = isset($data['first_name']) ? trim($data['first_name']) : '';
	$last_name    = isset($data['last_name']) ? trim($data['last_name']) : '';

	if ($employee_id === '' || $first_name === '' || $last_name === '')
		return false;

	$fields = array(
		'employee_id'       => db_escape($employee_id),
		'first_name'        => db_escape($first_name),
		'last_name'         => db_escape($last_name),
	);

	// Optional text/numeric fields
	$optional_text = array(
		'middle_name', 'nationality', 'address', 'city', 'state', 'country',
		'phone', 'mobile', 'email', 'personal_email',
		'national_id', 'passport', 'tax_number', 'social_security_no',
		'bank_name', 'bank_branch', 'bank_account', 'bank_routing',
		'emergency_name', 'emergency_relation', 'emergency_phone',
		'login_id', 'notes', 'reporting_to'
	);
	foreach ($optional_text as $f) {
		if (isset($data[$f]) && $data[$f] !== '')
			$fields[$f] = db_escape($data[$f]);
	}

	// Optional integer fields
	$optional_int = array(
		'gender', 'marital_status', 'dependents_no', 'payment_method',
		'employment_type', 'separation_reason',
		'department_id', 'position_id', 'grade_id', 'shift_id',
		'personal_salary', 'cost_center_id', 'dimension2_id', 'inactive'
	);
	foreach ($optional_int as $f) {
		if (isset($data[$f]))
			$fields[$f] = db_escape($data[$f]);
	}

	// Date fields (convert from user format to SQL)
	$date_fields = array(
		'birth_date', 'hire_date', 'confirmation_date', 'probation_end_date',
		'released_date', 'passport_expiry'
	);
	foreach ($date_fields as $f) {
		if (!empty($data[$f]))
			$fields[$f] = "'".employee_to_sql_date($data[$f])."'";
	}

	$cols = implode(', ', array_keys($fields));
	$vals = implode(', ', array_values($fields));

	begin_transaction();
	if (!hrm_employee_projection_policy() || hrm_person_sensitive_first_employee_key() === false) { cancel_transaction(); return false; }
	// B04: a new Hire reference is locked and admitted (correct axis, open) before the row exists.
	if (!hrm_dimension_writer_admit(array(
		array('axis' => 1, 'old' => 0, 'new' => isset($data['cost_center_id']) ? $data['cost_center_id'] : 0),
		array('axis' => 2, 'old' => 0, 'new' => isset($data['dimension2_id']) ? $data['dimension2_id'] : 0)))) {
		cancel_transaction(); return false;
	}
	// Reserve the immutable legacy numeric identity inside the uncommitted Hire.
	// It becomes visible only after owners, projection and command audit succeed.
	$sql = "INSERT INTO ".TB_PREF."employees ($cols) VALUES ($vals)";
	$inserted = db_query($sql, 'could not add employee record');
	$employee_number = $inserted ? db_insert_id() : false;
	$after = $employee_number ? hrm_employee_domain_audit_row($employee_id) : false;
	$foundation = $after ? create_hrm_person_worker_from_employee($after) : false;
	$employment = $foundation
		? synchronize_hrm_employment_from_employee_if_ready($after, true) : false;
	$contract = $employment
		? synchronize_hrm_contract_from_employee_if_ready($after, true) : false;
	$assignment = $contract
		? synchronize_hrm_assignment_from_employee_if_ready($after, true) : false;
	$sensitive = $assignment
		? synchronize_hrm_person_sensitive_from_employee($after) : false;
	$bank = $sensitive
		? synchronize_hrm_person_bank_from_employee($after) : false;
	$private_profile = $bank
		? synchronize_hrm_person_private_profile_from_employee($after) : false;
	$private_profile = $private_profile && hrm_compatibility_profile_append($after)
		&& hrm_employee_projection_materialize_person($employee_number);
	$audit = $private_profile ? append_employee_profile_domain_audit(
		'created', $employee_id, null, $after
	) : false;
	if (!$inserted || !$employee_number || !$foundation || !$sensitive || !$bank || !$private_profile || !$audit) {
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return $employee_number;
}

/**
 * Update an existing employee by employee_id (string code).
 * @param string $employee_id The employee code (e.g. 'EMP001')
 * @param array $data Associative array of fields to update
 * @return bool
 */
function update_employee($employee_id, $data, $assignment_effective_change=null, $lifecycle_command_id=0) {
	if (!is_array($data))
		return false;

	$sets = array();

	// Text fields
	$text_fields = array(
		'first_name', 'last_name', 'middle_name', 'nationality',
		'address', 'city', 'state', 'country',
		'phone', 'mobile', 'email', 'personal_email',
		'national_id', 'passport', 'tax_number', 'social_security_no',
		'bank_name', 'bank_branch', 'bank_account', 'bank_routing',
		'emergency_name', 'emergency_relation', 'emergency_phone',
		'login_id', 'notes', 'reporting_to'
	);
	foreach ($text_fields as $f) {
		if (array_key_exists($f, $data))
			$sets[] = "$f = ".db_escape($data[$f]);
	}

	// Integer fields
	$int_fields = array(
		'gender', 'marital_status', 'dependents_no', 'payment_method',
		'employment_type', 'separation_reason',
		'department_id', 'position_id', 'grade_id', 'shift_id',
		'personal_salary', 'cost_center_id', 'dimension2_id', 'inactive'
	);
	foreach ($int_fields as $f) {
		if (array_key_exists($f, $data))
			$sets[] = "$f = ".db_escape($data[$f]);
	}

	// Date fields
	$date_fields = array(
		'birth_date', 'hire_date', 'confirmation_date', 'probation_end_date',
		'released_date', 'passport_expiry'
	);
	foreach ($date_fields as $f) {
		if (array_key_exists($f, $data)) {
			if (!empty($data[$f]))
				$sets[] = "$f = '".employee_to_sql_date($data[$f])."'";
			else
				$sets[] = "$f = NULL";
		}
	}

	if (empty($sets))
		return false;

	begin_transaction();
	$policy = hrm_employee_projection_policy();
	$binding = $policy ? get_hrm_person_worker_binding($employee_id) : false;
	$binding = $binding ? hrm_employment_lock_binding_for_interval_policy((int)$binding['employee_number']) : false;
	$before = $binding ? hrm_employee_projection_one('SELECT * FROM '.TB_PREF.'employees WHERE employee_number='.(int)$binding['employee_number'].' FOR UPDATE') : false;
	if (!$before) { cancel_transaction(); return false; }
	$expected_before = hrm_employee_projection_build((int)$before['employee_number']);
	if (!$expected_before || hrm_employee_projection_difference($before, $expected_before)) {
		cancel_transaction(); return false; // Reconcile drift; never import it as new authority.
	}
	$expressions = array();
	foreach ($sets as $set) {
		$parts = explode(' = ', $set, 2);
		$expressions[] = $parts[1].' AS '.$parts[0];
	}
	$changed_values = hrm_employee_projection_one('SELECT '.implode(',', $expressions));
	$after = $changed_values ? array_merge($before, $changed_values) : false;
	if (!$after || !hrm_employee_projection_update_authority($before, $after, $lifecycle_command_id, $assignment_effective_change)) {
		cancel_transaction(); return false;
	}
	$identifier_guard_changes = $data;
	if (array_key_exists('passport_expiry', $identifier_guard_changes))
		$identifier_guard_changes['passport_expiry'] = !empty($identifier_guard_changes['passport_expiry'])
			? employee_to_sql_date($identifier_guard_changes['passport_expiry']) : '';
	if (!hrm_person_identifier_legacy_update_guard($before, $identifier_guard_changes))
		{ cancel_transaction(); return false; }
	$bank_guard = hrm_person_bank_legacy_update_guard($before, $data);
	if ($bank_guard === false)
		{ cancel_transaction(); return false; }
	$updated = true;
	$foundation = $after ? synchronize_hrm_person_worker_from_employee($after) : false;
	$employment = $foundation
		? (is_array($assignment_effective_change)
			&& isset($assignment_effective_change['change_type'])
			&& (string)$assignment_effective_change['change_type'] === 'separation'
				? synchronize_hrm_employment_from_employee_if_ready($after, false, $assignment_effective_change)
				: synchronize_hrm_employment_from_employee_if_ready($after)) : false;
	$contract = $employment
		? synchronize_hrm_contract_from_employee_if_ready($after) : false;
	$assignment = $contract
		? synchronize_hrm_assignment_from_employee_if_ready($after, false, $assignment_effective_change) : false;
	$sensitive = $assignment
		? synchronize_hrm_person_sensitive_from_employee($after) : false;
	$bank = $sensitive
		? synchronize_hrm_person_bank_from_employee($after, true,
			$bank_guard === 'preserve_governed' ? 'legacy_employee_compat_preserve' : 'runtime_employee') : false;
	$private_profile = $bank
		? synchronize_hrm_person_private_profile_from_employee($after) : false;
	$private_profile = $private_profile && hrm_compatibility_profile_append($after)
		&& hrm_employee_projection_materialize_person((int)$before['employee_number']);
	$audit = $private_profile ? append_employee_profile_domain_audit(
		'updated', $employee_id, $before, $after
	) : false;
	if (!$updated || !$foundation || !$sensitive || !$bank || !$private_profile || !$audit) {
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return true;
}

/**
 * Get employee by auto-increment primary key.
 */
function get_employee($employee_number) {
	$sql = "SELECT e.*, d.department_name, p.position_name, g.grade_name,
				CONCAT(e.first_name, ' ', e.last_name) as employee_name
			FROM ".TB_PREF."employees e
			LEFT JOIN ".TB_PREF."departments d ON e.department_id = d.department_id
			LEFT JOIN ".TB_PREF."positions p ON e.position_id = p.position_id
			LEFT JOIN ".TB_PREF."pay_grades g ON e.grade_id = g.grade_id
			WHERE e.".employee_where_condition($employee_number);
	$result = db_query($sql, 'failed getting an employee record');

	return db_fetch_assoc($result);
}

/**
 * Get employee by employee_id code (e.g. 'EMP001').
 */
function get_employee_by_code($employee_id) {
	$sql = "SELECT e.*, d.department_name, p.position_name, g.grade_name,
				CONCAT(e.first_name, ' ', e.last_name) as employee_name
			FROM ".TB_PREF."employees e
			LEFT JOIN ".TB_PREF."departments d ON e.department_id = d.department_id
			LEFT JOIN ".TB_PREF."positions p ON e.position_id = p.position_id
			LEFT JOIN ".TB_PREF."pay_grades g ON e.grade_id = g.grade_id
			WHERE e.employee_id = ".db_escape($employee_id);
	$result = db_query($sql, 'could not get employee data');

	return db_fetch_assoc($result);
}

/**
 * Build the least-data employee profile projection query.
 *
 * The explicit column list intentionally excludes restricted compensation,
 * bank, identity, and tax data so secondary output channels cannot inherit a
 * complete employee row from the legacy helper.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_employee_profile_projection_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT e.employee_id, e.first_name, e.last_name, e.email, e.mobile,
				e.hire_date, e.department_id, e.position_id, e.grade_id, e.inactive,
				d.department_name, p.position_name, g.grade_name
			FROM ".TB_PREF."employees e
			LEFT JOIN ".TB_PREF."departments d ON e.department_id = d.department_id
			LEFT JOIN ".TB_PREF."positions p ON e.position_id = p.position_id
			LEFT JOIN ".TB_PREF."pay_grades g ON e.grade_id = g.grade_id
			WHERE e.employee_id = ".db_escape($employee_id);
}

/**
 * Get the least-data employee projection used by profile/card outputs.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return array|false
 */
function get_employee_profile_projection($employee_id) {
	$sql = get_employee_profile_projection_sql($employee_id);
	if ($sql === false)
		return false;

	$result = db_query($sql, 'could not get employee profile projection');
	return db_fetch_assoc($result);
}

/**
 * Reduce an employee row to the fields rendered by the compact summary card.
 *
 * @param array $employee Employee source row.
 * @return array|false
 */
function employee_summary_projection($employee) {
	if (!is_array($employee))
		return false;

	$employee_id = isset($employee['employee_id'])
		? trim((string)$employee['employee_id']) : '';
	if ($employee_id === '')
		return false;

	return array(
		'employee_id' => $employee_id,
		'first_name' => isset($employee['first_name']) ? (string)$employee['first_name'] : '',
		'middle_name' => isset($employee['middle_name']) ? (string)$employee['middle_name'] : '',
		'last_name' => isset($employee['last_name']) ? (string)$employee['last_name'] : '',
		'department_name' => isset($employee['department_name']) ? (string)$employee['department_name'] : '',
		'position_name' => isset($employee['position_name']) ? (string)$employee['position_name'] : '',
		'grade_name' => isset($employee['grade_name']) ? (string)$employee['grade_name'] : '',
		'hire_date' => isset($employee['hire_date']) ? (string)$employee['hire_date'] : '',
		'employment_type' => isset($employee['employment_type']) ? (int)$employee['employment_type'] : -1,
		'released_date' => isset($employee['released_date']) ? (string)$employee['released_date'] : '',
		'inactive' => !empty($employee['inactive']) ? 1 : 0,
	);
}

/**
 * Build the exact least-data employee summary-card query.
 *
 * The explicit projection contains only fields rendered by the compact summary
 * card. Restricted compensation, bank, identity, tax, personal-contact, notes,
 * login, custom-data, and unrelated employee fields remain excluded.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_employee_summary_projection_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT e.employee_id, e.first_name, e.middle_name, e.last_name,
			d.department_name, p.position_name, g.grade_name, e.hire_date,
			e.employment_type, e.released_date, e.inactive
		FROM ".TB_PREF."employees e
		LEFT JOIN ".TB_PREF."departments d ON e.department_id = d.department_id
		LEFT JOIN ".TB_PREF."positions p ON e.position_id = p.position_id
		LEFT JOIN ".TB_PREF."pay_grades g ON e.grade_id = g.grade_id
		WHERE e.employee_id = ".db_escape($employee_id);
}

/**
 * Get the least-data employee projection rendered by the compact summary card.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return array|false
 */
function get_employee_summary_projection($employee_id) {
	$sql = get_employee_summary_projection_sql($employee_id);
	if ($sql === false)
		return false;

	$result = db_query($sql, 'could not get employee summary projection');
	return employee_summary_projection(db_fetch_assoc($result));
}

/**
 * Build the least-data employee directory query.
 *
 * The explicit projection is the repository boundary for the directory pager.
 * It excludes compensation, bank, identity, and tax columns before the result
 * reaches the inquiry page.
 *
 * @param bool $show_inactive Include inactive employees.
 * @param string $search Search employee code, name, or business email.
 * @return string
 */
function get_employee_directory_projection_sql($show_inactive = false, $search = '') {
	$sql = "SELECT e.employee_id,
			TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name,
			d.department_name, p.position_name, g.grade_name, e.email, e.mobile, e.inactive
		FROM ".TB_PREF."employees e
		LEFT JOIN ".TB_PREF."departments d ON d.department_id = e.department_id
		LEFT JOIN ".TB_PREF."positions p ON p.position_id = e.position_id
		LEFT JOIN ".TB_PREF."pay_grades g ON g.grade_id = e.grade_id
		WHERE 1=1";

	if (!$show_inactive)
		$sql .= " AND e.inactive = 0";

	$search = trim((string)$search);
	if ($search !== '') {
		$like = db_escape('%'.$search.'%');
		$sql .= " AND (e.employee_id LIKE ".$like."
			OR e.first_name LIKE ".$like."
			OR e.last_name LIKE ".$like."
			OR e.email LIKE ".$like.")";
	}

	return $sql." ORDER BY e.employee_id";
}

/**
 * Check employee-code existence without loading a complete employee row.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return bool
 */
function employee_exists_by_code($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	$sql = "SELECT 1 FROM ".TB_PREF."employees"
		." WHERE employee_id = ".db_escape($employee_id)." LIMIT 1";
	$result = db_query($sql, 'could not verify employee existence');

	return $result && db_num_rows($result) > 0;
}

/**
 * Reduce an employee row to the fields used to route salary components.
 *
 * This in-memory boundary prevents callers that already hold a legacy complete
 * row from forwarding bank, identity, tax, contact, or other unrelated fields
 * into salary-component selection.
 *
 * @param array $employee Employee source row.
 * @return array|false
 */
function employee_salary_context_projection($employee) {
	if (!is_array($employee))
		return false;

	$employee_id = isset($employee['employee_id'])
		? trim((string)$employee['employee_id']) : '';
	if ($employee_id === '')
		return false;

	return array(
		'employee_id' => $employee_id,
		'personal_salary' => !empty($employee['personal_salary']) ? 1 : 0,
		'position_id' => isset($employee['position_id']) ? (int)$employee['position_id'] : 0,
		'grade_id' => isset($employee['grade_id']) ? (int)$employee['grade_id'] : 0,
	);
}

/**
 * Build the least-data employee salary-routing context query.
 *
 * The explicit projection contains configuration-routing identifiers only.
 * Salary amounts remain in the effective-dated salary repositories, and no
 * restricted employee bank, identity, tax, or profile value is selected.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_employee_salary_context_projection_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT employee_id, personal_salary, position_id, grade_id"
		." FROM ".TB_PREF."employees"
		." WHERE employee_id = ".db_escape($employee_id);
}

/**
 * Get the least-data employee context required to route salary components.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return array|false
 */
function get_employee_salary_context_projection($employee_id) {
	$sql = get_employee_salary_context_projection_sql($employee_id);
	if ($sql === false)
		return false;

	$result = db_query($sql, 'could not get employee salary context');
	return employee_salary_context_projection(db_fetch_assoc($result));
}

/**
 * Reduce an employee row to the assignment fields preserved in history.
 *
 * @param array $employee Employee source row.
 * @return array|false
 */
function employee_assignment_context_projection($employee) {
	if (!is_array($employee))
		return false;

	$employee_id = isset($employee['employee_id'])
		? trim((string)$employee['employee_id']) : '';
	if ($employee_id === '')
		return false;

	return array(
		'employee_id' => $employee_id,
		'department_id' => isset($employee['department_id']) ? (int)$employee['department_id'] : 0,
		'position_id' => isset($employee['position_id']) ? (int)$employee['position_id'] : 0,
		'grade_id' => isset($employee['grade_id']) ? (int)$employee['grade_id'] : 0,
	);
}

/**
 * Build the exact employee assignment-context query used by history writes.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_employee_assignment_context_projection_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT employee_id, department_id, position_id, grade_id"
		." FROM ".TB_PREF."employees"
		." WHERE employee_id = ".db_escape($employee_id);
}

/**
 * Get the least-data assignment context required by employee history writes.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return array|false
 */
function get_employee_assignment_context_projection($employee_id) {
	$sql = get_employee_assignment_context_projection_sql($employee_id);
	if ($sql === false)
		return false;

	$result = db_query($sql, 'could not get employee assignment context');
	return employee_assignment_context_projection(db_fetch_assoc($result));
}

/**
 * Reduce an employee row to the fields required by separation processing.
 *
 * @param array $employee Employee source row.
 * @return array|false
 */
function employee_separation_context_projection($employee) {
	$context = employee_assignment_context_projection($employee);
	if ($context === false)
		return false;

	$context['hire_date'] = isset($employee['hire_date']) ? (string)$employee['hire_date'] : '';
	return $context;
}

/**
 * Build the exact employee assignment and service-date query for separation.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_employee_separation_context_projection_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT employee_id, department_id, position_id, grade_id, hire_date"
		." FROM ".TB_PREF."employees"
		." WHERE employee_id = ".db_escape($employee_id);
}

/**
 * Get the least-data assignment and service-date context for separation.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return array|false
 */
function get_employee_separation_context_projection($employee_id) {
	$sql = get_employee_separation_context_projection_sql($employee_id);
	if ($sql === false)
		return false;

	$result = db_query($sql, 'could not get employee separation context');
	return employee_separation_context_projection(db_fetch_assoc($result));
}

/**
 * Reduce an employee row to fields used by leave-policy entitlement.
 *
 * @param array $employee Employee source row.
 * @return array|false
 */
function employee_leave_policy_context_projection($employee) {
	if (!is_array($employee))
		return false;

	$employee_id = isset($employee['employee_id'])
		? trim((string)$employee['employee_id']) : '';
	if ($employee_id === '')
		return false;

	return array(
		'employee_id' => $employee_id,
		'grade_id' => isset($employee['grade_id']) ? (int)$employee['grade_id'] : 0,
		'employment_type' => isset($employee['employment_type']) ? (int)$employee['employment_type'] : -1,
		'hire_date' => isset($employee['hire_date']) ? (string)$employee['hire_date'] : '',
		'probation_end_date' => isset($employee['probation_end_date']) ? (string)$employee['probation_end_date'] : '',
	);
}

/**
 * Build the exact employee context query used by leave-policy entitlement.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_employee_leave_policy_context_projection_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT employee_id, grade_id, employment_type, hire_date, probation_end_date"
		." FROM ".TB_PREF."employees"
		." WHERE employee_id = ".db_escape($employee_id);
}

/**
 * Get the least-data employee context used by leave-policy entitlement.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return array|false
 */
function get_employee_leave_policy_context_projection($employee_id) {
	$sql = get_employee_leave_policy_context_projection_sql($employee_id);
	if ($sql === false)
		return false;

	$result = db_query($sql, 'could not get employee leave policy context');
	return employee_leave_policy_context_projection(db_fetch_assoc($result));
}

/**
 * Get employee name by code.
 */
function get_employee_name($employee_id) {
	$sql = "SELECT CONCAT(first_name, ' ', last_name) as name FROM ".TB_PREF."employees WHERE employee_id = ".db_escape($employee_id);
	$result = db_query($sql, 'could not get employee name');
	$row = db_fetch($result);
	return $row ? $row['name'] : '';
}

/**
 * Get list of employees with optional filters.
 * @param int    $department_id Filter by department (0 = all)
 * @param bool   $all           Include inactive employees
 * @param int    $position_id   Filter by position (0 = all)
 * @param int    $grade_id      Filter by grade (0 = all)
 * @param string $search        Search first_name, last_name, employee_id
 * @return resource DB result
 */
function get_employees($department_id=0, $all=false, $position_id=0, $grade_id=0, $search='') {
	$sql = "SELECT e.*, d.department_name, p.position_name, g.grade_name,
				CONCAT(e.first_name, ' ', e.last_name) as employee_name
			FROM ".TB_PREF."employees e
			LEFT JOIN ".TB_PREF."departments d ON e.department_id = d.department_id
			LEFT JOIN ".TB_PREF."positions p ON e.position_id = p.position_id
			LEFT JOIN ".TB_PREF."pay_grades g ON e.grade_id = g.grade_id
			WHERE 1=1";

	if (!$all)
		$sql .= " AND !e.inactive";

	if (!empty($department_id))
		$sql .= " AND e.department_id = ".db_escape($department_id);

	if (!empty($position_id))
		$sql .= " AND e.position_id = ".db_escape($position_id);

	if (!empty($grade_id))
		$sql .= " AND e.grade_id = ".db_escape($grade_id);

	if (!empty($search)) {
		$s = db_escape('%'.$search.'%');
		$sql .= " AND (e.employee_id LIKE ".$s." OR e.first_name LIKE ".$s." OR e.last_name LIKE ".$s." OR e.mobile LIKE ".$s." OR e.email LIKE ".$s.")";
	}

	$sql .= " ORDER BY e.first_name, e.last_name";

	return db_query($sql, 'could not get employees data');
}

/**
 * Get the employees who can be paid. Payroll itself names those without a position, who are left out.
 *
 * @param int $department_id Department, 0 for all
 * @param string|null $left_since Also who left on or after this date. They are paid for the days until they left.
 * @return resource
 */
function get_active_employees($department_id=0, $left_since=null) {
	$sql = "SELECT e.*, CONCAT(e.first_name, ' ', e.last_name) as employee_name
			FROM ".TB_PREF."employees e
			WHERE ((e.inactive = 0 AND (e.released_date IS NULL OR e.released_date = '0000-00-00' OR e.released_date = ''))"
			.($left_since === null ? '' : " OR e.released_date >= ".db_escape(employee_to_sql_date($left_since))).")";

	if (!empty($department_id))
		$sql .= " AND e.department_id = ".db_escape($department_id);

	$sql .= " ORDER BY e.first_name, e.last_name";

	return db_query($sql, 'could not get active employees');
}

/**
 * Delete employee and related records. Returns false if employee has transactions.
 */
/** Employee erasure has no approved command; preserve normalized and payroll custody. */
function delete_employee($employee_id) {
	return false;
}

/** Retained Employee records cannot be deleted through generic maintenance. */
function employee_can_delete($employee_id) {
	return false;
}

/**
 * Get number of employees in a department.
 */
function get_department_employee_count($department_id) {
	$sql = "SELECT COUNT(*) as cnt FROM ".TB_PREF."employees WHERE department_id = ".db_escape($department_id)." AND !inactive";
	$result = db_query($sql, 'could not count employees');
	$row = db_fetch($result);
	return $row['cnt'];
}

/**
 * Compare salary component rows for stable display ordering.
 *
 * @param array $left
 * @param array $right
 * @return int
 */
function compare_salary_component_rows($left, $right) {
	$left_order = isset($left['display_order']) ? (int)$left['display_order'] : 0;
	$right_order = isset($right['display_order']) ? (int)$right['display_order'] : 0;
	if ($left_order != $right_order)
		return $left_order < $right_order ? -1 : 1;

	$left_name = isset($left['element_name']) ? $left['element_name'] : '';
	$right_name = isset($right['element_name']) ? $right['element_name'] : '';
	$name_compare = strcasecmp($left_name, $right_name);
	if ($name_compare != 0)
		return $name_compare;

	$left_id = isset($left['element_id']) ? (int)$left['element_id'] : 0;
	$right_id = isset($right['element_id']) ? (int)$right['element_id'] : 0;
	if ($left_id == $right_id)
		return 0;

	return $left_id < $right_id ? -1 : 1;
}

/**
 * Collapse overlapping effective-dated rows to the latest row per element.
 *
 * Queries fetch rows ordered by element and newest effective date first, so the
 * first row for each element is the one that should drive payroll.
 *
 * @param array $rows
 * @return array
 */
function filter_latest_salary_component_rows($rows) {
	$latest_by_element = array();
	foreach ((array)$rows as $row) {
		$element_id = isset($row['element_id']) ? (int)$row['element_id'] : 0;
		if ($element_id <= 0)
			continue;

		if (!isset($latest_by_element[$element_id]))
			$latest_by_element[$element_id] = $row;
	}

	$rows = array_values($latest_by_element);
	usort($rows, 'compare_salary_component_rows');

	return $rows;
}

/**
 * Get employee salary components (from salary_structure or personal salary).
 * @param string $employee_id
 * @param string $as_of_date SQL date (Y-m-d)
 * @param array|null $position position_id and grade_id to use instead of the present ones
 * @return array Array of pay element rows with amounts
 */
function get_employee_salary_components($employee_id, $as_of_date=null, $position=null) {
	static $cache = array();

	if (!$as_of_date)
		$as_of_date = date('Y-m-d');
	else
		$as_of_date = employee_to_sql_date($as_of_date);

	$cache_key = $employee_id.'|'.$as_of_date.($position ? '|'.(int)$position['position_id'].'|'.(int)$position['grade_id'] : '');
	if (array_key_exists($cache_key, $cache))
		return $cache[$cache_key];

	$emp = get_employee_salary_context_projection($employee_id);
	if (!$emp) {
		$cache[$cache_key] = array();
		return $cache[$cache_key];
	}
	if ($position)
		$emp = $position + $emp;
	if (function_exists('hrm_log_restricted_employee_projection'))
		hrm_log_restricted_employee_projection('salary_component_routing');

	if ($emp['personal_salary']) {
		// Use personal salary table
		$sql = "SELECT es.salary_id, es.element_id, es.amount, es.formula,
					es.effective_from, es.effective_to, es.reference,
					pe.element_name, pe.element_code, pe.element_category,
					pe.is_deduction, pe.amount_type, pe.account_code,
					pe.employer_account, pe.is_taxable, pe.affects_gross, pe.display_order
				FROM ".TB_PREF."employee_salary es
				JOIN ".TB_PREF."pay_elements pe ON es.element_id = pe.element_id
				WHERE es.employee_id = ".db_escape($employee_id)."
				AND es.is_active = 1
				AND es.effective_from <= ".db_escape($as_of_date)."
				AND (es.effective_to IS NULL OR es.effective_to = '0000-00-00' OR es.effective_to >= ".db_escape($as_of_date).")
				ORDER BY es.element_id, es.effective_from DESC, es.salary_id DESC, pe.display_order, pe.element_name";
	} else {
		// Use position × grade salary structure
		$sql = "SELECT ss.structure_id, ss.element_id, ss.pay_amount as amount, ss.formula,
					ss.effective_from, ss.effective_to,
					pe.element_name, pe.element_code, pe.element_category,
					pe.is_deduction, pe.amount_type, pe.account_code,
					pe.employer_account, pe.is_taxable, pe.affects_gross, pe.display_order
				FROM ".TB_PREF."salary_structure ss
				JOIN ".TB_PREF."pay_elements pe ON ss.element_id = pe.element_id
				WHERE ss.position_id = ".db_escape($emp['position_id'])."
				AND ss.grade_id = ".db_escape($emp['grade_id'])."
				AND ss.is_active = 1
				AND ss.effective_from <= ".db_escape($as_of_date)."
				AND (ss.effective_to IS NULL OR ss.effective_to = '0000-00-00' OR ss.effective_to >= ".db_escape($as_of_date).")
				ORDER BY ss.element_id, ss.effective_from DESC, ss.structure_id DESC, pe.display_order, pe.element_name";
	}

	$result = db_query($sql);

	if (!$result) {
		if (!empty($emp['personal_salary'])) {
			$sql = "SELECT es.salary_id, es.element_id, es.amount,
						NULL as formula,
						es.effective_from, es.effective_to, es.reference,
						pe.element_name,
						'' as element_code,
						IF(pe.is_deduction = 1, 2, 1) as element_category,
						pe.is_deduction, pe.amount_type, pe.account_code,
						1 as is_taxable,
						1 as affects_gross,
						0 as display_order
					FROM ".TB_PREF."employee_salary es
					JOIN ".TB_PREF."pay_elements pe ON es.element_id = pe.element_id
					WHERE es.employee_id = ".db_escape($employee_id)."
					AND es.effective_from <= ".db_escape($as_of_date)."
					AND (es.effective_to IS NULL OR es.effective_to >= ".db_escape($as_of_date).")
					ORDER BY pe.element_name";
		} else {
			$sql = "SELECT 0 as structure_id, ss.element_id, ss.pay_amount as amount,
						NULL as formula,
						NULL as effective_from,
						NULL as effective_to,
						pe.element_name,
						'' as element_code,
						IF(pe.is_deduction = 1, 2, 1) as element_category,
						pe.is_deduction, pe.amount_type, pe.account_code,
						1 as is_taxable,
						1 as affects_gross,
						0 as display_order
					FROM ".TB_PREF."salary_structure ss
					JOIN ".TB_PREF."pay_elements pe ON ss.element_id = pe.element_id
					WHERE ss.position_id = ".db_escape($emp['position_id'])."
					AND ss.grade_id = ".db_escape($emp['grade_id'])."
					ORDER BY pe.element_name";
		}

		$result = db_query($sql, 'could not get salary components');
	}

	$components = array();
	while ($row = db_fetch_assoc($result)) {
		$components[] = $row;
	}
	$components = filter_latest_salary_component_rows($components);

	$cache[$cache_key] = $components;
	return $cache[$cache_key];
}

/**
 * Preload salary components for a batch of employees.
 *
 * Used by payroll processing to avoid repeating the same salary structure
 * queries for each employee in large payroll runs.
 *
 * @param array $employees Array of employee rows or employee ids.
 * @param string|null $as_of_date SQL or user date.
 * @return array employee_id => array of salary components
 */
function get_salary_components_for_employees($employees, $as_of_date=null) {
	$as_of_sql = $as_of_date ? employee_to_sql_date($as_of_date) : date('Y-m-d');
	$components_by_employee = array();
	$employees_by_id = array();
	$personal_ids = array();
	$structure_groups = array();

	foreach ((array)$employees as $employee) {
		if (is_array($employee)) {
			$employee_row = employee_salary_context_projection($employee);
			$employee_id = $employee_row ? $employee_row['employee_id'] : '';
		} else {
			$employee_id = trim((string)$employee);
			$employee_row = $employee_id === '' ? false : get_employee_salary_context_projection($employee_id);
		}

		if ($employee_id === '' || !is_array($employee_row))
			continue;

		$employees_by_id[$employee_id] = $employee_row;
		$components_by_employee[$employee_id] = array();

		if (!empty($employee_row['personal_salary'])) {
			$personal_ids[] = $employee_id;
			continue;
		}

		$position_id = isset($employee_row['position_id']) ? (int)$employee_row['position_id'] : 0;
		$grade_id = isset($employee_row['grade_id']) ? (int)$employee_row['grade_id'] : 0;
		if ($position_id <= 0 || $grade_id <= 0)
			continue;

		$group_key = $position_id.':'.$grade_id;
		if (!isset($structure_groups[$group_key])) {
			$structure_groups[$group_key] = array(
				'position_id' => $position_id,
				'grade_id' => $grade_id,
				'employees' => array()
			);
		}
		$structure_groups[$group_key]['employees'][] = $employee_id;
	}

	if (!empty($components_by_employee) && function_exists('hrm_log_restricted_employee_projection'))
		hrm_log_restricted_employee_projection('salary_component_routing');

	if (!empty($personal_ids)) {
		$id_list = array();
		foreach (array_unique($personal_ids) as $employee_id)
			$id_list[] = db_escape($employee_id);

		$sql = "SELECT es.employee_id, es.salary_id, es.element_id, es.amount, es.formula,
					es.effective_from, es.effective_to, es.reference,
					pe.element_name, pe.element_code, pe.element_category,
					pe.is_deduction, pe.amount_type, pe.account_code,
					pe.employer_account, pe.is_taxable, pe.affects_gross, pe.display_order
				FROM ".TB_PREF."employee_salary es
				JOIN ".TB_PREF."pay_elements pe ON es.element_id = pe.element_id
				WHERE es.employee_id IN (".implode(', ', $id_list).")
				AND es.is_active = 1
				AND es.effective_from <= ".db_escape($as_of_sql)."
				AND (es.effective_to IS NULL OR es.effective_to = '0000-00-00' OR es.effective_to >= ".db_escape($as_of_sql).")
				ORDER BY es.employee_id, es.element_id, es.effective_from DESC, es.salary_id DESC, pe.display_order, pe.element_name";
		$result = db_query($sql, 'could not preload employee salary components');

		while ($row = db_fetch_assoc($result))
			$components_by_employee[$row['employee_id']][] = $row;
	}

	if (!empty($structure_groups)) {
		$where = array();
		foreach ($structure_groups as $group)
			$where[] = "(ss.position_id = ".db_escape((int)$group['position_id'])." AND ss.grade_id = ".db_escape((int)$group['grade_id']).")";

		$sql = "SELECT ss.position_id, ss.grade_id, ss.structure_id, ss.element_id, ss.pay_amount as amount, ss.formula,
					ss.effective_from, ss.effective_to,
					pe.element_name, pe.element_code, pe.element_category,
					pe.is_deduction, pe.amount_type, pe.account_code,
					pe.employer_account, pe.is_taxable, pe.affects_gross, pe.display_order
				FROM ".TB_PREF."salary_structure ss
				JOIN ".TB_PREF."pay_elements pe ON ss.element_id = pe.element_id
				WHERE (".implode(' OR ', $where).")
				AND ss.is_active = 1
				AND ss.effective_from <= ".db_escape($as_of_sql)."
				AND (ss.effective_to IS NULL OR ss.effective_to = '0000-00-00' OR ss.effective_to >= ".db_escape($as_of_sql).")
				ORDER BY ss.position_id, ss.grade_id, ss.element_id, ss.effective_from DESC, ss.structure_id DESC, pe.display_order, pe.element_name";
		$result = db_query($sql, 'could not preload salary structure components');
		$components_by_group = array();

		while ($row = db_fetch_assoc($result)) {
			$group_key = (int)$row['position_id'].':'.(int)$row['grade_id'];
			if (!isset($components_by_group[$group_key]))
				$components_by_group[$group_key] = array();
			$components_by_group[$group_key][] = $row;
		}

		foreach ($structure_groups as $group_key => $group) {
			$group_components = isset($components_by_group[$group_key]) ? $components_by_group[$group_key] : array();
			foreach ($group['employees'] as $employee_id)
				$components_by_employee[$employee_id] = $group_components;
		}
	}

	foreach ($components_by_employee as $employee_id => $rows) {
		if (!empty($rows))
			$components_by_employee[$employee_id] = filter_latest_salary_component_rows($rows);
	}

	foreach ($components_by_employee as $employee_id => $rows) {
		if (empty($rows))
			$components_by_employee[$employee_id] = get_employee_salary_components($employee_id, $as_of_sql);
	}

	return $components_by_employee;
}

/**
 * Record a change in employee history (for audit trail).
 */
function record_employee_history($employee_id, $change_type, $effective_date, $old_data=array(), $new_data=array(), $reason='') {
	$created_by = isset($_SESSION['wa_current_user']->user) ? $_SESSION['wa_current_user']->user :
		(isset($_SESSION['wa_current_user']->loginname) ? $_SESSION['wa_current_user']->loginname : '');

	$sql = "INSERT INTO ".TB_PREF."employee_history (employee_id, change_type, effective_date,
				old_department_id, new_department_id, old_position_id, new_position_id,
				old_grade_id, new_grade_id, old_salary, new_salary, reason, created_by)
			VALUES (
				".db_escape($employee_id).",
				".db_escape($change_type).",
				'".employee_to_sql_date($effective_date)."',
				".db_escape(@$old_data['department_id']).",
				".db_escape(@$new_data['department_id']).",
				".db_escape(@$old_data['position_id']).",
				".db_escape(@$new_data['position_id']).",
				".db_escape(@$old_data['grade_id']).",
				".db_escape(@$new_data['grade_id']).",
				".db_escape(@$old_data['salary']).",
				".db_escape(@$new_data['salary']).",
				".db_escape($reason).",
				".db_escape($created_by).")";

	db_query($sql, 'could not record employee history');
}

/**
 * Every employee for the CSV export, by employee code.
 *
 * @return resource Rows with employee_id, the legacy name fields, email, mobile, department_id, position_id, grade_id,
 *                  hire_date and inactive
 */
function get_employees_for_csv_export() {
	$sql = "SELECT employee_id, first_name, last_name, middle_name, email, mobile,
        department_id, position_id, grade_id, hire_date, inactive
        FROM ".TB_PREF."employees
        ORDER BY employee_id";
	return db_query($sql, 'could not export employees');
}

/**
 * Whether an employee belongs to a department.
 *
 * @param string $employee_id Employee
 * @param int $department_id Department
 * @return bool True when the employee's department is that department
 */
function employee_in_department($employee_id, $department_id) {
	$chk = db_query("SELECT COUNT(*) FROM ".TB_PREF."employees WHERE employee_id = ".db_escape($employee_id)." AND department_id = ".db_escape($department_id),
		'check employee department');
	$chk_row = db_fetch_row($chk);
	return !empty($chk_row[0]);
}

/**
 * Get a single display name from a master table.
 *
 * The table and column names go into the SQL text as they are, so a name that is not plain returns '' before any
 * statement is sent.
 *
 * @param string $table
 * @param string $id_col
 * @param int $id_val
 * @param string $name_col
 * @return string
 */
function employee_card_lookup_name($table, $id_col, $id_val, $name_col) {
    if ((int)$id_val <= 0)
        return '';
    if (!db_schema_name_is_plain($table) || !db_schema_name_is_plain($id_col) || !db_schema_name_is_plain($name_col))
        return '';

    $sql = "SELECT ".$name_col." AS label FROM ".TB_PREF.$table." WHERE ".$id_col." = ".db_escape((int)$id_val);
    $result = db_query($sql, 'could not get display name');
    $row = db_fetch($result);

    return $row ? $row['label'] : '';
}
