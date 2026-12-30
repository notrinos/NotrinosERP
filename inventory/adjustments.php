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
$page_security = 'SA_INVENTORYADJUSTMENT';
$path_to_root = '..';
include_once($path_to_root . '/includes/ui/items_cart.inc');

$help_context = 'Inventory'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');

include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/data_checks.inc');

include_once($path_to_root . '/fixed_assets/includes/fixed_assets_db.inc');
include_once($path_to_root . '/inventory/includes/item_adjustments_ui.inc');
include_once($path_to_root . '/inventory/includes/inventory_db.inc');
$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(800, 500);
if (user_use_date_picker())
	$js .= get_js_date_picker();
// A link names the mode. A submitted form belongs to the open document, which holds its mode.
$asset_mode = isset($_GET['NewAdjustment']) || isset($_GET['AddedID']) || (!$_POST && !isset($_SESSION['adj_items']))
	? isset($_GET['FixedAsset']) : \Notrinos\Core\SentDocument::isFixedAsset('adj_items');
if ($asset_mode) {
	$page_security = 'SA_ASSETDISPOSAL';
	$_SESSION['page_title'] = _($help_context = 'Fixed Assets Disposal');
} else {
	$_SESSION['page_title'] = _($help_context = 'Item Adjustments Note');
}
page($_SESSION['page_title'], false, false, '', $js);

//-----------------------------------------------------------------------------------------------

if (isset($_GET['AddedID']))  {
	$trans_no = $_GET['AddedID'];
	$trans_type = ST_INVADJUST;

	$result = get_stock_adjustment_items($trans_no);
	$row = db_fetch($result);

	if (is_fixed_asset($row['mb_flag'])) {
		display_notification_centered(_('Fixed Assets disposal has been processed'));
		display_note(get_trans_view_str($trans_type, $trans_no, _('&View this disposal')));

		display_note(get_gl_view_str($trans_type, $trans_no, _('View the GL &Postings for this Disposal')), 1, 0);
		hyperlink_params($_SERVER['PHP_SELF'], _('Enter &Another Disposal'), 'NewAdjustment=1&FixedAsset=1');
	}
	else {
		display_notification_centered(_('Items adjustment has been processed'));
		display_note(get_trans_view_str($trans_type, $trans_no, _('&View this adjustment')));

		display_note(get_gl_view_str($trans_type, $trans_no, _('View the GL &Postings for this Adjustment')), 1, 0);

		hyperlink_params($_SERVER['PHP_SELF'], _('Enter &Another Adjustment'), 'NewAdjustment=1');
	}

	hyperlink_params($path_to_root.'/admin/attachments.php', _('Add an Attachment'), 'filterType='.$trans_type.'&trans_no='.$trans_no);
	display_footer_exit();
}
if ($_POST && !isset($_GET['NewAdjustment']))
	\Notrinos\Core\SentDocument::stopWithoutDocument('adj_items', $asset_mode
		? array(_('Enter &Another Disposal') => 'NewAdjustment=1&FixedAsset=1') : array(_('Enter &Another Adjustment') => 'NewAdjustment=1'));

//--------------------------------------------------------------------------------------------------

function line_start_focus() {
	global $Ajax;

	unset($_POST['std_cost']);
	$Ajax->activate('items_table');
	set_focus('_stock_id_edit');
}

//-----------------------------------------------------------------------------------------------

function handle_new_order() {
	if (isset($_SESSION['adj_items'])) {
		$_SESSION['adj_items']->clear_items();
		unset ($_SESSION['adj_items']);
	}

	$_SESSION['adj_items'] = new items_cart(ST_INVADJUST);
	$_SESSION['adj_items']->fixed_asset = isset($_GET['FixedAsset']);
	$_POST['AdjDate'] = new_doc_date();
	if (!is_date_in_fiscalyear($_POST['AdjDate']))
		$_POST['AdjDate'] = end_fiscalyear();
	$_SESSION['adj_items']->tran_date = $_POST['AdjDate'];	
}

//-----------------------------------------------------------------------------------------------

