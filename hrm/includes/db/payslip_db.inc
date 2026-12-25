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
 * Get fallback header columns for the standard payslips schema.
 *
 * @return array
 */
function payslip_default_header_columns() {
	return array_fill_keys(array(
		'payslip_id', 'payroll_period_id', 'trans_no', 'reference', 'employee_id',
		'tran_date', 'from_date', 'to_date', 'department_id', 'position_id',
		'grade_id', 'basic_salary', 'total_earnings', 'gross_salary',
		'total_deductions', 'net_salary', 'employer_contributions', 'total_cost',
		'working_days', 'worked_days', 'overtime_hours', 'leave_days',
		'absent_days', 'leaves', 'deductable_leaves', 'loan_deduction',
		'payable_amount', 'salary_amount', 'status', 'payment_trans_no', 'notes',
		'custom_data'
	), true);
}

/**
 * Get fallback detail columns for the standard payslip_details schema.
 *
 * @return array
 */
function payslip_default_detail_columns() {
	return array_fill_keys(array(
		'detail_id', 'payslip_id', 'element_id', 'element_name', 'element_category',
		'is_deduction', 'amount_type', 'base_amount', 'rate', 'calculated_amount',
		'adjusted_amount', 'final_amount', 'account_code', 'formula_used',
		'is_taxable', 'display_order', 'memo'
	), true);
}

/**
 * Resolve payslip header table name for current installation.
 *
 * @return string|false
 */
function payslip_header_table() {
	static $table_name = null;

	if ($table_name !== null)
		return $table_name;

	if (db_table_exists('payslips')) {
		$table_name = 'payslips';
		return $table_name;
	}

	$table_name = false;
	return false;
}

/**
 * Get table columns as associative map: column_name => true.
 *
 * @param string $table_name Table name without prefix.
 * @return array
 */
function payslip_table_columns($table_name) {
	static $cache = array();

	if (isset($cache[$table_name]))
		return $cache[$table_name];

	$columns = array();
	if (!db_table_exists($table_name)) {
		$cache[$table_name] = $columns;
		return $columns;
	}

	$sql = "SHOW COLUMNS FROM ".TB_PREF.$table_name;
	$result = db_query($sql);
	while ($row = db_fetch_assoc($result))
		$columns[$row['Field']] = true;

	$cache[$table_name] = $columns;
	return $columns;
}

/**
 * Check whether a column exists in a table.
 *
 * @param string $table_name Table name without prefix.
 * @param string $column_name Column name.
 * @return bool
 */
function payslip_has_column($table_name, $column_name) {
	$columns = payslip_table_columns($table_name);
	return isset($columns[$column_name]);
}

/**
 * Get current user id for audit columns when available.
 *
 * @return int|null
 */
function payslip_current_user_id() {
	if (!isset($_SESSION['wa_current_user']))
		return null;

	$user = $_SESSION['wa_current_user'];
	if (isset($user->user) && is_numeric($user->user))
		return (int)$user->user;
	if (isset($user->id) && is_numeric($user->id))
		return (int)$user->id;

	return null;
}

/**
 * Return the numeric paid status value used by payslips.
 *
 * @return int
 */
function payslip_paid_status_value() {
	return 3;
}

/**
 * Return the numeric voided status value used by payslips.
 *
 * @return int
 */
function payslip_voided_status_value() {
	return 6;
}

/**
 * Normalize a payslip status payload to an integer value.
 *
 * @param mixed $payslip_or_status
 * @return int
 */
function payslip_status_value($payslip_or_status) {
	if (is_array($payslip_or_status) && isset($payslip_or_status['status']))
		return (int)$payslip_or_status['status'];

	if (is_numeric($payslip_or_status))
		return (int)$payslip_or_status;

	return 0;
}

/**
 * Check whether a payslip is already paid.
 *
 * @param mixed $payslip_or_status
 * @return bool
 */
function payslip_is_paid($payslip_or_status) {
	$status = payslip_status_value($payslip_or_status);
	return $status >= payslip_paid_status_value() && $status < payslip_voided_status_value();
}

/**
 * Check whether a payslip has been voided.
 *
 * @param mixed $payslip_or_status
 * @return bool
 */
function payslip_is_voided($payslip_or_status) {
	if (is_array($payslip_or_status)) {
		foreach (array('voided', 'is_voided', 'inactive') as $void_field) {
			if (array_key_exists($void_field, $payslip_or_status)
				&& (int)$payslip_or_status[$void_field] === 1
			)
				return true;
		}

		if (array_key_exists('voided_date', $payslip_or_status)) {
			$voided_date = trim((string)$payslip_or_status['voided_date']);
			if ($voided_date !== '' && $voided_date !== '0000-00-00')
				return true;
		}
	}

	return payslip_status_value($payslip_or_status) === payslip_voided_status_value();
}

/**
 * Build a SQL condition that excludes voided payslip rows when status exists.
 *
 * @param string $table_name
 * @param string $table_alias
 * @return string
 */
function payslip_non_voided_condition($table_name, $table_alias='') {
	if (!$table_name || !payslip_has_column($table_name, 'status'))
		return '1=1';

	$prefix = $table_alias !== '' ? $table_alias.'.' : '';
	return "COALESCE(".$prefix."status, 0) <> ".(int)payslip_voided_status_value();
}

/**
 * Build a date-range overlap condition for payslip inquiry and report filters.
 *
 * @param string $table_name Table name without prefix.
 * @param string $from_date SQL or user-format start date.
 * @param string $to_date SQL or user-format end date.
 * @param string $table_alias Optional SQL table alias.
 * @return string
 */
function payslip_period_overlap_condition($table_name, $from_date, $to_date, $table_alias='') {
	$from_sql = input_date_to_sql_date($from_date);
	$to_sql = input_date_to_sql_date($to_date);
	if (!$table_name || $from_sql === '' || $to_sql === '')
		return '1=0';

	$prefix = $table_alias !== '' ? $table_alias.'.' : '';
	if (payslip_has_column($table_name, 'from_date') && payslip_has_column($table_name, 'to_date')) {
		return $prefix."from_date <= ".db_escape($to_sql)
			." AND ".$prefix."`to_date` >= ".db_escape($from_sql);
	}

	$date_column = payslip_has_column($table_name, 'tran_date') ? 'tran_date'
		: (payslip_has_column($table_name, 'from_date') ? 'from_date' : '`to_date`');
	return $prefix.$date_column." >= ".db_escape($from_sql)
		." AND ".$prefix.$date_column." <= ".db_escape($to_sql);
}

