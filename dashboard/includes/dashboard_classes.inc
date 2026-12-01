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

// DIM-APR-002: the dashboard is a workspace, not an authorization bypass.
require_once dirname(dirname(__DIR__)).'/reporting/includes/report_access_scope.inc';

define('DA_CUSTOMER', 'orders');
define('DA_SUPPLIER', 'AP');
define('DA_INVENTORY', 'stock');
define('DA_MANUFACTURE', 'manuf');
define('DA_DIMENSIONS', 'proj');
define('DA_GL', 'GL');
define('DA_FIXEDASSETS', 'assets');
define('DA_HRM', 'hrm');
define('DA_CRM', 'crm');
define('DA_SETUP', 'system');
define('DA_STORE', 'store');

define('WIDGET_FULL', 'widget_full');
define('WIDGET_HALF', 'widget_half');
define('WIDGET_THIRD', 'widget_third');
define('WIDGET_QUARTER', 'widget_quarter');

class Dashboard {

	var $ar_dashboards;
	var $ar_widgets;

	function __construct() {
		$this->ar_dashboards = array();
	}

	function addDashboard($dashboard_name, $dashboard_id) {
		if (!$dashboard_id)
			$dashboard_id = 'orders';
		$this->ar_dashboards[$dashboard_id] = $dashboard_name;

		return $dashboard_id;
	}

	function addWidget($dashboard, $widget_id, $width=WIDGET_FULL, $extra_class='') {

		unset($this->ar_widgets[$dashboard][$widget_id]);
		$this->ar_widgets[$dashboard][$widget_id] = array('width'=>$width, 'class'=>$extra_class);
	}

	/**
	 * Add widget with an extra CSS class for presentation variants.
	 *
	 * @param string $dashboard Dashboard id
	 * @param int|string $widget_id Widget id
	 * @param string $width Width constant
	 * @param string $extra_class Additional CSS class
	 * @return void
	 */
	function addWidgetWithClass($dashboard, $widget_id, $width=WIDGET_FULL, $extra_class='') {
		$this->addWidget($dashboard, $widget_id, $width, $extra_class);
	}

	function display($class=null) {
		global $path_to_root;

		if (isset($_GET['sel_app']))
			$cur_app = $_GET['sel_app'];
		elseif(isset($_GET['application']))
			$cur_app = $_GET['application'];
		else
			$cur_app = user_startup_tab();

		// DIM-APR-002: both request spellings select the same workspace, so both
		// must pass the same application-access check before any widget runs.
		if (isset($_SESSION['App']) && is_object($_SESSION['App'])
			&& method_exists($_SESSION['App'], 'get_application')) {
			$selected_app = $_SESSION['App']->get_application($cur_app);
			if (!$selected_app || !$_SESSION['wa_current_user']->check_application_access($selected_app)) {
				echo "<div class = 'widgets_container'><div class = 'err_msg'>"
					.htmlspecialchars(_('The selected dashboard is not available to your account.'),
						ENT_QUOTES, 'UTF-8').'</div></div>';
				return;
			}
		}

		echo "<div class='widgets_container'>";
		foreach($this->ar_dashboards as $dashboard_id => $name) {

			if($cur_app == $dashboard_id) {

				foreach($this->ar_widgets[$dashboard_id] as $widget_id => $widget_settings) {
					$widg = preg_replace('/[^a-z_0-9]/i', '', $widget_id);
					$widget_file = find_custom_file("/dashboard/widget$widg.php");

					if($widget_settings['width'] == WIDGET_FULL)
						$class = 'widget_full';
					elseif($widget_settings['width'] == WIDGET_HALF)
						$class = 'widget_half';
					elseif($widget_settings['width'] == WIDGET_THIRD)
						$class = 'widget_third';
					elseif($widget_settings['width'] == WIDGET_QUARTER)
						$class = 'widget_quarter';

					$widget_markup = '';
					$widget_type_class = '';
					if($widget_file !== null) {
						ob_start();
						require($widget_file);
						$widget_markup = ob_get_clean();

						if (stripos($widget_markup, '<table') !== false || stripos($widget_markup, 'class="form-table"') !== false || stripos($widget_markup, "class='form-table'") !== false)
							$widget_type_class = ' widget-has-table';
						elseif (stripos($widget_markup, '<canvas') !== false || stripos($widget_markup, '<svg') !== false || stripos($widget_markup, '<img') !== false)
							$widget_type_class = ' widget-has-chart';
					} else
						$widget_markup = "<br/><br/><div class = 'err_msg'>"._('Cannot find widget file').'&nbsp;' . "'$widg'" . "</div>";

					$extra_class = '';
					if (isset($widget_settings['class']) && $widget_settings['class'] != '')
						$extra_class = ' '.preg_replace('/[^a-z_0-9\-\s]/i', '', $widget_settings['class']);

					echo "<div class = 'widget $class$widget_type_class$extra_class'>";
					echo $widget_markup;
					echo '</div>';
				}
			}
		}
		echo '</div>';
	}
}

class Widget {

	var $title;

	function __construct($title='') {
		$this->title = $title;
	}

	function setTitle($title) {
		$this->title = $title;
	}

	function checkSecurity($area) {

		if (!$_SESSION['wa_current_user']->can_access_page($area)) {
			echo '<center><br><br><br><b>';
			echo _('The security settings on your account do not permit you to access this function');
			echo '</b>';
			echo '<br><br><br><br></center>';

			return false;
		}
		return true;
	}

	/**
	 * Authorize one financial workspace aggregate before the first query.
	 *
	 * DIM-APR-002: a Dimension view grant alone is not a financial report grant.
	 * The required areas are checked against the current role state, and a
	 * denied/disabled/unknown aggregate renders an explicit state instead of a
	 * hidden total.
	 *
	 * @param string $aggregate Reviewed aggregate identity
	 * @return bool
	 */
	function checkFinancialAggregate($aggregate) {
		$scope = report_access_aggregate_scope($aggregate);
		if (!empty($scope['allowed']))
			return true;
		report_access_render_aggregate_state($scope);
		return false;
	}

	function Start() {
		$title = $this->title;

		echo "<div class = 'widget_title'>";
		echo '<span>'.$title.'</span>';
		echo '</div>';
		echo "<div class = 'widget_content'>";
	}

	function End() {
		echo '</div>';
	}
}

function add_custom_dashboards($dashboard) {
	global $installed_extensions, $path_to_root;

	if (count($installed_extensions) > 0) {

		$extensions = $installed_extensions;
		foreach ($extensions as $ext) {
			if (($ext['active'] && $ext['type'] == 'extension')) {
				$file = $path_to_root.'/'.$ext['path'].'/dashboard/custom_dashboards.php';
				if (file_exists($file)) {
					set_ext_domain($ext['path']);
					include_once($file);
					set_ext_domain();
				}
			}
		}
	}
	$file = company_path().'/dashboard/custom_dashboards.php';
	if (file_exists($file))
		include_once($file);
}

/**
 * Execute scalar SQL and return first column as numeric value.
 *
 * @param string $sql SQL query returning one row and one value.
 * @param string $error_message Query error message.
 * @return float
 */
