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
$page_security = 'SA_SETUPCOMPANY';
$path_to_root = '..';
$help_context = 'Setup'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');

page(_($help_context = 'Company Setup'));

include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/admin/includes/company_logo_upload.inc');

include_once($path_to_root.'/admin/db/company_db.inc');
include_once($path_to_root.'/reporting/includes/tcpdf.php');

//-------------------------------------------------------------------------------------------------

/**
 * Rebuild active hooks and application switcher model for current session.
 *
 * This makes optional module changes (Manufacturing, Fixed Assets, HRM)
 * visible immediately in the sidebar application switcher.
 *
 * @return void
 */
function refresh_current_session_application_switcher() {
	if (!isset($_SESSION['App']))
		return;

	$selected_application_id = isset($_SESSION['App']->selected_application)
		? $_SESSION['App']->selected_application
		: '';

	install_hooks();
	$_SESSION['App']->init();

	if ($selected_application_id != '' && $_SESSION['App']->get_application($selected_application_id))
		$_SESSION['App']->selected_application = $selected_application_id;
	else
		$_SESSION['App']->selected_application = user_startup_tab();
}

/**
 * Get advanced company preference definitions added by optional feature phases.
 *
 * @return array
 */
function get_advanced_company_pref_definitions() {
	return array(
		'use_advanced_pricelists' => array('category' => 'sys', 'type' => 'tinyint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'use_quotation_templates' => array('category' => 'setup.company', 'type' => 'tinyint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'use_margin_display' => array('category' => 'setup.company', 'type' => 'tinyint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'use_sales_agreements' => array('category' => 'sales', 'type' => 'tinyint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'sales_agreement_expiry_alert_days' => array('category' => 'sales', 'type' => 'smallint', 'length' => 6, 'default' => '30', 'checkbox' => false),
		'use_discount_programs' => array('category' => 'sales', 'type' => 'tinyint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'use_advanced_commissions' => array('category' => 'setup.company', 'type' => 'tinyint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'use_advanced_credit_control' => array('category' => 'setup.company', 'type' => 'tinyint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'credit_check_on_order' => array('category' => 'setup.company', 'type' => 'tinyint', 'length' => 1, 'default' => '1', 'checkbox' => true),
		'credit_check_on_delivery' => array('category' => 'setup.company', 'type' => 'tinyint', 'length' => 1, 'default' => '1', 'checkbox' => true),
		'use_rma' => array('category' => 'sales', 'type' => 'tinyint', 'length' => 1, 'default' => '1', 'checkbox' => true),
		'use_purchase_requisitions' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'requisition_auto_approval_limit' => array('category' => 'purchase', 'type' => 'int', 'length' => 11, 'default' => '0', 'checkbox' => false),
		'use_purchase_rfq' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'rfq_default_deadline_days' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 6, 'default' => '14', 'checkbox' => false),
		'use_purchase_agreements' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'purchase_agreement_expiry_alert_days' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 6, 'default' => '30', 'checkbox' => false),
		'use_vendor_evaluation' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'use_vendor_pricelists' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'use_purchase_templates' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'use_3way_matching' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'default_matching_tolerance_pct' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 6, 'default' => '5', 'checkbox' => false),
		'use_procurement_planning' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'use_purchase_dashboard' => array('category' => 'purchase', 'type' => 'smallint', 'length' => 1, 'default' => '1', 'checkbox' => true),
		// A company that never chose a menu profile keeps every menu entry.
		'menu_profile' => array('category' => 'setup.company', 'type' => 'varchar', 'length' => 10, 'default' => MENU_PROFILE_ADVANCED, 'checkbox' => false),
		'warranty_provision_enabled' => array('category' => 'tracking', 'type' => 'TINYINT', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'warranty_provision_account' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 15, 'default' => '', 'checkbox' => false),
		'warranty_expense_account' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 15, 'default' => '', 'checkbox' => false),
		'warranty_provision_rate' => array('category' => 'tracking', 'type' => 'REAL', 'length' => 8, 'default' => '5.0', 'checkbox' => false),
		'regulatory_compliance_enabled' => array('category' => 'tracking', 'type' => 'TINYINT', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'dscsa_enabled' => array('category' => 'tracking', 'type' => 'TINYINT', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'fsma204_enabled' => array('category' => 'tracking', 'type' => 'TINYINT', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'udi_enabled' => array('category' => 'tracking', 'type' => 'TINYINT', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'fmda_enabled' => array('category' => 'tracking', 'type' => 'TINYINT', 'length' => 1, 'default' => '0', 'checkbox' => true),
		'dscsa_company_license' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 50, 'default' => '', 'checkbox' => false),
		'dscsa_company_dea' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 20, 'default' => '', 'checkbox' => false),
		'fsma204_firm_name' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 100, 'default' => '', 'checkbox' => false),
		'fsma204_fda_registration' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 30, 'default' => '', 'checkbox' => false),
		'udi_company_name' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 100, 'default' => '', 'checkbox' => false),
		'udi_issuing_agency' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 10, 'default' => 'GS1', 'checkbox' => false),
		'fmda_company_license' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 50, 'default' => '', 'checkbox' => false),
		'fmda_authority_reference' => array('category' => 'tracking', 'type' => 'VARCHAR', 'length' => 50, 'default' => '', 'checkbox' => false)
	);
}

