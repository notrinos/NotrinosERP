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
//----------------------------------------------------------------------------------
//	The one registry of transaction type codes (ST_*).
//
// Every ST_* constant of the core and of its modules is defined here and nowhere else; the default test
// test_transaction_type_registry refuses a definition in any other runtime file and a code used twice. The
// numbers are stored in ledger, document and history rows, so a code never changes once released.
//
// The file has no dependencies: includes/types.inc loads it for a page, and a module file that needs the
// codes without the page bootstrap (the focused command-line harnesses) loads it directly.
//
// Codes 0 to 9999 belong to the core and its first-party modules (the 9054-9058 range is used by Tracking
// source-revision anchors that are not transaction types). An extension registers its own types with
// register_extension_transaction_type() in the range 10000 to 32767, which fits every stored type column.
//
// Each define() stays at the start of its own line: several test fixtures extract a definition by that shape.
// The guards let a focused test define a code itself first; the registry test checks its value matches.

if (!defined('ST_JOURNAL'))
define('ST_JOURNAL', 0);
if (!defined('ST_BANKPAYMENT'))
define('ST_BANKPAYMENT', 1);
if (!defined('ST_BANKDEPOSIT'))
define('ST_BANKDEPOSIT', 2);
if (!defined('ST_BANKTRANSFER'))
define('ST_BANKTRANSFER', 4);

if (!defined('ST_SALESINVOICE'))
define('ST_SALESINVOICE', 10);
if (!defined('ST_CUSTCREDIT'))
define('ST_CUSTCREDIT', 11);
if (!defined('ST_CUSTPAYMENT'))
define('ST_CUSTPAYMENT', 12);
if (!defined('ST_CUSTDELIVERY'))
define('ST_CUSTDELIVERY', 13);

if (!defined('ST_LOCTRANSFER'))
define('ST_LOCTRANSFER', 16);
if (!defined('ST_INVADJUST'))
define('ST_INVADJUST', 17);

if (!defined('ST_PURCHORDER'))
define('ST_PURCHORDER', 18);
if (!defined('ST_SUPPINVOICE'))
define('ST_SUPPINVOICE', 20);
if (!defined('ST_SUPPCREDIT'))
define('ST_SUPPCREDIT', 21);
if (!defined('ST_SUPPAYMENT'))
define('ST_SUPPAYMENT', 22);
if (!defined('ST_SUPPRECEIVE'))
define('ST_SUPPRECEIVE', 25);

if (!defined('ST_WORKORDER'))
define('ST_WORKORDER', 26);
if (!defined('ST_MANUISSUE'))
define('ST_MANUISSUE', 28);
if (!defined('ST_MANURECEIVE'))
define('ST_MANURECEIVE', 29);

if (!defined('ST_SALESORDER'))
define('ST_SALESORDER', 30);
if (!defined('ST_SALESQUOTE'))
define('ST_SALESQUOTE', 32);
if (!defined('ST_COSTUPDATE'))
define('ST_COSTUPDATE', 35);
if (!defined('ST_DIMENSION'))
define('ST_DIMENSION', 40);
if (!defined('ST_CUSTOMER'))
define('ST_CUSTOMER', 41);
if (!defined('ST_SUPPLIER'))
define('ST_SUPPLIER', 42);
if (!defined('ST_ITEM'))
define('ST_ITEM', 43);
if (!defined('ST_FIXEDASSET'))
define('ST_FIXEDASSET', 44);
if (!defined('ST_BANKACCOUNT'))
define('ST_BANKACCOUNT', 45);
if (!defined('ST_EMPLOYEE'))
define('ST_EMPLOYEE', 46);

// Warehouse management
if (!defined('ST_WH_TRANSFER_ORDER'))
define('ST_WH_TRANSFER_ORDER', 50); // Inter-branch transfer order
if (!defined('ST_WH_MATERIAL_REQUEST'))
define('ST_WH_MATERIAL_REQUEST', 51); // Material request
if (!defined('ST_WH_SCRAP'))
define('ST_WH_SCRAP', 52); // Scrap entry
if (!defined('ST_WH_RETURN_ORDER'))
define('ST_WH_RETURN_ORDER', 53); // Return order
if (!defined('ST_WH_CYCLE_COUNT'))
define('ST_WH_CYCLE_COUNT', 54); // Cycle count adjustment
if (!defined('ST_WH_INTERNAL_MOVE'))
define('ST_WH_INTERNAL_MOVE', 55); // Internal bin-to-bin move

