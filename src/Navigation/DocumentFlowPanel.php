<?php

namespace Notrinos\Navigation;

/** The Document flow panel on sales and purchasing document pages. */
final class DocumentFlowPanel
{
    /**
     * Show the persisted commercial chain around the current document without writing business state.
     *
     * @param mixed $type   Transaction type of the document on the page (request values are checked here).
     * @param mixed $number Its transaction number.
     */
    public static function display($type, $number): void
    {
        global $path_to_root, $systypes_array;

        if (!is_scalar($type) || !is_scalar($number) || !ctype_digit((string) $type) || !ctype_digit((string) $number)) {
            return;
        }
        $type = (int) $type;
        $number = (int) $number;
        $flow = DocumentFlow::read($type, $number);
        if (!$flow['records']) {
            return;
        }

        echo '<section aria-label="'.htmlspecialchars(_('Document flow'), ENT_QUOTES, 'UTF-8').'">';
        display_heading2(_('Document flow'));
        start_table(TABLESTYLE);
        table_header([_('Document'), _('Reference'), _('Status'), _('Next action')]);
        $stripe = 0;
        foreach ($flow['records'] as $row) {
            $rowType = $row['flow_type'];
            $rowNumber = $row['flow_number'];
            $label = htmlspecialchars($systypes_array[$rowType].' #'.$rowNumber, ENT_QUOTES, 'UTF-8');
            $url = match ($rowType) {
                ST_PURCHREQUISITION => 'purchasing/purch_requisition_entry.php?requisition_id='.$rowNumber,
                ST_PURCHRFQ => 'purchasing/purch_rfq_entry.php?rfq_id='.$rowNumber,
                default => commercial_document_url($rowType, $rowNumber),
            };
            alt_table_row_color($stripe);
            if ($rowType === $type && $rowNumber === $number) {
                label_cell('<strong aria-current="page">'.$label.'</strong>');
            } else {
                label_cell('<a href="'.htmlspecialchars($path_to_root.'/'.$url, ENT_QUOTES, 'UTF-8').'">'.$label.'</a>');
            }
            label_cell(htmlspecialchars($row['reference'], ENT_QUOTES, 'UTF-8', false));
            label_cell(self::status($row));
            $action = self::action($row);
            label_cell($action ? '<a href="'.htmlspecialchars($path_to_root.'/'.$action[2], ENT_QUOTES, 'UTF-8').'">'
                .htmlspecialchars($action[1], ENT_QUOTES, 'UTF-8').'</a>' : '');
            end_row();
        }
        end_table();
        if ($flow['more']) {
            display_note(sprintf(_('Showing the first %d related documents.'), DocumentFlow::LIMIT), 0, 0);
        }
        echo '</section>';
    }

    /**
     * Open only an authorized native entry form while work remains on this document.
     *
     * @return array{0:string,1:string,2:string}|null Security area, link text and root-relative URL.
     */
    public static function action(array $row): ?array
    {
        if ($row['flow_voided'] || floatcmp($row['flow_remaining'] ?? 0, 0) <= 0) {
            return null;
        }

        $number = $row['flow_number'];
        $action = match ($row['flow_type']) {
            ST_SALESQUOTE => user_check_access('SA_SALESORDER')
                ? ['SA_SALESQUOTE', _('Create sales order'), 'sales/sales_order_entry.php?NewQuoteToSalesOrder='.$number]
                : null,
            ST_SALESORDER => floatcmp(($row['alloc'] ?? 0) + ($row['flow_invoiced_prepayments'] ?? 0), $row['prep_amount']) >= 0
                ? ['SA_SALESDELIVERY', _('Dispatch order'), 'sales/customer_delivery.php?OrderNumber='.$number]
                : (floatcmp($row['flow_invoiced_prepayments'], $row['total']) < 0
                    ? ['SA_SALESINVOICE', _('Review prepayments'), 'sales/customer_invoice.php?InvoicePrepayments='.$number]
                    : null),
            ST_CUSTDELIVERY => ['SA_SALESINVOICE', _('Invoice delivery'), 'sales/customer_invoice.php?DeliveryNumber='.$number],
            ST_SALESINVOICE => ['SA_SALESPAYMNT', _('Enter customer payment'), 'sales/customer_payments.php?SInvoice='.$number],
            ST_PURCHORDER => ['SA_GRN', _('Receive order'), 'purchasing/po_receive_items.php?PONumber='.$number],
            ST_SUPPRECEIVE => ['SA_SUPPLIERINVOICE', _('Invoice receipt'),
                'purchasing/supplier_invoice.php?New=1&ReceiptNumber='.$number],
            ST_SUPPINVOICE => ['SA_SUPPLIERPAYMNT', _('Enter supplier payment'),
                'purchasing/supplier_payment.php?PInvoice='.$number.'&trans_type='.ST_SUPPINVOICE],
            default => null,
        };
        return $action && user_check_access($action[0]) ? $action : null;
    }

    /** Translate the quantities, stored lifecycle state or void marker of one document. */
    public static function status(array $row): string
    {
        global $path_to_root;

        if ($row['flow_voided']) {
            return _('Voided');
        }
        if (isset($row['status'])) {
            include_once $path_to_root.'/purchasing/includes/db/purch_requisition_db.inc';
            include_once $path_to_root.'/purchasing/includes/db/purch_rfq_db.inc';
            $statuses = $row['flow_type'] === ST_PURCHRFQ ? get_purch_rfq_statuses() : get_purch_requisition_statuses();
            return $statuses[$row['status']] ?? _('Unknown');
        }

        $open = floatcmp($row['flow_remaining'] ?? 0, 0) > 0;
        return match ($row['flow_type']) {
            ST_SALESQUOTE => $open ? _('Open') : _('Closed'),
            ST_SALESORDER => $open ? _('Open for dispatch') : _('Closed for dispatch'),
            ST_CUSTDELIVERY, ST_SUPPRECEIVE => $open ? _('Awaiting invoice') : _('Posted'),
            ST_SALESINVOICE, ST_SUPPINVOICE => $open ? _('Balance due') : _('Settled'),
            ST_PURCHORDER => $open ? _('Open for receipt') : _('Closed for receipt'),
            default => _('Posted'),
        };
    }
}
