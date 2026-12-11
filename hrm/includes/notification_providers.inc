<?php
/**
 * Return a factory for HRM and regulatory notifications for the signed-in user.
 */
return static function ($user_id, $access) {
	require_once __DIR__.'/hrm_notification_provider.inc';
	$providers = array(new HrmNotificationProvider($user_id, $access));
	if (\Notrinos\Payroll\PayrollPro::countryPacksEnabled()) {
		require_once __DIR__.'/payroll/payroll_regulatory_update_notification_provider.inc';
		$providers[] = new PayCtry007NotificationProvider($user_id);
	}
	return $providers;
};
