<?php
namespace Notrinos\Inventory;

/**
 * Quantities of items that are counted in whole pieces.
 *
 * The unit of the item says how many decimals a quantity can have. A unit that leaves this to the preferences of the user
 * has no limit here.
 */
final class WholeUnits
{
	/**
	 * Why a quantity cannot be used for an item.
	 *
	 * @param string $stock_id Item code
	 * @param mixed $quantity Quantity
	 * @param mixed $held Quantity that these goods are taken from, or null. A part that is already there can leave, when
	 *                    only whole units stay behind.
	 * @return string Refusal, or an empty string
	 */
	public static function refusal($stock_id, $quantity, $held = null)
	{
		$decimals = self::decimals($stock_id);
		if ($decimals === null || !is_numeric($quantity) || self::fits($quantity, $decimals))
			return '';
		if (is_numeric($held) && $held >= $quantity && self::fits($held - $quantity, $decimals))
			return '';
		return $decimals === 0 ? sprintf(_('Item %s is counted in whole units. Enter a quantity without decimals.'), $stock_id)
			: sprintf(_('The unit of item %s has %d decimals. Enter a quantity with no more than that.'), $stock_id, $decimals);
	}

	/** Whether the unit of an item limits the decimals of a quantity. */
	public static function limited($stock_id)
	{
		return self::decimals($stock_id) !== null;
	}

	/** Decimals of the unit of an item, or null when the unit sets no limit. */
	private static function decimals($stock_id)
	{
		$unit = db_fetch_row(db_query('SELECT unit.decimals FROM '.TB_PREF.'item_units unit JOIN '.TB_PREF.'stock_master item ON item.units=unit.abbr
			WHERE item.stock_id='.db_escape($stock_id).' LIMIT 1', 'could not read the unit of the item'));
		return $unit && $unit[0] !== null && (int)$unit[0] >= 0 ? (int)$unit[0] : null;
	}

	/** Whether a quantity has no more than the given decimals. Quantities are kept with eight at most. */
	private static function fits($quantity, $decimals)
	{
		return abs(round((float)$quantity, $decimals) - (float)$quantity) < 0.00000001;
	}
}
