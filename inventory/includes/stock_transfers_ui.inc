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
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/ui/items_cart.inc');
include_once($path_to_root.'/inventory/includes/db/serial_batch_db.inc');

//--------------------------------------------------------------------------------

function add_to_order(&$order, $new_item, $new_item_qty, $standard_cost) {
	$kit = get_item_kit($new_item);
	while ($item = db_fetch($kit)) {
		if ($order->find_cart_item($item['stock_id']))
			display_error(_('For Part :').$item['stock_id'].' '.'This item is already on this document. You can change the quantity on the existing line if necessary.');
		else
			$order->add_to_cart (count($order->line_items), $item['stock_id'], $new_item_qty * $item['quantity'], $standard_cost);
	}
}

//--------------------------------------------------------------------------------

function display_order_header(&$order) {
	global $Refs;

	start_outer_table(TABLESTYLE2, "data-order-header='1'");

	table_section(1);
	
	locations_list_row(_('From Location:'), 'FromStockLocation', null, false, false, $order->fixed_asset);
	locations_list_row(_('To Location:'), 'ToStockLocation', null, false, false, $order->fixed_asset);

	table_section(2);

	date_row(_('Date:'), 'AdjDate', '', true);

	ref_row(_('Reference:'), 'ref', '', $Refs->get_next(ST_LOCTRANSFER, null, array('date'=>get_post('AdjDate'), 'location'=> get_post('FromStockLocation'))), false, ST_LOCTRANSFER);
	hidden('ref_original_auto', get_post('ref'));

	end_outer_table(1);
}

//---------------------------------------------------------------------------------

function display_transfer_items($title, &$order) {
	global $path_to_root;

	display_heading($title);
	div_start('items_table');
	start_table(TABLESTYLE, "width='80%'");
	$th = array(_('Item Code'), _('Item Description'), _('Quantity'), _('Unit'), '');
	if (!$order->fixed_asset && count($order->line_items)) $th[] = '';
	table_header($th);
	$k = 0;  //row colour counter

	$low_stock = $order->check_qoh($_POST['FromStockLocation'], $_POST['AdjDate'], true);
	$id = find_submit('Edit');
	foreach ($order->line_items as $line_no=>$stock_item) {

		if ($id != $line_no) {
			if (in_array($stock_item->stock_id, $low_stock))
				start_row("class='stockmankobg'");	// notice low stock status
			else 
				alt_table_row_color($k);

			if ($order->fixed_asset)
				label_cell($stock_item->stock_id);
			else
				view_stock_status_cell($stock_item->stock_id);
			label_cell($stock_item->item_description);
			qty_cell($stock_item->quantity, false, get_qty_dec($stock_item->stock_id));
			label_cell($stock_item->units);

			if (!$order->fixed_asset)
				edit_button_cell('Edit'.$line_no, _('Edit'), _('Edit document line'));
			delete_button_cell('Delete'.$line_no, _('Delete'), _('Remove line from document'));
			end_row();

			// --- Serial/batch tracking panel for tracked items ---
			if (!$order->fixed_asset) {
				$tracking_mode = get_item_tracking_mode($stock_item->stock_id);
				$has_serial = ($tracking_mode === 'serial' || $tracking_mode === 'serial_batch');
				$has_batch = ($tracking_mode === 'batch' || $tracking_mode === 'serial_batch');

				if ($has_serial || $has_batch) {
					$track_colspan = count($th) - 1;
					echo '<tr class="tracking_panel">';
					echo '<td></td>';
					echo '<td colspan="' . $track_colspan . '" style="padding:4px 8px; background:#f7f9fc; border-left:3px solid #5b9bd5;">';

					if ($has_serial) {
						$serial_key = 'transfer_serial_' . $line_no;
						$serial_val = isset($_POST[$serial_key]) ? $_POST[$serial_key] : '';
						echo '<div style="margin-bottom:4px;">';
						echo '<label style="font-weight:bold; color:#2c5aa0;"><i class="fa fa-barcode"></i> ';
						echo _('Serial Numbers') . ' <small>(' . _('select serials at source location') . ')</small></label><br>';
						echo '<textarea name="' . $serial_key . '" id="' . $serial_key . '" '
							. 'rows="3" cols="50" style="width:400px; font-family:monospace; font-size:12px;" '
							. 'placeholder="' . _('Enter serial numbers (one per line or comma-separated)') . '">'
							. htmlspecialchars($serial_val, ENT_QUOTES) . '</textarea>';
						echo '</div>';
					}

					if ($has_batch) {
						$batch_key = 'transfer_batch_' . $line_no;
						$batch_val = isset($_POST[$batch_key]) ? $_POST[$batch_key] : '';
						echo '<div style="margin-bottom:4px;">';
						echo '<label style="font-weight:bold; color:#2c5aa0;"><i class="fa fa-cubes"></i> ';
						echo _('Batch/Lot Allocation') . ' <small>(' . _('format: batch_id:qty per line') . ')</small></label><br>';
						echo '<textarea name="' . $batch_key . '" id="' . $batch_key . '" '
							. 'rows="2" cols="50" style="width:400px; font-family:monospace; font-size:12px;" '
							. 'placeholder="' . _('e.g. 5:100 or batch_id:qty per line') . '">'
							. htmlspecialchars($batch_val, ENT_QUOTES) . '</textarea>';
						echo '</div>';
					}

					echo '</td></tr>';
				}
			}
			// --- End tracking panel ---
		}
		else
			transfer_edit_item_controls($order, $line_no);
	}

	if ($id == -1)
		transfer_edit_item_controls($order);

	end_table();
	if ($low_stock)
		display_note(_('Marked items have insufficient quantities in stock as on day of transfer.'), 0, 1, "class='stockmankofg'");
	div_end();
}

