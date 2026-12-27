<?php
/**********************************************************************
    Copyright (C) NotrinosERP.
    Released under the terms of the GNU General Public License GPL v3+.
***********************************************************************/
$page_security = 'SA_PAYROLLREVERSE';
$path_to_root = "../..";
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root . "/includes/session.inc");
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/hrm/includes/db/payroll_db.inc');
include_once($path_to_root . '/hrm/includes/payroll_engine.inc');

page(_($help_context = 'Payroll Reversal'));

$period_id = find_submit('Reverse');
$verify_only = false;
if ($period_id <= 0) {
    $period_id = find_submit('VerifyReversal');
    $verify_only = $period_id > 0;
}

if ($period_id > 0) {
    $reason_code = $verify_only
        ? 'OTHER_CONTROLLED'
        : get_post('Reason'.(int)$period_id, '');
    $reversal = $verify_only
        ? reverse_posted_payroll_period($period_id, $reason_code, true)
        : reverse_posted_payroll_period($period_id, $reason_code);
    if (!empty($reversal['ok']))
        display_notification($reversal['message']);
    else
        display_error(sprintf('%s (%s)', $reversal['message'] ?? _('The posted payroll period could not be reversed.'),
            htmlspecialchars($reversal['code'] ?? 'reversal_failed', ENT_QUOTES, 'UTF-8')));

    if (isset($Ajax))
        $Ajax->activate('_page_body');
}

$cancel_id = find_submit('CancelApproved');
if ($cancel_id > 0) {
    $cancellation = cancel_approved_payroll_period($cancel_id, get_post('CancelReason'.(int)$cancel_id, ''));
    if ($cancellation['ok'])
        display_notification($cancellation['message']);
    else
        display_error($cancellation['message']);

    if (isset($Ajax))
        $Ajax->activate('_page_body');
}

$status_labels = array(
    2 => _('Approved, not posted'),
    3 => _('Posted'),
    6 => _('Reversed'),
);
$reason_codes = payroll_linked_reversal_reason_codes();
$cancel_reasons = payroll_cancellation_reason_codes();
$cancellations = get_payroll_period_cancellations();

display_note(_('Cancel an approved payroll that was never posted, or reverse a posted payroll that was not paid.'), 0, 1);
start_form();
start_table(TABLESTYLE_DATA, 'class="extra-height-data-table"');
table_header(array(
    _('Period ID'), _('Name'), _('From'), _('To'), _('Net'), _('Status'),
    _('Controlled reason'), ''
));

$result = get_payroll_periods();
$k = 0;
while ($row = db_fetch_assoc($result)) {
    $status = isset($row['status']) ? (int)$row['status'] : -1;
    if (!isset($status_labels[$status]))
        continue;

    $cancelled = $status === 6 && isset($cancellations[(int)$row['period_id']])
        ? $cancellations[(int)$row['period_id']] : false;
    if ($status === 6 && !$cancelled) {
        $evidence = get_payroll_reversal_evidence_rows(
            (int)$row['period_id'],
            0,
            'gl_reversal',
            false
        );
        if ($evidence === false || empty($evidence))
            continue;
    }

    alt_table_row_color($k);
    label_cell((int)$row['period_id']);
    label_cell($row['period_name']);
    label_cell(sql2date($row['from_date']));
    label_cell(sql2date($row['to_date']));
    amount_cell($row['total_net']);
    label_cell($cancelled ? _('Cancelled') : $status_labels[$status]);
    if ($cancelled) {
        label_cell(sprintf(_('%s, by %s on %s'),
            isset($cancel_reasons[$cancelled['reason_code']]) ? $cancel_reasons[$cancelled['reason_code']] : _('Other controlled reason'),
            htmlspecialchars($cancelled['user'], ENT_QUOTES, 'UTF-8', false), sql2date(substr($cancelled['created_at'], 0, 10))));
        label_cell('');
    } elseif ($status === 2) {
        $reason_name = 'CancelReason'.(int)$row['period_id'];
        echo '<td>'.array_selector($reason_name, get_post($reason_name, ''),
            array('' => _('Select a reason')) + $cancel_reasons).'</td>';
        $button = 'CancelApproved'.(int)$row['period_id'];
        submit_cells($button, _('Cancel Payroll'), '', _('Make this approved payroll and its payslips void. Nothing was booked.'));
        submit_js_confirm($button, _('Cancel this approved payroll period? Its payslips become void. This cannot be undone.'));
    } elseif ($status === 3) {
        echo '<td>'.array_selector(
            'Reason'.(int)$row['period_id'],
            get_post('Reason'.(int)$row['period_id'], 'POSTING_ERROR'),
            $reason_codes
        ).'</td>';
        submit_cells(
            'Reverse'.(int)$row['period_id'],
            _('Reverse'),
            _('Append exact opposite GL and restore only immutable snapshot-proven loan and leave state.'),
            true
        );
        submit_js_confirm('Reverse'.(int)$row['period_id'], _(
            'Reverse this Posted payroll period? Original payroll and accounting rows remain immutable. Exact opposite GL entries will be appended and snapshot-proven loan/leave state restored. This command does not reverse Paid or Closed payroll.'
        ));
    } else {
        label_cell(_('Recorded at reversal'));
        submit_cells(
            'VerifyReversal'.(int)$row['period_id'],
            _('Verify'),
            _('Verify linked reversal GL and restored balance evidence without writing rows.'),
            true
        );
    }
    end_row();
}
end_table(1);
end_form();

end_page();
