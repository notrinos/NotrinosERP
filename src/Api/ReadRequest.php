<?php

namespace Notrinos\Api;

/** Strict HTTP parsing and response handling for the public v1 controller. */
final class ReadRequest
{
    /** Parse only a named collection from the original URL, with no path decoding or aliasing. */
    public static function collection(string $uri): ?string
    {
        $path = explode('?', $uri, 2)[0];
        return preg_match('~\A/(?:[^/?]+/)*api/v1/([a-z][a-z-]*)\z~D', $path, $parts) ? $parts[1] : null;
    }

    /** Accept one limit and one cursor, with no credentials, body parameters or company override. */
    public static function page(string $rawQuery, string $collection): ?array
    {
        if (strlen($rawQuery) > 540) {
            return null;
        }
        $query = [];
        foreach ($rawQuery === '' ? [] : explode('&', $rawQuery) as $pair) {
            if (!preg_match('/\A(limit|cursor)=([a-zA-Z0-9_-]+)\z/D', $pair, $matches) || isset($query[$matches[1]])) {
                return null;
            }
            $query[$matches[1]] = $matches[2];
        }
        $limit = $query['limit'] ?? '50';
        if (!preg_match('/\A([1-9][0-9]?|100)\z/D', $limit)) {
            return null;
        }
        $after = isset($query['cursor']) ? ReadCatalog::decodeCursor($collection, $query['cursor']) : [];
        return $after === null ? null : [(int) $limit, $after];
    }

    /** Send non-cacheable JSON with fixed error messages that never include request data. */
    public static function respond(int $status, ?array $page = null): never
    {
        $errors = [
            400 => 'invalid_request', 401 => 'authentication_required', 403 => 'access_denied',
            404 => 'not_found', 405 => 'method_not_allowed', 426 => 'secure_transport_required',
            429 => 'rate_limit_exceeded', 503 => 'service_unavailable',
        ];
        $body = json_encode($page ?? ['error' => $errors[$status]], JSON_THROW_ON_ERROR | JSON_INVALID_UTF8_SUBSTITUTE);
        header('Cache-Control: no-store');
        header('X-Content-Type-Options: nosniff');
        header('Content-Type: application/json; charset=utf-8');
        if ($status === 405) {
            header('Allow: GET');
        } elseif ($status === 401) {
            header('WWW-Authenticate: Bearer realm="NotrinosERP API v1"');
        }
        http_response_code($status);
        echo $body;
        exit;
    }
}
