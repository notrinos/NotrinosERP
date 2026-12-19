<?php

use Notrinos\Purchasing\LandedCost;

$page_security = 'SA_STANDARDCOST';
$path_to_root = '..';
$help_context = 'Inventory'; // Help on access denial, before the page selects its own topic.
include_once $path_to_root.'/includes/session.inc';
check_page_security('SA_SUPPTRANSVIEW');
include_once $path_to_root.'/includes/ui.inc';
include_once $path_to_root.'/inventory/includes/inventory_db.inc';
include_once $path_to_root.'/purchasing/includes/db/grn_db.inc';
include_once $path_to_root.'/includes/ui/items_cart.inc';

$help_context = 'Landed Cost';
page(_('Landed Cost'));

$invoice = filter_var(get_post('charge_invoice'), FILTER_VALIDATE_INT, ['options' => ['min_range' => 1, 'max_range' => 2147483647]]);
$receipt = filter_var(get_post('goods_receipt'), FILTER_VALIDATE_INT, ['options' => ['min_range' => 1, 'max_range' => 2147483647]]);
$account = get_post('clearing_account', '');
$review = $_SESSION['landed_cost_review'] ?? null;
$actor = $_SESSION['wa_current_user'];
$reviewOwner = [$actor->cur_con, $actor->user];
$plan = null;
$reverse = isset($_POST['preview_reverse']);

if (isset($_POST['preview']) || $reverse || isset($_POST['post_allocation'])) {
    unset($_SESSION['landed_cost_review']);
    try {
        if ($invoice === false || $receipt === false || !is_string($account) || trim($account) === '' || strlen($account) > 15) {
            throw new DomainException(_('Enter the supplier invoice number, goods receipt number and clearing account code.'));
        }
        $account = html_entity_decode($account, ENT_QUOTES, 'UTF-8');
        if (isset($_POST['post_allocation'])) {
            if (!is_array($review) || $review['owner'] !== $reviewOwner || $review['inputs'] !== [$invoice, $receipt, $account]
                || $review['token'] !== get_post('review_token')) {
                throw new DomainException(_('Preview the allocation before posting.'));
            }
            $journals = LandedCost::apply($invoice, $receipt, $account, $review['reverse'], $review['signature']);
            display_notification($review['reverse'] ? _('Landed cost reversal posted.') : _('Landed cost allocation posted.'));
            foreach ($journals as $number) {
                display_note(get_gl_view_str(ST_COSTUPDATE, $number, sprintf(_('View cost journal %d'), $number)));
            }
        } else {
            $plan = LandedCost::preview($invoice, $receipt, $account, $reverse);
            $token = bin2hex(random_bytes(16));
            $_SESSION['landed_cost_review'] = ['owner' => $reviewOwner, 'inputs' => [$invoice, $receipt, $account], 'reverse' => $reverse,
                'signature' => $plan['signature'], 'token' => $token];
        }
    } catch (DomainException | DimensionFinancialReferenceWriteException $exception) {
        display_error(htmlspecialchars($exception->getMessage(), ENT_QUOTES, 'UTF-8'));
    }
}

foreach (['charge_invoice', 'goods_receipt', 'clearing_account'] as $field) {
    if (isset($_POST[$field]) && !is_string($_POST[$field])) {
        unset($_POST[$field]);
    }
}

display_note(_('Post freight, duty or insurance on a supplier invoice to an account tagged landed-cost-clearing. Enter that invoice and the associated goods receipt to review the allocation.'));
start_form();
start_table(TABLESTYLE2);
text_row(_('Supplier invoice transaction number:'), 'charge_invoice', null, 12, 10);
text_row(_('Goods receipt number:'), 'goods_receipt', null, 12, 10);
text_row(_('Clearing account code:'), 'clearing_account', null, 18, 15);
end_table(1);
submit_center_first('preview', _('Preview allocation'));
submit_center_last('preview_reverse', _('Preview reversal'));

if ($plan !== null) {
    display_heading($reverse ? _('Review landed cost reversal') : _('Review landed cost allocation'));
    hidden('review_token', $token);
    start_table(TABLESTYLE);
    table_header([_('Item'), _('Received quantity'), _('Quantity on hand'), sprintf(_('Value change (%s)'), get_company_currency())]);
    foreach ($plan['lines'] as $row) {
        start_row();
        label_cell(htmlspecialchars($row['item_code'].' - '.$row['description'], ENT_QUOTES, 'UTF-8'));
        $decimals = get_qty_dec($row['item_code']);
        qty_cell($row['qty_recd'], false, $decimals);
        qty_cell($row['qoh'], false, $decimals);
        amount_cell($row['amount']);
        end_row();
    }
    end_table(1);
    submit_center('post_allocation', $reverse ? _('Post reversal') : _('Post allocation'));
}
end_form();
end_page();