/**
 * Resolve the payable amount for a payslip row.
 *
 * @param mixed $payslip
 * @return float
 */
function payslip_payable_amount($payslip) {
	if (!is_array($payslip))
		return 0;

	if (isset($payslip['payable_amount']) && is_numeric($payslip['payable_amount']))
		return (float)$payslip['payable_amount'];
	if (isset($payslip['net_salary']) && is_numeric($payslip['net_salary']))
		return (float)$payslip['net_salary'];

	return 0;
}

/**
 * Check whether a payslip requires a positive employee payment.
 *
 * @param mixed $payslip
 * @return bool
 */
function payslip_requires_payment($payslip) {
	if (!is_array($payslip))
		return true;

	return payslip_payable_amount($payslip) > 0;
}

/**
 * Format a human-readable payslip payment status label.
 *
 * @param mixed $payslip_or_status
 * @param mixed $payment_trans_no
 * @return string
 */
function payslip_payment_status_label($payslip_or_status, $payment_trans_no=null) {
	if (is_array($payslip_or_status) && $payment_trans_no === null && isset($payslip_or_status['payment_trans_no']))
		$payment_trans_no = $payslip_or_status['payment_trans_no'];

	if (payslip_is_voided($payslip_or_status))
		return _('Voided');
	if (is_array($payslip_or_status) && !payslip_requires_payment($payslip_or_status))
		return _('No Payment Due');

	$label = payslip_is_paid($payslip_or_status) ? _('Paid') : _('Pending');
	if ($label === _('Paid') && !empty($payment_trans_no))
		$label .= ' #'.(int)$payment_trans_no;

	return $label;
}

/**
 * Build employee condition for current payslip header table.
 *
 * @param string $employee_id
 * @param string $table_alias Optional table alias.
 * @return string
 */
function payslip_employee_where($employee_id, $table_alias='') {
	$prefix = $table_alias !== '' ? $table_alias.'.' : '';

	return $prefix."employee_id = ".db_escape($employee_id);
}

/**
 * Save payslip header + details from payslip_doc.
 *
 * @param payslip_doc $payslip_doc
 * @return int|false
 */
