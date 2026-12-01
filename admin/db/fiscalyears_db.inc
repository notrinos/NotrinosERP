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
require_once($path_to_root.'/includes/ui/items_cart.inc');
require_once($path_to_root.'/admin/db/fiscal_years_entity.inc');
require_once($path_to_root.'/tracking/includes/tracking_retention_authority.inc');
require_once($path_to_root.'/tracking/includes/tracking_archive_retention.inc');

/**
 * Validate that a stored unique_name resolves safely within the attachments directory.
 * Returns the resolved absolute path on success, or false if the path is unsafe.
 * This is a standalone helper for db-level functions that need to safely unlink
 * attachment files without including the full UI attachment class.
 *
 * @param string $unique_name The stored attachment filename.
 * @return string|false The resolved safe absolute path, or false if the path is unsafe.
 */
function _safe_attach_file_path($unique_name) {
	if ($unique_name === '' || $unique_name === null) {
		return false;
	}
	// Reject any path separators, null bytes, or parent directory traversal sequences.
	if (strpbrk($unique_name, "\\/\0") !== false || strpos($unique_name, '..') !== false) {
		return false;
	}
	$attach_dir = company_path() . '/attachments';
	$full_path = realpath($attach_dir . '/' . $unique_name);
	if ($full_path === false) {
		return false;
	}
	$real_attach_dir = realpath($attach_dir);
	if ($real_attach_dir === false) {
		return false;
	}
	// Ensure the resolved path is strictly within the attachments directory.
	if (strpos($full_path, $real_attach_dir . DIRECTORY_SEPARATOR) !== 0) {
		return false;
	}
	return $full_path;
}

// fiscal year CRUD has been migrated to fiscal_year_entity class
//    ::find()         → replaces get_fiscalyear()
//    ::all_db_resource() → replaces get_all_fiscalyears()
//    ::create()        → replaces add_fiscalyear()
//    ::modify()        → replaces update_fiscalyear()
//    ::remove()        → replaces delete_fiscalyear()
// See admin/db/fiscal_years_entity.inc

function get_current_fiscalyear() {
	$year = get_company_pref('f_year');

	$sql = "SELECT * FROM ".TB_PREF."fiscal_year WHERE id=".db_escape($year);

	$result = db_query($sql, 'could not get current fiscal year');

	return db_fetch($result);
}


function is_date_in_fiscalyears($date, $closed=true) {
	$date = date2sql($date);
	$sql = "SELECT * FROM ".TB_PREF."fiscal_year WHERE ".db_escape($date)." >= begin AND ".db_escape($date)." <= end";
	if (!$closed)
		$sql .= " AND closed=0";
	$result = db_query($sql, 'could not get all fiscal years');
	return db_fetch($result) !== false;
}

function get_fiscalyear_begin_for_date($date) {
	$date = date2sql($date);
	$sql = "SELECT begin FROM ".TB_PREF."fiscal_year WHERE ".db_escape($date)." >= begin AND ".db_escape($date)." <= end";
	$result = db_query($sql, 'could not get begin date of the fiscal year');
	$row = db_fetch_row($result);
	if ($row != false)
		return sql2date($row[0]);
	else
		return begin_fiscalyear();
}

function check_begin_end_date($date1, $date2) {
	$sql = "SELECT MAX(end), MIN(begin) FROM ".TB_PREF."fiscal_year";
	$result = db_query($sql, 'could not retrieve last fiscal years');
	$row = db_fetch_row($result);
	if ($row[0] === null)
		return true;
	$max = add_days(sql2date($row[0]), 1);
	$min = add_days(sql2date($row[1]), -1);
	return ($max === $date1 || $min === $date2);
}

function next_begin_date() {
	$sql = "SELECT MAX(end) FROM ".TB_PREF."fiscal_year";
	$result = db_query($sql, 'could not retrieve last fiscal years');
	$row = db_fetch_row($result);
	if ($row[0] === null)
		return false;
	return add_days(sql2date($row[0]), 1);
}

function check_years_before($date, $closed=false) {
	$date = date2sql($date);
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."fiscal_year WHERE begin < ".db_escape($date);
	if (!$closed)
		$sql .= " AND closed=0";

	$result = db_query($sql, 'could not check fiscal years before');
	$row = db_fetch_row($result);
	return ($row[0] > 0);
}

