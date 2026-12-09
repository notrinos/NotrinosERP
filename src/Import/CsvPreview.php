<?php

namespace Notrinos\Import;

use RuntimeException;

/** Bind an import preview and its settings to a signed-in actor and company. */
final class CsvPreview
{
    /** Compute the actor and connection identity without disclosing it to the client. */
    public static function scope(): string
    {
        global $db_connections;
        $user = $_SESSION['wa_current_user'] ?? null;
        if (!$user || empty($user->user) || !isset($user->cur_con, $db_connections[$user->cur_con])) {
            throw new RuntimeException(_('CSV preview requires an authenticated company.'));
        }
        $scope = [(string)$user->user, (string)$user->loginname, (string)$user->company, (string)$user->cur_con];
        foreach (['host', 'port', 'dbname', 'tbpref'] as $key) {
            $scope[] = (string)($db_connections[$user->cur_con][$key] ?? '');
        }
        return hash('sha256', serialize($scope));
    }

    /** Retain the exact bytes, chosen family and validated options outside the browser. */
    public static function create($bytes, $separator, int $type, array $allowed, array $settings = []): array
    {
        if (!is_string($bytes) || strlen($bytes) > 10 * 1024 * 1024 || !is_string($separator)
            || strlen($separator) !== 1 || !in_array($type, $allowed, true)) {
            throw new RuntimeException(_('Invalid CSV preview.'));
        }
        return ['version'=>1, 'scope'=>self::scope(), 'nonce'=>bin2hex(random_bytes(24)), 'created'=>time(),
            'bytes'=>$bytes, 'separator'=>$separator, 'type'=>$type, 'settings'=>$settings];
    }

    /** Refuse stale, superseded or cross-company confirmations before parsing. */
    public static function load($preview, $nonce, array $allowed): array
    {
        if (!isset($preview['version'], $preview['scope'], $preview['nonce'], $preview['created'],
                $preview['bytes'], $preview['separator'], $preview['type'])
            || $preview['version'] !== 1 || !is_string($nonce) || !hash_equals($preview['nonce'], $nonce)
            || !hash_equals($preview['scope'], self::scope()) || $preview['created'] > time()
            || time() - $preview['created'] > 1800 || !is_string($preview['bytes'])
            || strlen($preview['bytes']) > 10 * 1024 * 1024 || !is_string($preview['separator'])
            || strlen($preview['separator']) !== 1 || !in_array($preview['type'], $allowed, true)) {
            throw new RuntimeException(_('Your import preview has expired or changed. Please upload the file again.'));
        }
        return $preview;
    }
}
