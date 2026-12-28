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
 * Manage Employees
 * 7-Tab interface: Personal, Employment, Salary, Documents, History, Dependents, Transactions
 */

require_once(__DIR__.'/../../includes/value_helpers.inc');
$page_security = 'SA_EMPLOYEE';
$path_to_root  = '../..';

include_once($path_to_root.'/includes/db_pager.inc');
$help_context = 'Human Resources'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/hrm/includes/db/employee_db.inc');
include($path_to_root.'/reporting/includes/tcpdf.php');

use Notrinos\Navigation\SessionEntryDraft;

$employee_editor = empty($_REQUEST['popup']);
$employee_draft_fields = array('NewEmpID', 'first_name', 'middle_name', 'last_name', 'email');
$employee_draft = $_SESSION['employee_personal_draft'] ?? null;
$resume_employee = $employee_editor && SessionEntryDraft::isResume($employee_draft);
// Bind the draft to the employee projection it was opened against.
$employee_entry_version = static function (string $employee_id): string {
	return $employee_id === '' ? '' : hash('sha256', serialize(get_employee_by_code($employee_id)));
};
if (isset($_SERVER['HTTP_X_ENTRY_DRAFT'])) {
	$record = get_post('employee_id');
	if (!$employee_editor || !is_string($record))
		SessionEntryDraft::finish(400);
	SessionEntryDraft::requireSave($employee_draft, $page_security, $record);
	if ($employee_draft['version'] !== $employee_entry_version($record))
		SessionEntryDraft::finish(409);
	$editable_fields = $record === '' ? $employee_draft_fields : array_slice($employee_draft_fields, 1);
	$employee_draft['values'] = SessionEntryDraft::capture($editable_fields);
	++$employee_draft['revision'];
	$_SESSION['employee_personal_draft'] = $employee_draft;
	SessionEntryDraft::finish(204, $employee_draft['revision']);
}
if ($employee_editor)
	SessionEntryDraft::loadAssets($path_to_root);

// ---------------------------------------------------------------------------
// Designer bootstrap — load the Visual Formula Designer when available.
// When the designer is loaded, an "Open Formula Designer" button appears
// next to formula fields. The designer renders in a modal; on "Create Formula"
// the serialized formula is transferred back to the page-level textarea.
// ---------------------------------------------------------------------------

$designer_available = false;
$designer_web_base = $path_to_root . '/includes/formula_designer';
$designer_bootstrap = $designer_web_base . '/designer_bootstrap.inc';
if (file_exists($designer_bootstrap)) {
    include_once $designer_bootstrap;
    if (class_exists('DesignerFacade')) {
        $designer_available = true;
        add_css_file($designer_web_base . '/assets/css/formula-designer.css');
        add_js_ufile($designer_web_base . '/assets/js/formula-designer.js');
        add_js_ufile($designer_web_base . '/assets/js/formula-dragdrop.js');
        add_js_ufile($designer_web_base . '/assets/js/formula-preview.js');
    }
}

$js = '';
if ($SysPrefs->use_popup_windows)
	$js .= get_js_open_window(900, 500);
if (user_use_date_picker())
	$js .= get_js_date_picker();

page(_($help_context = 'Manage Employees'), @$_REQUEST['popup'], false, '', $js);

include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/hrm/includes/hrm_constants.inc');
include_once($path_to_root.'/hrm/includes/hrm_security.inc');
include_once($path_to_root.'/hrm/includes/hrm_hooks.inc');
include_once($path_to_root.'/hrm/includes/hrm_db.inc');
include_once($path_to_root.'/hrm/includes/db/employee_salary_audit.inc');
include_once($path_to_root.'/hrm/includes/db/lifecycle_confirmation_command_db.inc');
include_once($path_to_root.'/hrm/includes/db/lifecycle_confirmation_browser_db.inc');
include_once($path_to_root.'/hrm/includes/db/lifecycle_probation_schedule_command_db.inc');
include_once($path_to_root.'/hrm/includes/db/lifecycle_probation_schedule_browser_db.inc');
include_once($path_to_root.'/hrm/includes/db/lifecycle_hire_browser_db.inc');
include_once($path_to_root.'/hrm/includes/hrm_ui.inc');
include_once($path_to_root.'/hrm/includes/ui/employee_maintenance_tabs.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_tracking_compatibility_diagnostics_db.inc');

$new_employee = get_post('employee_id') == '' || get_post('cancel');

//======================================================================
// UTILITY FUNCTIONS
//======================================================================

/**
 * Resolve one Manage Employees selector label at the page-level instant.
 *
 * The shared employee-list SQL and the maintenance write target remain
 * unchanged. The exact shared legacy formatter is the fail-closed fallback;
 * only reviewed canonical-link evidence may replace the visible name.
 *
 * @param array $row
 * @return string
 */
function employee_maintenance_authoritative_employee_list($row) {
	global $employee_maintenance_selector_as_of;
	global $employee_maintenance_name_batch;

	$legacy_label = _format_employee_list($row);
	if (!is_array($row) || !isset($row[0]) || trim((string)$row[0]) === ''
		|| $employee_maintenance_selector_as_of === false)
		return $legacy_label;

	$identity = get_hrm_person_worker_report_name_as_of(
		$row[0], $employee_maintenance_selector_as_of, $employee_maintenance_name_batch
	);
	if (!is_array($identity) || empty($identity['canonical_linked']))
		return $legacy_label;

	$first_name = isset($identity['first_name']) ? trim((string)$identity['first_name']) : '';
	$middle_name = isset($identity['middle_name']) ? trim((string)$identity['middle_name']) : '';
	$last_name = isset($identity['last_name']) ? trim((string)$identity['last_name']) : '';
	$canonical_name = trim($first_name.' '.($middle_name !== '' ? $middle_name.' ' : '').$last_name);
	if ($canonical_name === '')
		return $legacy_label;

	return (user_show_codes() ? ((string)$row[0].' - ') : '').$canonical_name;
}

