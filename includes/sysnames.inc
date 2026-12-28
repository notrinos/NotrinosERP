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
//	NotrinosERP global system names. They have to be stored separate from
//	sys types defines to enable inclusion after every language change
//	(which happens for multilanguage bulk reports)
//
global $systypes_array, $bank_account_types, $bank_transfer_types, $payment_person_types, $wo_types_array, $wo_cost_types, $class_types, $quick_actions, $quick_entry_types, $stock_types, $tag_types, $bank_owner;

$systypes_array = array (
	ST_JOURNAL => _('Journal Entry'),
	ST_BANKPAYMENT => _('Bank Payment'),
	ST_BANKDEPOSIT => _('Bank Deposit'),
	ST_BANKTRANSFER => _('Funds Transfer'),
	ST_SALESINVOICE => _('Sales Invoice'),
	ST_CUSTCREDIT => _('Customer Credit Note'),
	ST_CUSTPAYMENT => _('Customer Payment'),
	ST_CUSTDELIVERY => _('Delivery Note'),
	ST_LOCTRANSFER => _('Location Transfer'),
	ST_INVADJUST => _('Inventory Adjustment'),
	ST_PURCHORDER => _('Purchase Order'),
	ST_SUPPINVOICE => _('Supplier Invoice'),
	ST_SUPPCREDIT => _('Supplier Credit Note'),
	ST_SUPPAYMENT => _('Supplier Payment'),
	ST_SUPPRECEIVE => _('Purchase Order Delivery'),
	ST_WORKORDER => _('Work Order'),
	ST_MANUISSUE => _('Work Order Issue'),
	ST_MANURECEIVE => _('Work Order Production'),
	ST_SALESORDER => _('Sales Order'),
	ST_SALESQUOTE => _('Sales Quotation'),
	ST_COSTUPDATE => _('Cost Update'),
	ST_DIMENSION => _('Tracking value'),
	ST_CUSTOMER => _('Customer'),
	ST_SUPPLIER => _('Supplier'),
	ST_ITEM => _('Item'),
	ST_FIXEDASSET => _('Fixed Asset'),
	ST_BANKACCOUNT => _("Bank Account"),
	ST_EMPLOYEE    => _('Employee'),
	ST_PAYSLIP    => _('Employee Payslip'),
	ST_EMPPAYMENT => _('Employee Payment'),
	ST_LEAVE_REQUEST => _('Leave Request'),
	ST_OVERTIME_REQUEST => _('Overtime Request'),
	ST_PAYROLL_PERIOD => _('Payroll Period'),
	ST_SALES_COMMISSION => _('Sales Commission'),
	ST_EMPLOYEE_APPRAISAL => _('Employee Appraisal'),
	ST_HRM_LIFECYCLE_TRANSFER => _('Employee Transfer Lifecycle Command'),
	ST_HRM_LIFECYCLE_SEPARATION => _('Employee Separation Lifecycle Command'),
	ST_HRM_LIFECYCLE_SALARY_REVISION => _('Employee Salary Revision Lifecycle Command'),
	ST_HRM_LIFECYCLE_TRAINING_ASSIGNMENT => _('Employee Training Assignment Lifecycle Command'),
	ST_HRM_LIFECYCLE_PROMOTION => _('Employee Promotion Lifecycle Command'),
	ST_HRM_LIFECYCLE_SUSPENSION => _('Employee Suspension Lifecycle Command'),
	ST_HRM_LIFECYCLE_REINSTATEMENT => _('Employee Reinstatement Lifecycle Command'),
	ST_HRM_LIFECYCLE_HIRE => _('Employee Hire Lifecycle Command'),
	ST_HRM_LIFECYCLE_REHIRE => _('Employee Rehire Lifecycle Command'),
	ST_HRM_LIFECYCLE_CONFIRMATION => _('Employee Confirmation Lifecycle Command'),
	ST_HRM_LIFECYCLE_PROBATION_SCHEDULE => _('Employee Probation Schedule Lifecycle Command'),
	ST_HRM_IDENTIFIER_VERIFICATION => _('Identifier Verification Request'),
	ST_HRM_BANK_ACCOUNT_VERIFICATION => _('Bank Account Verification Request'),
	ST_HRM_BANK_PAYMENT_ELECTION => _('Bank Payment Election'),
	ST_HRM_COMPENSATION_AWARD => _('Base Compensation Award'),
	ST_HRM_COMPENSATION_OPENING_REVIEW => _('Compensation Opening Review'),
	ST_HRM_COMPENSATION_GO_LIVE => _('Compensation Go-Live Approval'),
	ST_HRM_BENEFIT_LIFE_EVENT => _('Benefit Life Event'),
	ST_HRM_PAYROLL_RETRO_PLAN => _('Payroll Retro Correction Plan'),
	ST_HRM_PAYROLL_GL_REVIEW => _('Payroll Journal Finance Review'),
	ST_SALESRETURN => _('Sales RMA'),
	ST_SALESAGREEMENT => _('Sales Agreement'),
	ST_WH_TRANSFER_ORDER => _('Transfer Order'),
	ST_WH_MATERIAL_REQUEST => _('Material Request'),
	ST_WH_SCRAP => _('Scrap Entry'),
	ST_WH_RETURN_ORDER => _('Return Order'),
	ST_WH_CYCLE_COUNT => _('Cycle Count Adjustment'),
	ST_WH_INTERNAL_MOVE => _('Internal Bin Move'),
	ST_RECALL_OUTCOME => _('Recall Outcome'),
	ST_PURCHREQUISITION => _('Purchase Requisition'),
	ST_PURCHRFQ => _('Purchase RFQ'),
	ST_PURCHAGREEMENT => _('Purchase Agreement'),
	ST_PROCUREMENTPLAN => _('Procurement Plan'),
	ST_PURCHMATCHEXCEPTION => _('Purchase Matching Exception'),
	ST_VENDOR_EVALUATION => _('Vendor Evaluation'),
	ST_LOAN_REQUEST => _('Loan Request'),
);

