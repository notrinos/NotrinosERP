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

$page_security = 'SA_PROCUREMENTPLAN';
$path_to_root = '..';

$help_context = 'Purchases'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/ui/ui_lists.inc');
include_once($path_to_root . '/purchasing/includes/purchasing_db.inc');
require_once __DIR__ . '/includes/db/purchasing_custom_data.inc';

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();

page(_($help_context = 'Procurement Plan'), false, false, '', $js);

/**
 * Validate procurement plan generation form fields.
 *
 * @return bool
 */
function can_generate_procurement_plan()
{
	$plan_type = get_post('plan_type', 'auto_reorder');
	if (!in_array($plan_type, array('auto_reorder', 'demand_based', 'manual'))) {
		display_error(_('Select a valid procurement plan type.'));
		return false;
	}

	return true;
}

$generate_plan = isset($_POST['GeneratePlan']);
$submit_plan = isset($_POST['SubmitPlanForApproval']);
$create_pos = isset($_POST['CreatePOs']);
$approve_line_id = find_submit('ApproveLine');
$skip_line_id = find_submit('SkipLine');

if ($generate_plan && can_generate_procurement_plan()) {
	$generated_plan_id = generate_procurement_plan(
		get_post('plan_type', 'auto_reorder'),
		get_post('filter_location', '')
	);

	if ($generated_plan_id)
		display_notification(sprintf(_('Procurement plan %s has been generated.'), format_procurement_plan_reference($generated_plan_id)));
	else
		display_warning(_('No replenishment suggestions were available to generate a procurement plan.'));

	$_POST['selected_plan_id'] = $generated_plan_id ? $generated_plan_id : 0;
}

if ($submit_plan) {
	$selected_plan_id = (int)get_post('selected_plan_id', 0);
	if ($selected_plan_id <= 0)
		display_error(_('Select a procurement plan before submitting for approval.'));
	else {
		$result = submit_procurement_plan_for_core_approval($selected_plan_id, (string)get_post('plan_revision'));
		$status = $result['status'] ?? '';
		if ($status === 'pending' && !empty($result['draft_id']))
			display_notification(_('Procurement plan has been submitted to the core approval workflow.'));
		elseif ($status === 'auto_approved')
			display_notification(_('Procurement plan has been auto-approved by the core approval workflow.'));
		elseif ($status === 'unpriced')
			display_error(_('Check supplier prices and exchange rates for the plan date, then include the lines again.'));
		elseif ($status === 'incomplete_lines')
			display_error(_('Include at least one line and include or skip every remaining line before submitting.'));
		elseif ($status === 'reservation_failed')
			display_error(_('Submission failed. Check the Procurement Plan reference in Transaction References before retrying.'));
		else
			display_error(_('Submission failed. Reopen the plan and check its lines and approval setup.'));
	}
}

if ($approve_line_id > 0 || $skip_line_id > 0) {
	$include = $approve_line_id > 0;
	$id = $include ? $approve_line_id : $skip_line_id;
	if ($include && (!check_num('approve_qty_' . $id) || input_num('approve_qty_' . $id) <= 0
		|| (int)get_post('approve_supplier_' . $id) <= 0))
		display_error(_('Choose a supplier and enter a positive quantity.'));
	elseif (!decide_procurement_plan_line((int)get_post('selected_plan_id'), $id,
		(string)get_post('line_revision_' . $id), input_num('approve_qty_' . $id),
		(int)get_post('approve_supplier_' . $id), $include ? null : trim(get_post('skip_reason_' . $id))))
		display_error(_('The line could not be changed. Reopen the plan and check its status, supplier price and exchange rate for the plan date.'));
	else
		display_notification($include ? _('Plan line has been included.') : _('Plan line has been skipped.'));
}

if ($create_pos) {
	$selected_plan_id = (int)get_post('selected_plan_id', 0);
	if ($selected_plan_id <= 0)
		display_error(_('Select a procurement plan before creating purchase orders.'));
	else {
		$plan_for_po = get_procurement_plan($selected_plan_id);
		if (!$plan_for_po || !in_array($plan_for_po['status'], array('confirmed', 'in_progress', 'completed')))
			display_error(_('Plan must be core-approved before purchase orders can be created.'));
		elseif (has_pending_procurement_plan_approval($selected_plan_id))
			display_error(_('This plan is still pending core approval.'));
		else {
		include_once($path_to_root.'/purchasing/includes/db/procurement_plan_po_approval_db.inc');
		$results = submit_plan_purchase_orders($selected_plan_id);
		if (empty($results))
			display_warning(_('No purchase orders were created or submitted. Verify current source and approval authority, then reload the plan.'));
		else {
			$po_numbers = array(); $pending_count = 0;
			foreach ($results as $result) {
				if ($result['status'] === 'pending') $pending_count++;
				else $po_numbers[] = (int)$result['trans_no'];
			}
			if ($pending_count) display_notification(sprintf(_('%s purchase orders have been submitted for approval.'), $pending_count));
			if ($po_numbers) display_notification(sprintf(_('Created purchase orders: %s'), implode(', ', $po_numbers)));
		}
		}
	}
}

