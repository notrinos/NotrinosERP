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

namespace Notrinos\Core\Extension;

/**
 * Keeps an extension from breaking the application or another extension through the shared global name space.
 *
 * Extensions run in the application's process and share its global functions, classes and constants. Before an
 * extension's hooks.php file loads, admit() reads the names the file declares unconditionally at its top level
 * (functions, classes, interfaces, traits, enums, and constants made with const or a define() statement). When one of
 * them is already declared by the application or by an extension loaded earlier, or by the core access levels and
 * types that load after the extensions, the file is not loaded: the clash cannot stop every page with a "cannot
 * redeclare" error, the extension's hooks do not run, it cannot be activated, and Install/Activate Extensions shows
 * why. A declaration inside a condition, a function or a class is not counted, so a guarded fallback such as
 * if (!function_exists('name')) { function name() {} } stays allowed.
 *
 * An admitted extension with a src/ folder gets its own PSR-4 namespace, Notrinos\Extension\<Package>\ (the package
 * name in StudlyCaps: import_export_item is Notrinos\Extension\ImportExportItem\), so its classes need no global name.
 *
 * The files an extension loads later (its pages and includes) are not read, and an error a hook handler throws is
 * not caught: a refusing "before" hook must keep stopping the write it refuses.
 */
final class ExtensionIsolation
{
	/** Namespace that holds every extension namespace. */
	const NAMESPACE_ROOT = 'Notrinos\\Extension\\';

	/** Core files, relative to the application root, whose constants are defined after the extension hooks load. */
	const LATE_CORE_CONSTANT_FILES = array('includes/access_levels.inc', 'includes/types.inc');

	/** @var array<string,string[]> Refused packages and why, in this request. */
	private static $refused = array();

	/** @var array<string,string> Extension namespace prefix => package that holds it, in this request. */
	private static $namespaces = array();

	/** @var array<string,array<string,bool>> Application root => constants of its late core files, read once. */
	private static $lateCoreConstants = array();

	/**
	 * Decides whether an installed extension's hooks.php may load, and registers the extension's namespace.
	 *
	 * The caller includes the returned file in its own scope (hooks.php files may expect the page's globals). A file
	 * already loaded in this request is returned again, so a repeated include_once stays a no-op.
	 *
	 * @param array  $extension Entry of $installed_extensions: at least 'package' and 'path' (relative to $root).
	 * @param string $root      Application root ($path_to_root).
	 * @return string|null The hooks.php path to include, or null when the extension has none or is refused.
	 */
	public static function admit(array $extension, $root)
	{
		$package = isset($extension['package']) ? (string)$extension['package'] : '';
		$path = isset($extension['path']) ? trim((string)$extension['path'], '/\\') : '';
		if ($package === '' || $path === '' || isset(self::$refused[$package]))
			return null;
		$folder = $root.'/'.$path;
		$hooks_file = $folder.'/hooks.php';
		if (!is_file($hooks_file)) {
			if (!self::namespaceClash($package, $folder))
				self::registerNamespace($package, $folder);
			return null;
		}
		$real_path = realpath($hooks_file);
		if ($real_path !== false && in_array($real_path, get_included_files(), true))
			return $hooks_file;

		$clashes = self::clashes($hooks_file, $root);
		$namespace_clash = self::namespaceClash($package, $folder);
		if ($namespace_clash !== null)
			$clashes[] = $namespace_clash;
		if ($clashes) {
			self::$refused[$package] = $clashes;
			error_log('NotrinosERP: extension '.$package.' is not loaded: '.implode('; ', $clashes));
			return null;
		}
		self::registerNamespace($package, $folder);
		return $hooks_file;
	}

	/**
	 * Whether the package was refused in this request.
	 *
	 * @param string $package Extension package name.
	 * @return bool
	 */
	public static function isRefused($package)
	{
		return isset(self::$refused[(string)$package]);
	}

	/**
	 * Refused packages of this request with their reasons.
	 *
	 * @return array<string,string[]>
	 */
	public static function refused()
	{
		return self::$refused;
	}

	/**
	 * The names a hooks.php file would declare that are already taken, as readable reasons.
	 *
	 * @param string      $file PHP file to read.
	 * @param string|null $root Application root, to count the constants of the late core files; null skips them.
	 * @return string[] One reason per clash; empty when the file can load.
	 */
	public static function clashes($file, $root = null)
	{
		$declared = self::declarations($file);
		$reasons = array();
		$functions = get_defined_functions();
		$taken = array(
			'functions' => array_flip(array_merge($functions['internal'], $functions['user'])),
			'classes' => array_flip(array_map('strtolower',
				array_merge(get_declared_classes(), get_declared_interfaces(), get_declared_traits()))),
		);
		$taken_constants = get_defined_constants();
		$late_constants = ($root !== null && $declared['constants']) ? self::lateCoreConstants($root) : array();

		foreach (array('function' => 'functions', 'class' => 'classes') as $kind => $key) {
			$seen = array();
			foreach ($declared[$key] as $name) {
				$lower = strtolower($name);
				if (isset($seen[$lower]))
					$reasons[] = $kind.' '.$name.' is declared twice in the file';
				elseif (isset($taken[$key][$lower]))
					$reasons[] = $kind.' '.$name.' is already declared';
				$seen[$lower] = true;
			}
		}
		foreach (array_unique($declared['constants']) as $name) {
			if (array_key_exists($name, $taken_constants))
				$reasons[] = 'constant '.$name.' is already defined';
			elseif (isset($late_constants[$name]))
				$reasons[] = 'constant '.$name.' is defined by the core';
		}
		return $reasons;
	}

