<?php

namespace Notrinos\Navigation;

/** Read the persisted sales and purchasing document chain around one document. Writes nothing. */
final class DocumentFlow
{
    /** Most documents one chain reads. */
    public const LIMIT = 50;

    /**
     * Return the document kind's native record, key, viewer area and chronological stage.
     *
     * @return array{0:string,1:string,2:string,3:int}|false
     */
    public static function kind(int $type)
    {
        $types = [
            ST_SALESQUOTE => ['sales_orders', 'order_no', 'SA_SALESTRANSVIEW', 0],
            ST_SALESORDER => ['sales_orders', 'order_no', 'SA_SALESTRANSVIEW', 1],
            ST_CUSTDELIVERY => ['debtor_trans', 'trans_no', 'SA_SALESTRANSVIEW', 2],
            ST_SALESINVOICE => ['debtor_trans', 'trans_no', 'SA_SALESTRANSVIEW', 3],
            ST_CUSTCREDIT => ['debtor_trans', 'trans_no', 'SA_SALESTRANSVIEW', 4],
            ST_CUSTPAYMENT => ['debtor_trans', 'trans_no', 'SA_SALESTRANSVIEW', 4],
            ST_PURCHREQUISITION => ['purch_requisitions', 'id', 'SA_PURCHREQUISITION', 0],
            ST_PURCHRFQ => ['purch_rfq', 'id', 'SA_PURCHRFQ', 1],
            ST_PURCHORDER => ['purch_orders', 'order_no', 'SA_SUPPTRANSVIEW', 2],
            ST_SUPPRECEIVE => ['grn_batch', 'id', 'SA_SUPPTRANSVIEW', 3],
            ST_SUPPINVOICE => ['supp_trans', 'trans_no', 'SA_SUPPTRANSVIEW', 4],
            ST_SUPPCREDIT => ['supp_trans', 'trans_no', 'SA_SUPPTRANSVIEW', 5],
            ST_SUPPAYMENT => ['supp_trans', 'trans_no', 'SA_SUPPTRANSVIEW', 5],
        ];
        return $types[$type] ?? false;
    }

    /**
     * Read one document the user may view, with the native quantities or allocations that drive its status.
     *
     * @return array|false The stored row plus flow_type, flow_number, flow_stage, flow_remaining,
     *                     flow_invoiced_prepayments and flow_voided; false when absent or not allowed.
     */
    public static function record(int $type, int $number)
    {
        $kind = self::kind($type);
        if (!$kind || $number <= 0 || !user_check_access($kind[2])) {
            return false;
        }

        [$table, $key, , $stage] = $kind;
        $prefix = TB_PREF;
        $where = match ($table) {
            'sales_orders' => ' AND d.trans_type='.$type,
            'debtor_trans', 'supp_trans' => ' AND d.type='.$type,
            default => '',
        };
        $remaining = match ($type) {
            ST_SALESQUOTE, ST_SALESORDER => '(SELECT MAX(quantity-qty_sent) FROM '.$prefix.'sales_order_details'
                .' WHERE order_no=d.order_no AND trans_type='.$type.')',
            ST_CUSTDELIVERY => '(SELECT MAX(quantity-qty_done) FROM '.$prefix.'debtor_trans_details'
                .' WHERE debtor_trans_no=d.trans_no AND debtor_trans_type='.$type.')',
            ST_PURCHORDER => '(SELECT MAX(quantity_ordered-quantity_received) FROM '.$prefix.'purch_order_details'
                .' WHERE order_no=d.order_no)',
            ST_SUPPRECEIVE => '(SELECT MAX(qty_recd-quantity_inv) FROM '.$prefix.'grn_items WHERE grn_batch_id=d.id)',
            // A prepayment invoice bills its part of the order, the other amounts are those of the whole order.
            ST_SALESINVOICE => 'IF(d.prep_amount>0, d.prep_amount, d.ov_amount+d.ov_gst+d.ov_freight+d.ov_freight_tax+d.ov_discount)-d.alloc',
            ST_SUPPINVOICE => 'd.ov_amount+d.ov_gst+d.ov_discount-d.alloc',
            default => 'NULL',
        };
        $invoicedPrepayments = $type === ST_SALESORDER
            ? '(SELECT COALESCE(SUM(t.prep_amount),0) FROM '.$prefix.'debtor_trans t WHERE t.type='.ST_SALESINVOICE
                .' AND t.order_=d.order_no AND t.debtor_no=d.debtor_no AND NOT EXISTS'
                .' (SELECT 1 FROM '.$prefix.'voided iv WHERE iv.type=t.type AND iv.id=t.trans_no))'
            : '0';
        $rows = self::rows('SELECT d.*, '.$remaining.' AS flow_remaining, '.$invoicedPrepayments.' AS flow_invoiced_prepayments,'
            .' EXISTS(SELECT 1 FROM '.$prefix.'voided v WHERE v.type='.$type.' AND v.id=d.'.$key.') AS flow_voided'
            .' FROM '.$prefix.$table.' d WHERE d.'.$key.'='.$number.$where.' LIMIT 2');
        if (count($rows) !== 1) {
            return false;
        }
        return $rows[0] + ['flow_type' => $type, 'flow_number' => $number, 'flow_stage' => $stage];
    }

