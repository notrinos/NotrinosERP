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
include_once($path_to_root.'/includes/banking.inc');
include_once($path_to_root.'/includes/types.inc');
include_once($path_to_root.'/includes/current_user.inc');
include_once($path_to_root.'/includes/tracking_history.inc');

define('SEARCH_BUTTON', "<input %s type='submit' class='combo_submit' style='border:0;background:url($path_to_root/themes/"
	."%s/images/locate.png) no-repeat;%s' aspect='fallback' name='%s' value=' ' title='"._('Set filter')."'> ");

define('SELECT_BUTTON', "<input %s type='submit' class='combo_select' style='border:0;background:url($path_to_root/themes/"
	."%s/images/button_ok.png) no-repeat;%s' aspect='fallback' name='%s' value=' ' title='"._('Select')."'> ");

//----------------------------------------------------------------------------
//	Universal sql combo generator
//	$sql must return selector values and selector texts in columns 0 & 1
//	Options are merged with defaults.

function combo_input($name, $selected_id, $sql, $valfield, $namefield, $options=null, $type=null) {
	global $Ajax, $path_to_root, $SysPrefs, $search_types;

	$opts = array(		// default options
		'where'=> array(),		// additional constraints
		'order' => $namefield,	// list sort order
		// special option parameters
		'spec_option'=>false, 	// option text or false
		'spec_id' => 0,		// option id
		// submit on select parameters
		'default' => '', // default value when $_POST is not set
		'multi' => false,	// multiple select
		'select_submit' => false, //submit on select: true/false
		'async' => true,	// select update via ajax (true) vs _page_body reload
		// search box parameters
		'sel_hint' => null,
		'search_box' => false, 	// name or true/false
		'type' => 0,	// type of extended selector:
		// 0 - with (optional) visible search box, search by fragment inside id
		// 1 - with hidden search box, search by option text
		// 2 - with (optional) visible search box, search by fragment at the start of id
		// 3 - TODO reverse: box with hidden selector available via enter; this
		// would be convenient for optional ad hoc adding of new item
		'search_submit' => true, //search submit button: true/false
		'size' => 8,	// size and max of box tag
		'max' => 50,
		'height' => false,	// number of lines in select box
		'cells' => false,	// combo displayed as 2 <td></td> cells
		'search' => array(), // sql field names to search
		'format' => null, 	 // format functions for regular options
		'data_format' => null, // separate format for datalist entries (null = use 'format')
		'disabled' => false,
		'box_hint' => null, // box/selectors hints; null = std see below
		'category' => false, // category column name or false
		'show_inactive' => false, // show inactive records. 
		'editable' => false, // false, or length of editable entry field
		'layout_class' => '', // optional reusable class for combo layout styling
		'editlink' => false // link to entity entry/edit page (optional)
	);
	// ------ merge options with defaults ----------
	if($options != null)
		$opts = array_merge($opts, $options);
	if (!is_array($opts['where']))  $opts['where'] = array($opts['where']);

	$search_box = $opts['search_box']===true ? '_'.$name.'_edit' : $opts['search_box'];
	// select content filtered by search field:
	$search_submit = $opts['search_submit']===true ? '_'.$name.'_button' : $opts['search_submit'];
	// select set by select content field
	$search_button = $opts['editable'] ? '_'.$name.'_button' : ($search_box ? $search_submit : false);
	// datalist id
	$datalist_id = $opts['search_box'] === true ? $name.'_datalist' : $opts['search_box'];

	$select_submit = $opts['select_submit'];
	$spec_id = $opts['spec_id'];
	$spec_option = $opts['spec_option'];
	if ($opts['type'] == 0) {
		$by_id = true;
		$class = 'combo';
	}
	elseif($opts['type'] == 1) {
		$by_id = false;
		$class = 'combo2';
	}
	else {
		$by_id = true;
		$class = 'combo3';
	}

	$disabled = $opts['disabled'] ? 'disabled' : '';
	if (isset($opts['employee_selector_token'])) $disabled .= ' data-employee-fallback';
	$multi = $opts['multi'];
	
	if(!count($opts['search']))
		$opts['search'] = array($by_id ? $valfield : $namefield);
	
	if ($opts['sel_hint'] === null) 
		$opts['sel_hint'] = $by_id || $search_box == false ? '' : _('Press Space tab for search pattern entry');

	if ($opts['box_hint'] === null)
		$opts['box_hint'] = $search_box && $search_submit != false ? ($by_id ? _('Enter code fragment to search or * for all') : _('Enter description fragment to search or * for all')) :'';

	if ($selected_id == null)
		$selected_id = get_post($name, (string)$opts['default']);

	if(!is_array($selected_id))
		$selected_id = array((string)$selected_id); // code is generalized for multiple selection support

	$txt = get_post($search_box);
	$txt_match = is_string($txt) ? trim($txt) : '';
	$rel = '';
	$limit = '';

	if (isset($_POST['_'.$name.'_update'])) { // select list or search box change
		if ($by_id)
			$txt = $_POST[$name];
		if (!$opts['async'])
			$Ajax->activate('_page_body');
		else
			$Ajax->activate($name);
	}
	if (isset($_POST[$search_button])) {
		if (!$opts['async'])
			$Ajax->activate('_page_body');
		else
			$Ajax->activate($name);
	}
	if ($search_box) {
		// search related sql modifications

		$rel = "rel='$search_box'"; // set relation to list
		if ($opts['search_submit']) {
			if (isset($_POST[$search_button])) {
				if (empty($opts['employee_selector_preserve_selection'])) $selected_id = array();
				if (!$opts['async'])
					$Ajax->activate('_page_body');
				else
					$Ajax->activate($name);
			}
		}
	}

	// sql completion
	if (count($opts['where'])) {
		$where = strpos($sql, 'WHERE')==false ? ' WHERE ':' AND ';
		$where .= '('. implode(' AND ', $opts['where']) . ')';
		$group_pos = strpos($sql, 'GROUP BY');
		if ($group_pos) {
			$group = substr($sql, $group_pos);
			$sql = substr($sql, 0, $group_pos) . $where.' '.$group;
		}
		else
			$sql .= $where;
	}
	if ($opts['order'] != false) {
		if (!is_array($opts['order']))
			$opts['order'] = array($opts['order']);
		$sql .= ' ORDER BY '.implode(',',$opts['order']);
	}

	$sql .= $limit;
	// ------ make selector ----------
	$selector = '';
	$first_opt = '';
	$data_options = '';
	$first_id = false;
	$found = false;
	$lastcat = null;
	$edit = false;
	$pname = false;
	if (($type === 'customer' || $type === 'supplier') && !empty($SysPrefs->prefs['shortname_name_in_list']))
		$pname = true;

	if($result = isset($opts['employee_selector_rows']) ? true : db_query($sql)) {
		$employee_batch_rows = isset($opts['employee_selector_rows']) ? $opts['employee_selector_rows'] : null;
		if (isset($opts['employee_name_batch'])) {
			require_once($GLOBALS['path_to_root'].'/hrm/includes/db/employee_person_worker_db.inc');
			if ($employee_batch_rows === null) {
				$employee_batch_rows = array();
				while ($contact_row = db_fetch($result))
					$employee_batch_rows[] = $contact_row;
			}
			hrm_person_worker_prepare_employee_name_batch($employee_batch_rows,
				$selected_id, $opts, isset($_POST[$search_button]));
		}
		$employee_batch_index = 0;
		while ($employee_batch_rows !== null
			? isset($employee_batch_rows[$employee_batch_index]) && ($contact_row = $employee_batch_rows[$employee_batch_index++])
			: ($contact_row = db_fetch($result))) {
			$value = $contact_row[0];
			// Opted-in employee controls only: keep search-selected inactive rows.
			if ($employee_batch_rows !== null && !isset($_POST[$search_button])
				&& !$opts['show_inactive'] && !empty($contact_row['inactive'])
				&& !in_array((string)$value, $selected_id, true))
				continue;
			$descr = $opts['format']==null ?  $contact_row[1] : call_user_func($opts['format'], $contact_row, $pname);
			$data_descr = $opts['data_format'] !== null
				? call_user_func($opts['data_format'], $contact_row, true)
				: $descr;
			$value_text = trim((string)$value);
			$descr_text_raw = trim((string)$descr);
			$data_descr_raw = trim((string)$data_descr);
			$value_attr = htmlspecialchars((string)$value, ENT_QUOTES, 'UTF-8');
			// Stored names already carry HTML codes. Encoding them once more would show A &amp; B instead of A & B.
			$descr_text = htmlspecialchars((string)$descr, ENT_QUOTES, 'UTF-8', false);
			$sel = '';
            if (!isset($opts['employee_selector_token']) && isset($_POST[$search_button]) && $txt_match !== ''
				&& ($txt_match === $value_text
					|| in_array($txt_match, array($descr_text_raw, $data_descr_raw, html_entity_decode($descr_text_raw, ENT_QUOTES, 'UTF-8'),
						html_entity_decode($data_descr_raw, ENT_QUOTES, 'UTF-8')), true)))
				$selected_id[] = $value_text;

			if (in_array((string)$value, $selected_id, true)) {
				$sel = 'selected';
				$found = $value;
			}

			if(!$edit) { // abandon list construction if selected field is editable.
				// show selected option even if inactive 
				if (!$opts['show_inactive'] && @$contact_row['inactive'] && $sel==='')
					continue;
				else 
					$optclass = @$contact_row['inactive'] ? "class='inactive'" : '';

				if ($first_id === false) {
					$first_id = $value;
					$first_opt = $descr;
				}
				$cat = $contact_row[$opts['category']];
				if ($opts['category'] !== false && $cat != $lastcat) {
					if ($lastcat!==null)
						$selector .= '</optgroup>';
					$selector .= "<optgroup label='".htmlspecialchars((string)$cat, ENT_QUOTES, 'UTF-8', false)."'>\n";
					$lastcat = $cat;
				}
				$selector .= "<option ".$sel.' '.$optclass." value='".$value_attr."'>".$descr_text."</option>\n";
			}

			// Data list entry - use data_format if set, otherwise regular format
			$data_options .= "<option value='".$value_attr."'>".htmlspecialchars((string)$data_descr, ENT_QUOTES, 'UTF-8', false)."</option>\n";
		}
		if ($lastcat!==null)
			$selector .= '</optgroup>';
		if ($result !== true) db_free_result($result);
	}

	// Prepend special option.
	if ($spec_option !== false) { // if special option used - add it
		$first_id = $spec_id;
		$first_opt = $spec_option;
		$sel = $found===false ? 'selected' : '';
		$optclass = @$contact_row['inactive'] ? "class='inactive'" : '';
		$selector = "<option ".$sel." value='".htmlspecialchars((string)$first_id, ENT_QUOTES, 'UTF-8')."'>".htmlspecialchars((string)$first_opt, ENT_QUOTES, 'UTF-8', false)."</option>\n".$selector;
	}

	if ($found===false)
		$selected_id = array($first_id);
	
	$_POST[$name] = $multi ? $selected_id : $selected_id[0];
	$employee_search_attrs = isset($opts['employee_selector_token'])
		? " data-employee-search='".htmlspecialchars($opts['employee_selector_token'], ENT_QUOTES, 'UTF-8')
		."' data-employee-url='".htmlspecialchars($opts['employee_selector_url'], ENT_QUOTES, 'UTF-8')."'" : '';

	if (isset($opts['employee_selector_snapshot']))
		$employee_search_attrs .= " data-employee-snapshot='"
			.htmlspecialchars(json_encode($opts['employee_selector_snapshot']), ENT_QUOTES, 'UTF-8')."'";

	if ($SysPrefs->use_popup_search)
		$selector = "<select id='".htmlspecialchars($name, ENT_QUOTES, 'UTF-8')."' autocomplete='off' ".($multi ? 'multiple' : '')
		. ($opts['height']!==false ? ' size="'.$opts['height'].'"' : '')
		. "$disabled $employee_search_attrs name='".htmlspecialchars($name.($multi ? '[]':''), ENT_QUOTES, 'UTF-8')."' class='$class' title='"
		. htmlspecialchars((string)$opts['sel_hint'], ENT_QUOTES, 'UTF-8')."' $rel>".$selector."</select>\n";
	else
		$selector = "<select autocomplete='off' ".($multi ? "multiple" : '')
		. ($opts['height']!==false ? ' size="'.$opts['height'].'"' : '')
		. "$disabled $employee_search_attrs name='".htmlspecialchars($name.($multi ? '[]':''), ENT_QUOTES, 'UTF-8')."' class='$class' title='"
		. htmlspecialchars((string)$opts['sel_hint'], ENT_QUOTES, 'UTF-8')."' $rel>".$selector."</select>\n";
	if ($by_id && ($search_box != false || $opts['editable']) ) {
		// on first display show selector list
		if (isset($_POST[$search_box]) && $opts['editable'] && $edit) {
			$selector = "<input type='hidden' name='".htmlspecialchars($name, ENT_QUOTES, 'UTF-8')."' value='".htmlspecialchars($_POST[$name], ENT_QUOTES, 'UTF-8')."'>"
			."<input type='text' $disabled name='".htmlspecialchars($name.'_text', ENT_QUOTES, 'UTF-8')."' id='".htmlspecialchars($name.'_text', ENT_QUOTES, 'UTF-8')."' size='"
			.$opts['editable']."' maxlength='".$opts['max']."' $rel value='".htmlspecialchars((string)$edit, ENT_QUOTES, 'UTF-8')."'>\n";

			set_focus($name.'_text'); // prevent lost focus
		}
		else if (get_post($search_submit ? $search_submit : "_{$name}_button"))
			set_focus($name); // prevent lost focus
		if (!$opts['editable'])
			$txt = $found;
        if (isset($opts['employee_selector_term'])) $txt = $opts['employee_selector_term'];
		$datalist = "<datalist id='".htmlspecialchars($datalist_id, ENT_QUOTES, 'UTF-8')."'>".$data_options."</datalist>";
		$Ajax->addUpdate($name, $search_box, $txt ? $txt : '');
	}

	$Ajax->addUpdate($name, "_{$name}_sel", $selector);

	// span for select list/input field update
	$selector = "<span id='_{$name}_sel'>".$selector."</span>\n";

	// if selectable or editable list is used - add select button
	if ($select_submit != false || ($search_button && !isset($opts['employee_selector_token']))) {
	// button class selects form reload/ajax selector update
		$selector .= sprintf(SELECT_BUTTON, $disabled, user_theme(),
			(fallback_mode() ? '' : 'display:none;'),
			 '_'.$name.'_update')."\n";
	}

	// ------ make combo ----------
	$edit_entry = '';
	if ($search_box != false) {
		$edit_entry = "<input $disabled type='text' list='".htmlspecialchars($datalist_id, ENT_QUOTES, 'UTF-8')."' name='".htmlspecialchars($search_box, ENT_QUOTES, 'UTF-8')."' id='".htmlspecialchars($search_box, ENT_QUOTES, 'UTF-8')."' size='".
			$opts['size']."' maxlength='".$opts['max'].
			"' value='".htmlspecialchars((string)$txt, ENT_QUOTES, 'UTF-8')."' class='$class' rel='".htmlspecialchars($name, ENT_QUOTES, 'UTF-8')."' autocomplete='off' title='"
			.htmlspecialchars((string)$opts['box_hint'], ENT_QUOTES, 'UTF-8')."'"
			.(!fallback_mode() && !$by_id ? " style=display:none;":'')
			.">\n";
		if ($search_submit != false || $opts['editable']) {
			$edit_entry .= sprintf(SEARCH_BUTTON, $disabled, user_theme(),
				(fallback_mode() ? '' : 'display:none;'),
				$search_submit ? $search_submit : "_{$name}_button")."\n";
		}
		if(!empty($datalist))
			$edit_entry .= $datalist;
	}
	default_focus(isset($opts['employee_selector_token']) ? $name : (($search_box && $by_id) ? $search_box : $name));

	$search_btn = '';
	if ($SysPrefs->use_popup_search && (!isset($opts['fixed_asset']) || !$opts['fixed_asset'])) {
		$btn_title = '';
		$link = '';
		$id = $name;
		if ($SysPrefs->use_popup_windows && !empty($type)) {
			$type = strtolower($type);
			if($type === 'component') {
				$parent = $opts['parent'];
				$link = $path_to_root.$search_types[$type][0].$parent.$search_types[$type][1].$id;
				$btn_title = $search_types[$type][2];
			}
			elseif($type === 'branch') {
				$link = $path_to_root.$search_types[$type][0].$id.$search_types[$type][1];
				$btn_title = $search_types[$type][2];
			}
			else {
				$link = $path_to_root.$search_types[$type][0].$id;
				$btn_title = $search_types[$type][1];
			}
		}

		if ($link !== '')
			$search_btn = '<div hidden title="'.$btn_title.'" class="search_btn_container" id="_'.$name.'_search" onclick="javascript:lookupWindow(&quot;'.$link.'&quot;, &quot;&quot;);"><span class="search_btn_txt">'._('Advanced search')."</span>".default_theme_icon('search')."</div>";
	}

	if ($opts['editlink'])
		$selector .= ' '.$opts['editlink'];
	$layout_class = trim($opts['layout_class']) !== '' ? ' '.trim($opts['layout_class']) : '';
	if ($search_box && $opts['cells']) {
		if (ui_current_table_mode() != 'table') {
			$str = ($edit_entry != '' ? '<span class="combo-search-cell'.$layout_class.'">'.$edit_entry.'</span>' : '')."<span class='combo-select-cell".$layout_class."'><div class='list_container".$layout_class."'>".$selector.$search_btn."</div></span>";
		} else {
			$str = ($edit_entry != '' ? '<td class="combo-search-cell'.$layout_class.'">'.$edit_entry.'</td>' : '')."<td class='combo-select-cell".$layout_class."' nowrap><div class='list_container".$layout_class."'>".$selector.$search_btn."</div></td>";
		}
	}
	else
		$str = $edit_entry."<div class='list_container".$layout_class."'>".$selector.$search_btn."</div>";

	return $str;
}

