<?php
/**********************************************************************
	Shared agreement rules.

	One copy of the rules that sales agreements and purchase agreements
	both follow: what makes an agreement line valid, the badge color of an
	agreement status, the committed total of an agreement approval draft
	and how lifecycle commands add metadata to an agreement's custom data.
	Load this file with require_once from every file that calls one of
	these functions.
***********************************************************************/

/**
 * Validate one agreement line at the service layer.
 *
 * @param float       $committed_qty
 * @param float       $unit_price
 * @param float       $discount_percent
 * @param float       $min_qty_per_order
 * @param string|null $price_valid_until SQL date or null
 * @return bool
 */
function agreement_line_data_is_valid($committed_qty, $unit_price, $discount_percent,
	$min_qty_per_order = 0, $price_valid_until = null)
{
	if (!is_numeric($committed_qty) || (float)$committed_qty <= 0)
		return false;

	if (!is_numeric($unit_price) || (float)$unit_price < 0)
		return false;

	if (!is_numeric($discount_percent)
		|| (float)$discount_percent < 0
		|| (float)$discount_percent > 100)
		return false;

	if (!is_numeric($min_qty_per_order) || (float)$min_qty_per_order < 0)
		return false;

	if ((float)$min_qty_per_order > (float)$committed_qty)
		return false;

	if ($price_valid_until !== null && $price_valid_until !== '' && $price_valid_until != '0000-00-00') {
		if (!preg_match('/^(\d{4})-(\d{2})-(\d{2})$/', $price_valid_until, $matches))
			return false;

		if (!checkdate((int)$matches[2], (int)$matches[3], (int)$matches[1]))
			return false;
	}

	return true;
}

/**
 * Return the badge color for an agreement status.
 *
 * @param string $status
 * @return string CSS color string.
 */
function agreement_status_color($status)
{
	$colors = array(
		'draft' => '#6c757d',
		'confirmed' => '#17a2b8',
		'active' => '#28a745',
		'expired' => '#dc3545',
		'cancelled' => '#343a40',
	);

	return isset($colors[$status]) ? $colors[$status] : '#6c757d';
}

/**
 * Calculate the committed total amount of an agreement approval draft.
 *
 * @param array $draft_data Decoded JSON draft data
 * @return float
 */
function agreement_draft_committed_amount($draft_data)
{
	if (isset($draft_data['total_committed']))
		return (float)$draft_data['total_committed'];

	$total = 0;
	if (!empty($draft_data['line_items'])) {
		foreach ($draft_data['line_items'] as $line) {
			$quantity = isset($line['committed_qty']) ? (float)$line['committed_qty'] : 0;
			$price = isset($line['unit_price']) ? (float)$line['unit_price'] : 0;
			$discount = isset($line['discount_percent']) ? (float)$line['discount_percent'] : 0;
			$total += $quantity * ($price * (1 - ($discount / 100)));
		}
	}

	return $total;
}

/**
 * Add lifecycle command metadata to an agreement's custom data without
 * decoding opaque JSON into an empty replacement.
 *
 * @param string|null $raw    Stored custom data JSON
 * @param array       $fields Metadata keys and values to add
 * @return string|false The new JSON, or false when the stored data is not admitted
 */
function agreement_lifecycle_metadata($raw, $fields)
{
	if ($raw === null || $raw === '') $data = array();
	else {
		$data = json_decode($raw, true);
		if (!is_array($data) || dimension_master_payload_references($raw) === false) return false;
	}
	foreach ($fields as $key => $value) $data[$key] = $value;
	$next = json_encode($data);
	return is_string($next) && dimension_master_payload_transition($raw, $next) !== false ? $next : false;
}