function get_dashboard_scalar_value($sql, $error_message) {
	$result = db_query($sql, $error_message);
	$row = db_fetch_row($result);
	if (!$row)
		return 0;

	return (float)$row[0];
}

/**
 * Check whether table exists for the current company database prefix.
 *
 * @param string $table_name Table name including TB_PREF prefix.
 * @return bool
 */
function dashboard_table_exists($table_name) {
	$table_name = db_escape($table_name);
	$sql = "SHOW TABLES LIKE ".$table_name;
	$result = db_query($sql, _('Could not check table existence'));
	return db_num_rows($result) > 0;
}

/**
 * Check whether a given column exists in a dashboard table.
 *
 * @param string $table_name Table name including TB_PREF prefix.
 * @param string $column_name Column name to check.
 * @return bool
 */
function dashboard_table_has_column($table_name, $column_name) {
	$table_name = db_escape($table_name);
	$column_name = db_escape($column_name);
	$sql = "SHOW COLUMNS FROM ".$table_name." LIKE ".$column_name;
	$result = db_query($sql, _('Could not check table column existence'));
	return $result && db_num_rows($result) > 0;
}

/**
 * Render a compact dashboard stat card used by small widgets.
 *
 * @param string $label Metric label.
 * @param mixed $value Numeric or text value.
 * @param string $icon_name Theme icon name.
 * @param string $tone Visual tone class.
 * @return void
 */
function render_dashboard_small_stat_card($label, $value, $icon_name='database', $tone='default') {
	$label = htmlspecialchars($label, ENT_QUOTES, 'UTF-8');
	$value_text = is_numeric($value) ? number_format((float)$value, 0) : htmlspecialchars((string)$value, ENT_QUOTES, 'UTF-8');
	$tone = preg_replace('/[^a-z_\-0-9]/i', '', $tone);

	echo "<div class='dashboard-small-stat dashboard-small-stat-".$tone."'>";
	echo "<div class='dashboard-small-stat-icon'>".default_theme_icon($icon_name)."</div>";
	echo "<div class='dashboard-small-stat-value'>".$value_text."</div>";
	echo "<div class='dashboard-small-stat-label'>".$label."</div>";
	echo "</div>";
}

/**
 * Count active customers.
 *
 * @return int
 */
function dashboard_count_customers() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."debtors_master WHERE inactive=0";
	return (int)get_dashboard_scalar_value($sql, _('Could not count customers'));
}

/**
 * Count active customer branches.
 *
 * @return int
 */
function dashboard_count_customer_branches() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."cust_branch WHERE inactive=0";
	return (int)get_dashboard_scalar_value($sql, _('Could not count branches'));
}

/**
 * Count active salesmen.
 *
 * @return int
 */
function dashboard_count_salesmen() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."salesman WHERE inactive=0";
	return (int)get_dashboard_scalar_value($sql, _('Could not count salesmen'));
}

/**
 * Count overdue customer invoices with outstanding balances.
 *
 * @return int
 */
function dashboard_count_overdue_sales_invoices() {
	$today = date2sql(Today());
	$sql = "SELECT COUNT(*)
		FROM ".TB_PREF."debtor_trans trans
		LEFT JOIN ".TB_PREF."voided v ON v.type=trans.type AND v.id=trans.trans_no
		WHERE trans.type=".ST_SALESINVOICE."
			AND v.id IS NULL
			AND trans.due_date < '".$today."'
			AND (trans.ov_amount + trans.ov_gst + trans.ov_freight + trans.ov_freight_tax + trans.ov_discount - trans.alloc) > ".FLOAT_COMP_DELTA;

	return (int)get_dashboard_scalar_value($sql, _('Could not count overdue sales invoices'));
}

/**
 * Count active suppliers.
 *
 * @return int
 */
function dashboard_count_suppliers() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."suppliers WHERE inactive=0";
	return (int)get_dashboard_scalar_value($sql, _('Could not count suppliers'));
}

/**
 * Count open purchase orders that still have unreceived quantities.
 *
 * @return int
 */
function dashboard_count_open_purchase_orders() {
	$sql = "SELECT COUNT(DISTINCT d.order_no)
		FROM ".TB_PREF."purch_order_details d
		INNER JOIN ".TB_PREF."purch_orders p ON p.order_no=d.order_no
		WHERE d.quantity_received < d.quantity_ordered";

	return (int)get_dashboard_scalar_value($sql, _('Could not count open purchase orders'));
}

/**
 * Count purchase invoices.
 *
 * @return int
 */
function dashboard_count_purchase_invoices() {
	$sql = "SELECT COUNT(*)
		FROM ".TB_PREF."supp_trans trans
		LEFT JOIN ".TB_PREF."voided v ON v.type=trans.type AND v.id=trans.trans_no
		WHERE trans.type=".ST_SUPPINVOICE." AND v.id IS NULL";

	return (int)get_dashboard_scalar_value($sql, _('Could not count purchase invoices'));
}

/**
 * Count overdue supplier invoices with outstanding balances.
 *
 * @return int
 */
function dashboard_count_overdue_purchase_invoices() {
	$today = date2sql(Today());
	$sql = "SELECT COUNT(*)
		FROM ".TB_PREF."supp_trans trans
		LEFT JOIN ".TB_PREF."voided v ON v.type=trans.type AND v.id=trans.trans_no
		WHERE trans.type=".ST_SUPPINVOICE."
			AND v.id IS NULL
			AND trans.due_date < '".$today."'
			AND (ABS(trans.ov_amount + trans.ov_gst + trans.ov_discount) - trans.alloc) > ".FLOAT_COMP_DELTA;

	return (int)get_dashboard_scalar_value($sql, _('Could not count overdue purchase invoices'));
}

/**
 * Count active inventory items (excluding fixed assets).
 *
 * @return int
 */
function dashboard_count_inventory_items() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."stock_master WHERE inactive=0 AND mb_flag <> 'F'";
	return (int)get_dashboard_scalar_value($sql, _('Could not count inventory items'));
}

/**
 * Count active inventory locations.
 *
 * @return int
 */
function dashboard_count_inventory_locations() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."locations WHERE inactive=0 AND fixed_asset=0";
	return (int)get_dashboard_scalar_value($sql, _('Could not count inventory locations'));
}

/**
 * Count item kits (BOM parent records).
 *
 * @return int
 */
function dashboard_count_item_kits() {
	$sql = "SELECT COUNT(DISTINCT b.parent)
		FROM ".TB_PREF."bom b
		INNER JOIN ".TB_PREF."stock_master s ON s.stock_id=b.parent
		WHERE s.inactive=0";

	return (int)get_dashboard_scalar_value($sql, _('Could not count kits'));
}

/**
 * Count stock/location rows below reorder level.
 *
 * @return int
 */
