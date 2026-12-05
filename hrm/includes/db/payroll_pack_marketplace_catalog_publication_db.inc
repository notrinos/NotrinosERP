<?php
/** PAY-ECO-001 explicit catalog publication writer and read-only runtime metadata. */
require_once(__DIR__.'/../../../includes/db/query_rows.inc');
include_once($path_to_root.'/includes/payroll_pack_marketplace_contract.inc');
include_once($path_to_root.'/includes/payroll_country_certification_contract.inc');
include_once($path_to_root.'/includes/payroll_regulatory_update_contract.inc');
include_once(dirname(__FILE__).'/payroll_pack_marketplace_onboarding_db.inc');
include_once(dirname(__FILE__).'/payroll_pack_marketplace_catalog_lifecycle_db.inc');

function pay_eco_001_catalog_publication_iso($sql_value,&$error)
{
    $epoch=strtotime((string)$sql_value.' UTC');
    if($epoch===false)return pay_eco_001_fail($error,'catalog_publication_time_state_invalid');
    return gmdate('Y-m-d\TH:i:s\Z',$epoch);
}
function pay_eco_001_catalog_publication_exact_row($sql,&$error,$allow_none=false)
{
    return pay_eco_001_onboarding_exact_row($sql,$error,$allow_none);
}
function pay_eco_001_catalog_publication_audit($publication,$actor,&$error)
{
    if(!function_exists('append_domain_audit_event'))return pay_eco_001_fail($error,'catalog_publication_audit_unavailable');
    $event=append_domain_audit_event(array(
        'company_id'=>PAY_CTRY_001_SITE_COMPANY_ID,'legal_entity_id'=>0,
        'entity_type'=>'pay_eco_catalog_publication','entity_key'=>array('catalog_publication_id'=>(int)$publication['catalog_publication_id']),
        'action'=>'pay.eco.catalog_publication.appended','reason_code'=>'signed_catalog_publication_recorded',
        'before'=>array(),'after'=>array(
            'catalog_candidate_id'=>(int)$publication['catalog_candidate_id'],'catalog_decision_id'=>(int)$publication['catalog_decision_id'],
            'artifact_admission_id'=>(int)$publication['artifact_admission_id'],'certification_publication_id'=>(int)$publication['certification_publication_id'],
            'catalog_release_id'=>(int)$publication['catalog_release_id'],'catalog_admission_id'=>(int)$publication['catalog_admission_id'],
            'catalog_root_sha256'=>(string)$publication['catalog_root_sha256'],'publication_sha256'=>(string)$publication['publication_sha256'],
            'marketplace_publication'=>true,'automatic_catalog_admission'=>false,'pack_installation'=>false,'company_activation'=>false,
            'external_network_delivery'=>false,'payroll_execution'=>false,'historical_payroll_accounting_rows_rewritten'=>0),
        'restricted_diff'=>array('actor_id'=>(int)$actor,'append_only'=>true,'marketplace_publication'=>true,'automatic_catalog_admission'=>false,
            'pack_installation'=>false,'company_activation'=>false,'external_network_delivery'=>false,'payroll_execution'=>false,
            'historical_payroll_accounting_rows_rewritten'=>0)
    ));
    return $event===false?pay_eco_001_fail($error,'catalog_publication_audit_failed'):true;
}

