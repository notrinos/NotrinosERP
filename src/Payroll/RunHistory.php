<?php

namespace Notrinos\Payroll;

/** Replay identities shared by live payroll workers and the release archive. */
final class RunHistory
{
    private const KEYS = [
        'lease' => ['lease_event_sha256'],
        'attempt' => ['attempt_sha256', 'run_item_id', 'attempt_no'],
        'checkpoint' => ['checkpoint_sha256', 'run_id', 'checkpoint_no'],
        'transition' => ['transition_sha256', 'run_id', 'resulting_version'],
        'quarantine' => ['quarantine_sha256', 'attempt_sha256'],
        'recovery' => ['recovery_sha256'],
    ];

    /** Preserve both original unique keys across key rotation, including unsigned IDs larger than PHP_INT_MAX. */
    public static function replayKeys(string $kind, array $row): array|false
    {
        if (!isset(self::KEYS[$kind])) {
            return false;
        }
        $values = [];
        foreach (self::KEYS[$kind] as $field) {
            $value = (string)($row[$field] ?? '');
            if (str_ends_with($field, '_sha256')) {
                if (!preg_match('/^[a-f0-9]{64}$/iD', $value)) {
                    return false;
                }
                $value = strtolower($value);
            } elseif (!preg_match('/^(?:0|[1-9][0-9]*)$/D', $value)) {
                return false;
            }
            $values[] = $value;
        }
        $prefix = 'payroll.run.'.$kind."\n";
        $keys = ['audit_replay_digest' => hash('sha256', $prefix.array_shift($values))];
        if ($values) {
            $keys['audit_replay_position'] = hash('sha256', $prefix.implode("\n", $values));
        }
        return $keys;
    }
}
