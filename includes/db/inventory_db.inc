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
function get_qoh_on_date($stock_id, $location=null, $date_=null) {
	if ($date_ == null)
		$date_ = Today();

	 $sql = "SELECT SUM(qty) FROM ".TB_PREF."stock_moves st
		LEFT JOIN ".TB_PREF."voided v ON st.type=v.type AND st.trans_no=v.id
		WHERE ISNULL(v.id)
		AND stock_id=".db_escape($stock_id)."
		AND tran_date <= '".date2sql($date_)."'"; 

	if ($location != null)
		$sql .= " AND loc_code = ".db_escape($location);

	$result = db_query($sql, 'QOH calculation failed');

	$myrow = db_fetch_row($result);

	$qoh = isset($myrow[0]) ? $myrow[0] : 0;
	return $qoh;
}

/**
*	Check whether change in stock on date would not cause negative qoh in stock history.
*	Returns null on success or max. available quantity with respective date otherwise.
*   Running balance is checked on daily basis only, as we do not control time of transaction.
*
*	$delta_qty - tested change in stock qty at $date.
*	$date - check date; when set to null checks all the stock history.
**/

function check_negative_stock($stock_id, $delta_qty, $location=null, $date=null) {

	if ($delta_qty >= 0)
		 return null;	// qty increese is always safe

	if (empty($date))
		$date = Today();

	// check stock status on date
	$sql = "SELECT SUM(qty) qty, '".date2sql($date)."' tran_date FROM ".TB_PREF."stock_moves
		WHERE stock_id=".db_escape($stock_id)."
		AND tran_date <= '".date2sql($date)."'"; 

	if ($location)
		$sql .= " AND loc_code = ".db_escape($location);

	$result = db_query($sql, 'QOH calculation failed');
	$qos = db_fetch_assoc($result);

	// check also all stock changes after the date to avoid negative stock in future
	$sql = TB_PREF."stock_moves WHERE stock_id=".db_escape($stock_id) . " AND tran_date > '".date2sql($date)."'";

	if ($location)
		$sql .= " AND loc_code=".db_escape($location);

	$rt = running_total_sql($sql, 'qty', 'tran_date');

	$sql = "SELECT  ".$qos['qty']."+total qty, tran_date FROM (".$rt.") stock_status ORDER by total, tran_date";
	$history = db_query($sql, 'cannot check stock history');
	$min_qos = db_fetch($history);

	if ($min_qos && ($min_qos['qty'] < $qos['qty']))
		$qos = $min_qos;

	return  -$delta_qty > $qos['qty'] ? $qos : null;
}

//--------------------------------------------------------------------------------------

function get_item_edit_info($stock_id) {
	$sql = "SELECT item.material_cost, item.units, unit.decimals
		FROM ".TB_PREF."stock_master item,"
		.TB_PREF."item_units unit
		WHERE stock_id=".db_escape($stock_id)
		." AND item.units=unit.abbr";
	$result = db_query($sql, 'The standard cost cannot be retrieved');

	$row = db_fetch($result);
	if (is_array($row) && $row['decimals'] == -1)
		$row['decimals'] = user_qty_dec();
	return $row;
}

//--------------------------------------------------------------------------------------

function get_unit_cost($stock_id) {
	$sql = "SELECT material_cost
		FROM ".TB_PREF."stock_master
		WHERE stock_id=".db_escape($stock_id);
	$result = db_query($sql, 'The standard cost cannot be retrieved');

	$myrow = db_fetch_row($result);

	return is_array($myrow) ? $myrow[0] : false;
}

//--------------------------------------------------------------------------------------
 
function get_purchase_cost($stock_id) {
	$sql = "SELECT purchase_cost FROM ".TB_PREF."stock_master WHERE stock_id=".db_escape($stock_id);
	$result = db_query($sql, 'The purchase cost cannot be retrieved');

	$myrow = db_fetch_row($result);

	return is_array($myrow) ? $myrow[0] : false;
}

