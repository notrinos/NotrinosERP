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
 * Recall Campaign Detail View / Print page.
 *
 * Displays a printer-friendly, comprehensive view of a recall campaign including:
 *   - Campaign header details (reference, item, type, severity, dates)
 *   - Progress dashboard (metrics, progress bar)
 *   - Customer notification list with notification status
 *   - Complete list of affected items with per-item status tracking
 *   - Recall timeline of key events
 *   - Batch action buttons for status updates (mark all notified, etc.)
 *   - Outcome requests for approval, needed before the campaign can close or be cancelled
 *
 * Opened via recall_campaigns.php or directly via ?id=N
 */
use Notrinos\Inventory\RecallOutcomes;

$page_security = 'SA_RECALL';
$path_to_root = '../..';
include_once($path_to_root . '/includes/session.inc');

$_SESSION['page_title'] = _($help_context = 'View Recall Campaign');

page($_SESSION['page_title'], true, false, '', '');

include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/inventory/includes/db/recall_db.inc');
include_once($path_to_root . '/inventory/includes/db/serial_numbers_db.inc');
include_once($path_to_root . '/inventory/includes/inventory_db.inc');

$campaign_id = (int)(isset($_GET['id']) ? $_GET['id'] : get_post('id'));

if (!$campaign_id) {
	display_error(_('No recall campaign ID specified.'));
	end_page();
	exit;
}

$campaign = get_recall_campaign($campaign_id);
if (!$campaign) {
	display_error(_('Recall campaign not found.'));
	end_page();
	exit;
}

// =====================================================================
// Handle batch actions via POST
// =====================================================================
if (isset($_POST['batch_mark_notified'])) {
	if (in_array($campaign['status'], array('completed', 'cancelled'))) {
		display_error(_('Recall items cannot be updated after the campaign is completed or cancelled.'));
	} else {
		$count = batch_update_recall_items_by_status($campaign_id, 'identified', 'notified',
			_('Batch notified via recall view'));
		display_notification(sprintf(_('Customer notification recorded for %d items. No message was sent.'), $count));
		$campaign = get_recall_campaign($campaign_id);
	}
	$Ajax->activate('_page_body');
}

if (isset($_POST['mark_customer_notified'])) {
	$cust_id = (int)$_POST['notify_customer_id'];
	if (in_array($campaign['status'], array('completed', 'cancelled'))) {
		display_error(_('Recall items cannot be updated after the campaign is completed or cancelled.'));
	} elseif ($cust_id) {
		$count = mark_customer_notified($campaign_id, $cust_id,
			_('Marked notified from recall view'));
		display_notification(sprintf(_('Customer notification recorded for %d items. No message was sent.'), $count));
		$campaign = get_recall_campaign($campaign_id);
	}
	$Ajax->activate('_page_body');
}

// Handle Execute Recall from view page
if (isset($_POST['execute_recall_view'])) {
	$result_exec = execute_recall_campaign($campaign_id, get_post('preview_signature'));
	if (isset($result_exec['error'])) {
		display_error($result_exec['error']);
	} else {
		display_notification(sprintf(
			_('Recall executed: %d serials added, %d serials flagged recalled, %d batches added.'),
			$result_exec['serials_added'],
			$result_exec['serials_quarantined'],
			$result_exec['batches_added']
		));
	}
	$campaign = get_recall_campaign($campaign_id);
	$Ajax->activate('_page_body');
}

// Handle Status Change from view page using find_submit pattern
$view_status_map = array(
	'view_activate_'  => 'active',
	'view_progress_'  => 'in_progress',
	'view_complete_'  => 'completed',
	'view_cancel_'    => 'cancelled',
);
foreach ($view_status_map as $prefix => $target_status) {
	if (find_submit($prefix) != -1) {
		$status_result = update_recall_campaign_status($campaign_id, $target_status);
		if ($status_result === true)
			display_notification(sprintf(_('Campaign status changed to %s.'),
				get_recall_campaign_status_label($target_status)));
		else
			display_error($status_result);
		$campaign = get_recall_campaign($campaign_id);
		$Ajax->activate('_page_body');
		break;
	}
}

