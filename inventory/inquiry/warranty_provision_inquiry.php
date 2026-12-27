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

/**
 * Warranty Provision Inquiry — View provision log, balances, and summary, and release provisions that are due.
 *
 * Access: SA_WARRANTY_PROVISION. Posting a release also needs SA_JOURNALENTRY.
 */
use Notrinos\Inventory\WarrantyProvisionRelease;

$page_security = 'SA_WARRANTY_PROVISION';
$path_to_root = '../..';
include_once($path_to_root . '/includes/db_pager.inc');
$help_context = 'Inventory'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');

$_SESSION['page_title'] = _($help_context = 'Warranty Provision Inquiry');

$js = $SysPrefs->use_popup_windows ? get_js_open_window(900, 500) : '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page($_SESSION['page_title'], false, false, '', $js);

include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/ui/items_cart.inc');
include_once($path_to_root . '/gl/includes/gl_db.inc');
include_once($path_to_root . '/includes/approval/ui/approval_ui.inc');
include_once($path_to_root . '/inventory/includes/db/warranty_provision_db.inc');

/**
 * Render warranty provision tracking identifiers with lifecycle drill-through links.
 *
 * A provision of a whole delivery line names no unit itself. It shows the units that left with the delivery.
 *
 * @param array $entry Warranty provision log row
 * @return string HTML fragment
 */
function render_warranty_provision_tracking_cell($entry)
{
	global $path_to_root;

	if (empty($entry['serial_no']) && empty($entry['batch_no'])) {
		$units = get_warranty_provision_delivered_units($entry['trans_type'], $entry['trans_no'], html_entity_decode($entry['stock_id'], ENT_QUOTES));
		if (!$units)
			return '-';
		$shown = array_map('render_warranty_provision_tracking_cell', array_slice($units, 0, 10));
		return implode('<br>', $shown) . (count($units) > 10 ? '<br>' . sprintf(_('and %d more'), count($units) - 10) : '');
	}

	$parts = array();
	if (!empty($entry['serial_no'])) {
		$serial_label = _('S/N: ') . htmlspecialchars($entry['serial_no'], ENT_QUOTES, 'UTF-8', false);
		if (!empty($entry['serial_id'])) {
			$serial_label = "<a href='" . $path_to_root . "/inventory/inquiry/serial_lifecycle.php?serial_id="
				. (int)$entry['serial_id'] . "'>" . $serial_label . "</a>";
		}
		$parts[] = $serial_label;
	}

	if (!empty($entry['batch_no'])) {
		$batch_label = _('Batch: ') . htmlspecialchars($entry['batch_no'], ENT_QUOTES, 'UTF-8', false);
		if (!empty($entry['batch_id'])) {
			$batch_label = "<a href='" . $path_to_root . "/inventory/inquiry/batch_lifecycle.php?batch_id="
				. (int)$entry['batch_id'] . "'>" . $batch_label . "</a>";
		}
		$parts[] = $batch_label;
	}

	return implode(' / ', $parts);
}

/** Most provisions shown at once. The oldest come first, the rest follows after posting. */
define('WARRANTY_RELEASE_ROWS', 200);

/**
 * Post the provisions that the user ticked, or send them for approval when journal entries need it.
 *
 * @return void
 */
function handle_provision_release()
{
	global $Ajax;

	$Ajax->activate('_page_body');
	if (!$_SESSION['wa_current_user']->can_access('SA_JOURNALENTRY')) {
		display_error(_('You need the right to enter journal entries to post a release.'));
		return;
	}
	$picked = array();
	foreach ($_POST as $name => $value)
		if (preg_match('/^due_([EC][0-9]+)$/D', $name, $match) && check_value($name))
			$picked[$match[1]] = (float)get_post('amount_'.$match[1]);

	$date = get_post('release_date');
	$memo = trim(get_post('release_memo'));
	$review = WarrantyProvisionRelease::review($picked, $date);
	if ($review['error'] !== '') {
		display_error($review['error']);
		return;
	}
	$draft = WarrantyProvisionRelease::draft($picked, $review['rows'], $date, $memo);
	$approval = approval_check_before_save(ST_JOURNAL, $draft, array_sum(array_column($review['rows'], 'amount')), array(
		'summary' => sprintf(_('Warranty provision release: %s'), $draft['reference']),
		'currency' => $draft['currency']));
	if ($approval === false)
		$posted = WarrantyProvisionRelease::post($picked, $date, $memo);
	elseif ($approval['status'] === 'auto_approved')
		$posted = array('trans_no' => (int)$approval['trans_no'], 'error' => '');
	else
		return;
	if ($posted['error'] !== '') {
		display_error($posted['error']);
		return;
	}
	display_notification(_('The provision release has been posted.'));
	display_note(get_gl_view_str(ST_JOURNAL, $posted['trans_no'], _('View the journal entry of this release')));
	foreach (array_keys($picked) as $key)
		unset($_POST['due_'.$key]);
	unset($_POST['release_memo']);
}

