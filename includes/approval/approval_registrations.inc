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
	registration loads here; the GL, inventory, manufacturing, purchasing
	and HRM registrations, delegation and escalation load on first use,
	through approval_registrations_load(). ApprovalWorkflow calls it before
	it reads the registered types, and get_systype_db_info() calls it before
	it refuses a type, so a type registered by a deferred file is found.

	The files listed below the sales registration came in through the module
	registrations before. Pages and helpers still call their functions without
	including them, so they stay on every page.
***********************************************************************/

include_once($path_to_root . '/inventory/warehouse/includes/db/warehouse_transfers_db.inc');
include_once($path_to_root . '/includes/approval/registrations/sales_approval.inc');
include_once($path_to_root . '/purchasing/includes/db/purch_requisition_reopen_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_separation_command_db.inc');
include_once($path_to_root . '/hrm/includes/db/employee_db.inc');
include_once($path_to_root . '/hrm/includes/db/employee_history_db.inc');
include_once($path_to_root . '/hrm/includes/db/employee_salary_db.inc');
include_once($path_to_root . '/hrm/includes/hrm_constants.inc');
include_once($path_to_root . '/hrm/includes/db/person_identifier_verification_request_db.inc');
include_once($path_to_root . '/hrm/includes/db/person_bank_account_verification_request_db.inc');
include_once($path_to_root . '/hrm/includes/db/person_bank_account_payment_election_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_transfer_command_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_salary_revision_command_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_training_assignment_command_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_confirmation_command_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_probation_schedule_command_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_promotion_command_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_suspension_command_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_reinstatement_command_db.inc');
include_once($path_to_root . '/hrm/includes/db/lifecycle_hire_payload_db.inc');

/**
 * Returns the approval files that load on first use, in the order the bootstrap loaded them before.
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
		'includes/approval/registrations/hrm_approval.inc',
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
}
