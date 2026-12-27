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
 * Cycle Count Detail / Count Entry View
 *
 * Displays count header, variance summary, and count lines.
 * In enter mode (?enter=1), allows entering counted quantities.
 */

$page_security = 'SA_WAREHOUSE_CYCLE_COUNT';
$path_to_root = '../../..';

include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/includes/data_checks.inc');
include_once($path_to_root . '/inventory/warehouse/includes/db/warehouse_counting_db.inc');
include_once($path_to_root . '/inventory/warehouse/includes/db/warehouse_locations_db.inc');
include_once($path_to_root . '/inventory/warehouse/includes/warehouse_ui.inc');

$js = '';
if (user_use_date_picker())
    $js .= get_js_date_picker();

$count_id = isset($_GET['count_id']) ? intval($_GET['count_id']) : intval(get_post('count_id'));
$enter_mode = (isset($_GET['enter']) && $_GET['enter'] == '1') || get_post('enter_mode');

$count = get_cycle_count($count_id);
$help_context = 'View Cycle Count';
if (!$count) {
    page(_('Cycle Count'), true, false, '', $js);
    display_error(_('Count session not found.'));
    end_page(true);
    exit;
}

$title = _('Cycle Count') . ' #' . $count_id;
if ($enter_mode && $count['status'] == 'in_progress') {
    $help_context = 'Enter Counts';
    $title .= ' — ' . _('Enter Counts');
}

page($title, true, false, '', $js);

//----------------------------------------------------------------------
// Handle count entry saves (when in enter mode)
//----------------------------------------------------------------------
if (isset($_POST['SaveCounts']) && $count['status'] == 'in_progress') {
    $saved = $line_num = 0;
    $lines = get_cycle_count_lines($count_id);
    while ($line = db_fetch($lines)) {
        $line_num++;
        $key = 'counted_' . $line['line_id'];
        $memo_key = 'line_memo_' . $line['line_id'];
        if (isset($_POST[$key]) && $_POST[$key] !== '') {
            // The entry uses the number format of the user, as the shown quantity does.
            if (!check_num($key, 0, 99999999999)) {
                display_error(sprintf(_('Enter the counted quantity of line %d as a number, 0 or more. The line was not saved.'), $line_num));
                continue;
            }
            record_count_line($line['line_id'], input_num($key), get_post($memo_key));
            unset($_POST[$key], $_POST[$memo_key]);
            $saved++;
        }
    }
    if ($saved > 0)
        display_notification(sprintf(_('%d count lines saved.'), $saved));
    // Refresh count data
    $count = get_cycle_count($count_id);
    $Ajax->activate('_page_body');
}

// Handle add manual line
if (isset($_POST['AddManualLine'])) {
    $refusal = add_unexpected_count_line($count_id, intval(get_post('manual_bin_id')), html_entity_decode(get_post('manual_stock_id'), ENT_QUOTES, 'UTF-8'),
        get_post('manual_counted_qty') === '' ? false : input_num('manual_counted_qty'), get_post('manual_batch_no'), get_post('manual_serial_no'));
    if ($refusal !== '')
        display_error($refusal);
    else {
        display_notification(_('Manual count line added.'));
        unset($_POST['manual_stock_id'], $_POST['manual_counted_qty'], $_POST['manual_batch_no'], $_POST['manual_serial_no']);
    }
    $count = get_cycle_count($count_id);
    $Ajax->activate('_page_body');
}

//----------------------------------------------------------------------
// Header Info
//----------------------------------------------------------------------
echo '<div style="max-width:1000px;margin:0 auto;">';

start_table(TABLESTYLE2, "width='60%'");
label_row(_('Count #:'), '<b>' . $count_id . '</b>');
label_row(_('Date:'), sql2date($count['count_date']));
label_row(_('Warehouse:'), $count['location_name']);
label_row(_('Plan:'), $count['plan_name'] ? $count['plan_name'] : _('Manual count'));
label_row(_('Status:'), count_status_badge($count['status']));
if ($count['counted_by'])
    label_row(_('Counted By:'), $count['counted_by']);
if ($count['approved_by'])
    label_row(_('Approved By:'), $count['approved_by']);
if ($count['memo'])
    label_row(_('Notes:'), $count['memo']);
end_table(1);

