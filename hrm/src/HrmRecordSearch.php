<?php

namespace Notrinos\Hrm;

/** Employee results for the top-bar record search. */
final class HrmRecordSearch
{
    /**
     * Search authorized employee names through the maintenance selector's projection.
     *
     * @param string $term  Literal text the user typed.
     * @param int    $limit Most results to return.
     * @return array<int,array{l:string,a:string,m:string,u:string,exact:int}>
     */
    public static function employees(string $term, int $limit): array
    {
        global $path_to_root;

        if ($term === '*') {
            return [];
        }
        include_once $path_to_root.'/hrm/includes/db/employee_selector_search_db.inc';
        include_once $path_to_root.'/hrm/includes/db/employee_projection_control_db.inc';
        $settings = ['canonical' => true, 'as_of' => hrm_person_worker_utc_now()];
        try {
            hrm_employee_projection_require_readable();
            $found = hrm_employee_selector_search($settings, $term);
        } catch (\RuntimeException $error) {
            return [];
        }
        if (!$found) {
            return [];
        }

        $matches = [];
        foreach (array_slice($found['rows'], 0, $limit) as $row) {
            $matches[] = ['l' => hrm_employee_selector_result_label($row, $settings, $found['batch']),
                'a' => _('Employee'), 'm' => $row['employee_id'],
                'u' => 'hrm/manage/employees.php?employee_id='.rawurlencode($row['employee_id']),
                'exact' => (int) ($row['employee_id'] === $term)];
        }
        return $matches;
    }
}
