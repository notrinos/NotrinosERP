<?php
use Notrinos\Security\AreaCode;

require_once dirname(__DIR__).'/src/Security/AreaCode.php';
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
/*
	Security sections groups various areas on both functionality and privilege levels.
	Often analytic inquires are available only for management, and configuration
	for administration or management staff. This is why we have those three
	section type inside near every NotrinosERP module.

	Section codes 0-99 are reserved for core NotrinosERP functionalities.
	A section supports indices through 65535. Historical area codes are preserved.
	External modules can extend security roles system by adding rows to 
	$security_sections and $security_areas using section codes >=100.
	Sections contributed by extensions keep the historical extension namespace.
	Each area uses its section and the corresponding area index.
*/
// DIM-NAM-002: the module terms (Cost & Profit Tracking) are available to every page that loads the security areas.
include_once(dirname(__DIR__).'/includes/tracking/tracking_terms.inc');
// DIM-NAM-003: the company name of each tracking category, for forms, views and report parameters.
include_once(dirname(__DIR__).'/includes/tracking/tracking_axis_label.inc');

define('SS_SADMIN',	1<<8);	// site admin
define('SS_SETUP',	2<<8);	// company level setup
define('SS_SPEC',	3<<8);	// special administration

define('SS_SALES_C',11<<8); // configuration
define('SS_SALES',	12<<8);	// transactions
define('SS_SALES_A',13<<8); // analytic functions/reports/inquires

define('SS_PURCH_C',21<<8);
define('SS_PURCH',	22<<8);
define('SS_PURCH_A',23<<8);

define('SS_ITEMS_C',31<<8);
define('SS_ITEMS',	32<<8);
define('SS_ITEMS_A',33<<8);

define('SS_ASSETS_C',36<<8);
define('SS_ASSETS',	37<<8);
define('SS_ASSETS_A',38<<8);

define('SS_MANUF_C',41<<8);
define('SS_MANUF',	42<<8);
define('SS_MANUF_A',43<<8);

define('SS_DIM_C',	51<<8);
define('SS_DIM',	52<<8);
define('SS_DIM_A',	53<<8);

define('SS_GL_C',	61<<8);
define('SS_GL',		62<<8);
define('SS_GL_A',	63<<8);

define('SS_HRM_C',	71<<8);
define('SS_HRM',	72<<8);
define('SS_HRM_A',	73<<8);

define('SS_CRM_C',	81<<8);
define('SS_CRM',	82<<8);
define('SS_CRM_A',	83<<8);

$security_sections = array(
	SS_SADMIN => _('System administration'),
	SS_SETUP => _('Company setup'),
	SS_SPEC => _('Special maintenance'),
	SS_SALES_C => _('Sales configuration'),
	SS_SALES => _('Sales transactions'),
	SS_SALES_A => _('Sales related reports'),
	SS_PURCH_C => _('Purchase configuration'),
	SS_PURCH => _('Purchase transactions'),
	SS_PURCH_A => _('Purchase analytics'),
	SS_ITEMS_C => _('Inventory configuration'),
	SS_ITEMS => _('Inventory operations'),
	SS_ITEMS_A => _('Inventory analytics'),
	SS_ASSETS_C => _('Fixed Assets configuration'),
	SS_ASSETS => _('Fixed Assets operations'),
	SS_ASSETS_A => _('Fixed Assets analytics'),
	SS_MANUF_C => _('Manufacturing configuration'),
	SS_MANUF => _('Manufacturing transactions'),
	SS_MANUF_A => _('Manufacturing analytics'),
	// DIM-NAM-002: the section names come from the module term source; the SS_DIM codes do not change.
	SS_DIM_C => _('Cost & Profit Tracking setup'),
	SS_DIM => _('Cost & Profit Tracking'),
	SS_GL_C => _('Banking & GL configuration'),
	SS_GL => _('Banking & GL transactions'),
	SS_GL_A => _('Banking & GL analytics'),
	SS_HRM_C => _('Human Resources configuration'),
	SS_HRM => _('Human Resources transactions'),
	SS_HRM_A => _('Human Resources analytics'),
	SS_CRM_C => _('CRM configuration'),
	SS_CRM => _('CRM transactions'),
	SS_CRM_A => _('CRM analytics'),
);

