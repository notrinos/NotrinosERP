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
	NotrinosERP-1.0 Approval Workflow System
	Admin: Unified Approval Dashboard

	Displays a dashboard of pending approvals for the current user,
	with summary statistics, filterable lists, and quick approve/reject
	actions. Also shows the user's own submitted drafts.
***********************************************************************/
$page_security = 'SA_APPROVALDASHBOARD';
$path_to_root = '..';

include($path_to_root . '/includes/db_pager.inc');
$help_context = 'Approval System'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');

use Notrinos\Navigation\SessionEntryDraft;

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(900, 600);

include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/approval/db/approval_db.inc');
include_once($path_to_root . '/includes/approval/db/approval_rules_db.inc');
include_once($path_to_root . '/includes/approval/db/approval_history_db.inc');
include_once($path_to_root . '/includes/approval/ui/approval_timeline.inc');
include_once($path_to_root . '/includes/approval/ui/approval_badges.inc');
include_once($path_to_root . '/admin/db/approval_rules_setup_db.inc');
include_once($path_to_root . '/admin/db/approval_dashboard_db.inc');
include_once($path_to_root . '/includes/approval/approval_delegation.inc');
include_once($path_to_root . '/includes/approval/approval_escalation.inc');

// =====================================================
// Current user context
// =====================================================

$current_user_id = $_SESSION['wa_current_user']->user;
$current_role_id = $_SESSION['wa_current_user']->access;

$decision_comments = $_SESSION['approval_dashboard_comments'] ?? null;
$resume_decision = SessionEntryDraft::isResume($decision_comments);
$decision_actions = array('approve' => 'QuickApprove', 'reject' => 'QuickReject',
	'cancel' => 'CancelDraft', 'delegate' => 'DelegateDraft');

// A comment draft belongs to an actionable decision on the current level.
$can_draft_decision = static function ($draft, string $action) use ($current_user_id, $decision_actions): bool {
	if (!$draft || approval_draft_requires_native_reader($draft) || !isset($decision_actions[$action])
		|| (int)$draft['status'] !== APPROVAL_STATUS_PENDING)
		return false;
	if ($action === 'cancel')
		return (int)$draft['submitted_by'] === (int)$current_user_id;
	if (($action === 'approve' || $action === 'delegate') && !get_approval_workflow_service()->meetsMakerCheckerPolicy($draft))
		return false;
	return get_approval_workflow_service()->canActOnDraft((int)$draft['id']);
};

if (isset($_SERVER['HTTP_X_ENTRY_DRAFT'])) {
	$draft_id = get_post('action_draft_id');
	if (!is_string($draft_id))
		SessionEntryDraft::finish(400);
	SessionEntryDraft::requireSave($decision_comments, $page_security, $draft_id);
	$draft = get_approval_draft((int)$draft_id);
	if (!$can_draft_decision($draft, $decision_comments['action'])
		|| (int)$draft['current_level'] !== $decision_comments['level'])
		SessionEntryDraft::finish(409);
	$decision_comments['values'] = SessionEntryDraft::capture(array('action_comments'));
	++$decision_comments['revision'];
	$_SESSION['approval_dashboard_comments'] = $decision_comments;
	SessionEntryDraft::finish(204, $decision_comments['revision']);
}

SessionEntryDraft::loadAssets($path_to_root);
page(_($help_context = 'Approval Dashboard'), false, false, '', $js);

if ($resume_decision) {
	$draft = get_approval_draft((int)$decision_comments['record']);
	if ($can_draft_decision($draft, $decision_comments['action'])
		&& (int)$draft['current_level'] === $decision_comments['level']) {
		$_POST['action_draft_id'] = $decision_comments['record'];
		$_POST['action_type'] = $decision_comments['action'];
		$_POST['dashboard_tab'] = $decision_comments['tab'];
		$_POST = array_replace($_POST, $decision_comments['values']);
	} else {
		display_note(_('This decision is no longer available.'));
		unset($_SESSION['approval_dashboard_comments']);
	}
}

if (isset($_POST['CancelAction'])) {
	if (SessionEntryDraft::isCurrent($decision_comments))
		unset($_SESSION['approval_dashboard_comments']);
	$Ajax->activate('_page_body');
}

