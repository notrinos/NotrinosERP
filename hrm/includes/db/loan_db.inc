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
require_once(__DIR__.'/../../../includes/value_helpers.inc');

/**
 * Employee loan request and repayment CRUD
 */

/**
 * Validate that the repayment schedule starts on or after the loan date.
 *
 * @param string $loan_date
 * @param string $first_repayment
 * @return bool
 */
function loan_has_valid_repayment_start_date($loan_date, $first_repayment) {
    $loan_date_sql = input_date_to_sql_date($loan_date);
    $first_repayment_sql = input_date_to_sql_date($first_repayment);

    if ($loan_date_sql === '' || $first_repayment_sql === '')
        return false;

    return $first_repayment_sql >= $loan_date_sql;
}

/**
 * Reserve a loan type until the open transaction ends, so that its limit is checked by one user at a time.
 *
 * @param int $loan_type_id
 * @return array|false Loan type with its limit
 */
function lock_loan_type_for_limit($loan_type_id) {
    $result = db_query("SELECT loan_type_name, max_active_loans FROM ".TB_PREF."loan_types
        WHERE loan_type_id = ".db_escape((int)$loan_type_id)." FOR UPDATE", 'could not lock loan type');

    return $result ? db_fetch_assoc($result) : false;
}

/**
 * Explain why an employee cannot have one more loan of a type. Call it inside the transaction that saves the loan.
 *
 * @param string $employee_id
 * @param int $loan_type_id
 * @param int $loan_id The loan being checked, which is not counted
 * @param bool $count_pending Whether requests that wait for approval count too
 * @return string Empty when the loan is within the limit. A type without a limit above zero is not limited.
 */
function loan_limit_refusal($employee_id, $loan_type_id, $loan_id=0, $count_pending=true) {
    $loan_type = lock_loan_type_for_limit($loan_type_id);
    if (!$loan_type)
        return _('The loan type was not found.');
    if ((int)$loan_type['max_active_loans'] <= 0)
        return '';

    $result = db_query("SELECT loan_id FROM ".TB_PREF."employee_loans
        WHERE employee_id = ".db_escape($employee_id)."
        AND loan_type_id = ".db_escape((int)$loan_type_id)."
        AND loan_id <> ".db_escape((int)$loan_id)."
        AND status IN (".($count_pending ? '0,1' : '1').") FOR UPDATE", 'could not count employee loans');
    if (db_num_rows($result) < (int)$loan_type['max_active_loans'])
        return '';

    return sprintf($count_pending
        ? _('This employee already has %d active or requested loans of type %s. The maximum is %d.')
        : _('This employee already has %d active loans of type %s. The maximum is %d.'),
        db_num_rows($result), $loan_type['loan_type_name'], (int)$loan_type['max_active_loans']);
}

/**
 * Add employee loan request.
 *
 * @param string $employee_id
 * @param int $loan_type_id
 * @param float $loan_amount
 * @param float $interest_rate
 * @param int $installments
 * @param float $installment_amount
 * @param string $loan_date
 * @param string $first_repayment
 * @param string $notes
 * @return int|false
 */
function add_employee_loan($employee_id, $loan_type_id, $loan_amount, $interest_rate, $installments, $installment_amount, $loan_date, $first_repayment, $notes='') {
    $loan_date_sql = input_date_to_sql_date($loan_date);
    $first_repayment_sql = input_date_to_sql_date($first_repayment);
    if ($loan_date_sql === '' || $first_repayment_sql === '' || (int)$installments <= 0
        || !loan_has_valid_repayment_start_date($loan_date_sql, $first_repayment_sql))
        return false;

    $sql = "INSERT INTO ".TB_PREF."employee_loans
        (employee_id, loan_type_id, loan_amount, interest_rate, installments, installment_amount,
         outstanding_amount, loan_date, first_repayment, status, notes)
        VALUES (
            ".db_escape($employee_id).",
            ".db_escape((int)$loan_type_id).",
            ".db_escape((float)$loan_amount).",
            ".db_escape((float)$interest_rate).",
            ".db_escape((int)$installments).",
            ".db_escape((float)$installment_amount).",
            ".db_escape((float)$loan_amount).",
            ".db_escape($loan_date_sql).",
            ".db_escape($first_repayment_sql).",
            0,
            ".db_escape($notes)."
        )";

    db_query($sql, 'could not add employee loan');
    return (int)db_insert_id();
}

/**
 * Update employee loan request.
 *
 * @param int $loan_id
 * @param int $loan_type_id
 * @param float $loan_amount
 * @param float $interest_rate
 * @param int $installments
 * @param float $installment_amount
 * @param string $loan_date
 * @param string $first_repayment
 * @param string $notes
 * @return bool
 */
function update_employee_loan($loan_id, $loan_type_id, $loan_amount, $interest_rate, $installments, $installment_amount, $loan_date, $first_repayment, $notes='') {
    $loan_date_sql = input_date_to_sql_date($loan_date);
    $first_repayment_sql = input_date_to_sql_date($first_repayment);
    if ($loan_date_sql === '' || $first_repayment_sql === '' || (int)$installments <= 0
        || !loan_has_valid_repayment_start_date($loan_date_sql, $first_repayment_sql))
        return false;

    // For pending loans (status=0), keep outstanding_amount in sync with loan_amount.
    // Active loans (status=1) have their outstanding managed by apply_loan_repayment().
    $sql = "UPDATE ".TB_PREF."employee_loans SET
        loan_type_id = ".db_escape((int)$loan_type_id).",
        loan_amount = ".db_escape((float)$loan_amount).",
        outstanding_amount = CASE WHEN status = 0 THEN ".db_escape((float)$loan_amount)." ELSE outstanding_amount END,
        interest_rate = ".db_escape((float)$interest_rate).",
        installments = ".db_escape((int)$installments).",
        installment_amount = ".db_escape((float)$installment_amount).",
        loan_date = ".db_escape($loan_date_sql).",
        first_repayment = ".db_escape($first_repayment_sql).",
        notes = ".db_escape($notes)."
        WHERE loan_id = ".db_escape((int)$loan_id)." AND status IN (0, 1)";

    return (bool)db_query($sql, 'could not update employee loan');
}

/**
 * Get one employee loan.
 *
 * @param int $loan_id
 * @return array|false
 */
function get_employee_loan($loan_id) {
    $sql = "SELECT l.*, lt.loan_type_name, lt.loan_type_code, lt.account_code, lt.interest_account,
        TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name
        FROM ".TB_PREF."employee_loans l
        LEFT JOIN ".TB_PREF."loan_types lt ON lt.loan_type_id = l.loan_type_id
        LEFT JOIN ".TB_PREF."employees e ON e.employee_id = l.employee_id
        WHERE l.loan_id = ".db_escape((int)$loan_id);
    $result = db_query($sql, 'could not get employee loan');
    return db_fetch_assoc($result);
}

/**
 * Lock and return one employee loan row for a guarded terminal transition.
 *
 * @param int $loan_id
 * @return array|false
 */
function get_employee_loan_for_update($loan_id) {
    $sql = "SELECT * FROM ".TB_PREF."employee_loans
        WHERE loan_id = ".db_escape((int)$loan_id)."
        FOR UPDATE";
    $result = db_query($sql, 'could not lock employee loan');

    return $result ? db_fetch($result) : false;
}

/**
 * Get employee loans list.
 *
 * @param string $employee_id
 * @param int|null $status
 * @return resource
 */
function get_employee_loans($employee_id='', $status=null) {
    $sql = "SELECT l.*, lt.loan_type_name,
        TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,''))) employee_name
        FROM ".TB_PREF."employee_loans l
        LEFT JOIN ".TB_PREF."loan_types lt ON lt.loan_type_id = l.loan_type_id
        LEFT JOIN ".TB_PREF."employees e ON e.employee_id = l.employee_id
        WHERE 1=1";

    if ($employee_id !== '' && $employee_id !== ALL_TEXT)
        $sql .= " AND l.employee_id = ".db_escape($employee_id);

    if ($status !== null && $status !== '')
        $sql .= " AND l.status = ".db_escape((int)$status);

    $sql .= " ORDER BY l.loan_date DESC, l.loan_id DESC";
    return db_query($sql, 'could not get employee loans');
}

