<?php
/*
	Headcount by department and employment type is a view of the Headcount page (hrm/inquiry/headcount.php).
	This address stays for old links and bookmarks and forwards there after the access check.
*/
$page_security = 'SA_HRMREPORTS';
$path_to_root = '../..';

include_once($path_to_root.'/includes/session.inc');

header('Location: '.$path_to_root.'/hrm/inquiry/headcount.php?show_by=department_employment_type');
exit;
