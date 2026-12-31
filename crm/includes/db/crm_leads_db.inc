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
 * CRM Leads / Opportunities — Legacy Compatibility & Non-CRUD Helpers
 *
 * All CRUD operations have been migrated to entity classes:
 *   crm_leads_entity          — CRUD, JOIN queries, cascade delete, tags
 *   crm_lead_sources_entity   — lead sources CRUD
 *   crm_sales_stages_entity   — sales stages CRUD
 *   crm_lost_reasons_entity   — lost reasons CRUD
 *   admin/db/tags_db.inc      — shared tag CRUD (TAG_CRM type)
 *
 * This file is kept for backward-compat aliases (update_crm_entity_tags,
 * get_crm_entity_tags), scoring config management, the bulk lead changes
 * and the records a lead conversion adds.
 *
 * @package NotrinosERP
 * @subpackage CRM
 */

// ================================================================
// ENTITY TAG ALIASES (backward-compat wrappers)
// ================================================================

/**
 * Replace all tags for a CRM entity.
 *
 * @deprecated Use crm_leads_entity::update_tags() for lead tags,
 *             or update_tag_associations(TAG_CRM, ...) for other entities.
 *
 * @param string $entity_type  e.g. 'lead', 'campaign'
 * @param int    $entity_id
 * @param array  $tag_ids
 * @return bool
 */
function update_crm_entity_tags($entity_type, $entity_id, $tag_ids)
{
    global $path_to_root;
    include_once($path_to_root . '/admin/db/tags_db.inc');

    $record_id = $entity_type . ':' . (int)$entity_id;
    update_tag_associations(TAG_CRM, $record_id, $tag_ids);
    return true;
}

/**
 * Get tags for a CRM entity.
 *
 * @param string $entity_type
 * @param int    $entity_id
 * @return array  Array of tag rows (each has id, name, color, etc.)
 */
function get_crm_entity_tags($entity_type, $entity_id)
{
    global $path_to_root;
    include_once($path_to_root . '/admin/db/tags_db.inc');

    $record_id = $entity_type . ':' . (int)$entity_id;
    $result = get_tags_associated_with_record(TAG_CRM, $record_id);
    $tags = array();
    while ($row = db_fetch($result)) {
        $tags[] = $row;
    }
    return $tags;
}

// ================================================================
// SCORING CONFIG (no entity — admin-only management table)
// ================================================================

/**
 * Get all scoring configuration entries.
 *
 * @return resource
 */
function get_crm_scoring_configs()
{
    $sql = "SELECT * FROM " . TB_PREF . "crm_scoring_config ORDER BY variable_name";
    return db_query($sql, "Could not get scoring configs");
}

/**
 * Update a scoring weight.
 *
 * @param int   $id
 * @param float $weight
 * @param int   $active
 * @return bool
 */
function update_crm_scoring_config($id, $weight, $active)
{
    $sql = "UPDATE " . TB_PREF . "crm_scoring_config SET "
        . "weight = " . db_escape($weight) . ", "
        . "active = " . db_escape($active)
        . " WHERE id = " . db_escape($id);
    return db_query($sql, "Could not update scoring config");
}

// ================================================================
// BULK LEAD CHANGES
// ================================================================

/** Lock every selected lead and the current target before applying any bulk operation. */
function crm_lock_bulk_selection($ids, $action, $user, $tag, $status)
{
    if (!$ids || in_array(false, $ids, true))
        return false;
    $rows = db_query('SELECT id FROM '.TB_PREF.'crm_leads WHERE inactive=0 AND id IN ('
        .implode(',', array_map('intval', $ids)).') ORDER BY id FOR UPDATE');
    if (!$rows || db_num_rows($rows) !== count($ids))
        return false;
    if ($action === 'status')
        return is_string($status) && isset(crm_lead_statuses()[$status]);
    if ($action === 'delete')
        return true;
    $target = $action === 'assign' ? $user : $tag;
    if (!is_scalar($target) || !preg_match('/^[1-9][0-9]*$/D', (string)$target))
        return false;
    $source = $action === 'assign' ? 'users WHERE' : 'tags WHERE type='.(int)TAG_CRM.' AND';
    $row = db_query('SELECT id FROM '.TB_PREF.$source.' inactive=0 AND id='.db_escape($target).' FOR UPDATE');
    return $row && db_num_rows($row) == 1;
}

/**
 * Assign a lead to a user.
 *
 * @param int $lead_id Lead id
 * @param int $user_id User id, 0 for unassigned
 * @return bool
 */
function assign_crm_lead($lead_id, $user_id)
{
    $sql = "UPDATE " . TB_PREF . "crm_leads SET assigned_to = " . db_escape($user_id) . " WHERE id = " . db_escape($lead_id);
    return db_query($sql) !== false;
}

