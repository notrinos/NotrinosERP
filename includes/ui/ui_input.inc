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

//------------------------------------------------------------------------------
//Seek for _POST variable with $prefix.
//If var is found returns variable name with prefix stripped,
//and null or -1 otherwise.
//
function find_submit($prefix, $numeric=true) {

	foreach($_POST as $postkey=>$postval ) {
		if (strpos($postkey, $prefix) === 0) {
			$id = substr($postkey, strlen($prefix));
			return $numeric ? (int)$id : $id;
		}
	}
	return $numeric ? -1 : null;
}
/*
	Helper function.
	Returns true if input $name with $submit_on_change option set is subject to update.
*/
function input_changed($name) {
	return isset($_POST['_'.$name.'_changed']);
}

//------------------------------------------------------------------------------
//
// Helper function for simple db table editor pages
//
function simple_page_mode($numeric_id = true) {
	global $Ajax, $Mode, $selected_id;

	$default = $numeric_id ? -1 : '';
	$selected_id = get_post('selected_id', $default);
	foreach (array('ADD_ITEM', 'UPDATE_ITEM', 'RESET', 'CLONE') as $m) {
		if (isset($_POST[$m])) {
			$Ajax->activate('_page_body');
			if ($m == 'RESET' || $m == 'CLONE') 
				$selected_id = $default;
			unset($_POST['_focus']);
			$Mode = $m; return;
		}
	}
	foreach (array('Edit', 'Delete') as $m) {
		foreach ($_POST as $p => $pvar) {
			if (strpos($p, $m) === 0) {
				unset($_POST['_focus']); // focus on first form entry
				$selected_id = quoted_printable_decode(substr($p, strlen($m)));
				$Ajax->activate('_page_body');
				$Mode = $m;
				return;
			}
		}
	}
	$Mode = '';
}

//------------------------------------------------------------------------------
//
//	Read numeric value from user formatted input
//
function input_num($postname=null, $dflt=0) {
	if (!isset($_POST[$postname]) || $_POST[$postname] == '')
		return $dflt;

	return user_numeric($_POST[$postname]);
}

//---------------------------------------------------------------------------------
//
//	Thanks to hidden fields buffering hidden() helper can be used in arbitrary places and 
//  proper html structure is still preserved. Buffered hidden fields are output on the nearest 
//  table or form closing tag (see output_hidden()).
//
$hidden_fields = array();

function hidden($name, $value=null, $echo=true) {
	global $Ajax, $hidden_fields;
	
	if ($value === null) 
		$value = get_post($name);
	
	$ret = "<input type = 'hidden' name = '".$name."' value= '".$value."'>";
	$Ajax->addUpdate($name, $name, $value);
	if ($echo)
		$hidden_fields[] = $ret;
	else
		return $ret;
}
/*
	Universal submit form button.
	$atype - type of submit:
	 Normal submit:
		false - normal button; optional icon
		null  - button visible only in fallback mode; optional icon
	 Ajax submit:
		true	  - standard button; optional icon

		'default' - default form submit on Ctrl-Enter press; dflt ICON_OK icon
		'selector' - ditto with closing current popup editor window
		'cancel'  - cancel form entry on Escape press; dflt ICON_CANCEL
		'process' - displays progress bar during call; optional icon
		'nonajax' - ditto, non-ajax submit

	$atype can contain also multiply type selectors separated by space, 
	however make sense only combination of 'process' and one of defualt/selector/cancel
*/
function submit($name, $value, $echo=true, $title=false, $atype=false, $icon=false) {
	global $path_to_root;

	$aspect = '';
	if ($atype === null)
		$aspect = fallback_mode() ? " aspect='fallback'" : " style='display:none;'";
	elseif (!is_bool($atype)) { // necessary: switch uses '=='

		$aspect = " aspect='$atype' ";
		$types = explode(' ', $atype);

		foreach ($types as $type) {
			switch($type) {
				case 'selector':
					$aspect = " aspect='selector' rel = '$value'"; 
					$value = _('Select');
					if ($icon===false)
						$icon=ICON_SUBMIT;
					break;
				case 'default':
					if ($icon===false)
						$icon=ICON_SUBMIT;
					break;
				case 'cancel':
					if ($icon===false)
						$icon=ICON_ESCAPE;
					break;
				case 'nonajax':
				case 'download':
					$atype = false;
			}
		}
	}
	$submit_str = "<button class=\""
		.($atype ? 'ajaxsubmit' : 'inputsubmit')
		."\" type=\"submit\""
		.$aspect
		." name=\"$name\"  id=\"$name\" value=\"$value\""
		.($title ? " title='$title'" : '')
		.">"
		.($icon ? set_icon($icon) : '')
		."<span>$value</span>"
		."</button>\n";
	if ($echo)
		echo $submit_str;
	else
		return $submit_str;
}

function submit_center($name, $value, $echo=true, $title=false, $async=false, $icon=false) {
	if ($echo)
		echo "<div class='form-actions' style='justify-content:center;'>";
	submit($name, $value, $echo, $title, $async, $icon);
	if ($echo)
		echo '</div>';
}

function submit_center_first($name, $value, $title=false, $async=false, $icon=false) {
	echo "<div class='form-actions' style='justify-content:center;'>";
	submit($name, $value, true, $title, $async, $icon);
}

function submit_center_last($name, $value, $title=false, $async=false, $icon=false) {
	submit($name, $value, true, $title, $async, $icon);
	echo '</div>';
}
/*
	For following controls:
	'both' - use both Ctrl-Enter and Escape hotkeys 
	'upgrade' - use Ctrl-Enter with progress ajax indicator and Escape hotkeys. Nonajax request for OK option is performed.
	'cancel' - apply to 'RESET' button
*/
function submit_add_or_update($add=true, $title=false, $async=false, $clone=false) {
	$cancel = $async;

	if ($async === 'both') {
		$async = 'default';
		$cancel = 'cancel';
	}
	elseif ($async === 'upgrade') {
		$async = 'default nonajax process';
		$cancel = 'cancel';
	}
	elseif ($async === 'default')
		$cancel = true;
	elseif ($async === 'cancel')
		$async = true;
	
	if ($add)
		submit('ADD_ITEM', _('Add new'), true, $title, $async);
	else {
		submit('UPDATE_ITEM', _('Update'), true, _('Submit changes'), $async);
		if ($clone)
			submit('CLONE', _('Clone'), true, _('Edit new record with current data'), $async);
		submit('RESET', _('Cancel'), true, _('Cancel edition'), $cancel);
	}
}