function dashboard_count_below_reorder_level_items() {
	$sql = "SELECT COUNT(*)
		FROM (
			SELECT sm.stock_id, ls.loc_code
			FROM ".TB_PREF."stock_master sm
			INNER JOIN ".TB_PREF."loc_stock ls ON sm.stock_id=ls.stock_id
			LEFT JOIN ".TB_PREF."stock_moves mv ON mv.stock_id=sm.stock_id AND mv.loc_code=ls.loc_code
			WHERE sm.mb_flag IN ('B','M')
				AND ls.reorder_level > 0
			GROUP BY sm.stock_id, ls.loc_code, ls.reorder_level
			HAVING COALESCE(SUM(mv.qty), 0) < ls.reorder_level
		) a";

	return (int)get_dashboard_scalar_value($sql, _('Could not count below reorder level items'));
}

/**
 * Count assembled stock items.
 *
 * @return int
 */
function dashboard_count_assembled_items() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."stock_master WHERE inactive=0 AND mb_flag='A'";
	return (int)get_dashboard_scalar_value($sql, _('Could not count assembled items'));
}

/**
 * Count manufactured stock items.
 *
 * @return int
 */
function dashboard_count_manufactured_items() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."stock_master WHERE inactive=0 AND mb_flag='M'";
	return (int)get_dashboard_scalar_value($sql, _('Could not count manufactured items'));
}

/**
 * Count active work centres.
 *
 * @return int
 */
function dashboard_count_work_centres() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."workcentres WHERE inactive=0";
	return (int)get_dashboard_scalar_value($sql, _('Could not count work centres'));
}

/**
 * Count open workorders.
 *
 * @return int
 */
function dashboard_count_open_workorders() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."workorders WHERE closed=0";
	return (int)get_dashboard_scalar_value($sql, _('Could not count open workorders'));
}

/**
 * Count active fixed assets.
 *
 * @return int
 */
function dashboard_count_fixed_assets() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."stock_master WHERE inactive=0 AND mb_flag='F'";
	return (int)get_dashboard_scalar_value($sql, _('Could not count fixed assets'));
}

/**
 * Count active fixed asset locations.
 *
 * @return int
 */
function dashboard_count_fixed_asset_locations() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."locations WHERE inactive=0 AND fixed_asset=1";
	return (int)get_dashboard_scalar_value($sql, _('Could not count fixed asset locations'));
}

/**
 * Count fixed asset categories.
 *
 * @return int
 */
function dashboard_count_fixed_asset_categories() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."stock_category WHERE inactive=0 AND dflt_mb_flag='F'";
	return (int)get_dashboard_scalar_value($sql, _('Could not count fixed asset categories'));
}

/**
 * Count active fixed asset classes.
 *
 * @return int
 */
function dashboard_count_fixed_asset_classes() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."stock_fa_class WHERE inactive=0";
	return (int)get_dashboard_scalar_value($sql, _('Could not count fixed asset classes'));
}

/**
 * Count dimensions of type 1.
 *
 * @return int
 */
function dashboard_count_dimensions_type1() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."dimensions WHERE type_=1";
	return (int)get_dashboard_scalar_value($sql, _('Could not count the tracking values of category 1'));
}

/**
 * Count dimensions of type 2.
 *
 * @return int
 */
function dashboard_count_dimensions_type2() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."dimensions WHERE type_=2";
	return (int)get_dashboard_scalar_value($sql, _('Could not count the tracking values of category 2'));
}

/**
 * Sum dimension-related balance-sheet amounts for current fiscal year.
 *
 * @return string
 */
function dashboard_dimensions_total_balance_text() {
	$scope = report_access_aggregate_scope('dimension_balance_sheet_net');
	if (empty($scope['allowed']))
		return report_access_aggregate_state_text($scope);

	$begin = date2sql(begin_fiscalyear());
	$today = date2sql(Today());
	$sql = "SELECT COALESCE(SUM(t.amount), 0)
		FROM ".TB_PREF."gl_trans t
		INNER JOIN ".TB_PREF."chart_master a ON a.account_code=t.account
		INNER JOIN ".TB_PREF."chart_types ct ON ct.id=a.account_type
		INNER JOIN ".TB_PREF."chart_class cc ON cc.cid=ct.class_id
		WHERE (t.dimension_id <> 0 OR t.dimension2_id <> 0)
			AND cc.ctype <= 3
			AND t.tran_date >= '".$begin."'
			AND t.tran_date <= '".$today."'";

	return number_format2(get_dashboard_scalar_value($sql, _('Could not calculate the total balance of the tracking values')), user_price_dec());
}

/**
 * Company fiscal P&L result, including unassigned/unknown classifications once.
 *
 * @return string
 */
function dashboard_dimensions_total_result_text() {
	$scope = report_access_aggregate_scope('dimension_company_result');
	if (empty($scope['allowed']))
		return report_access_aggregate_state_text($scope);

	$begin = date2sql(begin_fiscalyear());
	$today = date2sql(Today());
	$sql = "SELECT COALESCE(SUM(-t.amount), 0)
		FROM ".TB_PREF."gl_trans t
		INNER JOIN ".TB_PREF."chart_master a ON a.account_code=t.account
		INNER JOIN ".TB_PREF."chart_types ct ON ct.id=a.account_type
		INNER JOIN ".TB_PREF."chart_class cc ON cc.cid=ct.class_id
		WHERE cc.ctype IN (".CL_INCOME.','.CL_COGS.','.CL_EXPENSE.")
			AND t.tran_date >= '".$begin."'
			AND t.tran_date <= '".$today."'";

	return number_format2(get_dashboard_scalar_value($sql, _('Could not calculate the total result of the tracking values')), user_price_dec());
}

/**
 * Count open customer invoices (receivables).
 *
 * @return int
 */
function dashboard_count_receivables() {
	$sql = "SELECT COUNT(*)
		FROM ".TB_PREF."debtor_trans trans
		LEFT JOIN ".TB_PREF."voided v ON v.type=trans.type AND v.id=trans.trans_no
		WHERE trans.type=".ST_SALESINVOICE."
			AND v.id IS NULL
			AND (trans.ov_amount + trans.ov_gst + trans.ov_freight + trans.ov_freight_tax + trans.ov_discount - trans.alloc) > ".FLOAT_COMP_DELTA;

	return (int)get_dashboard_scalar_value($sql, _('Could not count receivables'));
}

/**
 * Count open supplier invoices (payables).
 *
 * @return int
 */
function dashboard_count_payables() {
	$sql = "SELECT COUNT(*)
		FROM ".TB_PREF."supp_trans trans
		LEFT JOIN ".TB_PREF."voided v ON v.type=trans.type AND v.id=trans.trans_no
		WHERE trans.type=".ST_SUPPINVOICE."
			AND v.id IS NULL
			AND (ABS(trans.ov_amount + trans.ov_gst + trans.ov_discount) - trans.alloc) > ".FLOAT_COMP_DELTA;

	return (int)get_dashboard_scalar_value($sql, _('Could not count payables'));
}

/**
 * Count today's bank deposits.
 *
 * @return int
 */