/**
 * Resolve one Manage Employees Reports To selector label at the page instant.
 *
 * The reporting_to employee key, active-only cohort and exact legacy
 * "name [employee_id]" fallback remain authoritative. Canonical identity is
 * presentation-only and may replace only the visible name component.
 *
 * @param array $row
 * @return string
 */
function employee_reporting_to_authoritative_employee_list($row) {
	global $employee_maintenance_selector_as_of;
	global $employee_maintenance_name_batch;

	$legacy_label = is_array($row) && isset($row[1]) ? (string)$row[1] : '';
	if (!is_array($row) || !isset($row[0]) || trim((string)$row[0]) === ''
		|| $employee_maintenance_selector_as_of === false)
		return $legacy_label;

	$identity = get_hrm_person_worker_report_name_as_of(
		$row[0], $employee_maintenance_selector_as_of, $employee_maintenance_name_batch
	);
	if (!is_array($identity) || empty($identity['canonical_linked']))
		return $legacy_label;

	$first_name = isset($identity['first_name']) ? trim((string)$identity['first_name']) : '';
	$middle_name = isset($identity['middle_name']) ? trim((string)$identity['middle_name']) : '';
	$last_name = isset($identity['last_name']) ? trim((string)$identity['last_name']) : '';
	$canonical_name = trim($first_name.' '.($middle_name !== '' ? $middle_name.' ' : '').$last_name);
	if ($canonical_name === '')
		return $legacy_label;

	return $canonical_name.' ['.(string)$row[0].']';
}

/**
 * Resolve the Manage Employees Salary-tab Employee header at the page instant.
 *
 * The selected employee key, salary projection/writers and exact legacy
 * "first last [employee_id]" header remain authoritative. Canonical identity
 * is presentation-only and may replace only the visible name component.
 *
 * @param string $employee_id
 * @param array $emp
 * @return string
 */
function employee_salary_authoritative_employee_label($employee_id, $emp) {
	global $employee_maintenance_selector_as_of;
	global $employee_maintenance_name_batch;

	$legacy_name = is_array($emp)
		? trim((isset($emp['first_name']) ? (string)$emp['first_name'] : '').' '.(isset($emp['last_name']) ? (string)$emp['last_name'] : ''))
		: '';
	$legacy_label = $legacy_name.' ['.(string)$employee_id.']';
	if (trim((string)$employee_id) === '' || $employee_maintenance_selector_as_of === false)
		return $legacy_label;

	$identity = get_hrm_person_worker_report_name_as_of(
		$employee_id, $employee_maintenance_selector_as_of, $employee_maintenance_name_batch
	);
	if (!is_array($identity) || empty($identity['canonical_linked']))
		return $legacy_label;

	$first_name = isset($identity['first_name']) ? trim((string)$identity['first_name']) : '';
	$middle_name = isset($identity['middle_name']) ? trim((string)$identity['middle_name']) : '';
	$last_name = isset($identity['last_name']) ? trim((string)$identity['last_name']) : '';
	$canonical_name = trim($first_name.' '.($middle_name !== '' ? $middle_name.' ' : '').$last_name);
	if ($canonical_name === '')
		return $legacy_label;

	return $canonical_name.' ['.(string)$employee_id.']';
}


function set_edit($employee_id) {
	$row = get_employee_by_code($employee_id);
	if (!$row) return;

	// Keep the page state aligned when an employee is opened directly or after tab switches.
	$row['NewEmpID'] = $employee_id;
	$row['employee_id'] = $employee_id;
	$_POST = array_merge($_POST, $row);

	// Convert SQL dates to user format
	$date_fields = array('birth_date', 'hire_date', 'released_date', 'confirmation_date', 
		'probation_end_date', 'passport_expiry');
	foreach ($date_fields as $f) {
		$_POST[$f] = empty($_POST[$f]) ? '' : sql2date($_POST[$f]);
	}
	$_POST['del_image'] = 0;
}

function del_image($employee_id) {
	foreach (array('jpg', 'png', 'gif') as $ext) {
		$filename = company_path().'/images/employees/'.item_img_name($employee_id).".".$ext;
		if (file_exists($filename) && !unlink($filename))
			return false;
	}
	return true;
}

function show_image($employee_id) {
	global $SysPrefs;

	$check_remove_image = false;
	$img_link = "<img id='emp_img' alt='No Image' src='".company_path().'/images/no_image.svg'."?nocache=".rand()."' height='100'>";

	if (!empty($employee_id)) {
		foreach (array('jpg', 'png', 'gif') as $ext) {
			$file = company_path().'/images/employees/'.item_img_name($employee_id).'.'.$ext;
			if (file_exists($file)) {
				$check_remove_image = true;
				$img_link = "<img id='emp_img' alt='[".$employee_id.".$ext]' src='".$file."?nocache=".rand()."' height='100' border='0'>";
				break;
			}
		}
	}
	label_row("&nbsp;", $img_link);
	if ($check_remove_image)
		check_row(_('Delete Image:'), 'del_image');
}