	/**
	 * Names a PHP file declares unconditionally at its top level, read with the tokenizer (the file is not run).
	 *
	 * A declaration counts when it starts a statement at the top level of the file or of a namespace block. Names
	 * are qualified with their namespace. define() counts only with a literal name as a statement of its own, so
	 * defined('NAME') or define('NAME', 1) is a guarded definition and is not counted.
	 *
	 * @param string $file PHP file to read.
	 * @return array{functions:string[],classes:string[],constants:string[]}
	 */
	public static function declarations($file)
	{
		$found = array('functions' => array(), 'classes' => array(), 'constants' => array());
		$source = @file_get_contents($file);
		if (!is_string($source))
			return $found;
		$tokens = array();
		foreach (token_get_all($source) as $token) {
			if (is_array($token) && in_array($token[0], array(T_WHITESPACE, T_COMMENT, T_DOC_COMMENT, T_OPEN_TAG, T_INLINE_HTML), true))
				continue;
			$tokens[] = (is_array($token) && $token[0] === T_CLOSE_TAG) ? ';' : $token;
		}
		$count = count($tokens);
		$namespace = '';
		$depth = 0;
		$top = 0;
		$namespace_block_pending = false;
		for ($i = 0; $i < $count; $i++) {
			$token = $tokens[$i];
			$id = is_array($token) ? $token[0] : null;
			$text = is_array($token) ? $token[1] : $token;
			if ($text === '{' || $id === T_CURLY_OPEN || $id === T_DOLLAR_OPEN_CURLY_BRACES) {
				$depth++;
				if ($namespace_block_pending) {
					$top = $depth;
					$namespace_block_pending = false;
				}
				continue;
			}
			if ($text === '}') {
				$depth--;
				if ($depth < $top) {
					$top = 0;
					$namespace = '';
				}
				continue;
			}
			if ($depth !== $top || $id === null)
				continue;
			$next = isset($tokens[$i + 1]) ? $tokens[$i + 1] : null;
			if ($id === T_NAMESPACE && $depth === 0) {
				if (is_array($next) && in_array($next[0], array(T_STRING, T_NAME_QUALIFIED), true)) {
					$namespace = $next[1];
					$following = isset($tokens[$i + 2]) ? $tokens[$i + 2] : null;
					$namespace_block_pending = ($following === '{');
				} elseif ($next === '{') {
					$namespace = '';
					$namespace_block_pending = true;
				}
				continue;
			}
			if (!self::startsStatement($tokens, $i))
				continue;
			if ($id === T_FUNCTION) {
				$name_at = ($next === '&') ? $i + 2 : $i + 1;
				if (isset($tokens[$name_at]) && is_array($tokens[$name_at]) && $tokens[$name_at][0] === T_STRING)
					$found['functions'][] = self::qualify($namespace, $tokens[$name_at][1]);
			} elseif (in_array($id, array(T_CLASS, T_INTERFACE, T_TRAIT, T_ENUM), true)) {
				if (is_array($next) && $next[0] === T_STRING)
					$found['classes'][] = self::qualify($namespace, $next[1]);
			} elseif ($id === T_CONST) {
				foreach (self::constStatementNames($tokens, $i) as $name)
					$found['constants'][] = self::qualifyConstant($namespace, $name);
			} elseif (in_array($id, array(T_STRING, T_NAME_FULLY_QUALIFIED), true) && strtolower(ltrim($text, '\\')) === 'define'
				&& $next === '(' && isset($tokens[$i + 2]) && is_array($tokens[$i + 2])
				&& $tokens[$i + 2][0] === T_CONSTANT_ENCAPSED_STRING) {
				$name = ltrim(substr($tokens[$i + 2][1], 1, -1), '\\');
				if ($name !== '')
					$found['constants'][] = $name;
			}
		}
		return $found;
	}

	/**
	 * The namespace prefix an extension package gets, or null when the name cannot make one.
	 *
	 * @param string $package Extension package name, e.g. import_export_item.
	 * @return string|null e.g. Notrinos\Extension\ImportExportItem\
	 */
	public static function namespaceFor($package)
	{
		$parts = preg_split('/[^A-Za-z0-9]+/', (string)$package, -1, PREG_SPLIT_NO_EMPTY);
		if (!$parts)
			return null;
		$name = implode('', array_map('ucfirst', $parts));
		if (!preg_match('/^[A-Za-z]/', $name))
			return null;
		return self::NAMESPACE_ROOT.$name.'\\';
	}

