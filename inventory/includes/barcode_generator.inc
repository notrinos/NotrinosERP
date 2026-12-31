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
 * Barcode / QR Code Generation Library
 *
 * Generates barcode images (PNG) for display and PDF labels.
 * Supports: Code128, Code39, EAN-13, EAN-8, QR Code (via GD)
 * Uses TCPDF's TCPDFBarcode class for 1D barcodes.
 *
 * Dependencies: reporting/includes/tcpdf.php (loads the TCPDFBarcode class)
 *               GD extension for PNG output
 */

/**
 * Get supported barcode types and their display labels.
 *
 * @return array Associative array of type_code => display_label
 */
function get_barcode_types() {
	return array(
		'C128B'   => _('Code 128'),
		'C39'     => _('Code 39'),
		'EAN13'   => _('EAN-13'),
		'EAN8'    => _('EAN-8'),
		'UPCA'    => _('UPC-A'),
		'QRCODE'  => _('QR Code'),
		'DATAMATRIX' => _('Data Matrix'),
		'GS1-128' => _('GS1-128'),
	);
}

/**
 * Get the user's preferred default barcode format from tracking settings.
 *
 * @return string Barcode type code (default: 'C128B')
 */
function get_default_barcode_format() {
	$pref = get_company_pref('barcode_format');
	if ($pref) {
		$map = array(
			'code128'    => 'C128B',
			'code39'     => 'C39',
			'ean13'      => 'EAN13',
			'ean8'       => 'EAN8',
			'qrcode'     => 'QRCODE',
			'datamatrix' => 'DATAMATRIX',
		);
		return isset($map[$pref]) ? $map[$pref] : 'C128B';
	}
	return 'C128B';
}

/**
 * Content and library type of a 1D barcode. GS1-128 is Code 128 with FNC1 at the start and after each value of variable length.
 *
 * @param string $code Data, for GS1-128 with its identifiers in parentheses
 * @param string $type Barcode type code
 * @return array Data and library type
 */
function get_linear_barcode_content($code, $type) {
	if ($type !== 'GS1-128')
		return array($code, $type);
	$function_1 = chr(241); // FNC1 for the library
	if (!preg_match_all('/\((\d{2,4})\)([^(]*)/', $code, $fields, PREG_SET_ORDER))
		return array($function_1 . $code, 'C128');
	global $path_to_root;
	require_once $path_to_root.'/inventory/includes/gs1_standards.inc';
	if (implode('', array_column($fields, 0)) !== $code)
		return array(false, 'C128');
	foreach ($fields as $field) {
		if (!gs1_trace_fields_are_valid(array($field[1] => $field[2])))
			return array(false, 'C128');
	}
	$fixed_length = array('00', '01', '02', '11', '12', '13', '15', '16', '17', '20');
	$data = $function_1;
	foreach ($fields as $position => $field)
		$data .= $field[1] . $field[2]
			. ($position < count($fields) - 1 && !in_array($field[1], $fixed_length, true) ? $function_1 : '');
	return array($data, 'C128');
}

/**
 * Bars of a 1D barcode.
 *
 * @param string $code Data to encode
 * @param string $type Barcode type code
 * @return array|false Bars as the library describes them, or false when the type cannot hold the data
 */
function get_linear_barcode_bars($code, $type) {
	global $path_to_root;

	// The PDF library provides the TCPDFBarcode class.
	include_once($path_to_root . '/reporting/includes/tcpdf.php');
	list($data, $library_type) = get_linear_barcode_content($code, $type);
	if ($data === false)
		return false;
	// TCPDF otherwise uppercases Code 39 and pads short retail identifiers.
	if ($type === 'C39' && !preg_match('~^[0-9A-Z .$/+%-]+$~D', $data))
		return false;
	$lengths = ['EAN13' => 13, 'EAN8' => 8, 'UPCA' => 12];
	if (isset($lengths[$type])) {
		require_once $path_to_root.'/inventory/includes/gs1_standards.inc';
		if (strlen($data) !== $lengths[$type] || !validate_gtin_check_digit($data))
			return false;
	}
	$barcode = new TCPDFBarcode($data, $library_type);
	$bars = $barcode->getBarcodeArray();
	return is_array($bars) && !empty($bars['bcode']) && $bars['maxw'] > 0 ? $bars : false;
}

