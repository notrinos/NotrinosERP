<?php
namespace Notrinos\Warehouse;

/** Reconcile purchase receipts with the original approved material request. */
final class MaterialPurchaseReceipts
{
	/**
	 * Reconcile a purchase request inside its native receipt, credit or
	 * reversal transaction. A caller cannot supply a request, quantity or status.
	 * A paired request links the first PO only. Later POs retain the requisition ID.
	 */
	public static function reconcile($order_no)
	{
		require_once __DIR__.'/../../includes/db/query_rows.inc';

		$number = (int)$order_no;
		if (!$number || empty($GLOBALS['transaction_level']))
			dimension_financial_reference_failure();
		$header = db_query_single_row('SELECT * FROM '.TB_PREF.'purch_orders WHERE order_no='.$number.' FOR UPDATE');
		if (!$header)
			dimension_financial_reference_failure();
		$pair = null;
		if ($header['requisition_id']) {
			$pair = db_query_single_row('SELECT * FROM '.TB_PREF.'purch_requisitions WHERE id='
				.(int)$header['requisition_id'].' FOR UPDATE');
			if (!$pair)
				dimension_financial_reference_failure();
		}
		$requests = db_query_rows('SELECT * FROM '.TB_PREF.'wh_material_requests WHERE (linked_doc_type='
			.ST_PURCHORDER.' AND linked_doc_no='.$number.')'
			.(!empty($pair['material_request_id']) ? ' OR request_id='.(int)$pair['material_request_id'] : '').' FOR UPDATE');
		if (!$requests && !empty($pair['material_request_id']))
			dimension_financial_reference_failure();
		if ($requests === array())
			return;
		if (!$requests || count($requests) !== 1)
			dimension_financial_reference_failure();
		$request = $requests[0];
		$id = (int)$request['request_id'];
		// Nobody waits for the goods any more. The delivery itself is still valid.
		if ($request['status'] === 'cancelled')
			return;
		if ($request['request_type'] !== 'purchase'
			|| !in_array($request['status'], array('ordered','fulfilled'), true))
			dimension_financial_reference_failure();
		if ($pair) {
			self::reconcilePairedRequest($pair, $request, $number);
			return;
		}

		require_once __DIR__.'/../../inventory/warehouse/includes/db/warehouse_material_core_db.inc';
		$history = material_core_history($id);
		$lines = db_query_rows('SELECT * FROM '.TB_PREF.'wh_material_request_lines WHERE request_id='.$id.' ORDER BY line_id FOR UPDATE');
		$details = db_query_rows('SELECT * FROM '.TB_PREF.'purch_order_details WHERE order_no='.$number.' ORDER BY po_detail_item FOR UPDATE');
		if (!$history)
			dimension_financial_reference_failure();
		// Requests approved before the signed approval record existed have no evidence to compare.
		// Accept the delivery and leave their progress as it is.
		if (!self::hasSignedApproval($history))
			return;
		if ($request['warehouse_loc_code'] !== $header['into_stock_location']
			|| !$lines || !$details || count($details) !== count($lines))
			dimension_financial_reference_failure();

		// Verify the reviewed demand, including repeated SKUs, before deriving progress.
		$draft = end($history['drafts']);
		$action = array_pop($history['actions']);
		$unsigned = $action;
		$unsigned['draft_data_snapshot'] = null;
		$prior = array_merge($history['drafts'], $history['actions']);
		$service = get_approval_workflow_service();
		$data = $service->decodeStoredDraftData($draft['draft_data']);
		$receipt = $service->decodeStoredDraftData($action['draft_data_snapshot']);
		$source = array('header'=>$request, 'lines'=>$lines);
		$source['header']['status'] = 'submitted';
		foreach ($lines as $index => $line)
			$source['lines'][$index]['qty_fulfilled'] = 0;
		if ((int)$draft['status'] !== APPROVAL_STATUS_APPROVED || (int)$draft['approved_trans_no'] !== $id
			|| (int)$draft['submitted_by'] !== (int)$request['requested_by']
			|| (int)$request['approved_by'] === (int)$request['requested_by']
			|| (int)$action['user_id'] !== (int)$request['approved_by'] || $action['action_type'] !== 'approve'
			|| (int)$action['draft_id'] !== (int)$draft['id'] || !is_array($data)
			|| ($receipt['schema'] ?? '') !== 'material-approved-source-v1'
			|| ($receipt['request_id'] ?? 0) !== $id || ($receipt['draft_id'] ?? 0) !== (int)$draft['id']
			|| empty($data['material_source_sha256']) || ($receipt['submitted_source_sha256'] ?? '') !== $data['material_source_sha256']
			|| empty($draft['completed_date']) || (int)$action['level'] !== (int)$draft['current_level']
			|| empty($data['material_company_sha256']) || ($receipt['company_sha256'] ?? '') !== $data['material_company_sha256']
			|| ($receipt['history_sha256'] ?? '') !== warehouse_core_source_fingerprint(array('header'=>array(), 'lines'=>$prior))
			|| ($receipt['action_sha256'] ?? '') !== warehouse_core_source_fingerprint(array('header'=>$unsigned, 'lines'=>array()))
			|| !material_core_review_matches($data, $source, $draft))
			dimension_financial_reference_failure();

		foreach ($details as &$detail)
			$detail['supplier_id'] = $header['supplier_id'];
		unset($detail);
		self::updateProgress($request, $lines, $details);
	}

