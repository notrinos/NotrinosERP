<?php
namespace Notrinos\Core;

/** Shared PHP policy for the installer, upgrades, diagnostics and administrator warnings. */
final class PhpRequirements
{
	/** First fixed PHP releases for CVE-2026-109618 and CVE-2026-109619 (php.net, 21 October 2026). */
	public static function branchMinimums()
	{
		return array('8.2' => '8.2.35', '8.3' => '8.3.36', '8.4' => '8.4.27', '8.5' => '8.5.12');
	}

	/** The distribution exception covers only the security patch level, never the language minimum. */
	public static function supportsRelease($version, $distribution_patched = false)
	{
		if (!is_string($version) || preg_match('/-(?:dev|alpha|beta|RC)/i', $version) || !preg_match('/^(([0-9]+\.[0-9]+)\.[0-9]+)(?:[-+~].*)?$/D', $version, $match))
			return false;
		$minimums = self::branchMinimums();
		$branch = $match[2];
		if (!isset($minimums[$branch]))
			return version_compare($branch, array_key_last($minimums), '>');
		return $distribution_patched === true || version_compare($match[1], $minimums[$branch], '>=');
	}

	/** Read only the administrator's typed configuration value, never a form or company preference. */
	public static function supportsRuntime()
	{
		global $SysPrefs;
		return self::supportsRelease(PHP_VERSION, $SysPrefs->php_distribution_patched ?? false);
	}

	/** Use the same instructions on installation, upgrade and administrator pages. */
	public static function warning()
	{
		return sprintf(_('Update PHP before installing or upgrading. Minimum releases by branch are %s, or a later branch.'),
			implode(', ', self::branchMinimums()));
	}
}
