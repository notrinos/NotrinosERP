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
 * Mobile Pick List — FEFO-guided picking workflow.
 *
 * Shows pending pick operations with guided bin-by-bin walking
 * path. Supports batch/serial selection with FEFO priority.
 *
 * Steps: 1. Browse picks → 2. Walk to bin → 3. Confirm pick → loop
 */

$page_security = 'SA_WAREHOUSE_PICKING';
$path_to_root = '../..';

include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/inventory/includes/mobile_scanner_ui.inc');

$_SESSION['page_title'] = _($help_context = 'Mobile Pick List');

$js = '';
add_js_file('barcode_scanner.js');
add_js_ufile($path_to_root . '/inventory/mobile/mobile_helper.js?v=' . filemtime(dirname(__FILE__) . '/mobile_helper.js'));

page($_SESSION['page_title'], false, false, '', $js, false,
	$path_to_root . '/inventory/mobile/mobile.css');

include_once($path_to_root . '/includes/ui.inc');
include_once($path_to_root . '/inventory/warehouse/includes/db/warehouse_locations_db.inc');

$wms_locs = get_wms_enabled_locations();
$loc_options = '';
while ($loc = db_fetch($wms_locs)) {
	$loc_options .= '<option value="' . htmlspecialchars($loc['loc_code']) . '">'
		. htmlspecialchars($loc['loc_code'] . ' — ' . $loc['location_name']) . '</option>';
}
?>

<div class="mobile-page" id="mobile-pick">

	<?php mobile_scanner_navigation('pick'); ?>

	<div class="mobile-steps">
		<div class="mobile-step active" id="step-ind-1">
			<span class="mobile-step-num">1</span> <?php echo _('Select'); ?>
		</div>
		<div class="mobile-step" id="step-ind-2">
			<span class="mobile-step-num">2</span> <?php echo _('Pick'); ?>
		</div>
		<div class="mobile-step" id="step-ind-3">
			<span class="mobile-step-num">3</span> <?php echo _('Done'); ?>
		</div>
	</div>

	<div class="mobile-field">
		<label><?php echo _('Warehouse'); ?></label>
		<select id="loc_code"><?php echo $loc_options; ?></select>
	</div>

	<!-- Step 1: Browse Pending Picks -->
	<div id="step1">
		<button type="button" class="mobile-btn mobile-btn-primary" onclick="loadPicks()">
			<?php echo _('Load Pending Picks'); ?>
		</button>
		<div id="picks-list"></div>
	</div>

	<!-- Step 2: Pick Items -->
	<div id="step2" style="display:none;">
		<div class="mobile-card" id="pick-header"></div>

		<!-- Pick lines -->
		<div id="pick-lines"></div>

		<!-- Current pick line -->
		<div class="mobile-card" id="current-pick" style="display:none;">
			<div class="mobile-card-title"><?php echo _('Current Pick'); ?></div>
			<div id="current-pick-info"></div>

			<div class="mobile-scan-area" style="margin-top:8px;">
				<label><?php echo _('Scan Bin to Confirm'); ?></label>
				<input type="text" class="mobile-scan-input" id="pick_bin_confirm"
					placeholder="<?php echo _('Scan bin barcode...'); ?>" autocomplete="off">
			</div>

			<div class="mobile-field">
				<label><?php echo _('Picked Qty'); ?></label>
				<input type="number" id="pick_qty" value="0" min="0" step="any"
					style="font-size:20px; text-align:center;">
			</div>

			<div id="pick-serial-field" style="display:none;">
				<div class="mobile-field">
					<label><?php echo _('Serial #'); ?></label>
					<input type="text" id="pick_serial" placeholder="<?php echo _('Scan serial'); ?>">
				</div>
			</div>

			<div id="pick-batch-field" style="display:none;">
				<div class="mobile-field">
					<label><?php echo _('Batch #'); ?></label>
					<input type="text" id="pick_batch" placeholder="<?php echo _('Scan batch'); ?>">
				</div>
			</div>

			<button type="button" class="mobile-btn mobile-btn-success" onclick="confirmPick()">
				<?php echo _('Confirm Pick'); ?>
			</button>
			<div id="pick-result"></div>
		</div>

		<div class="mobile-btn-row" style="margin-top:12px;">
			<button type="button" class="mobile-btn mobile-btn-secondary" onclick="goStep(1)">
				<?php echo _('Back to List'); ?>
			</button>
		</div>
	</div>

	<!-- Step 3: Completed -->
	<div id="step3" style="display:none;">
		<div class="mobile-result mobile-result-success">
			<?php echo _('All items picked successfully!'); ?>
		</div>
		<button type="button" class="mobile-btn mobile-btn-primary" onclick="goStep(1)">
			<?php echo _('Pick Next Order'); ?>
		</button>
	</div>

</div>

<script>
var mh = new MobileHelper({ ajaxUrl: 'mobile_ajax.php' });
var currentOp = null;
var currentLineIdx = 0;
var pickLines = [];

function goStep(n) {
	for (var i = 1; i <= 3; i++)
		document.getElementById('step' + i).style.display = (i === n) ? '' : 'none';
	mh.setStep(n, 3);
	if (n === 1) loadPicks();
}