/**
 * Show the provisions that are due, with a box for each one that can be released.
 *
 * @param int    $customer_id Customer, 0 for all
 * @param string $stock_id    Item, '' for all
 * @return void
 */
function display_due_provisions($customer_id, $stock_id)
{
	echo "<h3 style='margin:15px 0 5px 0; border-bottom:1px solid #ddd; padding-bottom:3px;'>"
		. _('Provisions Due for Release') . "</h3>";

	start_table(TABLESTYLE_NOBORDER);
	start_row();
	date_cells(_('Release Date:'), 'release_date', '', null, 0, 0, 0, null, true);
	end_row();
	end_table();

	if (!is_date(get_post('release_date'))) {
		display_error(_('Enter a release date that is not in the future.'));
		return;
	}
	$rows = WarrantyProvisionRelease::due(get_post('release_date'), $customer_id, $stock_id);
	if (!$rows) {
		display_note(_('No provision is due on this date.'));
		return;
	}
	display_note(_('Tick the provisions that are no longer needed. Nothing is posted until you choose Post Release.'));
	if (count($rows) > WARRANTY_RELEASE_ROWS) {
		display_note(sprintf(_('Showing the first %d of %d provisions. The others follow after these are posted.'),
			WARRANTY_RELEASE_ROWS, count($rows)));
		$rows = array_slice($rows, 0, WARRANTY_RELEASE_ROWS, true);
	}

	$can_post = $_SESSION['wa_current_user']->can_access('SA_JOURNALENTRY');
	start_table(TABLESTYLE, "width='95%'");
	table_header(array(_('Release'), _('Reason'), _('Delivery'), _('Item'), _('Serial/Batch'), _('Customer'),
		_('Cover Until'), _('Accrued'), _('Released'), _('To Release')));
	$k = 0;
	foreach ($rows as $key => $row) {
		alt_table_row_color($k);
		if ($can_post && $row['waiting'] === '') {
			if (get_post('TickAll'))
				$_POST['due_'.$key] = 1;
			check_cells(null, 'due_'.$key);
		} else
			label_cell('-', "align='center'");
		if ($row['waiting'] !== '')
			label_cell(sprintf(_('Cover ended. Claim %s is still open.'), htmlspecialchars($row['waiting'])));
		elseif ($row['claim_id'])
			label_cell(sprintf(_('Claim %s is done, one unit'), htmlspecialchars($row['claim'])));
		else
			label_cell(_('Cover ended'));
		label_cell(get_trans_view_str($row['trans_type'], $row['trans_no']));
		label_cell($row['stock_id'] . ' - ' . $row['item_description']);
		label_cell(render_warranty_provision_tracking_cell($row));
		label_cell($row['customer_name']);
		label_cell(sql2date($row['cover_end']));
		amount_cell($row['accrued']);
		amount_cell($row['released']);
		amount_cell($row['amount']);
		end_row();
		hidden('amount_'.$key, $row['amount']);
	}
	end_table(1);

	if (!$can_post) {
		display_note(_('Posting a release needs the right to enter journal entries.'));
		return;
	}
	start_table(TABLESTYLE2);
	textarea_row(_('Memo:'), 'release_memo', null, 50, 2);
	end_table(1);
	submit_center_first('TickAll', _('Tick All'));
	submit_center_last('PostRelease', _('Post Release'), _('Post one journal entry for the ticked provisions'));
	submit_js_confirm('PostRelease', _('Do you want to post the release of the ticked provisions to the ledger?'));
}

if (isset($_POST['PostRelease']))
	handle_provision_release();
if (get_post('TickAll') || get_post('_release_date_changed'))
	$Ajax->activate('_page_body');

//----------------------------------------------------------------------
// Filter form
//----------------------------------------------------------------------
start_form();

start_table(TABLESTYLE_NOBORDER);
start_row();

customer_list_cells(null, 'customer_id', null, true, true);

stock_items_list_cells(null, 'stock_id', null, true, true);

$type_options = array(
	''        => _('All Types'),
	'accrual' => _('Accruals'),
	'release' => _('Releases'),
);
filter_cell_open(_('Type:'));
echo array_selector('provision_type', get_post('provision_type', ''),
	$type_options, array('select_submit' => true));
filter_cell_close();

date_cells(_('From:'), 'from_date', '', null, -365);
date_cells(_('To:'), 'to_date', '', null);

submit_cells('RefreshInquiry', _('Apply Filter'), '', _('Refresh provision log'), 'default');

end_row();
end_table(1);

if (get_post('RefreshInquiry') || list_updated('customer_id')
	|| list_updated('stock_id') || list_updated('provision_type'))
{
	$Ajax->activate('_page_body');
}

