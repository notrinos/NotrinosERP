<?php
namespace Notrinos\Warehouse;

/** Reconcile purchase receipts with the original approved material request. */
final class MaterialPurchaseReceipts
{
	/**
	 * Reconcile a standalone purchase request inside its native receipt, credit or
	 * reversal transaction. A caller cannot supply a request, quantity or status.
	 * Paired requisitions may span several POs and have a separate source owner.
	 */
	public static function reconcile($order_no)
	{
		require_once __DIR__.'/../../includes/db/query_rows.inc';

		$number = (int)$order_no;
		if (!$number || empty($GLOBALS['transaction_level']))
			dimension_financial_reference_failure();
		$requests = db_query_rows('SELECT * FROM '.TB_PREF.'wh_material_requests WHERE linked_doc_type='
			.ST_PURCHORDER.' AND linked_doc_no='.$number.' FOR UPDATE');
		if ($requests === array())
			return;
		if (!$requests || count($requests) !== 1)
			dimension_financial_reference_failure();
		$request = $requests[0];
		$id = (int)$request['request_id'];
		$header = db_query_single_row('SELECT * FROM '.TB_PREF.'purch_orders WHERE order_no='.$number.' FOR UPDATE');
		if (!$header || $request['request_type'] !== 'purchase'
			|| !in_array($request['status'], array('ordered','fulfilled'), true)
			|| $request['warehouse_loc_code'] !== $header['into_stock_location'])
			dimension_financial_reference_failure();
		if ($header['requisition_id'])
			return;

		require_once __DIR__.'/../../inventory/warehouse/includes/db/warehouse_material_core_db.inc';
		$history = material_core_history($id);
		$lines = db_query_rows('SELECT * FROM '.TB_PREF.'wh_material_request_lines WHERE request_id='.$id.' ORDER BY line_id FOR UPDATE');
		$details = db_query_rows('SELECT * FROM '.TB_PREF.'purch_order_details WHERE order_no='.$number.' ORDER BY po_detail_item FOR UPDATE');
		if (!$history || !$history['drafts'] || !$history['actions'] || !$lines || !$details || count($details) !== count($lines))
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

		$complete = true;
		foreach ($lines as $index => $line) {
			$detail = $details[$index];
			$received = 0;
			$items = db_query_rows('SELECT i.item_code,i.qty_recd,g.purch_order_no,g.supplier_id,g.loc_code FROM '
				.TB_PREF.'grn_items i JOIN '.TB_PREF.'grn_batch g ON g.id=i.grn_batch_id WHERE i.po_detail_item='
				.(int)$detail['po_detail_item'].' ORDER BY i.id FOR UPDATE');
			if ($items === false || $detail['item_code'] !== $line['stock_id'])
				dimension_financial_reference_failure();
			foreach ($items as $item) {
				if ((int)$item['purch_order_no'] !== $number || $item['item_code'] !== $line['stock_id']
					|| $item['loc_code'] !== $request['warehouse_loc_code'] || $item['supplier_id'] !== $header['supplier_id'])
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