/** Load and cryptographically reverify one admitted immutable PAY-CTRY signed catalog release. */
function pay_eco_001_catalog_publication_verify_release($release_id,$admission_id,$now_epoch,&$error,$locked=false)
{
    $suffix=$locked?' FOR UPDATE':'';
    $release=pay_eco_001_catalog_publication_exact_row(
        'SELECT r.*,p.publisher_code,p.valid_from AS publisher_valid_from,p.valid_to AS publisher_valid_to,s.signer_code,s.publisher_id AS signer_publisher_id,k.key_id,k.algorithm,k.public_key_pem,k.public_key_sha256,k.key_sha256,k.valid_from AS key_valid_from,k.valid_to AS key_valid_to,k.trusted_at '.
        'FROM '.TB_PREF.'pay_ctry_catalog_releases r INNER JOIN '.TB_PREF.'pay_ctry_publishers p ON p.publisher_id=r.publisher_id INNER JOIN '.TB_PREF.'pay_ctry_signers s ON s.signer_id=r.signer_id INNER JOIN '.TB_PREF.'pay_ctry_trust_keys k ON k.trust_key_id=r.trust_key_id WHERE r.catalog_release_id='.(int)$release_id.' LIMIT 2'.$suffix,$error,false);
    if($release===false)return false;
    $admission=pay_eco_001_catalog_publication_exact_row('SELECT * FROM '.TB_PREF.'pay_ctry_catalog_release_admissions WHERE catalog_admission_id='.(int)$admission_id.' AND catalog_release_id='.(int)$release_id.' LIMIT 2'.$suffix,$error,false);
    if($admission===false)return false;
    $admissionPayload=array('catalog_release_sha256'=>(string)$release['release_sha256'],'decision'=>(string)$admission['decision'],
      'signature_verified'=>(int)$admission['signature_verified'],'trust_snapshot_sha256'=>(string)$admission['trust_snapshot_sha256'],
      'evidence_sha256'=>(string)$admission['evidence_sha256'],'maker_id'=>(int)$admission['maker_id'],'checker_id'=>(int)$admission['checker_id'],
      'decided_at'=>pay_eco_001_catalog_publication_iso($admission['decided_at'],$error),'admission_sha256'=>(string)$admission['admission_sha256']);
    if($admissionPayload['decided_at']===false||!pay_ctry_007_validate_catalog_admission($admissionPayload,$error)||$admissionPayload['decision']!=='accepted'||$admissionPayload['signature_verified']!==1)return pay_eco_001_fail($error,'catalog_publication_catalog_admission_invalid');
    $predecessor=null;
    if((int)$release['release_no']>1){
        if(empty($release['predecessor_catalog_release_id']))return pay_eco_001_fail($error,'catalog_publication_catalog_predecessor_missing');
        $pr=pay_eco_001_catalog_publication_exact_row('SELECT catalog_code,release_no,catalog_root_sha256,released_at,release_sha256 FROM '.TB_PREF.'pay_ctry_catalog_releases WHERE catalog_release_id='.(int)$release['predecessor_catalog_release_id'].' LIMIT 2'.$suffix,$error,false);if($pr===false)return false;
        $predecessor=array('catalog_code'=>(string)$pr['catalog_code'],'release_no'=>(int)$pr['release_no'],'catalog_root_sha256'=>(string)$pr['catalog_root_sha256'],'released_at'=>pay_eco_001_catalog_publication_iso($pr['released_at'],$error),'release_sha256'=>(string)$pr['release_sha256']);if($predecessor['released_at']===false)return false;
    }
    $releasePayload=array('catalog_code'=>(string)$release['catalog_code'],'release_no'=>(int)$release['release_no'],'predecessor_release_sha256'=>$release['predecessor_release_sha256']===null?null:(string)$release['predecessor_release_sha256'],
      'catalog_root_sha256'=>(string)$release['catalog_root_sha256'],'released_at'=>pay_eco_001_catalog_publication_iso($release['released_at'],
      $error),'publisher_code'=>(string)$release['publisher_code'],'signer_code'=>(string)$release['signer_code'],'key_id'=>(string)$release['key_id'],
      'signature_algorithm'=>(string)$release['signature_algorithm'],'release_sha256'=>(string)$release['release_sha256'],
      'signature_payload_sha256'=>(string)$release['signature_payload_sha256'],'signature_base64'=>(string)$release['signature_base64']);
    if($releasePayload['released_at']===false)return false;
    $publisherRevoked=pay_eco_001_catalog_publication_exact_row('SELECT publisher_revocation_id FROM '.TB_PREF.'pay_ctry_publisher_revocations WHERE publisher_id='.(int)$release['publisher_id'].' AND effective_at<='.pay_ctry_001_sql_hex(gmdate('Y-m-d H:i:s',$now_epoch)).' LIMIT 2'.$suffix,$error,true);if($publisherRevoked===false)return false;
    $keyRevoked=pay_eco_001_catalog_publication_exact_row('SELECT key_revocation_id FROM '.TB_PREF.'pay_ctry_trust_key_revocations WHERE trust_key_id='.(int)$release['trust_key_id'].' AND effective_at<='.pay_ctry_001_sql_hex(gmdate('Y-m-d H:i:s',$now_epoch)).' LIMIT 2'.$suffix,$error,true);if($keyRevoked===false)return false;
    if(is_array($publisherRevoked)||is_array($keyRevoked))return pay_eco_001_fail($error,'catalog_publication_signing_authority_revoked');
    $sup=pay_eco_001_catalog_publication_exact_row('SELECT predecessor_key_id,successor_key_id,effective_at,supersession_sha256 FROM '.TB_PREF.'pay_ctry_trust_key_supersessions WHERE predecessor_key_id='.(int)$release['trust_key_id'].' LIMIT 2'.$suffix,$error,true);if($sup===false)return false;
    $key=array('trust_key_id'=>(int)$release['trust_key_id'],'signer_id'=>(int)$release['signer_id'],'key_id'=>(string)$release['key_id'],
      'algorithm'=>(string)$release['algorithm'],'public_key_pem'=>(string)$release['public_key_pem'],'public_key_sha256'=>(string)$release['public_key_sha256'],
      'key_sha256'=>(string)$release['key_sha256'],'valid_from'=>pay_eco_001_catalog_publication_iso($release['key_valid_from'],
      $error),'valid_to'=>$release['key_valid_to']===null?null:pay_eco_001_catalog_publication_iso($release['key_valid_to'],
      $error),'trusted_at'=>pay_eco_001_catalog_publication_iso($release['trusted_at'],$error),'supersession'=>null);
    if($key['valid_from']===false||($release['key_valid_to']!==null&&$key['valid_to']===false)||$key['trusted_at']===false)return false;
    if(is_array($sup)){$key['supersession']=array('predecessor_key_id'=>(int)$sup['predecessor_key_id'],'successor_key_id'=>(int)$sup['successor_key_id'],'effective_at'=>pay_eco_001_catalog_publication_iso($sup['effective_at'],$error),'supersession_sha256'=>(string)$sup['supersession_sha256']);if($key['supersession']['effective_at']===false)return false;}
    $ctx=array('publisher'=>array('publisher_id'=>(int)$release['publisher_id'],'publisher_code'=>(string)$release['publisher_code'],
      'valid_from'=>pay_eco_001_catalog_publication_iso($release['publisher_valid_from'],$error),'valid_to'=>$release['publisher_valid_to']===null?null:pay_eco_001_catalog_publication_iso($release['publisher_valid_to'],
      $error)),'signer'=>array('signer_id'=>(int)$release['signer_id'],'publisher_id'=>(int)$release['signer_publisher_id'],
      'signer_code'=>(string)$release['signer_code']),'key'=>$key,'trusted_now'=>(int)$now_epoch,'publisher_revoked'=>false,
      'key_revoked'=>false);
    if($ctx['publisher']['valid_from']===false||($release['publisher_valid_to']!==null&&$ctx['publisher']['valid_to']===false)||!pay_ctry_007_verify_catalog_signature($releasePayload,$ctx,$predecessor,$error))return false;
    return array('release'=>$release,'admission'=>$admission,'release_payload'=>$releasePayload,'admission_payload'=>$admissionPayload);
}