/*
	Helper function.
	Returns true if selector $name is subject to update.
*/
function list_updated($name) {
	return isset($_POST['_'.$name.'_update']) || isset($_POST['_'.$name.'_button']);
}

//----------------------------------------------------------------------------------------------
//	Universal array combo generator
//	$items is array of options 'value' => 'description'
//	Options is reduced set of combo_selector options and is merged with defaults.

function array_selector($name, $selected_id, $items, $options=null) {
	global $Ajax;

	$opts = array(		// default options
		'spec_option'=>false, 	// option text or false
		'spec_id' => 0,		// option id
		'select_submit' => false, //submit on select: true/false
		'async' => true,	// select update via ajax (true) vs _page_body reload
		'default' => '', // default value when $_POST is not set
		'multi'=>false,	// multiple select
		// search box parameters
		'height' => false,	// number of lines in select box
		'sel_hint' => null,
		'disabled' => false,
		'class' => array()
	);
	// ------ merge options with defaults ----------
	if($options != null)
		$opts = array_merge($opts, $options);
	$select_submit =  $opts['select_submit'];
	$spec_id = $opts['spec_id'];
	$spec_option = $opts['spec_option'];
	$disabled = $opts['disabled'] ? "disabled" : '';
	$multi = $opts['multi'];

	if ($selected_id == null)
		$selected_id = get_post($name, $opts['default']);
	
	if(!is_array($selected_id))
		$selected_id = array((string)$selected_id); // code is generalized for multiple selection support

	if (isset($_POST[ '_'.$name.'_update'])) {
		if (!$opts['async'])
			$Ajax->activate('_page_body');
		else
			$Ajax->activate($name);
	}

	// ------ make selector ----------
	$selector = $first_opt = '';
	$first_id = false;
	$found = false;
	foreach($items as $value=>$descr) {
		$sel = '';
		if (in_array((string)$value, $selected_id, true)) {
			$sel = 'selected';
			$found = $value;
		}
		if ($first_id === false) {
			$first_id = $value;
			$first_opt = $descr;
		}
		$selector .= "<option $sel value='$value'>$descr</option>\n";
	}

	if ($first_id!==false)
		$sel = ($found===$first_id) || ($found===false && ($spec_option===false)) ? "selected='selected'" : '';
	
	// Prepend special option.
	if ($spec_option !== false) { // if special option used - add it
		$first_id = $spec_id;
		$first_opt = $spec_option;
		$sel = $found===false ? 'selected' : '';
		$selector = "<option $sel value='$spec_id'>$spec_option</option>\n".$selector;
	}

	if ($found===false)
		$selected_id = array($first_id);
	
	$_POST[$name] = $multi ? $selected_id : $selected_id[0];

	$classes = "class='combo ".implode(' ', $opts['class'])."'";

	$selector = "<select autocomplete='off' ".($multi  ? "multiple" : '')
		. ($opts['height']!==false ? ' size="'.$opts['height'].'"' : '')
		. "$disabled name='$name".($multi ? '[]' : '')."' ".$classes." title='"
		. $opts['sel_hint']."'>".$selector."</select>\n";

	$Ajax->addUpdate($name, "_{$name}_sel", $selector);

	$selector = "<span id='_{$name}_sel'>".$selector."</span>\n";

	if ($select_submit != false) { // if submit on change is used - add select button
		$selector .= sprintf(SELECT_BUTTON, $disabled, user_theme(),
			(fallback_mode() ? '' : 'display:none;'), '_'.$name.'_update')."\n";
	}
	default_focus($name);

	return "<div class='list_container'>".$selector."</div>";
}

//----------------------------------------------------------------------------------------------

function array_selector_row($label, $name, $selected_id, $items, $options=null) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>\n<td>";
	echo array_selector($name, $selected_id, $items, $options);
	echo "</td></tr>\n";
}

//----------------------------------------------------------------------------------------------

function _format_add_curr($row, $pname=false) {
	static $company_currency;

	if ($company_currency == null)
		$company_currency = get_company_currency();
	
	// Detect row format:
	// 5-column rows (id, short_name, full_name, curr_code, inactive) from customer/supplier lists
	// 4-column rows (id, name, curr_code, inactive) from bank_accounts_list etc.
	$has_full_name = isset($row[4]);

	if (!$pname || !$has_full_name) {
		// Show short_name (or account name) + optional currency suffix
		$curr_idx = $has_full_name ? 3 : 2;
		return $row[1] . ($row[$curr_idx] == $company_currency ? '' : (' - ' . $row[$curr_idx]));
	}
	// shortname_name_in_list mode: short_name - full_name + optional currency
	return $row[1] . ' - ' . $row[2] . ($row[3] == $company_currency ? '' : (' - ' . $row[3]));
}

/**
 * Format for datalist entries - always includes both short name and full name
 * so the search box can match on either one, regardless of shortname_name_in_list.
 * Row structure: 0=id, 1=short_name, 2=full_name, 3=curr_code, ...
 */
function _format_for_datalist($row, $dummy=null) {
	static $company_currency;

	if ($company_currency == null)
		$company_currency = get_company_currency();

	$text = $row[1] . ' - ' . $row[2];
	if (isset($row[3]) && $row[3] != $company_currency)
		$text .= ' (' . $row[3] . ')';
	return $text;
}

function add_edit_combo($type, $name=false) {
	global $path_to_root, $popup_editors, $SysPrefs;

	// Derive theme path
	$theme_path = $path_to_root.'/themes/'.user_theme();
	$key = $popup_editors[$type][1];
	$onclick = "onclick=\"javascript:callEditor($key); return false;\"";
	$img = default_theme_icon('edit');

	if (!isset($SysPrefs->use_icon_for_editkey) || $SysPrefs->use_icon_for_editkey == 0)
		return '<div hidden title="'._('Add/Edit').'" class="search_btn_container" id="_'.$name.'_add" '.$onclick.'><span class="search_btn_txt">'._('Add or edit').'</span>'.$img.'</div>';

	return "<a target = '_blank' href='#' ".$onclick." tabindex='-1'>".$img."</a>";
}

function supplier_list($name, $selected_id=null, $spec_option=false, $submit_on_change=false, $all=false, $editkey=false, $opts=array()) {
	global $SysPrefs;

	// Always include supp_name so the search datalist can match on it
	$sql = "SELECT supplier_id, supp_ref, supp_name, curr_code, inactive FROM ".TB_PREF."suppliers ";

	if ($editkey)
		set_editor('supplier', $name, $editkey);

	$ret = combo_input($name, $selected_id, $sql, 'supplier_id', 'supp_name',
	array_merge(array(
		'format' => '_format_add_curr',
		'data_format' => '_format_for_datalist',
		'order' => array('supp_ref'),
		'search_box' => true,
		'type' => 0,
		'search' => array('supp_ref', 'supp_name', 'gst_no'),
		'search_submit' => true,
		'spec_option' => $spec_option === true ? _('All Suppliers') : $spec_option,
		'spec_id' => ALL_TEXT,
		'select_submit'=> $submit_on_change,
		'async' => false,
		'sel_hint' => _('Select supplier'),
		'show_inactive'=>$all,
		'layout_class' => empty($opts['layout_class']) ? 'combo-layout-equal' : $opts['layout_class'],
		'editlink' => $editkey ? add_edit_combo('supplier', $name) : false
		), $opts), 'supplier');

	return $ret;
}

function supplier_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $all=false, $editkey=false) {
	filter_cell_open($label, '', $name);
	echo supplier_list($name, $selected_id, $all_option, $submit_on_change, $all, $editkey, array('cells'=>true));
	filter_cell_close();
}

function supplier_list_row($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $all=false, $editkey=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo supplier_list($name, $selected_id, $all_option, $submit_on_change, $all, $editkey, array('cells'=>true));
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td>";
	echo supplier_list($name, $selected_id, $all_option, $submit_on_change, $all, $editkey);
	echo "</td></tr>\n";
}

//----------------------------------------------------------------------------------------------