function clear_inputs() {
	$fields = array(
		'first_name', 'last_name', 'middle_name', 'address', 'city', 'state', 'country',
		'phone', 'mobile', 'email', 'personal_email',
		'birth_date', 'nationality', 'national_id', 'passport', 'passport_expiry',
		'bank_name', 'bank_branch', 'bank_account', 'bank_routing', 'tax_number', 'social_security_no',
		'emergency_name', 'emergency_relation', 'emergency_phone',
		'notes', 'NewEmpID', 'hire_date', 'confirmation_date', 'probation_end_date', 'released_date',
		'department_id', 'position_id', 'grade_id', 'shift_id', 'login_id', 'reporting_to',
		'employment_type', 'cost_center_id', 'personal_salary',
	);
	foreach ($fields as $f)
		unset($_POST[$f]);
}

function collect_employee_data($new_employee=false) {
	$data = array();

	// Personal
	$data['first_name']     = $_POST['first_name'];
	$data['last_name']      = $_POST['last_name'];
	$data['middle_name']    = get_post('middle_name', '');
	$data['gender']         = get_post('gender', 0);
	$data['birth_date']     = get_post('birth_date', '');
	$data['nationality']    = get_post('nationality', '');
	$data['marital_status'] = get_post('marital_status', 0);
	$data['dependents_no']  = input_num('dependents_no', 0);

	// Contact
	$data['address']        = get_post('address', '');
	$data['city']           = get_post('city', '');
	$data['state']          = get_post('state', '');
	$data['country']        = get_post('country', '');
	$data['phone']          = get_post('phone', '');
	$data['mobile']         = get_post('mobile', '');
	$data['email']          = get_post('email', '');
	$data['personal_email'] = get_post('personal_email', '');

	// Identification
	// HRM-FND-005/HRM-FND-004: generic Employee maintenance does not own existing identity/tax mutation.
	// Existing request tampering is still detected by collect_submitted_employee_identity_details() and the restricted identity guard.
	// HRM-FND-004 governed identifier supersession/verification and the low-level legacy mutation guard remain authoritative.
	if ($new_employee) {
		$data['national_id']        = get_post('national_id', '');
		$data['passport']           = get_post('passport', '');
		$data['passport_expiry']    = get_post('passport_expiry', '');
		$data['tax_number']         = get_post('tax_number', '');
		$data['social_security_no'] = get_post('social_security_no', '');
	}

	// Banking
	// HRM-FND-005/HRM-FND-004: generic Employee maintenance does not own existing bank/payment mutation.
	// Existing request tampering is still detected by collect_submitted_employee_bank_details() and the governed bank guard.
	// Initial Employee creation retains the legacy compatibility seed until a separately reviewed onboarding boundary replaces it.
	if ($new_employee) {
		$data['bank_name']      = get_post('bank_name', '');
		$data['bank_branch']    = get_post('bank_branch', '');
		$data['bank_account']   = get_post('bank_account', '');
		$data['bank_routing']   = get_post('bank_routing', '');
		$data['payment_method'] = get_post('payment_method', 0);
	}

	// Emergency
	$data['emergency_name']     = get_post('emergency_name', '');
	$data['emergency_relation'] = get_post('emergency_relation', '');
	$data['emergency_phone']    = get_post('emergency_phone', '');

	// Employment
	// HRM-FND-005: hire_date is a chronology anchor and is accepted only for initial Employee creation.
	// Existing hire-date correction requires a separately reviewed lifecycle policy; generic maintenance must not mutate it.
	if ($new_employee)
		$data['hire_date'] = get_post('hire_date', '');
	// HRM-FND-005: confirmation_date, probation_end_date, released_date and inactive are lifecycle-command owned for existing employees and are never accepted by generic maintenance writes.
	// HRM-FND-005: employment_type is Contract/leave-policy custody and is accepted only for initial Employee creation.
	// Existing type changes require separately reviewed effective-dated Contract/history semantics.
	if ($new_employee)
		$data['employment_type'] = get_post('employment_type', 0);
	// HRM-FND-005: accepted Employee Transfer owns organization/manager changes for existing employees.
	// Initial organization/assignment values remain accepted only while creating a new employee.
	if ($new_employee) {
		$data['department_id'] = get_post('department_id', 0);
		$data['position_id']   = get_post('position_id', 0);
		$data['grade_id']      = get_post('grade_id', 0);
		$data['reporting_to']  = get_post('reporting_to', '');
	}
	// HRM-FND-005: shift assignment is normalized Assignment/scheduling custody and is accepted only for initial Employee creation.
	// Existing shift changes require separately reviewed effective-dated Assignment/history and attendance/payroll boundary semantics.
	if ($new_employee)
		$data['shift_id'] = get_post('shift_id', 0);
	// HRM-FND-005: accepted Employee Salary Revision owns enabling personal-salary mode for existing employees.
	// Initial salary-mode selection remains accepted only while creating a new employee.
	if ($new_employee)
		$data['personal_salary'] = get_post('personal_salary', 0);
	// HRM-FND-005: cost center is Assignment costing/accounting-dimension compatibility and is accepted only for initial Employee creation.
	// Existing cost-center reassignment requires separately reviewed effective-dated allocation/history and payroll/GL boundary semantics.
	if ($new_employee)
		$data['cost_center_id'] = get_post('cost_center_id', 0);
	// HRM-FND-005: employees.login_id is a legacy, non-authoritative user reference and is accepted only for initial Employee creation.
	// Existing rebinding requires separately reviewed canonical subject, uniqueness, session/federation/recovery and security-audit semantics.
	if ($new_employee)
		$data['login_id'] = get_post('login_id', '');

	// Notes
	$data['notes']              = get_post('notes', '');

	return $data;
}

/**
 * Return only bank-detail keys present in the current request.
 *
 * @return array
 */
