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
//----------------------------------------------------------------------------------
//	First-party module registry.
//
// A first-party module (a top-level folder such as tracking/) declares itself in <folder>/module.json:
//
//	{"id": "crm", "name": "CRM (Customer Relationship Management)", "bootstrap": [], "switch": "use_crm",
//	 "applications": [{"class": "CrmApp", "file": "includes/crm_application.inc", "position": 10}]}
//
//	bootstrap     files includes/hooks.inc loads before the extension hooks.php files (may be empty)
//	notifications optional include returning a factory for notification providers, loaded after sign-in
//	approvals     optional approval registration include, loaded by the shared workflow on first use
//	switch        optional company preference that turns the module on; Company Setup shows it under Optional Modules
//	applications  optional menu tabs: the class, the file that defines it and its place among the core tabs
//	              (Sales 20, Purchases 30, Items and Inventory 40, Manufacturing 50, Fixed Assets 60, Banking and
//	              General Ledger 80; extension tabs and Setup follow every position)
//
// A module plugs into the core through the manifest and the registrations below, and the core names no module:
// code outside a module asks module_enabled() instead of reading the module's switch, so removing the module folder
// turns the module off. A manifest that cannot be read, has another id than its folder, or names a file that is
// missing stops the request: a module guard is never skipped silently.
//
// Registrations a bootstrap file can make:
//	register_document_hook_guard()       seals a document around the db_prewrite/db_postwrite extension hooks
//	register_extension_activation_check() may refuse to activate an extension package

// The registry may first be loaded from inside a function (a test or an installer step): keep its state global.
if (!isset($GLOBALS['document_hook_guards']))
	$GLOBALS['document_hook_guards'] = array();
if (!isset($GLOBALS['extension_activation_checks']))
	$GLOBALS['extension_activation_checks'] = array();

/**
 * Read and check the module manifests of an application root.
 *
 * @param string $root Application root folder.
 * @return array<string,array{id:string,name:string,folder:string,bootstrap:string[],switch:string,applications:array,reports:string,notifications:?string,approvals:?string}>
 *         Manifests by module id, sorted; each application is array{class:string,file:string,position:int}; reports is
 *         the module's report center class (Notrinos\<Module>\..., in the module's src/ folder), or '' when it has none.
 * @throws RuntimeException When a manifest is unreadable or inconsistent.
 */
function module_manifests($root)
{
	$manifests = array();
	$paths = glob(rtrim($root, '/\\').'/*/module.json');
	if ($paths === false)
		$paths = array();
	sort($paths);
	foreach ($paths as $path) {
		$folder = basename(dirname($path));
		$data = json_decode((string)@file_get_contents($path), true);
		if (!is_array($data) || !isset($data['id'], $data['name'], $data['bootstrap']) || !is_string($data['id'])
			|| !is_string($data['name']) || !is_array($data['bootstrap']))
			throw new RuntimeException('Module manifest '.$folder.'/module.json is not valid.');
		if ($data['id'] !== $folder)
			throw new RuntimeException('Module manifest '.$folder.'/module.json declares the id '.$data['id'].'.');
		$bootstrap = array();
		foreach ($data['bootstrap'] as $file)
			$bootstrap[] = module_manifest_file($path, $file, 'bootstrap');
		$switch = isset($data['switch']) ? $data['switch'] : '';
		if (!is_string($switch) || ($switch !== '' && !preg_match('/^use_[a-z_]+$/', $switch)))
			throw new RuntimeException('Module manifest '.$folder.'/module.json names an invalid switch.');
		$applications = array();
		$declared = isset($data['applications']) ? $data['applications'] : array();
		if (!is_array($declared))
			throw new RuntimeException('Module manifest '.$folder.'/module.json has an invalid application list.');
		foreach ($declared as $application) {
			if (!is_array($application) || !isset($application['class'], $application['file'], $application['position'])
				|| !is_string($application['class']) || !preg_match('/^[A-Za-z_][A-Za-z0-9_]*$/', $application['class'])
				|| !is_int($application['position']) || $application['position'] < 1 || $application['position'] > 999)
				throw new RuntimeException('Module manifest '.$folder.'/module.json has an invalid application.');
			$applications[] = array('class' => $application['class'], 'file' => module_manifest_file($path, $application['file'], 'application'),
				'position' => $application['position']);
		}
		$reports = '';
		if (isset($data['reports'])) {
			$prefix = 'Notrinos\\'.ucfirst($data['id']).'\\';
			$relative = is_string($data['reports']) && strncmp($data['reports'], $prefix, strlen($prefix)) === 0
				? substr($data['reports'], strlen($prefix)) : '';
			if (!preg_match('/^(?:[A-Z][A-Za-z0-9]*\\\\)*[A-Z][A-Za-z0-9]*$/', $relative)
				|| !is_file(dirname($path).'/src/'.str_replace('\\', '/', $relative).'.php'))
				throw new RuntimeException('Module manifest '.$folder.'/module.json names a missing report center class.');
			$reports = $data['reports'];
		}
		$notifications = array_key_exists('notifications', $data)
			? module_manifest_file($path, $data['notifications'], 'notification provider factory') : null;
		$approvals = array_key_exists('approvals', $data)
			? module_manifest_file($path, $data['approvals'], 'approval registration') : null;
		$manifests[$data['id']] = array('id' => $data['id'], 'name' => $data['name'], 'folder' => $folder, 'bootstrap' => $bootstrap,
			'switch' => $switch, 'applications' => $applications, 'reports' => $reports, 'notifications' => $notifications,
			'approvals' => $approvals);
	}
	return $manifests;
}