/**
 * Delete pending loan request.
 *
 * @param int $loan_id
 * @return bool
 */
function delete_employee_loan($loan_id) {
    // Verify the loan is actually pending before touching any data.
    $check = db_query("SELECT loan_id FROM ".TB_PREF."employee_loans WHERE loan_id = ".db_escape((int)$loan_id)." AND status = 0", 'could not check loan status');
    if (!db_fetch_assoc($check))
        return false;

    begin_transaction();
    db_query("DELETE FROM ".TB_PREF."loan_repayments WHERE loan_id = ".db_escape((int)$loan_id), 'could not delete loan repayments');
    db_query("DELETE FROM ".TB_PREF."employee_loans WHERE loan_id = ".db_escape((int)$loan_id)." AND status = 0", 'could not delete employee loan');
    $deleted = db_num_affected_rows() > 0;
    commit_transaction();

    return $deleted;
}

/**
 * Add one repayment schedule row.
 *
 * @param int $loan_id
 * @param int $installment_no
 * @param string $due_date_sql
 * @param float $principal_amount
 * @param float $interest_amount
 * @return int
 */
function add_loan_repayment_row($loan_id, $installment_no, $due_date_sql, $principal_amount, $interest_amount) {
    $total = (float)$principal_amount + (float)$interest_amount;
    $sql = "INSERT INTO ".TB_PREF."loan_repayments
        (loan_id, installment_no, due_date, principal_amount, interest_amount, total_amount, paid_amount, status)
        VALUES (
            ".db_escape((int)$loan_id).",
            ".db_escape((int)$installment_no).",
            ".db_escape($due_date_sql).",
            ".db_escape((float)$principal_amount).",
            ".db_escape((float)$interest_amount).",
            ".db_escape((float)$total).",
            0,
            0
        )";

    db_query($sql, 'could not add loan repayment row');
    return (int)db_insert_id();
}

