<?php
/**
 * PAY-AI-001 deterministic assistive runtime custody and bounded HRM adapter.
 *
 * This file stores hash-only requests, outputs and signed reviews for the local
 * deterministic adapter. It does not expose provider/network execution and it
 * never stores raw prompts, generated prose, employee identity, bank data or
 * tax data.
 */
require_once(__DIR__.'/../../../includes/db/query_rows.inc');
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once($path_to_root.'/hrm/includes/payroll/payroll_assistant_contract.inc');
include_once($path_to_root.'/hrm/includes/payroll/payroll_assistant_grounding_contract.inc');
include_once($path_to_root.'/hrm/includes/payroll/payroll_assistant_baseline_contract.inc');
include_once($path_to_root.'/hrm/includes/payroll/payroll_assistant_operational_contract.inc');
include_once($path_to_root.'/hrm/includes/payroll/payroll_assistant_runtime_adapter.inc');
include_once($path_to_root.'/hrm/includes/db/hrm_analytics_headcount_db.inc');
if (!function_exists('append_domain_audit_event'))
    require_once $path_to_root.'/includes/db/domain_audit_db.inc';

/** @return false */
function pay_ai_001_runtime_fail(&$error, $code)
{
    $error = $code;
    return false;
}

/** @return array|null|false */
function pay_ai_001_runtime_optional_one($sql)
{
    $result = db_query($sql);
    if (!$result) return false;
    $count = db_num_rows($result);
    if ($count === 0) return null;
    if ($count !== 1) return false;
    return db_fetch_assoc($result);
}

/** @return bool */
function pay_ai_001_runtime_custody_ready(&$error)
{
    $version = current_database_version();
    if (!is_string($version) || !pay_ai_001_review_workflow_required_for_database_version($version))
        return pay_ai_001_runtime_fail($error, 'ai_review_workflow_not_active');
    if (!pay_ai_001_operational_runtime_allowed_for_database_version($version))
        return pay_ai_001_runtime_fail($error, pay_ai_001_company_opted_out() ? 'ai_company_opted_out' : 'ai_runtime_globally_disabled');
    if (!current_user_has_access('SA_HRMREPORTS'))
        return pay_ai_001_runtime_fail($error, 'permission_denied');
    if (current_company_id_or_minus_one() < 0 || current_user_id_or_zero() <= 0)
        return pay_ai_001_runtime_fail($error, 'authenticated_scope_required');
    if (pay_ai_001_external_provider_execution_allowed())
        return pay_ai_001_runtime_fail($error, 'external_provider_boundary_invalid');
    return true;
}

/** @param array $basis @return string|false */
function pay_ai_001_runtime_hash(array $basis)
{
    return pay_ai_001_grounding_hash($basis);
}

/**
 * Persist immutable request/output hashes for one deterministic result.
 *
 * @param string $capability
 * @param array $fact
 * @param array $result
 * @param string|null $error
 * @return array|false
 */