//---------------------------------------------------------------------------------------------

function close_year($year) {
	global $Refs;

	$co = get_company_prefs();
	if (chart_master_entity::find($co['retained_earnings_act']) === null || chart_master_entity::find($co['profit_loss_year_act']) === null) {
		display_error(_('The Retained Earnings Account or the Profit and Loss Year Account has not been set in System and General GL Setup'));
		return false;
	}
	if (!is_account_balancesheet($co['retained_earnings_act']) || is_account_balancesheet($co['profit_loss_year_act'])) {
		display_error(_('The Retained Earnings Account should be a Balance Account or the Profit and Loss Year Account should be an Expense Account (preferred the last one in the Expense Class)'));
		return false;
	}

	begin_transaction();

	$myrow = fiscal_year_entity::find($year);
	$to = $myrow['end'];
	// retrieve total balances from balance sheet accounts
	$sql = "SELECT SUM(amount) FROM ".TB_PREF."gl_trans INNER JOIN ".TB_PREF."chart_master ON account=account_code INNER JOIN ".TB_PREF."chart_types ON account_type=id INNER JOIN ".TB_PREF."chart_class ON class_id=cid WHERE ctype>=".CL_ASSETS." AND ctype <=".CL_EQUITY." AND tran_date <= ".db_escape($to);
	$result = db_query($sql, 'The total balance could not be calculated');

	$row = db_fetch_row($result);
	$balance = round2($row[0], user_price_dec());

	$to = sql2date($to);

	if ($balance != 0.0) {
		$cart = new items_cart(ST_JOURNAL);
		$cart->reference = $Refs->get_next(ST_JOURNAL, null, $to);
		$cart->tran_date = $cart->doc_date = $cart->event_date = $to;

		$cart->add_gl_item($co['retained_earnings_act'], 0, 0, -$balance, _('Closing Year'), '', 0);
		$cart->add_gl_item($co['profit_loss_year_act'], 0, 0, $balance, _('Closing Year'), '', 0);
		$cart->memo_ = _('Closing Year');
		write_journal_entries($cart);
	}
	close_transactions($to);

	commit_transaction();
	return true;
}

function open_year($year) {
	$myrow = fiscal_year_entity::find($year);
	$from = sql2date($myrow['begin']);

	begin_transaction();
	close_transactions(add_days($from, -1));
	commit_transaction();
}

//---------------------------------------------------------------------------------------------
function delete_attachments_and_comments($type_no, $trans_no) {
	// B07: a Dimension's own identity-bound evidence is never removed by a purge.
	if ((int)$type_no === (int)ST_DIMENSION)
		return;
	
	$sql = "SELECT * FROM ".TB_PREF."attachments WHERE type_no = ".(int)$type_no." AND trans_no = ".(int)$trans_no;
	$result = db_query($sql, 'Could not retrieve attachments');
	$delflag = false;
	while ($row = db_fetch($result)) {
		$delflag = true;
		// Validate stored unique_name before unlinking to prevent path traversal.
		if ($row['unique_name']) {
			$safe_path = _safe_attach_file_path($row['unique_name']);
			if ($safe_path !== false && file_exists($safe_path))
				unlink($safe_path);
		}
	}
	if ($delflag) {
		$sql = "DELETE FROM ".TB_PREF."attachments WHERE  type_no = ".(int)$type_no." AND trans_no = ".(int)$trans_no;
		db_query($sql, "Could not delete attachment");
	}	
	$sql = "DELETE FROM ".TB_PREF."comments WHERE  type = ".(int)$type_no." AND id = ".(int)$trans_no;
	db_query($sql, "Could not delete comments");
	$sql = "DELETE FROM ".TB_PREF."refs WHERE  type = ".(int)$type_no." AND id = ".(int)$trans_no;
	db_query($sql, 'Could not delete refs');
}	