function submit_add_or_update_center($add=true, $title=false, $async=false, $clone=false) {
	echo "<div class='form-actions' style='justify-content:center;'>";
	submit_add_or_update($add, $title, $async, $clone);
	echo '</div>';
}

function submit_add_or_update_row($add=true, $right=true, $extra="", $title=false, $async=false, $clone = false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-actions' ".$extra.">";
		submit_add_or_update($add, $title, $async, $clone);
		echo "</div>\n";
		return;
	}

	echo '<tr>';
	if ($right)
		echo "<td>&nbsp;</td>\n";
	echo "<td ".$extra.">";
	submit_add_or_update($add, $title, $async, $clone);
	echo "</td></tr>\n";
}

function submit_cells($name, $value, $extra="", $title=false, $async=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='filter-submit' ".$extra.">";
		submit($name, $value, true, $title, $async);
		echo "</div>\n";
		return;
	}
	echo "<td ".$extra.">";
	submit($name, $value, true, $title, $async);
	echo "</td>\n";
}

function submit_row($name, $value, $right=true, $extra="", $title=false, $async=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-actions'>";
		submit($name, $value, true, $title, $async);
		echo "</div>\n";
		return;
	}

	echo '<tr>';
	if ($right)
		echo "<td>&nbsp;</td>\n";
	submit_cells($name, $value, $extra, $title, $async);
	echo "</tr>\n";
}

function submit_return($name, $value, $title=false) {
	if (@$_REQUEST['popup'])
		submit($name, $value, true, $title, 'selector');
}

function submit_js_confirm($name, $msg, $set = true) {
	global $Ajax;
	$js = "_validate.$name=".($set ? "function(){ return confirm('"
			.strtr($msg, array("\n"=>'\\n')) . "');};"
			: 'null;');
	if (in_ajax())
		$Ajax->addScript(true, $js);
	else
		add_js_source($js);
}

//-----------------------------------------------------------------------------------

function set_icon($icon, $title=false) {
	$icon = trim((string)$icon);
	if ($icon === '')
		return '';

	$icon_name = '';
	$decorative_classes = array();
	$tokens = preg_split('/\s+/', $icon);
	foreach ($tokens as $token) {
		if ($token === '')
			continue;
		if (strpos($token, 'btn_') === 0 || strpos($token, 'nerp-') === 0) {
			$decorative_classes[] = $token;
			continue;
		}
		if ($icon_name === '') {
			$icon_name = $token;
			continue;
		}
		$decorative_classes[] = $token;
	}

	if ($icon_name === '')
		$icon_name = 'chevron-right';

	if (function_exists('theme_icon'))
		return theme_icon($icon_name, implode(' ', $decorative_classes), $title ? $title : '');

	if (function_exists('default_theme_icon'))
		return default_theme_icon($icon_name, implode(' ', $decorative_classes), $title ? $title : '');

	return "<span class='".htmlspecialchars($icon_name, ENT_QUOTES, 'UTF-8')."'".($title ? " title='".htmlspecialchars($title, ENT_QUOTES, 'UTF-8')."'" : '')."></span>";
}

function button($name, $value, $title=false, $icon=false,  $aspect='') {
	// php silently changes dots,spaces,'[' and characters 128-159
	// to underscore in POST names, to maintain compatibility with register_globals
	$rel = '';
	if ($aspect == 'selector') {
		$rel = " rel='$value'";
		$value = _('Select');
	}
	if (user_graphic_links() && $icon) {
		if ($value == _('Delete')) // Helper during implementation
			$icon = empty($icon) ? ICON_DELETE : $icon;
		return "<button type='submit' class='editbutton' name='"
			.html_specials_encode(strtr($name, array('.'=>'=2E', '='=>'=3D',// ' '=>'=20','['=>'=5B'
			)))
			."' value='1'" . ($title ? " title='$title'":" title='$value'")
			. ($aspect ? " aspect='$aspect'" : '')
			. $rel
			." >".set_icon($icon)."</button>\n";
	}
	else
		return "<input type='submit' class='editbutton' name='"
			.html_specials_encode(strtr($name, array('.'=>'=2E', '='=>'=3D',// ' '=>'=20','['=>'=5B'
			)))
			."' value='$value'"
			.($title ? " title='$title'":'')
			. ($aspect ? " aspect='$aspect'" : '')
			. $rel
			." >\n";
}

function button_cell($name, $value, $title=false, $icon=false, $aspect='') {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-value form-action-cell'>";
		echo button($name, $value, $title, $icon, $aspect);
		echo "</div>";
		return;
	}

	echo "<td align='center'>";
	echo "<div class='button-cell'>";
	echo button($name, $value, $title, $icon, $aspect);
	echo "</div>";
	echo "</td>";
}

/**
 * Row Delete button for a table cell that holds more than one control: the red bin of delete_button_cell(),
 * or the word Delete for users without graphic links.
 *
 * @param string $name    control name
 * @param string $title   tooltip and name for screen readers, Delete when empty
 * @param string $confirm question asked before the form is sent, no question when empty
 * @param bool   $async   false sends the whole page instead of an ajax request
 * @param string $value   posted value
 * @return string button markup
 */