    /**
     * Walk toward the source, then forward. Cap unusually large histories without guessing links.
     *
     * @return array{records:array<string,array>,more:bool} Records keyed "type:number" in chain order.
     */
    public static function read(int $type, int $number): array
    {
        $records = $links = $visited = [];
        $pending = [[$type, $number, true]];
        while ($pending && count($records) < self::LIMIT) {
            [$currentType, $currentNumber, $upstream] = array_shift($pending);
            $key = $currentType.':'.$currentNumber;
            $direction = $key.':'.(int) $upstream;
            if (isset($visited[$direction])) {
                continue;
            }
            $visited[$direction] = true;
            $document = $records[$key] ?? self::record($currentType, $currentNumber);
            if (!$document) {
                continue;
            }
            $records[$key] = $document;
            if (!isset($links[$key])) {
                $queries = self::kind($currentType)[2] === 'SA_SALESTRANSVIEW'
                    ? self::salesLinks($document) : self::purchasingLinks($document);
                $links[$key] = $queries
                    ? self::rows('SELECT * FROM (SELECT 0 AS document_type, 0 AS document_number UNION '
                        .implode(' UNION ', $queries).') linked WHERE document_number>0'
                        .' ORDER BY document_type, document_number LIMIT '.(self::LIMIT + 1))
                    : [];
            }
            foreach ($links[$key] as $link) {
                $linkedType = (int) $link['document_type'];
                $kind = self::kind($linkedType);
                if ($kind && ($upstream || $kind[3] > $document['flow_stage'])) {
                    $pending[] = [$linkedType, (int) $link['document_number'], $kind[3] < $document['flow_stage']];
                }
            }
        }
        uasort($records, static fn ($left, $right) => [$left['flow_stage'], $left['flow_type'], $left['flow_number']]
            <=> [$right['flow_stage'], $right['flow_type'], $right['flow_number']]);
        return ['records' => $records, 'more' => !empty($pending)];
    }

