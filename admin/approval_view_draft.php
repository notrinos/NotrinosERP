<?php
/**********************************************************************
	NotrinosERP-1.0 Approval Workflow System
	Admin: Draft Detail Viewer

	Displays comprehensive details of a single approval draft, including:
	- Draft summary information (status, workflow, amounts)
	- Approval progress bar showing level completion
	- Full approval timeline/history
	- Approval level configuration for the workflow
	- Draft data (JSON decoded)
	- Action buttons (Approve/Reject) if user has permission

	Designed to open in a popup window from the dashboard or inquiry.

	Phase 3 of the Approval System Development Plan.
***********************************************************************/
$page_security = 'SA_APPROVALDASHBOARD';
$path_to_root = '..';

include_once($path_to_root . '/includes/session.inc');

$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(900, 600);

page(_($help_context = 'View Approval Draft'), true, false, '', $js);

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
include_once($path_to_root . '/includes/approval/approval_tracking_snapshot.inc');
include_once($path_to_root . '/includes/tracking/tracking_budget_availability.inc');

// =====================================================
// Get draft ID from request
// =====================================================

$draft_id = 0;
if (isset($_GET['draft_id']))
	$draft_id = (int)$_GET['draft_id'];
elseif (isset($_POST['draft_id']))
	$draft_id = (int)get_post('draft_id');

if ($draft_id <= 0) {
	display_error(_('No draft ID specified.'));
	end_page();
	exit;
}

// =====================================================
// Load draft data
// =====================================================

$draft = get_approval_draft_full($draft_id);

if (!$draft) {
	display_error(_('Draft not found.'));
	end_page();
	exit;
}

$current_user_id = $_SESSION['wa_current_user']->user;
$current_role_id = $_SESSION['wa_current_user']->access;

// Native details use only the purpose-admitted registered review renderer, never generic raw draft fields.
if (approval_draft_requires_native_reader($draft)) {
	header('Cache-Control: no-store, private, max-age=0');
	header('Pragma: no-cache');
	header('X-Content-Type-Options: nosniff');
	header('Referrer-Policy: no-referrer');
	if (!module_installed('hrm')) {
		display_notification(_('Native payroll review is unavailable for this request.'));
		end_page();
		exit;
	}
	include_once($path_to_root.'/hrm/includes/db/payroll_native_reader_db.inc');
	include_once($path_to_root.'/includes/approval/registrations/hrm_approval.inc');
	$native_error=null;$native_payload=pay_glb_001_native_approval_decode($draft,$native_error);
	if (!isset($_SERVER['REQUEST_METHOD']) || $_SERVER['REQUEST_METHOD']!=='GET' || $native_payload===false) display_notification(_('Native payroll review is unavailable for this request.'));
	else render_payroll_period_draft($native_payload);
	end_page();exit;
}

// =====================================================
// Handle approval/rejection actions
// =====================================================

if (isset($_POST['ApproveDraft'])) {
	$comments = get_post('approve_comments', '');
	$approval_service = get_approval_workflow_service();
	$result = $approval_service->approve($draft_id, $comments);

	if ($result['status'] === 'error') {
		display_error($result['message']);
	} else {
		display_notification($result['message']);
		// Reload draft after action
		$draft = get_approval_draft_full($draft_id);
	}
}

if (isset($_POST['RejectDraft'])) {
	$comments = get_post('reject_comments', '');
	$approval_service = get_approval_workflow_service();
	$result = $approval_service->reject($draft_id, $comments);

	if ($result['status'] === 'error') {
		display_error($result['message']);
	} else {
		display_notification($result['message']);
		$draft = get_approval_draft_full($draft_id);
	}
}

if (isset($_POST['CancelDraft'])) {
	$comments = get_post('cancel_comments', '');
	$approval_service = get_approval_workflow_service();
	$result = $approval_service->cancel($draft_id, $comments);

	if ($result['status'] === 'error') {
		display_error($result['message']);
	} else {
		display_notification($result['message']);
		$draft = get_approval_draft_full($draft_id);
	}
}

// =====================================================
// Display draft details
// =====================================================

start_form();
hidden('draft_id', $draft_id);

// --- Section 1: Draft Summary ---
echo "<h3 style='margin:12px 0 8px 0;'>"
	. default_theme_icon('file-text')
	. _('Draft Information') . "</h3>\n";

display_approval_summary_box($draft);