/**
 * Generate repayment schedule for a loan.
 *
 * @param int $loan_id
 * @return bool
 */
function generate_loan_repayment_schedule($loan_id) {
    $loan = get_employee_loan($loan_id);
    if (!$loan)
        return false;

    $installments = max((int)$loan['installments'], 1);
    $loan_amount = (float)$loan['loan_amount'];
    $interest_rate = (float)$loan['interest_rate'];
    $first_date = input_date_to_sql_date($loan['first_repayment']);
    if ($first_date === '')
        return false;

    $total_interest = $loan_amount * $interest_rate / 100;
    $principal_each = round2($loan_amount / $installments, user_price_dec());
    $interest_each = round2($total_interest / $installments, user_price_dec());

    begin_transaction();
    db_query("DELETE FROM ".TB_PREF."loan_repayments WHERE loan_id = ".db_escape((int)$loan_id)." AND status = 0", 'could not reset scheduled repayments');

    $current = new DateTime($first_date);
    for ($index = 1; $index <= $installments; $index++) {
        $principal = $principal_each;
        $interest = $interest_each;

        if ($index === $installments) {
            // Absorb cumulative rounding errors in both principal and interest on the last row.
            $scheduled_sql = "SELECT IFNULL(SUM(principal_amount),0) p, IFNULL(SUM(interest_amount),0) i FROM ".TB_PREF."loan_repayments WHERE loan_id = ".db_escape((int)$loan_id);
            $scheduled_result = db_query($scheduled_sql, 'could not aggregate scheduled amounts');
            $scheduled_row = db_fetch_assoc($scheduled_result);
            $principal = round2($loan_amount - (float)$scheduled_row['p'], user_price_dec());
            $interest  = round2($total_interest - (float)$scheduled_row['i'], user_price_dec());
        }

        add_loan_repayment_row((int)$loan_id, $index, $current->format('Y-m-d'), $principal, $interest);
        $current->modify('+1 month');
    }

    commit_transaction();
    return true;
}

