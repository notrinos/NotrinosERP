<?php

namespace Notrinos\Security;

use InvalidArgumentException;

/** Encode role grants without renumbering any existing access area or section. */
final class AreaCode
{
    private const LEGACY_INDEX_MASK = 255;
    private const MAX_INDEX = 65535;

    /** Keep the historic integer through index 255. Store larger indices as explicit pairs. */
    public static function encode(int $section, int $index): int|string
    {
        if ($section <= 0 || ($section & self::LEGACY_INDEX_MASK) !== 0
            || $index < 0 || $index > self::MAX_INDEX) {
            throw new InvalidArgumentException('Invalid security area section or index.');
        }

        return $index <= self::LEGACY_INDEX_MASK ? $section | $index : $section.':'.$index;
    }

    /** Normalize a stored or registered code and reject malformed or ambiguous values. */
    public static function normalize(int|string $code): int|string|null
    {
        $numeric = (int) $code;
        if ((string) $numeric === (string) $code) {
            return $numeric > self::LEGACY_INDEX_MASK ? $numeric : null;
        }
        if (!preg_match('/\A([1-9][0-9]*):([1-9][0-9]{2,4})\z/', $code, $parts)) {
            return null;
        }
        $section = (int) $parts[1];
        $index = (int) $parts[2];
        if ((string) $section !== $parts[1] || ($section & self::LEGACY_INDEX_MASK) !== 0
            || $index <= self::LEGACY_INDEX_MASK || $index > self::MAX_INDEX) {
            return null;
        }

        return $code;
    }

    /** Read the full section identity, including any legacy extension namespace. */
    public static function section(int|string $code): ?int
    {
        $normalized = self::normalize($code);
        if ($normalized === null) {
            return null;
        }

        return is_int($normalized) ? $normalized & ~self::LEGACY_INDEX_MASK : (int) $normalized;
    }

    /** Keep only area codes assigned to enabled sections. */
    public static function enabled(array $areas, array $sections): array
    {
        $enabled = array_fill_keys($sections, true);
        $grants = [];
        foreach ($areas as $code) {
            $section = self::section($code);
            if ($section !== null && isset($enabled[$section])) {
                $grants[] = $code;
            }
        }

        return $grants;
    }
}
