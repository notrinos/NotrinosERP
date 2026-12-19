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
// Every settings page the user may open, from every application, on one page. Each page keeps its own access check.
$page_security = 'SA_OPEN';
$path_to_root = '..';
$help_context = 'Setup'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');

page(_($help_context = 'All Settings'));

include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/admin/includes/settings_overview.inc');

$user = $_SESSION['wa_current_user'];
$groups = settings_overview_groups(isset($_SESSION['App']->applications) ? $_SESSION['App']->applications : array(),
	function ($access) use ($user) {
		return $user->can_access_page($access);
	});

display_note(_('Settings of every application on one page. The list follows your menus: it shows the settings pages you may open, in the applications your company uses.'), 0, 1);

if (!$groups)
	display_note(_('No settings page is open to you.'), 0, 1);

foreach ($groups as $group) {
	display_heading($group['name']);
	start_table(TABLESTYLE, "width='60%' class='settings-overview' data-application='".htmlspecialchars($group['id'], ENT_QUOTES)."'");
	table_header(array(_('Settings'), _('Menu group')));
	$k = 0;
	foreach ($group['entries'] as $entry) {
		alt_table_row_color($k);
		label_cell("<a href='".htmlspecialchars($path_to_root.'/'.settings_overview_link($entry['link'], $group['id']), ENT_QUOTES)."'>"
			.htmlspecialchars($entry['label'], ENT_QUOTES).'</a>');
		label_cell(htmlspecialchars($entry['module'], ENT_QUOTES));
		end_row();
	}
	end_table(1);
}

end_page();