function pay_ai_001_record_deterministic_output($capability, array $fact, array $result, &$error = null)
{
    $error = null;
    if (!pay_ai_001_runtime_custody_ready($error)) return false;
    if (!in_array((string)$capability, pay_ai_001_supported_capabilities(), true)
        || !isset($result['generated_content_sha256'],$result['grounding_refs_sha256'],$result['baseline_sha256'])
        || !preg_match('/^[a-f0-9]{64}$/D', (string)$result['generated_content_sha256'])
        || !preg_match('/^[a-f0-9]{64}$/D', (string)$result['grounding_refs_sha256'])
        || !preg_match('/^[a-f0-9]{64}$/D', (string)$result['baseline_sha256']))
        return pay_ai_001_runtime_fail($error, 'ai_output_evidence_invalid');

    $company = current_company_id_or_minus_one();
    $actor = current_user_id_or_zero();
    $metric_key = isset($fact['metric_key']) ? (string)$fact['metric_key'] : '';
    $object_scope_sha256 = pay_ai_001_runtime_hash(array('company_id'=>$company,'metric_key'=>$metric_key));
    $field_scope_sha256 = pay_ai_001_runtime_hash(array('fields'=>array('metric_key','current_value','baseline_value','status_code')));
    $minimization_sha256 = pay_ai_001_data_minimization_policy_sha256();
    $provider_policy_sha256 = pay_ai_001_provider_policy_sha256();
    if ($object_scope_sha256 === false || $field_scope_sha256 === false)
        return pay_ai_001_runtime_fail($error, 'ai_scope_hash_failed');

    $request_basis = array(
        'company_id'=>$company,
        'capability_code'=>(string)$capability,
        'purpose_code'=>'hrm_anl_headcount_compare',
        'actor_user_id'=>$actor,
        'authorized_input_refs_sha256'=>(string)$result['grounding_refs_sha256'],
        'object_scope_sha256'=>$object_scope_sha256,
        'field_scope_sha256'=>$field_scope_sha256,
        'data_minimization_sha256'=>$minimization_sha256,
        'provider_policy_sha256'=>$provider_policy_sha256,
        'opt_out_checked'=>1,
    );
    $request_sha256 = pay_ai_001_runtime_hash($request_basis);
    if ($request_sha256 === false) return pay_ai_001_runtime_fail($error, 'ai_request_hash_failed');

    global $transaction_level;
    if (!empty($transaction_level)) return pay_ai_001_runtime_fail($error, 'ai_custody_owned_transaction_required');
    begin_transaction();
    $request = pay_ai_001_runtime_optional_one('SELECT * FROM '.TB_PREF.'hrm_pay_ai_001_requests WHERE company_id='.(int)$company.' AND request_sha256='.db_escape($request_sha256).' LIMIT 2');
    $now = gmdate('Y-m-d H:i:s');
    if ($request === false) { cancel_transaction(); return pay_ai_001_runtime_fail($error, 'ai_request_lookup_failed'); }
    if ($request === null) {
        $sql = 'INSERT INTO '.TB_PREF.'hrm_pay_ai_001_requests '
            .'(company_id,capability_code,purpose_code,actor_user_id,authorized_input_refs_sha256,object_scope_sha256,field_scope_sha256,data_minimization_sha256,provider_policy_sha256,opt_out_checked,request_sha256,requested_at,created_at) VALUES ('
            .(int)$company.','.db_escape($capability).','.db_escape('hrm_anl_headcount_compare').','.(int)$actor.','.db_escape($result['grounding_refs_sha256']).','
            .db_escape($object_scope_sha256).','.db_escape($field_scope_sha256).','.db_escape($minimization_sha256).','.db_escape($provider_policy_sha256).',1,'.db_escape($request_sha256).','.db_escape($now).','.db_escape($now).')';
        if (!db_query($sql)) { cancel_transaction(); return pay_ai_001_runtime_fail($error, 'ai_request_insert_failed'); }
        $request_id = (int)db_insert_id();
    } else {
        $request_id = (int)$request['ai_request_id'];
    }

    $output_basis = array(
        'company_id'=>$company,
        'ai_request_id'=>$request_id,
        'provider_code'=>'local_deterministic',
        'model_version'=>'deterministic-aggregate-delta-v1',
        'generated_content_sha256'=>(string)$result['generated_content_sha256'],
        'grounding_refs_sha256'=>(string)$result['grounding_refs_sha256'],
        'confidence_evidence_sha256'=>(string)$result['baseline_sha256'],
        'abstained'=>false,
        'provider_failure'=>false,
    );
    $output_sha256 = pay_ai_001_runtime_hash($output_basis);
    if ($output_sha256 === false) { cancel_transaction(); return pay_ai_001_runtime_fail($error, 'ai_output_hash_failed'); }
    $output = pay_ai_001_runtime_optional_one('SELECT * FROM '.TB_PREF.'hrm_pay_ai_001_outputs WHERE company_id='.(int)$company.' AND output_sha256='.db_escape($output_sha256).' LIMIT 2');
    if ($output === false) { cancel_transaction(); return pay_ai_001_runtime_fail($error, 'ai_output_lookup_failed'); }
    if ($output === null) {
        $sql = 'INSERT INTO '.TB_PREF.'hrm_pay_ai_001_outputs '
            .'(company_id,ai_request_id,provider_code,model_version,generated_content_sha256,grounding_refs_sha256,confidence_evidence_sha256,abstained,provider_failure,output_sha256,generated_at,created_at) VALUES ('
            .(int)$company.','.(int)$request_id.','.db_escape('local_deterministic').','.db_escape('deterministic-aggregate-delta-v1').','.db_escape($result['generated_content_sha256']).','
            .db_escape($result['grounding_refs_sha256']).','.db_escape($result['baseline_sha256']).',0,0,'.db_escape($output_sha256).','.db_escape($now).','.db_escape($now).')';
        if (!db_query($sql)) { cancel_transaction(); return pay_ai_001_runtime_fail($error, 'ai_output_insert_failed'); }
        $output_id = (int)db_insert_id();
        $idempotent = false;
    } else {
        $output_id = (int)$output['ai_output_id'];
        $idempotent = true;
    }
    commit_transaction();
    return array('ai_request_id'=>$request_id,'ai_output_id'=>$output_id,'request_sha256'=>$request_sha256,'output_sha256'=>$output_sha256,'idempotent'=>$idempotent);
}