/**
 * Approve loan and create repayment schedule.
 *
 * @param int $loan_id
 * @param string $approved_by
 * @return bool
 */
function approve_employee_loan($loan_id, $approved_by='') {
    begin_transaction();
    $sql = "UPDATE ".TB_PREF."employee_loans SET
        status = 1,
        approved_by = ".(trim((string)$approved_by) === '' ? 'NULL' : db_escape($approved_by)).",
        approval_date = CURDATE()
        WHERE loan_id = ".db_escape((int)$loan_id)." AND status = 0";
    db_query($sql, 'could not approve employee loan');
    if (db_num_affected_rows() !== 1) {
        cancel_transaction();
        return false;
    }

    $ok = generate_loan_repayment_schedule((int)$loan_id);
    if (!$ok) {
        cancel_transaction();
        return false;
    }

    // Sync outstanding_amount to the actual repayment schedule total (includes interest).
    $total_sql = "SELECT IFNULL(SUM(total_amount),0) tot FROM ".TB_PREF."loan_repayments WHERE loan_id = ".db_escape((int)$loan_id);
    $total_result = db_query($total_sql, 'could not sum repayment schedule');
    $total_row = db_fetch_assoc($total_result);
    db_query("UPDATE ".TB_PREF."employee_loans SET outstanding_amount = ".db_escape((float)$total_row['tot'])."
        WHERE loan_id = ".db_escape((int)$loan_id), 'could not sync outstanding amount after approve');

    commit_transaction();

    return true;
}

/**
 * Cancel loan request/loan.
 *
 * @param int $loan_id
 * @return bool
 */
function cancel_employee_loan($loan_id) {
    $sql = "UPDATE ".TB_PREF."employee_loans SET status = 3 WHERE loan_id = ".db_escape((int)$loan_id)." AND status IN (0,1)";
    return (bool)db_query($sql, 'could not cancel employee loan');
}

/**
 * Mark loan as cancelled by approval rejection/cancellation.
 *
 * @param int $loan_id
 * @return bool
 */
function mark_employee_loan_cancelled_by_approval($loan_id) {
    $sql = "UPDATE ".TB_PREF."employee_loans
        SET status = 3
        WHERE loan_id = ".db_escape((int)$loan_id)."
            AND status = 0";
    db_query($sql, 'could not set cancelled status for employee loan');

    return db_num_affected_rows() > 0;
}

/**
 * Check whether a loan already has a pending core approval draft.
 *
 * @param int $loan_id
 * @return bool
 */
function has_pending_loan_request_approval($loan_id) {
    $loan_id = (int)$loan_id;
    if ($loan_id <= 0)
        return false;

    $sql = "SELECT draft_data FROM ".TB_PREF."approval_drafts
        WHERE trans_type = ".ST_LOAN_REQUEST."
            AND status = ".APPROVAL_STATUS_PENDING."
        ORDER BY id DESC";
    $result = db_query($sql, 'could not check pending loan request approval draft');
    while ($row = db_fetch($result)) {
        $source = html_entity_decode(
            (string)$row['draft_data'],
            ENT_QUOTES,
            isset($_SESSION['language']->encoding)
                ? $_SESSION['language']->encoding
                : 'UTF-8'
        );
        $draft_data = json_decode($source, true);
        if (is_array($draft_data)
            && isset($draft_data['loan_id'])
            && (int)$draft_data['loan_id'] === $loan_id
        ) {
            return true;
        }
    }

    return false;
}

/**
 * Build approval draft payload for a loan request.
 *
 * @param int $loan_id
 * @return array|false
 */
function get_loan_request_approval_data($loan_id) {
    $loan = get_employee_loan((int)$loan_id);
    if (!$loan)
        return false;

    return array(
        'loan_id' => (int)$loan['loan_id'],
        'employee_id' => $loan['employee_id'],
        'employee_name' => $loan['employee_name'],
        'loan_type_id' => (int)$loan['loan_type_id'],
        'loan_type_name' => isset($loan['loan_type_name']) ? $loan['loan_type_name'] : '',
        'loan_amount' => (float)$loan['loan_amount'],
        'interest_rate' => (float)$loan['interest_rate'],
        'installments' => (int)$loan['installments'],
        'installment_amount' => (float)$loan['installment_amount'],
        'loan_date' => $loan['loan_date'],
        'first_repayment' => $loan['first_repayment'],
        'notes' => isset($loan['notes']) ? $loan['notes'] : '',
    );
}

/**
 * Submit a loan request to core approval workflow.
 *
 * @param int $loan_id
 * @return array|bool
 */
function submit_employee_loan_for_core_approval($loan_id) {
    global $path_to_root;

    $loan = get_employee_loan((int)$loan_id);
    if (!$loan || (int)$loan['status'] !== 0)
        return false;

    if (has_pending_loan_request_approval((int)$loan_id))
        return false;

    if (class_exists('ApprovalWorkflow') && !ApprovalWorkflow::isRegistered(ST_LOAN_REQUEST)) {
        if (isset($path_to_root) && $path_to_root !== '')
            include_once($path_to_root . '/includes/approval/registrations/hrm_approval.inc');
    }

    $approval_registered = class_exists('ApprovalWorkflow') && ApprovalWorkflow::isRegistered(ST_LOAN_REQUEST);
    $approval_amount = (float)$loan['loan_amount'];

    if (!$approval_registered)
        return false;

    $approval = get_approval_workflow_service();
    $draft_data = get_loan_request_approval_data((int)$loan_id);
    if ($draft_data === false)
        return false;

    if (!$approval->isApprovalRequired(ST_LOAN_REQUEST, $approval_amount)) {
        return execute_approved_loan_request($draft_data, 0, 0) === false
            ? false
            : array(
                'status' => 'auto_approved',
                'loan_id' => (int)$loan_id,
            );
    }

    return $approval->submit(
        ST_LOAN_REQUEST,
        $draft_data,
        $approval_amount,
        array(
            'summary' => sprintf(_('Loan Request #%d'), (int)$loan_id),
            'currency' => get_company_pref('curr_default'),
            'person_type' => PT_EMPLOYEE,
            'person_id' => $loan['employee_id'],
            'loc_code' => '',
        )
    );
}

/**
 * Get repayment rows for a loan.
 *
 * @param int $loan_id
 * @param int|null $status
 * @return resource
 */
function get_loan_repayments($loan_id, $status=null) {
    $sql = "SELECT * FROM ".TB_PREF."loan_repayments WHERE loan_id = ".db_escape((int)$loan_id);
    if ($status !== null && $status !== '')
        $sql .= " AND status = ".db_escape((int)$status);
    $sql .= " ORDER BY installment_no";

    return db_query($sql, 'could not get loan repayments');
}

/**
 * Get due loan repayments for employee and period.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return resource
 */
function get_due_loan_repayments($employee_id, $from_date, $to_date, $lock=false) {
    $from_sql = input_date_to_sql_date($from_date);
    $to_sql = input_date_to_sql_date($to_date);

    $sql = "SELECT r.*, l.loan_id, l.employee_id, lt.loan_type_name, lt.account_code
        FROM ".TB_PREF."loan_repayments r
        JOIN ".TB_PREF."employee_loans l ON l.loan_id = r.loan_id
        LEFT JOIN ".TB_PREF."loan_types lt ON lt.loan_type_id = l.loan_type_id
        WHERE l.status = 1
            AND l.employee_id = ".db_escape($employee_id)."
            AND r.status IN (0, 2)
            AND r.due_date >= ".db_escape($from_sql)."
            AND r.due_date <= ".db_escape($to_sql)."
        ORDER BY r.due_date, r.installment_no, r.repayment_id".($lock ? " FOR UPDATE" : "");

    return db_query($sql, 'could not get due loan repayments');
}

/**
 * Get GL account to use for due loan deductions in period.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return string
 */
function get_due_loan_deduction_account($employee_id, $from_date, $to_date) {
    $rows = get_due_loan_repayments($employee_id, $from_date, $to_date);
    while ($row = db_fetch_assoc($rows)) {
        if (!empty($row['account_code']))
            return $row['account_code'];
    }

    return '';
}

/**
 * Get total due loan deduction for period.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return float
 */
function get_total_due_loan_deduction($employee_id, $from_date, $to_date) {
    $from_sql = input_date_to_sql_date($from_date);
    $to_sql = input_date_to_sql_date($to_date);

    $sql = "SELECT IFNULL(SUM(r.total_amount - IFNULL(r.paid_amount, 0)), 0) amount
        FROM ".TB_PREF."loan_repayments r
        JOIN ".TB_PREF."employee_loans l ON l.loan_id = r.loan_id
        WHERE l.status = 1
            AND l.employee_id = ".db_escape($employee_id)."
            AND r.status IN (0, 2)
            AND r.due_date >= ".db_escape($from_sql)."
            AND r.due_date <= ".db_escape($to_sql);
    $result = db_query($sql, 'could not get due loan deduction');
    $row = db_fetch_assoc($result);

    return $row ? (float)$row['amount'] : 0;
}

/**
 * What a payslip deducts for the loans: never more than the pay that is left. The rest stays open on the loan.
 *
 * @param float $due Instalments due in the period
 * @param float $net Pay after all other deductions
 * @return float
 */
function loan_deduction_within_pay($due, $net) {
    return min((float)$due, max((float)$net, 0.0));
}

/**
 * Apply payment for one repayment row.
 *
 * @param int $repayment_id
 * @param float $paid_amount
 * @param string $paid_date
 * @param int $payslip_id
 * @return bool
 */
function apply_loan_repayment($repayment_id, $paid_amount, $paid_date='', $payslip_id=0) {
    $paid_date_sql = input_date_to_sql_date($paid_date);
    if ($paid_date_sql === '')
        $paid_date_sql = date2sql(Today());

    $sql = "SELECT * FROM ".TB_PREF."loan_repayments WHERE repayment_id = ".db_escape((int)$repayment_id);
    $result = db_query($sql, 'could not get repayment row');
    $row = db_fetch_assoc($result);
    if (!$row)
        return false;

    $existing_paid = (float)$row['paid_amount'];
    $total_amount = (float)$row['total_amount'];
    $new_paid = $existing_paid + (float)$paid_amount;
    if ($new_paid > $total_amount)
        $new_paid = $total_amount;

    $status = (floatcmp($new_paid, $total_amount) >= 0) ? 1 : 0;
    $loan_id = (int)$row['loan_id'];

    begin_transaction();
    $update = "UPDATE ".TB_PREF."loan_repayments SET
        paid_amount = ".db_escape($new_paid).",
        paid_date = ".db_escape($paid_date_sql).",
        payslip_id = ".((int)$payslip_id > 0 ? db_escape((int)$payslip_id) : 'payslip_id').",
        status = ".db_escape($status)."
        WHERE repayment_id = ".db_escape((int)$repayment_id);
    db_query($update, 'could not update repayment row');

    $remaining_sql = "SELECT IFNULL(SUM(total_amount - IFNULL(paid_amount, 0)), 0) rem
        FROM ".TB_PREF."loan_repayments WHERE loan_id = ".db_escape($loan_id)." AND status IN (0,2)";
    $remaining_result = db_query($remaining_sql, 'could not calculate loan outstanding');
    $remaining_row = db_fetch_assoc($remaining_result);
    $outstanding = max((float)$remaining_row['rem'], 0);

    $loan_status = (floatcmp($outstanding, 0) == 0) ? 2 : 1;
    $loan_update = "UPDATE ".TB_PREF."employee_loans SET
        outstanding_amount = ".db_escape($outstanding).",
        status = ".db_escape($loan_status)."
        WHERE loan_id = ".db_escape($loan_id);
    db_query($loan_update, 'could not update loan outstanding');

    commit_transaction();
    return true;
}

/**
 * Mark due repayments as paid by payslip deduction.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @param int $payslip_id
 * @param float $deduction Approved loan line amount
 * @param string $account Approved line's receivable account
 * @param bool $pay_used_up The deductions took the whole pay, so the loan line can be lower than what is due
 * @return float|false False requires rollback of the owning payroll transaction.
 */
function mark_loan_repayments_paid_by_payslip($employee_id, $from_date, $to_date, $payslip_id=0,
    $deduction=null, $account='', $pay_used_up=false)
{
    if (empty($GLOBALS['transaction_level']) || $payslip_id <= 0 || !is_numeric($deduction) || $deduction < 0)
        return false;

    if ($pay_used_up && $deduction <= 0.000001)
        return 0.0;

    $rows = get_due_loan_repayments($employee_id, $from_date, $to_date, true);
    if (!$rows)
        return false;
    $total = 0.0;
    $payments = array();
    $loans = array();
    while ($row = db_fetch_assoc($rows)) {
        $due = (float)$row['total_amount'] - (float)$row['paid_amount'];
        if ($due <= 0 || !empty($row['payslip_id']) || $account === '' || (string)$row['account_code'] !== $account)
            return false;
        $payments[(int)$row['repayment_id']] = $due;
        $loans[(int)$row['loan_id']] = true;
        $total += $due;
    }
    if ($deduction - $total > 0.000001 || ($total - $deduction > 0.000001 && !$pay_used_up))
        return false;

    // Recomputing outstanding from a partial schedule would erase principal.
    foreach ($loans as $loan_id => $unused) {
        $schedule = db_query("SELECT l.installments,l.outstanding_amount,r.installment_no,r.total_amount,
                r.paid_amount,r.status FROM ".TB_PREF."employee_loans l
            JOIN ".TB_PREF."loan_repayments r ON r.loan_id=l.loan_id
            WHERE l.loan_id=".$loan_id." ORDER BY r.installment_no FOR UPDATE",
            'Could not check the loan repayment schedule');
        if (!$schedule)
            return false;
        $remaining = 0.0;
        $count = 0;
        while ($item = db_fetch_assoc($schedule)) {
            $loan = $item;
            $balance = (float)$item['total_amount'] - (float)$item['paid_amount'];
            if ((int)$item['installment_no'] !== ++$count || $balance < -0.000001
                || ((int)$item['status'] === 1 && abs($balance) > 0.000001))
                return false;
            $remaining += $balance;
        }
        if (!$count || $count !== (int)$loan['installments'] || abs($remaining - $loan['outstanding_amount']) > 0.000001)
            return false;
    }
    // The oldest instalment first.
    $left = (float)$deduction;
    foreach ($payments as $repayment_id => $due) {
        $paid = min($due, $left);
        if ($paid <= 0.000001)
            break;
        if (!apply_loan_repayment($repayment_id, $paid, $to_date, (int)$payslip_id))
            return false;
        $left -= $paid;
    }
    return (float)$deduction;
}

/**
 * SQL for the loan report pager, newest loan first. The pager takes its columns in this order, so a field without a
 * column comes last.
 *
 * @param string $employee_id One employee, or '' / ALL_TEXT for all
 * @return string SQL with loan_id, employee_label, loan_type_name, the loan amounts, status and employee_id
 */
function get_sql_for_loan_report($employee_id) {
	$sql = "SELECT l.loan_id,
        CONCAT(l.employee_id, ' ', TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,'')))) employee_label,
        lt.loan_type_name,
        l.loan_date,
        l.loan_amount,
        l.outstanding_amount,
        l.installments,
        l.status,
        l.employee_id
    FROM ".TB_PREF."employee_loans l
    LEFT JOIN ".TB_PREF."loan_types lt ON lt.loan_type_id = l.loan_type_id
    LEFT JOIN ".TB_PREF."employees e ON e.employee_id = l.employee_id
    WHERE 1=1";

	if ($employee_id !== '' && $employee_id !== ALL_TEXT)
		$sql .= " AND l.employee_id = ".db_escape($employee_id);

	$sql .= " ORDER BY l.loan_date DESC, l.loan_id DESC";
	return $sql;
}

