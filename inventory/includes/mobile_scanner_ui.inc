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
 * List the warehouse scanner pages the signed-in user may open, in hub order.
 *
 * Each page keeps its own security area; the hub tiles and the scanner navigation use this one list.
 *
 * @return array Key => array(label, url relative to inventory/mobile/, description, icon as an HTML entity).
 */
function mobile_scanner_operations() {
	$operations = array(
		'receive' => array(_('Receive'), 'scan_receive.php', _('Scan inbound items into bins'), '&#128230;', 'SA_WAREHOUSE_OPERATIONS'),
		'ship' => array(_('Ship'), 'scan_ship.php', _('Scan outbound shipments'), '&#128666;', 'SA_DISPATCH_OPERATIONS'),
		'transfer' => array(_('Transfer'), 'scan_transfer.php', _('Bin-to-bin transfers'), '&#8646;', 'SA_LOCATIONTRANSFER'),
		'count' => array(_('Count'), 'scan_count.php', _('Cycle count verification'), '&#128203;', 'SA_WAREHOUSE_CYCLE_COUNT'),
		'serial' => array(_('Serial Lookup'), 'serial_lookup.php', _('Trace serial number history'), '&#128269;', 'SA_SERIALINQUIRY'),
		'putaway' => array(_('Putaway'), 'bin_putaway.php', _('Put items into bins'), '&#128451;', 'SA_WAREHOUSE_OPERATIONS'),
		'pick' => array(_('Pick List'), 'pick_list.php', _('FEFO-guided order picking'), '&#127919;', 'SA_WAREHOUSE_PICKING'),
	);
	$allowed = array();
	foreach ($operations as $key => $operation) {
		if (user_check_access($operation[4]))
			$allowed[$key] = array($operation[0], $operation[1], $operation[2], $operation[3]);
	}
	return $allowed;
}

/**
 * Print the navigation between the warehouse scanner pages: the scanner home and each operation the user may open.
 *
 * The page renderer prints the page title, so a scanner page adds only this navigation above its steps.
 *
 * @param string $active Key of the page being shown ('hub' for the scanner home, else a mobile_scanner_operations() key).
 * @return void
 */
function mobile_scanner_navigation($active) {
	$links = array('hub' => array(_('Scanner home'), 'index.php'));
	foreach (mobile_scanner_operations() as $key => $operation)
		$links[$key] = array($operation[0], $operation[1]);
	section_navigation($links, $active, _('Warehouse scanner'));
}

/** Show the assigned destination and carry forward the progress seen by the operator. */
function mobile_operation_selector($type)
{
	echo '<div class="mobile-field"><label for="operation_line">'._('Warehouse task').'</label>';
	echo '<select id="operation_line"><option value="">'._('Select a task').'</option>';
	$rows = mobile_operation_lines($type);
	while ($line = db_fetch($rows)) {
		$label = sprintf($type === 'ship' ? _('Delivery #%d · Task #%d · %s · %s → %s') : _('GRN #%d · Task #%d · %s · %s → %s'), $line['source_doc_no'], $line['op_id'],
			trim($line['stock_id'].' '.$line['batch_no'].' '.$line['serial_no']),
			$line['qty_planned'] - $line['qty_done'], $line['destination']);
		echo '<option value="'.(int)$line['line_id'].'" data-site="'.htmlspecialchars($line['site']).'"
			data-done="'.(float)$line['qty_done'].'">'.htmlspecialchars($label).'</option>';
	}
	echo '</select></div>';
	?>
	<script>
	(function() {
		var site = document.getElementById('loc_code');
		var task = document.getElementById('operation_line');
		function filterTasks() {
			task.value = '';
			Array.from(task.options).forEach(function(option) {
				if (option.value) option.hidden = option.disabled = option.dataset.site !== site.value;
			});
		}
		site.addEventListener('change', filterTasks);
		filterTasks();
	})();
	</script>
	<?php
}
