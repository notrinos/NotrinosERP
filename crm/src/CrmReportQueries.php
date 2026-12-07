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
 * CRM report queries: expected revenue, forecast, lead sources, pipeline, team performance and win/loss.
 *
 * Filters arrive as the report form gives them: a sales team id (0 for all) and user-format dates ('' for none).
 */
final class CrmReportQueries
{
    //--------------------------------------------------------------------------
    // Shared filters
    //--------------------------------------------------------------------------

    /**
     * Condition on the lead creation time for a date range, whole days included.
     *
     * @param string $date_from First day in user format, or ''
     * @param string $date_to Last day in user format, or ''
     * @return string SQL condition starting with " AND", or ''
     */
    private static function createdDateFilter($date_from, $date_to)
    {
        $date_where = '';
        if ($date_from && is_date($date_from)) $date_where .= " AND l.date_created >= " . db_escape(date2sql($date_from) . ' 00:00:00');
        if ($date_to && is_date($date_to))   $date_where .= " AND l.date_created <= " . db_escape(date2sql($date_to) . ' 23:59:59');
        return $date_where;
    }

    /**
     * Condition on the sales team of a lead.
     *
     * @param int $team_id Sales team id, or 0 for every team
     * @return string SQL condition starting with " AND", or ''
     */
    private static function teamFilter($team_id)
    {
        return ($team_id > 0) ? " AND l.sales_team_id = " . db_escape((int)$team_id) : '';
    }

    //--------------------------------------------------------------------------
    // Expected revenue
    //--------------------------------------------------------------------------

    /**
     * WHERE clause of the expected revenue report: open opportunities with a close date in range.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First close date in user format, or ''
     * @param string $date_to Last close date in user format, or ''
     * @return string SQL starting with " WHERE"
     */
    private static function expectedRevenueWhere($team_id, $date_from, $date_to)
    {
        $where = " WHERE l.is_opportunity = 1 AND l.inactive = 0 AND l.expected_close_date IS NOT NULL";
        $where .= " AND l.lead_status NOT IN ('won','lost')";
        if ($team_id > 0) $where .= " AND l.sales_team_id = " . db_escape((int)$team_id);
        if ($date_from && is_date($date_from)) $where .= " AND l.expected_close_date >= " . db_escape(date2sql($date_from));
        if ($date_to && is_date($date_to))   $where .= " AND l.expected_close_date <= " . db_escape(date2sql($date_to));
        return $where;
    }

    /**
     * Expected and weighted revenue of open opportunities per close month.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First close date in user format, or ''
     * @param string $date_to Last close date in user format, or ''
     * @return resource Rows with close_month, opp_count, total_revenue and weighted_revenue
     */
    public static function expectedRevenueByMonth($team_id, $date_from, $date_to)
    {
        $where = self::expectedRevenueWhere($team_id, $date_from, $date_to);
        $monthly_sql = "SELECT
            DATE_FORMAT(l.expected_close_date, '%Y-%m') as close_month,
            COUNT(l.id) as opp_count,
            SUM(l.expected_revenue) as total_revenue,
            SUM(l.expected_revenue * IFNULL(s.probability, 50) / 100) as weighted_revenue
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_sales_stages s ON l.stage_id = s.id" . $where . "
            GROUP BY DATE_FORMAT(l.expected_close_date, '%Y-%m')
            ORDER BY close_month";
        return db_query($monthly_sql);
    }

    /**
     * Expected and weighted revenue of open opportunities per sales team.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First close date in user format, or ''
     * @param string $date_to Last close date in user format, or ''
     * @return resource Rows with team_name, opp_count, total_revenue and weighted_revenue
     */
    public static function expectedRevenueByTeam($team_id, $date_from, $date_to)
    {
        $where = self::expectedRevenueWhere($team_id, $date_from, $date_to);
        $team_sql = "SELECT
            IFNULL(t.name, " . db_escape(_('Unassigned')) . ") as team_name,
            COUNT(l.id) as opp_count,
            SUM(l.expected_revenue) as total_revenue,
            SUM(l.expected_revenue * IFNULL(s.probability, 50) / 100) as weighted_revenue
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_sales_stages s ON l.stage_id = s.id
            LEFT JOIN " . TB_PREF . "crm_sales_teams t ON l.sales_team_id = t.id" . $where . "
            GROUP BY l.sales_team_id
            ORDER BY weighted_revenue DESC";
        return db_query($team_sql);
    }

