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
 * Entity class for item_codes.
 *
 * PK-agnostic CRUD via static API: ::find(), ::all(), ::create(), ::modify(), ::remove().
 * ::all() returns a plain PHP array (foreach-ready).
 * ::all_db_resource() returns a DB resource for streaming/backward-compat with while(db_fetch()).
 *
 * Special: add_item_code() and update_item_code() have complex non-standard signatures
 * (conditional WHERE, foreign flag, etc.). The static methods provide clean data-array APIs
 * while wrapper functions preserve backward compatibility during migration.
 */
include_once($path_to_root . '/includes/db/class.entity.inc');

class item_codes_entity extends Entity {
	function __construct() {
		parent::__construct(
			'item_codes',
			array('id', 'item_code', 'stock_id', 'description', 'category_id', 'quantity', 'is_foreign', 'inactive'),
			'id'
		);
	}

	/** Reject nonpositive or nonnumeric quantities before the catalog write. */
	private static function validQuantity($data) {
		return !array_key_exists('quantity', $data) || (is_numeric($data['quantity'])
			&& is_finite((float)$data['quantity']) && (float)$data['quantity'] > 0);
	}

	/** Validate the normalized quantity supplied by native and import callers. */
	public function insert($data) {
		return self::validQuantity($data) && parent::insert($data);
	}

	/** A partial maintenance write may omit quantity. */
	public function update($key, $data) {
		return self::validQuantity($data) && parent::update($key, $data);
	}

	/**
	 * Update an item code.
	 *
	 * When $id == -1, the record is looked up by (item_code, stock_id) composite
	 * instead of the PK. This supports the items table editor where the item code
	 * PK is not known at call time.
	 *
	 * @param int    $id          Primary key, or -1 to look up by composite key
	 * @param string $item_code   EAN/UPC code
	 * @param string $stock_id    Stock item ID
	 * @param string $description Description
	 * @param int    $category    Category ID
	 * @param float  $qty         Quantity
	 * @param int    $foreign     Is foreign code flag (1=foreign, 0=kit)
	 * @return bool
	 */
	public static function update_item_code($id, $item_code, $stock_id, $description, $category, $qty, $foreign = 0) {
        if(!begin_transaction())return false;
        try{
            $insert=false;
            if($id===-1 || $id==='-1'){
                $rows=db_query('SELECT id,custom_data FROM '.TB_PREF.'item_codes WHERE item_code='.db_escape($item_code).' AND stock_id='.db_escape($stock_id).' FOR UPDATE');
                if(!$rows || db_num_rows($rows)>1){cancel_transaction();return false;}
                $row=db_fetch_assoc($rows);if($row)$id=$row['id'];else $insert=true;
            }
            $data=array('item_code'=>$item_code,'stock_id'=>$stock_id,'description'=>$description,'category_id'=>$category,'quantity'=>$qty,'is_foreign'=>$foreign);
            $saved=$insert?static::create($data):static::modify($id,$data);$insert_id=$insert && $saved?db_insert_id():0;
            if($saved && commit_transaction())return (!$insert || db_preserve_insert_id($insert_id))?$saved:false;
            cancel_transaction();return false;
        }catch(Exception $e){cancel_transaction();return false;}catch(Throwable $e){cancel_transaction();return false;}
    }
}
