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

namespace Notrinos\Core\Module;

/**
 * The report center of a first-party module: what the module adds to the Report Center and the report catalog.
 *
 * A module names its class in module.json ("reports"); the class lives under the module's own src/ folder, which
 * composer.json maps to Notrinos\<Module>\. includes/module_registry.inc creates one instance per request for each
 * switched-on module and asks it from module_reports_add(), module_report_control() and module_analytical_inquiries().
 */
interface ModuleReportCenter
{
	/**
	 * Adds the module's report classes and reports to the Report Center.
	 *
	 * @param \BoxReports $reports The Report Center being built.
	 * @return void
	 */
	public function addReports($reports);

	/**
	 * The control the module draws for one of its own report parameter types.
	 *
	 * @param string $name Control name.
	 * @param string $type Parameter type.
	 * @return string|null The control HTML, or null when the type is not the module's.
	 */
	public function parameterControl($name, $type);

	/**
	 * The module's inquiry pages the report catalog lists with the reports.
	 *
	 * @return array<string,string|null> Shared access aggregate key (or null) by page path.
	 */
	public function analyticalInquiries();
}