//--------------------------------------------------------------------------------------

function is_inventory_item($stock_id) {
	$sql = "SELECT stock_id FROM "
		.TB_PREF."stock_master
		WHERE stock_id=".db_escape($stock_id)." AND mb_flag <> 'D'";
	$result = db_query($sql, 'Cannot query is inventory item or not');

	return db_num_rows($result) > 0;
}

//-------------------------------------------------------------------

function last_negative_stock_begin_date($stock_id, $to) {
	
	$sql ="SET @q = 0";
	db_query($sql);
	$sql = "SET @flag = 0";
	db_query($sql);
	$sql = "SELECT SUM(qty), @q:= @q + qty, IF(@q < 0 AND @flag=0, @flag:=1,@flag:=0), IF(@q < 0 AND @flag=1, tran_date,'') AS begin_date 
		FROM ".TB_PREF."stock_moves
		WHERE stock_id=".db_escape($stock_id)." AND tran_date<='".date2sql($to)."' 
		AND qty <> 0
		GROUP BY stock_id ORDER BY tran_date";

	$result = db_query($sql, 'The dstock moves could not be retrieved');
	$row = db_fetch_row($result);
	return $row[3];
}

//-------------------------------------------------------------------

function get_already_delivered($stock_id, $location, $trans_no) {
	$sql = "SELECT qty
		FROM ".TB_PREF."stock_moves
		WHERE stock_id = ".db_escape($stock_id)."
		AND loc_code = ".db_escape($location)."
		AND type=".ST_CUSTDELIVERY." AND trans_no=".db_escape($trans_no);
	$result = db_query($sql, 'Could not get stock moves');
	$row = db_fetch_row($result);
	return is_array($row) ? $row[0] : false;
}
/*
	Returns start move_id in latest negative status period for $stock_id
	FIXME: $to ? 
*/
function last_negative_stock_trans_id($stock_id, $to) {
	$sql = "SELECT * from ".TB_PREF."stock_moves
		WHERE stock_id=".db_escape($stock_id)." 
		AND qty <> 0 order by trans_id asc";
	
	$result = db_query($sql, 'The query on stock moves failed.');
	
	$qty = 0;
	$flag = 0;
	$negative_trans_id = -1;
	
	while ($myrow = db_fetch($result)) {
		$qty += $myrow['qty'];
		if ($qty < 0 && $flag == 0) {
			$flag = 1;
			$negative_trans_id = $myrow['trans_id'];
		}
		if ($qty >= 0)
			$flag = 0;
	}

	if ($flag == 1)
		return $negative_trans_id;

	return false;
}

//-------------------------------------------------------------------

function get_deliveries_between($stock_id, $from, $to) {

	$sql = "SELECT SUM(-qty), SUM(-qty*standard_cost) FROM ".TB_PREF."stock_moves
		WHERE type=".ST_CUSTDELIVERY." AND stock_id=".db_escape($stock_id)." AND
		tran_date>='".date2sql($from)."' AND tran_date<='".date2sql($to)."' GROUP BY stock_id";

	$result = db_query($sql, 'The deliveries could not be updated');
	return db_fetch_row($result);
}

