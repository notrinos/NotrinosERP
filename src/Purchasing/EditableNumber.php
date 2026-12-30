<?php

namespace Notrinos\Purchasing;

/** Prepare stored values for fields parsed by user_numeric(), without rounding or grouping. */
final class EditableNumber
{
    /** Use the buyer's decimal separator even for quantity breaks and calculated scores. */
    public static function format($value): string
    {
        global $SysPrefs;

        return str_replace('.', $SysPrefs->decseps[user_dec_sep()], (string)$value);
    }
}