//----------------------------------------------------------------------
// Variance Summary Cards (only when counting has started)
//----------------------------------------------------------------------
$hide_expected = cycle_count_hides_expected($count);
if ($count['status'] != 'draft') {
    $var_summary = get_count_variance_summary($count_id);
    $total_lines = intval($count['total_lines']);
    $counted = intval($count['counted_lines']);

    echo '<div style="display:flex;flex-wrap:wrap;gap:10px;margin:10px 0;">';

    echo '<div style="flex:1;min-width:120px;padding:10px;background:#007bff;color:#fff;'
        . 'border-radius:6px;text-align:center;">';
    echo '<div style="font-size:20px;font-weight:700;">' . $total_lines . '</div>';
    echo '<div style="font-size:11px;">' . _('Total Lines') . '</div>';
    echo '</div>';

    echo '<div style="flex:1;min-width:120px;padding:10px;background:'
        . ($counted == $total_lines ? '#28a745' : '#17a2b8') . ';color:#fff;'
        . 'border-radius:6px;text-align:center;">';
    echo '<div style="font-size:20px;font-weight:700;">' . $counted . '</div>';
    echo '<div style="font-size:11px;">' . _('Counted') . '</div>';
    echo '</div>';

    if (!$hide_expected) {
    echo '<div style="flex:1;min-width:120px;padding:10px;background:'
        . ($var_summary['variance_lines'] > 0 ? '#dc3545' : '#28a745') . ';color:#fff;'
        . 'border-radius:6px;text-align:center;">';
    echo '<div style="font-size:20px;font-weight:700;">' . intval($var_summary['variance_lines']) . '</div>';
    echo '<div style="font-size:11px;">' . _('With Variance') . '</div>';
    echo '</div>';

    echo '<div style="flex:1;min-width:120px;padding:10px;background:#6c757d;color:#fff;'
        . 'border-radius:6px;text-align:center;">';
    echo '<div style="font-size:20px;font-weight:700;">'
        . number_format2(abs($var_summary['total_variance_qty']), 2) . '</div>';
    echo '<div style="font-size:11px;">' . _('Total Variance Qty') . '</div>';
    echo '</div>';

    echo '<div style="flex:1;min-width:120px;padding:10px;background:#6c757d;color:#fff;'
        . 'border-radius:6px;text-align:center;">';
    echo '<div style="font-size:20px;font-weight:700;">'
        . number_format2(abs($var_summary['total_variance_value']), user_price_dec()) . '</div>';
    echo '<div style="font-size:11px;">' . _('Total Variance Value') . '</div>';
    echo '</div>';
    }

    echo '</div>';
}

//----------------------------------------------------------------------
// Count Lines
//----------------------------------------------------------------------
if ($enter_mode && $count['status'] == 'in_progress') {
    // Entry mode form
    start_form();
    hidden('count_id', $count_id);
    hidden('enter_mode', '1');
    hidden('counting_count_id', $count_id);
}

$lines = get_cycle_count_lines($count_id);

start_table(TABLESTYLE, "width='95%'");

if ($enter_mode && $count['status'] == 'in_progress') {
    $th = array(_('#'), _('Bin'), _('Item'), _('Description'), _('System Qty'),
        _('Counted Qty'), _('Variance'), _('Batch'), _('Serial'), _('Notes'));
} else {
    $th = array(_('#'), _('Bin'), _('Item'), _('Description'), _('System Qty'),
        _('Counted Qty'), _('Variance'), _('Batch'), _('Serial'), _('Notes'), _('Posted'));
}
table_header($th);

$k = 0;
$line_num = 0;
$hidden = '<span style="color:#999;font-style:italic;">' . _('Hidden') . '</span>';
while ($line = db_fetch($lines)) {
    $line_num++;
    alt_table_row_color($k);

    label_cell($line_num);
    label_cell($line['bin_code']);
    label_cell($line['stock_id']);
    label_cell($line['item_description']);

    // Expected quantity, hidden while a blind count is open
    $dec = get_qty_dec($line['stock_id']);
    label_cell($hide_expected ? $hidden : number_format2($line['system_qty'], $dec), 'align=right');

    // Counted qty
    if ($enter_mode && $count['status'] == 'in_progress') {
        echo '<td align="right">';
        // What was typed but not saved yet stays on the page.
        echo '<input type="text" name="counted_' . $line['line_id'] . '" '
            . 'value="' . get_post('counted_' . $line['line_id'], $line['counted_qty'] !== null ? number_format2($line['counted_qty'], $dec) : '') . '" '
            . 'size="10" style="text-align:right;padding:2px 4px;">';
        echo '</td>';
    } else {
        if ($line['counted_qty'] !== null) {
            label_cell(number_format2($line['counted_qty'], $dec), 'align=right');
        } else {
            label_cell('<span style="color:#999;">—</span>', 'align=right');
        }
    }

    // Variance
    if ($hide_expected) {
        label_cell($hidden, 'align=right');
    } elseif ($line['counted_qty'] !== null) {
        $variance = floatval($line['variance_qty']);
        if (abs($variance) > 0.001) {
            $vcolor = $variance > 0 ? '#28a745' : '#dc3545';
            label_cell('<span style="color:' . $vcolor . ';font-weight:600;">'
                . ($variance > 0 ? '+' : '') . number_format2($variance, $dec)
                . '</span>', 'align=right');
        } else {
            label_cell('<span style="color:#28a745;">0</span>', 'align=right');
        }
    } else {
        label_cell('-', 'align=right');
    }

    // Batch / Serial
    label_cell($line['batch_no'] ? $line['batch_no'] : '-');
    label_cell($line['serial_no'] ? $line['serial_no'] : '-');

    // Notes
    if ($enter_mode && $count['status'] == 'in_progress') {
        echo '<td>';
        echo '<input type="text" name="line_memo_' . $line['line_id'] . '" '
            . 'value="' . get_post('line_memo_' . $line['line_id'], (string)$line['memo']) . '" '
            . 'size="15" style="padding:2px 4px;">';
        echo '</td>';
    } else {
        label_cell($line['memo'] ? $line['memo'] : '');
        // Posted indicator
        label_cell($line['adjustment_posted'] ? '<span style="color:#28a745;">&#10003;</span>' : '-', 'align=center');
    }

    end_row();
}

