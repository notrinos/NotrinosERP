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
 * Entity class for crm_lead_sources.
 */
include_once($path_to_root . '/includes/db/class.entity.inc');

class crm_lead_sources_entity extends Entity {
	/** Serialize removal with new references, including opportunities and inactive leads. */
	public static function remove($key) {
		if (!begin_transaction())
			return false;
		$parent = db_query('SELECT id FROM '.TB_PREF.'crm_lead_sources WHERE id='.db_escape($key).' FOR UPDATE');
		$used = db_query('SELECT id FROM '.TB_PREF.'crm_leads WHERE lead_source_id='.db_escape($key).' LIMIT 1 FOR UPDATE');
		if ($parent && db_num_rows($parent) && $used && !db_num_rows($used)
			&& parent::remove($key) && commit_transaction())
			return true;
		cancel_transaction();
		return false;
	}

	function __construct() {
		parent::__construct(
			'crm_lead_sources',
			array('name', 'description', 'active', 'id'),
			'id'
		);
	}
}