function dashboard_count_todays_deposits() {
	$today = date2sql(Today());
	$sql = "SELECT COUNT(*)
		FROM ".TB_PREF."bank_trans bt
		LEFT JOIN ".TB_PREF."voided v ON v.type=bt.type AND v.id=bt.trans_no
		WHERE bt.type=".ST_BANKDEPOSIT." AND bt.trans_date='".$today."' AND v.id IS NULL";

	return (int)get_dashboard_scalar_value($sql, _('Could not count today deposits'));
}

/**
 * Count today's bank payments.
 *
 * @return int
 */
function dashboard_count_todays_payments() {
	$today = date2sql(Today());
	$sql = "SELECT COUNT(*)
		FROM ".TB_PREF."bank_trans bt
		LEFT JOIN ".TB_PREF."voided v ON v.type=bt.type AND v.id=bt.trans_no
		WHERE bt.type=".ST_BANKPAYMENT." AND bt.trans_date='".$today."' AND v.id IS NULL";

	return (int)get_dashboard_scalar_value($sql, _('Could not count today payments'));
}

/**
 * Count active employees.
 *
 * @return int
 */
function dashboard_count_employees() {
	$table_name = TB_PREF.'employees';
	if (!dashboard_table_exists($table_name))
		return 0;

	$sql = "SELECT COUNT(*) FROM ".TB_PREF."employees";

	return (int)get_dashboard_scalar_value($sql, _('Could not count employees'));
}

/**
 * Count documents expiring within 30 days.
 *
 * @return int
 */
function dashboard_count_doc_expiry_soon() {
	$table_name = TB_PREF.'employee_documents';
	if (!dashboard_table_exists($table_name))
		return 0;
	if (!dashboard_table_has_column($table_name, 'expiry_date'))
		return 0;

	$today = date2sql(Today());
	$sql = "SELECT COUNT(*)
		FROM ".TB_PREF."employee_documents
		WHERE expiry_date IS NOT NULL
			AND expiry_date <> '0000-00-00'
			AND expiry_date >= '".$today."'
			AND expiry_date <= DATE_ADD('".$today."', INTERVAL 30 DAY)";

	return (int)get_dashboard_scalar_value($sql, _('Could not count expiring documents'));
}

/**
 * Count active departments.
 *
 * @return int
 */
function dashboard_count_departments() {
	$table_name = TB_PREF.'departments';
	if (!dashboard_table_exists($table_name))
		return 0;

	$sql = "SELECT COUNT(*) FROM ".TB_PREF."departments";

	return (int)get_dashboard_scalar_value($sql, _('Could not count departments'));
}

/**
 * Count payroll periods approved/posted but not paid.
 *
 * @return int
 */
function dashboard_count_unpaid_salaries_periods() {
	$table_name = TB_PREF.'payroll_periods';
	if (!dashboard_table_exists($table_name))
		return 0;
	if (!dashboard_table_has_column($table_name, 'status'))
		return 0;

	$sql = "SELECT COUNT(*) FROM ".TB_PREF."payroll_periods
		WHERE status IN (1,2,3)
			OR status IN ('open','locked','posted','approved')";
	return (int)get_dashboard_scalar_value($sql, _('Could not count unpaid salary periods'));
}

/**
 * Count active users.
 *
 * @return int
 */
function dashboard_count_users() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."users WHERE inactive=0";
	return (int)get_dashboard_scalar_value($sql, _('Could not count users'));
}

/**
 * Count active extensions from installed list.
 *
 * @return int
 */
function dashboard_count_active_extensions() {
	global $installed_extensions;

	if (!isset($installed_extensions) || !is_array($installed_extensions))
		return 0;

	$count = 0;
	foreach ($installed_extensions as $extension) {
		if (!empty($extension['active']))
			$count++;
	}

	return $count;
}

/**
 * Count installed language packs.
 *
 * @return int
 */
function dashboard_count_installed_languages() {
	global $installed_languages;

	if (!isset($installed_languages) || !is_array($installed_languages))
		return 0;

	return count($installed_languages);
}

/**
 * Get formatted current database size.
 *
 * @return string
 */
function dashboard_get_database_size_text() {
	$sql = "SELECT COALESCE(SUM(data_length + index_length), 0)
		FROM information_schema.tables
		WHERE table_schema = DATABASE()";

	$size_bytes = get_dashboard_scalar_value($sql, _('Could not calculate database size'));
	if ($size_bytes <= 0)
		return '0 B';

	$units = array('B', 'KB', 'MB', 'GB', 'TB');
	$unit_index = 0;
	while ($size_bytes >= 1024 && $unit_index < count($units) - 1) {
		$size_bytes = $size_bytes / 1024;
		$unit_index++;
	}

	return number_format($size_bytes, $unit_index == 0 ? 0 : 2).' '.$units[$unit_index];
}

function customer_top($today, $limit=10) {
	$begin = date2sql(begin_fiscalyear());
	$today = date2sql($today);
	$sql = "SELECT SUM((ov_amount + ov_discount) * rate * IF(trans.type = ".ST_CUSTCREDIT.", -1, 1)) AS total,d.debtor_no, d.name FROM "
		.TB_PREF."debtor_trans AS trans, ".TB_PREF."debtors_master AS d WHERE trans.debtor_no=d.debtor_no AND (trans.type = ".ST_SALESINVOICE
		." OR trans.type = ".ST_CUSTCREDIT.") AND tran_date >= '$begin' AND tran_date <= '$today' GROUP by d.debtor_no ORDER BY total DESC, d.debtor_no LIMIT $limit";

	$result = db_query($sql, 'could not get customer data');

	return $result;
}

function supplier_top($today, $limit=10) {

	$begin = date2sql(begin_fiscalyear());
	$today = date2sql($today);
	$sql = "SELECT SUM((trans.ov_amount + trans.ov_discount) * rate) AS total, s.supplier_id, s.supp_name FROM ".TB_PREF."supp_trans AS trans, ".TB_PREF."suppliers AS s WHERE trans.supplier_id=s.supplier_id AND (trans.type = ".ST_SUPPINVOICE." OR trans.type = ".ST_SUPPCREDIT.") AND tran_date >= '$begin' AND tran_date <= '$today' GROUP by s.supplier_id ORDER BY total DESC, s.supplier_id LIMIT $limit";

	$result = db_query($sql, 'could not get supplier data');
	
	return $result;
}

function stock_top($today, $limit=10, $type=0) {

	$begin = date2sql(begin_fiscalyear());
	$today = date2sql($today);
	if ($type == 0) {
		$sql = "SELECT SUM((trans.unit_price * trans.quantity) * d.rate) AS total, s.stock_id, s.description, SUM(trans.quantity) AS qty, SUM((s.material_cost + s.overhead_cost + s.labour_cost) * trans.quantity) AS costs FROM "
			.TB_PREF."debtor_trans_details AS trans, ".TB_PREF."stock_master AS s, ".TB_PREF."debtor_trans AS d WHERE trans.stock_id=s.stock_id AND trans.debtor_trans_type=d.type AND trans.debtor_trans_no=d.trans_no AND (d.type = "
			.ST_SALESINVOICE." OR d.type = ".ST_CUSTCREDIT.") ";
	}
	else {
		$sql = "SELECT SUM(m.qty * (s.material_cost + s.labour_cost + s.overhead_cost)) AS total, s.stock_id, s.description, SUM(qty) AS qty FROM ".TB_PREF."stock_master AS s, ".TB_PREF."stock_moves AS m WHERE s.stock_id=m.stock_id ";
		if ($type == 1)
			$sql .= "AND s.mb_flag='M' AND m.type <> ".ST_CUSTDELIVERY." AND m.type <> ".ST_CUSTCREDIT." ";
		elseif ($type == 2)	
			$sql .= "AND s.mb_flag='F' ";
	}
	if ($type != 2)
		$sql .= "AND tran_date >= '$begin' ";

	$sql .= "AND tran_date <= '$today' GROUP by s.stock_id ORDER BY total DESC, s.stock_id LIMIT $limit";

	$result = db_query($sql, 'could not get stock data');

	return $result;
}

