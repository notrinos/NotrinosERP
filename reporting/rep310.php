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
$page_security = 'SA_SUPPLIERANALYTIC';
$path_to_root = '..';

include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/data_checks.inc');
include_once($path_to_root.'/includes/banking.inc');
include_once($path_to_root.'/gl/includes/gl_db.inc');
include_once($path_to_root.'/inventory/includes/db/items_category_db.inc');
include_once($path_to_root.'/purchasing/includes/db/suppliers_entity.inc');
include_once($path_to_root.'/inventory/includes/db/stock_report_queries_db.inc');

//----------------------------------------------------------------------------------------------------

print_inventory_purchase();

//----------------------------------------------------------------------------------------------------

function print_inventory_purchase() {
	global $path_to_root;

	$from = $_POST['PARAM_0'];
	$to = $_POST['PARAM_1'];
	$category = $_POST['PARAM_2'];
	$location = $_POST['PARAM_3'];
	$fromsupp = $_POST['PARAM_4'];
	$item = $_POST['PARAM_5'];
	$comments = $_POST['PARAM_6'];
	$orientation = $_POST['PARAM_7'];
	$destination = $_POST['PARAM_8'];
	if ($destination)
		include_once($path_to_root.'/reporting/includes/excel_report.inc');
	else
		include_once($path_to_root.'/reporting/includes/pdf_report.inc');

	$orientation = ($orientation ? 'L' : 'P');
	$dec = user_price_dec();

	if ($category == ALL_NUMERIC)
		$category = 0;
	$cat = $category == 0 ? _('All') : get_category_name($category);
	$loc = $location == '' ? _('All') : get_location_name($location);
	$froms = $fromsupp == '' ? _('All') : suppliers_entity::name($fromsupp);
	$itm = $item == '' ? _('All') : $item;

	$cols = array(0, 50, 180, 230, 275, 400, 420, 465,	520);

	$headers = array(_('Item'), _('Description'), _('Date'), _('#'), _('Supplier'), _('Qty'), _('Unit Price'), _('Location'));
	if ($fromsupp != '')
		$headers[4] = '';

	$aligns = array('left',	'left',	'left', 'left', 'left', 'left', 'right', 'right');

	$params = array(0 => $comments,
					1 => array('text' => _('Period'),'from' => $from, 'to' => $to),
					2 => array('text' => _('Category'), 'from' => $cat, 'to' => ''),
					3 => array('text' => _('Location'), 'from' => $loc, 'to' => ''),
					4 => array('text' => _('Supplier'), 'from' => $froms, 'to' => ''),
					5 => array('text' => _('Item'), 'from' => $itm, 'to' => ''),
					6 => array('text' => _('Note'), 'from' => _('The lines separate the transactions.'), 'to' => ''));

	$rep = new FrontReport(_('Inventory Purchasing - Transaction Based'), 'InventoryPurchasingTransactionsReport', user_pagesize(), 9, $orientation);
	if ($orientation == 'L')
		recalculate_cols($cols);

	$rep->Font();
	$rep->Info($params, $cols, $headers, $aligns);
	$rep->NewPage();

	$res = get_inventory_movement_detailed_report_transactions($category, $location, $fromsupp, $item, $from, $to);
	$catt = '';
	$stock_description = '';
	$stock_id = '';
	$supplier_name = '';
	$event = '';

	while ($trans=db_fetch($res)) {
		if ($event != $trans['trans_no']) {
			if ($event != '')
				$rep->Line($rep->row - 2);
			$event = $trans['trans_no'];
		}
		$stock_id = $trans['stock_id'];
		$stock_description = $trans['description'];
		$curr = get_supplier_currency($trans['supplier_id']);
		$rate = get_exchange_rate_from_home_currency($curr, sql2date($trans['tran_date']));
		$trans['price'] *= $rate;
		//$rep->NewLine();
		$trans['supp_reference'] = get_stock_movement_report_supplier_reference($trans['supplier_id'], $trans['stock_id'], $trans['tran_date']);

		if ($fromsupp == ALL_TEXT) {
			$rep->TextCol(0, 1, $trans['stock_id']);
			$rep->TextCol(1, 2, $trans['description']. ($trans['inactive'] == 1 ? ' ('._('Inactive').')' : ''), -1);
			$rep->TextCol(2, 3, sql2date($trans['tran_date']));
			$rep->TextCol(3, 4, $trans['supp_reference']);
			$rep->TextCol(4, 5, $trans['supplier_name']);
		}
		else {
			$rep->TextCol(0, 1, $trans['stock_id']);
			$rep->TextCol(1, 2, $trans['description'].($trans['inactive'] == 1 ? ' ('._('Inactive').')' : ''), -1);
			$rep->TextCol(2, 3, sql2date($trans['tran_date']));
			$rep->TextCol(3, 4, $trans['supp_reference']);
		}	
		$rep->AmountCol(5, 6, $trans['qty'], get_qty_dec($trans['stock_id']));
		$rep->AmountCol(6, 7, $trans['price'], $dec);
		$amt = $trans['qty'] * $trans['price'];
		$rep->TextCol(7, 8, get_location_name($trans['loc_code']));
		$rep->NewLine();

		// Left if somebody needs them for own needs
		// $total += $amt;
		// $total_supp += $amt;
		// $grandtotal += $amt;
		// $total_qty += $trans['qty'];
	}

	$rep->Line($rep->row - 4);
	$rep->NewLine();
	$rep->End();
}
