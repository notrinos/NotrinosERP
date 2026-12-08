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

/** Database reads for the Production reports. */
final class ProductionReportQueries
{
	/**
	 * Fetch BOM rows with all display metadata and unit precision.
	 *
	 * @param string $from First parent product.
	 * @param string $to Last parent product.
	 * @return resource Database result.
	 */
	public static function get_bill_of_materials_report_rows($from, $to) {
		$sql = "SELECT bom.parent,
				bom.component,
				component.description AS CompDescription,
				parent.description AS ParentDescription,
				units.decimals AS ComponentDecimals,
				bom.quantity,
				bom.loc_code,
				bom.workcentre_added,
				location.location_name AS LocationName,
				workcentre.name AS WorkCentreName
			FROM ".TB_PREF."bom bom
			INNER JOIN ".TB_PREF."stock_master component ON component.stock_id=bom.component
			LEFT JOIN ".TB_PREF."stock_master parent ON parent.stock_id=bom.parent
			LEFT JOIN ".TB_PREF."item_units units ON units.abbr=component.units
			LEFT JOIN ".TB_PREF."locations location ON location.loc_code=bom.loc_code
			LEFT JOIN ".TB_PREF."workcentres workcentre ON workcentre.id=bom.workcentre_added
			WHERE 1=1
			AND bom.parent >= ".db_escape($from)."
			AND bom.parent <= ".db_escape($to)."
			ORDER BY
				bom.parent,
				bom.component";

		return db_query($sql, 'No transactions were returned');
	}


	/**
	 * Fetch selected work orders with item unit precision.
	 *
	 * @param string $items Stock ID, or an empty string for all items.
	 * @param int $open_only Whether to include only open work orders.
	 * @param string $location Location code, or an empty string for all locations.
	 * @return resource Database result.
	 */
	public static function get_work_order_report_rows($items, $open_only, $location) {
		$sql = "SELECT
			workorder.id,
			workorder.wo_ref,
			workorder.type,
			location.location_name,
			item.description,
			workorder.units_reqd,
			workorder.units_issued,
			workorder.date_,
			workorder.required_by,
			workorder.closed,
			workorder.stock_id,
			units.decimals
			FROM ".TB_PREF."workorders as workorder
				LEFT JOIN ".TB_PREF."voided v ON v.id=workorder.id and v.type=".ST_WORKORDER."
				INNER JOIN ".TB_PREF."stock_master as item ON workorder.stock_id=item.stock_id
				LEFT JOIN ".TB_PREF."item_units units ON units.abbr=item.units
				INNER JOIN ".TB_PREF."locations as location ON workorder.loc_code=location.loc_code
			WHERE ISNULL(v.id)
				";

		if ($open_only != 0)
			$sql .= " AND workorder.closed=0";

		if ($location != '')
			$sql .= " AND workorder.loc_code=".db_escape($location);

		if ($items != '')
			$sql .= " AND workorder.stock_id=".db_escape($items);

		$sql .=" ORDER BY workorder.id";

		return db_query($sql, 'No transactions were returned');
	}


	/**
	 * Build the work-order selection clauses used by each bulk GL query.
	 *
	 * @param string $items Stock ID, or an empty string for all items.
	 * @param int $open_only Whether to include only open work orders.
	 * @param string $location Location code, or an empty string for all locations.
	 * @return string SQL WHERE clause.
	 */
	public static function get_selected_work_order_filter($items, $open_only, $location) {
		$sql = " WHERE ISNULL(v.id)";
		if ($open_only != 0)
			$sql .= " AND workorder.closed=0";
		if ($location != '')
			$sql .= " AND workorder.loc_code=".db_escape($location);
		if ($items != '')
			$sql .= " AND workorder.stock_id=".db_escape($items);
		return $sql;
	}


	/**
	 * Fetch a bulk GL query and bucket its rows by work-order ID.
	 *
	 * @param string $sql Bulk GL query.
	 * @param string $error_message Database error message.
	 * @return array GL rows keyed by work-order ID.
	 */
	public static function fetch_work_order_gl_section($sql, $error_message) {
		$result = db_query($sql, $error_message);
		$rows = array();
		while ($row = db_fetch($result)) {
			$work_order_id = $row['workorder_id'];
			if (!isset($rows[$work_order_id]))
				$rows[$work_order_id] = array();
			$rows[$work_order_id][] = $row;
		}
		return $rows;
	}


