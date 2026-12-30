<?php

namespace Notrinos\Core;

/** Compare the draft on screen with the header and children locked by the writer. */
final class AgreementRevision
{
    /**
     * Read the revision before populating the form. A concurrent change during
     * rendering may require a reload, but cannot grant stale values a new revision.
     */
    public static function forForm($family, $id)
    {
        if (!in_array($family, array('sales', 'purch'), true) || !$id)
            return '';
        $headers = db_query('SELECT * FROM '.TB_PREF.$family.'_agreements WHERE id='.(int)$id);
        $header = $headers ? db_fetch($headers) : false;
        if (!$header || $header['status'] !== 'draft')
            return '';
        $rows = db_query('SELECT * FROM '.TB_PREF.$family.'_agreement_lines WHERE agreement_id='.(int)$id.' ORDER BY id');
        if (!$rows)
            return '';
        $lines = array();
        while ($line = db_fetch($rows))
            $lines[] = $line;
        return self::fromRows($family, $header, $lines);
    }

    /** Include all terms and ordered children, even when their total is unchanged. */
    public static function fromRows($family, $header, $lines)
    {
        return hash('sha256', serialize(array(TB_PREF, $family, $header, $lines)));
    }
}