/**
 * Get the active employee count grouped by department.
 *
 * @param int|null $limit Optional number of departments to return.
 * @return resource
 */
function hrm_employees_by_department($limit=null) {
	$sql = "SELECT d.department_name, COUNT(e.employee_id) AS total
		FROM ".TB_PREF."employees e
		LEFT JOIN ".TB_PREF."departments d ON e.department_id = d.department_id
		WHERE e.inactive = 0
		GROUP BY d.department_id, d.department_name
		ORDER BY total DESC, d.department_name";

	if (!empty($limit)) {
		$limit = (int) $limit;
		$sql .= " LIMIT ".$limit;
	}

	return db_query($sql, _('Could not get employee summary by department'));
}

/**
 * Get active employee counts grouped into age buckets.
 *
 * @return array
 */
function hrm_employee_age_distribution() {
	$sql = "SELECT
		SUM(CASE WHEN birth_date IS NOT NULL AND birth_date != '0000-00-00' AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) < 20 THEN 1 ELSE 0 END) AS under_20,
		SUM(CASE WHEN birth_date IS NOT NULL AND birth_date != '0000-00-00' AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) >= 20 AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) < 30 THEN 1 ELSE 0 END) AS age_20_29,
		SUM(CASE WHEN birth_date IS NOT NULL AND birth_date != '0000-00-00' AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) >= 30 AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) < 40 THEN 1 ELSE 0 END) AS age_30_39,
		SUM(CASE WHEN birth_date IS NOT NULL AND birth_date != '0000-00-00' AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) >= 40 AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) < 50 THEN 1 ELSE 0 END) AS age_40_49,
		SUM(CASE WHEN birth_date IS NOT NULL AND birth_date != '0000-00-00' AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) >= 50 AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) < 60 THEN 1 ELSE 0 END) AS age_50_59,
		SUM(CASE WHEN birth_date IS NOT NULL AND birth_date != '0000-00-00' AND TIMESTAMPDIFF(YEAR, birth_date, CURDATE()) >= 60 THEN 1 ELSE 0 END) AS age_60_plus,
		SUM(CASE WHEN birth_date IS NULL OR birth_date = '0000-00-00' THEN 1 ELSE 0 END) AS unknown_age
		FROM ".TB_PREF."employees
		WHERE inactive = 0";

	$result = db_query($sql, _('Could not get employee age distribution'));
	$row = db_fetch_assoc($result);

	return array(
		_('Under 20') => (int) $row['under_20'],
		_('20-29') => (int) $row['age_20_29'],
		_('30-39') => (int) $row['age_30_39'],
		_('40-49') => (int) $row['age_40_49'],
		_('50-59') => (int) $row['age_50_59'],
		_('60+') => (int) $row['age_60_plus'],
		_('Unknown') => (int) $row['unknown_age'],
	);
}

function get_reorder_stock($today, $limit=null) {
	
	$sql = "SELECT sm.stock_id, sm.description, l.location_name, ls.reorder_level, COALESCE(SUM(sm2.qty), 0) AS QtyOnHand
		FROM ".TB_PREF."stock_master sm
		INNER JOIN ".TB_PREF."loc_stock ls ON sm.stock_id = ls.stock_id
		INNER JOIN ".TB_PREF."locations l ON ls.loc_code = l.loc_code
		LEFT JOIN ".TB_PREF."stock_moves sm2 ON sm.stock_id = sm2.stock_id
		WHERE sm.mb_flag IN ('B', 'M')
		AND ls.reorder_level > 0
		GROUP BY sm.stock_id, sm.description, l.location_name, ls.reorder_level
		HAVING COALESCE(SUM(sm2.qty), 0) < ls.reorder_level
		ORDER BY sm.stock_id, l.location_name";

	if (!empty($limit)) {
		$limit = (int)$limit;
		$sql .= " LIMIT $limit";
	}

	return db_query($sql, _('Could not get Items details'));
}

function get_low_stock($today, $limit=null) {
	
	$sql = "SELECT sm.stock_id, sm.description, l.location_name, ls.reorder_level, COALESCE(SUM(sm2.qty), 0) AS QtyOnHand,
		(COALESCE(SUM(sm2.qty), 0) / ls.reorder_level) AS stock_ratio
		FROM ".TB_PREF."stock_master sm
		INNER JOIN ".TB_PREF."loc_stock ls ON sm.stock_id = ls.stock_id
		INNER JOIN ".TB_PREF."locations l ON ls.loc_code = l.loc_code
		LEFT JOIN ".TB_PREF."stock_moves sm2 ON sm.stock_id = sm2.stock_id
		WHERE sm.mb_flag IN ('B', 'M')
		AND ls.reorder_level > 0
		GROUP BY sm.stock_id, sm.description, l.location_name, ls.reorder_level
		HAVING COALESCE(SUM(sm2.qty), 0) > ls.reorder_level
		ORDER BY stock_ratio DESC, sm.stock_id, l.location_name";

	if (!empty($limit)) {
		$limit = (int)$limit;
		$sql .= " LIMIT $limit";
	}
	
	return db_query($sql, _('Could not get Items details'));
}

/**
 * Rank signed P&L measures on one axis, retaining unassigned and unknown IDs.
 * Existing two-argument callers use axis 1/result. Limit zero returns all groups
 * for coverage and reconciliation; no company total combines the two axes.
 */