/**
 * Modules of a QR code.
 *
 * @param string $data Data to encode
 * @return array|false Rows of 1 (dark) and 0, or false when the data does not fit
 */
function get_matrix_barcode_modules($data, $type) {
	global $path_to_root;

	include_once($path_to_root . '/reporting/includes/tcpdf.php');
	$barcode = new TCPDF2DBarcode($data, $type === 'DATAMATRIX' ? 'DATAMATRIX' : 'QRCODE,M');
	$modules = $barcode->getBarcodeArray();
	return is_array($modules) && !empty($modules['bcode']) ? $modules['bcode'] : false;
}

/**
 * Whether a barcode type can hold the data of a label.
 *
 * @param string $code Data to encode
 * @param string $type Barcode type code
 * @return bool
 */
function can_encode_barcode($code, $type) {
	return $code !== '' && isset(get_barcode_types()[$type])
		&& (in_array($type, array('QRCODE', 'DATAMATRIX'), true) ? get_matrix_barcode_modules($code, $type) : get_linear_barcode_bars($code, $type)) !== false;
}

/**
 * Generate a 1D barcode as a PNG image and output to browser or return as string.
 *
 * Uses TCPDF's TCPDFBarcode class for barcode array generation,
 * then renders to PNG via GD.
 *
 * @param string $code       The data to encode
 * @param string $type       Barcode type (C128A, C128B, C128C, C39, EAN13, EAN8, UPCA, etc.)
 * @param int    $width      Desired image width in pixels (default 300)
 * @param int    $height     Desired image height in pixels (default 80)
 * @param bool   $show_text  Whether to show the code text below the barcode (default true)
 * @param bool   $output     If true, output PNG directly; if false, return PNG string
 * @return string|bool       PNG image data if $output=false, true if output directly, false on error
 */
function generate_1d_barcode($code, $type = 'C128B', $width = 300, $height = 80, $show_text = true, $output = true) {

	if ($code === '') {
		return false;
	}

	$barcode_array = get_linear_barcode_bars($code, $type);

	if (!$barcode_array || !isset($barcode_array['bcode']) || empty($barcode_array['bcode'])) {
		return false;
	}

	// Calculate total barcode width in units
	$total_units = 0;
	foreach ($barcode_array['bcode'] as $bar) {
		$total_units += $bar['w'];
	}

	if ($total_units <= 0) {
		return false;
	}

	// Reserve space for text if needed
	$text_height = $show_text ? 18 : 0;
	$bar_height = $height - $text_height - 4; // 4px top padding
	if ($bar_height < 10) {
		$bar_height = 10;
	}

	// Add quiet zones (10px each side)
	$quiet_zone = 10;
	$bar_area_width = $width - (2 * $quiet_zone);

	// Scale factor: pixels per barcode unit
	$scale = $bar_area_width / $total_units;

	// Create image
	$img = imagecreatetruecolor($width, $height);
	$white = imagecolorallocate($img, 255, 255, 255);
	$black = imagecolorallocate($img, 0, 0, 0);
	imagefill($img, 0, 0, $white);

	// Draw bars
	$x = $quiet_zone;
	foreach ($barcode_array['bcode'] as $bar) {
		$bar_w = round($bar['w'] * $scale);
		if ($bar_w < 1) {
			$bar_w = 1;
		}
		if ($bar['t']) { // bar (not space)
			$bar_h = round($bar_height * $bar['h']);
			$y1 = 2 + round($bar_height * $bar['p']);
			imagefilledrectangle($img, (int)$x, $y1, (int)($x + $bar_w - 1), $y1 + $bar_h - 1, $black);
		}
		$x += $bar_w;
	}

	// Draw text below barcode
	if ($show_text) {
		$text_y = $height - $text_height + 2;
		$font_size = 3; // GD built-in font size (1-5)
		$text_width = imagefontwidth($font_size) * strlen($code);
		$text_x = max(0, (int)(($width - $text_width) / 2));
		imagestring($img, $font_size, $text_x, $text_y, $code, $black);
	}

	if ($output) {
		header('Content-Type: image/png');
		header('Cache-Control: public, max-age=86400');
		imagepng($img);
		return true;
	} else {
		ob_start();
		imagepng($img);
		$data = ob_get_clean();
		return $data;
	}
}

