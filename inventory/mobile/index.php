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
 * Mobile Scanner Hub — landing page for all mobile warehouse operations.
 *
 * Displays large touch-friendly tiles linking to each mobile workflow.
 * Designed for handheld scanner devices and tablets.
 */

$page_security = 'SA_OPEN';
$path_to_root = '../..';

include_once($path_to_root . '/includes/session.inc');
include_once($path_to_root . '/inventory/includes/mobile_scanner_ui.inc');

$_SESSION['page_title'] = _($help_context = 'Mobile Scanner');

page($_SESSION['page_title'], false, false, '', '', false,
	$path_to_root . '/inventory/mobile/mobile.css');
?>

<div class="mobile-page" id="mobile-hub">

	<?php mobile_scanner_navigation('hub'); ?>

	<div class="mobile-hub-grid">
		<?php foreach (mobile_scanner_operations() as $operation) { ?>
		<a href="<?php echo htmlspecialchars($operation[1], ENT_QUOTES, 'UTF-8'); ?>" class="mobile-hub-tile">
			<span class="mobile-hub-icon" aria-hidden="true"><?php echo $operation[3]; ?></span>
			<span class="mobile-hub-label"><?php echo htmlspecialchars($operation[0], ENT_QUOTES, 'UTF-8'); ?></span>
			<span class="mobile-hub-desc"><?php echo htmlspecialchars($operation[2], ENT_QUOTES, 'UTF-8'); ?></span>
		</a>
		<?php } ?>
	</div>

</div>

<?php end_page(); ?>
