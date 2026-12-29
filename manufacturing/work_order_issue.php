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
$page_security = 'SA_MANUFISSUE';
$path_to_root = '..';

include_once($path_to_root.'/includes/ui/items_cart.inc');

$help_context = 'Manufacturing'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');

include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/data_checks.inc');

include_once($path_to_root.'/manufacturing/includes/manufacturing_db.inc');
include_once($path_to_root.'/manufacturing/includes/manufacturing_ui.inc');
include_once($path_to_root.'/manufacturing/includes/work_order_issue_ui.inc');

// Load serial/batch tracking if available
if (file_exists($path_to_root.'/inventory/includes/db/serial_batch_db.inc')) {
	include_once($path_to_root.'/inventory/includes/db/serial_batch_db.inc');
	include_once($path_to_root.'/inventory/includes/db/serial_numbers_db.inc');
	include_once($path_to_root.'/inventory/includes/db/stock_batches_db.inc');
	include_once($path_to_root.'/inventory/includes/serial_batch_ui.inc');
}

$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(800, 500);
if (user_use_date_picker())
	$js .= get_js_date_picker();

page(_($help_context = 'Issue Items to Work Order'), false, false, '', $js);

//-----------------------------------------------------------------------------------------------

if (isset($_GET['AddedID'])) {
	$id = $_GET['AddedID'];
	display_notification(_('The work order issue has been entered.'));

	display_note(get_trans_view_str(ST_WORKORDER, $id, _('View this Work Order')));

	display_note(get_gl_view_str(ST_WORKORDER, $id, _('View the GL Journal Entries for this Work Order')), 1);

	hyperlink_no_params('search_work_orders.php', _('Select another &Work Order to Process'));

	display_footer_exit();
}

//--------------------------------------------------------------------------------------------------

function line_start_focus() {
	global $Ajax;

	$Ajax->activate('items_table');
	set_focus('_stock_id_edit');
}

//--------------------------------------------------------------------------------------------------

function handle_new_order() {
	if (isset($_SESSION['issue_items'])) {
		$_SESSION['issue_items']->clear_items();
		unset ($_SESSION['issue_items']);
	}

	$_SESSION['issue_items'] = new items_cart(ST_MANUISSUE);
	$_SESSION['issue_items']->order_id = $_GET['trans_no'];
}

//-----------------------------------------------------------------------------------------------
function can_process() {
	if (!is_date($_POST['date_'])) {
		display_error(_('The entered date for the issue is invalid.'));
		set_focus('date_');
		return false;
	} 
	elseif (!is_date_in_fiscalyear($_POST['date_'])) {
		display_error(_('The entered date is out of fiscal year or is closed for further data entry.'));
		set_focus('date_');
		return false;
	}
	if (!check_reference($_POST['ref'], ST_MANUISSUE)) {
		set_focus('ref');
		return false;
	}

	$failed_item = $_SESSION['issue_items']->check_qoh($_POST['Location'], $_POST['date_'], !$_POST['IssueType']);

	if ($failed_item) {
		display_error(_('The issue cannot be processed because it would cause negative inventory balance for marked items as of document date or later.'));
		return false;
	}

	if (!$_POST['IssueType'] && !validate_work_order_issue_tracking($_SESSION['issue_items']->line_items, $_POST['Location'])) {
		return false;
	}

	return true;
}