function collect_submitted_employee_bank_details() {
	$submitted = array();
	foreach (hrm_restricted_bank_detail_fields() as $field) {
		if (array_key_exists($field, $_POST))
			$submitted[$field] = $_POST[$field];
	}

	return $submitted;
}

/**
 * Return only identity/tax keys present in the current request.
 *
 * @return array
 */
function collect_submitted_employee_identity_details() {
	$submitted = array();
	foreach (hrm_restricted_identity_detail_fields() as $field) {
		if (array_key_exists($field, $_POST))
			$submitted[$field] = $_POST[$field];
	}

	return $submitted;
}

/**
 * Escape one restricted display value before it reaches a read-only label.
 *
 * @param string $value
 * @return string
 */
function escape_employee_restricted_display($value) {
	return htmlspecialchars((string)$value, ENT_QUOTES, 'UTF-8');
}

/**
 * Validate that a child record belongs to the selected employee.
 *
 * @param array|false $record
 * @param string $employee_id
 * @param string $record_label
 * @return bool
 */
function is_employee_child_record_accessible($record, $employee_id, $record_label) {
	if (!$record) {
		display_error(sprintf(_('%s record could not be found.'), $record_label));
		return false;
	}

	if (!isset($record['employee_id']) || $record['employee_id'] != $employee_id) {
		display_error(sprintf(_('%s record does not belong to the selected employee.'), $record_label));
		return false;
	}

	return true;
}

/**
 * Record an auditable employee-history row for a salary-element mutation.
 *
 * @param array $employee
 * @param float|null $old_amount
 * @param float|null $new_amount
 * @param string $reason
 * @return int
 */
function record_employee_salary_element_history($employee, $old_amount, $new_amount, $reason) {
	if (!$employee || !isset($employee['employee_id']))
		return 0;

	return add_employee_history(
		$employee['employee_id'],
		HRM_HIST_SALARY_CHANGE,
		Today(),
		isset($employee['department_id']) ? (int)$employee['department_id'] : null,
		isset($employee['department_id']) ? (int)$employee['department_id'] : null,
		isset($employee['position_id']) ? (int)$employee['position_id'] : null,
		isset($employee['position_id']) ? (int)$employee['position_id'] : null,
		isset($employee['grade_id']) ? (int)$employee['grade_id'] : null,
		isset($employee['grade_id']) ? (int)$employee['grade_id'] : null,
		$old_amount,
		$new_amount,
		$reason
	);
}

//======================================================================
// HANDLE EMPLOYEE ID SELECTION / NAVIGATION
//======================================================================

if ($resume_employee) {
	$_POST['employee_id'] = $employee_draft['record'];
	$_POST['_tabs_sel'] = 'tab_personal';
} elseif (isset($_GET['employee_no']))
	$_POST['employee_id'] = $_GET['employee_no'];
elseif (isset($_GET['employee_id']))
	$_POST['employee_id'] = $_GET['employee_id'];

if (!$resume_employee && isset($_GET['_tabs_sel']))
	$_POST['_tabs_sel'] = $_GET['_tabs_sel'];

$employee_id = get_post('employee_id');

if (list_updated('employee_id')) {
	// user picked from dropdown
	$employee_id = get_post('employee_id');
	
	if (empty($employee_id)) {
		// Selecting "New employee" - clear the form
		$_POST['NewEmpID'] = '';
		clear_inputs();
		$new_employee = true;
	} else {
		// Selecting an existing employee - load their data
		$_POST['NewEmpID'] = $employee_id;
		set_edit($employee_id);
		$new_employee = false;
	}
	
	$Ajax->activate('details');
	$Ajax->activate('controls');
}

if (get_post('cancel')) {
	$_POST['NewEmpID'] = '';
	$employee_id = '';
	$_POST['employee_id'] = '';
	clear_inputs();
	set_focus('NewEmpID');
	$Ajax->activate('_page_body');
}

// recompute new_employee after any of the above handlers
$new_employee = get_post('employee_id') == '' || get_post('cancel');

if (!$new_employee && empty(get_post('NewEmpID')))
	set_edit($employee_id);

$employee_entry_finished = get_post('cancel') || list_updated('employee_id');
if ($employee_editor && isset($_POST['_entry_draft_key'], $_POST['addupdate'])
	&& (!SessionEntryDraft::isCurrent($employee_draft) || $employee_draft['record'] !== $employee_id
		|| ($employee_id !== '' && get_post('NewEmpID') !== $employee_id)
		|| $employee_draft['version'] !== $employee_entry_version($employee_id))) {
	unset($_POST['addupdate'], $_FILES['pic']);
	$employee_editor = false;
	display_error(_('The employee record changed while this form was open. Reopen it before saving.'));
	$Ajax->activate('_page_body');
}

//======================================================================
// HANDLE IMAGE UPLOAD
//======================================================================