foreach ($decision_actions as $decision_type => $decision_submit) {
	if (!isset($_POST[$decision_submit], $_POST['_entry_draft_key']))
		continue;
	$draft_id = (int)get_post('action_draft_id');
	$draft = get_approval_draft($draft_id);
	if (!SessionEntryDraft::isCurrent($decision_comments) || (string)$draft_id !== $decision_comments['record']
		|| $decision_type !== $decision_comments['action'] || !$can_draft_decision($draft, $decision_type)
		|| (int)$draft['current_level'] !== $decision_comments['level']) {
		unset($_POST[$decision_submit]);
		display_error(_('This approval decision changed while the form was open. Reopen it before continuing.'));
	} else {
		// Restore the confirmation and comments if the native action reports an error.
		$_POST['action_type'] = $decision_type;
	}
}

// =====================================================
// Handle approval/rejection actions
// =====================================================

if (isset($_POST['QuickApprove'])) {
	$draft_id = (int)get_post('action_draft_id');
	$comments = get_post('action_comments', '');

	if ($draft_id > 0) {
		$approval_service = get_approval_workflow_service();
		$result = $approval_service->approve($draft_id, $comments);

		if ($result['status'] === 'error') {
			display_error($result['message']);
		} else {
			unset($_POST['action_type'], $_SESSION['approval_dashboard_comments']);
			display_notification($result['message']);
		}
		$Ajax->activate('_page_body');
	}
}

if (isset($_POST['QuickReject'])) {
	$draft_id = (int)get_post('action_draft_id');
	$comments = get_post('action_comments', '');

	if ($draft_id > 0) {
		$approval_service = get_approval_workflow_service();
		$result = $approval_service->reject($draft_id, $comments);

		if ($result['status'] === 'error') {
			display_error($result['message']);
		} else {
			unset($_POST['action_type'], $_SESSION['approval_dashboard_comments']);
			display_notification($result['message']);
		}
		$Ajax->activate('_page_body');
	}
}

if (isset($_POST['CancelDraft'])) {
	$draft_id = (int)get_post('action_draft_id');
	$comments = get_post('action_comments', '');

	if ($draft_id > 0) {
		$approval_service = get_approval_workflow_service();
		$result = $approval_service->cancel($draft_id, $comments);

		if ($result['status'] === 'error') {
			display_error($result['message']);
		} else {
			unset($_POST['action_type'], $_SESSION['approval_dashboard_comments']);
			display_notification($result['message']);
		}
		$Ajax->activate('_page_body');
	}
}

if (isset($_POST['DelegateDraft'])) {
	$draft_id = (int)get_post('action_draft_id');
	$delegate_to = (int)get_post('delegate_to_user');
	$reason = get_post('action_comments', '');

	if ($draft_id > 0 && $delegate_to > 0) {
		$result = get_approval_workflow_service()->delegate($draft_id, $delegate_to, $reason);

		if ($result['status'] === 'error') {
			display_error($result['message']);
		} else {
			unset($_POST['action_type'], $_SESSION['approval_dashboard_comments']);
			display_notification($result['message']);
		}
		$Ajax->activate('_page_body');
	} else {
		display_error(_('Please select a user to delegate to.'));
	}
}

// =====================================================
// Tab management
// =====================================================

if (!isset($_POST['dashboard_tab']))
	$_POST['dashboard_tab'] = 'pending';

if (isset($_POST['TabPending']))
	$_POST['dashboard_tab'] = 'pending';

if (isset($_POST['TabMySubmissions']))
	$_POST['dashboard_tab'] = 'my_submissions';

if (isset($_POST['TabActivity']))
	$_POST['dashboard_tab'] = 'activity';

$active_tab = get_post('dashboard_tab', 'pending');

// =====================================================
// db_pager column formatters
// =====================================================

/**
 * Format urgency indicator for pending items.
 *
 * @param array $row Grid row data
 * @return string    Urgency indicator HTML
 */
function dashboard_urgency_cell($row)
{
	return approval_urgency_indicator($row['submitted_date']);
}

/**
 * Generate view draft link for dashboard grid.
 *
 * @param array $row Grid row data
 * @return string    View link HTML
 */
function dashboard_view_link($row)
{
	return "<a href='approval_view_draft.php?draft_id=" . (int)$row['id'] . "'>" 
		. default_theme_icon('search')
		. _('View') . "</a>";
}

