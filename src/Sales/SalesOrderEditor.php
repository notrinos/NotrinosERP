<?php

namespace Notrinos\Sales;

/** Request boundary for the progressive Sales Order Entry controls. */
final class SalesOrderEditor
{
    private const DRAFT_FIELDS = [
        'ref' => 'reference',
        'Comments' => 'Comments',
        'cust_ref' => 'cust_ref',
        'deliver_to' => 'deliver_to',
        'delivery_address' => 'delivery_address',
        'phone' => 'phone',
    ];

    /** Whether the current session contains a Sales order open on this page. */
    public static function active(): bool
    {
        return processing_active() && ($_SESSION['Items']->trans_type ?? null) == ST_SALESORDER
            && empty($_SESSION['Items']->point_of_sale) && empty($_SESSION['Items']->fixed_asset);
    }

    /**
     * Admit one enhanced request against the current cart and discard unrelated form actions.
     * The native page remains responsible for all line validation and document submission.
     */
    public static function prepareRequest(): void
    {
        $action = $_SERVER['HTTP_X_SALES_ORDER_EDITOR'] ?? null;
        if ($action === null) {
            return;
        }
        if ($_SERVER['REQUEST_METHOD'] !== 'POST' || ($_SERVER['HTTP_HX_REQUEST'] ?? '') !== 'true'
            || array_diff(array_keys($_GET), ['sel_app'])) {
            self::stop(400);
        }
        if (!csrf_token_is_valid() || page_security_request_is_refused('SA_SALESORDER')) {
            self::stop(403);
        }
        if (!self::active() || ($_POST['cart_id'] ?? null) !== (string) $_SESSION['Items']->cart_id
            || ($_SERVER['HTTP_X_SALES_ORDER_REVISION'] ?? '') !== (string) self::revision()) {
            self::stop(409);
        }
        if (!preg_match('/^(?:AddItem|UpdateItem|CancelItemChanges|SaveDraft|(?:Edit|Delete)(?:0|[1-9][0-9]{0,8}))$/D', $action)) {
            self::stop(400);
        }

        $order = $_SESSION['Items'];
        if (preg_match('/^(?:Edit|Delete)([0-9]+)$/D', $action, $matches) && !isset($order->line_items[(int) $matches[1]])) {
            self::stop(409);
        }
        if ($action === 'UpdateItem' && (!is_string($_POST['LineNo'] ?? null)
            || !preg_match('/^(?:0|[1-9][0-9]{0,8})$/D', $_POST['LineNo'])
            || !isset($order->line_items[(int) $_POST['LineNo']]))) {
            self::stop(409);
        }

        $fields = [
            'cart_id', '_token', '_modified', '_focus', 'customer_id', 'branch_id', 'sales_type', 'salesman_code',
            'payment', 'OrderDate', 'delivery_date', 'Location', 'ship_via', 'freight_cost', 'prep_amount', 'agreement_id',
            'dimension_id', 'dimension2_id', '_classification_unassigned_1', '_classification_unassigned_2',
            'stock_id', 'stock_id_text', 'qty', 'price', 'Disc', 'LineNo', 'item_description', 'line_dimension_id',
            'line_dimension2_id', '_line_classification_unassigned_1', '_line_classification_unassigned_2',
        ];
        $fields = array_merge($fields, array_keys(self::DRAFT_FIELDS));
        $_POST = array_intersect_key($_POST, array_fill_keys($fields, true));
        foreach ($_POST as $value) {
            if (!is_string($value) || strlen($value) > 20000) {
                self::stop(400);
            }
        }
        if (($_POST['customer_id'] ?? '') !== (string) $order->customer_id
            || ($_POST['branch_id'] ?? '') !== (string) $order->Branch
            || ($_POST['sales_type'] ?? '') !== (string) $order->sales_type) {
            self::stop(409);
        }
        if ($action === 'SaveDraft') {
            if (!self::saveDraft($order)) {
                self::stop(422);
            }
            self::acknowledge();
            self::stop(204);
        }

        // Keep confirmed line entry available while another header field is still being edited.
        if (!self::saveDraft($order)) {
            foreach (self::DRAFT_FIELDS as $field => $property) {
                if (isset($_POST[$field])) {
                    $order->$property = $_POST[$field];
                }
            }
        }
        $_POST[$action] = '1';
        self::acknowledge();
    }