$fa_systypes_array = array (
	ST_INVADJUST => _('Fixed Assets Disposal'),
	ST_COSTUPDATE => _('Fixed Assets Revaluation'),
);

$type_shortcuts = array(
	ST_JOURNAL => _('GJ'), // general journal
	ST_BANKPAYMENT => _('BP'),
	ST_BANKDEPOSIT => _('BD'),
	ST_BANKTRANSFER => _('BT'),
	ST_SALESINVOICE => _('SI'),
	ST_CUSTCREDIT => _('CN'),
	ST_CUSTPAYMENT => _('CP'),
	ST_CUSTDELIVERY => _('DN'),
	ST_LOCTRANSFER => _('IT'), // inventory transfer
	ST_INVADJUST => _('IA'),
	ST_PURCHORDER => _('PO'),
	ST_SUPPINVOICE => _('PI'), // purchase invoice
	ST_SUPPCREDIT => _('PC'),
	ST_SUPPAYMENT => _('SP'),
	ST_SUPPRECEIVE => _('GRN'),
	ST_WORKORDER => _('WO'),
	ST_MANUISSUE => _('WI'),
	ST_MANURECEIVE => _('WP'),
	ST_SALESORDER => _('SO'),
	ST_SALESQUOTE => _('SQ'),
	ST_COSTUPDATE => _('CU'),
	ST_DIMENSION  => _('Dim'),
	ST_PAYSLIP    => _('PS'),
	ST_EMPPAYMENT => _('EP'),
	ST_LEAVE_REQUEST => _('LR'),
	ST_OVERTIME_REQUEST => _('OT'),
	ST_PAYROLL_PERIOD => _('PP'),
	ST_SALES_COMMISSION => _('SCM'),
	ST_EMPLOYEE_APPRAISAL => _('APR'),
	ST_SALESRETURN => _('RMA'),
	ST_SALESAGREEMENT => _('SAGR'),
	ST_PURCHREQUISITION => _('PR'),
	ST_PURCHRFQ => _('RFQ'),
	ST_PURCHAGREEMENT => _('AGR'),
	ST_PROCUREMENTPLAN => _('PPL'),
	ST_PURCHMATCHEXCEPTION => _('PME'),
	ST_VENDOR_EVALUATION => _('VEV'),
	ST_LOAN_REQUEST => _('LRQ'),
	ST_RECALL_OUTCOME => _('RCO')
);

//----------------------------------------------------------------------------------
//		Bank transaction types
//
$bank_account_types = array (
	BT_TRANSFER => _('Savings Account'),
	_('Chequing Account'),
	_('Credit Account'),
	_('Cash Account')
);

$bank_transfer_types = array(
	BT_TRANSFER => _('Transfer'),
	_('Cheque'),
	_('Credit'),
	_('Cash')
);

//----------------------------------------------------------------------------------
//	Payment types
//

$payment_person_types = array (
	PT_MISC => _('Miscellaneous'),
	_('Work Order'),
	_('Customer'),
	_('Supplier'),
	_('Quick Entry'),
	_('Employee')
);

//----------------------------------------------------------------------------------
//	Manufacturing types
//
$wo_types_array = array (
	WO_ASSEMBLY => _('Assemble'),
	WO_UNASSEMBLY => _('Unassemble'),
	WO_ADVANCED => _('Advanced Manufacture')
);