    /**
     * Expected and weighted revenue of open opportunities per assigned user.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First close date in user format, or ''
     * @param string $date_to Last close date in user format, or ''
     * @return resource Rows with salesperson, opp_count, total_revenue and weighted_revenue
     */
    public static function expectedRevenueBySalesperson($team_id, $date_from, $date_to)
    {
        $where = self::expectedRevenueWhere($team_id, $date_from, $date_to);
        $person_sql = "SELECT
            IFNULL(u.real_name, " . db_escape(_('Unassigned')) . ") as salesperson,
            COUNT(l.id) as opp_count,
            SUM(l.expected_revenue) as total_revenue,
            SUM(l.expected_revenue * IFNULL(s.probability, 50) / 100) as weighted_revenue
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_sales_stages s ON l.stage_id = s.id
            LEFT JOIN " . TB_PREF . "users u ON l.assigned_to = u.id" . $where . "
            GROUP BY l.assigned_to
            ORDER BY weighted_revenue DESC";
        return db_query($person_sql);
    }

    /**
     * Open opportunities with stage, team and assigned user, by close date.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First close date in user format, or ''
     * @param string $date_to Last close date in user format, or ''
     * @return resource Opportunity rows
     */
    public static function expectedRevenueDetails($team_id, $date_from, $date_to)
    {
        $where = self::expectedRevenueWhere($team_id, $date_from, $date_to);
        $detail_sql = "SELECT l.lead_ref, l.title, l.company_name, l.expected_revenue,
            l.expected_close_date, s.name as stage_name, s.probability,
            IFNULL(u.real_name, '-') as assigned_name,
            IFNULL(t.name, '-') as team_name
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_sales_stages s ON l.stage_id = s.id
            LEFT JOIN " . TB_PREF . "users u ON l.assigned_to = u.id
            LEFT JOIN " . TB_PREF . "crm_sales_teams t ON l.sales_team_id = t.id" . $where . "
            ORDER BY l.expected_close_date, l.expected_revenue DESC";
        return db_query($detail_sql);
    }

    //--------------------------------------------------------------------------
    // Forecast
    //--------------------------------------------------------------------------

    /**
     * Won and closed deal counts and the average won value of the last 12 months.
     *
     * @return array Row with won, total and avg_won_value
     */
    public static function winHistoryLastYear()
    {
        $hist_sql = "SELECT
            COUNT(CASE WHEN l.lead_status = 'won' THEN 1 END) as won,
            COUNT(*) as total,
            AVG(CASE WHEN l.lead_status = 'won' THEN l.expected_revenue END) as avg_won_value
            FROM " . TB_PREF . "crm_leads l
            WHERE l.lead_status IN ('won','lost') AND l.inactive = 0
            AND l.date_converted >= DATE_SUB(NOW(), INTERVAL 12 MONTH)";
        return db_fetch(db_query($hist_sql));
    }

    /**
     * Open pipeline per month for this month and the next two (current, next1, next2).
     *
     * @return resource Rows with period, opp_count, total_revenue and weighted_revenue
     */
    public static function forecastByPeriod()
    {
        $forecast_sql = "SELECT
            CASE
                WHEN l.expected_close_date BETWEEN CURDATE() AND LAST_DAY(CURDATE()) THEN 'current'
                WHEN l.expected_close_date BETWEEN DATE_ADD(CURDATE(), INTERVAL 1 MONTH) AND LAST_DAY(DATE_ADD(CURDATE(), INTERVAL 1 MONTH)) THEN 'next1'
                WHEN l.expected_close_date BETWEEN DATE_ADD(CURDATE(), INTERVAL 2 MONTH) AND LAST_DAY(DATE_ADD(CURDATE(), INTERVAL 2 MONTH)) THEN 'next2'
                ELSE 'beyond'
            END as period,
            COUNT(l.id) as opp_count,
            SUM(l.expected_revenue) as total_revenue,
            SUM(l.expected_revenue * IFNULL(s.probability, 50) / 100) as weighted_revenue
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_sales_stages s ON l.stage_id = s.id
            WHERE l.is_opportunity = 1 AND l.inactive = 0
            AND l.expected_close_date IS NOT NULL
            AND l.expected_close_date >= CURDATE()
            AND l.expected_close_date <= LAST_DAY(DATE_ADD(CURDATE(), INTERVAL 2 MONTH))
            AND l.lead_status NOT IN ('won','lost')
            GROUP BY period
            ORDER BY FIELD(period, 'current', 'next1', 'next2', 'beyond')";
        return db_query($forecast_sql);
    }

