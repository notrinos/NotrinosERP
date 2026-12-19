<?php

use Notrinos\Sales\EInvoice\MisaSandboxInvoice;

$page_security = 'SA_VATEINVOICE';
$path_to_root = '../..';
$help_context = 'Sales'; // Help on access denial, before the page selects its own topic.
require_once $path_to_root.'/includes/session.inc';
require_once $path_to_root.'/includes/ui.inc';
require_once $path_to_root.'/includes/banking.inc';
require_once(__DIR__.'/../../includes/value_helpers.inc');
require_once $path_to_root.'/includes/db/domain_audit_db.inc';
require_once $path_to_root.'/sales/includes/sales_db.inc';

if (!user_check_access('SA_SALESINVOICE') || !user_check_access('SA_SALESTRANSVIEW')) {
    http_response_code(403);
    page(_('Vietnam VAT e-invoice sandbox'));
    display_error(_('You do not have permission to open this page.'));
    end_page();
    exit;
}

$language_code = $_SESSION['language']->code ?? 'C';
if ($language_code === 'C' || preg_match('/^en(?:[_-]|$)/i', $language_code)) {
    $help_context = 'Vietnam VAT EInvoice Sandbox';
}
$invoiceNumber = parse_positive_integer_strict($_POST['invoice_number'] ?? $_GET['invoice_number'] ?? null);
$paymentMethod = is_string($_POST['payment_method'] ?? null) ? $_POST['payment_method'] : 'TM/CK';
$action = is_string($_POST['misa_action'] ?? null) ? $_POST['misa_action'] : '';
$preview = null;
$confirmed = null;
$message = null;
$error = null;
$enabled = false;
$company = user_company();
$settings = $db_connections[$company]['misa_einvoice'] ?? [];

try {
    $workflow = new MisaSandboxInvoice(is_array($settings) ? $settings : [], (string)get_company_pref('gst_no'),
        (string)get_company_currency());
    $enabled = true;
    if ($action !== '') {
        if ($invoiceNumber <= 0 || !in_array($action, ['preview', 'submit', 'status', 'download'], true)) {
            throw new RuntimeException(_('Select a posted sales invoice.'));
        }
        $postedDraft = $workflow->prepare($invoiceNumber, $paymentMethod);
        $fingerprint = MisaSandboxInvoice::reviewHash($postedDraft);
        if ($action === 'preview') {
            $_SESSION['misa_vat_sandbox_review'] = [
                'company' => $company,
                'actor' => current_user_id_or_zero(),
                'invoice' => $invoiceNumber,
                'fingerprint' => $fingerprint,
                'expires' => time() + 900,
            ];
            $preview = $postedDraft;
        } elseif ($action === 'submit') {
            $review = $_SESSION['misa_vat_sandbox_review'] ?? [];
            if (($review['company'] ?? null) !== $company || ($review['actor'] ?? null) !== current_user_id_or_zero()
                || ($review['invoice'] ?? null) !== $invoiceNumber || ($review['expires'] ?? 0) < time()
                || !hash_equals($review['fingerprint'] ?? '', $fingerprint)) {
                throw new RuntimeException(_('Review the current posted invoice before submitting a draft.'));
            }
            unset($_SESSION['misa_vat_sandbox_review']);
            $gateway = $workflow->gateway();
            MisaSandboxInvoice::record($invoiceNumber, $postedDraft, 'draft_requested');
            $gateway->submitDraft($postedDraft);
            MisaSandboxInvoice::record($invoiceNumber, $postedDraft, 'draft_confirmed');
            $message = _('MISA confirmed the sandbox draft. A signing operator can issue it in MISA.');
        } else {
            $gateway = $workflow->gateway();
            $remote = $gateway->reconcile($postedDraft);
            $confirmed = $remote === null ? null : $gateway->issuedStatus($remote);
            if ($confirmed !== null) {
                $proof = ['issued_transaction_sha256' => hash('sha256', $confirmed['TransactionID'])];
                if ($action === 'download') {
                    $xml = $gateway->downloadIssuedXml($confirmed);
                    MisaSandboxInvoice::record($invoiceNumber, $postedDraft, 'xml_downloaded',
                        $proof + ['file_sha256' => hash('sha256', $xml)]);
                    header('Content-Type: application/xml; charset=utf-8');
                    header('X-Content-Type-Options: nosniff');
                    header('Content-Disposition: attachment; filename="misa-sandbox-invoice-'.$invoiceNumber.'.xml"');
                    header('Cache-Control: no-store');
                    echo $xml;
                    exit;
                }
                MisaSandboxInvoice::record($invoiceNumber, $postedDraft, 'issued_confirmed', $proof);
                $message = _('MISA confirmed that the sandbox invoice was issued.');
            } elseif ($remote === null) {
                $message = _('MISA has no draft for this invoice.');
            } else {
                $message = _('MISA has a draft for this invoice. Publication is pending.');
            }
        }
    }
} catch (RuntimeException|DomainException|InvalidArgumentException $exception) {
    $error = $exception->getMessage();
} catch (Throwable $exception) {
    $error = _('The sandbox invoice could not be processed. Check its status before retrying.');
}

page(_('Vietnam VAT e-invoice sandbox'));
if ($error !== null) {
    display_error($error);
} elseif ($message !== null) {
    display_notification($message);
}
if ($enabled) {
    display_note(_('Sandbox only. Use synthetic invoices. Verify the downloaded signature independently before relying on the XML.'));
    $_POST['invoice_number'] = $invoiceNumber > 0 ? (string)$invoiceNumber : '';
    $_POST['payment_method'] = $paymentMethod;
    start_form();
    start_table(TABLESTYLE2);
    text_row_ex(_('Posted sales invoice number'), 'invoice_number', 12, 10);
    echo '<tr><td class="label">'. _('Payment method').'</td><td>';
    echo '<select name="payment_method">';
    foreach (['TM' => _('Cash'), 'CK' => _('Bank transfer'), 'TM/CK' => _('Cash or transfer')] as $code => $label) {
        echo '<option value="'.htmlspecialchars($code, ENT_QUOTES, 'UTF-8').'"'
            .($paymentMethod === $code ? ' selected' : '').'>'.htmlspecialchars($label, ENT_QUOTES, 'UTF-8').'</option>';
    }
    echo '</select></td></tr>';
    end_table(1);

    if ($preview !== null) {
        start_table(TABLESTYLE);
        label_row(_('Buyer'), htmlspecialchars($preview['AccountObjectName'], ENT_QUOTES, 'UTF-8'));
        label_row(_('Invoice date'), htmlspecialchars(substr($preview['InvDate'], 0, 10), ENT_QUOTES, 'UTF-8'));
        label_row(_('VAT (VND)'), number_format($preview['TotalVATAmountOC']));
        label_row(_('Total (VND)'), number_format($preview['TotalAmountOC']));
        end_table(1);
    }
    $buttons = ['preview' => _('Review draft'), 'status' => _('Check MISA status')];
    if ($preview !== null) {
        $buttons['submit'] = _('Send sandbox draft');
    }
    if ($confirmed !== null) {
        $buttons['download'] = _('Download original XML');
    }
    echo '<div class="center">';
    foreach ($buttons as $value => $label) {
        echo '<button type="submit" name="misa_action" value="'.$value.'">'
            .htmlspecialchars($label, ENT_QUOTES, 'UTF-8').'</button> ';
    }
    echo '</div>';
    end_form();
}
end_page();
