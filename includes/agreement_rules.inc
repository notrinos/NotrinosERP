<?php
/**********************************************************************
	Shared agreement rules.

	One copy of the rules that sales agreements and purchase agreements
	both follow: the agreement types and statuses, what makes an agreement
	line valid, the badge color and badge of an agreement status, when a draft
	agreement may go to review, the committed total of an agreement approval
	draft and how lifecycle commands add metadata to an agreement's custom
	data.
	Load this file with require_once from every file that calls one of
	these functions.
***********************************************************************/

/** Allow neutral offers and retained codes, but require new codes in this company. */
function offer_currency_is_valid($currency, $previous = null, $lock = false)
{
	if (!is_string($currency))
		return false;
	if ($currency === '' || $currency === $previous)
		return true;
	$rows = db_query('SELECT curr_abrev FROM '.TB_PREF.'currencies WHERE curr_abrev = '
		.db_escape($currency).($lock ? ' FOR UPDATE' : ''));
	$row = $rows ? db_fetch($rows) : false;
	return $row && $row['curr_abrev'] === $currency;
}

/**
 * Return the agreement types that sales and purchase agreements offer.
 *
 * @return array Type code => translated label
 */
function get_agreement_types()
{
	return array(
		'blanket_order' => _('Blanket Order'),
		'framework_agreement' => _('Framework Agreement'),
		'contract' => _('Contract'),
	);
}

/**
 * Return the agreement statuses that sales and purchase agreements pass through.
 *
 * @return array Status code => translated label
 */
function get_agreement_statuses()
{
	return array(
		'draft' => _('Draft'),
		'confirmed' => _('Confirmed'),
		'active' => _('Active'),
		'expired' => _('Expired'),
		'cancelled' => _('Cancelled'),
	);
}

/** A renewal period is a positive whole number of months in the stored integer range. */
function agreement_renewal_months_are_valid($months)
{
	return (is_int($months) || is_string($months)) && ctype_digit((string)$months)
		&& $months > 0 && $months <= 2147483647;
}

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

	return $colors[$status ?? ''] ?? $colors['draft'];
}

/**
 * Find the draft agreements that wait for an approval decision.
 *
 * @param int $trans_type ST_SALESAGREEMENT or ST_PURCHAGREEMENT
 * @return array Agreement id => approval draft id
 */
function get_pending_agreement_drafts($trans_type)
{
	$result = db_query("SELECT id, JSON_UNQUOTE(JSON_EXTRACT(" . approval_draft_current_json_sql() . ", '$.agreement_id')) AS agreement_id
		FROM " . TB_PREF . "approval_drafts
		WHERE trans_type = " . (int)$trans_type . " AND status = " . APPROVAL_STATUS_PENDING . " ORDER BY id",
		'Could not get pending agreement approvals');
	$drafts = array();
	while ($row = db_fetch($result))
		$drafts[(int)$row['agreement_id']] = (int)$row['id'];

	return $drafts;
}

/**
 * Return the HTML status badge of an agreement: its status label on the status color.
 *
 * @param string $status
 * @param bool $pending True when the agreement waits for an approval decision
 * @return string HTML
 */
function agreement_status_badge($status, $pending = false)
{
	$statuses = get_agreement_statuses();
	$label = $pending ? _('Pending Approval') : ($statuses[$status ?? ''] ?? $status);
	$color = $pending ? '#fd7e14' : agreement_status_color($status);

	return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;font-size:11px;'
		. 'font-weight:bold;color:#fff;background:' . $color . ';">' . $label . '</span>';
}

/**
 * Decide whether a draft agreement may go to review: it is a draft with lines and
 * no effects yet, every line is valid and names an item, and the stored committed
 * total equals the total of its lines.
 *
 * @param array|false $source Agreement source with 'header', 'lines' and 'effects'
 * @return bool
 */
function agreement_review_valid($source)
{
	if (!$source || $source['header']['status'] !== 'draft' || !$source['lines'] || $source['effects'])
		return false;

	$total = 0;
	foreach ($source['lines'] as $line) {
		if (!agreement_line_data_is_valid($line['committed_qty'], $line['unit_price'], $line['discount_percent'],
			$line['min_qty_per_order'], $line['price_valid_until']) || trim($line['stock_id']) === '')
			return false;
		$total += (float)$line['committed_qty'] * (float)$line['unit_price'] * (1 - (float)$line['discount_percent'] / 100);
	}

	return is_finite($total) && is_numeric($source['header']['total_committed'])
		&& abs($total - (float)$source['header']['total_committed']) < 0.00000001;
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
