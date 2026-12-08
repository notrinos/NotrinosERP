<?php
$path_to_root = '..';
$page_security = 'SA_OPEN'; // The response checks each destination's area.

header('Cache-Control: private, no-store');
header('X-Content-Type-Options: nosniff');

// Bootstrap can render a login page or a database error. Neither belongs in
// this JSON response.
ob_start(static function ($output) {
	$authenticated = isset($_SESSION['wa_current_user']) && $_SESSION['wa_current_user']->logged_in();
	$response = $GLOBALS['record_search_response'] ?? array($authenticated ? 503 : 401, array());
	if (!headers_sent()) {
		header_remove('Location');
		header('Content-Type: application/json; charset=UTF-8');
		http_response_code($response[0]);
	}
	return json_encode($response[1], JSON_INVALID_UTF8_SUBSTITUTE);
});

if ($_SERVER['REQUEST_METHOD'] !== 'POST' || $_GET || $_FILES
	|| array_diff(array_keys($_POST), array('term', '_token'))) {
	$GLOBALS['record_search_response'] = array(400, array());
	exit;
}

// Capture the literal term before the shared bootstrap HTML-encodes input.
$term = isset($_POST['term']) && is_string($_POST['term']) ? trim($_POST['term']) : '';
if (strlen($term) < 2 || strlen($term) > 120 || preg_match('//u', $term) !== 1
	|| preg_match('/[\x00-\x1f\x7f]/', $term)) {
	$GLOBALS['record_search_response'] = array(400, array());
	exit;
}

include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/reporting/includes/report_access_scope.inc');

if (!csrf_token_is_valid() || !$SysPrefs->db_ok || page_security_request_is_refused('SA_OPEN')) {
	$GLOBALS['record_search_response'] = array(403, array());
	exit;
}

$GLOBALS['record_search_response'] = array(200, \Notrinos\Navigation\RecordSearch::search($term));