/**
 * Generate approve/reject action buttons for pending items.
 *
 * @param array $row Grid row data
 * @return string    Action buttons HTML
 */
function dashboard_action_buttons($row)
{
	if ((int)$row['status'] !== APPROVAL_STATUS_PENDING)
		return '-';

	$approve = get_approval_workflow_service()->meetsMakerCheckerPolicy($row)
		? button('ApproveRow' . $row['id'], _('Approve'), _('Approve this draft'), ICON_OK, 'process') . ' '
		: '';
	return ($approve === '' ? _('Your own request: another approver must approve it.') . ' ' : '')
		. $approve . button('RejectRow' . $row['id'], _('Reject'), _('Reject this draft'), ICON_CANCEL, 'cancel')
		. ($approve === '' ? '' : ' ')
		. ($approve === '' ? '' : button('DelegateRow' . $row['id'], _('Delegate'), _('Delegate this draft to another approver'), ICON_ALLOC, ''));
}

/**
 * Format escalation status indicator for pending items.
 *
 * @param array $row Grid row data
 * @return string    Escalation status badge HTML
 */
function dashboard_escalation_cell($row)
{
	$escalation = get_draft_escalation_status((int)$row['id']);
	if (!$escalation || $escalation['status'] === 'ok') {
		return "<span class='approval-escalation-badge is-ok'>" . _('OK') . "</span>";
	} elseif ($escalation['status'] === 'warning') {
		return "<span class='approval-escalation-badge is-warning'>"
			. sprintf(_('Due in %d days'), $escalation['days_remaining'])
			. "</span>";
	} elseif ($escalation['status'] === 'overdue') {
		return "<span class='approval-escalation-badge is-overdue'>"
			. approval_overdue_text($escalation['days_overdue'])
			. "</span>";
	}
	return '-';
}

/**
 * Generate cancel button for user's own pending submissions.
 *
 * @param array $row Grid row data
 * @return string    Cancel button HTML or '-'
 */
function dashboard_cancel_button($row)
{
	if ((int)$row['status'] !== APPROVAL_STATUS_PENDING)
		return '-';

	return button('CancelRow' . $row['id'], _('Cancel'), _('Cancel this submission'), ICON_CANCEL, 'cancel');
}

/**
 * Format reference as a clickable link to view the draft.
 *
 * @param array $row Grid row data
 * @return string    Reference link HTML
 */
function dashboard_reference_cell($row)
{
	$draft_ref = 'DRF-' . str_pad((int)$row['id'], 4, '0', STR_PAD_LEFT);

	return "<a href='approval_view_draft.php?draft_id=" . (int)$row['id'] . "'>" 
		. $draft_ref . "</a>";
}

// =====================================================
// Handle inline approve/reject from grid buttons
// =====================================================

$approve_id = find_submit('ApproveRow');
$reject_id = find_submit('RejectRow');
$cancel_id = find_submit('CancelRow');
$delegate_id = find_submit('DelegateRow');

if ($approve_id > 0 || $reject_id > 0 || $cancel_id > 0 || $delegate_id > 0) {
	if ($delegate_id > 0) {
		$action_draft_id = $delegate_id;
		$action_type = 'delegate';
	} else {
		$action_draft_id = $approve_id > 0 ? $approve_id : ($reject_id > 0 ? $reject_id : $cancel_id);
		$action_type = $approve_id > 0 ? 'approve' : ($reject_id > 0 ? 'reject' : 'cancel');
	}

	// Show confirmation dialog with comments field
	$_POST['action_draft_id'] = $action_draft_id;
	$_POST['action_type'] = $action_type;
	unset($_POST['action_comments'], $_POST['_entry_draft_key']);
	$Ajax->activate('_page_body');
}

// =====================================================
// Display page
// =====================================================

start_form();
hidden('dashboard_tab', $active_tab);

// --- Summary cards ---
$counts = get_approval_status_counts();
$my_pending_count = count_pending_approval_drafts($current_role_id, $current_user_id);
$counts['my_pending'] = $my_pending_count;

display_approval_summary_cards($counts);