// --- Section 1b: Classification Snapshot (DIM-APR-001) ---
// Read-only review of the sealed approval classification. A legacy payload is shown as a visible
// compatibility outcome; no classification is recalculated on this page.
$snapshot_review = approval_dimension_snapshot_review($draft);
$ledger_draft = in_array((int)$draft['trans_type'], array(ST_JOURNAL, ST_BANKPAYMENT, ST_BANKDEPOSIT), true);
// Journals and bank entries keep the tracking values on their lines, which are listed below. A company without tracking
// has nothing to say here.
if (is_array($snapshot_review) && $snapshot_review['state'] !== 'not_governed'
	&& !($snapshot_review['state'] === 'legacy' && ($ledger_draft || !get_company_pref('use_dimension')))) {
	echo "<h3 style='margin:16px 0 8px 0;'>"
		. default_theme_icon('check-circle')
		. _('Classification Snapshot') . "</h3>\n";
	echo approval_dimension_snapshot_render_review($snapshot_review);
}

// --- Section 2: Approval Progress Bar ---
$level_rows = array();
$levels = get_approval_levels_with_roles($draft['workflow_id']);
while ($levels && ($level = db_fetch($levels)))
	$level_rows[(int)$level['level']] = $level;
$level_steps = array('approve' => array(), 'escalate' => array());
$level_history = get_approval_history($draft_id);
$took_part = (int)$draft['submitted_by'] === (int)$current_user_id; // Sent it, decided about it or can decide now.
while ($level_history && ($step = db_fetch($level_history))) {
	$took_part = $took_part || (int)$step['user_id'] === (int)$current_user_id;
	if (isset($level_steps[$step['action_type']]))
		$level_steps[$step['action_type']][] = (int)$step['level'];
}
$took_part = $took_part || get_approval_workflow_service()->canActOnDraft($draft_id);
$level_states = approval_level_states($draft, array_keys($level_rows), $level_steps['approve'], $level_steps['escalate']);
$applicable_levels = get_applicable_approval_levels($draft);
foreach ($level_states as $level_no => $level_state)
	if ($level_state === 'waiting' && !in_array($level_no, $applicable_levels, true))
		$level_states[$level_no] = 'skipped'; // Its conditions do not match this request.
if ($level_states) {
	echo "<h3 style='margin:16px 0 8px 0;'>"
		. default_theme_icon('list-check')
		. _('Approval Progress') . "</h3>\n";

	display_approval_progress_bar($level_states);
}

// --- Section 2b: Escalation Status ---
if ((int)$draft['status'] === APPROVAL_STATUS_PENDING) {
	$escalation_status = get_draft_escalation_status($draft_id);
	if ($escalation_status) {
		echo "<h3 style='margin:16px 0 8px 0;'>"
			. default_theme_icon('alert-triangle')
			. _('Escalation Status') . "</h3>\n";

		$esc_color = '#28a745';
		$esc_icon = 'check-circle';
		$esc_label = _('OK — No Escalation Risk');
		if ($escalation_status['status'] === 'warning') {
			$esc_color = '#ffc107';
			$esc_icon = 'alert-triangle';
			$esc_label = sprintf(_('Warning — Escalation in %d day(s)'), $escalation_status['days_remaining']);
		} elseif ($escalation_status['status'] === 'overdue') {
			$esc_color = '#dc3545';
			$esc_icon = 'x-circle';
			$esc_label = $escalation_status['days_overdue'] > 0
				? sprintf(_('Overdue — Past escalation deadline by %d day(s)'), $escalation_status['days_overdue']) : approval_overdue_text(0);
		} elseif ($escalation_status['status'] === 'no_escalation') {
			$esc_color = '#6c757d';
			$esc_icon = 'minus-circle';
			$esc_label = _('No escalation configured for this level');
		}

		echo "<div style='border-left:4px solid {$esc_color};padding:8px 16px;margin:8px 0;background:#f8f9fa;border-radius:0 6px 6px 0;'>\n";
		echo default_theme_icon($esc_icon);
		echo "<strong style='color:{$esc_color};'>" . $esc_label . "</strong>";
		if (isset($escalation_status['escalation_days']) && $escalation_status['escalation_days'] > 0) {
			echo " <span style='color:#6c757d;margin-left:12px;'>(" . sprintf(_('Escalation after %d days'), $escalation_status['escalation_days']) . ")</span>";
		}
		echo "</div>\n";
	}
}