end_table(1);

// Count entry buttons
if ($enter_mode && $count['status'] == 'in_progress') {
    echo '<div style="text-align:center;margin:10px 0;">';
    echo '<button type="submit" name="SaveCounts" class="ajaxsubmit" '
        . 'style="padding:8px 25px;cursor:pointer;background:#28a745;color:#fff;border:none;border-radius:4px;font-size:14px;">'
        . _('Save Counts') . '</button>';
    echo '</div>';

    // Manual line section
    echo '<div style="margin:15px 0;padding:10px;background:#f8f9fa;border:1px solid #dee2e6;border-radius:4px;">';
    echo '<b>' . _('Add Unexpected Item:') . '</b><br>';

    // Bin selector
    $bin_sql = get_warehouse_storable_bin_choice_sql($count['warehouse_loc_code']);
    echo _('Bin:') . ' ';
    echo combo_input('manual_bin_id', get_post('manual_bin_id'), $bin_sql, 'loc_id', 'display_name',
        array('order' => false));
    echo ' &nbsp;';

    // Item selector
    echo _('Item:') . ' ';
    echo stock_items_list('manual_stock_id', null, _('-- Select Item --'), false, array('where' => array("mb_flag IN ('B','M')")));
    echo ' &nbsp;';

    // Only a tracked item needs these numbers.
    echo _('Batch No:') . ' ';
    echo '<input type="text" name="manual_batch_no" value="' . get_post('manual_batch_no') . '" size="12" maxlength="100" style="padding:2px 4px;"> ';
    echo _('Serial No:') . ' ';
    echo '<input type="text" name="manual_serial_no" value="' . get_post('manual_serial_no') . '" size="12" maxlength="100" style="padding:2px 4px;"> ';

    echo _('Counted Qty:') . ' ';
    echo '<input type="text" name="manual_counted_qty" value="' . get_post('manual_counted_qty') . '" size="8" style="text-align:right;padding:2px 4px;"> ';

    echo '<button type="submit" name="AddManualLine" class="ajaxsubmit" '
        . 'style="padding:4px 12px;cursor:pointer;">' . _('Add Line') . '</button>';
    echo '</div>';

    end_form();
}

//----------------------------------------------------------------------
// Navigation buttons
//----------------------------------------------------------------------
echo '<div style="text-align:center;margin:15px 0;">';

echo '<a href="' . $path_to_root . '/inventory/warehouse/cycle_counts.php?" '
    . 'style="padding:8px 20px;background:#6c757d;color:#fff;text-decoration:none;border-radius:4px;margin:0 5px;">'
    . _('Back to Cycle Counts') . '</a>';

if (!$enter_mode && $count['status'] == 'in_progress') {
    echo '<a href="' . $path_to_root . '/inventory/warehouse/view/view_cycle_count.php?count_id='
        . $count_id . '&enter=1" '
        . 'style="padding:8px 20px;background:#ffc107;color:#000;text-decoration:none;border-radius:4px;margin:0 5px;">'
        . _('Enter Counts') . '</a>';
}

echo '<a href="javascript:window.print();" '
    . 'style="padding:8px 20px;background:#17a2b8;color:#fff;text-decoration:none;border-radius:4px;margin:0 5px;">'
    . _('Print') . '</a>';

echo '</div>';

echo '</div>'; // Close max-width wrapper

echo '<style>
@media print {
    .navbar, .fa_banner, .company_logo_area, .company_name_area, div[class*="sidebar"],
    a[href*="cycle_counts.php"], a[href*="enter=1"], a[href*="window.print"],
    button, input[type="submit"], .ajaxsubmit { display: none !important; }
    body { font-size: 11pt; }
    table { page-break-inside: auto; }
    tr { page-break-inside: avoid; }
}
</style>';

end_page(true);