/** Validate current PAY-CTRY certification publication for the exact candidate pack. */
function pay_eco_001_catalog_publication_certification($publication_id,$pack_version_id,$semantic_root,$evidence_root,$now_epoch,&$error,$locked=false)
{
    $suffix=$locked?' FOR UPDATE':'';
    $row=pay_eco_001_catalog_publication_exact_row('SELECT pb.*,ce.pack_version_id,ce.to_status,ce.semantic_root,ce.evidence_root,ce.expires_at,cc.effective_from,cc.effective_to,cc.certification_event_id AS claim_event_id FROM '
      .TB_PREF.'pay_ctry_publication_records pb INNER JOIN '.TB_PREF.'pay_ctry_certification_events ce ON ce.certification_event_id=pb.certification_event_id INNER JOIN '
      .TB_PREF.'pay_ctry_certification_claims cc ON cc.certification_claim_id=pb.certification_claim_id WHERE pb.publication_id='
      .(int)$publication_id.' LIMIT 2'.$suffix,$error,false);
    if($row===false)return false;
    $event=array('certification_event_id'=>(int)$row['certification_event_id'],'certification_claim_id'=>(int)$row['certification_claim_id'],
      'publication_event'=>(string)$row['publication_event'],'predecessor_publication_id'=>$row['predecessor_publication_id']===null?null:(int)$row['predecessor_publication_id'],
      'published_at'=>pay_eco_001_catalog_publication_iso($row['published_at'],$error),'support_until'=>$row['support_until']===null?null:pay_eco_001_catalog_publication_iso($row['support_until'],
      $error),'publication_sha256'=>(string)$row['publication_sha256'],'actor_id'=>(int)$row['actor_id'],'actor_role'=>(string)$row['actor_role'],
      'assurance_sha256'=>(string)$row['assurance_sha256']);
    if($event['published_at']===false||($row['support_until']!==null&&$event['support_until']===false)||!pay_ctry_004_validate_publication_event($event,
      $error))return false;
    if($event['publication_event']!=='Published'||(int)$row['pack_version_id']!==(int)$pack_version_id||(int)$row['claim_event_id']!==(int)$row['certification_event_id']||(string)$row['to_status']!=='Certified'||!hash_equals((string)$row['semantic_root'],
      (string)$semantic_root)||!hash_equals((string)$row['evidence_root'],(string)$evidence_root))return pay_eco_001_fail($error,
      'catalog_publication_certification_not_current');
    $nowSql=gmdate('Y-m-d H:i:s',$now_epoch);if((!empty($row['expires_at'])&&strtotime((string)$row['expires_at'].' UTC')<$now_epoch)||strtotime((string)$row['effective_from'].' UTC')>$now_epoch||strtotime((string)$row['effective_to'].' UTC')<=$now_epoch)return pay_eco_001_fail($error,'catalog_publication_certification_not_current');
    $later=pay_eco_001_catalog_publication_exact_row('SELECT publication_id,publication_event FROM '.TB_PREF.'pay_ctry_publication_records WHERE certification_claim_id='
      .(int)$row['certification_claim_id'].' AND publication_id>'.(int)$publication_id.' ORDER BY publication_id DESC LIMIT 1'
      .$suffix,$error,true);
    if($later===false)return false;
    if(is_array($later))return pay_eco_001_fail($error,'catalog_publication_certification_not_current');
    $emergency=pay_eco_001_catalog_publication_exact_row('SELECT emergency_action_id FROM '.TB_PREF.'pay_ctry_certification_emergency_actions WHERE certification_event_id='
      .(int)$row['certification_event_id'].' AND (certification_claim_id IS NULL OR certification_claim_id='.(int)$row['certification_claim_id']
      .') AND effective_at<='.pay_ctry_001_sql_hex($nowSql).' LIMIT 2'.$suffix,$error,true);
    if($emergency===false)return false;
    if(is_array($emergency))return pay_eco_001_fail($error,'catalog_publication_certification_not_current');
    return array('row'=>$row,'event'=>$event);
}

