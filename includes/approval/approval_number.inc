<?php
/**********************************************************************
    Copyright (C) NotrinosERP.
    Released under the terms of the GNU General Public License, GPL,
    as published by the Free Software Foundation, either version 3
    of the License, or (at your option) any later version.
    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
    See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/

/**********************************************************************
	NotrinosERP-1.0 Approval Workflow System
	Transaction Number Reservation

	Handles reserving, releasing, and voiding transaction numbers
	for the approval draft system. Uses the existing voided table to
	prevent number conflicts with normal transaction flow.
***********************************************************************/

require_once __DIR__.'/../../src/Core/OrderChange.php';
require_once __DIR__.'/../../src/Core/JournalCorrection.php';

/** Reserve independently of a source row that already exists and may return for another decision. */
function next_source_decision_number($type, $source_id)
{
	$last = $source_id;
	foreach (array('SELECT id FROM '.TB_PREF.'voided WHERE type='.$type.' ORDER BY id DESC LIMIT 1 FOR UPDATE',
		'SELECT reserved_trans_no FROM '.TB_PREF.'approval_drafts WHERE trans_type='.$type
			.' ORDER BY reserved_trans_no DESC, id DESC LIMIT 1 FOR UPDATE') as $sql) {
		$result = db_query($sql);
		if (!$result)
			return false;
		if ($row = db_fetch_row($result))
			$last = max($last, (int)$row[0]);
	}
	return $last < 2147483647 ? $last + 1 : false;
}

/**
 * Reserve the next transaction number for an approval draft.
 *
 * Atomically gets the next number from the transaction's normal sequence
 * and inserts a placeholder in the voided table to prevent any other
 * transaction from using the same number.
 *
 * @param int   $trans_type Transaction type constant (ST_*)
 * @param array $context    Context for reference generation (e.g., date, customer)
 * @return array ['trans_no' => int, 'reference' => string]
 */