/**
 * Ensure advanced company preference rows exist for older companies.
 *
 * @param array $definitions
 * @return array
 */
function ensure_advanced_company_preferences_exist($definitions) {
	$company_preferences = get_company_prefs();

	foreach ($definitions as $preference_name => $definition) {
		if (array_key_exists($preference_name, $company_preferences))
			continue;

		set_company_pref($preference_name, $definition['category'], $definition['type'], $definition['length'], $definition['default']);
		$company_preferences[$preference_name] = $definition['default'];

		if (isset($_SESSION['SysPrefs']->prefs) && is_array($_SESSION['SysPrefs']->prefs))
			$_SESSION['SysPrefs']->prefs[$preference_name] = $definition['default'];
	}

	return $company_preferences;
}

/**
 * Build a get_post field list for advanced company preferences.
 *
 * @param array $definitions
 * @return array
 */
function get_advanced_company_pref_post_fields($definitions) {
	$post_fields = array();

	foreach ($definitions as $preference_name => $definition) {
		if (!empty($definition['checkbox']))
			$post_fields[$preference_name] = 0;
		else
			$post_fields[] = $preference_name;
	}

	return $post_fields;
}

/**
 * Get preference names that control application navigation visibility.
 *
 * @return array
 */
function get_application_navigation_pref_names() {
	return array(
		'use_quotation_templates',
		'use_margin_display',
		'use_sales_agreements',
		'use_discount_programs',
		'use_advanced_commissions',
		'use_advanced_credit_control',
		'use_rma',
		'use_purchase_requisitions',
		'use_purchase_rfq',
		'use_purchase_agreements',
		'use_vendor_evaluation',
		'use_vendor_pricelists',
		'use_purchase_templates',
		'use_3way_matching',
		'use_procurement_planning',
		'use_purchase_dashboard'
	);
}

/**
 * Check whether any navigation-driven company preference has changed.
 *
 * @param array $company_preferences
 * @param array $preference_names
 * @return bool
 */
function have_navigation_company_preferences_changed($company_preferences, $preference_names) {
	foreach ($preference_names as $preference_name) {
		if ((int)@$company_preferences[$preference_name] !== (int)check_value($preference_name))
			return true;
	}

	return false;
}

//-------------------------------------------------------------------------------------------------

// Setup is a separate form so a failed or repeated request cannot save unrelated company fields.
if ($_SERVER['REQUEST_METHOD'] === 'POST' && isset($_POST['prepare_workflow'])) {
	include_once($path_to_root.'/admin/db/maintenance_db.inc');
	include_once($path_to_root.'/includes/db/domain_audit_db.inc');
	if (!check_csrf_token() || !is_string($_POST['prepare_workflow'])) {
		display_error(_('The request expired. Reload Company Setup and try again.'));
	} elseif (\Notrinos\Core\CompanyWorkflows::prepare($_POST['prepare_workflow'])) {
		refresh_current_session_application_switcher();
		display_notification(_('Setup is complete. Existing roles still control access.'));
	} else {
		display_error(_('Setup could not finish. Check the installation files, database permissions and audit key before retrying.'));
	}
}

$crm_switch = module_registry()['crm']['switch'] ?? '';
$advanced_company_pref_definitions = get_advanced_company_pref_definitions();
$current_company_preferences = ensure_advanced_company_preferences_exist($advanced_company_pref_definitions);
$setup_fields = array_merge(
	array('coy_name', 'coy_no', 'gst_no', 'tax_prd', 'tax_last', 'postal_address', 'phone', 'fax', 'email', 'coy_logo', 'domicile',
		'use_dimension', 'curr_default', 'f_year', 'shortname_name_in_list', 'base_sales', 'ref_no_auto_increase'=>0, 'dim_on_recurrent_invoice'=>0,
		'long_description_invoice'=>0, 'max_days_in_docs'=>180, 'company_logo_on_views'=>0, 'time_zone'=>0, 'company_logo_report'=>0,
		'barcodes_on_stock'=>0, 'print_dialog_direct'=>0, 'add_pct', 'round_to', 'login_tout', 'auto_curr_reval', 'bcc_email',
		'alternative_tax_include_on_docs', 'suppress_tax_rates', 'use_manufacturing', 'use_fixed_assets'),
	array_keys(module_switches()),
	get_advanced_company_pref_post_fields($advanced_company_pref_definitions)
);
$setup_names = array();
foreach ($setup_fields as $key => $value)
	$setup_names[] = is_int($key) ? $value : $key;