function add_payslip(&$payslip_doc) {
	$table_name = payslip_header_table();
	if (!$table_name)
		$table_name = 'payslips';
	if (!is_object($payslip_doc))
		return false;

	$columns = payslip_table_columns($table_name);
	if (empty($columns) && $table_name == 'payslips')
		$columns = payslip_default_header_columns();
	if (empty($columns))
		return false;

	$from_date = input_date_to_sql_date(isset($payslip_doc->from_date) ? $payslip_doc->from_date : '');
	$to_date = input_date_to_sql_date(isset($payslip_doc->to_date) ? $payslip_doc->to_date : '');
	$tran_date = input_date_to_sql_date(isset($payslip_doc->tran_date) ? $payslip_doc->tran_date : Today());

	$fields = array();
	$values = array();

	if (isset($columns['employee_id'])) {
		$fields[] = 'employee_id';
		$values[] = db_escape($payslip_doc->employee_id);
	}
	if (isset($columns['payroll_period_id'])) {
		$payroll_period_id = isset($payslip_doc->payroll_period_id) ? (int)$payslip_doc->payroll_period_id : 0;
		$fields[] = 'payroll_period_id';
		$values[] = $payroll_period_id > 0 ? db_escape($payroll_period_id) : 'NULL';
	}
	if (isset($columns['from_date']) && $from_date !== '') {
		$fields[] = 'from_date';
		$values[] = db_escape($from_date);
	}
	if (isset($columns['to_date']) && $to_date !== '') {
		$fields[] = '`to_date`';
		$values[] = db_escape($to_date);
	}
	if (isset($columns['tran_date'])) {
		$fields[] = 'tran_date';
		$values[] = db_escape($tran_date);
	}
	if (isset($columns['generated_date'])) {
		$fields[] = 'generated_date';
		$values[] = db_escape($tran_date);
	}
	if (isset($columns['reference'])) {
		$fields[] = 'reference';
		$values[] = db_escape($payslip_doc->reference);
	}
	if (isset($columns['department_id']) && isset($payslip_doc->employee['department_id'])) {
		$fields[] = 'department_id';
		$values[] = db_escape((int)$payslip_doc->employee['department_id']);
	}
	if (isset($columns['position_id']) && isset($payslip_doc->employee['position_id'])) {
		$fields[] = 'position_id';
		$values[] = db_escape((int)$payslip_doc->employee['position_id']);
	}
	if (isset($columns['grade_id']) && isset($payslip_doc->employee['grade_id'])) {
		$fields[] = 'grade_id';
		$values[] = db_escape((int)$payslip_doc->employee['grade_id']);
	}
	if (isset($columns['basic_salary'])) {
		$fields[] = 'basic_salary';
		$values[] = db_escape((float)$payslip_doc->basic_salary);
	}
	if (isset($columns['total_earnings'])) {
		$fields[] = 'total_earnings';
		$values[] = db_escape((float)$payslip_doc->total_earnings);
	}
	if (isset($columns['gross_salary'])) {
		$fields[] = 'gross_salary';
		$values[] = db_escape((float)$payslip_doc->gross_salary);
	}
	if (isset($columns['salary_amount'])) {
		$fields[] = 'salary_amount';
		$values[] = db_escape((float)$payslip_doc->gross_salary);
	}
	if (isset($columns['total_deductions'])) {
		$fields[] = 'total_deductions';
		$values[] = db_escape((float)$payslip_doc->total_deductions);
	}
	if (isset($columns['net_salary'])) {
		$fields[] = 'net_salary';
		$values[] = db_escape((float)$payslip_doc->net_salary);
	}
	if (isset($columns['currency_code'])) {
		$fields[] = 'currency_code';
		$values[] = db_escape(isset($payslip_doc->currency_code) ? $payslip_doc->currency_code : '');
	}
	if (isset($columns['exchange_rate'])) {
		$fields[] = 'exchange_rate';
		$values[] = db_escape(isset($payslip_doc->exchange_rate) ? (float)$payslip_doc->exchange_rate : 1);
	}
	if (isset($columns['net_salary_home'])) {
		$fields[] = 'net_salary_home';
		$values[] = db_escape(isset($payslip_doc->net_salary_home) ? (float)$payslip_doc->net_salary_home : (float)$payslip_doc->net_salary);
	}
	if (isset($columns['payable_amount'])) {
		$fields[] = 'payable_amount';
		$values[] = db_escape((float)$payslip_doc->net_salary);
	}
	if (isset($columns['employer_contributions'])) {
		$fields[] = 'employer_contributions';
		$values[] = db_escape((float)$payslip_doc->employer_contributions);
	}
	if (isset($columns['total_cost'])) {
		$fields[] = 'total_cost';
		$values[] = db_escape((float)$payslip_doc->total_cost);
	}
	if (isset($columns['working_days'])) {
		$fields[] = 'working_days';
		$values[] = db_escape(isset($payslip_doc->working_days) ? (float)$payslip_doc->working_days : 0);
	}
	if (isset($columns['worked_days'])) {
		$fields[] = 'worked_days';
		$values[] = db_escape(isset($payslip_doc->worked_days) ? (float)$payslip_doc->worked_days : 0);
	}
	if (isset($columns['overtime_hours'])) {
		$fields[] = 'overtime_hours';
		$values[] = db_escape(isset($payslip_doc->overtime_hours) ? (float)$payslip_doc->overtime_hours : 0);
	}
	if (isset($columns['leave_days'])) {
		$fields[] = 'leave_days';
		$values[] = db_escape(isset($payslip_doc->leave_days) ? (float)$payslip_doc->leave_days : 0);
	}
	if (isset($columns['absent_days'])) {
		$fields[] = 'absent_days';
		$values[] = db_escape(isset($payslip_doc->absent_days) ? (float)$payslip_doc->absent_days : 0);
	}
	if (isset($columns['loan_deduction'])) {
		$fields[] = 'loan_deduction';
		$values[] = db_escape(isset($payslip_doc->loan_deduction) ? (float)$payslip_doc->loan_deduction : 0);
	}
	if (isset($columns['status'])) {
		$fields[] = 'status';
		$values[] = db_escape(isset($payslip_doc->status) ? (int)$payslip_doc->status : 0);
	}
	if (isset($columns['gl_trans_no'])) {
		$fields[] = 'gl_trans_no';
		$values[] = db_escape((int)$payslip_doc->gl_trans_no);
	}
	if (isset($columns['trans_no'])) {
		$fields[] = 'trans_no';
		$values[] = db_escape((int)$payslip_doc->gl_trans_no);
	}
	if (isset($columns['created_by'])) {
		$user_id = payslip_current_user_id();
		if ($user_id !== null) {
			$fields[] = 'created_by';
			$values[] = db_escape($user_id);
		}
	}
	if (isset($columns['created_date'])) {
		$fields[] = 'created_date';
		$values[] = "NOW()";
	}
	if (isset($columns['notes'])) {
		$fields[] = 'notes';
		$values[] = db_escape(isset($payslip_doc->comments) ? $payslip_doc->comments : '');
	}

	if (empty($fields))
		return false;

	begin_transaction();

	$sql = "INSERT INTO ".TB_PREF.$table_name." (".implode(', ', $fields).") VALUES (".implode(', ', $values).")";
	$result = db_query($sql, 'could not add payslip header');
	if (!$result)
		return false;

	$payslip_id = db_insert_id();
	if (!$payslip_id)
		$payslip_id = isset($payslip_doc->payslip_id) ? (int)$payslip_doc->payslip_id : 0;
	if (!$payslip_id && isset($columns['trans_no'])) {
		$lookup_sql = "SELECT payslip_id FROM ".TB_PREF.$table_name." WHERE trans_no = ".db_escape((int)$payslip_doc->gl_trans_no)." ORDER BY payslip_id DESC LIMIT 1";
		$lookup_result = db_query($lookup_sql);
		if ($lookup_result) {
			$lookup_row = db_fetch($lookup_result);
			if ($lookup_row && isset($lookup_row['payslip_id']))
				$payslip_id = (int)$lookup_row['payslip_id'];
		}
	}

	if ($payslip_id && db_table_exists('payslip_details') && !empty($payslip_doc->lines)) {
		$detail_columns = payslip_table_columns('payslip_details');
		if (empty($detail_columns))
			$detail_columns = payslip_default_detail_columns();
		foreach ($payslip_doc->lines as $line) {
			$d_fields = array();
			$d_values = array();

			if (isset($detail_columns['payslip_id'])) {
				$d_fields[] = 'payslip_id';
				$d_values[] = db_escape($payslip_id);
			}
			if (isset($detail_columns['element_id'])) {
				$d_fields[] = 'element_id';
				$d_values[] = db_escape((int)$line->element_id);
			}
			if (isset($detail_columns['element_name'])) {
				$d_fields[] = 'element_name';
				$d_values[] = db_escape($line->element_name);
			}
			if (isset($detail_columns['element_category'])) {
				$d_fields[] = 'element_category';
				$d_values[] = db_escape((int)$line->element_category);
			}
			if (isset($detail_columns['is_deduction'])) {
				$d_fields[] = 'is_deduction';
				$d_values[] = db_escape((int)!empty($line->is_deduction));
			}
			if (isset($detail_columns['amount_type'])) {
				$d_fields[] = 'amount_type';
				$d_values[] = db_escape((int)$line->amount_type);
			}
			if (isset($detail_columns['base_amount'])) {
				$d_fields[] = 'base_amount';
				$d_values[] = db_escape((float)$line->base_amount);
			}
			if (isset($detail_columns['rate'])) {
				$d_fields[] = 'rate';
				$d_values[] = db_escape((float)$line->rate);
			}
			if (isset($detail_columns['calculated_amount'])) {
				$d_fields[] = 'calculated_amount';
				$d_values[] = db_escape((float)$line->calculated_amount);
			}
			if (isset($detail_columns['adjusted_amount'])) {
				$d_fields[] = 'adjusted_amount';
				$d_values[] = 'NULL';
			}
			if (isset($detail_columns['final_amount'])) {
				$d_fields[] = 'final_amount';
				$d_values[] = db_escape((float)$line->final_amount);
			}
			if (isset($detail_columns['account_code'])) {
				$d_fields[] = 'account_code';
				$d_values[] = db_escape($line->account_code);
			}
			if (isset($detail_columns['formula_used'])) {
				$d_fields[] = 'formula_used';
				$d_values[] = db_escape($line->formula_used);
			}
			if (isset($detail_columns['is_taxable'])) {
				$d_fields[] = 'is_taxable';
				$d_values[] = db_escape((int)!empty($line->is_taxable));
			}
			if (isset($detail_columns['display_order'])) {
				$d_fields[] = 'display_order';
				$d_values[] = db_escape((int)$line->display_order);
			}

			if (!empty($d_fields)) {
				$dsql = "INSERT INTO ".TB_PREF."payslip_details (".implode(', ', $d_fields).") VALUES (".implode(', ', $d_values).")";
				db_query($dsql, 'could not add payslip detail');
			}
		}
	}

	commit_transaction();
	return (int)$payslip_id;
}

