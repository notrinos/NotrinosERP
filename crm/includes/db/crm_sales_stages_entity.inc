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
 * Entity class for crm_sales_stages.
 */
include_once($path_to_root . '/includes/db/class.entity.inc');

class crm_sales_stages_entity extends Entity {
	/** Serialize removal and deactivation with pipeline assignments. */
	public static function save_stage($id, $changes = null) {
		if (!begin_transaction())
			return false;
		$stage = db_query('SELECT id FROM '.TB_PREF.'crm_sales_stages WHERE id='.db_escape($id).' FOR UPDATE');
		$ok = $stage && db_num_rows($stage);
		if ($ok && empty($changes['active'])) {
			$linked = db_query('SELECT id FROM '.TB_PREF.'crm_leads WHERE stage_id='.db_escape($id).' LIMIT 1 FOR UPDATE');
			$ok = $linked && !db_num_rows($linked);
		}
		if ($ok && ($changes === null ? self::remove($id) : self::modify($id, $changes)) && commit_transaction())
			return true;
		cancel_transaction();
		return false;
	}

	function __construct() {
		parent::__construct(
			'crm_sales_stages',
			array('name', 'sequence', 'probability', 'description', 'active', 'id'),
			'id'
		);
	}
}
