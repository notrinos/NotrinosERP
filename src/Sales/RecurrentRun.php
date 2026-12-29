<?php
namespace Notrinos\Sales;

use Notrinos\Core\ApprovalGuidance;
use Notrinos\Core\WaitingRequests;
use Notrinos\Warehouse\TypedTracking;

/**
 * One period of a recurrent invoice, when sales invoices wait for approval.
 *
 * Sending the invoices closes the period, so it is not billed twice while they wait. When one of them is rejected or
 * withdrawn the period is due again, and the invoices that were approved are left out.
 */
final class RecurrentRun
{
	/** Name of the part that a saved sales invoice carries. */
	const PART = 'recurrent_invoice';

	/** @var array Part of every invoice of this run */
	private $part;

	/** @var array Customer and branch of invoices that were approved earlier, as keys */
	private $approved = array();

	/** @var int Number of invoices of this period that still wait */
	private $waiting = 0;

	/**
	 * @param array $template Row of the recurrent invoice, before this run
	 * @param string $to Day after the period in the format of the user
	 */
	public function __construct($template, $to)
	{
		$this->part = array('template' => (int)$template['id'], 'last_sent' => $template['last_sent'], 'to' => date2sql($to));
		foreach (array(APPROVAL_STATUS_PENDING, APPROVAL_STATUS_APPROVED) as $status)
			foreach (WaitingRequests::parts(ST_SALESINVOICE, self::PART, array($status)) as $part)
				if ($part['template'] === $this->part['template'] && $part['to'] === $this->part['to']) {
					if ($status === APPROVAL_STATUS_PENDING)
						$this->waiting++;
					else
						$this->approved[$part['customer'].'/'.$part['branch']] = true;
				}
	}

	/** Number of invoices of this period that somebody still has to decide about. */
	public function waiting()
	{
		return $this->waiting;
	}

	/** Whether this customer already has the invoice of this period. */
	public function isBilled($customer_id, $branch_id)
	{
		return isset($this->approved[$customer_id.'/'.$branch_id]);
	}

	/**
	 * Send an invoice for approval when a rule asks for it. Call it inside the transaction of the run.
	 *
	 * @param object $cart Sales invoice
	 * @return array|false Result of the submission with the reason in message, or false when the invoice can be posted at once
	 */
	public function send($cart)
	{
		$service = get_approval_workflow_service();
		$amount = $cart->get_items_total();
		if (!$service->isApprovalRequired(ST_SALESINVOICE, $amount))
			return false;
		$data = TypedTracking::save(collect_sales_cart_data($cart));
		$data[self::PART] = $this->part + array('customer' => (int)$cart->customer_id, 'branch' => (int)$cart->Branch);
		$result = $service->submit(ST_SALESINVOICE, $data, $amount, array('summary' => sprintf(_('Recurrent invoice to %s'), $cart->customer_name),
			'date' => $cart->document_date, 'currency' => $cart->customer_currency, 'person_type' => PT_CUSTOMER, 'person_id' => $cart->customer_id));
		if (!in_array($result['status'], array('pending', 'auto_approved'), true))
			$result['message'] = !empty($result['message']) ? $result['message']
				: (\ApprovalWorkflow::refusalReason() ?: ApprovalGuidance::submissionFailure($result['status'], ST_SALESINVOICE));
		return $result;
	}

	/**
	 * Make the period of a rejected or withdrawn invoice due again. A period that was billed after it stays closed.
	 *
	 * @param array $part Part of the saved invoice
	 * @return bool
	 */
	public static function release(array $part)
	{
		return db_query('UPDATE '.TB_PREF.'recurrent_invoices SET last_sent='.db_escape($part['last_sent']).' WHERE id='.(int)$part['template']
			.' AND last_sent='.db_escape($part['to']), 'could not reopen the period of the recurrent invoice') !== false;
	}
}
