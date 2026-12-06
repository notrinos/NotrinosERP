<?php
/** HRM-FND-004 governed bank-account-verification-request browser boundary policy. */
require_once(__DIR__.'/../includes/value_helpers.inc');
require_once(__DIR__.'/hrm_step_up_route.inc');
require_once(__DIR__.'/../hrm/includes/db/person_bank_account_verification_request_db.inc');
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_DB_VERSION')) define('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_DB_VERSION','1.0.307');
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_MAX_QUERY_BYTES')) define('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_MAX_QUERY_BYTES',8192);
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_MAX_CODE_BYTES')) define('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_MAX_CODE_BYTES',4096);
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ATTEMPT_KEY')) define('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ATTEMPT_KEY','hrm_bank_account_verification_request_route_attempts');
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_MAX_ATTEMPTS')) define('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_MAX_ATTEMPTS',8);
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ATTEMPT_WINDOW')) define('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ATTEMPT_WINDOW',60);
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ASSURED_TTL')) define('HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ASSURED_TTL',300);

function hrm_bank_account_verification_request_route_ready()
{
    if (!function_exists('get_company_pref')) return false;
    return version_compare((string)get_company_pref('version_id', true), HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_DB_VERSION, '>=');
}

function hrm_bank_account_verification_request_route_authenticated()
{
    return hrm_step_up_route_signed_in_with('hrm_bank_account_verification_request_permission');
}

/** Exact OIDC callback parser; employee/action/return parameters are forbidden. */
function hrm_bank_account_verification_request_route_parse_callback($method,$raw_query)
{
    return hrm_step_up_route_parse_callback($method,$raw_query,
        HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_MAX_QUERY_BYTES,HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_MAX_CODE_BYTES);
}

function hrm_bank_account_verification_request_route_consume_attempt($now=null)
{
    return hrm_step_up_route_consume_attempt(HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ATTEMPT_KEY,
        HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_MAX_ATTEMPTS,HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ATTEMPT_WINDOW,$now);
}

function hrm_bank_account_verification_request_route_reset_attempts(){unset($_SESSION[HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ATTEMPT_KEY]);}

function hrm_bank_account_verification_request_route_callback_path($script_name)
{
    return hrm_step_up_route_page_path($script_name,'/hrm/manage/person_bank_account_verification_request.php');
}

function hrm_bank_account_verification_request_route_local_path($script_name,$employee_ref,$result)
{
    return hrm_step_up_route_local_path(hrm_bank_account_verification_request_route_callback_path($script_name),$employee_ref,'step_up',$result,
        array('assured','retry','failed','success'));
}

function hrm_bank_account_verification_request_route_redirect_local($script_name,$employee_ref,$result)
{
    return hrm_step_up_route_redirect(hrm_bank_account_verification_request_route_local_path($script_name,$employee_ref,$result));
}

/** Store only non-secret proof-of-step-up context; never store target bank material. */
function hrm_bank_account_verification_request_route_bind_assured($result,$now=null)
{
    return hrm_step_up_route_bind_assured('hrm_bank_account_verification_request_assured',$result,
        array(HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ACTION_CLASS),
        array('person_bank_account_id','bank_account_row_version'),HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ASSURED_TTL,$now);
}

function hrm_bank_account_verification_request_route_assured($employee_ref,$now=null)
{
    return hrm_step_up_route_assured('hrm_bank_account_verification_request_assured',
        array(HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ACTION_CLASS),$employee_ref,$now);
}

function hrm_bank_account_verification_request_route_clear_assured(){unset($_SESSION['hrm_bank_account_verification_request_assured']);}

function hrm_bank_account_verification_request_route_issue_confirm_csrf($assured,$now=null)
{
    return hrm_step_up_route_issue_confirm_csrf('hrm_bank_account_verification_request_confirm_csrf',$assured,
        HRM_BANK_ACCOUNT_VERIFICATION_REQUEST_ROUTE_ASSURED_TTL,$now);
}

function hrm_bank_account_verification_request_route_consume_confirm_csrf($assured,$token,$now=null)
{
    return hrm_step_up_route_consume_confirm_csrf('hrm_bank_account_verification_request_confirm_csrf',$assured,$token,$now);
}

function hrm_bank_account_verification_request_route_set_flash($employee_ref,$result)
{
    $employee_ref=parse_employee_reference($employee_ref);
    if($employee_ref===false||!is_array($result))return false;
    $request_id=isset($result['verification_request_id'])?(int)$result['verification_request_id']:(isset($result['request_id'])?(int)$result['request_id']:0);
    $draft_id=isset($result['approval_draft_id'])?(int)$result['approval_draft_id']:(isset($result['draft_id'])?(int)$result['draft_id']:0);
    $status=isset($result['request_status'])?(string)$result['request_status']:(isset($result['status'])?(string)$result['status']:'submitted');
    if(strlen($status)>32||preg_match('/^[A-Za-z0-9_.:-]+$/D',$status)!==1)return false;
    $_SESSION['hrm_bank_account_verification_request_flash']=array('employee_ref'=>$employee_ref,'verification_request_id'=>$request_id,
        'approval_draft_id'=>$draft_id,'status'=>$status);return true;
}
function hrm_bank_account_verification_request_route_take_flash($employee_ref)
{
    return hrm_step_up_route_take_flash('hrm_bank_account_verification_request_flash',$employee_ref);
}