//----------------------------------------------------------------------
// Summary section
//----------------------------------------------------------------------
$customer_filter = get_post('customer_id', '') != ALL_TEXT ? (int)get_post('customer_id', 0) : 0;
$item_filter = get_post('stock_id', '') != ALL_TEXT ? get_post('stock_id', '') : '';
$total_balance = get_warranty_provision_balance($customer_filter, $item_filter);

echo "<div style='display:flex; flex-wrap:wrap; gap:10px; margin:10px 0;'>";

echo "<div style='background:#17a2b8;color:#fff;padding:12px 20px;border-radius:6px;min-width:200px;text-align:center;'>"
	. "<div style='font-size:24px;font-weight:bold;'>" . price_format($total_balance) . "</div>"
	. "<div style='font-size:12px;opacity:0.9;'>" . _('Outstanding Provision Balance') . "</div>"
	. "</div>";

echo "</div>";
display_note(_('The balances and the provisions to release follow the customer and the item. The type and the dates choose the lines of the provision log only.'));

//----------------------------------------------------------------------
// Provisions a user can release
//----------------------------------------------------------------------
display_due_provisions($customer_filter, $item_filter);

//----------------------------------------------------------------------
// Summary by item
//----------------------------------------------------------------------
echo "<h3 style='margin:15px 0 5px 0; border-bottom:1px solid #ddd; padding-bottom:3px;'>"
	. _('Provision Balance by Item') . "</h3>";

$summary = get_warranty_provision_summary_by_item($customer_filter, $item_filter);
if (db_num_rows($summary) == 0) {
	display_note($customer_filter > 0 || $item_filter !== '' ? _('No open provision for this customer and item.') : _('No warranty provisions recorded yet.'));
} else {
	start_table(TABLESTYLE, "width='60%'");
	$th = array(_('Item Code'), _('Description'), _('Accrued'), _('Released'), _('Balance'));
	table_header($th);

	$k = 0;
	$total_accrued = $total_released = $total_bal = 0;
	while ($row = db_fetch($summary)) {
		alt_table_row_color($k);
		label_cell($row['stock_id']);
		label_cell($row['item_description']);
		amount_cell($row['accrued']);
		amount_cell($row['released']);
		amount_cell($row['balance']);
		end_row();
		$total_accrued += $row['accrued'];
		$total_released += $row['released'];
		$total_bal += $row['balance'];
	}

	// Totals
	start_row("class='inquirybg'");
	label_cell('<strong>' . _('Totals') . '</strong>', 'colspan=2');
	amount_cell($total_accrued);
	amount_cell($total_released);
	amount_cell($total_bal);
	end_row();

	end_table();
}

//----------------------------------------------------------------------
// Provision log detail
//----------------------------------------------------------------------
echo "<h3 style='margin:20px 0 5px 0; border-bottom:1px solid #ddd; padding-bottom:3px;'>"
	. _('Provision Log') . "</h3>";

$log = get_warranty_provision_log(
	$customer_filter,
	$item_filter,
	get_post('provision_type', ''),
	get_post('from_date', ''),
	get_post('to_date', '')
);

if (db_num_rows($log) == 0) {
	display_note(_('No provision log entries found for the selected filters.'));
} else {
	start_table(TABLESTYLE, "width='95%'");
	$th = array(_('Date'), _('Type'), _('Trans'), _('Item'), _('Serial/Batch'),
		_('Customer'), _('Amount'), _('Notes'));
	table_header($th);

	$k = 0;
	while ($entry = db_fetch($log)) {
		alt_table_row_color($k);

		label_cell(sql2date($entry['tran_date']));

		// Provision type badge
		if ($entry['provision_type'] == 'accrual') {
			label_cell("<span style='background:#dc3545;color:#fff;padding:2px 6px;border-radius:3px;font-size:11px;'>"
				. _('Accrual') . "</span>");
		} else {
			label_cell("<span style='background:#28a745;color:#fff;padding:2px 6px;border-radius:3px;font-size:11px;'>"
				. _('Release') . "</span>" . ($entry['is_current'] ? '' : ' ' . _('(voided)')));
		}

		// Transaction reference
		label_cell(get_trans_view_str($entry['trans_type'], $entry['trans_no']));

		label_cell($entry['stock_id'] . ' - ' . $entry['item_description']);

		// Serial or Batch
		label_cell(render_warranty_provision_tracking_cell($entry));

		label_cell($entry['customer_name']);
		amount_cell(!$entry['is_current'] ? 0 : ($entry['provision_type'] == 'accrual' ? $entry['amount'] : -$entry['amount']));
		label_cell($entry['notes'] ? $entry['notes'] : '');
		end_row();
	}
	end_table();
}

end_form();
end_page();
