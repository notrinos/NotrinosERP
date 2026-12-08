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

/** Database reads for the Customer reports. */
final class CustomerReportQueries
{
	/** Read opening totals for the customer balance report. */
	public static function get_customer_balance_report_opening($debtorno, $to) {
		if($to)
			$to = date2sql($to);
		$sql = "SELECT SUM(IF(t.type = ".ST_SALESINVOICE." OR (t.type IN (".ST_JOURNAL." , ".ST_BANKPAYMENT.") AND t.ov_amount>0),
				 -abs(IF(t.prep_amount, t.prep_amount, t.ov_amount + t.ov_gst + t.ov_freight + t.ov_freight_tax + t.ov_discount)), 0)) AS charges,";

		$sql .= "SUM(IF(t.type != ".ST_SALESINVOICE." AND NOT(t.type IN (".ST_JOURNAL." , ".ST_BANKPAYMENT.") AND t.ov_amount>0),
				 abs(t.ov_amount + t.ov_gst + t.ov_freight + t.ov_freight_tax + t.ov_discount) * -1, 0)) AS credits,";
		$sql .= "SUM(IF(t.type != ".ST_SALESINVOICE." AND NOT(t.type IN (".ST_JOURNAL." , ".ST_BANKPAYMENT.")), t.alloc * -1, t.alloc)) AS Allocated,";

		$sql .=	"SUM(IF(t.type = ".ST_SALESINVOICE." OR (t.type IN (".ST_JOURNAL." , ".ST_BANKPAYMENT.") AND t.ov_amount>0), 1, -1) *
				(IF(t.prep_amount, t.prep_amount, abs(t.ov_amount + t.ov_gst + t.ov_freight + t.ov_freight_tax + t.ov_discount)) - abs(t.alloc))) AS OutStanding
			FROM ".TB_PREF."debtor_trans t
			WHERE t.debtor_no = ".db_escape($debtorno)
			." AND t.type <> ".ST_CUSTDELIVERY;
		if ($to)
			$sql .= " AND t.tran_date < ".db_escape($to);
		$sql .= " GROUP BY debtor_no";

		$result = db_query($sql, 'No transactions were returned');
		return db_fetch($result);
	}


	/** Read dated transactions for the customer balance report. */
	public static function get_customer_balance_report_transactions($debtorno, $from, $to) {

		$allocated_from =
				"(SELECT trans_type_from as trans_type, trans_no_from as trans_no, date_alloc, sum(amt) amount
				FROM ".TB_PREF."cust_allocations alloc
					WHERE person_id=".db_escape($debtorno)."
						AND date_alloc <= ".db_escape($to)."
					GROUP BY trans_type_from, trans_no_from) alloc_from";
		$allocated_to =
				"(SELECT trans_type_to as trans_type, trans_no_to as trans_no, date_alloc, sum(amt) amount
				FROM ".TB_PREF."cust_allocations alloc
					WHERE person_id=".db_escape($debtorno)."
						AND date_alloc <= ".db_escape($to)."
					GROUP BY trans_type_to, trans_no_to) alloc_to";

		 $sql = "SELECT trans.*,
			IF(trans.prep_amount, trans.prep_amount, trans.ov_amount + trans.ov_gst + trans.ov_freight + trans.ov_freight_tax + trans.ov_discount)
				AS TotalAmount,
			IFNULL(alloc_from.amount, alloc_to.amount) AS Allocated,
			((trans.type = ".ST_SALESINVOICE.")	AND trans.due_date < ".db_escape($to).") AS OverDue
			FROM ".TB_PREF."debtor_trans trans
				LEFT JOIN ".TB_PREF."voided voided ON trans.type=voided.type AND trans.trans_no=voided.id
				LEFT JOIN ".$allocated_from." ON alloc_from.trans_type = trans.type AND alloc_from.trans_no = trans.trans_no
				LEFT JOIN ".$allocated_to." ON alloc_to.trans_type = trans.type AND alloc_to.trans_no = trans.trans_no

			WHERE trans.tran_date >= '".date2sql($from)."'
				AND trans.tran_date <= '".date2sql($to)."'
				AND trans.debtor_no = ".db_escape($debtorno)."
				AND trans.type <> ".ST_CUSTDELIVERY."
				AND ISNULL(voided.id)
			ORDER BY trans.tran_date";
		return db_query($sql, 'No transactions were returned');
	}


	/** Select customers for the balance and aged analysis reports. */
	public static function get_customer_balance_report_customers($fromcust)
	{
		$sql = "SELECT debtor_no, name, curr_code, inactive FROM ".TB_PREF."debtors_master ";
		if ($fromcust != ALL_TEXT)
			$sql .= "WHERE debtor_no=".db_escape($fromcust);
		$sql .= " ORDER BY name";
		return db_query($sql, 'The customers could not be retrieved');
	}


	/** Customer aged report invoices. */
	public static function get_customer_aged_report_invoices($customer_id, $to, $all=true) {
		$todate = date2sql($to);
		$PastDueDays1 = get_company_pref('past_due_days');
		$PastDueDays2 = 2 * $PastDueDays1;

		$sign = "IF(`type` IN(".implode(',',  array(ST_CUSTCREDIT,ST_CUSTPAYMENT,ST_BANKDEPOSIT))."), -1, 1)";
		$value = $sign."*(IF(trans.prep_amount, trans.prep_amount,
			ABS(trans.ov_amount + trans.ov_gst + trans.ov_freight + trans.ov_freight_tax + trans.ov_discount)) ".($all ? '' : "- trans.alloc").")";
		$due = "IF (type=".ST_SALESINVOICE.", due_date, tran_date)";

		$sql = "SELECT type, reference, tran_date,
			".$value." as Balance,
			IF ((TO_DAYS(".db_escape($todate).") - TO_DAYS(".$due.")) >= 0,".$value.",0) AS Due,
			IF ((TO_DAYS(".db_escape($todate).") - TO_DAYS(".$due.")) >= ".(int)$PastDueDays1.",".$value.",0) AS Overdue1,
			IF ((TO_DAYS(".db_escape($todate).") - TO_DAYS({$due})) >= {$PastDueDays2},{$value},0) AS Overdue2

			FROM ".TB_PREF."debtor_trans trans

			WHERE type <> ".ST_CUSTDELIVERY."
				AND debtor_no = ".(int)$customer_id."
				AND tran_date <= ".db_escape($todate)."
				AND ABS(".$value.") > " . FLOAT_COMP_DELTA;

		$sql .= "ORDER BY tran_date";

		return db_query($sql, 'The customer transactions could not be retrieved');
	}


	/** Customer details for report. */
	public static function get_customer_details_for_report($area=0, $salesid=0) {
		$sql = "SELECT debtor.debtor_no,
				debtor.name,
				debtor.address,
				debtor.curr_code,
				debtor.dimension_id,
				debtor.dimension2_id,
				debtor.notes,
				pricelist.sales_type,
				branch.branch_code,
				branch.br_name,
				branch.br_address,
				branch.br_post_address,
				branch.area,
				branch.salesman,
				area.description,
				salesman.salesman_name
			FROM ".TB_PREF."debtors_master debtor
			INNER JOIN ".TB_PREF."cust_branch branch ON debtor.debtor_no=branch.debtor_no
			INNER JOIN ".TB_PREF."sales_types pricelist	ON debtor.sales_type=pricelist.id
			INNER JOIN ".TB_PREF."areas area ON branch.area = area.area_code
			INNER JOIN ".TB_PREF."salesman salesman	ON branch.salesman=salesman.salesman_code
			WHERE debtor.inactive = 0";
		if ($area != 0) {
			if ($salesid != 0)
				$sql .= " AND salesman.salesman_code=".db_escape($salesid)."
					AND area.area_code=".db_escape($area);
			else
				$sql .= " AND area.area_code=".db_escape($area);
		}
		elseif ($salesid != 0)
			$sql .= " AND salesman.salesman_code=".db_escape($salesid);
		$sql .= " ORDER BY description,
				salesman.salesman_name,
				debtor.debtor_no,
				branch.branch_code";

		return db_query($sql, 'No transactions were returned');
	}


	/** Contacts for branch. */
	public static function get_contacts_for_branch($branch) {
		$sql = "SELECT p.*, r.action, r.type, CONCAT(r.type,'.',r.action) as ext_type
			FROM ".TB_PREF."crm_persons p,"
				.TB_PREF."crm_contacts r
			WHERE r.person_id=p.id AND r.type='cust_branch'
				AND r.entity_id=".db_escape($branch);
		$res = db_query($sql, "can't retrieve branch contacts");
		$results = array();
		while($contact = db_fetch($res))
			$results[] = $contact;
		return $results;
	}


	/** Customer details report turnover. */
	public static function get_customer_details_report_turnover($debtorno, $branchcode, $date) {
		$date = date2sql($date);

		$sql = "SELECT SUM((ov_amount+ov_freight+ov_discount)*rate) AS Turnover
			FROM ".TB_PREF."debtor_trans
			WHERE debtor_no=".db_escape($debtorno)."
			AND branch_code=".db_escape($branchcode)."
			AND (type=".ST_SALESINVOICE." OR type=".ST_CUSTCREDIT.")
			AND tran_date >=".db_escape($date);

		$result = db_query($sql, 'No transactions were returned');

		$row = db_fetch_row($result);
		return $row[0];
	}


	/** Sales order status report rows. */
	public static function get_sales_order_status_report_rows($from, $to, $category=0, $location=null, $backorder=0) {
		$fromdate = date2sql($from);
		$todate = date2sql($to);

		$sql= "SELECT sorder.order_no,
				sorder.debtor_no,
				sorder.branch_code,
				sorder.customer_ref,
				sorder.ord_date,
				sorder.from_stk_loc,
				sorder.delivery_date,
				sorder.total,
				line.stk_code,
				item.description,
				item.units,
				line.quantity,
				line.qty_sent
				FROM ".TB_PREF."sales_orders sorder
					INNER JOIN ".TB_PREF."sales_order_details line
						ON sorder.order_no = line.order_no
						AND sorder.trans_type = line.trans_type
						AND sorder.trans_type = ".ST_SALESORDER."
					INNER JOIN ".TB_PREF."stock_master item
						ON line.stk_code = item.stock_id
				WHERE sorder.ord_date >=".db_escape($fromdate)."
					AND sorder.ord_date <=".db_escape($todate);
		if ($category > 0)
			$sql .= " AND item.category_id=".db_escape($category);
		if ($location != null)
			$sql .= " AND sorder.from_stk_loc=".db_escape($location);
		if ($backorder)
			$sql .= " AND line.quantity - line.qty_sent > 0";
		$sql .= " ORDER BY sorder.order_no";

		return db_query($sql, 'Error getting order details');
	}


	/** Salesperson report transactions. */
	public static function get_salesperson_report_transactions($from, $to) {

		$sql = "SELECT DISTINCT trans.*,
				ov_amount+ov_discount AS InvoiceTotal,
				cust.name AS DebtorName,
				cust.curr_code,
				branch.br_name,
				sorder.customer_ref,
				salesman.*
			FROM ".TB_PREF."debtor_trans trans,
				 ".TB_PREF."debtors_master cust,
				 ".TB_PREF."sales_orders sorder,
				 ".TB_PREF."cust_branch branch,
				".TB_PREF."salesman salesman
			WHERE sorder.order_no=trans.order_
				AND sorder.branch_code=branch.branch_code
				AND sorder.trans_type = ".ST_SALESORDER."
				AND sorder.salesman_code=salesman.salesman_code
				AND trans.debtor_no=cust.debtor_no
				AND (trans.type=".ST_SALESINVOICE." OR trans.type=".ST_CUSTCREDIT.")
				AND trans.tran_date>='".date2sql($from)."'
				AND trans.tran_date<='".date2sql($to)."'
			ORDER BY salesman.salesman_code, trans.tran_date";

		return db_query($sql, 'Error getting salesman transaction details');
	}


	/** Invoice report range. */
	public static function get_invoice_report_range($from, $to, $currency=false) {
		global $SysPrefs;

		$ref = ($SysPrefs->print_invoice_no() == 1 ? 'trans_no' : 'reference');

		$sql = "SELECT trans.trans_no, trans.reference FROM ".TB_PREF."debtor_trans trans LEFT JOIN ".TB_PREF."voided voided ON trans.type=voided.type AND trans.trans_no=voided.id";

		if ($currency !== false)
			$sql .= " LEFT JOIN ".TB_PREF."debtors_master cust ON trans.debtor_no=cust.debtor_no";

		$sql .= " WHERE trans.type=".ST_SALESINVOICE
			." AND ISNULL(voided.id)"
			." AND trans.trans_no BETWEEN ".db_escape($from)." AND ".db_escape($to);

		if ($currency !== false)
			$sql .= " AND cust.curr_code=".db_escape($currency);

		$sql .= " ORDER BY trans.tran_date, trans.".$ref;

		return db_query($sql, 'Could not retrieve invoice range');
	}


	/** Bank account by name. */
	public static function get_bank_account_by_name($name) {
	    $sql = "SELECT * FROM ".TB_PREF."bank_accounts WHERE bank_name = ".db_escape($name);
	    $result = db_query($sql, "could not retrieve bank account");
	    $row = db_fetch($result);
	    return $row ? $row : false;
	}


	/** Customer statement report transactions. */
	public static function get_customer_statement_report_transactions($debtorno, $date, $show_also_allocated) {
		$sql = "SELECT trans.type,
			trans.trans_no,
			trans.order_,
			trans.reference,
			trans.tran_date,
			trans.due_date,
			IF(prep_amount, prep_amount, ov_amount + ov_gst + ov_freight + ov_freight_tax + ov_discount) AS TotalAmount,
			alloc AS Allocated,
			((trans.type = ".ST_SALESINVOICE.") AND due_date < ".db_escape($date).") AS OverDue
			FROM ".TB_PREF."debtor_trans trans
			LEFT JOIN ".TB_PREF."voided as v
				ON trans.trans_no=v.id AND trans.type=v.type
			WHERE tran_date <= ".db_escape($date)." AND debtor_no = ".db_escape($debtorno)."
				AND trans.type <> ".ST_CUSTDELIVERY." AND ISNULL(v.date_)
				AND ABS(ABS(ov_amount) + ov_gst + ov_freight + ov_freight_tax + ov_discount) > ". FLOAT_COMP_DELTA;

		if (!$show_also_allocated)
			$sql .= " AND ABS(IF(prep_amount, prep_amount, ABS(ov_amount) + ov_gst + ov_freight + ov_freight_tax + ov_discount) - alloc) > ". FLOAT_COMP_DELTA;
		$sql .= " ORDER BY tran_date";

		return db_query($sql, 'No transactions were returned');
	}


	/** Read addressing and currency information for customer statements. */
	public static function get_customer_statement_report_customers($customer)
	{
		$sql = "SELECT debtor_no, name AS DebtorName, address, tax_id, curr_code, curdate() AS tran_date FROM ".TB_PREF."debtors_master";
		if ($customer != ALL_TEXT)
			$sql .= " WHERE debtor_no = ".db_escape($customer);
		else
			$sql .= " ORDER by name";
		return db_query($sql, 'The customers could not be retrieved');
	}


	/** Customer receipt report row. */
	public static function get_customer_receipt_report_row($type, $trans_no) {
		$sql = "SELECT trans.*,
					(trans.ov_amount + trans.ov_gst + trans.ov_freight + trans.ov_freight_tax) AS Total,
					trans.ov_discount,
					debtor.name AS DebtorName,
					debtor.debtor_ref,
					debtor.curr_code,
					debtor.payment_terms,
					debtor.tax_id AS tax_id,
					debtor.address
					FROM ".TB_PREF."debtor_trans trans,"
						.TB_PREF."debtors_master debtor
					WHERE trans.debtor_no = debtor.debtor_no
					AND trans.type = ".db_escape($type)."
					AND trans.trans_no = ".db_escape($trans_no);
		$result = db_query($sql, 'The remittance cannot be retrieved');
		if (db_num_rows($result) == 0)
			return false;
		return db_fetch($result);
	}


	/** Sales tax report transactions. */
	public static function get_sales_tax_report_transactions($from, $to, $tax_id) {
		$fromdate = date2sql($from);
		$todate = date2sql($to);

		$sql = "SELECT d.debtor_no, d.name AS cust_name, d.tax_id, dt.type, dt.trans_no,
				CASE WHEN dt.type=".ST_CUSTCREDIT." THEN (ov_amount+ov_freight+ov_discount)*-1
				ELSE (ov_amount+ov_freight+ov_discount) END *dt.rate AS total
			FROM ".TB_PREF."debtor_trans dt
				LEFT JOIN ".TB_PREF."debtors_master d ON d.debtor_no=dt.debtor_no
			WHERE (dt.type=".ST_SALESINVOICE." OR dt.type=".ST_CUSTCREDIT.") ";
		if ($tax_id)
			$sql .= "AND tax_id<>'' ";
		$sql .= "AND dt.tran_date >=".db_escape($fromdate)." AND dt.tran_date<=".db_escape($todate)."
			ORDER BY d.debtor_no";
		return db_query($sql, 'No transactions were returned');
	}


	/** Sales tax report totals. */
	public static function get_sales_tax_report_totals($type, $trans_no) {
		$sql = "SELECT included_in_price, SUM(CASE WHEN trans_type=".ST_CUSTCREDIT." THEN -amount ELSE amount END * ex_rate) AS tax
			FROM ".TB_PREF."trans_tax_details WHERE trans_type=".(int)$type." AND trans_no=".(int)$trans_no." GROUP BY included_in_price";

		$result = db_query($sql, 'No transactions were returned');

		if ($result !== false)
			return db_fetch($result);

		return null;
	}


	/** Read opening totals for the detailed customer balance report. */
	public static function get_customer_detailed_balance_report_opening($debtorno, $to) {
		if($to)
			$to = date2sql($to);
		$sql = "SELECT SUM(IF(t.type = ".ST_SALESINVOICE." OR (t.type IN (".ST_JOURNAL." , ".ST_BANKPAYMENT.") AND t.ov_amount>0),
	             -abs(IF(t.prep_amount, t.prep_amount, t.ov_amount + t.ov_gst + t.ov_freight + t.ov_freight_tax + t.ov_discount)), 0)) AS charges,";

		$sql .= "SUM(IF(t.type != ".ST_SALESINVOICE." AND NOT(t.type IN (".ST_JOURNAL." , ".ST_BANKPAYMENT.") AND t.ov_amount>0),
	             abs(t.ov_amount + t.ov_gst + t.ov_freight + t.ov_freight_tax + t.ov_discount) * -1, 0)) AS credits,";

	    $sql .= "SUM(IF(t.type != ".ST_SALESINVOICE." AND NOT(t.type IN (".ST_JOURNAL." , ".ST_BANKPAYMENT.")), t.alloc * -1, t.alloc)) AS Allocated,";

		$sql .= "SUM(IF(t.type = ".ST_SALESINVOICE." OR (t.type IN (".ST_JOURNAL." , ".ST_BANKPAYMENT.") AND t.ov_amount>0), 1, -1) *
				(IF(t.prep_amount, t.prep_amount, abs(t.ov_amount + t.ov_gst + t.ov_freight + t.ov_freight_tax + t.ov_discount)) - abs(t.alloc))) AS OutStanding
			FROM ".TB_PREF."debtor_trans t
			WHERE t.debtor_no = ".db_escape($debtorno)
			." AND t.type <> ".ST_CUSTDELIVERY;
		if ($to)
			$sql .= " AND t.tran_date < ".db_escape($to);
		$sql .= " GROUP BY debtor_no";

		$result = db_query($sql, 'No transactions were returned');
		return db_fetch($result);
	}


	/** Read dated transactions, order details and comments for detailed customer balances. */
	public static function get_customer_detailed_balance_report_transactions($debtorno, $from, $to) {
		$from = date2sql($from);
		$to = date2sql($to);

		$sign = "IF(trans.type IN(".implode(',',  array(ST_CUSTCREDIT,ST_CUSTPAYMENT,ST_BANKDEPOSIT))."), -1, 1)";

		$allocated_from =
			"(SELECT trans_type_from as trans_type, trans_no_from as trans_no, date_alloc, sum(amt) amount
			FROM ".TB_PREF."cust_allocations alloc
			WHERE person_id=".db_escape($debtorno)."
			AND date_alloc <= ".db_escape($to)."
			GROUP BY trans_type_from, trans_no_from) alloc_from";
		$allocated_to =
			"(SELECT trans_type_to as trans_type, trans_no_to as trans_no, date_alloc, sum(amt) amount
			FROM ".TB_PREF."cust_allocations alloc
			WHERE person_id=".db_escape($debtorno)."
			AND date_alloc <= ".db_escape($to)."
			GROUP BY trans_type_to, trans_no_to) alloc_to";

		$sql = "SELECT trans.*, comments.memo_,
			".$sign."*IF(trans.prep_amount, trans.prep_amount, trans.ov_amount + trans.ov_gst + trans.ov_freight + trans.ov_freight_tax + trans.ov_discount)
	            AS TotalAmount,
	        ".$sign."*IFNULL(alloc_from.amount, alloc_to.amount) AS Allocated,
			((trans.type = ".ST_SALESINVOICE.")    AND trans.due_date < ".db_escape($to).") AS OverDue
			FROM ".TB_PREF."debtor_trans trans
			LEFT JOIN ".TB_PREF."voided voided ON trans.type=voided.type AND trans.trans_no=voided.id
			LEFT JOIN ".TB_PREF."comments comments ON trans.type=comments.type AND trans.trans_no=comments.id
			LEFT JOIN ".$allocated_from." ON alloc_from.trans_type = trans.type AND alloc_from.trans_no = trans.trans_no
			LEFT JOIN ".$allocated_to." ON alloc_to.trans_type = trans.type AND alloc_to.trans_no = trans.trans_no
			WHERE trans.tran_date >= ".db_escape($from)."
			AND trans.tran_date <= ".db_escape($to)."
			AND trans.debtor_no = ".db_escape($debtorno);
		$sql .= " AND trans.type <> ".ST_CUSTDELIVERY;
		$sql .= " AND ISNULL(voided.id)
			ORDER BY trans.tran_date ";

		return db_query($sql, 'No transactions were returned');
	}


	/** Customer balance report order reference. */
	public static function get_customer_balance_report_order_reference($order_number) {

		$sql = "SELECT customer_ref FROM ".TB_PREF."sales_orders WHERE order_no = ".db_escape($order_number)." AND trans_type=".ST_SALESORDER;

		$result = db_query($sql, 'No Transcation were returned');

		$val = db_fetch($result);

		return $val['customer_ref'];
	}


	/** Select customers for detailed balances by customer, salesperson and area. */
	public static function get_customer_detailed_balance_report_customers($fromcust, $folk, $area)
	{
		$sql = "SELECT d.debtor_no, name, curr_code, d.inactive FROM ".TB_PREF."debtors_master d
			INNER JOIN ".TB_PREF."cust_branch b
			ON d.debtor_no=b.debtor_no
			INNER JOIN ".TB_PREF."areas a
			ON b.area = a.area_code
			INNER JOIN ".TB_PREF."salesman s
			ON b.salesman=s.salesman_code";
		if ($fromcust != ALL_TEXT )
			$sql .= " WHERE d.debtor_no=".db_escape($fromcust);
		elseif ($area != 0) {
			if ($folk != 0)
				$sql .= " WHERE s.salesman_code=".db_escape($folk)."
					AND a.area_code=".db_escape($area);
			else
				$sql .= " WHERE a.area_code=".db_escape($area);
		}
		elseif ($folk != 0 )
			$sql .= " WHERE s.salesman_code=".db_escape($folk);

		$sql .= " GROUP BY d.debtor_no ORDER BY name";
		return db_query($sql, 'The customers could not be retrieved');
	}
}