function delete_button($name, $title='', $confirm='', $async=true, $value='1') {
	$title = html_specials_encode($title === '' ? _('Delete') : $title);
	$onclick = $confirm === '' ? '' : ' onclick="return confirm('.html_specials_encode(json_encode($confirm)).');"';

	return '<span class="button-cell"><button type="submit" class="'.($async ? 'editbutton' : 'inputsubmit').' delete"'
		.' name="'.html_specials_encode($name).'" value="'.html_specials_encode($value).'"'
		.' title="'.$title.'" aria-label="'.$title.'"'.$onclick.'>'
		.(user_graphic_links() ? set_icon(ICON_DELETE) : _('Delete'))."</button></span>\n";
}

function delete_button_cell($name, $value, $title=false) {
	button_cell($name, $value, $title, ICON_DELETE);
}

function edit_button_cell($name, $value, $title=false) {
	button_cell($name, $value, $title, ICON_EDIT2);
}

function select_button_cell($name, $value, $title=false) {
	button_cell($name, $value, $title, ICON_ADD, 'selector');
}

//-----------------------------------------------------------------------------------

function check_value($name) {
	if (is_array($name)) {
		$ret = array();
		foreach($name as $key)
			$ret[$key] = check_value($key);
		return $ret;
	}
	else
		return (empty($_POST[$name]) ? 0 : 1);
}

function checkbox($label, $name, $value=null, $submit_on_change=false, $title=false) {
	global $Ajax;

	$str = '';	

	if ($label)
		$str .= $label . '  ';
	if ($submit_on_change !== false) {
		if ($submit_on_change === true)
			$submit_on_change = "JsHttpRequest.request(\"_{$name}_update\", this.form);";
	}
	if ($value === null)
		$value = get_post($name, 0);

	$str .= "<input"
		.($value == 1 ? ' checked':'')
		." type='checkbox' name='$name' value='1'"
		.($submit_on_change ? " onclick='$submit_on_change'" : '')
		.($title ? " title='$title'" : '')
		." >\n";

	$Ajax->addUpdate($name, $name, $value);
	return $str;
}

function check($label, $name, $value=null, $submit_on_change=false, $title=false) {
	echo checkbox($label, $name, $value, $submit_on_change, $title);
}

function check_cells($label, $name, $value=null, $submit_on_change=false, $title=false, $params='') {
	if (ui_current_table_mode() != 'table') {
		echo "<label class='filter-check' ".$params.">";
		echo check(null, $name, $value, $submit_on_change, $title);
		if ($label != null)
			echo " ".$label;
		echo "</label>\n";
		return;
	}
	if ($label != null)
		echo "<td>".form_field_label($label, $name)."</td>\n";
	echo "<td ".$params.">";
	echo check(null, $name, $value, $submit_on_change, $title);
	echo '</td>';
}

function check_row($label, $name, $value=null, $submit_on_change=false, $title=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group inline form-check-row'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<span class='form-control-wrap'>";
		echo checkbox(null, $name, $value, $submit_on_change, $title);
		echo "</span></div>\n";
		return;
	}

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	echo check_cells(NULL, $name, $value, $submit_on_change, $title);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------

function radio($label, $name, $value, $selected=null, $submit_on_change=false) {
	if (!isset($selected))
		$selected = get_post($name) === (string)$value;

	if ($submit_on_change === true)
		$submit_on_change = "JsHttpRequest.request(\"_{$name}_update\", this.form);";

	return "<input type='radio' name=$name value='$value' ".($selected ? 'checked' : '')
		.($submit_on_change ? " onclick='$submit_on_change'" : '')
		.">".($label ? $label : '');
}

//-----------------------------------------------------------------------------------

function labelheader_cell($label, $params='') {
	if (ui_current_table_mode() == 'table')
		echo "<td class='tableheader' ".$params.">".$label."</td>\n";
	else
		echo "<span class='table-header-cell' ".$params.">".$label."</span>\n";
}

function label_cell($label, $params='', $id=null) {
	global $Ajax;

	if(isset($id)) {
		$params .= " id='".$id."'";
		$Ajax->addUpdate($id, $id, $label);
	}
	if (ui_current_table_mode() == 'table')
		echo "<td ".$params.">".$label."</td>\n";
	else
		echo "<div class='form-value' ".$params.">".$label."</div>\n";

	return $label;
}

function email_cell($label, $params='', $id=null) {
	label_cell("<a href='mailto:".$label."'>".$label."</a>", $params, $id);
}

function amount_decimal_cell($label, $params="", $id=null) {
	$dec = 0;
	label_cell(price_decimal_format($label, $dec), "nowrap align=right ".$params, $id);
}

function amount_cell($label, $bold=false, $params="", $id=null) {
	if ($bold)
		label_cell("<b>".price_format($label)."</b>", "nowrap align=right ".$params, $id);
	else
		label_cell(price_format($label), "nowrap align=right ".$params, $id);
}

//JAM  Allow entered unit prices to be fractional
function unit_amount_cell($label, $bold=false, $params='', $id=null) {
	if ($bold)
		label_cell("<b>".unit_price_format($label)."</b>", "nowrap align=right ".$params, $id);
	else
		label_cell(unit_price_format($label), "nowrap align=right ".$params, $id);
}


function percent_cell($label, $bold=false, $id=null) {
	if ($bold)
		label_cell("<b>".percent_format($label)."</b>", "nowrap align=right", $id);
	else
		label_cell(percent_format($label), "nowrap align=right", $id);
}

function qty_cell($label, $bold=false, $dec=null, $id=null) {
	if (!isset($dec))
		$dec = get_qty_dec();
	if ($bold)
		label_cell("<b>".number_format2($label, $dec)."</b>", "nowrap align=right", $id);
	else
		label_cell(number_format2($label, $dec), "nowrap align=right", $id);
}

function label_cells($label, $value, $params="", $params2="", $id=null) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group inline'>";
		if ($label != null)
			echo "<label class='form-label' ".$params.">".$label."</label>\n";
		echo "<div class='form-control-wrap' ".$params2.">".$value."</div>\n";
		echo "</div>\n";
		return;
	}

	if ($label != null)
		echo "<td ".$params.">".$label."</td>\n";
	label_cell($value, $params2, $id);
}