/** Append one immutable catalog publication after all trust/certification/signed-root evidence is revalidated. */
function pay_eco_001_write_catalog_publication($request,&$error,$now_epoch=null)
{
    $error=null;if(!pay_eco_001_validate_catalog_publication_request($request,$error))return false;
    $actor=pay_eco_001_onboarding_actor_id();$now_epoch=$now_epoch===null?time():(int)$now_epoch;
    if($actor<=0||$now_epoch<=0||!pay_eco_001_onboarding_access(PAY_ECO_001_CATALOG_PUBLICATION_PERMISSION))return pay_eco_001_fail($error,'catalog_publication_authority_denied');
    if(!pay_eco_001_onboarding_owned_transaction($error))return false;$ok=false;$out=false;
    do{
        $candidate=pay_eco_001_catalog_publication_exact_row('SELECT c.*,ep.publisher_id,p.identity_sha256 AS publisher_identity_sha256,p.valid_from,p.valid_to,v.version AS pack_version,v.manifest_sha256 AS pack_manifest_sha256,v.semantic_root AS pack_semantic_root,v.evidence_root AS pack_evidence_root,v.signer_code,v.key_id,v.signed_at FROM '
          .TB_PREF.'pay_eco_001_pack_candidates c INNER JOIN '.TB_PREF.'pay_eco_001_publisher_profiles ep ON ep.publisher_profile_id=c.publisher_profile_id INNER JOIN '
          .TB_PREF.'pay_ctry_publishers p ON p.publisher_id=ep.publisher_id INNER JOIN '.TB_PREF.'pay_ctry_pack_versions v ON v.pack_version_id=c.pack_version_id WHERE c.catalog_candidate_id='
          .(int)$request['catalog_candidate_id'].' LIMIT 2 FOR UPDATE',$error,false);
        if($candidate===false)break;
        if((int)$candidate['submitted_by']===$actor){$error='catalog_publication_publisher_distinct_from_candidate_maker_required';break;}
        $decision=pay_eco_001_catalog_publication_exact_row('SELECT * FROM '.TB_PREF.'pay_eco_001_catalog_decisions WHERE catalog_candidate_id='.(int)$candidate['catalog_candidate_id'].' LIMIT 2 FOR UPDATE',$error,false);if($decision===false)break;
        $decisionPayload=array('catalog_candidate_id'=>(int)$decision['catalog_candidate_id'],'decision'=>(string)$decision['decision'],
          'trust_snapshot_sha256'=>(string)$decision['trust_snapshot_sha256'],'certification_snapshot_sha256'=>(string)$decision['certification_snapshot_sha256'],
          'compatibility_snapshot_sha256'=>(string)$decision['compatibility_snapshot_sha256'],'vulnerability_snapshot_sha256'=>(string)$decision['vulnerability_snapshot_sha256'],
          'decision_reason_sha256'=>(string)$decision['decision_reason_sha256'],'maker_id'=>(int)$decision['maker_id'],'checker_id'=>(int)$decision['checker_id'],
          'decided_at'=>pay_eco_001_catalog_publication_iso($decision['decided_at'],$error),'decision_sha256'=>(string)$decision['decision_sha256']);
        if($decisionPayload['decided_at']===false||!pay_eco_001_validate_catalog_decision($decisionPayload,$error)||$decisionPayload['decision']!=='admit_for_review'){
          $error='catalog_publication_decision_not_admitted';
          break;
        }
        $admission=pay_eco_001_catalog_publication_exact_row('SELECT aa.*,vc.vulnerability_snapshot_id,vc.result AS vulnerability_result,vs.snapshot_sha256,vs.issued_at,vs.expires_at FROM '
          .TB_PREF.'pay_eco_001_artifact_admissions aa INNER JOIN '.TB_PREF.'pay_eco_001_vulnerability_correlations vc ON vc.vulnerability_correlation_id=aa.vulnerability_correlation_id INNER JOIN '
          .TB_PREF.'pay_eco_001_vulnerability_snapshots vs ON vs.vulnerability_snapshot_id=vc.vulnerability_snapshot_id WHERE aa.catalog_candidate_id='
          .(int)$candidate['catalog_candidate_id']." AND aa.result='admitted' AND vc.result='passed' ORDER BY aa.artifact_admission_id DESC LIMIT 1 FOR UPDATE",
          $error,false);
        if($admission===false)break;
        if((int)$request['catalog_candidate_id']!==(int)$admission['catalog_candidate_id']||!hash_equals((string)$admission['manifest_sha256'],
          (string)$candidate['pack_manifest_sha256'])||!hash_equals((string)$admission['semantic_root'],(string)$candidate['pack_semantic_root'])||!hash_equals((string)$admission['evidence_root'],
          (string)$candidate['pack_evidence_root'])){
          $error='catalog_publication_artifact_roots_mismatch';
          break;
        }
        if(!hash_equals((string)$decision['trust_snapshot_sha256'],(string)$admission['trust_snapshot_sha256'])||!hash_equals((string)$decision['vulnerability_snapshot_sha256'],(string)$admission['snapshot_sha256'])){$error='catalog_publication_decision_evidence_drift';break;}
        $nowSql=gmdate('Y-m-d H:i:s',$now_epoch);
        $currentSnapshot=pay_eco_001_catalog_publication_exact_row('SELECT vulnerability_snapshot_id,snapshot_sha256 FROM '
          .TB_PREF.'pay_eco_001_vulnerability_snapshots WHERE issued_at<='.pay_ctry_001_sql_hex($nowSql).' AND expires_at>='
          .pay_ctry_001_sql_hex($nowSql).' ORDER BY issued_at DESC,vulnerability_snapshot_id DESC LIMIT 1 FOR UPDATE',$error,
          false);
        if($currentSnapshot===false)break;
        if((int)$currentSnapshot['vulnerability_snapshot_id']!==(int)$admission['vulnerability_snapshot_id']||!hash_equals((string)$currentSnapshot['snapshot_sha256'],
          (string)$admission['snapshot_sha256'])){
          $error='catalog_publication_vulnerability_snapshot_not_current';
          break;
        }
        $pubFrom=strtotime((string)$candidate['valid_from'].' UTC');$pubTo=$candidate['valid_to']===null?null:strtotime((string)$candidate['valid_to'].' UTC');if($pubFrom===false||$pubFrom>$now_epoch||($pubTo!==null&&$pubTo<$now_epoch)){$error='catalog_publication_pack_publisher_not_effective';break;}
        $publisherRevoked=pay_eco_001_catalog_publication_exact_row('SELECT publisher_revocation_id FROM '.TB_PREF.'pay_ctry_publisher_revocations WHERE publisher_id='
          .(int)$candidate['publisher_id'].' AND effective_at<='.pay_ctry_001_sql_hex($nowSql).' LIMIT 2 FOR UPDATE',$error,
          true);
        if($publisherRevoked===false)break;
        if(is_array($publisherRevoked)){
          $error='catalog_publication_pack_publisher_revoked';
          break;
        }
        $signing=pay_eco_001_catalog_publication_exact_row('SELECT s.signer_id,k.trust_key_id,k.key_sha256,k.valid_from,k.valid_to FROM '
          .TB_PREF.'pay_ctry_signers s INNER JOIN '.TB_PREF.'pay_ctry_trust_keys k ON k.signer_id=s.signer_id WHERE s.publisher_id='
          .(int)$candidate['publisher_id'].' AND s.signer_code='.pay_ctry_001_sql_hex((string)$candidate['signer_code']).' AND k.key_id='
          .pay_ctry_001_sql_hex((string)$candidate['key_id']).' LIMIT 2 FOR UPDATE',$error,false);
        if($signing===false)break;
        $keyRevoked=pay_eco_001_catalog_publication_exact_row('SELECT key_revocation_id FROM '.TB_PREF.'pay_ctry_trust_key_revocations WHERE trust_key_id='.(int)$signing['trust_key_id'].' AND effective_at<='.pay_ctry_001_sql_hex($nowSql).' LIMIT 2 FOR UPDATE',$error,true);if($keyRevoked===false)break;if(is_array($keyRevoked)){$error='catalog_publication_signing_authority_revoked';break;}
        $currentTrustSnapshot=pay_eco_001_hash(array('publisher_id'=>(int)$candidate['publisher_id'],'publisher_identity_sha256'=>(string)$candidate['publisher_identity_sha256'],
          'publisher_valid_from'=>(string)$candidate['valid_from'],'publisher_valid_to'=>$candidate['valid_to']===null?null:(string)$candidate['valid_to'],
          'publisher_effective'=>true,'publisher_revoked'=>false,'trust_key_id'=>(int)$signing['trust_key_id'],'key_sha256'=>(string)$signing['key_sha256'],
          'key_revoked'=>false));
        if(!hash_equals((string)$admission['trust_snapshot_sha256'],$currentTrustSnapshot)){
          $error='catalog_publication_trust_snapshot_drift';
          break;
        }
        $cert=pay_eco_001_catalog_publication_certification((int)$request['certification_publication_id'],(int)$candidate['pack_version_id'],(string)$candidate['pack_semantic_root'],(string)$candidate['pack_evidence_root'],$now_epoch,$error,true);if($cert===false)break;
        $catalog=pay_eco_001_catalog_publication_verify_release((int)$request['catalog_release_id'],(int)$request['catalog_admission_id'],$now_epoch,$error,true);if($catalog===false)break;
        $entry=array('publication_profile_sha256'=>pay_eco_001_catalog_publication_profile_sha256(),'candidate_code'=>(string)$candidate['candidate_code'],
          'pack_version'=>(string)$candidate['pack_version'],'manifest_sha256'=>(string)$candidate['pack_manifest_sha256'],
          'semantic_root'=>(string)$candidate['pack_semantic_root'],'evidence_root'=>(string)$candidate['pack_evidence_root'],
          'support_sha256'=>(string)$candidate['support_sha256'],'artifact_admission_sha256'=>(string)$admission['admission_sha256'],
          'catalog_decision_sha256'=>(string)$decision['decision_sha256'],'certification_publication_sha256'=>(string)$cert['row']['publication_sha256'],
          'vulnerability_snapshot_sha256'=>(string)$admission['snapshot_sha256'],'trust_snapshot_sha256'=>(string)$admission['trust_snapshot_sha256']);
        $entryRoot=pay_eco_001_catalog_publication_entry_sha256($entry);if(!hash_equals($entryRoot,(string)$catalog['release']['catalog_root_sha256'])){$error='catalog_publication_catalog_root_mismatch';break;}
        $existing=pay_eco_001_catalog_publication_exact_row('SELECT * FROM '.TB_PREF.'pay_eco_001_catalog_publications WHERE catalog_candidate_id='.(int)$candidate['catalog_candidate_id'].' LIMIT 2 FOR UPDATE',$error,true);if($existing===false)break;
        if(is_array($existing)){
            if((int)$existing['catalog_decision_id']!==(int)$decision['catalog_decision_id']||(int)$existing['artifact_admission_id']!==(int)$admission['artifact_admission_id']||
              (int)$existing['certification_publication_id']!==(int)$request['certification_publication_id']||(int)$existing['catalog_release_id']!==(int)$request['catalog_release_id']||
              (int)$existing['catalog_admission_id']!==(int)$request['catalog_admission_id']||(int)$existing['published_by']!==$actor||
              !hash_equals((string)$existing['catalog_root_sha256'],
              $entryRoot)){
              $error='catalog_publication_replay_conflict';
              break;
            }
            $ok=true;$out=array('catalog_publication_id'=>(int)$existing['catalog_publication_id'],'publication_sha256'=>(string)$existing['publication_sha256'],'replayed'=>true);break;
        }
        $publishedAt=pay_eco_001_onboarding_now_iso($now_epoch);
        $publication=array('catalog_candidate_id'=>(int)$candidate['catalog_candidate_id'],'catalog_decision_id'=>(int)$decision['catalog_decision_id'],
          'artifact_admission_id'=>(int)$admission['artifact_admission_id'],'certification_publication_id'=>(int)$request['certification_publication_id'],
          'catalog_release_id'=>(int)$request['catalog_release_id'],'catalog_admission_id'=>(int)$request['catalog_admission_id'],
          'publication_profile_sha256'=>pay_eco_001_catalog_publication_profile_sha256(),'catalog_root_sha256'=>$entryRoot,
          'manifest_sha256'=>(string)$candidate['pack_manifest_sha256'],'semantic_root'=>(string)$candidate['pack_semantic_root'],
          'evidence_root'=>(string)$candidate['pack_evidence_root'],'support_sha256'=>(string)$candidate['support_sha256'],
          'vulnerability_snapshot_sha256'=>(string)$admission['snapshot_sha256'],'trust_snapshot_sha256'=>(string)$admission['trust_snapshot_sha256'],
          'published_by'=>$actor,'published_at'=>$publishedAt,'publication_sha256'=>'');
        $publication['publication_sha256']=pay_eco_001_catalog_publication_sha256($publication);
        if(!pay_eco_001_validate_catalog_publication($publication,$error))break;
        $now=gmdate('Y-m-d H:i:s',$now_epoch);
        $cols=array('catalog_candidate_id','catalog_decision_id','artifact_admission_id','certification_publication_id','catalog_release_id',
          'catalog_admission_id');
        $sql='INSERT INTO '.TB_PREF.'pay_eco_001_catalog_publications (catalog_candidate_id,catalog_decision_id,artifact_admission_id,'
          .'certification_publication_id,catalog_release_id,catalog_admission_id,publication_profile_sha256,'
          .'catalog_root_sha256,manifest_sha256,semantic_root,evidence_root,support_sha256,'
          .'vulnerability_snapshot_sha256,trust_snapshot_sha256,published_by,published_at,publication_sha256,'
          .'created_at) VALUES ('
          .(int)$publication['catalog_candidate_id'].','.(int)$publication['catalog_decision_id'].','.(int)$publication['artifact_admission_id']
          .','.(int)$publication['certification_publication_id'].','.(int)$publication['catalog_release_id'].','.(int)$publication['catalog_admission_id']
          .','.pay_ctry_001_sql_hex($publication['publication_profile_sha256']).','.pay_ctry_001_sql_hex($publication['catalog_root_sha256'])
          .','.pay_ctry_001_sql_hex($publication['manifest_sha256']).','.pay_ctry_001_sql_hex($publication['semantic_root'])
          .','.pay_ctry_001_sql_hex($publication['evidence_root']).','.pay_ctry_001_sql_hex($publication['support_sha256'])
          .','.pay_ctry_001_sql_hex($publication['vulnerability_snapshot_sha256']).','.pay_ctry_001_sql_hex($publication['trust_snapshot_sha256'])
          .','.$actor.','.pay_ctry_001_sql_hex($now).','.pay_ctry_001_sql_hex($publication['publication_sha256']).','.pay_ctry_001_sql_hex($now)
          .')';
        if(!db_query($sql)){
          $error='catalog_publication_insert_failed';
          break;
        }
        $id=db_insert_id_or_zero();
        if($id<=0){
          $error='catalog_publication_identity_missing';
          break;
        }
        $publication['catalog_publication_id']=$id;
        if(!pay_eco_001_catalog_publication_audit($publication,$actor,$error))break;
        $ok=true;$out=array('catalog_publication_id'=>$id,'publication_sha256'=>$publication['publication_sha256'],'replayed'=>false);
    }while(false);
    if($ok)commit_transaction();else cancel_transaction();return $ok?$out:false;
}