$selected_plan_id = (int)get_post('selected_plan_id', 0);
$open_plan_id = find_submit('OpenPlan');
if ($open_plan_id > 0)
	$selected_plan_id = $open_plan_id;

$filter_status = get_post('filter_status', '');
$dates = \Notrinos\Purchasing\InquiryDates::read('filter_date_from', 'filter_date_to', begin_month(Today()));
$filter_location = get_post('filter_location', '');

if (isset($_POST['SearchPlans']) || $generate_plan || $approve_line_id > 0 || $skip_line_id > 0 || $submit_plan || $create_pos || $open_plan_id > 0)
	$Ajax->activate('_page_body');

$plans = !$dates['valid'] ? false : get_procurement_plans(
	$filter_status,
	$dates['from'] !== '' ? date2sql($dates['from']) : '',
	$dates['to'] !== '' ? date2sql($dates['to']) : ''
);

$selected_plan = $selected_plan_id > 0 ? get_procurement_plan($selected_plan_id) : false;

start_form();

start_table(TABLESTYLE2, "width='100%'");
start_row();
	label_cell(_('Plan Type:'));
	echo "<td>" . array_selector('plan_type', get_post('plan_type', 'auto_reorder'), array(
		'auto_reorder' => _('Auto Reorder'),
		'demand_based' => _('Demand Based'),
		'manual' => _('Manual')
	), array('class' => array('nosearch'))) . "</td>";
	locations_list_cells(_('Warehouse:'), 'filter_location', $filter_location, true, true);
	submit_cells('GeneratePlan', _('Generate Plan'), '', _('Build a procurement plan from replenishment suggestions'), 'default');
end_row();
start_row();
	label_cell(_('Status:'));
	echo "<td>" . array_selector('filter_status', $filter_status, array('' => _('All Statuses')) + get_procurement_plan_statuses(), array('class' => array('nosearch'))) . "</td>";
	\Notrinos\Purchasing\InquiryDates::cells('filter_date_from', 'filter_date_to');
	submit_cells('SearchPlans', _('Search Plans'), '', '', 'default');
end_row();
end_table(1);

hidden('selected_plan_id', $selected_plan_id);

display_heading(_('Procurement Plans'));
start_table(TABLESTYLE, "width='100%'");
$th = array(
	_('Reference'),
	_('Date'),
	_('Type'),
	_('Status'),
	_('Lines'),
	_('Estimated Total') . ' (' . get_company_pref('curr_default') . ')',
	''
);
table_header($th);

$k = 0;
while ($plans && ($plan = db_fetch($plans))) {
	alt_table_row_color($k);
	label_cell($plan['reference']);
	label_cell(sql2date($plan['plan_date']));
	label_cell(ucwords(str_replace('_', ' ', $plan['plan_type'])));
	$status_label = isset(get_procurement_plan_statuses()[$plan['status']]) ? get_procurement_plan_statuses()[$plan['status']] : $plan['status'];
	if (has_pending_procurement_plan_approval((int)$plan['id']))
		$status_label .= ' (' . _('Pending Core Approval') . ')';
	label_cell($status_label);
	label_cell((int)$plan['line_count'], 'align=right');
	if ($plan['estimated_total'] === null)
		label_cell(_('Check prices and rates'));
	else
		amount_cell((float)$plan['estimated_total']);
	submit_cells('OpenPlan' . $plan['id'], _('Open'));
	end_row();
}

if ($plans && db_num_rows($plans) == 0)
	label_row('', _('No procurement plans matched the selected filters.'), 'colspan=7 align=center');

end_table(2);

