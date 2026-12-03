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
/*
	The sales KPIs live on the Sales application dashboard (admin/dashboard.php, widgets 111-126).
	This address stays for old links and bookmarks and forwards there after the access check.
*/
$page_security = 'SA_SALESDASHBOARD';
$path_to_root = '../..';

include_once($path_to_root.'/includes/session.inc');

header('Location: '.$path_to_root.'/admin/dashboard.php?sel_app=orders');
exit;