// Request outcomes for approval. A row without its own choice takes the choice made for its group.
if (isset($_POST['request_outcomes'])) {
	$outcomes = array();
	$items = get_recall_items($campaign_id);
	$pending_outcomes = RecallOutcomes::pending();
	while ($item = db_fetch($items)) {
		$choices = RecallOutcomes::choices($item);
		if (!$choices || isset($pending_outcomes[(int)$item['id']]))
			continue;
		$outcome = get_post('outcome_' . $item['id']);
		if (!$outcome)
			$outcome = get_post('outcome_all_' . RecallOutcomes::position($item));
		if ($outcome)
			$outcomes[(int)$item['id']] = $outcome;
	}
	$request_result = RecallOutcomes::submit($campaign_id, $outcomes, get_post('outcome_reason'));
	if ($request_result === true) {
		display_notification(sprintf(_('Outcomes sent for approval: %d.'), count($outcomes)));
		foreach (array_keys($_POST) as $field)
			if (strpos($field, 'outcome_') === 0)
				unset($_POST[$field]);
	} else
		display_error($request_result);
	$Ajax->activate('_page_body');
}

// Get comprehensive progress data
$progress = get_recall_campaign_progress($campaign_id);

// Print CSS
echo '<style>
@media print {
	.noprint { display:none !important; }
	body { font-size:11pt; }
}
.recall-header { margin:10px 0; }
.recall-header h2 { margin:0 0 5px 0; }
.recall-detail-table { border-collapse:collapse; margin:10px 0; }
.recall-detail-table td { padding:4px 15px 4px 0; vertical-align:top; }
.recall-detail-table .label { font-weight:600; white-space:nowrap; }
.recall-separator { border:0; border-top:2px solid #333; margin:15px 0; }
.recall-cards { display:flex; gap:10px; margin:15px 0; flex-wrap:wrap; }
.recall-card { flex:1; min-width:110px; padding:12px; border-radius:6px; text-align:center; }
.recall-card .value { font-size:22px; font-weight:bold; }
.recall-card .label { font-size:11px; margin-top:2px; }
.recall-progress-bar { background:#e9ecef; border-radius:4px; height:24px; overflow:hidden; margin:5px 0; }
.recall-progress-fill { height:100%; transition:width 0.3s; border-radius:4px; }
.recall-timeline { margin:15px 0; }
.recall-timeline-item { display:flex; gap:10px; padding:6px 0; border-bottom:1px solid #eee; }
.recall-timeline-item .date { min-width:100px; color:#666; font-size:12px; }
.recall-timeline-item .action { font-weight:600; }
.recall-timeline-item .detail { color:#666; }
</style>';

// Action buttons
echo '<div class="noprint" style="text-align:center;margin:10px 0;">';
echo '<button type="button" onclick="window.print();" style="padding:6px 15px;cursor:pointer;">'
	. '<i class="fa fa-print"></i> ' . _('Print') . '</button>';
echo '&nbsp;&nbsp;';
echo '<a href="' . $path_to_root . '/inventory/manage/recall_campaigns.php" '
	. 'style="padding:6px 15px;text-decoration:none;background:#6c757d;color:#fff;border-radius:4px;">'
	. '<i class="fa fa-arrow-left"></i> ' . _('Back to Campaigns') . '</a>';
echo '&nbsp;&nbsp;';
echo '<a href="' . $path_to_root . '/reporting/rep312.php?campaign_id=' . $campaign_id . '&PARAM_5=1&PARAM_6=0" target="_blank" '
	. 'style="padding:6px 15px;text-decoration:none;background:#007bff;color:#fff;border-radius:4px;">'
	. '<i class="fa fa-file-pdf-o"></i> ' . _('PDF Report') . '</a>';
echo '</div>';

// Campaign Action buttons (Execute Recall, Change Status)
if (!in_array($campaign['status'], array('completed', 'cancelled'))) {
	echo '<div class="noprint" style="text-align:center;margin:10px 0;padding:10px;background:#f8f9fa;border-radius:6px;">';

	start_form(false, $_SERVER['PHP_SELF'] . '?id=' . $campaign_id);
	hidden('id', $campaign_id);

	// Preview of the affected goods, and Execute Recall below it
	if (can_execute_recall_campaign($campaign_id) === true) {
		$preview = preview_recall_campaign($campaign_id);
		echo '<div id="recall-preview"><h3>' . _('Goods This Recall Would Affect') . '</h3>';
		if ($preview['error'] !== '')
			display_warning($preview['error']);
		elseif (!$preview['serials'] && !$preview['batches'])
			display_note(_('No serial or batch numbers match the scope of this recall.'));
		else {
			$labels = get_serial_statuses() + array('active' => _('Active'), 'consumed' => _('Consumed'));
			start_table(TABLESTYLE);
			table_header(array(_('Type'), _('Number'), _('Status'), _('Location'), _('Customer'), _('Manufacturing Date')));
			$k = 0;
			foreach (array_merge(array_slice($preview['serials'], 0, 50), array_slice($preview['batches'], 0, 50)) as $row) {
				alt_table_row_color($k);
				label_cell(isset($row['serial_no']) ? _('Serial') : _('Batch'));
				label_cell(isset($row['serial_no']) ? $row['serial_no'] : $row['batch_no'] . ' (ID ' . (int)$row['id'] . ')');
				label_cell(isset($labels[$row['status']]) ? $labels[$row['status']] : $row['status']);
				label_cell(!empty($row['loc_code']) ? $row['loc_code'] : '-');
				label_cell(!empty($row['customer_name']) ? $row['customer_name'] : '-');
				label_cell($row['manufacturing_date'] ? sql2date($row['manufacturing_date']) : '-');
				end_row();
			}
			end_table();
			echo '<p>' . sprintf(_('Serial numbers: %d. Batches: %d. At most 50 of each are listed.'), count($preview['serials']), count($preview['batches'])) . '</p>';
			hidden('preview_signature', $preview['signature']);
			submit('execute_recall_view', _('Execute Recall'), true, _('Recall the goods shown above'), 'fa-bolt');
			echo '&nbsp;';
		}
		if ($preview['undated_serials'] || $preview['undated_batches'])
			display_warning(sprintf(_('Left out because they have no manufacturing date: %d serial numbers and %d batches. Add the dates, or recall them by number.'),
				$preview['undated_serials'], $preview['undated_batches']));
		echo '</div>';
	}

	// Status change buttons
	$status_transitions = array(
		'draft'       => array(array('view_activate_', _('Active'), 'fa-play')),
		'active'      => array(
			array('view_progress_', _('In Progress'), 'fa-arrow-right'),
			array('view_cancel_', _('Cancel'), 'fa-times'),
		),
		'in_progress' => array(
			array('view_complete_', _('Completed'), 'fa-check'),
			array('view_cancel_', _('Cancel'), 'fa-times'),
		),
	);
	if (isset($status_transitions[$campaign['status']])) {
		foreach ($status_transitions[$campaign['status']] as $tr) {
			submit($tr[0] . $campaign_id, $tr[1], true,
				sprintf(_('Change status to %s'), $tr[1]), $tr[2]);
			echo '&nbsp;';
		}
	}

	end_form();
	echo '</div>';
}

// Company header
$company = get_company_prefs();

echo '<div class="recall-header" style="text-align:center;">';
echo '<h2>' . htmlspecialchars($company['coy_name'], ENT_QUOTES, 'UTF-8', false) . '</h2>';
echo '<h3>' . _('Recall Campaign Report') . '</h3>';
echo '<p style="font-size:14px;font-weight:600;">'
	. htmlspecialchars($campaign['reference'], ENT_QUOTES, 'UTF-8', false) . ' &mdash; '
	. recall_campaign_status_badge($campaign['status'])
	. ' ' . recall_severity_badge($campaign['severity']) . '</p>';
echo '</div>';

echo '<hr class="recall-separator">';

// =====================================================================
// Section 1: Campaign Details
// =====================================================================
echo '<h3>' . _('Campaign Details') . '</h3>';

echo '<table class="recall-detail-table">';
echo '<tr><td class="label">' . _('Reference') . ':</td><td>' . htmlspecialchars($campaign['reference'], ENT_QUOTES, 'UTF-8', false) . '</td>';
echo '<td class="label">' . _('Title') . ':</td><td>' . htmlspecialchars($campaign['title'], ENT_QUOTES, 'UTF-8', false) . '</td></tr>';

echo '<tr><td class="label">' . _('Item') . ':</td><td>' . htmlspecialchars($campaign['item_description'], ENT_QUOTES, 'UTF-8', false) . ' (' . htmlspecialchars($campaign['stock_id'], ENT_QUOTES, 'UTF-8', false) . ')</td>';
$recall_types = get_recall_types();
echo '<td class="label">' . _('Recall Type') . ':</td><td>' . htmlspecialchars(isset($recall_types[$campaign['recall_type']]) ? $recall_types[$campaign['recall_type']] : $campaign['recall_type'], ENT_QUOTES, 'UTF-8', false) . '</td></tr>';

echo '<tr><td class="label">' . _('Severity') . ':</td><td>' . recall_severity_badge($campaign['severity']) . '</td>';
echo '<td class="label">' . _('Status') . ':</td><td>' . recall_campaign_status_badge($campaign['status']) . '</td></tr>';

echo '<tr><td class="label">' . _('Start Date') . ':</td><td>' . sql2date($campaign['start_date']) . '</td>';
echo '<td class="label">' . _('End Date') . ':</td><td>' . ($campaign['end_date'] ? sql2date($campaign['end_date']) : '&mdash;') . '</td></tr>';

if ($campaign['affected_batch_ids']) {
	echo '<tr><td class="label">' . _('Affected Batch IDs') . ':</td><td colspan="3">' . htmlspecialchars($campaign['affected_batch_ids'], ENT_QUOTES, 'UTF-8', false) . '</td></tr>';
}
if ($campaign['affected_serial_from']) {
	echo '<tr><td class="label">' . _('Serial Range') . ':</td><td colspan="3">' . htmlspecialchars($campaign['affected_serial_from'], ENT_QUOTES, 'UTF-8', false) . ' &mdash; ' . htmlspecialchars($campaign['affected_serial_to'], ENT_QUOTES, 'UTF-8', false) . '</td></tr>';
}
if ($campaign['affected_date_from'] || $campaign['affected_date_to']) {
	echo '<tr><td class="label">' . _('Mfg Date Range') . ':</td><td colspan="3">'
		. ($campaign['affected_date_from'] ? sql2date($campaign['affected_date_from']) : _('any'))
		. ' &mdash; ' . ($campaign['affected_date_to'] ? sql2date($campaign['affected_date_to']) : _('any'))
		. '</td></tr>';
}
if ($campaign['regulatory_reference']) {
	echo '<tr><td class="label">' . _('Regulatory Reference') . ':</td><td colspan="3">' . htmlspecialchars($campaign['regulatory_reference'], ENT_QUOTES, 'UTF-8', false) . '</td></tr>';
}
if ($campaign['resolution']) {
	echo '<tr><td class="label">' . _('Resolution Approach') . ':</td><td colspan="3">' . htmlspecialchars($campaign['resolution'], ENT_QUOTES, 'UTF-8', false) . '</td></tr>';
}
if ($campaign['description']) {
	echo '<tr><td class="label">' . _('Description') . ':</td><td colspan="3">' . nl2br(htmlspecialchars($campaign['description'], ENT_QUOTES, 'UTF-8', false)) . '</td></tr>';
}
if ($campaign['notes']) {
	echo '<tr><td class="label">' . _('Notes') . ':</td><td colspan="3">' . nl2br(htmlspecialchars($campaign['notes'], ENT_QUOTES, 'UTF-8', false)) . '</td></tr>';
}

echo '<tr><td class="label">' . _('Created') . ':</td><td colspan="3">'
	. sql2date($campaign['created_at']) . ' ' . _('by') . ' ' . htmlspecialchars($campaign['created_by_name'], ENT_QUOTES, 'UTF-8', false)
	. '</td></tr>';
echo '</table>';

echo '<hr class="recall-separator">';

// =====================================================================
// Section 2: Progress Dashboard
// =====================================================================
echo '<h3>' . _('Progress Summary') . '</h3>';

// Summary cards
echo '<div class="recall-cards">';

$cards = array(
	array('label' => _('Total Affected'),     'value' => $progress['total'],          'color' => '#6c757d'),
	array('label' => _('Identified'),          'value' => $progress['identified'],     'color' => '#6c757d'),
	array('label' => _('Notified'),            'value' => $progress['notified'],       'color' => '#17a2b8'),
	array('label' => _('Returned'),            'value' => $progress['returned'],       'color' => '#ffc107'),
	array('label' => _('Resolved'),            'value' => $progress['resolved'],       'color' => '#28a745'),
	array('label' => _('Unreachable'),         'value' => $progress['unreachable'],    'color' => '#dc3545'),
);

foreach ($cards as $card) {
	echo '<div class="recall-card" style="background-color:' . $card['color'] . '15;border:1px solid ' . $card['color'] . '40;">';
	echo '<div class="value" style="color:' . $card['color'] . ';">' . $card['value'] . '</div>';
	echo '<div class="label" style="color:' . $card['color'] . ';">' . $card['label'] . '</div>';
	echo '</div>';
}

echo '</div>';

// Recovery progress bar
echo '<div style="margin:15px 0;">';
echo '<div style="font-size:13px;font-weight:600;margin-bottom:5px;">'
	. sprintf(_('Recovery Progress: %s%%'), $progress['pct_recovered']) . '</div>';
echo '<div class="recall-progress-bar">';
echo '<div class="recall-progress-fill" style="background:#28a745;width:' . $progress['pct_recovered'] . '%;"></div>';
echo '</div>';
echo '</div>';

// Notification progress bar
echo '<div style="margin:15px 0;">';
echo '<div style="font-size:13px;font-weight:600;margin-bottom:5px;">'
	. sprintf(_('Notification Progress: %s%%'), $progress['pct_notified']) . '</div>';
echo '<div class="recall-progress-bar">';
echo '<div class="recall-progress-fill" style="background:#17a2b8;width:' . $progress['pct_notified'] . '%;"></div>';
echo '</div>';
echo '</div>';

// Customer stats
if ($progress['customers_total'] > 0) {
	echo '<div style="margin:10px 0;padding:10px;background:#f8f9fa;border-radius:6px;">';
	echo '<strong>' . _('Customer Impact') . ':</strong> ';
	echo sprintf(_('%d total customers, %d notified, %d pending notification'),
		$progress['customers_total'], $progress['customers_notified'], $progress['customers_pending']);
	echo '</div>';
}

echo '<hr class="recall-separator">';

// =====================================================================
// Section 3: Batch Actions (noprint)
// =====================================================================
if (!in_array($campaign['status'], array('completed', 'cancelled')) && $progress['items_to_notify'] > 0) {
	echo '<div class="noprint">';
	echo '<h3>' . _('Batch Actions') . '</h3>';
	display_note(_('Tell the customers first, then record it here. The ERP does not send a message.'), 0, 1);

	start_form(false, $_SERVER['PHP_SELF'] . '?id=' . $campaign_id);
	hidden('id', $campaign_id);

	echo '<div style="display:flex;gap:10px;flex-wrap:wrap;margin-bottom:15px;">';

	echo '<div>';
	submit('batch_mark_notified', sprintf(_('Record All Customers as Notified (%d items)'),
		$progress['items_to_notify']), true, '', 'fa-bell');
	echo '</div>';

	echo '</div>';

	end_form();
	echo '</div>';
}

// =====================================================================
// Section 4: Customer Notification List
// =====================================================================
$customers = get_recall_customer_notification_list($campaign_id);

if (!empty($customers)) {
	echo '<h3>' . _('Customer Notification List') . '</h3>';

	start_table(TABLESTYLE, "width='100%'");
	$th = array(_('#'), _('Customer'), _('Ref'), _('Serials'), _('Batches'),
		_('Total Items'), _('First Notified'), _('Status'), '');
	table_header($th);

	$k = 0;
	foreach ($customers as $cust) {
		alt_table_row_color($k);

		label_cell($cust['customer_id']);
		label_cell(htmlspecialchars($cust['customer_name'], ENT_QUOTES, 'UTF-8', false));
		label_cell(htmlspecialchars($cust['debtor_ref'], ENT_QUOTES, 'UTF-8', false));

		// Truncate long serial/batch lists
		$serial_display = $cust['serial_numbers'] ? $cust['serial_numbers'] : '&mdash;';
		if (strlen($serial_display) > 60)
			$serial_display = substr($serial_display, 0, 57) . '...';
		label_cell($cust['serial_numbers'] ? htmlspecialchars($serial_display, ENT_QUOTES, 'UTF-8', false) : $serial_display);

		$batch_display = $cust['batch_numbers'] ? $cust['batch_numbers'] : '&mdash;';
		if (strlen($batch_display) > 40)
			$batch_display = substr($batch_display, 0, 37) . '...';
		label_cell($cust['batch_numbers'] ? htmlspecialchars($batch_display, ENT_QUOTES, 'UTF-8', false) : $batch_display);

		label_cell($cust['total_items'], "align='right'");
		label_cell($cust['first_notified'] ? sql2date($cust['first_notified']) : '&mdash;');

		// Status
		if ($cust['has_resolved'])
			label_cell('<span style="color:#28a745;font-weight:600;">' . _('Resolved') . '</span>');
		elseif ($cust['first_notified'])
			label_cell('<span style="color:#17a2b8;font-weight:600;">' . _('Notified') . '</span>');
		else
			label_cell('<span style="color:#dc3545;font-weight:600;">' . _('Pending') . '</span>');

		// Action: mark as notified
		echo '<td class="noprint">';
		if ($cust['items_to_notify'] && !in_array($campaign['status'], array('completed', 'cancelled'))) {
			start_form(false, $_SERVER['PHP_SELF'] . '?id=' . $campaign_id);
			hidden('id', $campaign_id);
			hidden('notify_customer_id', $cust['customer_id']);
			submit('mark_customer_notified', _('Record as Notified'), true, _('Record that this customer was told. No message is sent.'), 'fa-bell');
			end_form();
		}
		echo '</td>';

		end_row();
	}

	end_table(1);
}

echo '<hr class="recall-separator">';

// =====================================================================
// Outcomes: every item needs one, approved by someone who did not run the recall
// =====================================================================
if (in_array($campaign['status'], array('active', 'in_progress'))) {
	$pending_outcomes = RecallOutcomes::pending();
	$undecided = array();
	$waiting = 0;
	$items = get_recall_items($campaign_id);
	while ($item = db_fetch($items)) {
		$choices = RecallOutcomes::choices($item);
		if (!$choices)
			continue;
		if (isset($pending_outcomes[(int)$item['id']]))
			$waiting++;
		else
			$undecided[] = array($item, $choices, RecallOutcomes::position($item));
	}
	if ($waiting)
		display_note(sprintf(_('Items waiting for approval of their outcome: %d.'), $waiting), 0, 1);
	if ($undecided) {
		echo '<div class="noprint"><h3>' . _('Outcomes') . '</h3>';
		display_note(_('Every item needs an approved outcome before the recall can close or be cancelled. Someone who did not run the recall approves it. Released goods go to quarantine for inspection.'), 0, 1);
		start_form(false, $_SERVER['PHP_SELF'] . '?id=' . $campaign_id);
		hidden('id', $campaign_id);
		$groups = array();
		foreach ($undecided as $row)
			$groups[$row[2]] = $row[1];
		$group_labels = array('site' => _('All goods on site:'), 'customer' => _('All goods with customers:'));
		start_table(TABLESTYLE2);
		foreach ($group_labels as $position => $label)
			if (isset($groups[$position]))
				array_selector_row($label, 'outcome_all_' . $position, null, array('' => _('Choose per item')) + $groups[$position]);
		textarea_row(_('Reason:'), 'outcome_reason', get_post('outcome_reason'), 60, 3);
		end_table(1);
		start_table(TABLESTYLE, "width='100%'");
		table_header(array(_('#'), _('Serial No'), _('Batch No'), _('Tracked State'), _('Customer'), _('Status'), _('Outcome')));
		$k = 0;
		foreach ($undecided as list($item, $choices)) {
			alt_table_row_color($k);
			label_cell($item['id']);
			label_cell(fmt_recall_serial_link($item));
			label_cell(fmt_recall_batch_link($item));
			label_cell(fmt_recall_tracked_state($item));
			label_cell(fmt_recall_customer_link($item));
			label_cell(recall_item_status_badge($item['status']));
			label_cell(array_selector('outcome_' . $item['id'], null, array('' => '') + $choices));
			end_row();
		}
		end_table(1);
		submit_center('request_outcomes', _('Request Approval'), true, _('Send the chosen outcomes for approval'), 'default');
		end_form();
		echo '</div>';
		echo '<hr class="recall-separator">';
	}
}

// =====================================================================
// Section 5: All Affected Items
// =====================================================================
echo '<h3>' . _('Affected Items Detail') . '</h3>';

$items_result = get_recall_items($campaign_id);

start_table(TABLESTYLE, "width='100%'");
$th = array(_('#'), _('Serial No'), _('Batch No'), _('Tracked State'), _('Customer'),
	_('Status'), _('Notified'), _('Returned'), _('Resolved'), _('Notes'));
table_header($th);

$k = 0;
$has_items = false;
while ($item = db_fetch($items_result)) {
	$has_items = true;
	alt_table_row_color($k);

	label_cell($item['id']);
	label_cell(fmt_recall_serial_link($item));
	label_cell(fmt_recall_batch_link($item));
	label_cell(fmt_recall_tracked_state($item));
	label_cell(fmt_recall_customer_link($item));
	label_cell(recall_item_status_badge($item['status']));
	label_cell($item['notification_date'] ? sql2date($item['notification_date']) : '&mdash;');
	label_cell($item['return_date'] ? sql2date($item['return_date']) : '&mdash;');
	label_cell($item['resolution_date'] ? sql2date($item['resolution_date']) : '&mdash;');
	label_cell($item['notes'] ? htmlspecialchars(html_entity_decode($item['notes'], ENT_QUOTES, 'UTF-8'), ENT_QUOTES, 'UTF-8', false) : '&mdash;');

	end_row();
}

if (!$has_items) {
	echo '<tr><td colspan="10" align="center">' . _('No affected items identified yet. Execute recall to identify affected items.') . '</td></tr>';
}

end_table(1);

echo '<hr class="recall-separator">';

// =====================================================================
// Section 6: Recall Timeline
// =====================================================================
$timeline = get_recall_campaign_timeline($campaign_id);

if (!empty($timeline)) {
	echo '<h3>' . _('Recall Timeline') . '</h3>';
	echo '<div class="recall-timeline">';

	foreach ($timeline as $event) {
		$event_color = '#6c757d';
		if ($event['type'] === 'notified') $event_color = '#17a2b8';
		elseif ($event['type'] === 'returned') $event_color = '#ffc107';
		elseif ($event['type'] === 'resolved') $event_color = '#28a745';
		elseif ($event['type'] === 'create') $event_color = '#007bff';

		echo '<div class="recall-timeline-item">';
		echo '<span class="date">' . ($event['date'] ? sql2date($event['date']) : '&mdash;') . '</span>';
		echo '<span class="action" style="color:' . $event_color . ';">' . htmlspecialchars($event['action'], ENT_QUOTES, 'UTF-8', false) . '</span>';
		echo '<span class="detail">' . htmlspecialchars($event['detail'], ENT_QUOTES, 'UTF-8', false) . '</span>';
		echo '</div>';
	}

	echo '</div>';
}

/**
 * Render recall serial number as a lifecycle drill-through.
 *
 * @param array $item Recall item row
 * @return string
 */
function fmt_recall_serial_link($item)
{
	global $path_to_root;
	if (empty($item['serial_id']) || empty($item['serial_no']))
		return '&mdash;';
	return "<a href='" . $path_to_root . "/inventory/inquiry/serial_lifecycle.php?serial_id="
		. (int)$item['serial_id'] . "'>" . htmlspecialchars($item['serial_no'], ENT_QUOTES, 'UTF-8', false) . "</a>";
}

/**
 * Render recall batch number as a lifecycle drill-through.
 *
 * @param array $item Recall item row
 * @return string
 */
function fmt_recall_batch_link($item)
{
	global $path_to_root;
	if (empty($item['batch_id']) || empty($item['batch_no']))
		return '&mdash;';
	return "<a href='" . $path_to_root . "/inventory/inquiry/batch_lifecycle.php?batch_id="
		. (int)$item['batch_id'] . "'>" . htmlspecialchars($item['batch_no'], ENT_QUOTES, 'UTF-8', false) . "</a>";
}

/**
 * Render customer name as a link to the customer equipment register.
 *
 * @param array $item Recall item row
 * @return string
 */
function fmt_recall_customer_link($item)
{
	global $path_to_root;
	if (empty($item['customer_id']) || empty($item['customer_name']))
		return '&mdash;';
	return "<a href='" . $path_to_root . "/inventory/inquiry/customer_equipment.php?customer_id="
		. (int)$item['customer_id'] . "'>" . htmlspecialchars($item['customer_name'], ENT_QUOTES, 'UTF-8', false) . "</a>";
}

/**
 * Render tracked lifecycle state alongside recall workflow state.
 *
 * @param array $item Recall item row
 * @return string
 */
function fmt_recall_tracked_state($item)
{
	if (!empty($item['serial_status'])) {
		$colors = array(
			'available' => '#17a2b8',
			'delivered' => '#6c757d',
			'in_repair' => '#fd7e14',
			'returned' => '#6610f2',
			'recalled' => '#dc3545',
			'quarantine' => '#343a40',
		);
		$status = $item['serial_status'];
		$color = isset($colors[$status]) ? $colors[$status] : '#6c757d';
		$label = ucfirst(str_replace('_', ' ', $status));
		return "<span style='background:" . $color . ";color:#fff;padding:2px 8px;border-radius:3px;font-size:11px;'>"
			. htmlspecialchars($label, ENT_QUOTES, 'UTF-8', false) . "</span>";
	}
	if (!empty($item['batch_id']))
		return "<span style='background:#adb5bd;color:#fff;padding:2px 8px;border-radius:3px;font-size:11px;'>"
			. _('Batch Match') . "</span>";
	return '&mdash;';
}

end_page();