if (!isset($_POST['prepare_workflow']) && isset($_POST['update']) && $_POST['update'] != '') {
	if (\Notrinos\Core\CompanyWorkflows::pending('crm'))
		unset($_POST[$crm_switch]);
	$input_error = 0;
	$calendar_fields = array('tax_prd', 'tax_last', 'max_days_in_docs', 'sales_agreement_expiry_alert_days',
		'rfq_default_deadline_days', 'purchase_agreement_expiry_alert_days', 'login_tout');
	$entered_intervals = array_intersect_key($_POST, array_flip($calendar_fields));
	$entered_amounts = array_intersect_key($_POST, array_flip(array('round_to', 'add_pct',
		'requisition_auto_approval_limit', 'default_matching_tolerance_pct', 'warranty_provision_rate')));
	// The stored logo preference is authoritative, never the hidden form field.
	$_POST['coy_logo'] = get_company_pref('coy_logo');
	$optional_modules_changed =
		(int)$current_company_preferences['use_manufacturing'] !== (int)check_value('use_manufacturing')
		|| (int)$current_company_preferences['use_fixed_assets'] !== (int)check_value('use_fixed_assets');
	foreach (module_switches() as $module_switch => $module_name)
		$optional_modules_changed = $optional_modules_changed
			|| (int)@$current_company_preferences[$module_switch] !== (int)check_value($module_switch);
	$application_navigation_changed = $optional_modules_changed
		|| have_navigation_company_preferences_changed($current_company_preferences, get_application_navigation_pref_names())
		|| (string)@$current_company_preferences['menu_profile'] !== (string)get_post('menu_profile');

	if (!array_key_exists((string)get_post('menu_profile'), menu_profile_options())) {
		display_error(_('Choose one of the menu profiles.'));
		set_focus('menu_profile');
		$input_error = 1;
	}

	if (\Notrinos\Core\UserAmount::whole(get_post('login_tout'), 10) === false) {
		display_error(_('Login timeout must be a whole number of at least 10 seconds.'));
		set_focus('login_tout');
		$input_error = 1;
	}
	if (strlen($_POST['coy_name'])==0) {
		$input_error = 1;
		display_error(_('The company name must be entered.'));
		set_focus('coy_name');
	}
	if (\Notrinos\Core\UserAmount::whole(get_post('tax_prd'), 1) === false) {
		display_error(_('Tax Periods must be a positive whole number.'));
		set_focus('tax_prd');
		$input_error = 1;
	}
	if (\Notrinos\Core\UserAmount::whole(get_post('tax_last'), 1) === false) {
		display_error(_('Tax Last Periods must be a positive whole number.'));
		set_focus('tax_last');
		$input_error = 1;
	}
	if (!check_num('round_to', 1)) {
		display_error(_('Round Calculated field must be a positive number.'));
		set_focus('round_to');
		$input_error = 1;
	}
	if (\Notrinos\Core\UserAmount::whole(get_post('max_days_in_docs'), 1) === false) {
		display_error(_('Max day range in Documents must be a positive whole number.'));
		set_focus('max_days_in_docs');
		$input_error = 1;
	}
	if (\Notrinos\Core\UserAmount::whole(get_post('sales_agreement_expiry_alert_days'), 0) === false) {
		display_error(_('Sales agreement expiry alert days must be a non-negative whole number.'));
		set_focus('sales_agreement_expiry_alert_days');
		$input_error = 1;
	}
	if (!check_num('requisition_auto_approval_limit', 0)) {
		display_error(_('Requisition auto approval limit must be zero or a positive number.'));
		set_focus('requisition_auto_approval_limit');
		$input_error = 1;
	}
	if (\Notrinos\Core\UserAmount::whole(get_post('rfq_default_deadline_days'), 0) === false) {
		display_error(_('RFQ default deadline days must be a non-negative whole number.'));
		set_focus('rfq_default_deadline_days');
		$input_error = 1;
	}
	if (\Notrinos\Core\UserAmount::whole(get_post('purchase_agreement_expiry_alert_days'), 0) === false) {
		display_error(_('Purchase agreement expiry alert days must be a non-negative whole number.'));
		set_focus('purchase_agreement_expiry_alert_days');
		$input_error = 1;
	}
	if (!check_num('default_matching_tolerance_pct', 0, 100)) {
		display_error(_('Default matching tolerance must be between 0 and 100.'));
		set_focus('default_matching_tolerance_pct');
		$input_error = 1;
	}
	$warranty_rate = \Notrinos\Core\UserAmount::parse(get_post('warranty_provision_rate'));
	if ($warranty_rate === false || $warranty_rate < 0) {
		display_error(_('Warranty provision rate must be zero or a positive number.'));
		set_focus('warranty_provision_rate');
		$input_error = 1;
	}
	if (check_value('warranty_provision_enabled')) {
		list($warranty_field, $warranty_problem) = \Notrinos\Inventory\WarrantyProvisionAccounts::problem(
			$_POST['warranty_provision_account'], $_POST['warranty_expense_account'], true);
		if ($warranty_problem !== '') {
			display_error($warranty_problem);
			set_focus($warranty_field);
			$input_error = 1;
		}
	}
	if ($_POST['add_pct'] != '' && !check_num('add_pct')) {
		display_error(_('Add Price from Std Cost field must be number.'));
		set_focus('add_pct');
		$input_error = 1;
	}	
	if ($input_error != 1 && isset($_POST['use_dimension'])
		&& (int)$_POST['use_dimension'] !== (int)get_company_pref('use_dimension')) {
		// DIM-CFG-001: changing the enabled Dimension categories needs Company Setup (this page) and the
		// Finance Dimension authority. A reduction is checked here, before any file side effect such as the
		// logo upload/removal below, so a refused reduction writes and removes nothing at all.
		require_once($path_to_root.'/includes/tracking/tracking_category_policy.inc');
		if (!dimension_category_policy_authorized()) {
			display_error(_('Changing the tracking categories in use requires both Company Setup and Tracking entry authority.'));
			set_focus('use_dimension');
			$input_error = 1;
		} else {
			$dimension_transition_conflicts = dimension_category_transition_refusal(
				(int)get_company_pref('use_dimension'), (int)$_POST['use_dimension']);
			if (count($dimension_transition_conflicts)) {
				display_error(_('The company setup was not updated: reducing the tracking categories in use still has unresolved conflicts.'));
				foreach ($dimension_transition_conflicts as $dimension_transition_conflict)
					display_error(htmlspecialchars($dimension_transition_conflict, ENT_QUOTES, 'UTF-8'));
				display_note(sprintf(_('Review the impact preview at %s before reducing the enabled categories.'),
					"<a href='$path_to_root/tracking/category_policy.php?sel_app=dimensions'>"._('Tracking Categories').'</a>'));
				set_focus('use_dimension');
				$input_error = 1;
			}
		}
	}
	$setup_locked = false;
	if (!$input_error) {
		$setup_locked = begin_transaction();
		if ($setup_locked && \Notrinos\Core\MaintenanceRevision::token('sys_prefs', gl_setup_values($setup_names, true))
			!== get_post('setup_revision')) {
			cancel_transaction();
			$setup_locked = false;
			$entered_amounts = $entered_intervals = array();
			display_error(_('Company settings have changed. Reload the page and try again.'));
		}
		if (!$setup_locked) {
			$input_error = 1;
			$Ajax->activate('_page_body');
		}
	}
	if ($input_error != 1 && !check_value('del_coy_logo')
		&& isset($_FILES['pic']) && $_FILES['pic']['name'] != '') {
		$logo_error = '';
		$logo_basename = save_company_logo_upload(
			$_FILES['pic'], company_path().'/images', $SysPrefs->max_image_size, $logo_error
		);
		if ($logo_basename === false) {
			display_error($logo_error);
			$input_error = 1;
		} else {
			$_POST['coy_logo'] = $logo_basename;
		}
	}
	if ($input_error != 1 && check_value('del_coy_logo')) {
		$filename = company_path().'/images/'.clean_file_name($_POST['coy_logo']);
		if (file_exists($filename)) {
			$result = unlink($filename);
			if (!$result) {
				display_error(_('The existing image could not be removed'));
				$input_error = 1;
			}
		}
		$_POST['coy_logo'] = '';
	}
	if ($_POST['udi_issuing_agency'] == '')
		$_POST['udi_issuing_agency'] = 'GS1';
	if ($input_error != 1) {
		foreach ($calendar_fields as $field)
			$_POST[$field] = (string)\Notrinos\Core\UserAmount::whole(get_post($field));
		foreach ($entered_amounts as $field => $value)
			$_POST[$field] = (string)input_num($field, $field === 'add_pct' ? -1 : 0);
		$company_setup_updated = update_company_prefs(get_post($setup_fields));

		if (!$company_setup_updated || !commit_transaction()) {
			cancel_transaction();
			$SysPrefs->refresh();
			// DIM-CFG-001: a refused axis reduction wrote nothing. Show exactly which active sources,
			// stored defaults, drafts, HRM bindings or declared policy rules must be resolved first.
			require_once($path_to_root.'/includes/tracking/tracking_category_policy.inc');
			$dimension_transition_conflicts = dimension_category_transition_last_error();
			if (count($dimension_transition_conflicts)) {
				display_error(_('The company setup was not updated: reducing the tracking categories in use still has unresolved conflicts.'));
				foreach ($dimension_transition_conflicts as $dimension_transition_conflict)
					display_error(htmlspecialchars($dimension_transition_conflict, ENT_QUOTES, 'UTF-8'));
				display_note(sprintf(_('Review the impact preview at %s before reducing the enabled categories.'),
					"<a href='$path_to_root/tracking/category_policy.php?sel_app=dimensions'>"._('Tracking Categories').'</a>'));
				set_focus('use_dimension');
			} else {
				display_error(_('The company setup could not be updated.'));
			}
			$Ajax->activate('_page_body');
		} else {
			$_SESSION['wa_current_user']->timeout = $_POST['login_tout'];

			if ($application_navigation_changed) {
				$_SESSION['company_setup_updated_notice'] = 1;
				$SysPrefs->refresh();
				refresh_current_session_application_switcher();
				meta_forward($_SERVER['PHP_SELF'], 'sel_app='.(isset($_SESSION['sel_app']) ? $_SESSION['sel_app'] : 'system'));
			}

			display_notification_centered(_('Company setup has been updated.'));
			set_focus('coy_name');
			$Ajax->activate('_page_body');
		}
	} elseif ($setup_locked) {
		cancel_transaction();
	}
}