    /** Exact sales links recorded by order conversion, fulfillment lines and allocation writers. */
    private static function salesLinks(array $document): array
    {
        $type = $document['flow_type'];
        $no = $document['flow_number'];
        $debtor = (int) $document['debtor_no'];
        $prefix = TB_PREF;

        $links = [];
        if ($type === ST_SALESQUOTE) {
            $links[] = 'SELECT '.ST_SALESORDER.', order_no FROM '.$prefix.'sales_orders'
                .' WHERE trans_type='.ST_SALESORDER.' AND debtor_no='.$debtor.' AND branch_code='.(int) $document['branch_code']
                .' AND JSON_CONTAINS(custom_data, '.db_escape((string) $no).', \'$.source_quotations\')';
        } elseif ($type === ST_SALESORDER) {
            $sources = json_decode($document['custom_data'] ?? '', true);
            $quotes = array_filter(array_map('intval', (array) ($sources['source_quotations'] ?? [])));
            if ($quotes) {
                $links[] = 'SELECT '.ST_SALESQUOTE.', order_no FROM '.$prefix.'sales_orders WHERE trans_type='.ST_SALESQUOTE
                    .' AND debtor_no='.$debtor.' AND branch_code='.(int) $document['branch_code']
                    .' AND order_no IN ('.implode(',', $quotes).')';
            }
            $links[] = 'SELECT type, trans_no FROM '.$prefix.'debtor_trans WHERE debtor_no='.$debtor.' AND order_='.$no
                .' AND type IN ('.ST_CUSTDELIVERY.','.ST_SALESINVOICE.')';
        } elseif (($type === ST_CUSTDELIVERY || $type === ST_SALESINVOICE) && $document['order_'] > 0) {
            $links[] = 'SELECT '.ST_SALESORDER.', order_no FROM '.$prefix.'sales_orders WHERE trans_type='.ST_SALESORDER
                .' AND debtor_no='.$debtor.' AND order_no='.(int) $document['order_'];
        }

        if ($type === ST_CUSTDELIVERY || $type === ST_SALESINVOICE) {
            $child = $type === ST_CUSTDELIVERY ? ST_SALESINVOICE : ST_CUSTCREDIT;
            $links[] = 'SELECT t.type, t.trans_no FROM '.$prefix.'debtor_trans_details parent'
                .' JOIN '.$prefix.'debtor_trans_details child ON child.src_id=parent.id AND child.debtor_trans_type='.$child
                .' JOIN '.$prefix.'debtor_trans t ON t.type='.$child.' AND t.trans_no=child.debtor_trans_no AND t.debtor_no='.$debtor
                .' WHERE parent.debtor_trans_type='.$type.' AND parent.debtor_trans_no='.$no;
        }
        if ($type === ST_SALESINVOICE || $type === ST_CUSTCREDIT) {
            $parent = $type === ST_SALESINVOICE ? ST_CUSTDELIVERY : ST_SALESINVOICE;
            $links[] = 'SELECT t.type, t.trans_no FROM '.$prefix.'debtor_trans_details child'
                .' JOIN '.$prefix.'debtor_trans_details parent ON parent.id=child.src_id AND parent.debtor_trans_type='.$parent
                .' JOIN '.$prefix.'debtor_trans t ON t.type='.$parent.' AND t.trans_no=parent.debtor_trans_no AND t.debtor_no='.$debtor
                .' WHERE child.debtor_trans_type='.$type.' AND child.debtor_trans_no='.$no;
        }
        return array_merge($links, self::allocationLinks($type, $no, $debtor, true));
    }

