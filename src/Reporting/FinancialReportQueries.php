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

/** Database reads for the Financial reports. */
final class FinancialReportQueries
{
	/** Bank statement report transactions. */
	public static function get_bank_statement_report_transactions($from, $to, $account) {
		$from = date2sql($from);
		$to = date2sql($to);
		$sql = "SELECT * FROM ".TB_PREF."bank_trans
			WHERE bank_act = ".db_escape($account)."
			AND trans_date >= ".db_escape($from)."
			AND trans_date <= ".db_escape($to)."
			ORDER BY trans_date, id";

		return db_query($sql, "The transactions for '$account' could not be retrieved");
	}


	/** Read the selected bank accounts and statement headings. */
	public static function get_bank_statement_report_accounts($acc)
	{
		$sql = "SELECT id, bank_account_name, bank_curr_code, bank_account_number FROM ".TB_PREF."bank_accounts";
		if ($acc !== ALL_TEXT)
			$sql .= " WHERE id = ".db_escape($acc);
		return db_query($sql, 'could not retreive bank accounts');
	}


	/** Bank reconciliation report transactions. */
	public static function get_bank_reconciliation_report_transactions($from, $to, $account) {
		$from = date2sql($from);
		$to = date2sql($to);
		$sql = "SELECT trans.*, com.memo_
				FROM "
					.TB_PREF."bank_trans trans
					LEFT JOIN ".TB_PREF."comments com ON trans.type = com.type AND trans.trans_no = com.id
			WHERE trans.bank_act = ".db_escape($account)."
			AND trans_date >= ".db_escape($from)."
			AND trans_date <= ".db_escape($to)."
			AND trans.amount <> 0
			ORDER BY trans_date,trans.id";

		return db_query($sql, "The transactions for '$account' could not be retrieved");
	}


	/** Read reconciled and book balances through the report date. */
	public static function get_bank_reconciliation_report_balance($account_id, $to)
	{
		$date = date2sql($to);
		$sql = "SELECT SUM(IF(reconciled<=".db_escape($date)." AND reconciled !='0000-00-00', amount, 0)) as reconciled,
				 SUM(amount) as books_total
			FROM ".TB_PREF."bank_trans trans
			WHERE bank_act=".db_escape($account_id)."
			AND trans_date <= ".db_escape($date);
		return db_query($sql, 'Cannot retrieve reconciliation data');
	}