    /**
     * Open pipeline of the next three months per sales team.
     *
     * @return resource Rows with team_name, opp_count, best_case and weighted
     */
    public static function forecastByTeam()
    {
        $team_sql = "SELECT
            IFNULL(t.name, " . db_escape(_('Unassigned')) . ") as team_name,
            COUNT(l.id) as opp_count,
            SUM(l.expected_revenue) as best_case,
            SUM(l.expected_revenue * IFNULL(s.probability, 50) / 100) as weighted
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_sales_stages s ON l.stage_id = s.id
            LEFT JOIN " . TB_PREF . "crm_sales_teams t ON l.sales_team_id = t.id
            WHERE l.is_opportunity = 1 AND l.inactive = 0
            AND l.expected_close_date IS NOT NULL
            AND l.expected_close_date BETWEEN CURDATE() AND LAST_DAY(DATE_ADD(CURDATE(), INTERVAL 2 MONTH))
            AND l.lead_status NOT IN ('won','lost')
            GROUP BY l.sales_team_id
            ORDER BY weighted DESC";
        return db_query($team_sql);
    }

    /**
     * The 20 largest open opportunities whose expected close date has passed.
     *
     * @return resource Opportunity rows with stage_name, assigned_name and days_overdue
     */
    public static function overdueOpportunities()
    {
        $risk_sql = "SELECT l.lead_ref, l.title, l.company_name,
            l.expected_revenue, l.expected_close_date,
            s.name as stage_name, u.real_name as assigned_name,
            DATEDIFF(CURDATE(), l.expected_close_date) as days_overdue
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_sales_stages s ON l.stage_id = s.id
            LEFT JOIN " . TB_PREF . "users u ON l.assigned_to = u.id
            WHERE l.is_opportunity = 1 AND l.inactive = 0
            AND l.expected_close_date < CURDATE()
            AND l.lead_status NOT IN ('won','lost')
            ORDER BY l.expected_revenue DESC
            LIMIT 20";
        return db_query($risk_sql);
    }

    //--------------------------------------------------------------------------
    // Lead sources
    //--------------------------------------------------------------------------

    /**
     * Leads, opportunities, wins, losses and revenue per lead source.
     *
     * @param string $date_from First creation day in user format, or ''
     * @param string $date_to Last creation day in user format, or ''
     * @return resource One row per source
     */
    public static function leadSourcePerformance($date_from, $date_to)
    {
        $date_where = self::createdDateFilter($date_from, $date_to);
        $source_sql = "SELECT
            IFNULL(ls.name, " . db_escape(_('Unknown')) . ") as source_name,
            COUNT(l.id) as total_leads,
            SUM(CASE WHEN l.is_opportunity = 0 THEN 1 ELSE 0 END) as leads_only,
            SUM(CASE WHEN l.is_opportunity = 1 THEN 1 ELSE 0 END) as opportunities,
            SUM(CASE WHEN l.is_opportunity = 1 THEN l.expected_revenue ELSE 0 END) as pipeline_value,
            SUM(CASE WHEN l.lead_status = 'won' THEN 1 ELSE 0 END) as won,
            SUM(CASE WHEN l.lead_status = 'won' THEN l.expected_revenue ELSE 0 END) as won_revenue,
            SUM(CASE WHEN l.lead_status = 'lost' THEN 1 ELSE 0 END) as lost,
            AVG(CASE WHEN l.lead_status = 'won' THEN DATEDIFF(l.date_converted, l.date_created) END) as avg_days_to_won
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_lead_sources ls ON l.lead_source_id = ls.id
            WHERE l.inactive = 0" . $date_where . "
            GROUP BY COALESCE(l.lead_source_id, 0)
            ORDER BY total_leads DESC";
        return db_query($source_sql);
    }