// --- Section 2c: Delegation Info ---
$delegation_history = get_draft_delegation_history($draft_id);
if (!empty($delegation_history)) {
	echo "<h3 style='margin:16px 0 8px 0;'>"
		. default_theme_icon('share')
		. _('Delegation History') . "</h3>\n";

	echo "<table class='tablestyle' style='width:100%;'>\n";
	echo "<tr>";
	echo "<th>" . _('Delegated From') . "</th>";
	echo "<th>" . _('Delegated To') . "</th>";
	echo "<th>" . _('Reason') . "</th>";
	echo "<th>" . _('Date') . "</th>";
	echo "</tr>\n";

	$row_index = 0;
	foreach ($delegation_history as $deleg) {
		$row_class = ($row_index % 2 == 0) ? 'oddrow' : 'evenrow';
		echo "<tr class='$row_class'>";
		echo "<td>" . htmlspecialchars($deleg['from_name'], ENT_QUOTES, 'UTF-8', false) . "</td>";
		echo "<td>" . htmlspecialchars($deleg['to_name'], ENT_QUOTES, 'UTF-8', false) . "</td>";
		echo "<td>" . htmlspecialchars($deleg['reason'], ENT_QUOTES, 'UTF-8', false) . "</td>";
		echo "<td>" . sql2date($deleg['delegated_date']) . "</td>";
		echo "</tr>\n";
		$row_index++;
	}

	echo "</table>\n";
}

// --- Section 3: Approval Levels Configuration ---
echo "<h3 style='margin:16px 0 8px 0;'>"
	. default_theme_icon('layers')
	. _('Workflow Levels') . "</h3>\n";

if ($level_rows) {
	echo "<table class='tablestyle' style='width:100%;'>\n";
	echo "<tr>";
	echo "<th>" . _('Level') . "</th>";
	echo "<th>" . _('Approver Role') . "</th>";
	echo "<th>" . _('Min Approvers') . "</th>";
	echo "<th>" . _('Auto-Approve Threshold') . "</th>";
	echo "<th>" . _('Status') . "</th>";
	echo "</tr>\n";

	$row_index = 0;
	foreach ($level_rows as $level_num => $level) {
		$row_class = ($row_index % 2 == 0) ? 'oddrow' : 'evenrow';
		list($state_label, , , $state_icon) = approval_level_state_style($level_states[$level_num]);
		$level_status = default_theme_icon($state_icon) . ' ' . $state_label;

		$role_name = $level['role_name']
			? htmlspecialchars($level['role_name'] . ' - ' . $level['role_description'], ENT_QUOTES, 'UTF-8', false)
			: _('Unknown Role');
		$threshold = (float)$level['amount_threshold'] > 0
			? number_format2($level['amount_threshold'], user_price_dec())
			: '-';

		echo "<tr class='$row_class'>";
		echo "<td align='center'><strong>" . _('Level') . " $level_num</strong></td>";
		echo "<td>$role_name</td>";
		echo "<td align='center'>" . (int)$level['min_approvers'] . "</td>";
		echo "<td align='right'>$threshold</td>";
		echo "<td align='center'>$level_status</td>";
		echo "</tr>\n";

		$row_index++;
	}

	echo "</table>\n";
} else {
	display_note(_('No approval levels configured for this workflow.'));
}

// --- Section 4: Approval Timeline ---
echo "<h3 style='margin:16px 0 8px 0;'>"
	. default_theme_icon('history')
	. _('Approval History') . "</h3>\n";

display_approval_timeline($draft_id, true);

// --- Section 5: Draft Data Preview ---
echo "<h3 style='margin:16px 0 8px 0;'>"
	. default_theme_icon('database')
	. _('Transaction Details') . "</h3>\n";

$draft_data = null;
$raw_draft_data = $draft['draft_data'];
// These documents keep more than the approver needs, so each has a view of its own.
$readable_types = array(ST_CUSTDELIVERY, ST_SALESINVOICE, ST_SUPPINVOICE, ST_SALESQUOTE, ST_CUSTCREDIT, ST_CUSTPAYMENT, ST_SUPPCREDIT, ST_SUPPAYMENT, ST_SUPPRECEIVE, ST_MANUISSUE, ST_MANURECEIVE, ST_PAYSLIP);
$agreement_reviews = array(
    ST_PURCHAGREEMENT=>array('schema'=>'purchase_agreement_schema','security'=>'SA_PURCHAGREEMENT'),
    ST_SALESAGREEMENT=>array('schema'=>'sales_agreement_schema','security'=>'SA_SALESAGREEMENT'));
$agreement_review = isset($agreement_reviews[(int)$draft['trans_type']]) ? $agreement_reviews[(int)$draft['trans_type']] : null;
if ($raw_draft_data)
	$draft_data = get_approval_workflow_service()->decodeStoredDraftData($raw_draft_data);
