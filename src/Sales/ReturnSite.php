<?php
namespace Notrinos\Sales;

/**
 * Site of returned goods. Goods that a credit note takes back go to the site they were delivered from, not to the
 * default site of the customer branch. At a site with Warehouse Management they need a warehouse return, which gives
 * them a bin.
 */
final class ReturnSite
{
	/**
	 * Sites that the goods of a return were delivered from.
	 *
	 * @param array $rma Return header
	 * @param array $lines Return lines
	 * @return array Location codes, empty when the source document has no delivery of these goods
	 */
	public static function delivered($rma, $lines)
	{
		$source = (int)$rma['source_no'];
		if ((int)$rma['source_type'] === ST_CUSTDELIVERY)
			$delivery = 'move.trans_no='.$source;
		elseif ((int)$rma['source_type'] === ST_SALESINVOICE)
			$delivery = 'move.trans_no IN (SELECT delivered.debtor_trans_no FROM '.TB_PREF.'debtor_trans_details billed JOIN '.TB_PREF
				.'debtor_trans_details delivered ON delivered.id=billed.src_id AND delivered.debtor_trans_type='.ST_CUSTDELIVERY
				.' WHERE billed.debtor_trans_type='.ST_SALESINVOICE.' AND billed.debtor_trans_no='.$source.')';
		else
			return array();
		$items = array();
		foreach ($lines as $line)
			$items[strtolower($line['stock_id'])] = true;
		$sites = array();
		$moves = db_query('SELECT DISTINCT move.stock_id, move.loc_code FROM '.TB_PREF.'stock_moves move WHERE move.type='.ST_CUSTDELIVERY
			.' AND move.qty<0 AND '.$delivery.' ORDER BY move.loc_code', 'could not read the delivery of the returned goods');
		while ($move = db_fetch($moves))
			if (isset($items[strtolower($move['stock_id'])]))
				$sites[$move['loc_code']] = (string)$move['loc_code'];
		if ($sites)
			return array_values($sites);
		// An invoice made before its delivery is linked with the order only.
		$order = db_fetch(db_query('SELECT sales.from_stk_loc FROM '.TB_PREF.'debtor_trans document JOIN '.TB_PREF
			.'sales_orders sales ON sales.order_no=document.order_ AND sales.trans_type='.ST_SALESORDER.' WHERE document.type='
			.(int)$rma['source_type'].' AND document.trans_no='.$source, 'could not read the order of the returned goods'));
		return $order && (string)$order['from_stk_loc'] !== '' ? array((string)$order['from_stk_loc']) : array();
	}

	/**
	 * Site of the credit note of a return, or the reason why the credit cannot take the goods back.
	 *
	 * @param array $rma Return header
	 * @param array $lines Return lines
	 * @param string $default Site to use when the source document names none
	 * @return array Location code and refusal, one of them empty
	 */
	public static function ofCredit($rma, $lines, $default)
	{
		if (!empty($rma['wh_return_order_id'])) {
			$receipt = db_fetch(db_query('SELECT warehouse_loc_code FROM '.TB_PREF.'wh_return_orders WHERE return_id='
				.(int)$rma['wh_return_order_id'], 'could not read the warehouse of the return'));
			return array($receipt ? (string)$receipt['warehouse_loc_code'] : $default, '');
		}
		foreach ($lines as $line)
			if (is_inventory_item($line['stock_id']) && ReturnNumbers::needed($line['stock_id']))
				return array('', sprintf(_('Item %s has serial numbers or lots. Choose Create WH Return and receive the goods, so that the numbers that come back are checked. Then create the credit note.'),
					$line['stock_id']));
		$sites = self::delivered($rma, $lines);
		if (count($sites) > 1)
			return array('', sprintf(_('These goods were delivered from several sites (%s). Create one return for each site, or create a warehouse return.'),
				implode(', ', $sites)));
		$site = $sites ? $sites[0] : $default;
		$settings = db_fetch(db_query('SELECT location_name, wh_enabled FROM '.TB_PREF.'locations WHERE loc_code='.db_escape($site),
			'could not read the site of the return'));
		if ($settings && !empty($settings['wh_enabled']))
			foreach ($lines as $line)
				if (is_inventory_item($line['stock_id']))
					return array('', sprintf(_('The goods go back to %s, which uses Warehouse Management. Choose Create WH Return and receive the goods there, so that they get a bin. Then create the credit note.'),
						$settings['location_name']));
		return array($site, '');
	}

	/**
	 * Reason why no credit note can be made now for an authorized return, in words for the user.
	 *
	 * @param int $rma_id Return number
	 * @return string Reason, or an empty string when the site is not the cause
	 */
	public static function refusal($rma_id)
	{
		$rma = get_sales_rma($rma_id);
		if (!$rma || $rma['status'] !== 'authorized')
			return '';
		$lines = array();
		$result = get_rma_lines($rma_id);
		while ($result && $line = db_fetch($result))
			$lines[] = $line;
		$defaults = get_sales_rma_document_defaults($rma['debtor_no'], $rma['branch_code']);
		$site = self::ofCredit($rma, $lines, $defaults['branch'] ? (string)$defaults['branch']['default_location'] : '');
		return $site[1];
	}
}
