<?php

$widget = new Widget();
$widget->setTitle(_('Doc Expiry'));
$widget->Start();

if($widget->checkSecurity('SA_EMPLOYEE')) {
	$value = dashboard_count_expiring_employee_documents(date2sql(Today()));
	render_dashboard_small_stat_card(_('Doc Expiry'), $value, 'clock', 'info');
}

$widget->End();