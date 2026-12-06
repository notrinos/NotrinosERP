<?php
/** PAY-ECO-001 signed/reproducible artifact-admission writer. */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
require_once(__DIR__.'/../../../includes/db/query_rows.inc');
include_once($path_to_root.'/hrm/includes/payroll/payroll_pack_marketplace_contract.inc');
include_once(dirname(__FILE__).'/payroll_pack_marketplace_sandbox_db.inc');

function pay_eco_001_artifact_admission_iso($sql_value,&$error)
{
    $epoch=strtotime((string)$sql_value.' UTC');
    if($epoch===false)return pay_eco_001_fail($error,'artifact_admission_time_state_invalid');
    return gmdate('Y-m-d\TH:i:s\Z',$epoch);
}
function pay_eco_001_artifact_admission_effective($from,$to,$now_epoch)
{
    $f=strtotime((string)$from.' UTC');$t=$to===null?null:strtotime((string)$to.' UTC');
    return $f!==false&&($to===null||$t!==false)&&$f<=(int)$now_epoch&&($t===null||$t>=(int)$now_epoch);
}

/**
 * Append evidence that one immutable candidate is signed, reproducible and clear under
 * the currently effective authoritative vulnerability snapshot. This is admission
 * evidence only; it does not publish, install, activate or execute the pack.
 */
