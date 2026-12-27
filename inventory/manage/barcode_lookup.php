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

/**
 * Answers the scanner test on Barcode Labels & Scanner in JSON: what a scanned code stands for.
 *
 * Request: POST with 'scan' and the form token. The session start refuses other users and requests without the token.
 */
use Notrinos\Inventory\BarcodeLookup;

$page_security = 'SA_BARCODELABELS';
$path_to_root = '../..';
ob_start(); // Nothing but the answer may reach the scanner.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/inventory/includes/db/items_db.inc');
include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
include_once($path_to_root . '/inventory/includes/db/stock_batches_db.inc');
include_once($path_to_root . '/inventory/includes/db/serial_batch_db.inc');
include_once($path_to_root . '/inventory/includes/gs1_standards.inc');

$scan = isset($_POST['scan']) && is_string($_POST['scan']) ? trim($_POST['scan']) : '';
$answer = $scan === '' ? array('success' => false, 'matches' => array(), 'error' => _('No scan data')) : BarcodeLookup::find($scan);

while (ob_get_level() > 0)
	ob_end_clean();
$messages = array();
header('Content-Type: application/json; charset=utf-8');
header('Cache-Control: no-cache, no-store, must-revalidate');
echo json_encode($answer);
exit;
