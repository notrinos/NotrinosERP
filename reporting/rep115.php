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
$page_security = 'SA_CUSTPAYMREP';
$path_to_root = '..';

include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/data_checks.inc');
include_once($path_to_root.'/gl/includes/gl_db.inc');
include_once($path_to_root.'/sales/includes/db/areas_entity.inc');
include_once($path_to_root.'/sales/includes/db/debtors_master_entity.inc');

//----------------------------------------------------------------------------------------------------

print_customer_balances();

//----------------------------------------------------------------------------------------------------

function print_customer_balances() {
	global $path_to_root, $systypes_array;

	$from = $_POST['PARAM_0'];
	$to = $_POST['PARAM_1'];
	$fromcust = $_POST['PARAM_2'];
	$area = $_POST['PARAM_3'];
	$folk = $_POST['PARAM_4'];
	$currency = $_POST['PARAM_5'];
	$no_zeros = $_POST['PARAM_6'];
	$comments = $_POST['PARAM_7'];
	$orientation = $_POST['PARAM_8'];
	$destination = $_POST['PARAM_9'];
	if ($destination)
		include_once($path_to_root.'/reporting/includes/excel_report.inc');
	else
		include_once($path_to_root.'/reporting/includes/pdf_report.inc');

	$orientation = ($orientation ? 'L' : 'P');
	$cust = $fromcust == ALL_TEXT ? _('All') : debtors_master_entity::name($fromcust);
	$dec = user_price_dec();

	if ($area == ALL_NUMERIC)
		$area = 0;

	$sarea = $area == 0 ? _('All Areas') : areas_entity::get_name($area);

	if ($folk == ALL_NUMERIC)
		$folk = 0;

	$salesfolk = $folk == 0 ? _('All Sales Man') : salesman_entity::get_name($folk);

	if ($currency == ALL_TEXT) {
		$convert = true;
		$currency = _('Balances in Home Currency');
	}
	else
		$convert = false;

	$nozeros = $no_zeros ? _('Yes') : _('No');

	$cols = array(0, 180, 260, 340, 420, 515);

	$headers = array(_('Name'), _('Open Balance'), _('Debit'), _('Credit'), _('Balance'));

	$aligns = array('left', 'right', 'right', 'right', 'right');

	$params = array(0 => $comments,
					1 => array('text' => _('Period'), 'from' => $from,   'to' => $to),
					2 => array('text' => _('Customer'), 'from' => $cust, 'to' => ''),
					3 => array('text' => _('Sales Areas'), 'from' => $sarea, 		'to' => ''),
					4 => array('text' => _('Sales Folk'), 'from' => $salesfolk, 	'to' => ''),
					5 => array('text' => _('Currency'), 'from' => $currency, 'to' => ''),
					6 => array('text' => _('Suppress Zeros'), 'from' => $nozeros, 'to' => ''));

	$rep = new FrontReport(_('Customer Trial Balance'), 'CustomerTB', user_pagesize(), 9, $orientation);
	if ($orientation == 'L')
		recalculate_cols($cols);
	$rep->Font();
	$rep->Info($params, $cols, $headers, $aligns);
	$rep->NewPage();

	$grandtotal = array(0, 0, 0, 0);

	$result = \Notrinos\Reporting\CustomerReportQueries::get_customer_detailed_balance_report_customers($fromcust, $folk, $area);

	$tot_cur_cr = 0;
	$tot_cur_db = 0;
	$tot_open = 0;
	$tot_bal = 0;
	while ($myrow = db_fetch($result)) {
		if (!$convert && $currency != $myrow['curr_code'])
			continue;

		$rate = $convert ? get_exchange_rate_from_home_currency($myrow['curr_code'], Today()) : 1;
		$bal = \Notrinos\Reporting\CustomerReportQueries::get_customer_detailed_balance_report_opening($myrow['debtor_no'], $from);
		$init = array();
		$curr_db = $bal ? round2(abs($bal['charges'] * $rate), $dec) : 0; // db
		$curr_cr = $bal ? round2(abs($bal['credits'] * $rate), $dec) : 0; // cr
		// $curr_alloc = $bal ? round2($bal['Allocated'] * $rate, $dec) : 0;    // allocated
		$curr_open = $curr_db-$curr_cr;                        // balance
		$tot_open += $curr_open;

		$res = \Notrinos\Reporting\CustomerReportQueries::get_customer_detailed_balance_report_transactions($myrow['debtor_no'], $from, $to);

		if (db_num_rows($res) == 0 && !$no_zeros) {
			$rep->TextCol(0, 1, $myrow['name']);
			$rep->AmountCol(1, 2, $curr_open, $dec);
			$rep->AmountCol(4, 5, $curr_open, $dec);
			$rep->NewLine(1);
			continue;
		}
		$curr_db = 0;
		$curr_cr = 0;
		while ($trans = db_fetch($res)) {
			
			if ($trans['TotalAmount'] > 0.0)
				$curr_db += round2(($trans['TotalAmount']) * $rate, $dec);
			else
				$curr_cr += -round2(($trans['TotalAmount']) * $rate, $dec);
		}

		$tot_cur_db += $curr_db;
		$tot_cur_cr += $curr_cr;

		if ($no_zeros && $curr_open == 0.0 && $curr_db == 0.0 && $curr_cr == 0.0)
			continue;

		$rep->TextCol(0, 1, $myrow['name']);
		$rep->AmountCol(1, 2, $curr_open, $dec);
		$rep->AmountCol(2, 3, $curr_db, $dec);
		$rep->AmountCol(3, 4, $curr_cr, $dec);
		$rep->AmountCol(4, 5, $curr_open+$curr_db-$curr_cr, $dec);
		$rep->NewLine(1);
	}
	$rep->Line($rep->row + 4);
	$rep->NewLine();
	$rep->fontSize += 2;
	$rep->TextCol(0, 1, _('Grand Total'));
	$rep->fontSize -= 2;

	$tot_bal = $tot_open + $tot_cur_db - $tot_cur_cr;
	
	$rep->AmountCol(1, 2, $tot_open, $dec);
	$rep->AmountCol(2, 3, $tot_cur_db, $dec);
	$rep->AmountCol(3, 4, $tot_cur_cr, $dec);
	$rep->AmountCol(4, 5, $tot_bal, $dec);
	$rep->Line($rep->row - 6, 1);
	$rep->NewLine();
	$rep->End();
}