function label_row($label, $value, $params="", $params2="", $leftfill=0, $id=null) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group readonly'>";
		echo "<label class='form-label'>".$label."</label>";
		echo "<span class='form-readonly'>".$value."</span>";
		echo "</div>\n";
		return;
	}

	echo "<tr>";
	if ($params == "") {
		echo "<td class='label'>".$label."</td>";
		$label = null;
	}	
	label_cells($label, $value, $params, $params2, $id);
	if ($leftfill!=0)
		echo "<td colspan=".$leftfill."></td>";
	echo "</tr>\n";
}

function text_input($name, $value=null, $size='', $max='', $title='', $params='') {
	if ($value === null)
		$value = get_post($name);

	return "<input ".$params." type='text' name='".$name."' size='".$size."' maxlength='".$max."' value='".$value."'".($title ? " title='".$title."'" : '').">";
}

/** Associate a visible label with its named control when the form is rendered or refreshed. */
function form_field_label($label, $name, $params='') {
	if ($label === null || $label === '')
		return '';

	return "<label data-label-field='".html_attribute_escape($name)."' ".$params.">".$label."</label>";
}

/**
 * Determine whether a post label is plain text and can be rendered inside an input affix.
 *
 * @param string $post_label
 * @return bool
 */
function post_label_is_inline_text($post_label) {
	if ($post_label === null || $post_label === '')
		return false;

	return strpos($post_label, '<') === false;
}

/**
 * Wrap input HTML with an inline suffix when the post label is plain text.
 *
 * @param string $input_html
 * @param string $post_label
 * @param string $label_id
 * @return string
 */
function input_with_post_label($input_html, $post_label = '', $label_id = '') {
	if ($post_label === null || $post_label === '')
		return $input_html;

	if (!post_label_is_inline_text($post_label))
		return $input_html.' '.$post_label;

	$id_attribute = $label_id ? " id='".$label_id."'" : '';
	return "<span class='form-input-affix'>"
		.$input_html
		."<span class='form-post-label form-post-label-inside'".$id_attribute.">".$post_label."</span>"
		."</span>";
}

//-----------------------------------------------------------------------------------

function text_cells($label, $name, $value=null, $size='', $max='', $title=false, $labparams='', $post_label='', $inparams='') {
	global $Ajax;

	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group inline'>";
		if ($label != null)
			echo "<label class='form-label' for='".$name."' ".$labparams.">".$label."</label>\n";
		echo "<div class='form-control-wrap'>";
		echo input_with_post_label(text_input($name, $value, $size, $max, $title, trim($inparams." id='".$name."'")), $post_label);
		echo "</div>\n";
		echo "</div>\n";
		$Ajax->addUpdate($name, $name, $value);
		return;
	}

	default_focus($name);
	if ($label != null)
		label_cell(form_field_label($label, $name), $labparams);
	echo '<td>';

	echo input_with_post_label(text_input($name, $value, $size, $max, $title, $inparams), $post_label);

	echo "</td>\n";
	$Ajax->addUpdate($name, $name, $value);
}

function text_cells_ex($label, $name, $size, $max=null, $init=null, $title=null, $labparams=null, $post_label=null, $submit_on_change=false) {
	global $Ajax;

	default_focus($name);
	if (!isset($_POST[$name]) || $_POST[$name] == '') {
		if ($init)
			$_POST[$name] = $init;
		else
			$_POST[$name] = '';
	}

	if (!isset($max))
		$max = $size;

	if (ui_current_table_mode() != 'table') {
		echo "<div class='filter-field'>\n";
		if ($label != null)
			echo form_field_label($label, $name, "class='filter-label'")."\n";
		$placeholder_attr = ($label != null) ? " placeholder=\"" . htmlspecialchars(trim($label), ENT_QUOTES) . "\"" : '';
		$class = $submit_on_change ? 'class="searchbox"' : '';
		echo input_with_post_label("<input $class type=\"text\" name=\"$name\" size=\"$size\" maxlength=\"$max\" value=\"" . $_POST[$name]. "\"".$placeholder_attr.($title ? " title='$title'": '')." >", $post_label);
		echo "</div>\n";
		$Ajax->addUpdate($name, $name, $_POST[$name]);
		return;
	}

	if ($label != null)
		label_cell(form_field_label($label, $name), $labparams);

	echo '<td>';
	$class = $submit_on_change ? 'class="searchbox"' : '';
	echo input_with_post_label("<input $class type=\"text\" name=\"$name\" size=\"$size\" maxlength=\"$max\" value=\"" . $_POST[$name]. "\"".($title ? " title='$title'": '')." >", $post_label);

	echo "</td>\n";
	$Ajax->addUpdate($name, $name, $_POST[$name]);
}

function text_row($label, $name, $value, $size, $max, $title=null, $params='', $post_label='') {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo "<label class='form-label' for='".$name."'>".$label."</label>";
		echo input_with_post_label(text_input($name, $value, $size, $max, $title, trim($params." id='".$name."'")), $post_label);
		echo "</div>\n";
		return;
	}

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	text_cells(null, $name, $value, $size, $max, $title, $params, $post_label);

	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------