	/**
	 * Load all GL sections for the selected work orders in four bounded queries.
	 *
	 * @param string $items Stock ID, or an empty string for all items.
	 * @param int $open_only Whether to include only open work orders.
	 * @param string $location Location code, or an empty string for all locations.
	 * @return array Section maps keyed by work-order ID.
	 */
	public static function get_work_order_gl_sections($items, $open_only, $location) {
		$filter = self::get_selected_work_order_filter($items, $open_only, $location);
		$work_order_join = " FROM ".TB_PREF."workorders workorder
			LEFT JOIN ".TB_PREF."voided v ON v.id=workorder.id AND v.type=".ST_WORKORDER;

		$production_sql = "SELECT workorder.id AS workorder_id, gl.type, gl.type_no,
				gl.tran_date, gl.account, chart.account_name, gl.amount, com.memo_"
			.$work_order_join."
			INNER JOIN ".TB_PREF."wo_manufacture rcv ON rcv.workorder_id=workorder.id
			INNER JOIN ".TB_PREF."gl_trans gl
				ON gl.type=".ST_MANURECEIVE." AND gl.type_no=rcv.id
			INNER JOIN ".TB_PREF."chart_master chart ON chart.account_code=gl.account
			LEFT JOIN ".TB_PREF."comments com ON gl.type=com.type AND gl.type_no=com.id"
			.$filter." AND gl.amount != 0
			ORDER BY workorder.id, gl.type, gl.type_no";

		$issue_sql = "SELECT workorder.id AS workorder_id, gl.type, gl.type_no,
				gl.tran_date, gl.account, chart.account_name, gl.amount, com.memo_"
			.$work_order_join."
			INNER JOIN ".TB_PREF."wo_issues issue ON issue.workorder_id=workorder.id
			INNER JOIN ".TB_PREF."gl_trans gl
				ON gl.type=".ST_MANUISSUE." AND gl.type_no=issue.issue_no
			INNER JOIN ".TB_PREF."chart_master chart ON chart.account_code=gl.account
			LEFT JOIN ".TB_PREF."comments com ON gl.type=com.type AND gl.type_no=com.id"
			.$filter." AND gl.amount != 0
			ORDER BY workorder.id, gl.type, gl.type_no";

		$cost_sql = "SELECT workorder.id AS workorder_id, gl.type, gl.type_no,
				gl.tran_date, gl.account, chart.account_name, gl.amount, com.memo_"
			.$work_order_join."
			INNER JOIN ".TB_PREF."wo_costing costing ON costing.workorder_id=workorder.id
			INNER JOIN ".TB_PREF."gl_trans gl
				ON gl.type=costing.trans_type AND gl.type_no=costing.trans_no
			INNER JOIN ".TB_PREF."chart_master chart ON chart.account_code=gl.account
			LEFT JOIN ".TB_PREF."comments com ON gl.type=com.type AND gl.type_no=com.id"
			.$filter." AND gl.amount != 0
			ORDER BY workorder.id, costing.id, gl.counter";

		$receival_sql = "SELECT workorder.id AS workorder_id, gl.type, gl.type_no,
				gl.tran_date, gl.account, chart.account_name, gl.amount, gl.memo_"
			.$work_order_join."
			INNER JOIN ".TB_PREF."gl_trans gl
				ON gl.type=".ST_WORKORDER." AND gl.type_no=workorder.id
			LEFT JOIN ".TB_PREF."chart_master chart ON chart.account_code=gl.account
			LEFT JOIN ".TB_PREF."refs refs ON gl.type=refs.type AND gl.type_no=refs.id
			LEFT JOIN ".TB_PREF."audit_trail audit
				ON gl.type=audit.type AND gl.type_no=audit.trans_no AND NOT ISNULL(audit.gl_seq)
			LEFT JOIN ".TB_PREF."users user ON audit.user=user.id
			LEFT JOIN ".TB_PREF."supp_trans supp
				ON gl.type_no=supp.trans_no AND supp.type=gl.type
				AND (gl.type<>".ST_JOURNAL." OR gl.person_id=supp.supplier_id)
			LEFT JOIN ".TB_PREF."grn_batch grn
				ON grn.id=gl.type_no AND gl.type=".ST_SUPPRECEIVE." AND gl.person_id=grn.supplier_id
			LEFT JOIN ".TB_PREF."debtor_trans debtor
				ON gl.type_no=debtor.trans_no AND debtor.type=gl.type
				AND (gl.type<>".ST_JOURNAL." OR gl.person_id=debtor.debtor_no)
			LEFT JOIN ".TB_PREF."bank_trans bank
				ON bank.type=gl.type AND bank.trans_no=gl.type_no AND bank.amount<>0
				AND bank.person_type_id=gl.person_type_id AND bank.person_id=gl.person_id
			LEFT JOIN ".TB_PREF."journal journal ON journal.type=gl.type AND journal.trans_no=gl.type_no"
			.$filter." AND gl.amount != 0
			ORDER BY workorder.id, gl.tran_date, gl.counter";

		return array(
			'productions' => self::fetch_work_order_gl_section($production_sql, 'The production GL transactions could not be retrieved'),
			'issues' => self::fetch_work_order_gl_section($issue_sql, 'The issue GL transactions could not be retrieved'),
			'costs' => self::fetch_work_order_gl_section($cost_sql, 'The cost GL transactions could not be retrieved'),
			'receivals' => self::fetch_work_order_gl_section($receival_sql, 'The receival GL transactions could not be retrieved'),
		);
	}
}
