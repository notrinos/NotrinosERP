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
namespace Notrinos\Reporting;

/** Database reads for the Approval reports. */
final class ApprovalReportQueries
{
	/**
	 * Get approval summary data grouped by status for the given date range.
	 *
	 * @param string $from      Start date in SQL format
	 * @param string $to        End date in SQL format
	 * @param int    $trans_type Transaction type filter (-1 = all)
	 * @return resource          DB result set
	 */
	public static function get_approval_summary_by_status($from, $to, $trans_type)
	{
		$sql = "SELECT d.status,
				COUNT(*) AS draft_count,
				SUM(d.amount) AS total_amount,
				AVG(d.amount) AS avg_amount,
				AVG(TIMESTAMPDIFF(HOUR, d.submitted_date,
					COALESCE(d.completed_date, NOW()))) AS avg_hours
			FROM " . TB_PREF . "approval_drafts d
			WHERE d.submitted_date >= " . db_escape($from . ' 00:00:00') . "
			AND d.submitted_date <= " . db_escape($to . ' 23:59:59');

		if ($trans_type != -1) {
			$sql .= " AND d.trans_type = " . db_escape($trans_type);
		}

		$sql .= " GROUP BY d.status ORDER BY d.status";

		return db_query($sql, 'could not get approval status summary');
	}


	/**
	 * Get approval summary grouped by transaction type.
	 *
	 * @param string $from      Start date in SQL format
	 * @param string $to        End date in SQL format
	 * @param int    $trans_type Transaction type filter (-1 = all)
	 * @return resource          DB result set
	 */
	public static function get_approval_summary_by_type($from, $to, $trans_type)
	{
		$sql = "SELECT d.trans_type,
				COUNT(*) AS draft_count,
				SUM(CASE WHEN d.status = 0 THEN 1 ELSE 0 END) AS pending_count,
				SUM(CASE WHEN d.status = 1 THEN 1 ELSE 0 END) AS approved_count,
				SUM(CASE WHEN d.status = 2 THEN 1 ELSE 0 END) AS rejected_count,
				SUM(CASE WHEN d.status = 3 THEN 1 ELSE 0 END) AS cancelled_count,
				SUM(d.amount) AS total_amount,
				AVG(CASE WHEN d.status = 1 THEN
					TIMESTAMPDIFF(HOUR, d.submitted_date, d.completed_date) ELSE NULL END) AS avg_approval_hours
			FROM " . TB_PREF . "approval_drafts d
			WHERE d.submitted_date >= " . db_escape($from . ' 00:00:00') . "
			AND d.submitted_date <= " . db_escape($to . ' 23:59:59');

		if ($trans_type != -1) {
			$sql .= " AND d.trans_type = " . db_escape($trans_type);
		}

		$sql .= " GROUP BY d.trans_type ORDER BY d.trans_type";

		return db_query($sql, 'could not get approval type summary');
	}


	/**
	 * Get approval detail listing for the report.
	 *
	 * @param string $from        Start date in SQL format
	 * @param string $to          End date in SQL format
	 * @param int    $trans_type  Transaction type filter (-1 = all)
	 * @param int    $status      Status filter (-1 = all)
	 * @return resource            DB result set
	 */
	public static function get_approval_report_detail($from, $to, $trans_type, $status)
	{
		$sql = "SELECT d.id, d.trans_type, d.reference, d.summary,
				d.amount, d.status, d.current_level,
				d.submitted_date, d.completed_date,
				d.approved_trans_no,
				w.name AS workflow_name,
				u.real_name AS submitter_name,
				(SELECT COUNT(*) FROM " . TB_PREF . "approval_actions a
				 WHERE a.draft_id = d.id AND a.action_type = 'approve') AS approval_count,
				TIMESTAMPDIFF(HOUR, d.submitted_date,
					COALESCE(d.completed_date, NOW())) AS hours_elapsed
			FROM " . TB_PREF . "approval_drafts d
			LEFT JOIN " . TB_PREF . "approval_workflows w ON w.id = d.workflow_id
			LEFT JOIN " . TB_PREF . "users u ON u.id = d.submitted_by
			WHERE d.submitted_date >= " . db_escape($from . ' 00:00:00') . "
			AND d.submitted_date <= " . db_escape($to . ' 23:59:59');

		if ($trans_type != -1) {
			$sql .= " AND d.trans_type = " . db_escape($trans_type);
		}

		if ($status != -1) {
			$sql .= " AND d.status = " . db_escape($status);
		}

		$sql .= " ORDER BY d.submitted_date DESC";

		return db_query($sql, 'could not get approval report detail');
	}


	/**
	 * Get approver activity summary for the period.
	 *
	 * @param string $from Start date in SQL format
	 * @param string $to   End date in SQL format
	 * @return resource     DB result set
	 */
	public static function get_approver_activity_summary($from, $to)
	{
		$sql = "SELECT a.user_id, u.real_name,
				COUNT(*) AS action_count,
				SUM(CASE WHEN a.action_type = 'approve' THEN 1 ELSE 0 END) AS approvals,
				SUM(CASE WHEN a.action_type = 'reject' THEN 1 ELSE 0 END) AS rejections,
				SUM(CASE WHEN a.action_type = 'delegate' THEN 1 ELSE 0 END) AS delegations,
				SUM(CASE WHEN a.action_type = 'escalate' THEN 1 ELSE 0 END) AS escalations
			FROM " . TB_PREF . "approval_actions a
			LEFT JOIN " . TB_PREF . "users u ON u.id = a.user_id
			WHERE a.action_date >= " . db_escape($from . ' 00:00:00') . "
			AND a.action_date <= " . db_escape($to . ' 23:59:59') . "
			AND a.action_type IN ('approve', 'reject', 'delegate', 'escalate')
			GROUP BY a.user_id
			ORDER BY action_count DESC";

		return db_query($sql, 'could not get approver activity summary');
	}
}