    /** Keep the accepted header in the session using the native cart transfer. */
    private static function saveDraft(\Cart $order): bool
    {
        if (!isset($_POST['OrderDate'], $_POST['Location'], $_POST['salesman_code'])
            || !is_date($_POST['OrderDate']) || !check_num('freight_cost', 0)
            || (isset($_POST['prep_amount']) && !check_num('prep_amount', 0))) {
            return false;
        }
        $payment = get_post('payment', $order->payment);
        $terms = $order->payment == $payment ? $order->payment_terms : \payment_terms_entity::find($payment);
        if (!$terms || (!$terms['cash_sale'] && (!isset($_POST['delivery_date'], $_POST['ship_via'])
            || !is_date($_POST['delivery_date']) || date1_greater_date2($_POST['OrderDate'], $_POST['delivery_date'])))) {
            return false;
        }
        if (sales_classification_intents_from_values(get_post('dimension_id', 0), get_post('dimension2_id', 0),
            get_post('_classification_unassigned_1', 0), get_post('_classification_unassigned_2', 0), 'sales_header') === false) {
            return false;
        }
        foreach (self::DRAFT_FIELDS as $field => $property) {
            $_POST[$field] ??= (string) $order->$property;
        }
        copy_to_cart();
        return true;
    }

    /** Return the revision for the active cart, including carts opened before the enhancement. */
    public static function revision(): int
    {
        return (int) ($_SESSION['Items']->editor_revision ?? 0);
    }

    /** Record the accepted request before rendering so a retry cannot repeat a line operation. */
    private static function acknowledge(): void
    {
        $revision = self::revision() + 1;
        $_SESSION['Items']->editor_revision = $revision;
        header('X-Sales-Order-Revision: '.$revision);
        header('Cache-Control: no-store');
    }

    /** Return a status the editor can handle without replacing the current form. */
    private static function stop(int $status): never
    {
        http_response_code($status);
        header('Cache-Control: no-store');
        exit;
    }

    /** Load local resources only for Sales order forms, after the native form helpers. */
    public static function loadAssets(string $pathToRoot): void
    {
        $asset = $pathToRoot.'/sales/assets/';
        add_js_ufile($asset.'htmx-2.0.11.min.js');
        add_js_ufile($asset.'sales_order_editor.js');
        add_js_ufile($asset.'alpine-csp-3.17.5.min.js');
    }

    /** Open the stable shell consumed by Alpine and the native form region swapped by htmx. */
    public static function start(string $pathToRoot): void
    {
        $resume = $pathToRoot.'/sales/sales_order_entry.php?ResumeOrder='.rawurlencode($_SESSION['Items']->cart_id);
        echo "<div data-sales-order-pilot x-data='salesOrderEditor'"
            ." data-resume='".html_attribute_escape($resume)."'"
            ." data-saving='".html_attribute_escape(_('Saving this session draft…'))."'"
            ." data-saved='".html_attribute_escape(_('Saved in this session.'))."'"
            ." data-invalid='".html_attribute_escape(_('Review the highlighted order fields.'))."'"
            ." data-stale='".html_attribute_escape(_('The order changed. Reopen this session draft before retrying.'))."'"
            ." data-failed='".html_attribute_escape(_('The draft could not be confirmed. Reopen it before retrying.'))."'>";
        echo "<p role='status' aria-live='polite' x-show='status' x-text='status' style='display:none'></p>";
        echo "<div id='sales-order-editor' data-order-revision='".self::revision()."'>";
    }
}
