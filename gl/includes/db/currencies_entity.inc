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
 * Entity class for currencies.
 *
 * Single-table CRUD via static API: ::find(), ::all(), ::create(), ::modify(), ::remove().
 * ::all() returns a plain PHP array (foreach-ready).
 * ::all_db_resource() returns a DB resource for streaming/backward-compat with while(db_fetch()).
 *
 * Removal preserves referenced currency definitions and historical rates.
 */
include_once($path_to_root . '/includes/db/class.entity.inc');

class currencies_entity extends Entity {
	function __construct() {
		parent::__construct(
			'currencies',
			array('currency', 'curr_abrev', 'curr_symbol', 'country', 'hundreds_name', 'auto_update', 'inactive'),
			'curr_abrev'
		);
	}

	/** Lock the definition before checking references, including historical rates and offers. */
	public static function remove($key) {
		if ($key === '' || !begin_transaction())
			return false;
		$code = db_escape($key);
		$row = db_query('SELECT curr_abrev FROM '.TB_PREF.'currencies WHERE curr_abrev='.$code.' FOR UPDATE');
		$home = db_query("SELECT value FROM ".TB_PREF."sys_prefs WHERE name='curr_default' FOR UPDATE");
		$pref = $home ? db_fetch_assoc($home) : false;
		if (!$row || !db_num_rows($row) || !$pref || strcasecmp($pref['value'], $key) === 0) {
			cancel_transaction();
			return false;
		}
		$references = array(
			'curr_code' => array('debtors_master', 'suppliers', 'exchange_rates'),
			'bank_curr_code' => array('bank_accounts'),
			'curr_abrev' => array('prices'),
			'currency' => array('journal', 'sales_pricelists', 'vendor_pricelists', 'sales_agreements',
				'purch_agreements', 'approval_drafts'),
			'base_currency' => array('dimension_posting_links', 'hrm_legal_entities'),
			'currency_code' => array('hrm_person_bank_payment_elections', 'hrm_pay_balance_definitions', 'hrm_pay_balance_movements'),
			'cost_currency' => array('project_timesheets'),
			'billing_currency' => array('project_timesheets'),
		);
		foreach ($references as $field => $tables) {
			foreach ($tables as $table) {
				$used = db_query('SELECT 1 FROM '.TB_PREF.$table.' WHERE '.$field.'='.$code.' LIMIT 1 FOR UPDATE');
				if (!$used || db_num_rows($used)) {
					cancel_transaction();
					return false;
				}
			}
		}
		if (parent::remove($key) && commit_transaction())
			return true;
		cancel_transaction();
		return false;
	}
}