function loadPicks() {
	var loc = document.getElementById('loc_code').value;
	mh.showLoading('picks-list');

	mh.post('get_pending_picks', { loc_code: loc }, function(resp) {
		if (resp.success && resp.operations && resp.operations.length > 0) {
			var html = '<ul class="mobile-list">';
			for (var i = 0; i < resp.operations.length; i++) {
				var op = resp.operations[i];
				var lineCount = (op.lines ? op.lines.length : 0);
				html += '<li class="mobile-list-item" data-op-idx="' + i + '" onclick="selectPick(' + i + ')">';
				html += '<div class="mobile-list-item-main">';
				html += '<div class="mobile-list-item-title">Pick #' + op.op_id + '</div>';
				html += '<div class="mobile-list-item-sub">Delivery #' + (op.source_doc_no || '') + (op.wave_id ? ' — Wave #' + op.wave_id : '') + ' — ' + lineCount + ' line(s)</div>';
				html += '</div>';
				html += '<div class="mobile-list-item-action">&#8250;</div>';
				html += '</li>';
			}
			html += '</ul>';
			document.getElementById('picks-list').innerHTML = html;

			// Store ops for selection
			window._pickOps = resp.operations;
		} else {
			document.getElementById('picks-list').innerHTML =
				'<div class="mobile-empty"><div class="mobile-empty-icon">&#128230;</div>' +
				'<div class="mobile-empty-text">No pending picks</div></div>';
		}
	});
}

function selectPick(idx) {
	if (!window._pickOps || !window._pickOps[idx]) return;
	currentOp = window._pickOps[idx];
	pickLines = currentOp.lines || [];
	currentLineIdx = 0;

	document.getElementById('pick-header').innerHTML =
		'<div class="mobile-card-title">Pick #' + currentOp.op_id + '</div>' +
		mh.cardRow('Delivery', '#' + (currentOp.source_doc_no || '')) +
		mh.cardRow('Lines', pickLines.length);

	showPickLines();
	goStep(2);
}

function selectLine(idx) {
	if (pickLines[idx].open <= 0) return;
	currentLineIdx = idx;
	showPickLines();
}

function showPickLines() {
	var html = '';
	for (var i = 0; i < pickLines.length; i++) {
		var line = pickLines[i];
		var badge = (line.open <= 0) ? mh.badge('Picked', 'green') :
			(i === currentLineIdx) ? mh.badge('Next', 'blue') : '';

		html += '<div class="mobile-list-item" onclick="selectLine(' + i + ')">';
		html += '<div class="mobile-list-item-main">';
		html += '<div class="mobile-list-item-title">' + mh.escapeHtml(line.stock_id) + ' ' + badge + '</div>';
		html += '<div class="mobile-list-item-sub">Open: ' + line.open + (line.done ? ' — Picked: ' + line.done : '') +
			(line.bin_code ? ' — Bin: ' + mh.escapeHtml(line.bin_code) : '') + '</div>';
		html += '</div></div>';
	}
	document.getElementById('pick-lines').innerHTML = html;

	if (currentLineIdx < pickLines.length) {
		var cl = pickLines[currentLineIdx];
		document.getElementById('current-pick').style.display = '';
		document.getElementById('current-pick-info').innerHTML =
			mh.cardRow('Item', cl.stock_id) +
			mh.cardRow('Open', String(cl.open)) +
			mh.cardRow('From Bin', cl.bin_code || 'Not recorded') +
			(cl.serial_no ? mh.cardRow('Serial', cl.serial_no) : '') +
			(cl.batch_no ? mh.cardRow('Batch', cl.batch_no) : '');
		document.getElementById('pick_qty').value = cl.open;
		document.getElementById('pick_bin_confirm').value = '';
		document.getElementById('pick_serial').value = '';
		document.getElementById('pick_batch').value = '';
		document.getElementById('pick-serial-field').style.display = cl.serial_no ? '' : 'none';
		document.getElementById('pick-batch-field').style.display = cl.batch_no ? '' : 'none';
		mh.focusScan('pick_bin_confirm');
	} else {
		document.getElementById('current-pick').style.display = 'none';
		goStep(3);
	}
}

function confirmPick() {
	if (currentLineIdx >= pickLines.length) return;
	var line = pickLines[currentLineIdx];

	mh.showLoading('pick-result');
	mh.post('confirm_pick', {
		line_id: line.line_id,
		expected_done: line.done,
		loc_code: document.getElementById('loc_code').value,
		bin_code: document.getElementById('pick_bin_confirm').value.trim(),
		qty: document.getElementById('pick_qty').value,
		serial_no: document.getElementById('pick_serial').value.trim(),
		batch_no: document.getElementById('pick_batch').value.trim()
	}, function(resp) {
		if (!resp.success) {
			mh.showResult('pick-result', resp.error, 'error');
			mh.toast(resp.error, 'error');
			return;
		}
		mh.toast(resp.message, 'success');
		line.done = resp.done;
		line.open = resp.open;
		// A short pick stays open. Tap another line to go on with that one.
		if (line.open > 0)
			mh.showResult('pick-result', resp.message, 'info');
		else {
			mh.clearResult('pick-result');
			currentLineIdx = 0;
			while (currentLineIdx < pickLines.length && pickLines[currentLineIdx].open <= 0) currentLineIdx++;
		}
		showPickLines();
	});
}

mh.initScanner(function(code) {
	if (document.getElementById('step2').style.display !== 'none') {
		// The bin comes first, then the serial or batch number of a tracked item.
		var fields = ['pick_bin_confirm', 'pick-serial-field', 'pick-batch-field'].map(function(id) { return document.getElementById(id); });
		var next = fields.filter(function(field) {
			var input = field.tagName === 'INPUT' ? field : field.querySelector('input');
			return field.style.display !== 'none' && !input.value.trim();
		})[0] || fields[0];
		(next.tagName === 'INPUT' ? next : next.querySelector('input')).value = code;
		if (!fields.some(function(field) { return field.style.display !== 'none' && !(field.tagName === 'INPUT' ? field : field.querySelector('input')).value.trim(); }))
			confirmPick();
	}
});

document.getElementById('pick_bin_confirm').addEventListener('keydown', function(e) {
	if (e.key === 'Enter') { e.preventDefault(); confirmPick(); }
});
</script>

<?php end_page(); ?>