/**
 * Run the accepted total-headcount comparison through deterministic PAY-AI.
 * Both inputs come from the governed HRM-ANL-001 runtime under the same actor.
 *
 * @return array|false
 */
function pay_ai_001_run_headcount_assistance($capability, $current_as_of_utc, $baseline_as_of_utc, &$error = null)
{
    $error = null;
    if (!in_array((string)$capability, array('anomaly_ranking','variance_explanation'), true))
        return pay_ai_001_runtime_fail($error, 'assistant_capability_not_exposed_on_screen');
    if ((string)$current_as_of_utc === (string)$baseline_as_of_utc)
        return pay_ai_001_runtime_fail($error, 'assistant_dates_must_differ');
    if (!pay_ai_001_runtime_custody_ready($error)) return false;

    $current = hrm_anl_001_execute_headcount_metric($current_as_of_utc, HRM_ANL_001_HEADCOUNT_PURPOSE, false, false, $error);
    if ($current === false) return false;
    $baseline = hrm_anl_001_execute_headcount_metric($baseline_as_of_utc, HRM_ANL_001_HEADCOUNT_PURPOSE, false, false, $error);
    if ($baseline === false) return false;

    $suppressed = !empty($current['suppressed']) || !empty($baseline['suppressed']);
    $reference_sha256 = pay_ai_001_runtime_hash(array('current_result_sha256'=>$current['result_sha256'],'baseline_result_sha256'=>$baseline['result_sha256']));
    if ($reference_sha256 === false) return pay_ai_001_runtime_fail($error, 'assistant_reference_hash_failed');
    $fact = array(
        'reference_type'=>'hrm_anl_aggregate',
        'reference_sha256'=>$reference_sha256,
        'metric_key'=>'workforce.active_headcount.total',
        'value_kind'=>'count',
        'current_value'=>$suppressed ? null : (int)$current['value'],
        'baseline_value'=>$suppressed ? null : (int)$baseline['value'],
        'status_code'=>$suppressed ? 'suppressed' : 'available',
        'authorized'=>true,
        'opted_out'=>false,
    );
    $version = current_database_version();
    $result = pay_ai_001_execute_deterministic_assistance($version, $capability, array($fact), $error);
    if ($result === false) return false;
    $custody = pay_ai_001_record_deterministic_output($capability, $fact, $result, $error);
    if ($custody === false) return false;
    return array('result'=>$result,'custody'=>$custody,'current'=>$current,'baseline'=>$baseline);
}

/** @return array */
function pay_ai_001_review_dispositions()
{
    return array('accepted','rejected','needs_follow_up');
}

/** @return array */
function pay_ai_001_review_reason_codes()
{
    return array('confirmed','false_positive','needs_data_review','not_actionable');
}