/*
	Returns quantity and total cost of $stock_id sales, entered after record with $move_id
*/
function get_deliveries_from_trans($stock_id, $move_id) {
	// -ve qty is delivery either by ST_CUSTDELIVERY or inventory adjustment
	//Price for GRN and SUPPCREDIT and std_cost for other trans_types
	$sql = "SELECT SUM(-qty), SUM(-qty*IF(type=".ST_SUPPRECEIVE." OR type=".ST_SUPPCREDIT.", price, standard_cost))
		FROM ".TB_PREF."stock_moves
		WHERE stock_id=".db_escape($stock_id)." AND qty < 0 AND
		trans_id>=".(int)$move_id." GROUP BY stock_id";
	$result = db_query($sql, "The deliveries could not be updated");
	$row = db_fetch_row($result);
	
	$sql = "SELECT IF(type=".ST_SUPPRECEIVE." OR type=".ST_SUPPCREDIT.", price, standard_cost)
		FROM ".TB_PREF."stock_moves
		WHERE stock_id=".db_escape($stock_id)." 
		AND trans_id =".(int)$move_id;
	$result = db_query($sql, "The deliveries could not be updated");
	$cost = db_fetch_row($result);

	// Adjusting QOH valuation 
	$sql = "SELECT SUM(qty)
		FROM ".TB_PREF."stock_moves
		WHERE stock_id=".db_escape($stock_id)." AND 
		trans_id<".(int)$move_id." GROUP BY stock_id";
	$result = db_query($sql, 'The deliveries could not be updated');
	$qoh = db_fetch_row($result);

	$qty = $row[0] - $qoh[0]; //QOH prior to -ve stock is subtracted
	$final_cost = $row[1] - $qoh[0]*$cost[0];
	
	return array($qty, $final_cost); 
}

/*
	Returns quantity and total cost of $stock_id purchases, entered after record with $move_id
*/
function get_purchases_from_trans($stock_id, $move_id) {
	// Calculate All inward stock moves i.e. qty > 0
	$sql = "SELECT SUM(qty), SUM(qty*standard_cost)
		FROM ".TB_PREF."stock_moves
		WHERE stock_id=".db_escape($stock_id)." AND qty > 0 AND 
			trans_id>".db_escape($move_id)." GROUP BY stock_id";
	$result = db_query($sql, 'Could not get get_purchases_from_trans');
	$row = db_fetch_row($result);
	
	return $row;
}

//-------------------------------------------------------------------
/*
	This routine fixes stock and COGS balances for all $stock_id sales made during negative inventory status.
	This is called when delivery is received causing inventory status to be positive again.
*/
function adjust_deliveries($stock_id, $material_cost, $to) {
	global $Refs;

	if (!is_inventory_item($stock_id))
		return;
	
	$move_id = last_negative_stock_trans_id($stock_id, $to);
	if ($move_id == false || $move_id == -1)
		return;

	$row = get_deliveries_from_trans($stock_id, $move_id);

	if ($row == false)
		return;	
	$corrected_qty = $row[0];
	$old_sales_cost = $row[1];
	$new_sales_cost = $row[0] * $material_cost;
	$sales_diff = $new_sales_cost - $old_sales_cost;
	
	$row = get_purchases_from_trans($stock_id, $move_id);
	$purchase_diff = 0;
	$old_purchase_cost = $new_purchase_cost = 0;
	if ($row != false) {
		$old_purchase_cost = $row[1];
		$new_purchase_cost = $row[0] * $material_cost;
		$purchase_diff = $new_purchase_cost - $old_purchase_cost;
	}

	$diff =  $sales_diff - $purchase_diff;

	if ($diff != 0) {
		$stock_gl_code = get_stock_gl_code($stock_id);
		// DIM-INV-001: a negative-stock cost correction keeps the lineage of the sources it corrects.
		// The pair the corrected deliveries/adjustments were posted with outranks the current item
		// default; the legacy item-master pair is used only when the companion schema is absent.
		$classified = inventory_classification_resolve_correction(ST_COSTUPDATE, $stock_id,
			inventory_classification_schema_ready() ? inventory_classification_original_pair($stock_id, $move_id) : null,
			array('cost_source' => 'negative_stock_adjust_deliveries', 'first_move' => (int)$move_id,
				'value_change' => inventory_classification_amount_text($diff)));
		if ($classified !== null) {
			if (!$classified['ok'])
				throw new DimensionFinancialReferenceWriteException(implode(' ', $classified['errors']));
			$stock_gl_code['dimension_id'] = (int)$classified['axes'][1]['value'];
			$stock_gl_code['dimension2_id'] = (int)$classified['axes'][2]['value'];
		}

		$dec = user_price_dec();
		$old_cost = -round2($old_sales_cost-$old_purchase_cost,$dec);
		$new_cost = -round2($new_sales_cost-$new_purchase_cost,$dec);

		$cart = new items_cart(ST_COSTUPDATE);
		$cart->tran_date = $cart->doc_date = $cart->event_date = $to;
		if (!is_date_in_fiscalyear($cart->tran_date))
			$cart->tran_date = end_fiscalyear();
		$cart->reference = $Refs->get_next(ST_COSTUPDATE, null, $cart->tran_date, $to);

		$cart->memo_ = _('Cost was ') . $old_cost. _(' changed to ') . $new_cost . _(' for item ')."'$stock_id'";

		$cart->add_gl_item($stock_gl_code['cogs_account'], $stock_gl_code['dimension_id'], $stock_gl_code['dimension2_id'], $diff);
		$cart->add_gl_item($stock_gl_code['inventory_account'], 0, 0, -$diff);

		if (write_journal_entries($cart) !== false && $classified !== null)
			inventory_classification_record_correction(ST_COSTUPDATE, $cart->order_id, $cart->tran_date,
				$classified, $corrected_qty);
	}
}

