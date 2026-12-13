<?php

namespace Notrinos\Sales\EInvoice;

use RuntimeException;

/** Capture a posted sales invoice and its original tax amounts in one company ledger snapshot. */
final class MisaPostedInvoiceSource
{
    /** Read only the current company's posted sales invoice after the native Sales permission check. */
    public static function read(int $invoiceNumber, string $paymentMethod): array
    {
        require_once __DIR__.'/../../../includes/db/query_rows.inc';
        if ($invoiceNumber <= 0 || !user_check_access('SA_VATEINVOICE') || !user_check_access('SA_SALESTRANSVIEW')
            || !user_check_access('SA_SALESINVOICE') || get_company_currency() !== 'VND') {
            throw new RuntimeException(_('The sales invoice is unavailable for Vietnam VAT draft preparation.'));
        }
        if (db_transaction_is_open() || !db_query('SET TRANSACTION ISOLATION LEVEL REPEATABLE READ, READ ONLY')
            || !begin_transaction()) {
            throw new RuntimeException(_('The posted invoice snapshot could not be opened.'));
        }
        try {
            $invoice = db_query_single_row('SELECT invoice.*, customer.curr_code, customer.name AS DebtorName,'
                .' customer.address, customer.tax_id, voided.id IS NOT NULL AS voided'
                .' FROM '.TB_PREF.'debtor_trans invoice'
                .' INNER JOIN '.TB_PREF.'debtors_master customer ON customer.debtor_no=invoice.debtor_no'
                .' LEFT JOIN '.TB_PREF.'voided voided ON voided.type=invoice.type AND voided.id=invoice.trans_no'
                .' WHERE invoice.type='.(int)ST_SALESINVOICE.' AND invoice.trans_no='.$invoiceNumber.' LIMIT 2');
            if (!$invoice) {
                throw new RuntimeException(_('The posted sales invoice and its currency could not be verified.'));
            }
            $rows = get_customer_trans_details(ST_SALESINVOICE, $invoiceNumber);
            $taxes = db_query_rows('SELECT rate, ex_rate, net_amount, amount FROM '.TB_PREF.'trans_tax_details'
                .' WHERE trans_type='.(int)ST_SALESINVOICE.' AND trans_no='.$invoiceNumber.' AND (net_amount<>0 OR amount<>0)');
            if (!$rows || $taxes === false) {
                throw new RuntimeException(_('The posted sales and VAT rows could not be read.'));
            }
            $details = [];
            while ($row = db_fetch_assoc($rows)) {
                $details[] = $row;
            }
            $snapshot = MisaPostedInvoice::snapshot($invoice, $details, $taxes, $paymentMethod);
            if (!commit_transaction()) {
                throw new RuntimeException(_('The posted invoice snapshot could not be completed.'));
            }
            return $snapshot;
        } finally {
            if (db_transaction_is_open()) {
                cancel_transaction();
            }
        }
    }
}