    /**
     * Won revenue per lead for each lead source, best first.
     *
     * @param string $date_from First creation day in user format, or ''
     * @param string $date_to Last creation day in user format, or ''
     * @return resource Rows with source_name, total_leads and won_revenue
     */
    public static function leadSourceQuality($date_from, $date_to)
    {
        $date_where = self::createdDateFilter($date_from, $date_to);
        $quality_sql = "SELECT
            IFNULL(ls.name, " . db_escape(_('Unknown')) . ") as source_name,
            COUNT(l.id) as total_leads,
            SUM(CASE WHEN l.lead_status = 'won' THEN l.expected_revenue ELSE 0 END) as won_revenue
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_lead_sources ls ON l.lead_source_id = ls.id
            WHERE l.inactive = 0" . $date_where . "
            GROUP BY COALESCE(l.lead_source_id, 0)
            HAVING total_leads > 0
            ORDER BY (SUM(CASE WHEN l.lead_status = 'won' THEN l.expected_revenue ELSE 0 END) / COUNT(l.id)) DESC";
        return db_query($quality_sql);
    }

    /**
     * Leads created per month and lead source, newest month first.
     *
     * @param string $date_from First creation day in user format, or ''
     * @param string $date_to Last creation day in user format, or ''
     * @return resource Rows with period, source_name and cnt
     */
    public static function leadSourceTrend($date_from, $date_to)
    {
        $date_where = self::createdDateFilter($date_from, $date_to);
        $trend_sql = "SELECT
            DATE_FORMAT(l.date_created, '%Y-%m') as period,
            IFNULL(ls.name, " . db_escape(_('Unknown')) . ") as source_name,
            COUNT(l.id) as cnt
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_lead_sources ls ON l.lead_source_id = ls.id
            WHERE l.inactive = 0" . $date_where . "
            GROUP BY period, COALESCE(l.lead_source_id, 0)
            ORDER BY period DESC, cnt DESC";
        return db_query($trend_sql);
    }

    //--------------------------------------------------------------------------
    // Pipeline analysis
    //--------------------------------------------------------------------------

    /**
     * Opportunities, revenue and average age per sales stage.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First creation day in user format, or ''
     * @param string $date_to Last creation day in user format, or ''
     * @return resource One row per stage in stage order
     */
    public static function pipelineByStage($team_id, $date_from, $date_to)
    {
        $where = " WHERE l.is_opportunity = 1 AND l.inactive = 0";
        if ($team_id > 0) $where .= " AND l.sales_team_id = " . db_escape((int)$team_id);
        $where .= self::createdDateFilter($date_from, $date_to);

        $sql = "SELECT s.name, s.probability,
                COUNT(l.id) as opp_count,
                SUM(l.expected_revenue) as total_revenue,
                SUM(l.expected_revenue * s.probability / 100) as weighted_revenue,
                AVG(DATEDIFF(IFNULL(l.date_converted, NOW()), l.date_created)) as avg_days
            FROM " . TB_PREF . "crm_sales_stages s
            LEFT JOIN " . TB_PREF . "crm_leads l ON l.stage_id = s.id" . $where . "
            GROUP BY s.id
            ORDER BY s.sequence";
        return db_query($sql);
    }

    /**
     * Lead, opportunity, won and lost counts for the conversion funnel.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First creation day in user format, or ''
     * @param string $date_to Last creation day in user format, or ''
     * @return array Row with total_leads, total_opportunities, won_deals and lost_deals
     */
    public static function pipelineFunnel($team_id, $date_from, $date_to)
    {
        $funnel_where_base = " AND l.inactive = 0";
        if ($team_id > 0) $funnel_where_base .= " AND l.sales_team_id = " . db_escape((int)$team_id);
        $funnel_where_base .= self::createdDateFilter($date_from, $date_to);

        $funnel_sql = "SELECT
            (SELECT COUNT(*) FROM " . TB_PREF . "crm_leads l WHERE l.is_opportunity = 0" . $funnel_where_base . ") as total_leads,
            (SELECT COUNT(*) FROM " . TB_PREF . "crm_leads l WHERE l.is_opportunity = 1" . $funnel_where_base . ") as total_opportunities,
            (SELECT COUNT(*) FROM " . TB_PREF . "crm_leads l WHERE l.lead_status = 'won'" . $funnel_where_base . ") as won_deals,
            (SELECT COUNT(*) FROM " . TB_PREF . "crm_leads l WHERE l.lead_status = 'lost'" . $funnel_where_base . ") as lost_deals";
        return db_fetch(db_query($funnel_sql));
    }