function reserve_approval_trans_number($trans_type, $context = array())
{
	global $Refs;

	// Ensure refline placeholders like {MM}/{YY}/{YYYY} always have a date.
	// _parse_next() only auto-fills date when context is null/non-array.
	if (!is_array($context))
		$context = array();
	if (!isset($context['date']) || !$context['date'])
		$context['date'] = new_doc_date();

	// The change of an order keeps the number and the reference of the order.
	if (isset($context[\Notrinos\Core\OrderChange::PART]))
		return \Notrinos\Core\OrderChange::numbering($trans_type, $context[\Notrinos\Core\OrderChange::PART]);

	if (isset($context['journal_correction']) && (int)$trans_type === ST_JOURNAL)
		return \Notrinos\Core\JournalCorrection::numbering($context['journal_correction']);

	if (isset($context['bank_correction']) && in_array((int)$trans_type, array(ST_BANKPAYMENT, ST_BANKDEPOSIT), true))
		return \Notrinos\Core\BankCorrection::numbering((int)$trans_type, (int)$context['bank_correction']);

    $native_reference = null;
    if (defined('ST_SALESORDER') && (int)$trans_type === ST_SALESORDER && isset($context['native_sales_order_reference'])) {
        $native_reference=$context['native_sales_order_reference'];
        if(!is_string($native_reference) || trim($native_reference)!==$native_reference || $native_reference==='' || strlen($native_reference)>100
            || (is_object($Refs) && method_exists($Refs,'is_valid') && !$Refs->is_valid($native_reference,ST_SALESORDER,$context)))return false;
    }

	if (defined('ST_PURCHREQUISITION') && (int)$trans_type === ST_PURCHREQUISITION && isset($context['requisition_id'])) {
		// This approval transitions an already numbered native source. Its
		// reference is current locked custody, not a second document refline.
		$identity = $context['requisition_id'];
		if ((!is_int($identity) && !is_string($identity)) || (int)$identity <= 0
			|| (string)(int)$identity !== (string)$identity || empty($GLOBALS['transaction_level'])) return false;
		$result = db_query('SELECT reference FROM '.TB_PREF.'purch_requisitions WHERE id='.(int)$identity
			." AND status='submitted' FOR UPDATE", 'could not verify requisition approval reference');
		$row = $result ? db_fetch_assoc($result) : false;
		if (!$row || !is_string($row['reference']) || trim($row['reference']) === ''
			|| strlen($row['reference']) > 60 || strpos($row['reference'], "\0") !== false) return false;
		$native_reference = $row['reference'];
	}
	$native_number = null;
	// Commission entries have a native key and no reference column or refline.
	if (defined('ST_SALES_COMMISSION') && (int)$trans_type === ST_SALES_COMMISSION && isset($context['entry_id'])) {
		$id = $context['entry_id'];
		if (!is_int($id) || $id <= 0 || empty($GLOBALS['transaction_level']))
			return false;
		$result = db_query('SELECT id FROM '.TB_PREF.'sales_commission_entries WHERE id='.$id
			." AND status='calculated' FOR UPDATE");
		if (!$result || !db_fetch_row($result) || has_pending_sales_commission_approval($id, true))
			return false;
		$native_reference = 'COM-'.$id;
		$native_number = next_source_decision_number(ST_SALES_COMMISSION, $id);
	}
	if (defined('ST_PURCHMATCHEXCEPTION') && (int)$trans_type === ST_PURCHMATCHEXCEPTION && isset($context['exception_id'])) {
		$id = $context['exception_id'];
		if (!is_int($id) || $id <= 0 || empty($GLOBALS['transaction_level']))
			return false;
		$result = db_query('SELECT id FROM '.TB_PREF.'purch_matching_exceptions WHERE id='.$id
			." AND status='open' FOR UPDATE");
		if (!$result || !db_fetch_row($result) || has_pending_matching_exception_approval($id, true))
			return false;
		$native_reference = 'PME-'.$id;
		$native_number = next_source_decision_number(ST_PURCHMATCHEXCEPTION, $id);
	}
	// The RMA is already numbered. Reserve a workflow number but retain its native reference.
	if (defined('ST_SALESRETURN') && (int)$trans_type === ST_SALESRETURN && isset($context['rma_id'])) {
		if (empty($GLOBALS['transaction_level']) || !is_int($context['rma_id']) || $context['rma_id'] <= 0)
			return false;
		$row = lock_sales_rma_for_posting($context['rma_id']);
		if (!$row || $row['status'] !== 'pending' || trim((string)$row['reference']) === ''
			|| has_pending_sales_rma_approval($context['rma_id']))
			return false;
		ensure_sales_rma_transaction_registration();
		$native_reference = $row['reference'];
	}
	if (defined('ST_PURCHAGREEMENT') && (int)$trans_type === ST_PURCHAGREEMENT && isset($context['agreement_id'])) {
		$identity = $context['agreement_id'];
		if ((!is_int($identity) && !is_string($identity)) || (int)$identity <= 0
			|| (string)(int)$identity !== (string)$identity || empty($GLOBALS['transaction_level'])) return false;
		$result = db_query('SELECT reference FROM '.TB_PREF.'purch_agreements WHERE id='.(int)$identity." AND status='draft' FOR UPDATE");
		$row = $result ? db_fetch_assoc($result) : false;
		if (!$row || !is_string($row['reference']) || trim($row['reference']) === ''
			|| strlen($row['reference']) > 60 || strpos($row['reference'], "\0") !== false) return false;
		$native_reference = $row['reference']; $native_number = 0;
		foreach (array('SELECT id FROM '.TB_PREF.'purch_agreements ORDER BY id DESC LIMIT 1 FOR UPDATE',
			'SELECT id FROM '.TB_PREF.'voided WHERE type='.ST_PURCHAGREEMENT.' ORDER BY id DESC LIMIT 1 FOR UPDATE',
			'SELECT reserved_trans_no FROM '.TB_PREF.'approval_drafts WHERE trans_type='.ST_PURCHAGREEMENT.' ORDER BY reserved_trans_no DESC,id DESC LIMIT 1 FOR UPDATE') as $sql) {
			$result = db_query($sql); $last = $result ? db_fetch_row($result) : false;
			if (!$result || ($last && (!is_numeric($last[0]) || (float)$last[0] < 0 || (float)$last[0] >= 2147483647))) return false;
			if ($last) $native_number = max($native_number,(int)$last[0]);
		}
		$native_number++;
	}
	if (defined('ST_SALESAGREEMENT') && (int)$trans_type === ST_SALESAGREEMENT && isset($context['agreement_id'])) {
		$identity = $context['agreement_id'];
		if ((!is_int($identity) && !is_string($identity)) || (int)$identity <= 0
			|| (string)(int)$identity !== (string)$identity || empty($GLOBALS['transaction_level'])) return false;
		$result = db_query('SELECT reference FROM '.TB_PREF.'sales_agreements WHERE id='.(int)$identity." AND status='draft' FOR UPDATE");
		$row = $result ? db_fetch_assoc($result) : false;
		if (!$row || !is_string($row['reference']) || trim($row['reference']) === ''
			|| strlen($row['reference']) > 60 || strpos($row['reference'], "\0") !== false) return false;
		$native_reference = $row['reference']; $native_number = 0;
		foreach (array('SELECT id FROM '.TB_PREF.'sales_agreements ORDER BY id DESC LIMIT 1 FOR UPDATE',
			'SELECT id FROM '.TB_PREF.'voided WHERE type='.ST_SALESAGREEMENT.' ORDER BY id DESC LIMIT 1 FOR UPDATE',
			'SELECT reserved_trans_no FROM '.TB_PREF.'approval_drafts WHERE trans_type='.ST_SALESAGREEMENT.' ORDER BY reserved_trans_no DESC,id DESC LIMIT 1 FOR UPDATE') as $sql) {
			$result = db_query($sql); $last = $result ? db_fetch_row($result) : false;
			if (!$result || ($last && (!is_numeric($last[0]) || (float)$last[0] < 0 || (float)$last[0] >= 2147483647))) return false;
			if ($last) $native_number = max($native_number,(int)$last[0]);
		}
		$native_number++;
	}
	// A cycle count has a native key and no reference column or refline. A rejected count can be submitted again.
	if (defined('ST_WH_CYCLE_COUNT') && (int)$trans_type === ST_WH_CYCLE_COUNT && isset($context['count_id'])) {
		$id = $context['count_id'];
		if (!is_int($id) || $id <= 0 || empty($GLOBALS['transaction_level']))
			return false;
		$result = db_query('SELECT count_id FROM '.TB_PREF.'wh_cycle_counts WHERE count_id='.$id." AND status='submitted' FOR UPDATE");
		if (!$result || !db_fetch_row($result))
			return false;
		$native_reference = 'CC-'.$id;
		$native_number = next_source_decision_number(ST_WH_CYCLE_COUNT, $id);
	}
	// A recall keeps its own reference. One campaign can have several requests, so only the number is new.
	if (defined('ST_RECALL_OUTCOME') && (int)$trans_type === ST_RECALL_OUTCOME && isset($context['recall_id'])) {
		$id = $context['recall_id'];
		if (!is_int($id) || $id <= 0 || empty($GLOBALS['transaction_level']))
			return false;
		$result = db_query('SELECT reference FROM '.TB_PREF.'recall_campaigns WHERE id='.$id
			." AND status IN ('active','in_progress') FOR UPDATE");
		$row = $result ? db_fetch_assoc($result) : false;
		if (!$row)
			return false;
		$native_reference = $row['reference'];
		$native_number = next_source_decision_number(ST_RECALL_OUTCOME, $id);
	}
	if (defined('ST_WH_MATERIAL_REQUEST') && (int)$trans_type === ST_WH_MATERIAL_REQUEST && isset($context['material_request_id'])) {
		// Demand already owns a native number, even when its optional reference
		// is blank. Approval must not depend on a second, absent refline setup.
		$identity = $context['material_request_id'];
		if ((!is_int($identity) && !is_string($identity)) || (int)$identity <= 0
			|| (string)(int)$identity !== (string)$identity || empty($GLOBALS['transaction_level'])
			|| !function_exists('format_material_request_no')) return false;
		$result = db_query('SELECT request_no,reference FROM '.TB_PREF.'wh_material_requests WHERE request_id='.(int)$identity
			." AND status='submitted' FOR UPDATE");
		$row = $result ? db_fetch_assoc($result) : false;
		if (!$row || (int)$row['request_no'] <= 0) return false;
		$native_reference = $row['reference'] === null || $row['reference'] === '' ? format_material_request_no($row['request_no']) : $row['reference'];
		if (!is_string($native_reference) || strlen($native_reference) > 60 || strpos($native_reference, "\0") !== false) return false;
		$native_number = 0;
		foreach (array('SELECT request_no FROM '.TB_PREF.'wh_material_requests ORDER BY request_no DESC LIMIT 1 FOR UPDATE',
			'SELECT id FROM '.TB_PREF.'voided WHERE type='.ST_WH_MATERIAL_REQUEST.' ORDER BY id DESC LIMIT 1 FOR UPDATE',
			// Successful demand approval releases its placeholder while retaining
			// the draft. That immutable reservation must never be issued again.
			'SELECT reserved_trans_no FROM '.TB_PREF.'approval_drafts WHERE trans_type='.ST_WH_MATERIAL_REQUEST
				.' ORDER BY reserved_trans_no DESC,id DESC LIMIT 1 FOR UPDATE') as $sql) {
			$result = db_query($sql); $last = $result ? db_fetch_row($result) : false;
			if (!$result || ($last && (!is_numeric($last[0]) || (float)$last[0] < 0 || (float)$last[0] >= 2147483647))) return false;
			if ($last) $native_number = max($native_number, (int)$last[0]);
		}
		$native_number++;
	}

	if (defined('ST_WH_TRANSFER_ORDER') && (int)$trans_type === ST_WH_TRANSFER_ORDER && isset($context['transfer_order_id'])) {
		// Transfer already owns a native number, even when its optional reference
		// is blank. Approval must not depend on a second, absent refline setup.
		$identity = $context['transfer_order_id'];
		if ((!is_int($identity) && !is_string($identity)) || (int)$identity <= 0
			|| (string)(int)$identity !== (string)$identity || empty($GLOBALS['transaction_level'])) return false;
		$result = db_query('SELECT transfer_no,reference FROM '.TB_PREF.'wh_transfer_orders WHERE transfer_id='.(int)$identity
			." AND status='submitted' FOR UPDATE");
		$row = $result ? db_fetch_assoc($result) : false;
		if (!$row || (int)$row['transfer_no'] <= 0) return false;
		$native_reference = $row['reference'] === null || $row['reference'] === '' ? 'TO-'.str_pad($row['transfer_no'], 4, '0', STR_PAD_LEFT) : $row['reference'];
		if (!is_string($native_reference) || strlen($native_reference) > 60 || strpos($native_reference, "\0") !== false) return false;
		$native_number = 0;
		foreach (array('SELECT transfer_no FROM '.TB_PREF.'wh_transfer_orders ORDER BY transfer_no DESC LIMIT 1 FOR UPDATE',
			'SELECT id FROM '.TB_PREF.'voided WHERE type='.ST_WH_TRANSFER_ORDER.' ORDER BY id DESC LIMIT 1 FOR UPDATE',
			// Successful transfer approval releases its placeholder while retaining
			// the draft. That immutable reservation must never be issued again.
			'SELECT reserved_trans_no FROM '.TB_PREF.'approval_drafts WHERE trans_type='.ST_WH_TRANSFER_ORDER
				.' ORDER BY reserved_trans_no DESC,id DESC LIMIT 1 FOR UPDATE') as $sql) {
			$result = db_query($sql); $last = $result ? db_fetch_row($result) : false;
			if (!$result || ($last && (!is_numeric($last[0]) || (float)$last[0] < 0 || (float)$last[0] >= 2147483647))) return false;
			if ($last) $native_number = max($native_number, (int)$last[0]);
		}
		$native_number++;
	}

	// These documents get their number from an auto-increment key when they are posted. A placeholder would take the
	// number of the next one, and its stock movements would be left out as voided. So only the draft keeps a number.
	$numbered_by_key = false;
	foreach (array('ST_SUPPRECEIVE', 'ST_WORKORDER', 'ST_MANUISSUE', 'ST_MANURECEIVE') as $name)
		$numbered_by_key = $numbered_by_key || (defined($name) && (int)$trans_type === (int)constant($name));
	if ($numbered_by_key) {
		$drafts = db_query('SELECT MAX(reserved_trans_no) FROM '.TB_PREF.'approval_drafts WHERE trans_type='.(int)$trans_type, 'could not read the approval numbers');
		$last_draft = $drafts ? db_fetch_row($drafts) : false;
		if (!$last_draft)
			return false;
		$native_number = max((int)$last_draft[0] + 1, (int)get_next_trans_no($trans_type));
	}

	// PO native keys auto-increment independently of retained approval numbers.
	// A caller's consistent snapshot must not reserve an already committed key.
	$next_no = $native_number !== null ? $native_number : ((int)$trans_type === ST_SALESORDER ? get_next_sales_order_approval_number() : ((int)$trans_type === ST_PURCHORDER
		? get_next_purchase_order_approval_number() : get_next_trans_no($trans_type)));
	if (!$next_no)
		return false;

	// Insert placeholder in voided table to consume the number.
	// get_next_trans_no() checks voided table, so this prevents reuse.
	$sql = "INSERT INTO " . TB_PREF . "voided (type, id, date_, memo_)
		VALUES ("
		. db_escape($trans_type) . ", "
		. db_escape($next_no) . ", "
		. "NOW(), "
		. db_escape('APPROVAL_RESERVED') . ")";

	if (!$numbered_by_key && !db_query($sql, 'could not reserve transaction number for approval'))
		return false;

	// Generate the reference string for this reserved number
	$reference = '';
	if ($native_reference !== null) {
		$reference = $native_reference;
	} elseif (is_object($Refs)) {
		$reference = $Refs->get_next($trans_type, null, $context);
		// A company has no reference pattern for most request types. The request still needs a name.
		if ($reference === null)
			$reference = 'APR-'.(int)$trans_type.'-'.$next_no;
	}

	if ((int)$trans_type===ST_SALESORDER && !sales_order_reference_available($reference,0))return false;
	return array('trans_no' => $next_no, 'reference' => $reference);
}

/**
 * Serialize PO reservations against native inserts using current InnoDB reads.
 * Hold both sequence ranges until the existing outer workflow transaction ends.
 * Native auto-increment and historical reservation/posted aliases stay unchanged.
 * @return int|false Next current company PO number, or unavailable ownership
 */
function get_next_purchase_order_approval_number()
{
	if (empty($GLOBALS['transaction_level']))
		return false;
	$last_no = 0;
	foreach (array(
		'SELECT order_no FROM '.TB_PREF.'purch_orders ORDER BY order_no DESC LIMIT 1 FOR UPDATE',
		'SELECT id FROM '.TB_PREF.'voided WHERE type='.ST_PURCHORDER.' ORDER BY id DESC LIMIT 1 FOR UPDATE'
	) as $sql) {
		$result = db_query($sql, 'could not verify current purchase order approval number');
		if (!$result)
			return false;
		$row = db_fetch_row($result);
		if ($row) {
			if (!is_numeric($row[0]) || (float)$row[0] < 0 || (float)$row[0] >= 2147483647)
				return false;
			$last_no = max($last_no, (int)$row[0]);
		}
	}
	return $last_no + 1;
}

/**
 * Release a reserved number when a draft is approved and executed.
 *
 * Removes the APPROVAL_RESERVED placeholder from the voided table,
 * allowing the transaction to be posted normally with that number.
 *
 * @param int $trans_type Transaction type constant
 * @param int $trans_no   Reserved transaction number
 * @return void
 */
function release_reserved_trans_number($trans_type, $trans_no)
{
	$sql = "DELETE FROM " . TB_PREF . "voided
		WHERE type = " . db_escape($trans_type) . "
		AND id = " . db_escape($trans_no) . "
		AND memo_ = 'APPROVAL_RESERVED'";

	db_query($sql, 'could not release reserved transaction number');
}

/**
 * Permanently void a reserved number when a draft is rejected, cancelled, or expired.
 *
 * Updates the voided record memo to indicate the reason, permanently
 * consuming the number so it is never reused.
 *
 * @param int    $trans_type Transaction type constant
 * @param int    $trans_no   Reserved transaction number
 * @param string $reason     Reason: 'Rejected', 'Cancelled', or 'Expired'
 * @return void
 */
function void_reserved_trans_number($trans_type, $trans_no, $reason)
{
	$memo = 'APPROVAL_' . strtoupper($reason);

	$sql = "UPDATE " . TB_PREF . "voided
		SET memo_ = " . db_escape($memo) . "
		WHERE type = " . db_escape($trans_type) . "
		AND id = " . db_escape($trans_no) . "
		AND memo_ = 'APPROVAL_RESERVED'";

	db_query($sql, 'could not void reserved transaction number');
}

/**
 * Check if a transaction number is reserved for an approval draft.
 *
 * @param int $trans_type Transaction type constant
 * @param int $trans_no   Transaction number to check
 * @return bool           True if number is reserved
 */
function is_trans_number_reserved($trans_type, $trans_no)
{
	$sql = "SELECT COUNT(*) AS cnt FROM " . TB_PREF . "voided
		WHERE type = " . db_escape($trans_type) . "
		AND id = " . db_escape($trans_no) . "
		AND memo_ = 'APPROVAL_RESERVED'";

	$result = db_query($sql, 'could not check reserved transaction number');
	$row = db_fetch_row($result);

	return $row[0] > 0;
}

/**
 * Check if a transaction number was voided by the approval system
 * (rejected, cancelled, or expired draft).
 *
 * @param int $trans_type Transaction type constant
 * @param int $trans_no   Transaction number to check
 * @return string|false   Reason string (e.g., 'APPROVAL_REJECTED') or false
 */
function get_approval_void_reason($trans_type, $trans_no)
{
	$sql = "SELECT memo_ FROM " . TB_PREF . "voided
		WHERE type = " . db_escape($trans_type) . "
		AND id = " . db_escape($trans_no) . "
		AND memo_ LIKE 'APPROVAL_%'
		AND memo_ != 'APPROVAL_RESERVED'";

	$result = db_query($sql, 'could not check approval void reason');
	$row = db_fetch($result);

	return $row ? $row['memo_'] : false;
}

/** Share the current native Sales sequence with reserved and retained core identities. */
function get_next_sales_order_approval_number()
{
    if(empty($GLOBALS['transaction_level']))return false;$last=0;
    foreach(array('SELECT order_no FROM '.TB_PREF.'sales_orders WHERE trans_type='.ST_SALESORDER.' ORDER BY order_no DESC LIMIT 1 FOR UPDATE',
        'SELECT id FROM '.TB_PREF.'voided WHERE type='.ST_SALESORDER.' ORDER BY id DESC LIMIT 1 FOR UPDATE',
        'SELECT reserved_trans_no FROM '.TB_PREF.'approval_drafts WHERE trans_type='.ST_SALESORDER.' ORDER BY reserved_trans_no DESC,id DESC LIMIT 1 FOR UPDATE') as $sql){
        $rows=db_query($sql);if(!$rows)return false;$row=db_fetch_row($rows);if($row){if(!is_numeric($row[0]) || $row[0]<0 || $row[0]>=2147483647)return false;$last=max($last,(int)$row[0]);}
    }
    return $last+1;
}

/** Current native labels may be held by one actual pending/approved core command. */
function sales_order_reference_available($reference,$own_draft_id=0)
{
    if(empty($GLOBALS['transaction_level']) || !is_string($reference) || trim($reference)==='' || strlen($reference)>100)return false;
    foreach(array('SELECT order_no FROM '.TB_PREF.'sales_orders WHERE trans_type='.ST_SALESORDER.' AND reference='.db_escape($reference).' ORDER BY order_no FOR UPDATE',
        'SELECT id FROM '.TB_PREF.'approval_drafts WHERE trans_type='.ST_SALESORDER.' AND status IN (0,1) AND reference='.db_escape($reference).' AND id<>'.(int)$own_draft_id.' ORDER BY id FOR UPDATE') as $sql){$rows=db_query($sql);if(!$rows || db_num_rows($rows))return false;}
    return true;
}