function get_stock_gl_code($stock_id) {
	/*Gets the GL Codes relevant to the item account  */
	$sql = "SELECT mb_flag, inventory_account, cogs_account,
		adjustment_account, sales_account, wip_account, dimension_id, dimension2_id FROM
		".TB_PREF."stock_master WHERE stock_id = ".db_escape($stock_id);

	$get = db_query($sql, 'retreive stock gl code');
	return db_fetch($get);
}

function get_purchase_value($stock_id) {
	$sql = "SELECT purchase_cost FROM
		".TB_PREF."stock_master WHERE stock_id = ".db_escape($stock_id);

	$result = db_query($sql, 'retreive stock purchase price');
	$row = db_fetch_row($result);
	return is_array($row) ? $row[0] : false;
}

function update_purchase_value($stock_id, $price) {
	$price = round2($price, user_price_dec());
	$sql = "UPDATE ".TB_PREF."stock_master SET purchase_cost=".db_escape($price)
		." WHERE stock_id=".db_escape($stock_id);
	db_query($sql, 'The stock master purchase_cost cannot be updated');
}

//-----------------------------------------------------------------------------------------

function handle_negative_inventory($stock_id, $quantity, $standard_cost, $date_) {
	//If negative adjustment result in negative or zero inventory
	//then difference should be adjusted
	$qoh = get_qoh_on_date($stock_id);

	if ($qoh + $quantity <= 0 && $qoh > 0) {//Positive inventory turning zero/negative
		global $Refs;

		$id = get_next_trans_no(ST_JOURNAL);
		$ref = $Refs->get_next(ST_JOURNAL, null, $date_);
		$diff = round($qoh*get_unit_cost($stock_id) + $quantity*$standard_cost, user_price_dec());

		if ($diff != 0) {
			begin_transaction();
			add_journal(ST_JOURNAL, $id, $diff, $date_, get_company_currency(), $ref);
			$Refs->save(ST_JOURNAL, $id, $ref);

			$stock_gl_code = get_stock_gl_code($stock_id);
			$memo = _('Zero/negative inventory handling');
			// DIM-INV-001: the handling journal inherits the lineage of the adjustment or delivery
			// that drove stock to zero/negative; a caller that published no context falls back to
			// the item default as a new event. No companion schema keeps the legacy item pair.
			$classified = inventory_classification_resolve_correction(ST_JOURNAL, $stock_id, null,
				array('cost_source' => 'zero_negative_stock_handling',
					'value_change' => inventory_classification_amount_text($diff)));
			if ($classified !== null) {
				if (!$classified['ok']) {
					cancel_transaction();
					throw new DimensionFinancialReferenceWriteException(implode(' ', $classified['errors']));
				}
				$stock_gl_code['dimension_id'] = (int)$classified['axes'][1]['value'];
				$stock_gl_code['dimension2_id'] = (int)$classified['axes'][2]['value'];
			}
			//Reverse the inventory effect if $qoh <=0
			add_gl_trans_std_cost(ST_JOURNAL, $id, $date_, $stock_gl_code['inventory_account'], $stock_gl_code['dimension_id'], $stock_gl_code['dimension2_id'], $memo, -$diff);
			//GL Posting to inventory adjustment account
			add_gl_trans_std_cost(ST_JOURNAL, $id, $date_, $stock_gl_code['adjustment_account'], $stock_gl_code['dimension_id'], $stock_gl_code['dimension2_id'], $memo, $diff);
			if ($classified !== null)
				inventory_classification_record_correction(ST_JOURNAL, $id, $date_, $classified, abs($quantity));

			add_audit_trail(ST_JOURNAL, $id, $date_);
			add_comments(ST_JOURNAL, $id, $date_, $memo);
			$Refs->save(ST_JOURNAL, $id, $ref);	
			commit_transaction();
		}
	}
}