/**
 * Set the status of a lead.
 *
 * @param int    $lead_id Lead id
 * @param string $status  New lead status
 * @return bool
 */
function set_crm_lead_status($lead_id, $status)
{
    $sql = "UPDATE " . TB_PREF . "crm_leads SET lead_status = " . db_escape($status) . " WHERE id = " . db_escape($lead_id);
    return db_query($sql) !== false;
}

/**
 * Give a CRM record a tag unless it already has it.
 *
 * @param string $record_id Entity-prefixed record identity, such as "lead:12"
 * @param int    $tag_id    Tag id
 * @return bool
 */
function add_crm_record_tag($record_id, $tag_id)
{
    $check = "SELECT tag_id FROM " . TB_PREF . "tag_associations WHERE record_id = " . db_escape($record_id) . " AND tag_id = " . db_escape($tag_id);
    $exists = db_query($check);
    if (!$exists)
        return false;
    if (!db_fetch($exists)) {
        $sql = "INSERT INTO " . TB_PREF . "tag_associations (record_id, tag_id) VALUES (" . db_escape($record_id) . ", " . db_escape($tag_id) . ")";
        return db_query($sql) !== false;
    }
    return true;
}

/**
 * Remove a CRM tag from every record that has it, before the tag itself is deleted.
 *
 * @param int $tag_id Tag id
 * @return void
 */
function delete_crm_tag_associations($tag_id)
{
    $sql_del = "DELETE FROM " . TB_PREF . "tag_associations WHERE tag_id = " . db_escape($tag_id);
    db_query($sql_del, "Could not delete tag associations");
}

// ================================================================
// LEAD CONVERSION RECORDS
// ================================================================

/**
 * Add the branch of a customer created from a lead, with the company's default accounts.
 *
 * @param int    $customer_id Customer id
 * @param string $branch_name Branch name (the customer name)
 * @param string $branch_ref  Branch reference (the lead reference)
 * @param string $address     Branch and postal address
 * @param int    $salesman    Sales Person code
 * @return void
 */
function add_crm_converted_customer_branch($customer_id, $branch_name, $branch_ref, $address, $salesman)
{
    $branch_sql = "INSERT INTO " . TB_PREF . "cust_branch (
        debtor_no, br_name, branch_ref, br_address, br_post_address,
        salesman, area, tax_group_id,
        sales_account, receivables_account, payment_discount_account,
        sales_discount_account, default_location, default_ship_via,
        group_no, notes
    ) VALUES ("
        . db_escape($customer_id) . ", "
        . db_escape($branch_name) . ", "
        . db_escape($branch_ref) . ", "
        . db_escape($address) . ", "
        . db_escape($address) . ", "
        . db_escape($salesman) . ", 1, 1, "
        . db_escape(get_company_pref('default_sales_act')) . ", "
        . db_escape(get_company_pref('debtors_act')) . ", "
        . db_escape(get_company_pref('pyt_discount_act')) . ", "
        . db_escape(get_company_pref('default_sales_discount_act')) . ", "
        . db_escape('DEF') . ", "
        . "1, 0, '')";
    db_query($branch_sql, 'could not add customer branch');
}

/**
 * Add the CRM contact person of a converted lead and link it to the new customer.
 *
 * @param array $lead        Lead row (crm_leads_entity::find_joined())
 * @param int   $customer_id Customer id
 * @return int The new contact person id
 */
function add_crm_converted_contact($lead, $customer_id)
{
    $contact_sql = "INSERT INTO " . TB_PREF . "crm_persons (
            ref, name, name2, address, phone, phone2, email, notes
        ) VALUES ("
        . db_escape($lead['lead_ref']) . ", "
        . db_escape($lead['title']) . ", "
        . db_escape($lead['company_name']) . ", "
        . db_escape($lead['address'] . ', ' . $lead['city'] . ' ' . $lead['state'] . ' ' . $lead['postal_code'] . ', ' . $lead['country']) . ", "
        . db_escape($lead['phone']) . ", "
        . db_escape($lead['mobile']) . ", "
        . db_escape($lead['email']) . ", "
        . db_escape('')
        . ")";
    db_query($contact_sql, 'could not add CRM contact');
    $person_id = db_insert_id();

    $link_sql = "INSERT INTO " . TB_PREF . "crm_contacts (
            person_id, type, action, entity_id
        ) VALUES ("
        . db_escape($person_id) . ", 'customer', 'general', " . db_escape($customer_id)
        . ")";
    db_query($link_sql, 'could not link CRM contact');
    return $person_id;
}