if (isset($_POST['Process']) && can_process()) {

	// if failed, returns a stockID
	// DIM-MFG-001: a refused work-order classification cancels the whole issue and is reported.
	$classification_failed = false;
	$failed_data = null;
	include_once($path_to_root.'/includes/approval/ui/approval_ui.inc');
	$draft_data = \Notrinos\Core\EntryDocuments::workOrderIssue($_SESSION['issue_items']);
	$approval_result = approval_check_before_save(ST_MANUISSUE, $draft_data, \Notrinos\Core\EntryDocuments::workOrderAmount($draft_data), array(
		'summary' => sprintf($_POST['IssueType'] ? _('Return of items from work order %s') : _('Issue of items to work order %s'), $_SESSION['issue_items']->order_id),
		'date' => $_POST['date_'],
		'currency' => get_company_currency(),
		'loc_code' => $_POST['Location'],
		'once' => true,
	));
	try {
		if ($approval_result === false)
			$failed_data = add_work_order_issue($_SESSION['issue_items']->order_id,
				$_POST['ref'], $_POST['IssueType'], $_SESSION['issue_items']->line_items,
				$_POST['Location'], $_POST['WorkCentre'], $_POST['date_'], $_POST['memo_']);
	} catch (DimensionFinancialReferenceWriteException $exception) {
		display_error($exception->getMessage());
		$classification_failed = true;
	}

	if ($classification_failed || ($approval_result !== false && $approval_result['status'] !== 'auto_approved')) {
		// nothing was posted; the entry stays on screen
	}
	elseif ($failed_data != null)
		display_error(_('The process cannot be completed because there is an insufficient total quantity for a component.').'<br>'._('Component is :').$failed_data[0].'<br>'._('From location :').$failed_data[1] . '<br>');
	else 
		meta_forward($_SERVER['PHP_SELF'], 'AddedID='.$_SESSION['issue_items']->order_id.get_sel_app_param('&'));

} /*end of process credit note */

//-----------------------------------------------------------------------------------------------

function check_item_data() {
	if (input_num('qty') == 0 || !check_num('qty', 0)) {
		display_error(_('The quantity entered is negative or invalid.'));
		set_focus('qty');
		return false;
	}
	if (!check_num('std_cost', 0)) {
		display_error(_('The entered standard cost is negative or invalid.'));
		set_focus('std_cost');
		return false;
	}
	// A quantity that is on the line already stays possible. A part that is in stock can leave, when only whole units stay.
	$edited_line = isset($_POST['UpdateItem'], $_POST['LineNo']) ? ($_SESSION['issue_items']->line_items[$_POST['LineNo']] ?? null) : null;
	if ((!$edited_line || input_num('qty') != $edited_line->quantity)
		&& ($part_refusal = \Notrinos\Inventory\WholeUnits::refusal($_POST['stock_id'], input_num('qty'), get_qoh_on_date($_POST['stock_id'], get_post('Location')))) !== '') {
		display_error($part_refusal);
		set_focus('qty');
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------------------------

function handle_update_item() {
	if($_POST['UpdateItem'] != '' && check_item_data()) {
		$id = $_POST['LineNo'];
		$_SESSION['issue_items']->update_cart_item($id, input_num('qty'), input_num('std_cost'));
	}
	line_start_focus();
}

//-----------------------------------------------------------------------------------------------

function handle_delete_item($id) {
	$_SESSION['issue_items']->remove_from_cart($id);
	line_start_focus();
}

//-----------------------------------------------------------------------------------------------

function handle_new_item() {
	if (!check_item_data())
		return;
	add_to_issue($_SESSION['issue_items'], $_POST['stock_id'], input_num('qty'), input_num('std_cost'));
	line_start_focus();
}

//-----------------------------------------------------------------------------------------------

$id = find_submit('Delete');
if ($id != -1)
	handle_delete_item($id);

if (isset($_POST['AddItem']))
	handle_new_item();

if (isset($_POST['UpdateItem']))
	handle_update_item();

if (isset($_POST['CancelItemChanges']))
	line_start_focus();

//-----------------------------------------------------------------------------------------------

if (isset($_GET['trans_no']))
	handle_new_order();

//-----------------------------------------------------------------------------------------------

display_wo_details($_SESSION['issue_items']->order_id);
echo '<br>';

start_form();

display_issue_items(_('Items to Issue'), $_SESSION['issue_items']);
issue_options_controls();

submit_center('Process', _('Process Issue'), true, '', 'nonajax');

end_form();

end_page();