/**
 * Generate a QR code or Data Matrix as a PNG image using GD.
 *
 * The PDF library encodes the data with error correction level M.
 *
 * @param string $data       Data to encode
 * @param int    $size       Module size in pixels (default 6)
 * @param int    $margin     Quiet zone margin in modules (default 4)
 * @param bool   $output     If true, output PNG directly; if false, return PNG string
 * @return string|bool       PNG image data if $output=false, true if output directly, false on error
 */
function generate_qr_code($data, $size = 6, $margin = 4, $output = true, $type = 'QRCODE') {
	if ($data === '') {
		return false;
	}

	$matrix = get_matrix_barcode_modules($data, $type);
	if ($matrix === false) {
		return false;
	}

	$module_count = count($matrix);
	$img_size = ($module_count + 2 * $margin) * $size;

	$img = imagecreatetruecolor($img_size, $img_size);
	$white = imagecolorallocate($img, 255, 255, 255);
	$black = imagecolorallocate($img, 0, 0, 0);
	imagefill($img, 0, 0, $white);

	// Draw modules
	for ($row = 0; $row < $module_count; $row++) {
		for ($col = 0; $col < $module_count; $col++) {
			if (isset($matrix[$row][$col]) && $matrix[$row][$col]) {
				$x = ($col + $margin) * $size;
				$y = ($row + $margin) * $size;
				imagefilledrectangle($img, $x, $y, $x + $size - 1, $y + $size - 1, $black);
			}
		}
	}

	if ($output) {
		header('Content-Type: image/png');
		header('Cache-Control: public, max-age=86400');
		imagepng($img);
		return true;
	} else {
		ob_start();
		imagepng($img);
		$data = ob_get_clean();
		return $data;
	}
}

/**
 * Generate a barcode image (auto-detecting 1D vs QR).
 *
 * @param string $code       Data to encode
 * @param string $type       Barcode type (C128B, C39, EAN13, EAN8, UPCA, QRCODE, DATAMATRIX, GS1-128)
 * @param int    $width      Image width (default 300 for 1D, auto for QR)
 * @param int    $height     Image height (default 80 for 1D, auto for QR)
 * @param bool   $show_text  Show text below 1D barcode (default true)
 * @param bool   $output     If true, output to browser; false, return PNG string
 * @return string|bool       PNG data or true/false
 */
function generate_barcode_image($code, $type = null, $width = 300, $height = 80, $show_text = true, $output = true) {
	if ($type === null) {
		$type = get_default_barcode_format();
	}

	if ($type === 'QRCODE' || $type === 'DATAMATRIX') {
		return generate_qr_code($code, 6, 4, $output, $type);
	}

	return generate_1d_barcode($code, $type, $width, $height, $show_text, $output);
}

/**
 * Get a barcode image as a base64-encoded data URI for inline HTML display.
 *
 * @param string $code   Data to encode
 * @param string $type   Barcode type
 * @param int    $width  Image width
 * @param int    $height Image height
 * @return string|false  Data URI string or false on error
 */
function get_barcode_data_uri($code, $type = null, $width = 300, $height = 80) {
	$png = generate_barcode_image($code, $type, $width, $height, true, false);
	if ($png === false) {
		return false;
	}
	return 'data:image/png;base64,' . base64_encode($png);
}