// --- Action confirmation dialog ---
if (get_post('action_draft_id') > 0 && is_string(get_post('action_type')) && get_post('action_type') !== '') {
	$action_draft_id = (int)get_post('action_draft_id');
	$action_type = get_post('action_type');
	$action_draft = get_approval_draft($action_draft_id);
	if (approval_draft_requires_native_reader($action_draft)) {
		$action_draft=false;
		display_note(_('Native payroll details require the admitted payroll review.'));
	}

	if ($can_draft_decision($action_draft, $action_type)) {
		$action_label = $action_type === 'approve' ? _('Approve')
			: ($action_type === 'reject' ? _('Reject')
			: ($action_type === 'delegate' ? _('Delegate')
			: _('Cancel')));
		$action_theme_class = $action_type === 'approve' ? 'is-approve'
			: ($action_type === 'delegate' ? 'is-delegate' : 'is-danger');

		echo "<div class='approval-action-box " . $action_theme_class . "'>\n";
		$draft_ref = 'DRF-' . str_pad($action_draft_id, 4, '0', STR_PAD_LEFT);
		echo "<h3 class='approval-action-title'>"
			. sprintf(_('%s %s — %s'), $action_label, $draft_ref,
				htmlspecialchars($action_draft['workflow_name'], ENT_QUOTES, 'UTF-8'))
			. "</h3>\n";

		echo "<p>" . _('Draft #') . ": <strong>" . $draft_ref . "</strong>"
			. " | " . _('Amount') . ": <strong>" . number_format2($action_draft['amount'], user_price_dec()) . "</strong>"
			. " | " . _('Type') . ": <strong>" . get_trans_type_label((int)$action_draft['trans_type']) . "</strong>"
			. "</p>\n";

		$decision_comments = SessionEntryDraft::open($decision_comments, $resume_decision);
		$decision_comments['record'] = (string)$action_draft_id;
		$decision_comments['level'] = (int)$action_draft['current_level'];
		$decision_comments['action'] = $action_type;
		$decision_comments['tab'] = $active_tab;
		$_SESSION['approval_dashboard_comments'] = $decision_comments;
		SessionEntryDraft::start($decision_comments, array('action_draft_id', 'action_comments'), array());
		hidden('_entry_draft_key', $decision_comments['key']);
		hidden('action_draft_id', $action_draft_id);
		if (max($approve_id, $reject_id, $cancel_id, $delegate_id) > 0)
			set_focus('action_comments');

		start_table(TABLESTYLE2);

		if ($action_type === 'delegate') {
			// Show delegate-to user selector
			$delegate_options = get_eligible_delegates_for_draft($action_draft_id);
			if (empty($delegate_options)) {
				label_row(_('Delegate To') . ':', '<em>' . _('No eligible delegates found.') . '</em>');
			} else {
				echo "<tr><td class='label'>" . _('Delegate To') . ":</td><td>";
				echo array_selector('delegate_to_user', '', $delegate_options, array('spec_option' => _('Select a user'), 'spec_id' => ''));
				echo "</td></tr>\n";
			}
			textarea_row(_('Reason') . ':', 'action_comments', null, 50, 3);
		} else {
			textarea_row($action_label . ' ' . _('Comments') . ':', 'action_comments', null, 50, 3);
		}

		end_table(1);

		if ($action_type === 'approve') {
			submit_center_first('QuickApprove', _('Confirm Approve'), '', 'default');
			submit_center_last('CancelAction', _('Cancel'), '', 'cancel');
		} elseif ($action_type === 'reject') {
			submit_center_first('QuickReject', _('Confirm Reject'), '', 'default');
			submit_center_last('CancelAction', _('Cancel'), '', 'cancel');
		} elseif ($action_type === 'delegate') {
			if (!empty($delegate_options)) {
				submit_center_first('DelegateDraft', _('Confirm Delegate'), '', 'default');
				submit_center_last('CancelAction', _('Cancel'), '', 'cancel');
			} else {
				submit_center('CancelAction', _('Back'), '', 'cancel');
			}
		} else {
			submit_center_first('CancelDraft', _('Confirm Cancel'), '', 'default');
			submit_center_last('CancelAction', _('Cancel Action'), '', 'cancel');
		}

		echo "</div></div>\n";
	}
}

// --- Tab buttons ---
echo "<div class='approval-tabs'>\n";