$upload_file = '';
if (isset($_FILES['pic']) && $_FILES['pic']['name'] != '') {
	if ($new_employee) {
		display_error(_('A photo can be added only after Employee Hire approval completes. No pre-approval file was stored.'));
		$upload_file = 'No';
	} else {
		$employee_id = $_POST['NewEmpID'];
		$photo_employee = get_employee_by_code($employee_id);
		if (!$photo_employee) {
			display_error(_('Employee record could not be found. No photo was stored.'));
			$upload_file = 'No';
		} else {
			$result = $_FILES['pic']['error'];
			$upload_file = 'Yes';
			$filename = company_path().'/images/employees';
			if (!file_exists($filename))
				mkdir($filename, 0777, true);

			$filename .= '/'.item_img_name($employee_id).(substr(trim($_FILES['pic']['name']), strrpos($_FILES['pic']['name'], '.')));

			if ($_FILES['pic']['error'] == UPLOAD_ERR_INI_SIZE) {
				display_error(_('The file size is over the maximum allowed.'));
				$upload_file = 'No';
			}
			elseif ($_FILES['pic']['error'] > 0) {
				display_error(_('Error uploading file.'));
				$upload_file = 'No';
			}

			if ((list($width, $height, $type, $attr) = getimagesize($_FILES['pic']['tmp_name'])) !== false)
				$imagetype = $type;
			else
				$imagetype = false;

			if ($imagetype != IMAGETYPE_GIF && $imagetype != IMAGETYPE_JPEG && $imagetype != IMAGETYPE_PNG) {
				display_warning(_('Only graphics files can be uploaded.'));
				$upload_file = 'No';
			}
			elseif (!in_array(strtoupper(substr(trim($_FILES['pic']['name']), strlen($_FILES['pic']['name']) - 3)), array('JPG','PNG','GIF'))) {
				display_warning(_('Only graphics files are supported — a file extension of .jpg, .png or .gif is expected.'));
				$upload_file = 'No';
			}
			elseif ($_FILES['pic']['size'] > ($SysPrefs->max_image_size * 1024)) {
				display_warning(_('The file size is over the maximum allowed. The maximum size allowed in KB is').' '.$SysPrefs->max_image_size);
				$upload_file = 'No';
			}
			elseif ($_FILES['pic']['type'] == 'text/plain') {
				display_warning(_('Only graphics files can be uploaded.'));
				$upload_file = 'No';
			}
			elseif (!del_image($employee_id)) {
				display_error(_('The existing image could not be removed.'));
				$upload_file = 'No';
			}

			if ($upload_file == 'Yes') {
				$result = move_uploaded_file($_FILES['pic']['tmp_name'], $filename);
				if ($msg = check_image_file($filename)) {
					display_error($msg);
					unlink($filename);
					$upload_file = 'No';
				}
			}
		}
		$Ajax->activate('details');
	}
}

//======================================================================
// HANDLE ADD / UPDATE EMPLOYEE
//======================================================================

// HRM-FND-005 Employee Confirmation command-only browser submission.
if (isset($_POST['submit_confirmation'])) {
	$employee_code = trim((string)get_post('NewEmpID'));
	$status = get_hrm_lifecycle_employee_confirmation_browser_status($employee_code);
	$status_code = is_array($status) && isset($status['status']) ? (string)$status['status'] : 'inconsistent';
	if ($employee_code === '' || !get_employee_by_code($employee_code)) {
		display_error(_('Employee record could not be found. No confirmation request was created.'));
	} elseif ($status_code === 'inconsistent') {
		display_error(_('Employee Confirmation approval custody is inconsistent. No change was made.'));
	} elseif ($status_code === 'blocked') {
		display_error(_('Another employee lifecycle request is pending for this employee.'));
	} elseif ($status_code === 'pending') {
		display_notification(_('Employee Confirmation approval request is already pending.'));
	} elseif ($status_code === 'completed') {
		hrm_lifecycle_confirmation_browser_forget_idempotency_key($employee_code);
		display_notification(_('Employee Confirmation is already completed.'));
	} else {
		$effective_user = trim((string)get_post('confirmation_effective_date'));
		$reason = trim((string)get_post('confirmation_reason'));
		if ($effective_user === '' || !is_date($effective_user)) {
			display_field_error('confirmation_effective_date', _('Confirmation effective date is not in a valid format.'));
		} elseif ($reason === '' || strlen(strip_tags($reason)) > 500) {
			display_field_error('confirmation_reason', _('Confirmation reason is required and must not exceed 500 characters.'));
		} else {
			if (in_array($status_code, array('rejected','cancelled'), true))
				hrm_lifecycle_confirmation_browser_forget_idempotency_key($employee_code);
			$idempotency_key = hrm_lifecycle_confirmation_browser_idempotency_key($employee_code);
			$result = $idempotency_key === false ? false : submit_hrm_lifecycle_employee_confirmation(
				$employee_code, date2sql($effective_user), $reason, $idempotency_key
			);
			if ($result === false)
				display_error(_('Employee Confirmation could not be submitted for approval. No direct confirmation change was made.'));
			else
				display_notification(_('Employee Confirmation has been submitted for approval.'));
		}
	}
	$_POST['_tabs_sel'] = 'tab_employment';
	$_POST['employee_id'] = $employee_code;
	$_POST['NewEmpID'] = $employee_code;
	$Ajax->activate('_page_body');
}

