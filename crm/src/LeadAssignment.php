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
 * Gives new leads to the members of the sales teams in turn, for the setting Lead Assignment Mode: Auto (Round-Robin).
 */
final class LeadAssignment
{
    /**
     * Whether new leads without a person are assigned automatically.
     *
     * @return bool
     */
    public static function automatic()
    {
        return get_crm_setting('assignment_mode', 'manual') === 'auto';
    }

    /**
     * The team member whose turn it is: the one whose latest lead is the oldest.
     *
     * Only active users of active teams that use leads take part. Members with Skip Auto-Assign and members who
     * reached their limit of the last 30 days are left out. Call this first in the transaction that saves the lead:
     * the teams stay locked until it ends, so two leads saved at once do not go to the same person.
     *
     * @param int $team_id Sales team of the lead, 0 for all teams
     * @return int User id, 0 when nobody can take the lead
     */
    public static function nextUser($team_id)
    {
        db_query("SELECT id FROM " . TB_PREF . "crm_sales_teams ORDER BY id FOR UPDATE", "Could not lock the sales teams");
        $sql = "SELECT m.user_id FROM " . TB_PREF . "crm_sales_team_members m
            INNER JOIN " . TB_PREF . "crm_sales_teams t ON t.id = m.team_id AND t.active = 1 AND t.use_leads = 1
            INNER JOIN " . TB_PREF . "users u ON u.id = m.user_id AND u.inactive = 0
            WHERE m.skip_auto_assign = 0
                AND (m.max_leads_30days IS NULL OR m.max_leads_30days > (SELECT COUNT(*) FROM " . TB_PREF . "crm_leads r
                    WHERE r.assigned_to = m.user_id AND r.date_created >= DATE_SUB(NOW(), INTERVAL 30 DAY)))";
        if ((int)$team_id > 0)
            $sql .= " AND m.team_id = " . (int)$team_id;
        $sql .= " ORDER BY COALESCE((SELECT MAX(l.id) FROM " . TB_PREF . "crm_leads l WHERE l.assigned_to = m.user_id), 0), m.user_id LIMIT 1";
        $row = db_fetch(db_query($sql, "Could not find the next team member"));

        return $row ? (int)$row['user_id'] : 0;
    }
}
