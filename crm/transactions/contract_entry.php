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
	Customer contracts are Sales Agreements of type Contract (sales/sales_agreement_entry.php). This address stays
	for old links and bookmarks and forwards there after the access check, or to the earlier CRM contracts when
	Sales Agreements are switched off.
*/
$page_security = 'SA_CRM_CONTRACT';
$path_to_root = '../..';

include_once($path_to_root.'/includes/session.inc');

if (!empty($SysPrefs->prefs['use_sales_agreements']))
	header('Location: '.$path_to_root.'/sales/sales_agreement_entry.php?New=1&type=contract');
else
	header('Location: '.$path_to_root.'/crm/manage/contracts.php');
exit;
