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

require_once __DIR__.'/../../../includes/tracking/tracking_financial_reference_writer.inc';

function clear_dflt_curr_account($curr_code) {
	$sql = "UPDATE ".TB_PREF."bank_accounts SET dflt_curr_act = 0 WHERE bank_curr_code = ".db_escape($curr_code);
	return db_query($sql);
}

/** Create a bank account and its currency default in one reference boundary. */
function add_bank_account($account_code, $account_type, $bank_account_name, $bank_name, $bank_account_number, $bank_address, $bank_curr_code, $dflt_curr_act, $bank_charge_act) {
	require_once __DIR__.'/../../../includes/tracking/tracking_reference_writer_fence.inc';
	return dimension_ordinary_master_write('bank_accounts', null, array(),
		function() use ($account_code, $account_type, $bank_account_name, $bank_name, $bank_account_number, $bank_address, $bank_curr_code, $dflt_curr_act, $bank_charge_act) {
			global $path_to_root;
			require_once $path_to_root.'/includes/agreement_rules.inc';
			if (!offer_currency_is_valid($bank_curr_code, null, true))
				return false;
			if ($dflt_curr_act && !clear_dflt_curr_account($bank_curr_code)) return false;

			$sql = "INSERT INTO ".TB_PREF."bank_accounts (account_code, account_type,
				bank_account_name, bank_name, bank_account_number, bank_address,
				bank_curr_code, dflt_curr_act, bank_charge_act)
				VALUES (".db_escape($account_code).", ".db_escape($account_type).", "
				.db_escape($bank_account_name).", ".db_escape($bank_name).", "
				.db_escape($bank_account_number).",".db_escape($bank_address).
				", ".db_escape($bank_curr_code).", ".db_escape($dflt_curr_act).", ".db_escape($bank_charge_act).")";

			return db_query($sql);
		});
}

/** Maintain the current bank owner while retaining its serialized references. */
function update_bank_account($id, $account_code, $account_type, $bank_account_name, $bank_name, $bank_account_number, $bank_address, $bank_curr_code, $dflt_curr_act, $bank_charge_act) {
	require_once __DIR__.'/../../../includes/tracking/tracking_reference_writer_fence.inc';
	return dimension_ordinary_master_write('bank_accounts', $id, array(),
		function() use ($id, $account_code, $account_type, $bank_account_name, $bank_name, $bank_account_number, $bank_address, $bank_curr_code, $dflt_curr_act, $bank_charge_act) {
			global $path_to_root;
			require_once $path_to_root.'/includes/agreement_rules.inc';
			if (!offer_currency_is_valid($bank_curr_code, null, true))
				return false;
			if ($dflt_curr_act && !clear_dflt_curr_account($bank_curr_code)) return false;

			$sql = "UPDATE ".TB_PREF."bank_accounts	SET account_type = ".db_escape($account_type).",
				account_code=".db_escape($account_code).",
				bank_account_name=".db_escape($bank_account_name).", bank_name=".db_escape($bank_name).",
				bank_account_number=".db_escape($bank_account_number).", bank_curr_code=".db_escape($bank_curr_code).",
				bank_address=".db_escape($bank_address).",
				dflt_curr_act=".db_escape($dflt_curr_act).", bank_charge_act=".db_escape($bank_charge_act)."
				WHERE id = ".db_escape($id);

			return db_query($sql);
		});
}

/** Deny removal of retained bank references under current owner/master locks. */
function delete_bank_account($id) {
	require_once __DIR__.'/../../../includes/tracking/tracking_reference_writer_fence.inc';
	return dimension_ordinary_master_write('bank_accounts', $id, array(),
		function() use ($id) {
			$sql = "DELETE FROM ".TB_PREF."bank_accounts WHERE id=".db_escape($id);

			return db_query($sql);
		}, false, true);
}

function get_bank_account($id) {
	$sql = "SELECT * FROM ".TB_PREF."bank_accounts WHERE id=".db_escape($id);

	$result = db_query($sql, "could not retreive bank account for $id");

	return db_fetch($result);
}