if (\Notrinos\Core\OrderChange::isChange($draft_data)) {
	if (\Notrinos\Core\OrderChange::isAllowed((int)$draft['trans_type'], 'view'))
		echo \Notrinos\Core\OrderChange::view($draft_data), call_user_func(ApprovalWorkflow::getTypeConfig((int)$draft['trans_type'])['draft_renderer'], $draft_data);
	else
		display_note(_('The change of this order cannot be shown to this role.'));
} elseif ((int)$draft['trans_type'] === ST_SALESORDER && is_array($draft_data) && isset($draft_data['native_sales_order'])) {
    if($_SESSION['wa_current_user']->can_access('SA_SALESORDER'))echo render_native_sales_order_draft($draft_data);
    else display_note(_('Sales order review is unavailable for this role.'));
} elseif ((int)$draft['trans_type'] === ST_SALESORDER && is_array($draft_data) && isset($draft_data['agreement_conversion'])) {
    if ($_SESSION['wa_current_user']->can_access('SA_SALESORDER') && $_SESSION['wa_current_user']->can_access('SA_SALESAGREEMENT'))
        echo render_agreement_sales_order_draft($draft_data);
    else display_note(_('Sales agreement order review is unavailable for this role.'));
} elseif (in_array((int)$draft['trans_type'], $readable_types, true) && is_array($draft_data)) {
	$config = ApprovalWorkflow::getTypeConfig((int)$draft['trans_type']);
	echo call_user_func($config['draft_renderer'], \Notrinos\Core\WaitingDocument::restoreDates($draft_data));
} elseif (in_array((int)$draft['trans_type'], array(ST_RECALL_OUTCOME, ST_WH_SCRAP), true) && is_array($draft_data)) {
	// A recall request lists each item with its outcome. A scrap request names the site, the bins, the lot and the serial number.
	$config = ApprovalWorkflow::getTypeConfig((int)$draft['trans_type']);
	echo call_user_func($config['draft_renderer'], $draft_data);
} elseif ($agreement_review !== null && is_array($draft_data)
	&& isset($draft_data[$agreement_review['schema']]) && $draft_data[$agreement_review['schema']] === 'native-v1') {
	$config = ApprovalWorkflow::getTypeConfig((int)$draft['trans_type']);
	if ($_SESSION['wa_current_user']->can_access($agreement_review['security']) && $config
		&& isset($config['draft_renderer']) && is_callable($config['draft_renderer']))
		echo call_user_func($config['draft_renderer'],$draft_data);
	else
		display_note(_('Purchase agreement review is unavailable for this role.'));
} elseif ($ledger_draft && is_array($draft_data) && !empty($draft_data['gl_items'])) {
	// The approver decides about accounts and amounts, so the request lists every ledger line.
	$config = ApprovalWorkflow::getTypeConfig((int)$draft['trans_type']);
	echo call_user_func($config['draft_renderer'], $draft_data);
} elseif ($draft_data && is_array($draft_data)) {
	// Friendly labels map
	$field_labels = array(
		'customer_name'     => _('Customer'),
		'customer_id'       => _('Customer ID'),
		'customer_currency' => _('Currency'),
		'document_date'     => _('Document Date'),
		'due_date'          => _('Due Date'),
		'reference'         => _('Reference'),
		'comments'          => _('Comments'),
		'Comments'          => _('Comments'),
		'location_name'     => _('Location'),
		'deliver_to'        => _('Deliver To'),
		'delivery_address'  => _('Delivery Address'),
		'phone'             => _('Phone'),
		'email'             => _('Email'),
		'freight_cost'      => _('Freight Cost'),
		'tax_included'      => _('Tax Included'),
		'credit'            => _('Credit Limit'),
		'ex_rate'           => _('Exchange Rate'),
		'ship_via'          => _('Shipping Method'),
		'salesman'          => _('Salesman'),
		'branch'            => _('Branch'),
		'prepaid'           => _('Prepaid'),
		'prep_amount'       => _('Prepaid Amount'),
		'supplier_name'     => _('Supplier'),
		'supplier_id'       => _('Supplier ID'),
		'supp_ref'          => _('Supplier Reference'),
		'requisition_no'    => _('Requisition No'),
		'into_stock_location' => _('Into Stock Location'),
		'grn_item_id'       => _('GRN Item'),
		'dimension_name'    => dimension_axis_label(1),
		'dimension2_name'   => dimension_axis_label(2),
	);

	// Fields to skip (internal/technical or duplicate code-level fields)
	$skip_fields = array(
		'trans_type', 'trans_no', 'tax_group_id', 'sales_type',
		'default_discount', 'price_factor', 'dimension_id', 'dimension2_id',
		'fixed_asset', 'bo_policy', 'so_type', 'cash_account', 'account_name',
		'payment', 'location', 'Location', 'branch', 'Branch', 'ship_via', 'salesman',
		'customer_id', 'supplier_id', 'person_type_id', 'person_id',
		'loc_code',
	);

	$adjustment = (int)$draft['trans_type'] === ST_INVADJUST;
	if ($adjustment && !empty($draft_data['date']))
		$skip_fields[] = 'tran_date'; // The cart's initial date is not the adjustment date.

	// Fields that are complex objects — extract a readable name
	$name_extract_fields = array(
		'pos'           => array('pos_name', 'name'),
		'payment_terms' => array('terms', 'name'),
	);

	// Boolean display fields
	$boolean_fields = array('tax_included', 'prepaid', 'fixed_asset', 'cash_sale', 'credit_sale', 'issue_later_lot');

	// --- Render key-value fields ---
	echo "<table class='tablestyle' style='width:100%;'>\n";
	echo "<tr><th style='width:200px;'>" . _('Field') . "</th><th>" . _('Value') . "</th></tr>\n";

	$row_index = 0;
	$line_items_data = null;

	foreach ($draft_data as $key => $value) {
		// Skip numeric keys (duplicate DB column indices)
		if (is_int($key))
			continue;

		// Separate line_items for rendering as a table below
		if ($key === 'line_items') {
			$line_items_data = $value;
			continue;
		}

		// Skip internal/technical fields
		if (in_array($key, $skip_fields))
			continue;
		$named = is_array($value) ? true : \Notrinos\Core\DraftNames::field($key, $value, $took_part);
		if ((int)$draft['trans_type'] === ST_HRM_LIFECYCLE_TRAINING_ASSIGNMENT && $key === 'status' && is_scalar($value))
			$named = array(_('Training Status'), \Notrinos\Core\DraftNames::trainingStatuses()[$value] ?? _('Unknown'));
		if ($named === false)
			continue;

		// A name in place of the number of a record
		if (is_array($named))
			$display_value = htmlspecialchars($named[1], ENT_QUOTES, 'UTF-8', false);
		// Handle complex object fields — extract readable name
		elseif (isset($name_extract_fields[$key]) && is_array($value)) {
			$found_name = '';
			foreach ($name_extract_fields[$key] as $name_key) {
				if (isset($value[$name_key]) && $value[$name_key] !== '') {
					$found_name = $value[$name_key];
					break;
				}
			}
			$display_value = $found_name ? htmlspecialchars($found_name, ENT_QUOTES, 'UTF-8', false) : '-';
		}
		// Handle any other arrays — show a summary or skip
		elseif (is_array($value)) {
			continue;
		}
		// Handle booleans
		elseif (in_array($key, $boolean_fields)) {
			$display_value = $value ? _('Yes') : _('No');
		}
		// Handle empty values
		elseif ($value === '' || $value === null) {
			$display_value = '-';
		}
		// Normal scalar value
		else {
			$display_value = htmlspecialchars((string)$value, ENT_QUOTES, 'UTF-8', false);
		}

		// Get friendly label
		$display_key = is_array($named) ? $named[0] : (isset($field_labels[$key])
			? $field_labels[$key]
			: ucwords(str_replace('_', ' ', $key)));

		$row_class = ($row_index % 2 == 0) ? 'oddrow' : 'evenrow';
		echo "<tr class='$row_class'>";
		echo "<td style='font-weight:bold;'>" . htmlspecialchars($display_key, ENT_QUOTES, 'UTF-8', false) . "</td>";
		echo "<td>$display_value</td>";
		echo "</tr>\n";
		$row_index++;
	}

	echo "</table>\n";

	// --- Render line items as a proper table ---
	if ($line_items_data && is_array($line_items_data) && count($line_items_data) > 0) {
		echo "<h3 style='margin:16px 0 8px 0;'>"
			. default_theme_icon('list-check')
			. _('Line Items') . "</h3>\n";

		start_table(TABLESTYLE, "width='100%'");
		table_header(array(
			_('#'),
			_('Item Code'),
			_('Description'),
			_('Quantity'),
			_('Unit'),
			$adjustment ? _('Standard Cost') : _('Unit Price'),
			_('Discount %'),
			_('Total')
		));

		$line_num = 0;
		$grand_total = 0;
		foreach ($line_items_data as $item) {
			if (!is_array($item))
				continue;
			$line_num++;

			$stock_id = isset($item['stock_id']) ? htmlspecialchars($item['stock_id'], ENT_QUOTES, 'UTF-8', false) : '-';
			$description = isset($item['item_description']) ? htmlspecialchars($item['item_description'], ENT_QUOTES, 'UTF-8', false)
				: (isset($item['description']) ? htmlspecialchars($item['description'], ENT_QUOTES, 'UTF-8', false) : '-');
			$description .= \Notrinos\Warehouse\TypedTracking::summary($item);
			$qty_dec = isset($item['stock_id']) ? get_qty_dec($item['stock_id']) : get_qty_dec();
			$qty = isset($item['quantity']) ? (float)$item['quantity'] : 0;
			$units = isset($item['units']) ? htmlspecialchars($item['units'], ENT_QUOTES, 'UTF-8', false) : '';
			$price = (float)($item[$adjustment ? 'standard_cost' : 'price'] ?? 0);
			$discount_percent = $adjustment ? 0 : (float)($item['discount_percent'] ?? 0);
			$line_total = $qty * $price * (1 - $discount_percent);
			$grand_total += $line_total;

			start_row();
			label_cell($line_num, "align='center'");
			label_cell($stock_id);
			label_cell($description);
			qty_cell($qty, false, $qty_dec);
			label_cell($units);
			amount_cell($price);
			label_cell(number_format2($discount_percent * 100, 1), "align='right' nowrap");
			amount_cell($line_total);
			end_row();
		}

		start_row("style='font-weight:bold;border-top:2px solid #dee2e6;'");
		label_cell(_('Total') . ':', "colspan='7' align='right'");
		amount_cell($grand_total);
		end_row();

		end_table();
	}
} else {
	display_note(_('Draft data is not available or could not be decoded.'));
}

