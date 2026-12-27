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
 * DIM-ADV-002: effective Dimension hierarchy and portfolio rollups.
 *
 * Part 1 lists the hierarchy versions of one axis; an independent checker approves or rejects a proposed version. Part 2
 * proposes a new structure (a node move is a new version with an effective date). Part 3 shows the portfolio rollup, as posted
 * (every posting through the structure effective on its date) or with the current structure (which restates history). The page
 * owns no hierarchy logic: everything is decided by `tracking/includes/tracking_hierarchy.inc`. Nothing is inferred from
 * names, numbering or the HRM organization structure.
 */
$page_security = 'SA_DIMTRANSVIEW';
$path_to_root = '..';
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/includes/data_checks.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/tracking/tracking_values_db.inc');
include_once($path_to_root.'/tracking/includes/tracking_hierarchy.inc');

$js = '';
if (user_use_date_picker())
	$js .= get_js_date_picker();
$help_context = 'Dimension Hierarchy and Portfolio Rollups';
page(_('Tracking Hierarchy and Portfolio Rollups'), false, false, '', $js);

//-----------------------------------------------------------------------------------------------

/** Parse the proposal textarea: one `member parent` line per change (parent 0 = root, the word remove drops the member). */
function dimension_hier_page_changes($text, &$errors)
{
	$changes = array();
	foreach (dimension_change_lines($text, 2, 2, -1, $errors) as $parts)
		$changes[] = array('member' => $parts[0], 'parent' => strtolower($parts[1]) === 'remove' ? null : $parts[1]);
	return $changes;
}

/** One labelled selector inside the current table row. */
function dimension_hier_page_selector_cell($label, $name, $selected, $items, $options = null)
{
	echo "<td class='label'>".$label."</td>
<td>".array_selector($name, $selected, $items, $options)."</td>
";
}

/** Name of the parent in one version: a value, no parent, or not in the structure. */
function dimension_hier_page_parent_text($parent, $names)
{
	if ($parent === null)
		return _('Not in the structure');
	return $parent === 0 ? _('No parent') : htmlspecialchars(isset($names[$parent]) ? $names[$parent] : '#'.$parent);
}

/** List every link that a pending version changes, so that the checker decides what is really proposed. */
function dimension_hier_page_show_changes($version, $names)
{
	display_heading2(sprintf(_('Proposed changes of version #%d v%d'), $version['version_id'], $version['version_no']));
	$changes = dimension_hier_proposed_changes($version['version_id']);
	if ($changes === false) {
		display_error(_('The proposed changes could not be read. Do not approve this version.'));
		return;
	}
	if ($changes['policy_before'] !== null && $changes['policy_before'] !== $version['parent_policy'])
		display_note(_('The rule for parent postings changes too.'), 0, 1);
	if (!count($changes['members'])) {
		display_note(_('No parent link changes.'), 0, 1);
		return;
	}
	start_table(TABLESTYLE);
	table_header(array(dimension_term_value(), _('Parent now'), _('Proposed parent')));
	foreach ($changes['members'] as $member => $change) {
		start_row();
		label_cell(htmlspecialchars(isset($names[$member]) ? $names[$member] : '#'.$member));
		label_cell(dimension_hier_page_parent_text($change['left'], $names));
		label_cell(dimension_hier_page_parent_text($change['right'], $names));
		end_row();
	}
	end_table(1);
}

//-----------------------------------------------------------------------------------------------

if (dimension_hier_schema_ready() !== true) {
	display_error(_('The hierarchy tables are not installed. Upgrade the company database first.'));
	end_page();
	exit;
}

$axis = (int)get_post('axis', 1) === 2 ? 2 : 1;
if (list_updated('axis'))
	$Ajax->activate('_page_body'); // Every part of the page shows the chosen category.
if (!isset($_POST['TransFromDate']))
	$_POST['TransFromDate'] = begin_fiscalyear();
if (!isset($_POST['TransToDate']))
	$_POST['TransToDate'] = Today();

if (isset($_POST['ProposeHierarchy']) && check_csrf_token()) {
	$changes = dimension_hier_page_changes(get_post('hier_changes', ''), $line_errors);
	dimension_page_show_result($line_errors ? array('ok' => false, 'errors' => $line_errors)
		: dimension_hier_propose($axis, $changes, is_date(get_post('hier_effective', '')) ? date2sql($_POST['hier_effective']) : '',
			get_post('hier_policy', 'allowed'), get_post('hier_note', ''), check_value('hier_retroactive') === 1), _('The structure was proposed and waits for an independent checker.'));
}
$approve_id = find_submit('ApproveHierarchy');
if ($approve_id != -1 && check_csrf_token())
	dimension_page_show_result(dimension_hier_decide($approve_id, 'approve', get_post('decision_note', '')), _('The structure is approved and applies from its effective date.'));
$reject_id = find_submit('RejectHierarchy');
if ($reject_id != -1 && check_csrf_token())
	dimension_page_show_result(dimension_hier_decide($reject_id, 'reject', get_post('decision_note', '')), _('The structure is rejected.'));

//-----------------------------------------------------------------------------------------------

start_form();
start_table(TABLESTYLE_NOBORDER);
start_row();
dimension_hier_page_selector_cell(_('Category:'), 'axis', $axis, array(1 => _('Category 1'), 2 => _('Category 2')), array('select_submit' => true));
end_row();
end_table(1);

$names = array();
$rows = get_dimensions_of_axis($axis);
while ($rows && ($row = db_fetch_assoc($rows)))
	$names[(int)$row['id']] = $row['reference'].' '.$row['name'];

display_heading(_('Part 1 - hierarchy versions'));
$versions = dimension_hier_recent($axis, 100);
if ($versions === false || !count($versions))
	display_note(_('No hierarchy has been proposed for this category. Tracking values are flat until one is approved.'), 0, 1);