/**
 * Display an inline barcode image in HTML.
 *
 * @param string $code   Data to encode
 * @param string $type   Barcode type
 * @param int    $width  Display width
 * @param int    $height Display height
 * @param string $alt    Alt text for accessibility
 * @return string HTML img tag
 */
function display_barcode_image($code, $type = null, $width = 300, $height = 80, $alt = '') {
	$uri = get_barcode_data_uri($code, $type, $width, $height);
	if ($uri === false) {
		return '<span class="barcode-error">' . _('Barcode generation failed') . '</span>';
	}
	if (empty($alt)) {
		$alt = htmlspecialchars($code, ENT_QUOTES, 'UTF-8');
	}
	return '<img src="' . $uri . '" alt="' . htmlspecialchars($alt, ENT_QUOTES, 'UTF-8')
		. '" style="max-width:' . (int)$width . 'px; height:auto;" />';
}

/**
 * Size of a label in points (1 inch = 72 points).
 *
 * @param string $label_size small, medium or large
 * @return array w and h
 */
function get_barcode_label_size($label_size) {
	$sizes = array(
		'small'  => array('w' => 144, 'h' => 72),   // 2" x 1"
		'medium' => array('w' => 216, 'h' => 108),   // 3" x 1.5"
		'large'  => array('w' => 288, 'h' => 144),   // 4" x 2"
	);
	return isset($sizes[$label_size]) ? $sizes[$label_size] : $sizes['medium'];
}

/**
 * Width of the thinnest bar of a GS1-128 code that fills a label with its quiet zones, at most 0.33 mm.
 *
 * @param array  $bars       Bars as get_linear_barcode_bars() returns them
 * @param string $label_size small, medium or large
 * @return float Points
 */
function get_gs1_bar_width($bars, $label_size) {
	$size = get_barcode_label_size($label_size);
	return min(0.94, ($size['w'] - 16) / ($bars['maxw'] + 20));
}

/**
 * Whether a scanner can read a GS1-128 code on a label: at most 48 characters, and bars of 0.17 mm or more.
 *
 * @param string $code       GS1 data with its identifiers in parentheses
 * @param string $label_size small, medium or large
 * @return bool
 */
function is_gs1_code_readable($code, $label_size) {
	$code = html_entity_decode($code, ENT_QUOTES, 'UTF-8');
	$bars = strlen(str_replace(array('(', ')'), '', $code)) <= 48 ? get_linear_barcode_bars($code, 'GS1-128') : false;
	return $bars !== false && get_gs1_bar_width($bars, $label_size) * 25.4 / 72 >= 0.17;
}

/**
 * Generate barcode labels as PDF using TCPDF.
 *
 * @param array  $labels      Array of label data, each: array('code' => '...', 'title' => '...', 'subtitle' => '...')
 * @param string $barcode_type Barcode type for TCPDF (C128B, C39, EAN13, etc.)
 * @param string $label_size  Label size: 'small' (2x1"), 'medium' (3x1.5"), 'large' (4x2")
 * @param string $filename    Output filename (default 'labels.pdf')
 * @return void Outputs PDF to browser
 */
