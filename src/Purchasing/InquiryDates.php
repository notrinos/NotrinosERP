<?php

namespace Notrinos\Purchasing;

/** Date range of a purchasing inquiry, where a cleared date sets no limit. */
final class InquiryDates
{
    /**
     * Read the posted range. The first visit shows the default range. A date that the user clears stays
     * empty, so an older open document can still be found.
     *
     * @return array{from: string, to: string, valid: bool} Dates in the user's format, empty for no limit
     */
    public static function read(string $fromField, string $toField, string $defaultFrom): array
    {
        $from = $_POST[$fromField] = trim((string)get_post($fromField, $defaultFrom));
        $to = $_POST[$toField] = trim((string)get_post($toField, Today()));
        $valid = ($from === '' || is_date($from)) && ($to === '' || is_date($to))
            && ($from === '' || $to === '' || !date1_greater_date2($from, $to));
        if (!$valid) {
            display_error(_('Enter a valid date range.'));
        }
        return ['from' => $from, 'to' => $to, 'valid' => $valid];
    }

    /**
     * Read the period of a purchasing report, which always needs both dates. The first visit reports the
     * fiscal year to date, and the fields show it.
     *
     * @return array{from: string, to: string, valid: bool} Dates in the user's format
     */
    public static function period(string $fromField, string $toField): array
    {
        $from = $_POST[$fromField] = trim((string)get_post($fromField, begin_fiscalyear()));
        $to = $_POST[$toField] = trim((string)get_post($toField, Today()));
        $valid = is_date($from) && is_date($to) && !date1_greater_date2($from, $to);
        if (!$valid) {
            display_error(_('Enter a valid date range.'));
        }
        return ['from' => $from, 'to' => $to, 'valid' => $valid];
    }

    /** Print both dates without replacing a cleared one by today. */
    public static function cells(string $fromField, string $toField): void
    {
        date_cells(_('from:'), $fromField, _('Leave empty for no limit'), null, 0, 0, 1001);
        date_cells(_('to:'), $toField, _('Leave empty for no limit'), null, 0, 0, 1001);
    }
}
