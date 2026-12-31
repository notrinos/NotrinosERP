<?php

namespace Notrinos\Core;

/** Validate localized amounts before the conventional numeric conversion. */
final class UserAmount
{
    /** Accept grouped whole numbers without rounding a fraction or overflowing an INT. */
    public static function whole($input, int $minimum = 0)
    {
        global $SysPrefs;
        if (!is_scalar($input) || str_contains((string)$input, $SysPrefs->decseps[user_dec_sep()]))
            return false;
        $value = self::parse($input);
        return is_int($value) && $value >= $minimum && $value <= 2147483647 ? $value : false;
    }

    /** Parse a finite amount in the user's format, checking grouping before removing separators. */
    public static function parse($input)
    {
        global $SysPrefs;
        if (!is_scalar($input))
            return false;
        $text = trim((string)$input);
        $group = preg_quote($SysPrefs->thoseps[user_tho_sep()], '/');
        $decimal = preg_quote($SysPrefs->decseps[user_dec_sep()], '/');
        $whole = $group === '' ? '[0-9]+' : '(?:[0-9]+|[0-9]{1,3}(?:'.$group.'[0-9]{3})+)';
        if (!preg_match('/^[+-]?(?:'.$whole.'(?:'.$decimal.'[0-9]*)?|'.$decimal.'[0-9]+)$/D', $text))
            return false;
        $value = user_numeric($text);
        return $value !== false && is_finite($value) ? $value : false;
    }
}
