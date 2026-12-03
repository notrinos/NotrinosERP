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
/*
	One place for every setting. The application menus stay the only list: each menu entry of the MENU_SETTINGS
	category is a settings page, so the overview reads the menus as the session built them (company feature switches
	and the menu profile already applied) and keeps the entries the user may open.
*/

define('SETTINGS_OVERVIEW_PAGE', 'admin/settings_overview.php');

/**
 * Collect the settings pages of the built application menus, grouped by application.
 *
 * @param application[] $applications Built applications, as in $_SESSION['App']->applications.
 * @param callable $can_open Returns true when the user may open a page of the given security area.
 * @return array[] One group per application with settings pages, in menu order:
 *                 array('id' => application id, 'name' => application name,
 *                       'entries' => array(array('label', 'module', 'link', 'access'), ...)).
 */
function settings_overview_groups($applications, $can_open)
{
	$groups = array();
	foreach ($applications as $application) {
		if (!$application->enabled)
			continue;
		$entries = array();
		foreach ($application->modules as $module)
			foreach (array_merge($module->lappfunctions, $module->rappfunctions) as $function) {
				if ($function->label == '' || $function->category !== MENU_SETTINGS || strpos($function->link, SETTINGS_OVERVIEW_PAGE) === 0)
					continue;
				if (!call_user_func($can_open, $function->access))
					continue;
				$entries[] = array(
					'label' => access_string($function->label, true),
					'module' => access_string($module->name, true),
					'link' => $function->link,
					'access' => $function->access,
				);
			}
		if ($entries)
			$groups[] = array('id' => $application->id, 'name' => access_string($application->name, true), 'entries' => $entries);
	}
	return $groups;
}

/**
 * Add the application to a settings page link, as the menu does, so the page opens inside its own application.
 *
 * @param string $link Menu link relative to the root, e.g. 'hrm/manage/hr_settings.php?'.
 * @param string $application_id
 * @return string
 */
function settings_overview_link($link, $application_id)
{
	if (strpos($link, 'sel_app=') !== false)
		return $link;
	return $link.(strpos($link, '?') !== false ? '&' : '?').'sel_app='.urlencode($application_id);
}