// HRM-FND-005 Employee Probation Schedule command-only browser submission.
if (isset($_POST['submit_probation_schedule'])) {
	$employee_code = trim((string)get_post('NewEmpID'));
	$status = get_hrm_lifecycle_employee_probation_schedule_browser_status($employee_code);
	$status_code = is_array($status) && isset($status['status']) ? (string)$status['status'] : 'inconsistent';
	$employee = $employee_code === '' ? false : get_employee_by_code($employee_code);
	if (!$employee) {
		display_error(_('Employee record could not be found. No probation schedule request was created.'));
	} elseif (!empty($employee['confirmation_date'])) {
		hrm_lifecycle_probation_schedule_browser_forget_idempotency_key($employee_code);
		display_error(_('Probation Schedule cannot be changed after Employee Confirmation.'));
	} elseif ($status_code === 'inconsistent') {
		display_error(_('Employee Probation Schedule approval custody is inconsistent. No change was made.'));
	} elseif ($status_code === 'blocked') {
		display_error(_('Another employee lifecycle request is pending for this employee.'));
	} elseif ($status_code === 'pending') {
		display_notification(_('Employee Probation Schedule approval request is already pending.'));
	} else {
		if ($status_code === 'completed') {
			hrm_lifecycle_probation_schedule_browser_forget_idempotency_key($employee_code);
			$status_code = 'none'; // completed schedule may be followed only by a later extension
		}
		$effective_user = trim((string)get_post('probation_schedule_effective_date'));
		$reason = trim((string)get_post('probation_schedule_reason'));
		if ($effective_user === '' || !is_date($effective_user)) {
			display_field_error('probation_schedule_effective_date', _('Probation end date request is not in a valid format.'));
		} elseif (date_comp($effective_user, Today()) <= 0) {
			display_field_error('probation_schedule_effective_date', _('Probation end date request must be in the future.'));
		} elseif ($reason === '' || strlen(strip_tags($reason)) > 500) {
			display_field_error('probation_schedule_reason', _('Probation Schedule reason is required and must not exceed 500 characters.'));
		} else {
			if (in_array($status_code, array('rejected','cancelled'), true))
				hrm_lifecycle_probation_schedule_browser_forget_idempotency_key($employee_code);
			$idempotency_key = hrm_lifecycle_probation_schedule_browser_idempotency_key($employee_code);
			$result = $idempotency_key === false ? false : submit_hrm_lifecycle_employee_probation_schedule(
				$employee_code, date2sql($effective_user), $reason, $idempotency_key
			);
			if ($result === false)
				display_error(_('Employee Probation Schedule could not be submitted for approval. No direct probation_end_date change was made.'));
			else
				display_notification(_('Employee Probation Schedule has been submitted for approval.'));
		}
	}
	$_POST['_tabs_sel'] = 'tab_employment';
	$_POST['employee_id'] = $employee_code;
	$_POST['NewEmpID'] = $employee_code;
	$Ajax->activate('_page_body');
}