	/** Annual expense report periods. */
	public static function get_annual_expense_report_periods($yr, $mo, $account, $dimension, $dimension2, $thousands) {
		$date13 = date('Y-m-d',mktime(0,0,0,$mo+1,1,$yr));
		$date12 = date('Y-m-d',mktime(0,0,0,$mo,1,$yr));
		$date11 = date('Y-m-d',mktime(0,0,0,$mo-1,1,$yr));
		$date10 = date('Y-m-d',mktime(0,0,0,$mo-2,1,$yr));
		$date09 = date('Y-m-d',mktime(0,0,0,$mo-3,1,$yr));
		$date08 = date('Y-m-d',mktime(0,0,0,$mo-4,1,$yr));
		$date07 = date('Y-m-d',mktime(0,0,0,$mo-5,1,$yr));
		$date06 = date('Y-m-d',mktime(0,0,0,$mo-6,1,$yr));
		$date05 = date('Y-m-d',mktime(0,0,0,$mo-7,1,$yr));
		$date04 = date('Y-m-d',mktime(0,0,0,$mo-8,1,$yr));
		$date03 = date('Y-m-d',mktime(0,0,0,$mo-9,1,$yr));
		$date02 = date('Y-m-d',mktime(0,0,0,$mo-10,1,$yr));
		$date01 = date('Y-m-d',mktime(0,0,0,$mo-11,1,$yr));

		$sql = "SELECT SUM(CASE WHEN tran_date >= ".db_escape($date01)." AND tran_date < ".db_escape($date02)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per01,
			SUM(CASE WHEN tran_date >= ".db_escape($date02)." AND tran_date < ".db_escape($date03)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per02,
			SUM(CASE WHEN tran_date >= ".db_escape($date03)." AND tran_date < ".db_escape($date04)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per03,
			SUM(CASE WHEN tran_date >= ".db_escape($date04)." AND tran_date < ".db_escape($date05)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per04,
			SUM(CASE WHEN tran_date >= ".db_escape($date05)." AND tran_date < ".db_escape($date06)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per05,
			SUM(CASE WHEN tran_date >= ".db_escape($date06)." AND tran_date < ".db_escape($date07)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per06,
			SUM(CASE WHEN tran_date >= ".db_escape($date07)." AND tran_date < ".db_escape($date08)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per07,
			SUM(CASE WHEN tran_date >= ".db_escape($date08)." AND tran_date < ".db_escape($date09)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per08,
			SUM(CASE WHEN tran_date >= ".db_escape($date09)." AND tran_date < ".db_escape($date10)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per09,
			SUM(CASE WHEN tran_date >= ".db_escape($date10)." AND tran_date < ".db_escape($date11)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per10,
			SUM(CASE WHEN tran_date >= ".db_escape($date11)." AND tran_date < ".db_escape($date12)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per11,
			SUM(CASE WHEN tran_date >= ".db_escape($date12)." AND tran_date < ".db_escape($date13)." THEN amount / ".(int)$thousands." ELSE 0 END) AS per12,
			SUM(CASE WHEN tran_date >= ".db_escape($date01)." AND tran_date < ".db_escape($date13)." THEN amount / {$thousands} ELSE 0 END) AS pertotal
			FROM ".TB_PREF."gl_trans
			WHERE account=".db_escape($account);
		if ($dimension != 0)
			$sql .= " AND dimension_id = ".($dimension<0?0:db_escape($dimension));
		if ($dimension2 != 0)
			$sql .= " AND dimension2_id = ".($dimension2<0?0:db_escape($dimension2));

		$result = db_query($sql, 'Transactions for account $account could not be calculated');

		return db_fetch($result);
	}


	/** Read the fiscal year limits and end month for the expense report. */
	public static function get_annual_expense_report_year($year)
	{
		$sql = "SELECT begin, end, YEAR(end) AS yr, MONTH(end) AS mo FROM ".TB_PREF."fiscal_year WHERE id=".db_escape($year);
		$result = db_query($sql, 'could not get fiscal year');
		return db_fetch($result);
	}


	/** Tax report transactions. */
	public static function get_tax_report_transactions($from, $to) {
		$fromdate = date2sql($from);
		$todate = date2sql($to);

		$sql = "SELECT tt.name as taxname, taxrec.*, taxrec.amount*ex_rate AS amount,
					taxrec.net_amount*ex_rate AS net_amount,
					IF(taxrec.trans_type=".ST_BANKPAYMENT." OR taxrec.trans_type=".ST_BANKDEPOSIT.",
						IF(gl.person_type_id<>".PT_MISC.", gl.memo_, gl.person_id),
						IF(ISNULL(supp.supp_name), debt.name, supp.supp_name)) as name,
					branch.br_name
			FROM ".TB_PREF."trans_tax_details taxrec
			LEFT JOIN ".TB_PREF."tax_types tt
				ON taxrec.tax_type_id=tt.id
			LEFT JOIN ".TB_PREF."gl_trans gl
				ON taxrec.trans_type=gl.type AND taxrec.trans_no=gl.type_no AND gl.amount<>0 AND
				gl.amount=taxrec.amount AND
				(tt.purchasing_gl_code=gl.account OR tt.sales_gl_code=gl.account)
			LEFT JOIN ".TB_PREF."supp_trans strans
				ON taxrec.trans_no=strans.trans_no AND taxrec.trans_type=strans.type
			LEFT JOIN ".TB_PREF."suppliers as supp ON strans.supplier_id=supp.supplier_id
			LEFT JOIN ".TB_PREF."debtor_trans dtrans
				ON taxrec.trans_no=dtrans.trans_no AND taxrec.trans_type=dtrans.type
			LEFT JOIN ".TB_PREF."debtors_master as debt ON dtrans.debtor_no=debt.debtor_no
			LEFT JOIN ".TB_PREF."cust_branch as branch ON dtrans.branch_code=branch.branch_code
			WHERE (taxrec.amount <> 0 OR taxrec.net_amount <> 0)
				AND !ISNULL(taxrec.reg_type)
				AND taxrec.tran_date >= ".db_escape($fromdate)."
				AND taxrec.tran_date <= ".db_escape($todate)."
			ORDER BY taxrec.trans_type, taxrec.tran_date, taxrec.trans_no, taxrec.ex_rate";

		return db_query($sql, 'No transactions were returned');
	}


	/** Tax report types. */
	public static function get_tax_report_types() {
		$sql = "SELECT * FROM ".TB_PREF."tax_types ORDER BY id";
		return db_query($sql, 'No transactions were returned');
	}


	/** Tax report type. */
	public static function get_tax_report_type($id) {
		$sql = "SELECT * FROM ".TB_PREF."tax_types WHERE id=".(int)$id;
		$result = db_query($sql, 'No transactions were returned');
		return db_fetch($result);
	}


	/** Audit trail report transactions. */
	public static function get_audit_trail_report_transactions($from, $to, $type, $user) {
		$fromdate = date2sql($from).' 00:00:00';
		$todate = date2sql($to).' 23:59.59';

		$sql = "SELECT a.*,
			SUM(IF(ISNULL(g.amount), NULL, IF(g.amount > 0, g.amount, 0))) AS amount,
			u.login_id,
			UNIX_TIMESTAMP(a.stamp) as unix_stamp
			FROM ".TB_PREF."audit_trail AS a JOIN ".TB_PREF."users AS u
			LEFT JOIN ".TB_PREF."gl_trans AS g ON (g.type_no=a.trans_no
				AND g.type=a.type)
			WHERE a.user = u.id ";
		if ($type != -1)
			$sql .= "AND a.type=".(int)$type." ";
		if ($user != -1)
			$sql .= "AND a.user=".db_escape($user)." ";
		$sql .= "AND a.stamp >= ".db_escape($fromdate)."
				AND a.stamp <= ".db_escape($todate)."
			GROUP BY a.trans_no,a.gl_seq,a.stamp
			ORDER BY a.stamp,a.gl_seq";
		return db_query($sql, 'No transactions were returned');
	}
}