function dimension_top($today, $limit=10, $axis=1, $metric='result', $dimension_id=0, $dimension2_id=0) {
	if (!in_array((int)$axis, array(1,2), true) || !in_array($metric, array('result','revenue','cost'), true))
		throw new InvalidArgumentException('Invalid tracking ranking axis or metric.');
	$column = (int)$axis === 1 ? 'dimension_id' : 'dimension2_id';
	$begin = date2sql(begin_fiscalyear());
	$today = date2sql($today);
	$scope = '';
	foreach (array('dimension_id'=>$dimension_id,'dimension2_id'=>$dimension2_id) as $field=>$value) {
		if ((int)$value > 0) $scope .= ' AND t.'.$field.'='.db_escape((int)$value);
		elseif ((int)$value < 0) $scope .= ' AND t.'.$field.'=0';
	}
	$revenue = 'SUM(CASE WHEN c.ctype='.CL_INCOME.' THEN -t.amount ELSE 0 END)';
	$cost = 'SUM(CASE WHEN c.ctype IN ('.CL_COGS.','.CL_EXPENSE.') THEN t.amount ELSE 0 END)';
	$measure = $metric === 'revenue' ? $revenue : ($metric === 'cost' ? $cost : 'SUM(-t.amount)');
	$sql = "SELECT t.".$column." AS dimension_id, d.id AS known_id, d.reference, d.name, d.closed,
		".$revenue." AS revenue, ".$cost." AS cost, SUM(-t.amount) AS result, ".$measure." AS total,
		SUM(CASE WHEN c.ctype=".CL_COGS." THEN t.amount ELSE 0 END) AS cogs,
		SUM(CASE WHEN c.ctype=".CL_EXPENSE." THEN t.amount ELSE 0 END) AS expense,
		COUNT(*) AS eligible_lines, SUM(ABS(t.amount)) AS eligible_absolute
		FROM ".TB_PREF."gl_trans t
		INNER JOIN ".TB_PREF."chart_master a ON a.account_code=t.account
		INNER JOIN ".TB_PREF."chart_types ct ON ct.id=a.account_type
		INNER JOIN ".TB_PREF."chart_class c ON c.cid=ct.class_id
		LEFT JOIN ".TB_PREF."dimensions d ON d.id=t.".$column." AND d.type_=".(int)$axis."
		WHERE c.ctype IN (".CL_INCOME.','.CL_COGS.','.CL_EXPENSE.")
		AND t.tran_date >= ".db_escape($begin)." AND t.tran_date <= ".db_escape($today).$scope."
		GROUP BY t.".$column.", d.id, d.reference, d.name, d.closed ORDER BY total DESC, t.".$column;
	if ((int)$limit > 0) $sql .= ' LIMIT '.(int)$limit;
	return db_query($sql, 'Tracking P&L could not be calculated');
}

/** Render the same signed fiscal P&L rows/coverage in table and chart widgets. */
function display_dimension_financial_ranking($limit=10, $chart=false) {
	$scope = report_access_aggregate_scope('dimension_tracking_pl');
	if (empty($scope['allowed'])) {
		report_access_render_aggregate_state($scope);
		return false;
	}
	display_note(_('Fiscal YTD posted P&L in company base currency. Revenue is credit-positive; costs are debit-positive; result = revenue - costs. Each axis is a separate view; do not add axes together.'));
	for ($axis=1; $axis<=2; $axis++) {
		display_heading(sprintf(_('Category %s - signed P&L result ranking'), $axis));
		$result = dimension_top(Today(), 0, $axis);
		$rows = array();
		$totals = array('revenue'=>0,'cost'=>0,'result'=>0);
		$lines = $absolute = $classified_lines = $classified_absolute = 0;
		while ($row = db_fetch($result)) {
			$lines += $row['eligible_lines']; $absolute += $row['eligible_absolute'];
			if ($row['known_id'] !== null) {
				$classified_lines += $row['eligible_lines']; $classified_absolute += $row['eligible_absolute'];
			}
			foreach ($totals as $key=>$value) $totals[$key] += $row[$key];
			$rows[] = $row;
		}
		$graph = $chart ? new graph() : null;
		start_table(TABLESTYLE, "width='100%'");
		table_header(array(_('Category'), _('Revenue'), _('Costs (COGS + expense)'), _('Result')));
		$k = 0; $shown = 0;
		foreach ($rows as $index=>$row) {
			// Retain every exception even outside the top N; totals use all groups.
			if ($index >= $limit && $row['known_id'] !== null) continue;
			$name = (int)$row['dimension_id'] === 0 ? _('Unassigned') : ($row['known_id'] === null
				? sprintf(_('Unknown category #%s'), $row['dimension_id']) : $row['reference'].' '.$row['name']);
			if ($row['known_id'] !== null && $row['closed']) $name .= ' ('._('Closed').')';
			alt_table_row_color($k); label_cell($name);
			foreach ($totals as $key=>$value) amount_cell($row[$key]);
			end_row();
			if ($chart) { $graph->x[$shown] = $name; $graph->y[$shown] = (float)$row['result']; }
			$shown++;
		}
		start_row(); label_cell(_('All eligible postings (includes rows outside ranking)'));
		foreach ($totals as $value) amount_cell($value);
		end_row(); end_table(1);
		$line_pct = $lines ? number_format2(100*$classified_lines/$lines,2).'%' : _('N/A');
		$amount_pct = $absolute ? number_format2(100*$classified_absolute/$absolute,2).'%' : _('N/A');
		display_note(sprintf(_('Classification coverage: %s of eligible GL lines; %s of absolute eligible amount. Unassigned and unknown revenue/costs are shown separately above.'), $line_pct, $amount_pct));
		if (!$lines) display_note(_('No eligible P&L postings in this period.'));
		if ($chart && $shown) source_graphic(sprintf(_('Category %s - signed result'),$axis), _('Amount'), $graph, _('Result'), '', 2, _('Category'));
	}
}

function gl_top($today) {
	$begin = date2sql(begin_fiscalyear());
	$today = date2sql($today);
	$sql = "SELECT SUM(amount) AS total, c.class_name, c.ctype FROM ".TB_PREF."gl_trans,".TB_PREF."chart_master AS a, ".TB_PREF."chart_types AS t, ".TB_PREF."chart_class AS c WHERE account = a.account_code AND a.account_type = t.id AND t.class_id = c.cid AND IF(c.ctype > 3, tran_date >= '$begin', tran_date >= '0000-00-00') AND tran_date <= '$today' GROUP BY c.cid ORDER BY c.cid"; 

	$result = db_query($sql, 'Transactions could not be calculated');
	
	return $result;
}

function gl_performance($today, $weeks=5) {
	global $SysPrefs;

	$begin = date2sql(begin_fiscalyear());
	$today = date2sql($today);
	$sep = $SysPrefs->dateseps[user_date_sep()];
	$sql = "SELECT week_name, sales, costs FROM(SELECT DATE_FORMAT(tran_date, '%Y{$sep}%u') AS week_name, SUM(IF(c.ctype = 4, amount * -1, 0)) AS sales, SUM(IF(c.ctype = 6, amount, 0)) AS costs FROM "
		.TB_PREF."gl_trans, ".TB_PREF."chart_master AS a, ".TB_PREF."chart_types AS t, ".TB_PREF."chart_class AS c WHERE(c.ctype = 4 OR c.ctype = 6) AND account = a.account_code AND a.account_type = t.id AND t.class_id = c.cid AND tran_date >= '$begin' AND tran_date <= '$today' GROUP BY week_name ORDER BY week_name DESC LIMIT 0, $weeks) b GROUP BY week_name ORDER BY week_name ASC";

	$result = db_query($sql, 'Transactions could not be calculated');

	return $result;
}