/**
 * Resolve a file a module manifest names, refusing a path outside the module folder or a missing file.
 *
 * @param string $manifest_path Path of the module.json file.
 * @param mixed  $file          File name from the manifest, relative to the module folder.
 * @param string $kind          bootstrap or application, for the message.
 * @return string Full path of the file.
 * @throws RuntimeException When the name is not an include file inside the module folder.
 */
function module_manifest_file($manifest_path, $file, $kind)
{
	if (!is_string($file) || !preg_match('#^[A-Za-z0-9_][A-Za-z0-9_./-]*\.inc$#', $file) || strpos($file, '..') !== false
		|| !is_file(dirname($manifest_path).'/'.$file))
		throw new RuntimeException('Module manifest '.basename(dirname($manifest_path)).'/module.json names a missing '.$kind.' file.');
	return dirname($manifest_path).'/'.$file;
}

/**
 * The checked manifests of the modules installed in this application, read once per request.
 *
 * @return array<string,array> Manifests by module id, as module_manifests() returns them.
 */
function module_registry()
{
	static $manifests = null;
	if ($manifests === null)
		$manifests = module_manifests(dirname(__DIR__));
	return $manifests;
}

/**
 * Whether a first-party module is installed: its folder holds a module.json.
 *
 * @param string $id Module id.
 * @return bool
 */
function module_installed($id)
{
	$manifests = module_registry();
	return isset($manifests[$id]);
}

/**
 * Whether a first-party module is installed and its company switch, if it has one, is on.
 *
 * Code outside a module asks this instead of reading the module's switch, so it stays correct when the module
 * folder is removed. The switch is read with get_company_pref() (admin/db/company_db.inc, loaded with the company
 * preferences), the one reader of company preferences.
 *
 * @param string $id Module id.
 * @return bool
 */
function module_enabled($id)
{
	$manifests = module_registry();
	if (!isset($manifests[$id]))
		return false;
	$switch = $manifests[$id]['switch'];
	return $switch === '' || !empty(get_company_pref($switch));
}

/**
 * The company switches of the installed modules, for Company Setup.
 *
 * @return array<string,string> Module name by switch name, in module order.
 */
function module_switches()
{
	$switches = array();
	foreach (module_registry() as $manifest)
		if ($manifest['switch'] !== '')
			$switches[$manifest['switch']] = $manifest['name'];
	return $switches;
}

/**
 * Load the menu tab classes of every installed module, once per request, and list them.
 *
 * The classes load whether or not a module is switched on, so an application object kept in the session can be
 * restored before the menu is rebuilt.
 *
 * @return array<int,array{module:string,class:string,position:int}> Tabs in manifest order.
 */
function module_applications_load()
{
	static $applications = null;
	if ($applications !== null)
		return $applications;
	$applications = array();
	foreach (module_registry() as $id => $manifest)
		foreach ($manifest['applications'] as $application) {
			require_once $application['file'];
			$applications[] = array('module' => $id, 'class' => $application['class'], 'position' => $application['position']);
		}
	return $applications;
}

/**
 * Load the bootstrap files of every first-party module of this application, once per request.
 *
 * @return string[] Ids of the loaded modules.
 */
function module_bootstraps_load()
{
	static $loaded = null;
	if ($loaded !== null)
		return $loaded;
	$loaded = array();
	foreach (module_registry() as $id => $manifest) {
		foreach ($manifest['bootstrap'] as $file)
			require_once $file;
		$loaded[] = $id;
	}
	return $loaded;
}

/**
 * The report centers of the switched-on modules, created once per request.
 *
 * A module names its report center class in module.json ("reports"). The class lives in the module's src/ folder, which
 * composer.json maps to Notrinos\<Module>\, and implements Notrinos\Core\Module\ModuleReportCenter.
 *
 * @return array<string,\Notrinos\Core\Module\ModuleReportCenter> Report centers by module id.
 * @throws RuntimeException When a named class is not a module report center.
 */
