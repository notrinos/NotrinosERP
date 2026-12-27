<?php
namespace Notrinos\Warehouse;

use Notrinos\Inventory\LaterLotRight;

/**
 * Lots, serial numbers and tick boxes typed on the lines of a delivery that waits for approval.
 *
 * The posting reads them from the open form. A waiting document has no open form, so they are saved with it.
 */
final class TypedTracking
{
	/** Fields of one line, each followed by the line number. */
	private const FIELDS = array('delivery_serial_%s', 'delivery_batch_%s', 'delivery_expired_%s', 'delivery_expired_%s_for');

	/**
	 * Add what the user typed to the saved document.
	 *
	 * @param array $data Result of collect_sales_cart_data()
	 * @return array
	 */
	public static function save(array $data)
	{
		foreach ($data['line_items'] as $line_no => $line)
			foreach (self::FIELDS as $field) {
				$value = $_POST[sprintf($field, $line_no)] ?? '';
				if (is_scalar($value) && trim((string)$value) !== '')
					$data['line_items'][$line_no]['tracking'][$field] = (string)$value;
			}
		// The exception belongs to the user who made it, not to the approver.
		if (!empty($_POST[LaterLotRight::FIELD]) && LaterLotRight::isOffered())
			$data[LaterLotRight::FIELD] = true;
		return $data;
	}

	/**
	 * Lots, serial numbers and expired stock of a saved line, for the approver.
	 *
	 * @param array $line Saved line
	 * @return string HTML, empty when nothing was typed
	 */
	public static function summary(array $line)
	{
		$tracking = $line['tracking'] ?? array();
		$html = '';
		foreach (array('delivery_serial_%s' => _('Serial Numbers to Deliver'), 'delivery_batch_%s' => _('Batch / Lot Allocation')) as $field => $label)
			if (isset($tracking[$field]))
				$html .= '<br><small>'.$label.': '.htmlspecialchars(implode(', ', preg_split('/[\\r\\n]+/', trim($tracking[$field]))), ENT_QUOTES, 'UTF-8', false).'</small>';
		if (!empty($tracking['delivery_expired_%s']))
			$html .= '<br><small>'._('Expired stock was allowed for this line.').'</small>';
		return $html;
	}

	/**
	 * Post a saved document with the values its user typed. The form of the approver is left as it was.
	 *
	 * @param array    $data Saved document
	 * @param callable $post Posts the document
	 * @return mixed Result of the posting
	 */
	public static function post(array $data, callable $post)
	{
		$form = $_POST;
		foreach (array_keys($_POST) as $name)
			if (preg_match('/^delivery_(serial|batch|expired)_/', (string)$name))
				unset($_POST[$name]);
		unset($_POST[LaterLotRight::FIELD]);
		// The restored document numbers its lines from zero.
		foreach (array_values($data['line_items'] ?? array()) as $line_no => $line)
			foreach (self::FIELDS as $field)
				if (isset($line['tracking'][$field]))
					$_POST[sprintf($field, $line_no)] = $line['tracking'][$field];
		LaterLotRight::granted(!empty($data[LaterLotRight::FIELD]));
		try {
			return $post();
		} finally {
			LaterLotRight::granted(false);
			$_POST = $form;
		}
	}
}