function text_row_ex($label, $name, $size, $max=null, $title=null, $value=null, $params=null, $post_label=null) {
	if (ui_current_table_mode() != 'table') {
		global $Ajax;
		default_focus($name);
		if (!isset($_POST[$name]) || $_POST[$name] == '') {
			if ($value)
				$_POST[$name] = $value;
			else
				$_POST[$name] = '';
		}
		if (!isset($max))
			$max = $size;
		echo "<div class='form-group'>";
		echo "<label class='form-label' for='".$name."'>".$label."</label>";
		echo input_with_post_label("<input type='text' name='".$name."' id='".$name."' size='".$size."' maxlength='".$max."' value='".$_POST[$name]."'".(  $title ? " title='$title'": '')." >", $post_label);
		echo "</div>\n";
		$Ajax->addUpdate($name, $name, $_POST[$name]);
		return;
	}

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	text_cells_ex(null, $name, $size, $max, $value, $title, $params, $post_label);

	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------

function email_row($label, $name, $value, $size, $max, $title=null, $params='', $post_label='') {
	if (get_post($name)) 
		$label = "<a href='Mailto:".$_POST[$name]."'>".$label."</a>";
	text_row($label, $name, $value, $size, $max, $title, $params, $post_label);
}

function email_row_ex($label, $name, $size, $max=null, $title=null, $value=null, $params=null, $post_label=null) {
	if (get_post($name)) 
		$label = "<a href='Mailto:".$_POST[$name]."'>".$label."</a>";
	text_row_ex($label, $name, $size, $max, $title, $value, $params, $post_label);
}

function link_row($label, $name, $value, $size, $max, $title=null, $params='', $post_label='') {
	$val = get_post($name);
	if ($val) {
		if (strpos($val,'http://')===false)
			$val = 'http://'.$val;
		$label = "<a href='$val' target='_blank'>".$label."</a>";
	}
	text_row($label, $name, $value, $size, $max, $title, $params, $post_label);
}

function link_row_ex($label, $name, $size, $max=null, $title=null, $value=null, $params=null, $post_label=null) {
	$val = get_post($name);
	if ($val) {
		if (strpos($val,'http://')===false)
			$val = 'http://'.$val;
		$label = "<a href='$val' target='_blank'>".$label."</a>";
	}
	text_row_ex($label, $name, $size, $max, $title, $value, $params, $post_label);
}

//-----------------------------------------------------------------------------------

function date_cells($label, $name, $title=null, $check=null, $inc_days=0, $inc_months=0, $inc_years=0, $params=null, $submit_on_change=false) {
	global $path_to_root, $Ajax;

	if (ui_current_table_mode() != 'table') {
		if (!isset($_POST[$name]) || $_POST[$name] == '') {
			if ($inc_years == 1001)
				$_POST[$name] = null;
			else {
				$dd = Today();
				if ($inc_days != 0)
					$dd = add_days($dd, $inc_days);
				if ($inc_months != 0)
					$dd = add_months($dd, $inc_months);
				if ($inc_years != 0)
					$dd = add_years($dd, $inc_years);
				$_POST[$name] = $dd;
			}
		}
		if (user_use_date_picker()) {
			$date_icon = "<a tabindex='-1' href=\"javascript:date_picker(document.getElementsByName('$name')[0]);\">"
				. default_theme_icon('calendar')."</a>\n";
		} else
			$date_icon = '';
		echo "<div class='filter-field'>\n";
		if ($label != null)
			echo "<label class='filter-label' for='".$name."'>".$label."</label>\n";
		echo "<div class='form-control-wrap date'>";
		if ($label != null)
			echo "<span class='filter-date-label'>".$label."</span>";
		$class = $submit_on_change ? 'date active' : 'date';
		$aspect = $check ? 'aspect="cdate"' : '';
		if ($check && (get_post($name) != Today()))
			$aspect .= ' style="color:#FF0000"';
		default_focus($name);
		$size = (user_date_format()>3)?11:10;
		echo "<input type=\"text\" id=\"$name\" name=\"$name\" class=\"$class\" $aspect size=\"$size\" maxlength=\"12\" value=\"".$_POST[$name]."\"".($title ? " title='$title'": '')." > $date_icon";
		echo "</div></div>\n";
		$Ajax->addUpdate($name, $name, $_POST[$name]);
		return;
	}

	if (!isset($_POST[$name]) || $_POST[$name] == '') {
		if ($inc_years == 1001)
			$_POST[$name] = null;
		else {
			$dd = Today();
			if ($inc_days != 0)
				$dd = add_days($dd, $inc_days);
			if ($inc_months != 0)
				$dd = add_months($dd, $inc_months);
			if ($inc_years != 0)
				$dd = add_years($dd, $inc_years);
			$_POST[$name] = $dd;
		}
	}
	if (user_use_date_picker()) {
		$post_label = "<a tabindex='-1' href=\"javascript:date_picker(document.getElementsByName('$name')[0]);\">"
		. default_theme_icon('calendar')."</a>\n";
	}	
	else
		$post_label = '';

	if ($label != null)
		label_cell(form_field_label($label, $name), $params);

	echo "<td><div class='date_box'>";
	
	$class = $submit_on_change ? 'date active' : 'date';

	$aspect = $check ? 'aspect="cdate"' : '';
	if ($check && (get_post($name) != Today()))
		$aspect .= ' style="color:#FF0000"';

	default_focus($name);
	$size = (user_date_format()>3)?11:10; 
	echo "<input type=\"text\" name=\"$name\" class=\"$class\" $aspect size=\"$size\" maxlength=\"12\" value=\"".$_POST[$name]. "\"".($title ? " title='$title'": '')." > $post_label";
	echo "</div></td>\n";
	$Ajax->addUpdate($name, $name, $_POST[$name]);
}

function date_row($label, $name, $title=null, $check=null, $inc_days=0, $inc_months=0, $inc_years=0, $params=null, $submit_on_change=false) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group date'>";
		date_cells($label, $name, $title, $check, $inc_days, $inc_months, $inc_years, $params, $submit_on_change);
		echo "</div>\n";
		return;
	}

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	date_cells(null, $name, $title, $check, $inc_days, $inc_months, 
		$inc_years, $params, $submit_on_change);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------

/**
 * A password entry row. The field sets no maximum length: a browser cuts a longer pasted text without a word, so the
 * user would save another password than the one they keep. The page refuses what it cannot store.
 *
 * @param string $label Label
 * @param string $name  Field name
 * @param string $value Initial value
 * @return void
 */
