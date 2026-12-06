<?php
/** HRM-FND-004 governed bank-payment-election browser boundary policy. */
require_once(__DIR__.'/../includes/value_helpers.inc');
require_once(__DIR__.'/hrm_step_up_route.inc');
require_once(__DIR__.'/../hrm/includes/db/person_bank_account_payment_election_db.inc');
if (!defined('HRM_BANK_PAYMENT_ELECTION_ROUTE_DB_VERSION')) define('HRM_BANK_PAYMENT_ELECTION_ROUTE_DB_VERSION','1.0.312');
if (!defined('HRM_BANK_PAYMENT_ELECTION_ROUTE_MAX_QUERY_BYTES')) define('HRM_BANK_PAYMENT_ELECTION_ROUTE_MAX_QUERY_BYTES',8192);
if (!defined('HRM_BANK_PAYMENT_ELECTION_ROUTE_MAX_CODE_BYTES')) define('HRM_BANK_PAYMENT_ELECTION_ROUTE_MAX_CODE_BYTES',4096);
if (!defined('HRM_BANK_PAYMENT_ELECTION_ROUTE_ATTEMPT_KEY')) define('HRM_BANK_PAYMENT_ELECTION_ROUTE_ATTEMPT_KEY','hrm_bank_payment_election_route_attempts');
if (!defined('HRM_BANK_PAYMENT_ELECTION_ROUTE_MAX_ATTEMPTS')) define('HRM_BANK_PAYMENT_ELECTION_ROUTE_MAX_ATTEMPTS',8);
if (!defined('HRM_BANK_PAYMENT_ELECTION_ROUTE_ATTEMPT_WINDOW')) define('HRM_BANK_PAYMENT_ELECTION_ROUTE_ATTEMPT_WINDOW',60);
if (!defined('HRM_BANK_PAYMENT_ELECTION_ROUTE_ASSURED_TTL')) define('HRM_BANK_PAYMENT_ELECTION_ROUTE_ASSURED_TTL',300);

function hrm_bank_payment_election_route_ready()
{
    if (!function_exists('get_company_pref')) return false;
    return version_compare((string)get_company_pref('version_id', true), HRM_BANK_PAYMENT_ELECTION_ROUTE_DB_VERSION, '>=');
}

function hrm_bank_payment_election_route_authenticated()
{
    return hrm_step_up_route_signed_in_with('hrm_bank_payment_election_permission');
}

/** Exact OIDC callback parser; employee/action/return parameters are forbidden. */
function hrm_bank_payment_election_route_parse_callback($method,$raw_query)
{
    return hrm_step_up_route_parse_callback($method,$raw_query,
        HRM_BANK_PAYMENT_ELECTION_ROUTE_MAX_QUERY_BYTES,HRM_BANK_PAYMENT_ELECTION_ROUTE_MAX_CODE_BYTES);
}

function hrm_bank_payment_election_route_consume_attempt($now=null)
{
    return hrm_step_up_route_consume_attempt(HRM_BANK_PAYMENT_ELECTION_ROUTE_ATTEMPT_KEY,
        HRM_BANK_PAYMENT_ELECTION_ROUTE_MAX_ATTEMPTS,HRM_BANK_PAYMENT_ELECTION_ROUTE_ATTEMPT_WINDOW,$now);
}

function hrm_bank_payment_election_route_reset_attempts(){unset($_SESSION[HRM_BANK_PAYMENT_ELECTION_ROUTE_ATTEMPT_KEY]);}

function hrm_bank_payment_election_route_callback_path($script_name)
{
    return hrm_step_up_route_page_path($script_name,'/hrm/manage/person_bank_payment_election.php');
}

function hrm_bank_payment_election_route_local_path($script_name,$employee_ref,$result)
{
    return hrm_step_up_route_local_path(hrm_bank_payment_election_route_callback_path($script_name),$employee_ref,'step_up',$result,
        array('assured','retry','failed','success'));
}

function hrm_bank_payment_election_route_redirect_local($script_name,$employee_ref,$result)
{
    return hrm_step_up_route_redirect(hrm_bank_payment_election_route_local_path($script_name,$employee_ref,$result));
}

/** Canonicalize an invalid/untrusted callback GET before rendering anything from its query string. */
function hrm_bank_payment_election_route_invalid_callback_path($script_name,$employee_ref=false)
{
    $callback=hrm_bank_payment_election_route_callback_path($script_name);
    if($callback===false)return false;
    $employee_ref=parse_employee_reference($employee_ref);
    return $employee_ref===false?$callback:$callback.'?employee_id='.rawurlencode($employee_ref).'&step_up=failed';
}

function hrm_bank_payment_election_route_redirect_invalid_callback($script_name,$employee_ref=false)
{
    return hrm_step_up_route_redirect(hrm_bank_payment_election_route_invalid_callback_path($script_name,$employee_ref));
}

/** Store only non-secret proof-of-step-up context; never store target bank material. */
function hrm_bank_payment_election_route_bind_assured($result,$now=null)
{
    return hrm_step_up_route_bind_assured('hrm_bank_payment_election_assured',$result,
        array(HRM_BANK_PAYMENT_ELECTION_SUBMIT_ACTION_CLASS,HRM_BANK_PAYMENT_ELECTION_APPROVE_ACTION_CLASS),
        array('object_id','object_row_version'),HRM_BANK_PAYMENT_ELECTION_ROUTE_ASSURED_TTL,$now);
}

function hrm_bank_payment_election_route_assured($employee_ref,$now=null)
{
    return hrm_step_up_route_assured('hrm_bank_payment_election_assured',
        array(HRM_BANK_PAYMENT_ELECTION_SUBMIT_ACTION_CLASS,HRM_BANK_PAYMENT_ELECTION_APPROVE_ACTION_CLASS),$employee_ref,$now);
}

function hrm_bank_payment_election_route_clear_assured(){unset($_SESSION['hrm_bank_payment_election_assured']);}

function hrm_bank_payment_election_route_issue_confirm_csrf($assured,$now=null)
{
    return hrm_step_up_route_issue_confirm_csrf('hrm_bank_payment_election_confirm_csrf',$assured,
        HRM_BANK_PAYMENT_ELECTION_ROUTE_ASSURED_TTL,$now);
}

function hrm_bank_payment_election_route_consume_confirm_csrf($assured,$token,$now=null)
{
    return hrm_step_up_route_consume_confirm_csrf('hrm_bank_payment_election_confirm_csrf',$assured,$token,$now);
}

function hrm_bank_payment_election_route_set_flash($employee_ref,$result)
{
    $employee_ref=parse_employee_reference($employee_ref);
    if($employee_ref===false||!is_array($result)||!isset($result['payment_election_id'],$result['status']))return false;
    $status=(string)$result['status'];
    if(strlen($status)>32||preg_match('/^[A-Za-z0-9_.:-]+$/D',$status)!==1)return false;
    $_SESSION['hrm_bank_payment_election_flash']=array('employee_ref'=>$employee_ref,
        'payment_election_id'=>(int)$result['payment_election_id'],
        'approval_draft_id'=>isset($result['approval_draft_id'])?(int)$result['approval_draft_id']:0,
        'status'=>$status);
    return true;
}
function hrm_bank_payment_election_route_take_flash($employee_ref)
{
    return hrm_step_up_route_take_flash('hrm_bank_payment_election_flash',$employee_ref);
}

