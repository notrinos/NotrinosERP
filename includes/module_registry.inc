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
//	{"id": "tracking", "name": "Cost & Profit Tracking", "bootstrap": ["includes/tracking_core_hooks.inc"]}
//
// includes/hooks.inc loads every declared bootstrap file before the extension hooks.php files, so a module plugs
// into the core through the registrations below and the core names no module. A manifest that cannot be read, has
// another id than its folder, or names a bootstrap file that is missing stops the request: a module guard is never
// skipped silently.
//
// Registrations a bootstrap file can make:
//	register_document_hook_guard()       seals a document around the db_prewrite/db_postwrite extension hooks
//	register_extension_activation_check() may refuse to activate an extension package

if (!isset($document_hook_guards))
	$document_hook_guards = array();
if (!isset($extension_activation_checks))
	$extension_activation_checks = array();

/**
 * Read and check the module manifests of an application root.
 *
 * @param string $root Application root folder.
 * @return array<string,array{id:string,name:string,folder:string,bootstrap:string[]}> Manifests by module id, sorted.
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
		foreach ($data['bootstrap'] as $file) {
			if (!is_string($file) || !preg_match('#^[A-Za-z0-9_][A-Za-z0-9_./-]*\.inc$#', $file) || strpos($file, '..') !== false
				|| !is_file(dirname($path).'/'.$file))
				throw new RuntimeException('Module manifest '.$folder.'/module.json names a missing bootstrap file.');
			$bootstrap[] = dirname($path).'/'.$file;
		}
		$manifests[$data['id']] = array('id' => $data['id'], 'name' => $data['name'], 'folder' => $folder, 'bootstrap' => $bootstrap);
	}
	return $manifests;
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
	foreach (module_manifests(dirname(__DIR__)) as $id => $manifest) {
		foreach ($manifest['bootstrap'] as $file)
			require_once $file;
		$loaded[] = $id;
	}
	return $loaded;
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
	foreach ($seals as $module => $seal) {
		$enforce = $document_hook_guards[$module]['enforce'];
		$enforce($document, $seal, $method, $type);
	}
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