/** Render an existing graph; optional Y caption supports correctly labeled horizontal bars. */
function source_graphic($title, $x_axis, $pg, $graphic1, $graphic2='', $type=2, $y_axis=null) {
	global $SysPrefs;

	$pg->axis_x    = $x_axis;
	$pg->axis_y    = $y_axis === null ? _('Amount') : $y_axis;
	$pg->graphic_1 = empty($graphic1) ? '' : $graphic1;
	$pg->graphic_2 = empty($graphic2) ? '' : $graphic2;
	$pg->type      = $type;
	$pg->skin      = 1;
	$pg->built_in  = false;
	$pg->latin_notation = ($SysPrefs->decseps[user_dec_sep()] != '.');

	echo "<center>";
	$pg->display();
	echo "</center>";
}

function customer_trans($today) {
	$today = date2sql($today);

	$sql = "SELECT trans.trans_no, trans.reference,	trans.tran_date, trans.due_date, debtor.debtor_no, debtor.name, branch.br_name, debtor.curr_code, "
		."(trans.ov_amount + trans.ov_gst + trans.ov_freight + trans.ov_freight_tax + trans.ov_discount) AS total, "
		."(trans.ov_amount + trans.ov_gst + trans.ov_freight + trans.ov_freight_tax + trans.ov_discount - trans.alloc) AS remainder, DATEDIFF(".db_escape($today).", trans.due_date) AS days FROM "
		.TB_PREF."debtor_trans as trans, ".TB_PREF."debtors_master as debtor, ".TB_PREF."cust_branch as branch WHERE debtor.debtor_no = trans.debtor_no AND trans.branch_code = branch.branch_code AND trans.type = "
		.ST_SALESINVOICE." AND (trans.ov_amount + trans.ov_gst + trans.ov_freight + trans.ov_freight_tax + trans.ov_discount - trans.alloc) > "
		.FLOAT_COMP_DELTA." AND DATEDIFF(".db_escape($today).", trans.due_date) > 0 ORDER BY days DESC";

	$result = db_query($sql, 'could not get customer transactions');

	return $result;
}

function calculate_next_invoice($myrow) {
	if ($myrow['last_sent'] == '0000-00-00')
		$next = sql2date($myrow['begin']);
	else
		$next = sql2date($myrow['last_sent']);
	$next = add_months($next, $myrow['monthly']);
	$next = add_days($next, $myrow['days']);
	return add_days($next, -1);
}

function supplier_trans($today) {
	$today = date2sql($today);
	$sql = "SELECT trans.trans_no, trans.reference, trans.tran_date, trans.due_date, s.supplier_id, s.supp_name, s.curr_code, (trans.ov_amount + trans.ov_gst + trans.ov_discount) AS total, (trans.ov_amount + trans.ov_gst + trans.ov_discount - trans.alloc) AS remainder, DATEDIFF('$today', trans.due_date) AS days FROM "
		.TB_PREF."supp_trans as trans, ".TB_PREF."suppliers as s WHERE s.supplier_id = trans.supplier_id AND trans.type = ".ST_SUPPINVOICE
		." AND (ABS(trans.ov_amount + trans.ov_gst + trans.ov_discount) - trans.alloc) > ".FLOAT_COMP_DELTA." AND DATEDIFF('$today', trans.due_date) > 0 ORDER BY days DESC";

	$result = db_query($sql, 'could not get supplier transactions');
	
	return $result;
}

function supplier_unpaid_invoices($today) {
	$today = date2sql($today);
	$sql = "SELECT trans.trans_no, trans.reference, trans.tran_date, trans.due_date, s.supplier_id, s.supp_name, s.curr_code, (trans.ov_amount + trans.ov_gst + trans.ov_discount) AS total, (trans.ov_amount + trans.ov_gst + trans.ov_discount - trans.alloc) AS remainder, DATEDIFF(trans.due_date, '$today') AS days FROM "
		.TB_PREF."supp_trans as trans, ".TB_PREF."suppliers as s WHERE s.supplier_id = trans.supplier_id AND trans.type = ".ST_SUPPINVOICE
		." AND (ABS(trans.ov_amount + trans.ov_gst + trans.ov_discount) - trans.alloc) > ".FLOAT_COMP_DELTA." AND DATEDIFF('$today', trans.due_date) <= 0 ORDER BY days ASC";

	return db_query($sql, 'could not get supplier transactions');
}

// ═══════════════════════════════════════════════════════════════
// CRM DASHBOARD HELPER FUNCTIONS
// ═══════════════════════════════════════════════════════════════

/**
 * Count active leads (not opportunities, not inactive).
 *
 * @return int
 */
function dashboard_count_crm_leads() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."crm_leads
		WHERE inactive = 0 AND is_opportunity = 0";

	return (int)get_dashboard_scalar_value($sql, _('Could not count CRM leads'));
}

/**
 * Count active opportunities (is_opportunity=1, not inactive, not won/lost).
 *
 * @return int
 */
function dashboard_count_crm_opportunities() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."crm_leads
		WHERE inactive = 0 AND is_opportunity = 1
		AND lead_status NOT IN ('won', 'lost')";

	return (int)get_dashboard_scalar_value($sql, _('Could not count CRM opportunities'));
}

/**
 * Get total pipeline value (sum of expected_revenue for active opportunities).
 *
 * @return float
 */
function dashboard_crm_pipeline_value() {
	$sql = "SELECT COALESCE(SUM(expected_revenue), 0) FROM ".TB_PREF."crm_leads
		WHERE inactive = 0 AND is_opportunity = 1
		AND lead_status NOT IN ('won', 'lost')";

	return (float)get_dashboard_scalar_value($sql, _('Could not get pipeline value'));
}

/**
 * Count won opportunities.
 *
 * @return int
 */
function dashboard_count_crm_won() {
	$sql = "SELECT COUNT(*) FROM ".TB_PREF."crm_leads
		WHERE inactive = 0 AND is_opportunity = 1 AND lead_status = 'won'";

	return (int)get_dashboard_scalar_value($sql, _('Could not count won opportunities'));
}

/**
 * Get opportunity counts grouped by pipeline stage.
 *
 * @return resource DB result with columns: stage_name, probability, total, revenue
 */
function dashboard_crm_pipeline_by_stage() {
	$sql = "SELECT s.name AS stage_name, s.probability,
			COUNT(l.id) AS total,
			COALESCE(SUM(l.expected_revenue), 0) AS revenue
		FROM ".TB_PREF."crm_sales_stages s
		LEFT JOIN ".TB_PREF."crm_leads l
			ON l.stage_id = s.id AND l.inactive = 0
			AND l.is_opportunity = 1 AND l.lead_status NOT IN ('won', 'lost')
		WHERE s.active = 1
		GROUP BY s.id, s.name, s.probability
		ORDER BY s.sequence";

	return db_query($sql, _('Could not get pipeline by stage'));
}

/**
 * Get recent leads ordered by creation date.
 *
 * @param int $limit Number of leads to return.
 * @return resource DB result
 */