$tabs = array(
	'pending'        => _('Pending Approvals'),
	'my_submissions' => _('My Submissions'),
	'activity'       => _('Recent Activity'),
);

foreach ($tabs as $tab_key => $tab_label) {
	$is_active = ($active_tab === $tab_key);
	$tab_class = $is_active ? 'approval-tab-button is-active' : 'approval-tab-button';
	$tab_current = $is_active ? " aria-current='true'" : '';

	$btn_name = 'Tab' . str_replace('_', '', ucwords($tab_key, '_'));
	echo "<input type='submit' class='{$tab_class}' name='{$btn_name}' value='".html_attribute_escape($tab_label)."'{$tab_current}>\n";
}

echo "</div>\n";
echo "<div class='approval-tab-content'>\n";

// --- Filter bar ---
start_table(TABLESTYLE_NOBORDER);
start_row();

$approvable_types = get_approvable_transaction_types();
$type_options = array('' => _('All Types'));
foreach ($approvable_types as $type_id => $type_label) {
	$type_options[$type_id] = $type_label;
}

filter_cell_open(_('Type:'));
echo array_selector('filter_trans_type', get_post('filter_trans_type'), $type_options,
	array('select_submit' => true));
filter_cell_close();

if ($active_tab !== 'activity') {
	date_cells(_('From:'), 'filter_from_date', '', null, 0, 0, 1001);
	date_cells(_('To:'), 'filter_to_date', '', null, 0, 0, 1001);
}

if ($active_tab === 'my_submissions') {
	$status_options = array(
		'-1' => _('All Statuses'),
		APPROVAL_STATUS_PENDING   => _('Pending'),
		APPROVAL_STATUS_APPROVED  => _('Approved'),
		APPROVAL_STATUS_REJECTED  => _('Rejected'),
		APPROVAL_STATUS_CANCELLED => _('Cancelled'),
	);

	filter_cell_open(_('Status:'));
	echo array_selector('filter_status', get_post('filter_status'), $status_options,
		array('select_submit' => true));
	filter_cell_close();
}

submit_cells('RefreshDashboard', _('Apply Filter'), '', _('Refresh the list'), 'default');

end_row();
end_table();

// Ensure subsequent content is outside the filter-group wrapper.
close_filter_group_if_open();

// --- Build filters array ---
$filters = array();
if (get_post('filter_trans_type') != '')
	$filters['trans_type'] = get_post('filter_trans_type');
if (get_post('filter_from_date') != '') {
	$filters['from_date'] = date2sql(get_post('filter_from_date'));
}
if (get_post('filter_to_date') != '') {
	$filters['to_date'] = date2sql(get_post('filter_to_date'));
}
if (get_post('filter_status') != '' && get_post('filter_status') != '-1') {
	$filters['status'] = get_post('filter_status');
}

// =====================================================
// Tab content
// =====================================================

