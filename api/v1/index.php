<?php
/** Machine-authenticated read-only access to one company's business records. */

use Notrinos\Api\IntegrationAccess;
use Notrinos\Api\ReadCatalog;
use Notrinos\Api\ReadRequest;

$path_to_root = dirname(__DIR__, 2);
require_once $path_to_root.'/vendor/autoload.php';
require_once $path_to_root.'/includes/session_security.inc';

if (!session_transport_is_https()) {
    ReadRequest::respond(426);
}
if (($_SERVER['REQUEST_METHOD'] ?? '') !== 'GET') {
    ReadRequest::respond(405);
}
$collection = ReadRequest::collection($_SERVER['REQUEST_URI'] ?? '');
$area = ReadCatalog::collections()[$collection][0] ?? null;
if ($area === null) {
    ReadRequest::respond(404);
}
$page = ReadRequest::page($_SERVER['QUERY_STRING'] ?? '', $collection);
if ($page === null || !empty($_SERVER['CONTENT_LENGTH']) || isset($_SERVER['HTTP_TRANSFER_ENCODING'])) {
    ReadRequest::respond(400);
}
$grants = json_decode((string) getenv('NOTRINOS_API_V1_GRANTS'), true, 8);
if (!is_array($grants) || $grants === []) {
    ReadRequest::respond(503);
}
$grant = IntegrationAccess::grant($_SERVER, $grants);
if ($grant === null) {
    ReadRequest::respond(401);
}

ini_set('display_errors', '0');
try {
    $retryAfter = IntegrationAccess::takeRequest((string) getenv('NOTRINOS_API_V1_RATE_DIR'),
        [$path_to_root, $_SERVER['DOCUMENT_ROOT'] ?? $path_to_root], $grant);
    if ($retryAfter > 0) {
        header('Retry-After: '.$retryAfter);
        ReadRequest::respond(429);
    }

    require $path_to_root.'/config_db.php';
    require_once $path_to_root.'/includes/db/connect_db.inc';
    require_once $path_to_root.'/includes/lang/language.inc';
    require_once $path_to_root.'/includes/access_levels.inc';
    require_once $path_to_root.'/includes/transaction_types.inc';
    require_once $path_to_root.'/includes/current_user.inc';
    $company = $db_connections[$grant['company']] ?? null;
    if (!is_array($company) || empty($company['dbname']) || !isset($company['tbpref'])
        || !extension_loaded('pdo_mysql')) {
        ReadRequest::respond(503);
    }
    $connection = db_pdo_create_connection($company);
    if (!$connection instanceof PDO) {
        ReadRequest::respond(503);
    }
    $connection->exec('SET SESSION TRANSACTION READ ONLY');
    $connection->exec('SET NAMES utf8mb4');
    $prefix = $company['tbpref'];
    if (!IntegrationAccess::permits($connection, $prefix, $grant, $area, $security_areas)) {
        ReadRequest::respond(403);
    }
    if ($collection === 'employees') {
        require_once $path_to_root.'/includes/module_registry.inc';
        $manifest = module_registry()['hrm'] ?? null;
        if ($manifest === null) {
            ReadRequest::respond(404);
        }
        $switch = $connection->prepare(ReadCatalog::tableNames('SELECT value FROM #sys_prefs WHERE name=?', $prefix));
        $switch->execute([$manifest['switch']]);
        if (empty($switch->fetchColumn())) {
            ReadRequest::respond(404);
        }
    }
    $body = ReadCatalog::page($connection, $prefix, $collection, $page[0], $page[1]);
    error_log('NotrinosERP API v1 read integration='.$grant['integration'].' company='.$grant['company'].' collection='.$collection);
    ReadRequest::respond(200, $body);
} catch (Throwable $exception) {
    error_log('NotrinosERP API v1 read failed for collection='.$collection);
    ReadRequest::respond(503);
}