function customer_list($name, $selected_id=null, $spec_option=false, $submit_on_change=false, $show_inactive=false, $editkey=false, $opts=array()) {
	global $SysPrefs;

	// Always include name so the search datalist can match on it
	$sql = "SELECT debtor_no, debtor_ref, name, curr_code, inactive FROM ".TB_PREF."debtors_master ";

	if ($editkey)
		set_editor('customer', $name, $editkey);

	$ret = combo_input($name, $selected_id, $sql, 'debtor_no', 'debtor_ref',
	array_merge(array(
		'format' => '_format_add_curr',
		'data_format' => '_format_for_datalist',
		'order' => array('debtor_ref'),
		'search_box' => true,
		'type' => 0,
		'size' => 20,
		'search' => array('debtor_ref','name','tax_id'),
		'search_submit' => true,
		'spec_option' => $spec_option === true ? _('All Customers') : $spec_option,
		'spec_id' => ALL_TEXT,
		'select_submit'=> $submit_on_change,
		'async' => false,
		'sel_hint' => _('Select customer'),
		'show_inactive' => $show_inactive,
		'layout_class' => empty($opts['layout_class']) ? 'combo-layout-equal' : $opts['layout_class'],
		'editlink' => $editkey ? add_edit_combo('customer', $name) : false
	), $opts), 'customer' );

	return $ret;
}

function customer_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $show_inactive=false, $editkey=false) {
	filter_cell_open($label, '', $name);
	echo customer_list($name, $selected_id, $all_option, $submit_on_change, $show_inactive, $editkey, array('cells'=>true));
	filter_cell_close();
}

function customer_list_row($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $show_inactive=false, $editkey=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo customer_list($name, $selected_id, $all_option, $submit_on_change, $show_inactive, $editkey, array('cells'=>true));
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td nowrap>";
	echo customer_list($name, $selected_id, $all_option, $submit_on_change, $show_inactive, $editkey);
	echo "</td>\n</tr>\n";
}

//------------------------------------------------------------------------------------------------

/**
 * The branch a new document of a customer starts with: the one the customer was created with, or the oldest active one.
 *
 * @param int   $customer_id Customer id
 * @param mixed $current     Branch already chosen, kept while it belongs to the customer
 * @param bool  $enabled     Leave out inactive branches
 * @return string Branch id, or '' when the customer has none
 */
function customer_document_branch($customer_id, $current, $enabled=true) {
	$result = db_query("SELECT branch_code FROM ".TB_PREF."cust_branch WHERE debtor_no=".db_escape($customer_id)
		.($enabled ? " AND inactive=0" : '')." ORDER BY branch_code", 'cannot retrieve customer branches');
	$first = '';
	while ($row = db_fetch($result)) {
		if ((string)$row['branch_code'] === (string)$current)
			return (string)$current;
		if ($first === '')
			$first = (string)$row['branch_code'];
	}
	return $first;
}

function customer_branches_list($customer_id, $name, $selected_id=null, $spec_option=true, $enabled=true, $submit_on_change=false, $editkey=false) {

	$sql = "SELECT branch_code, branch_ref FROM ".TB_PREF."cust_branch WHERE debtor_no=".db_escape($customer_id)." ";

	// The list is sorted by short name. Its first entry is not the customer's main branch.
	if ($spec_option === false)
		$selected_id = customer_document_branch($customer_id, $selected_id == null ? get_post($name) : $selected_id, $enabled);

	if ($editkey)
		set_editor('branch', $name, $editkey);

	$where = $enabled ? array("inactive = 0") : array();
	$ret = combo_input($name, $selected_id, $sql, 'branch_code', 'branch_ref',
	array(
		'where' => $where,
		'order' => array('branch_ref'),
		'spec_option' => $spec_option === true ? _('All branches') : $spec_option,
		'spec_id' => ALL_TEXT,
		'select_submit'=> $submit_on_change,
		'sel_hint' => _('Select customer branch'),
		'editlink' => $editkey ? add_edit_combo('branch', $name) : false
	), 'branch');

	return $ret;
}

//------------------------------------------------------------------------------------------------

function customer_branches_list_cells($label, $customer_id, $name, $selected_id=null, $all_option=true, $enabled=true, $submit_on_change=false, $editkey=false) {
	filter_cell_open($label, '', $name);
	echo customer_branches_list($customer_id, $name, $selected_id, $all_option, $enabled, $submit_on_change, $editkey);
	filter_cell_close();
}

function customer_branches_list_row($label, $customer_id, $name, $selected_id=null, $all_option=true, $enabled=true, $submit_on_change=false, $editkey=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo customer_branches_list($customer_id, $name, $selected_id, $all_option, $enabled, $submit_on_change, $editkey);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	customer_branches_list_cells(null, $customer_id, $name, $selected_id, $all_option, $enabled, $submit_on_change, $editkey);
	echo "</tr>";
}

//------------------------------------------------------------------------------------------------

function locations_list($name, $selected_id=null, $all_option=false, $submit_on_change=false, $fixed_asset=false) {

	$sql = "SELECT loc_code, location_name, inactive FROM ".TB_PREF."locations WHERE fixed_asset = ".(int)$fixed_asset;

	return combo_input($name, $selected_id, $sql, 'loc_code', 'location_name',
		array(
			'spec_option' => $all_option === true ? _('All Locations') : $all_option,
			'spec_id' => ALL_TEXT,
			'select_submit'=> $submit_on_change
		) );
}

function locations_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $fixed_asset=false) {
	filter_cell_open($label, '', $name);
	echo locations_list($name, $selected_id, $all_option, $submit_on_change, $fixed_asset);
	filter_cell_close();
}

function locations_list_row($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $fixed_asset=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo locations_list($name, $selected_id, $all_option, $submit_on_change, $fixed_asset);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	locations_list_cells(null, $name, $selected_id, $all_option, $submit_on_change, $fixed_asset);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------------------

function currencies_list($name, $selected_id=null, $submit_on_change=false, $exclude_home_curr=false, $all_option=false) {
	$sql = "SELECT curr_abrev, currency, inactive FROM ".TB_PREF."currencies";
	if ($exclude_home_curr)
		$sql .= " WHERE curr_abrev!='".get_company_currency()."'";

	// default to the company currency
	return combo_input($name, $selected_id, $sql, 'curr_abrev', 'currency',
		array(
			'select_submit'=> $submit_on_change,
			'default' => get_company_currency(),
			'spec_option' => $all_option,
			'spec_id' => '',
			'async' => false
		) );
}

function currencies_list_cells($label, $name, $selected_id=null, $submit_on_change=false, $all_option=false) {
	filter_cell_open($label, '', $name);
	echo currencies_list($name, $selected_id, $submit_on_change, false, $all_option);
	filter_cell_close();
}

function currencies_list_row($label, $name, $selected_id=null, $submit_on_change=false, $all_option=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo currencies_list($name, $selected_id, $submit_on_change, false, $all_option);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	currencies_list_cells(null, $name, $selected_id, $submit_on_change, $all_option);
	echo "</tr>\n";
}

//---------------------------------------------------------------------------------------------------

function fiscalyears_list($name, $selected_id=null, $submit_on_change=false) {

	$sql = "SELECT * FROM ".TB_PREF."fiscal_year";

	// default to the company current fiscal year

	return combo_input($name, $selected_id, $sql, 'id', '',
		array(
			'order' => 'begin',
			'default' => get_company_pref('f_year'),
			'format' => '_format_fiscalyears',
			'select_submit'=> $submit_on_change,
			'async' => false
		) );
}

function _format_fiscalyears($row) {
	return sql2date($row[1]) . ' - ' . sql2date($row[2]).'  '.($row[3] ? _('Closed') : _('Active'));
}

function fiscalyears_list_cells($label, $name, $selected_id=null) {
	filter_cell_open($label, '', $name);
	echo fiscalyears_list($name, $selected_id);
	filter_cell_close();
}

function fiscalyears_list_row($label, $name, $selected_id=null) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	fiscalyears_list_cells(null, $name, $selected_id);
	echo "</tr>\n";
}

/**
 * Build calendar year labels spanning configured fiscal dates and the current year.
 *
 * @param string $name
 * @param mixed $selected_id
 * @param bool $submit_on_change
 * @return string
 */
function years_list($name, $selected_id=null, $submit_on_change=false) {
	$sql = "SELECT MIN(begin), MAX(end) FROM ".TB_PREF."fiscal_year";
	$result = db_query($sql, 'could not get first fiscal year');
	$row = db_fetch_row($result);
	db_free_result($result);

	$current_year = (int)date('Y');
	$first_year = $current_year;
	if ($row != false && !empty($row[0]))
		$first_year = (int)substr($row[0], 0, 4);
	$last_year = $current_year;
	if ($row != false && !empty($row[1]))
		$last_year = max($last_year, (int)substr($row[1], 0, 4));

	if ($first_year > $current_year)
		$first_year = $current_year;

	$years = array();
	for ($year = $first_year; $year <= $last_year; $year++)
		$years[$year] = $year;

	return array_selector($name, $selected_id, $years, array(
		'default' => $current_year,
		'select_submit' => $submit_on_change,
	));
}

/**
 * Render the year selector inside a filter cell.
 *
 * @param string $label
 * @param string $name
 * @param mixed $selected_id
 * @return void
 */
function years_list_cells($label, $name, $selected_id=null) {
	filter_cell_open($label, '', $name);
	echo years_list($name, $selected_id);
	filter_cell_close();
}

/**
 * Build a dropdown of calendar months.
 *
 * @param string $name
 * @param mixed $selected_id
 * @param bool $submit_on_change
 * @return string
 */
function months_list($name, $selected_id=null, $submit_on_change=false) {
	$months = array(
		1 => _('January'), 2 => _('February'), 3 => _('March'),
		4 => _('April'), 5 => _('May'), 6 => _('June'),
		7 => _('July'), 8 => _('August'), 9 => _('September'),
		10 => _('October'), 11 => _('November'), 12 => _('December')
	);

	return array_selector($name, $selected_id, $months, array(
		'default' => (int)date('n'),
		'select_submit' => $submit_on_change,
		'async' => false,
	));
}

/**
 * Render the month selector inside a filter cell.
 *
 * @param string $label
 * @param string $name
 * @param mixed $selected_id
 * @param bool $submit_on_change
 * @return void
 */
function months_list_cells($label, $name, $selected_id=null, $submit_on_change=false) {
	filter_cell_open($label, '', $name);
	echo months_list($name, $selected_id, $submit_on_change);
	filter_cell_close();
}

//------------------------------------------------------------------------------------

function dimensions_list($name, $selected_id=null, $no_option=false, $showname=' ', $submit_on_change=false, $showclosed=false, $showtype=1, $retained_id=0) {
	$sql = "SELECT id, CONCAT(reference,'  ',name) as ref FROM ".TB_PREF."dimensions";
	// A source owner may expose its persisted coordinate without replacing a
	// closed/orphan value with the blank option. This grants no write authority.
	$retained_id = is_numeric($retained_id) && (int)$retained_id > 0 ? (int)$retained_id : 0;
	if ($retained_id) {
		$sql = "SELECT id, CONCAT(reference,'  ',name) as ref FROM (SELECT id,reference,name,type_,closed FROM ".TB_PREF."dimensions"
			." UNION ALL SELECT ".$retained_id.",'',".db_escape(_('Retained tracking value').' #'.$retained_id).",0,1 WHERE NOT EXISTS (SELECT 1 FROM ".TB_PREF."dimensions WHERE id=".$retained_id.")) retained_dimensions WHERE 1=1";
	}

	$options = array(
		'order' => 'reference',
		'spec_option'=>$no_option ? $showname : false,
		'spec_id' => 0,
		'select_submit'=> $submit_on_change,
		'async' => false,
	);

	if (!$showclosed)
		$options['where'][] = "(closed=0".($retained_id ? ' OR id='.$retained_id : '').")";
	if($showtype)
		$options['where'][] = "(type_=".db_escape($showtype).($retained_id ? ' OR id='.$retained_id : '').")";

	return combo_input($name, $selected_id, $sql, 'id', 'ref', $options);
}

/**
 * Historical Dimension selector for filters, searches and drilldowns (DIM-LFC-002).
 *
 * Unlike the new-entry selectors above, this projection includes closed masters and both axes, and
 * keeps an exact stored identity whose master was legitimately deleted visible as an explicit
 * "Unknown Dimension" option. It is therefore safe for inquiries and reports but must never be used
 * to collect a value for a new posting.
 *
 * @param string $name Form field name
 * @param mixed $selected_id Stored/selected identity (closed or deleted identities included)
 * @param bool $no_option Whether to prepend the supplied "all" option
 * @param string $showname Text of the "all" option
 * @param bool $submit_on_change Submit the form when the selection changes
 * @param int $axis Category the list filters by, 1 or 2; values of the other category are marked. 0 marks nothing
 * @return string Rendered selector HTML
 */
function dimensions_history_list($name, $selected_id=null, $no_option=false, $showname=' ', $submit_on_change=false, $axis=0) {
	if ($selected_id === null)
		$selected_id = get_post($name, 0);
	$options = array(
		'spec_option'=>$no_option ? $showname : false,
		'spec_id' => 0,
		'select_submit'=> $submit_on_change,
		'async' => false,
	);
	return array_selector($name, $selected_id, dimension_history_options($selected_id, true, $axis), $options);
}

function dimensions_history_list_cells($label, $name, $selected_id=null, $no_option=false, $showname=null, $submit_on_change=false, $axis=0) {
	filter_cell_open($label, '', $name);
	echo dimensions_history_list($name, $selected_id, $no_option, $showname, $submit_on_change, $axis);
	filter_cell_close();
}

