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

require_once __DIR__.'/../../../includes/tracking/tracking_composite_metadata_writer.inc';

/**
 * SQL-quote the 50-character value, without storing the form's expanded HTML entities.
 * BUY supplies plain CSV text. Older purchasing rows may already contain entities.
 */
function supplier_description_sql($description, $from_form = true) {
	$value = $from_form ? htmlspecialchars_decode((string)$description, ENT_QUOTES) : (string)$description;
	if (!$from_form && mb_strlen($value, 'UTF-8') > 50)
		throw new RuntimeException(_('The supplier code or description cannot exceed 50 characters.'));
	return "'" . db_escape_function(mb_substr($value, 0, 50, 'UTF-8')) . "'";
}

function add_item_purchasing_data($supplier_id, $stock_id, $price, $suppliers_uom, $conversion_factor, $supplier_description) {
	if (!is_numeric($conversion_factor) || !is_finite((float)$conversion_factor) || (float)$conversion_factor <= 0)
		return false;
	$supp_desc = supplier_description_sql($supplier_description);
	$sql = "INSERT INTO ".TB_PREF."purch_data (supplier_id, stock_id, price, suppliers_uom,
		conversion_factor, supplier_description) VALUES (";
	$sql .= db_escape($supplier_id).", ".db_escape($stock_id). ", "
		.$price . ", ".db_escape($suppliers_uom ). ", "
		.$conversion_factor . ", "
		.$supp_desc . ")";

	return dimension_composite_metadata_write('purch_data',null,array(),function($admitted)use($sql){return db_query($sql, 'The supplier purchasing details could not be added');},false,array('supplier_id'=>$supplier_id,'stock_id'=>$stock_id));
}

function update_item_purchasing_data($selected_id, $stock_id, $price, $suppliers_uom, $conversion_factor, $supplier_description) {
	if (!is_numeric($conversion_factor) || !is_finite((float)$conversion_factor) || (float)$conversion_factor <= 0)
		return false;
	$supp_desc = supplier_description_sql($supplier_description);
	$sql = "UPDATE ".TB_PREF."purch_data SET price=" . $price . ",
		suppliers_uom=".db_escape($suppliers_uom) . ",
		conversion_factor=" . $conversion_factor . ",
		supplier_description=" . $supp_desc . "
		WHERE stock_id=".db_escape($stock_id) . " AND
		supplier_id=".db_escape($selected_id);
	return dimension_composite_metadata_write('purch_data',array('supplier_id'=>$selected_id,'stock_id'=>$stock_id),array(),function($admitted)use($sql){return db_query($sql, 'The supplier purchasing details could not be updated');},false,array('supplier_id'=>$selected_id,'stock_id'=>$stock_id));
}

function delete_item_purchasing_data($selected_id, $stock_id) {
	$sql = "DELETE FROM ".TB_PREF."purch_data WHERE supplier_id=".db_escape($selected_id)."
		AND stock_id=".db_escape($stock_id);
	return dimension_composite_metadata_write('purch_data',array('supplier_id'=>$selected_id,'stock_id'=>$stock_id),array(),function($admitted)use($sql){return db_query($sql, 'could not delete purchasing data');},true,array('supplier_id'=>$selected_id,'stock_id'=>$stock_id));
}

function get_items_purchasing_data($stock_id) {
	$sql = "SELECT pdata.*, supplier.supp_name, supplier.curr_code
		FROM ".TB_PREF."purch_data pdata
			INNER JOIN ".TB_PREF."suppliers supplier ON pdata.supplier_id=supplier.supplier_id
		WHERE stock_id = ".db_escape($stock_id);

	return db_query($sql, 'The supplier purchasing details for the selected part could not be retrieved');
}

function get_item_purchasing_data($selected_id, $stock_id) {
	$sql = "SELECT pdata.*, supplier.supp_name
		FROM ".TB_PREF."purch_data pdata
			INNER JOIN ".TB_PREF."suppliers supplier ON pdata.supplier_id=supplier.supplier_id
		WHERE pdata.supplier_id=".db_escape($selected_id)."
			AND pdata.stock_id=".db_escape($stock_id);

	$result = db_query($sql, 'The supplier purchasing details for the selected supplier and item could not be retrieved');

	return db_fetch($result);
}