// --- DIM-BUD-003: advisory budget availability for purchase order and requisition reviews ---
if (is_array($draft_data) && in_array((int)$draft['trans_type'], array(ST_PURCHORDER, ST_PURCHREQUISITION), true))
	dimension_availability_show('draft', (int)$draft['trans_type'], $draft_data);

// --- Section 6: Action Buttons ---
$is_pending = ((int)$draft['status'] === APPROVAL_STATUS_PENDING);

if ($is_pending) {
	echo "<h3 style='margin:16px 0 8px 0;'>"
		. default_theme_icon('scale')
		. _('Actions') . "</h3>\n";

	$approval_service = get_approval_workflow_service();
	$can_approve = $approval_service->canActOnDraft($draft_id);
	$is_submitter = ((int)$draft['submitted_by'] === $current_user_id);

	if ($can_approve) {
		echo "<div style='border:1px solid #dee2e6;border-radius:6px;padding:16px;margin:8px 0;"
			. "background:#f8f9fa;'>\n";

		if ($approval_service->meetsMakerCheckerPolicy($draft)) {
			start_table(TABLESTYLE2);
			textarea_row(_('Approval Comments') . ':', 'approve_comments', '', 50, 3);
			end_table(1);

			submit_center_first('ApproveDraft', _('Approve'), '', 'default');
			echo "&nbsp;&nbsp;";
		} else
			display_note(_('Your own request: another approver must approve it.'));

		start_table(TABLESTYLE2);
		textarea_row(_('Rejection Comments') . ':', 'reject_comments', '', 50, 3);
		end_table(1);

		submit_center_last('RejectDraft', _('Reject'), '', 'cancel');

		echo "</div>\n";
	}

	if ($is_submitter) {
		echo "<div style='border:1px solid #dee2e6;border-radius:6px;padding:16px;margin:8px 0;"
			. "background:#fff3cd;'>\n";
		echo "<p style='margin:0 0 8px 0;'>"
			. default_theme_icon('info-circle')
			. _('As the submitter, you can cancel this draft.') . "</p>\n";

		start_table(TABLESTYLE2);
		textarea_row(_('Cancellation Reason') . ':', 'cancel_comments', '', 50, 3);
		end_table(1);

		submit_center('CancelDraft', _('Cancel Draft'), true, '', 'cancel');

		echo "</div>\n";
	}

	if (!$can_approve && !$is_submitter) {
		display_note(_('You do not have permission to take action on this draft at the current approval level.'));
	}
}

end_form();
end_page();
