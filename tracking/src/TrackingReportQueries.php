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
namespace Notrinos\Tracking;

/** Database reads for the Tracking reports. */
final class TrackingReportQueries
{
	/** Tracking summary report values. */
	public static function get_tracking_summary_report_values($from, $to) {
		$sql = "SELECT *
			FROM
				".TB_PREF."dimensions
			WHERE id >= ".db_escape($from)."
			AND id <= ".db_escape($to)."
			ORDER BY
				reference";

		return db_query($sql, 'No transactions were returned');
	}


	/** Tracking summary report gl totals. */
	public static function getYTD($dim, $as_of = null) {
		if ($as_of === null)
			$as_of = Today();
		if ((!is_int($dim) && !is_string($dim))
			|| !preg_match('/^[1-9][0-9]*$/D', (string)$dim) || (float)$dim > 2147483647
			|| !is_string($as_of) || !is_date($as_of))
			return false;
		$date = begin_fiscalyear();
		if (!is_string($date) || !is_date($date))
			return false;
		$date = date2sql($date);
		$as_of = date2sql($as_of);

		$sql = "SELECT COALESCE(SUM(amount),0) AS Balance
			FROM
				".TB_PREF."gl_trans
			WHERE (dimension_id = ".db_escape($dim)." OR dimension2_id = ".db_escape($dim).")
			AND tran_date >= ".db_escape($date)."
			AND tran_date <= ".db_escape($as_of);

		$TransResult = db_query($sql, 'No transactions were returned');
		if ($TransResult && db_num_rows($TransResult) == 1) {
			$DemandRow = db_fetch_row($TransResult);
			$balance = $DemandRow[0];
		}
		else
			return false;

		return $balance;
	}
}
