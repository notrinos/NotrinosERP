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
namespace Notrinos\Reporting;

/** Database reads for the Stock reports. */
final class StockReportQueries
{
	/** Price listing items. */
	public static function get_price_listing_items($category=0) {
			$sql = "SELECT item.stock_id, item.description AS name,
					item.material_cost AS Standardcost,
					item.category_id,item.units,
					category.description
				FROM ".TB_PREF."stock_master item,
					".TB_PREF."stock_category category
				WHERE item.category_id=category.category_id AND NOT item.inactive";
			if ($category != 0)
				$sql .= " AND category.category_id = ".db_escape($category);
			$sql .= " AND item.mb_flag<> 'F' ORDER BY item.category_id,
					item.stock_id";

		return db_query($sql, 'No transactions were returned');
	}


	/** Price listing kits. */
	public static function get_price_listing_kits($category=0) {
		$sql = "SELECT i.item_code AS kit_code, i.description AS kit_name, c.category_id AS cat_id, c.description AS cat_name, count(*)>1 AS kit
				FROM
					".TB_PREF."item_codes i
					LEFT JOIN ".TB_PREF."stock_category c ON i.category_id=c.category_id
				WHERE !i.is_foreign AND i.item_code!=i.stock_id";
		if ($category != 0)
			$sql .= " AND c.category_id = ".db_escape($category);
		$sql .= " GROUP BY i.item_code";
		return db_query($sql, 'No kits were returned');
	}


	/**
	 * Load all pricing and sales-kit inputs needed by the price listing.
	 *
	 * @param string $currency Selected report currency.
	 * @param int $sales_type_id Selected sales type ID.
	 * @param string $home_currency Company currency.
	 * @return array Pricing metadata and maps keyed by their natural IDs.
	 */
	public static function load_price_listing_context($currency, $sales_type_id, $home_currency) {
		$context = array(
			'currency_name' => '',
			'sales_types' => array(),
			'prices' => array(),
			'has_price_rows' => array(),
			'costs' => array(),
			'kit_graph' => array(),
			'currency' => $currency,
			'home_currency' => $home_currency,
			'sales_type_id' => $sales_type_id,
			'base_sales_type_id' => get_base_sales_type(),
			'add_pct' => get_company_pref('add_pct'),
			'round_to' => get_company_pref('round_to'),
			'rates' => array()
		);

		$sql = "SELECT curr_abrev, currency FROM ".TB_PREF."currencies
			WHERE curr_abrev=".db_escape($currency);
		$result = db_query($sql, 'Could not load price-listing currency');
		$row = db_fetch($result);
		if ($row)
			$context['currency_name'] = $row['currency'];

		$sql = "SELECT id, sales_type, factor FROM ".TB_PREF."sales_types";
		$result = db_query($sql, 'Could not load sales types for price listing');
		while ($row = db_fetch($result))
			$context['sales_types'][$row['id']] = $row;

		$sql = "SELECT stock_id, sales_type_id, curr_abrev, price
			FROM ".TB_PREF."prices
			WHERE curr_abrev=".db_escape($currency)."
				OR curr_abrev=".db_escape($home_currency);
		$result = db_query($sql, 'Could not load prices for price listing');
		while ($row = db_fetch($result)) {
			$context['prices'][$row['stock_id']][$row['sales_type_id']][$row['curr_abrev']]
				= $row['price'];
			$context['has_price_rows'][$row['stock_id']] = true;
		}

		$sql = "SELECT stock_id, material_cost FROM ".TB_PREF."stock_master";
		$result = db_query($sql, 'Could not load item costs for price listing');
		while ($row = db_fetch($result))
			$context['costs'][$row['stock_id']] = $row['material_cost'];

		$sql = "SELECT DISTINCT kit.item_code AS parent_code,
				kit.stock_id AS component_code, kit.quantity
			FROM ".TB_PREF."item_codes kit
			INNER JOIN ".TB_PREF."item_codes component
				ON component.item_code=kit.stock_id
			ORDER BY kit.id";
		$result = db_query($sql, 'Could not load sales-kit graph');
		while ($row = db_fetch($result))
			$context['kit_graph'][$row['parent_code']][] = array(
				'component_code' => $row['component_code'],
				'quantity' => $row['quantity']
			);

		$date = new_doc_date();
		$context['rates'][$home_currency] = 1.0;
		$context['rates'][$currency] = round2(
			get_exchange_rate_from_home_currency($currency, $date), user_exrate_dec());

		return $context;
	}


