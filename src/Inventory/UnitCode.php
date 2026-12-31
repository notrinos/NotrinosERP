<?php

namespace Notrinos\Inventory;

/** Use the same item unit key for maintenance, CSV and saved references. */
final class UnitCode
{
    /** Count the unit as entered, before SQL quoting and HTML entity expansion. */
    public static function valid($code): bool
    {
        if (!is_string($code) || $code === '')
            return false;
        $text = htmlspecialchars_decode($code, ENT_QUOTES);
        return mb_strlen(strtr($text, array('<' => '&lt;', '>' => '&gt;')), 'UTF-8') <= 20;
    }

    /** Keep existing encoded keys. When escaping would overflow the column, quote the actual text. */
    public static function sql($code): string
    {
        if ($code === null)
            return 'NULL';
        $text = htmlspecialchars_decode((string)$code, ENT_QUOTES);
        if (mb_strlen(htmlspecialchars($text, ENT_QUOTES, 'UTF-8'), 'UTF-8') <= 20)
            return db_escape($code);
        // Unit labels also appear directly in legacy HTML reports. Keep markup escaped.
        $text = strtr($text, array('<' => '&lt;', '>' => '&gt;'));
        return "'" . db_escape_function($text) . "'";
    }

    /** Escape a stored code once for use in form controls and option values. */
    public static function html($code): string
    {
        return htmlspecialchars((string)$code, ENT_QUOTES, 'UTF-8', false);
    }
}
