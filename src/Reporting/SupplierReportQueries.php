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

/** Database reads for the Supplier reports. */
final class SupplierReportQueries
{
	/** Supplier balance report opening. */
	public static function get_supplier_balance_report_opening($supplier_id, $to) {
		if ($to)
			$to = date2sql($to);

		$sql = "SELECT SUM(IF(t.type = ".ST_SUPPINVOICE." OR (t.type IN (".ST_JOURNAL." , ".ST_BANKDEPOSIT.") AND t.ov_amount>0),
			-abs(t.ov_amount + t.ov_gst + t.ov_discount), 0)) AS charges,";

		$sql .= "SUM(IF(t.type != ".ST_SUPPINVOICE." AND NOT(t.type IN (".ST_JOURNAL." , ".ST_BANKDEPOSIT.") AND t.ov_amount>0),
			abs(t.ov_amount + t.ov_gst + t.ov_discount) * -1, 0)) AS credits,";

		$sql .= "SUM(IF(t.type != ".ST_SUPPINVOICE." AND NOT(t.type IN (".ST_JOURNAL." , ".ST_BANKDEPOSIT.") AND t.ov_amount>0), t.alloc * -1, t.alloc))
			AS Allocated,";

		$sql .= "SUM(IF(t.type = ".ST_SUPPINVOICE." OR (t.type IN (".ST_JOURNAL." , ".ST_BANKDEPOSIT.") AND t.ov_amount>0), 1, -1) *
			(abs(t.ov_amount + t.ov_gst + t.ov_discount) - abs(t.alloc))) AS OutStanding
			FROM ".TB_PREF."supp_trans t
			WHERE t.supplier_id = ".db_escape($supplier_id);
		if ($to)
			$sql .= " AND t.tran_date < ".db_escape($to);
		$sql .= " GROUP BY supplier_id";

		$result = db_query($sql, 'No transactions were returned');
		return db_fetch($result);
	}


	/** Supplier balance report transactions. */
	public static function get_supplier_balance_report_transactions($supplier_id, $from, $to) {
		$sql = "SELECT *,
					(ov_amount + ov_gst + ov_discount) AS TotalAmount,
					alloc AS Allocated,
					((type = ".ST_SUPPINVOICE.") AND due_date < ".db_escape($to).") AS OverDue
				FROM ".TB_PREF."supp_trans
				WHERE tran_date >= '".date2sql($from)."' AND tran_date <= '".date2sql($to)."'
					AND supplier_id = ".db_escape($supplier_id)." AND ov_amount != 0
					ORDER BY tran_date";

		$result = db_query($sql, 'No transactions were returned');

		return $result;
	}


	/** Select suppliers for the balance and aged analysis reports. */
	public static function get_supplier_balance_report_suppliers($fromsupp)
	{
		$sql = "SELECT supplier_id, supp_name AS name, curr_code, inactive FROM ".TB_PREF."suppliers";
		if ($fromsupp != ALL_TEXT)
			$sql .= " WHERE supplier_id=".db_escape($fromsupp);
		$sql .= " ORDER BY supp_name";
		return db_query($sql, 'The suppliers could not be retrieved');
	}


	/** Supplier aged report invoices. */
	public static function get_supplier_aged_report_invoices($supplier_id, $to, $all=true) {
		$todate = date2sql($to);
		$PastDueDays1 = get_company_pref('past_due_days');
		$PastDueDays2 = 2 * $PastDueDays1;

		// Revomed allocated from sql
		if ($all)
			$value = "(trans.ov_amount + trans.ov_gst + trans.ov_discount)";
		else
			$value = "IF (trans.type=".ST_SUPPINVOICE." OR trans.type=".ST_BANKDEPOSIT." OR (trans.type=".ST_JOURNAL." AND (trans.ov_amount + trans.ov_gst + trans.ov_discount)>0),
				(trans.ov_amount + trans.ov_gst + trans.ov_discount - trans.alloc),
				(trans.ov_amount + trans.ov_gst + trans.ov_discount + trans.alloc))";
		$due = "IF (trans.type=".ST_SUPPINVOICE." OR trans.type=".ST_SUPPCREDIT.",trans.due_date,trans.tran_date)";
		$sql = "SELECT trans.type,
			trans.reference,
			trans.tran_date,
			".$value." as Balance,
			IF ((TO_DAYS(".db_escape($todate).") - TO_DAYS(".$due.")) > 0,".$value.",0) AS Due,
			IF ((TO_DAYS(".db_escape($todate).") - TO_DAYS(".$due.")) > ".(int)$PastDueDays1.",".$value.",0) AS Overdue1,
			IF ((TO_DAYS(".db_escape($todate).") - TO_DAYS({$due})) > {$PastDueDays2},{$value},0) AS Overdue2

			FROM ".TB_PREF."suppliers supplier,
				".TB_PREF."supp_trans trans

			WHERE supplier.supplier_id = trans.supplier_id
				AND trans.supplier_id = ".(int)$supplier_id."
				AND trans.tran_date <= ".db_escape($todate)."
				AND ABS(trans.ov_amount + trans.ov_gst + trans.ov_discount) > ".FLOAT_COMP_DELTA;
		if (!$all)
			$sql .= "AND ".$value." <> 0 ";
		$sql .= " ORDER BY trans.tran_date";

		return db_query($sql, 'The supplier details could not be retrieved');
	}


	/** Supplier payment report transactions. */
	public static function get_supplier_payment_report_transactions($supplier, $date) {
		$date = date2sql($date);
		$dec = user_price_dec();

		$sql = "SELECT  supp_reference, tran_date, due_date, trans_no, type, rate,
				(ABS( ov_amount) + ABS( ov_gst) -  alloc) AS Balance,
				(ABS( ov_amount) + ABS( ov_gst) ) AS TranTotal
			FROM ".TB_PREF."supp_trans
			WHERE  supplier_id = ".db_escape($supplier)."
			AND ROUND(ABS( ov_amount),".(int)$dec.") + ROUND(ABS( ov_gst),".(int)$dec.") -
			ROUND( alloc,".(int)$dec.") != 0
			AND  tran_date <=".db_escape($date)."
			ORDER BY  type,
				 trans_no";

		return db_query($sql, 'No transactions were returned');
	}


	/** Read suppliers and payment terms for the payment report. */
	public static function get_supplier_payment_report_suppliers($fromsupp)
	{
		$sql = "SELECT supplier_id, supp_name AS name, curr_code, s.inactive, pt.terms FROM ".TB_PREF."suppliers s, ".TB_PREF."payment_terms pt
			WHERE ";
		if ($fromsupp != ALL_TEXT)
			$sql .= "supplier_id=".db_escape($fromsupp)." AND ";
		$sql .= "s.payment_terms = pt.terms_indicator
			ORDER BY supp_name";
		return db_query($sql, 'The customers could not be retrieved');
	}


	/** Outstanding receipts report rows. */
	public static function get_outstanding_receipts_report_rows($fromsupp) {
		$sql = "SELECT grn.id,
				order_no,
				grn.supplier_id,
				supplier.supp_name,
				item.item_code,
				item.description,
				qty_recd,
				quantity_inv,
				std_cost_unit,
				act_price,
				unit_price
			FROM ".TB_PREF."grn_items item,
				".TB_PREF."grn_batch grn,
				".TB_PREF."purch_order_details poline,
				".TB_PREF."suppliers supplier
			WHERE grn.supplier_id=supplier.supplier_id
			AND grn.id = item.grn_batch_id
			AND item.po_detail_item = poline.po_detail_item
			AND qty_recd-quantity_inv!=0";

		if ($fromsupp != ALL_TEXT)
			$sql .= " AND grn.supplier_id =".db_escape($fromsupp);

		$sql .= " ORDER BY grn.supplier_id,	grn.id";

		return db_query($sql, 'No transactions were returned');
	}


	/** Supplier details for report. */
	public static function get_supplier_details_for_report() {
		$sql = "SELECT supplier_id,	supp_name, address, supp_address, supp_ref,
					contact, curr_code,	dimension_id, dimension2_id, notes, gst_no
				FROM ".TB_PREF."suppliers
				WHERE inactive = 0
				ORDER BY supp_name";

		return db_query($sql, 'No transactions were returned');
	}


	/** Supplier details report turnover. */
	public static function get_supplier_details_report_turnover($supplier_id, $date) {
		$date = date2sql($date);

		$sql = "SELECT SUM((ov_amount+ov_discount)*rate) AS Turnover
			FROM ".TB_PREF."supp_trans
			WHERE supplier_id=".db_escape($supplier_id)."
			AND (type=".ST_SUPPINVOICE." OR type=".ST_SUPPCREDIT.")
			AND tran_date >=".db_escape($date);

		$result = db_query($sql, 'No transactions were returned');

		$row = db_fetch_row($result);
		return $row[0];
	}


	/** Supplier detailed balance report opening. */
	public static function get_supplier_detailed_balance_report_opening($supplier_id, $to) {
		if($to)
			$to = date2sql($to);

		$sql = "SELECT SUM(IF(t.type = ".ST_SUPPINVOICE." OR (t.type IN (".ST_JOURNAL." , ".ST_BANKDEPOSIT.") AND t.ov_amount>0),
			-abs(t.ov_amount + t.ov_gst + t.ov_discount), 0)) AS charges,";

		$sql .= "SUM(IF(t.type != ".ST_SUPPINVOICE." AND NOT(t.type IN (".ST_JOURNAL." , ".ST_BANKDEPOSIT.") AND t.ov_amount>0),
			abs(t.ov_amount + t.ov_gst + t.ov_discount) * -1, 0)) AS credits,";

		$sql .= "SUM(IF(t.type != ".ST_SUPPINVOICE." AND NOT(t.type IN (".ST_JOURNAL." , ".ST_BANKDEPOSIT.")),
			t.alloc * -1, t.alloc)) AS Allocated,";

		$sql .= "SUM(IF(t.type = ".ST_SUPPINVOICE.", 1, -1) *
			(abs(t.ov_amount + t.ov_gst + t.ov_discount) - abs(t.alloc))) AS OutStanding
			FROM ".TB_PREF."supp_trans t
			WHERE t.supplier_id = ".db_escape($supplier_id);
		if ($to)
			$sql .= " AND t.tran_date < ".db_escape($to);
		$sql .= " GROUP BY supplier_id";

		$result = db_query($sql, 'No transactions were returned');
		return db_fetch($result);
	}


	/** Supplier detailed balance report transactions. */
	public static function get_supplier_detailed_balance_report_transactions($supplier_id, $from, $to) {
		$from = date2sql($from);
		$to = date2sql($to);
		//memo added by faisal
		$sql = "SELECT ".TB_PREF."supp_trans.*, comments.memo_,
			(".TB_PREF."supp_trans.ov_amount + ".TB_PREF."supp_trans.ov_gst + ".TB_PREF."supp_trans.ov_discount)
			AS TotalAmount, ".TB_PREF."supp_trans.alloc AS Allocated,
			((".TB_PREF."supp_trans.type = ".ST_SUPPINVOICE.")
			AND ".TB_PREF."supp_trans.due_date < '$to') AS OverDue
			FROM ".TB_PREF."supp_trans
			LEFT JOIN ".TB_PREF."comments comments ON ".TB_PREF."supp_trans.type=comments.type AND ".TB_PREF."supp_trans.trans_no=comments.id
			WHERE ".TB_PREF."supp_trans.tran_date >= ".db_escape($from)." AND ".TB_PREF."supp_trans.tran_date <= ".db_escape($to)."
			AND ".TB_PREF."supp_trans.supplier_id = ".db_escape($supplier_id)." AND ".TB_PREF."supp_trans.ov_amount!=0
			ORDER BY ".TB_PREF."supp_trans.tran_date";

		return db_query($sql, 'No transactions were returned');
	}


	/** Purchase order report header. */
	public static function get_purchase_order_report_header($order_no) {
		$sql = "SELECT po.*, supplier.supp_name, supplier.supp_account_no,supplier.tax_included,
			supplier.gst_no AS tax_id,
			supplier.curr_code, supplier.payment_terms, loc.location_name,
			supplier.address, supplier.contact, supplier.tax_group_id
			FROM ".TB_PREF."purch_orders po,"
				.TB_PREF."suppliers supplier,"
				.TB_PREF."locations loc
			WHERE po.supplier_id = supplier.supplier_id
			AND loc.loc_code = into_stock_location
			AND po.order_no = ".db_escape($order_no);
		$result = db_query($sql, 'The order cannot be retrieved');
		return db_fetch($result);
	}


	/** Purchase order report lines. */
	public static function get_purchase_order_report_lines($order_no) {
		$sql = "SELECT poline.*, units, editable
			FROM ".TB_PREF."purch_order_details poline
				LEFT JOIN ".TB_PREF."stock_master item ON poline.item_code=item.stock_id
			WHERE order_no =".db_escape($order_no)." ";
		$sql .= " ORDER BY po_detail_item";
		return db_query($sql, 'Retreive order Line Items');
	}


	/** Supplier remittance report row. */
	public static function get_supplier_remittance_report_row($type, $trans_no) {
		$sql = "SELECT trans.*,
			(trans.ov_amount+trans.ov_gst) AS Total,
			trans.ov_discount,
			supplier.supp_name,  supplier.supp_account_no,
			supplier.curr_code, supplier.payment_terms, supplier.gst_no AS tax_id,
			supplier.address
			FROM "
				.TB_PREF."supp_trans trans,"
				.TB_PREF."suppliers supplier
			WHERE trans.supplier_id = supplier.supplier_id
			AND trans.type = ".db_escape($type)."
			AND trans.trans_no = ".db_escape($trans_no);
		$result = db_query($sql, 'The remittance cannot be retrieved');
		if (db_num_rows($result) == 0)
			return false;
		return db_fetch($result);
	}
}
