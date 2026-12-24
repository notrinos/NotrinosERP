<?php
namespace Notrinos\Warehouse;

/**
 * Expired stock on deliveries. It is left out unless the user allows it on the line, after a refusal that names it.
 *
 * The tick box is delivery_expired_{line}. The hidden field delivery_expired_{line}_for holds the item, warehouse and
 * quantity that the user saw, so a delivery that needs anything else asks again.
 */
final class ExpiredStock
{
	/** @var array Questions of the last delivery by line number, '' where none is needed. */
	private static $asked = array();

	/** Forget the questions of an earlier delivery. */
	public static function start()
	{
		self::$asked = array();
	}

	/**
	 * Choose stock for one line: goods in date first, expired goods only for what is still missing.
	 *
	 * Expired goods are returned before the user allowed them too, so that the next line sees what is really left. The
	 * caller must not save anything while there are refusals.
	 *
	 * @param int|string $line_no  Line of the delivery.
	 * @param string     $stock_id Item code.
	 * @param string     $site     Warehouse.
	 * @param float      $quantity Quantity to deliver.
	 * @param array      $rows     Everything available in removal order, expired stock included.
	 * @param string     $field    Name of the quantity in a row.
	 * @param array      $refusals Messages for the user, one is added when the line cannot be saved.
	 * @return array Chosen rows with their quantity, empty when there is not enough stock at all.
	 */
	public static function choose($line_no, $stock_id, $site, $quantity, array $rows, $field, array &$refusals)
	{
		self::$asked[$line_no] = '';
		$today = date('Y-m-d');
		$expired = array_filter($rows, function($row) use ($today) { return !empty($row['expiry_date']) && $row['expiry_date'] < $today; });
		$chosen = $names = array();
		$left = (float)$quantity;
		foreach (array_diff_key($rows, $expired) as $row)
			self::take($row, $field, $left, $chosen);
		if ($left <= 0.000001)
			return $chosen;

		$missing = $left;
		$format = function($number) use ($stock_id) { return number_format2($number, get_qty_dec($stock_id)); };
		foreach ($expired as $row)
			$names[] = sprintf(_('%s: %s, expired %s'), htmlspecialchars(!empty($row['batch_no']) ? $row['batch_no'] : ($row['bin_code'] ?? ''), ENT_QUOTES, 'UTF-8'),
				$format($row[$field]), sql2date($row['expiry_date']));
		foreach ($expired as $row)
			self::take($row, $field, $left, $chosen);
		$message = sprintf(_('Item %s: %s needed at %s, but only %s in date.'), htmlspecialchars($stock_id, ENT_QUOTES, 'UTF-8', false), $format($quantity),
			htmlspecialchars($site, ENT_QUOTES, 'UTF-8', false), $format($quantity - $missing));
		if ($names)
			$message .= ' '.sprintf(_('Expired stock is left out (%s).'), implode('; ', $names));
		if ($left > 0.000001) {
			$refusals[] = $message.' '._('There is not enough stock for this line.');
			return array();
		}
		$question = self::question($stock_id, $site, $missing);
		if (!check_value('delivery_expired_'.$line_no) || get_post('delivery_expired_'.$line_no.'_for') !== $question) {
			self::$asked[$line_no] = $question;
			$refusals[] = $message.' '._('To deliver it anyway, tick Use expired stock on the line and process again.');
		} else
			unset(self::$asked[$line_no]); // Keep the ticked box while other lines are corrected.
		return $chosen;
	}

	/**
	 * Table row with the choice, for a line that was refused or that the user already answered.
	 *
	 * @param int|string $line_no  Line of the document.
	 * @param string     $stock_id Item code.
	 * @param string     $site     Warehouse.
	 * @param int        $columns  Columns of the table.
	 * @return string
	 */
	public static function row($line_no, $stock_id, $site, $columns)
	{
		$name = 'delivery_expired_'.$line_no;
		$asked = isset(self::$asked[$line_no]);
		$question = $asked ? self::$asked[$line_no] : (check_value($name) ? get_post($name.'_for') : '');
		$start = self::question($stock_id, $site, '');
		if (!is_string($question) || strpos($question, $start) !== 0)
			return '';
		$quantity = substr($question, strlen($start));
		if (!is_numeric($quantity))
			return '';
		return "<tr><td colspan='".(int)$columns."' style='padding:4px 8px 8px 24px; border-left:3px solid #e6a23c; background:#fdf6ec;'><label>"
			."<input type='hidden' name='".$name."_for' value='".htmlspecialchars($question, ENT_QUOTES, 'UTF-8')."'>"
			."<input type='checkbox' name='".$name."' value='1'".($asked ? '' : ' checked').'> '
			.sprintf(_('Use expired stock for the missing %s'), number_format2((float)$quantity, get_qty_dec($stock_id))).'</label></td></tr>';
	}

	/** What the user is asked to agree to. */
	private static function question($stock_id, $site, $quantity)
	{
		return $stock_id.'|'.$site.'|'.($quantity === '' ? '' : round($quantity, 6));
	}

	/** Take what is still needed from one row. */
	private static function take(array $row, $field, &$left, array &$chosen)
	{
		$quantity = min($left, (float)$row[$field]);
		if ($quantity <= 0.000001)
			return;
		$row[$field] = $quantity;
		$chosen[] = $row;
		$left -= $quantity;
	}
}
