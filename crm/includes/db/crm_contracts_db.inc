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
 * CRM Contracts Database Layer
 *
 * Read-only list of the earlier CRM contracts. Customer contracts are recorded as
 * Sales Agreements of type Contract; nothing writes crm_contracts any more.
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

include_once($path_to_root . '/crm/includes/db/crm_contracts_entity.inc');

/**
 * List contracts with optional filtering (with customer name JOIN).
 *
 * @param array $filters
 * @param int   $limit
 * @param int   $offset
 * @return resource
 */
function get_crm_contracts($filters = array(), $limit = 0, $offset = 0)
{
    $sql = "SELECT c.*, d.name AS customer_name
            FROM " . TB_PREF . "crm_contracts c
            LEFT JOIN " . TB_PREF . "debtors_master d ON c.customer_id = d.debtor_no
            WHERE 1=1";

    if (!empty($filters['status'])) {
        $sql .= " AND c.status = " . db_escape($filters['status']);
    }
    if (!empty($filters['customer_id'])) {
        $sql .= " AND c.customer_id = " . db_escape($filters['customer_id']);
    }
    if (!empty($filters['search'])) {
        $search = db_escape('%' . $filters['search'] . '%');
        $sql .= " AND (c.title LIKE ".$search." OR c.contract_ref LIKE ".$search."
                  OR d.name LIKE ".$search.")";
    }
    if (!empty($filters['expiring_within_days'])) {
        $days = (int)$filters['expiring_within_days'];
        $sql .= " AND c.status = 'active'
                  AND c.end_date IS NOT NULL
                  AND c.end_date <= DATE_ADD(CURDATE(), INTERVAL ".$days." DAY)
                  AND c.end_date >= CURDATE()";
    }

    $sql .= " ORDER BY c.created_date DESC";

    if ($limit > 0) {
        $sql .= " LIMIT " . (int)$offset . ", " . (int)$limit;
    }

    return db_query($sql, "Could not get CRM contracts");
}