if (isset($_SESSION['company_setup_updated_notice']) && $_SESSION['company_setup_updated_notice']) {
	display_notification_centered(_('Company setup has been updated.'));
	unset($_SESSION['company_setup_updated_notice']);
}

start_form(true);

$SysPrefs->refresh();
$myrow = ensure_advanced_company_preferences_exist($advanced_company_pref_definitions);
hidden('setup_revision', \Notrinos\Core\MaintenanceRevision::token('sys_prefs',
	array_intersect_key($myrow, array_flip($setup_names))));

$_POST['coy_name'] = $myrow['coy_name'];
$_POST['gst_no'] = $myrow['gst_no'];
$_POST['tax_prd'] = $myrow['tax_prd'];
$_POST['tax_last'] = $myrow['tax_last'];
$_POST['coy_no']  = $myrow['coy_no'];
$_POST['postal_address']  = $myrow['postal_address'];
$_POST['phone']  = $myrow['phone'];
$_POST['fax']  = $myrow['fax'];
$_POST['email']  = $myrow['email'];
$_POST['coy_logo']  = $myrow['coy_logo'];
$_POST['domicile']  = $myrow['domicile'];
$_POST['use_dimension']  = $myrow['use_dimension'];
$_POST['base_sales']  = $myrow['base_sales'];
$_POST['shortname_name_in_list']  = $myrow['shortname_name_in_list'];
$_POST['curr_default']  = $myrow['curr_default'];
$_POST['f_year']  = $myrow['f_year'];
$_POST['time_zone']  = $myrow['time_zone'];
$_POST['max_days_in_docs']  = $myrow['max_days_in_docs'];
$_POST['company_logo_report']  = $myrow['company_logo_report'];
$_POST['ref_no_auto_increase']  = $myrow['ref_no_auto_increase'];
$_POST['barcodes_on_stock']  = $myrow['barcodes_on_stock'];
$_POST['print_dialog_direct']  = $myrow['print_dialog_direct'];
$_POST['dim_on_recurrent_invoice']  = $myrow['dim_on_recurrent_invoice'];
$_POST['long_description_invoice']  = $myrow['long_description_invoice'];