/**
 * Update payslip header fields.
 *
 * @param int $payslip_id
 * @param array $data
 * @return bool
 */
function update_payslip($payslip_id, $data) {
	$table_name = payslip_header_table();
	if (!$table_name || !is_array($data) || empty($data))
		return false;

	// Voiding is a controlled command. Generic header updates must not provide
	// a flag-only bypass around linked GL/bank evidence checks and audit append.
	$void_fields = array('voided', 'is_voided', 'inactive', 'voided_date');
	if ((isset($data['status']) && (int)$data['status'] === payslip_voided_status_value())
		|| count(array_intersect(array_keys($data), $void_fields)) > 0
	)
		return false;

	$columns = payslip_table_columns($table_name);
	$sets = array();
	$date_fields = array('from_date', 'to_date', 'tran_date', 'generated_date', 'voided_date');

	foreach ($data as $field => $value) {
		if (!isset($columns[$field]) || $field == 'payslip_id' || $field == 'payslip_no')
			continue;

		if (in_array($field, $date_fields)) {
			$sql_date = input_date_to_sql_date($value);
			$sets[] = "`".$field."` = ".($sql_date === '' ? 'NULL' : db_escape($sql_date));
		} else {
			$sets[] = $field." = ".(is_null($value) ? 'NULL' : db_escape($value));
		}
	}

	if (empty($sets))
		return false;

	$sql = "UPDATE ".TB_PREF.$table_name." SET ".implode(', ', $sets)." WHERE payslip_id = ".db_escape((int)$payslip_id);
	return (bool)db_query($sql, 'could not update payslip');
}

/**
 * Build the exact compatibility projection for one payslip header.
 *
 * Persisted callers accept only positive identifiers. Negative identifiers are
 * reserved for rollback-only fixtures. The table name is restricted to the
 * single supported payslip header table so callers cannot expand read scope.
 *
 * @param mixed $payslip_id
 * @param string $table_name
 * @return string|false
 */
function get_payslip_projection_sql($payslip_id, $table_name) {
	$payslip_id = (int)$payslip_id;
	$table_name = (string)$table_name;
	if ($payslip_id === 0 || $table_name !== 'payslips')
		return false;

	$fields = "`".implode('`, `', array_keys(payslip_default_header_columns()))."`";
	return "SELECT ".$fields." FROM ".TB_PREF.$table_name
		." WHERE payslip_id = ".db_escape($payslip_id);
}

/**
 * Get one payslip header record.
 *
 * @param int $payslip_id
 * @return array|false
 */
function get_payslip($payslip_id) {
	$table_name = payslip_header_table();
	if (!$table_name)
		return false;

	$sql = get_payslip_projection_sql($payslip_id, $table_name);
	if ($sql === false)
		return false;
	$result = db_query($sql, 'could not get payslip');

	return db_fetch($result);
}

/**
 * Mark a payslip as paid and synchronize the linked payroll period when possible.
 *
 * @param int $payslip_id
 * @param int|null $payment_trans_no
 * @param bool $use_transaction
 * @return bool
 */
function mark_payslip_paid($payslip_id, $payment_trans_no=null, $use_transaction=true) {
	$payslip_id = (int)$payslip_id;
	if ($payslip_id <= 0)
		return false;

	$payslip = get_payslip($payslip_id);
	if (!$payslip || payslip_is_voided($payslip))
		return false;

	$data = array();
	if (!payslip_is_paid($payslip))
		$data['status'] = payslip_paid_status_value();

	if ($payment_trans_no !== null) {
		$payment_trans_no = (int)$payment_trans_no;
		$current_trans_no = isset($payslip['payment_trans_no']) ? (int)$payslip['payment_trans_no'] : 0;

		if ($payment_trans_no > 0 && $current_trans_no !== $payment_trans_no)
			$data['payment_trans_no'] = $payment_trans_no;
		elseif ($payment_trans_no <= 0 && $current_trans_no > 0)
			$data['payment_trans_no'] = null;
	}

	if ($use_transaction)
		begin_transaction();

	$ok = true;
	if (!empty($data))
		$ok = update_payslip($payslip_id, $data);
	if ($ok && !empty($payslip['payroll_period_id']) && function_exists('sync_payroll_period_payment_status'))
		$ok = sync_payroll_period_payment_status((int)$payslip['payroll_period_id']);

	if (!$ok) {
		if ($use_transaction)
			cancel_transaction();
		return false;
	}

	if ($use_transaction)
		commit_transaction();
	return true;
}

/**
 * Build the exact compatibility projection for one payslip's line details.
 *
 * Persisted callers accept only positive identifiers. Negative identifiers are
 * reserved for rollback-only fixtures. The table name is restricted to the
 * single supported detail table so callers cannot expand read scope.
 *
 * @param mixed $payslip_id
 * @param string $table_name
 * @return string|false
 */
function get_payslip_detail_projection_sql($payslip_id, $table_name) {
	$payslip_id = (int)$payslip_id;
	$table_name = (string)$table_name;
	if ($payslip_id === 0 || $table_name !== 'payslip_details')
		return false;

	$fields = implode(', ', array_keys(payslip_default_detail_columns()));
	return "SELECT ".$fields." FROM ".TB_PREF.$table_name
		." WHERE payslip_id = ".db_escape($payslip_id)." ORDER BY display_order, detail_id";
}

/**
 * Get line details for a payslip.
 *
 * @param int $payslip_id
 * @return resource|false
 */
function get_payslip_details($payslip_id) {
	$table_name = 'payslip_details';
	if (!db_table_exists($table_name))
		return false;

	$sql = get_payslip_detail_projection_sql($payslip_id, $table_name);
	if ($sql === false)
		return false;
	return db_query($sql, 'could not get payslip details');
}

/**
 * Get payslips for one payroll period.
 *
 * @param int $period_id
 * @return resource|false
 */
function get_payslips_for_period($period_id) {
	$table_name = payslip_header_table();
	if (!$table_name)
		return false;

	$where = "payroll_period_id = ".db_escape((int)$period_id);

	$sql = "SELECT * FROM ".TB_PREF.$table_name." WHERE ".$where." ORDER BY from_date, `to_date`";
	return db_query($sql, 'could not get payslips for period');
}