function password_row($label, $name, $value) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group'>";
		echo "<label class='form-label' for='".$name."'>".$label."</label>";
		echo "<input type='password' id='".$name."' name='".$name."' size='32' value='".$value."'>";
		echo "</div>\n";
		return;
	}

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	label_cell("<input type='password' name='".$name."' size=32 value='".$value."' >");
	echo "</tr>\n";
}	

//-----------------------------------------------------------------------------------

function file_cells($label, $name, $id='') {
	if ($id != '')
		$id = "id='".$id."'";
	label_cells($label, "<input type='file' name='".$name."' ".$id." >");
}		
function file_row($label, $name, $id = '') {
	if (ui_current_table_mode() != 'table') {
		if ($id != '')
			$id = "id='".$id."'";
		echo "<div class='form-group'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<input type='file' name='".$name."' ".$id." >";
		echo "</div>\n";
		return;
	}

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	file_cells(null, $name, $id);
	echo "</tr>\n";
}	

/*-----------------------------------------------------------------------------------

 Reference number input.

 Optional  $context array contains transaction data used in number parsing:
	'data' - data used for month/year codes
	'location' - location code
	'customer' - debtor_no
	'supplier' - supplier id
	'branch' - branch_code
*/
function ref_cells($label, $name, $title=null, $init=null, $params=null, $submit_on_change=false, $type=null, $context=null) {
	global $Ajax, $Refs;

	if (isset($type)) {
		if (empty($_POST[$name.'_list'])) // restore refline id
			$_POST[$name.'_list'] = $Refs->reflines->find_refline_id(empty($_POST[$name]) ? $init : $_POST[$name], $type);

		if (empty($_POST[$name])) {// initialization
			if (isset($init))
				$_POST[$name] = $init;
			else
				$_POST[$name] = $Refs->get_next($type, $_POST[$name.'_list'], $context);
			
			$Ajax->addUpdate(true, $name, $_POST[$name]);
		}

		if (check_ui_refresh($name)) { // call context changed
			$_POST[$name] = $Refs->normalize($_POST[$name], $type, $context, $_POST[$name.'_list']);
			$Ajax->addUpdate(true, $name, $_POST[$name]);
		}

		if ($Refs->reflines->count($type)>1) {
			if (list_updated($name.'_list')) {
				$_POST[$name] = $Refs->get_next($type, $_POST[$name.'_list'], $context);
				$Ajax->addUpdate(true, $name, $_POST[$name]);
			}
			$list = refline_list($name.'_list', $type);
		}
		else
			$list = '';

		if (isset($label))
			label_cell(form_field_label($label, $name), $params);

		label_cell($list."<input name='".$name."' ".(check_edit_access($name) ? '' : 'disabled ')."value='".@$_POST[$name]."' size=16 maxlength=35>");
	}
	else // just wildcard ref field (e.g. for global inquires)
		text_cells_ex($label, $name, 16, 35, $init, $title, $params, null, $submit_on_change);
}

//-----------------------------------------------------------------------------------

function ref_row($label, $name, $title=null, $init=null, $submit_on_change=false, $type=null, $context=null) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group reference-row'>";
		echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		ref_cells(null, $name, $title, $init, null, $submit_on_change, $type, $context);
		echo "</div></div>\n";
		return;
	}

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	ref_cells(null, $name, $title, $init, null, $submit_on_change, $type, $context);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------

function percent_row($label, $name, $init=null) {

	if (!isset($_POST[$name]) || $_POST[$name]=='')
		$_POST[$name] = $init == null ? '' : $init;

	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group percent'>";
		echo "<label class='form-label' for='".$name."'>".$label."</label>";
		echo "<div class='form-control-wrap'>";
		echo input_with_post_label("<input class='amount' type='text' id='".$name."' name='".$name."' size='7' maxlength='12' dec='".user_percent_dec()."' value='".$_POST[$name]."'>", '%');
		echo "</div></div>\n";
		return;
	}

	small_amount_row($label, $name, $_POST[$name], null, '%', user_percent_dec());
}

function amount_cells_ex($label, $name, $size, $max=null, $init=null, $params=null, $post_label=null, $dec=null, $field_label=null, $exact=null) {
	global $Ajax;

	if (!isset($dec))
		$dec = user_price_dec();
	if (!isset($_POST[$name]) || $_POST[$name] == '') {
		if ($init !== null)
			$_POST[$name] = $init;
		else
			$_POST[$name] = '';
	}
	$accessible_name = $field_label === null ? '' : " aria-label='".html_attribute_escape($field_label)."'";
	// An exact field is not rounded in the browser, so that the page can refuse a quantity with too many decimals.
	if ($exact !== null) {
		$accessible_name .= " data-exact='".($exact ? '1' : '')."'";
		$Ajax->addAssign($name, $name, 'data-exact', $exact ? '1' : '');
	}

	if (ui_current_table_mode() != 'table') {
		if ($label != null) {
			if ($params == null)
				$params = "class='form-label'";
			echo "<label for='".$name."' ".$params.">".$label."</label>";
		}
		echo "<div class='form-control-wrap amount'>";
		echo input_with_post_label("<input class='amount' type=\"text\" id=\"$name\" name=\"$name\" size=\"$size\" maxlength=\"$max\" dec=\"$dec\" value=\"" . $_POST[$name]. "\"$accessible_name>", $post_label, '_'.$name.'_label');
		if ($post_label && post_label_is_inline_text($post_label))
			$Ajax->addUpdate($name, '_'.$name.'_label', $post_label);
		echo "</div>\n";
		$Ajax->addUpdate($name, $name, $_POST[$name]);
		$Ajax->addAssign($name, $name, 'dec', $dec);
		return;
	}

	if ($label != null) {
		if ($params == null)
			$params = "class='label'";
		label_cell(form_field_label($label, $name), $params);
	}
	if (!isset($max))
		$max = $size;

	if ($label != null)
		echo "<td>";
	else
		echo "<td align='right'>";

	echo input_with_post_label("<input class='amount' type=\"text\" name=\"$name\" size=\"$size\" maxlength=\"$max\" dec=\"$dec\" value=\"" . $_POST[$name]. "\"$accessible_name>", $post_label, '_'.$name.'_label');

	if ($post_label && post_label_is_inline_text($post_label))
		$Ajax->addUpdate($name, '_'.$name.'_label', $post_label);
	echo "</td>\n";
	$Ajax->addUpdate($name, $name, $_POST[$name]);
	$Ajax->addAssign($name, $name, 'dec', $dec);
}


