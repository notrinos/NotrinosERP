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
 * Closes opportunities that nobody worked on, for the setting Close Stale Opportunities Automatically.
 *
 * The check runs when Opportunities or the Pipeline is opened. It needs no scheduled task.
 */
final class StaleOpportunities
{
    /**
     * Whether stale opportunities are closed.
     *
     * The days alone do not switch it on: every company has 90 days saved from the time when nothing used them.
     *
     * @return bool
     */
    public static function enabled()
    {
        return get_crm_setting('auto_close_since', '') != '' && (int)get_crm_setting('auto_close_days', '0') > 0;
    }

    /**
     * Switch the closing on or off. The days count from now at the earliest, because changes before were not recorded.
     *
     * @param bool $enabled
     * @return void
     */
    public static function setEnabled($enabled)
    {
        if (!$enabled)
            set_crm_setting('auto_close_since', '');
        elseif (get_crm_setting('auto_close_since', '') == '')
            set_crm_setting('auto_close_since', CrmLookups::databaseTime());
    }

    /**
     * Close every open opportunity without activity for the set number of days as lost.
     *
     * @return int Number of opportunities closed
     */
    public static function closeDue()
    {
        if (!self::enabled())
            return 0;
        $days = (int)get_crm_setting('auto_close_days', '0');
        $due = array();
        $result = db_query(self::dueSql($days), "Could not find stale opportunities");
        while ($row = db_fetch($result))
            $due[] = (int)$row['id'];

        $closed = 0;
        foreach ($due as $id) {
            begin_transaction();
            // Locked and checked again: another user can have opened the page or changed the opportunity.
            if (db_fetch(db_query(self::dueSql($days, $id) . " FOR UPDATE", "Could not lock the opportunity"))) {
                $note = sprintf(_('Closed automatically after %d days without activity.'), $days);
                \crm_leads_entity::mark_lost($id, null, $note);
                add_crm_communication(array('entity_type' => CRM_ENTITY_LEAD, 'entity_id' => $id, 'comm_type' => 'note', 'subject' => $note));
                $closed++;
            }
            commit_transaction();
        }

        return $closed;
    }

    /**
     * Record that a user changed an opportunity, so that its days start again. One note of each kind a day.
     *
     * @param int    $lead_id
     * @param string $subject What was changed
     * @return void
     */
    public static function recordChange($lead_id, $subject)
    {
        $today = db_query("SELECT id FROM " . TB_PREF . "crm_communication_log WHERE entity_type = " . db_escape(CRM_ENTITY_LEAD)
            . " AND entity_id = " . (int)$lead_id . " AND comm_type = 'note' AND subject = " . db_escape($subject)
            . " AND date_time >= CURDATE() LIMIT 1", "Could not check the communication log");
        if (!db_fetch($today))
            add_crm_communication(array('entity_type' => CRM_ENTITY_LEAD, 'entity_id' => (int)$lead_id, 'comm_type' => 'note',
                'subject' => $subject, 'created_by' => $_SESSION['wa_current_user']->user));
    }

    /**
     * Open opportunities whose last sign of work is older than the number of days.
     *
     * Signs of work are the creation, the qualification, activities and appointments with their dates, the
     * communication log and the expected close date. A planned step or a close date ahead keeps an opportunity open.
     *
     * @param int $days
     * @param int $id One opportunity, 0 for all
     * @return string SQL
     */
    private static function dueSql($days, $id = 0)
    {
        $sql = "SELECT l.id FROM " . TB_PREF . "crm_leads l
            WHERE l.is_opportunity = 1 AND l.inactive = 0 AND l.lead_status NOT IN ('won', 'lost', 'converted')
                AND NOT EXISTS (SELECT 1 FROM " . TB_PREF . "crm_sales_stages s WHERE s.id = l.stage_id AND s.name IN ('Won', 'Lost'))
                AND GREATEST(" . db_escape(get_crm_setting('auto_close_since', '')) . ", l.date_created, COALESCE(l.date_qualified, l.date_created),
                    COALESCE(TIMESTAMP(l.expected_close_date), l.date_created)) < DATE_SUB(CURDATE(), INTERVAL " . (int)$days . " DAY)
                AND NOT EXISTS (SELECT 1 FROM " . TB_PREF . "crm_activities a WHERE a.entity_type = 'lead' AND a.entity_id = l.id AND a.status <> 'cancelled'
                    AND GREATEST(a.date_scheduled, a.created_date, COALESCE(a.date_completed, a.created_date)) >= DATE_SUB(CURDATE(), INTERVAL " . (int)$days . " DAY))
                AND NOT EXISTS (SELECT 1 FROM " . TB_PREF . "crm_appointments p WHERE p.lead_id = l.id AND p.status <> 'cancelled'
                    AND GREATEST(p.date_time, p.created_date) >= DATE_SUB(CURDATE(), INTERVAL " . (int)$days . " DAY))
                AND NOT EXISTS (SELECT 1 FROM " . TB_PREF . "crm_communication_log c WHERE c.entity_type = 'lead' AND c.entity_id = l.id
                    AND c.date_time >= DATE_SUB(CURDATE(), INTERVAL " . (int)$days . " DAY))";
        if ($id)
            $sql .= " AND l.id = " . (int)$id;

        return $sql;
    }
}