	/** Tell a request from before the signed record apart from one whose record no longer matches. */
	private static function hasSignedApproval($history)
	{
		$service = get_approval_workflow_service();
		foreach ($history['drafts'] as $draft)
			if (!empty($service->decodeStoredDraftData($draft['draft_data'])['material_source_sha256']))
				return true;
		foreach ($history['actions'] as $action)
			if (isset($service->decodeStoredDraftData($action['draft_data_snapshot'])['schema']))
				return true;
		return false;
	}

	/** Use the signed-off requisition quantities and exact PO source revisions, even for repeated items. */
	private static function reconcilePairedRequest($pair, $request, $number)
	{
		require_once __DIR__.'/../../purchasing/includes/db/purchasing_classification_db.inc';
		$id = (int)$request['request_id'];
		$requisition = (int)$pair['id'];
		$draft = db_query_single_row('SELECT d.draft_data FROM '.TB_PREF.'approval_drafts d JOIN '
			.TB_PREF."approval_actions a ON a.draft_id=d.id AND a.action_type='approve' AND a.level=d.current_level"
			.' WHERE d.trans_type='.ST_PURCHREQUISITION.' AND d.approved_trans_no='.$requisition
			.' AND d.status='.APPROVAL_STATUS_APPROVED.' AND a.user_id='.(int)$pair['approved_by']
			.' AND d.submitted_by<>a.user_id FOR UPDATE');
		$data = $draft ? get_approval_workflow_service()->decodeStoredDraftData($draft['draft_data']) : null;
		// A requisition approved before the signed source existed cannot be compared. See hasSignedApproval().
		if (empty($data['requisition_source_sha256']))
			return;
		if ((int)$pair['material_request_id'] !== $id || (int)$request['linked_doc_type'] !== ST_PURCHORDER
			|| $pair['location'] !== $request['warehouse_loc_code'] || !$pair['approved_by']
			|| $pair['approved_by'] !== $request['approved_by']
			|| !in_array($pair['status'], array('partially_ordered','ordered'), true))
			dimension_financial_reference_failure();
		$lines = db_query_rows('SELECT * FROM '.TB_PREF.'wh_material_request_lines WHERE request_id='.$id.' ORDER BY line_id FOR UPDATE');
		$orders = db_query_rows('SELECT * FROM '.TB_PREF.'purch_requisition_lines WHERE requisition_id='.$requisition.' ORDER BY id FOR UPDATE');
		if (!$lines || !$orders || (int)($data['requisition_id'] ?? 0) !== $requisition
			|| (int)($data['material_request_id'] ?? 0) !== $id || !is_array($data['line_items'] ?? null)
			|| count($lines) !== count($orders) || count($orders) !== count($data['line_items']))
			dimension_financial_reference_failure();

		$byId = array_column($lines, null, 'line_id');
		$pending = $details = array();
		foreach ($orders as $index => $order) {
			$approved = $data['line_items'][$index];
			$key = (int)$order['material_request_line_id'];
			if (!isset($byId[$key]) || $byId[$key]['stock_id'] !== $order['stock_id']
				|| (float)$byId[$key]['qty_requested'] !== (float)$order['quantity'] || $order['quantity'] <= 0)
				dimension_financial_reference_failure();
			foreach (array('id','material_request_line_id','stock_id','quantity') as $field)
				if ((string)($approved[$field] ?? '') !== (string)$order[$field])
					dimension_financial_reference_failure();
			unset($byId[$key]);
			if (!$order['po_number']) {
				if ($order['qty_ordered'] != 0)
					dimension_financial_reference_failure();
				continue;
			}
			if ($order['status'] !== 'ordered' || $order['qty_ordered'] != $order['quantity'])
				dimension_financial_reference_failure();
			$pending[$order['id']] = $order;
		}

		$rows = db_query_rows('SELECT d.*,p.supplier_id,p.into_stock_location FROM '.TB_PREF.'purch_orders p JOIN '
			.TB_PREF.'purch_order_details d ON d.order_no=p.order_no WHERE p.requisition_id='.$requisition
			.' ORDER BY p.order_no,d.po_detail_item FOR UPDATE');
		if (!$rows || count($rows) !== count($pending))
			dimension_financial_reference_failure();
		$seen = array();
		foreach ($rows as $detail) {
			$po = (int)$detail['order_no'];
			$revision = dimension_source_revision_snapshot('purchasing', ST_PURCHORDER, (string)$po, 'line',
				dimension_source_revision_line_key('line', $detail['po_detail_item']));
			if ($revision['state'] !== 'available')
				dimension_financial_reference_failure();
			$resolution = json_decode($revision['revision']['resolution_payload'], true);
			$source = $resolution['line_source']['source'] ?? null;
			if (!is_array($source) || (int)$source['trans_type'] !== ST_PURCHREQUISITION
				|| $source['document_key'] !== (string)$requisition || $source['line_kind'] !== 'line'
				|| !preg_match('/^line:([1-9][0-9]*)$/D', $source['line_key'], $match) || empty($source['revision_id'])
				|| purchasing_classification_source_snapshot($source)['state'] !== 'available'
				|| !isset($pending[$match[1]]))
				dimension_financial_reference_failure();
			$order = $pending[$match[1]];
			if ((int)$order['po_number'] !== $po || $order['stock_id'] !== $detail['item_code']
				|| $detail['into_stock_location'] !== $request['warehouse_loc_code']
				|| $detail['quantity_received'] > $detail['quantity_ordered'] || $detail['quantity_ordered'] > $order['qty_ordered'])
				dimension_financial_reference_failure();
			$details[$order['material_request_line_id']] = $detail;
			$seen[$po] = true;
			unset($pending[$match[1]]);
		}
		if ($pending || !isset($seen[$number], $seen[$request['linked_doc_no']]))
			dimension_financial_reference_failure();
		self::updateProgress($request, array_column($lines, null, 'line_id'), $details);
	}

