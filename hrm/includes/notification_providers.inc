<?php
/**
 * Return a factory for HRM and regulatory notifications for the signed-in user.
 */
return static function ($user_id, $access) {
	require_once __DIR__.'/hrm_notification_provider.inc';
	require_once __DIR__.'/payroll/payroll_regulatory_update_notification_provider.inc';

	return array(
		new HrmNotificationProvider($user_id, $access),
		new PayCtry007NotificationProvider($user_id),
	);
};