    /**
     * Average sales cycle and deal size of won deals.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First creation day in user format, or ''
     * @param string $date_to Last creation day in user format, or ''
     * @return array Row with avg_cycle_days and avg_deal_size
     */
    public static function pipelineVelocity($team_id, $date_from, $date_to)
    {
        $velocity_sql = "SELECT
            AVG(DATEDIFF(l.date_converted, l.date_created)) as avg_cycle_days,
            AVG(l.expected_revenue) as avg_deal_size
            FROM " . TB_PREF . "crm_leads l
            WHERE l.lead_status = 'won' AND l.date_converted IS NOT NULL AND l.inactive = 0";
        if ($team_id > 0) $velocity_sql .= " AND l.sales_team_id = " . db_escape((int)$team_id);
        $velocity_sql .= self::createdDateFilter($date_from, $date_to);
        return db_fetch(db_query($velocity_sql));
    }

    //--------------------------------------------------------------------------
    // Team performance
    //--------------------------------------------------------------------------

    /**
     * Leads, wins, losses, revenue and cycle per sales team.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First creation day in user format, or ''
     * @param string $date_to Last creation day in user format, or ''
     * @return resource One row per team
     */
    public static function teamPerformance($team_id, $date_from, $date_to)
    {
        $date_where = self::createdDateFilter($date_from, $date_to);
        $team_where = self::teamFilter($team_id);
        $team_sql = "SELECT
            IFNULL(t.name, " . db_escape(_('Unassigned')) . ") as team_name,
            COUNT(l.id) as total_leads,
            SUM(CASE WHEN l.is_opportunity = 1 THEN 1 ELSE 0 END) as opportunities,
            SUM(CASE WHEN l.lead_status = 'won' THEN 1 ELSE 0 END) as won,
            SUM(CASE WHEN l.lead_status = 'lost' THEN 1 ELSE 0 END) as lost,
            SUM(CASE WHEN l.lead_status = 'won' THEN l.expected_revenue ELSE 0 END) as won_revenue,
            SUM(l.expected_revenue) as pipeline_value,
            AVG(CASE WHEN l.lead_status = 'won' THEN DATEDIFF(l.date_converted, l.date_created) END) as avg_cycle
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_sales_teams t ON l.sales_team_id = t.id
            WHERE l.inactive = 0" . $date_where . $team_where . "
            GROUP BY l.sales_team_id
            ORDER BY won_revenue DESC";
        return db_query($team_sql);
    }

    /**
     * Leads, wins, losses, revenue and cycle per assigned user.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First creation day in user format, or ''
     * @param string $date_to Last creation day in user format, or ''
     * @return resource One row per salesperson
     */
    public static function salespersonPerformance($team_id, $date_from, $date_to)
    {
        $date_where = self::createdDateFilter($date_from, $date_to);
        $team_where = self::teamFilter($team_id);
        $person_sql = "SELECT
            IFNULL(u.real_name, " . db_escape(_('Unassigned')) . ") as salesperson,
            IFNULL(t.name, '-') as team_name,
            COUNT(l.id) as total_leads,
            SUM(CASE WHEN l.is_opportunity = 1 THEN 1 ELSE 0 END) as opportunities,
            SUM(CASE WHEN l.lead_status = 'won' THEN 1 ELSE 0 END) as won,
            SUM(CASE WHEN l.lead_status = 'lost' THEN 1 ELSE 0 END) as lost,
            SUM(CASE WHEN l.lead_status = 'won' THEN l.expected_revenue ELSE 0 END) as won_revenue,
            SUM(CASE WHEN l.is_opportunity = 1 AND l.lead_status NOT IN ('won','lost') THEN l.expected_revenue ELSE 0 END) as open_pipeline,
            AVG(CASE WHEN l.lead_status = 'won' THEN DATEDIFF(l.date_converted, l.date_created) END) as avg_cycle
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "users u ON l.assigned_to = u.id
            LEFT JOIN " . TB_PREF . "crm_sales_teams t ON l.sales_team_id = t.id
            WHERE l.inactive = 0 AND l.assigned_to > 0" . $date_where . $team_where . "
            GROUP BY l.assigned_to
            ORDER BY won_revenue DESC";
        return db_query($person_sql);
    }

