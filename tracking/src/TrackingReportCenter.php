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

namespace Notrinos\Tracking;

/**
 * The Tracking part of the Report Center. tracking/module.json names this class as the module's report center; the
 * Tracking reports themselves stay core reports (the Dimensions report class), so it adds only the inquiry pages the
 * report catalog lists.
 */
final class TrackingReportCenter implements \Notrinos\Core\Module\ModuleReportCenter
{
	/**
	 * Adds nothing: the Tracking reports are registered with the core report classes.
	 *
	 * @param \BoxReports $reports The Report Center being built.
	 * @return void
	 */
	public function addReports($reports)
	{
	}

	/**
	 * Draws no control: Tracking report parameters are core parameter types.
	 *
	 * @param string $name Control name.
	 * @param string $type Parameter type.
	 * @return null
	 */
	public function parameterControl($name, $type)
	{
		return null;
	}

	/**
	 * Tracking inquiry pages the report catalog lists with the reports, with the shared access aggregate each one uses.
	 *
	 * @return array<string,string|null> Aggregate key (or null) by page path.
	 */
	public function analyticalInquiries()
	{
		return array(
			'tracking/inquiry/cost_profit_explorer.php' => 'dimension_tracking_workspace',
			'tracking/inquiry/customer_economics.php' => 'dimension_customer_economics',
			'tracking/inquiry/missing_or_invalid_tracking.php' => 'dimension_exception_workspace',
			'tracking/inquiry/budget_alerts.php' => null,
		);
	}
}