function generate_barcode_labels_pdf($labels, $barcode_type = 'C128B', $label_size = 'medium', $filename = 'labels.pdf') {
	global $path_to_root;

	$sz = get_barcode_label_size($label_size);

	// Columns and rows per page (A4 portrait)
	$page_w = 595; // A4 width in points
	$page_h = 842; // A4 height in points
	$margin = 28;  // ~10mm margins

	$cols_per_row = max(1, (int)(($page_w - 2 * $margin) / $sz['w']));
	$rows_per_page = max(1, (int)(($page_h - 2 * $margin) / $sz['h']));
	$labels_per_page = $cols_per_row * $rows_per_page;

	// Adjust spacing
	$h_gap = ($page_w - 2 * $margin - $cols_per_row * $sz['w']) / max(1, $cols_per_row);
	$v_gap = ($page_h - 2 * $margin - $rows_per_page * $sz['h']) / max(1, $rows_per_page);

	// Use raw TCPDF for label layout
	include_once($path_to_root . '/reporting/includes/tcpdf.php');

	$pdf = new class('P', 'pt', 'A4') extends TCPDF {
		/**
		 * Creates the label document without the library credit line on the last page.
		 *
		 * @param string $orientation Page orientation.
		 * @param string $unit Measure unit.
		 * @param string $format Page format.
		 */
		public function __construct($orientation, $unit, $format) {
			parent::__construct($orientation, $unit, $format);
			$this->tcpdflink = false;
		}
	};
	$pdf->SetAutoPageBreak(false);
	$pdf->SetMargins($margin, $margin, $margin);
	$pdf->setPrintHeader(false);
	$pdf->setPrintFooter(false);

	$label_idx = 0;
	$total = count($labels);

	while ($label_idx < $total) {
		$pdf->AddPage();
		$page_count = 0;

		for ($row = 0; $row < $rows_per_page && $label_idx < $total; $row++) {
			for ($col = 0; $col < $cols_per_row && $label_idx < $total; $col++) {
				$label = $labels[$label_idx];
				$x = $margin + $col * ($sz['w'] + $h_gap);
				$y = $margin + $row * ($sz['h'] + $v_gap);

				// Draw label border
				$pdf->Rect($x, $y, $sz['w'], $sz['h']);

				// Title text (item name or serial#)
				$title = isset($label['title']) ? html_entity_decode($label['title'], ENT_QUOTES, 'UTF-8') : '';
				if ($title) {
					$pdf->SetFont('dejavusans', 'B', 7);
					$pdf->SetXY($x + 4, $y + 4);
					$pdf->Cell($sz['w'] - 8, 10, $title, 0, 0, 'C', false, '', 1);
				}

				// Barcode
				$code = isset($label['code']) ? html_entity_decode($label['code'], ENT_QUOTES, 'UTF-8') : '';
				if ($code !== '') {
					$bc_type = $barcode_type;
					$bc_y = $y + 16;
					$bc_h = $sz['h'] - 46;
					$bc_w = $sz['w'] - 16;

					$style = array(
						'position' => '',
						'align' => 'C',
						'stretch' => false,
						'fitwidth' => true,
						'cellfitalign' => '',
						'border' => false,
						'hpadding' => 'auto',
						'vpadding' => 'auto',
						'fgcolor' => array(0, 0, 0),
						'bgcolor' => false,
						'text' => false,
					);

					if ($bc_type === 'QRCODE' || $bc_type === 'DATAMATRIX') {
						$side = min($bc_w, $bc_h);
						$pdf->write2DBarcode($code, $bc_type === 'DATAMATRIX' ? 'DATAMATRIX' : 'QRCODE,M', $x + ($sz['w'] - $side) / 2, $bc_y, $side, $side,
							array('border' => false, 'padding' => 0, 'fgcolor' => array(0, 0, 0), 'bgcolor' => false));
					} else {
						list($data, $library_type) = get_linear_barcode_content($code, $bc_type);
						$bar_width = 0.4;
						$bc_x = $x + 8;
						if ($bc_type === 'GS1-128' && ($gs1_bars = get_linear_barcode_bars($code, $bc_type))) { // As wide as the label allows, in the middle
							$bar_width = get_gs1_bar_width($gs1_bars, $label_size);
							$bc_x += ($bc_w - $bar_width * ($gs1_bars['maxw'] + 20)) / 2;
						}
						$pdf->write1DBarcode($data, $library_type, $bc_x, $bc_y, $bc_w, $bc_h, $bar_width, $style, 'N');
					}
				}

				// Subtitle (batch#, expiry, etc.)
				$subtitle = isset($label['subtitle']) ? html_entity_decode($label['subtitle'], ENT_QUOTES, 'UTF-8') : '';
				if ($subtitle) {
					$pdf->SetFont('dejavusans', '', 6);
					$pdf->SetXY($x + 4, $y + $sz['h'] - 26);
					$pdf->Cell($sz['w'] - 8, 8, $subtitle, 0, 0, 'C', false, '', 1);
				}

				// Code text below barcode
				if ($code !== '') {
					$pdf->SetFont('dejavusans', '', 6);
					$pdf->SetXY($x + 4, $y + $sz['h'] - 16);
					$pdf->Cell($sz['w'] - 8, 8, $code, 0, 0, 'C', false, '', 1);
				}

				$label_idx++;
				$page_count++;
			}
		}
	}

	return $pdf->Output($filename, 'S');
}