/**
 * Get payslips for one employee with optional date range.
 *
 * @param string $employee_id
 * @param string|null $from
 * @param string|null $to
 * @return resource|false
 */
function get_payslips_for_employee($employee_id, $from=null, $to=null) {
	$table_name = payslip_header_table();
	if (!$table_name)
		return false;

	$where = array(payslip_employee_where($employee_id));

	if ($from !== null && $from !== '' && payslip_has_column($table_name, 'to_date'))
		$where[] = "`to_date` >= ".db_escape(input_date_to_sql_date($from));
	if ($to !== null && $to !== '' && payslip_has_column($table_name, 'from_date'))
		$where[] = "from_date <= ".db_escape(input_date_to_sql_date($to));

	$sql = "SELECT * FROM ".TB_PREF.$table_name." WHERE ".implode(' AND ', $where)." ORDER BY from_date DESC, `to_date` DESC";
	return db_query($sql, 'could not get payslips for employee');
}

/**
 * Void a payslip record without deleting it.
 *
 * @param int $payslip_id
 * @return bool
 */
function void_payslip($payslip_id) {
	global $path_to_root;

	$payslip_id = (int)$payslip_id;
	$table_name = payslip_header_table();
	if ($payslip_id <= 0 || !$table_name)
		return false;

	include_once($path_to_root.'/hrm/includes/db/payroll_db.inc');
	$initial = get_payslip($payslip_id);
	if (!$initial)
		return false;
	$initial_period_id = isset($initial['payroll_period_id'])
		? (int)$initial['payroll_period_id'] : 0;

	begin_transaction();
	if ($initial_period_id > 0 && !get_payroll_period_for_update($initial_period_id)) {
		cancel_transaction();
		return false;
	}

	$lock_sql = "SELECT * FROM ".TB_PREF.$table_name
		." WHERE payslip_id = ".db_escape($payslip_id)." FOR UPDATE";
	$lock_result = db_query($lock_sql, 'could not lock payslip for void control');
	$payslip = $lock_result ? db_fetch_assoc($lock_result) : false;
	$current_period_id = $payslip && isset($payslip['payroll_period_id'])
		? (int)$payslip['payroll_period_id'] : 0;
	if (!$payslip || $current_period_id !== $initial_period_id) {
		cancel_transaction();
		return false;
	}
	if (payslip_is_voided($payslip)) {
		commit_transaction();
		return true;
	}

	$side_effects = payroll_payslip_financial_side_effects($payslip, true);
	if (!$side_effects['safe']) {
		payroll_side_effect_control_log_denial(
			'payslip_void',
			$side_effects['code'],
			$current_period_id,
			$payslip_id,
			'payslip_db'
		);
		cancel_transaction();
		return false;
	}

	$sets = array();
	$changed_fields = array();
	if (payslip_has_column($table_name, 'status')) {
		$sets[] = "status = 6";
		$changed_fields[] = 'status';
	}
	if (payslip_has_column($table_name, 'voided')) {
		$sets[] = "voided = 1";
		$changed_fields[] = 'voided';
	}
	if (payslip_has_column($table_name, 'is_voided')) {
		$sets[] = "is_voided = 1";
		$changed_fields[] = 'is_voided';
	}
	if (payslip_has_column($table_name, 'inactive')) {
		$sets[] = "inactive = 1";
		$changed_fields[] = 'inactive';
	}
	if (payslip_has_column($table_name, 'voided_date')) {
		$sets[] = "voided_date = ".db_escape(date2sql(Today()));
		$changed_fields[] = 'voided_date';
	}
	if (empty($sets)) {
		cancel_transaction();
		return false;
	}

	$sql = "UPDATE ".TB_PREF.$table_name." SET ".implode(', ', $sets)
		." WHERE payslip_id = ".db_escape($payslip_id);
	if (!(bool)db_query($sql, 'could not void side-effect-free payslip')) {
		cancel_transaction();
		return false;
	}

	$after = get_payslip($payslip_id);
	if (!$after || !payslip_is_voided($after)
		|| !payroll_append_side_effect_free_transition_audit(
			'payslip',
			array('payslip_id' => $payslip_id),
			'payslip.voided',
			'legacy_side_effect_free_void',
			$payslip,
			$after,
			$changed_fields,
			'voided'
		)
	) {
		error_log('PAY-AUD-001: side-effect-free payslip void audit append failed');
		cancel_transaction();
		return false;
	}

	commit_transaction();
	if (function_exists('hrm_has_hook') && hrm_has_hook('on_void_payslip'))
		hrm_fire_hook('on_void_payslip', $payslip_id);

	return true;
}

/**
 * Check whether employee already has a payslip overlapping the period.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return bool
 */
function payslip_exists_for_period($employee_id, $from_date, $to_date) {
	$table_name = payslip_header_table();
	if (!$table_name)
		return false;

	$from_sql = input_date_to_sql_date($from_date);
	$to_sql = input_date_to_sql_date($to_date);
	if ($from_sql === '' || $to_sql === '')
		return false;

	$sql = "SELECT COUNT(*) FROM ".TB_PREF.$table_name." WHERE ".payslip_employee_where($employee_id)." AND "
		."(from_date <= ".db_escape($to_sql)." AND `to_date` >= ".db_escape($from_sql).") AND ".payslip_non_voided_condition($table_name);

	return check_empty_result($sql);
}

/**
 * Validate if payslip already exists for specific date.
 *
 * @param string $date
 * @param string $employee
 * @return bool
 */
function payslip_generated_for_date($date, $employee) {
	$table_name = payslip_header_table();
	if (!$table_name)
		return false;

	$sql_date = input_date_to_sql_date($date);
	if ($sql_date === '')
		return false;

	$sql = "SELECT COUNT(*) FROM ".TB_PREF.$table_name." WHERE ".payslip_employee_where($employee)
		." AND (".db_escape($sql_date)." BETWEEN from_date AND `to_date`)"
		." AND ".payslip_non_voided_condition($table_name);

	return check_empty_result($sql);
}

/**
 * Validate if any payslip overlaps the requested period.
 *
 * Any overlap with a non-voided payslip for the same employee is blocked.
 * Overlap is defined as: existing.from_date <= requested.to_date
 *                     AND existing.to_date   >= requested.from_date
 *
 * This replaces the previous logic that only detected full enclosure.
 *
 * @param string $from_date
 * @param string $to_date
 * @param string $employee
 * @return bool
 */
