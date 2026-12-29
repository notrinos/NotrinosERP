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
	Approval of documents that are entered on a form of their own:
	quotations, credit notes, payments, goods receipts and the material
	and production entries of a work order.

	Notrinos\Core\EntryDocuments saves, shows and posts them. Only a new document waits. Changing a posted document is not covered.
***********************************************************************/

include_once($path_to_root . '/includes/approval/ui/approval_ui.inc');

ApprovalWorkflow::registerTransactionType(ST_SALESQUOTE, array(
	'label'          => _('Sales Quotation'),
	'application'    => 'orders',
	'executor'       => 'Notrinos\Core\EntryDocuments::postQuotation',
	'amount_getter'  => 'get_sales_draft_amount',
	'draft_renderer' => 'render_sales_draft',
	'edit_url'       => 'sales/sales_order_entry.php?NewQuotation=Yes',
));

ApprovalWorkflow::registerTransactionType(ST_CUSTCREDIT, array(
	'label'          => _('Customer Credit Note'),
	'application'    => 'orders',
	'executor'       => 'Notrinos\Core\EntryDocuments::postCustomerCredit',
	'amount_getter'  => 'Notrinos\Core\EntryDocuments::customerCreditAmount',
	'draft_renderer' => 'Notrinos\Core\EntryDocuments::showCustomerCredit',
	'edit_url'       => 'sales/credit_note_entry.php?NewCredit=Yes',
));

ApprovalWorkflow::registerTransactionType(ST_CUSTPAYMENT, array(
	'label'          => _('Customer Payment'),
	'application'    => 'orders',
	'executor'       => 'Notrinos\Core\EntryDocuments::postPayment',
	'amount_getter'  => 'Notrinos\Core\EntryDocuments::paymentAmount',
	'draft_renderer' => 'Notrinos\Core\EntryDocuments::showPayment',
	'edit_url'       => 'sales/customer_payments.php',
));

ApprovalWorkflow::registerTransactionType(ST_SUPPAYMENT, array(
	'label'          => _('Supplier Payment'),
	'application'    => 'AP',
	'executor'       => 'Notrinos\Core\EntryDocuments::postPayment',
	'amount_getter'  => 'Notrinos\Core\EntryDocuments::paymentAmount',
	'draft_renderer' => 'Notrinos\Core\EntryDocuments::showPayment',
	'edit_url'       => 'purchasing/supplier_payment.php',
));

ApprovalWorkflow::registerTransactionType(ST_SUPPCREDIT, array(
	'label'          => _('Supplier Credit Note'),
	'application'    => 'AP',
	'executor'       => 'Notrinos\Core\EntryDocuments::postSupplierCredit',
	'amount_getter'  => 'Notrinos\Core\EntryDocuments::supplierCreditAmount',
	'draft_renderer' => 'Notrinos\Core\EntryDocuments::showSupplierCredit',
	'edit_url'       => 'purchasing/supplier_credit.php?New=1',
));

ApprovalWorkflow::registerTransactionType(ST_SUPPRECEIVE, array(
	'approver_areas' => array('SA_GRN'),
	'label'          => _('Goods Receipt'),
	'date_fields'    => array('line_items.*.req_del_date'),
	'application'    => 'AP',
	'executor'       => 'Notrinos\Core\EntryDocuments::postGoodsReceipt',
	'amount_getter'  => 'Notrinos\Core\EntryDocuments::goodsReceiptAmount',
	'draft_renderer' => 'Notrinos\Core\EntryDocuments::showGoodsReceipt',
	'edit_url'       => 'purchasing/inquiry/po_search.php',
));

ApprovalWorkflow::registerTransactionType(ST_MANUISSUE, array(
	'label'          => _('Work Order Issue'),
	'application'    => 'manuf',
	'executor'       => 'Notrinos\Core\EntryDocuments::postWorkOrderIssue',
	'amount_getter'  => 'Notrinos\Core\EntryDocuments::workOrderAmount',
	'draft_renderer' => 'Notrinos\Core\EntryDocuments::showWorkOrderMovement',
	'edit_url'       => 'manufacturing/search_work_orders.php?outstanding_only=1',
));

ApprovalWorkflow::registerTransactionType(ST_MANURECEIVE, array(
	'label'          => _('Work Order Production'),
	'application'    => 'manuf',
	'executor'       => 'Notrinos\Core\EntryDocuments::postWorkOrderProduction',
	'amount_getter'  => 'Notrinos\Core\EntryDocuments::workOrderAmount',
	'draft_renderer' => 'Notrinos\Core\EntryDocuments::showWorkOrderMovement',
	'edit_url'       => 'manufacturing/search_work_orders.php?outstanding_only=1',
));