/** Read current catalog metadata only. This function has no install/activation or external-delivery authority. */
function pay_eco_001_get_catalog_publication($catalog_candidate_id,&$error,$now_epoch=null)
{
    $error=null;$now_epoch=$now_epoch===null?time():(int)$now_epoch;if(!pay_eco_001_positive_id($catalog_candidate_id)||$now_epoch<=0)return pay_eco_001_fail($error,'catalog_runtime_request_invalid');
    if(!pay_eco_001_onboarding_access(PAY_ECO_001_CATALOG_RUNTIME_PERMISSION))return pay_eco_001_fail($error,'catalog_runtime_authority_denied');
    $row=pay_eco_001_catalog_publication_exact_row('SELECT cp.*,c.candidate_code,c.pack_version_id,v.version AS pack_version,d.decision,aa.result AS artifact_result,aa.admission_sha256,pr.publication_sha256 AS certification_publication_sha256,cr.release_sha256,ca.admission_sha256 AS catalog_admission_sha256 FROM '
      .TB_PREF.'pay_eco_001_catalog_publications cp INNER JOIN '.TB_PREF.'pay_eco_001_pack_candidates c ON c.catalog_candidate_id=cp.catalog_candidate_id INNER JOIN '
      .TB_PREF.'pay_ctry_pack_versions v ON v.pack_version_id=c.pack_version_id INNER JOIN '.TB_PREF.'pay_eco_001_catalog_decisions d ON d.catalog_decision_id=cp.catalog_decision_id INNER JOIN '
      .TB_PREF.'pay_eco_001_artifact_admissions aa ON aa.artifact_admission_id=cp.artifact_admission_id INNER JOIN '.TB_PREF
      .'pay_ctry_publication_records pr ON pr.publication_id=cp.certification_publication_id INNER JOIN '.TB_PREF.'pay_ctry_catalog_releases cr ON cr.catalog_release_id=cp.catalog_release_id INNER JOIN '
      .TB_PREF.'pay_ctry_catalog_release_admissions ca ON ca.catalog_admission_id=cp.catalog_admission_id WHERE cp.catalog_candidate_id='
      .(int)$catalog_candidate_id.' LIMIT 2',$error,false);
    if($row===false)return false;
    if((string)$row['decision']!=='admit_for_review'||(string)$row['artifact_result']!=='admitted')return pay_eco_001_fail($error,'catalog_runtime_publication_not_current');
    if(!pay_eco_001_catalog_lifecycle_guard((int)$row['catalog_publication_id'],$error,$now_epoch,false))return false;
    $cert=pay_eco_001_catalog_publication_certification((int)$row['certification_publication_id'],(int)$row['pack_version_id'],(string)$row['semantic_root'],(string)$row['evidence_root'],$now_epoch,$error,false);if($cert===false)return false;
    $catalog=pay_eco_001_catalog_publication_verify_release((int)$row['catalog_release_id'],(int)$row['catalog_admission_id'],$now_epoch,$error,false);if($catalog===false)return false;
    if(!hash_equals((string)$catalog['release']['catalog_root_sha256'],(string)$row['catalog_root_sha256']))return pay_eco_001_fail($error,'catalog_runtime_catalog_root_drift');
    $nowSql=gmdate('Y-m-d H:i:s',$now_epoch);
    $current=pay_eco_001_catalog_publication_exact_row('SELECT snapshot_sha256 FROM '.TB_PREF.'pay_eco_001_vulnerability_snapshots WHERE issued_at<='
      .pay_ctry_001_sql_hex($nowSql).' AND expires_at>='.pay_ctry_001_sql_hex($nowSql).' ORDER BY issued_at DESC,vulnerability_snapshot_id DESC LIMIT 1',
      $error,false);
    if($current===false||!hash_equals((string)$current['snapshot_sha256'],(string)$row['vulnerability_snapshot_sha256']))return pay_eco_001_fail($error,
      'catalog_runtime_vulnerability_snapshot_not_current');
    return array('catalog_candidate_id'=>(int)$row['catalog_candidate_id'],'candidate_code'=>(string)$row['candidate_code'],
      'pack_version'=>(string)$row['pack_version'],'manifest_sha256'=>(string)$row['manifest_sha256'],'semantic_root'=>(string)$row['semantic_root'],
      'evidence_root'=>(string)$row['evidence_root'],'support_sha256'=>(string)$row['support_sha256'],'catalog_root_sha256'=>(string)$row['catalog_root_sha256'],
      'catalog_release_sha256'=>(string)$row['release_sha256'],'catalog_admission_sha256'=>(string)$row['catalog_admission_sha256'],
      'certification_publication_sha256'=>(string)$row['certification_publication_sha256'],'publication_sha256'=>(string)$row['publication_sha256'],
      'runtime_read_only'=>true,'pack_installation'=>false,'company_activation'=>false,'external_network_delivery'=>false,
      'historical_payroll_rewrite'=>false);
}
?>
