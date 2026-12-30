<?php

namespace Notrinos\Navigation;

/** Short, read-only guides to the built-in applications. */
final class ModuleGuides
{
    /** Look up Vietnamese guide messages that system gettext leaves untranslated. */
    public static function translator(): \Closure
    {
        $catalog = dirname(__DIR__, 2).'/lang/vi_VN/LC_MESSAGES/vi_VN.po';
        $messages = ($_SESSION['language']->code ?? '') === 'vi_VN' && is_readable($catalog)
            ? (new \gettext_php_support_parser())->parse($catalog)
            : [];
        return static fn(string $message): string => $messages[$message] ?? $message;
    }

    /** Resolve the application that owns a direct link, using the tab for shared screens. */
    private static function applicationForScript(string $script, string $application, bool $fixedAsset): string
    {
        $folder = explode('/', $script, 2)[0];
        return match (true) {
            $fixedAsset && in_array($folder, ['sales', 'purchasing', 'inventory'], true) => 'assets',
            $script === 'admin/dashboard.php' => $application,
            in_array($script, ['admin/notrinos_store.php', 'admin/inst_module.php', 'admin/inst_theme.php',
                'admin/inst_chart.php', 'admin/inst_lang.php', 'admin/pay_ctry_packs.php', 'admin/pay_ctry_trust.php',
                'admin/payroll_pro.php'], true) => 'store',
            default => match ($folder) {
                'sales' => 'orders',
                'purchasing' => 'AP',
                'inventory' => 'stock',
                'manufacturing' => 'manuf',
                'fixed_assets' => 'assets',
                'tracking' => 'proj',
                'gl' => 'GL',
                'admin', 'taxes' => 'system',
                default => isset($_SESSION['App']->applications[$folder]) ? $folder : $application,
            },
        };
    }

    /** A refusal can be rendered before a non-menu page sets its own Online Help topic. */
    public static function deniedHelpTopic(string $script): string
    {
        if ($script === 'admin/approval_view_draft.php')
            return 'Approval System';
        if (str_starts_with($script, 'modules/import_export_customer/'))
            return 'Sales';
        if (str_starts_with($script, 'modules/import_export_item/'))
            return 'Inventory';

        // A disabled module has no menu tab, but its entry scripts can still be refused.
        $folder = explode('/', $script, 2)[0];
        foreach (module_applications_load() as $tab) {
            if ($tab['module'] === $folder && is_callable([$tab['class'], 'module_denied_help_topic']))
                return $tab['class']::module_denied_help_topic($script);
        }
        $application = self::applicationForScript($script, '', false);
        $topic = $_SESSION['App']->applications[$application]->help_context ?? '';
        return $topic !== '' ? access_string($topic, true) : 'Help';
    }

    /** Return the Help target for the requested script, using the tab for shared screens. */
    public static function target(string $script, string $application, bool $fixedAsset): string
    {
        $index = 'admin/user_guide.php';
        if ($script === $index) {
            return $index;
        }

        $application = self::applicationForScript($script, $application, $fixedAsset);
        $app = $_SESSION['App']->applications[$application] ?? null;
        $guide = $app ? (self::registeredGuide($app) ?? self::catalog()[$application] ?? null) : null;
        if (is_string($guide)) {
            return $script === $guide ? $index : $guide;
        }
        return $index.($guide ? '?guide='.rawurlencode($application) : '');
    }

    /**
     * Read an optional application-owned guide, including applications registered by extensions.
     *
     * A step for a page that the company's menu profile left out of this application's menu is dropped, unless the
     * menu still shows that page under another entry, so the guide never sends a user to a page the menu hides.
     */
    public static function registeredGuide(object $application): array|string|null
    {
        $guide = is_callable([$application, 'module_user_guide']) ? $application->module_user_guide() : null;
        $hiddenLinks = $application->menu_profile_hidden_links ?? [];
        if (!is_array($guide) || !isset($guide[2]) || !is_array($guide[2]) || $hiddenLinks === []) {
            return $guide;
        }
        $shownLinks = [];
        foreach ($application->modules ?? [] as $module) {
            foreach (array_merge($module->lappfunctions, $module->rappfunctions) as $function) {
                $shownLinks[rtrim((string)$function->link, '?')] = true;
            }
        }
        $guide[2] = array_values(array_filter($guide[2], function ($step) use ($hiddenLinks, $shownLinks) {
            $link = rtrim((string)($step[1] ?? ''), '?');
            return !isset($hiddenLinks[$link]) || isset($shownLinks[$link]);
        }));
        return $guide;
    }

    /**
     * Whether the company's menu profile shows entries of the given size.
     *
     * @param string $entryProfile Smallest profile that shows the entry: simple, standard or advanced.
     */
    private static function menuProfileShows(string $entryProfile): bool
    {
        return menu_profile_shows($entryProfile, menu_profile_current());
    }

