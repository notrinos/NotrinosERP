<?php

use Notrinos\Crm\ServiceTickets;

$page_security = 'SA_CRM_SERVICETICKETS';
$path_to_root = '../..';
$help_context = 'CRM'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');

page(_($help_context = 'Service Tickets'));
if (!db_table_exists('crm_service_tickets') || !db_table_exists('crm_service_ticket_updates')) {
	display_note(_('Service tickets require the 1.2.0 company upgrade.'));
	end_page();
	exit;
}

$script = $path_to_root.'/crm/manage/service_tickets.php';
$ticketId = (int)filter_var($_POST['ticket'] ?? $_GET['ticket'] ?? 0, FILTER_VALIDATE_INT);
$showNew = isset($_GET['new']) || isset($_POST['open_ticket']);
$readText = static function ($value): string {
	return is_string($value) ? trim(htmlspecialchars_decode($value, ENT_QUOTES)) : '';
};
$subject = $readText($_POST['subject'] ?? '');
$note = $readText($_POST['note'] ?? '');
$status = $readText($_POST['status'] ?? '');
$assignee = filter_var($_POST['assignee'] ?? $_SESSION['wa_current_user']->user, FILTER_VALIDATE_INT);
$customer = filter_var($_POST['customer_id'] ?? 0, FILTER_VALIDATE_INT);
$formKey = $readText($_POST['form_key'] ?? '');

if ($showNew && isset($_POST['open_ticket'])) {
	$opened = $customer !== false && $assignee !== false
		? ServiceTickets::open($customer, $subject, $note, $assignee, $formKey)
		: 0;
	if ($opened > 0)
		meta_forward($script, 'ticket='.$opened);
	display_error(_('The ticket could not be opened. Select an active customer and enter a subject and description.'));
}

if (!$showNew && isset($_POST['record_update'])) {
	$revision = (int)filter_var($_POST['revision'] ?? 0, FILTER_VALIDATE_INT);
	if ($assignee !== false && ServiceTickets::record($ticketId, $revision, $status, $assignee, $note))
		meta_forward($script, 'ticket='.$ticketId);
	display_error(_('The update was not saved. Review the current ticket, assignee and status, then enter a note.'));
}

if ($showNew) {
	hyperlink_no_params($script, _('Back to Service Tickets'));
	start_form();
	start_table(TABLESTYLE2);
	customer_list_row(_('Customer'), 'customer_id', $customer ?: null);
	text_row(_('Subject'), 'subject', html_specials_encode($subject), 50, 160);
	array_selector_row(_('Assigned to'), 'assignee', $assignee, ServiceTickets::agents());
	textarea_row(_('Description'), 'note', html_specials_encode($note), 55, 5, 4000);
	end_table(1);
	hidden('form_key', preg_match('/\A[a-f0-9]{32}\z/', $formKey) === 1 ? $formKey : bin2hex(random_bytes(16)));
	submit_center('open_ticket', _('Open Ticket'));
	end_form();
} elseif ($ticketId > 0) {
	hyperlink_no_params($script, _('Back to Service Tickets'));
	$ticket = ServiceTickets::find($ticketId);
	if (!$ticket) {
		http_response_code(404);
		display_note(_('This service ticket is unavailable.'));
		end_page();
		exit;
	}

	display_heading2(html_specials_encode('#'.$ticketId.' '.$ticket['subject']));
	display_note(html_specials_encode($ticket['customer_name']));
	$states = ServiceTickets::statuses();
	start_form();
	start_table(TABLESTYLE2);
	array_selector_row(_('Status'), 'status', $ticket['status'], ServiceTickets::availableStatuses($ticket['status']));
	array_selector_row(_('Assigned to'), 'assignee', (int)$ticket['assigned_to'], ServiceTickets::agents());
	textarea_row(_('Update note'), 'note', html_specials_encode($note), 55, 5, 4000);
	end_table(1);
	hidden('ticket', $ticketId);
	hidden('revision', (int)$ticket['revision']);
	submit_center('record_update', _('Record Update'));
	end_form();

	display_heading2(_('Ticket History'));
	start_table(TABLESTYLE);
	table_header([_('Date'), _('Recorded by'), _('Status'), _('Assigned to'), _('Note')]);
	foreach (ServiceTickets::updates($ticketId) as $update) {
		start_row();
		label_cell(html_specials_encode($update['created_at']));
		label_cell(html_specials_encode($update['actor_name'] ?? '#'.$update['actor_id']));
		label_cell($states[$update['status']]);
		label_cell(html_specials_encode($update['assignee_name'] ?? ((int)$update['assigned_to'] > 0 ? '#'.$update['assigned_to'] : _('Unassigned'))));
		label_cell(nl2br(html_specials_encode($update['note'])));
		end_row();
	}
	end_table();
} else {
	hyperlink_no_params($script.'?new=1', _('New Service Ticket'));
	$states = ServiceTickets::statuses();
	$filter = $readText($_GET['status'] ?? '');
	$filter = isset($states[$filter]) ? $filter : '';
	$before = (int)filter_var($_GET['before'] ?? 0, FILTER_VALIDATE_INT);
	$tickets = ServiceTickets::queue($filter, $before);
	$more = count($tickets) > 50;
	if ($more)
		array_pop($tickets);

	foreach (['' => _('All Tickets')] + $states as $key => $label) {
		hyperlink_no_params($script.($key === '' ? '' : '?status='.rawurlencode($key)), $label, false);
		echo ' ';
	}
	if (!$tickets)
		display_note(_('No service tickets match this view.'));
	else {
		start_table(TABLESTYLE);
		table_header([_('Ticket'), _('Subject'), _('Customer'), _('Status'), _('Last Updated')]);
		foreach ($tickets as $ticket) {
			start_row();
			hyperlink_params_td($script, '#'.(int)$ticket['id'], 'ticket='.(int)$ticket['id']);
			label_cell(html_specials_encode($ticket['subject']));
			label_cell(html_specials_encode($ticket['customer_name']));
			label_cell($states[$ticket['status']]);
			label_cell(html_specials_encode($ticket['updated_at']));
			end_row();
		}
		end_table();
	}
	if ($more)
		hyperlink_no_params($script.'?status='.rawurlencode($filter).'&before='.(int)end($tickets)['id'], _('Older Tickets'));
}

end_page();