function can_process() {
	global $SysPrefs;

	$adj = &$_SESSION['adj_items'];

	if (count($adj->line_items) == 0)	{
		display_error(_('You must enter at least one non empty item line.'));
		set_focus('stock_id');
		return false;
	}
	$reference_context = array('location'=>$_POST['StockLocation'], 'date'=>$_POST['AdjDate']);
	refresh_unchanged_auto_reference('ref', 'ref_original_auto', ST_INVADJUST, $reference_context);
	if (!check_reference($_POST['ref'], ST_INVADJUST, 0, $reference_context)) {
		set_focus('ref');
		return false;
	}
	if (!is_date($_POST['AdjDate'])) {
		display_error(_('The entered date for the adjustment is invalid.'));
		set_focus('AdjDate');
		return false;
	} 
	elseif (!is_date_in_fiscalyear($_POST['AdjDate'])) {
		display_error(_('The entered date is out of fiscal year or is closed for further data entry.'));
		set_focus('AdjDate');
		return false;
	}
	elseif (!inventory_classification_apply_header_post($adj)) {
		display_error(_('A category cannot be both selected and explicitly unassigned.'));
		return false;
	}
	elseif (!$SysPrefs->allow_negative_stock()) {
		$low_stock = $adj->check_qoh($_POST['StockLocation'], $_POST['AdjDate']);

		if ($low_stock) {
			display_error(_('The adjustment cannot be processed because it would cause negative inventory balance for marked items as of document date or later.'));
			unset($_POST['Process']);
			return false;
		}
	}
	$tracking_error = '';
	if (!validate_adjustment_tracking_input($adj->line_items, $_POST['StockLocation'], $tracking_error)) {
		display_error($tracking_error);
		unset($_POST['Process']);
		return false;
	}
	$held_goods = \Notrinos\Warehouse\InspectionHold::lineRefusal($_POST['StockLocation'], $adj->line_items, 'quantity', -1);
	if ($held_goods !== '') {
		display_error($held_goods);
		unset($_POST['Process']);
		return false;
	}
	return true;
}

//-------------------------------------------------------------------------------

if (isset($_POST['Process']) && can_process()){

	$fixed_asset = $_SESSION['adj_items']->fixed_asset; 

	// --- Approval workflow check ---
	// Use the absolute value of each stock line. The GL entries are created only on posting.
	approval_registrations_load();
	$amount = get_inventory_adjustment_draft_amount(collect_items_cart_data($_SESSION['adj_items']));
	$approval_context = array(
		'summary'  => sprintf(_('Inventory Adjustment: %s'), $_POST['ref']),
		'loc_code' => $_POST['StockLocation'],
		'cart'     => 'adj_items',
	);
	// DIM-INV-001: when the document will wait for approval, seal the reviewed header/line
	// cost-recognition intent as pending draft revisions before the payload is serialized.
	$classification_failed = false;
	try {
		if (get_approval_workflow_service()->isApprovalRequired(ST_INVADJUST, $amount))
			$approval_context = array_merge($approval_context, inventory_classification_approval_context(
				ST_INVADJUST, $_SESSION['adj_items'], $_POST['AdjDate'], array('location' => (string)$_POST['StockLocation'])));
	} catch (DimensionFinancialReferenceWriteException $exception) {
		display_error($exception->getMessage());
		$classification_failed = true;
	}
	if (!$classification_failed) {
	$draft_data = collect_items_cart_data($_SESSION['adj_items']);
	$draft_data['location']  = $_POST['StockLocation'];
	$draft_data['date']      = $_POST['AdjDate'];
	$draft_data['reference'] = $_POST['ref'];
	$draft_data['memo_']     = $_POST['memo_'];
	$approval_result = approval_check_before_save(ST_INVADJUST, $draft_data, $amount, $approval_context);
	if ($approval_result !== false && $approval_result['status'] === 'auto_approved') {
		$trans_no = isset($approval_result['trans_no']) ? $approval_result['trans_no'] : 0;
		$_SESSION['adj_items']->clear_items();
		unset($_SESSION['adj_items']);
		new_doc_date($_POST['AdjDate']);
		if ($fixed_asset)
			meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$trans_no.'&FixedAsset=1');
		else
			meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$trans_no);
	}
	if ($approval_result !== false) {
		return; // pending approval
	}
	// --- End approval check ---

	try {
		$trans_no = add_stock_adjustment($_SESSION['adj_items']->line_items, $_POST['StockLocation'], $_POST['AdjDate'],	$_POST['ref'], $_POST['memo_'], $_SESSION['adj_items']);
	} catch (DimensionFinancialReferenceWriteException $exception) {
		display_error($exception->getMessage());
		$trans_no = 0;
	}
	if ($trans_no) {
	new_doc_date($_POST['AdjDate']);
	$_SESSION['adj_items']->clear_items();
	unset($_SESSION['adj_items']);

	if ($fixed_asset)
		meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$trans_no.'&FixedAsset=1');
	else
		meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$trans_no);
	}
	} // end classification-admitted submission
} /*end of process credit note */