    /**
     * Activities per assigned user: total, completed, pending and overdue.
     *
     * @param int $team_id Sales team id of the activity's lead, or 0
     * @param string $date_from First creation day in user format, or ''
     * @param string $date_to Last creation day in user format, or ''
     * @return resource One row per user
     */
    public static function activityPerformance($team_id, $date_from, $date_to)
    {
        $act_date_where = '';
        if ($date_from && is_date($date_from)) $act_date_where .= " AND a.created_date >= " . db_escape(date2sql($date_from) . ' 00:00:00');
        if ($date_to && is_date($date_to))   $act_date_where .= " AND a.created_date <= " . db_escape(date2sql($date_to) . ' 23:59:59');

        $act_team_join = '';
        $act_team_where = '';
        if ($team_id > 0) {
            $act_team_join = " INNER JOIN " . TB_PREF . "crm_leads l ON a.entity_type = 'lead' AND a.entity_id = l.id";
            $act_team_where = " AND l.sales_team_id = " . db_escape((int)$team_id);
        }

        $activity_sql = "SELECT
            u.real_name as salesperson,
            COUNT(a.id) as total_activities,
            SUM(CASE WHEN a.status = '" . CRM_ACTIVITY_DONE . "' THEN 1 ELSE 0 END) as completed,
            SUM(CASE WHEN a.status = '" . CRM_ACTIVITY_PLANNED . "' THEN 1 ELSE 0 END) as pending,
            SUM(CASE WHEN a.status = '" . CRM_ACTIVITY_OVERDUE . "' THEN 1 ELSE 0 END) as overdue
            FROM " . TB_PREF . "crm_activities a
            INNER JOIN " . TB_PREF . "users u ON a.assigned_to = u.id" . $act_team_join . "
            WHERE 1=1" . $act_date_where . $act_team_where . "
            GROUP BY a.assigned_to
            ORDER BY total_activities DESC";
        return db_query($activity_sql);
    }

    //--------------------------------------------------------------------------
    // Win / loss
    //--------------------------------------------------------------------------

    /**
     * Conditions of the win/loss report: the closing date in range and the sales team.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First closing day in user format, or ''
     * @param string $date_to Last closing day in user format, or ''
     * @return string SQL conditions starting with " AND", or ''
     */
    private static function winLossFilter($team_id, $date_from, $date_to)
    {
        $date_where = '';
        if ($date_from && is_date($date_from)) $date_where .= " AND COALESCE(l.date_won, l.date_lost, l.date_converted, l.date_created) >= " . db_escape(date2sql($date_from) . ' 00:00:00');
        if ($date_to && is_date($date_to))   $date_where .= " AND COALESCE(l.date_won, l.date_lost, l.date_converted, l.date_created) <= " . db_escape(date2sql($date_to) . ' 23:59:59');
        return $date_where . self::teamFilter($team_id);
    }