if (!isset($myrow['company_logo_on_views'])) {
	set_company_pref('company_logo_on_views', 'setup.company', 'tinyint', 1, '0');
	$myrow['company_logo_on_views'] = get_company_pref('company_logo_on_views');
}
$_POST['company_logo_on_views']  = $myrow["company_logo_on_views"];

$_POST['version_id']  = $myrow['version_id'];
$_POST['add_pct'] = $myrow['add_pct'];
$_POST['login_tout'] = $myrow['login_tout'];
if ($_POST['add_pct'] == -1)
	$_POST['add_pct'] = '';
$_POST['round_to'] = $myrow['round_to'];	
$_POST['auto_curr_reval'] = $myrow['auto_curr_reval'];	
$_POST['del_coy_logo']  = 0;
$_POST['bcc_email']  = $myrow['bcc_email'];
$_POST['alternative_tax_include_on_docs']  = $myrow['alternative_tax_include_on_docs'];
$_POST['suppress_tax_rates']  = $myrow['suppress_tax_rates'];
$_POST['use_manufacturing']  = $myrow['use_manufacturing'];
$_POST['use_fixed_assets']  = $myrow['use_fixed_assets'];
foreach (module_switches() as $module_switch => $module_name)
	$_POST[$module_switch] = @$myrow[$module_switch];