function payslip_generated_for_period($from_date, $to_date, $employee) {
	$table_name = payslip_header_table();
	if (!$table_name)
		return false;

	$from_sql = input_date_to_sql_date($from_date);
	$to_sql = input_date_to_sql_date($to_date);
	if ($from_sql === '' || $to_sql === '')
		return false;

	// Detect ANY overlap: existing starts before requested ends AND
	// existing ends after requested starts. This catches partial overlaps,
	// full enclosures, and edge-to-edge cases.
	$sql = "SELECT COUNT(*) FROM ".TB_PREF.$table_name." WHERE ".payslip_employee_where($employee)
		." AND (from_date <= ".db_escape($to_sql)." AND `to_date` >= ".db_escape($from_sql).")"
		." AND ".payslip_non_voided_condition($table_name);

	return check_empty_result($sql);
}

/**
 * Build the exact least-data employee context query used by payslip entry.
 *
 * The projection is intentionally limited to the employee code, display name,
 * assignment identifiers, and service dates required by existing payslip
 * validation. Compensation, contact, identity, tax, bank, login, notes, and
 * every unrelated employee field remain excluded.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_payslip_employee_context_projection_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT employee_id, CONCAT(first_name, ' ', last_name) AS name,"
		." position_id, grade_id, hire_date, released_date"
		." FROM ".TB_PREF."employees"
		." WHERE employee_id = ".db_escape($employee_id);
}

/**
 * Get employee data required for payslip generation.
 *
 * @param string $employee_id
 * @return array|false
 */
function get_employee_to_payslip($employee_id) {
	$sql = get_payslip_employee_context_projection_sql($employee_id);
	if ($sql === false)
		return false;

	$result = db_query($sql, 'could not retrieve employee record');
	return db_fetch($result);
}

/**
 * Build the exact least-data employee-name query used by payslip history.
 *
 * The projection is intentionally limited to the rendered display name. It
 * excludes compensation, contact, identity, tax, bank, assignment, service,
 * login, notes, and every unrelated employee field before the result reaches
 * the inquiry page.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_payslip_history_employee_name_projection_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT CONCAT(COALESCE(first_name,''), ' ', COALESCE(last_name,'')) AS employee_name"
		." FROM ".TB_PREF."employees"
		." WHERE employee_id = ".db_escape($employee_id);
}

/**
 * Get the display employee name required by the payslip-history inquiry.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string
 */
function get_payslip_history_employee_name($employee_id) {
	$sql = get_payslip_history_employee_name_projection_sql($employee_id);
	if ($sql === false)
		return '';

	$result = db_query($sql, 'could not get payslip-history employee name');
	$row = db_fetch($result);

	return $row && isset($row['employee_name'])
		? trim((string)$row['employee_name']) : '';
}

/**
 * Build the exact employee hire-eligibility decision query used by payslip and
 * payroll processing.
 *
 * The query returns only one aggregate decision. It does not project hire or
 * release dates, employee identity, compensation, bank, tax, contact, or any
 * other employee field into the caller.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @param string $date Eligibility date in a supported application date format.
 * @return string|false
 */
function get_payslip_hire_eligibility_sql($employee_id, $date) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	$sql_date = input_date_to_sql_date($date);
	if (!preg_match('/^\d{4}-\d{2}-\d{2}$/D', $sql_date))
		return false;

	$date_parts = explode('-', $sql_date);
	if (count($date_parts) !== 3
		|| !checkdate((int)$date_parts[1], (int)$date_parts[2], (int)$date_parts[0]))
		return false;

	return "SELECT COUNT(*) AS eligible_count FROM ".TB_PREF."employees
		WHERE employee_id = ".db_escape($employee_id)."
		AND (hire_date IS NULL OR hire_date = '0000-00-00' OR hire_date <= ".db_escape($sql_date).")
		AND (
			released_date IS NULL
			OR released_date = ''
			OR released_date = '0000-00-00'
			OR released_date >= ".db_escape($sql_date)."
		)";
}

/**
 * Check employee is hired on or before date and not released before date.
 *
 * @param string $employee_id
 * @param string $date
 * @return bool
 */
function check_employee_hired($employee_id, $date) {
	$sql = get_payslip_hire_eligibility_sql($employee_id, $date);
	if ($sql === false)
		return false;

	return check_empty_result($sql);
}

/**
 * Build the exact employee-position eligibility decision query used by
 * payslip entry and payroll processing.
 *
 * The query returns only one aggregate decision. It does not expose the
 * position identifier or any employee identity, compensation, bank, tax,
 * contact, service, or unrelated field to the caller.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_payslip_position_eligibility_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT COUNT(*) AS eligible_count FROM ".TB_PREF."employees
		WHERE employee_id = ".db_escape($employee_id)."
		AND position_id IS NOT NULL
		AND position_id > 0";
}

/**
 * Check whether employee has a valid job position.
 *
 * @param string $employee_id
 * @return bool
 */
function employee_has_position($employee_id) {
	$sql = get_payslip_position_eligibility_sql($employee_id);
	if ($sql === false)
		return false;

	return check_empty_result($sql);
}

/**
 * Build the exact salary-structure eligibility decision query used by the
 * legacy payslip helper.
 *
 * The query preserves the existing decision semantics: any salary_structure
 * row matching the employee's current position is sufficient. It returns only
 * one aggregate decision and exposes no employee, salary, formula, identity,
 * bank, tax, contact, payroll-result, or salary-structure field.
 *
 * @param string $employee_id Employee code (for example, EMP001).
 * @return string|false
 */
function get_payslip_salary_structure_eligibility_sql($employee_id) {
	$employee_id = trim((string)$employee_id);
	if ($employee_id === '')
		return false;

	return "SELECT COUNT(*) AS eligible_count
		FROM ".TB_PREF."employees e
		INNER JOIN ".TB_PREF."salary_structure ss ON ss.position_id = e.position_id
		WHERE e.employee_id = ".db_escape($employee_id);
}

/**
 * Check whether employee position has at least one salary structure row.
 *
 * @param string $employee_id
 * @return bool
 */
function emp_position_has_structure($employee_id) {
	$sql = get_payslip_salary_structure_eligibility_sql($employee_id);
	if ($sql === false)
		return false;

	return check_empty_result($sql);
}

/**
 * SQL for the department cost inquiry: gross, deductions and net of the non-voided payslips of a period, per department.
 *
 * A payslip counts for the department it was made for. After a transfer the earlier costs stay with the old department.
 * The pager takes its columns in this order, so a field without a column comes last.
 *
 * @param string $table Payslip header table (payslip_header_table())
 * @param string $from_date From date (user date format)
 * @param string $to_date To date (user date format)
 * @return string|false SQL with department_name, gross_total, deductions_total, net_total, department_id; false when
 *                      the table has no employee or period column
 */