if (isset($_POST['addupdate'])) {
	// If updating from a non-Personal tab, only a subset of fields
	// will be posted. To avoid validation failing for required
	// personal fields, pre-fill any missing values from the DB
	// while preserving values submitted on the current tab.
	if (!empty(get_post('NewEmpID')) && !$new_employee && (empty(get_post('first_name')) || empty(get_post('last_name')))) {
		$dbrow = get_employee_by_code(get_post('NewEmpID'));
		if ($dbrow) {
			// Convert SQL dates to user format
			$date_fields = array('birth_date', 'hire_date', 'released_date', 'confirmation_date', 'probation_end_date', 'passport_expiry');
			foreach ($date_fields as $f) {
				if (!empty($dbrow[$f]))
					$dbrow[$f] = sql2date($dbrow[$f]);
				else
					$dbrow[$f] = '';
			}
			// Merge DB values first, then submitted POST values so POST overrides DB
			$_POST = array_merge($dbrow, $_POST);
		}
	}

	$input_error = 0;

	if ($upload_file == 'No')
		$input_error = 1;

	if (empty(trim(get_post('NewEmpID')))) {
		$input_error = 1;
		display_field_error('NewEmpID', _('Employee ID must be entered.'));
	}
	elseif (empty(trim(get_post('first_name')))) {
		$input_error = 1;
		display_field_error('first_name', _('Employee first name must be entered.'));
	}
	elseif (empty(trim(get_post('last_name')))) {
		$input_error = 1;
		display_field_error('last_name', _('Employee last name must be entered.'));
	}
	elseif (strstr($_POST['NewEmpID'], ' ') || strstr($_POST['NewEmpID'], "'")
		|| strstr($_POST['NewEmpID'], '+') || strstr($_POST['NewEmpID'], '"')
		|| strstr($_POST['NewEmpID'], '&') || strstr($_POST['NewEmpID'], "\t")) {
		$input_error = 1;
		display_field_error('NewEmpID', _('The employee ID cannot contain any of the following characters — & + OR a space OR quotes.'));
	}
	elseif ($new_employee && key_in_foreign_table($_POST['NewEmpID'], 'employees', 'employee_id')) {
		$input_error = 1;
		display_field_error('NewEmpID', _('Duplicated employee ID found.'));
	}
	elseif (!check_num('dependents_no', 0)) {
		$input_error = 1;
		display_field_error('dependents_no', _('Number of dependents must be a positive integer.'));
	}
	$email = get_post('email', '');
	if (!empty($email) && !filter_var($email, FILTER_VALIDATE_EMAIL)) {
		$input_error = 1;
		display_field_error('email', _('Work email address is invalid.'));
	}
	$personal_email = get_post('personal_email', '');
	if (!empty($personal_email) && !filter_var($personal_email, FILTER_VALIDATE_EMAIL)) {
		$input_error = 1;
		display_field_error('personal_email', _('Personal email address is invalid.'));
	}

	// Validate date fields
	$birth_date = get_post('birth_date', '');
	if (!empty($birth_date) && !is_date($birth_date)) {
		$input_error = 1;
		display_field_error('birth_date', _('Birth date is not in a valid format.'));
	} elseif (!empty($birth_date) && date_comp($birth_date, Today()) > 0) {
		$input_error = 1;
		display_field_error('birth_date', _('Birth date cannot be in the future.'));
	}

	if ($new_employee) {
		$hire_date = get_post('hire_date', '');
		if (empty($hire_date)) {
			$input_error = 1;
			display_field_error('hire_date', _('Hire date must be entered.'));
		} elseif (!is_date($hire_date)) {
			$input_error = 1;
			display_field_error('hire_date', _('Hire date is not in a valid format.'));
		}
		if (get_post('NewEmpID') !== '' && parse_employee_code(get_post('NewEmpID')) === false) {
			$input_error = 1;
			display_field_error('NewEmpID', _('The employee ID can have up to 20 letters without accents, digits, hyphens and underscores.'));
		}
		// The approval stores these numbers with the same rule. It would fail there without naming the field.
		foreach (array('phone' => _('Phone'), 'mobile' => _('Mobile'), 'emergency_phone' => _('Emergency contact phone')) as $phone_field => $phone_label) {
			if (!hrm_person_sensitive_semantic_value_is_valid('contact', $phone_field === 'mobile' ? 'mobile' : 'phone', get_post($phone_field, ''))) {
				$input_error = 1;
				display_field_error($phone_field, sprintf(_('%s must have 7 to 15 digits. Only digits, spaces, brackets, dots, slashes, hyphens and a plus sign at the start are allowed.'), $phone_label));
			}
		}
	}

	if ($new_employee) {
		$passport_expiry = get_post('passport_expiry', '');
		if (!empty($passport_expiry) && !is_date($passport_expiry)) {
			$input_error = 1;
			display_field_error('passport_expiry', _('Passport expiry date is not in a valid format.'));
		}
	}

	$data = array();
	$old_emp = null;
	if (!$input_error) {
		$data = collect_employee_data($new_employee);
		$old_emp = !$new_employee ? get_employee_by_code($_POST['NewEmpID']) : null;
		if (!$new_employee && !$old_emp) {
			$input_error = 1;
			display_error(_('Employee record could not be found.'));
		} else {
			$bank_write_allowed = hrm_enforce_restricted_bank_write(
				$data,
				collect_submitted_employee_bank_details(),
				$old_emp
			);
			$identity_write_allowed = hrm_enforce_restricted_identity_write(
				$data,
				collect_submitted_employee_identity_details(),
				$old_emp
			);
			if (!$bank_write_allowed || !$identity_write_allowed)
				$input_error = 1;
		}
	}

	if (!$input_error) {
		if (!$new_employee) {
			// HRM-FND-005: generic maintenance no longer owns Transfer-state changes or their history.
			// The accepted Employee Transfer final checker writes the projection, Assignment and history atomically.
			if (!update_employee($_POST['NewEmpID'], $data)) {
				display_error(_('Could not update this employee or append required audit evidence.'));
			} else {
				$employee_entry_finished = true;
				if (check_value('del_image'))
					del_image($_POST['NewEmpID']);


				// Fire hook
				hrm_fire_hook('on_employee_updated', $_POST['NewEmpID'], $old_emp, $data);
				if (get_post('_tabs_sel', 'tab_personal') === 'tab_personal')
					set_edit($_POST['NewEmpID']);

				set_focus('employee_id');
				$Ajax->activate('employee_id');
				display_notification(_('Employee information has been updated.'));
			}
		}
		else {
			// HRM-FND-005: the maintained browser is maker-only. It may stage
			// encrypted onboarding data and request central maker/checker approval,
			// but it must never create Employee/HR-master state directly.
			$data['employee_id'] = $_POST['NewEmpID'];
			$hire_payload = $data;
			foreach (array('birth_date','passport_expiry','hire_date') as $hire_date_field) {
				if (!empty($hire_payload[$hire_date_field]))
					$hire_payload[$hire_date_field] = date2sql($hire_payload[$hire_date_field]);
			}
			$hire_effective_date = isset($hire_payload['hire_date']) ? (string)$hire_payload['hire_date'] : '';
			$hire_waits = get_waiting_hrm_lifecycle_hire_command($hire_payload['employee_id']);
			$hire_workflow_ready = hrm_lifecycle_hire_approval_workflow_is_maker_checker();
			$hire_result = $hire_waits || !$hire_workflow_ready ? false : submit_hrm_lifecycle_employee_hire_browser($hire_payload, $hire_effective_date);
			if (!$hire_workflow_ready) {
				display_error(sprintf(_('A new employee needs approval by another person. Add an active workflow for %s in Approval Rules, without self approval, amounts and conditions. Then submit again.'),
					$GLOBALS['systypes_array'][ST_HRM_LIFECYCLE_HIRE]));
			} elseif ($hire_waits) {
				display_field_error('NewEmpID', _('A new employee with this code already waits for approval. Decide or cancel that request first.'));
			} elseif ($hire_result === false) {
				display_error(_('Employee Hire could not be submitted for approval. No employee record or pre-approval photo was created.'));
			} else {
				$employee_entry_finished = true;
				display_notification(_('Employee Hire has been submitted for approval. The employee will be created only after final checker approval.'));
				$_POST['employee_id'] = '';
				$_POST['NewEmpID'] = '';
				clear_inputs();
				set_focus('NewEmpID');
			}
		}
		$Ajax->activate('_page_body');
	}
}

//======================================================================
// HANDLE DELETE EMPLOYEE
//======================================================================

if (isset($_POST['delete'])) {
	$emp_id = get_post('NewEmpID');
	if (!employee_can_delete($emp_id)) {
		display_error(_('Cannot delete this employee — there are transactions linked to this employee.'));
	} else {
		if (delete_employee($emp_id)) {
			$employee_entry_finished = true;
			del_image($emp_id);
			display_notification(_('Employee has been deleted.'));
			$_POST['employee_id'] = '';
			$_POST['NewEmpID'] = '';
			clear_inputs();
			$Ajax->activate('_page_body');
		} else {
			display_error(_('Could not delete this employee.'));
		}
	}
}

//======================================================================
// PAGE RENDERING
//======================================================================