if (!defined('ST_SALESAGREEMENT'))
define('ST_SALESAGREEMENT', 56); // Sales agreement / blanket order
if (!defined('ST_SALESRETURN'))
define('ST_SALESRETURN', 57); // Sales return (RMA)

if (!defined('ST_PURCHREQUISITION'))
define('ST_PURCHREQUISITION', 58); // Purchase requisition
if (!defined('ST_PURCHRFQ'))
define('ST_PURCHRFQ', 59); // Request for quotation
if (!defined('ST_PURCHAGREEMENT'))
define('ST_PURCHAGREEMENT', 60); // Purchase agreement / blanket order
if (!defined('ST_PROCUREMENTPLAN'))
define('ST_PROCUREMENTPLAN', 61); // Procurement plan
if (!defined('ST_PURCHMATCHEXCEPTION'))
define('ST_PURCHMATCHEXCEPTION', 62); // Purchase matching exception
if (!defined('ST_VENDOR_EVALUATION'))
define('ST_VENDOR_EVALUATION', 63); // Vendor evaluation approval request
if (!defined('ST_LOAN_REQUEST'))
define('ST_LOAN_REQUEST', 64); // HRM loan request approval

// Source owners that are not posted transactions: a quotation template and a purchase template keep their own
// type so a template id never collides with a quotation or purchase order number in the same Tracking family.
if (!defined('ST_SALESQUOTE_TEMPLATE'))
define('ST_SALESQUOTE_TEMPLATE', 65);
if (!defined('ST_PURCHTEMPLATE'))
define('ST_PURCHTEMPLATE', 66);
if (!defined('ST_RECALL_OUTCOME'))
define('ST_RECALL_OUTCOME', 67); // Outcomes of recalled items, always approved by a second person

// Human resources and payroll
if (!defined('ST_PAYSLIP'))
define('ST_PAYSLIP', 80);
if (!defined('ST_EMPPAYMENT'))
define('ST_EMPPAYMENT', 81);
if (!defined('ST_LEAVE_REQUEST'))
define('ST_LEAVE_REQUEST', 82);
if (!defined('ST_OVERTIME_REQUEST'))
define('ST_OVERTIME_REQUEST', 83);
if (!defined('ST_PAYROLL_PERIOD'))
define('ST_PAYROLL_PERIOD', 84);
if (!defined('ST_SALES_COMMISSION'))
define('ST_SALES_COMMISSION', 85);
if (!defined('ST_EMPLOYEE_APPRAISAL'))
define('ST_EMPLOYEE_APPRAISAL', 86);
if (!defined('ST_HRM_IDENTIFIER_VERIFICATION'))
define('ST_HRM_IDENTIFIER_VERIFICATION', 87);
if (!defined('ST_HRM_BANK_ACCOUNT_VERIFICATION'))
define('ST_HRM_BANK_ACCOUNT_VERIFICATION', 88);
if (!defined('ST_HRM_BANK_PAYMENT_ELECTION'))
define('ST_HRM_BANK_PAYMENT_ELECTION', 89);
if (!defined('ST_HRM_LIFECYCLE_TRANSFER'))
define('ST_HRM_LIFECYCLE_TRANSFER', 90);

// Document-only types: printed statements and cheques. They are not in $systypes_array.
if (!defined('ST_STATEMENT'))
define('ST_STATEMENT', 91);
if (!defined('ST_CHEQUE'))
define('ST_CHEQUE', 92);