	/**
	 * Load average movement costs for every item selected by the report.
	 *
	 * @param int $category Inventory category, or zero for all categories.
	 * @param string $location Location code, or 'all' for all locations.
	 * @param string|null $to_date Report end date.
	 * @return array Average costs keyed by stock ID.
	 */
	public static function get_inventory_average_costs($category, $location, $to_date) {
		if ($to_date == null)
			$to_date = Today();

		$to_date = date2sql($to_date);
		$sql = "SELECT move.stock_id,
				SUM(move.qty) AS total_qty,
				SUM(move.qty * IFNULL(CASE
					WHEN move.type IN (".ST_SUPPRECEIVE.", ".ST_SUPPCREDIT.") THEN
						move.price * IF(supplier.supplier_id > 0,
							IF(ISNULL(grn.rate), credit.rate, grn.rate), 1)
					ELSE move.standard_cost
				END, 0)) AS total_cost
			FROM ".TB_PREF."stock_moves move
			INNER JOIN ".TB_PREF."stock_master item ON item.stock_id=move.stock_id
			LEFT JOIN ".TB_PREF."supp_trans credit
				ON credit.trans_no=move.trans_no AND credit.type=move.type
			LEFT JOIN ".TB_PREF."grn_batch grn
				ON grn.id=move.trans_no AND move.type=".ST_SUPPRECEIVE."
			LEFT JOIN ".TB_PREF."suppliers supplier
				ON IFNULL(grn.supplier_id, credit.supplier_id)=supplier.supplier_id
			WHERE move.tran_date <= ".db_escape($to_date)."
				AND move.standard_cost > 0.001
				AND move.qty <> 0
				AND move.type <> ".ST_LOCTRANSFER."
				AND item.mb_flag <> 'D' AND item.mb_flag <> 'F'";

		if ($category != 0)
			$sql .= " AND item.category_id = ".db_escape($category);
		if ($location != 'all')
			$sql .= " AND move.loc_code = ".db_escape($location);

		$sql .= " GROUP BY move.stock_id";
		$result = db_query($sql, 'No standard cost transactions were returned');
		$costs = array();
		while ($row = db_fetch($result))
			$costs[$row['stock_id']] = $row['total_qty'] == 0 ? 0 : $row['total_cost'] / $row['total_qty'];

		return $costs;
	}


	/**
	 * Fetch the inventory valuation rows and unit precision in one query.
	 *
	 * @param int $category Inventory category, or zero for all categories.
	 * @param string $location Location code, or 'all' for all locations.
	 * @param string $date Report end date.
	 * @return resource Database result.
	 */
	public static function get_inventory_valuation_report_transactions($category, $location, $date) {

		$dec = user_qty_dec();
		$sql = "SELECT item.category_id,
				category.description AS cat_description,
				item.stock_id,
				item.units,
				item.description, item.inactive,
				move.loc_code,
				units.decimals,
				SUM(move.qty) AS QtyOnHand,
				item.material_cost AS UnitCost,
				SUM(move.qty) * item.material_cost AS ItemTotal
				FROM "
				.TB_PREF."stock_master item,"
				.TB_PREF."stock_category category,"
				.TB_PREF."stock_moves move,"
				.TB_PREF."item_units units
			WHERE item.stock_id=move.stock_id
			AND item.category_id=category.category_id
			AND item.mb_flag<>'D' AND mb_flag <> 'F'
			AND move.tran_date <= ".db_escape(date2sql($date))."
			AND item.units = units.abbr";
			if ($category != 0)
				$sql .= " AND item.category_id = ".db_escape($category);
			if ($location != 'all')
				$sql .= " AND move.loc_code = ".db_escape($location);
			$sql .= "
			GROUP BY item.category_id,
				category.description, ";
			if ($location != 'all')
				$sql .= "move.loc_code, ";
			$sql .= "item.stock_id,
				item.units,
				item.description,
				item.inactive,
				item.material_cost,
				units.decimals
			HAVING ROUND(SUM(move.qty), IF(units.decimals <> -1, units.decimals, ".(int)$dec.")) != 0";
			$sql .= " ORDER BY item.category_id, item.stock_id";

		return db_query($sql, 'No transactions were returned');
	}


