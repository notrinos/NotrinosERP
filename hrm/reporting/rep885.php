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
*******************************************************************************/
// The Report Center runs this file through reporting/prn_redirect.php, which finds it in the HRM module folder.
if (!isset($path_to_root)) {
	http_response_code(404);
	exit('Report route not found.');
}
$page_security = 'SA_HRMREPORTS';
$path_to_root  = '..';
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/data_checks.inc');
include_once($path_to_root.'/hrm/includes/hrm_constants.inc');
include_once($path_to_root.'/hrm/includes/hrm_db.inc');
// Include the named HRM report implementation
define('HRM_REPORT_CONTROLLER_ID', 885);
require_once($path_to_root.'/hrm/reporting/rep_leave_computation.php');