if ($active_tab === 'pending') {
	// --- Pending Approvals tab ---
	$sql = get_sql_for_approval_dashboard($current_user_id, $current_role_id, $filters);

	$cols = array(
		_('Urgency') => array('insert' => true, 'fun' => 'dashboard_urgency_cell', 'align' => 'center'),
		_('Reference') => array('insert' => true, 'fun' => 'dashboard_reference_cell'),
		_('Type') => array('insert' => true, 'fun' => 'approval_list_trans_type_cell'),
		_('Workflow') => array('insert' => true, 'fun' => 'approval_list_workflow_cell'),
		_('Submitted By') => array('insert' => true, 'fun' => 'approval_list_submitter_cell'),
		_('Date') => array('insert' => true, 'fun' => 'approval_list_submitted_date_cell', 'ord' => ''),
		_('Amount') => array('insert' => true, 'fun' => 'approval_list_amount_cell', 'align' => 'right'),
		_('Level') => array('insert' => true, 'fun' => 'approval_list_level_cell', 'align' => 'center'),
		_('Escalation') => array('insert' => true, 'fun' => 'dashboard_escalation_cell', 'align' => 'center'),
		_('Summary') => array('insert' => true, 'fun' => 'approval_list_summary_cell'),
		_('Actions') => array('insert' => true, 'fun' => 'dashboard_action_buttons', 'align' => 'center'),
		_('View') => array('insert' => true, 'fun' => 'dashboard_view_link', 'align' => 'center'),
	);

	$table =& new_db_pager('pending_approvals', $sql, $cols);
	$table->width = '100%';

	display_db_pager($table);

	if ($my_pending_count == 0) {
		display_note(_('No pending approvals requiring your action.'), 1, 0);
	}

} elseif ($active_tab === 'my_submissions') {
	// --- My Submissions tab ---
	$sql = get_sql_for_my_submissions($current_user_id, $filters);

	$cols = array(
		_('Reference') => array('insert' => true, 'fun' => 'dashboard_reference_cell'),
		_('Type') => array('insert' => true, 'fun' => 'approval_list_trans_type_cell'),
		_('Workflow') => array('insert' => true, 'fun' => 'approval_list_workflow_cell'),
		_('Date') => array('insert' => true, 'fun' => 'approval_list_submitted_date_cell', 'ord' => ''),
		_('Amount') => array('insert' => true, 'fun' => 'approval_list_amount_cell', 'align' => 'right'),
		_('Status') => array('insert' => true, 'fun' => 'approval_list_status_cell', 'align' => 'center'),
		_('Level') => array('insert' => true, 'fun' => 'approval_list_level_cell', 'align' => 'center'),
		_('Completed') => array('insert' => true, 'fun' => 'approval_list_completed_date_cell'),
		_('Summary') => array('insert' => true, 'fun' => 'approval_list_summary_cell'),
		_('Cancel') => array('insert' => true, 'fun' => 'dashboard_cancel_button', 'align' => 'center'),
		_('View') => array('insert' => true, 'fun' => 'dashboard_view_link', 'align' => 'center'),
	);

	$table =& new_db_pager('my_submissions', $sql, $cols);
	$table->width = '100%';

	display_db_pager($table);

} elseif ($active_tab === 'activity') {
	// --- Recent Activity tab ---
	$recent = get_recent_approval_activity(50);

	echo "<table class='tablestyle approval-activity-table'>\n";
	echo "<tr>";
	echo "<th>" . _('Date/Time') . "</th>";
	echo "<th>" . _('Action') . "</th>";
	echo "<th>" . _('User') . "</th>";
	echo "<th>" . _('Workflow') . "</th>";
	echo "<th>" . _('Reference') . "</th>";
	echo "<th>" . _('Type') . "</th>";
	echo "<th>" . _('Summary') . "</th>";
	echo "</tr>\n";

	$row_index = 0;
	while ($action = db_fetch($recent)) {
		$row_class = ($row_index % 2 == 0) ? 'oddrow' : 'evenrow';
		$action_badge = format_approval_action_badge($action['action_type']);
		$user_name = $action['user_name'] ? htmlspecialchars($action['user_name'], ENT_QUOTES, 'UTF-8') : _('System');
		$workflow_name = $action['workflow_name'] ? htmlspecialchars($action['workflow_name'], ENT_QUOTES, 'UTF-8') : '-';
		$ref_link = $action['draft_id']
			? "<a href='approval_view_draft.php?draft_id=" . (int)$action['draft_id'] . "'>" 
				. 'DRF-' . str_pad((int)$action['draft_id'], 4, '0', STR_PAD_LEFT) . "</a>"
			: '-';
		$trans_type_label = $action['trans_type'] ? get_trans_type_label((int)$action['trans_type']) : '-';
		$summary = $action['summary'] ? htmlspecialchars($action['summary'], ENT_QUOTES, 'UTF-8') : '-';
		$action_date = sql2date($action['action_date']);
		$action_time = date('H:i', strtotime($action['action_date']));

		echo "<tr class='$row_class'>";
		echo "<td>{$action_date} {$action_time}</td>";
		echo "<td>{$action_badge}</td>";
		echo "<td>{$user_name}</td>";
		echo "<td>{$workflow_name}</td>";
		echo "<td>{$ref_link}</td>";
		echo "<td>{$trans_type_label}</td>";
		echo "<td>{$summary}</td>";
		echo "</tr>\n";

		$row_index++;
	}

	if ($row_index == 0) {
		echo "<tr><td colspan='7' align='center'>" . _('No recent approval activity.') . "</td></tr>\n";
	}

	echo "</table>\n";
}

echo "</div>\n"; // close tab content wrapper

end_form();
end_page();