function get_bank_accounts($show_inactive=false) {
	$sql = "SELECT account.*, gl_account.account_name FROM ".TB_PREF."bank_accounts account, ".TB_PREF."chart_master gl_account WHERE account.account_code = gl_account.account_code";

	if (!$show_inactive)
		$sql .= " AND !account.inactive";

	$sql .= " ORDER BY account_code, bank_curr_code";

	return db_query($sql, 'could not get bank accounts');
}

function get_bank_gl_account($id) {
	$sql = "SELECT account_code FROM ".TB_PREF."bank_accounts WHERE id = ".db_escape($id);

	$result = db_query($sql, "could not retreive bank account for $id");

	$bank_account = db_fetch($result);

	return $bank_account['account_code'];
}

function get_bank_charge_account($id) {
	$sql = "SELECT bank_charge_act FROM ".TB_PREF."bank_accounts WHERE id = ".db_escape($id);

	$result = db_query($sql, "could not retreive bank account for $id");

	$bank_account = db_fetch($result);

	return $bank_account['bank_charge_act'];
}

function add_quick_entry($description, $type, $base_amount, $base_desc, $bal_type, $usage) {
	$sql = "INSERT INTO ".TB_PREF."quick_entries (description, type, base_amount, base_desc, bal_type, `usage`)
	VALUES (".db_escape($description).", ".db_escape($type).", "
		.db_escape($base_amount).", ".db_escape($base_desc).", ".db_escape($bal_type).", ".db_escape($usage).")";

	db_query($sql, "could not insert quick entry for $description");
}

function update_quick_entry($selected_id, $description, $type, $base_amount, $base_desc, $bal_type, $usage) {
	$sql = "UPDATE ".TB_PREF."quick_entries	SET description = ".db_escape($description).",
		type=".db_escape($type).", base_amount=".db_escape($base_amount)
		.", base_desc=".db_escape($base_desc).", bal_type=".db_escape($bal_type).", `usage`=".db_escape($usage)."
		WHERE id = ".db_escape($selected_id);

	return db_query($sql, "could not update quick entry for $selected_id");
}

function delete_quick_entry($selected_id) {
	$sql = "DELETE FROM ".TB_PREF."quick_entries WHERE id=".db_escape($selected_id);

	return db_query($sql, "could not delete quick entry $selected_id");
}

/** Create a template line while its native Dimension defaults are locked. */
function add_quick_entry_line($qid, $action, $dest_id, $amount, $dim, $dim2, $memo) {
	require_once __DIR__.'/../../../includes/tracking/tracking_reference_writer_fence.inc';
	return dimension_ordinary_master_write('quick_entry_lines', null,
		array('dimension_id'=>$dim, 'dimension2_id'=>$dim2), function($next) use ($qid, $action, $dest_id, $amount, $memo) {
			$dim = $next['dimension_id']; $dim2 = $next['dimension2_id'];
			$sql = "INSERT INTO ".TB_PREF."quick_entry_lines (qid, action, dest_id, amount, dimension_id, dimension2_id, memo)
			VALUES (".db_escape($qid).", ".db_escape($action).",".db_escape($dest_id).",".db_escape($amount).", ".db_escape($dim).", ".db_escape($dim2).", ".db_escape($memo).")";

			return db_query($sql);
	});
}

/** Serialize template changes against current owner and former/new defaults. */
function update_quick_entry_line($selected_id, $qid, $action, $dest_id, $amount, $dim, $dim2, $memo) {
	require_once __DIR__.'/../../../includes/tracking/tracking_reference_writer_fence.inc';
	return dimension_ordinary_master_write('quick_entry_lines', $selected_id,
		array('dimension_id'=>$dim, 'dimension2_id'=>$dim2), function($next) use ($selected_id, $qid, $action, $dest_id, $amount, $memo) {
			$dim = $next['dimension_id']; $dim2 = $next['dimension2_id'];
			$sql = "UPDATE ".TB_PREF."quick_entry_lines SET qid = ".db_escape($qid).", action=".db_escape($action).", dest_id=".db_escape($dest_id).", amount=".db_escape($amount).", dimension_id=".db_escape($dim).", dimension2_id=".db_escape($dim2).", memo=".db_escape($memo)." WHERE id = ".db_escape($selected_id);

			return db_query($sql);
	});
}

/** Lock the line and its former defaults before removing an unused template line. */
function delete_quick_entry_line($selected_id) {
	require_once __DIR__.'/../../../includes/tracking/tracking_reference_writer_fence.inc';
	return dimension_ordinary_master_write('quick_entry_lines', $selected_id,
		array('dimension_id'=>0, 'dimension2_id'=>0), function() use ($selected_id) {
			$sql = "DELETE FROM ".TB_PREF."quick_entry_lines WHERE id=".db_escape($selected_id);

			return db_query($sql);
	}, false, true);
}

function has_quick_entries($type=null) {
	$sql = "SELECT id FROM ".TB_PREF."quick_entries";
	if ($type != null)
		$sql .= " WHERE type=".db_escape($type);

	$result = db_query($sql, 'could not retreive quick entries');
	return db_num_rows($result) > 0;
}

function get_quick_entries($type = null) {
	$sql = "SELECT * FROM ".TB_PREF."quick_entries";
	if ($type != null)
		$sql .= " WHERE type=".db_escape($type);
	$sql .= " ORDER BY description";

	return db_query($sql, 'could not retreive quick entries');
}

function get_quick_entry($selected_id) {
	$sql = "SELECT * FROM ".TB_PREF."quick_entries WHERE id=".db_escape($selected_id);

	$result = db_query($sql, "could not retreive quick entry $selected_id");

	return db_fetch($result);
}

function get_quick_entry_lines($qid) {
	$sql = "SELECT line.*, coa.account_name, taxtype.name as tax_name FROM ".TB_PREF."quick_entry_lines line
		LEFT JOIN ".TB_PREF."chart_master coa ON line.dest_id = coa.account_code
		LEFT JOIN ".TB_PREF."tax_types taxtype ON line.dest_id = taxtype.id
		WHERE qid=".db_escape($qid)." ORDER by id";

	return db_query($sql, 'could not retreive quick entries');
}

function has_quick_entry_lines($qid) {
	$sql = "SELECT id FROM ".TB_PREF."quick_entry_lines WHERE qid=".db_escape($qid);

	$result = db_query($sql, 'could not retreive quick entries');
	return db_num_rows($result) > 0;
}

/** Check a line's parent while the editor holds the header and line locks. */
function quick_entry_owns_line($entry_id, $line_id) {
	$line = get_quick_entry_line($line_id);
	return $line && (int)$line['qid'] === (int)$entry_id;
}

function get_quick_entry_line($selected_id) {
	$sql = "SELECT * FROM ".TB_PREF."quick_entry_lines WHERE id=".db_escape($selected_id);

	$result = db_query($sql, "could not retreive quick entry for $selected_id");

	return db_fetch($result);
}

function get_max_reconciled($date, $bank_account) {

	$date = $date == 0 ? '0000-00-00' : date2sql($date);

	$sql = "SELECT MAX(reconciled) as last_date,
		SUM(IF(reconciled <= ".db_escape($date).", amount, 0)) as end_balance,
		SUM(IF(reconciled < ".db_escape($date).", amount, 0)) as beg_balance,
		SUM(amount) as total
		FROM ".TB_PREF."bank_trans trans
		WHERE bank_act=".db_escape($bank_account);

	return db_query($sql, 'Cannot retrieve reconciliation data');
}

function get_ending_reconciled($bank_account, $bank_date) {
	$sql = "SELECT ending_reconcile_balance FROM ".TB_PREF."bank_accounts WHERE id=".db_escape($bank_account)." AND last_reconciled_date=".db_escape($bank_date);
	$result = db_query($sql, 'Cannot retrieve last reconciliation');
	return db_fetch($result);
}

function get_sql_for_bank_account_reconcile($bank_account, $date) {
	$sql = "SELECT	bt.type, trans_no, ref, trans_date,
		amount,	person_id, person_type_id, reconciled, bt.id, c.memo_
		FROM ".TB_PREF."bank_trans bt
		LEFT JOIN ".TB_PREF."comments c ON c.type = bt.type AND c.id = bt.trans_no
		WHERE bank_act = ".db_escape($bank_account) . "
		AND (reconciled IS NULL OR reconciled='". date2sql($date) ."')
		AND amount != 0 AND trans_date <= '". date2sql($date) ."'
		ORDER BY trans_date, bt.id";

	return $sql;
}

function update_reconciled_values($reconcile_id, $reconcile_value, $reconcile_date, $end_balance, $bank_account) {
    if(!begin_transaction())dimension_financial_reference_failure();
    $result=dimension_ordinary_master_write('bank_accounts',$bank_account,array(),function($admitted)use($reconcile_id,$reconcile_value,$reconcile_date,$end_balance,$bank_account){
        dimension_financial_reference_write('bank_trans',$reconcile_id,array(),function($admitted)use($reconcile_id,$reconcile_value,$bank_account){
            $row=dimension_financial_reference_row('bank_trans',$reconcile_id);
            if(!$row || (int)$row['bank_act']!==(int)$bank_account)return false;
            return db_query('UPDATE '.TB_PREF.'bank_trans SET reconciled='.$reconcile_value.' WHERE id='.(int)$reconcile_id)!==false;
        });
        return db_query('UPDATE '.TB_PREF.'bank_accounts SET last_reconciled_date=\''.date2sql($reconcile_date).'\',ending_reconcile_balance='.db_escape($end_balance).' WHERE id='.(int)$bank_account)!==false;
    },true);
    if(!$result || !commit_transaction())dimension_financial_reference_failure();
    return true;
}

//
//	default bank account is selected as first found account from:
//	default account in $curr if any
//	first defined account in $curr if any
//	default account in home currency
//	first defined account in home currency
//
function get_default_bank_account($curr=null) {

	$home_curr = get_company_pref('curr_default');
	if (!isset($curr))
		$curr = $home_curr;

	$sql = "SELECT b.*, b.bank_curr_code=".db_escape($home_curr)." as fall_back FROM ".TB_PREF."bank_accounts b WHERE b.bank_curr_code=".db_escape($curr)." OR b.bank_curr_code=".db_escape($home_curr)." ORDER BY fall_back, dflt_curr_act desc";

	$result = db_query($sql, 'could not retreive default bank account');

	return db_fetch($result);
}

function get_default_customer_bank_account($cust_id) {
	$sql = "SELECT curr_code FROM ".TB_PREF."debtors_master WHERE debtor_no = ".db_escape($cust_id);
	$result = db_query($sql, 'could not retreive default customer currency code');
	$row = db_fetch_row($result);
	$ba = get_default_bank_account($row[0]);
	return $ba['id'];
}

function get_default_supplier_bank_account($supplier_id) {
	$sql = "SELECT curr_code FROM ".TB_PREF."suppliers WHERE supplier_id=".db_escape($supplier_id);
	$result = db_query($sql, 'could not retreive default supplier currency code');
	$row = db_fetch_row($result);
	$ba = get_default_bank_account($row[0]);
	return $ba['id'];
}

//
//	This function returns current allowed bank payment limit, or null if limit is not set.
//
function get_bank_account_limit($account, $date, $user=null) {
	$bankacc = get_bank_account($account);
	if ($bankacc['account_type'] != BT_CASH)
		return null;
	return max(0, get_balance_before_for_bank_account($account, add_days($date, 1))); // in case of manco made before the check was implemented
}

function identify_bank_account($account_number) {

	$sql = "(SELECT id AS id, ".BO_COMPANY." AS type FROM ".TB_PREF."bank_accounts WHERE REPLACE(bank_account_number,' ', '')=".db_escape($account_number).")
		UNION (SELECT supplier_id AS id, ".BO_SUPPLIER." AS type FROM ".TB_PREF."suppliers WHERE REPLACE(bank_account,' ', '')=".db_escape($account_number).")
		UNION (SELECT branch_code AS id, ".BO_CUSTBRANCH." AS type FROM ".TB_PREF."cust_branch WHERE REPLACE(bank_account,' ', '')=".db_escape($account_number).")";

	$result = db_query($sql, 'bank account identification failed');

	return db_num_rows($result) ? db_fetch($result) : null;
}

function get_bank_account_currency($id) {
	$sql= "SELECT bank_curr_code FROM ".TB_PREF."bank_accounts WHERE id=".db_escape($id);
	$result = db_query($sql, 'failed retreive bank account currency');

	$myrow = db_fetch_row($result);
	return $myrow[0];
}
