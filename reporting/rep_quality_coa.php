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
 * Certificate of Analysis (COA) PDF Report.
 *
 * Generates a PDF Certificate of Analysis for a completed quality inspection.
 * Accepts ?inspection_id=N via GET parameter.
 *
 * Uses the FrontReport PDF framework.
 */
$page_security = 'SA_QC_INSPECTIONS';
$path_to_root = '..';

include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/includes/date_functions.inc');
include_once($path_to_root . '/includes/data_checks.inc');
include_once($path_to_root . '/inventory/includes/db/quality_inspection_db.inc');
include_once($path_to_root . '/inventory/includes/inventory_db.inc');

// Get inspection ID from GET or POST
$inspection_id = 0;
if (isset($_GET['inspection_id']))
	$inspection_id = (int)$_GET['inspection_id'];
elseif (isset($_POST['PARAM_0']))
	$inspection_id = (int)$_POST['PARAM_0'];

if (!$inspection_id) {
	display_error(_('No inspection ID specified.'));
	exit;
}

print_coa_report($inspection_id);

/**
 * Generate and output the Certificate of Analysis PDF.
 *
 * @param int $inspection_id Quality inspection ID
 * @return void
 */
function print_coa_report($inspection_id)
{
	global $path_to_root;

	include_once($path_to_root . '/reporting/includes/pdf_report.inc');

	$coa = get_coa_data($inspection_id);
	if (!$coa) {
		display_error(_('Inspection data not found.'));
		return;
	}

	$insp = $coa['inspection'];
	$readings = $coa['readings'];
	$counts = $coa['counts'];
	$supplier_name = $coa['supplier_name'];

	// Setup report
	$orientation = 'P';
	$dec = user_qty_dec();

	$cols = array(0, 25, 165, 235, 385, 480, 530);

	$headers = array(
		_('#'),
		_('Parameter'),
		_('Type'),
		_('Specification'),
		_('Reading'),
		_('P/F')
	);

	$aligns = array('left', 'left', 'left', 'left', 'left', 'center');

	// Build params display
	$result_label = get_qc_result_label($insp['result']);
	$type_label = get_qc_type_label($insp['inspection_type']);

	$params = array(
		0 => _('Certificate of Analysis'),
		1 => array('text' => _('Inspection'), 'from' => '#' . $inspection_id, 'to' => ''),
		2 => array('text' => _('Item'), 'from' => $insp['stock_id'] . ' — ' . $insp['item_description'], 'to' => ''),
		3 => array('text' => _('Result'), 'from' => $result_label, 'to' => ''),
	);

	$rep = new FrontReport(
		_('Certificate of Analysis'),
		'CertificateOfAnalysis_' . $inspection_id,
		user_pagesize(),
		9,
		$orientation
	);

	$rep->Font();
	// The first page has the inspection details above the readings, so only later pages start with the column titles.
	$rep->Info($params, $cols, array(), $aligns);
	$rep->NewPage();
	$rep->headers = $headers;

	// Header section
	$rep->fontSize += 2;
	$rep->Font('bold');
	$rep->TextCol(0, 6, _('CERTIFICATE OF ANALYSIS'));
	$rep->Font();
	$rep->fontSize -= 2;
	$rep->NewLine(2);

	// Inspection details section
	$details = array(
		array(_('Document No:'), sprintf('COA-%06d', $inspection_id)),
		array(_('Item Code:'), $insp['stock_id']),
		array(_('Description:'), $insp['item_description']),
		array(_('Inspection Type:'), $type_label),
		array(_('Overall Result:'), strtoupper($result_label)),
		array(_('Qty Inspected:'), number_format2($insp['inspected_qty'], $dec) . ' ' . $insp['units']),
		array(_('Accepted:'), number_format2($insp['accepted_qty'], $dec)),
		array(_('Rejected:'), number_format2($insp['rejected_qty'], $dec)),
		array(_('Batch / Lot:'), $insp['batch_no']),
		array(_('Serial Number:'), $insp['serial_no']),
		array(_('Supplier:'), $supplier_name),
		array(_('GRN Reference:'), $insp['trans_type'] == ST_SUPPRECEIVE ? '#' . $insp['trans_no'] : ''),
		array(_('Inspection Date:'), $insp['inspection_date'] ? sql2date($insp['inspection_date']) : ''),
		array(_('Completed:'), $insp['completion_date'] ? sql2date($insp['completion_date']) : ''),
		array(_('Inspector:'), $insp['inspector_name'])
	);
	foreach ($details as $detail) {
		if ((string)$detail[1] === '')
			continue;
		$rep->Font('bold');
		$rep->TextCol(0, 2, $detail[0]);
		$rep->Font();
		$rep->TextColLines(2, 6, $detail[1]);
	}
	$rep->NewLine();

	// Separator line
	$rep->Line($rep->row);
	$rep->NewLine(2);

	// Readings table header
	$rep->Font('bold');
	foreach ($headers as $column => $header)
		$rep->TextCol($column, $column + 1, $header);
	$rep->Font();
	$rep->NewLine();
	$rep->Line($rep->row);
	$rep->NewLine();

	// Readings
	$seq = 1;
	foreach ($readings as $r) {
		// Specification column
		$spec = '';
		if ($r['parameter_type'] === 'numeric') {
			$min = ($r['min_value'] !== null) ? number_format2($r['min_value'], 4) : '—';
			$max = ($r['max_value'] !== null) ? number_format2($r['max_value'], 4) : '—';
			$spec = $min . ' - ' . $max;
			if ($r['unit'])
				$spec .= ' ' . $r['unit'];
		} elseif ($r['parameter_type'] === 'list') {
			if ($r['acceptable_values']) {
				$decoded = html_entity_decode($r['acceptable_values'], ENT_QUOTES, 'UTF-8');
				$list = json_decode($decoded, true);
				if (is_array($list)) $spec = implode(', ', $list);
			}
		} elseif ($r['parameter_type'] === 'boolean') {
			$spec = _('Pass / Fail');
		} else {
			$spec = '—';
		}
		if ($r['parameter_type'] === 'boolean')
			$reading = $r['reading_value'] === '1' ? _('Pass') : _('Fail');
		else
			$reading = $r['reading_value'];

		// Every cell wraps, and the next reading starts below the longest one.
		$rep->NewLine(0, 3);
		$top = $bottom = $rep->row;
		foreach (array($seq++, $r['parameter_name'], get_qc_parameter_type_label($r['parameter_type']), $spec, $reading, strtoupper($r['result'])) as $column => $cell) {
			$rep->row = $top;
			$rep->TextColLines($column, $column + 1, (string)$cell);
			$bottom = min($bottom, $rep->row);
		}
		$rep->row = $bottom;
	}

	if (empty($readings)) {
		$rep->TextCol(0, 6, _('No readings recorded.'));
		$rep->NewLine();
	}
	$rep->headers = array();

	// Separator
	$rep->Line($rep->row);
	$rep->NewLine(2);

	// Summary
	$rep->Font('bold');
	$rep->TextCol(0, 2, _('Summary:'));
	$rep->Font();
	$rep->TextColLines(2, 6, sprintf(
		_('%d readings — %d pass, %d fail'),
		$counts['total'], $counts['pass'], $counts['fail']
	));
	$rep->NewLine();

	// Overall conclusion
	$rep->Font('bold');
	$rep->TextCol(0, 2, _('Conclusion:'));
	$rep->Font();
	if ($insp['result'] === 'pass') {
		$rep->TextColLines(2, 6, _('This material/product has been inspected and meets all specified quality requirements.'));
	} elseif ($insp['result'] === 'fail') {
		$rep->TextColLines(2, 6, _('This material/product has been inspected and does NOT meet specified quality requirements.'));
	} elseif ($insp['result'] === 'partial') {
		$rep->TextColLines(2, 6, _('This material/product has been inspected with partial compliance to quality requirements.'));
	} else {
		$rep->TextColLines(2, 6, _('Inspection pending.'));
	}
	$rep->NewLine(2);

	// Signature lines
	$rep->Line($rep->row, 0, 180);
	$rep->NewLine();
	$rep->fontSize -= 2;
	$rep->TextCol(0, 3, _('Inspected By / Date'));
	$rep->fontSize += 2;
	$rep->NewLine(3);

	$rep->Line($rep->row, 0, 180);
	$rep->NewLine();
	$rep->fontSize -= 2;
	$rep->TextCol(0, 3, _('Approved By / Date'));
	$rep->fontSize += 2;

	// Notes
	if ($insp['notes']) {
		$rep->NewLine(2);
		$rep->Font('bold');
		$rep->TextCol(0, 2, _('Notes:'));
		$rep->Font();
		$rep->TextColLines(2, 6, $insp['notes']);
	}

	$rep->End();
}
