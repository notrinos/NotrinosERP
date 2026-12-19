<?php
use Notrinos\Sales\ProjectTimesheets;

$path_to_root = '..';
$page_security = 'SA_PROJECTTIMESHEET';
include_once $path_to_root.'/sales/includes/cart_class.inc';
$help_context = 'Sales'; // Help on access denial, before the page selects its own topic.
include_once $path_to_root.'/includes/session.inc';
include_once $path_to_root.'/includes/ui.inc';
include_once $path_to_root.'/sales/includes/sales_db.inc';
include_once $path_to_root.'/sales/includes/db/sales_credit_control_db.inc';
include_once $path_to_root.'/includes/data_checks.inc';
include_once $path_to_root.'/sales/includes/db/sales_order_source_db.inc';
include_once $path_to_root.'/includes/db/schema_probes.inc';

$language_code = $_SESSION['language']->code ?? 'C';
if ($language_code === 'C' || preg_match('/^en(?:[_-]|$)/i', $language_code)) {
    $help_context = 'Project Timesheets';
}
page(_('Project timesheets'));
if (!db_table_exists('project_timesheets')) {
    display_error(_('Upgrade this company to release 1.2.0 in Software Upgrade first.'));
    end_page();
    exit;
}

try {
    if (isset($_POST['record_time'])) {
        if (!check_num('hours', 0.01, 24) || !check_num('cost', 0) || !check_num('price', 0)) {
            throw new RuntimeException(_('Enter valid hours and hourly rates.'));
        }
        ProjectTimesheets::record(get_post('entry_key'), get_post('work_date'), (int)get_post('project'),
            (int)get_post('customer'), (int)get_post('branch'), get_post('service'), get_post('description'),
            input_num('hours'), input_num('cost'), input_num('price'));
        display_notification(_('Project time recorded.'));
        unset($_POST['hours'], $_POST['description'], $_POST['entry_key']);
    }
    $bill = find_submit('Bill');
    if ($bill !== -1) {
        $result = ProjectTimesheets::bill((int)$bill);
        display_notification($result['status'] === 'pending' ? _('Sales order submitted for approval.') : _('Sales order created.'));
    }
} catch (RuntimeException $error) {
    display_error($error->getMessage());
}

start_form();
start_table(TABLESTYLE2);
date_row(_('Work date'), 'work_date');
dimensions_list_row(_('Project (tracking value)'), 'project');
customer_list_row(_('Customer'), 'customer', null, false, true);
customer_branches_list_row(_('Branch'), get_post('customer'), 'branch', null, false);
array_selector_row(_('Hourly service'), 'service', get_post('service'), ProjectTimesheets::services());
text_row(_('Work description'), 'description', null, 48, 200);
qty_row(_('Hours'), 'hours', null, null, null, 2);
amount_row(sprintf(_('Hourly cost (%s)'), get_company_currency()), 'cost', null, null, null, 4);
amount_row(_('Hourly billing rate (customer currency, zero for nonbillable time)'), 'price', null, null, null, 4);
end_table(1);
hidden('entry_key', get_post('entry_key', bin2hex(random_bytes(16))));
submit_center('record_time', _('Record time'));
end_form();

start_form();
start_table(TABLESTYLE_NOBORDER);
dimensions_history_list_row(_('Show project'), 'project_filter', null, true, null, true);
end_table(1);
start_table(TABLESTYLE);
table_header([_('Date'), _('Timekeeper'), _('Project'), _('Customer'), _('Description'), _('Hours'),
    _('Project cost'), _('Billable amount'), _('Sales order')]);
$costs = [];
foreach (ProjectTimesheets::entries((int)get_post('project_filter')) as $row) {
    start_row();
    label_cell(sql2date($row['work_date']));
    label_cell($row['timekeeper']);
    label_cell($row['project_name']);
    label_cell($row['customer_name']);
    label_cell($row['description']);
    qty_cell($row['hours'], false, 2);
    label_cell(price_format($row['cost_amount']).' '.$row['cost_currency']);
    label_cell(price_format($row['bill_amount']).' '.$row['billing_currency']);
    $costs[$row['cost_currency']] = ($costs[$row['cost_currency']] ?? 0) + $row['cost_amount'];
    $number = $row['order_no'] ?: $row['approved_trans_no'];
    if ($number) {
        label_cell(user_check_access('SA_SALESTRANSVIEW') ? get_trans_view_str(ST_SALESORDER, $number) : (int)$number);
    } elseif ($row['draft_id'] && !in_array((int)$row['draft_status'], [APPROVAL_STATUS_CANCELLED, APPROVAL_STATUS_REJECTED], true)) {
        label_cell(_('Awaiting approval'));
    } elseif ((float)$row['hourly_price'] > 0 && user_check_access('SA_SALESORDER')) {
        submit_cells('Bill'.$row['id'], _('Create sales order'));
    } else {
        label_cell((float)$row['hourly_price'] > 0 ? _('Unbilled') : _('Nonbillable'));
    }
    end_row();
}
end_table();
foreach ($costs as $currency => $cost) {
    display_note(sprintf(_('Total project cost: %s %s'), price_format($cost), $currency));
}
end_form();
end_page();
