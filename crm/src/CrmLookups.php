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
namespace Notrinos\Crm;

/**
 * CRM lookups: the choice lists and single-value reads the CRM pages show.
 *
 * The pages call these methods instead of running their own SQL.
 */
final class CrmLookups
{
    /**
     * Users a lead, opportunity, activity or appointment can be assigned to, by name.
     *
     * @return resource Rows with id and real_name
     */
    public static function assignableUsers()
    {
        $users_sql = "SELECT id, real_name FROM " . TB_PREF . "users ORDER BY real_name";
        return db_query($users_sql);
    }

    /**
     * The display name of one user.
     *
     * @param int $user_id User id
     * @return array|false Row with real_name, or false when there is no such user
     */
    public static function userRealName($user_id)
    {
        $sql = "SELECT real_name FROM " . TB_PREF . "users WHERE id = " . db_escape($user_id);
        return db_fetch(db_query($sql, ""));
    }

    /**
     * Active sales stages in pipeline order.
     *
     * @return resource Full crm_sales_stages rows
     */
    public static function activeSalesStages()
    {
        return db_query("SELECT * FROM " . TB_PREF . "crm_sales_stages WHERE active = 1 ORDER BY sequence");
    }

    /**
     * The sales stage with a given name.
     *
     * @param string $stage_name Stage name, such as Won or Lost
     * @return resource At most one row with id
     */
    public static function salesStageNamed($stage_name)
    {
        return db_query("SELECT id FROM " . TB_PREF . "crm_sales_stages WHERE name=" . db_escape($stage_name) . " LIMIT 1");
    }

    /**
     * How many leads are in a sales stage.
     *
     * @param int $stage_id Sales stage id
     * @return int Lead count
     */
    public static function countLeadsInStage($stage_id)
    {
        $sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "crm_leads WHERE stage_id = " . db_escape($stage_id);
        $res = db_query($sql, "");
        $row = db_fetch($res);
        return (int)$row['cnt'];
    }

    /**
     * How many leads a sales team has.
     *
     * @param int $team_id Sales team id
     * @return int Lead count
     */
    public static function countLeadsInTeam($team_id)
    {
        $sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "crm_leads WHERE sales_team_id = " . db_escape($team_id);
        $res = db_query($sql, "");
        $row = db_fetch($res);
        return (int)$row['cnt'];
    }

    /**
     * Customers a lead or opportunity can be linked to, by name.
     *
     * @param bool $active_only True to leave out inactive customers
     * @return resource Rows with debtor_no and name
     */
    public static function customerChoices($active_only = false)
    {
        if ($active_only)
            $sql = "SELECT debtor_no, name FROM " . TB_PREF . "debtors_master WHERE inactive=0 ORDER BY name";
        else
            $sql = "SELECT debtor_no, name FROM " . TB_PREF . "debtors_master ORDER BY name";
        return db_query($sql);
    }

    /**
     * Open Sales agreements of a customer that an opportunity can be linked to.
     *
     * @param int $debtor_no Customer id
     * @return resource Rows with id and reference
     */
    public static function customerOpenAgreements($debtor_no)
    {
        return db_query("SELECT id, reference FROM " . TB_PREF . "sales_agreements WHERE debtor_no=" . db_escape($debtor_no)
            . " AND inactive=0 AND status IN ('draft','confirmed','active') ORDER BY reference");
    }

    /**
     * Sales types (price lists) a converted customer can get.
     *
     * @return resource Rows with id and sales_type
     */
    public static function salesTypeChoices()
    {
        $st_sql = "SELECT id, sales_type FROM " . TB_PREF . "sales_types ORDER BY sales_type";
        return db_query($st_sql);
    }

    /**
     * Payment terms a converted customer can get.
     *
     * @return resource Rows with terms_indicator and terms
     */
    public static function paymentTermChoices()
    {
        $pt_sql = "SELECT terms_indicator, terms FROM " . TB_PREF . "payment_terms ORDER BY terms";
        return db_query($pt_sql);
    }

