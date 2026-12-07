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
require_once __DIR__.'/db/fixed_asset_responsibility_db.inc';

/**
 * Post the depreciation of one fixed asset.
 *
 * DIM-FA-001: with the accepted companion schema every month carries the asset responsibility in
 * force on its own date on BOTH legs (the expense and the accumulated-depreciation contra account),
 * a month that is already depreciated is refused, and the journal is snapshotted once in the same
 * transaction. Without the schema the legacy legs (contra leg on the item default, expense leg on
 * 0/0) are posted exactly as before. A refused run changes nothing and returns false.
 *
 * @param string $stock_id Fixed asset code
 * @param array $gl_rows compute_gl_rows_for_depreciation() rows
 * @param mixed $refline Reference line
 * @param string $memo_ Journal memo
 * @return int|false Journal number, or false when the classification was refused
 */
function process_fixed_asset_depreciation($stock_id, $gl_rows, $refline, $memo_) {
	global $Refs;

	$row = stock_master_entity::find($stock_id);
	$old_cost = $row['material_cost'];

	begin_transaction();

	try {
	$plan = fixed_asset_depreciation_plan($stock_id, $gl_rows);
	if (!$plan['ok']) {
		cancel_transaction();
		display_error(implode(' ', $plan['errors']));
		return false;
	}
	if ($plan['freeze'] !== null) {
		$asset = fixed_asset_responsibility_asset($stock_id);
		fixed_asset_responsibility_freeze_default($asset['stock_id'], $plan['freeze']);
	}

	$date_ = Today();
	if (!is_date_in_fiscalyear($date_))
		$date_ = end_fiscalyear();

	$stock_gl_code = get_stock_gl_code($stock_id);

	$cart = new items_cart(ST_JOURNAL);
	$cart->tran_date = $cart->doc_date = $cart->event_date = $date_;
	$cart->tran_date = end_fiscalyear();
	$cart->reference = $Refs->get_next(ST_JOURNAL, $refline, $cart->tran_date, $date_);

	$value_of_change = 0;
	foreach ($gl_rows as $index => $row) {
		$value_of_change += round2($row['value'], user_price_dec());

		if ($plan['legacy']) {
			$cart->add_gl_item($stock_gl_code['adjustment_account'], $stock_gl_code['dimension_id'], $stock_gl_code['dimension2_id'], -$row['value'], '', null, null, $row['date']);
			$cart->add_gl_item($stock_gl_code['cogs_account'], 0, 0, $row['value'], '', null, null, $row['date']);
		}
		else {
			// DIM-FA-001: both legs carry the responsibility in force on the month; the expense leg is no
			// longer posted on 0/0 and the contra leg no longer follows the current item default.
			$pair = $plan['rows'][$index]['pair'];
			$cart->add_gl_item($stock_gl_code['adjustment_account'], $pair[1], $pair[2], -$row['value'], '', null, null, $row['date']);
			$cart->add_gl_item($stock_gl_code['cogs_account'], $pair[1], $pair[2], $row['value'], '', null, null, $row['date']);
		}
	}

	$new_cost = $old_cost - $value_of_change;

	if (empty($memo_))
		$cart->memo_ = sprintf(_('Fixed asset has been deprecated by the value of %s'), number_format2($value_of_change, user_price_dec()));
	else
		$cart->memo_ = $memo_;

	$trans_no = write_journal_entries($cart);
	if ($trans_no === false) {
		cancel_transaction();
		return false;
	}

	fixed_asset_depreciation_record($stock_id, $trans_no, $cart->tran_date, $plan);

	$sql = "UPDATE ".TB_PREF."stock_master SET depreciation_date='".date2sql($cart->tran_date)."', material_cost=".db_escape($new_cost)." WHERE stock_id=".db_escape($stock_id);
	db_query($sql, 'The depreciation start date could not be updated');

	commit_transaction();

	return $trans_no;
	}
	catch (DimensionFinancialReferenceWriteException $exception) {
		cancel_transaction();
		display_error($exception->getMessage());
		return false;
	}
}

function get_fixed_asset_move($stock_id, $tran_type) {

	$sql = "SELECT * FROM ".TB_PREF."stock_moves WHERE stock_id=".db_escape($stock_id)." AND type=".db_escape($tran_type);

	$result = db_query($sql, 'cannot retrieve fixed asset move');

	if (db_num_rows($result) == 0)
		return false;

	return db_fetch_assoc($result);
}

function get_fixed_asset_disposal($stock_id) {

	$sql = "SELECT * FROM ".TB_PREF."stock_moves WHERE stock_id=".db_escape($stock_id)." AND (type=".ST_INVADJUST." OR type=".ST_CUSTDELIVERY.") ORDER BY tran_date DESC LIMIT 1";

	$result = db_query($sql, 'cannot retrieve fixed asset move');

	if (db_num_rows($result) == 0)
		return false;

	return db_fetch_assoc($result);
}

function get_fixed_asset_purchase($stock_id) {
	$sql = "SELECT * FROM ".TB_PREF."stock_master m, ".TB_PREF."supp_invoice_items i, ".TB_PREF."supp_trans t WHERE m.stock_id=".db_escape($stock_id)." AND i.supp_trans_no=t.trans_no AND m.stock_id=i.stock_id ORDER BY t.tran_date DESC LIMIT 1";

	$result = db_query($sql, 'cannot retrieve fixed asset move');

	if (db_num_rows($result) == 0)
		return false;

	return db_fetch_assoc($result);
}

function get_fixed_asset_class($id) {
	$sql = "SELECT * FROM ".TB_PREF."stock_fa_class WHERE fa_class_id=".db_escape($id);

	$result = db_query($sql, 'a fixed asset class could not be retrieved');

	return db_fetch($result);
}

function get_sql_for_fixed_assets($show_inactive = false) {
	$sql = "SELECT s.stock_id, c.description, s.units, s.description as name, s.depreciation_rate, s.depreciation_method, s.inactive, s.material_cost, s.purchase_cost, s.depreciation_factor FROM ".TB_PREF."stock_master s LEFT JOIN ".TB_PREF."stock_fa_class c ON s.fa_class_id=c.fa_class_id WHERE s.mb_flag='F'";

	if (!$show_inactive)
		$sql .= " AND !s.inactive ";

	$sql .= " ORDER BY c.description ";

	return $sql;
}

/** Fixed asset valuation report last location. */
function get_fixed_asset_valuation_report_last_location($stock_id, $end_date) {

	$sql = "SELECT loc_code FROM ".TB_PREF."stock_moves WHERE stock_id = ".db_escape($stock_id)." AND tran_date <= '".date2sql($end_date)."' ORDER BY tran_date DESC LIMIT 1";
	$res = db_query($sql, 'No stock moves were returned');
	$row = db_fetch_row($res);
	return is_array($row) ? $row[0] : false;
}

/** Read the fixed assets selected for the valuation report. */
function get_fixed_asset_valuation_report_rows()
{
	$sql = get_sql_for_fixed_assets(false);
	return db_query($sql, 'No transactions were returned');
}