	/** Recompute from net receipts under the caller's transaction. Unordered lines keep the request open. */
	private static function updateProgress($request, $lines, $details)
	{
		$id = (int)$request['request_id'];
		$complete = true;
		foreach ($lines as $index => $line) {
			if (!isset($details[$index])) {
				if ($line['qty_fulfilled'] != 0)
					dimension_financial_reference_failure();
				$complete = false;
				continue;
			}
			$detail = $details[$index];
			$number = (int)$detail['order_no'];
			if ($detail['quantity_ordered'] - $line['qty_requested'] > 0.00000001)
				dimension_financial_reference_failure();
			$received = 0;
			$items = db_query_rows('SELECT i.item_code,i.qty_recd,g.purch_order_no,g.supplier_id,g.loc_code FROM '
				.TB_PREF.'grn_items i JOIN '.TB_PREF.'grn_batch g ON g.id=i.grn_batch_id WHERE i.po_detail_item='
				.(int)$detail['po_detail_item'].' ORDER BY i.id FOR UPDATE');
			if ($items === false || $detail['item_code'] !== $line['stock_id'])
				dimension_financial_reference_failure();
			foreach ($items as $item) {
				if ((int)$item['purch_order_no'] !== $number || $item['item_code'] !== $line['stock_id']
					|| $item['loc_code'] !== $request['warehouse_loc_code'] || $item['supplier_id'] !== $detail['supplier_id'])
					dimension_financial_reference_failure();
				$received += (float)$item['qty_recd'];
			}
			if (!is_finite($received) || $received < 0 || $received - $line['qty_requested'] > 0.00000001
				|| abs($received - $detail['quantity_received']) > 0.00000001
				|| abs($received - round($received, 4)) > 0.00000001)
				dimension_financial_reference_failure();
			$received = round($received, 4);
			if ($received < $line['qty_requested'])
				$complete = false;
			if ($received != $line['qty_fulfilled'] && (!db_query('UPDATE '.TB_PREF.'wh_material_request_lines SET qty_fulfilled='
				.db_escape($received).' WHERE line_id='.(int)$line['line_id'].' AND request_id='.$id) || db_num_affected_rows() !== 1))
				dimension_financial_reference_failure();
		}
		$status = $complete ? 'fulfilled' : 'ordered';
		if ($request['status'] !== $status && (!db_query('UPDATE '.TB_PREF.'wh_material_requests SET status='
			.db_escape($status).',updated_at=NOW() WHERE request_id='.$id) || db_num_affected_rows() !== 1))
			dimension_financial_reference_failure();
	}
}