else {
	text_row_ex(_('Decision note:'), 'decision_note', 40, 200, '', get_post('decision_note', ''));
	start_table(TABLESTYLE);
	table_header(array(_('Version'), _('Effective from'), _('Parent postings'), _('Members'), _('State'), _('Commentary'), ''));
	// $version is the release number that the page footer shows.
	foreach ($versions as $structure_version) {
		start_row();
		label_cell('#'.$structure_version['version_id'].' v'.$structure_version['version_no'].((int)$structure_version['retroactive'] ? ' ('._('retroactive').')' : ''));
		label_cell(sql2date($structure_version['effective_from']));
		label_cell($structure_version['parent_policy'] === 'leaf_only' ? _('Leaves only (exceptions reported)') : _('Allowed'));
		label_cell($structure_version['member_count'], "align='right'");
		label_cell($structure_version['status']);
		label_cell(htmlspecialchars($structure_version['commentary']));
		echo '<td>';
		if ($structure_version['status'] === 'pending') {
			submit('ApproveHierarchy'.$structure_version['version_id'], _('Approve'), true, _('Independent checker approval'), false);
			submit('RejectHierarchy'.$structure_version['version_id'], _('Reject'), true, _('Reject this structure'), false);
		}
		echo '</td>';
		end_row();
	}
	end_table(1);
	foreach ($versions as $structure_version)
		if ($structure_version['status'] === 'pending')
			dimension_hier_page_show_changes($structure_version, $names);
}

display_heading(_('Part 2 - propose a structure'));
display_note(_('One line per change: Tracking value identity, parent identity (0 = no parent, the word remove drops a member of the approved structure). Parents must be tracking values of the same category and a cycle is refused. The structure takes effect on its date; earlier periods keep the structure that applied to them.'), 0, 1);
textarea_row(_('Changes:'), 'hier_changes', get_post('hier_changes', ''), 40, 8);
date_row(_('Effective from:'), 'hier_effective', get_post('hier_effective', Today()));
array_selector_row(_('Direct postings on a parent:'), 'hier_policy', get_post('hier_policy', 'allowed'), array('allowed' => _('Allowed'), 'leaf_only' => _('Leaves only (report exceptions)')));
check_row(_('Retroactive (the date is before today):'), 'hier_retroactive', null);
text_row_ex(_('Commentary (required):'), 'hier_note', 50, 500, '', get_post('hier_note', ''));
submit_center('ProposeHierarchy', _('Propose structure'), true, _('The structure waits for an independent checker'), false);

display_heading(_('Part 3 - portfolio rollup'));
start_table(TABLESTYLE_NOBORDER);
start_row();
date_cells(_('From:'), 'TransFromDate');
date_cells(_('To:'), 'TransToDate');
dimension_hier_page_selector_cell(_('View:'), 'hier_view', get_post('hier_view', 'as_posted'), array('as_posted' => _('As posted'), 'current' => _('Current structure (restates history)')));
submit_cells('ShowRollup', _('Show'), '', false, false);
end_row();
end_table(1);
if (is_date($_POST['TransFromDate']) && is_date($_POST['TransToDate'])) {
	$rollup = dimension_hier_rollup($axis, date2sql($_POST['TransFromDate']), date2sql($_POST['TransToDate']), get_post('hier_view', 'as_posted') === 'current' ? 'current' : 'as_posted');
	if ($rollup === false)
		display_error(_('The rollup could not be read: it needs the Tracking view and GL analytics authority and intact approved structures.'));
	else {
		display_note($rollup['label'], 0, 1);
		if ($rollup['retroactive_segments'])
			display_warning(_('A retroactive structure applies to part of this period; the as-posted result includes that deliberate restatement.'));
		$parents = array();
		foreach ($rollup['nodes'] as $node)
			$parents[$node['member']] = $node['parent'];
		start_table(TABLESTYLE);
		table_header(array(dimension_term_value(), _('Revenue (rolled up)'), _('Costs (rolled up)'), _('Revenue (direct)'), _('Costs (direct)'), _('In structure')));
		foreach ($rollup['nodes'] as $node) {
			$depth = count(dimension_hier_ancestors($parents, $node['member']));
			start_row();
			label_cell(str_repeat('&nbsp;&nbsp;&nbsp;', $depth).htmlspecialchars(isset($names[$node['member']]) ? $names[$node['member']] : '#'.$node['member']));
			amount_cell($node['rollup']['revenue']);
			amount_cell($node['rollup']['costs']);
			amount_cell($node['direct']['revenue']);
			amount_cell($node['direct']['costs']);
			label_cell($node['in_hierarchy'] ? _('Yes') : _('No'));
			end_row();
		}
		end_table(1);
		start_table(TABLESTYLE);
		foreach (array(_('Portfolio (each posting once)') => 'portfolio', _('Tracking values outside the structure') => 'outside', _('No tracking value (unassigned)') => 'unassigned',
			_('Unknown tracking value') => 'unknown', _('All profit and loss postings') => 'total') as $label => $key) {
			start_row();
			label_cell($label);
			amount_cell($rollup[$key]['revenue']);
			amount_cell($rollup[$key]['costs']);
			end_row();
		}
		end_table(1);
		foreach ($rollup['exceptions'] as $exception)
			display_warning(sprintf(_('Policy exception: %s carries %s of direct postings although only leaves may receive them (%s - %s).'),
				isset($names[$exception['member']]) ? $names[$exception['member']] : '#'.$exception['member'], number_format2($exception['costs'] + $exception['revenue'], 2),
				sql2date($exception['from']), sql2date($exception['to'])));
	}
}

end_form();
end_page();