foreach ($advanced_company_pref_definitions as $preference_name => $definition) {
	$_POST[$preference_name] = isset($myrow[$preference_name]) ? $myrow[$preference_name] : $definition['default'];
}
if ($_POST['udi_issuing_agency'] == '')
	$_POST['udi_issuing_agency'] = 'GS1';

foreach (array('round_to', 'add_pct', 'requisition_auto_approval_limit', 'default_matching_tolerance_pct', 'warranty_provision_rate') as $field) {
	$_POST[$field] = !empty($input_error) && isset($entered_amounts[$field]) && is_string($entered_amounts[$field])
		? $entered_amounts[$field]
		: str_replace('.', $SysPrefs->decseps[user_dec_sep()], (string)$_POST[$field]);
}

if (!empty($input_error))
	foreach ($entered_intervals as $field => $value)
		if (is_string($value))
			$_POST[$field] = $value;

start_outer_table(TABLESTYLE2);

table_section(1);
table_section_title(_('General settings'));

text_row_ex(_('Name (to appear on reports):'), 'coy_name', 50, 50);
textarea_row(_('Address:'), 'postal_address', $_POST['postal_address'], 34, 5);
text_row_ex(_('Domicile:'), 'domicile', 25, 55);

text_row_ex(_('Phone Number:'), 'phone', 25, 55);
text_row_ex(_('Fax Number:'), 'fax', 25);
email_row_ex(_('Email Address:'), 'email', 50, 55);

email_row_ex(_('BCC Address for all outgoing mails:'), 'bcc_email', 50, 55);

text_row_ex(_('Official Company Number:'), 'coy_no', 25);
text_row_ex(_('GSTNo:'), 'gst_no', 25);
currencies_list_row(_('Home Currency:'), 'curr_default', $_POST['curr_default']);

label_row(_('Company Logo:'), $_POST['coy_logo']);
file_row(_('New Company Logo (.jpg)') . ':', 'pic', 'pic');
check_row(_('Delete Company Logo:'), 'del_coy_logo', $_POST['del_coy_logo']);

check_row(_('Auto Increase of Document References:'), 'ref_no_auto_increase', $_POST['ref_no_auto_increase']);
check_row(_('Use tracking on recurrent invoices:'), 'dim_on_recurrent_invoice', $_POST['dim_on_recurrent_invoice']);
label_row(_('Database Scheme Version:'), $_POST['version_id']);
check_row(_('Company Logo on Reports:'), 'company_logo_report', $_POST['company_logo_report']);
check_row(_('Use Barcodes on Stocks:'), 'barcodes_on_stock', $_POST['barcodes_on_stock']);
check_row(_('Company Logo on Views'), 'company_logo_on_views', $_POST['company_logo_on_views']);

table_section(2);

table_section_title(_('Advanced Sales Features'));
check_row(_('Enable Advanced Pricelists:'), 'use_advanced_pricelists', $_POST['use_advanced_pricelists']);
check_row(_('Enable Quotation Templates:'), 'use_quotation_templates', $_POST['use_quotation_templates']);
check_row(_('Show Margin Display and Reports:'), 'use_margin_display', $_POST['use_margin_display']);
check_row(_('Enable Sales Agreements:'), 'use_sales_agreements', $_POST['use_sales_agreements']);
text_row_ex(_('Sales Agreement Expiry Alert Days:'), 'sales_agreement_expiry_alert_days', 10, 10, '', null, null, _('days'));
check_row(_('Enable Discount Programs:'), 'use_discount_programs', $_POST['use_discount_programs']);
check_row(_('Enable Advanced Commissions:'), 'use_advanced_commissions', $_POST['use_advanced_commissions']);
check_row(_('Enable Advanced Credit Control:'), 'use_advanced_credit_control', $_POST['use_advanced_credit_control']);
check_row(_('Check Credit on Sales Orders:'), 'credit_check_on_order', $_POST['credit_check_on_order']);
check_row(_('Check Credit on Deliveries:'), 'credit_check_on_delivery', $_POST['credit_check_on_delivery']);
check_row(_('Enable Return Merchandise Authorization (RMA):'), 'use_rma', $_POST['use_rma']);