    /** Return guides keyed by application ID. Each step has a label, relative URL, required areas and instruction. */
    public static function catalog(bool $showPayrollPro = false, bool $showCountryPacks = false): array
    {
        require_once dirname(__DIR__, 2).'/applications/application.php';
        global $SysPrefs;
        // Keep the translated guide messages intact until localized versions of these steps exist.
        $language = $_SESSION['language']->code ?? 'C';
        $english = $language === 'C' || preg_match('/^en(?:[_-]|$)/i', $language);
        return [
            'orders' => [_('Sales'), _('Follow a customer order through delivery, invoicing and payment.'), [
                // Customer setup comes first; each step keeps its page's own access area and menu profile.
                ...($english ? [
                    [_('Add and Manage Customers'), 'sales/manage/customers.php', 'SA_CUSTOMER',
                        _('Search for the customer first. Enter a unique Customer Short Name and check Payment Terms, Credit Limit and Credit Status before Add New Customer. A default branch is created with the customer.')],
                    [_('Customer Branches'), 'sales/manage/customer_branches.php', 'SA_CUSTOMER',
                        _('Add a branch only for another delivery address or tax treatment. Branches are listed by short name, so check Branch on each new quotation, order and payment.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Credit Status Setup'), 'sales/manage/credit_status.php', 'SA_CRSTATUS',
                        _('A status that disallows invoicing puts every customer with it on hold: new orders, deliveries and invoices stop. Change the status on the customer to release the hold.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Sales Pricelists'), 'sales/manage/sales_pricelists.php', 'SA_SALESPRICELIST',
                        _('Save the list, then choose Edit to add a rule. The usual price can remain even at the minimum quantity. Check the sales line before you promise a price.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_discount_programs']) ? [
                    [_('Discount Programs'), 'sales/manage/discount_programs.php', 'SA_SALESDISCOUNT',
                        _('Reopen the program to verify activation and coupon generation. Check eligibility and past use independently. If the review or saved total differs after Apply Coupon, stop and ask Finance.')],
                    [_('Discount Effectiveness'), 'sales/inquiry/rep_discount_analysis.php', 'SA_SALESREPORT',
                        _('Choose the dates and Apply Filter. The previous results can remain visible. Check the documents before reporting totals. Quotations can count as uses.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_margin_display']) ? [
                    [_('Sales Margin Analysis'), 'sales/inquiry/rep_sales_margin.php', 'SA_SALESREPORT',
                        _('Group by product, customer or salesperson. Check invoices with several lines before relying on the totals.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Sales Performance'), 'sales/inquiry/rep_sales_performance.php', 'SA_SALESREPORT',
                        _('Compare revenue, margin and commission. Check the invoices behind Orders and verify payment status separately.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_advanced_commissions']) ? [
                    [_('Commission Plans'), 'sales/manage/commission_plans.php', 'SA_SALESCOMMISSION',
                        _('Check the plan and dates. Open Tiers on its row to set the rate, then use Assignments to check who earns it.')],
                    [_('Commission Inquiry'), 'sales/inquiry/commission_inquiry.php', 'SA_SALESCOMMISSION',
                        _('Use Apply Filter to find entries. Run Batch can replace a paid entry and remove its payment details. Stop if the period has already been processed.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_advanced_credit_control']) ? [
                    [_('Credit Control Dashboard'), 'sales/manage/credit_control.php', 'SA_CREDITCONTROL',
                        _('Check Active Credit Holds and History. Save Review does not release a hold. If a hold covers deliveries, wait for clearance even if Process Dispatch appears.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_sales_agreements']) ? [
                    [_('Sales Agreements'), 'sales/sales_agreement_entry.php?New=1', 'SA_SALESAGREEMENT',
                        _('Check the customer, branch and dates. Choose Create Agreement to save the draft, then add the items and check the committed quantities before you confirm.')],
                    [_('Sales Agreement Inquiry'), 'sales/inquiry/sales_agreements_view.php', 'SA_SALESAGREEMENT',
                        _('Filter by the agreement start date. Open the reference to check the terms, approval and remaining quantities before creating an order.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_quotation_templates']) ? [
                    [_('Quotation Templates'), 'sales/manage/quotation_templates.php', 'SA_SALESQUOTETPL',
                        _('Check Template Lines before using a saved template. If Add Line or Apply Template is missing, enter the items individually in Sales Quotation Entry. Check the quantities, prices and Valid until date.')],
                ] : []),
                ...($english ? [
                    [_('Sales Quotation Entry'), 'sales/sales_order_entry.php?NewQuotation=Yes', 'SA_SALESQUOTE',
                        _('Check the items, prices and Valid until date. Choose Place Quotation and keep the quotation number. Wait for the customer to accept the offer before starting an order.')],
                    [_('Sales Quotation Inquiry'), 'sales/inquiry/sales_orders_view.php?type=32', 'SA_SALESTRANSVIEW',
                        _('Find the quotation and check its number. Use Edit to revise the offer. Sales Order starts an order from the quotation.')],
                ] : []),
                [_('Sales Order Entry'), 'sales/sales_order_entry.php?NewOrder=Yes', 'SA_SALESORDER',
                    $english
                        ? _('Choose the customer and branch. Press Enter in a quantity, price or discount field to confirm the line. Choose Place Order. If you see an order number, choose View This Order. If you see Review Sales order draft, wait for the reviewer. Do not enter the order again.')
                        : _('Select a customer and branch. Press Enter in a quantity, price or discount field to add the line or confirm an edit. The order draft stays available in the current sign-in session. Use Place Order when it is ready to submit.')],
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Project timesheets'), 'sales/project_timesheets.php', 'SA_PROJECTTIMESHEET',
                        _('Choose Record time, then check Project cost and Billable amount. A zero billing rate makes the time nonbillable. If the row says Awaiting approval, wait for the reviewer.')],
                ] : []),
                ...($english ? [
                    [_('Sales Order Inquiry'), 'sales/inquiry/sales_orders_view.php?type=30', 'SA_SALESTRANSVIEW',
                        _('Look up the saved order before making changes. You cannot remove a line that has already been delivered in part.')],
                ] : []),
                [_('Delivery Against Sales Orders'), 'sales/inquiry/sales_orders_view.php?OutstandingOnly=1', 'SA_SALESDELIVERY',
                    $english
                        ? _('Choose Dispatch on the order. Enter only the quantity shipping now in This Delivery. To ship the rest later, keep Automatically put balance on back order. Check the total before Process Dispatch.')
                        : _('Open an outstanding order and record the quantities actually shipped.')],
                [_('Invoice Against Sales Delivery'), 'sales/inquiry/sales_deliveries_view.php?OutstandingOnly=1', 'SA_SALESINVOICE',
                    $english
                        ? _('Choose Invoice on the delivery. Compare Delivered and Invoiced, then enter only the quantity to bill now in This Invoice. Check the due date and total before Process Invoice.')
                        : _('Open an outstanding delivery and invoice the delivered quantities.')],
                ...($english ? [
                    [_('Direct Delivery'), 'sales/sales_order_entry.php?NewDelivery=0', 'SA_SALESDELIVERY',
                        _('Use this only when goods leave without a sales order. Add each line, check Deliver from Location and Invoice before, then Place Delivery once. Choose Make Invoice Against This Delivery to bill it. If no delivery number appears, nothing was saved: enter a Sales Order instead.')],
                    [_('Direct Invoice'), 'sales/sales_order_entry.php?NewInvoice=0', 'SA_SALESINVOICE',
                        _('Use this to invoice goods that leave now without a delivery note. Check Payment, the lines and Due Date, then Place Invoice once. Stock is issued with the invoice. If no invoice number appears, nothing was saved: enter a Sales Order instead.')],
                ] : []),
                [_('Customer Payments'), 'sales/customer_payments.php', 'SA_SALESPAYMNT',
                    $english
                        ? _('Check whether the receipt already exists. Choose Into Bank Account first; if no invoices are listed, choose another account and then the right one again. Enter This Allocation for each invoice, check Amount last and choose Add Payment once.')
                        : _('Enter the receipt and allocate it to the customer’s open invoices. Reload the open draft in the same sign-in session to resume. Use Add Payment to post the receipt.')],
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Invoice Prepaid Orders'), 'sales/inquiry/sales_orders_view.php?PrepaidOrders=Yes', 'SA_SALESINVOICE',
                        _('For an order with Prepaid terms, first record the deposit in Customer Payments against the Sales Order line. Then open the order here and choose Process Invoice. The goods can be dispatched once the payments reach Pre-Payment Required.')],
                ] : []),
                [_('Customer Transaction Inquiry'), 'sales/inquiry/customer_inquiry.php', 'SA_SALESTRANSVIEW',
                    $english
                        ? _('Use Apply Filter to find a delivery, invoice or receipt. Open the number to verify it. Check the remaining quantity before Invoice and the original invoice before Credit This.')
                        : _('Find a saved transaction and follow its document links.')],
                ...($english && !empty($SysPrefs->prefs['use_rma']) ? [
                    [_('Return (RMA) Entry'), 'sales/sales_rma_entry.php?New=1', 'SA_SALESRETURN',
                        _('Open the invoice or delivery and choose Request Return (RMA). Choose the reason and enter the Return Qty. Set 0 for any item the customer keeps; clearing its tick box does not remove it. Check the total before Create RMA.')],
                    [_('RMA Inquiry'), 'sales/inquiry/sales_rma_view.php', 'SA_SALESRETURN',
                        _('Choose View/Edit to check the lines. For Pending, confirm a draft exists. If the warehouse received the goods, stop before Create Credit Note. It can add stock again. Ask Finance to verify any payment separately.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Customer Allocation Inquiry'), 'sales/inquiry/customer_allocation_inquiry.php', 'SA_SALESALLOC',
                        _('Compare Allocated and Balance. Include settled transactions to find a fully matched payment. Check for an existing receipt before starting another payment.')],
                ] : []),
                ...($english ? [
                    [_('Allocate Customer Payments or Credit Notes'), 'sales/allocations/customer_allocation_main.php', 'SA_SALESALLOC',
                        _('Choose Allocate on the existing receipt or credit. Enter This Allocation against the intended invoice, choose Process and check both balances.')],
                    [_('Customer Credit Notes'), 'sales/credit_note_entry.php?NewCredit=Yes', 'SA_SALESCREDIT',
                        _('Use this for a separate credit. For an invoice correction, check Credit This in Customer Transaction Inquiry first. For Items Written Off, choose the write-off account yourself; the list opens on a bank account.')],
                    [_('Point of Sale'), 'sales/sales_order_entry.php?PointOfSale=1', ['SA_SALESINVOICE', 'SA_POSSALE'],
                        _('For a cash sale, check the customer and branch, scan each item and review the total. Choose Complete Cash Sale once. Check the invoice number and Print Receipt before Start Next Sale.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Vietnam VAT e-invoice sandbox'), 'sales/inquiry/misa_vat_invoice.php', ['SA_VATEINVOICE', 'SA_SALESINVOICE', 'SA_SALESTRANSVIEW'],
                        _('Use only a synthetic posted invoice. Choose Review draft and compare the buyer, date, VAT and total with the test invoice. Stop if any value differs.')],
                ] : []),
            ]],
            'AP' => [_('Purchases'), _('Follow a supplier order from ordering to receipt and invoice.'), [
                ...($english ? [
                    [_('Suppliers'), 'purchasing/manage/suppliers.php', 'SA_SUPPLIER',
                        _('Look for the supplier first. For a new record, enter a unique short name and check the currency and payment terms before saving.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_purchase_requisitions']) ? [
                    [_('Purchase Requisition Inquiry'), 'purchasing/inquiry/purch_requisitions_view.php', 'SA_PURCHREQUISITION',
                        _('Check for an existing request first. Filter by Request Date and open the reference to check the lines and approval status.')],
                    [_('Purchase Requisition Entry'), 'purchasing/purch_requisition_entry.php?New=1', 'SA_PURCHREQUISITION',
                        _('Choose Create Purchase Requisition to save the header. Add each item with Add Line. Check the quantities and estimates before Submit for Approval.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_purchase_rfq']) ? [
                    [_('Purchase RFQ Inquiry'), 'purchasing/inquiry/purch_rfq_view.php', 'SA_PURCHRFQ',
                        _('Choose Open to check the vendors and record their replies. Choose Compare to review quoted quantities, prices and delivery times.')],
                    [_('Purchase RFQ Entry'), 'purchasing/purch_rfq_entry.php?New=1', 'SA_PURCHRFQ',
                        _('Check the reply deadline and delivery date before you choose Create RFQ. Add the items and vendors to the saved draft.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_purchase_agreements']) ? [
                    [_('Purchase Agreement Inquiry'), 'purchasing/inquiry/purch_agreements_view.php', 'SA_PURCHAGREEMENT',
                        _('Look for the supplier and start date. Open the reference to check how much of each item is still available to order.')],
                    [_('Purchase Agreement Entry'), 'purchasing/purch_agreement_entry.php?New=1', 'SA_PURCHAGREEMENT',
                        _('Save the supplier, dates and delivery location first. Add the items to the draft and check the quantities and prices before you confirm.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_vendor_evaluation']) ? [
                    [_('Vendor Evaluation Criteria'), 'purchasing/manage/vendor_evaluation_criteria.php', 'SA_VENDOREVALUATION',
                        _('Choose what to measure and how much each score counts. Check Usage before changing a criterion.')],
                    [_('Vendor Evaluations'), 'purchasing/manage/vendor_evaluation.php', 'SA_VENDOREVALUATION',
                        _('Check the supplier and review period. Save the scores and evidence, then reopen the draft before submitting it.')],
                    [_('Vendor Scorecard'), 'purchasing/inquiry/vendor_scorecard.php', 'SA_VENDOREVALUATION',
                        _('Choose a supplier to see approved scores over time. Look under Recent Evaluations on the entry screen for drafts.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_vendor_pricelists']) ? [
                    [_('Vendor Pricelists'), 'purchasing/manage/vendor_pricelists.php', 'SA_VENDORPRICELIST',
                        _('Check the currency and dates for the item. Open the supplier row to see prices for larger quantities.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_purchase_dashboard']) ? [
                    [_('Purchase Spend Analysis'), 'purchasing/inquiry/rep_purchase_spend.php', 'SA_PURCHREPORT',
                        _('Compare posted costs with a monthly budget. Review company invoice totals by supplier and item.')],
                    [_('Vendor Performance'), 'purchasing/inquiry/rep_vendor_performance.php', 'SA_PURCHREPORT',
                        _('Check receipt lead times and invoice spend. Choose an item to compare invoice prices across suppliers.')],
                    [_('Purchase Price Variance'), 'purchasing/inquiry/rep_purchase_variance.php', 'SA_PURCHREPORT',
                        _('Filter by invoice date. Compare the average invoice price with the current supplier price for each item.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_procurement_planning']) ? [
                    [_('Purchasing Reorder Rules'), 'purchasing/manage/reorder_rules.php', 'SA_REORDERRULES',
                        _('Find the item and warehouse. Choose Edit to check the preferred supplier and lead time.')],
                    [_('Reorder Status'), 'purchasing/inquiry/reorder_status.php', 'SA_REORDERRULES',
                        _('Choose a warehouse and refresh the list. Check stock and incoming orders even if the list is empty.')],
                    [_('Procurement Plan'), 'purchasing/procurement_plan.php', 'SA_PROCUREMENTPLAN',
                        _('Search for an existing plan before generating one. Check quantities, suppliers and approval status before creating orders.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_purchase_templates']) ? [
                    [_('Purchase Order Templates'), 'purchasing/manage/purch_templates.php', 'SA_PURCHTEMPLATE',
                        _('Open an existing template or save a new one before adding lines. Check quantities and current prices each time you start an order.')],
                ] : []),
                [_('Purchase Order Entry'), 'purchasing/po_entry_items.php?NewOrder=Yes', 'SA_PURCHASEORDER',
                    $english
                        ? _('Check Receive Into and the required date on each line. Choose Add Item, then Place Order. If you get a draft number, wait for approval before ordering again.')
                        : _('Select the supplier and receiving location, then enter and submit the order.')],
                ...($english ? [
                    [_('Purchase Orders Inquiry'), 'purchasing/inquiry/po_search_completed.php', 'SA_SUPPTRANSVIEW',
                        _('Enter part of the order reference in #. Select Also closed to include completed orders. Open the order number to check the lines.')],
                ] : []),
                [$english ? _('Outstanding Purchase Orders Maintenance') : _('Outstanding Purchase Orders'), 'purchasing/inquiry/po_search.php', ['SA_SUPPTRANSVIEW', 'SA_GRN'],
                    $english
                        ? _('Find the order and check the outstanding quantities. Choose Receive only for goods that have arrived.')
                        : _('Open the order and receive the quantities delivered by the supplier.')],
                ...($english ? [
                    [_('Direct GRN'), 'purchasing/po_entry_items.php?NewGRN=Yes', 'SA_GRN',
                        _('Use this for goods received without an order. Check the delivery date, site and quantities before Process GRN.')],
                    [_('Direct Supplier Invoice'), 'purchasing/po_entry_items.php?NewInvoice=Yes', 'SA_SUPPLIERINVOICE',
                        _('Check that the goods have no existing order or receipt. Review the invoice reference, due date and Payment before Process Invoice.')],
                ] : []),
                [_('Supplier Invoices'), 'purchasing/supplier_invoice.php?New=1', 'SA_SUPPLIERINVOICE',
                    $english
                        ? _('Match the delivery and order. Enter only the quantity on this invoice, then choose Add. Check Invoice Total before Enter Invoice. If approval is required, check the draft before trying again.')
                        : _('Match the supplier’s invoice to the receipt lines and review the totals before posting.')],
                ...($english ? [
                    [_('Supplier Credit Notes'), 'purchasing/supplier_credit.php?New=1', 'SA_SUPPLIERCREDIT',
                        _('Choose the supplier and check the invoiced items. Add only the quantity being returned. Check Source Invoices and Credit Note Total before Enter Credit Note.')],
                    [_('Payments to Suppliers'), 'purchasing/supplier_payment.php', 'SA_SUPPLIERPAYMNT',
                        _('Check the supplier, bank and Date Paid. Match the payment to the open invoices and check Amount of Payment before Enter Payment.')],
                    [_('Allocate Supplier Payments or Credit Notes'), 'purchasing/allocations/supplier_allocation_main.php', 'SA_SUPPLIERALLOC',
                        _('Find the existing payment or credit and choose Allocate. Check each invoice and the amount left before choosing Process.')],
                ] : []),
                ...($english && !empty($SysPrefs->prefs['use_3way_matching']) ? [
                    [_('Matching Exceptions'), 'purchasing/inquiry/matching_exceptions.php', 'SA_PURCHMATCHEXCEPTIONS',
                        _('Compare Expected with Actual. If you see Pending Core Approval, wait for the reviewer. If Action is empty without that message, ask your purchasing lead to check the exception.')],
                ] : []),
                [_('Supplier Transaction Inquiry'), 'purchasing/inquiry/supplier_inquiry.php', 'SA_SUPPTRANSVIEW',
                    $english
                        ? _('Choose a supplier and date range, then select Apply Filter. Check the supplier reference and open the invoice number to compare the bill with the delivery.')
                        : _('Review the posted supplier invoice, payments and outstanding balance.')],
            ]],
            'stock' => [_('Inventory'), _('Set up item records and track stock by location.'), [
                [_('Items'), 'inventory/manage/items.php', 'SA_ITEM',
                    _('Set the item code, name, category and unit of measure. Reload the open draft in the same sign-in session to resume General Settings. Use Insert New Item or Update Item to save.')],
                ...($english ? [
                    [_('Purchasing Pricing'), 'inventory/purchasing_data.php', 'SA_PURCHASEPRICING',
                        _('Select the item and supplier. Enter the price for one supplier unit and the number of stock units it contains. Check the quantity and unit price on a new purchase order.')],
                ] : []),
                ...(self::menuProfileShows('standard') ? [
                    [_('Inventory Location Transfers'), 'inventory/transfers.php?NewTransfer=1', 'SA_LOCATIONTRANSFER',
                        $english
                            ? _('Choose two different locations. Add each item, check the quantity and choose Process Transfer. If approval is pending, keep the draft number and wait before entering another transfer.')
                            : _('Choose the source and destination locations and enter the quantities to move.')],
                ] : []),
                ...($english ? [
                    [_('Inventory Locations'), 'inventory/manage/locations.php', 'SA_INVENTORYLOCATION',
                        _('Set up a stock location. For bin tracking, confirm the inbound and outbound steps with the warehouse lead before enabling warehouse management.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Warehouse Locations'), 'inventory/warehouse/locations.php', 'SA_WAREHOUSE_SETUP',
                        _('Choose the warehouse and open the parent location. Check the path before adding a bin. Confirm its code and Can Store setting before handing it over to the warehouse team.')],
                    [_('Warehouse Dashboard'), 'inventory/warehouse/dashboard.php', 'SA_WAREHOUSE_DASHBOARD',
                        _('Choose a warehouse and check Operations Pipeline. Use Drill Down on the Capacity Heatmap to compare On Hand, Reserved and Available. Check the operation number with the warehouse lead before starting work.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Storage Categories'), 'inventory/warehouse/storage_categories.php', 'SA_WAREHOUSE_STORAGE',
                        _('Record the agreed limits and mixing rules. Ask the item and bin owners to check their Storage Category. Before receiving goods, check each suggested bin. Putaway can suggest a different category.')],
                    [_('Routes & Rules'), 'inventory/warehouse/routes.php', 'SA_WAREHOUSE_ROUTES',
                        _('Choose a warehouse and direction, then use Test Resolution. Check the route number and steps with the warehouse lead. Install Template saves a new active route immediately.')],
                    [_('Putaway Rules'), 'inventory/warehouse/putaway_rules.php', 'SA_WAREHOUSE_PUTAWAY',
                        _('Use Test Putaway with the item, warehouse and quantity. Check the matched rule, bin and total assigned before giving the receiving team instructions. A preview does not move stock.')],
                    [_('Removal Strategies'), 'inventory/warehouse/removal_strategies.php', 'SA_WAREHOUSE_REMOVAL',
                        _('Use Test Removal to compare the requested quantity with the stock available to pick. Check the bins and any shortfall with the picker before moving goods.')],
                    [_('ABC Classification'), 'inventory/warehouse/abc_analysis.php', 'SA_ABC_ANALYSIS',
                        _('Choose Run Analysis to preview classes. A location limits the movements used for ranking. Apply to Items changes the shared item records. Agree on the scope with the warehouse lead before saving or planning a count.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Cycle Counts'), 'inventory/warehouse/cycle_counts.php', 'SA_WAREHOUSE_CYCLE_COUNT',
                        _('Open the count number to check the warehouse and bins. For a count in progress, choose Enter Counts and save each quantity you checked. Confirm every line before you submit it for review. Saving does not adjust stock.')],
                    [_('Receipt Operations'), 'inventory/warehouse/receipt_operations.php', 'SA_WAREHOUSE_OPERATIONS',
                        _('Choose Receipt, Quality Check or Putaway and select Search. Check the operation number and every quantity before you choose Complete. Use Done to find finished work.')],
                    [_('Dispatch Operations'), 'inventory/warehouse/dispatch_operations.php', 'SA_DISPATCH_OPERATIONS',
                        _('Match the operation number and DN to your delivery. Start the Pick, Pack or Ship task assigned to you. Complete records the full quantity on every line. Check Done before handing over to the next person.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Picking Waves'), 'inventory/warehouse/picking.php', 'SA_WAREHOUSE_PICKING',
                        _('Find your wave by warehouse and status. Open Pick List on the matching row to check bins and quantities. Stop if a delivery belongs elsewhere or any count is short. Complete records the planned quantities.')],
                    [_('Packing Station'), 'inventory/warehouse/packing.php', 'SA_WAREHOUSE_PACKING',
                        _('Match the completed pick to the goods. Open the package code and check each quantity before sealing. Stop if a line is short or the package is empty. Give the verified code to the shipping team.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Shipping Management'), 'inventory/warehouse/shipping.php', 'SA_WAREHOUSE_SHIPPING',
                        _('Choose Shipping for sealed packages. Check the shipment number, warehouse and package codes before handover. For a Ship task on a delivery note, use Dispatch Operations.')],
                    [_('Mobile Scanner'), 'inventory/mobile/index.php', 'SA_OPEN',
                        _('Choose the tile for your warehouse task. Use Scanner home to return to the list. If a tile is missing, ask the warehouse lead to check your access.')],
                    [_('Mobile Receive'), 'inventory/mobile/scan_receive.php', 'SA_WAREHOUSE_OPERATIONS',
                        _('Check the warehouse, item and quantity. If Next: Bin stalls or you are unsure a scan worked, stop. Ask the warehouse lead to compare Receipt Operations with the bin balance before anyone scans again.')],
                    [_('Mobile Ship'), 'inventory/mobile/scan_ship.php', 'SA_DISPATCH_OPERATIONS',
                        _('Check the delivery note and Ship task in Dispatch Operations before scanning. A serial scan can mark the unit delivered while the task stays open. If you already scanned it, hold the goods and ask the dispatcher to check the serial history.')],
                    [_('Mobile Transfer'), 'inventory/mobile/scan_transfer.php', 'SA_LOCATIONTRANSFER',
                        _('Use Transfer only for bins in the same warehouse. Check the item, quantity and both bin labels. If the screen stalls, stop and ask the warehouse lead to check both balances before you try again.')],
                    [_('Serial Lookup'), 'inventory/mobile/serial_lookup.php', 'SA_SERIALINQUIRY',
                        _('Scan a serial to check its status, item and bin. If the screen shows a different item or the search stalls, use Serial Inquiry to check the full number and movement history before moving the unit.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Quality Parameters'), 'inventory/manage/quality_parameters.php', 'SA_QC_PARAMETERS',
                        _('Agree on the check with the inspector. Set the item, limits and unit, then check Scope in the saved row. Ask the inspector to confirm the check appears under Enter Readings before using it.')],
                    [_('Quality Inspections'), 'inventory/quality_inspection.php', 'SA_QC_INSPECTIONS',
                        _('Find the receipt and save every required reading. A partial result can leave rejected units available. Do not use a new inspection to release a held lot. A one-unit pass can release the whole lot. Ask the warehouse lead to check the receipt and bin.')],
                    [_('Recall Campaigns'), 'inventory/manage/recall_campaigns.php', 'SA_RECALL',
                        _('Check the affected item and scope before you choose Execute. Open the reference to check each match. Ask Sales to verify deliveries and Warehouse to confirm holds. Marking a row as notified does not send a message.')],
                    [_('Warranty Claims'), 'inventory/manage/warranty_claims.php', 'SA_WARRANTY',
                        _('Match the serial and customer to the delivery. Check cover and recalls before starting work. Open the claim reference to record parts and status. If the unit is on hold, stop and ask the recall lead before changing its status.')],
                    [_('Customer Equipment'), 'inventory/inquiry/customer_equipment.php', 'SA_CUSTOMER_EQUIPMENT',
                        _('Choose the customer and match the serial number to the delivery. Check Warranty End and Recent Warranty Claims before reporting a fault. The cards cover the whole customer even when you filter the list.')],
                    [_('Warranty Provision'), 'inventory/inquiry/warranty_provision_inquiry.php', 'SA_WARRANTY_PROVISION',
                        _('Filter the Provision Log and open the transaction to check the delivery. The balance and item summary use different filters. If a closed claim still has a provision, ask Finance to reconcile it.')],
                    [_('Provision Settings'), 'inventory/manage/warranty_provision_settings.php', 'SA_TRACKINGSETTINGS',
                        _('Confirm the liability account, expense account and rate with Finance. Save and reopen the settings. Check a warranted delivery and its journal in a test company before enabling automatic provisioning in your company.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Barcode Labels'), 'inventory/manage/barcode_labels.php', 'SA_BARCODELABELS',
                        _('Use Barcode Type for the preview and Barcode Format for the labels. Check the item or tracking number on one sample with the warehouse lead before printing a full set.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Regulatory Compliance'), 'inventory/manage/regulatory_compliance.php', 'SA_REGULATORY',
                        _('Confirm the framework with your compliance lead. Save the company settings, then use Regulatory Profiles to assign an item or category. Check the scope and status in the list before the team records events.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Tracking Settings'), 'inventory/manage/tracking_settings.php', 'SA_TRACKINGSETTINGS',
                        _('Reopen the settings to check the previews. Automatic receiving can repeat a serial for several units. If it fails, check the receipt and stock before retrying. Verify the earliest expiry with the warehouse lead even when Enforce FEFO is selected.')],
                    [_('Batch / Lot Numbers'), 'inventory/manage/stock_batches.php', 'SA_BATCHNUMBER',
                        _('Search by item and batch number first. Use the receipt to record incoming stock. Cancel edits to received or produced batches. Even a change to Notes can remove the receipt or work order link. Ask the inventory lead to check the original document.')],
                    [_('Expiry Dashboard'), 'inventory/inquiry/expiry_dashboard.php', 'SA_BATCHINQUIRY',
                        _('Check the expiry date and open the batch number to see stock by location. Ask the inventory lead to review all items before using Auto-Expire Past Batches. The item filter does not limit this action.')],
                    [_('Batch Inquiry'), 'inventory/inquiry/batch_inquiry.php', 'SA_BATCHINQUIRY',
                        _('Find the batch and match the item and expiry date. Compare Stock by Location with Movement History before asking the storekeeper to check a difference.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Batch Lifecycle'), 'inventory/inquiry/batch_lifecycle.php', 'SA_TRACEABILITY',
                        _('Check the item and Net Qty. A transfer adds one outbound and one inbound movement. Compare both locations and the transfer number before reporting missing stock.')],
                    [_('Serial Lifecycle'), 'inventory/inquiry/serial_lifecycle.php', 'SA_TRACEABILITY',
                        _('Find the full serial and match the item. Compare the timeline with the original receipt, transfer or delivery. If a document is missing, ask the team that recorded it to check the number and date.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Serial Numbers'), 'inventory/manage/serial_numbers.php', 'SA_SERIALNUMBER',
                        _('Search by item and serial before adding a record. Adding a number does not receive stock. If a unit already has a bin, receipt or delivery, cancel the edit and ask the inventory lead for help. Even a change to Notes can remove those links.')],
                    [_('Serial Inquiry'), 'inventory/inquiry/serial_inquiry.php', 'SA_SERIALINQUIRY',
                        _('Enter the complete serial in Search Serial and choose Find. Match both the item and the number. Check Movement History for the source document before asking the warehouse lead to resolve a difference.')],
                    [_('Mobile Putaway'), 'inventory/mobile/bin_putaway.php', 'SA_WAREHOUSE_OPERATIONS',
                        _('Check the warehouse, item and destination bin with the receiving team. If you have a putaway operation number, check Receipt Operations before confirming anything on the scanner. Avoid recording the same goods twice.')],
                    [_('Mobile Pick List'), 'inventory/mobile/pick_list.php', 'SA_WAREHOUSE_PICKING',
                        _('Choose the warehouse and select Load Pending Picks. If your pick is missing or confirmation fails, stop and check the operation number and bin count with the warehouse lead.')],
                    [_('Material Requests'), 'inventory/warehouse/material_requests.php', 'SA_MATERIALREQUEST',
                        _('Choose Transfer for stock from another warehouse or Purchase for goods from a supplier. If Purchasing needs a requisition, give them the number in the first # column while the request is still a draft. Otherwise, submit the request for review.')],
                    [_('Transfer Orders'), 'inventory/warehouse/transfer_orders.php', 'SA_TRANSFERORDERS',
                        _('Create the order, add the items and submit it for review. After approval, the sender ships the items. The receiver records each delivery against the same order.')],
                ] : []),
                [_('Inventory Item Status'), 'inventory/inquiry/stock_status.php', 'SA_ITEMSSTATVIEW',
                    _('Review the item’s stock and commitments by location.')],
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Landed Cost'), 'inventory/landed_cost.php', ['SA_STANDARDCOST', 'SA_SUPPTRANSVIEW'],
                        _('Match the supplier invoice for freight, duty or insurance to the goods receipt. Preview the allocation and check the total value change with Finance before posting. Record each cost journal number.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Cross-Dock / Drop-Ship'), 'inventory/warehouse/crossdock_dropship.php', 'SA_CROSSDOCK_DROPSHIP',
                        _('Match the item and warehouse in Cross-Dock Candidates. Qty Outstanding is the quantity still to send. For direct delivery, ask Purchasing to check for an existing order. Never use the sales order number as the SO Line ID.')],
                    [_('Replenishment Engine'), 'inventory/warehouse/replenishment.php', 'SA_WAREHOUSE_REPLENISHMENT',
                        _('Choose a warehouse and select Evaluate Rules. Compare Suggested Qty with incoming stock and existing material requests. Execute can create a draft. Running Execute All Auto afterwards can duplicate it. Check Material Requests before you run either action.')],
                    [_('Consignment & VMI'), 'inventory/warehouse/consignment.php', 'SA_CONSIGNMENT',
                        _('Check Stock Overview before receiving supplier-owned goods. Consume only the units your company takes over. This creates a supplier invoice. Do not use Generate Invoice for the same units. Ask Finance to check Supplier Inquiry.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Scrap Entry'), 'inventory/warehouse/scrap.php', 'SA_WAREHOUSE_SCRAP',
                        _('Count the damaged stock and check the warehouse. Create the entry once. Look for the posted quantity in Scrap History. If it is missing, ask the reviewer to check Pending Approvals in the Approval Dashboard before you try again.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Return Orders'), 'inventory/warehouse/returns.php', 'SA_WAREHOUSE_RETURNS',
                        _('Find the existing return. Check the warehouse and quantities. Receive adds the goods to stock at once. Tell Finance before anyone credits the same goods. Create Credit Note on the RMA would add them again.')],
                ] : []),
            ]],
            'manuf' => [_('Manufacturing'), _('Define what an item needs and plan when to make it.'), [
                [_('Bills Of Material'), 'manufacturing/manage/bom_edit.php', 'SA_BOM',
                    _('Record the components and quantities needed to make one finished item.')],
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Production Routings'), 'manufacturing/manage/production_routing.php', 'SA_BOM',
                        _('Select the manufactured item and save its operations in order. Check setup minutes per lot and run minutes per unit before planning capacity.')],
                ] : []),
                ...(self::menuProfileShows('standard') ? [
                    [_('Material Requirements Plan'), 'manufacturing/inquiry/material_plan.php', 'SA_WORKORDERANALYTIC',
                        _('Review material shortages and work centre loads for the planning horizon.')],
                ] : []),
                [_('Work Order Entry'), 'manufacturing/work_order_entry.php', 'SA_WORKORDERENTRY',
                    _('Create an order for the finished item, planned quantity and due date.')],
                ...($english ? [
                    [_('Outstanding Work Orders'), 'manufacturing/search_work_orders.php?outstanding_only=1', 'SA_MANUFTRANSVIEW',
                        _('Find the open order by reference. Check its release status and remaining quantity before recording work.')],
                    [_('Work Order Inquiry'), 'manufacturing/search_work_orders.php', 'SA_MANUFTRANSVIEW',
                        _('Clear Only Open to include closed orders. Open the order number to check materials, production and additional costs.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Costed Bill Of Material Inquiry'), 'manufacturing/inquiry/bom_cost_inquiry.php', 'SA_WORKORDERCOST',
                        _('Check the component cost of one finished item. Review extra materials and labour separately on the work order.')],
                ] : []),
            ]],
            'assets' => [_('Fixed Assets'), _('Register assets and track their movement and depreciation.'), [
                [_('Fixed Assets'), 'inventory/manage/items.php?FixedAsset=1', 'SA_ASSET',
                    _('Set up the asset record and assign its asset category and depreciation settings.')],
                [_('Fixed Assets Inquiry'), 'fixed_assets/inquiry/stock_inquiry.php', 'SA_ASSETSANALYTIC',
                    _('Review the asset’s location, value and depreciation.')],
                [_('Process Depreciation'), 'fixed_assets/process_depreciation.php', 'SA_DEPRECIATION',
                    _('Review the depreciation period and asset selection before posting.')],
                ...($english ? [
                    [_('Fixed Assets Classes'), 'fixed_assets/fixed_asset_classes.php', 'SA_ASSETCLASS',
                        _('Review the class code and basic depreciation rate with Finance before assigning a class to an asset.')],
                    [_('Fixed Assets Categories'), 'inventory/manage/item_categories.php?FixedAsset=1', 'SA_ASSETCATEGORY',
                        _('Check the default accounts for the category with Finance before registering an asset.')],
                    [_('Fixed Assets Movements'), 'inventory/inquiry/stock_movements.php?FixedAsset=1', 'SA_ASSETSTRANSVIEW',
                        _('Select the asset and date range. Check the receipt and both locations involved in a transfer.')],
                    [_('Fixed Assets Disposal'), 'inventory/adjustments.php?NewAdjustment=1&FixedAsset=1', 'SA_ASSETDISPOSAL',
                        _('Confirm the asset code and location against the approved disposal. For a sale, use Fixed Assets Sale.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Asset Responsibility'), 'fixed_assets/asset_responsibility.php', 'SA_DEPRECIATION',
                        _('Preview the effective date and tracking values before recording responsibility. Check the asset history before processing depreciation.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Fixed Assets Locations'), 'inventory/manage/locations.php?FixedAsset=1', 'SA_INVENTORYLOCATION',
                        _('Check the Fixed Assets Locations heading. Record where assets are kept. Use Fixed Assets Location Transfers to move a registered asset.')],
                    [_('Fixed Assets Location Transfers'), 'inventory/transfers.php?NewTransfer=1&FixedAsset=1', 'SA_ASSETTRANSFER',
                        _('Use this form for a registered asset. To move stock items, open Inventory Location Transfers in Inventory.')],
                ] : []),
                ...($english ? [
                    [_('Fixed Assets Purchase'), 'purchasing/po_entry_items.php?NewInvoice=Yes&FixedAsset=1', 'SA_SUPPLIERINVOICE',
                        _('Check that the heading says Fixed Asset Purchase Invoice Entry. Confirm the asset, supplier and invoice with the asset owner.')],
                    [_('Fixed Assets Sale'), 'sales/sales_order_entry.php?NewInvoice=0&FixedAsset=1', 'SA_SALESINVOICE',
                        _('Check that the heading says Fixed Assets Sale. Confirm the asset and agreed price with the asset owner before invoicing.')],
                ] : []),
            ]],
            'GL' => [_('General Ledger'), _('Record accounting entries and reconcile them to the ledger.'), [
                [_('Journal Entry'), 'gl/gl_journal.php?NewJournal=Yes', 'SA_JOURNALENTRY',
                    _('Enter the account, date and amount for each line and check that debits equal credits.')],
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Cost Allocation Journal'), 'gl/gl_allocation.php', 'SA_JOURNALENTRY',
                        _('Find the posted cost and choose the target tracking values. Preview the split and check the journal and run status before trying again.')],
                    [_('Cost Allocation Drivers'), 'gl/gl_allocation_driver.php', 'SA_JOURNALENTRY',
                        _('Select an approved version and preview the shares. Proposing or reviewing measured units also requires Tracking entry access and a separate reviewer.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Budget Entry'), 'gl/gl_budget.php', 'SA_BUDGETENTRY',
                        _('Choose the year, account and tracking values, then select Get. Check every month before saving the live budget.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Budget Baselines and Revisions'), 'gl/gl_budget_version.php', 'SA_BUDGETENTRY',
                        _('Compare the proposed amounts with the earlier version. A different user must decide the proposal. Check which comparison is active before reading a report.')],
                    [_('Commitments, Reservations and Forecast'), 'gl/gl_commitment_forecast.php', 'SA_BUDGETENTRY',
                        _('Enter the account, tracking values and dates, then choose Show. Check free funds separately from the forecast for the fiscal year.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Cash Flow Statement and Forecast'), 'gl/inquiry/cash_flow.php', 'SA_GLREP',
                        _('Choose the statement dates and forecast weeks, then select Show cash flow. Check closing cash for the period separately from the projection starting today.')],
                ] : []),
                [_('GL Inquiry'), 'gl/inquiry/gl_account_inquiry.php', 'SA_GLTRANSVIEW',
                    _('Filter by account and period and open the originating transaction from the results.')],
                ...($english ? [
                    [_('Tax Inquiry'), 'gl/inquiry/tax_inquiry.php', 'SA_TAXREP',
                        _('Set both dates and choose Show. Read tax in Amount and the underlying amounts in Outputs/Inputs.')],
                    [_('General Ledger Reports'), 'reporting/reports_main.php?Class=6', 'SA_GLREP',
                        _('Choose a report and check the dates. If Tax Report is available, set Summary Only to No to see individual references.')],
                    [_('Profit and Loss Drilldown'), 'gl/inquiry/profit_loss.php', 'SA_GLANALYTIC',
                        _('Choose the period and comparison, then select Show. Open a group name and follow an account to its ledger lines.')],
                    [_('Balance Sheet Drilldown'), 'gl/inquiry/balance_sheet.php', 'SA_GLANALYTIC',
                        _('Set As at and choose Show. Open a group and select an account to check its opening balance and movements.')],
                ] : []),
                [_('Bank Account Inquiry'), 'gl/inquiry/bank_inquiry.php', 'SA_BANKTRANSVIEW',
                    _('Compare bank movements and balances with the bank statement.')],
                // Month-end close in the order Finance works through it; each step keeps its page's own access area.
                ...($english ? [
                    [_('Reconcile Bank Account'), 'gl/bank_account_reconcile.php', 'SA_RECONCILE',
                        _('Enter the statement date and leave the field, then type the ending balance. Each tick is saved at once. Difference must be 0.00. Reconcile All also ticks uncleared items.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Revenue / Cost Accruals'), 'gl/accruals.php', 'SA_ACCRUALS',
                        _('Choose Show GL Rows first. Process Accruals posts every period at once, so each period date needs an open fiscal year.')],
                    [_('Revaluation of Currency Accounts'), 'gl/manage/revaluate_currencies.php', 'SA_EXCHANGERATE',
                        _('Check the month-end rate in Exchange Rates first. Edit the row if one already exists for that date.')],
                ] : []),
                ...($english ? [
                    [_('Trial Balance'), 'gl/inquiry/gl_trial_balance.php', 'SA_GLANALYTIC',
                        _('Enter the first and last day of the month and select Show. Both totals must agree before you close.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Closing GL Transactions'), 'gl/manage/close_period.php', 'SA_GLCLOSE',
                        _('Close only after the review is approved. Entries up to the date can no longer be added, edited or voided, and bank items still unticked can no longer be reconciled.')],
                ] : []),
                ...(self::menuProfileShows('standard') ? [
                    [_('Group Trial Balance'), 'gl/inquiry/group_trial_balance.php', 'SA_GL_CONSOLIDATION',
                        $english
                            ? _('Collect one export per company for the same currency and period. If Export this company is missing, ask an authorized colleague for the file. Build Trial Balance and check Adjusted Closing before downloading.')
                            : _('Export a trial balance from each company for the same period. Upload the company files and any reviewed intercompany eliminations, then check the adjusted balances before downloading the group worksheet.')],
                ] : []),
            ]],
            'system' => [_('Setup'), _('Configure the company and give staff the access they need for their work.'), [
                ...($english ? [
                    [_('All Settings'), 'admin/settings_overview.php', 'SA_OPEN',
                        _('Find the application and choose a link under Settings. Menu group tells you where to find it next time. If the list is empty, ask your administrator to check your access.')],
                ] : []),
                [_('Company Setup'), 'admin/company_preferences.php', 'SA_SETUPCOMPANY',
                    _('Review company details and module preferences before configuring individual users.')],
                [_('Access Setup'), 'admin/security_roles.php', 'SA_SECROLES',
                    _('Grant the access areas a role needs and enable their sections.')],
                [_('User Accounts Setup'), 'admin/users.php', 'SA_USERS',
                    _('Assign each user the appropriate role for the company.')],
                ...($english ? [
                    [_('Change password'), 'admin/change_current_user_password.php', 'SA_CHGPASSWD',
                        _('Check User login before changing your own password. Use the links below the form for recovery tasks. You can open them without changing your password.')],
                    [_('Manage recovery codes'), 'admin/account_recovery_materials.php', 'SA_CHGPASSWD',
                        _('If the page asks for Software Upgrade, stop and ask your administrator about availability. Rotating codes replaces the whole set. Revoking them leaves you without codes.')],
                    [_('Break-glass security recovery'), 'admin/break_glass_security_recovery.php', 'SA_CHGPASSWD',
                        _('For a designated local account only. If the page says recovery is inactive, contact your security team. This does not add permissions.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Federated Identity Links'), 'admin/federation_first_link.php', 'SA_USERS',
                        _('Verify the request and the intended local user independently. Never match by name or email alone. After linking, ask the user to start Federated login again.')],
                    [_('Authenticated Sessions'), 'admin/user_sessions.php', 'SA_USERS',
                        _('Check the user, UTC times and current session before you act. Revoke ends one session. Revoke user sessions affects every active sign-in for that user, including your own if you select yourself. Check Status afterwards.')],
                ] : []),
                ...(self::menuProfileShows('standard') ? [
                    [_('Approval Dashboard'), 'admin/approval_dashboard.php', 'SA_APPROVALDASHBOARD',
                        $english
                            ? _('Choose View before deciding. Ask the submitter for missing lines or amounts. If you lose your place, reload the same tab to recover the saved comments. Follow your own requests under My Submissions. If Approve does nothing, check whether you submitted the request yourself.')
                            : _('Open a pending decision to enter comments. Reload the same browser tab to recover the saved comments, then confirm the decision when you are ready.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Approval Inquiry'), 'admin/approval_inquiry.php', 'SA_APPROVALINQUIRY',
                        _('Search by reference, status or dates to see who decided and the Posted # of the final document. The Results line may not update after you filter. Count the rows instead.')],
                    [_('Approval Rules'), 'admin/approval_rules.php', 'SA_APPROVALRULES',
                        _('Choose one workflow per transaction type, then add a level for each reviewing role. Test with fictional amounts below and above each threshold before staff submit real work.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Approval Delegations'), 'admin/approval_delegations.php', 'SA_APPROVALRULES',
                        _('Record cover for an absent reviewer and clear To Date for an open-ended period. Check that the request reaches the stand-in before relying on it.')],
                    [_('Escalation Processing'), 'admin/approval_cron.php', 'SA_APPROVALRULES',
                        _('Move overdue requests to the next level and send queued emails. Reload the page after each button to see the results.')],
                ] : []),
            ]],
            'store' => [_('App Store'), _('Review available packages and manage packages already installed in the ERP.'), [
                [_('Browse Packages'), 'admin/notrinos_store.php', 'SA_CREATEMODULES',
                    _('Review the package description and system requirements before installing it.')],
                ...(self::menuProfileShows('standard') ? [
                    [_('Local Extensions'), 'admin/inst_module.php?legacy=manage', 'SA_CREATEMODULES',
                        _('Review installed extensions and manage them for the intended company.')],
                ] : []),
                ...($english && self::menuProfileShows('standard') ? [
                    [_('Local Themes'), 'admin/inst_theme.php?legacy=manage', 'SA_CREATEMODULES',
                        _('Check which optional themes are present. Use Browse Packages to look for a new theme.')],
                    [_('Local Charts of Accounts'), 'admin/inst_chart.php?legacy=manage', 'SA_CREATEMODULES',
                        _('Check the chart package name and encoding. To work with individual ledger accounts, open General Ledger instead.')],
                ] : []),
                ...($english && self::menuProfileShows('advanced') ? [
                    [_('Manual Languages'), 'admin/inst_lang.php?legacy=manage', 'SA_CREATELANGUAGE',
                        _('Check the current language and the default. Use Add new language manually only when you have the matching translation files.')],
                ] : []),
                ...(self::menuProfileShows('standard') ? [
                    [_('Manage Languages'), 'admin/notrinos_store.php?type=language', 'SA_CREATELANGUAGE',
                        _('Install a language before users select it in Display Preferences.')],
                ] : []),
                ...($english && $showPayrollPro ? [
                    [_('Manage Payroll-Pro'), 'admin/payroll_pro.php', 'SA_CREATEMODULES',
                        _('Check the company and read the status above the button. The button changes that status.')],
                ] : []),
                ...($english && $showCountryPacks ? [
                    [_('Signed Country Packs'), 'admin/pay_ctry_packs.php', 'SA_PAY_CTRY_INSTALL',
                        _('Check whether you need to verify a new archive or reverify stored bytes. Site registration does not activate payroll.')],
                    [_('Publisher Trust'), 'admin/pay_ctry_trust.php', 'SA_PAY_CTRY_TRUST',
                        _('Use the form for the approved publisher, signer or public key task. Never enter a private signing key.')],
                ] : []),
            ]],
        ];
    }
}
