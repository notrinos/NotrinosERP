<?php

namespace Notrinos\Core;

/** Validate localized amounts before the conventional numeric conversion. */
final class UserAmount
{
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