$curr = currencies_entity::find($_POST['curr_default']);

table_section_title(_('Advanced Purchasing Features'));
check_row(_('Enable Purchase Requisitions:'), 'use_purchase_requisitions', $_POST['use_purchase_requisitions']);
text_row_ex(_('Requisition Auto Approval Limit:'), 'requisition_auto_approval_limit', 12, 20, '', null, null, $curr['curr_abrev']);
check_row(_('Enable Purchase RFQ:'), 'use_purchase_rfq', $_POST['use_purchase_rfq']);
text_row_ex(_('RFQ Default Deadline Days:'), 'rfq_default_deadline_days', 10, 10, '', null, null, _('days'));
check_row(_('Enable Purchase Agreements:'), 'use_purchase_agreements', $_POST['use_purchase_agreements']);
text_row_ex(_('Agreement Expiry Alert Days:'), 'purchase_agreement_expiry_alert_days', 10, 10, '', null, null, _('days'));
check_row(_('Enable Vendor Evaluation:'), 'use_vendor_evaluation', $_POST['use_vendor_evaluation']);
check_row(_('Enable Vendor Pricelists:'), 'use_vendor_pricelists', $_POST['use_vendor_pricelists']);
check_row(_('Enable Purchase Templates:'), 'use_purchase_templates', $_POST['use_purchase_templates']);
check_row(_('Enable 3-Way Matching:'), 'use_3way_matching', $_POST['use_3way_matching']);
text_row_ex(_('Default Matching Tolerance:'), 'default_matching_tolerance_pct', 10, 10, '', null, null, '%');
check_row(_('Enable Procurement Planning:'), 'use_procurement_planning', $_POST['use_procurement_planning']);
check_row(_('Enable Purchase Dashboard and Analytics:'), 'use_purchase_dashboard', $_POST['use_purchase_dashboard']);

table_section(1);
table_section_title(_('User Interface Options'));

array_selector_row(_('Menu Profile:'), 'menu_profile', $_POST['menu_profile'], menu_profile_options());
check_row(_('Short Name and Name in List:'), 'shortname_name_in_list', $_POST['shortname_name_in_list']);
check_row(_('Open Print Dialog Direct on Reports:'), 'print_dialog_direct', null);
text_row_ex(_('Login Timeout:'), 'login_tout', 10, 10, '', null, null, _('seconds'));
text_row_ex(_('Max day range in documents:'), 'max_days_in_docs', 10, 10, '', null, null, _('days.'));
check_row(_('Use Long Descriptions on Invoices:'), 'long_description_invoice', $_POST['long_description_invoice']);
check_row(_('Time Zone on Reports:'), 'time_zone', $_POST['time_zone']);

table_section(2);

table_section_title(_('General Ledger Settings'));
fiscalyears_list_row(_('Fiscal Year:'), 'f_year', $_POST['f_year']);
text_row_ex(_('Tax Periods:'), 'tax_prd', 10, 10, '', null, null, _('Months.'));
text_row_ex(_('Tax Last Period:'), 'tax_last', 10, 10, '', null, null, _('Months back.'));
check_row(_('Put alternative Tax Include on Docs:'), 'alternative_tax_include_on_docs', null);
check_row(_('Suppress Tax Rates on Docs:'), 'suppress_tax_rates', null);
check_row(_('Automatic Revaluation Currency Accounts:'), 'auto_curr_reval', $_POST['auto_curr_reval']);

table_section(2);
table_section_title(_('Optional Modules'));
check_row(_('Manufacturing:'), 'use_manufacturing', null);
check_row(_('Fixed Assets').':', 'use_fixed_assets', null);
number_list_row(_('Tracking categories in use:'), 'use_dimension', null, 0, 2);
// DIM-CFG-001: category meanings and the read-only impact preview of every axis-count transition.
label_row(_('Tracking categories:'), "<a href='$path_to_root/tracking/category_policy.php?sel_app=dimensions'>"._('Category policy and transition preview').'</a>');
// Each installed module with a company switch (module.json "switch") is listed; a removed module keeps its stored value.
foreach (module_switches() as $module_switch => $module_name) {
	if ($module_switch !== $crm_switch || !\Notrinos\Core\CompanyWorkflows::pending('crm'))
		check_row(_($module_name.':'), $module_switch, null);
}