//--------------------------------------------------------------------------------------

// $date_ - display / non-sql date
// $std_cost - in HOME currency
// $price - in transaction currency

require_once __DIR__.'/../../tracking/includes/tracking_financial_reference_writer.inc';
require_once __DIR__.'/../../inventory/includes/db/inventory_classification_db.inc';

function add_stock_move($type, $stock_id, $trans_no, $location, $date_, $reference, $quantity, $std_cost, $price=0) {

	$sql = "INSERT INTO ".TB_PREF."stock_moves (stock_id, trans_no, type, loc_code,
		tran_date, reference, qty, standard_cost, price) VALUES ("
		.db_escape($stock_id).", ".db_escape($trans_no).", "
		.db_escape($type).", ".db_escape($location).", '".date2sql($date_)."', "
		.db_escape($reference).", "
		.db_escape($quantity).", ".db_escape($std_cost)."," .db_escape($price).")";

    return dimension_financial_reference_write('stock_moves',null,array(),function($admitted)use($sql){
        return db_query($sql,'The stock movement record cannot be inserted')?db_insert_id():false;
    });
}

/**
 * Extended stock move function that records serial/batch + WMS bin tracking columns.
 *
 * Backward-compatible: when no extended params given, behaves identically to add_stock_move().
 *
 * @param int    $type       ST_ transaction type constant
 * @param string $stock_id   Item code
 * @param int    $trans_no   Transaction number
 * @param string $location   Location code (loc_code from 0_locations)
 * @param string $date_      Transaction date (display format)
 * @param string $reference  Document reference
 * @param float  $quantity   Quantity moved
 * @param float  $std_cost   Standard cost (HOME currency)
 * @param float  $price      Unit price (transaction currency)
 * @param array  $extended   Optional extended params:
 *   'serial_id'       => int     FK to serial_numbers
 *   'batch_id'        => int     FK to stock_batches
 *   'expiry_date'     => string  SQL date (Y-m-d)
 *   'quality_status'  => string  none|pending|pass|fail
 *   'from_bin_id'     => int     FK to wh_locations (source bin)
 *   'to_bin_id'       => int     FK to wh_locations (dest bin)
 *   'wh_operation_id' => int     FK to wh_operations
 *   'package_id'      => int     FK to wh_packages
 *   'stock_status'    => string  available|reserved|on_hold|quarantine|in_transit
 * @return int  Inserted trans_id
 */
