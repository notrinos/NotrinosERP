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
$page_security = 'SA_EMPLOYEE';
$path_to_root = '../..';
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
require_once(__DIR__.'/../../includes/value_helpers.inc');
include_once($path_to_root.'/hrm/includes/db/ess_identity_link_db.inc');

use Notrinos\Core\WaitingDocument;
use Notrinos\Hrm\EmployeeNames;
use Notrinos\Hrm\SetupRecords;

page(_($help_context = 'Self-Service Accounts'));

$can_request = hrm_ess_identity_link_user_can_request();
$can_approve = hrm_ess_identity_link_user_can_approve();
if (!$can_request && !$can_approve) {
	display_error(sprintf(_('This page also needs access to: %s, and one of these: %s, %s.'), $security_areas['SA_HRM_VIEW_IDENTITY_DETAILS'][1],
		$security_areas['SA_HRM_MANAGE_ESS_IDENTITY_LINK'][1], $security_areas['SA_HRM_APPROVE_ESS_IDENTITY_LINK'][1]));
	end_page();
	exit;
}
if (!hrm_ess_identity_link_tables_ready()) {
	display_error(_('Self service is not installed in this company.'));
	end_page();
	exit;
}

//--------------------------------------------------------------------------------------------------

if (isset($_POST['request_link']) && $can_request) {
	$account = (int)get_post('account');
	$worker = (int)get_post('worker');
	$evidence = trim((string)get_post('evidence'));
	if (!isset(SetupRecords::accountsToLink()[$account])) {
		display_error(_('Select the user account.'));
		set_focus('account');
	} elseif (!isset(SetupRecords::employeesToLink()[$worker])) {
		display_error(_('Select the employee.'));
		set_focus('worker');
	} elseif ($evidence === '') {
		display_error(_('Enter what shows that the account belongs to this employee, for example the number of the signed form.'));
		set_focus('evidence');
	} elseif (array_filter(SetupRecords::accountLinkRequests(), function ($request) use ($account) { return $request['state'] === 'waiting' && (int)$request['user_id'] === $account; })) {
		display_error(_('A request for this account waits already.'));
	} elseif (request_hrm_ess_identity_link($account, $worker, hash('sha256', $evidence), bin2hex(random_bytes(16))) === false)
		display_error(_('The request was not saved. The account or the employee may have changed. Load the page again.'));
	else {
		display_notification(_('The request is saved. Another person must approve it before the employee can use self service.'));
		unset($_POST['account'], $_POST['worker'], $_POST['evidence']);
		$Ajax->activate('_page_body');
	}
}

$refuse = find_submit('RefuseLink');
$end = find_submit('EndLink');
$approved = find_submit('Approve');
if (($refuse > 0 || $end > 0) && $can_approve) {
	$id = max($refuse, $end);
	if (!close_hrm_ess_identity_link($id, $refuse > 0 ? 'refused' : 'ended', get_post('reason'.$id)))
		display_error(_('Enter a reason and check that the request or link is still open. Only an independent reviewer can close it.'));
	else
		display_notification($refuse > 0 ? _('The request was refused.') : _('Self-service access through this link has ended.'));
	$Ajax->activate('_page_body');
}
elseif ($approved > 0 && $can_approve) {
	$request = current(array_filter(SetupRecords::accountLinkRequests(), function ($request) use ($approved) { return (int)$request['request_id'] === $approved; }));
	if (!$request || $request['state'] !== 'waiting')
		display_error(_('This request does not wait any more.'));
	elseif ((int)$request['requested_by'] === current_user_id_or_zero())
		display_error(_('You entered this request, so another person must approve it.'));
	elseif ((int)$request['user_id'] === current_user_id_or_zero())
		display_error(_('This is your own account, so another person must approve it.'));
	elseif (approve_hrm_ess_identity_link($approved, hash('sha256', 'approved request '.$approved)) === false)
		display_error(_('The request was not approved. The account or the employee may have changed. Load the page again.'));
	else
		display_notification(_('The account is linked. The role of the user also needs the rights for self service.'));
	$Ajax->activate('_page_body');
}

//--------------------------------------------------------------------------------------------------

start_form();

$states = array('refused' => _('Refused'), 'ended' => _('Ended'), 'linked' => _('Linked'), 'taken' => _('Not possible: the account or the employee has another link'), 'inactive' => _('Not possible: the account or the employee is inactive'),
	'waiting' => _('Waiting for approval'));
start_table(TABLESTYLE, "width='90%'");
table_header(array(_('User account'), _('Employee'), _('Requested by'), _('Requested on'), _('Approved by'), _('Status'), '', _('Reason for refusal or ending access'), ''));
$k = 0;
foreach (SetupRecords::accountLinkRequests() as $request) {
	alt_table_row_color($k);
	label_cell(WaitingDocument::text($request['account'].' '.$request['real_name']));
	label_cell(WaitingDocument::text($request['employee_id'] === null ? '' : EmployeeNames::withCode($request['employee_id'])));
	label_cell(WaitingDocument::text($request['maker']));
	label_cell(sql2date(substr($request['requested_at'], 0, 10)));
	label_cell(WaitingDocument::text($request['checker']));
	label_cell($states[$request['state']]);
	$independent = $can_approve && !in_array(current_user_id_or_zero(), array((int)$request['requested_by'], (int)$request['user_id']), true);
	if ($request['state'] === 'waiting' && $independent)
		submit_cells('Approve'.$request['request_id'], _('Approve'), '', _('Link this account and this employee'), true);
	else
		label_cell('');
	if ($request['closed_at'] !== null) {
		label_cell(WaitingDocument::text($request['close_reason']));
		label_cell(WaitingDocument::text($request['closer'].' '.$request['closed_at'].' UTC'));
	}
	elseif ($independent) {
		$linked = $request['state'] === 'linked';
		text_cells(null, 'reason'.$request['request_id'], '', 24, 240, _('Reason'));
		submit_cells(($linked ? 'EndLink' : 'RefuseLink').$request['request_id'], $linked ? _('End link') : _('Refuse'), '', false, true);
	}
	else {
		label_cell('');
		label_cell('');
	}
	end_row();
}
end_table(1);

if ($can_request) {
	$accounts = SetupRecords::accountsToLink();
	$employees = SetupRecords::employeesToLink();
	display_heading(_('Request a link'));
	start_table(TABLESTYLE2);
	array_selector_row(_('User account:'), 'account', null, array('' => _('Select the account')) + $accounts);
	array_selector_row(_('Employee:'), 'worker', null, array('' => _('Select the employee')) + $employees);
	text_row(_('Evidence:'), 'evidence', null, 50, 160, null, '', _('For example the number of the signed form'));
	end_table(1);
	display_note(_('Check that the account belongs to this person. An independent reviewer can refuse a request or end an existing link with a reason. To change accounts, end the old link and request a new one. Keep the evidence because only its check value is saved.'), 0, 1);
	submit_center('request_link', _('Send for Approval'), true, false, 'default');
}

end_form();
end_page();
