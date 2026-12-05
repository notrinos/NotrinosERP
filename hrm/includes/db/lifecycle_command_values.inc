<?php
/**
 * Value checks shared by the HRM lifecycle commands (promotion, transfer, separation and transfer task documents).
 * The manager check reads the Person worker binding when it is loaded; nothing here writes.
 */

/**
 * Resolve the new manager of a lifecycle command from the employee id entered.
 *
 * @param mixed $manager_employee_id employee id text; empty means no manager
 * @param int   $subject_employee_number the employee the command is about, who cannot manage themself
 * @return int|false 0 for no manager, the manager's employee number, or false when the id is too long, unknown,
 *                   retired, the subject, or the binding reader is not loaded
 */
function hrm_lifecycle_manager_number($manager_employee_id, $subject_employee_number)
{
    $manager_employee_id = trim((string)$manager_employee_id);
    if ($manager_employee_id === '')
        return 0;
    if (strlen($manager_employee_id) > 20 || !function_exists('get_hrm_person_worker_binding'))
        return false;
    $binding = get_hrm_person_worker_binding($manager_employee_id, true);
    if (!$binding || !empty($binding['retired_at']) || (int)$binding['employee_number'] <= 0
        || (int)$binding['employee_number'] === (int)$subject_employee_number)
        return false;
    return (int)$binding['employee_number'];
}

/**
 * Check an opaque task document access key (trimmed): 64 lowercase hex characters.
 *
 * @param mixed $value
 * @return string|false
 */
function hrm_lifecycle_document_access_key($value)
{
    $value = trim((string)$value);
    return preg_match('/^[a-f0-9]{64}$/D', $value) === 1 ? $value : false;
}