function dimensions_history_list_row($label, $name, $selected_id=null, $no_option=false, $showname=null, $submit_on_change=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo dimensions_history_list($name, $selected_id, $no_option, $showname, $submit_on_change);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	echo "<td>";
	echo dimensions_history_list($name, $selected_id, $no_option, $showname, $submit_on_change);
	echo "</td></tr>\n";
}

function dimensions_list_cells($label, $name, $selected_id=null, $no_option=false, $showname=null, $showclosed=false, $showtype=0, $submit_on_change=false, $retained_id=0) {
	filter_cell_open($label, '', $name);
	echo dimensions_list($name, $selected_id, $no_option, $showname, $submit_on_change, $showclosed, $showtype, $retained_id);
	filter_cell_close();
}

function dimensions_list_row($label, $name, $selected_id=null, $no_option=false, $showname=null, $showclosed=false, $showtype=0, $submit_on_change=false, $retained_id=0) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo dimensions_list($name, $selected_id, $no_option, $showname, $submit_on_change, $showclosed, $showtype, $retained_id);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	dimensions_list_cells(null, $name, $selected_id, $no_option, $showname, $showclosed, $showtype, $submit_on_change, $retained_id);
	echo "</tr>\n";
}

//---------------------------------------------------------------------------------------------------

function stock_items_list($name, $selected_id=null, $all_option=false, $submit_on_change=false, $opts=array(), $editkey=false, $type='stock') {
	$sql = "SELECT stock_id, s.description, c.description, s.inactive, s.editable
			FROM ".TB_PREF."stock_master s,".TB_PREF."stock_category c WHERE s.category_id=c.category_id";

	if (isset($opts['fixed_asset']) && $opts['fixed_asset'])
		$sql .= " AND mb_flag='F'";
	elseif (empty($opts['include_fixed_assets']))
		$sql .= " AND mb_flag!='F'";

	if ($editkey)
		set_editor('item', $name, $editkey);

	$ret = combo_input($name, $selected_id, $sql, 'stock_id', 's.description',
		array_merge(
		  array(
			'format' => '_format_stock_items',
			'spec_option' => $all_option === true ?  _('All Items') : $all_option,
			'spec_id' => ALL_TEXT,
			'search_box' => true,
			'search' => array("stock_id", "c.description","s.description"),
			'search_submit' => !isset($opts['fixed_asset']) || !$opts['fixed_asset'],
			'size'=>10,
			'select_submit'=> $submit_on_change,
			'category' => 2,
			'order' => array('c.description','stock_id'),
			'editlink' => $editkey ? add_edit_combo('item', $name) : false,
			'editable' => false,
			'layout_class' => empty($opts['layout_class']) ? 'combo-layout-equal' : $opts['layout_class'],
			'max' => 255
		  ), $opts), $type );


	return $ret;
}

function _format_stock_items($row) {
	return (user_show_codes() ? ($row[0] . ' - ') : '') . $row[1];
}

function stock_items_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $all=false, $editkey=false, $opts=array()) {
	if (isset($opts['fixed_asset']) && $opts['fixed_asset'])
		$editor_item = 'fa_item';
	else
		$editor_item = 'item';

	if (ui_current_table_mode() == 'table') {
		if ($label != null)
			echo "<td>".form_field_label($label, $name)."</td>\n";
		echo stock_items_list($name, $selected_id, $all_option, $submit_on_change,
			array_merge(array('cells'=>true, 'show_inactive'=>$all), $opts), $editkey);
		return;
	}

	filter_cell_open($label, '', $name);
	echo stock_items_list($name, $selected_id, $all_option, $submit_on_change,
		array_merge(array('cells'=>true, 'show_inactive'=>$all), $opts), $editkey);
	filter_cell_close();
}

//---------------------------------------------------------------------------------------------------
//
// Select item via foreign code.
//
function sales_items_list($name, $selected_id=null, $all_option=false, $submit_on_change=false, $type='', $opts=array(), $editkey=false) {
	if ($editkey)
		set_editor('item', $name, $editkey);

	// all sales codes
	$sql = "SELECT i.item_code, i.description, c.description, count(*)>1 as kit,
			 i.inactive, if(count(*)>1, '0', s.editable) as editable
			FROM
			".TB_PREF."stock_master s,
			".TB_PREF."item_codes i
			LEFT JOIN
			".TB_PREF."stock_category c
			ON i.category_id=c.category_id
			WHERE i.stock_id=s.stock_id
	  AND mb_flag != 'F'";

	
	if ($type == 'local') // exclude foreign codes
		$sql .=	" AND !i.is_foreign"; 
	elseif ($type == 'kits') // sales kits
		$sql .=	" AND !i.is_foreign AND i.item_code!=i.stock_id";
	
	$sql .= " AND !i.inactive AND !s.inactive AND !s.no_sale";
	$sql .= " GROUP BY i.item_code";

	return combo_input($name, $selected_id, $sql, 'i.item_code', 'c.description',
		array_merge(
		  array(
			'format' => '_format_stock_items',
			'spec_option' => $all_option===true ?  _('All Items') : $all_option,
			'spec_id' => ALL_TEXT,
			'search_box' => true,
			'search' => array("i.item_code", "c.description", "i.description"),
			'search_submit' => true,
			'size'=>15,
			'select_submit'=> $submit_on_change,
			'category' => 2,
			'order' => array('c.description','i.item_code'),
			'editlink' => $editkey ? add_edit_combo('item', $name) : false,
			'editable' => 30,
			'max' => 255
		  ), $opts), $type == 'kits' ? $type : "stock_sales" );
}

function sales_items_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $editkey=false) {
	filter_cell_open($label, '', $name);
	echo sales_items_list($name, $selected_id, $all_option, $submit_on_change,
		'', array('cells'=>true, 'max'=>50), $editkey); // maximum is set to 50 and not default 255.
	filter_cell_close();
}

function sales_kits_list($name, $selected_id=null, $all_option=false, $submit_on_change=false) {
	return sales_items_list($name, $selected_id, $all_option, $submit_on_change,
		'kits', array('cells'=>false, 'editable' => false));
}

function sales_local_items_list_row($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false) {
	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";
	echo sales_items_list($name, $selected_id, $all_option, $submit_on_change,
		'local', array('cells'=>false, 'editable' => false));
	echo "</td></tr>";
}

//------------------------------------------------------------------------------------

function stock_manufactured_items_list($name, $selected_id=null, $all_option=false, $submit_on_change=false) {
	return stock_items_list($name, $selected_id, $all_option, $submit_on_change,
		array('where'=>array("mb_flag= 'M'")), false, 'stock_manufactured');
}

function stock_manufactured_items_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false) {
	echo stock_items_list_cells($label, $name, $selected_id, $all_option, $submit_on_change, false, false,
		array('where'=>array("mb_flag= 'M'")));
}

function stock_manufactured_items_list_row($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	stock_manufactured_items_list_cells(null, $name, $selected_id, $all_option, $submit_on_change);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function stock_component_items_list($name, $parent_stock_id, $selected_id=null, $all_option=false, $submit_on_change=false, $editkey=false) {
	$parent = db_escape($parent_stock_id);
	return stock_items_list($name, $selected_id, $all_option, $submit_on_change,
		array('where'=>array("stock_id != $parent"), 'parent'=> $parent_stock_id), $editkey, 'component');
}


function stock_component_items_list_cells($label, $name, $parent_stock_id, $selected_id=null, $all_option=false, $submit_on_change=false, $editkey=false) {
	$parent = db_escape($parent_stock_id);
	echo stock_items_list_cells($label, $name, $selected_id, $all_option, $submit_on_change, false, $editkey,
		array('where'=>array("stock_id != '$parent_stock_id'"), 'parent'=> $parent_stock_id));
}

//------------------------------------------------------------------------------------

function stock_costable_items_list($name, $selected_id=null, $all_option=false, $submit_on_change=false) {
	return stock_items_list($name, $selected_id, $all_option, $submit_on_change, array('where'=>array("mb_flag!='D'"), 'search_submit'=>true), false, 'stock_costable');
}

function stock_costable_items_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $opts=array()) {
	echo stock_items_list_cells($label, $name, $selected_id, $all_option, $submit_on_change, false, false,
		array_merge(array('where'=>array("mb_flag!='D'"), 'search_submit'=>true), $opts));
}

//------------------------------------------------------------------------------------
function stock_purchasable_items_list($name, $selected_id=null,	$all_option=false, $submit_on_change=false, $all=false, $editkey=false) {
	return stock_items_list($name, $selected_id, $all_option, $submit_on_change,
		array('where'=>array("NOT no_purchase"), 
			'show_inactive'=>$all), $editkey, 'stock_purchased');
}
//
//	This helper is used in PO/GRN/PI entry and supports editable descriptions.
//
function stock_purchasable_items_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $editkey=false) {
	echo stock_items_list_cells($label, $name, $selected_id, $all_option, $submit_on_change, false, $editkey,
		array('where'=>array("NOT no_purchase"), 'editable' => 30));
}

//------------------------------------------------------------------------------------

function stock_item_types_list_row($label, $name, $selected_id=null, $enabled=true) {
	global $stock_types;

	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";

	echo array_selector($name, $selected_id, $stock_types, 
		array( 
			'select_submit'=> true, 
			'disabled' => !$enabled) );
	echo "</td></tr>\n";
}

function stock_units_list_row($label, $name, $value=null, $enabled=true) {
	$units = array();
	foreach (item_units_entity::all('!inactive', 'name') as $unit) {
		$units[\Notrinos\Inventory\UnitCode::html($unit['abbr'])] = $unit['name'];
	}
	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";

	$value = \Notrinos\Inventory\UnitCode::html($value ?? get_post($name));
	echo array_selector($name, $value, $units, array( 'disabled' => !$enabled) );

	echo "</td></tr>\n";
}

//------------------------------------------------------------------------------------

function stock_purchasable_fa_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $all=false, $editkey=false, $exclude_items=array()) {
	// Check if a fixed asset has been bought.
	$where_opts[] = "stock_id NOT IN
		( SELECT stock_id FROM ".TB_PREF."stock_moves WHERE type=".ST_SUPPRECEIVE." AND qty!=0 )";

	// exclude items currently on the order.
	foreach($exclude_items as $item) {
		$where_opts[] = "stock_id != ".db_escape($item->stock_id);
	}
	$where_opts[] = "mb_flag='F'";

	echo stock_items_list_cells($label, $name, $selected_id, $all_option, $submit_on_change, $all, $editkey, 
		array('fixed_asset' => true, 'where' => $where_opts));
}

function stock_disposable_fa_list($name, $selected_id=null, $all_option=false, $submit_on_change=false) {
	// Check if a fixed asset has been bought....
	$where_opts[] = "stock_id IN
		( SELECT stock_id FROM ".TB_PREF."stock_moves WHERE type=".ST_SUPPRECEIVE." AND qty!=0 )";
	// ...but has not been disposed or sold already.
	$where_opts[] = "stock_id NOT IN
		( SELECT stock_id FROM ".TB_PREF."stock_moves WHERE (type=".ST_CUSTDELIVERY." OR type=".ST_INVADJUST.") AND qty!=0 )";

	$where_opts[] = "mb_flag='F'";

	echo stock_items_list($name, $selected_id, $all_option, $submit_on_change,
		array('fixed_asset' => true, 'where' => $where_opts));
}

function stock_disposable_fa_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $exclude_items=array()) {
	// Check if a fixed asset has been bought....
	$where_opts[] = "stock_id IN
		( SELECT stock_id FROM ".TB_PREF."stock_moves WHERE type=".ST_SUPPRECEIVE." AND qty!=0 )";
	// ...but has not been disposed or sold already.
	$where_opts[] = "stock_id NOT IN
		( SELECT stock_id FROM ".TB_PREF."stock_moves WHERE (type=".ST_CUSTDELIVERY." OR type=".ST_INVADJUST.") AND qty!=0 )";

	$where_opts[] = "mb_flag='F'";

	foreach($exclude_items as $item) {
		$where_opts[] = "stock_id != ".db_escape($item->stock_id);
	}

	echo stock_items_list_cells($label, $name, $selected_id, $all_option, $submit_on_change, false, false,
		array('fixed_asset' => true, 'where' => $where_opts));
}

function stock_depreciable_fa_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false) {

	// Check if a fixed asset has been bought....
	$where_opts[] = "stock_id IN
		( SELECT stock_id FROM ".TB_PREF."stock_moves WHERE type=".ST_SUPPRECEIVE." AND qty!=0 )";
	// ...but has not been disposed or sold already.
	$where_opts[] = "stock_id NOT IN
		( SELECT stock_id FROM ".TB_PREF."stock_moves WHERE (type=".ST_CUSTDELIVERY." OR type=".ST_INVADJUST.") AND qty!=0 )";

	$year = get_current_fiscalyear();
	$begin = date2sql(add_months(sql2date($year['begin']), -1));
	$end = date2sql(add_months(sql2date($year['end']), -1));

	// check if current fiscal year
	$where_opts[] = "depreciation_date <= '".$end."'";
	$where_opts[] = "depreciation_date >= '".$begin."'";

	$where_opts[] = "material_cost > 0";
	$where_opts[] = "mb_flag='F'";

	echo stock_items_list_cells($label, $name, $selected_id, $all_option, $submit_on_change, false, false,
		array('fixed_asset' => true, 'where' => $where_opts));
}

//------------------------------------------------------------------------------------