function module_report_centers()
{
	static $centers = null;
	if ($centers !== null)
		return $centers;
	$centers = array();
	foreach (module_registry() as $id => $manifest) {
		if ($manifest['reports'] === '' || !module_enabled($id))
			continue;
		$class = $manifest['reports'];
		$center = new $class();
		if (!$center instanceof \Notrinos\Core\Module\ModuleReportCenter)
			throw new RuntimeException('Module '.$id.' names a report center class that is not a module report center.');
		$centers[$id] = $center;
	}
	return $centers;
}

/**
 * Add the reports of the switched-on modules to the Report Center.
 *
 * @param object $reports The Report Center being built (BoxReports).
 * @return void
 */
function module_reports_add($reports)
{
	foreach (module_report_centers() as $center)
		$center->addReports($reports);
}

/**
 * The parameter control a module draws for one of its own report parameter types.
 *
 * @param string $name Control name.
 * @param string $type Parameter type.
 * @return string|null The control HTML, or null when no switched-on module knows the type.
 */
function module_report_control($name, $type)
{
	foreach (module_report_centers() as $center) {
		$control = $center->parameterControl($name, $type);
		if ($control !== null)
			return $control;
	}
	return null;
}

/**
 * The inquiry pages the switched-on modules list in the report catalog.
 *
 * @return array<string,string|null> Shared access aggregate key (or null) by page path.
 */
function module_analytical_inquiries()
{
	$inquiries = array();
	foreach (module_report_centers() as $center)
		$inquiries += $center->analyticalInquiries();
	return $inquiries;
}

/**
 * The file an installed module keeps at a core-relative path, such as its report /reporting/rep880.php.
 *
 * A module keeps its report files in its own folder, under the same relative path the core uses, so
 * find_custom_file() finds hrm/reporting/rep880.php for /reporting/rep880.php.
 *
 * @param string $relative Path from the application root, starting with a slash.
 * @return string|null Full path of the module file, or null when no installed module has it.
 */
function module_file($relative)
{
	if (!is_string($relative) || !preg_match('#^/[A-Za-z0-9_][A-Za-z0-9_./-]*$#', $relative) || strpos($relative, '..') !== false)
		return null;
	foreach (module_registry() as $id => $manifest) {
		$file = dirname(__DIR__).'/'.$manifest['folder'].$relative;
		if (is_file($file))
			return $file;
	}
	return null;
}

/**
 * Register a guard that seals a document before the db_prewrite/db_postwrite extension hooks run and proves it after.
 *
 * @param string   $module  Module id.
 * @param callable $active  function(string $method): bool, whether any extension overrides the hook.
 * @param callable $seal    function($document): mixed, the sealed state.
 * @param callable $enforce function(&$document, $seal, string $method, $type): void; may throw on db_prewrite.
 * @return void
 */
function register_document_hook_guard($module, $active, $seal, $enforce)
{
	global $document_hook_guards;
	$document_hook_guards[$module] = array('active' => $active, 'seal' => $seal, 'enforce' => $enforce);
}

/**
 * Seal a document with every registered guard that is active for a hook method.
 *
 * @param string $method   db_prewrite or db_postwrite.
 * @param mixed  $document Cart or document array.
 * @return array<string,mixed> Seals by module id.
 */
function document_hook_guards_seal($method, $document)
{
	global $document_hook_guards;
	$seals = array();
	foreach ($document_hook_guards as $module => $guard)
		if (call_user_func($guard['active'], $method))
			$seals[$module] = call_user_func($guard['seal'], $document);
	return $seals;
}

/**
 * Prove a document against the seals taken before the extension hooks ran.
 *
 * @param mixed  $document Cart or document array, by reference.
 * @param array  $seals    Seals from document_hook_guards_seal().
 * @param string $method   db_prewrite or db_postwrite.
 * @param mixed  $type     Transaction type.
 * @return void
 */
function document_hook_guards_enforce(&$document, $seals, $method, $type)
{
	global $document_hook_guards;
	$unchanged = true;
	foreach ($seals as $module => $seal) {
		$enforce = $document_hook_guards[$module]['enforce'];
		if ($enforce($document, $seal, $method, $type) === false)
			$unchanged = false;
	}
	return $unchanged;
}

/**
 * Register a check that may refuse to activate an extension package.
 *
 * @param string   $module Module id.
 * @param callable $check  function(string $package): string, '' to allow or the message that refuses.
 * @return void
 */
function register_extension_activation_check($module, $check)
{
	global $extension_activation_checks;
	$extension_activation_checks[$module] = $check;
}

/**
 * Whether an extension package may be activated: every registered check must allow it. A refusal is shown to the user.
 *
 * @param string $package Package name.
 * @return bool
 */
function extension_activation_allowed($package)
{
	global $extension_activation_checks;
	foreach ($extension_activation_checks as $check) {
		$refusal = call_user_func($check, $package);
		if ($refusal !== '') {
			if (function_exists('display_error'))
				display_error($refusal);
			return false;
		}
	}
	return true;
}
