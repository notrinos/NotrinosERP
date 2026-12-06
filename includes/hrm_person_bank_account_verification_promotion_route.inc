<?php
/** HRM-FND-004 evidence-bound Person bank-account promotion browser boundary policy. */
require_once(__DIR__.'/../includes/value_helpers.inc');
require_once(__DIR__.'/hrm_step_up_route.inc');
require_once(__DIR__.'/../hrm/includes/db/person_bank_account_verification_request_db.inc');
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_PROMOTION_ROUTE_DB_VERSION')) define('HRM_BANK_ACCOUNT_VERIFICATION_PROMOTION_ROUTE_DB_VERSION','1.0.309');
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_PROMOTION_ROUTE_INTENT_TTL')) define('HRM_BANK_ACCOUNT_VERIFICATION_PROMOTION_ROUTE_INTENT_TTL',300);
if (!defined('HRM_BANK_ACCOUNT_VERIFICATION_PROMOTION_ROUTE_MAX_INTENTS')) define('HRM_BANK_ACCOUNT_VERIFICATION_PROMOTION_ROUTE_MAX_INTENTS',32);

function hrm_bank_account_verification_promotion_route_ready()
{
    return function_exists('get_company_pref')
        && version_compare((string)get_company_pref('version_id', true), HRM_BANK_ACCOUNT_VERIFICATION_PROMOTION_ROUTE_DB_VERSION, '>=');
}

function hrm_bank_account_verification_promotion_route_authenticated()
{
    return hrm_step_up_route_signed_in_with('hrm_bank_account_verification_request_permission');
}

function hrm_bank_account_verification_promotion_route_issue_intent($employee_ref, $candidate, $now = null)
{
    return hrm_step_up_route_issue_intent('hrm_bank_account_verification_promotion_intents',$employee_ref,$candidate,
        array('verification_evidence_id','evidence_row_version','request_row_version','bank_account_row_version'),
        HRM_BANK_ACCOUNT_VERIFICATION_PROMOTION_ROUTE_MAX_INTENTS,HRM_BANK_ACCOUNT_VERIFICATION_PROMOTION_ROUTE_INTENT_TTL,$now);
}

function hrm_bank_account_verification_promotion_route_consume_intent($employee_ref, $token, $now = null)
{
    return hrm_step_up_route_consume_intent('hrm_bank_account_verification_promotion_intents',$employee_ref,$token,$now);
}

function hrm_bank_account_verification_promotion_route_local_path($script_name, $employee_ref, $result)
{
    return hrm_step_up_route_local_path(hrm_step_up_route_page_path($script_name,'/hrm/manage/person_bank_account_verification_promotion.php'),
        $employee_ref,'promotion',$result,array('success','failed'));
}

function hrm_bank_account_verification_promotion_route_redirect_local($script_name, $employee_ref, $result)
{
    return hrm_step_up_route_redirect(hrm_bank_account_verification_promotion_route_local_path($script_name,$employee_ref,$result));
}

function hrm_bank_account_verification_promotion_route_set_flash($employee_ref, $result)
{
    $employee_ref=parse_employee_reference($employee_ref);
    if($employee_ref===false||!is_array($result)||!isset($result['verification_evidence_id'],$result['person_bank_account_id'],$result['bank_account_row_version'],$result['status']))return false;
    $status=(string)$result['status'];
    if(!in_array($status,array('promoted','already_promoted'),true))return false;
    $_SESSION['hrm_bank_account_verification_promotion_flash']=array(
        'employee_ref'=>$employee_ref,'verification_evidence_id'=>(int)$result['verification_evidence_id'],
        'person_bank_account_id'=>(int)$result['person_bank_account_id'],'bank_account_row_version'=>(int)$result['bank_account_row_version'],
        'status'=>$status
    );
    return true;
}

function hrm_bank_account_verification_promotion_route_take_flash($employee_ref)
{
    return hrm_step_up_route_take_flash('hrm_bank_account_verification_promotion_flash',$employee_ref);
}