function pay_eco_001_write_artifact_admission($request,&$error,$now_epoch=null)
{
    $error=null;if(!pay_eco_001_validate_artifact_admission_request($request,$error))return false;
    $actor=pay_eco_001_onboarding_actor_id();$now_epoch=$now_epoch===null?time():(int)$now_epoch;
    if($actor<=0||$now_epoch<=0||!pay_eco_001_onboarding_access(PAY_ECO_001_ARTIFACT_ADMISSION_PERMISSION))return pay_eco_001_fail($error,'artifact_admission_authority_denied');
    if(!pay_eco_001_onboarding_owned_transaction($error))return false;$ok=false;$out=false;
    do{
        $candidate=pay_eco_001_onboarding_exact_row(
            'SELECT c.catalog_candidate_id,c.publisher_profile_id,c.pack_version_id,c.candidate_code,c.compatibility_sha256,c.certification_sha256,c.support_sha256,c.vulnerability_sha256,c.revocation_state_sha256,c.sandbox_profile_sha256,c.submitted_by,c.submitted_at,c.candidate_sha256,'.
            'v.version,v.manifest_sha256,v.semantic_root,v.evidence_root,v.publisher_code,v.signer_code,v.key_id,v.signed_at,p.pack_code,ep.publisher_id,pub.identity_sha256 AS publisher_identity_sha256,pub.valid_from AS publisher_valid_from,pub.valid_to AS publisher_valid_to '.
            'FROM '.TB_PREF.'pay_eco_001_pack_candidates c INNER JOIN '.TB_PREF.'pay_ctry_pack_versions v ON v.pack_version_id=c.pack_version_id INNER JOIN '
              .TB_PREF.'pay_ctry_packs p ON p.pack_id=v.pack_id INNER JOIN '.TB_PREF.'pay_eco_001_publisher_profiles ep ON ep.publisher_profile_id=c.publisher_profile_id INNER JOIN '
              .TB_PREF.'pay_ctry_publishers pub ON pub.publisher_id=ep.publisher_id WHERE c.catalog_candidate_id='.(int)$request['catalog_candidate_id']
              .' LIMIT 2 FOR UPDATE',$error,false);
        if($candidate===false)break;
        $candidatePayload=array('publisher_profile_id'=>(int)$candidate['publisher_profile_id'],'pack_version_id'=>(int)$candidate['pack_version_id'],
          'candidate_code'=>(string)$candidate['candidate_code'],'compatibility_sha256'=>(string)$candidate['compatibility_sha256'],
          'certification_sha256'=>(string)$candidate['certification_sha256'],'support_sha256'=>(string)$candidate['support_sha256'],
          'vulnerability_sha256'=>(string)$candidate['vulnerability_sha256'],'revocation_state_sha256'=>(string)$candidate['revocation_state_sha256'],
          'sandbox_profile_sha256'=>(string)$candidate['sandbox_profile_sha256'],'submitted_by'=>(int)$candidate['submitted_by'],
          'submitted_at'=>pay_eco_001_artifact_admission_iso($candidate['submitted_at'],$error),'candidate_sha256'=>(string)$candidate['candidate_sha256']);
        if($candidatePayload['submitted_at']===false||!pay_eco_001_validate_pack_candidate($candidatePayload,$error)){$error='artifact_admission_candidate_integrity_invalid';break;}
        if(!pay_eco_001_artifact_admission_effective($candidate['publisher_valid_from'],$candidate['publisher_valid_to'],$now_epoch)){$error='artifact_admission_publisher_not_effective';break;}
        $publisherRevocation=pay_eco_001_onboarding_exact_row('SELECT publisher_revocation_id,revocation_sha256 FROM '.TB_PREF.'pay_ctry_publisher_revocations WHERE publisher_id='.(int)$candidate['publisher_id'].' LIMIT 2 FOR UPDATE',$error,true);if($publisherRevocation===false)break;if(is_array($publisherRevocation)){$error='artifact_admission_publisher_revoked';break;}

        $verification=pay_eco_001_onboarding_exact_row('SELECT verification_report_id,pack_version_id,candidate_pack_code,candidate_version,manifest_sha256,'
          .'publisher_code,signer_code,key_id,trust_decision,trusted_time_decision,revocation_decision,'
          .'semantic_root,evidence_root,forbidden_content_result,capability_result,dependency_result,'
          .'final_status,failure_code,report_sha256,verified_by,created_at FROM '
          .TB_PREF.'pay_ctry_verification_reports WHERE pack_version_id='.(int)$candidate['pack_version_id']." AND final_status='accepted' ORDER BY verification_report_id DESC LIMIT 1 FOR UPDATE",
          $error,false);
        if($verification===false){
          if($error==='onboarding_state_missing')$error='artifact_admission_accepted_verification_required';
          break;
        }
        foreach(array('report_sha256','manifest_sha256','semantic_root','evidence_root') as $field)if(!pay_eco_001_sha((string)$verification[$field])){$error='artifact_admission_verification_digest_invalid';break 2;}
        if((int)$verification['pack_version_id']!==(int)$candidate['pack_version_id']||(string)$verification['candidate_pack_code']!==(string)$candidate['pack_code']||
          (string)$verification['candidate_version']!==(string)$candidate['version']||(string)$verification['manifest_sha256']!==(string)$candidate['manifest_sha256']||
          (string)$verification['semantic_root']!==(string)$candidate['semantic_root']||(string)$verification['evidence_root']!==(string)$candidate['evidence_root']||
          (string)$verification['publisher_code']!==(string)$candidate['publisher_code']||(string)$verification['signer_code']!==(string)$candidate['signer_code']||
          (string)$verification['key_id']!==(string)$candidate['key_id']||(string)$verification['trust_decision']!=='trusted'||
          (string)$verification['trusted_time_decision']!=='trusted_time_valid'||(string)$verification['revocation_decision']!=='not_revoked'||
          (string)$verification['forbidden_content_result']!=='pass'||(string)$verification['capability_result']!=='pass'||
          (string)$verification['dependency_result']!=='pass'||$verification['failure_code']!==null){
          $error='artifact_admission_verification_lineage_invalid';
          break;
        }

        $signing=pay_eco_001_onboarding_exact_row('SELECT s.signer_id,s.identity_sha256 AS signer_identity_sha256,k.trust_key_id,k.algorithm,k.public_key_sha256,k.valid_from,k.valid_to,k.key_sha256 FROM '
          .TB_PREF.'pay_ctry_signers s INNER JOIN '.TB_PREF.'pay_ctry_trust_keys k ON k.signer_id=s.signer_id WHERE s.publisher_id='
          .(int)$candidate['publisher_id'].' AND s.signer_code='.pay_ctry_001_sql_hex((string)$candidate['signer_code']).' AND k.key_id='
          .pay_ctry_001_sql_hex((string)$candidate['key_id']).' LIMIT 2 FOR UPDATE',$error,false);
        if($signing===false)break;
        foreach(array('signer_identity_sha256','public_key_sha256','key_sha256') as $field)if(!pay_eco_001_sha((string)$signing[$field])){$error='artifact_admission_signing_lineage_invalid';break 2;}
        $signedEpoch=strtotime((string)$candidate['signed_at'].' UTC');if($signedEpoch===false||!pay_eco_001_artifact_admission_effective($signing['valid_from'],$signing['valid_to'],$signedEpoch)){$error='artifact_admission_signing_key_time_invalid';break;}
        $keyRevocation=pay_eco_001_onboarding_exact_row('SELECT key_revocation_id,revocation_sha256 FROM '.TB_PREF.'pay_ctry_trust_key_revocations WHERE trust_key_id='.(int)$signing['trust_key_id'].' LIMIT 2 FOR UPDATE',$error,true);if($keyRevocation===false)break;if(is_array($keyRevocation)){$error='artifact_admission_signing_key_revoked';break;}

        $sandbox=pay_eco_001_onboarding_exact_row('SELECT sandbox_evaluation_id,catalog_candidate_id,sandbox_profile_sha256,conformance_suite_sha256,manifest_sha256,semantic_root,evidence_root,artifact_inventory_sha256,result,findings_sha256,evaluated_by,evaluated_at,evaluation_sha256 FROM '
          .TB_PREF.'pay_eco_001_sandbox_evaluations WHERE catalog_candidate_id='.(int)$candidate['catalog_candidate_id']." AND result='passed' ORDER BY sandbox_evaluation_id DESC LIMIT 1 FOR UPDATE",
          $error,false);
        if($sandbox===false){
          if($error==='onboarding_state_missing')$error='artifact_admission_passed_sandbox_required';
          break;
        }
        $sandboxPayload=$sandbox;
        unset($sandboxPayload['sandbox_evaluation_id']);
        $sandboxPayload['catalog_candidate_id']=(int)$sandboxPayload['catalog_candidate_id'];
        $sandboxPayload['evaluated_by']=(int)$sandboxPayload['evaluated_by'];
        $sandboxPayload['evaluated_at']=pay_eco_001_artifact_admission_iso($sandboxPayload['evaluated_at'],$error);
        if($sandboxPayload['evaluated_at']===false||!pay_eco_001_validate_sandbox_evaluation($sandboxPayload,$error)||!hash_equals(pay_eco_001_sandbox_profile_sha256(),
          (string)$sandboxPayload['sandbox_profile_sha256'])||!hash_equals(pay_eco_001_sandbox_suite_sha256(),(string)$sandboxPayload['conformance_suite_sha256'])){
          $error='artifact_admission_sandbox_integrity_invalid';
          break;
        }
        if((string)$sandbox['manifest_sha256']!==(string)$candidate['manifest_sha256']||(string)$sandbox['semantic_root']!==(string)$candidate['semantic_root']||(string)$sandbox['evidence_root']!==(string)$candidate['evidence_root']){$error='artifact_admission_sandbox_roots_mismatch';break;}
        $inventory=pay_eco_001_sandbox_artifact_inventory((int)$candidate['pack_version_id'],$error);if($inventory===false)break;if(!hash_equals((string)$sandbox['artifact_inventory_sha256'],(string)$inventory['sha256'])){$error='artifact_admission_inventory_drift';break;}

        $scan=pay_eco_001_onboarding_exact_row('SELECT * FROM '.TB_PREF.'pay_eco_001_dependency_scans WHERE catalog_candidate_id='.(int)$candidate['catalog_candidate_id']." AND dependency_result='passed' ORDER BY dependency_scan_id DESC LIMIT 1 FOR UPDATE",$error,false);if($scan===false){if($error==='onboarding_state_missing')$error='artifact_admission_dependency_integrity_required';break;}
        $scanPayload=$scan;
        unset($scanPayload['dependency_scan_id'],$scanPayload['created_at']);
        foreach(array('catalog_candidate_id','sandbox_evaluation_id','dependency_lock_id','scanned_by') as $field)$scanPayload[$field]=(int)$scanPayload[$field];
        $scanPayload['scanned_at']=pay_eco_001_artifact_admission_iso($scanPayload['scanned_at'],$error);
        if($scanPayload['scanned_at']===false||!pay_eco_001_validate_dependency_scan($scanPayload,$error)||$scanPayload['dependency_result']!=='passed'||(int)$scan['sandbox_evaluation_id']!==(int)$sandbox['sandbox_evaluation_id']){
          $error='artifact_admission_dependency_scan_integrity_invalid';
          break;
        }

        $correlation=pay_eco_001_onboarding_exact_row('SELECT c.*,s.issued_at AS snapshot_issued_at,s.expires_at AS snapshot_expires_at,s.snapshot_sha256 FROM '
          .TB_PREF.'pay_eco_001_vulnerability_correlations c INNER JOIN '.TB_PREF.'pay_eco_001_vulnerability_snapshots s ON s.vulnerability_snapshot_id=c.vulnerability_snapshot_id WHERE c.dependency_scan_id='
          .(int)$scan['dependency_scan_id']." AND c.result='passed' ORDER BY c.vulnerability_correlation_id DESC LIMIT 1 FOR UPDATE",
          $error,false);
        if($correlation===false){
          if($error==='onboarding_state_missing')$error='artifact_admission_passed_vulnerability_correlation_required';
          break;
        }
        $correlationPayload=array('dependency_scan_id'=>(int)$correlation['dependency_scan_id'],'vulnerability_snapshot_id'=>(int)$correlation['vulnerability_snapshot_id'],
          'subject_inventory_sha256'=>(string)$correlation['subject_inventory_sha256'],'matched_advisories_sha256'=>(string)$correlation['matched_advisories_sha256'],
          'result'=>(string)$correlation['result'],'max_severity'=>(string)$correlation['max_severity'],'findings_sha256'=>(string)$correlation['findings_sha256'],
          'correlated_by'=>(int)$correlation['correlated_by'],'correlated_at'=>pay_eco_001_artifact_admission_iso($correlation['correlated_at'],
          $error),'correlation_sha256'=>(string)$correlation['correlation_sha256']);
        if($correlationPayload['correlated_at']===false||!pay_eco_001_validate_vulnerability_correlation($correlationPayload,
          $error)||$correlationPayload['result']!=='passed'){
          $error='artifact_admission_vulnerability_correlation_integrity_invalid';
          break;
        }
        $nowSql=gmdate('Y-m-d H:i:s',$now_epoch);
        $currentSnapshot=pay_eco_001_onboarding_exact_row('SELECT vulnerability_snapshot_id,snapshot_sha256 FROM '.TB_PREF
          .'pay_eco_001_vulnerability_snapshots WHERE issued_at<='.pay_ctry_001_sql_hex($nowSql).' AND expires_at>='.pay_ctry_001_sql_hex($nowSql)
          .' ORDER BY issued_at DESC,vulnerability_snapshot_id DESC LIMIT 1 FOR UPDATE',$error,false);
        if($currentSnapshot===false){
          if($error==='onboarding_state_missing')$error='artifact_admission_current_vulnerability_snapshot_required';
          break;
        }
        if((int)$currentSnapshot['vulnerability_snapshot_id']!==(int)$correlation['vulnerability_snapshot_id']||!hash_equals((string)$currentSnapshot['snapshot_sha256'],(string)$correlation['snapshot_sha256'])){$error='artifact_admission_stale_vulnerability_correlation';break;}
        $expires=strtotime((string)$correlation['snapshot_expires_at'].' UTC');if($expires===false||$expires<$now_epoch){$error='artifact_admission_vulnerability_snapshot_expired';break;}

        $signatureAttestation=payroll_pack_canonical_hash(array('verification_report_id'=>(int)$verification['verification_report_id'],
          'report_sha256'=>(string)$verification['report_sha256'],'pack_version_id'=>(int)$candidate['pack_version_id'],'manifest_sha256'=>(string)$candidate['manifest_sha256'],
          'publisher_code'=>(string)$candidate['publisher_code'],'signer_code'=>(string)$candidate['signer_code'],'key_id'=>(string)$candidate['key_id'],
          'signed_at'=>(string)$candidate['signed_at'],'signer_identity_sha256'=>(string)$signing['signer_identity_sha256'],
          'public_key_sha256'=>(string)$signing['public_key_sha256'],'key_sha256'=>(string)$signing['key_sha256']));
        $trustSnapshot=payroll_pack_canonical_hash(array('publisher_id'=>(int)$candidate['publisher_id'],'publisher_identity_sha256'=>(string)$candidate['publisher_identity_sha256'],
          'publisher_valid_from'=>(string)$candidate['publisher_valid_from'],'publisher_valid_to'=>$candidate['publisher_valid_to']===null?null:(string)$candidate['publisher_valid_to'],
          'publisher_effective'=>true,'publisher_revoked'=>false,'trust_key_id'=>(int)$signing['trust_key_id'],'key_sha256'=>(string)$signing['key_sha256'],
          'key_revoked'=>false));
        $reproducibility=payroll_pack_canonical_hash(array('candidate_sha256'=>(string)$candidate['candidate_sha256'],'verification_report_sha256'=>(string)$verification['report_sha256'],
          'sandbox_evaluation_sha256'=>(string)$sandbox['evaluation_sha256'],'dependency_scan_sha256'=>(string)$scan['scan_sha256'],
          'vulnerability_correlation_sha256'=>(string)$correlation['correlation_sha256'],'manifest_sha256'=>(string)$candidate['manifest_sha256'],
          'semantic_root'=>(string)$candidate['semantic_root'],'evidence_root'=>(string)$candidate['evidence_root'],'artifact_inventory_sha256'=>(string)$inventory['sha256']));
        $findings=array('accepted_verification'=>true,'signature_lineage'=>true,'passed_sandbox'=>true,'dependency_integrity'=>true,
          'authoritative_vulnerability_correlation'=>true,'current_vulnerability_snapshot'=>true,'exact_manifest_roots'=>true,
          'exact_artifact_inventory'=>true,'publisher_effective'=>true,'publisher_revoked'=>false,'signing_key_revoked'=>false,
          'catalog_publication'=>false,'pack_installation'=>false,'company_activation'=>false,'network_access'=>false);
        $admission=array('catalog_candidate_id'=>(int)$candidate['catalog_candidate_id'],'verification_report_id'=>(int)$verification['verification_report_id'],
          'sandbox_evaluation_id'=>(int)$sandbox['sandbox_evaluation_id'],'dependency_scan_id'=>(int)$scan['dependency_scan_id'],
          'vulnerability_correlation_id'=>(int)$correlation['vulnerability_correlation_id'],'admission_profile_sha256'=>pay_eco_001_artifact_admission_profile_sha256(),
          'manifest_sha256'=>(string)$candidate['manifest_sha256'],'semantic_root'=>(string)$candidate['semantic_root'],'evidence_root'=>(string)$candidate['evidence_root'],
          'artifact_inventory_sha256'=>(string)$inventory['sha256'],'reproducibility_sha256'=>$reproducibility,'signature_attestation_sha256'=>$signatureAttestation,
          'trust_snapshot_sha256'=>$trustSnapshot,'result'=>'admitted','admission_findings_sha256'=>payroll_pack_canonical_hash($findings),
          'admitted_by'=>$actor,'admitted_at'=>utc_iso8601_from_epoch($now_epoch),'admission_sha256'=>'');
        $admission['admission_sha256']=pay_eco_001_artifact_admission_sha256($admission);
        if(!pay_eco_001_validate_artifact_admission($admission,$error))break;
        $existing=pay_eco_001_onboarding_exact_row('SELECT * FROM '.TB_PREF.'pay_eco_001_artifact_admissions WHERE catalog_candidate_id='.(int)$admission['catalog_candidate_id'].' AND verification_report_id='.(int)$admission['verification_report_id'].' AND vulnerability_correlation_id='.(int)$admission['vulnerability_correlation_id'].' LIMIT 2 FOR UPDATE',$error,true);if($existing===false)break;
        if(is_array($existing)){
          foreach(array('sandbox_evaluation_id','dependency_scan_id','admission_profile_sha256','manifest_sha256','semantic_root',
            'evidence_root','artifact_inventory_sha256','reproducibility_sha256','signature_attestation_sha256','trust_snapshot_sha256',
            'result','admission_findings_sha256') as $field)if((string)$existing[$field]!== (string)$admission[$field]){
            $error='artifact_admission_replay_conflict';
            break 2;
          }
          $ok=true;
          $out=array('artifact_admission_id'=>(int)$existing['artifact_admission_id'],'result'=>(string)$existing['result'],
            'admission_sha256'=>(string)$existing['admission_sha256'],'replayed'=>true);
          break;
        }
        $sql='INSERT INTO '.TB_PREF.'pay_eco_001_artifact_admissions (catalog_candidate_id,verification_report_id,sandbox_evaluation_id,'
          .'dependency_scan_id,vulnerability_correlation_id,admission_profile_sha256,manifest_sha256,'
          .'semantic_root,evidence_root,artifact_inventory_sha256,reproducibility_sha256,'
          .'signature_attestation_sha256,trust_snapshot_sha256,result,admission_findings_sha256,admitted_by,'
          .'admitted_at,admission_sha256,created_at) VALUES ('
          .(int)$admission['catalog_candidate_id'].','.(int)$admission['verification_report_id'].','.(int)$admission['sandbox_evaluation_id']
          .','.(int)$admission['dependency_scan_id'].','.(int)$admission['vulnerability_correlation_id'].','.pay_ctry_001_sql_hex($admission['admission_profile_sha256'])
          .','.pay_ctry_001_sql_hex($admission['manifest_sha256']).','.pay_ctry_001_sql_hex($admission['semantic_root']).','
          .pay_ctry_001_sql_hex($admission['evidence_root']).','.pay_ctry_001_sql_hex($admission['artifact_inventory_sha256'])
          .','.pay_ctry_001_sql_hex($admission['reproducibility_sha256']).','.pay_ctry_001_sql_hex($admission['signature_attestation_sha256'])
          .','.pay_ctry_001_sql_hex($admission['trust_snapshot_sha256']).','.pay_ctry_001_sql_hex($admission['result']).','
          .pay_ctry_001_sql_hex($admission['admission_findings_sha256']).','.$actor.','.pay_ctry_001_sql_hex($nowSql).','
          .pay_ctry_001_sql_hex($admission['admission_sha256']).','.pay_ctry_001_sql_hex($nowSql).')';
        if(!db_query($sql)){
          $error='artifact_admission_insert_failed';
          break;
        }
        $id=db_insert_id_or_zero();
        if($id<=0){
          $error='artifact_admission_identity_missing';
          break;
        }
        if(!pay_eco_001_onboarding_audit('pay_eco_artifact_admission',array('artifact_admission_id'=>$id),'pay.eco.artifact_admission.appended',
          'signed_reproducible_artifact_admitted',array('catalog_candidate_id'=>(int)$admission['catalog_candidate_id'],'verification_report_id'=>(int)$admission['verification_report_id'],
          'vulnerability_correlation_id'=>(int)$admission['vulnerability_correlation_id'],'admission_sha256'=>(string)$admission['admission_sha256'],
          'signed_reproducible_artifact_admission'=>true,'catalog_decision_writer'=>false,'marketplace_publication'=>false,
          'pack_installation'=>false,'company_activation'=>false,'external_network_delivery'=>false,'payroll_execution'=>false,
          'historical_payroll_accounting_rows_rewritten'=>0),$actor,$error))break;
        $ok=true;$out=array('artifact_admission_id'=>$id,'result'=>'admitted','admission_sha256'=>$admission['admission_sha256'],'replayed'=>false);
    }while(false);
    if($ok)commit_transaction();else cancel_transaction();return $ok?$out:false;
}
?>