//-----------------------------------------------------------------------------------------------

function check_item_data() {
	if (input_num('qty') == 0) {
		display_error(_('The quantity entered is invalid.'));
		set_focus('qty');
		return false;
	}
	if (!check_num('std_cost', 0)) {
		display_error(_('The entered standard cost is negative or invalid.'));
		set_focus('std_cost');
		return false;
	}
	// A quantity that is on the line already stays possible. A part that is in stock can leave, when only whole units stay.
	$edited_line = isset($_POST['UpdateItem'], $_POST['LineNo']) ? ($_SESSION['adj_items']->line_items[$_POST['LineNo']] ?? null) : null;
	if ((!$edited_line || input_num('qty') != $edited_line->quantity)
		&& ($part_refusal = \Notrinos\Inventory\WholeUnits::refusal($_POST['stock_id'], abs(input_num('qty')),
			input_num('qty') < 0 ? get_qoh_on_date($_POST['stock_id'], $_POST['StockLocation']) : null)) !== '') {
		display_error($part_refusal);
		set_focus('qty');
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------------------------

function handle_update_item() {
	$id = $_POST['LineNo'];
	$_SESSION['adj_items']->update_cart_item($id, input_num('qty'), input_num('std_cost'));
	line_start_focus();
}

//-----------------------------------------------------------------------------------------------

function handle_delete_item($id) {
	$_SESSION['adj_items']->remove_from_cart($id);
	line_start_focus();
}

//-----------------------------------------------------------------------------------------------

function handle_new_item() {
	$refusal = \Notrinos\Inventory\AssetMode::refusal($_POST['stock_id'], $_SESSION['adj_items']->fixed_asset);
	if ($refusal !== '') {
		display_error($refusal);
		return;
	}
	add_to_order($_SESSION['adj_items'], $_POST['stock_id'], 
	input_num('qty'), input_num('std_cost'));
	line_start_focus();
}

//-----------------------------------------------------------------------------------------------
$id = find_submit('Delete');
if ($id != -1)
	handle_delete_item($id);

if (isset($_POST['AddItem']) && check_item_data()) {
	handle_new_item();
	unset($_POST['selected_id']);
}
if (isset($_POST['UpdateItem']) && check_item_data()) {
	handle_update_item();
	unset($_POST['selected_id']);
}
if (isset($_POST['CancelItemChanges'])) {
	unset($_POST['selected_id']);
	line_start_focus();
}

//-----------------------------------------------------------------------------------------------

if (isset($_GET['NewAdjustment']) || !isset($_SESSION['adj_items'])) {

	if (isset($_GET['FixedAsset']))
		check_db_has_disposable_fixed_assets(_('There are no fixed assets defined in the system.'));
	else
		check_db_has_costable_items(_('There are no inventory items defined in the system which can be adjusted (Purchased or Manufactured).'));

	handle_new_order();
}

//-----------------------------------------------------------------------------------------------

start_form();

if ($_SESSION['adj_items']->fixed_asset) {
	$items_title = _('Disposal Items');
	$button_title = _('Process Disposal');
}
else {
	$items_title = _('Adjustment Items');
	$button_title = _('Process Adjustment');
}

display_order_header($_SESSION['adj_items']);

start_outer_table(TABLESTYLE, "width='70%'", 10);
	echo "<div class='inventory-adjustment-entry'>\n";

display_adjustment_items($items_title, $_SESSION['adj_items']);
adjustment_options_controls();
	echo "</div>\n";

end_outer_table(1, false);

submit_center_first('Update', _('Update'), '', null);
submit_center_last('Process', $button_title, '', 'default');

end_form();
end_page();