function tax_types_list($name, $selected_id=null, $none_option=false, $submit_on_change=false) {
	$sql = "SELECT id, CONCAT(name, ' (',rate,'%)') as name FROM ".TB_PREF."tax_types";

	return combo_input($name, $selected_id, $sql, 'id', 'name',
		array(
			'spec_option' => $none_option,
			'spec_id' => ALL_NUMERIC,
			'select_submit'=> $submit_on_change,
			'async' => false,
		) );
}

function tax_types_list_cells($label, $name, $selected_id=null, $none_option=false, $submit_on_change=false) {
	filter_cell_open($label, '', $name);
	echo tax_types_list($name, $selected_id, $none_option, $submit_on_change);
	filter_cell_close();
}

function tax_types_list_row($label, $name, $selected_id=null, $none_option=false, $submit_on_change=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	tax_types_list_cells(null, $name, $selected_id, $none_option, $submit_on_change);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function tax_groups_list($name, $selected_id=null, $none_option=false, $submit_on_change=false) {
	$sql = "SELECT id, name, inactive FROM ".TB_PREF."tax_groups";

	return combo_input($name, $selected_id, $sql, 'id', 'name',
		array(
			'order' => 'id',
			'spec_option' => $none_option,
			'spec_id' => ALL_NUMERIC,
			'select_submit'=> $submit_on_change,
			'async' => false,
		) );
}

function tax_groups_list_cells($label, $name, $selected_id=null, $none_option=false, $submit_on_change=false) {
	filter_cell_open($label, '', $name);
	echo tax_groups_list($name, $selected_id, $none_option, $submit_on_change);
	filter_cell_close();
}

function tax_groups_list_row($label, $name, $selected_id=null, $none_option=false, $submit_on_change=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	tax_groups_list_cells(null, $name, $selected_id, $none_option, $submit_on_change);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function item_tax_types_list($name, $selected_id=null, $show_inactive=false) {
	$sql ="SELECT id, name FROM ".TB_PREF."item_tax_types";
	if (!$show_inactive)
		$sql .= " WHERE !inactive";

	return combo_input($name, $selected_id, $sql, 'id', 'name', array('order' => 'id') );
}

function item_tax_types_list_cells($label, $name, $selected_id=null, $show_inactive=false) {
	filter_cell_open($label, '', $name);
	echo item_tax_types_list($name, $selected_id, $show_inactive);
	filter_cell_close();
}

function item_tax_types_list_row($label, $name, $selected_id=null, $show_inactive=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	item_tax_types_list_cells(null, $name, $selected_id, $show_inactive);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function shippers_list($name, $selected_id=null) {
	$sql = "SELECT shipper_id, shipper_name, inactive FROM ".TB_PREF."shippers";
	return combo_input($name, $selected_id, $sql, 'shipper_id', 'shipper_name', 
		array('order'=>array('shipper_name')));
}

function shippers_list_cells($label, $name, $selected_id=null) {
	filter_cell_open($label, '', $name);
	echo shippers_list($name, $selected_id);
	filter_cell_close();
}

function shippers_list_row($label, $name, $selected_id=null) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo shippers_list($name, $selected_id);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	shippers_list_cells(null, $name, $selected_id);
	echo "</tr>\n";
}

//-------------------------------------------------------------------------------------

function sales_persons_list($name, $selected_id=null, $spec_opt=false) {
	$sql = "SELECT salesman_code, salesman_name, inactive FROM ".TB_PREF."salesman";
	return combo_input($name, $selected_id, $sql, 'salesman_code', 'salesman_name', 
		array('order'=>array('salesman_name'),
			'spec_option' => $spec_opt,
			'spec_id' => ALL_NUMERIC));
}

function sales_persons_list_cells($label, $name, $selected_id=null, $spec_opt=false) {
	filter_cell_open($label, '', $name);
	echo sales_persons_list($name, $selected_id, $spec_opt);
	filter_cell_close();
}

function sales_persons_list_row($label, $name, $selected_id=null, $spec_opt=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo sales_persons_list($name, $selected_id, $spec_opt);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	sales_persons_list_cells(null, $name, $selected_id, $spec_opt);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function sales_areas_list($name, $selected_id=null, $special_option=false) {
	$sql = "SELECT area_code, description, inactive FROM ".TB_PREF."areas";
	return combo_input($name, $selected_id, $sql, 'area_code', 'description', 
		array('spec_option' => $special_option===true ? ' ' : $special_option,
		'order' => 'description', 'spec_id' => 0));
}

function sales_areas_list_cells($label, $name, $selected_id=null, $special_option=false) {
	filter_cell_open($label, '', $name);
	echo sales_areas_list($name, $selected_id, $special_option);
	filter_cell_close();
}

function sales_areas_list_row($label, $name, $selected_id=null, $special_option=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	sales_areas_list_cells(null, $name, $selected_id, $special_option);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function sales_groups_list($name, $selected_id=null, $special_option=false) {
	$sql = "SELECT id, description, inactive FROM `".TB_PREF."groups`";
	return combo_input($name, $selected_id, $sql, 'id', 'description', array(
		'spec_option' => $special_option===true ? ' ' : $special_option,
		'order' => 'description', 'spec_id' => 0,
	));
}

function sales_groups_list_cells($label, $name, $selected_id=null, $special_option=false) {
	filter_cell_open($label, '', $name);
	echo sales_groups_list($name, $selected_id, $special_option);
	filter_cell_close();
}

function sales_groups_list_row($label, $name, $selected_id=null, $special_option=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	sales_groups_list_cells(null, $name, $selected_id, $special_option);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function _format_template_items($row) {
	return $row[0].' - '._('Amount').' '.$row[1];
}

function templates_list($name, $selected_id=null, $special_option=false) {
	$sql = "SELECT sorder.order_no,	Sum(line.unit_price*line.quantity*(1-line.discount_percent)) AS OrderValue
		FROM ".TB_PREF."sales_orders as sorder, ".TB_PREF."sales_order_details as line
		WHERE sorder.order_no = line.order_no AND sorder.type = 1 GROUP BY line.order_no";
	return combo_input($name, $selected_id, $sql, 'order_no', 'OrderValue', array(
		'format' => '_format_template_items',
		'spec_option' => $special_option===true ? ' ' : $special_option,
		'order' => 'order_no', 'spec_id' => 0,
	));
}

function templates_list_cells($label, $name, $selected_id=null, $special_option=false) {
	filter_cell_open($label, '', $name);
	echo templates_list($name, $selected_id, $special_option);
	filter_cell_close();
}

function templates_list_row($label, $name, $selected_id=null, $special_option=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	templates_list_cells(null, $name, $selected_id, $special_option);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function workorders_list($name, $selected_id=null) {
	$sql = "SELECT id, wo_ref FROM ".TB_PREF."workorders WHERE closed=0";
	return combo_input($name, $selected_id, $sql, 'id', 'wo_ref', array());
}

function workorders_list_cells($label, $name, $selected_id=null) {
	filter_cell_open($label, '', $name);
	echo workorders_list($name, $selected_id);
	filter_cell_close();
}

function workorders_list_row($label, $name, $selected_id=null) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	workorders_list_cells(null, $name, $selected_id);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function payment_terms_list($name, $selected_id=null) {
	$sql = "SELECT terms_indicator, terms, inactive FROM ".TB_PREF."payment_terms";
	return combo_input($name, $selected_id, $sql, 'terms_indicator', 'terms', array());
}

function payment_terms_list_cells($label, $name, $selected_id=null) {
	filter_cell_open($label, '', $name);
	echo payment_terms_list($name, $selected_id);
	filter_cell_close();
}

function payment_terms_list_row($label, $name, $selected_id=null) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	payment_terms_list_cells(null, $name, $selected_id);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------

function credit_status_list($name, $selected_id=null) {
	$sql ="SELECT id, reason_description, inactive FROM ".TB_PREF."credit_status";
	return combo_input($name, $selected_id, $sql, 'id', 'reason_description', array());
}

function credit_status_list_cells($label, $name, $selected_id=null) {
	filter_cell_open($label, '', $name);
	echo credit_status_list($name, $selected_id);
	filter_cell_close();
}

function credit_status_list_row($label, $name, $selected_id=null) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	credit_status_list_cells(null, $name, $selected_id);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------------------

function sales_types_list($name, $selected_id=null, $submit_on_change=false, $special_option=false) {
	$sql = "SELECT id, sales_type, inactive FROM ".TB_PREF."sales_types";

	return combo_input($name, $selected_id, $sql, 'id', 'sales_type',
	array(
		'spec_option' => $special_option===true ? _('All Sales Types') : $special_option,
		'spec_id' => 0,
		'select_submit'=> $submit_on_change,
	) );
}

function sales_types_list_cells($label, $name, $selected_id=null, $submit_on_change=false, $special_option=false) {
	filter_cell_open($label, '', $name);
	echo sales_types_list($name, $selected_id, $submit_on_change, $special_option);
	filter_cell_close();
}

function sales_types_list_row($label, $name, $selected_id=null, $submit_on_change=false, $special_option=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo sales_types_list($name, $selected_id, $submit_on_change, $special_option);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	sales_types_list_cells(null, $name, $selected_id, $submit_on_change, $special_option);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------------------

function _format_date($row) {
	return sql2date($row['reconciled']);
}

function bank_reconciliation_list($account, $name, $selected_id=null, $submit_on_change=false, $special_option=false) {
	$sql = "SELECT reconciled, reconciled FROM ".TB_PREF."bank_trans
		WHERE bank_act=".db_escape($account)." AND reconciled IS NOT NULL
		GROUP BY reconciled";
	return combo_input($name, $selected_id, $sql, 'id', 'reconciled',
		array(
			'spec_option' => $special_option,
			'format' => '_format_date',
			'spec_id' => '',
			'select_submit'=> $submit_on_change,
			'order' => 'reconciled DESC'
		) );
}

function bank_reconciliation_list_cells($label, $account, $name, $selected_id=null, $submit_on_change=false, $special_option=false) {
	filter_cell_open($label, '', $name);
	echo bank_reconciliation_list($account, $name, $selected_id, $submit_on_change, $special_option);
	filter_cell_close();
}

//-----------------------------------------------------------------------------------------------

function workcenter_list($name, $selected_id=null, $all_option=false) {

	$sql = "SELECT id, name, inactive FROM ".TB_PREF."workcentres";

	return combo_input($name, $selected_id, $sql, 'id', 'name',
		array(
			'spec_option' =>$all_option===true ? _('All Suppliers') : $all_option,
			'spec_id' => ALL_TEXT,
		) );
}

function workcenter_list_cells($label, $name, $selected_id=null, $all_option=false) {
	default_focus($name);
	filter_cell_open($label, '', $name);
	echo workcenter_list($name, $selected_id, $all_option);
	filter_cell_close();
}

function workcenter_list_row($label, $name, $selected_id=null, $all_option=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo workcenter_list($name, $selected_id, $all_option);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	workcenter_list_cells(null, $name, $selected_id, $all_option);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------------------

function bank_accounts_list($name, $selected_id=null, $submit_on_change=false, $spec_option=false) {
	$sql = "SELECT id, bank_account_name, bank_curr_code, inactive
		FROM ".TB_PREF."bank_accounts";

	return combo_input($name, $selected_id, $sql, 'id', 'bank_account_name',
		array(
			'format' => '_format_add_curr',
			'select_submit'=> $submit_on_change,
			'spec_option' => $spec_option,
			'spec_id' => '',
			'async' => false
		) );
}

function bank_accounts_list_cells($label, $name, $selected_id=null, $submit_on_change=false) {
	filter_cell_open($label, '', $name);
	echo bank_accounts_list($name, $selected_id, $submit_on_change);
	filter_cell_close();
}

function bank_accounts_list_row($label, $name, $selected_id=null, $submit_on_change=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo bank_accounts_list($name, $selected_id, $submit_on_change);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	bank_accounts_list_cells(null, $name, $selected_id, $submit_on_change);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------------------

function cash_accounts_list_row($label, $name, $selected_id=null, $submit_on_change=false, $all_option=false) {

	$sql = "SELECT id, bank_account_name, bank_curr_code, inactive
		FROM ".TB_PREF."bank_accounts
		WHERE account_type=".BT_CASH;

	if ($label != null)
		echo "<tr><td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";
	echo combo_input($name, $selected_id, $sql, 'id', 'bank_account_name',
		array(
			'spec_option' => $all_option,
			'spec_id' => ALL_TEXT,
			'format' => '_format_add_curr',
			'select_submit'=> $submit_on_change,
			'async' => true
		));
	echo "</td></tr>\n";
}

//-----------------------------------------------------------------------------------------------

function pos_list_row($label, $name, $selected_id=null, $spec_option=false, $submit_on_change=false) {
	$sql = "SELECT id, pos_name, inactive FROM ".TB_PREF."sales_pos";

	default_focus($name);
	echo '<tr>';
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";

	echo combo_input($name, $selected_id, $sql, 'id', 'pos_name',
		array(
			'select_submit'=> $submit_on_change,
			'async' => true,
			'spec_option' =>$spec_option,
			'spec_id' => -1,
			'order'=> array('pos_name')
		) );
	echo "</td></tr>\n";

}

//-----------------------------------------------------------------------------------------------
// Payment type selector for current user.
//
function sale_payment_list($name, $category, $selected_id=null, $submit_on_change=true, $prepayments=true) {
	$sql = "SELECT terms_indicator, terms, inactive FROM ".TB_PREF."payment_terms";

	if ($category == PM_CASH) // only cash
		$sql .= " WHERE days_before_due=0 AND day_in_following_month=0";
	elseif ($category == PM_CREDIT) // only delayed payments
		$sql .= " WHERE days_before_due".($prepayments ? '!=': '>')."0 OR day_in_following_month!=0";
	elseif (!$prepayments)
		$sql .= " WHERE days_before_due>=0";

	return combo_input($name, $selected_id, $sql, 'terms_indicator', 'terms',
		array(
			'select_submit'=> $submit_on_change,
			'async' => true
		) );

}

function sale_payment_list_cells($label, $name, $category, $selected_id=null, $submit_on_change=true, $prepayments=true) {
	filter_cell_open($label, '', $name);
	echo sale_payment_list($name, $category, $selected_id, $submit_on_change, $prepayments);
	filter_cell_close();
}

/**
 * Renders a sale payment list as a full row, supporting both table and outer form modes.
 */
function sale_payment_list_row($label, $name, $category, $selected_id=null, $submit_on_change=true, $prepayments=true) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo "<label class='form-label'>$label</label>";
		echo "<div class='form-control-wrap'>";
		echo sale_payment_list($name, $category, $selected_id, $submit_on_change, $prepayments);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>$label</td><td>";
	echo sale_payment_list($name, $category, $selected_id, $submit_on_change, $prepayments);
	echo "</td></tr>\n";
}

//-----------------------------------------------------------------------------------------------

function class_list($name, $selected_id=null, $submit_on_change=false) {
	$sql = "SELECT cid, class_name FROM ".TB_PREF."chart_class";

	return combo_input($name, $selected_id, $sql, 'cid', 'class_name',
		array(
			'select_submit'=> $submit_on_change,
			'async' => false
		) );

}

function class_list_cells($label, $name, $selected_id=null, $submit_on_change=false) {
	filter_cell_open($label, '', $name);
	echo class_list($name, $selected_id, $submit_on_change);
	filter_cell_close();
}

function class_list_row($label, $name, $selected_id=null, $submit_on_change=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	class_list_cells(null, $name, $selected_id, $submit_on_change);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------------------

function stock_categories_list($name, $selected_id=null, $spec_opt=false, $submit_on_change=false, $fixed_asset=false) {

	$where_opts = array();
	$where_opts[0] = $fixed_asset ? "dflt_mb_flag='F'" : "dflt_mb_flag!='F'";

	$sql = "SELECT category_id, description, inactive FROM ".TB_PREF."stock_category";
	return combo_input($name, $selected_id, $sql, 'category_id', 'description',
		array('order'=>'category_id',
			'spec_option' => $spec_opt,
			'spec_id' => -1,
			'select_submit'=> $submit_on_change,
			'async' => true,
			'where' => $where_opts,
		));
}

function stock_categories_list_cells($label, $name, $selected_id=null, $spec_opt=false, $submit_on_change=false, $fixed_asset=false) {
	filter_cell_open($label, '', $name);
	echo stock_categories_list($name, $selected_id, $spec_opt, $submit_on_change, $fixed_asset);
	filter_cell_close();
}

function stock_categories_list_row($label, $name, $selected_id=null, $spec_opt=false, $submit_on_change=false, $fixed_asset=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	stock_categories_list_cells(null, $name, $selected_id, $spec_opt, $submit_on_change, $fixed_asset);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------------------

function fixed_asset_classes_list($name, $selected_id=null, $spec_opt=false, $submit_on_change=false) {
	$sql = "SELECT c.fa_class_id, CONCAT(c.fa_class_id,' - ',c.description) `desc`, CONCAT(p.fa_class_id,' - ',p.description) `class`, c.inactive FROM "
		.TB_PREF."stock_fa_class c LEFT JOIN ".TB_PREF."stock_fa_class p ON c.parent_id=p.fa_class_id";

	return combo_input($name, $selected_id, $sql, 'c.fa_class_id', 'desc',
		array('order'=>'c.fa_class_id',
			'spec_option' => $spec_opt,
			'spec_id' => '-1',
			'select_submit'=> $submit_on_change,
			'async' => true,
			'search_box' => true,
			'search' => array("c.fa_class_id"),
			'search_submit' => false,
			'spec_id' => '',
			'size' => 3,
			'max' => 3,
			'category' => 'class',
		));
}

function fixed_asset_classes_list_row($label, $name, $selected_id=null, $spec_opt=false, $submit_on_change=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	echo "<td>";
	echo fixed_asset_classes_list($name, $selected_id, $spec_opt, $submit_on_change);
	echo "</td></tr>\n";
}

//-----------------------------------------------------------------------------------------------

function gl_account_types_list($name, $selected_id=null, $all_option=false, $all=true) {

	$sql = "SELECT id, name FROM ".TB_PREF."chart_types";

	return combo_input($name, $selected_id, $sql, 'id', 'name',
		array(
			'format' => '_format_account',
			'order' => array('class_id', 'id', 'parent'),
			'spec_option' =>$all_option,
			'spec_id' => ALL_TEXT
		) );
}

function gl_account_types_list_cells($label, $name, $selected_id=null, $all_option=false, $all=false) {
	filter_cell_open($label, '', $name);
	echo gl_account_types_list($name, $selected_id, $all_option, $all);
	filter_cell_close();
}

function gl_account_types_list_row($label, $name, $selected_id=null, $all_option=false,	$all=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	gl_account_types_list_cells(null, $name, $selected_id, $all_option, $all);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------------------
function gl_all_accounts_list($name, $selected_id=null, $skip_bank_accounts=false, $cells=false, $all_option=false, $submit_on_change=false, $all=false, $type_id=false) {
	if ($skip_bank_accounts)
		$sql = "SELECT chart.account_code, chart.account_name, type.name, chart.inactive, type.id
			FROM (".TB_PREF."chart_master chart,".TB_PREF."chart_types type) "
			."LEFT JOIN ".TB_PREF."bank_accounts acc "
			."ON chart.account_code=acc.account_code
				WHERE acc.account_code  IS NULL
			AND chart.account_type=type.id";
	else
		$sql = "SELECT chart.account_code, chart.account_name, type.name, chart.inactive, type.id
			FROM ".TB_PREF."chart_master chart,".TB_PREF."chart_types type
			WHERE chart.account_type=type.id";
	if ($type_id)
		$sql .= " AND chart.account_type=".db_escape($type_id);
	$account = $skip_bank_accounts ? "account2" : "account";
	return combo_input($name, $selected_id, $sql, 'chart.account_code', 'chart.account_name',
		array(
			'format' => '_format_account',
			'spec_option' => $all_option===true ?  _('Use Item Sales Accounts') : $all_option,
			'spec_id' => '',
			'type' => 2,
			'order' => array('type.class_id','type.id','account_code'),
			'search_box' => $cells,
			'search_submit' => false,
			'size' => 12,
			'max' => 10,
			'cells' => true,
			'select_submit'=> $submit_on_change,
			'async' => false,
			'category' => 2,
			'show_inactive' => $all
		), $account );
}

function _format_account($row) {
	return $row[0].'    '.$row[1];
}

function gl_all_accounts_list_cells($label, $name, $selected_id=null, $skip_bank_accounts=false, $cells=false, $all_option=false, $submit_on_change=false, $all=false, $type_id=false) {
	filter_cell_open($label, '', $name);
	echo gl_all_accounts_list($name, $selected_id, $skip_bank_accounts, $cells, $all_option, $submit_on_change, $all, $type_id);
	filter_cell_close();
}

function gl_all_accounts_list_row($label, $name, $selected_id=null, $skip_bank_accounts=false, $cells=false, $all_option=false, $submit_on_change=false, $all=false, $type_id=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	gl_all_accounts_list_cells(null, $name, $selected_id, $skip_bank_accounts, $cells, $all_option, $submit_on_change, $all, $type_id);
	echo "</tr>\n";
}

function yesno_list($name, $selected_id=null, $name_yes='', $name_no='', $submit_on_change=false) {
	$items = array();
	$items['0'] = strlen($name_no) ? $name_no : _('No');
	$items['1'] = strlen($name_yes) ? $name_yes : _('Yes');

	return array_selector($name, $selected_id, $items, 
		array( 
			'select_submit'=> $submit_on_change,
			'class' => array('nosearch'),
			'async' => false ) ); // FIX?
}

function yesno_list_cells($label, $name, $selected_id=null, $name_yes='', $name_no='', $submit_on_change=false) {
	filter_cell_open($label, '', $name);
	echo yesno_list($name, $selected_id, $name_yes, $name_no, $submit_on_change);
	filter_cell_close();
}

function yesno_list_row($label, $name, $selected_id=null, $name_yes='', $name_no='', $submit_on_change=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo yesno_list($name, $selected_id, $name_yes, $name_no, $submit_on_change);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	yesno_list_cells(null, $name, $selected_id, $name_yes, $name_no, $submit_on_change);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------------------

function languages_list($name, $selected_id=null, $all_option=false) {
	global $installed_languages;

	$items = array();
	if($all_option)
		$items[''] = $all_option;
	foreach($installed_languages as $lang)
		$items[$lang['code']] = $lang['name'];

	return array_selector($name, $selected_id, $items);
}

function languages_list_cells($label, $name, $selected_id=null, $all_option=false) {
	filter_cell_open($label, '', $name);
	echo languages_list($name, $selected_id, $all_option);
	filter_cell_close();
}

function languages_list_row($label, $name, $selected_id=null, $all_option=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	languages_list_cells(null, $name, $selected_id, $all_option);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------------------

function bank_account_types_list($name, $selected_id=null) {
	global $bank_account_types;

	return array_selector($name, $selected_id, $bank_account_types);
}

function bank_account_types_list_cells($label, $name, $selected_id=null) {
	filter_cell_open($label, '', $name);
	echo bank_account_types_list($name, $selected_id);
	filter_cell_close();
}

function bank_account_types_list_row($label, $name, $selected_id=null) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	bank_account_types_list_cells(null, $name, $selected_id);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------------------

function payment_person_types_list($name, $selected_id=null, $submit_on_change=false) {
	global $payment_person_types;

	$items = array();
	foreach ($payment_person_types as $key=>$type) {
		if ($key != PT_WORKORDER)
			$items[$key] = $type;
	}		
	return array_selector($name, $selected_id, $items, 
		array( 'select_submit'=> $submit_on_change ) );
}

function payment_person_types_list_cells($label, $name, $selected_id=null, $related=null) {
	filter_cell_open($label, '', $name);
	echo payment_person_types_list($name, $selected_id, $related);
	filter_cell_close();
}

function payment_person_types_list_row($label, $name, $selected_id=null, $related=null) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo payment_person_types_list($name, $selected_id, $related);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	payment_person_types_list_cells(null, $name, $selected_id, $related);
	echo "</tr>\n";
}

//------------------------------------------------------------------------------------------------

function wo_types_list($name, $selected_id=null) {
	global $wo_types_array;
	
	return array_selector($name, $selected_id, $wo_types_array, 
		array( 'select_submit'=> true, 'async' => true ) );
}

function wo_types_list_row($label, $name, $selected_id=null) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td>\n";
	echo wo_types_list($name, $selected_id);
	echo "</td></tr>\n";
}

//------------------------------------------------------------------------------------------------

function dateformats_list_row($label, $name, $value=null) {
	global $SysPrefs;

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>\n<td>";
	echo array_selector($name, $value, $SysPrefs->dateformats);
	echo "</td></tr>\n";
}

function dateseps_list_row($label, $name, $value=null) {
	global $SysPrefs;

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>\n<td>";
	echo array_selector($name, $value, $SysPrefs->dateseps);
	echo "</td></tr>\n";
}

function thoseps_list_row($label, $name, $value=null) {
	global $SysPrefs;

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>\n<td>";
	echo array_selector( $name, $value, $SysPrefs->thoseps );
	echo "</td></tr>\n";
}

function decseps_list_row($label, $name, $value=null) {
	global $SysPrefs;

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>\n<td>";
	echo array_selector( $name, $value, $SysPrefs->decseps );
	echo "</td></tr>\n";
}

function themes_list_row($label, $name, $value=null) {
	global $path_to_root;

	$path = $path_to_root.'/themes/';
	$themes = array();
	$themedir = opendir($path);
	while(false !== ($fname = readdir($themedir))) {
		if($fname!='.' && $fname!='..' && $fname!='CVS' && is_dir($path.$fname))
			$themes[$fname] =  $fname;
	}
	ksort($themes);

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>\n<td>";
	echo array_selector( $name, $value, $themes );
	echo "</td></tr>\n";
}

function pagesizes_list_row($label, $name, $value=null) {
	global $SysPrefs;

	$items = array();
	foreach ($SysPrefs->pagesizes as $pz)
		$items[$pz] = $pz;

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>\n<td>";
	echo array_selector( $name, $value, $items );
	echo "</td></tr>\n";
}

function systypes_list($name, $value=null, $spec_opt=false, $submit_on_change=false, $exclude=array()) {
	global $systypes_array;

	// emove non-voidable transactions if needed
	$systypes = array_diff_key($systypes_array, array_flip($exclude));
	return array_selector($name, $value, $systypes, 
		array( 
			'spec_option'=> $spec_opt,
			'spec_id' => ALL_NUMERIC,
			'select_submit'=> $submit_on_change,
			'async' => false,
			)
	);
}

function systypes_list_cells($label, $name, $value=null, $submit_on_change=false, $exclude=array()) {
	filter_cell_open($label, '', $name);
	echo systypes_list($name, $value, false, $submit_on_change, $exclude);
	filter_cell_close();
}

function systypes_list_row($label, $name, $value=null, $submit_on_change=false, $exclude=array()) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	systypes_list_cells(null, $name, $value, $submit_on_change, $exclude);
	echo "</tr>\n";
}

function journal_types_list_cells($label, $name, $value=null, $submit_on_change=false) {
	global $systypes_array;

	filter_cell_open($label, '', $name);

	$items = $systypes_array;

	// exclude quotes, orders and dimensions
	foreach (array(ST_PURCHORDER, ST_SALESORDER, ST_DIMENSION, ST_SALESQUOTE, ST_LOCTRANSFER) as $excl)
		unset($items[$excl]);
	
	echo array_selector($name, $value, $items, 
		array( 
			'spec_option'=> _('All'),
			'spec_id' => -1,
			'select_submit'=> $submit_on_change,
			'async' => false
			)
	);
	filter_cell_close();
}

function cust_allocations_list_cells($label, $name, $selected=null, $submit_on_change=false) {

	filter_cell_open($label, '', $name);
	$allocs = array(
		ALL_TEXT=>_('All Types'),
		'1'=> _('Sales Invoices'),
		'2'=> _('Unsettled transactions'),
		'3' => _('Payments'),
		'4' => _('Credit Notes'),
		'5' => _("Delivery Notes"),
		'6' => _("Journal Entries")
	);
	echo array_selector($name, $selected, $allocs, array('select_submit'=> $submit_on_change));
	filter_cell_close();
}

function supp_allocations_list_cell($name, $selected=null) {

	filter_cell_open(null);
	$allocs = array(
		ALL_TEXT=>_('All Types'),
		'1'=> _('Invoices'),
		'2'=> _('Overdue Invoices'),
		'3' => _('Payments'),
		'4' => _('Credit Notes'),
		'5' => _("Overdue Credit Notes"),
		'6' => _("Journal Entries")
	);
	echo array_selector($name, $selected, $allocs);
	filter_cell_close();
}

function supp_transactions_list_cell($name, $selected=null, $submit_on_change=false) {

	filter_cell_open(null);
	$allocs = array(
		ALL_TEXT=>_('All Types'),
		'1' => _('Invoices'),
		'2' => _('Unsettled transactions'),
		'3' => _('Payments'),
		'4' => _('Credit Notes'),
		'5' => _('Overdue Credit Notes'),
		'6' =>_('GRNs'),
		'7' => _("Journal Entries")
	);

	echo array_selector($name, $selected, $allocs, array('select_submit'=> $submit_on_change));
	filter_cell_close();
}

function policy_list_cells($label, $name, $selected=null) {
	filter_cell_open($label, '', $name);
	echo array_selector($name, $selected, 
				array('' => _('Automatically put balance on back order'),
					'CAN' => _('Cancel any quantities not delivered')) );
	filter_cell_close();
}

function policy_list_row($label, $name, $selected=null) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	policy_list_cells(null, $name, $selected);
	echo "</tr>\n";
}

function credit_type_list_cells($label, $name, $selected=null, $submit_on_change=false) {
	filter_cell_open($label, '', $name);
	echo array_selector($name, $selected, 
			array( 'Return' => _('Items Returned to Inventory Location'),
				'WriteOff' => _('Items Written Off')),
			array( 'select_submit'=> $submit_on_change ) );
	filter_cell_close();
}

function credit_type_list_row($label, $name, $selected=null, $submit_on_change=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	credit_type_list_cells(null, $name, $selected, $submit_on_change);
	echo "</tr>\n";
}

function number_list($name, $selected, $from, $to, $no_option=false, $submit_on_change=false, $adclass=array()) {
	$items = array();
	for ($i = $from; $i <= $to; $i++)
		$items[$i] = $i;

	if(!is_array($adclass))
		$adclass = array($adclass);

	return array_selector($name, $selected, $items,
		array(	'spec_option' => $no_option,
				'select_submit' => $submit_on_change,
				'spec_id' => ALL_NUMERIC,
				'class' => $adclass)
		);
}

function number_list_cells($label, $name, $selected, $from, $to, $no_option=false, $submit_on_change=false, $adclass=array()) {
	filter_cell_open($label, '', $name);
	echo number_list($name, $selected, $from, $to, $no_option, $submit_on_change, $adclass);
	filter_cell_close();
}

function number_list_row($label, $name, $selected, $from, $to, $no_option=false, $submit_on_change=false, $adclass=array()) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	echo number_list_cells(null, $name, $selected, $from, $to, $no_option, $submit_on_change, $adclass);
	echo "</tr>\n";
}

function print_profiles_list_row($label, $name, $selected_id=null, $spec_opt=false, $submit_on_change=true) {
	$sql = "SELECT profile FROM ".TB_PREF."print_profiles GROUP BY profile";
	$result = db_query($sql, 'cannot get all profile names');
	$profiles = array();
	while($myrow=db_fetch($result)) {
		$profiles[$myrow['profile']] = $myrow['profile'];
	}

	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";

	echo array_selector($name, $selected_id, $profiles, 
		array( 'select_submit'=> $submit_on_change,
			'spec_option'=>$spec_opt,
			'spec_id' => ''
		 ));

	echo "</td></tr>\n";
}

function printers_list($name, $selected_id=null, $spec_opt=false, $submit_on_change=false) {
	static $printers; // query only once for page display

	if (!$printers) {
		$sql = "SELECT id, name, description FROM ".TB_PREF."printers";	
		$result = db_query($sql, 'cannot get all printers');
		$printers = array();
		while($myrow=db_fetch($result)) {
			$printers[$myrow['id']] = $myrow['name'].'&nbsp;-&nbsp;'.$myrow['description'];
		}
	}
	return array_selector($name, $selected_id, $printers, 
		array( 'select_submit'=> $submit_on_change,
			'spec_option'=>$spec_opt,
			'spec_id' => ''
		 ));
}

//------------------------------------------------------------------------------------------------

function quick_entries_list($name, $selected_id=null, $type=null, $submit_on_change=false) {
	$where = false;
	$sql = "SELECT id, description FROM ".TB_PREF."quick_entries";
	if ($type != null)
		$sql .= " WHERE type=".(int)$type;

	return combo_input($name, $selected_id, $sql, 'id', 'description',
		array(
			'spec_id' => '',
			'order' => 'description',
			'select_submit'=> $submit_on_change,
			'async' => false
		) );

}

function quick_entries_list_cells($label, $name, $selected_id, $type, $submit_on_change=false) {
	filter_cell_open($label, '', $name);
	echo quick_entries_list($name, $selected_id, $type, $submit_on_change);
	filter_cell_close();
}

function quick_entries_list_row($label, $name, $selected_id, $type, $submit_on_change=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo quick_entries_list($name, $selected_id, $type, $submit_on_change);
		echo "</div></div>\n";
		return;
	}
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	quick_entries_list_cells(null, $name, $selected_id, $type, $submit_on_change);
	echo "</tr>\n";
}


function quick_actions_list_row($label, $name, $selected_id=null, $submit_on_change=false) {
	global $quick_actions;
	
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td>";
	echo array_selector($name, $selected_id, $quick_actions, 
		array( 
			'select_submit'=> $submit_on_change
		) );
	echo "</td></tr>\n";
}

function quick_entry_types_list_row($label, $name, $selected_id=null, $submit_on_change=false) {
	global $quick_entry_types;
		
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td>";
	echo array_selector($name, $selected_id, $quick_entry_types, 
		array( 
			'select_submit'=> $submit_on_change
			) );
	echo "</td></tr>\n";
}

function record_status_list_row($label, $name) {
	return yesno_list_row($label, $name, null, 	_('Inactive'), _('Active'));
}

function class_types_list_row($label, $name, $selected_id=null, $submit_on_change=false) {
	global $class_types;
	
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td>";
	echo array_selector($name, $selected_id, $class_types, array('select_submit'=> $submit_on_change));
	echo "</td></tr>\n";
}

//------------------------------------------------------------------------------------------------

function security_roles_list($name, $selected_id=null, $new_item=false, $submit_on_change=false, $show_inactive=false) {

	$sql = "SELECT id, role, inactive FROM ".TB_PREF."security_roles";

	return combo_input($name, $selected_id, $sql, 'id', 'description',
		array(
			'spec_option'=>$new_item ? _('New role') : false,
			'spec_id' => '',
			'select_submit'=> $submit_on_change,
			'show_inactive' => $show_inactive
		) );
}

function security_roles_list_cells($label, $name, $selected_id=null, $new_item=false, $submit_on_change=false, $show_inactive=false) {
	filter_cell_open($label, '', $name);
	echo security_roles_list($name, $selected_id, $new_item, $submit_on_change, $show_inactive);
	filter_cell_close();
}

function security_roles_list_row($label, $name, $selected_id=null, $new_item=false, $submit_on_change=false, $show_inactive=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	security_roles_list_cells(null, $name, $selected_id, $new_item, $submit_on_change, $show_inactive);
	echo "</tr>\n";
}

/**
 * Selector row of the menu applications.
 *
 * @param string $label Row label
 * @param string $name Field name
 * @param string|null $selected_id Selected application id
 * @param string|false $none_label Label of a first '' option (none chosen), or false for no such option
 * @return void
 */
function tab_list_row($label, $name, $selected_id=null, $none_label=false) {
	global $installed_extensions;

	$tabs = array();
	if ($none_label !== false)
		$tabs[''] = $none_label;
	foreach ($_SESSION['App']->applications as $app) {
		$tabs[$app->id] = access_string($app->name, true);
	}
	echo "<tr>\n";
	echo "<td class='label'>".form_field_label($label, $name)."</td><td>\n";
	echo array_selector($name, $selected_id, $tabs);
	echo "</td></tr>\n";
}

//-----------------------------------------------------------------------------------------------

function tag_list($name, $height, $type, $multi=false, $all=false, $spec_opt=false) {
	// Get tags
	global $path_to_root;
	include_once($path_to_root.'/admin/db/tags_db.inc');
	$results = get_tags($type, $all);

	while ($tag = db_fetch($results))
		$tags[$tag['id']] = $tag['name'];
	
	if (!isset($tags)) {
		$tags[''] = $all ? _('No tags defined.') : _('No active tags defined.');
		$spec_opt = false;
	}
	return array_selector($name, null, $tags,
		array(
			'multi' => $multi,
			'height' => $height,
			'spec_option'=> $spec_opt,
			'spec_id' => -1,
		) );
}

function tag_list_cells($label, $name, $height, $type, $mult=false, $all=false, $spec_opt=false) {
	filter_cell_open($label, '', $name);
	echo tag_list($name, $height, $type, $mult, $all, $spec_opt);
	filter_cell_close();
}

function tag_list_row($label, $name, $height, $type, $mult=false, $all=false, $spec_opt=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	tag_list_cells(null, $name, $height, $type, $mult, $all, $spec_opt);
	echo "</tr>\n";	
}

/**
 * Render colored tag checkboxes as a table row.
 * Reusable by any module — pass the TAG_* type constant.
 *
 * @param string $label         Row label
 * @param string $name          Base name for checkbox inputs
 * @param int    $type          TAG_* type constant
 * @param array  $selected_ids  Already-selected tag IDs
 */
function tag_color_checkboxes_row($label, $name, $type, $selected_ids = array())
{
	global $path_to_root;
	include_once($path_to_root . '/admin/db/tags_db.inc');

	echo "<tr><td class='label'>$label</td><td>";
	$result = get_tags($type);
	while ($tag = db_fetch($result)) {
		$checked = in_array($tag['id'], $selected_ids) ? ' checked' : '';
		$color = !empty($tag['color']) ? htmlspecialchars($tag['color']) : '#2196F3';
		echo "<label style='display:inline-block; margin-right:10px; padding:2px 8px; "
			. "background:" . $color . "; color:#fff; "
			. "border-radius:3px; cursor:pointer; font-size:0.9em;'>"
			. "<input type='checkbox' name='" . $name . "[]' value='"
			. htmlspecialchars($tag['id']) . "'$checked> "
			. htmlspecialchars($tag['name']) . "</label>";
	}
	echo "</td></tr>\n";
}

//---------------------------------------------------------------------------------------------
//	List of sets of active extensions 
//
function extset_list($name, $value=null, $submit_on_change=false) {
	global $db_connections;

	$items = array();
	foreach ($db_connections as $comp)
		$items[] = sprintf(_("Activated for '%s'"), $comp['name']);
	return array_selector( $name, $value, $items,
		array(
			'spec_option'=> _('Available and/or installed'),
			'spec_id' => -1,
			'select_submit'=> $submit_on_change,
			'async' => true
		));
}

function crm_category_types_list($name, $selected_id=null, $filter=array(), $submit_on_change=true) {

	$sql = "SELECT id, name, type, inactive FROM ".TB_PREF."crm_categories";

	$multi = false;
	$groups = false;
	$where = array();
	if (@$filter['class'])
		$where[] = 'type='.db_escape($filter['class']);
	else
		$groups = 'type';
	if (@$filter['subclass'])
		$where[] = 'action='.db_escape($filter['subclass']);
	if (@$filter['entity'])
		$where[] = 'entity_id='.db_escape($filter['entity']);
	if (@$filter['multi']) // contact category selector for person
		$multi = true;

	return combo_input($name, $selected_id, $sql, 'id', 'name',
		array(
			'multi' => $multi,
			'height' => $multi ? 5:1,
			'category' => $groups,
			'select_submit'=> $submit_on_change,
			'async' => true,
			'where' => $where
		));
}

function crm_category_types_list_row($label, $name, $selected_id=null, $filter=array(), $submit_on_change=true) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td>";
	echo crm_category_types_list($name, $selected_id, $filter, $submit_on_change);
	echo "</td></tr>\n";
}

function payment_type_list_row($label, $name, $selected_id=null, $submit_on_change=false) {
	global $pterm_types;
	
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td>";
	echo array_selector($name, $selected_id, $pterm_types, 
		array( 
			'select_submit'=> $submit_on_change
		) );
	echo "</td></tr>\n";
}

function coa_list_row($label, $name, $value=null) {
	global $path_to_root, $installed_extensions;

	$path = $path_to_root.'/sql/';
	$coas = array();
	$sqldir = opendir($path);
	while (false !== ($fname = readdir($sqldir))) {
		if (is_file($path.$fname) && substr($fname,-4)=='.sql' && @($fname[2] == '_')) {
			$ext = array_search_value($fname, $installed_extensions, 'sql');
			if ($ext!=null)
				$descr = $ext['name'];
			elseif ($fname == 'en_US-new.sql') // two standard COAs
				$descr = _('Standard new company American COA (4 digit)');
			elseif ($fname == 'en_US-demo.sql')
				$descr = _('Standard American COA (4 digit) with demo data');
			else
				$descr = $fname;

			$coas[$fname] =  $descr;
		}
	}
	ksort($coas);

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>\n<td>";
	echo array_selector( $name, $value, $coas );
	echo "</td></tr>\n";
}

function payment_services($name) {
	global $payment_services;

	$services = (object)array_combine(array_keys($payment_services), array_keys($payment_services));

	return array_selector($name, null, $services, array(
			'spec_option'=> _('No payment Link'),
			'spec_id' => '',
		));
}

function tax_algorithm_list($name, $value=null, $submit_on_change=false) {
	global $tax_algorithms;
	
	return array_selector($name, $value, $tax_algorithms, 
		array( 
			'select_submit'=> $submit_on_change,
			'async' => true,
			)
	);
}

function tax_algorithm_list_cells($label, $name, $value=null, $submit_on_change=false) {
	filter_cell_open($label, '', $name);
	echo tax_algorithm_list($name, $value, $submit_on_change);
	filter_cell_close();
}

function tax_algorithm_list_row($label, $name, $value=null, $submit_on_change=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	tax_algorithm_list_cells(null, $name, $value, $submit_on_change);
	echo "</tr>\n";
}

function refline_list($name, $type, $value=null, $spec_option=false) {
	$sql = "SELECT id, prefix, inactive FROM ".TB_PREF."reflines";

	$where = array();

	if (isset($type))
		$where = array('`trans_type`='.db_escape($type));

	return combo_input($name, $value, $sql, 'id', 'prefix',
		array(
			'order'=>array('prefix'),
			'spec_option' => $spec_option,
			'spec_id' => '',
			'type' => 2,
			'where' => $where,
			'select_submit' => true,
			)
		);
}

function refline_list_row($label, $name, $type, $selected_id=null, $spec_option=false) {
	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";

	echo refline_list($name, $type, $selected_id, $spec_option);
	echo "</td></tr>\n";
}


//----------------------------------------------------------------------------------------------

function subledger_list($name, $account, $selected_id=null) {

	$type = is_subledger_account($account);
	if (!$type)
		return '';

	if($type > 0)
		$sql = "SELECT DISTINCT d.debtor_no as id, debtor_ref as name 
		FROM "
		.TB_PREF."debtors_master d,"
		.TB_PREF."cust_branch c
		WHERE d.debtor_no=c.debtor_no AND NOT d.inactive AND c.receivables_account=".db_escape($account);
	else
		$sql = "SELECT supplier_id as id, supp_ref as name 
		FROM "
		.TB_PREF."suppliers s
		WHERE NOT s.inactive AND s.payable_account=".db_escape($account);

	$mode = get_company_pref('no_customer_list');

	return combo_input($name, $selected_id, $sql, 'id', 'name',
	array(
		'type' => 1,
		'size' => 20,
		'async' => false,
	) );
}

function subledger_list_cells($label, $name, $account, $selected_id=null) {
	filter_cell_open($label, '', $name);
	echo subledger_list($name, $account, $selected_id);
	filter_cell_close();
}

function subledger_list_row($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $show_inactive=false, $editkey=false) {
	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td nowrap>";
	echo subledger_list($name, $account, $selected_id);
	echo "</td>\n</tr>\n";
}

function accounts_type_list_row($label, $name, $selected_id=null) {
	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";
	$sel = array(_('Numeric'), _('Alpha Numeric'), _('ALPHA NUMERIC'));
	echo array_selector($name, $selected_id, $sel); 
	echo "</td></tr>\n";
}

function marital_status_list_row($label, $name, $selected=null, $submit_on_change=false) {

	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>\n";
	$status = array(
		'0'=>_('Single'),
		'1'=> _('Married'),
		'2'=> _('Legal Cohabitant'),
		'3' => _('Widower'),
		'4' => _('Divorced')
	);
	echo array_selector($name, $selected, $status, array('select_submit'=> $submit_on_change, 'class'=>array('nosearch')));
	echo "</td></tr>\n";
}

function departments_list($name, $selected_id=null, $submit_on_change=false, $spec_opt=true) {
	$sql = "SELECT department_id, department_name FROM ".TB_PREF."departments";

	return combo_input($name, $selected_id, $sql, 'department_id', 'department_name',
		array(
			'spec_option' => $spec_opt===true ? _('All departments') : $spec_opt,
			'spec_id' => 0,
			'order' => 'department_name',
			'select_submit'=> $submit_on_change,
			'async' => false
		) );
}

function departments_list_cells($label, $name, $selected_id=null, $submit_on_change=false, $spec_opt=true) {
	filter_cell_open($label, '', $name);
	echo departments_list($name, $selected_id, $submit_on_change, $spec_opt);
	filter_cell_close();
}

function departments_list_row($label, $name, $selected_id=null, $submit_on_change=false, $spec_opt=true) {
	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";
	echo departments_list($name, $selected_id, $submit_on_change, $spec_opt);
	echo "</td></tr>\n";
}

function employees_list($name, $selected_id=null, $all_option=false, $submit_on_change=false, $opts=array(), $editkey=false, $type='employee') {
	global $path_to_root;
	include_once($path_to_root.'/hrm/includes/db/employee_projection_control_db.inc');
	hrm_employee_projection_require_readable();
	include_once($path_to_root.'/hrm/includes/ui/employee_selector_search.inc');
	$sql = "SELECT employee_id, CONCAT(first_name, ' ', last_name) name, d.department_name, e.inactive FROM ".TB_PREF."employees e LEFT JOIN ".TB_PREF."departments d ON e.department_id = d.department_id";

	if ($editkey)
		set_editor('employee', $name, $editkey);

	return hrm_employee_selector_control($name, $selected_id, $sql,
		array_merge(
		  array(
			'format' => '_format_employee_list',
			'spec_option' => $all_option === true ?  _('All employees') : $all_option,
			'spec_id' => '',
			'search_box' => true,
			'search' => array("employee_id", "d.department_name", "name"),
			'search_submit' => false,
			'size'=>10,
			'select_submit'=> $submit_on_change,
			'category' => 2,
			'order' => array('name','employee_id'),
			'editlink' => $editkey ? add_edit_combo('employee', $name) : false,
			'editable' => false,
			'max' => 255
		  ), $opts), $type );
}

function _format_employee_list($row) {
	return (user_show_codes() ? ($row[0] . ' - ') : '') . $row[1];
}

function employees_list_cells($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $all=false, $editkey=false, $opts=array()) {
	filter_cell_open($label, '', $name);
	echo employees_list($name, $selected_id, $all_option, $submit_on_change,
		array_merge(array('cells'=>true, 'show_inactive'=>$all), $opts), $editkey);
	filter_cell_close();
}

function employees_list_row($label, $name, $selected_id=null, $all_option=false, $submit_on_change=false, $all=false, $editkey=false, $opts=array()) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		if ($label != null)
			echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		echo employees_list($name, $selected_id, $all_option, $submit_on_change,
			array_merge(array('cells'=>false, 'search_box'=>false, 'show_inactive'=>$all), $opts), $editkey);
		echo "</div></div>\n";
		return;
	}
	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	
	echo "<td>";
	echo employees_list($name, $selected_id, $all_option, $submit_on_change,
		array_merge(array('cells'=>false, 'search_box'=>false, 'show_inactive'=>$all), $opts), $editkey);
	echo "</td></tr>\n";
}

function positions_list($name, $selected_id=null, $submit_on_change=false, $spec_opt=true) {
	$sql = "SELECT position_id, position_name FROM ".TB_PREF."positions";

	return combo_input($name, $selected_id, $sql, 'position_id', 'position_name',
		array(
			'spec_option' => $spec_opt===true ? _('All positions') : $spec_opt,
			'spec_id' => 0,
			'order' => 'position_name',
			'select_submit'=> $submit_on_change,
			'async' => false
		) );
}

function positions_list_cells($label, $name, $selected_id=null, $submit_on_change=false, $spec_opt=true) {
	filter_cell_open($label, '', $name);
	echo positions_list($name, $selected_id, $submit_on_change, $spec_opt);
	filter_cell_close();
}

function positions_list_row($label, $name, $selected_id=null, $submit_on_change=false, $spec_opt=true) {
	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";
	echo positions_list($name, $selected_id, $submit_on_change, $spec_opt);
	echo "</td></tr>\n";
}

function grades_list_row($label, $name, $selected_id=null, $spec_option=false, $submit_on_change=false) {

	$sql = "SELECT * FROM ".TB_PREF."pay_grades";

	echo "<tr>";
	if(!empty($label))
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";
	echo combo_input($name, $selected_id, $sql, 'grade_id', 'grade_name',
		array(
			'spec_option' => $spec_option === true ? _('Select grade') : $spec_option,
			'spec_id' => 0,
			'order' => 'grade_name',
			'select_submit'=> $submit_on_change,
			'async' => false
		) );
	echo "</td></tr>\n";
}

function job_classes_list_row($label, $name, $selected_id=null, $spec_opt=false, $submit_on_change=false) {
	$sql = "SELECT job_class_id, class_name FROM ".TB_PREF."job_classes";

	echo "<tr>";

	if(!empty($label))
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";
	echo combo_input($name, $selected_id, $sql, 'job_class_id', 'class_name',
		array(
			'spec_option' => $spec_opt===true ? _('All classes') : $spec_opt,
			'spec_id' => 0,
			'order' => 'class_name',
			'select_submit'=> $submit_on_change,
			'async' => false
		) );
	echo "</td></tr>\n";
}

function weekdays_list_row($label, $name, $selected_id=null, $submit_on_change=false) {
	$days = array(
		1=>_('Monday'),
		2=>_('Tuesday'),
		3=>_('Wednesday'),
		4=>_('Thursday'),
		5=>_('Friday'),
		6=>_('Saturday'),
		7=>_('Sunday')
	);

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td><td>";
	echo array_selector($name, $selected_id, $days, 
		array( 
			'select_submit'=> $submit_on_change,
			'class' => array('nosearch'),
			'async' => false )
		);
	echo "<td></tr>\n";
}

function users_list($name, $selected_id=null, $submit_on_change=false, $spec_opt=true) {
	$sql = " SELECT login_id, IF(real_name = '', login_id, real_name) FROM ".TB_PREF."users";

	return combo_input($name, $selected_id, $sql, 'login_id', 'real_name',
		array(
			'spec_option' => $spec_opt===true ? _('All users') : $spec_opt,
			'spec_id' => '',
			'order' => 'real_name',
			'select_submit'=> $submit_on_change,
			'async' => false
		) );
}

function users_list_cells($label, $name, $selected_id=null, $submit_on_change=false, $spec_opt=true) {
	filter_cell_open($label, '', $name);
	echo users_list($name, $selected_id, $submit_on_change, $spec_opt);
	filter_cell_close();
}

function users_list_row($label, $name, $selected_id=null, $submit_on_change=false, $spec_opt=true) {
	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";
	echo users_list($name, $selected_id, $submit_on_change, $spec_opt);
	echo "</td></tr>\n";
}

function collations_list_row($label, $name, $selected_id=null) {
	global $supported_collations;

	echo "<tr>";
	if ($label != null)
		echo "<td class='label'>".form_field_label($label, $name)."</td>\n";
	echo "<td>";

	echo array_selector($name, $selected_id, $supported_collations, 
		array('select_submit'=> false) );
	echo "</td></tr>\n";
}