function add_stock_move_extended($type, $stock_id, $trans_no, $location, $date_, $reference, $quantity, $std_cost, $price = 0, $extended = array()) {

	// Build base columns
	$columns = "stock_id, trans_no, type, loc_code, tran_date, reference, qty, standard_cost, price";
	$values = db_escape($stock_id) . ", " . db_escape($trans_no) . ", "
		. db_escape($type) . ", " . db_escape($location) . ", '" . date2sql($date_) . "', "
		. db_escape($reference) . ", "
		. db_escape($quantity) . ", " . db_escape($std_cost) . ", " . db_escape($price);

	// Extended columns
	$ext_map = array(
		'serial_id'       => 'serial_id',
		'batch_id'        => 'batch_id',
		'expiry_date'     => 'expiry_date',
		'quality_status'  => 'quality_status',
		'from_bin_id'     => 'from_bin_id',
		'to_bin_id'       => 'to_bin_id',
		'wh_operation_id' => 'wh_operation_id',
		'package_id'      => 'package_id',
		'stock_status'    => 'stock_status',
	);

	foreach ($ext_map as $key => $col) {
		if (isset($extended[$key]) && $extended[$key] !== null && $extended[$key] !== '') {
			$columns .= ", " . $col;
			if (in_array($key, array('serial_id', 'batch_id', 'from_bin_id', 'to_bin_id', 'wh_operation_id', 'package_id'))) {
				$values .= ", " . (int)$extended[$key];
			} elseif ($key === 'expiry_date') {
				$values .= ", " . db_escape($extended[$key]);
			} else {
				$values .= ", " . db_escape($extended[$key]);
			}
		}
	}

	$sql = "INSERT INTO " . TB_PREF . "stock_moves (".$columns.") VALUES (".$values.")";
    return dimension_financial_reference_write('stock_moves',null,array(),function($admitted)use($sql){
        return db_query($sql,'The extended stock movement record cannot be inserted')?db_insert_id():false;
    });
}

function update_stock_move($type, $trans_no, $stock_id, $cost) {
    return dimension_financial_reference_group('stock_moves',$type,$trans_no,function($row)use($stock_id,$cost){
        return db_query('UPDATE '.TB_PREF.'stock_moves SET standard_cost='.db_escape($cost).' WHERE trans_id='.(int)$row['trans_id'].' AND stock_id='.db_escape($stock_id),'The stock movement standard_cost cannot be updated');
    });
}

//--------------------------------------------------------------------------------------------------

function get_stock_moves($type, $type_no) {
	$sql = "SELECT move.*, item.description, item.mb_flag, item.units, stock.location_name
		FROM ".TB_PREF."stock_moves move,"
			.TB_PREF."locations stock,"
			.TB_PREF."stock_master item
		WHERE move.stock_id = item.stock_id
		AND stock.loc_code=move.loc_code
		AND type=".db_escape($type)
		." AND trans_no=".db_escape($type_no)
		." ORDER BY trans_id";

	return db_query($sql, 'Could not get stock moves');
}

//--------------------------------------------------------------------------------------------------

/**
 * Find the first inventory shortage caused by removing a transaction's stock movements.
 *
 * Only net positive movements can reduce stock when they are voided. Movements are grouped by
 * item and location so transfers and transactions containing repeated item lines are checked
 * against the exact quantity that will be removed.
 *
 * @param int $type Transaction type.
 * @param int $type_no Transaction number.
 * @param string $date Voiding date in the current user date format.
 * @return array|null Shortage details, or null when voiding cannot create negative stock.
 */
function check_negative_stock_on_void($type, $type_no, $date) {
	$sql = "SELECT move.stock_id, move.loc_code, item.description, item.mb_flag,
			SUM(move.qty) AS qty
		FROM ".TB_PREF."stock_moves move
		INNER JOIN ".TB_PREF."stock_master item ON item.stock_id=move.stock_id
		WHERE move.type=".db_escape($type)."
		AND move.trans_no=".db_escape($type_no)."
		GROUP BY move.stock_id, move.loc_code, item.description, item.mb_flag
		HAVING SUM(move.qty) > 0";

	$result = db_query($sql, 'Could not check stock movements before voiding');
	while ($row = db_fetch($result)) {
		if ($row['mb_flag'] != 'D'
			&& check_negative_stock($row['stock_id'], -$row['qty'], $row['loc_code'], $date)) {
			$row['qoh'] = get_qoh_on_date($row['stock_id'], $row['loc_code'], $date);
			return $row;
		}
	}

	return null;
}