/**
 * Build loan inquiry SQL for the selected employee and date range.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return string
 */
function get_employee_loan_inquiry_sql($employee_id, $from_date, $to_date) {
    $where = array("l.employee_id = ".db_escape($employee_id));
    if ($from_date !== '')
        $where[] = "l.loan_date >= ".db_escape(input_date_to_sql_date($from_date));
    if ($to_date !== '')
        $where[] = "l.loan_date <= ".db_escape(input_date_to_sql_date($to_date));

    return "SELECT l.loan_id,
            lt.loan_type_name,
            l.loan_date,
            l.loan_amount,
            l.outstanding_amount,
            l.status
        FROM ".TB_PREF."employee_loans l
        LEFT JOIN ".TB_PREF."loan_types lt ON lt.loan_type_id = l.loan_type_id
        WHERE ".implode(' AND ', $where)."
        ORDER BY l.loan_date DESC, l.loan_id DESC";
}

/**
 * Build loan repayment inquiry SQL for the selected employee and date range.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return string
 */
function get_employee_repayment_inquiry_sql($employee_id, $from_date, $to_date) {
    $where = array("l.employee_id = ".db_escape($employee_id));
    if ($from_date !== '')
        $where[] = "r.due_date >= ".db_escape(input_date_to_sql_date($from_date));
    if ($to_date !== '')
        $where[] = "r.due_date <= ".db_escape(input_date_to_sql_date($to_date));

        return "SELECT r.repayment_id,
            r.loan_id,
            lt.loan_type_name,
            r.installment_no,
            r.due_date,
            r.total_amount,
            r.paid_amount,
            (r.total_amount - IFNULL(r.paid_amount, 0)) AS outstanding_amount,
            r.status
        FROM ".TB_PREF."loan_repayments r
        JOIN ".TB_PREF."employee_loans l ON l.loan_id = r.loan_id
        LEFT JOIN ".TB_PREF."loan_types lt ON lt.loan_type_id = l.loan_type_id
        WHERE ".implode(' AND ', $where)."
        ORDER BY r.due_date DESC, r.repayment_id DESC";
}

/**
 * The total and paid amount of one loan repayment installment.
 *
 * @param int $repayment_id Repayment
 * @return array|false|null Row with total_amount and paid_amount, or a false/null value when there is none
 */
function get_loan_repayment_amounts($repayment_id) {
	$sql = "SELECT total_amount, paid_amount FROM ".TB_PREF."loan_repayments WHERE repayment_id = ".db_escape($repayment_id);
	$result = db_query($sql, 'could not get repayment amount');
	return db_fetch_assoc($result);
}