    /**
     * Whether a Sales Person may be given to the customer that a conversion creates.
     *
     * @param int $salesman Sales Person code from the form
     * @return bool True for an existing, active Sales Person
     */
    public static function convertLeadSalesmanValid($salesman)
    {
        if ((int)$salesman <= 0)
            return false;
        $result = db_query("SELECT COUNT(*) FROM " . TB_PREF . "salesman WHERE salesman_code=" . (int)$salesman
            . " AND inactive=0", 'could not check the sales person');
        $row = $result ? db_fetch_row($result) : false;
        return $row && (int)$row[0] === 1;
    }

    /**
     * Leads that are not opportunities and not yet enrolled in a campaign, labelled "ref - title".
     *
     * @param int $campaign_id Campaign id
     * @return resource Rows with id and label
     */
    public static function leadsNotInCampaign($campaign_id)
    {
        $leads_sql = "SELECT l.id, CONCAT(l.lead_ref, ' - ', l.title) as label
            FROM " . TB_PREF . "crm_leads l
            WHERE l.is_opportunity = 0
                AND l.inactive = 0
                AND NOT EXISTS (
                    SELECT 1
                    FROM " . TB_PREF . "crm_campaign_leads cl
                    WHERE cl.campaign_id = " . db_escape($campaign_id) . "
                        AND cl.lead_id = l.id
                )
            ORDER BY l.title";
        return db_query($leads_sql);
    }

    /**
     * Campaigns with their lead count and lead source name, newest first.
     *
     * @param string $status Campaign status to keep, or empty for all
     * @return resource Campaign rows with source_name and lead_count
     */
    public static function campaignsWithLeadCounts($status = '')
    {
        $sql = "SELECT c.*, src.name AS source_name,
                   (SELECT COUNT(*) FROM " . TB_PREF . "crm_campaign_leads cl
                    WHERE cl.campaign_id = c.id) AS lead_count
            FROM " . TB_PREF . "crm_campaigns c
            LEFT JOIN " . TB_PREF . "crm_lead_sources src ON c.lead_source_id = src.id
            WHERE 1=1";
        if (!empty($status))
            $sql .= " AND c.status = " . db_escape($status);
        $sql .= " ORDER BY c.created_date DESC";
        return db_query($sql);
    }

    /**
     * Campaigns with their enrolled and converted lead counts, newest first.
     *
     * @param string $status Campaign status to keep, or '' / '-1' for all
     * @param string $campaign_type Campaign type to keep, or empty for all
     * @param string $search Text the campaign name must contain, or empty
     * @return resource Campaign rows with lead_count and converted_count
     */
    public static function campaignResults($status, $campaign_type, $search)
    {
        $where = " WHERE 1=1";
        if ($status !== '' && $status !== '-1') $where .= " AND c.status = " . db_escape($status);
        if ($campaign_type)        $where .= " AND c.campaign_type = " . db_escape($campaign_type);
        if ($search)      $where .= " AND c.name LIKE " . db_escape('%' . $search . '%');

        $sql = "SELECT c.*,
            (SELECT COUNT(*) FROM " . TB_PREF . "crm_campaign_leads cl WHERE cl.campaign_id = c.id) as lead_count,
            (SELECT COUNT(*) FROM " . TB_PREF . "crm_campaign_leads cl3
                JOIN " . TB_PREF . "crm_leads l3 ON cl3.lead_id = l3.id
                WHERE cl3.campaign_id = c.id AND l3.lead_status = 'converted') as converted_count
        FROM " . TB_PREF . "crm_campaigns c" . $where . " ORDER BY c.created_date DESC";
        return db_query($sql);
    }

    /**
     * How many activities there are in each status.
     *
     * @return array Activity count by status
     */
    public static function countActivitiesPerStatus()
    {
        $count_sql = "SELECT status, COUNT(*) as cnt FROM " . TB_PREF . "crm_activities GROUP BY status";
        $count_res = db_query($count_sql, "Could not count activities");
        $counts = array();
        while ($crow = db_fetch($count_res)) {
            $counts[$crow['status']] = (int)$crow['cnt'];
        }
        return $counts;
    }
}