if ($selected_plan) {
	$plan_pending_core_approval = has_pending_procurement_plan_approval($selected_plan_id);
	$plan_can_edit_lines = $selected_plan['status'] === 'draft' && !$plan_pending_core_approval;
	$plan_can_create_pos = (int)$selected_plan['approved_count'] > 0 && $_SESSION['wa_current_user']->can_access('SA_PURCHASEORDER')
		&& in_array($selected_plan['status'], array('confirmed', 'in_progress', 'completed')) && !$plan_pending_core_approval;

	display_heading(sprintf(_('Plan Details: %s'), $selected_plan['reference']));
	if ($plan_pending_core_approval)
		display_notification(_('This procurement plan is pending core approval and cannot be modified until approved or rejected.'));
	start_table(TABLESTYLE2, "width='100%'");
	start_row();
		label_cell(_('Created By:'));
		label_cell($selected_plan['created_by_name'] ? $selected_plan['created_by_name'] : '-');
		label_cell(_('Line Count:'));
		label_cell((int)$selected_plan['line_count']);
		label_cell(_('Estimated Total') . ' (' . get_company_pref('curr_default') . ')');
		if ($selected_plan['estimated_total'] === null)
			label_cell(_('Check prices and rates'));
		else
			amount_cell((float)$selected_plan['estimated_total']);
	end_row();
	start_row();
		label_cell(_('Pending / Included / Ordered / Skipped:'));
		label_cell(
			(int)$selected_plan['pending_count'] . ' / ' .
			(int)$selected_plan['approved_count'] . ' / ' .
			(int)$selected_plan['ordered_count'] . ' / ' .
			(int)$selected_plan['skipped_count'],
			"colspan='5'"
		);
	end_row();
	end_table(1);

	$lines = get_plan_lines($selected_plan_id);
	start_table(TABLESTYLE, "width='100%'");
	$th = array(
		_('Item'),
		_('Location'),
		_('Current Stock'),
		_('Suggested Qty'),
		_('Supplier'),
		_('Estimated Price'),
		_('Priority'),
		_('Status'),
		_('Actions')
	);
	table_header($th);

	$k = 0;
	while ($line = db_fetch($lines)) {
		alt_table_row_color($k);
		label_cell($line['stock_id'] . ' - ' . ($line['stock_description'] ? $line['stock_description'] : ''));
		label_cell($line['location_name'] ? $line['location_name'] : $line['location']);
		amount_cell((float)$line['current_stock']);
		amount_cell((float)$line['suggested_order_qty']);

		$editable = $plan_can_edit_lines && in_array($line['status'], array('pending', 'approved'), true);
		if ($editable) {
			$line_id = (int)$line['id'];
			$revision = procurement_line_revision($line);
			// A list refresh posts every row. Never carry an old choice onto a changed line.
			$keep_inputs = $open_plan_id <= 0 && !$generate_plan
				&& get_post('line_revision_' . $line_id) === $revision;
			$supplier_field = 'approve_supplier_' . $line_id;
			$supplier = $keep_inputs ? get_post($supplier_field) : $line['supplier_id'];
			supplier_list_cells(null, $supplier_field, (int)$supplier, _('-- Select supplier --'), false);
		} else
			label_cell($line['supplier_name'] ? $line['supplier_name'] : '-');

		$metadata = decode_purchasing_custom_data($line['custom_data']);
		label_cell(number_format2($line['estimated_price'], user_price_dec()) . ' '
			. htmlspecialchars($metadata['price_currency'] ?? '', ENT_QUOTES, 'UTF-8'), 'align=right');
		label_cell(ucfirst($line['priority']));
		label_cell(isset(get_procurement_plan_line_statuses()[$line['status']]) ? get_procurement_plan_line_statuses()[$line['status']] : $line['status']);

		echo '<td nowrap>';
		if ($editable) {
			hidden('line_revision_' . $line_id, $revision);
			$quantity = number_format2($line['suggested_order_qty'], 7);
			if ($keep_inputs)
				$quantity = html_attribute_escape(get_post('approve_qty_' . $line_id, $quantity));
			echo text_input('approve_qty_' . $line_id, $quantity, 12, 24, _('Quantity'));
			submit('ApproveLine' . $line['id'], _('Include'), true, _('Include this line in the plan for core approval'));
			echo '&nbsp;';
			$reason = $keep_inputs ? html_attribute_escape(get_post('skip_reason_' . $line_id)) : '';
			echo text_input('skip_reason_' . $line_id, $reason, 10, 40, _('Reason for skipping'));
			submit('SkipLine' . $line['id'], _('Skip'), true, _('Skip this line'));
		} else {
			echo $line['po_number'] > 0 ? sprintf(_('PO #%s'), (int)$line['po_number']) : '-';
		}
		echo '</td>';

		end_row();
	}
	end_table(1);

	if ($plan_can_edit_lines) {
		hidden('plan_revision', procurement_plan_revision($selected_plan_id));
		submit_center('SubmitPlanForApproval', _('Submit Plan For Core Approval'));
	}

	if ($plan_can_create_pos)
		submit_center('CreatePOs', _('Create Purchase Orders From Core-Approved Plan'));
}

end_form();
end_page();