	/**
	 * Whether the token at $index starts a statement: nothing, ';', '{', '}' or ']' (an attribute) comes before it,
	 * skipping class modifiers and a leading '@'.
	 *
	 * @param array $tokens Significant tokens.
	 * @param int   $index  Position of the declaring token.
	 * @return bool
	 */
	private static function startsStatement(array $tokens, $index)
	{
		for ($p = $index - 1; $p >= 0; $p--) {
			$token = $tokens[$p];
			if (is_array($token) && in_array($token[0], array(T_ABSTRACT, T_FINAL, T_READONLY), true))
				continue;
			if ($token === '@')
				continue;
			return in_array($token, array(';', '{', '}', ']'), true);
		}
		return true;
	}

	/**
	 * Names a top-level const statement declares (const A = 1, B = 2;), skipping commas inside values.
	 *
	 * @param array $tokens Significant tokens.
	 * @param int   $index  Position of the const keyword.
	 * @return string[]
	 */
	private static function constStatementNames(array $tokens, $index)
	{
		$names = array();
		$nesting = 0;
		$expect_name = true;
		for ($j = $index + 1, $count = count($tokens); $j < $count; $j++) {
			$token = $tokens[$j];
			if ($nesting === 0 && $token === ';')
				break;
			if ($expect_name) {
				if (is_array($token) && $token[0] === T_STRING)
					$names[] = $token[1];
				$expect_name = false;
				continue;
			}
			if (in_array($token, array('(', '['), true) || (is_array($token) && $token[0] === T_CURLY_OPEN))
				$nesting++;
			elseif (in_array($token, array(')', ']'), true))
				$nesting--;
			elseif ($nesting === 0 && $token === ',')
				$expect_name = true;
		}
		return $names;
	}

	/**
	 * Function or class name with its namespace.
	 *
	 * @param string $namespace Namespace, empty for the global one.
	 * @param string $name      Declared name.
	 * @return string
	 */
	private static function qualify($namespace, $name)
	{
		return $namespace === '' ? $name : $namespace.'\\'.$name;
	}

	/**
	 * Constant name with its namespace, as get_defined_constants() reports it (the namespace part in lower case).
	 *
	 * @param string $namespace Namespace, empty for the global one.
	 * @param string $name      Declared name.
	 * @return string
	 */
	private static function qualifyConstant($namespace, $name)
	{
		return $namespace === '' ? $name : strtolower($namespace).'\\'.$name;
	}

	/**
	 * Constants the late core files define, read once per request and root with a pattern (they define with literal
	 * names; the tokenizer would cost about 2 ms per request).
	 *
	 * @param string $root Application root.
	 * @return array<string,bool>
	 */
	private static function lateCoreConstants($root)
	{
		if (!isset(self::$lateCoreConstants[$root])) {
			$constants = array();
			foreach (self::LATE_CORE_CONSTANT_FILES as $file) {
				$source = @file_get_contents($root.'/'.$file);
				if (is_string($source) && preg_match_all("/\\bdefine\\s*\\(\\s*['\"]([A-Za-z_][A-Za-z0-9_]*)['\"]/", $source, $matches))
					foreach ($matches[1] as $name)
						$constants[$name] = true;
			}
			self::$lateCoreConstants[$root] = $constants;
		}
		return self::$lateCoreConstants[$root];
	}

	/**
	 * Why the package cannot take its namespace (another package holds it), or null.
	 *
	 * @param string $package Extension package name.
	 * @param string $folder  Extension folder.
	 * @return string|null
	 */
	private static function namespaceClash($package, $folder)
	{
		if (!is_dir($folder.'/src'))
			return null;
		$prefix = self::namespaceFor($package);
		if ($prefix === null)
			return 'package name '.$package.' makes no namespace for its src/ classes';
		if (isset(self::$namespaces[$prefix]) && self::$namespaces[$prefix] !== $package)
			return 'namespace '.$prefix.' belongs to extension '.self::$namespaces[$prefix];
		return null;
	}

	/**
	 * Maps the extension's namespace to its src/ folder in the Composer class loader.
	 *
	 * @param string $package Extension package name.
	 * @param string $folder  Extension folder.
	 * @return void
	 */
	private static function registerNamespace($package, $folder)
	{
		$prefix = self::namespaceFor($package);
		if ($prefix === null || !is_dir($folder.'/src') || isset(self::$namespaces[$prefix]))
			return;
		$loaders = \Composer\Autoload\ClassLoader::getRegisteredLoaders();
		if (!$loaders)
			return;
		reset($loaders)->addPsr4($prefix, $folder.'/src');
		self::$namespaces[$prefix] = $package;
	}
}
