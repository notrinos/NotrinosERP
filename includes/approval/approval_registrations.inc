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

/**********************************************************************
	Approval registrations at bootstrap.

	includes/session.inc loads this file on every page. Only the sales
	registration loads here; the GL, inventory, manufacturing, purchasing,
	entry document and HRM registrations, delegation and escalation load on first use,
	through approval_registrations_load(). ApprovalWorkflow calls it before
	it reads the registered types, and get_systype_db_info() calls it before
	it refuses a type, so a type registered by a deferred file is found.

	The HRM, warehouse transfer and requisition files the module registrations
	brought in load where they are used: each caller includes what it calls.
***********************************************************************/

include_once($path_to_root . '/includes/approval/registrations/sales_approval.inc');

/**
 * Returns the shared approval files that load on first use.
 *
 * @return string[] Paths relative to the application root
 */
function approval_deferred_registration_files()
{
	return array(
		'includes/approval/registrations/gl_approval.inc',
		'includes/approval/registrations/inventory_approval.inc',
		'includes/approval/registrations/manufacturing_approval.inc',
		'includes/approval/registrations/purchasing_approval.inc',
		'includes/approval/registrations/entry_documents_approval.inc',
		'includes/approval/approval_delegation.inc',
		'includes/approval/approval_escalation.inc',
	);
}

/**
 * Loads the deferred approval registrations, delegation and escalation once per request.
 *
 * The registration files read $path_to_root at their top level, so it is made global here. The guard is set
 * before the first include, so a registration that reads the registered types while it loads does not load
 * the files again.
 *
 * @return void
 */
function approval_registrations_load()
{
	global $path_to_root;
	static $is_loaded = false;

	if ($is_loaded)
		return;
	$is_loaded = true;

	foreach (approval_deferred_registration_files() as $relative_path)
		include_once($path_to_root . '/' . $relative_path);

	require_once($path_to_root.'/includes/module_registry.inc');
	foreach (module_registry() as $module)
		if ($module['approvals'] !== null && module_enabled($module['id']))
			include_once($module['approvals']);
}