    /** Exact purchasing links from source IDs and the native receipt and invoice line owners. */
    private static function purchasingLinks(array $document): array
    {
        $type = $document['flow_type'];
        $no = $document['flow_number'];
        $supplier = (int) ($document['supplier_id'] ?? 0);
        $prefix = TB_PREF;
        $supplierInvoice = ' AND t.supplier_id='.$supplier.' AND t.type IN ('.ST_SUPPINVOICE.','.ST_SUPPCREDIT.')';

        $links = [];
        if ($type === ST_PURCHREQUISITION) {
            $links[] = 'SELECT '.ST_PURCHRFQ.', id FROM '.$prefix.'purch_rfq WHERE requisition_id='.$no;
            $links[] = 'SELECT '.ST_PURCHORDER.', order_no FROM '.$prefix.'purch_orders WHERE requisition_id='.$no;
        } elseif ($type === ST_PURCHRFQ) {
            $links[] = 'SELECT '.ST_PURCHREQUISITION.', requisition_id FROM '.$prefix.'purch_rfq WHERE id='.$no;
            $links[] = 'SELECT '.ST_PURCHORDER.', order_no FROM '.$prefix.'purch_orders WHERE rfq_id='.$no;
        } elseif ($type === ST_PURCHORDER) {
            $links[] = 'SELECT '.ST_PURCHREQUISITION.', requisition_id FROM '.$prefix.'purch_orders WHERE order_no='.$no;
            $links[] = 'SELECT '.ST_PURCHRFQ.', rfq_id FROM '.$prefix.'purch_orders WHERE order_no='.$no;
            $links[] = 'SELECT '.ST_SUPPRECEIVE.', id FROM '.$prefix.'grn_batch WHERE purch_order_no='.$no.' AND supplier_id='.$supplier;
            $links[] = 'SELECT t.type, t.trans_no FROM '.$prefix.'purch_order_details poline'
                .' JOIN '.$prefix.'supp_invoice_items item ON item.po_detail_item_id=poline.po_detail_item'
                .' JOIN '.$prefix.'supp_trans t ON t.type=item.supp_trans_type AND t.trans_no=item.supp_trans_no'.$supplierInvoice
                .' WHERE poline.order_no='.$no;
        } elseif ($type === ST_SUPPRECEIVE) {
            $links[] = 'SELECT '.ST_PURCHORDER.', order_no FROM '.$prefix.'purch_orders'
                .' WHERE supplier_id='.$supplier.' AND order_no='.(int) $document['purch_order_no'];
            $links[] = 'SELECT t.type, t.trans_no FROM '.$prefix.'grn_items line'
                .' JOIN '.$prefix.'supp_invoice_items item ON item.grn_item_id=line.id'
                .' JOIN '.$prefix.'supp_trans t ON t.type=item.supp_trans_type AND t.trans_no=item.supp_trans_no'.$supplierInvoice
                .' WHERE line.grn_batch_id='.$no;
        } elseif ($type === ST_SUPPINVOICE || $type === ST_SUPPCREDIT) {
            $links[] = 'SELECT '.ST_SUPPRECEIVE.', batch.id FROM '.$prefix.'supp_invoice_items item'
                .' JOIN '.$prefix.'grn_items grn ON grn.id=item.grn_item_id'
                .' JOIN '.$prefix.'grn_batch batch ON batch.id=grn.grn_batch_id AND batch.supplier_id='.$supplier
                .' WHERE item.supp_trans_type='.$type.' AND item.supp_trans_no='.$no;
            $links[] = 'SELECT '.ST_PURCHORDER.', po.order_no FROM '.$prefix.'supp_invoice_items item'
                .' JOIN '.$prefix.'purch_order_details line ON line.po_detail_item=item.po_detail_item_id'
                .' JOIN '.$prefix.'purch_orders po ON po.order_no=line.order_no AND po.supplier_id='.$supplier
                .' WHERE item.supp_trans_type='.$type.' AND item.supp_trans_no='.$no;
        }
        return array_merge($links, self::allocationLinks($type, $no, $supplier, false));
    }

    /** Follow only amounts actually allocated between the document and its own counterparty. */
    private static function allocationLinks(int $type, int $number, int $person, bool $sales): array
    {
        $table = TB_PREF.($sales ? 'cust_allocations' : 'supp_allocations');
        $invoice = $sales ? ST_SALESINVOICE : ST_SUPPINVOICE;
        $order = $sales ? ST_SALESORDER : ST_PURCHORDER;
        $credit = $sales ? ST_CUSTCREDIT : ST_SUPPCREDIT;
        $payment = $sales ? ST_CUSTPAYMENT : ST_SUPPAYMENT;

        if ($type === $invoice || $type === $order) {
            return ['SELECT trans_type_from, trans_no_from FROM '.$table
                .' WHERE trans_type_to='.$type.' AND trans_no_to='.$number.' AND person_id='.$person
                .' AND amt>0 AND trans_type_from IN ('.$credit.','.$payment.')'];
        }
        if ($type === $credit || $type === $payment) {
            return ['SELECT trans_type_to, trans_no_to FROM '.$table
                .' WHERE trans_type_from='.$type.' AND trans_no_from='.$number.' AND person_id='.$person
                .' AND amt>0 AND trans_type_to IN ('.$invoice.','.$order.')'];
        }
        return [];
    }

    /** Read every row of a bounded lookup; a failed lookup contributes no rows. */
    private static function rows(string $sql): array
    {
        $result = db_query($sql);
        if (!$result) {
            return [];
        }
        $rows = [];
        while ($row = db_fetch_assoc($result)) {
            $rows[] = $row;
        }
        db_free_result($result);
        return $rows;
    }
}