/**
 * Append one human review. Raw review prose is intentionally unsupported;
 * only bounded disposition/reason codes are hashed into immutable evidence.
 *
 * @return array|false
 */
function pay_ai_001_record_output_review($ai_output_id, $disposition_code, $reason_code, &$error = null)
{
    $error = null;
    if (!pay_ai_001_runtime_custody_ready($error)) return false;
    $output_id = filter_var($ai_output_id, FILTER_VALIDATE_INT, array('options'=>array('min_range'=>1)));
    if ($output_id === false
        || !in_array((string)$disposition_code, pay_ai_001_review_dispositions(), true)
        || !in_array((string)$reason_code, pay_ai_001_review_reason_codes(), true))
        return pay_ai_001_runtime_fail($error, 'ai_review_input_invalid');

    $company = current_company_id_or_minus_one();
    $actor = current_user_id_or_zero();
    if (db_transaction_is_open())
        return pay_ai_001_runtime_fail($error, 'ai_review_owned_transaction_required');
    if (!domain_audit_acquire_key_lock($company))
        return pay_ai_001_runtime_fail($error, 'ai_review_audit_unavailable');
    try {
        if (!begin_transaction())
            return pay_ai_001_runtime_fail($error, 'ai_review_transaction_unavailable');
        $output = db_query_single_row('SELECT output_sha256 FROM '.TB_PREF.'hrm_pay_ai_001_outputs'
            .' WHERE company_id='.(int)$company.' AND ai_output_id='.(int)$output_id.' LIMIT 2 FOR UPDATE');
        if ($output === false)
            return pay_ai_001_runtime_fail($error, 'ai_output_not_found');

        $subject = ['company_id' => $company, 'ai_output_id' => (int)$output_id];
        $correlation = domain_audit_subject_correlation('payroll.assistant.review', $subject);
        if ($correlation === false)
            return pay_ai_001_runtime_fail($error, 'ai_review_hash_failed');
        $existing = db_query('SELECT event_id FROM '.TB_PREF.'domain_audit_events'
            .' WHERE company_id='.(int)$company.' AND correlation_id='.db_escape($correlation)
            ." AND ((entity_type='payroll_assistant_output' AND action='payroll.assistant.review')"
            ." OR (legacy_source='hrm_pay_ai_001_reviews' AND action='legacy.business.row.archived')) LIMIT 1");
        if (!$existing)
            return pay_ai_001_runtime_fail($error, 'ai_review_lookup_failed');
        if (db_num_rows($existing) !== 0)
            return pay_ai_001_runtime_fail($error, 'ai_output_already_reviewed');

        $reason_sha256 = pay_ai_001_runtime_hash(['reason_code' => (string)$reason_code]);
        $review = $subject + [
            'reviewer_user_id' => $actor,
            'disposition_code' => (string)$disposition_code,
            'reason_sha256' => $reason_sha256,
            'false_positive' => $reason_code === 'false_positive',
            'appeal_requested' => false,
            'output_sha256' => (string)$output['output_sha256'],
        ];
        $review_sha256 = pay_ai_001_runtime_hash($review);
        if ($reason_sha256 === false || $review_sha256 === false)
            return pay_ai_001_runtime_fail($error, 'ai_review_hash_failed');

        $event = append_domain_audit_event([
            'company_id' => $company,
            'legal_entity_id' => 0,
            'entity_type' => 'payroll_assistant_output',
            'entity_key' => $subject,
            'action' => 'payroll.assistant.review',
            'reason_code' => 'human_review',
            'correlation_id' => $correlation,
            'restricted_diff' => $review + ['review_sha256' => $review_sha256],
        ]);
        if ($event === false || !commit_transaction())
            return pay_ai_001_runtime_fail($error, 'ai_review_insert_failed');
        return ['ai_review_id' => (int)$event['event_id'], 'review_sha256' => $review_sha256,
            'disposition_code' => (string)$disposition_code, 'reason_code' => (string)$reason_code];
    } finally {
        if (db_transaction_is_open())
            cancel_transaction();
        domain_audit_release_key_lock($company);
    }
}
?>
