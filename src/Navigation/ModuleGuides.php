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

    /** Return the Help target for the requested script, using the tab for shared screens. */
    public static function target(string $script, string $application, bool $fixedAsset): string
    {
        $index = 'admin/user_guide.php';
        if ($script === $index) {
            return $index;
        }

        $folder = explode('/', $script, 2)[0];
        $application = match (true) {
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

        $app = $_SESSION['App']->applications[$application] ?? null;
        $guide = $app ? (self::registeredGuide($app) ?? self::catalog()[$application] ?? null) : null;
        if (is_string($guide)) {
            return $script === $guide ? $index : $guide;
        }
        return $index.($guide ? '?guide='.rawurlencode($application) : '');
    }

    /** Read an optional application-owned guide, including applications registered by extensions. */
    public static function registeredGuide(object $application): array|string|null
    {
        return is_callable([$application, 'module_user_guide']) ? $application->module_user_guide() : null;
    }

    /** Return guides keyed by application ID. Each step has a label, relative URL, required areas and instruction. */
    public static function catalog(): array
    {
        return [
            'orders' => [_('Sales'), _('Follow a customer order through delivery, invoicing and payment.'), [
                [_('Sales Order Entry'), 'sales/sales_order_entry.php?NewOrder=Yes', 'SA_SALESORDER',
                    _('Select a customer and branch. Press Enter in a quantity, price or discount field to add the line or confirm an edit. The order draft stays available in the current sign-in session. Use Place Order when it is ready to submit.')],
                [_('Delivery Against Sales Orders'), 'sales/inquiry/sales_orders_view.php?OutstandingOnly=1', 'SA_SALESDELIVERY',
                    _('Open an outstanding order and record the quantities actually shipped.')],
                [_('Invoice Against Sales Delivery'), 'sales/inquiry/sales_deliveries_view.php?OutstandingOnly=1', 'SA_SALESINVOICE',
                    _('Open an outstanding delivery and invoice the delivered quantities.')],
                [_('Customer Payments'), 'sales/customer_payments.php', 'SA_SALESPAYMNT',
                    _('Enter the receipt and allocate it to the customer’s open invoices. Reload the open draft in the same sign-in session to resume. Use Add Payment to post the receipt.')],
                [_('Customer Transaction Inquiry'), 'sales/inquiry/customer_inquiry.php', 'SA_SALESTRANSVIEW',
                    _('Find a saved transaction and follow its document links.')],
            ]],
            'AP' => [_('Purchases'), _('Follow a supplier order from ordering to receipt and invoice.'), [
                [_('Purchase Order Entry'), 'purchasing/po_entry_items.php?NewOrder=Yes', 'SA_PURCHASEORDER',
                    _('Select the supplier and receiving location, then enter and submit the order.')],
                [_('Outstanding Purchase Orders'), 'purchasing/inquiry/po_search.php', ['SA_SUPPTRANSVIEW', 'SA_GRN'],
                    _('Open the order and receive the quantities delivered by the supplier.')],
                [_('Supplier Invoices'), 'purchasing/supplier_invoice.php?New=1', 'SA_SUPPLIERINVOICE',
                    _('Match the supplier’s invoice to the receipt lines and review the totals before posting.')],
                [_('Supplier Transaction Inquiry'), 'purchasing/inquiry/supplier_inquiry.php', 'SA_SUPPTRANSVIEW',
                    _('Review the posted supplier invoice, payments and outstanding balance.')],
            ]],
            'stock' => [_('Inventory'), _('Set up item records and track stock by location.'), [
                [_('Items'), 'inventory/manage/items.php', 'SA_ITEM',
                    _('Set the item code, name, category and unit of measure. Reload the open draft in the same sign-in session to resume General Settings. Use Insert New Item or Update Item to save.')],
                [_('Inventory Location Transfers'), 'inventory/transfers.php?NewTransfer=1', 'SA_LOCATIONTRANSFER',
                    _('Choose the source and destination locations and enter the quantities to move.')],
                [_('Inventory Item Status'), 'inventory/inquiry/stock_status.php', 'SA_ITEMSSTATVIEW',
                    _('Review the item’s stock and commitments by location.')],
            ]],
            'manuf' => [_('Manufacturing'), _('Define what an item needs and plan when to make it.'), [
                [_('Bills Of Material'), 'manufacturing/manage/bom_edit.php', 'SA_BOM',
                    _('Record the components and quantities needed to make one finished item.')],
                [_('Material Requirements Plan'), 'manufacturing/inquiry/material_plan.php', 'SA_WORKORDERANALYTIC',
                    _('Review material shortages and work centre loads for the planning horizon.')],
                [_('Work Order Entry'), 'manufacturing/work_order_entry.php', 'SA_WORKORDERENTRY',
                    _('Create an order for the finished item, planned quantity and due date.')],
            ]],
            'assets' => [_('Fixed Assets'), _('Register assets and track their movement and depreciation.'), [
                [_('Fixed Assets'), 'inventory/manage/items.php?FixedAsset=1', 'SA_ASSET',
                    _('Set up the asset record and assign its asset category and depreciation settings.')],
                [_('Fixed Assets Inquiry'), 'fixed_assets/inquiry/stock_inquiry.php', 'SA_ASSETSANALYTIC',
                    _('Review the asset’s location, value and depreciation.')],
                [_('Process Depreciation'), 'fixed_assets/process_depreciation.php', 'SA_DEPRECIATION',
                    _('Review the depreciation period and asset selection before posting.')],
            ]],
            'GL' => [_('General Ledger'), _('Record accounting entries and reconcile them to the ledger.'), [
                [_('Journal Entry'), 'gl/gl_journal.php?NewJournal=Yes', 'SA_JOURNALENTRY',
                    _('Enter the account, date and amount for each line and check that debits equal credits.')],
                [_('GL Inquiry'), 'gl/inquiry/gl_account_inquiry.php', 'SA_GLTRANSVIEW',
                    _('Filter by account and period and open the originating transaction from the results.')],
                [_('Bank Account Inquiry'), 'gl/inquiry/bank_inquiry.php', 'SA_BANKTRANSVIEW',
                    _('Compare bank movements and balances with the bank statement.')],
                [_('Group Trial Balance'), 'gl/inquiry/group_trial_balance.php', 'SA_GL_CONSOLIDATION',
                    _('Export a trial balance from each company for the same period. Upload the company files and any reviewed intercompany eliminations, then check the adjusted balances before downloading the group worksheet.')],
            ]],
            'system' => [_('Setup'), _('Configure the company and give staff the access they need for their work.'), [
                [_('Company Setup'), 'admin/company_preferences.php', 'SA_SETUPCOMPANY',
                    _('Review company details and module preferences before configuring individual users.')],
                [_('Access Setup'), 'admin/security_roles.php', 'SA_SECROLES',
                    _('Grant the access areas a role needs and enable their sections.')],
                [_('User Accounts Setup'), 'admin/users.php', 'SA_USERS',
                    _('Assign each user the appropriate role for the company.')],
                [_('Approval Dashboard'), 'admin/approval_dashboard.php', 'SA_APPROVALDASHBOARD',
                    _('Open a pending decision to enter comments. Reload the same browser tab to recover the saved comments, then confirm the decision when you are ready.')],
            ]],
            'store' => [_('App Store'), _('Review available packages and manage packages already installed in the ERP.'), [
                [_('Browse Packages'), 'admin/notrinos_store.php', 'SA_CREATEMODULES',
                    _('Review the package description and system requirements before installing it.')],
                [_('Local Extensions'), 'admin/inst_module.php?legacy=manage', 'SA_CREATEMODULES',
                    _('Review installed extensions and manage them for the intended company.')],
                [_('Manage Languages'), 'admin/notrinos_store.php?type=language', 'SA_CREATELANGUAGE',
                    _('Install a language before users select it in Display Preferences.')],
            ]],
        ];
    }
}