function dashboard_crm_recent_leads($limit = 10) {
	$limit = (int)$limit;
	$sql = "SELECT l.id, l.lead_ref, l.title, l.company_name, l.contact_name,
			l.lead_status, l.is_opportunity, l.expected_revenue, l.date_created,
			COALESCE(s.name, '') AS stage_name
		FROM ".TB_PREF."crm_leads l
		LEFT JOIN ".TB_PREF."crm_sales_stages s ON l.stage_id = s.id
		WHERE l.inactive = 0
		ORDER BY l.date_created DESC
		LIMIT ".$limit;

	return db_query($sql, _('Could not get recent leads'));
}

/**
 * Get lead counts grouped by lead source.
 *
 * @return resource DB result with columns: source_name, total
 */
function dashboard_crm_leads_by_source() {
	$sql = "SELECT COALESCE(ls.name, '"._('Unknown')."') AS source_name,
			COUNT(l.id) AS total
		FROM ".TB_PREF."crm_leads l
		LEFT JOIN ".TB_PREF."crm_lead_sources ls ON l.lead_source_id = ls.id
		WHERE l.inactive = 0
		GROUP BY ls.id, ls.name
		ORDER BY total DESC";

	return db_query($sql, _('Could not get leads by source'));
}

//--------------------------------------------------------------------
// Advanced Inventory Dashboard Functions
//--------------------------------------------------------------------

/**
 * Get items expiring within the given number of days (batch tracking).
 *
 * @param int $days Number of days to look ahead
 * @param int $limit Maximum rows to return
 * @return resource DB result with columns: stock_id, description, batch_no, expiry_date, qty_on_hand, location_name
 */
function dashboard_get_expiring_batches($days = 30, $limit = 10) {
	if (!dashboard_table_exists('stock_batch_tracking'))
		return db_query("SELECT 1 WHERE 0", _('Table not found'));

	$cutoff = date('Y-m-d', strtotime("+{$days} days"));
	$sql = "SELECT bt.stock_id, s.description, bt.batch_no, bt.expiry_date,
			bt.quantity AS qty_on_hand, l.location_name
		FROM ".TB_PREF."stock_batch_tracking bt
		INNER JOIN ".TB_PREF."stock_master s ON bt.stock_id = s.stock_id
		LEFT JOIN ".TB_PREF."locations l ON bt.loc_code = l.loc_code
		WHERE bt.expiry_date IS NOT NULL
			AND bt.expiry_date <= ".db_escape($cutoff)."
			AND bt.expiry_date >= CURDATE()
			AND bt.quantity > 0
		ORDER BY bt.expiry_date ASC
		LIMIT ".db_escape($limit);

	return db_query($sql, _('Could not get expiring batches'));
}

/**
 * Get warranty items expiring within the given number of days.
 *
 * @param int $days Number of days to look ahead
 * @param int $limit Maximum rows to return
 * @return resource DB result with columns: stock_id, description, serial_no, warranty_end, debtor_name
 */
function dashboard_get_warranty_expiring($days = 30, $limit = 10) {
	if (!dashboard_table_exists('stock_warranty'))
		return db_query("SELECT 1 WHERE 0", _('Table not found'));

	$cutoff = date('Y-m-d', strtotime("+{$days} days"));
	$sql = "SELECT w.stock_id, s.description, w.serial_no, w.warranty_end,
			COALESCE(d.name, '') AS debtor_name
		FROM ".TB_PREF."stock_warranty w
		INNER JOIN ".TB_PREF."stock_master s ON w.stock_id = s.stock_id
		LEFT JOIN ".TB_PREF."debtors_master d ON w.debtor_no = d.debtor_no
		WHERE w.warranty_end IS NOT NULL
			AND w.warranty_end <= ".db_escape($cutoff)."
			AND w.warranty_end >= CURDATE()
		ORDER BY w.warranty_end ASC
		LIMIT ".db_escape($limit);

	return db_query($sql, _('Could not get expiring warranties'));
}

/**
 * Count pending quality inspections.
 *
 * @return int Number of pending QC inspections
 */
function dashboard_count_pending_qc() {
	if (!dashboard_table_exists('stock_qc_inspections'))
		return 0;

	$sql = "SELECT COUNT(*) AS cnt
		FROM ".TB_PREF."stock_qc_inspections
		WHERE result = 'pending'";

	$result = db_query($sql, _('Could not count pending QC'));
	$row = db_fetch($result);
	return $row ? $row['cnt'] : 0;
}

/**
 * Get serial number status summary counts.
 *
 * @return resource DB result with columns: status, total
 */
function dashboard_get_serial_status_summary() {
	if (!dashboard_table_exists('stock_serial_tracking'))
		return db_query("SELECT 1 WHERE 0", _('Table not found'));

	$sql = "SELECT
			CASE
				WHEN st.is_sold = 1 THEN '"._('Sold')."'
				WHEN st.is_scrapped = 1 THEN '"._('Scrapped')."'
				WHEN st.quantity > 0 THEN '"._('In Stock')."'
				ELSE '"._('Other')."'
			END AS status,
			COUNT(*) AS total
		FROM ".TB_PREF."stock_serial_tracking st
		GROUP BY status
		ORDER BY total DESC";

	return db_query($sql, _('Could not get serial status summary'));
}

/**
 * Count items currently under active recall.
 *
 * @return int Number of active recalls
 */
function dashboard_count_active_recalls() {
	if (!dashboard_table_exists('stock_recalls'))
		return 0;

	$sql = "SELECT COUNT(*) AS cnt
		FROM ".TB_PREF."stock_recalls
		WHERE status = 'active'";

	$result = db_query($sql, _('Could not count active recalls'));
	$row = db_fetch($result);
	return $row ? $row['cnt'] : 0;
}

/**
 * Get items currently in quarantine (from QC holds).
 *
 * @param int $limit Maximum rows to return
 * @return resource DB result with columns: stock_id, description, batch_no, qty, location_name, hold_date
 */
function dashboard_get_quarantine_items($limit = 10) {
	if (!dashboard_table_exists('stock_qc_inspections'))
		return db_query("SELECT 1 WHERE 0", _('Table not found'));

	$sql = "SELECT qi.stock_id, s.description,
			COALESCE(qi.batch_no, qi.serial_no, '') AS batch_no,
			qi.quantity AS qty, COALESCE(l.location_name, '') AS location_name,
			qi.inspection_date AS hold_date
		FROM ".TB_PREF."stock_qc_inspections qi
		INNER JOIN ".TB_PREF."stock_master s ON qi.stock_id = s.stock_id
		LEFT JOIN ".TB_PREF."locations l ON qi.loc_code = l.loc_code
		WHERE qi.result = 'quarantine'
		ORDER BY qi.inspection_date DESC
		LIMIT ".db_escape($limit);

	return db_query($sql, _('Could not get quarantine items'));
}

/**
 * Count open (unresolved) warranty claims.
 *
 * @return int Number of open warranty claims
 */
function dashboard_count_open_warranty_claims() {
	if (!dashboard_table_exists('stock_warranty_claims'))
		return 0;

	$sql = "SELECT COUNT(*) AS cnt
		FROM ".TB_PREF."stock_warranty_claims
		WHERE status IN ('open', 'pending')";

	$result = db_query($sql, _('Could not count open warranty claims'));
	$row = db_fetch($result);
	return $row ? $row['cnt'] : 0;
}
