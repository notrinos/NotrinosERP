<?php

use Notrinos\Banking\CashFlow;

$page_security = 'SA_GLREP';
$path_to_root = '../..';
$help_context = 'General Ledger'; // Help on access denial, before the page selects its own topic.
include_once $path_to_root.'/includes/session.inc';
include_once $path_to_root.'/includes/ui.inc';
include_once $path_to_root.'/includes/banking.inc';

$title = _('Cash Flow Statement and Forecast');
$help_context = 'Cash Flow Statement and Forecast';
page($title);

$_POST['statement_from'] ??= begin_fiscalyear();
$_POST['statement_through'] ??= Today();
$_POST['forecast_weeks'] ??= '13';
$validFields = is_string($_POST['statement_from']) && is_string($_POST['statement_through'])
    && is_string($_POST['forecast_weeks']);
if (!$validFields) {
    $_POST['statement_from'] = begin_fiscalyear();
    $_POST['statement_through'] = Today();
    $_POST['forecast_weeks'] = '13';
}
$weeks = filter_var(get_post('forecast_weeks'), FILTER_VALIDATE_INT, ['options' => ['min_range' => 1, 'max_range' => 13]]);
$from = get_post('statement_from');
$through = get_post('statement_through');
$validDates = $validFields && is_date($from) && is_date($through)
    && date2sql($from) <= date2sql($through) && date2sql($through) <= date2sql(Today());

start_form();
start_table(TABLESTYLE_NOBORDER);
date_row(_('Statement from:'), 'statement_from');
date_row(_('Statement through:'), 'statement_through');
text_row(_('Forecast weeks (1 to 13):'), 'forecast_weeks', null, 3, 2);
end_table(1);
submit_center('show', _('Show cash flow'));
end_form();

if (!$validDates || $weeks === false) {
    display_error(!$validDates ? _('Enter an ordered statement date range ending today or earlier.')
        : _('Choose a forecast horizon of 1 to 13 weeks.'));
    end_page();
    return;
}

$today = Today();
begin_transaction();
$statement = CashFlow::statement(date2sql($from), date2sql($through));
$forecast = CashFlow::forecast(date2sql($today), $weeks);
commit_transaction();
$currency = get_company_currency();

display_heading(sprintf(_('Cash Flow Statement (%s)'), $currency));
display_note(sprintf(_('Opening cash: %s'), price_format($statement['opening'])));
start_table(TABLESTYLE);
table_header([_('Activity'), _('Receipts'), _('Payments'), _('Net cash flow')]);
$labels = [
    'operating' => _('Operating activities'),
    'investing' => _('Investing activities'),
    'financing' => _('Financing activities'),
    'unclassified' => _('Unclassified cash movements'),
    'exchange' => _('Exchange effects on cash'),
];
$change = 0;
foreach ($labels as $category => $label) {
    [$receipts, $payments] = $statement['groups'][$category];
    start_row();
    label_cell($label);
    amount_cell($receipts);
    amount_cell(-$payments);
    amount_cell($receipts + $payments);
    end_row();
    $change += $receipts + $payments;
}
label_row(_('Net change in cash'), price_format($change), 'colspan="3"', 'class="amount"');
label_row(_('Closing cash'), price_format($statement['closing']), 'colspan="3"', 'class="amount"');
end_table(1);
display_note(_('Classify ledger counterparts with the cash-flow:operating, cash-flow:investing or cash-flow:financing account tag. Review unclassified amounts before using the statement externally.'));

display_heading(sprintf(_('Short-term Cash Forecast (%s)'), $currency));
display_note(sprintf(_('Posted cash at %s: %s'), $today, price_format($forecast['opening'])));
if ($forecast['unvalued']) {
    display_warning(sprintf(_('%d open invoices have no valid posted exchange rate. Their amounts are missing from this projection.'), $forecast['unvalued']));
}
start_table(TABLESTYLE);
table_header([_('Week ending'), _('Expected collections'), _('Expected payments'), _('Projected closing cash')]);
foreach ($forecast['weeks'] as $week) {
    start_row();
    label_cell(sql2date($week['through']));
    amount_cell($week['receipts']);
    amount_cell($week['payments']);
    amount_cell($week['closing']);
    end_row();
}
end_table(1);
display_note(_('The forecast uses outstanding posted invoices and their recorded exchange rates. Overdue invoices are due in the first week. Include other expected cash movements in your planning separately.'));
end_page();