//-----------------------------------------------------------------------------------

function amount_cells($label, $name, $init=null, $params=null, $post_label=null, $dec=null, $field_label=null) {
	if (ui_current_table_mode() != 'table') {
		if ($label != null)
			echo "<label class='form-label' for='".$name."'>".$label."</label>";
		echo "<div class='form-control-wrap amount'>";
		amount_cells_ex(null, $name, 15, 15, $init, $params, $post_label, $dec, $field_label);
		echo "</div>\n";
		return;
	}

	amount_cells_ex($label, $name, 15, 15, $init, $params, $post_label, $dec, $field_label);
}

//JAM  Allow entered unit prices to be fractional
function unit_amount_cells($label, $name, $init=null, $params=null, $post_label=null, $dec=null) {
	if (!isset($dec))
		$dec = user_price_dec()+2;

	amount_cells_ex($label, $name, 15, 15, $init, $params, $post_label, $dec+2);
}

function amount_row($label, $name, $init=null, $params=null, $post_label=null, $dec=null) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group amount'>";
		amount_cells($label, $name, $init, $params, $post_label, $dec);
		echo "</div>\n";
		return;
	}

	echo "<tr>";
	amount_cells($label, $name, $init, $params, $post_label, $dec);
	echo "</tr>\n";
}

function small_amount_row($label, $name, $init=null, $params=null, $post_label=null, $dec=null) {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group amount'>";
		if ($label != null)
			echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap amount'>";
		small_amount_cells(null, $name, $init, $params, $post_label, $dec);
		echo "</div></div>\n";
		return;
	}

	echo "<tr>";
	small_amount_cells($label, $name, $init, $params, $post_label, $dec);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------

function qty_cells($label, $name, $init=null, $params=null, $post_label=null, $dec=null, $field_label=null, $exact=null) {
	if (!isset($dec))
		$dec = user_qty_dec();

	amount_cells_ex($label, $name, 15, 15, $init, $params, $post_label, $dec, $field_label, $exact);
}

function qty_row($label, $name, $init=null, $params=null, $post_label=null, $dec=null) {
	if (!isset($dec))
		$dec = user_qty_dec();

	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group qty'>";
		amount_cells($label, $name, $init, $params, $post_label, $dec);
		echo "</div>\n";
		return;
	}

	echo "<tr>";
	amount_cells($label, $name, $init, $params, $post_label, $dec);
	echo "</tr>\n";
}

function small_qty_row($label, $name, $init=null, $params=null, $post_label=null, $dec=null) {
	if (!isset($dec))
		$dec = user_qty_dec();

	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group qty'>";
		if ($label != null)
			echo form_field_label($label, $name, "class='form-label'");
		echo "<div class='form-control-wrap'>";
		small_amount_cells(null, $name, $init, $params, $post_label, $dec);
		echo "</div></div>\n";
		return;
	}

	echo "<tr>";
	small_amount_cells($label, $name, $init, $params, $post_label, $dec);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------

function small_amount_cells($label, $name, $init=null, $params=null, $post_label=null, $dec=null, $field_label=null) {
	amount_cells_ex($label, $name, 7, 12, $init, $params, $post_label, $dec, $field_label);
}

//-----------------------------------------------------------------------------------

function small_qty_cells($label, $name, $init=null, $params=null, $post_label=null, $dec=null, $field_label=null, $exact=null) {
	if (!isset($dec))
		$dec = user_qty_dec();
	amount_cells_ex($label, $name, 7, 12, $init, $params, $post_label, $dec, $field_label, $exact);
}

//-----------------------------------------------------------------------------------

function textarea_cells($label, $name, $value, $cols, $rows, $max=255, $title=null, $params='') {
	global $Ajax;

	default_focus($name);
	if ($label != null)
		echo "<td $params>".form_field_label($label, $name)."</td>\n";
	if ($value == null)
		$value = (!isset($_POST[$name]) ? "" : $_POST[$name]);
	echo "<td><textarea name='$name' cols='$cols' rows='$rows'"
	.($title ? " title='$title'" : '')
	.($max ? " maxlength=$max" : '')
	.">$value</textarea></td>\n";
	$Ajax->addUpdate($name, $name, $value);
}

function textarea_row($label, $name, $value, $cols, $rows, $max=255, $title=null, $params='') {
	if (ui_current_table_mode() != 'table') {
		echo "<div class='form-group textarea'>";
		echo "<label class='form-label' for='".$name."'>".$label."</label>";
		if ($value == null)
			$value = (!isset($_POST[$name]) ? "" : $_POST[$name]);
		echo "<textarea id='".$name."' name='".$name."' cols='".$cols."' rows='".$rows."'"
			.($title ? " title='".$title."'" : '')
			.($max ? " maxlength=".$max : '')
			.">".$value."</textarea>";
		echo "</div>\n";
		return;
	}

	echo "<tr><td class='label'>".form_field_label($label, $name)."</td>";
	textarea_cells(null, $name, $value, $cols, $rows, $max, $title, $params);
	echo "</tr>\n";
}

