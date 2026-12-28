<?php
namespace Notrinos\Core;

/** Customer payments and supplier payments that wait for approval, with their allocations. */
final class WaitingPayment
{
	/**
	 * The payment on the open form.
	 *
	 * @param int $type ST_CUSTPAYMENT or ST_SUPPAYMENT
	 * @param \allocation $allocation Allocations of the form
	 * @return array Data for the approval draft
	 */
	public static function fromForm($type, $allocation)
	{
		$customer = $type == ST_CUSTPAYMENT;
		$data = array(
			'trans_type' => $type,
			'person_id' => $_POST[$customer ? 'customer_id' : 'supplier_id'],
			'branch_id' => $customer ? $_POST['BranchID'] : '',
			'bank_account' => $_POST['bank_account'],
			'tran_date' => $_POST[$customer ? 'DateBanked' : 'DatePaid'],
			'reference' => $_POST['ref'],
			'amount' => input_num('amount'),
			'discount' => input_num('discount'),
			'charge' => input_num('charge'),
			'bank_amount' => input_num('bank_amount', input_num('amount')),
			'memo_' => $_POST['memo_'],
			'dimension_id' => (int)($_POST['dimension_id'] ?? 0),
			'dimension2_id' => (int)($_POST['dimension2_id'] ?? 0),
			'allocations' => array(),
		);
		foreach ($allocation->allocs as $item)
			if ($item->current_allocated > 0)
				$data['allocations'][] = array('type' => (int)$item->type, 'type_no' => (int)$item->type_no, 'amount' => (float)$item->current_allocated);
		return WaitingDocument::saveDates($data, array('tran_date'));
	}

	/**
	 * Post an approved payment and its allocations.
	 *
	 * @param array $data Data of the approval draft
	 * @return int|false Payment number, or false after telling the approver why
	 */
	public static function post(array $data)
	{
		global $path_to_root;
		include_once $path_to_root.'/includes/banking.inc';
		include_once $path_to_root.'/includes/ui/allocation_cart.inc';
		include_once $path_to_root.'/sales/includes/sales_db.inc';
		include_once $path_to_root.'/purchasing/includes/purchasing_db.inc';

		$data = WaitingDocument::restoreDates($data);
		$customer = $data['trans_type'] == ST_CUSTPAYMENT;
		$date = $data['tran_date'];
		if (!WaitingDocument::dateIsOpen($date))
			return false;
		if (!get_bank_account($data['bank_account']))
			return WaitingDocument::refuse(_('The bank account of this payment no longer exists.'));
		if (!$customer) {
			$limit = get_bank_account_limit($data['bank_account'], $date);
			if ($limit !== null && floatcmp($limit, $data['amount']) < 0)
				return WaitingDocument::refuse(sprintf(_('The total bank amount exceeds allowed limit (%s).'), price_format($limit)));
		}
		$allocation = self::allocations($data);
		if (!$allocation)
			return WaitingDocument::refuse(_('An outstanding balance that this payment settles changed while it waited. Reject the payment, so that it can be allocated again.'));

		$reference = WaitingDocument::reference($data['trans_type'], $data['reference'], $date, array($customer ? 'customer' : 'supplier' => $data['person_id']));
		return WaitingDocument::post(array(), function () use ($data, $customer, $date, $allocation, $reference) {
			$number = $customer
				? write_customer_payment(0, $data['person_id'], $data['branch_id'], $data['bank_account'], $date, $reference, $data['amount'], $data['discount'],
					$data['memo_'], $data['charge'], $data['bank_amount'], $data['dimension_id'], $data['dimension2_id'])
				: write_supp_payment(0, $data['person_id'], $data['bank_account'], $date, $reference, $data['amount'], $data['discount'],
					$data['memo_'], $data['charge'], $data['bank_amount'], $data['dimension_id'], $data['dimension2_id']);
			if (!$number)
				return false;
			$allocation->trans_no = $number;
			$allocation->date_ = $date;
			$allocation->write();
			return $number;
		});
	}

	/** The saved allocations on the documents as they are now, or null when one of them is no longer open for its amount. */
	private static function allocations(array $data)
	{
		$person_type = $data['trans_type'] == ST_CUSTPAYMENT ? PT_CUSTOMER : PT_SUPPLIER;
		$allocation = new \allocation($data['trans_type'], 0, $data['person_id'], $person_type);
		$allocation->amount = $person_type == PT_CUSTOMER ? $data['amount'] : -$data['amount'];
		$open = array();
		foreach ($allocation->allocs as $item) {
			$item->current_allocated = 0;
			$open[$item->type.':'.$item->type_no] = $item;
		}
		foreach ($data['allocations'] as $saved) {
			$item = $open[$saved['type'].':'.$saved['type_no']] ?? null;
			if (!$item || floatcmp($saved['amount'], abs($item->amount) - $item->amount_allocated) > 0)
				return null;
			$item->current_allocated = $saved['amount'];
		}
		return $allocation;
	}
}
