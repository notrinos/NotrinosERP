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
 * Entity class for crm_appointment_types.
 *
 * Single-table CRUD via static API: ::find(), ::all(), ::create(), ::modify(), ::remove().
 * ::all() returns a plain PHP array (foreach-ready).
 * ::all_db_resource() returns a DB resource for streaming/backward-compat with while(db_fetch()).
 */
include_once($path_to_root . '/includes/db/class.entity.inc');

class crm_appointment_types_entity extends Entity {
	/** Lock the selected type while an appointment or a removal is being saved. */
	public static function lock_type($id, $active = true) {
		$result = db_query('SELECT id FROM '.TB_PREF.'crm_appointment_types WHERE id='.db_escape($id)
			.($active ? ' AND active=1' : '').' FOR UPDATE');
		return $result && db_num_rows($result) == 1;
	}

	/** Check for references after acquiring the type lock. */
	public static function remove($key) {
		if (begin_transaction() && self::lock_type($key, false)
			&& !key_in_foreign_table($key, 'crm_appointments', 'appointment_type_id')
			&& parent::remove($key) && commit_transaction())
			return true;
		cancel_transaction();
		return false;
	}

	function __construct() {
		parent::__construct(
			'crm_appointment_types',
			array('name', 'default_duration', 'location', 'video_link', 'active', 'id'),
			'id'
		);
	}
}