function get_sql_for_department_cost($table, $from_date, $to_date) {
	$emp_col = payslip_has_column($table, 'employee_id') ? 'employee_id' : (payslip_has_column($table, 'emp_id') ? 'emp_id' : '');
	$from_col = payslip_has_column($table, 'from_date') ? 'from_date' : (payslip_has_column($table, 'tran_date') ? 'tran_date' : '');
	$gross_expr = payslip_has_column($table, 'gross_salary') ? 'p.gross_salary' : (payslip_has_column($table, 'salary_amount') ? 'p.salary_amount' : '0');
	$ded_expr = payslip_has_column($table, 'total_deductions') ? 'p.total_deductions' : '0';
	$net_expr = payslip_has_column($table, 'net_salary') ? 'p.net_salary' : (payslip_has_column($table, 'payable_amount') ? 'p.payable_amount' : '0');

	if ($emp_col == '' || $from_col == '')
		return false;

	$department = payslip_has_column($table, 'department_id') ? 'IFNULL(p.department_id, e.department_id)' : 'e.department_id';
	$sql = "SELECT COALESCE(d.department_name, ".db_escape(_('Unassigned')).") department_name,
        SUM(IFNULL($gross_expr,0)) gross_total,
        SUM(IFNULL($ded_expr,0)) deductions_total,
        SUM(IFNULL($net_expr,0)) net_total,
        d.department_id
    FROM ".TB_PREF.$table." p
    JOIN ".TB_PREF."employees e ON e.employee_id = p.$emp_col
    LEFT JOIN ".TB_PREF."departments d ON d.department_id = ".$department."
    WHERE ".payslip_non_voided_condition($table, 'p')."
		AND ".payslip_period_overlap_condition($table, $from_date, $to_date, 'p')."
    GROUP BY d.department_id, d.department_name
    ORDER BY d.department_name";
	return $sql;
}

/**
 * SQL for the payslip inquiry pager: non-voided payslips of a period, newest first. The pager takes its columns in this
 * order, so a field without a column comes last.
 *
 * @param string $table_name Payslip header table (payslip_header_table())
 * @param string $employee_filter One employee, or '' / ALL_TEXT for all
 * @param string $from_date From date (user date format)
 * @param string $to_date To date (user date format)
 * @return string|false SQL with payslip_no, employee_label, the period, the amounts, reference and employee_id; false
 *                      when the table has no employee or payslip number column
 */
function get_sql_for_payslip_inquiry($table_name, $employee_filter, $from_date, $to_date) {
	$employee_col = payslip_has_column($table_name, 'employee_id') ? 'employee_id' : (payslip_has_column($table_name, 'emp_id') ? 'emp_id' : '');
	$id_col = payslip_has_column($table_name, 'payslip_id') ? 'payslip_id' : (payslip_has_column($table_name, 'payslip_no') ? 'payslip_no' : '');

	if ($employee_col === '' || $id_col === '')
		return false;

	$from_expr = payslip_has_column($table_name, 'from_date') ? 'p.from_date' : "''";
	$to_expr = payslip_has_column($table_name, 'to_date') ? 'p.to_date' : "''";
	$gross_expr = payslip_has_column($table_name, 'gross_salary') ? 'p.gross_salary' : (payslip_has_column($table_name, 'salary_amount') ? 'p.salary_amount' : '0');
	$ded_expr = payslip_has_column($table_name, 'total_deductions') ? 'p.total_deductions' : '0';
	$net_expr = payslip_has_column($table_name, 'net_salary') ? 'p.net_salary' : (payslip_has_column($table_name, 'payable_amount') ? 'p.payable_amount' : '0');
	$ref_expr = payslip_has_column($table_name, 'reference') ? 'p.reference' : "''";

	$where = array('1=1', payslip_non_voided_condition($table_name, 'p'));
	if ($employee_filter != '' && $employee_filter != ALL_TEXT)
		$where[] = "p.$employee_col = ".db_escape($employee_filter);
	$where[] = payslip_period_overlap_condition($table_name, $from_date, $to_date, 'p');

	$sql = "SELECT p.".$id_col." AS payslip_no,
        CONCAT(p.".$employee_col.", ' ', TRIM(CONCAT(COALESCE(e.first_name,''), ' ', COALESCE(e.last_name,'')))) employee_label,
        ".$from_expr." AS from_date,
        ".$to_expr." AS `to_date`,
        ".$gross_expr." AS gross_amount,
        ".$ded_expr." AS deduction_amount,
        ".$net_expr." AS net_amount,
        ".$ref_expr." AS reference,
        p.".$employee_col." AS employee_id
    FROM ".TB_PREF.$table_name." p
    LEFT JOIN ".TB_PREF."employees e ON e.employee_id = p.".$employee_col."
    WHERE ".implode(' AND ', $where);

	if (payslip_has_column($table_name, 'from_date'))
		$sql .= " ORDER BY p.from_date DESC, p.".$id_col." DESC";
	else
		$sql .= " ORDER BY p.".$id_col." DESC";
	return $sql;
}

/**
 * Build payslip inquiry SQL for the selected employee and date range.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return string|false
 */
function get_employee_payslip_inquiry_sql($employee_id, $from_date, $to_date) {
    $table_name = payslip_header_table();
    if (!$table_name)
        return false;

    $id_col = payslip_has_column($table_name, 'payslip_id') ? 'payslip_id' : 'payslip_no';
    $gross_col = payslip_has_column($table_name, 'gross_salary') ? 'gross_salary' : (payslip_has_column($table_name, 'salary_amount') ? 'salary_amount' : 'NULL');
    $deduction_col = payslip_has_column($table_name, 'total_deductions') ? 'total_deductions' : 'NULL';
    $net_col = payslip_has_column($table_name, 'payable_amount') ? 'payable_amount' : (payslip_has_column($table_name, 'net_salary') ? 'net_salary' : 'NULL');

    $where = array("p.employee_id = ".db_escape($employee_id));
    if ($from_date !== '' && payslip_has_column($table_name, 'to_date'))
        $where[] = "p.to_date >= ".db_escape(input_date_to_sql_date($from_date));
    if ($to_date !== '' && payslip_has_column($table_name, 'from_date'))
        $where[] = "p.from_date <= ".db_escape(input_date_to_sql_date($to_date));

    $where[] = payslip_non_voided_condition($table_name, 'p');

    return "SELECT p.".$id_col." AS payslip_no,
            p.from_date,
            p.to_date,
            ".$gross_col." AS gross_amount,
            ".$deduction_col." AS deduction_amount,
            ".$net_col." AS net_amount
        FROM ".TB_PREF.$table_name." p
        WHERE ".implode(' AND ', $where)."
        ORDER BY p.from_date DESC, p.to_date DESC, p.".$id_col." DESC";
}

