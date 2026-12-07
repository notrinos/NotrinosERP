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
$page_security = 'SA_ITEMSANALYTIC';
$path_to_root = '..';

include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/data_checks.inc');
include_once($path_to_root.'/gl/includes/gl_db.inc');
include_once($path_to_root.'/inventory/includes/db/items_category_db.inc');
include_once($path_to_root.'/includes/db/manufacturing_db.inc');
include_once($path_to_root.'/inventory/includes/db/stock_report_queries_db.inc');

//----------------------------------------------------------------------------------------------------

print_inventory_planning();

//----------------------------------------------------------------------------------------------------

function print_inventory_planning() {
	global $path_to_root, $tmonths;

	$category = $_POST['PARAM_0'];
	$location = $_POST['PARAM_1'];
	$comments = $_POST['PARAM_2'];
	$orientation = $_POST['PARAM_3'];
	$destination = $_POST['PARAM_4'];
	if ($destination)
		include_once($path_to_root.'/reporting/includes/excel_report.inc');
	else
		include_once($path_to_root.'/reporting/includes/pdf_report.inc');

	$orientation = ($orientation ? 'L' : 'P');
	if ($category == ALL_NUMERIC)
		$category = 0;
	if ($category == 0)
		$cat = _('All');
	else
		$cat = get_category_name($category);

	if ($location == ALL_TEXT)
		$location = 'all';
	if ($location == 'all')
		$loc = _('All');
	else
		$loc = get_location_name($location);

	$cols = array(0, 50, 150, 180, 210, 240, 270, 300, 330, 390, 435, 480, 525);

	$per0 = $tmonths[date('n',mktime(0,0,0,date('m'),1,date('Y')))];
	$per1 = $tmonths[date('n',mktime(0,0,0,date('m')-1,1,date('Y')))];
	$per2 = $tmonths[date('n',mktime(0,0,0,date('m')-2,1,date('Y')))];
	$per3 = $tmonths[date('n',mktime(0,0,0,date('m')-3,1,date('Y')))];
	$per4 = $tmonths[date('n',mktime(0,0,0,date('m')-4,1,date('Y')))];
	
	$headers = array(_('Category'), '', $per4, $per3, $per2, $per1, $per0, _('3*M'), _('QOH'), _('Cust Ord'), _('Supp Ord'), _('Sugg Ord'));

	$aligns = array('left',	'left',	'right', 'right', 'right', 'right', 'right', 'right', 'right', 'right', 'right', 'right');

	$params =   array( 	0 => $comments,
						1 => array('text' => _('Category'), 'from' => $cat, 'to' => ''),
						2 => array('text' => _('Location'), 'from' => $loc, 'to' => ''));

	$rep = new FrontReport(_('Inventory Planning Report'), 'InventoryPlanning', user_pagesize(), 9, $orientation);
	if ($orientation == 'L')
		recalculate_cols($cols);

	$rep->Font();
	$rep->Info($params, $cols, $headers, $aligns);
	$rep->NewPage();

	$res = get_inventory_planning_report_items($category, $location);
	$availability = get_inventory_availability_maps($category, $location);
	$periods = get_inventory_planning_report_periods($category, $location);
	$catt = '';
	while ($trans=db_fetch($res)) {
		if ($catt != $trans['cat_description']) {
			if ($catt != '') {
				$rep->Line($rep->row - 2);
				$rep->NewLine(2, 3);
			}
			$rep->TextCol(0, 1, $trans['category_id']);
			$rep->TextCol(1, 2, $trans['cat_description']);
			$catt = $trans['cat_description'];
			$rep->NewLine();
		}
		$stock_id = $trans['stock_id'];
		$custqty = isset($availability['direct_demand'][$stock_id])
			? $availability['direct_demand'][$stock_id] : 0;
		$custqty += isset($availability['assembly_demand'][$stock_id])
			? $availability['assembly_demand'][$stock_id] : 0;
		$suppqty = isset($availability['purchase_order'][$stock_id])
			? $availability['purchase_order'][$stock_id] : 0;
		$suppqty += isset($availability['work_order'][$stock_id])
			? $availability['work_order'][$stock_id] : 0;
		$period = isset($periods[$stock_id][$trans['loc_code']])
			? $periods[$stock_id][$trans['loc_code']]
			: array('prd0' => 0, 'prd1' => 0, 'prd2' => 0, 'prd3' => 0, 'prd4' => 0);
		$rep->NewLine();
		$dec = $trans['qty_dec'] === null || $trans['qty_dec'] == -1
			? user_qty_dec() : $trans['qty_dec'];
		$rep->TextCol(0, 1, $trans['stock_id']);
		$rep->TextCol(1, 2, $trans['description'].($trans['inactive']==1 ? ' ('._('Inactive').')' : ''), -1);
		$rep->AmountCol(2, 3, $period['prd0'], $dec);
		$rep->AmountCol(3, 4, $period['prd1'], $dec);
		$rep->AmountCol(4, 5, $period['prd2'], $dec);
		$rep->AmountCol(5, 6, $period['prd3'], $dec);
		$rep->AmountCol(6, 7, $period['prd4'], $dec);
		
		$MaxMthSales = Max($period['prd0'], $period['prd1'], $period['prd2'], $period['prd3']);
		$IdealStockHolding = $MaxMthSales * 3;
		$rep->AmountCol(7, 8, $IdealStockHolding, $dec);

		$rep->AmountCol(8, 9, $trans['qty_on_hand'], $dec);
		$rep->AmountCol(9, 10, $custqty, $dec);
		$rep->AmountCol(10, 11, $suppqty, $dec);

		$SuggestedTopUpOrder = $IdealStockHolding - $trans['qty_on_hand'] + $custqty - $suppqty;
		if ($SuggestedTopUpOrder < 0.0)
			$SuggestedTopUpOrder = 0.0;
		$rep->AmountCol(11, 12, $SuggestedTopUpOrder, $dec);
	}
	$rep->Line($rep->row - 4);
	$rep->NewLine();
	$rep->End();
}