	/** Inventory planning report items. */
	public static function get_inventory_planning_report_items($category, $location) {
		$sql = "SELECT item.category_id,
				category.description AS cat_description,
				item.stock_id,
				item.description, item.inactive,
				unit.decimals AS qty_dec,
				COALESCE(qoh.loc_code, '') AS loc_code,
				COALESCE(qoh.quantity, 0) AS qty_on_hand
			FROM ".TB_PREF."stock_master item
			INNER JOIN ".TB_PREF."stock_category category
				ON item.category_id=category.category_id
			LEFT JOIN ".TB_PREF."item_units unit ON unit.abbr=item.units
			LEFT JOIN (
				SELECT stock_id, MIN(loc_code) AS loc_code, SUM(qty) AS quantity
				FROM ".TB_PREF."stock_moves";
		if ($location != 'all')
			$sql .= " WHERE loc_code=".db_escape($location);
		$sql .= " GROUP BY stock_id
			) qoh ON qoh.stock_id=item.stock_id";
		if ($location != 'all')
			$sql .= " LEFT JOIN (
				SELECT DISTINCT stock_id FROM ".TB_PREF."stock_moves
			) moved ON moved.stock_id=item.stock_id";
		$sql .= " WHERE 1=1
			AND (item.mb_flag='B' OR item.mb_flag='M')";
		if ($category != 0)
			$sql .= " AND item.category_id = ".db_escape($category);
		if ($location != 'all')
			$sql .= " AND (moved.stock_id IS NULL OR qoh.stock_id IS NOT NULL)";
		$sql .= " ORDER BY item.category_id,
			item.stock_id";