//---------------------------------------------------------------------------------------------
/**
 * Purge a closed fiscal year into opening balances.
 *
 * B07: the purge destroys and rewrites history, so it is admitted only when no
 * destroyed row retains a Dimension reference (native scalar, retained
 * custom_data, or evidence that cannot be verified). The check runs twice: early
 * and lock-free, so a refused purge makes no backup, then again under shared
 * locks inside the purge transaction, before the first change. A Dimension's own
 * evidence (audit rows, comments, references) is never purged.
 *
 * ARC-001: the purge also needs retained lineage and payroll history to be clear of the purged range, and a
 * security backup that is proven retrievable without restore and equal to the live ledger and budget history
 * before the transaction starts.
 *
 * @param int $selected_id Fiscal year identity
 * @return bool False when the purge was refused; true when it ran
 */
function delete_this_fiscalyear($selected_id) {
	global $db_connections;

	$early = fiscal_year_entity::find($selected_id);
	if (!$early || !dimension_retention_purge_admit($early['end'], false))
		return false;
	// ARC-001: retained lineage and payroll history must not refer to the purged range.
	if (!dimension_archive_protected_admit($early['end'], false))
		return false;
	$archive_directory = dimension_archive_backup_directory();
	if ($archive_directory === false) {
		display_error(_('This fiscal year cannot be deleted because the company backup directory is not available. Nothing was changed.'));
		return false;
	}
	$archive_file = db_backup($db_connections[user_company()], 'no', 'Security backup before Fiscal Year Removal', $archive_directory);
	// ARC-001: the purge needs a backup whose original ledger and budget history is retrievable without restore.
	if (!dimension_archive_admit_backup($archive_file, $early['end'], $db_connections[user_company()]['tbpref']))
		return false;
	begin_transaction();
	$ref = _('Open Balance');
	$myrow = fiscal_year_entity::find($selected_id);
	$to = $myrow['end'];
	if (!dimension_retention_purge_admit($to, true)) {
		cancel_transaction();
		return false;
	}
	if (!dimension_archive_protected_admit($to, true)) {
		cancel_transaction();
		return false;
	}
	$sql = "SELECT order_no, trans_type FROM ".TB_PREF."sales_orders WHERE ord_date <= ".db_escape($to)." AND type <> 1"; // don't take the templates
	$result = db_query($sql, 'Could not retrieve sales orders');
	while ($row = db_fetch($result)) {
		$sql = "SELECT SUM(qty_sent), SUM(quantity) FROM ".TB_PREF."sales_order_details WHERE order_no = ".(int)$row['order_no']." AND trans_type = ".(int)$row['trans_type'];
		$res = db_query($sql, 'Could not retrieve sales order details');
		$row2 = db_fetch_row($res);
		if ($row2[0] == $row2[1]) {
			$sql = "DELETE FROM ".TB_PREF."sales_order_details WHERE order_no = ".(int)$row['order_no']." AND trans_type = ".(int)$row['trans_type'];
			db_query($sql, 'Could not delete sales order details');
			$sql = "DELETE FROM ".TB_PREF."sales_orders WHERE order_no = ".(int)$row['order_no']." AND trans_type = ".(int)$row['trans_type'];
			db_query($sql, 'Could not delete sales order');
			delete_attachments_and_comments($row['trans_type'], $row['order_no']);
		}
	}
	$sql = "SELECT order_no FROM ".TB_PREF."purch_orders WHERE ord_date <= ".db_escape($to);
	$result = db_query($sql, 'Could not retrieve purchase orders');
	while ($row = db_fetch($result)) {
		$sql = "SELECT SUM(quantity_ordered), SUM(quantity_received) FROM ".TB_PREF."purch_order_details WHERE order_no = ".(int)$row['order_no'];
		$res = db_query($sql, 'Could not retrieve purchase order details');
		$row2 = db_fetch_row($res);
		if ($row2[0] == $row2[1]) {
			$sql = "DELETE FROM ".TB_PREF."purch_order_details WHERE order_no = ".(int)$row['order_no'];
			db_query($sql, 'Could not delete purchase order details');
			$sql = "DELETE FROM ".TB_PREF."purch_orders WHERE order_no = ".(int)$row['order_no'];
			db_query($sql, 'Could not delete purchase order');
			delete_attachments_and_comments(ST_PURCHORDER, $row['order_no']);
		}
	}
	$sql = "SELECT id FROM ".TB_PREF."grn_batch WHERE delivery_date <= ".db_escape($to);
	$result = db_query($sql, 'Could not retrieve grn batch');
	while ($row = db_fetch($result)) {
		$sql = "DELETE FROM ".TB_PREF."grn_items WHERE grn_batch_id = ".(int)$row['id'];
		db_query($sql, 'Could not delete grn items');
		$sql = "DELETE FROM ".TB_PREF."grn_batch WHERE id = ".(int)$row['id'];
		db_query($sql, 'Could not delete grn batch');
		delete_attachments_and_comments(25, $row['id']);
	}
	$sql = "SELECT trans_no, type FROM ".TB_PREF."debtor_trans WHERE tran_date <= ".db_escape($to)." AND (ov_amount + ov_gst + ov_freight + ov_freight_tax + ov_discount) = (SELECT SUM(amt) FROM ".TB_PREF."cust_allocations WHERE date_alloc <= ".db_escape($to)." AND trans_no = trans_no_to AND type = trans_type_to)";
	$result = db_query($sql, 'Could not retrieve debtor trans');
	while ($row = db_fetch($result)) {
		if ($row['type'] == ST_SALESINVOICE) {
			$deliveries = get_sales_parent_numbers($row['type'], $row['trans_no']);
			foreach ($deliveries as $delivery) {
				$sql = "DELETE FROM ".TB_PREF."debtor_trans_details WHERE debtor_trans_no = ".(int)$delivery." AND debtor_trans_type = ".ST_CUSTDELIVERY;
				db_query($sql, 'Could not delete debtor trans details');
				$sql = "DELETE FROM ".TB_PREF."debtor_trans WHERE trans_no = ".(int)$delivery." AND type = ".ST_CUSTDELIVERY;
				db_query($sql, 'Could not delete debtor trans');
				delete_attachments_and_comments(ST_CUSTDELIVERY, $delivery);
			}		
		}	
		$sql = "DELETE FROM ".TB_PREF."cust_allocations WHERE trans_no_from = ".(int)$row['trans_no']." AND trans_type_from = ".(int)$row['type'];
		db_query($sql, 'Could not delete cust allocations');
		$sql = "DELETE FROM ".TB_PREF."debtor_trans_details WHERE debtor_trans_no = ".(int)$row['trans_no']." AND debtor_trans_type = ".(int)$row['type'];
		db_query($sql, 'Could not delete debtor trans details');
		$sql = "DELETE FROM ".TB_PREF."debtor_trans WHERE trans_no = ".(int)$row['trans_no']." AND type = ".(int)$row['type'];
		db_query($sql, 'Could not delete debtor trans');
		delete_attachments_and_comments($row['type'], $row['trans_no']);
	}
	$sql = "SELECT trans_no, type FROM ".TB_PREF."supp_trans WHERE tran_date <= ".db_escape($to)." AND ABS(ov_amount + ov_gst + ov_discount) = (SELECT ABS(SUM(amt)) FROM ".TB_PREF."supp_allocations WHERE date_alloc <= ".db_escape($to)." AND trans_no = trans_no_to AND type = trans_type_to)";
	$result = db_query($sql, 'Could not retrieve supp trans');
	while ($row = db_fetch($result)) {
		$sql = "DELETE FROM ".TB_PREF."supp_allocations WHERE trans_no_from = ".(int)$row['trans_no']." AND trans_type_from = ".(int)$row['type'];
		db_query($sql, 'Could not delete supp allocations');
		$sql = "DELETE FROM ".TB_PREF."supp_invoice_items WHERE supp_trans_no = ".(int)$row['trans_no']." AND supp_trans_type = ".(int)$row['type'];
		db_query($sql, 'Could not delete supp invoice items');
		$sql = "DELETE FROM ".TB_PREF."supp_trans WHERE trans_no = ".(int)$row['trans_no']." AND type = ".(int)$row['type'];
		db_query($sql, 'Could not delete supp trans');
		delete_attachments_and_comments($row['type'], $row['trans_no']);
	}
	$sql = "SELECT id FROM ".TB_PREF."workorders WHERE released_date <= ".db_escape($to)." AND closed=1";
	$result = db_query($sql, 'Could not retrieve workorders');
	while ($row = db_fetch($result)) {
		$sql = "SELECT issue_no FROM ".TB_PREF."wo_issues WHERE workorder_id = ".(int)$row['id']; 
		$res = db_query($sql, 'Could not retrieve wo issues');
		while ($row2 = db_fetch_row($res)) {
			$sql = "DELETE FROM ".TB_PREF."wo_issue_items WHERE issue_id = ".(int)$row2[0];
			db_query($sql, 'Could not delete wo issue items');
			$sql = "DELETE FROM ".TB_PREF."wo_issues WHERE workorder_id = ".(int)$row2[0];
			db_query($sql, 'Could not delete wo issues');
			delete_attachments_and_comments(ST_MANUISSUE, $row2[0]);
		}		
		$sql = "DELETE FROM ".TB_PREF."wo_manufacture WHERE workorder_id = ".(int)$row['id'];
		db_query($sql, 'Could not delete wo manufacture');
		$sql = "DELETE FROM ".TB_PREF."wo_requirements WHERE workorder_id = ".(int)$row['id'];
		db_query($sql, 'Could not delete wo requirements');
		$sql = "DELETE FROM ".TB_PREF."workorders WHERE id = ".(int)$row['id'];
		db_query($sql, 'Could not delete workorders');
		delete_attachments_and_comments(ST_WORKORDER, $row['id']);
	}
	$sql = "SELECT loc_code, stock_id, SUM(qty) AS qty,"
		." SUM(-qty*IF(type=".ST_SUPPRECEIVE." OR type=".ST_SUPPCREDIT.", price, standard_cost)) AS std_cost"
		." FROM ".TB_PREF."stock_moves WHERE tran_date <= ".db_escape($to)." GROUP by loc_code, stock_id";
	$result = db_query($sql, 'Could not retrieve stock moves');
	while ($row = db_fetch($result)) {
		$sql = "DELETE FROM ".TB_PREF."stock_moves WHERE tran_date <= ".db_escape($to)." AND loc_code = ".db_escape($row['loc_code'])." AND stock_id = ".db_escape($row['stock_id']);
		db_query($sql, 'Could not delete stock moves');
		$qty = $row['qty'];
		$std_cost = ($qty == 0 ? 0 : round2($row['std_cost'] / $qty, user_price_dec()));
		$sql = "INSERT INTO ".TB_PREF."stock_moves (stock_id, loc_code, tran_date, reference, qty, standard_cost) VALUES
			(".db_escape($row['stock_id']).", ".db_escape($row['loc_code']).", ".db_escape($to).", ".db_escape($ref).", ".db_escape($qty).", ".db_escape($std_cost).")";   
		db_query($sql, 'Could not insert stock move');
	}		
	$sql = "DELETE FROM ".TB_PREF."voided WHERE date_ <= ".db_escape($to);
	db_query($sql, 'Could not delete voided items');
	$sql = "DELETE FROM ".TB_PREF."trans_tax_details WHERE tran_date <= ".db_escape($to);
	db_query($sql, 'Could not delete trans tax details');
	$sql = "DELETE FROM ".TB_PREF."exchange_rates WHERE date_ <= ".db_escape($to);
	db_query($sql, 'Could not delete exchange rates');
	$sql = "DELETE FROM ".TB_PREF."budget_trans WHERE tran_date <= ".db_escape($to);
	db_query($sql, 'Could not delete budget trans');
	$sql = "SELECT account, SUM(amount) AS amount, person_type_id, person_id FROM "
		.TB_PREF."gl_trans WHERE tran_date <= ".db_escape($to)." GROUP by account, person_type_id, person_id";
	$result = db_query($sql, 'Could not retrieve gl trans');
	$trans_no = get_next_trans_no(ST_JOURNAL);

	$last_account='';
	$new = false;
	$total = 0.0;
	while ($row = db_fetch($result)) {
		if ($last_account != $row['account']) {// deletes all subledgers postings, so do it once for account
			$sql = "DELETE FROM ".TB_PREF."gl_trans WHERE tran_date <= ".db_escape($to)." AND account = ".db_escape($row['account']);
			db_query($sql, 'Could not delete gl trans');
			$last_account = $row['account'];
		}
		if (is_account_balancesheet($row['account']) && $row['amount']) {
			$sql = "INSERT INTO ".TB_PREF."gl_trans (type, type_no, tran_date, account, memo_, amount, person_type_id, person_id) VALUES (".ST_JOURNAL.", ".(int)$trans_no.", ".db_escape($to).", ".db_escape($row['account']).", ".db_escape($ref).", ".db_escape($row['amount']).", "
				.db_escape($row['person_type_id'], true).", ".db_escape($row['person_id'], true).")";
			db_query($sql, 'Could not insert gl trans');
			if ($row['amount'] > 0.0)
				$total += $row['amount'];
			$new = true;
		}
	}
	if ($new) {
		global $Refs;
		$trans_type = ST_JOURNAL;
		$date_ = sql2date($to);
		$reference = $Refs->get_next($trans_type, null, $date_);
		$Refs->save($trans_type, $trans_no, $reference);
		add_journal($trans_type, $trans_no, $total, $date_, get_company_currency(), $reference);
		$Refs->save($trans_type, $trans_no, $reference);
		add_audit_trail($trans_type, $trans_no, $date_);
	}
	$sql = "SELECT bank_act, SUM(amount) AS amount FROM ".TB_PREF."bank_trans WHERE trans_date <= ".db_escape($to)." GROUP BY bank_act";
	$result = db_query($sql, "Could not retrieve bank trans");
	while ($row = db_fetch($result)) {
		$sql = "DELETE FROM ".TB_PREF."bank_trans WHERE trans_date <= ".db_escape($to)." AND bank_act = ".db_escape($row['bank_act']);
		db_query($sql, 'Could not delete bank trans');
		$sql = "INSERT INTO ".TB_PREF."bank_trans (type, trans_no, trans_date, bank_act, ref, amount) VALUES
			(0, 0, ".db_escape($to).", ".db_escape($row['bank_act']).", ".db_escape($ref).", ".db_escape($row['amount']).")";
		db_query($sql, 'Could not insert bank trans');
	}	
	
	$sql = "DELETE FROM ".TB_PREF."audit_trail WHERE gl_date <= ".db_escape($to)." AND type <> ".ST_DIMENSION;
	db_query($sql, 'Could not delete audit trail');

	$sql = "SELECT type, id FROM ".TB_PREF."comments WHERE type != ".ST_SALESQUOTE." AND type != ".ST_SALESORDER." AND type != ".ST_PURCHORDER." AND type != ".ST_DIMENSION;
	$result = db_query($sql, 'Could not retrieve comments');
	while ($row = db_fetch($result)) {
		$sql = "SELECT count(*) FROM ".TB_PREF."gl_trans WHERE type = ".(int)$row['type']." AND type_no = ".(int)$row['id'];
		$res = db_query($sql, 'Could not retrieve gl_trans');
		$row2 = db_fetch_row($res);
		if ($row2[0] == 0) {// if no link, then delete comments
			$sql = "DELETE FROM ".TB_PREF."comments WHERE type = ".(int)$row['type']." AND id = ".(int)$row['id'];
			db_query($sql, 'Could not delete comments');
		}
	}	
	$sql = "SELECT type, id FROM ".TB_PREF."refs WHERE type != ".ST_SALESQUOTE." AND type != ".ST_SALESORDER." AND type != ".ST_PURCHORDER." AND type != ".ST_DIMENSION;
	$result = db_query($sql, 'Could not retrieve refs');
	while ($row = db_fetch($result)) {
		$sql = "SELECT count(*) FROM ".TB_PREF."gl_trans WHERE type = ".(int)$row['type']." AND type_no = ".(int)$row['id'];
		$res = db_query($sql, 'Could not retrieve gl_trans');
		$row2 = db_fetch_row($res);
		if ($row2[0] == 0) {// if no link, then delete refs
			$sql = "DELETE FROM ".TB_PREF."refs WHERE type = ".(int)$row['type']." AND id = ".(int)$row['id'];
			db_query($sql, 'Could not delete refs');
		}
	}	
		
	fiscal_year_entity::remove($selected_id);
	commit_transaction();
	return true;
}


