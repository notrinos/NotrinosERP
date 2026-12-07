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
$page_security = 'SA_ITEMSVALREP';
$path_to_root='..';

include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/ui/ui_input.inc');
include_once($path_to_root . '/includes/data_checks.inc');
include_once($path_to_root . '/gl/includes/gl_db.inc');
include_once($path_to_root . '/inventory/includes/inventory_db.inc');
include_once($path_to_root.'/inventory/includes/db/stock_report_queries_db.inc');

//----------------------------------------------------------------------------------------------------

inventory_movements();

/**
 * Calculate an average from quantity and total-cost accumulators.
 *
 * @param float $quantity Accumulated signed quantity.
 * @param float $total_cost Accumulated signed cost.
 * @return float Average unit cost, or zero for a zero quantity.
 */
function get_accumulated_average_cost($quantity, $total_cost) {
	return $quantity == 0 ? 0 : $total_cost / $quantity;
}

//----------------------------------------------------------------------------------------------------

function inventory_movements() {
	global $path_to_root;

	$from_date = $_POST['PARAM_0'];
	$to_date = $_POST['PARAM_1'];
	$category = $_POST['PARAM_2'];
	$location = $_POST['PARAM_3'];
	$comments = $_POST['PARAM_4'];
	$orientation = $_POST['PARAM_5'];
	$destination = $_POST['PARAM_6'];
	if ($destination)
		include_once($path_to_root . "/reporting/includes/excel_report.inc");
	else
		include_once($path_to_root . "/reporting/includes/pdf_report.inc");

	$orientation = ($orientation ? 'L' : 'P');
	if ($category == ALL_NUMERIC)
		$category = 0;
	if ($category == 0)
		$cat = _('All');
	else
		$cat = get_category_name($category);

	if ($location == '')
		$loc = _('All');
	else
		$loc = get_location_name($location);

	$cols = array(0, 60, 134, 160, 185, 215, 250, 275, 305, 340, 365, 395, 430, 455, 485, 520);

	$headers = array(_('Category'), _('Description'),	_('UOM'), '', '', _('OpeningStock'), '', '',_('StockIn'), '', '', _('Delivery'), '', '', _('ClosingStock'));
	$headers2 = array("", "", "", _("QTY"), _("Rate"), _("Value"), _("QTY"), _("Rate"), _("Value"), _("QTY"), _("Rate"), _("Value"), _("QTY"), _("Rate"), _("Value"));

	$aligns = array('left',	'left',	'left', 'right', 'right', 'right', 'right','right' ,'right', 'right', 'right','right', 'right', 'right', 'right');

	$params =   array( 	0 => $comments,
						1 => array('text' => _('Period'), 'from' => $from_date, 'to' => $to_date),
						2 => array('text' => _('Category'), 'from' => $cat, 'to' => ''),
						3 => array('text' => _('Location'), 'from' => $loc, 'to' => ''));

	$rep = new FrontReport(_('Costed Inventory Movements'), "CostedInventoryMovements", user_pagesize(), 8, $orientation);
	if ($orientation == 'L')
		recalculate_cols($cols);

	$rep->Font();
	$rep->Info($params, $cols, $headers2, $aligns, $cols, $headers, $aligns);
	$rep->NewPage();

	$totval_open = $totval_in = $totval_out = $totval_close = 0; 
	$result = get_inventory_cost_report_items($category);
	$movement_metrics = get_costed_movement_metrics($category, $location, $from_date, $to_date);

	$dec = user_price_dec();
	$catgor = '';
	while ($myrow=db_fetch($result)) {
		if ($catgor != $myrow['description']) {
			$rep->NewLine(2);
			$rep->fontSize += 2;
			$rep->TextCol(0, 3, $myrow['category_id'] . " - " . $myrow['description']);
			$catgor = $myrow['description'];
			$rep->fontSize -= 2;
			$rep->NewLine();
		}
		$metrics = isset($movement_metrics[$myrow['stock_id']]) ? $movement_metrics[$myrow['stock_id']] : array(
			'opening_qty' => 0, 'inward_qty' => 0, 'outward_qty' => 0, 'closing_qty' => 0,
			'opening_cost_qty' => 0, 'opening_cost_total' => 0,
			'inward_cost_qty' => 0, 'inward_cost_total' => 0,
			'outward_cost_qty' => 0, 'outward_cost_total' => 0,
			'closing_cost_qty' => 0, 'closing_cost_total' => 0,
		);
		$qoh_start = $metrics['opening_qty'];
		$qoh_end = $metrics['closing_qty'];
		$inward = $metrics['inward_qty'];
		$outward = $metrics['outward_qty'];
		$openCost = get_accumulated_average_cost($metrics['opening_cost_qty'], $metrics['opening_cost_total']);
		$unitCost = get_accumulated_average_cost($metrics['closing_cost_qty'], $metrics['closing_cost_total']);
		if ($qoh_start == 0 && $inward == 0 && $outward == 0 && $qoh_end == 0)
			continue;
		$qty_dec = $myrow['decimals'] == -1 || $myrow['decimals'] === null
			? user_qty_dec() : $myrow['decimals'];
		$rep->NewLine();
		$rep->TextCol(0, 1,	$myrow['stock_id']);
		$rep->TextCol(1, 2, substr($myrow['name'], 0, 24) . ' ');
		$rep->TextCol(2, 3, $myrow['units']);
		$rep->AmountCol(3, 4, $qoh_start, $qty_dec);
		$rep->AmountCol(4, 5, $openCost, $dec);
		$openCost *= $qoh_start;
		$totval_open += $openCost;
		$rep->AmountCol(5, 6, $openCost);
		
		if($inward>0){
			$rep->AmountCol(6, 7, $inward, $qty_dec);
			$unitCost_in = get_accumulated_average_cost($metrics['inward_cost_qty'], $metrics['inward_cost_total']);
			$rep->AmountCol(7, 8, $unitCost_in,$dec);
			$unitCost_in *= $inward;
			$totval_in += $unitCost_in;
			$rep->AmountCol(8, 9, $unitCost_in);
		}
		
		if($outward>0){
			$rep->AmountCol(9, 10, $outward, $qty_dec);
			$unitCost_out = get_accumulated_average_cost($metrics['outward_cost_qty'], $metrics['outward_cost_total']);
			$rep->AmountCol(10, 11, $unitCost_out,$dec);
			$unitCost_out *= $outward;
			$totval_out += $unitCost_out;
			$rep->AmountCol(11, 12, $unitCost_out);
		}
		
		$rep->AmountCol(12, 13, $qoh_end, $qty_dec);
		$rep->AmountCol(13, 14, $unitCost,$dec);
		$unitCost *= $qoh_end;
		$totval_close += $unitCost;
		$rep->AmountCol(14, 15, $unitCost);
		
		$rep->NewLine(0, 1);
	}
	$rep->Line($rep->row  - 4);
	$rep->NewLine(2);
	$rep->TextCol(0, 1,	_("Total Movement"));
	$rep->AmountCol(5, 6, $totval_open);
	$rep->AmountCol(8, 9, $totval_in);
	$rep->AmountCol(11, 12, $totval_out);
	$rep->AmountCol(14, 15, $totval_open + $totval_in - $totval_out);
	$rep->NewLine(1);
	$rep->TextCol(0, 1,	_("Total Out"));
	$rep->AmountCol(14, 15, $totval_close);
	$rep->Line($rep->row  - 4);

	$rep->End();
}