    /**
     * Won and lost counts, revenue and average days.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First closing day in user format, or ''
     * @param string $date_to Last closing day in user format, or ''
     * @return array Summary row
     */
    public static function winLossSummary($team_id, $date_from, $date_to)
    {
        $summary_sql = "SELECT
            SUM(CASE WHEN l.lead_status = 'won' THEN 1 ELSE 0 END) as won_count,
            SUM(CASE WHEN l.lead_status = 'lost' THEN 1 ELSE 0 END) as lost_count,
            SUM(CASE WHEN l.lead_status = 'won' THEN l.expected_revenue ELSE 0 END) as won_revenue,
            SUM(CASE WHEN l.lead_status = 'lost' THEN l.expected_revenue ELSE 0 END) as lost_revenue,
            AVG(CASE WHEN l.lead_status = 'won' THEN DATEDIFF(l.date_converted, l.date_created) ELSE NULL END) as avg_won_days,
            AVG(CASE WHEN l.lead_status = 'lost' THEN DATEDIFF(COALESCE(l.date_converted, l.date_lost), l.date_created) ELSE NULL END) as avg_lost_days
            FROM " . TB_PREF . "crm_leads l
            WHERE l.lead_status IN ('won','lost') AND l.inactive = 0" . self::winLossFilter($team_id, $date_from, $date_to);
        return db_fetch(db_query($summary_sql));
    }

    /**
     * Won and lost counts and revenue per lead source.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First closing day in user format, or ''
     * @param string $date_to Last closing day in user format, or ''
     * @return resource One row per source
     */
    public static function winLossBySource($team_id, $date_from, $date_to)
    {
        $source_sql = "SELECT ls.name as source_name,
            SUM(CASE WHEN l.lead_status = 'won' THEN 1 ELSE 0 END) as won,
            SUM(CASE WHEN l.lead_status = 'lost' THEN 1 ELSE 0 END) as lost,
            SUM(CASE WHEN l.lead_status = 'won' THEN l.expected_revenue ELSE 0 END) as won_rev,
            SUM(CASE WHEN l.lead_status = 'lost' THEN l.expected_revenue ELSE 0 END) as lost_rev
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_lead_sources ls ON l.lead_source_id = ls.id
            WHERE l.lead_status IN ('won','lost') AND l.inactive = 0" . self::winLossFilter($team_id, $date_from, $date_to) . "
            GROUP BY ls.id
            ORDER BY won DESC";
        return db_query($source_sql);
    }

    /**
     * Lost deals and lost revenue per lost reason.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First closing day in user format, or ''
     * @param string $date_to Last closing day in user format, or ''
     * @return resource One row per reason
     */
    public static function lossReasons($team_id, $date_from, $date_to)
    {
        $reason_sql = "SELECT lr.description as reason_name, COUNT(l.id) as cnt,
            SUM(l.expected_revenue) as lost_rev
            FROM " . TB_PREF . "crm_leads l
            LEFT JOIN " . TB_PREF . "crm_lost_reasons lr ON l.lost_reason_id = lr.id
            WHERE l.lead_status = 'lost' AND l.inactive = 0" . self::winLossFilter($team_id, $date_from, $date_to) . "
            GROUP BY lr.id
            ORDER BY cnt DESC";
        return db_query($reason_sql);
    }

    /**
     * Won and lost counts and revenue of the last 12 closing months.
     *
     * @param int $team_id Sales team id, or 0
     * @param string $date_from First closing day in user format, or ''
     * @param string $date_to Last closing day in user format, or ''
     * @return resource One row per month, newest first
     */
    public static function winLossTrend($team_id, $date_from, $date_to)
    {
        $trend_sql = "SELECT
            DATE_FORMAT(COALESCE(l.date_converted, l.date_lost), '%Y-%m') as period,
            SUM(CASE WHEN l.lead_status = 'won' THEN 1 ELSE 0 END) as won,
            SUM(CASE WHEN l.lead_status = 'lost' THEN 1 ELSE 0 END) as lost,
            SUM(CASE WHEN l.lead_status = 'won' THEN l.expected_revenue ELSE 0 END) as won_rev,
            SUM(CASE WHEN l.lead_status = 'lost' THEN l.expected_revenue ELSE 0 END) as lost_rev
            FROM " . TB_PREF . "crm_leads l
            WHERE l.lead_status IN ('won','lost') AND l.inactive = 0 AND COALESCE(l.date_converted, l.date_lost) IS NOT NULL" . self::winLossFilter($team_id, $date_from, $date_to) . "
            GROUP BY DATE_FORMAT(COALESCE(l.date_converted, l.date_lost), '%Y-%m')
            ORDER BY period DESC
            LIMIT 12";
        return db_query($trend_sql);
    }
}