/*
	This table stores security areas available in NotrinosERP. 
	Key is area identifier used to check user rights, values are
	codes stored for each role in security_roles table and description used
	in roles editor.

	Set of allowed access areas codes is retrieved during user login from
	security_roles table, and cached in user profile.

	Special value 'SA_OPEN' is used for publicly available pages like login/logout.
*/
$security_areas =array(

	//	Site administration
	'SA_CREATECOMPANY' =>array(SS_SADMIN|1, _('Install/update companies')),
	'SA_CREATELANGUAGE' => array(SS_SADMIN|2, _('Install/update languages')),
	'SA_CREATEMODULES' => array(SS_SADMIN|3, _('Install/upgrade modules')),
	'SA_SOFTWAREUPGRADE' => array(SS_SADMIN|4, _('Software upgrades')),
	'SA_PAY_CTRY_INSTALL' => array(SS_SADMIN|5, _('Verify/register signed country packs')), // no automatic role grant
	'SA_PAY_CTRY_TRUST' => array(SS_SADMIN|6, _('Country-pack publisher and trust administration')), // no automatic role grant

	//	Company setup
	'SA_SETUPCOMPANY' => array(SS_SETUP|1, _('Company parameters')),
	'SA_SECROLES' => array(SS_SETUP|2, _('Access levels edition')),
	'SA_USERS' => array(SS_SETUP|3, _('Users setup')),
	'SA_POSSETUP' => array(SS_SETUP|4, _('Point of sales definitions')),
	'SA_PRINTERS' => array(SS_SETUP|5, _('Printers configuration')),
	'SA_PRINTPROFILE' => array(SS_SETUP|6, _('Print profiles')),
	'SA_PAYTERMS' => array(SS_SETUP|7, _('Payment terms')),
	'SA_SHIPPING' => array(SS_SETUP|8, _('Shipping ways')),
	'SA_CRSTATUS' => array(SS_SETUP|9, _('Credit status definitions changes')),
	'SA_INVENTORYLOCATION' => array(SS_SETUP|10, _('Inventory locations changes')),
	'SA_INVENTORYMOVETYPE'  => array(SS_SETUP|11, _('Inventory movement types')),
	'SA_WORKCENTRES' => array(SS_SETUP|12, _('Manufacture work centres')),
	'SA_FORMSETUP' => array(SS_SETUP|13, _('Forms setup')),
	'SA_CRMCATEGORY' => array(SS_SETUP|14, _('Contact categories')),
	'SA_APPROVALRULES' => array(SS_SETUP|15, _('Approval workflow configuration')),

	// Special and common functions
	'SA_VOIDTRANSACTION' => array(SS_SPEC|1, _('Voiding transactions')),
	'SA_BACKUP' => array(SS_SPEC|2, _('Database backup/restore')),
	'SA_VIEWPRINTTRANSACTION' => array(SS_SPEC|3, _('Common view/print transactions interface')),
	'SA_ATTACHDOCUMENT' => array(SS_SPEC|4, _('Attaching documents')),
	'SA_SETUPDISPLAY' => array(SS_SPEC|5, _('Display preferences')),
	'SA_CHGPASSWD' => array(SS_SPEC|6, _('Password changes')),
	'SA_EDITOTHERSTRANS' => array(SS_SPEC|7, _('Edit other users transactions')),
	'SA_APPROVALBATCH' => array(SS_SPEC|8, _('Batch approval processing')),
	'SA_APPROVALDIRECT' => array(SS_SPEC|9, _('Direct posting (bypass approval)')), // no automatic role grant
	'SA_APPROVALDASHBOARD' => array(SS_SPEC|10, _('Approval dashboard')),
	'SA_APPROVALINQUIRY' => array(SS_SPEC|11, _('Approval history inquiry')),

	// Sales related functionality
	'SA_SALESTYPES' => array(SS_SALES_C|1, _('Sales types')),
	'SA_SALESPRICE' => array(SS_SALES_C|2, _('Sales prices edition')),
	'SA_SALESMAN' => array(SS_SALES_C|3, _('Sales staff maintenance')),
	'SA_SALESAREA' => array(SS_SALES_C|4, _('Sales areas maintenance')),
	'SA_SALESGROUP' => array(SS_SALES_C|5, _('Sales groups changes')),
	'SA_STEMPLATE' => array(SS_SALES_C|6, _('Sales templates')),
	'SA_SRECURRENT' => array(SS_SALES_C|7, _('Recurrent invoices definitions')),
	'SA_SALESPRICELIST' => array(SS_SALES_C|8, _('Sales pricelists')),
	'SA_SALESQUOTETPL' => array(SS_SALES_C|9, _('Quotation templates')),
	'SA_SALESAGREEMENT' => array(SS_SALES_C|10, _('Sales agreements')),
	'SA_SALESDISCOUNT'   => array(SS_SALES_C|11, _('Discount programs management')),   // Phase 4
	'SA_SALESCOMMISSION' => array(SS_SALES_C|12, _('Commission plans management')),    // Phase 6

	'SA_SALESRETURN'    => array(SS_SALES|11, _('Sales RMA entry')),                   // Phase 5

	'SA_SALESTRANSVIEW' => array(SS_SALES|1,  _('Sales transactions view')),
	'SA_CUSTOMER' => array(SS_SALES|2,  _('Sales customer and branches changes')),
	'SA_SALESQUOTE' => array(SS_SALES|10, _('Sales quotations')),
	'SA_SALESORDER' => array(SS_SALES|3, _('Sales orders edition')),
	'SA_PROJECTTIMESHEET' => array(SS_SALES|14, _('Record project timesheets')), // no automatic role grant
	'SA_SALESDELIVERY' => array(SS_SALES|4, _('Sales deliveries edition')),
	'SA_VATEINVOICE' => array(SS_SALES|15, _('Vietnam VAT sandbox invoices')), // no automatic role grant
	'SA_SALESINVOICE' => array(SS_SALES|5, _('Sales invoices edition')),
	'SA_POSSALE' => array(AreaCode::encode(SS_SALES, 256), _('Point of Sale checkout')), // no automatic role grant
	'SA_SALESCREDITINV' => array(SS_SALES|6, _('Sales credit notes against invoice')),
	'SA_SALESCREDIT' => array(SS_SALES|7, _('Sales freehand credit notes')),
	'SA_SALESPAYMNT' => array(SS_SALES|8, _('Customer payments entry')),
	'SA_SALESALLOC' => array(SS_SALES|9, _('Customer payments allocation')),

	'SA_SALESANALYTIC' => array(SS_SALES_A|1, _('Sales analytical reports')),
	'SA_SALESBULKREP' => array(SS_SALES_A|2, _('Sales document bulk reports')),
	'SA_PRICEREP' => array(SS_SALES_A|3, _('Sales prices listing')),
	'SA_SALESMANREP' => array(SS_SALES_A|4, _('Sales staff listing')),
	'SA_CUSTBULKREP' => array(SS_SALES_A|5, _('Customer bulk listing')),
	'SA_CUSTSTATREP' => array(SS_SALES_A|6, _('Customer status report')),
	'SA_CUSTPAYMREP' => array(SS_SALES_A|7, _('Customer payments report')),

	// === SALES MODULE ENHANCEMENTS (Phase 7) ===
	'SA_SALESDASHBOARD'  => array(SS_SALES_A|8,  _('Sales dashboard')),                // Phase 7
	'SA_SALESREPORT'     => array(SS_SALES_A|9,  _('Advanced sales reports')),         // Phase 7

	// === SALES MODULE ENHANCEMENTS (Phase 8: Credit Control) ===
	'SA_CREDITCONTROL'   => array(SS_SALES|12, _('Credit control management')),        // Phase 8
	'SA_CREDITOVERRIDE'  => array(SS_SALES|13, _('Credit limit override')),            // Phase 8

	// Purchase related functions
	'SA_PURCHASEPRICING' => array(SS_PURCH_C|1, _('Purchase price changes')),

	// === PURCHASING SOURCING WORKFLOW ===
	'SA_PURCHREQUISITION' => array(SS_PURCH_C|2, _('Purchase requisition entry and inquiry')),
	'SA_PURCHRFQ' => array(SS_PURCH_C|3, _('Purchase RFQ entry and inquiry')),
	'SA_PURCHAGREEMENT' => array(SS_PURCH_C|4, _('Purchase agreement entry and inquiry')),
	'SA_VENDOREVALUATION' => array(SS_PURCH_C|5, _('Vendor evaluation, scorecard, and criteria maintenance')),
	'SA_VENDORPRICELIST' => array(SS_PURCH_C|6, _('Vendor pricelist maintenance and comparison')),
	'SA_PURCHTEMPLATE' => array(SS_PURCH_C|7, _('Purchase order template maintenance')),
	'SA_PURCHMATCHCONFIG' => array(SS_PURCH_C|8, _('Purchase matching and bill control configuration')),
	'SA_REORDERRULES' => array(SS_PURCH_C|9, _('Purchasing reorder rules and supplier overlays')),

	'SA_SUPPTRANSVIEW' => array(SS_PURCH|1, _('Supplier transactions view')),
	'SA_SUPPLIER' => array(SS_PURCH|2, _('Suppliers changes')),
	'SA_PURCHASEORDER' => array(SS_PURCH|3, _('Purchase order entry')),
	'SA_GRN' => array(SS_PURCH|4, _('Purchase receive')),
	'SA_SUPPLIERINVOICE' => array(SS_PURCH|5, _('Supplier invoices')),
	'SA_GRNDELETE' => array(SS_PURCH|9, _('Deleting GRN items during invoice entry')),
	'SA_SUPPLIERCREDIT' => array(SS_PURCH|6, _('Supplier credit notes')),
	'SA_SUPPLIERPAYMNT' => array(SS_PURCH|7, _('Supplier payments')),
	'SA_SUPPLIERALLOC' => array(SS_PURCH|8, _('Supplier payments allocations')),
	'SA_PURCHMATCHEXCEPTIONS' => array(SS_PURCH|10, _('Purchase matching exception review and resolution')),
	'SA_PROCUREMENTPLAN' => array(SS_PURCH|11, _('Procurement planning and batch PO generation')),

	'SA_SUPPLIERANALYTIC' => array(SS_PURCH_A|1, _('Supplier analytical reports')),
	'SA_SUPPBULKREP' => array(SS_PURCH_A|2, _('Supplier document bulk reports')),
	'SA_SUPPPAYMREP' => array(SS_PURCH_A|3, _('Supplier payments report')),
	'SA_PURCHDASHBOARD' => array(SS_PURCH_A|4, _('Purchase dashboard')),
	'SA_PURCHREPORT' => array(SS_PURCH_A|5, _('Advanced purchase reports')),

	// Inventory 
	'SA_ITEM' => array(SS_ITEMS_C|1, _('Stock items add/edit')),
	'SA_SALESKIT' => array(SS_ITEMS_C|2, _('Sales kits')),
	'SA_ITEMCATEGORY' => array(SS_ITEMS_C|3, _('Item categories')),
	'SA_UOM' => array(SS_ITEMS_C|4, _('Units of measure')),

	'SA_ITEMSSTATVIEW' => array(SS_ITEMS|1, _('Stock status view')),
	'SA_ITEMSTRANSVIEW' => array(SS_ITEMS|2, _('Stock transactions view')),
	'SA_FORITEMCODE' => array(SS_ITEMS|3, _('Foreign item codes entry')),
	'SA_LOCATIONTRANSFER' => array(SS_ITEMS|4, _('Inventory location transfers')),
	'SA_INVENTORYADJUSTMENT' => array(SS_ITEMS|5, _('Inventory adjustments')),

	'SA_FEFO_EXCEPTION' => array(SS_ITEMS|6, _('Issue a later lot while Enforce FEFO is on')), // no automatic role grant
	'SA_ITEMTRACKING' => array(SS_ITEMS_C|5, _('Item tracking configuration')),
	'SA_TRACKINGSETTINGS' => array(SS_ITEMS_C|6, _('Tracking global settings')),
	'SA_WAREHOUSE_SETUP' => array(SS_ITEMS_C|7, _('Warehouse locations and hierarchy setup')),
	'SA_WAREHOUSE_STORAGE' => array(SS_ITEMS_C|8, _('Storage categories management')),
	'SA_SERIALNUMBER' => array(SS_ITEMS_C|9, _('Serial number management')),
	'SA_SERIALINQUIRY' => array(SS_ITEMS_A|4, _('Serial number inquiry')),
	'SA_BATCHNUMBER' => array(SS_ITEMS_C|10, _('Batch/Lot number management')),
	'SA_BATCHINQUIRY' => array(SS_ITEMS_A|5, _('Batch/Lot number inquiry')),
	'SA_ABC_ANALYSIS' => array(SS_ITEMS_C|11, _('ABC classification analysis')),
	'SA_BARCODELABELS' => array(SS_ITEMS_C|12, _('Barcode labels and scanner')),
	'SA_WAREHOUSE_PUTAWAY' => array(SS_ITEMS_C|13, _('Putaway rules management')),
	'SA_WAREHOUSE_REMOVAL' => array(SS_ITEMS_C|14, _('Removal strategies management')),
	'SA_WAREHOUSE_OPERATIONS' => array(SS_ITEMS_C|15, _('Warehouse receipt operations')),
	'SA_DISPATCH_OPERATIONS' => array(SS_ITEMS_C|16, _('Warehouse dispatch operations')),
	'SA_TRANSFERORDERS' => array(SS_ITEMS_C|17, _('Warehouse transfer orders management')),
	'SA_WAREHOUSE_ROUTES' => array(SS_ITEMS_C|18, _('Warehouse routes and rules management')),
	'SA_WAREHOUSE_PICKING' => array(SS_ITEMS_C|19, _('Warehouse picking operations')),
	'SA_WAREHOUSE_PACKING' => array(SS_ITEMS_C|20, _('Warehouse packing operations')),
	'SA_WAREHOUSE_SHIPPING' => array(SS_ITEMS_C|21, _('Warehouse shipping management')),
	'SA_WAREHOUSE_CYCLE_COUNT' => array(SS_ITEMS_C|22, _('Warehouse cycle counting')),
	'SA_WAREHOUSE_DASHBOARD' => array(SS_ITEMS_A|7, _('Warehouse dashboard and real-time visibility')),
	'SA_QC_PARAMETERS' => array(SS_ITEMS_C|23, _('Quality inspection parameters setup')),
	'SA_QC_INSPECTIONS' => array(SS_ITEMS_C|24, _('Quality inspections entry and management')),
	'SA_QC_OVERRIDE' => array(SS_ITEMS_C|34, _('Override quality inspection results')), // no automatic role grant
	'SA_WARRANTY' => array(SS_ITEMS_C|25, _('Warranty claim management')),
	'SA_RECALL' => array(SS_ITEMS_C|26, _('Recall campaign management')),
	'SA_TRACEABILITY' => array(SS_ITEMS_A|6, _('Lifecycle traceability and audit trail')),
	'SA_WAREHOUSE_REPLENISHMENT' => array(SS_ITEMS_C|27, _('Replenishment engine and rules management')),
	'SA_MATERIALREQUEST' => array(SS_ITEMS_C|28, _('Material request entry and management')),
	'SA_MATERIALREQ_INQUIRY' => array(SS_ITEMS_A|8, _('Material request inquiry and reports')),
	'SA_WAREHOUSE_SCRAP' => array(SS_ITEMS_C|29, _('Scrap entry and management')),
	'SA_WAREHOUSE_RETURNS' => array(SS_ITEMS_C|30, _('Return order processing and disposition')),
	'SA_CROSSDOCK_DROPSHIP' => array(SS_ITEMS_C|31, _('Cross-dock and drop-ship management')),
	'SA_CONSIGNMENT' => array(SS_ITEMS_C|32, _('Consignment and VMI management')),
	'SA_REGULATORY' => array(SS_ITEMS_C|33, _('Regulatory compliance management')),
	'SA_CUSTOMER_EQUIPMENT' => array(SS_ITEMS_A|9, _('Customer equipment register inquiry')),
	'SA_WARRANTY_PROVISION' => array(SS_ITEMS_A|10, _('Warranty provision inquiry and reports')),

	'SA_REORDER' => array(SS_ITEMS_A|1, _('Reorder levels')),
	'SA_ITEMSANALYTIC' => array(SS_ITEMS_A|2, _('Items analytical reports and inquiries')),
	'SA_ITEMSVALREP' => array(SS_ITEMS_A|3, _('Inventory valuation report')),

	// Fixed Assets
	'SA_ASSET' => array(SS_ASSETS_C|1, _('Fixed Asset items add/edit')),
	'SA_ASSETCATEGORY' => array(SS_ASSETS_C|2, _('Fixed Asset categories')),
	'SA_ASSETCLASS' => array(SS_ASSETS_C|4, _('Fixed Asset classes')),

	'SA_ASSETSTRANSVIEW' => array(SS_ASSETS|1, _('Fixed Asset transactions view')),
	'SA_ASSETTRANSFER' => array(SS_ASSETS|2, _('Fixed Asset location transfers')),
	'SA_ASSETDISPOSAL' => array(SS_ASSETS|3, _('Fixed Asset disposals')),
	'SA_DEPRECIATION' => array(SS_ASSETS|4, _('Depreciation')),

	'SA_ASSETSANALYTIC' => array(SS_ASSETS_A|1, _('Fixed Asset analytical reports and inquiries')),

	// Manufacturing module 
	'SA_BOM' => array(SS_MANUF_C|1, _('Bill of Materials')),

	'SA_MANUFTRANSVIEW' => array(SS_MANUF|1, _('Manufacturing operations view')),
	'SA_WORKORDERENTRY' => array(SS_MANUF|2, _('Work order entry')),
	'SA_MANUFISSUE' => array(SS_MANUF|3, _('Material issues entry')),
	'SA_MANUFRECEIVE' => array(SS_MANUF|4, _('Final product receive')),
	'SA_MANUFRELEASE' => array(SS_MANUF|5, _('Work order releases')),

	'SA_WORKORDERANALYTIC' => array(SS_MANUF_A|1, _('Work order analytical reports and inquiries')),
	'SA_WORKORDERCOST' => array(SS_MANUF_A|2, _('Manufacturing cost inquiry')),
	'SA_MANUFBULKREP' => array(SS_MANUF_A|3, _('Work order bulk reports')),
	'SA_BOMREP' => array(SS_MANUF_A|4, _('Bill of materials reports')),

	// Cost & Profit Tracking (internal name: Dimensions; the SA_DIM* codes do not change)
	'SA_DIMTAGS' => array(SS_DIM_C|1, _('Tracking tags')),

	'SA_DIMTRANSVIEW' => array(SS_DIM|1, _('Tracking view')),

	'SA_DIMENSION' => array(SS_DIM|2, _('Tracking entry')),

	'SA_DIMENSIONREP' => array(SS_DIM|3, _('Tracking reports')),

	// Banking and General Ledger
	'SA_ITEMTAXTYPE' => array(SS_GL_C|1, _('Item tax type definitions')),
	'SA_GLACCOUNT' => array(SS_GL_C|2, _('GL accounts edition')),
	'SA_GLACCOUNTGROUP' => array(SS_GL_C|3, _('GL account groups')),
	'SA_GLACCOUNTCLASS' => array(SS_GL_C|4, _('GL account classes')),
	'SA_QUICKENTRY' => array(SS_GL_C|5, _('Quick GL entry definitions')),
	'SA_CURRENCY' => array(SS_GL_C|6, _('Currencies')),
	'SA_BANKACCOUNT' => array(SS_GL_C|7, _('Bank accounts')),
	'SA_TAXRATES' => array(SS_GL_C|8, _('Tax rates')),
	'SA_TAXGROUPS' => array(SS_GL_C|12, _('Tax groups')),
	'SA_FISCALYEARS' => array(SS_GL_C|9, _('Fiscal years maintenance')),
	'SA_GLSETUP' => array(SS_GL_C|10, _('Company GL setup')),
	'SA_GLACCOUNTTAGS' => array(SS_GL_C|11, _('GL Account tags')),
	'SA_GLCLOSE' => array(SS_GL_C|14, _('Closing GL transactions')),
	'SA_GLREOPEN' => array(SS_GL_C|15, _('Reopening GL transactions')), // see below
	'SA_MULTIFISCALYEARS' => array(SS_GL_C|13, _('Allow entry on non closed Fiscal years')),

	'SA_BANKTRANSVIEW' => array(SS_GL|1, _('Bank transactions view')),
	'SA_GLTRANSVIEW' => array(SS_GL|2, _('GL postings view')),
	'SA_EXCHANGERATE' => array(SS_GL|3, _('Exchange rate table changes')),
	'SA_PAYMENT' => array(SS_GL|4, _('Bank payments')),
	'SA_DEPOSIT' => array(SS_GL|5, _('Bank deposits')),
	'SA_BANKTRANSFER' => array(SS_GL|6, _('Bank account transfers')),
	'SA_RECONCILE' => array(SS_GL|7, _('Bank reconciliation')),
	'SA_JOURNALENTRY' => array(SS_GL|8, _('Manual journal entries')),
	'SA_BANKJOURNAL' => array(SS_GL|11, _('Journal entries to bank related accounts')),
	'SA_BUDGETENTRY' => array(SS_GL|9, _('Budget edition')),
	'SA_STANDARDCOST' => array(SS_GL|10, _('Item standard costs')),
	'SA_ACCRUALS' => array(SS_GL|12, _('Revenue / Cost Accruals')),
	'SA_PAY_GL_REVIEW' => array(SS_GL|13, _('Independently review payroll journal intent and mapping evidence')), // no automatic role grant
	'SA_PAY_GL_POST' => array(SS_GL|14, _('Post independently approved payroll journals to GL')), // no automatic role grant
	'SA_PAY_GL_REVERSE' => array(SS_GL|15, _('Reverse or repost payroll journals under controlled recovery')), // no automatic role grant

	'SA_GLANALYTIC' => array(SS_GL_A|1, _('GL analytical reports and inquiries')),
	'SA_TAXREP' => array(SS_GL_A|2, _('Tax reports and inquiries')),
	'SA_BANKREP' => array(SS_GL_A|3, _('Bank reports and inquiries')),
	'SA_GLREP' => array(SS_GL_A|4, _('GL reports and inquiries')),
	'SA_GL_CONSOLIDATION' => array(SS_GL_A|5, _('Group trial balance')), // no automatic role grant

	// Payroll & Human Resources — Configuration (SS_HRM_C)
	'SA_EMPLOYEE'         => array(SS_HRM_C|1,  _('Add/Edit Employee information')),
	'SA_DEPARTMENT'       => array(SS_HRM_C|2,  _('Manage departments')),
	'SA_LEAVETYPE'        => array(SS_HRM_C|3,  _('Leave types')),
	'SA_POSITION'         => array(SS_HRM_C|4,  _('Manage positions')),
	'SA_PAYGRADE'         => array(SS_HRM_C|5,  _('Manage pay grades')),
	'SA_OVERTIME'         => array(SS_HRM_C|6,  _('Overtime types')),
	'SA_JOBCLASS'         => array(SS_HRM_C|7,  _('Job classification')),
	'SA_PAYELEMENT'       => array(SS_HRM_C|8,  _('Pay elements')),
	'SA_PAYELEMENTALLOC'  => array(SS_HRM_C|9,  _('Pay elements allocation')),
	'SA_SALARYSTRUCTURE'  => array(SS_HRM_C|10, _('Salary structure')),
	'SA_LEAVEPOLICY'      => array(SS_HRM_C|11, _('Leave policies')),
	'SA_HOLIDAY'          => array(SS_HRM_C|12, _('Holiday calendar')),
	'SA_WORKSHIFT'        => array(SS_HRM_C|13, _('Work shifts')),
	'SA_WORKINGDAYS'      => array(SS_HRM_C|14, _('Working days configuration')),
	'SA_LOANTYPE'         => array(SS_HRM_C|15, _('Loan/advance types')),
	'SA_TAXBRACKET'       => array(SS_HRM_C|16, _('Income tax brackets')),
	'SA_STATUTORY'        => array(SS_HRM_C|17, _('Statutory deductions')),
	'SA_DEDUCTIONCODE'    => array(SS_HRM_C|18, _('Deduction codes')),
	'SA_DOCTYPE'          => array(SS_HRM_C|19, _('Employee document types')),
	'SA_HRSETTINGS'       => array(SS_HRM_C|20, _('HR module settings')),
	'SA_ATTDEDUCTRULE'    => array(SS_HRM_C|21, _('Attendance deduction rules')),
	'SA_EOSCALC'          => array(SS_HRM_C|22, _('End of service calculation tiers')),
	'SA_IMPORTEMP'        => array(SS_HRM_C|23, _('Import/export employees')),
	'SA_IMPORTATT'        => array(SS_HRM_C|24, _('Import/export attendance')),
	'SA_WORKLOCATION'      => array(SS_HRM_C|25, _('Manage HR work locations')),
	'SA_ESTABLISHMENT'     => array(SS_HRM_C|26, _('Manage HR establishments')),
	'SA_JOB'               => array(SS_HRM_C|27, _('Manage HR jobs')),

	// Payroll & Human Resources — Transactions (SS_HRM)
	'SA_ATTENDANCE'       => array(SS_HRM|1,  _('Attendance entry')),
	'SA_PAYSLIP'          => array(SS_HRM|2,  _('Payslip entry')),
	'SA_EMPLOYEEPAYMENT'  => array(SS_HRM|3,  _('Employee payment advice')),
	'SA_LEAVEREQUEST'     => array(SS_HRM|4,  _('Leave request submission')),
	'SA_LEAVEAPPROVE'     => array(SS_HRM|5,  _('Leave request approval')),
	'SA_OVERTIMEREQUEST'  => array(SS_HRM|6,  _('Overtime entry/request')),
	'SA_OVERTIMEAPPROVE'  => array(SS_HRM|7,  _('Overtime approval')),
	'SA_PAYROLL'          => array(SS_HRM|8,  _('Payroll batch processing')),
	'SA_PAYROLLAPPROVE'   => array(SS_HRM|9,  _('Payroll batch approval')),
	'SA_PAYMENTBATCH'     => array(SS_HRM|10, _('Batch bank payment')),
	'SA_LOAN'             => array(SS_HRM|11, _('Loan/advance management')),
	'SA_EMPTRANSFER'      => array(SS_HRM|12, _('Employee position/dept transfer')),
	'SA_SALARYREVISION'   => array(SS_HRM|13, _('Salary revision with history')),
	'SA_EMPSEPARATION'    => array(SS_HRM|14, _('Employee separation/EOS')),
	'SA_VOIDPAYSLIP'      => array(SS_HRM|15, _('Void/cancel payslips')),
	'SA_PAYROLLPOST'      => array(SS_HRM|16, _('Post approved payroll batches')), // no automatic role grant
	'SA_PAYROLLREVERSE'   => array(SS_HRM|17, _('Cancel approved and reverse posted payroll batches')), // no automatic role grant
	'SA_HRM_VERIFY_IDENTITY_LINK' => array(SS_HRM|18, _('Approve reviewed employee identity links')), // no automatic role grant
	'SA_HRM_CHANGE_BANK_DETAILS' => array(SS_HRM|19, _('Propose employee bank-detail supersession')), // no automatic role grant
	'SA_HRM_MANAGE_PAYMENT_ELECTION' => array(SS_HRM|20, _('Manage employee bank payment elections')), // no automatic role grant
	'SA_HRM_MANAGE_WORK_AUTHORIZATION' => array(SS_HRM|21, _('Manage employee work authorization')), // no automatic role grant
	'SA_HRM_VERIFY_WORK_AUTHORIZATION' => array(SS_HRM|22, _('Verify employee work authorization')), // no automatic role grant
	'SA_HRM_MANAGE_TYPED_ATTRIBUTE_DEFINITION' => array(SS_HRM|23, _('Manage custom field definitions')), // no automatic role grant
	'SA_HRM_APPROVE_TYPED_ATTRIBUTE_DEFINITION' => array(SS_HRM|24, _('Approve custom field definitions')), // no automatic role grant
	'SA_HRM_MANAGE_TYPED_ATTRIBUTE_VALUE' => array(SS_HRM|25, _('Manage custom field values')), // no automatic role grant
	'SA_HRM_VIEW_TYPED_ATTRIBUTE_VALUE' => array(SS_HRM|26, _('View custom field values')), // no automatic role grant
	'SA_HRM_ACCESS_SENSITIVE_TYPED_ATTRIBUTE_VALUE' => array(SS_HRM|27, _('Access confidential/restricted custom field values')), // no automatic role grant
	'SA_HRM_ACCESS_TYPED_ATTRIBUTE_SCOPE_HR' => array(SS_HRM|28, _('Access HR-owned custom field values')), // no automatic role grant
	'SA_HRM_ACCESS_TYPED_ATTRIBUTE_SCOPE_PAYROLL' => array(SS_HRM|29, _('Access payroll-owned custom field values')), // no automatic role grant
	'SA_HRM_ACCESS_TYPED_ATTRIBUTE_SCOPE_SECURITY' => array(SS_HRM|30, _('Access security-owned custom field values')), // no automatic role grant
	'SA_HRM_ACCESS_TYPED_ATTRIBUTE_SCOPE_LOCALIZATION' => array(SS_HRM|31, _('Access localization-owned custom field values')), // no automatic role grant
	'SA_HRM_MANAGE_TYPED_ATTRIBUTE_DEFINITION_LIFECYCLE' => array(SS_HRM|32, _('Manage custom field definition lifecycle')), // no automatic role grant
	'SA_HRM_APPROVE_TYPED_ATTRIBUTE_DEFINITION_LIFECYCLE' => array(SS_HRM|33, _('Approve custom field definition lifecycle')), // no automatic role grant
	'SA_HRM_VIEW_TYPED_ATTRIBUTE_LEGACY_MAPPING' => array(SS_HRM|34, _('View restricted legacy custom field mapping inventory')), // no automatic role grant
	'SA_HRM_MANAGE_TYPED_ATTRIBUTE_LEGACY_MAPPING' => array(SS_HRM|35, _('Manage explicit legacy custom field mappings')), // no automatic role grant
	'SA_HRM_APPROVE_TYPED_ATTRIBUTE_LEGACY_MAPPING' => array(SS_HRM|36, _('Approve explicit legacy custom field mappings')), // no automatic role grant
	'SA_HRM_EXECUTE_TYPED_ATTRIBUTE_LEGACY_CONVERSION' => array(SS_HRM|37, _('Execute approved legacy custom field conversion')), // no automatic role grant
	'SA_HRM_VIEW_TYPED_ATTRIBUTE_LEGACY_CONVERSION_STATUS' => array(SS_HRM|38, _('View legacy custom field conversion reconciliation status')), // no automatic role grant
	'SA_HRM_VIEW_TYPED_ATTRIBUTE_LEGACY_BULK_CANDIDATES' => array(SS_HRM|39, _('View bounded legacy custom field bulk-conversion candidates')), // no automatic role grant
	'SA_HRM_MANAGE_TYPED_ATTRIBUTE_LEGACY_BATCH' => array(SS_HRM|40, _('Create bounded legacy custom field conversion batch drafts')), // no automatic role grant
	'SA_HRM_APPROVE_TYPED_ATTRIBUTE_LEGACY_BATCH' => array(SS_HRM|41, _('Approve bounded legacy custom field conversion batches')), // no automatic role grant
	'SA_HRM_EXECUTE_TYPED_ATTRIBUTE_LEGACY_BATCH' => array(SS_HRM|42, _('Execute approved bounded legacy custom field conversion batches')), // no automatic role grant
	'SA_HRM_RECOVER_TYPED_ATTRIBUTE_LEGACY_BATCH' => array(SS_HRM|43, _('Forward-reauthorize expired unexecuted legacy custom field conversion batches')), // no automatic role grant
	'SA_HRM_VIEW_TYPED_ATTRIBUTE_LEGACY_BULK_RECONCILIATION' => array(SS_HRM|44, _('View legacy custom field bulk-conversion reconciliation evidence')), // no automatic role grant
	'SA_HRM_MANAGE_TYPED_ATTRIBUTE_LEGACY_CLEANUP' => array(SS_HRM|45, _('Create recovery-bound legacy custom field cleanup authorization requests')), // no automatic role grant
	'SA_HRM_APPROVE_TYPED_ATTRIBUTE_LEGACY_CLEANUP' => array(SS_HRM|46, _('Approve recovery-bound legacy custom field cleanup authorization requests')), // no automatic role grant
	'SA_HRM_EXECUTE_TYPED_ATTRIBUTE_LEGACY_CLEANUP' => array(SS_HRM|47, _('Execute approved reconciled legacy custom field cleanup requests')), // no automatic role grant
	'SA_HRM_RECOVER_TYPED_ATTRIBUTE_LEGACY_CLEANUP' => array(SS_HRM|48, _('Forward-reauthorize expired unexecuted legacy custom field cleanup requests')), // no automatic role grant
	'SA_HRM_VIEW_TYPED_ATTRIBUTE_LEGACY_CLEANUP_COMPLETION' => array(SS_HRM|49, _('View post-cleanup legacy custom field completion evidence')), // no automatic role grant
	'SA_HRM_MANAGE_ESS_IDENTITY_LINK' => array(SS_HRM|50, _('Create reviewed ESS account-to-Worker identity link requests')), // no automatic role grant
	'SA_HRM_APPROVE_ESS_IDENTITY_LINK' => array(SS_HRM|51, _('Approve reviewed ESS account-to-Worker identity links')), // no automatic role grant
	'SA_HRM_ESS_VIEW_TEAM' => array(SS_HRM|52, _('View assignment-scoped ESS manager team')), // no automatic role grant
	'SA_HRM_MANAGE_ESS_MANAGER_DELEGATION' => array(SS_HRM|53, _('Create dated ESS manager delegation requests')), // no automatic role grant
	'SA_HRM_APPROVE_ESS_MANAGER_DELEGATION' => array(SS_HRM|54, _('Approve dated ESS manager delegations')), // no automatic role grant
	'SA_HRM_ESS_REQUEST_SELF_PROFILE_CHANGE' => array(SS_HRM|55, _('Request bounded self-service profile changes')), // no automatic role grant
	'SA_HRM_APPROVE_ESS_SELF_PROFILE_CHANGE' => array(SS_HRM|56, _('Approve bounded ESS self-profile change requests')), // no automatic role grant
	'SA_HRM_EXECUTE_ESS_SELF_PROFILE_CHANGE' => array(SS_HRM|57, _('Execute approved bounded ESS self-profile changes')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_RULE_ARTIFACT' => array(SS_HRM|58, _('Manage payroll rule decision and rate tables and import candidates')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_RULE_IMPORT' => array(SS_HRM|59, _('Independently review payroll rule legacy import packages')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_RULE_IMPORT' => array(SS_HRM|60, _('Execute approved payroll rule imports for simulation')), // no automatic role grant
	'SA_HRM_AUTHOR_PAY_RULE' => array(SS_HRM|61, _('Author payroll rule lifecycle drafts')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_RULE' => array(SS_HRM|62, _('Independently review payroll rule lifecycle drafts')), // no automatic role grant
	'SA_HRM_PUBLISH_PAY_RULE' => array(SS_HRM|63, _('Publish reviewed payroll rule lifecycle versions as governance evidence')), // no automatic role grant
	'SA_HRM_WITHDRAW_PAY_RULE' => array(SS_HRM|64, _('Withdraw or supersede published payroll rule lifecycle versions')), // no automatic role grant
	'SA_HRM_DECLARE_PAY_RULE_EMERGENCY' => array(SS_HRM|65, _('Declare restricted emergency payroll rule version changes')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_RULE_JURISDICTION' => array(SS_HRM|66, _('Manage payroll rule jurisdiction facts and applicability metadata')), // no automatic role grant
	'SA_HRM_RESOLVE_PAY_RULE_JURISDICTION' => array(SS_HRM|67, _('Execute payroll rule jurisdiction and precedence resolution')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_RULE_MIGRATION' => array(SS_HRM|68, _('Inventory payroll rule legacy conversion candidates')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_RULE_MIGRATION' => array(SS_HRM|69, _('Independently review payroll rule conversion exceptions and bindings')), // no automatic role grant
	'SA_HRM_RUN_PAY_RULE_SHADOW' => array(SS_HRM|70, _('Execute non-authoritative payroll rule shadow comparisons')), // no automatic role grant
	'SA_HRM_APPROVE_PAY_RULE_ACTIVATION' => array(SS_HRM|71, _('Approve evidence-complete payroll rule activation eligibility')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_RULE_ACTIVATION' => array(SS_HRM|72, _('Execute approved scoped payroll rule activation commands')), // no automatic role grant
	'SA_HRM_FAILBACK_PAY_RULE' => array(SS_HRM|73, _('Execute authorized payroll rule failback to the legacy rule path')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_CORE' => array(SS_HRM|74, _('Propose payroll calendar, group and conversion changes')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_CORE' => array(SS_HRM|75, _('Independently review payroll proposals and conversions')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_CORE' => array(SS_HRM|76, _('Execute approved bounded payroll seed and conversion commands')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_CORE_INPUT' => array(SS_HRM|77, _('Write approved payroll inputs with their evidence')), // no automatic role grant
	'SA_HRM_OVERRIDE_PAY_CORE_INPUT' => array(SS_HRM|78, _('Write reason-bound payroll approved-input overrides')), // no automatic role grant
	'SA_HRM_SEAL_PAY_CORE_RESULT' => array(SS_HRM|79, _('Seal immutable payroll execution input snapshots')), // no automatic role grant
	'SA_HRM_WRITE_PAY_CORE_RESULT' => array(SS_HRM|80, _('Write immutable payroll execution results, lines and minimized traces')), // no automatic role grant
	'SA_HRM_VERIFY_PAY_CORE_RESULT' => array(SS_HRM|81, _('Independently verify payroll immutable result integrity')), // no automatic role grant
	'SA_HRM_RECOVER_PAY_CORE_RESULT' => array(SS_HRM|82, _('Record payroll reconciliation and recovery evidence')), // no automatic role grant
	'SA_HRM_ARCHIVE_PAY_CORE_RESULT' => array(SS_HRM|83, _('Record non-destructive payroll archive and restore evidence')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_CORE_CALC' => array(SS_HRM|84, _('Execute deterministic payroll calculation plans against sealed snapshots')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_CORE_BALANCE' => array(SS_HRM|85, _('Define payroll balance and accumulator definitions')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_CORE_BALANCE' => array(SS_HRM|86, _('Independently review payroll balance opening and reconciliation evidence')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_CORE_BALANCE' => array(SS_HRM|87, _('Append payroll balance movements and opening conversions')), // no automatic role grant
	'SA_HRM_VIEW_PAY_CORE_BALANCE' => array(SS_HRM|88, _('View scoped payroll balance projections')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_CORE_RETRO' => array(SS_HRM|89, _('Propose payroll retro, correction and reversal commands')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_CORE_RETRO' => array(SS_HRM|90, _('Independently review payroll retro evidence and correction plans')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_CORE_RETRO' => array(SS_HRM|91, _('Execute approved bounded payroll retro correction and recovery commands')), // no automatic role grant
	'SA_HRM_VIEW_PAY_CORE_RETRO' => array(SS_HRM|92, _('View scoped payroll retro lineage and obligation evidence')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_CORE_VALIDATION' => array(SS_HRM|93, _('Manage payroll validation definitions and threshold policies')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_CORE_VALIDATION' => array(SS_HRM|94, _('Execute scoped payroll validators and variance commands')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_CORE_VALIDATION' => array(SS_HRM|95, _('Independently review payroll validation and reconciliation evidence')), // no automatic role grant
	'SA_HRM_RESOLVE_PAY_CORE_VALIDATION' => array(SS_HRM|96, _('Resolve payroll validation findings')), // no automatic role grant
	'SA_HRM_SIGNOFF_PAY_CORE_VALIDATION' => array(SS_HRM|97, _('Sign off exact immutable payroll readiness evidence')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_CORE_RUN' => array(SS_HRM|98, _('Start restartable payroll runs')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_CORE_RUN' => array(SS_HRM|99, _('Execute bounded payroll run chunks and finalization')), // no automatic role grant
	'SA_HRM_RECOVER_PAY_CORE_RUN' => array(SS_HRM|100, _('Execute forward-only payroll run recovery and reconciliation')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_CORE_PROJECTION' => array(SS_HRM|101, _('Prepare payroll approval and legacy projection evidence')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_CORE_PROJECTION' => array(SS_HRM|102, _('Independently review payroll shadow parity and go-live readiness')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_CORE_PROJECTION' => array(SS_HRM|103, _('Execute active payroll legacy payslip projection writes')), // no automatic role grant
	'SA_HRM_APPROVE_PAY_CORE_RESULT' => array(SS_HRM|104, _('Approve exact immutable payroll result sets through the central workflow')), // no automatic role grant
	'SA_HRM_ACTIVATE_PAY_CORE_PROJECTION' => array(SS_HRM|105, _('Activate evidence-complete payroll projection authority')), // no automatic role grant
	'SA_HRM_FALLBACK_PAY_CORE_PROJECTION' => array(SS_HRM|106, _('Execute payroll projection fallback')), // no automatic role grant
	'SA_HRM_RECOVER_PAY_CORE_PROJECTION' => array(SS_HRM|107, _('Record forward-only payroll projection recovery evidence')), // no automatic role grant
	'SA_HRM_MANAGE_TIME' => array(SS_HRM|108, _('Manage effective-dated work patterns')), // no automatic role grant
	'SA_HRM_INGEST_TIME' => array(SS_HRM|109, _('Ingest raw time events')), // no automatic role grant
	'SA_HRM_REVIEW_TIME' => array(SS_HRM|110, _('Review assignment-scoped interpreted time evidence')), // no automatic role grant
	'SA_HRM_APPROVE_TIME' => array(SS_HRM|111, _('Approve reviewed time under independent evidence custody')), // no automatic role grant
	'SA_HRM_MIGRATE_TIME' => array(SS_HRM|112, _('Convert legacy attendance into time records')), // no automatic role grant
	'SA_HRM_MAP_TIME_PAYROLL' => array(SS_HRM|113, _('Manage explicit approved-time to payroll input mappings')), // no automatic role grant
	'SA_HRM_EXECUTE_TIME_PAYROLL' => array(SS_HRM|114, _('Execute approved-time payroll input adapters')), // no automatic role grant
	'SA_HRM_MANAGE_OVERTIME_POLICY' => array(SS_HRM|115, _('Manage overtime qualification policy evidence')), // no automatic role grant
	'SA_HRM_QUALIFY_OVERTIME' => array(SS_HRM|116, _('Qualify approved time under overtime policy')), // no automatic role grant
	'SA_HRM_INGEST_TIME_IMPORT' => array(SS_HRM|117, _('Ingest external time batches into raw time events')), // no automatic role grant
	'SA_HRM_MANAGE_TIME_CONNECTOR' => array(SS_HRM|118, _('Manage external time connector contracts')), // no automatic role grant
	'SA_HRM_EXECUTE_OVERTIME_PAYROLL' => array(SS_HRM|119, _('Execute qualified-overtime payroll input adapters')), // no automatic role grant
	'SA_HRM_MANAGE_LEAVE_POLICY' => array(SS_HRM|120, _('Manage effective-dated leave policy successors')), // no automatic role grant
	'SA_HRM_MIGRATE_LEAVE' => array(SS_HRM|121, _('Inventory legacy leave balances for the opening conversion')), // no automatic role grant
	'SA_HRM_REVIEW_LEAVE_OPENING' => array(SS_HRM|122, _('Independently review leave opening conversion evidence')), // no automatic role grant
	'SA_HRM_EXECUTE_LEAVE_LEDGER' => array(SS_HRM|123, _('Execute leave ledger reservations, consumption and lifecycle movements')), // no automatic role grant
	'SA_HRM_RECOVER_LEAVE' => array(SS_HRM|124, _('Append leave reconciliation and recovery evidence')), // no automatic role grant
	'SA_HRM_DONATE_LEAVE' => array(SS_HRM|125, _('Execute explicitly authorized leave donation quantity transfers')), // no automatic role grant
	'SA_HRM_CASHOUT_LEAVE' => array(SS_HRM|126, _('Record authorized leave cash-out quantity custody without payment authority')), // no automatic role grant
	'SA_HRM_MAP_LEAVE_PAYROLL' => array(SS_HRM|127, _('Manage explicit leave-to-payroll-input mappings')), // no automatic role grant
	'SA_HRM_EXECUTE_LEAVE_PAYROLL' => array(SS_HRM|128, _('Execute approved-leave payroll input adapters')), // no automatic role grant
	'SA_HRM_MANAGE_COMPENSATION' => array(SS_HRM|129, _('Manage compensation ranges, cycles, budgets and award requests')), // no automatic role grant
	'SA_HRM_REVIEW_COMPENSATION' => array(SS_HRM|130, _('Independently review compensation records and awards')), // no automatic role grant
	'SA_HRM_EXECUTE_COMPENSATION' => array(SS_HRM|131, _('Execute independently approved compensation go-lives and awards')), // no automatic role grant
	'SA_HRM_MIGRATE_COMPENSATION' => array(SS_HRM|132, _('Inventory and plan the compensation go-live')), // no automatic role grant
	'SA_HRM_RECOVER_COMPENSATION' => array(SS_HRM|133, _('Reconcile and recover compensation projections')), // no automatic role grant
	'SA_HRM_MAP_COMPENSATION_PAYROLL' => array(SS_HRM|134, _('Manage explicit compensation-to-payroll-input mappings')), // no automatic role grant
	'SA_HRM_EXECUTE_COMPENSATION_PAYROLL' => array(SS_HRM|135, _('Execute compensation payroll input adapters')), // no automatic role grant
	'SA_HRM_MANAGE_BENEFITS' => array(SS_HRM|136, _('Manage optional benefit plans, versions and enrollment windows')), // no automatic role grant
	'SA_HRM_ENROLL_BENEFITS' => array(SS_HRM|137, _('Create optional benefit elections and waivers')), // no automatic role grant
	'SA_HRM_REVIEW_BENEFITS' => array(SS_HRM|138, _('Independently review benefit life events')), // no automatic role grant
	'SA_HRM_EXECUTE_BENEFITS' => array(SS_HRM|139, _('Execute independently reviewed benefit life events')), // no automatic role grant
	'SA_HRM_MANAGE_BENEFIT_PRIVATE' => array(SS_HRM|140, _('Manage restricted dependant consent and benefit-private evidence')), // no automatic role grant
	'SA_HRM_MANAGE_BENEFIT_PACK' => array(SS_HRM|141, _('Manage versioned country/benefit pack adapter contracts')), // no automatic role grant
	'SA_HRM_MANAGE_BENEFIT_PROVIDER' => array(SS_HRM|142, _('Manage minimized provider adapter contracts')), // no automatic role grant
	'SA_HRM_EXECUTE_BENEFIT_COSTING' => array(SS_HRM|143, _('Execute benefit contribution costing and arrears')), // no automatic role grant
	'SA_HRM_EXECUTE_BENEFIT_PROVIDER' => array(SS_HRM|144, _('Execute minimized benefit provider operations')), // no automatic role grant
	'SA_HRM_RECONCILE_BENEFIT_PROVIDER' => array(SS_HRM|145, _('Independently reconcile benefit provider operations')), // no automatic role grant
	'SA_HRM_MAP_BENEFIT_PAYROLL' => array(SS_HRM|146, _('Manage explicit benefit-to-payroll and balance mappings')), // no automatic role grant
	'SA_HRM_EXECUTE_BENEFIT_PAYROLL' => array(SS_HRM|147, _('Execute benefit payroll handoffs')), // no automatic role grant
	'SA_HRM_ESS_VIEW_SELF' => array(SS_HRM|148, _('View server-scoped employee self service')), // no automatic role grant
	'SA_HRM_ESS_REQUEST_TIME' => array(SS_HRM|149, _('Submit server-scoped ESS time and overtime requests')), // no automatic role grant
	'SA_HRM_ESS_REQUEST_LEAVE' => array(SS_HRM|150, _('Submit server-scoped ESS leave requests')), // no automatic role grant
	'SA_HRM_ESS_ENROLL_BENEFITS' => array(SS_HRM|151, _('Initiate server-scoped benefit elections')), // no automatic role grant
	'SA_HRM_ESS_VIEW_PAY' => array(SS_HRM|152, _('View server-scoped sensitive pay and payslip data')), // no automatic role grant
	'SA_HRM_ESS_VIEW_DOCUMENTS' => array(SS_HRM|153, _('View and download server-scoped workforce documents')), // no automatic role grant
	'SA_HRM_ESS_APPROVE_TEAM' => array(SS_HRM|154, _('Act on approval items within current ESS team scope')), // no automatic role grant
	'SA_HRM_ESS_MANAGE_PROXY' => array(SS_HRM|155, _('Narrow and revoke effective-dated ESS delegation capabilities')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_CTRY_ACTIVATION' => array(SS_HRM|156, _('Create country-pack activation lifecycle proposals')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_CTRY_ACTIVATION' => array(SS_HRM|157, _('Independently review country-pack activation impact and proposals')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_CTRY_ACTIVATION' => array(SS_HRM|158, _('Execute independently approved country-pack activation lifecycle changes')), // no automatic role grant
	'SA_HRM_RECOVER_PAY_CTRY_ACTIVATION' => array(SS_HRM|159, _('Recover or suspend country-pack activation lifecycle state')), // no automatic role grant
	'SA_HRM_VALIDATE_PAY_CTRY_CERTIFICATION' => array(SS_HRM|160, _('Technically validate country-pack certification evidence')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_CTRY_PAYROLL' => array(SS_HRM|161, _('Independently review country-pack payroll certification evidence')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_CTRY_LEGAL' => array(SS_HRM|162, _('Independently review country-pack legal certification evidence')), // no automatic role grant
	'SA_HRM_CERTIFY_PAY_CTRY' => array(SS_HRM|163, _('Issue scoped country-pack certification decisions after required reviews')), // no automatic role grant
	'SA_HRM_PUBLISH_PAY_CTRY' => array(SS_HRM|164, _('Publish valid scoped country-pack certification claims')), // no automatic role grant
	'SA_HRM_SUSPEND_PAY_CTRY_CERTIFICATION' => array(SS_HRM|165, _('Emergency suspend or revoke country-pack certification claims')), // no automatic role grant
	'SA_HRM_RECOVER_PAY_CTRY_CERTIFICATION' => array(SS_HRM|166, _('Reconcile and recover country-pack certification state')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_CTRY_UPDATE' => array(SS_HRM|167, _('Manage scoped regulatory country-pack update audiences and recipients')), // no automatic role grant
	'SA_HRM_ACK_PAY_CTRY_UPDATE' => array(SS_HRM|168, _('Acknowledge assigned scoped regulatory country-pack updates')), // no automatic role grant
	'SA_HRM_ESCALATE_PAY_CTRY_UPDATE' => array(SS_HRM|169, _('Record reminders and escalations for scoped country-pack updates')), // no automatic role grant
	'SA_HRM_RESOLVE_PAY_CTRY_UPDATE' => array(SS_HRM|170, _('Resolve scoped regulatory country-pack update notices with evidence')), // no automatic role grant
	'SA_HRM_DELIVER_PAY_CTRY_UPDATE' => array(SS_HRM|171, _('Dispatch scoped regulatory country-pack update notifications to approved in-app provider')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_GL_INTENT' => array(SS_HRM|172, _('Prepare approved-result-bound payroll journal intent')), // no automatic role grant
	'SA_HRM_PREPARE_PAY_PMT' => array(SS_HRM|173, _('Prepare payroll payment intents and batches')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_PMT' => array(SS_HRM|174, _('Independently review payroll payment intents and batches')), // no automatic role grant
	'SA_HRM_RELEASE_PAY_PMT' => array(SS_HRM|175, _('Release independently approved payroll payment batches')), // no automatic role grant
	'SA_HRM_TRANSMIT_PAY_PMT' => array(SS_HRM|176, _('Transmit approved payroll payment files through payment providers')), // no automatic role grant
	'SA_HRM_RECOVER_PAY_PMT' => array(SS_HRM|177, _('Recover, return, reissue and reconcile payroll payments')), // no automatic role grant
	'SA_HRM_PREPARE_PAY_FIL' => array(SS_HRM|178, _('Prepare statutory filing obligations and source data')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_FIL' => array(SS_HRM|179, _('Independently review statutory filing obligations')), // no automatic role grant
	'SA_HRM_AUTHORIZE_PAY_FIL' => array(SS_HRM|180, _('Authorize statutory filing files after independent review')), // no automatic role grant
	'SA_HRM_SUBMIT_PAY_FIL' => array(SS_HRM|181, _('Submit authorized statutory filing files through filing connectors')), // no automatic role grant
	'SA_HRM_RECOVER_PAY_FIL' => array(SS_HRM|182, _('Recover, correct and amend statutory filing evidence')), // no automatic role grant
	'SA_HRM_MANAGE_PAY_API' => array(SS_HRM|183, _('Create payroll API provisioning requests')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_API' => array(SS_HRM|184, _('Independently review payroll API provisioning requests')), // no automatic role grant
	'SA_HRM_APPROVE_PAY_API' => array(SS_HRM|185, _('Independently approve reviewed payroll API provisioning requests')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_API' => array(SS_HRM|186, _('Execute approved payroll API provisioning requests')), // no automatic role grant
	'SA_HRM_REQUEST_PAY_API_REPROCESS' => array(SS_HRM|187, _('Request payroll API dead-letter reprocess authorization')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_API_REPROCESS' => array(SS_HRM|188, _('Independently review payroll API dead-letter reprocess requests')), // no automatic role grant
	'SA_HRM_APPROVE_PAY_API_REPROCESS' => array(SS_HRM|189, _('Independently approve reviewed payroll API dead-letter reprocess requests')), // no automatic role grant
	'SA_HRM_EXECUTE_PAY_API_REPROCESS' => array(SS_HRM|190, _('Execute separately authorized payroll API dead-letter reprocess dispatch')), // no automatic role grant
	'SA_HRM_PREPARE_PAY_REC' => array(SS_HRM|191, _('Prepare payroll reconciliation profiles, evidence sets and checklists')), // no automatic role grant
	'SA_HRM_REVIEW_PAY_REC' => array(SS_HRM|192, _('Independently review payroll reconciliation evidence')), // no automatic role grant
	'SA_HRM_APPROVE_PAY_REC' => array(SS_HRM|193, _('Independently approve reviewed payroll reconciliation close evidence')), // no automatic role grant
	'SA_HRM_CLOSE_PAY_REC' => array(SS_HRM|194, _('Execute separately authorized payroll close after current reconciliation')), // no automatic role grant
	'SA_HRM_RECOVER_PAY_REC' => array(SS_HRM|195, _('Recover and correct payroll reconciliation close evidence')), // no automatic role grant

	// Payroll & Human Resources — Analytics (SS_HRM_A)
	'SA_EMPLOYEETRANSVIEW' => array(SS_HRM_A|1,  _('Employee transactions view')),
	'SA_EMPLOYEEREP'       => array(SS_HRM_A|2,  _('Employee reports and inquiries')),
	'SA_ATTINQUIRY'        => array(SS_HRM_A|3,  _('Attendance inquiry')),
	'SA_LEAVEINQUIRY'      => array(SS_HRM_A|4,  _('Leave balance inquiry')),
	'SA_PAYSLIPINQUIRY'    => array(SS_HRM_A|5,  _('Payslip inquiry / history')),
	'SA_PAYROLLSUMMARY'    => array(SS_HRM_A|6,  _('Payroll period summary')),
	'SA_EMPHISTORY'        => array(SS_HRM_A|7,  _('Employee change history')),
	'SA_LOANREPORT'        => array(SS_HRM_A|8,  _('Loan outstanding report')),
	'SA_DEPTCOST'          => array(SS_HRM_A|9,  _('Department payroll cost')),
	'SA_HRMREPORTS'        => array(SS_HRM_A|10, _('HRM print reports')),
	'SA_HRM_VIEW_SALARY'   => array(SS_HRM_A|11, _('View restricted employee compensation')), // no automatic role grant
	'SA_HRM_VIEW_BANK_DETAILS' => array(SS_HRM_A|12, _('View masked employee bank details')), // no automatic role grant
	'SA_HRM_VIEW_IDENTITY_DETAILS' => array(SS_HRM_A|13, _('View masked employee identity and tax details')), // no automatic role grant
	'SA_HRM_VIEW_PAY_RULE_ARTIFACT' => array(SS_HRM_A|14, _('View payroll rule table and import evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_RULE_LIFECYCLE' => array(SS_HRM_A|15, _('View payroll rule lifecycle and regulatory evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_RULE_RESOLUTION' => array(SS_HRM_A|16, _('View payroll rule jurisdiction and resolution evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_RULE_MIGRATION' => array(SS_HRM_A|17, _('View payroll rule conversion, shadow and go-live evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_CORE' => array(SS_HRM_A|18, _('View payroll calendar, group, relationship and conversion evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_CORE_TRACE_DIGEST' => array(SS_HRM_A|19, _('View restricted payroll trace digests under compensation scope')), // no automatic role grant
	'SA_HRM_VIEW_PAY_CORE_VALIDATION' => array(SS_HRM_A|20, _('View scoped payroll validation, variance and signoff evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_CORE_RUN' => array(SS_HRM_A|21, _('View safe scoped payroll run state and checkpoint summaries')), // no automatic role grant
	'SA_HRM_VIEW_PAY_CORE_PROJECTION' => array(SS_HRM_A|22, _('View scoped payroll approval, projection, parity and go-live evidence')), // no automatic role grant
	'SA_HRM_VIEW_TIME' => array(SS_HRM_A|23, _('View scoped work-pattern and approved-time evidence')), // no automatic role grant
	'SA_HRM_VIEW_TIME_IMPORT' => array(SS_HRM_A|24, _('View scoped overtime qualification and import custody evidence')), // no automatic role grant
	'SA_HRM_VIEW_LEAVE_GOVERNANCE' => array(SS_HRM_A|25, _('View scoped leave policy, ledger and reconciliation evidence')), // no automatic role grant
	'SA_HRM_VIEW_COMPENSATION_GOVERNANCE' => array(SS_HRM_A|26, _('View scoped compensation ranges, awards and reconciliation evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_CTRY_UPDATE' => array(SS_HRM_A|27, _('View assigned scoped regulatory country-pack update notices')), // no automatic role grant
	'SA_HRM_VIEW_PAY_GL' => array(SS_HRM_A|28, _('View scoped payroll journal and allocation evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_PMT' => array(SS_HRM_A|29, _('View scoped payroll payment intent and batch evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_FIL' => array(SS_HRM_A|30, _('View scoped statutory filing obligation and source evidence')), // no automatic role grant
	'SA_HRM_VIEW_PAY_REC' => array(SS_HRM_A|31, _('View scoped payroll reconciliation and close evidence')), // no automatic role grant

	// CRM — Configuration (SS_CRM_C)
	'SA_CRM_SETTINGS'      => array(SS_CRM_C|1,  _('CRM module settings')),
	'SA_CRM_TEAM'          => array(SS_CRM_C|2,  _('Sales team management')),

	// CRM — Transactions (SS_CRM)
	'SA_CRM_LEAD'          => array(SS_CRM|1,  _('Lead management')),
	'SA_CRM_OPPORTUNITY'   => array(SS_CRM|2,  _('Opportunity management')),
	'SA_CRM_ACTIVITY'      => array(SS_CRM|3,  _('Activity scheduling')),
	'SA_CRM_CAMPAIGN'      => array(SS_CRM|4,  _('Campaign management')),
	'SA_CRM_CONTRACT'      => array(SS_CRM|5,  _('Contract management')),
	'SA_CRM_APPOINTMENT'   => array(SS_CRM|6,  _('Appointment management')),
	'SA_CRM_SERVICETICKETS' => array(SS_CRM|7,  _('Customer service tickets')), // no automatic role grant

	// CRM — Analytics (SS_CRM_A)
	'SA_CRM_PIPELINE'      => array(SS_CRM_A|1,  _('Pipeline view and inquiry')),
	'SA_CRM_REPORT'        => array(SS_CRM_A|2,  _('CRM reports and analytics')),
);

if (!@$SysPrefs->allow_gl_reopen)
	unset($security_areas['SA_GLREOPEN']);
/*
	This function should be called whenever we want to extend core access level system
	with new security areas and/or sections i.e.: 
	. on any page with non-standard security areas
	. in security roles editor
	The call should be placed between session.inc inclusion and page() call.
	Extension section numbers retain the historical allocation.
*/
function add_access_extensions() {
	global $security_areas, $security_sections, $installed_extensions;
	$registered_codes = array_fill_keys(array_column($security_areas, 0), true);

	foreach($installed_extensions as $extid => $ext) {
		$accext = hook_invoke($ext['package'], 'install_access', $dummy);
		if ($accext == null) continue;

		$scode = 100;
		$acode = 100;
		$extsections = $accext[1];
		$extareas = $accext[0];
		$extcode = $extid<<16;
		
		$trans = array();
		foreach($extsections as $code =>$name) {
			if ($scode > 255)
				break;
			$trans[$code] = $scode<<8;
			// reassign section codes
			$security_sections[$trans[$code]|$extcode] = $name;
			$scode++;
		}
		foreach($extareas as $code => $area) {
			$index = $acode++;
			$registered_section = AreaCode::section($area[0]);
			if ($registered_section === null || isset($security_areas[$code]) || $index > 65535)
				continue;
			$section = $registered_section & 0xff00;
			// extension modules:
			// if area belongs to nonstandard section
			// use translated section codes and
			// preserve lower part of area code
			if (isset($trans[$section]))
				$section = $trans[$section];
				// otherwise assign next available
				// area code >99
			$area[0] = AreaCode::encode($extcode | $section, $index);
			if (isset($registered_codes[$area[0]]))
				continue;
			$registered_codes[$area[0]] = true;
			$security_areas[$code] = $area;
		}
	}
}

function check_edit_access($name) {
	global $input_security;

	$access = @$input_security[$name];

	if (!$access)
		$access = @$input_security['']; // default access level

	if (!$access)
		return true; // if constraint is not defined edit access is allowed

	return  user_check_access($access);
}
/*
	Returns POST value or null if edit access to $name control is forbidden.
*/
function access_post($name, $dflt=null) {
	if (!check_edit_access($name))
		return $dflt;
	else
		return get_post($name, $dflt);
}

/*
	Returns numeric input value or null if edit access to $name control is forbidden.
*/
function access_num($name, $dflt=null) {
	if (!check_edit_access($name))
		return $dflt;
	else
		return input_num($name, $dflt);
}
