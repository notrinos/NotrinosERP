<?php

namespace Notrinos\Api;

use Notrinos\Security\AreaCode;
use PDO;
use RuntimeException;

/** Authenticate and constrain a machine integration independently of browser sessions. */
final class IntegrationAccess
{
    private const REQUESTS_PER_MINUTE = 120;

    /** Match a bearer digest to a single unexpired company and role grant. */
    public static function grant(array $server, array $grants): ?array
    {
        $authorization = $server['HTTP_AUTHORIZATION'] ?? '';
        $redirected = $server['REDIRECT_HTTP_AUTHORIZATION'] ?? '';
        if ($authorization !== '' && $redirected !== '' && $authorization !== $redirected) {
            return null;
        }
        if (!preg_match('/\ABearer ([a-f0-9]{64})\z/iD', $authorization ?: $redirected, $matches)) {
            return null;
        }
        $digest = hash('sha256', $matches[1]);
        $grant = $grants[$digest] ?? null;
        if (!is_array($grant) || !is_int($grant['company'] ?? null) || $grant['company'] < 0
            || !is_int($grant['role'] ?? null) || $grant['role'] < 1
            || !is_string($grant['integration'] ?? null) || !preg_match('/\A[a-zA-Z0-9_-]{1,48}\z/D', $grant['integration'])
            || !is_int($grant['expires_at'] ?? null) || $grant['expires_at'] <= time()
            || !is_array($grant['areas'] ?? null) || !array_is_list($grant['areas'])) {
            return null;
        }
        return $grant;
    }

    /** Validate the same enabled section and area required by a company browser role. */
    public static function permits(PDO $db, string $prefix, array $grant, string $area, array $securityAreas): bool
    {
        $code = $securityAreas[$area][0] ?? 0;
        if (!$code || !in_array($area, $grant['areas'], true)) {
            return false;
        }
        $section = AreaCode::section($code);
        if ($section === null || ($section === SS_SADMIN && $grant['company'] !== 0)) {
            return false;
        }
        $statement = $db->prepare(ReadCatalog::tableNames(
            'SELECT sections, areas FROM #security_roles WHERE id=? AND inactive=0', $prefix));
        $statement->execute([$grant['role']]);
        $role = $statement->fetch(PDO::FETCH_ASSOC);
        return $role && in_array((string) $section, explode(';', (string) $role['sections']), true)
            && in_array((string) $code, explode(';', (string) $role['areas']), true);
    }

    /** Charge one request to a shared, private counter and return seconds to wait if it is full. */
    public static function takeRequest(string $directory, array $webRoots, array $grant): int
    {
        $realPath = realpath($directory);
        if ($realPath === false || !is_dir($realPath)) {
            throw new RuntimeException('API counter directory unavailable');
        }
        $counterPath = strtolower(str_replace('\\', '/', rtrim($realPath, '/\\'))).'/';
        foreach ($webRoots as $root) {
            $realRoot = realpath($root);
            if ($realRoot === false
                || str_starts_with($counterPath, strtolower(str_replace('\\', '/', rtrim($realRoot, '/\\'))).'/')) {
                throw new RuntimeException('API counter directory must be private');
            }
        }
        $file = $realPath.DIRECTORY_SEPARATOR.hash('sha256', $grant['company'].':'.$grant['integration']).'.state';
        $counter = @fopen($file, 'c+b');
        if (!$counter) {
            throw new RuntimeException('API counter unavailable');
        }
        try {
            if (!flock($counter, LOCK_EX)) {
                throw new RuntimeException('API counter lock unavailable');
            }
            $state = stream_get_contents($counter, 64);
            if ($state === false || ($state !== '' && !preg_match('/\A([0-9]{1,12}) ([0-9]{1,3})\z/D', $state, $previous))) {
                throw new RuntimeException('API counter invalid');
            }
            $now = time();
            $window = intdiv($now, 60);
            $count = isset($previous) && (int) $previous[1] >= $window ? (int) $previous[2] : 0;
            if ($count >= self::REQUESTS_PER_MINUTE) {
                return 60 - ($now % 60);
            }
            $updated = $window.' '.($count + 1);
            if (!rewind($counter) || !ftruncate($counter, 0)
                || fwrite($counter, $updated) !== strlen($updated) || !fflush($counter)) {
                throw new RuntimeException('API counter update failed');
            }
            return 0;
        } finally {
            fclose($counter);
        }
    }
}
