<?php
/**
 * An amount that a user entered, for code that keeps exact decimals.
 */
namespace Notrinos\Hrm;

final class EnteredAmount
{
	/**
	 * Read an amount in the number format of the user, without the loss of digits of a floating point number.
	 *
	 * @param string $name Field name
	 * @return string Digits with a point, or the text as entered when it is not a number
	 */
	public static function fromForm($name)
	{
		global $SysPrefs;
		$entered = trim((string)get_post($name));
		if (input_num($name) === false)
			return $entered;
		$amount = str_replace($SysPrefs->thoseps[user_tho_sep()], '', $entered);

		return str_replace($SysPrefs->decseps[user_dec_sep()], '.', $amount);
	}
}