//--------------------------------------------------------------------------------------------------

/** Preserve WMS receipts and retained native metadata even through direct location-void callers. */
function void_stock_move($type, $type_no) {
	$guarded = (int)$type === ST_LOCTRANSFER;
	try {
	if ($guarded) {
		require_once __DIR__.'/../../inventory/warehouse/includes/db/warehouse_transfer_stock_void_db.inc';
		if (!begin_transaction()) return false;
		if (!warehouse_transfer_stock_void_allowed($type_no)) { cancel_transaction(); return false; }
	}

    $result=dimension_financial_reference_group('stock_moves',$type,$type_no,function($row){return true;},true,function()use($type,$type_no){
	$sql = "SELECT move.*, supplier.supplier_id
		FROM ".TB_PREF."stock_moves move
		LEFT JOIN ".TB_PREF."supp_trans credit ON credit.trans_no=move.trans_no AND credit.type=move.type
		LEFT JOIN ".TB_PREF."grn_batch grn ON grn.id=move.trans_no AND 25=move.type
		LEFT JOIN ".TB_PREF."suppliers supplier ON IFNULL(grn.supplier_id, credit.supplier_id)=supplier.supplier_id
		WHERE move.type=".db_escape($type)." AND move.trans_no=".db_escape($type_no);

	$result = db_query($sql, 'Could not void stock moves');
	while ($row = db_fetch($result)) {
		//Skip cost averaging of service items and if it is a location move
		if ($type != ST_LOCTRANSFER && is_inventory_item($row['stock_id'])) {
			// The cost has to be adjusted.
			// Transaction rates are stored either as price or standard_cost depending on types
			$types = array(ST_SUPPCREDIT, ST_SUPPRECEIVE);
			if (in_array($type, $types))
				$unit_cost = $row['price'];
			else
				$unit_cost = $row['standard_cost'];

			update_average_material_cost($row['supplier_id'], $row['stock_id'], $unit_cost, -$row['qty'], sql2date($row['tran_date']));
		}
	}
	$sql = "DELETE FROM ".TB_PREF."stock_moves
			WHERE type=".db_escape($type)
			."	AND trans_no=".db_escape($type_no);
    return db_query($sql,'The stock movement cannot be deleted')!==false;
    });
	if ($guarded) {
		if (!$result || !commit_transaction()) { cancel_transaction(); return false; }
		return true;
	}
    return $result;
	} catch (Exception $exception) {
		if ($guarded) { cancel_transaction(); return false; }
		throw $exception;
	} catch (Throwable $exception) {
		if ($guarded) { cancel_transaction(); return false; }
		throw $exception;
	}
}

//--------------------------------------------------------------------------------------------------

function get_location_name($loc_code) {
	$sql = "SELECT location_name FROM ".TB_PREF."locations
		WHERE loc_code=".db_escape($loc_code);

	$result = db_query($sql, "could not retreive the location name for $loc_code");

	if (db_num_rows($result) == 1) {
		$row = db_fetch_row($result);
		return $row[0];
	}

	display_db_error("could not retreive the location name for $loc_code", $sql, true);
}

function get_mb_flag($stock_id) {
	$sql = "SELECT mb_flag FROM ".TB_PREF."stock_master WHERE stock_id = ".db_escape($stock_id);
	$result = db_query($sql, 'retreive mb_flag from item');
	
	if (db_num_rows($result) == 0)
		return -1;

	$myrow = db_fetch_row($result);
	return $myrow[0];
}