$wo_cost_types = array(
	WO_LABOUR => _('Labour Cost'),
	WO_OVERHEAD => _('Overhead Cost'),
	WO_MATERIALS => _('Materials')
);

//----------------------------------------------------------------------------------
//	GL account classes
//
$class_types = array(
	CL_ASSETS => _('Assets'),
	CL_LIABILITIES => _('Liabilities'),
	CL_EQUITY => _('Equity'),
	CL_INCOME => _('Income'),
	CL_COGS => _('Cost of Goods Sold'),
	CL_EXPENSE => _('Expense'),
);

//----------------------------------------------------------------------------------
//	Quick entry types
//
$quick_actions = array(
	'=' => _('Remainder'), // post current base amount to GL account
	'a' => _('Amount'), // post amount to GL account
	'a+' => _('Amount, increase base'), // post amount to GL account and increase base
	'a-' => _('Amount, reduce base'), // post amount to GL account and reduce base
	'%' => _('% amount of base'),	// store acc*amount% to GL account
	'%+' => _('% amount of base, increase base'),	// ditto & increase base amount
	'%-' => _('% amount of base, reduce base'),	// ditto & reduce base amount
	'T' => _('Taxes added'), // post taxes calculated on base amount
	'T+' => _('Taxes added, increase base'), // ditto & increase base amount
	'T-' => _('Taxes added, reduce base'), // ditto & reduce base amount
	't' => _('Taxes included'), // post taxes calculated on base amount
	't+' => _('Taxes included, increase base'), // ditto & increase base amount
	't-' => _('Taxes included, reduce base') // ditto & reduce base amount
);

$quick_entry_types = array(
	QE_DEPOSIT => _('Bank Deposit'),
	QE_PAYMENT => _('Bank Payment'),
	QE_JOURNAL => _('Journal Entry'),
	QE_SUPPINV => _('Supplier Invoice/Credit')
);

//----------------------------------------------------------------------------------
// depreciation methods
$depreciation_methods = array(
	'D' => _('Declining balance'),
	'S' => _('Straight line'),
	'N' => _('Sum of the Year Digits'),
	'O' => _('One-time'),
);

//----------------------------------------------------------------------------------
// Types of stock items
$stock_types = array(
	'M' => _('Manufactured'),
	'B' => _('Purchased'),
	'D' => _('Service')
);

//----------------------------------------------------------------------------------

$tag_types = array (
	TAG_ACCOUNT   => _('Account'),
	TAG_DIMENSION => _('Tracking value')
);

//----------------------------------------------------------------------------------
// crm contacts categories
$sys_crm_cats = array (
	'cust_branch' => _('Customer branch'),
	'supplier' => _('Supplier'),
	'shipper' => _('Shipper'),
	'company' => _('Company internal')
);

//----------------------------------------------------------------------------------

$pterm_types = array(
	PTT_PRE => _('Prepayment'),
	PTT_CASH => _('Cash'),
	PTT_DAYS => _('After No. of Days'),
	PTT_FOLLOWING => _('Day In Following Month')
);

$tax_algorithms = array( 
	TCA_LINES => _('Sum per line taxes'), 
	TCA_TOTALS => _('Taxes from totals')
);

//----------------------------------------------------------------------------------

$bank_owner_types = array(
	BO_UNKNOWN => _('Unknown'),
	BO_COMPANY => _('Company'),
	BO_CUSTBRANCH => _('Customer'),
	BO_SUPPLIER => _('Supplier')
);

// This month array is for use with the last 3 dateformats. 
$tmonths = array('', _('Jan'),_('Feb'),_('Mar'),_('Apr'),_('May'),_('Jun'),_('Jul'),_('Aug'),_('Sep'),_('Oct'),_('Nov'),_('Dec'));

//
//	FA supported db backend language settings.
//
$supported_collations = array(
	'utf8_xx' => _('Unicode (multilanguage)'),
	'utf8_is' => _('Icelandic'),
	'utf8_lv' => _('Latvian'),
	'utf8_ro' => _('Romanian'),
	'utf8_sl' => _('Slovenian'),
	'utf8_pl' => _('Polish'),
	'utf8_et' => _('Estonian'),
	'utf8_es' => _('Spanish'), // or 'spanish2',
	'utf8_sw' => _('Swedish'),
	'utf8_tr' => _('Turkish'),
	'utf8_cs' => _('Czech'),
	'utf8_da' => _('Danish'),
	'utf8_lt' => _('Lithuanian'),
	'utf8_sk' => _('Slovak'),
	'utf8_sp' => _('Spanish (alternative)'),
	'utf8_fa' => _('Persian'),
	'utf8_hu' => _('Hungarian'),
	'utf8_fr' => _('French'),
	'utf8_it' => _('Italian'),
);
