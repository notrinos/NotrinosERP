<?php

/** Run a company-wide material plan and review workload against available work centre time. */

use Notrinos\Manufacturing\MaterialPlanData;

$page_security = 'SA_WORKORDERANALYTIC';
$path_to_root = '../..';
$help_context = 'Manufacturing'; // Help on access denial, before the page selects its own topic.
include_once $path_to_root.'/includes/session.inc';
include_once $path_to_root.'/includes/ui.inc';

page(_($help_context = 'Material Requirements Plan'));

$centres = array_column(MaterialPlanData::centres(), null, 'id');
$today = date2sql(Today());
$capacity = [];
$result = null;
if (isset($_POST['RunPlan'])) {
    $horizon = get_post('through_date', '');
    $valid = is_string($horizon) && is_date($horizon) && !date1_greater_date2(Today(), $horizon)
        && !date1_greater_date2($horizon, add_days(Today(), 365));
    if (!$valid) {
        display_error(_('Choose an end date within the next 365 days.'));
        if (!is_string($horizon)) {
            unset($_POST['through_date']);
        }
    }
    foreach ($centres as $id => $centre) {
        $minutes = get_post('capacity_'.$id, '');
        if (!$centre['inactive'] && $minutes !== '') {
            if (!is_string($minutes) || !preg_match('/\A[0-9]{1,5}\z/D', $minutes)) {
                display_error(_('Capacity must be entered in whole minutes per weekday.'));
                if (!is_string($minutes)) {
                    unset($_POST['capacity_'.$id]);
                }
                $valid = false;
                continue;
            }
            $capacity[$id] = (int) $minutes;
        }
    }
    if ($valid && begin_transaction()) {
        try {
            $result = MaterialPlanData::run($today, date2sql($horizon), $capacity);
        } catch (DomainException $exception) {
            display_error(_('The bill of materials contains a circular dependency.'));
        } catch (Throwable $exception) {
            display_error(_('The material plan could not be completed.'));
        } finally {
            cancel_transaction();
        }
    }
}

start_form();
start_table(TABLESTYLE_NOBORDER);
date_row(_('Plan Through:'), 'through_date', null, 0, 30);
foreach ($centres as $id => $centre) {
    if (!$centre['inactive']) {
        text_row(sprintf(_('%s minutes per weekday:'), htmlspecialchars(html_entity_decode($centre['name']), ENT_QUOTES, 'UTF-8')),
            'capacity_'.$id, null, 6, 5);
    }
}
end_table(1);
submit_center('RunPlan', _('Run Material Plan'), true);
end_form();

if ($result !== null) {
    $actions = ['buy' => _('Buy'), 'make' => _('Make'), 'review' => _('Review item or bill of material')];
    display_heading(_('Supply Suggestions'));
    if ($result['suggestions'] === []) {
        display_note(_('No shortages in the planning period.'));
    } else {
        start_table(TABLESTYLE);
        table_header([_('Due Date'), _('Release By'), _('Item'), _('Location'), _('Quantity'), _('Action')]);
        foreach ($result['suggestions'] as $suggestion) {
            start_row();
            label_cell(sql2date($suggestion['date']));
            label_cell(sql2date($suggestion['release']));
            label_cell(htmlspecialchars((string) $suggestion['code'], ENT_QUOTES, 'UTF-8'));
            label_cell(htmlspecialchars((string) $suggestion['location'], ENT_QUOTES, 'UTF-8'));
            label_cell(qty_format($suggestion['quantity'], $suggestion['code']));
            label_cell($actions[$suggestion['action']]);
            end_row();
        }
        end_table(1);
    }
    display_heading(_('Weekly Work Centre Load'));
    if ($result['unrouted']) {
        display_warning(sprintf(_('Manufactured items missing a routing: %s'),
            htmlspecialchars(implode(', ', $result['unrouted']), ENT_QUOTES, 'UTF-8')));
    }
    if ($result['load'] === []) {
        display_note(_('No routed workload in the planning period.'));
    } else {
        start_table(TABLESTYLE);
        table_header([_('Week Starting'), _('Work Centre'), _('Required Minutes'), _('Available Minutes'), _('Status')]);
        foreach ($result['load'] as $load) {
            $centre = $centres[$load['centre']] ?? null;
            $available = $load['available'];
            start_row();
            label_cell(sql2date($load['week']));
            label_cell($centre ? htmlspecialchars(html_entity_decode($centre['name']), ENT_QUOTES, 'UTF-8') : _('Missing work centre'));
            label_cell(number_format2($load['minutes'], 2));
            label_cell($available === null ? _('Not entered') : number_format2($available, 2));
            label_cell($available === null ? _('Review capacity') : ($load['minutes'] > $available ? _('Over capacity') : _('Within capacity')));
            end_row();
        }
        end_table(1);
    }
}
end_page();
