<?php

/** Maintain the ordered work centre operations for an active manufactured item. */

use Notrinos\Manufacturing\MaterialPlanData;

$page_security = 'SA_BOM';
$path_to_root = '../..';
$help_context = 'Manufacturing'; // Help on access denial, before the page selects its own topic.
include_once $path_to_root.'/includes/session.inc';
include_once $path_to_root.'/includes/ui.inc';

page(_($help_context = 'Production Routings'));
check_db_has_bom_stock_items(_('There are no manufactured or kit items defined in the system.'));

if (list_updated('stock_id')) {
    $Ajax->activate('_page_body');
}
$centres = array_column(MaterialPlanData::centres(), null, 'id');
$stock_id = get_post('stock_id', '');
$stock_id = is_string($stock_id) ? $stock_id : '';
$_POST['stock_id'] = $stock_id;
$route = MaterialPlanData::itemRouting($stock_id);
$limit = 12;
$editing = isset($_POST['SaveRouting']);
$valid = true;
if ($editing) {
    $new_route = [];
    for ($row = 0; $row < $limit; ++$row) {
        $centre = get_post('centre_'.$row, '');
        $setup = get_post('setup_'.$row, '');
        $run = get_post('run_'.$row, '');
        if (!is_string($centre) || !is_string($setup) || !is_string($run)) {
            $valid = false;
            unset($_POST['centre_'.$row], $_POST['setup_'.$row], $_POST['run_'.$row]);
            break;
        }
        if ($centre === '' && $setup === '' && $run === '') {
            continue;
        }
        $registered = $centres[$centre] ?? null;
        $unchanged = (int) ($route[$row]['centre'] ?? 0) === (int) $centre;
        if (!$registered || ($registered['inactive'] && !$unchanged)
            || !preg_match('/\A[0-9]{1,5}\z/D', $setup)
            || !preg_match('/\A[0-9]{1,5}\z/D', $run)
            || (int) $setup + (int) $run === 0) {
            $valid = false;
            break;
        }
        $new_route[] = ['centre' => (int) $centre, 'setup' => (int) $setup, 'run' => (int) $run];
    }
    if (!$valid) {
        display_error(_('Each operation needs a work centre and whole minutes for setup and run, with at least one minute.'));
    } elseif ($stock_id !== get_post('route_item', '') || !is_string(get_post('route_revision', ''))
        || !MaterialPlanData::saveRouting($stock_id, $new_route, get_post('route_revision', ''))) {
        display_error(_('The routing could not be saved. Reload the item before trying again.'));
        $valid = false;
    } else {
        $route = $new_route;
        display_notification(_('Production routing saved.'));
    }
}

start_form();
start_table(TABLESTYLE_NOBORDER);
stock_manufactured_items_list_row(_('Manufactured item:'), 'stock_id', $stock_id, false, true);
end_table(1);
$stock_id = get_post('stock_id', '');
if ($stock_id !== '') {
    if (!$editing || $valid) {
        $route = MaterialPlanData::itemRouting($stock_id);
        for ($row = 0; $row < $limit; ++$row) {
            $_POST['centre_'.$row] = $route[$row]['centre'] ?? '';
            $_POST['setup_'.$row] = $route[$row]['setup'] ?? '';
            $_POST['run_'.$row] = $route[$row]['run'] ?? '';
        }
    }
    hidden('route_item', $stock_id);
    $revision = get_post('route_revision', '');
    hidden('route_revision', $editing && !$valid && is_string($revision) ? $revision : MaterialPlanData::revision($route));
    display_note(_('Operations run in the order shown. Set a setup time per lot and a run time per unit. Leave unused rows blank.'));
    start_table(TABLESTYLE);
    table_header([_('Operation'), _('Work Centre'), _('Setup minutes per lot'), _('Run minutes per unit')]);
    for ($row = 0; $row < $limit; ++$row) {
        start_row();
        label_cell($row + 1);
        workcenter_list_cells(null, 'centre_'.$row, null, _('Select a work centre'));
        text_cells(null, 'setup_'.$row, null, 6, 5, _('Setup minutes per lot'));
        text_cells(null, 'run_'.$row, null, 6, 5, _('Run minutes per unit'));
        end_row();
    }
    end_table(1);
    submit_center('SaveRouting', _('Save Routing'), true);
}
end_form();
end_page();
