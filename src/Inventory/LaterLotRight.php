<?php

namespace Notrinos\Inventory;

/** The right to issue a later lot while Enforce FEFO is on. It is used on purpose, with a tick box on the document. */
final class LaterLotRight
{
    const FIELD = 'issue_later_lot';

    /** Whether the current user can make an exception now. */
    public static function isOffered(): bool
    {
        return get_company_pref('enforce_fefo') == 1 && $_SESSION['wa_current_user']->can_access('SA_FEFO_EXCEPTION');
    }

    /**
     * Decide about a lot that Enforce FEFO refuses.
     *
     * @param string $refusal Reason from get_fefo_refusal()
     * @return string '' when the user made an exception, otherwise the message to show
     */
    public static function decide(string $refusal): string
    {
        if ($refusal === '' || !self::isOffered())
            return $refusal;
        return empty($_POST[self::FIELD]) ? $refusal.' '._('To make an exception, tick Issue a later lot.') : '';
    }

    /** Show the tick box below the first lot field of a form. */
    public static function showTickBox(): void
    {
        static $shown = false;
        if ($shown || !self::isOffered())
            return;
        $shown = true;
        echo '<div style="margin-top:4px;">';
        check(_('Issue a later lot'), self::FIELD, null, false, _('Enforce FEFO is on. Tick this to issue a lot although an earlier one is still in stock.'));
        echo '</div>';
    }
}