table_section(2);
table_section_title(_('Sales Pricing'));
sales_types_list_row(_('Base for auto price calculations:'), 'base_sales', $_POST['base_sales'], false, _('No base price list') );

text_row_ex(_('Add Price from Std Cost:'), 'add_pct', 10, 10, '', null, null, '%');
text_row_ex(_('Round calculated prices to nearest:'), 'round_to', 10, 10, '', null, null, $curr['hundreds_name']);
label_row('', '&nbsp;');

table_section(2);
table_section_title(_('Warranty Provision Controls'));
check_row(_('Enable Automatic Warranty Provision:'), 'warranty_provision_enabled', $_POST['warranty_provision_enabled']);
gl_all_accounts_list_row(_('Warranty Provision Account:'), 'warranty_provision_account', $_POST['warranty_provision_account'], true, false,
	_('Select a liability account for warranty provision'));
gl_all_accounts_list_row(_('Warranty Expense Account:'), 'warranty_expense_account', $_POST['warranty_expense_account'], true, false,
	_('Select an expense account for warranty costs'));
text_row(_('Warranty Provision Rate (%):'), 'warranty_provision_rate',
	$_POST['warranty_provision_rate'], 12, 40);
label_row(_('Detailed warranty setup:'), "<a href='$path_to_root/inventory/manage/warranty_provision_settings.php?sel_app=stock'>"._('Warranty Provision Settings')."</a>");

table_section(2);
table_section_title(_('Regulatory Compliance Controls'));
check_row(_('Enable Regulatory Compliance Module:'), 'regulatory_compliance_enabled', $_POST['regulatory_compliance_enabled']);
check_row(_('Enable DSCSA Compliance:'), 'dscsa_enabled', $_POST['dscsa_enabled']);
text_row_ex(_('DSCSA State License Number:'), 'dscsa_company_license', 30, 50);
text_row_ex(_('DSCSA DEA Registration Number:'), 'dscsa_company_dea', 20, 20);
check_row(_('Enable FSMA 204 Compliance:'), 'fsma204_enabled', $_POST['fsma204_enabled']);
check_row(_('Enable UDI Compliance:'), 'udi_enabled', $_POST['udi_enabled']);

table_section(2);
table_section_title(_('Regulatory Compliance Controls'));
text_row_ex(_('FSMA Registered Firm Name:'), 'fsma204_firm_name', 40, 100);
text_row_ex(_('FSMA FDA Registration Number:'), 'fsma204_fda_registration', 30, 30);
text_row_ex(_('UDI Company Name:'), 'udi_company_name', 40, 100);
text_row_ex(_('UDI Issuing Agency:'), 'udi_issuing_agency', 20, 10);

table_section(2);
table_section_title(_('Regulatory Compliance Controls'));
check_row(_('Enable FMD Compliance:'), 'fmda_enabled', $_POST['fmda_enabled']);
text_row_ex(_('FMD Company License:'), 'fmda_company_license', 30, 50);
text_row_ex(_('FMD Authority Reference:'), 'fmda_authority_reference', 30, 50);
require_once $path_to_root.'/inventory/includes/db/regulatory_compliance_db.inc';
$sleeping_rules_note = \Notrinos\Inventory\ComplianceRules::sleepingNote($_POST);
if ($sleeping_rules_note !== '')
	label_row(null, $sleeping_rules_note, '', 'colspan=2');
label_row(null, get_unused_regulatory_switches_note(), '', 'colspan=2');
label_row(_('Detailed regulatory setup:'), "<a href='$path_to_root/inventory/manage/regulatory_compliance.php?sel_app=stock'>"._('Regulatory Compliance')."</a>");

end_outer_table(1);

hidden('coy_logo', $_POST['coy_logo']);
submit_center('update', _('Update'), true, '',  'default');

end_form(2);

$workflows = [
	'people' => ['hrm', _('Set up HR workflows'), _('Add employee self service, custom fields, compensation, benefits, talent and headcount analytics.')],
	'crm' => ['crm', _('Set up CRM'), _('Add leads, opportunities, activities, campaigns and service tickets. Customer and supplier contacts stay in place.')],
];
foreach ($workflows as $workflow => [$module, $label, $description]) {
	if (module_installed($module) && \Notrinos\Core\CompanyWorkflows::pending($workflow)) {
		start_form();
		hidden('_token', ensure_csrf_token());
		hidden('prepare_workflow', $workflow);
		display_note($description.' '._('This one-time setup is included in Core and applies only to this company.'));
		submit_center('setup_'.$workflow, $label);
		end_form(1);
	}
}

end_page();