/**
 * Build employee payment inquiry SQL for core bank payment transactions.
 *
 * @param string $employee_id
 * @param string $from_date
 * @param string $to_date
 * @return string
 */
function get_employee_payment_inquiry_sql($employee_id, $from_date, $to_date) {
    $where = array(
        "bt.type = ".db_escape(ST_BANKPAYMENT),
        "bt.person_type_id = ".db_escape(PT_EMPLOYEE),
        "bt.person_id = ".db_escape($employee_id)
    );

    if ($from_date !== '')
        $where[] = "bt.trans_date >= ".db_escape(date2sql($from_date));
    if ($to_date !== '')
        $where[] = "bt.trans_date <= ".db_escape(date2sql($to_date));

        return "SELECT bt.trans_no,
            bt.trans_date,
            IFNULL(r.reference, '') AS reference,
            ba.bank_account_name,
            ABS(bt.amount) AS payment_amount,
            IFNULL(c.memo_, '') AS memo_
        FROM ".TB_PREF."bank_trans bt
        LEFT JOIN ".TB_PREF."bank_accounts ba ON ba.id = bt.bank_act
        LEFT JOIN ".TB_PREF."refs r ON r.type = bt.type AND r.id = bt.trans_no
        LEFT JOIN ".TB_PREF."comments c ON c.type = bt.type AND c.id = bt.trans_no
        WHERE ".implode(' AND ', $where)."
        ORDER BY bt.trans_date DESC, bt.trans_no DESC";
}

/**
 * Get payslip rows for payment advice list.
 *
 * @param string $employee_id
 * @param bool $include_paid
 * @return resource|false
 */
function get_payment_advice_rows($employee_id='', $include_paid=false) {
    $table = payslip_header_table();
    if (!$table)
        return false;

    $id_col = payslip_has_column($table, 'payslip_id') ? 'payslip_id' : 'payslip_no';
    $employee_col = payslip_has_column($table, 'employee_id') ? 'employee_id' : 'emp_id';
    $amount_col = payslip_has_column($table, 'net_salary') ? 'net_salary' : 'payable_amount';
    $status_col = payslip_has_column($table, 'status') ? 'status' : null;
    $payment_col = payslip_has_column($table, 'payment_trans_no') ? 'payment_trans_no' : null;
    $period_col = payslip_has_column($table, 'payroll_period_id') ? 'payroll_period_id' : null;
    $gl_col = payslip_has_column($table, 'gl_trans_no')
        ? 'gl_trans_no'
        : (payslip_has_column($table, 'trans_no') ? 'trans_no' : null);
    $has_period_table = function_exists('payroll_table_exists')
        && payroll_table_exists('payroll_periods');

    $sql = "SELECT p.".$id_col." as payslip_id,
            p.".$employee_col." as employee_id,
            CONCAT(e.first_name, ' ', e.last_name) as employee_name,
            p.from_date, p.to_date,
            p.".$amount_col." as payable_amount";

    if ($status_col)
        $sql .= ", p.".$status_col." as status";
    if ($payment_col)
        $sql .= ", p.".$payment_col." as payment_trans_no";
    if ($period_col)
        $sql .= ", p.".$period_col." as payroll_period_id";
    else
        $sql .= ", NULL as payroll_period_id";
    if ($gl_col)
        $sql .= ", p.".$gl_col." as payroll_gl_trans_no";
    else
        $sql .= ", NULL as payroll_gl_trans_no";
    if ($period_col && $has_period_table)
        $sql .= ", pp.status as payroll_period_status";
    else
        $sql .= ", NULL as payroll_period_status";

    $sql .= " FROM ".TB_PREF.$table." p
        LEFT JOIN ".TB_PREF."employees e ON e.employee_id = p.".$employee_col;
    if ($period_col && $has_period_table)
        $sql .= " LEFT JOIN ".TB_PREF."payroll_periods pp"
            ." ON pp.period_id = p.".$period_col;
    $sql .= " WHERE 1=1";

    if ($status_col)
        $sql .= " AND COALESCE(p.".$status_col.", 0) <> ".db_escape(payslip_voided_status_value());

    if ($employee_id !== '')
        $sql .= " AND p.".$employee_col." = ".db_escape($employee_id);

    if (!$include_paid) {
        if ($payment_col)
            $sql .= " AND (p.".$payment_col." IS NULL OR p.".$payment_col." = 0)";
        if ($status_col)
            $sql .= " AND p.".$status_col." < 3";
    }

    $sql .= " ORDER BY p.to_date DESC";

    $result = db_query($sql, 'could not get payment advice rows');
    
    // Validate query result
    if (!$result)
        return false;
        
    return $result;
}

/**
 * Get payslip id column for active payslip header table.
 *
 * @return string
 */
function payslip_view_id_column() {
    $table_name = payslip_header_table();
    if ($table_name && payslip_has_column($table_name, 'payslip_id'))
        return 'payslip_id';

    return 'payslip_no';
}

/**
 * Build a dropdown list of recent payslips.
 *
 * @param int $limit
 * @return array
 */
function get_payslip_view_list($limit=200) {
    $table_name = payslip_header_table();
    if (!$table_name)
        return array();

    $id_col = payslip_view_id_column();
    $emp_col = payslip_has_column($table_name, 'employee_id') ? 'employee_id' : 'emp_id';
    $date_col = payslip_has_column($table_name, 'tran_date') ? 'tran_date' : (payslip_has_column($table_name, 'from_date') ? 'from_date' : $id_col);

    $sql = "SELECT p.".$id_col." id, p.".$emp_col." employee_code, p.from_date, p.to_date
        FROM ".TB_PREF.$table_name." p
        ORDER BY p.".$date_col." DESC, p.".$id_col." DESC
        LIMIT ".(int)$limit;
    $result = db_query($sql, 'could not get payslip list');

    $list = array('' => _('Select a payslip'));
    while ($row = db_fetch($result)) {
        $label = '#'.$row['id'].' - '.$row['employee_code'];
        if (!empty($row['from_date']) || !empty($row['to_date']))
            $label .= ' ('.sql2date($row['from_date']).' - '.sql2date($row['to_date']).')';
        $list[$row['id']] = $label;
    }

    return $list;
}
