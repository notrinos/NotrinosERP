<?php

namespace Notrinos\Inventory;

/**
 * The pages for items, transfers and adjustments also serve fixed assets, with a right of their own.
 *
 * The right follows the mode, so a document or record of one mode must not hold goods of the other one.
 */
final class AssetMode
{
    /**
     * Why an item does not belong to the mode of the page.
     *
     * @param mixed $stock_id   Item code as it was sent, blank or unknown codes are left to the page
     * @param bool  $asset_mode Whether the page works on fixed assets
     * @return string Refusal, or an empty string
     */
    public static function refusal($stock_id, $asset_mode): string
    {
        if (!is_scalar($stock_id) || (string)$stock_id === '')
            return '';
        $item = db_fetch(db_query("SELECT mb_flag FROM ".TB_PREF."stock_master WHERE stock_id=".db_escape($stock_id), 'could not read the kind of the item'));
        if (!$item || ($item['mb_flag'] === 'F') === (bool)$asset_mode)
            return '';
        $code = htmlspecialchars((string)$stock_id, ENT_QUOTES, 'UTF-8', false);
        return $asset_mode ? sprintf(_('Item %s is not a fixed asset. Use the inventory pages for it.'), $code)
            : sprintf(_('Item %s is a fixed asset. Use the fixed asset pages for it.'), $code);
    }
}
