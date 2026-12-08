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

namespace Notrinos\Core\Notification;

/**
 * Core and first-party module notification sections.
 *
 * The provider files load when the notification manager is first used for a signed-in user, not in the bootstrap,
 * so requests that draw no notification bell (Ajax updates, popups, reports, redirects) never load them.
 */
final class CoreNotificationProviders
{
	/** @var bool Whether the providers are registered in this request. */
	private static $isRegistered = false;

	/**
	 * Registers providers for the signed-in user with the manager, once per request.
	 *
	 * Core sections register first, then providers from enabled modules. A section an extension
	 * registered first is kept.
	 *
	 * @param \NotificationManager $manager Manager to register the providers with.
	 * @return void
	 */
	public static function register($manager)
	{
		global $path_to_root; // the provider files load in this scope and may read it

		if (self::$isRegistered || !isset($_SESSION['wa_current_user']) || !$_SESSION['wa_current_user']->logged_in())
			return;
		self::$isRegistered = true;

		require_once(__DIR__.'/../../../includes/approval/approval_notification_provider.inc');
		require_once(__DIR__.'/../../../purchasing/includes/purchase_notification_provider.inc');
		require_once(__DIR__.'/../../../sales/includes/sales_notification_provider.inc');
		require_once($path_to_root.'/includes/module_registry.inc');

		$user_id = (int)$_SESSION['wa_current_user']->user;
		$access = (int)$_SESSION['wa_current_user']->access;
		$providers = array(
			new \ApprovalNotificationProvider($user_id, $access),
			new \PurchaseNotificationProvider($user_id, $access),
			new \SalesNotificationProvider($user_id, $access),
		);
		foreach (module_registry() as $module) {
			if ($module['notifications'] === null || !module_enabled($module['id']))
				continue;
			$factory = require $module['notifications'];
			if (!$factory instanceof \Closure)
				throw new \UnexpectedValueException('The notification provider factory for '.$module['id'].' must return a closure.');
			$providers = array_merge($providers, $factory($user_id, $access));
		}
		foreach ($providers as $provider)
			if (!$manager->hasProvider($provider->getSectionId()))
				$manager->registerProvider($provider);
	}
}