$employee_maintenance_selector_as_of = hrm_person_worker_utc_now();
$employee_maintenance_name_batch = false;
hrm_log_restricted_employee_projection('employee_maintenance_selector');

start_form(true);

// ── Employee selector ──────────────────────────────────────
if (db_has_employees()) {
	start_table(TABLESTYLE_NOBORDER);
	start_row();
	employees_list_cells(_('Select an employee:'), 'employee_id', null, _('New employee'), true,
		check_value('show_inactive'), false, array(
			'employee_name_batch' => array('target' => 'employee_maintenance_name_batch',
				'as_of' => $employee_maintenance_selector_as_of),
			'search_submit' => true,
			'format' => 'employee_maintenance_authoritative_employee_list'
		));
	$new_employee = get_post('employee_id') == '';
	check_cells(_('Show inactive:'), 'show_inactive', null, true);
	end_row();
	end_table();

	if (get_post('_show_inactive_update')) {
		$Ajax->activate('employee_id');
		set_focus('employee_id');
	}
} else {
	hidden('employee_id', get_post('employee_id'));
}

div_start('details');

$employee_id = get_post('employee_id');
if (!$employee_id) // force personal tab for new employee
	unset($_POST['_tabs_sel']);

// ── Build tabs array ───────────────────────────────────────
$tabs = array(
	'tab_personal'     => array(_('&Personal'), $employee_id),
	'tab_employment'   => array(_('E&mployment'), $employee_id),
	'tab_salary'       => array(_('&Salary'), (hrm_user_can_access_sensitive_field(HRM_FIELD_RESTRICTED_COMPENSATION, HRM_FIELD_ACTION_VIEW) ? $employee_id : null)),
	'tab_documents'    => array(_('&Documents'), (user_check_access('SA_EMPLOYEE') ? $employee_id : null)),
	'tab_history'      => array(_('&History'), $employee_id),
	'tab_dependents'   => array(_('De&pendents'), (user_check_access('SA_EMPLOYEE') ? $employee_id : null)),
	'tab_transactions' => array(_('&Transactions'), (user_check_access('SA_EMPLOYEETRANSVIEW') ? $employee_id : null)),
);

tabbed_content_start('tabs', $tabs);

$employee_entry_values = array();
if ($employee_entry_finished) {
	unset($_SESSION['employee_personal_draft']);
	$employee_draft = null;
}
switch (get_post('_tabs_sel')) {
	default:
	case 'tab_personal':
		if ($employee_editor) {
			$entry_version = $employee_entry_version((string)$employee_id);
			if ($resume_employee && $employee_draft['version'] !== $entry_version) {
				display_error(_('The saved draft was based on an earlier employee record.'));
				$resume_employee = false;
				$employee_draft = null;
			}
			$employee_draft = SessionEntryDraft::open($employee_draft, $resume_employee);
			$employee_draft['record'] = (string)$employee_id;
			$employee_draft['version'] = $entry_version;
			$_SESSION['employee_personal_draft'] = $employee_draft;
			$employee_entry_values = $resume_employee ? $employee_draft['values'] : array();
			SessionEntryDraft::start($employee_draft, array_merge($employee_draft_fields, array('employee_id')),
				array('NewEmpID', 'first_name', 'middle_name', 'last_name'));
			hidden('_entry_draft_key', $employee_draft['key']);
			display_note(_('Employee ID, names and work email are saved in this session as you type.'));
		}
		tab_personal($employee_id, $new_employee, $employee_entry_values);
		if ($employee_editor)
			echo '</div>';
		break;
	case 'tab_employment':
		tab_employment();
		break;
	case 'tab_salary':
		tab_salary($employee_id);
		break;
	case 'tab_documents':
		tab_documents($employee_id);
		break;
	case 'tab_history':
		tab_history($employee_id);
		break;
	case 'tab_dependents':
		tab_dependents($employee_id);
		break;
	case 'tab_transactions':
		tab_transactions($employee_id);
		break;
}

// ── Submit buttons (shown on Personal & Employment tabs) ───
$current_tab = get_post('_tabs_sel', 'tab_personal');
if (in_array($current_tab, array('tab_personal', 'tab_employment', ''))) {
	br();
	div_start('controls');
	if (@$_REQUEST['popup'])
		hidden('popup', 1);
	if (!isset($_POST['NewEmpID']) || $new_employee) {
		submit_center('addupdate', _('Submit Employee Hire for Approval'), true, '', 'default');
	} else {
		submit_center_first('addupdate', _('Update Employee'), '', @$page_nested ? true : 'default');
		submit_return('select', get_post('employee_id'), _('Select this employee and return to document entry.'));
		submit('delete', _('Delete This Employee'), true, '', true);
		submit_center_last('cancel', _('Cancel'), _('Cancel Edition'), 'cancel');
	}
	div_end();
}

if ($new_employee && $current_tab == 'tab_personal' && !get_post('addupdate') && !list_updated('employee_id') && !get_post('_show_inactive_update'))
	set_focus('NewEmpID');

br();
tabbed_content_end();

div_end();

end_form();

// ---------------------------------------------------------------------------
// Phase 14: Formula Designer Modal (centralized via DesignerFacade)
// ---------------------------------------------------------------------------
if ($designer_available) {
    DesignerFacade::renderModal(array(
        'formulaValue'        => get_post('sal_formula', ''),
        'module'              => 'hrm',
        'textareaName'        => 'formula_designer_modal_sal',
        'targetFieldSelector' => 'textarea[name="sal_formula"]',
        'formulaMarker'       => '=',
    ));
}

end_page(@$_REQUEST['popup']);