//-----------------------------------------------------------------------------------
//
//	When show_inactive page option is set 
//  displays value of inactive field as checkbox cell.
//  Also updates database record after status change.
//
function inactive_control_cell($id, $value, $table, $key) {
	global	$Ajax;

	$name = 'Inactive'.$id;
	$value = $value ? 1 : 0;

	if (check_value('show_inactive')) {
		if (isset($_POST['LInact'][$id]) && (get_post('_Inactive'.$id.'_update') || get_post('Update')) && (check_value('Inactive'.$id) != $value)) {
			update_record_status($id, !$value, $table, $key);
		}
		echo '<td align="center">'. checkbox(null, $name, $value, true, '').hidden("LInact[$id]", $value, false) . '</td>';	
	}
}
//
//	Displays controls for optional display of inactive records
//
function inactive_control_row($th) {
	echo  "<tr><td colspan=".(count($th)).">"
		."<div style='float:left;'>"
		. checkbox(null, 'show_inactive', null, true). _('Show also Inactive')
		."</div><div style='float:right;'>"
		. submit('Update', _('Update'), false, '', null)
		."</div></td></tr>";
}
//
//	Inserts additional column header when display of inactive records is on.
//
function inactive_control_column(&$th) {
	global $Ajax;
	
	if (check_value('show_inactive')) 
		array_insert($th, count($th)-2 , _('Inactive'));
	if (get_post('_show_inactive_update'))
		$Ajax->activate('_page_body');
}

function customer_credit_row($customer, $credit, $parms='') {
	global $path_to_root;
	
	label_row( _('Current Credit:'),
		"<a target='_blank' " . ($credit<0 ? 'class="redfg"' : '')
		."href='$path_to_root/sales/inquiry/customer_inquiry.php?customer_id=".$customer."'"
		." onclick=\"javascript:openWindow(this.href,this.target); return false;\" >"
		. price_format($credit)
		."</a>", $parms);
}

function supplier_credit_row($supplier, $credit, $parms='') {
	global $path_to_root;
	
	label_row( _("Current Credit:"),
		"<a target='_blank' " . ($credit<0 ? 'class="redfg"' : '')
		."href='$path_to_root/purchasing/inquiry/supplier_inquiry.php?supplier_id=".$supplier."'"
		." onclick=\"javascript:openWindow(this.href,this.target); return false;\" >"
		. price_format($credit)
		."</a>", $parms);
}

function bank_balance_row($bank_acc, $parms='') {
	global $path_to_root;

	$to = add_days(Today(), 1);
	$bal = get_balance_before_for_bank_account($bank_acc, $to);
	label_row( _("Bank Balance:"),
		"<a target='_blank' " . ($bal<0 ? 'class="redfg"' : '')
		."href='$path_to_root/gl/inquiry/bank_inquiry.php?bank_account=".$bank_acc."'"
		." onclick=\"javascript:openWindow(this.href,this.target); return false;\" >&nbsp;"
		. price_format($bal)
		."</a>", $parms);
}

/**
 * Escape a value for use inside a quoted HTML attribute.
 *
 * @param string $value Raw attribute text
 * @return string Attribute-safe text
 */
function html_attribute_escape($value) {
	return htmlspecialchars((string)$value, ENT_QUOTES | ENT_SUBSTITUTE, 'UTF-8');
}

/**
 * Print a link. href, target and onclick are attribute-escaped here, so callers pass raw text;
 * the label is trusted markup.
 *
 * @param string $label Link markup
 * @param string $href Link target URL
 * @param string $target Window target
 * @param string $onclick JavaScript run on click
 * @return void
 */
function ahref($label, $href, $target='', $onclick='') {
	echo "<a href='".html_attribute_escape($href)."' target='".html_attribute_escape($target)
		."' onclick='".html_attribute_escape($onclick)."'>".$label."</a>";
}

/**
 * Print a link in a centred table cell. See ahref().
 *
 * @param string $label Link markup
 * @param string $href Link target URL
 * @param string $target Window target
 * @param string $onclick JavaScript run on click
 * @return void
 */
function ahref_cell($label, $href, $target='', $onclick='') {
	echo "<td align='center'>&nbsp;&nbsp;";
	ahref($label, $href, $target, $onclick);
	echo "&nbsp;&nbsp;</td>";
}

/**
 * Encode a value as a JavaScript string literal.
 *
 * Request and database text is stored HTML-entity encoded, so it is decoded first: otherwise the browser would
 * turn an entity such as &quot; back into a quote inside an event attribute before the script runs. The result
 * contains no quote, apostrophe, ampersand or angle bracket, but it must still be attribute-escaped (ahref() does).
 *
 * @param string $value Text, possibly HTML-entity encoded
 * @return string Double-quoted JavaScript string literal
 */
function javascript_string_literal($value) {
	$text = html_entity_decode((string)$value, ENT_QUOTES | ENT_HTML5, 'UTF-8');
	$literal = json_encode($text, JSON_HEX_TAG | JSON_HEX_APOS | JSON_HEX_QUOT | JSON_HEX_AMP
		| JSON_INVALID_UTF8_SUBSTITUTE);
	return $literal === false ? '""' : $literal;
}

/**
 * Return the opener field id that a popup search list fills in, or '' when the request carries no plain field id.
 *
 * Only letters, digits, '_', '-', '[' and ']' (field names such as stock_id or Items[0]) are accepted.
 *
 * @return string Field id from $_GET['client_id'], or ''
 */
function get_popup_client_id() {
	$client_id = isset($_GET['client_id']) && is_string($_GET['client_id']) ? $_GET['client_id'] : '';
	return preg_match('/^[A-Za-z0-9_\-\[\]]{1,100}$/', $client_id) ? $client_id : '';
}

/**
 * Build the onclick script that hands a popup selection back to the opener window.
 *
 * @param string $function Opener helper, 'selectComboItem' or 'setComboItem'
 * @param array $values Selected value, and for setComboItem its display text
 * @return string JavaScript call; ahref() attribute-escapes it
 */
function popup_select_callback($function, $values) {
	if (!in_array($function, array('selectComboItem', 'setComboItem'), true))
		return '';
	$arguments = array('window.opener.document', javascript_string_literal(get_popup_client_id()));
	foreach ($values as $value)
		$arguments[] = javascript_string_literal($value);
	return $function.'('.implode(', ', $arguments).')';
}