/**
 * Send a finished label document as a download and end the request. Nothing else may be in the answer.
 *
 * @param string $pdf      Document
 * @param string $filename File name for the browser
 */
function send_barcode_labels_pdf($pdf, $filename) {
	while (ob_get_level())
		ob_end_clean();
	header('Content-Type: application/pdf');
	header('Content-Disposition: attachment; filename="' . $filename . '"');
	header('Content-Length: ' . strlen($pdf));
	header('Cache-Control: private, no-store');
	header('X-Content-Type-Options: nosniff');
	echo $pdf;
	exit();
}

/**
 * Generate a serial number label dataset.
 *
 * @param int $serial_id Serial number record ID
 * @return array|false Label data array or false
 */
function get_serial_label_data($serial_id, $serial = null) {
	$serial = $serial ?? get_serial_number($serial_id);
	if (!$serial) {
		return false;
	}

	$item = stock_master_entity::find($serial['stock_id']);
	$item_name = $item ? $item['description'] : $serial['stock_id'];

	$subtitle_parts = array();
	$subtitle_parts[] = $serial['stock_id'];
	if (!empty($serial['expiry_date']) && $serial['expiry_date'] != '0000-00-00') {
		$subtitle_parts[] = 'EXP: ' . sql2date($serial['expiry_date']);
	}

	return array(
		'code'     => $serial['serial_no'],
		'title'    => $item_name,
		'subtitle' => implode(' | ', $subtitle_parts),
	);
}

/**
 * Generate a batch number label dataset.
 *
 * @param int $batch_id Batch record ID
 * @return array|false Label data array or false
 */
function get_batch_label_data($batch_id, $batch = null) {
	$batch = $batch ?? get_stock_batch($batch_id);
	if (!$batch) {
		return false;
	}

	$item = stock_master_entity::find($batch['stock_id']);
	$item_name = $item ? $item['description'] : $batch['stock_id'];

	$subtitle_parts = array();
	$subtitle_parts[] = $batch['stock_id'];
	if (!empty($batch['expiry_date']) && $batch['expiry_date'] != '0000-00-00') {
		$subtitle_parts[] = 'EXP: ' . sql2date($batch['expiry_date']);
	}
	if (!empty($batch['manufacturing_date']) && $batch['manufacturing_date'] != '0000-00-00') {
		$subtitle_parts[] = 'MFG: ' . sql2date($batch['manufacturing_date']);
	}

	return array(
		'code'     => $batch['batch_no'],
		'title'    => $item_name,
		'subtitle' => implode(' | ', $subtitle_parts),
	);
}

/**
 * Generate an item label dataset.
 *
 * @param string $stock_id Item stock ID
 * @return array|false Label data array or false
 */
function get_item_label_data($stock_id) {
	$item = stock_master_entity::find($stock_id);
	if (!$item) {
		return false;
	}

	$subtitle_parts = array();
	$subtitle_parts[] = $stock_id;
	if (!empty($item['units'])) {
		$subtitle_parts[] = $item['units'];
	}

	return array(
		'code'     => $stock_id,
		'title'    => $item['description'],
		'subtitle' => implode(' | ', $subtitle_parts),
	);
}