//---------------------------------------------------------------------------------

function transfer_edit_item_controls(&$order, $line_no=-1) {
	global $Ajax;
	start_row();

	$id = find_submit('Edit');
	if ($line_no != -1 && $line_no == $id) {
		$_POST['stock_id'] = $order->line_items[$id]->stock_id;
		$_POST['qty'] = qty_format($order->line_items[$id]->quantity, $order->line_items[$id]->stock_id, $dec);
		$_POST['units'] = $order->line_items[$id]->units;

		hidden('stock_id', $_POST['stock_id']);
		label_cell($_POST['stock_id']);
		label_cell($order->line_items[$id]->item_description);
		$Ajax->activate('items_table');
	}
	else {
		if ($order->fixed_asset)
			stock_disposable_fa_list_cells(null, 'stock_id', null, false, true, $order->line_items);
		else
			echo sales_items_list('stock_id', null, false, true,
				'', array('cells' => true, 'max' => 50), true);

		if (list_updated('stock_id')) {
			$Ajax->activate('units');
			$Ajax->activate('qty');
		}

		$item_info = get_item_edit_info($_POST['stock_id']);

		$dec = isset($item_info['decimals']) ? $item_info['decimals'] : user_qty_dec();
		$_POST['qty'] = number_format2(0, $dec);
		$_POST['units'] = isset($item_info['units']) ? $item_info['units'] : '';
	}

	if ($order->fixed_asset) {
		hidden('qty', 1);
		qty_cell(1, false, 0);
	}
	else
		small_qty_cells(null, 'qty', $_POST['qty'], null, null, $dec, _('Quantity'), \Notrinos\Inventory\WholeUnits::limited($_POST['stock_id']));

	label_cell($_POST['units'], '', 'units');

	if ($id != -1) {
		button_cell('UpdateItem', _('Update'), _('Confirm changes'), ICON_UPDATE);
		button_cell('CancelItemChanges', _('Cancel'), _('Cancel changes'), ICON_CANCEL);
		hidden('LineNo', $line_no);
		set_focus('qty');
	}
	else
		submit_cells('AddItem', _('Add Item'), 'colspan=2', _('Add new item to document'), true);

	end_row();
}

//---------------------------------------------------------------------------------

function transfer_options_controls() {
	echo '<br>';
	start_table();

	textarea_row(_('Memo'), 'memo_', null, 50, 3);

	end_table(1);
}