if (!defined('ST_HRM_LIFECYCLE_SEPARATION'))
define('ST_HRM_LIFECYCLE_SEPARATION', 93);
if (!defined('ST_HRM_LIFECYCLE_SALARY_REVISION'))
define('ST_HRM_LIFECYCLE_SALARY_REVISION', 94);
if (!defined('ST_HRM_LIFECYCLE_TRAINING_ASSIGNMENT'))
define('ST_HRM_LIFECYCLE_TRAINING_ASSIGNMENT', 95);
if (!defined('ST_HRM_LIFECYCLE_CONFIRMATION'))
define('ST_HRM_LIFECYCLE_CONFIRMATION', 96);
if (!defined('ST_HRM_LIFECYCLE_PROBATION_SCHEDULE'))
define('ST_HRM_LIFECYCLE_PROBATION_SCHEDULE', 97);
if (!defined('ST_HRM_LIFECYCLE_PROMOTION'))
define('ST_HRM_LIFECYCLE_PROMOTION', 98);
if (!defined('ST_HRM_LIFECYCLE_SUSPENSION'))
define('ST_HRM_LIFECYCLE_SUSPENSION', 99);
if (!defined('ST_HRM_LIFECYCLE_REINSTATEMENT'))
define('ST_HRM_LIFECYCLE_REINSTATEMENT', 100);
if (!defined('ST_HRM_LIFECYCLE_HIRE'))
define('ST_HRM_LIFECYCLE_HIRE', 101);
if (!defined('ST_HRM_LIFECYCLE_REHIRE'))
define('ST_HRM_LIFECYCLE_REHIRE', 102);
if (!defined('ST_HRM_COMPENSATION_AWARD'))
define('ST_HRM_COMPENSATION_AWARD', 103);
if (!defined('ST_HRM_COMPENSATION_OPENING_REVIEW'))
define('ST_HRM_COMPENSATION_OPENING_REVIEW', 104);
if (!defined('ST_HRM_COMPENSATION_GO_LIVE'))
define('ST_HRM_COMPENSATION_GO_LIVE', 105);
if (!defined('ST_HRM_BENEFIT_LIFE_EVENT'))
define('ST_HRM_BENEFIT_LIFE_EVENT', 106);
if (!defined('ST_HRM_PAYROLL_RETRO_PLAN'))
define('ST_HRM_PAYROLL_RETRO_PLAN', 107);
if (!defined('ST_HRM_PAYROLL_GL_REVIEW'))
define('ST_HRM_PAYROLL_GL_REVIEW', 108);

if (!defined('TRANSACTION_TYPE_EXTENSION_FIRST'))
	define('TRANSACTION_TYPE_EXTENSION_FIRST', 10000);
if (!defined('TRANSACTION_TYPE_EXTENSION_LAST'))
	define('TRANSACTION_TYPE_EXTENSION_LAST', 32767);

/**
 * Return every transaction type constant defined so far, by name.
 *
 * @return array<string,int> ST_* name => code
 */
function transaction_type_codes()
{
	$codes = array();
	$constants = get_defined_constants(true);
	foreach (isset($constants['user']) ? $constants['user'] : array() as $name => $code)
		if (strncmp($name, 'ST_', 3) === 0 && is_int($code))
			$codes[$name] = $code;
	return $codes;
}

/**
 * Register a transaction type of an installed extension.
 *
 * Call it from the extension's hooks.php instead of define(). The type is defined only when its name is
 * new, its code is in the extension range and no other ST_* constant already uses that code; otherwise
 * nothing is defined and the reason is returned, so two packages can never share a stored code.
 *
 * @param string $name ST_* constant name, upper case letters, digits and underscores.
 * @param int    $code Code from TRANSACTION_TYPE_EXTENSION_FIRST to TRANSACTION_TYPE_EXTENSION_LAST.
 * @return string Empty string when registered, else the refusal reason.
 */
function register_extension_transaction_type($name, $code)
{
	if (!is_string($name) || !preg_match('/^ST_[A-Z][A-Z0-9_]*$/', $name))
		return 'invalid_name';
	if (!is_int($code) || $code < TRANSACTION_TYPE_EXTENSION_FIRST || $code > TRANSACTION_TYPE_EXTENSION_LAST)
		return 'code_outside_extension_range';
	if (defined($name))
		return 'name_in_use';
	if (in_array($code, transaction_type_codes(), true))
		return 'code_in_use';
	define($name, $code);
	return '';
}
