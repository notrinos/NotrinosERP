<?php

namespace Notrinos\Hrm;

/** Read-only employee directory projection for integrations with the employee maintenance area. */
final class EmployeeApiDirectory
{
    /** Resolve canonical names with the shared effective-date and reviewed-link rules. */
    public static function projection(): string
    {
        require_once dirname(__DIR__).'/includes/db/employee_person_worker_db.inc';

        $canonical = hrm_person_worker_as_of_projection_sql('UTC_TIMESTAMP()', 'm.employee_number=e.employee_number');
        $from = str_replace(TB_PREF, '#', substr($canonical, strpos($canonical, 'FROM ')));
        $name = "SELECT NULLIF(TRIM(CONCAT_WS(' ', NULLIF(TRIM(n.first_name), ''),
                NULLIF(TRIM(n.middle_name), ''), NULLIF(TRIM(n.last_name), ''))), '')
            ".$from.' ORDER BY n.effective_from DESC, n.name_id DESC LIMIT 1';
        return "SELECT e.employee_number id, e.employee_id code, COALESCE((".$name."),
            TRIM(CONCAT_WS(' ', NULLIF(TRIM(e.first_name), ''), NULLIF(TRIM(e.middle_name), ''),
                NULLIF(TRIM(e.last_name), '')))) name, e.inactive
            FROM #employees e";
    }
}