		return db_query($sql, 'No transactions were returned');

	}


	/**
	 * Load five sales periods for every selected item in one aggregate query.
	 *
	 * @param int $category Inventory category, or zero for all categories.
	 * @param string $location Location code, or "all" for all locations.
	 * @return array Period quantities keyed by stock ID.
	 */
	public static function get_inventory_planning_report_periods($category, $location) {
		$date5 = date('Y-m-d');
		$date4 = date('Y-m-d',mktime(0,0,0,date('m'),1,date('Y')));
		$date3 = date('Y-m-d',mktime(0,0,0,date('m')-1,1,date('Y')));
		$date2 = date('Y-m-d',mktime(0,0,0,date('m')-2,1,date('Y')));
		$date1 = date('Y-m-d',mktime(0,0,0,date('m')-3,1,date('Y')));
		$date0 = date('Y-m-d',mktime(0,0,0,date('m')-4,1,date('Y')));

		$sql = "SELECT move.stock_id, move.loc_code,
					SUM(CASE WHEN tran_date >= ".db_escape($date0)." AND tran_date < ".db_escape($date1)." THEN -qty ELSE 0 END) AS prd0,
					SUM(CASE WHEN tran_date >= ".db_escape($date1)." AND tran_date < ".db_escape($date2)." THEN -qty ELSE 0 END) AS prd1,
					SUM(CASE WHEN tran_date >= ".db_escape($date2)." AND tran_date < ".db_escape($date3)." THEN -qty ELSE 0 END) AS prd2,
					SUM(CASE WHEN tran_date >= ".db_escape($date3)." AND tran_date < ".db_escape($date4)." THEN -qty ELSE 0 END) AS prd3,
					SUM(CASE WHEN tran_date >= ".db_escape($date4)." AND tran_date <= ".db_escape($date5)." THEN -qty ELSE 0 END) AS prd4
				FROM ".TB_PREF."stock_moves move
				INNER JOIN ".TB_PREF."stock_master item ON item.stock_id=move.stock_id
				WHERE move.tran_date >= ".db_escape($date0)." AND move.tran_date <= ".db_escape($date5)."
				AND (move.type=13 OR move.type=11)
				AND (item.mb_flag='B' OR item.mb_flag='M')";
		if ($category != 0)
			$sql .= " AND item.category_id=".db_escape($category);
		if ($location != 'all')
			$sql .= " AND move.loc_code=".db_escape($location);
		$sql .= " GROUP BY move.stock_id, move.loc_code";

		$result = db_query($sql, 'No transactions were returned');
		$periods = array();
		while ($row = db_fetch($result))
			$periods[$row['stock_id']][$row['loc_code']] = $row;
		return $periods;
	}


	/** Inventory stock check report items. */
	public static function get_inventory_stock_check_report_items($category, $location, $item_like) {
		$sql = "SELECT item.category_id,
				category.description AS cat_description,
				item.stock_id, item.units,
				item.description, item.inactive,
				unit.decimals AS qty_dec,
				COALESCE(qoh.quantity, 0) AS QtyOnHand
			FROM ".TB_PREF."stock_master item
			INNER JOIN ".TB_PREF."stock_category category
				ON item.category_id=category.category_id
			LEFT JOIN ".TB_PREF."item_units unit ON unit.abbr=item.units
			LEFT JOIN (
				SELECT stock_id, SUM(qty) AS quantity
				FROM ".TB_PREF."stock_moves";
		if ($location != 'all')
			$sql .= " WHERE loc_code=".db_escape($location);
		$sql .= " GROUP BY stock_id
			) qoh ON qoh.stock_id=item.stock_id";
		if ($location != 'all')
			$sql .= " LEFT JOIN (
				SELECT DISTINCT stock_id FROM ".TB_PREF."stock_moves
			) moved ON moved.stock_id=item.stock_id";
		$sql .= " WHERE 1=1
			AND (item.mb_flag='B' OR item.mb_flag='M')";
		if ($category != 0)
			$sql .= " AND item.category_id = ".db_escape($category);
		if ($location != 'all')
			$sql .= " AND (moved.stock_id IS NULL OR qoh.stock_id IS NOT NULL)";
		if($item_like) {
			$regexp = null;

			if(sscanf($item_like, "/%s", $regexp)==1)
				$sql .= " AND item.stock_id RLIKE ".db_escape($regexp);
			else
				$sql .= " AND item.stock_id LIKE ".db_escape($item_like);
		}
		$sql .= " ORDER BY item.category_id,
			item.stock_id";

		return db_query($sql, 'No transactions were returned');
	}


	/** Inventory sales report transactions. */
	public static function get_inventory_sales_report_transactions($category, $location, $fromcust, $from, $to, $show_service) {
		$from = date2sql($from);
		$to = date2sql($to);

		$sql = "SELECT item.category_id,
				category.description AS cat_description,
				item.stock_id,
				item.description, item.inactive,
				item.mb_flag,
				move.loc_code,
				trans.debtor_no,
				debtor.name AS debtor_name,
				move.tran_date,
				SUM(-move.qty) AS qty,
				SUM(-move.qty*move.price) AS amt,
				SUM(-IF(move.standard_cost <> 0, move.qty * move.standard_cost, move.qty *item.material_cost)) AS cost
			FROM ".TB_PREF."stock_master item,
				".TB_PREF."stock_category category,
				".TB_PREF."debtor_trans trans,
				".TB_PREF."debtors_master debtor,
				".TB_PREF."stock_moves move
			WHERE item.stock_id=move.stock_id
			AND item.category_id=category.category_id
			AND trans.debtor_no=debtor.debtor_no
			AND move.type=trans.type
			AND move.trans_no=trans.trans_no
			AND move.tran_date>=".db_escape($from)."
			AND move.tran_date<=".db_escape($to)."
			AND (trans.type=".ST_CUSTDELIVERY." OR move.type=".ST_CUSTCREDIT.")";

		if (!$show_service)
			$sql .= " AND (item.mb_flag='B' OR item.mb_flag='M')";
		else
			$sql .= " AND item.mb_flag<>'F'";
		if ($category != 0)
			$sql .= " AND item.category_id = ".db_escape($category);

		if ($location != '')
			$sql .= " AND move.loc_code = ".db_escape($location);

		if ($fromcust != '')
			$sql .= " AND debtor.debtor_no = ".db_escape($fromcust);

		$sql .= " GROUP BY item.stock_id, debtor.name ORDER BY item.category_id,
			item.stock_id, debtor.name";

		return db_query($sql, 'No transactions were returned');
	}


	/** Inventory purchasing report receipts. */
	public static function get_inventory_purchasing_report_receipts($from, $to) {
		$from = date2sql($from);
		$to = date2sql($to);

		$sql = "SELECT grn.id batch_no,
				grn.supplier_id,
				poline.*,
				item.description,
				grn_line.qty_recd,
				grn_line.quantity_inv,
				grn_line.id grn_item_id
			FROM "
				.TB_PREF."stock_master item,"
				.TB_PREF."purch_order_details poline,"
				.TB_PREF."grn_batch grn,"
				.TB_PREF."grn_items grn_line
			WHERE item.stock_id=poline.item_code
			AND grn.purch_order_no=poline.order_no
			AND grn.id = grn_line.grn_batch_id
			AND grn_line.po_detail_item = poline.po_detail_item
			AND grn_line.qty_recd>0
			AND grn.delivery_date>=".db_escape($from)."
			AND grn.delivery_date<=".db_escape($to)."
			AND item.mb_flag <>'F'
			ORDER BY item.stock_id, grn.delivery_date";

		return db_query($sql, 'No transactions were returned');

	}


	/** Inventory purchasing report invoices. */
	public static function get_inventory_purchasing_report_invoices($grn_item_id) {
		$sql = "SELECT
				inv_line.supp_trans_no inv_no,
				inv_line.quantity inv_qty,
				inv.rate,
				IF (inv.tax_included = 1, inv_line.unit_price - inv_line.unit_tax, inv_line.unit_price) inv_price
				FROM "
					.TB_PREF."grn_items grn_line,"
					.TB_PREF."supp_trans inv,"
					.TB_PREF."supp_invoice_items inv_line
				WHERE grn_line.id = inv_line.grn_item_id
				AND grn_line.po_detail_item = inv_line.po_detail_item_id
				AND grn_line.item_code = inv_line.stock_id
				AND inv.type = inv_line.supp_trans_type
				AND inv.trans_no = inv_line.supp_trans_no
				AND inv_line.supp_trans_type = 20
				AND inv_line.grn_item_id = ".$grn_item_id."
				ORDER BY inv_line.id asc";

		return db_query($sql, 'No transactions were returned');
	}


	/** Inventory movement report transactions. */
	public static function get_inventory_movement_report_transactions($category, $location, $fromsupp, $item, $from, $to) {
		$from = date2sql($from);
		$to = date2sql($to);
		$sql = "SELECT item.category_id,
				category.description AS cat_description,
				item.stock_id,
				item.description, item.inactive,
				move.loc_code,
				supplier.supplier_id , IF(ISNULL(grn.rate), credit.rate, grn.rate) ex_rate,
				supplier.supp_name AS supplier_name,
				move.tran_date,
				move.qty AS qty,
				move.price
			FROM ".TB_PREF."stock_moves move
					LEFT JOIN ".TB_PREF."supp_trans credit ON credit.trans_no=move.trans_no AND credit.type=move.type
					LEFT JOIN ".TB_PREF."grn_batch grn ON grn.id=move.trans_no AND 25=move.type
					LEFT JOIN ".TB_PREF."suppliers supplier ON IFNULL(grn.supplier_id, credit.supplier_id)=supplier.supplier_id,
				".TB_PREF."stock_master item,
				".TB_PREF."stock_category category
			WHERE item.stock_id=move.stock_id
			AND item.category_id=category.category_id
			AND move.tran_date>=".db_escape($from)."
			AND move.tran_date<=".db_escape($to)."
			AND (move.type=".ST_SUPPRECEIVE." OR move.type=".ST_SUPPCREDIT.")
			AND (item.mb_flag='B' OR item.mb_flag='M')";
			if ($category != 0)
				$sql .= " AND item.category_id = ".db_escape($category);
			if ($location != '')
				$sql .= " AND move.loc_code = ".db_escape($location);
			if ($fromsupp != '')
				$sql .= " AND supplier.supplier_id = ".db_escape($fromsupp);
			if ($item != '')
				$sql .= " AND item.stock_id = ".db_escape($item);
			$sql .= " ORDER BY item.category_id,
				supplier.supp_name, item.stock_id, move.tran_date";
		return db_query($sql, 'No transactions were returned');

	}


	/** Stock movement report supplier reference. */
	public static function get_stock_movement_report_supplier_reference($supplier_id, $stock_id, $date) {
		$sql = "SELECT trans.supp_reference
			FROM ".TB_PREF."supp_trans trans,
				".TB_PREF."supp_invoice_items line,
				".TB_PREF."grn_batch batch,
				".TB_PREF."grn_items item
			WHERE trans.type=line.supp_trans_type
			AND trans.trans_no=line.supp_trans_no
			AND item.grn_batch_id=batch.id
			AND item.item_code=line.stock_id
			AND trans.supplier_id=".db_escape($supplier_id)."
			AND line.stock_id=".db_escape($stock_id)."
			AND trans.tran_date=".db_escape($date);
		$result = db_query($sql, 'No transactions were returned');
		$row = db_fetch_row($result);
		if (isset($row[0]))
			return $row[0];
		else
			return '';
	}


	/**
	 * Fetch item metadata and all movement quantities in one conditional aggregate.
	 *
	 * Opening and closing quantities retain the voided-transaction exclusion used by
	 * get_qoh_on_date(), while period movements retain the report's existing behavior.
	 *
	 * @param int $category Inventory category, or zero for all categories.
	 * @param string $location Location code, or an empty string for all locations.
	 * @param string $from_date Period start date.
	 * @param string $to_date Period end date.
	 * @return resource Database result.
	 */
	public static function fetch_inventory_movements($category, $location, $from_date, $to_date) {
		$from_sql = date2sql($from_date == null ? Today() : $from_date);
		$to_sql = date2sql($to_date == null ? Today() : $to_date);
		$opening_sql = date2sql(add_days($from_date == null ? Today() : $from_date, -1));

		$sql = "SELECT stock.stock_id, stock.description AS name,
				stock.category_id, stock.units, cat.description,
				units.decimals,
				SUM(CASE WHEN voided.id IS NULL AND move.tran_date <= ".db_escape($opening_sql)."
					THEN move.qty ELSE 0 END) AS opening_qty,
				SUM(CASE WHEN move.tran_date >= ".db_escape($from_sql)." AND move.tran_date <= ".db_escape($to_sql)."
					AND move.qty > 0 THEN move.qty ELSE 0 END) AS inward_qty,
				-SUM(CASE WHEN move.tran_date >= ".db_escape($from_sql)." AND move.tran_date <= ".db_escape($to_sql)."
					AND move.qty < 0 THEN move.qty ELSE 0 END) AS outward_qty,
				SUM(CASE WHEN voided.id IS NULL AND move.tran_date <= ".db_escape($to_sql)."
					THEN move.qty ELSE 0 END) AS closing_qty
			FROM ".TB_PREF."stock_master stock
			LEFT JOIN ".TB_PREF."stock_category cat ON stock.category_id=cat.category_id
			LEFT JOIN ".TB_PREF."item_units units ON units.abbr=stock.units
			LEFT JOIN ".TB_PREF."stock_moves move ON move.stock_id=stock.stock_id";
		if ($location != '')
			$sql .= " AND move.loc_code=".db_escape($location);
		$sql .= " LEFT JOIN ".TB_PREF."voided voided
			ON voided.type=move.type AND voided.id=move.trans_no
			WHERE stock.mb_flag <> 'D' AND stock.mb_flag <> 'F'";
		if ($category != 0)
			$sql .= " AND cat.category_id = ".db_escape($category);
		$sql .= " GROUP BY stock.stock_id, stock.description, stock.category_id,
				stock.units, cat.description, units.decimals
			ORDER BY stock.category_id, stock.stock_id";

		return db_query($sql, 'No transactions were returned');
	}


	/**
	 * Fetch report item metadata and unit precision in one query.
	 *
	 * @param int $category Inventory category, or zero for all categories.
	 * @return resource Database result.
	 */
	public static function get_inventory_cost_report_items($category=0) {
		$sql = "SELECT stock.stock_id, stock.description AS name,
				stock.category_id, stock.units, cat.description,
				units.decimals
			FROM ".TB_PREF."stock_master stock
			LEFT JOIN ".TB_PREF."stock_category cat ON stock.category_id=cat.category_id
			LEFT JOIN ".TB_PREF."item_units units ON units.abbr=stock.units
			WHERE stock.mb_flag <> 'D' AND stock.mb_flag <> 'F'";
		if ($category != 0)
			$sql .= " AND cat.category_id = ".db_escape($category);
		$sql .= " ORDER BY stock.category_id, stock.stock_id";

		return db_query($sql, 'No transactions were returned');
	}


	/**
	 * Resolve a movement price in domestic currency without additional queries.
	 *
	 * @param array $movement Bulk-loaded stock movement row.
	 * @return float Domestic movement price.
	 */
	public static function get_bulk_domestic_price($movement) {
		if ($movement['type'] == ST_SUPPRECEIVE || $movement['type'] == ST_SUPPCREDIT) {
			$price = $movement['price'];
			if ($movement['person_id'] > 0)
				$price *= $movement['ex_rate'];
			return $price;
		}

		return $movement['standard_cost'];
	}

	/**
	 * Load the ordered movement history once and calculate every report metric by item.
	 *
	 * @param int $category Inventory category, or zero for all categories.
	 * @param string $location Location code, or an empty string for all locations.
	 * @param string $from_date Period start date.
	 * @param string $to_date Period end date.
	 * @return array Quantity and cost accumulators keyed by stock ID.
	 */
	public static function get_costed_movement_metrics($category, $location, $from_date, $to_date) {
		$from_sql = date2sql($from_date == null ? Today() : $from_date);
		$to_sql = date2sql($to_date == null ? Today() : $to_date);
		$sql = "SELECT move.stock_id, move.tran_date, move.trans_id, move.type,
				move.qty, move.price, move.standard_cost,
				supplier.supplier_id AS person_id,
				IF(ISNULL(grn.rate), credit.rate, grn.rate) AS ex_rate,
				voided.id AS voided_id
			FROM ".TB_PREF."stock_moves move
			INNER JOIN ".TB_PREF."stock_master stock ON stock.stock_id=move.stock_id
			LEFT JOIN ".TB_PREF."supp_trans credit
				ON credit.trans_no=move.trans_no AND credit.type=move.type
			LEFT JOIN ".TB_PREF."grn_batch grn
				ON grn.id=move.trans_no AND move.type=".ST_SUPPRECEIVE."
			LEFT JOIN ".TB_PREF."suppliers supplier
				ON IFNULL(grn.supplier_id, credit.supplier_id)=supplier.supplier_id
			LEFT JOIN ".TB_PREF."voided voided
				ON voided.type=move.type AND voided.id=move.trans_no
			WHERE move.tran_date <= ".db_escape($to_sql)."
				AND stock.mb_flag <> 'D' AND stock.mb_flag <> 'F'";
		if ($category != 0)
			$sql .= " AND stock.category_id=".db_escape($category);
		if ($location != '')
			$sql .= " AND move.loc_code=".db_escape($location);
		$sql .= " ORDER BY move.stock_id, move.tran_date, move.trans_id";

		$result = db_query($sql, 'No standard cost transactions were returned');
		$metrics = array();
		while ($movement = db_fetch($result)) {
			$stock_id = $movement['stock_id'];
			if (!isset($metrics[$stock_id])) {
				$metrics[$stock_id] = array(
					'opening_qty' => 0, 'inward_qty' => 0, 'outward_qty' => 0, 'closing_qty' => 0,
					'opening_cost_qty' => 0, 'opening_cost_total' => 0,
					'inward_cost_qty' => 0, 'inward_cost_total' => 0,
					'outward_cost_qty' => 0, 'outward_cost_total' => 0,
					'closing_cost_qty' => 0, 'closing_cost_total' => 0,
				);
			}

			$qty = $movement['qty'];
			$is_before_period = $movement['tran_date'] < $from_sql;
			if ($movement['voided_id'] === null) {
				if ($is_before_period)
					$metrics[$stock_id]['opening_qty'] += $qty;
				$metrics[$stock_id]['closing_qty'] += $qty;
			}

			if ($qty == 0 || $movement['type'] == ST_LOCTRANSFER)
				continue;

			$movement_cost = $qty * self::get_bulk_domestic_price($movement);
			$metrics[$stock_id]['closing_cost_qty'] += $qty;
			$metrics[$stock_id]['closing_cost_total'] += $movement_cost;
			if ($is_before_period) {
				$metrics[$stock_id]['opening_cost_qty'] += $qty;
				$metrics[$stock_id]['opening_cost_total'] += $movement_cost;
			}
			elseif ($qty > 0) {
				$metrics[$stock_id]['inward_qty'] += $qty;
				$metrics[$stock_id]['inward_cost_qty'] += $qty;
				$metrics[$stock_id]['inward_cost_total'] += $movement_cost;
			}
			else {
				$metrics[$stock_id]['outward_qty'] -= $qty;
				$metrics[$stock_id]['outward_cost_qty'] += $qty;
				$metrics[$stock_id]['outward_cost_total'] += $movement_cost;
			}
		}

		return $metrics;
	}


	/** Inventory sales history report transactions. */
	public static function get_inventory_sales_history_report_transactions($category, $from, $to) {
		$sql = "SELECT item.category_id,
				category.description AS cat_description,
				item.stock_id,
				item.description,
				line.unit_price * trans.rate AS unit_price,
				SUM(IF(line.debtor_trans_type = ".ST_CUSTCREDIT.", -line.quantity, line.quantity)) AS quantity
			FROM ".TB_PREF."stock_master item,
				".TB_PREF."stock_category category,
				".TB_PREF."debtor_trans trans,
				".TB_PREF."debtor_trans_details line
			WHERE line.stock_id = item.stock_id
			AND item.category_id=category.category_id
			AND line.debtor_trans_type=trans.type
			AND line.debtor_trans_no=trans.trans_no
			AND trans.tran_date>='".date2sql($from)."'
			AND trans.tran_date<='".date2sql($to)."'
			AND line.quantity<>0
			AND item.mb_flag <>'F'
			AND (line.debtor_trans_type = ".ST_SALESINVOICE." OR line.debtor_trans_type = ".ST_CUSTCREDIT.")";
			if ($category != 0)
				$sql .= " AND item.category_id = ".db_escape($category);
			$sql .= " GROUP BY item.category_id,
				category.description,
				item.stock_id,
				item.description,
				line.unit_price
			ORDER BY item.category_id, item.stock_id, line.unit_price";

		return db_query($sql, 'No transactions were returned');
	}


	/** Inventory movement detailed report transactions. */
	public static function get_inventory_movement_detailed_report_transactions($category, $location, $fromsupp, $item, $from, $to) {
		$from = date2sql($from);
		$to = date2sql($to);
		$sql = "SELECT item.category_id,
				category.description AS cat_description,
				item.stock_id,
				item.description, item.inactive,
				move.loc_code,
				supplier.supplier_id,
				supplier.supp_name AS supplier_name,
				move.trans_no,
				move.tran_date,
				move.qty AS qty,
				move.price
			FROM ".TB_PREF."stock_moves move
					LEFT JOIN ".TB_PREF."supp_trans credit ON credit.trans_no=move.trans_no AND credit.type=move.type
					LEFT JOIN ".TB_PREF."grn_batch grn ON grn.id=move.trans_no AND 25=move.type
					LEFT JOIN ".TB_PREF."suppliers supplier ON IFNULL(grn.supplier_id, credit.supplier_id)=supplier.supplier_id,
				".TB_PREF."stock_master item,
				".TB_PREF."stock_category category
			WHERE item.stock_id=move.stock_id
			AND item.category_id=category.category_id
			AND move.tran_date>=".db_escape($from)."
			AND move.tran_date<=".db_escape($to)."
			AND (move.type=".ST_SUPPRECEIVE." OR move.type=".ST_SUPPCREDIT.")
			AND (item.mb_flag='B' OR item.mb_flag='M')";
			if ($category != 0)
				$sql .= " AND item.category_id = ".db_escape($category);
			if ($location != '')
				$sql .= " AND move.loc_code = ".db_escape($location);
			if ($fromsupp != '')
				$sql .= " AND supplier.supplier_id = ".db_escape($fromsupp);
			if ($item != '')
				$sql .= " AND item.stock_id = ".db_escape($item);
			$sql .= " ORDER BY move.tran_date, move.trans_no,
				supplier.supp_name, item.category_id, item.stock_id";
		return db_query($sql, 'No transactions were returned');

	}


	/**
	 * Find a serial number by text search (serial_no across all items).
	 *
	 * @param string $search_text  Serial number text to find
	 * @return array|false  Serial record or false
	 */
	public static function find_traceability_report_serial($search_text) {
		if (empty($search_text))
			return false;

		$sql = "SELECT sn.*, sm.description AS item_description
			FROM " . TB_PREF . "serial_numbers sn
			INNER JOIN " . TB_PREF . "stock_master sm ON sn.stock_id = sm.stock_id
			WHERE sn.serial_no = " . db_escape($search_text) . "
			LIMIT 1";
		$result = db_query($sql, 'could not find serial');
		$row = db_fetch($result);
		return $row ? $row : false;
	}


	/**
	 * Find a batch by text search (batch_no across all items).
	 *
	 * @param string $search_text  Batch number text to find
	 * @return array|false  Batch record or false
	 */
	public static function find_traceability_report_batch($search_text) {
		if (empty($search_text))
			return false;

		$sql = "SELECT sb.*, sm.description AS item_description
			FROM " . TB_PREF . "stock_batches sb
			INNER JOIN " . TB_PREF . "stock_master sm ON sb.stock_id = sm.stock_id
			WHERE sb.batch_no = " . db_escape($search_text) . "
			LIMIT 1";
		$result = db_query($sql, 'could not find batch');
		$row = db_fetch($result);
		return $row ? $row : false;
	}
}
