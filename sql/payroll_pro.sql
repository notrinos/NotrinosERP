-- Optional Payroll-Pro schema for an installed company. Use App Store to activate it.
-- Payroll run identities stay in Core; installing or deactivating this package never deletes company rows.

-- PAY-RULE-003 simulation-only immutable artifact/import custody (1.0.478-1.0.485).
CREATE TABLE `0_hrm_pay_rule_artifacts` (
  `artifact_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `artifact_key` varchar(160) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `artifact_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`artifact_id`),
  UNIQUE KEY `hrm_pay_rule_artifact_key_uq` (`artifact_key`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_artifact_versions` (
  `artifact_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `artifact_id` bigint(20) unsigned NOT NULL,
  `version_no` int(10) unsigned NOT NULL,
  `predecessor_id` bigint(20) unsigned DEFAULT NULL,
  `artifact_semver` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `custody_status` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_class` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `artifact_json` mediumtext NOT NULL,
  `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `plan_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `validator_contract` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `plan_contract` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_json` text NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`artifact_version_id`),
  UNIQUE KEY `hrm_pay_rule_artifact_version_uq` (`artifact_id`,`version_no`),
  UNIQUE KEY `hrm_pay_rule_artifact_semver_uq` (`artifact_id`,`artifact_semver`),
  UNIQUE KEY `hrm_pay_rule_artifact_predecessor_uq` (`predecessor_id`),
  KEY `hrm_pay_rule_artifact_status_idx` (`artifact_id`,`custody_status`,`version_no`),
  CONSTRAINT `0_hrm_pay_rule_artifact_version_artifact_fk` FOREIGN KEY (`artifact_id`) REFERENCES `0_hrm_pay_rule_artifacts` (`artifact_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_pay_rule_artifact_version_predecessor_fk` FOREIGN KEY (`predecessor_id`) REFERENCES `0_hrm_pay_rule_artifact_versions` (`artifact_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_import_candidates` (
  `candidate_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `source_kind` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_row_id` bigint(20) unsigned NOT NULL,
  `source_snapshot_json` text NOT NULL,
  `source_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `diagnostics_json` text NOT NULL,
  `candidate_status` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`candidate_id`),
  UNIQUE KEY `hrm_pay_rule_import_source_snapshot_uq` (`source_kind`,`source_row_id`,`source_snapshot_sha256`),
  KEY `hrm_pay_rule_import_candidate_status_idx` (`candidate_status`,`source_kind`,`candidate_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_import_reviews` (
  `review_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `candidate_manifest_json` text NOT NULL,
  `candidate_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `plan_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_class` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `artifact_json` mediumtext NOT NULL,
  `evidence_id` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `review_status` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `maker_id` smallint(6) unsigned NOT NULL,
  `reviewer_id` smallint(6) unsigned NOT NULL,
  `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reviewed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`review_id`),
  UNIQUE KEY `hrm_pay_rule_import_review_hash_uq` (`review_sha256`),
  KEY `hrm_pay_rule_import_review_status_idx` (`review_status`,`review_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_import_receipts` (
  `receipt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `review_id` bigint(20) unsigned NOT NULL,
  `artifact_version_id` bigint(20) unsigned NOT NULL,
  `candidate_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `plan_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `executor_id` smallint(6) unsigned NOT NULL,
  `receipt_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reconciliation_status` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `executed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`receipt_id`),
  UNIQUE KEY `hrm_pay_rule_import_receipt_review_uq` (`review_id`),
  UNIQUE KEY `hrm_pay_rule_import_receipt_artifact_uq` (`artifact_version_id`),
  UNIQUE KEY `hrm_pay_rule_import_receipt_hash_uq` (`receipt_sha256`),
  CONSTRAINT `0_hrm_pay_rule_import_receipt_review_fk` FOREIGN KEY (`review_id`) REFERENCES `0_hrm_pay_rule_import_reviews` (`review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_pay_rule_import_receipt_artifact_fk` FOREIGN KEY (`artifact_version_id`) REFERENCES `0_hrm_pay_rule_artifact_versions` (`artifact_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TRIGGER `0_hrm_pay_rule_artifacts_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_artifacts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies update on hrm_pay_rule_artifacts';
CREATE TRIGGER `0_hrm_pay_rule_artifacts_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_artifacts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies delete on hrm_pay_rule_artifacts';
CREATE TRIGGER `0_hrm_pay_rule_artifact_versions_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_artifact_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies update on hrm_pay_rule_artifact_versions';
CREATE TRIGGER `0_hrm_pay_rule_artifact_versions_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_artifact_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies delete on hrm_pay_rule_artifact_versions';
CREATE TRIGGER `0_hrm_pay_rule_import_candidates_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_import_candidates` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies update on hrm_pay_rule_import_candidates';
CREATE TRIGGER `0_hrm_pay_rule_import_candidates_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_import_candidates` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies delete on hrm_pay_rule_import_candidates';
CREATE TRIGGER `0_hrm_pay_rule_import_reviews_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_import_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies update on hrm_pay_rule_import_reviews';
CREATE TRIGGER `0_hrm_pay_rule_import_reviews_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_import_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies delete on hrm_pay_rule_import_reviews';
CREATE TRIGGER `0_hrm_pay_rule_import_receipts_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_import_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies update on hrm_pay_rule_import_receipts';
CREATE TRIGGER `0_hrm_pay_rule_import_receipts_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_import_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-003 immutable custody denies delete on hrm_pay_rule_import_receipts';

CREATE TABLE `0_hrm_pay_rule_rules` (
  `rule_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `rule_key` varchar(160) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `rule_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`rule_id`),
  UNIQUE KEY `hrm_pay_rule_rule_key_uq` (`rule_key`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_rule_versions` (
  `rule_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `rule_id` bigint(20) unsigned NOT NULL,
  `version_no` int(10) unsigned NOT NULL,
  `predecessor_version_id` bigint(20) unsigned DEFAULT NULL,
  `version_label` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `artifact_version_id` bigint(20) unsigned NOT NULL,
  `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `plan_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NOT NULL,
  `author_id` smallint(6) unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`rule_version_id`),
  UNIQUE KEY `hrm_pay_rule_rule_version_uq` (`rule_id`,`version_no`),
  UNIQUE KEY `hrm_pay_rule_rule_version_label_uq` (`rule_id`,`version_label`),
  UNIQUE KEY `hrm_pay_rule_rule_predecessor_uq` (`predecessor_version_id`),
  UNIQUE KEY `hrm_pay_rule_rule_artifact_version_uq` (`artifact_version_id`),
  CONSTRAINT `0_hrm_pay_rule_rule_version_rule_fk` FOREIGN KEY (`rule_id`) REFERENCES `0_hrm_pay_rule_rules` (`rule_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_pay_rule_rule_version_predecessor_fk` FOREIGN KEY (`predecessor_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_pay_rule_rule_version_artifact_fk` FOREIGN KEY (`artifact_version_id`) REFERENCES `0_hrm_pay_rule_artifact_versions` (`artifact_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_regulatory_evidence` (
  `regulatory_evidence_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `rule_version_id` bigint(20) unsigned NOT NULL,
  `jurisdiction_token` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_reference` varchar(512) NOT NULL,
  `source_evidence_ref` varchar(256) NOT NULL,
  `source_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NOT NULL,
  `captured_at` datetime NOT NULL,
  `created_by` smallint(6) unsigned NOT NULL,
  `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  PRIMARY KEY (`regulatory_evidence_id`),
  UNIQUE KEY `hrm_pay_rule_regulatory_version_uq` (`rule_version_id`),
  UNIQUE KEY `hrm_pay_rule_regulatory_hash_uq` (`evidence_sha256`),
  KEY `hrm_pay_rule_regulatory_jurisdiction_idx` (`jurisdiction_token`,`effective_from`,`effective_to`),
  CONSTRAINT `0_hrm_pay_rule_regulatory_version_fk` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_lifecycle_reviews` (
  `lifecycle_review_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `rule_version_id` bigint(20) unsigned NOT NULL,
  `review_decision` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_token` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reviewer_id` smallint(6) unsigned NOT NULL,
  `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reviewed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`lifecycle_review_id`),
  UNIQUE KEY `hrm_pay_rule_lifecycle_review_hash_uq` (`review_sha256`),
  KEY `hrm_pay_rule_lifecycle_review_version_idx` (`rule_version_id`,`review_decision`,`lifecycle_review_id`),
  CONSTRAINT `0_hrm_pay_rule_lifecycle_review_version_fk` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_lifecycle_publications` (
  `publication_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `rule_version_id` bigint(20) unsigned NOT NULL,
  `lifecycle_review_id` bigint(20) unsigned NOT NULL,
  `publisher_id` smallint(6) unsigned NOT NULL,
  `impact_scope_token` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `impact_preview_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `publication_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `published_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`publication_id`),
  UNIQUE KEY `hrm_pay_rule_lifecycle_publication_version_uq` (`rule_version_id`),
  UNIQUE KEY `hrm_pay_rule_lifecycle_publication_review_uq` (`lifecycle_review_id`),
  UNIQUE KEY `hrm_pay_rule_lifecycle_publication_hash_uq` (`publication_sha256`),
  CONSTRAINT `0_hrm_pay_rule_lifecycle_publication_version_fk` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_pay_rule_lifecycle_publication_review_fk` FOREIGN KEY (`lifecycle_review_id`) REFERENCES `0_hrm_pay_rule_lifecycle_reviews` (`lifecycle_review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TRIGGER `0_hrm_pay_rule_rules_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_rules` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies update on hrm_pay_rule_rules';
CREATE TRIGGER `0_hrm_pay_rule_rules_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_rules` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies delete on hrm_pay_rule_rules';
CREATE TRIGGER `0_hrm_pay_rule_rule_versions_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_rule_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies update on hrm_pay_rule_rule_versions';
CREATE TRIGGER `0_hrm_pay_rule_rule_versions_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_rule_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies delete on hrm_pay_rule_rule_versions';
CREATE TRIGGER `0_hrm_pay_rule_regulatory_evidence_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_regulatory_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies update on hrm_pay_rule_regulatory_evidence';
CREATE TRIGGER `0_hrm_pay_rule_regulatory_evidence_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_regulatory_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies delete on hrm_pay_rule_regulatory_evidence';
CREATE TRIGGER `0_hrm_pay_rule_lifecycle_reviews_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_lifecycle_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies update on hrm_pay_rule_lifecycle_reviews';
CREATE TRIGGER `0_hrm_pay_rule_lifecycle_reviews_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_lifecycle_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies delete on hrm_pay_rule_lifecycle_reviews';
CREATE TRIGGER `0_hrm_pay_rule_lifecycle_publications_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_lifecycle_publications` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies update on hrm_pay_rule_lifecycle_publications';
CREATE TRIGGER `0_hrm_pay_rule_lifecycle_publications_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_lifecycle_publications` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies delete on hrm_pay_rule_lifecycle_publications';

CREATE TABLE `0_hrm_pay_rule_lifecycle_events` (
  `event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `rule_version_id` bigint(20) unsigned NOT NULL,
  `publication_id` bigint(20) unsigned NOT NULL,
  `event_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `successor_rule_version_id` bigint(20) unsigned DEFAULT NULL,
  `actor_id` smallint(6) unsigned NOT NULL,
  `reason_token` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `event_at` datetime NOT NULL,
  `event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  PRIMARY KEY (`event_id`),
  UNIQUE KEY `hrm_pay_rule_lifecycle_event_publication_uq` (`publication_id`),
  UNIQUE KEY `hrm_pay_rule_lifecycle_event_hash_uq` (`event_sha256`),
  KEY `hrm_pay_rule_lifecycle_event_successor_idx` (`successor_rule_version_id`),
  CONSTRAINT `0_hrm_pay_rule_lifecycle_event_version_fk` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_pay_rule_lifecycle_event_publication_fk` FOREIGN KEY (`publication_id`) REFERENCES `0_hrm_pay_rule_lifecycle_publications` (`publication_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_pay_rule_lifecycle_event_successor_fk` FOREIGN KEY (`successor_rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TRIGGER `0_hrm_pay_rule_lifecycle_events_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_lifecycle_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies update on hrm_pay_rule_lifecycle_events';
CREATE TRIGGER `0_hrm_pay_rule_lifecycle_events_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_lifecycle_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies delete on hrm_pay_rule_lifecycle_events';

CREATE TABLE `0_hrm_pay_rule_emergency_changes` (
  `emergency_change_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `rule_version_id` bigint(20) unsigned NOT NULL,
  `requester_id` smallint(6) unsigned NOT NULL,
  `incident_reference` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_token` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `declared_at` datetime NOT NULL,
  `emergency_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  PRIMARY KEY (`emergency_change_id`),
  UNIQUE KEY `hrm_pay_rule_emergency_version_uq` (`rule_version_id`),
  UNIQUE KEY `hrm_pay_rule_emergency_hash_uq` (`emergency_sha256`),
  CONSTRAINT `0_hrm_pay_rule_emergency_version_fk` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TRIGGER `0_hrm_pay_rule_emergency_changes_immutable_update` BEFORE UPDATE ON `0_hrm_pay_rule_emergency_changes` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies update on hrm_pay_rule_emergency_changes';
CREATE TRIGGER `0_hrm_pay_rule_emergency_changes_immutable_delete` BEFORE DELETE ON `0_hrm_pay_rule_emergency_changes` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-004 immutable custody denies delete on hrm_pay_rule_emergency_changes';

-- PAY-RULE-005 jurisdiction and precedence immutable custody (1.0.499-1.0.508)
CREATE TABLE `0_hrm_pay_rule_jurisdictions` (
  `jurisdiction_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `jurisdiction_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`jurisdiction_id`),
  UNIQUE KEY `hrm_pay_rule_jurisdiction_key_uq` (`jurisdiction_key`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_jurisdiction_versions` (
  `jurisdiction_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `jurisdiction_id` bigint(20) unsigned NOT NULL,
  `version_no` int(10) unsigned NOT NULL,
  `predecessor_version_id` bigint(20) unsigned DEFAULT NULL,
  `jurisdiction_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `parent_jurisdiction_id` bigint(20) unsigned DEFAULT NULL,
  `hierarchy_depth` smallint(5) unsigned NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NOT NULL,
  `authority_source_ref` varchar(256) NOT NULL,
  `version_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`jurisdiction_version_id`),
  UNIQUE KEY `hrm_pay_rule_jurisdiction_version_no_uq` (`jurisdiction_id`,`version_no`),
  UNIQUE KEY `hrm_pay_rule_jurisdiction_version_start_uq` (`jurisdiction_id`,`effective_from`),
  UNIQUE KEY `hrm_pay_rule_jurisdiction_version_hash_uq` (`version_sha256`),
  UNIQUE KEY `hrm_pay_rule_jurisdiction_predecessor_uq` (`predecessor_version_id`),
  KEY `hrm_pay_rule_jurisdiction_asof_idx` (`jurisdiction_id`,`effective_from`,`effective_to`,`jurisdiction_version_id`),
  KEY `hrm_pay_rule_jurisdiction_parent_idx` (`parent_jurisdiction_id`,`effective_from`,`effective_to`,`jurisdiction_version_id`),
  CONSTRAINT `0_pr5_jv_jurisdiction_fk` FOREIGN KEY (`jurisdiction_id`) REFERENCES `0_hrm_pay_rule_jurisdictions` (`jurisdiction_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_jv_predecessor_fk` FOREIGN KEY (`predecessor_version_id`) REFERENCES `0_hrm_pay_rule_jurisdiction_versions` (`jurisdiction_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_jv_parent_fk` FOREIGN KEY (`parent_jurisdiction_id`) REFERENCES `0_hrm_pay_rule_jurisdictions` (`jurisdiction_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE `0_hrm_pay_rule_subject_jurisdiction_bindings` (
  `binding_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `subject_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `subject_id` bigint(20) unsigned NOT NULL,
  `subject_legal_entity_id` bigint(20) unsigned NOT NULL,
  `fact_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `jurisdiction_id` bigint(20) unsigned NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NOT NULL,
  `source_token` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_token` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `binding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`binding_id`),
  UNIQUE KEY `hrm_pay_rule_subject_binding_hash_uq` (`binding_sha256`),
  UNIQUE KEY `hrm_pay_rule_subject_binding_start_uq` (`subject_type`,`subject_id`,`fact_role`,`effective_from`),
  KEY `hrm_pay_rule_subject_binding_asof_idx` (`subject_type`,`subject_id`,`fact_role`,`effective_from`,`effective_to`,`binding_id`),
  KEY `hrm_pay_rule_subject_binding_jurisdiction_idx` (`jurisdiction_id`,`effective_from`,`effective_to`,`binding_id`),
  KEY `hrm_pay_rule_subject_binding_entity_idx` (`subject_legal_entity_id`,`effective_from`,`effective_to`,`binding_id`),
  CONSTRAINT `0_pr5_sjb_entity_fk` FOREIGN KEY (`subject_legal_entity_id`) REFERENCES `0_hrm_legal_entities` (`legal_entity_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_sjb_jurisdiction_fk` FOREIGN KEY (`jurisdiction_id`) REFERENCES `0_hrm_pay_rule_jurisdictions` (`jurisdiction_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE `0_hrm_pay_rule_jurisdiction_fact_sets` (
  `fact_set_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `employment_id` bigint(20) unsigned NOT NULL,
  `assignment_id` bigint(20) unsigned NOT NULL,
  `legal_entity_id` bigint(20) unsigned NOT NULL,
  `work_location_id` bigint(20) unsigned DEFAULT NULL,
  `as_of_date` date NOT NULL,
  `source_state_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `fact_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `sealed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`fact_set_id`),
  UNIQUE KEY `hrm_pay_rule_fact_set_hash_uq` (`fact_set_sha256`),
  KEY `hrm_pay_rule_fact_set_scope_idx` (`employment_id`,`assignment_id`,`as_of_date`,`fact_set_id`),
  CONSTRAINT `0_pr5_fs_employment_fk` FOREIGN KEY (`employment_id`) REFERENCES `0_hrm_employments` (`employment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_fs_assignment_fk` FOREIGN KEY (`assignment_id`) REFERENCES `0_hrm_assignments` (`assignment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_fs_entity_fk` FOREIGN KEY (`legal_entity_id`) REFERENCES `0_hrm_legal_entities` (`legal_entity_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_fs_location_fk` FOREIGN KEY (`work_location_id`) REFERENCES `0_hrm_work_locations` (`work_location_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_jurisdiction_fact_items` (
  `fact_item_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `fact_set_id` bigint(20) unsigned NOT NULL,
  `binding_id` bigint(20) unsigned NOT NULL,
  `jurisdiction_version_id` bigint(20) unsigned NOT NULL,
  `fact_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `subject_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `subject_id` bigint(20) unsigned NOT NULL,
  `jurisdiction_id` bigint(20) unsigned NOT NULL,
  `item_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  PRIMARY KEY (`fact_item_id`),
  UNIQUE KEY `hrm_pay_rule_fact_item_binding_uq` (`fact_set_id`,`binding_id`),
  UNIQUE KEY `hrm_pay_rule_fact_item_hash_uq` (`item_sha256`),
  KEY `hrm_pay_rule_fact_item_role_idx` (`fact_set_id`,`fact_role`,`jurisdiction_id`,`fact_item_id`),
  CONSTRAINT `0_pr5_fi_set_fk` FOREIGN KEY (`fact_set_id`) REFERENCES `0_hrm_pay_rule_jurisdiction_fact_sets` (`fact_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_fi_binding_fk` FOREIGN KEY (`binding_id`) REFERENCES `0_hrm_pay_rule_subject_jurisdiction_bindings` (`binding_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_fi_version_fk` FOREIGN KEY (`jurisdiction_version_id`) REFERENCES `0_hrm_pay_rule_jurisdiction_versions` (`jurisdiction_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_fi_jurisdiction_fk` FOREIGN KEY (`jurisdiction_id`) REFERENCES `0_hrm_pay_rule_jurisdictions` (`jurisdiction_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE `0_hrm_pay_rule_version_applicability` (
  `applicability_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `rule_version_id` bigint(20) unsigned NOT NULL,
  `publication_id` bigint(20) unsigned NOT NULL,
  `jurisdiction_id` bigint(20) unsigned NOT NULL,
  `fact_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `resolution_group_key` varchar(160) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `applicability_mode` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `precedence_rank` smallint(5) unsigned NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NOT NULL,
  `applicability_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`applicability_id`),
  UNIQUE KEY `hrm_pay_rule_applicability_hash_uq` (`applicability_sha256`),
  UNIQUE KEY `hrm_pay_rule_applicability_start_uq` (`rule_version_id`,`jurisdiction_id`,`fact_role`,`resolution_group_key`,`effective_from`),
  KEY `hrm_pay_rule_applicability_lookup_idx` (`resolution_group_key`,`fact_role`,`effective_from`,`effective_to`,`precedence_rank`,`applicability_id`),
  KEY `hrm_pay_rule_applicability_jurisdiction_idx` (`jurisdiction_id`,`effective_from`,`effective_to`,`applicability_id`),
  CONSTRAINT `0_pr5_ra_version_fk` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_ra_publication_fk` FOREIGN KEY (`publication_id`) REFERENCES `0_hrm_pay_rule_lifecycle_publications` (`publication_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_ra_jurisdiction_fk` FOREIGN KEY (`jurisdiction_id`) REFERENCES `0_hrm_pay_rule_jurisdictions` (`jurisdiction_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE `0_hrm_pay_rule_resolution_requests` (
  `resolution_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `employment_id` bigint(20) unsigned NOT NULL,
  `assignment_id` bigint(20) unsigned NOT NULL,
  `fact_set_id` bigint(20) unsigned NOT NULL,
  `as_of_date` date NOT NULL,
  `idempotency_key_hash` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `applicability_state_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `requested_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `requested_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`resolution_id`),
  UNIQUE KEY `hrm_pay_rule_resolution_idempotency_uq` (`employment_id`,`assignment_id`,`idempotency_key_hash`),
  UNIQUE KEY `hrm_pay_rule_resolution_request_hash_uq` (`request_sha256`),
  KEY `hrm_pay_rule_resolution_scope_idx` (`employment_id`,`assignment_id`,`as_of_date`,`resolution_id`),
  CONSTRAINT `0_pr5_rr_employment_fk` FOREIGN KEY (`employment_id`) REFERENCES `0_hrm_employments` (`employment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_rr_assignment_fk` FOREIGN KEY (`assignment_id`) REFERENCES `0_hrm_assignments` (`assignment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_rr_fact_set_fk` FOREIGN KEY (`fact_set_id`) REFERENCES `0_hrm_pay_rule_jurisdiction_fact_sets` (`fact_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_resolution_candidates` (
  `candidate_trace_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `resolution_id` bigint(20) unsigned NOT NULL,
  `applicability_id` bigint(20) unsigned NOT NULL,
  `rule_version_id` bigint(20) unsigned NOT NULL,
  `precedence_rank` smallint(5) unsigned NOT NULL,
  `specificity_depth` smallint(5) unsigned NOT NULL,
  `applicability_mode` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `candidate_state` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `candidate_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  PRIMARY KEY (`candidate_trace_id`),
  UNIQUE KEY `hrm_pay_rule_resolution_candidate_uq` (`resolution_id`,`applicability_id`),
  UNIQUE KEY `hrm_pay_rule_resolution_candidate_hash_uq` (`candidate_sha256`),
  CONSTRAINT `0_pr5_rc_request_fk` FOREIGN KEY (`resolution_id`) REFERENCES `0_hrm_pay_rule_resolution_requests` (`resolution_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_rc_applicability_fk` FOREIGN KEY (`applicability_id`) REFERENCES `0_hrm_pay_rule_version_applicability` (`applicability_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_pr5_rc_version_fk` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_pay_rule_resolution_decisions` (
  `resolution_id` bigint(20) unsigned NOT NULL,
  `outcome_token` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `selected_summary_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `resolution_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `explanation_token` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `decided_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `decided_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`resolution_id`),
  UNIQUE KEY `hrm_pay_rule_resolution_decision_hash_uq` (`resolution_sha256`),
  KEY `hrm_pay_rule_resolution_outcome_idx` (`outcome_token`,`resolution_id`),
  CONSTRAINT `0_pr5_rd_request_fk` FOREIGN KEY (`resolution_id`) REFERENCES `0_hrm_pay_rule_resolution_requests` (`resolution_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TRIGGER `0_pr5_j_u` BEFORE UPDATE ON `0_hrm_pay_rule_jurisdictions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies update on hrm_pay_rule_jurisdictions';
CREATE TRIGGER `0_pr5_j_d` BEFORE DELETE ON `0_hrm_pay_rule_jurisdictions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies delete on hrm_pay_rule_jurisdictions';
CREATE TRIGGER `0_pr5_jv_u` BEFORE UPDATE ON `0_hrm_pay_rule_jurisdiction_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies update on hrm_pay_rule_jurisdiction_versions';
CREATE TRIGGER `0_pr5_jv_d` BEFORE DELETE ON `0_hrm_pay_rule_jurisdiction_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies delete on hrm_pay_rule_jurisdiction_versions';
CREATE TRIGGER `0_pr5_b_u` BEFORE UPDATE ON `0_hrm_pay_rule_subject_jurisdiction_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies update on hrm_pay_rule_subject_jurisdiction_bindings';
CREATE TRIGGER `0_pr5_b_d` BEFORE DELETE ON `0_hrm_pay_rule_subject_jurisdiction_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies delete on hrm_pay_rule_subject_jurisdiction_bindings';
CREATE TRIGGER `0_pr5_fs_u` BEFORE UPDATE ON `0_hrm_pay_rule_jurisdiction_fact_sets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies update on hrm_pay_rule_jurisdiction_fact_sets';
CREATE TRIGGER `0_pr5_fs_d` BEFORE DELETE ON `0_hrm_pay_rule_jurisdiction_fact_sets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies delete on hrm_pay_rule_jurisdiction_fact_sets';
CREATE TRIGGER `0_pr5_fi_u` BEFORE UPDATE ON `0_hrm_pay_rule_jurisdiction_fact_items` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies update on hrm_pay_rule_jurisdiction_fact_items';
CREATE TRIGGER `0_pr5_fi_d` BEFORE DELETE ON `0_hrm_pay_rule_jurisdiction_fact_items` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies delete on hrm_pay_rule_jurisdiction_fact_items';
CREATE TRIGGER `0_pr5_a_u` BEFORE UPDATE ON `0_hrm_pay_rule_version_applicability` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies update on hrm_pay_rule_version_applicability';
CREATE TRIGGER `0_pr5_a_d` BEFORE DELETE ON `0_hrm_pay_rule_version_applicability` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies delete on hrm_pay_rule_version_applicability';
CREATE TRIGGER `0_pr5_rr_u` BEFORE UPDATE ON `0_hrm_pay_rule_resolution_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies update on hrm_pay_rule_resolution_requests';
CREATE TRIGGER `0_pr5_rr_d` BEFORE DELETE ON `0_hrm_pay_rule_resolution_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies delete on hrm_pay_rule_resolution_requests';
CREATE TRIGGER `0_pr5_rc_u` BEFORE UPDATE ON `0_hrm_pay_rule_resolution_candidates` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies update on hrm_pay_rule_resolution_candidates';
CREATE TRIGGER `0_pr5_rc_d` BEFORE DELETE ON `0_hrm_pay_rule_resolution_candidates` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies delete on hrm_pay_rule_resolution_candidates';
CREATE TRIGGER `0_pr5_rd_u` BEFORE UPDATE ON `0_hrm_pay_rule_resolution_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies update on hrm_pay_rule_resolution_decisions';
CREATE TRIGGER `0_pr5_rd_d` BEFORE DELETE ON `0_hrm_pay_rule_resolution_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-005 immutable custody denies delete on hrm_pay_rule_resolution_decisions';

-- PAY-RULE-006 immutable migration/shadow/cutover custody
CREATE TABLE `0_hrm_pay_rule_migration_candidates` (
  `candidate_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `source_kind` varchar(64) NOT NULL,
  `source_identity` varchar(160) NOT NULL,
  `source_payload_sha256` char(64) NOT NULL,
  `classification_token` varchar(32) NOT NULL,
  `classification_reason` varchar(120) NOT NULL,
  `translated_sha256` char(64) DEFAULT NULL,
  `result_set_sha256` char(64) DEFAULT NULL,
  `row_count` int unsigned NOT NULL,
  `candidate_sha256` char(64) NOT NULL,
  `created_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`candidate_id`), UNIQUE KEY `uq_pr6_candidate_sha` (`candidate_sha256`),
  KEY `idx_pr6_source_payload` (`source_payload_sha256`), KEY `idx_pr6_class` (`classification_token`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_rule_migration_exceptions` (
  `exception_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `candidate_id` bigint unsigned NOT NULL,
  `disposition` varchar(40) NOT NULL,
  `reason_token` varchar(120) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `reviewer_id` int unsigned NOT NULL,
  `exception_sha256` char(64) NOT NULL,
  `reviewed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`exception_id`), UNIQUE KEY `uq_pr6_exception_candidate` (`candidate_id`), UNIQUE KEY `uq_pr6_exception_sha` (`exception_sha256`),
  CONSTRAINT `fk_pr6_exc_candidate` FOREIGN KEY (`candidate_id`) REFERENCES `0_hrm_pay_rule_migration_candidates` (`candidate_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_rule_translation_bindings` (
  `binding_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `candidate_id` bigint unsigned NOT NULL,
  `rule_version_id` bigint unsigned NOT NULL,
  `artifact_version_id` bigint unsigned NOT NULL,
  `target_sha256` char(64) NOT NULL,
  `publication_sha256` char(64) NOT NULL,
  `binding_sha256` char(64) NOT NULL,
  `bound_by` int unsigned NOT NULL,
  `bound_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`binding_id`), UNIQUE KEY `uq_pr6_binding_candidate` (`candidate_id`), UNIQUE KEY `uq_pr6_binding_sha` (`binding_sha256`),
  KEY `idx_pr6_binding_rule` (`rule_version_id`),
  CONSTRAINT `fk_pr6_bind_candidate` FOREIGN KEY (`candidate_id`) REFERENCES `0_hrm_pay_rule_migration_candidates` (`candidate_id`),
  CONSTRAINT `fk_pr6_bind_rule_version` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`),
  CONSTRAINT `fk_pr6_bind_artifact_version` FOREIGN KEY (`artifact_version_id`) REFERENCES `0_hrm_pay_rule_artifact_versions` (`artifact_version_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_rule_tolerance_policies` (
  `tolerance_policy_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `rule_version_id` bigint unsigned DEFAULT NULL,
  `result_type` varchar(32) NOT NULL,
  `absolute_tolerance` decimal(24,8) NOT NULL,
  `materiality_token` varchar(120) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `maker_id` int unsigned NOT NULL,
  `reviewer_id` int unsigned NOT NULL,
  `policy_version` varchar(40) NOT NULL,
  `policy_sha256` char(64) NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`tolerance_policy_id`), UNIQUE KEY `uq_pr6_tolerance_sha` (`policy_sha256`),
  KEY `idx_pr6_tolerance_rule` (`rule_version_id`),
  CONSTRAINT `fk_pr6_tol_rule_version` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_rule_shadow_runs` (
  `run_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `company_id` int unsigned NOT NULL,
  `payroll_period_id` int unsigned NOT NULL,
  `department_id` int unsigned NOT NULL,
  `source_state_sha256` char(64) NOT NULL,
  `jurisdiction_evidence_sha256` char(64) NOT NULL,
  `comparison_policy_version` varchar(40) NOT NULL,
  `idempotency_sha256` char(64) NOT NULL,
  `run_sha256` char(64) NOT NULL,
  `executed_by` int unsigned NOT NULL,
  `executed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`run_id`), UNIQUE KEY `uq_pr6_shadow_idem` (`idempotency_sha256`), UNIQUE KEY `uq_pr6_shadow_sha` (`run_sha256`),
  KEY `idx_pr6_shadow_scope` (`company_id`,`department_id`,`payroll_period_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_rule_shadow_comparisons` (
  `comparison_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `run_id` bigint unsigned NOT NULL,
  `employee_id` varchar(64) NOT NULL,
  `candidate_id` bigint unsigned NOT NULL,
  `rule_version_id` bigint unsigned NOT NULL,
  `legacy_result_sha256` char(64) NOT NULL,
  `governed_result_sha256` char(64) NOT NULL,
  `outcome_token` varchar(24) NOT NULL,
  `tolerance_policy_id` bigint unsigned DEFAULT NULL,
  `comparison_sha256` char(64) NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`comparison_id`), UNIQUE KEY `uq_pr6_comparison_sha` (`comparison_sha256`),
  KEY `idx_pr6_compare_run` (`run_id`), KEY `idx_pr6_compare_outcome` (`outcome_token`),
  CONSTRAINT `fk_pr6_cmp_run` FOREIGN KEY (`run_id`) REFERENCES `0_hrm_pay_rule_shadow_runs` (`run_id`),
  CONSTRAINT `fk_pr6_cmp_candidate` FOREIGN KEY (`candidate_id`) REFERENCES `0_hrm_pay_rule_migration_candidates` (`candidate_id`),
  CONSTRAINT `fk_pr6_cmp_rule_version` FOREIGN KEY (`rule_version_id`) REFERENCES `0_hrm_pay_rule_rule_versions` (`rule_version_id`),
  CONSTRAINT `fk_pr6_cmp_tolerance` FOREIGN KEY (`tolerance_policy_id`) REFERENCES `0_hrm_pay_rule_tolerance_policies` (`tolerance_policy_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_rule_activation_eligibility` (
  `eligibility_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `company_id` int unsigned NOT NULL,
  `department_id` int unsigned NOT NULL,
  `effective_from` date NOT NULL,
  `source_state_sha256` char(64) NOT NULL,
  `migration_set_sha256` char(64) NOT NULL,
  `shadow_evidence_sha256` char(64) NOT NULL,
  `jurisdiction_evidence_sha256` char(64) NOT NULL,
  `candidate_count` int unsigned NOT NULL,
  `published_binding_count` int unsigned NOT NULL,
  `compared_candidate_count` int unsigned NOT NULL,
  `comparison_count` int unsigned NOT NULL,
  `unresolved_count` int unsigned NOT NULL,
  `unsupported_count` int unsigned NOT NULL,
  `rollback_ready` tinyint(1) NOT NULL DEFAULT 0,
  `maker_id` int unsigned NOT NULL,
  `reviewer_id` int unsigned NOT NULL,
  `approver_id` int unsigned NOT NULL,
  `executor_id` int unsigned NOT NULL,
  `eligibility_sha256` char(64) NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`eligibility_id`), UNIQUE KEY `uq_pr6_eligibility_sha` (`eligibility_sha256`),
  KEY `idx_pr6_eligibility_scope` (`company_id`,`department_id`,`effective_from`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_rule_activation_commands` (
  `command_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `company_id` int unsigned NOT NULL,
  `department_id` int unsigned NOT NULL,
  `effective_from` date NOT NULL,
  `sequence_no` int unsigned NOT NULL,
  `predecessor_command_id` bigint unsigned DEFAULT NULL,
  `command_type` varchar(16) NOT NULL,
  `eligibility_id` bigint unsigned NOT NULL,
  `source_state_sha256` char(64) NOT NULL,
  `executor_id` int unsigned NOT NULL,
  `reason_token` varchar(120) NOT NULL,
  `command_sha256` char(64) NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`command_id`), UNIQUE KEY `uq_pr6_command_sha` (`command_sha256`), UNIQUE KEY `uq_pr6_scope_seq` (`company_id`,`department_id`,`sequence_no`),
  KEY `idx_pr6_command_pred` (`predecessor_command_id`), KEY `idx_pr6_command_eligibility` (`eligibility_id`),
  CONSTRAINT `fk_pr6_cmd_pred` FOREIGN KEY (`predecessor_command_id`) REFERENCES `0_hrm_pay_rule_activation_commands` (`command_id`),
  CONSTRAINT `fk_pr6_cmd_eligibility` FOREIGN KEY (`eligibility_id`) REFERENCES `0_hrm_pay_rule_activation_eligibility` (`eligibility_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TRIGGER `0_pr6_cand_u` BEFORE UPDATE ON `0_hrm_pay_rule_migration_candidates` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies update on hrm_pay_rule_migration_candidates';
CREATE TRIGGER `0_pr6_cand_d` BEFORE DELETE ON `0_hrm_pay_rule_migration_candidates` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies delete on hrm_pay_rule_migration_candidates';
CREATE TRIGGER `0_pr6_except_u` BEFORE UPDATE ON `0_hrm_pay_rule_migration_exceptions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies update on hrm_pay_rule_migration_exceptions';
CREATE TRIGGER `0_pr6_except_d` BEFORE DELETE ON `0_hrm_pay_rule_migration_exceptions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies delete on hrm_pay_rule_migration_exceptions';
CREATE TRIGGER `0_pr6_bind_u` BEFORE UPDATE ON `0_hrm_pay_rule_translation_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies update on hrm_pay_rule_translation_bindings';
CREATE TRIGGER `0_pr6_bind_d` BEFORE DELETE ON `0_hrm_pay_rule_translation_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies delete on hrm_pay_rule_translation_bindings';
CREATE TRIGGER `0_pr6_tol_u` BEFORE UPDATE ON `0_hrm_pay_rule_tolerance_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies update on hrm_pay_rule_tolerance_policies';
CREATE TRIGGER `0_pr6_tol_d` BEFORE DELETE ON `0_hrm_pay_rule_tolerance_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies delete on hrm_pay_rule_tolerance_policies';
CREATE TRIGGER `0_pr6_shrun_u` BEFORE UPDATE ON `0_hrm_pay_rule_shadow_runs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies update on hrm_pay_rule_shadow_runs';
CREATE TRIGGER `0_pr6_shrun_d` BEFORE DELETE ON `0_hrm_pay_rule_shadow_runs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies delete on hrm_pay_rule_shadow_runs';
CREATE TRIGGER `0_pr6_shcmp_u` BEFORE UPDATE ON `0_hrm_pay_rule_shadow_comparisons` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies update on hrm_pay_rule_shadow_comparisons';
CREATE TRIGGER `0_pr6_shcmp_d` BEFORE DELETE ON `0_hrm_pay_rule_shadow_comparisons` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies delete on hrm_pay_rule_shadow_comparisons';
CREATE TRIGGER `0_pr6_elig_u` BEFORE UPDATE ON `0_hrm_pay_rule_activation_eligibility` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies update on hrm_pay_rule_activation_eligibility';
CREATE TRIGGER `0_pr6_elig_d` BEFORE DELETE ON `0_hrm_pay_rule_activation_eligibility` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies delete on hrm_pay_rule_activation_eligibility';
CREATE TRIGGER `0_pr6_cmd_u` BEFORE UPDATE ON `0_hrm_pay_rule_activation_commands` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies update on hrm_pay_rule_activation_commands';
CREATE TRIGGER `0_pr6_cmd_d` BEFORE DELETE ON `0_hrm_pay_rule_activation_commands` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-RULE-006 immutable custody denies delete on hrm_pay_rule_activation_commands';

-- PAY-CORE-008 append-only validation, variance and reconciliation custody
CREATE TABLE `0_hrm_pay_validation_validator_defs` (
  `validator_definition_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `validator_key` varchar(96) NOT NULL, `validator_version` varchar(64) NOT NULL, `domain` varchar(64) NOT NULL, `severity` varchar(16) NOT NULL, `origin` varchar(16) NOT NULL, `capability` varchar(64) NOT NULL, `purpose` varchar(255) NOT NULL,
  `input_contract_sha256` char(64) NOT NULL, `output_contract_sha256` char(64) NOT NULL, `threshold_policy_sha256` char(64) DEFAULT NULL, `applicability_json` longtext NOT NULL, `definition_sha256` char(64) NOT NULL, `created_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`validator_definition_id`), UNIQUE KEY `uq_pc8_validator_sha` (`definition_sha256`), UNIQUE KEY `uq_pc8_validator_version` (`validator_key`,`validator_version`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_validation_threshold_policies` (
 `threshold_policy_id` bigint unsigned NOT NULL AUTO_INCREMENT, `policy_key` varchar(96) NOT NULL, `version_no` int unsigned NOT NULL, `measure` varchar(64) NOT NULL, `unit_code` varchar(32) NOT NULL, `currency_code` char(3) DEFAULT NULL, `mode` varchar(16) NOT NULL, `tolerance` decimal(30,8) NOT NULL, `effective_from` date NOT NULL, `effective_to` date DEFAULT NULL, `policy_sha256` char(64) NOT NULL, `created_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`threshold_policy_id`), UNIQUE KEY `uq_pc8_threshold_sha` (`policy_sha256`), UNIQUE KEY `uq_pc8_threshold_version` (`policy_key`,`version_no`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_validation_pack_bindings` (
 `pack_binding_id` bigint unsigned NOT NULL AUTO_INCREMENT, `pack_key` varchar(96) NOT NULL, `pack_version` varchar(64) NOT NULL, `validator_definition_id` bigint unsigned NOT NULL, `capability` varchar(64) NOT NULL, `artifact_sha256` char(64) NOT NULL, `binding_sha256` char(64) NOT NULL, `created_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`pack_binding_id`), UNIQUE KEY `uq_pc8_pack_sha` (`binding_sha256`), UNIQUE KEY `uq_pc8_pack_version` (`pack_key`,`pack_version`,`validator_definition_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_validation_runs` (
 `validation_run_id` bigint unsigned NOT NULL AUTO_INCREMENT, `validator_definition_id` bigint unsigned NOT NULL, `legal_entity_id` int unsigned NOT NULL, `payroll_relationship_id` bigint unsigned NOT NULL, `worker_id` bigint unsigned DEFAULT NULL, `person_id` bigint unsigned DEFAULT NULL, `assignment_id` bigint unsigned DEFAULT NULL, `calendar_period_id` bigint unsigned DEFAULT NULL, `result_id` bigint unsigned NOT NULL, `result_sha256` char(64) NOT NULL, `source_sha256` char(64) NOT NULL, `evidence_set_sha256` char(64) NOT NULL, `idempotency_key` varchar(128) NOT NULL, `outcome` varchar(16) NOT NULL, `finding_set_sha256` char(64) NOT NULL, `execution_sha256` char(64) NOT NULL, `executed_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`validation_run_id`), UNIQUE KEY `uq_pc8_run_command` (`validator_definition_id`,`payroll_relationship_id`,`idempotency_key`), UNIQUE KEY `uq_pc8_run_sha` (`execution_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_validation_findings` (
 `finding_id` bigint unsigned NOT NULL AUTO_INCREMENT, `validation_run_id` bigint unsigned NOT NULL, `finding_key` varchar(96) NOT NULL, `code` varchar(96) NOT NULL, `severity` varchar(16) NOT NULL, `evidence_sha256` char(64) NOT NULL, `finding_sha256` char(64) NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`finding_id`), UNIQUE KEY `uq_pc8_finding_run_key` (`validation_run_id`,`finding_key`), UNIQUE KEY `uq_pc8_finding_sha` (`finding_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_validation_resolutions` (
 `resolution_id` bigint unsigned NOT NULL AUTO_INCREMENT, `finding_id` bigint unsigned NOT NULL, `reason_code` varchar(96) NOT NULL, `support_sha256` char(64) NOT NULL, `resulting_state` varchar(24) NOT NULL, `command_key` varchar(128) NOT NULL, `resolution_sha256` char(64) NOT NULL, `resolver_id` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`resolution_id`), UNIQUE KEY `uq_pc8_resolution_command` (`finding_id`,`command_key`), UNIQUE KEY `uq_pc8_resolution_sha` (`resolution_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_validation_signoffs` (
 `signoff_id` bigint unsigned NOT NULL AUTO_INCREMENT, `legal_entity_id` int unsigned NOT NULL, `payroll_relationship_id` bigint unsigned NOT NULL, `calendar_period_id` bigint unsigned DEFAULT NULL, `result_set_sha256` char(64) NOT NULL, `validation_set_sha256` char(64) NOT NULL, `resolution_set_sha256` char(64) NOT NULL, `signoff_state` varchar(16) NOT NULL, `command_key` varchar(128) NOT NULL, `signoff_sha256` char(64) NOT NULL, `signer_id` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`signoff_id`), UNIQUE KEY `uq_pc8_signoff_command` (`payroll_relationship_id`,`command_key`), UNIQUE KEY `uq_pc8_signoff_sha` (`signoff_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_validation_variances` (
 `variance_id` bigint unsigned NOT NULL AUTO_INCREMENT, `variance_kind` varchar(24) NOT NULL, `legal_entity_id` int unsigned NOT NULL, `payroll_relationship_id` bigint unsigned NOT NULL, `current_result_id` bigint unsigned NOT NULL, `comparison_result_id` bigint unsigned NOT NULL, `current_result_sha256` char(64) NOT NULL, `comparison_result_sha256` char(64) NOT NULL, `currency` char(3) NOT NULL, `measure_set_json` longtext NOT NULL, `threshold_policy_sha256` char(64) DEFAULT NULL, `variance_sha256` char(64) NOT NULL, `executed_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`variance_id`), UNIQUE KEY `uq_pc8_variance_sha` (`variance_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_validation_reconciliations` (
 `reconciliation_id` bigint unsigned NOT NULL AUTO_INCREMENT, `reconciliation_kind` varchar(24) NOT NULL, `legal_entity_id` int unsigned NOT NULL, `payroll_relationship_id` bigint unsigned NOT NULL, `calendar_period_id` bigint unsigned DEFAULT NULL, `result_set_sha256` char(64) NOT NULL, `source_evidence_sha256` char(64) NOT NULL, `expected_value` decimal(30,8) NOT NULL, `actual_value` decimal(30,8) NOT NULL, `difference_value` decimal(30,8) NOT NULL, `unit_code` varchar(32) NOT NULL, `currency_code` char(3) DEFAULT NULL, `threshold_policy_sha256` char(64) DEFAULT NULL, `reconciliation_state` varchar(24) NOT NULL, `evidence_sha256` char(64) NOT NULL, `reconciliation_sha256` char(64) NOT NULL, `reviewed_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`reconciliation_id`), UNIQUE KEY `uq_pc8_reconciliation_sha` (`reconciliation_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_validation_recovery_evidence` (
 `recovery_evidence_id` bigint unsigned NOT NULL AUTO_INCREMENT, `subject_type` varchar(64) NOT NULL, `subject_sha256` char(64) NOT NULL, `action_token` varchar(64) NOT NULL, `source_sha256` char(64) NOT NULL, `evidence_sha256` char(64) NOT NULL, `recovery_sha256` char(64) NOT NULL, `executed_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`recovery_evidence_id`), UNIQUE KEY `uq_pc8_recovery_sha` (`recovery_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TRIGGER `0_pc8_vdf_u` BEFORE UPDATE ON `0_hrm_pay_validation_validator_defs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_validator_defs';
CREATE TRIGGER `0_pc8_vdf_d` BEFORE DELETE ON `0_hrm_pay_validation_validator_defs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_validator_defs';

CREATE TRIGGER `0_pc8_thr_u` BEFORE UPDATE ON `0_hrm_pay_validation_threshold_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_threshold_policies';
CREATE TRIGGER `0_pc8_thr_d` BEFORE DELETE ON `0_hrm_pay_validation_threshold_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_threshold_policies';

CREATE TRIGGER `0_pc8_pak_u` BEFORE UPDATE ON `0_hrm_pay_validation_pack_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_pack_bindings';
CREATE TRIGGER `0_pc8_pak_d` BEFORE DELETE ON `0_hrm_pay_validation_pack_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_pack_bindings';

CREATE TRIGGER `0_pc8_run_u` BEFORE UPDATE ON `0_hrm_pay_validation_runs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_runs';
CREATE TRIGGER `0_pc8_run_d` BEFORE DELETE ON `0_hrm_pay_validation_runs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_runs';

CREATE TRIGGER `0_pc8_fnd_u` BEFORE UPDATE ON `0_hrm_pay_validation_findings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_findings';
CREATE TRIGGER `0_pc8_fnd_d` BEFORE DELETE ON `0_hrm_pay_validation_findings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_findings';

CREATE TRIGGER `0_pc8_res_u` BEFORE UPDATE ON `0_hrm_pay_validation_resolutions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_resolutions';
CREATE TRIGGER `0_pc8_res_d` BEFORE DELETE ON `0_hrm_pay_validation_resolutions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_resolutions';

CREATE TRIGGER `0_pc8_sig_u` BEFORE UPDATE ON `0_hrm_pay_validation_signoffs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_signoffs';
CREATE TRIGGER `0_pc8_sig_d` BEFORE DELETE ON `0_hrm_pay_validation_signoffs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_signoffs';

CREATE TRIGGER `0_pc8_var_u` BEFORE UPDATE ON `0_hrm_pay_validation_variances` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_variances';
CREATE TRIGGER `0_pc8_var_d` BEFORE DELETE ON `0_hrm_pay_validation_variances` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_variances';

CREATE TRIGGER `0_pc8_rec_u` BEFORE UPDATE ON `0_hrm_pay_validation_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_reconciliations';
CREATE TRIGGER `0_pc8_rec_d` BEFORE DELETE ON `0_hrm_pay_validation_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_reconciliations';

CREATE TRIGGER `0_pc8_rcv_u` BEFORE UPDATE ON `0_hrm_pay_validation_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies update on hrm_pay_validation_recovery_evidence';
CREATE TRIGGER `0_pc8_rcv_d` BEFORE DELETE ON `0_hrm_pay_validation_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-008 immutable custody denies delete on hrm_pay_validation_recovery_evidence';

-- PAY-CORE-003 legacy mapping-review custody (1.0.551); zero seeded review rows --
CREATE TABLE `0_hrm_pay_core_003_legacy_mapping_reviews` (
  `mapping_review_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `source_kind` varchar(32) NOT NULL,
  `source_row_id` bigint unsigned NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `review_status` varchar(24) NOT NULL,
  `ambiguity_codes` varchar(1024) NOT NULL,
  `element_code_resolution` varchar(64) DEFAULT NULL,
  `element_version_resolution` varchar(96) DEFAULT NULL,
  `eligibility_resolution` varchar(96) DEFAULT NULL,
  `input_resolution` varchar(96) DEFAULT NULL,
  `provenance_resolution` varchar(96) DEFAULT NULL,
  `reviewed_by` int unsigned DEFAULT NULL,
  `reviewed_at` datetime DEFAULT NULL,
  `review_sha256` char(64) NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`mapping_review_id`),
  UNIQUE KEY `uq_pc3m_review_sha` (`review_sha256`),
  KEY `idx_pc3m_source` (`source_kind`,`source_row_id`,`review_status`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc3m_lsmr_u` BEFORE UPDATE ON `0_hrm_pay_core_003_legacy_mapping_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 legacy mapping review custody denies update';
CREATE TRIGGER `0_pc3m_lsmr_d` BEFORE DELETE ON `0_hrm_pay_core_003_legacy_mapping_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 legacy mapping review custody denies delete';

-- PAY-CORE-003 governed successor custody through 1.0.562; zero seeded business rows --

-- PAY-CORE-003 custody edge 1.0.553 --
CREATE TABLE `0_hrm_pay_core_003_legacy_mapping_plans` (
  `mapping_plan_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `source_kind` varchar(32) NOT NULL,
  `source_row_id` bigint unsigned NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `target_kind` varchar(32) NOT NULL,
  `target_payload_json` longtext NOT NULL,
  `target_payload_sha256` char(64) NOT NULL,
  `supersedes_mapping_plan_id` bigint unsigned DEFAULT NULL,
  `mapping_plan_sha256` char(64) NOT NULL,
  `maker_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`mapping_plan_id`),
  UNIQUE KEY `uq_pc3_mapping_plan_sha` (`mapping_plan_sha256`),
  KEY `idx_pc3_mapping_source` (`source_kind`,`source_row_id`,`source_sha256`),
  UNIQUE KEY `uq_pc3_mapping_supersedes` (`supersedes_mapping_plan_id`),
  CONSTRAINT `fk_pc3_mapping_supersedes` FOREIGN KEY (`supersedes_mapping_plan_id`) REFERENCES `0_hrm_pay_core_003_legacy_mapping_plans` (`mapping_plan_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_003_legacy_mapping_approvals` (
  `mapping_approval_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `mapping_plan_id` bigint unsigned NOT NULL,
  `mapping_plan_sha256` char(64) NOT NULL,
  `decision_token` varchar(16) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `approval_sha256` char(64) NOT NULL,
  `checker_id` int unsigned NOT NULL,
  `approved_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`mapping_approval_id`),
  UNIQUE KEY `uq_pc3_mapping_approval_plan` (`mapping_plan_id`),
  UNIQUE KEY `uq_pc3_mapping_approval_sha` (`approval_sha256`),
  CONSTRAINT `fk_pc3_mapping_approval_plan` FOREIGN KEY (`mapping_plan_id`) REFERENCES `0_hrm_pay_core_003_legacy_mapping_plans` (`mapping_plan_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc3_mpl_u` BEFORE UPDATE ON `0_hrm_pay_core_003_legacy_mapping_plans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies update on hrm_pay_core_003_legacy_mapping_plans';
CREATE TRIGGER `0_pc3_mpl_d` BEFORE DELETE ON `0_hrm_pay_core_003_legacy_mapping_plans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies delete on hrm_pay_core_003_legacy_mapping_plans';
CREATE TRIGGER `0_pc3_map_u` BEFORE UPDATE ON `0_hrm_pay_core_003_legacy_mapping_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies update on hrm_pay_core_003_legacy_mapping_approvals';
CREATE TRIGGER `0_pc3_map_d` BEFORE DELETE ON `0_hrm_pay_core_003_legacy_mapping_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies delete on hrm_pay_core_003_legacy_mapping_approvals';

-- PAY-CORE-003 custody edge 1.0.555 --
CREATE TABLE `0_hrm_pay_core_003_legacy_conversion_receipts` (
  `conversion_receipt_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `mapping_plan_id` bigint unsigned NOT NULL,
  `mapping_approval_id` bigint unsigned NOT NULL,
  `source_kind` varchar(32) NOT NULL,
  `source_row_id` bigint unsigned NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `target_kind` varchar(32) NOT NULL,
  `target_set_json` longtext NOT NULL,
  `target_set_sha256` char(64) NOT NULL,
  `conversion_sha256` char(64) NOT NULL,
  `executor_id` int unsigned NOT NULL,
  `executed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`conversion_receipt_id`),
  UNIQUE KEY `uq_pc3_conversion_plan` (`mapping_plan_id`),
  UNIQUE KEY `uq_pc3_conversion_sha` (`conversion_sha256`),
  UNIQUE KEY `uq_pc3_conversion_source` (`source_kind`,`source_row_id`,`source_sha256`),
  CONSTRAINT `fk_pc3_conversion_plan` FOREIGN KEY (`mapping_plan_id`) REFERENCES `0_hrm_pay_core_003_legacy_mapping_plans` (`mapping_plan_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc3_conversion_approval` FOREIGN KEY (`mapping_approval_id`) REFERENCES `0_hrm_pay_core_003_legacy_mapping_approvals` (`mapping_approval_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc3_cvr_u` BEFORE UPDATE ON `0_hrm_pay_core_003_legacy_conversion_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies update on hrm_pay_core_003_legacy_conversion_receipts';
CREATE TRIGGER `0_pc3_cvr_d` BEFORE DELETE ON `0_hrm_pay_core_003_legacy_conversion_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies delete on hrm_pay_core_003_legacy_conversion_receipts';

-- PAY-CORE-003 custody edge 1.0.557 --
CREATE TABLE `0_hrm_pay_core_003_legacy_conversion_reconciliations` (
  `reconciliation_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `conversion_receipt_id` bigint unsigned NOT NULL,
  `source_kind` varchar(32) NOT NULL,
  `source_row_id` bigint unsigned NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `target_set_sha256` char(64) NOT NULL,
  `status_token` varchar(24) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `recovery_action` varchar(48) NOT NULL,
  `supersedes_reconciliation_id` bigint unsigned DEFAULT NULL,
  `reconciliation_sha256` char(64) NOT NULL,
  `reviewer_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`reconciliation_id`),
  UNIQUE KEY `uq_pc3_reconciliation_sha` (`reconciliation_sha256`),
  KEY `idx_pc3_reconciliation_receipt` (`conversion_receipt_id`,`created_at`),
  UNIQUE KEY `uq_pc3_reconciliation_supersedes` (`supersedes_reconciliation_id`),
  CONSTRAINT `fk_pc3_reconciliation_receipt` FOREIGN KEY (`conversion_receipt_id`) REFERENCES `0_hrm_pay_core_003_legacy_conversion_receipts` (`conversion_receipt_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc3_reconciliation_supersedes` FOREIGN KEY (`supersedes_reconciliation_id`) REFERENCES `0_hrm_pay_core_003_legacy_conversion_reconciliations` (`reconciliation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc3_rcn_u` BEFORE UPDATE ON `0_hrm_pay_core_003_legacy_conversion_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies update on hrm_pay_core_003_legacy_conversion_reconciliations';
CREATE TRIGGER `0_pc3_rcn_d` BEFORE DELETE ON `0_hrm_pay_core_003_legacy_conversion_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies delete on hrm_pay_core_003_legacy_conversion_reconciliations';

-- PAY-CORE-003 custody edge 1.0.562 --
CREATE TABLE `0_hrm_pay_core_003_compatibility_parity_evidence` (
  `parity_evidence_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `conversion_receipt_id` bigint unsigned NOT NULL,
  `source_kind` varchar(32) NOT NULL,
  `source_row_id` bigint unsigned NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `target_set_sha256` char(64) NOT NULL,
  `projection_sha256` char(64) NOT NULL,
  `status_token` varchar(16) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `verified_by` int unsigned NOT NULL,
  `verified_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `parity_sha256` char(64) NOT NULL,
  PRIMARY KEY (`parity_evidence_id`),
  UNIQUE KEY `uq_pc3_parity_sha` (`parity_sha256`),
  KEY `idx_pc3_parity_receipt` (`conversion_receipt_id`,`status_token`),
  CONSTRAINT `fk_pc3_parity_receipt` FOREIGN KEY (`conversion_receipt_id`) REFERENCES `0_hrm_pay_core_003_legacy_conversion_receipts` (`conversion_receipt_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc3_pry_u` BEFORE UPDATE ON `0_hrm_pay_core_003_compatibility_parity_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies update on hrm_pay_core_003_compatibility_parity_evidence';
CREATE TRIGGER `0_pc3_pry_d` BEFORE DELETE ON `0_hrm_pay_core_003_compatibility_parity_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-003 immutable custody denies delete on hrm_pay_core_003_compatibility_parity_evidence';

-- PAY-CORE-004 immutable execution-record custody (1.0.567-1.0.575); zero seeded business rows --
CREATE TABLE `0_hrm_pay_core_004_snapshots` (
  `snapshot_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `payroll_relationship_id` bigint unsigned NOT NULL,
  `assignment_id` bigint unsigned DEFAULT NULL,
  `calendar_period_id` bigint unsigned NOT NULL,
  `run_identity` varchar(128) NOT NULL,
  `legal_entity_id` bigint unsigned NOT NULL,
  `currency` char(3) NOT NULL,
  `approved_inputs_sha256` char(64) NOT NULL,
  `element_versions_sha256` char(64) NOT NULL,
  `eligibility_sha256` char(64) NOT NULL,
  `rule_artifacts_sha256` char(64) NOT NULL,
  `source_events_sha256` char(64) NOT NULL,
  `configuration_sha256` char(64) NOT NULL,
  `snapshot_payload_json` longtext NOT NULL,
  `snapshot_sha256` char(64) NOT NULL,
  `sealed_by` int unsigned NOT NULL,
  `sealed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`snapshot_id`),
  UNIQUE KEY `uq_pc4_snapshot_sha` (`snapshot_sha256`),
  UNIQUE KEY `uq_pc4_snapshot_run` (`payroll_relationship_id`,`calendar_period_id`,`run_identity`,`snapshot_sha256`),
  KEY `idx_pc4_snapshot_scope` (`payroll_relationship_id`,`calendar_period_id`),
  CONSTRAINT `fk_pc4_snapshot_relationship` FOREIGN KEY (`payroll_relationship_id`) REFERENCES `0_hrm_payroll_relationships` (`payroll_relationship_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc4_snapshot_period` FOREIGN KEY (`calendar_period_id`) REFERENCES `0_hrm_payroll_calendar_periods` (`calendar_period_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_004_results` (
  `result_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `snapshot_id` bigint unsigned NOT NULL,
  `snapshot_sha256` char(64) NOT NULL,
  `currency` char(3) NOT NULL,
  `gross_amount` decimal(24,8) NOT NULL,
  `deduction_amount` decimal(24,8) NOT NULL,
  `net_amount` decimal(24,8) NOT NULL,
  `line_set_sha256` char(64) NOT NULL,
  `trace_set_sha256` char(64) NOT NULL,
  `result_sha256` char(64) NOT NULL,
  `executor_id` int unsigned NOT NULL,
  `executed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`result_id`),
  UNIQUE KEY `uq_pc4_result_sha` (`result_sha256`),
  KEY `idx_pc4_result_snapshot` (`snapshot_id`),
  CONSTRAINT `fk_pc4_result_snapshot` FOREIGN KEY (`snapshot_id`) REFERENCES `0_hrm_pay_core_004_snapshots` (`snapshot_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_004_result_lines` (
  `result_line_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `result_id` bigint unsigned NOT NULL,
  `line_no` int unsigned NOT NULL,
  `element_version_id` bigint unsigned NOT NULL,
  `line_kind` varchar(32) NOT NULL,
  `currency` char(3) NOT NULL,
  `amount` decimal(24,8) NOT NULL,
  `quantity` decimal(24,8) NOT NULL,
  `rate` decimal(24,8) NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `line_sha256` char(64) NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`result_line_id`),
  UNIQUE KEY `uq_pc4_result_line_no` (`result_id`,`line_no`),
  UNIQUE KEY `uq_pc4_result_line_sha` (`result_id`,`line_sha256`),
  KEY `idx_pc4_result_line_element` (`element_version_id`),
  CONSTRAINT `fk_pc4_line_result` FOREIGN KEY (`result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc4_line_element` FOREIGN KEY (`element_version_id`) REFERENCES `0_hrm_pay_element_versions` (`element_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_004_traces` (
  `trace_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `result_id` bigint unsigned NOT NULL,
  `trace_seq` int unsigned NOT NULL,
  `trace_kind` varchar(64) NOT NULL,
  `artifact_sha256` char(64) NOT NULL,
  `input_sha256` char(64) NOT NULL,
  `output_sha256` char(64) NOT NULL,
  `value_mode` varchar(16) NOT NULL,
  `value_digest` char(64) DEFAULT NULL,
  `trace_sha256` char(64) NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`trace_id`),
  UNIQUE KEY `uq_pc4_trace_seq` (`result_id`,`trace_seq`),
  UNIQUE KEY `uq_pc4_trace_sha` (`result_id`,`trace_sha256`),
  CONSTRAINT `fk_pc4_trace_result` FOREIGN KEY (`result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc4_snap_u` BEFORE UPDATE ON `0_hrm_pay_core_004_snapshots` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies update on hrm_pay_core_004_snapshots';
CREATE TRIGGER `0_pc4_snap_d` BEFORE DELETE ON `0_hrm_pay_core_004_snapshots` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies delete on hrm_pay_core_004_snapshots';
CREATE TRIGGER `0_pc4_res_u` BEFORE UPDATE ON `0_hrm_pay_core_004_results` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies update on hrm_pay_core_004_results';
CREATE TRIGGER `0_pc4_res_d` BEFORE DELETE ON `0_hrm_pay_core_004_results` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies delete on hrm_pay_core_004_results';
CREATE TRIGGER `0_pc4_line_u` BEFORE UPDATE ON `0_hrm_pay_core_004_result_lines` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies update on hrm_pay_core_004_result_lines';
CREATE TRIGGER `0_pc4_line_d` BEFORE DELETE ON `0_hrm_pay_core_004_result_lines` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies delete on hrm_pay_core_004_result_lines';
CREATE TRIGGER `0_pc4_trace_u` BEFORE UPDATE ON `0_hrm_pay_core_004_traces` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies update on hrm_pay_core_004_traces';
CREATE TRIGGER `0_pc4_trace_d` BEFORE DELETE ON `0_hrm_pay_core_004_traces` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies delete on hrm_pay_core_004_traces';

CREATE TABLE `0_hrm_pay_core_004_integrity_evidence` (
  `integrity_evidence_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `result_id` bigint unsigned NOT NULL,
  `snapshot_sha256` char(64) NOT NULL,
  `result_sha256` char(64) NOT NULL,
  `line_set_sha256` char(64) NOT NULL,
  `trace_set_sha256` char(64) NOT NULL,
  `verification_status` varchar(16) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `integrity_sha256` char(64) NOT NULL,
  `verified_by` int unsigned NOT NULL,
  `verified_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`integrity_evidence_id`),
  UNIQUE KEY `uq_pc4_integrity_sha` (`integrity_sha256`),
  KEY `idx_pc4_integrity_result` (`result_id`,`verification_status`),
  CONSTRAINT `fk_pc4_integrity_result` FOREIGN KEY (`result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc4_integ_u` BEFORE UPDATE ON `0_hrm_pay_core_004_integrity_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies update on hrm_pay_core_004_integrity_evidence';
CREATE TRIGGER `0_pc4_integ_d` BEFORE DELETE ON `0_hrm_pay_core_004_integrity_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies delete on hrm_pay_core_004_integrity_evidence';

CREATE TABLE `0_hrm_pay_core_004_correction_lineage` (
  `lineage_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `predecessor_result_id` bigint unsigned NOT NULL,
  `successor_result_id` bigint unsigned NOT NULL,
  `lineage_kind` varchar(16) NOT NULL,
  `reason_code` varchar(64) NOT NULL,
  `approval_evidence_sha256` char(64) NOT NULL,
  `lineage_sha256` char(64) NOT NULL,
  `checker_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`lineage_id`),
  UNIQUE KEY `uq_pc4_lineage_successor` (`successor_result_id`),
  UNIQUE KEY `uq_pc4_lineage_sha` (`lineage_sha256`),
  KEY `idx_pc4_lineage_predecessor` (`predecessor_result_id`),
  CONSTRAINT `fk_pc4_lineage_predecessor` FOREIGN KEY (`predecessor_result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc4_lineage_successor` FOREIGN KEY (`successor_result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc4_lin_u` BEFORE UPDATE ON `0_hrm_pay_core_004_correction_lineage` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies update on hrm_pay_core_004_correction_lineage';
CREATE TRIGGER `0_pc4_lin_d` BEFORE DELETE ON `0_hrm_pay_core_004_correction_lineage` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies delete on hrm_pay_core_004_correction_lineage';

CREATE TABLE `0_hrm_pay_core_004_legacy_provenance_gaps` (
  `legacy_provenance_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `legacy_source_kind` varchar(32) NOT NULL,
  `legacy_source_id` bigint unsigned NOT NULL,
  `legacy_source_sha256` char(64) NOT NULL,
  `provenance_state` varchar(16) NOT NULL,
  `gap_codes` varchar(1024) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `provenance_sha256` char(64) NOT NULL,
  `recorded_by` int unsigned NOT NULL,
  `recorded_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`legacy_provenance_id`),
  UNIQUE KEY `uq_pc4_legacy_provenance_sha` (`provenance_sha256`),
  UNIQUE KEY `uq_pc4_legacy_source_state` (`legacy_source_kind`,`legacy_source_id`,`legacy_source_sha256`,`provenance_state`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc4_lprov_u` BEFORE UPDATE ON `0_hrm_pay_core_004_legacy_provenance_gaps` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies update on hrm_pay_core_004_legacy_provenance_gaps';
CREATE TRIGGER `0_pc4_lprov_d` BEFORE DELETE ON `0_hrm_pay_core_004_legacy_provenance_gaps` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies delete on hrm_pay_core_004_legacy_provenance_gaps';

CREATE TABLE `0_hrm_pay_core_004_recovery_evidence` (
  `recovery_evidence_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `result_id` bigint unsigned NOT NULL,
  `integrity_evidence_id` bigint unsigned NOT NULL,
  `recovery_state` varchar(24) NOT NULL,
  `action_token` varchar(64) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `recovery_sha256` char(64) NOT NULL,
  `reviewer_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`recovery_evidence_id`),
  UNIQUE KEY `uq_pc4_recovery_sha` (`recovery_sha256`),
  KEY `idx_pc4_recovery_result` (`result_id`,`created_at`),
  CONSTRAINT `fk_pc4_recovery_result` FOREIGN KEY (`result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc4_recovery_integrity` FOREIGN KEY (`integrity_evidence_id`) REFERENCES `0_hrm_pay_core_004_integrity_evidence` (`integrity_evidence_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_004_archive_evidence` (
  `archive_evidence_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `result_id` bigint unsigned NOT NULL,
  `integrity_evidence_id` bigint unsigned NOT NULL,
  `archive_state` varchar(24) NOT NULL,
  `archive_locator_sha256` char(64) NOT NULL,
  `archive_payload_sha256` char(64) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `archive_sha256` char(64) NOT NULL,
  `reviewer_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`archive_evidence_id`),
  UNIQUE KEY `uq_pc4_archive_sha` (`archive_sha256`),
  KEY `idx_pc4_archive_result` (`result_id`,`created_at`),
  CONSTRAINT `fk_pc4_archive_result` FOREIGN KEY (`result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc4_archive_integrity` FOREIGN KEY (`integrity_evidence_id`) REFERENCES `0_hrm_pay_core_004_integrity_evidence` (`integrity_evidence_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc4_recv_u` BEFORE UPDATE ON `0_hrm_pay_core_004_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies update on hrm_pay_core_004_recovery_evidence';
CREATE TRIGGER `0_pc4_recv_d` BEFORE DELETE ON `0_hrm_pay_core_004_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies delete on hrm_pay_core_004_recovery_evidence';
CREATE TRIGGER `0_pc4_arch_u` BEFORE UPDATE ON `0_hrm_pay_core_004_archive_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies update on hrm_pay_core_004_archive_evidence';
CREATE TRIGGER `0_pc4_arch_d` BEFORE DELETE ON `0_hrm_pay_core_004_archive_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-004 immutable custody denies delete on hrm_pay_core_004_archive_evidence';

-- PAY-CORE-007 retro/correction append-only custody --
CREATE TABLE `0_hrm_pay_retro_events` (
  `retro_event_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `legal_entity_id` bigint unsigned NOT NULL,
  `payroll_relationship_id` bigint unsigned NOT NULL,
  `worker_id` bigint unsigned DEFAULT NULL,
  `person_id` bigint unsigned DEFAULT NULL,
  `assignment_id` bigint unsigned DEFAULT NULL,
  `source_family` varchar(64) NOT NULL,
  `source_system` varchar(64) NOT NULL,
  `source_type` varchar(64) NOT NULL,
  `source_key` varchar(160) NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date DEFAULT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `event_sha256` char(64) NOT NULL,
  `recorded_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`retro_event_id`),
  UNIQUE KEY `uq_pc7_event_sha` (`event_sha256`),
  UNIQUE KEY `uq_pc7_event_source` (`payroll_relationship_id`,`source_family`,`source_system`,`source_key`),
  KEY `idx_pc7_event_effective` (`payroll_relationship_id`,`effective_from`,`effective_to`),
  CONSTRAINT `fk_pc7_event_relationship` FOREIGN KEY (`payroll_relationship_id`) REFERENCES `0_hrm_payroll_relationships` (`payroll_relationship_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_affected_results` (
  `affected_result_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `retro_event_id` bigint unsigned NOT NULL,
  `original_result_id` bigint unsigned NOT NULL,
  `original_result_sha256` char(64) NOT NULL,
  `original_snapshot_sha256` char(64) NOT NULL,
  `calendar_period_id` bigint unsigned NOT NULL,
  `period_start` date NOT NULL,
  `period_end` date NOT NULL,
  `discovery_sha256` char(64) NOT NULL,
  `discovered_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`affected_result_id`),
  UNIQUE KEY `uq_pc7_affected_event_result` (`retro_event_id`,`original_result_id`),
  UNIQUE KEY `uq_pc7_discovery_sha` (`discovery_sha256`),
  CONSTRAINT `fk_pc7_affected_event` FOREIGN KEY (`retro_event_id`) REFERENCES `0_hrm_pay_retro_events` (`retro_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_affected_result` FOREIGN KEY (`original_result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_contexts` (
  `context_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `affected_result_id` bigint unsigned NOT NULL,
  `original_result_id` bigint unsigned NOT NULL,
  `original_result_sha256` char(64) NOT NULL,
  `original_snapshot_sha256` char(64) NOT NULL,
  `approved_inputs_sha256` char(64) NOT NULL,
  `element_versions_sha256` char(64) NOT NULL,
  `eligibility_sha256` char(64) NOT NULL,
  `rule_artifacts_sha256` char(64) NOT NULL,
  `jurisdiction_resolution_sha256` char(64) NOT NULL,
  `source_events_sha256` char(64) NOT NULL,
  `configuration_sha256` char(64) NOT NULL,
  `recompute_snapshot_sha256` char(64) DEFAULT NULL,
  `context_payload_json` longtext NOT NULL,
  `provenance_state` varchar(16) NOT NULL,
  `gap_codes_json` text NOT NULL,
  `context_sha256` char(64) NOT NULL,
  `recorded_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`context_id`),
  UNIQUE KEY `uq_pc7_context_sha` (`context_sha256`),
  UNIQUE KEY `uq_pc7_context_affected` (`affected_result_id`,`context_sha256`),
  CONSTRAINT `fk_pc7_context_affected` FOREIGN KEY (`affected_result_id`) REFERENCES `0_hrm_pay_retro_affected_results` (`affected_result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_context_result` FOREIGN KEY (`original_result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_deltas` (
  `delta_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `affected_result_id` bigint unsigned NOT NULL,
  `context_id` bigint unsigned NOT NULL,
  `delta_key` varchar(128) NOT NULL,
  `element_version_id` bigint unsigned NOT NULL,
  `line_kind` varchar(32) NOT NULL,
  `currency` char(3) NOT NULL,
  `original_amount` decimal(30,8) NOT NULL,
  `recomputed_amount` decimal(30,8) NOT NULL,
  `delta_amount` decimal(30,8) NOT NULL,
  `delta_sha256` char(64) NOT NULL,
  `computed_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`delta_id`),
  UNIQUE KEY `uq_pc7_delta_sha` (`delta_sha256`),
  UNIQUE KEY `uq_pc7_delta_context_key` (`context_id`,`delta_key`),
  CONSTRAINT `fk_pc7_delta_affected` FOREIGN KEY (`affected_result_id`) REFERENCES `0_hrm_pay_retro_affected_results` (`affected_result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_delta_context` FOREIGN KEY (`context_id`) REFERENCES `0_hrm_pay_retro_contexts` (`context_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_arrears` (
  `arrears_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `affected_result_id` bigint unsigned NOT NULL,
  `legal_entity_id` bigint unsigned NOT NULL,
  `payroll_relationship_id` bigint unsigned NOT NULL,
  `currency` char(3) NOT NULL,
  `direction` varchar(32) NOT NULL,
  `originating_delta_set_sha256` char(64) NOT NULL,
  `policy_evidence_sha256` char(64) NOT NULL,
  `initial_amount` decimal(30,8) NOT NULL,
  `arrears_sha256` char(64) NOT NULL,
  `opened_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`arrears_id`),
  UNIQUE KEY `uq_pc7_arrears_sha` (`arrears_sha256`),
  KEY `idx_pc7_arrears_scope` (`payroll_relationship_id`,`currency`),
  CONSTRAINT `fk_pc7_arrears_affected` FOREIGN KEY (`affected_result_id`) REFERENCES `0_hrm_pay_retro_affected_results` (`affected_result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_arrears_movements` (
  `arrears_movement_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `arrears_id` bigint unsigned NOT NULL,
  `movement_kind` varchar(32) NOT NULL,
  `amount` decimal(30,8) NOT NULL,
  `remaining_amount` decimal(30,8) NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `policy_evidence_sha256` char(64) NOT NULL,
  `movement_sha256` char(64) NOT NULL,
  `executed_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`arrears_movement_id`),
  UNIQUE KEY `uq_pc7_arrears_movement_sha` (`movement_sha256`),
  CONSTRAINT `fk_pc7_arrears_movement` FOREIGN KEY (`arrears_id`) REFERENCES `0_hrm_pay_retro_arrears` (`arrears_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_plans` (
  `retro_plan_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `affected_result_id` bigint unsigned NOT NULL,
  `context_id` bigint unsigned NOT NULL,
  `plan_type` varchar(16) NOT NULL,
  `idempotency_key` varchar(128) NOT NULL,
  `reason_code` varchar(64) NOT NULL,
  `reason_evidence_sha256` char(64) NOT NULL,
  `historical_plan_sha256` char(64) NOT NULL,
  `delta_set_sha256` char(64) NOT NULL,
  `bring_forward_date` date DEFAULT NULL,
  `target_calendar_period_id` bigint unsigned DEFAULT NULL,
  `predecessor_result_sha256` char(64) DEFAULT NULL,
  `plan_sha256` char(64) NOT NULL,
  `maker_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`retro_plan_id`),
  UNIQUE KEY `uq_pc7_plan_sha` (`plan_sha256`),
  UNIQUE KEY `uq_pc7_plan_idem` (`affected_result_id`,`idempotency_key`),
  CONSTRAINT `fk_pc7_plan_affected` FOREIGN KEY (`affected_result_id`) REFERENCES `0_hrm_pay_retro_affected_results` (`affected_result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_plan_context` FOREIGN KEY (`context_id`) REFERENCES `0_hrm_pay_retro_contexts` (`context_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_approvals` (
  `approval_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `retro_plan_id` bigint unsigned NOT NULL,
  `plan_sha256` char(64) NOT NULL,
  `approval_evidence_sha256` char(64) NOT NULL,
  `approval_sha256` char(64) NOT NULL,
  `checker_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`approval_id`),
  UNIQUE KEY `uq_pc7_approval_plan` (`retro_plan_id`),
  UNIQUE KEY `uq_pc7_approval_sha` (`approval_sha256`),
  CONSTRAINT `fk_pc7_approval_plan` FOREIGN KEY (`retro_plan_id`) REFERENCES `0_hrm_pay_retro_plans` (`retro_plan_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_executions` (
  `execution_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `retro_plan_id` bigint unsigned NOT NULL,
  `approval_id` bigint unsigned NOT NULL,
  `original_result_id` bigint unsigned NOT NULL,
  `successor_snapshot_id` bigint unsigned NOT NULL,
  `successor_result_id` bigint unsigned NOT NULL,
  `execution_kind` varchar(16) NOT NULL,
  `successor_result_sha256` char(64) NOT NULL,
  `delta_set_sha256` char(64) NOT NULL,
  `balance_movement_set_sha256` char(64) DEFAULT NULL,
  `core004_lineage_id` bigint unsigned NOT NULL,
  `execution_sha256` char(64) NOT NULL,
  `executor_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`execution_id`),
  UNIQUE KEY `uq_pc7_execution_plan` (`retro_plan_id`),
  UNIQUE KEY `uq_pc7_execution_successor` (`successor_result_id`),
  UNIQUE KEY `uq_pc7_execution_sha` (`execution_sha256`),
  UNIQUE KEY `uq_pc7_execution_original_kind` (`original_result_id`,`execution_kind`),
  CONSTRAINT `fk_pc7_execution_plan` FOREIGN KEY (`retro_plan_id`) REFERENCES `0_hrm_pay_retro_plans` (`retro_plan_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_execution_approval` FOREIGN KEY (`approval_id`) REFERENCES `0_hrm_pay_retro_approvals` (`approval_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_execution_original` FOREIGN KEY (`original_result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_execution_successor` FOREIGN KEY (`successor_result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_execution_snapshot` FOREIGN KEY (`successor_snapshot_id`) REFERENCES `0_hrm_pay_core_004_snapshots` (`snapshot_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_execution_lineage` FOREIGN KEY (`core004_lineage_id`) REFERENCES `0_hrm_pay_core_004_correction_lineage` (`lineage_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_downstream_obligations` (
  `obligation_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `execution_id` bigint unsigned NOT NULL,
  `domain` varchar(16) NOT NULL,
  `obligation_kind` varchar(48) NOT NULL,
  `original_evidence_sha256` char(64) NOT NULL,
  `predecessor_obligation_id` bigint unsigned DEFAULT NULL,
  `obligation_state` varchar(24) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `obligation_sha256` char(64) NOT NULL,
  `recorded_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`obligation_id`),
  UNIQUE KEY `uq_pc7_obligation_sha` (`obligation_sha256`),
  UNIQUE KEY `uq_pc7_obligation_exec_domain` (`execution_id`,`domain`,`obligation_kind`,`original_evidence_sha256`),
  CONSTRAINT `fk_pc7_obligation_execution` FOREIGN KEY (`execution_id`) REFERENCES `0_hrm_pay_retro_executions` (`execution_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc7_obligation_predecessor` FOREIGN KEY (`predecessor_obligation_id`) REFERENCES `0_hrm_pay_retro_downstream_obligations` (`obligation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_reconciliations` (
  `reconciliation_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `execution_id` bigint unsigned NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `expected_delta_amount` decimal(30,8) NOT NULL,
  `actual_delta_amount` decimal(30,8) NOT NULL,
  `difference_amount` decimal(30,8) NOT NULL,
  `reconciliation_state` varchar(24) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `reconciliation_sha256` char(64) NOT NULL,
  `reviewed_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`reconciliation_id`),
  UNIQUE KEY `uq_pc7_reconciliation_sha` (`reconciliation_sha256`),
  CONSTRAINT `fk_pc7_recon_execution` FOREIGN KEY (`execution_id`) REFERENCES `0_hrm_pay_retro_executions` (`execution_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_retro_recovery_evidence` (
  `recovery_evidence_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `reconciliation_id` bigint unsigned NOT NULL,
  `action_token` varchar(64) NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `recovery_sha256` char(64) NOT NULL,
  `executed_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`recovery_evidence_id`),
  UNIQUE KEY `uq_pc7_recovery_sha` (`recovery_sha256`),
  CONSTRAINT `fk_pc7_recovery_recon` FOREIGN KEY (`reconciliation_id`) REFERENCES `0_hrm_pay_retro_reconciliations` (`reconciliation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TRIGGER `0_pc7_evt_u` BEFORE UPDATE ON `0_hrm_pay_retro_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_events';
CREATE TRIGGER `0_pc7_evt_d` BEFORE DELETE ON `0_hrm_pay_retro_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_events';
CREATE TRIGGER `0_pc7_aff_u` BEFORE UPDATE ON `0_hrm_pay_retro_affected_results` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_affected_results';
CREATE TRIGGER `0_pc7_aff_d` BEFORE DELETE ON `0_hrm_pay_retro_affected_results` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_affected_results';
CREATE TRIGGER `0_pc7_ctx_u` BEFORE UPDATE ON `0_hrm_pay_retro_contexts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_contexts';
CREATE TRIGGER `0_pc7_ctx_d` BEFORE DELETE ON `0_hrm_pay_retro_contexts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_contexts';
CREATE TRIGGER `0_pc7_del_u` BEFORE UPDATE ON `0_hrm_pay_retro_deltas` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_deltas';
CREATE TRIGGER `0_pc7_del_d` BEFORE DELETE ON `0_hrm_pay_retro_deltas` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_deltas';
CREATE TRIGGER `0_pc7_arr_u` BEFORE UPDATE ON `0_hrm_pay_retro_arrears` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_arrears';
CREATE TRIGGER `0_pc7_arr_d` BEFORE DELETE ON `0_hrm_pay_retro_arrears` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_arrears';
CREATE TRIGGER `0_pc7_arm_u` BEFORE UPDATE ON `0_hrm_pay_retro_arrears_movements` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_arrears_movements';
CREATE TRIGGER `0_pc7_arm_d` BEFORE DELETE ON `0_hrm_pay_retro_arrears_movements` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_arrears_movements';
CREATE TRIGGER `0_pc7_pln_u` BEFORE UPDATE ON `0_hrm_pay_retro_plans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_plans';
CREATE TRIGGER `0_pc7_pln_d` BEFORE DELETE ON `0_hrm_pay_retro_plans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_plans';
CREATE TRIGGER `0_pc7_app_u` BEFORE UPDATE ON `0_hrm_pay_retro_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_approvals';
CREATE TRIGGER `0_pc7_app_d` BEFORE DELETE ON `0_hrm_pay_retro_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_approvals';
CREATE TRIGGER `0_pc7_exe_u` BEFORE UPDATE ON `0_hrm_pay_retro_executions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_executions';
CREATE TRIGGER `0_pc7_exe_d` BEFORE DELETE ON `0_hrm_pay_retro_executions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_executions';
CREATE TRIGGER `0_pc7_obl_u` BEFORE UPDATE ON `0_hrm_pay_retro_downstream_obligations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_downstream_obligations';
CREATE TRIGGER `0_pc7_obl_d` BEFORE DELETE ON `0_hrm_pay_retro_downstream_obligations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_downstream_obligations';
CREATE TRIGGER `0_pc7_rec_u` BEFORE UPDATE ON `0_hrm_pay_retro_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_reconciliations';
CREATE TRIGGER `0_pc7_rec_d` BEFORE DELETE ON `0_hrm_pay_retro_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_reconciliations';
CREATE TRIGGER `0_pc7_rcv_u` BEFORE UPDATE ON `0_hrm_pay_retro_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies update on hrm_pay_retro_recovery_evidence';
CREATE TRIGGER `0_pc7_rcv_d` BEFORE DELETE ON `0_hrm_pay_retro_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-007 immutable custody denies delete on hrm_pay_retro_recovery_evidence';


-- PAY-CORE-010 approval and legacy projection cutover custody
CREATE TABLE `0_hrm_pay_core_010_approval_intents` (
  `approval_intent_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `payroll_period_id` int unsigned NOT NULL,
  `calendar_period_id` bigint unsigned NOT NULL,
  `payroll_group_id` bigint unsigned NOT NULL,
  `group_version_id` bigint unsigned NOT NULL,
  `legal_entity_id` int unsigned NOT NULL,
  `result_set_sha256` char(64) NOT NULL,
  `result_count` int unsigned NOT NULL,
  `gross_amount` decimal(20,6) NOT NULL,
  `deduction_amount` decimal(20,6) NOT NULL,
  `net_amount` decimal(20,6) NOT NULL,
  `projection_contract_version` varchar(48) NOT NULL,
  `projection_set_sha256` char(64) NOT NULL,
  `cutover_transition_sha256` char(64) NOT NULL,
  `command_key` varchar(128) NOT NULL,
  `command_sha256` char(64) NOT NULL,
  `maker_id` int unsigned NOT NULL,
  `intent_sha256` char(64) NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`approval_intent_id`),
  UNIQUE KEY `uq_pc10_intent_sha` (`intent_sha256`),
  UNIQUE KEY `uq_pc10_intent_cmd` (`payroll_group_id`,`command_key`),
  KEY `ix_pc10_intent_period` (`payroll_period_id`,`result_set_sha256`),
  KEY `ix_pc10_intent_scope` (`legal_entity_id`,`payroll_group_id`,`calendar_period_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_010_approvals` (
  `approval_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `approval_intent_id` bigint unsigned NOT NULL,
  `payroll_period_id` int unsigned NOT NULL,
  `result_set_sha256` char(64) NOT NULL,
  `projection_set_sha256` char(64) NOT NULL,
  `intent_sha256` char(64) NOT NULL,
  `approval_draft_id` int unsigned NOT NULL,
  `decision_token` varchar(24) NOT NULL,
  `approver_id` int unsigned NOT NULL,
  `approval_sha256` char(64) NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`approval_id`),
  UNIQUE KEY `uq_pc10_approval_sha` (`approval_sha256`),
  UNIQUE KEY `uq_pc10_approval_draft` (`approval_draft_id`),
  KEY `ix_pc10_approval_period` (`payroll_period_id`,`result_set_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_010_projections` (
  `projection_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `payroll_period_id` int unsigned NOT NULL,
  `calendar_period_id` bigint unsigned NOT NULL,
  `payroll_group_id` bigint unsigned NOT NULL,
  `group_version_id` bigint unsigned NOT NULL,
  `legal_entity_id` int unsigned NOT NULL,
  `payroll_relationship_id` bigint unsigned NOT NULL,
  `assignment_id` bigint unsigned NOT NULL,
  `employee_id_sha256` char(64) NOT NULL,
  `result_id` bigint unsigned NOT NULL,
  `result_sha256` char(64) NOT NULL,
  `projection_contract_version` varchar(48) NOT NULL,
  `legacy_payslip_id` int unsigned DEFAULT NULL,
  `header_sha256` char(64) NOT NULL,
  `detail_set_sha256` char(64) NOT NULL,
  `command_key` varchar(128) NOT NULL,
  `command_sha256` char(64) NOT NULL,
  `projection_sha256` char(64) NOT NULL,
  `projected_by` int unsigned NOT NULL,
  `projected_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`projection_id`),
  UNIQUE KEY `uq_pc10_projection_sha` (`projection_sha256`),
  UNIQUE KEY `uq_pc10_projection_cmd` (`payroll_period_id`,`command_key`,`result_id`),
  UNIQUE KEY `uq_pc10_projection_result` (`result_id`,`projection_contract_version`),
  KEY `ix_pc10_projection_period` (`payroll_period_id`,`result_id`),
  KEY `ix_pc10_projection_scope` (`legal_entity_id`,`payroll_group_id`,`payroll_relationship_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_010_parity_evidence` (
  `parity_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `payroll_period_id` int unsigned NOT NULL,
  `payroll_group_id` bigint unsigned NOT NULL,
  `group_version_id` bigint unsigned NOT NULL,
  `legal_entity_id` int unsigned NOT NULL,
  `result_set_sha256` char(64) NOT NULL,
  `candidate_projection_set_sha256` char(64) NOT NULL,
  `legacy_projection_set_sha256` char(64) NOT NULL,
  `parity_status` varchar(16) NOT NULL,
  `mismatch_count` int unsigned NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `parity_sha256` char(64) NOT NULL,
  `reviewer_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`parity_id`),
  UNIQUE KEY `uq_pc10_parity_sha` (`parity_sha256`),
  KEY `ix_pc10_parity_scope` (`payroll_group_id`,`payroll_period_id`,`parity_status`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_010_cutover_transitions` (
  `transition_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `payroll_group_id` bigint unsigned NOT NULL,
  `legal_entity_id` int unsigned NOT NULL,
  `sequence_no` bigint unsigned NOT NULL,
  `from_state` varchar(24) NOT NULL,
  `to_state` varchar(24) NOT NULL,
  `expected_sequence_no` bigint unsigned NOT NULL,
  `result_contract_version` varchar(32) NOT NULL,
  `parity_id` bigint unsigned DEFAULT NULL,
  `command_key` varchar(128) NOT NULL,
  `command_sha256` char(64) NOT NULL,
  `predecessor_transition_sha256` char(64) DEFAULT NULL,
  `transition_sha256` char(64) NOT NULL,
  `actor_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`transition_id`),
  UNIQUE KEY `uq_pc10_transition_sha` (`transition_sha256`),
  UNIQUE KEY `uq_pc10_transition_seq` (`payroll_group_id`,`sequence_no`),
  UNIQUE KEY `uq_pc10_transition_cmd` (`payroll_group_id`,`command_key`),
  KEY `ix_pc10_transition_scope` (`legal_entity_id`,`payroll_group_id`,`transition_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_010_recovery_evidence` (
  `recovery_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `payroll_group_id` bigint unsigned NOT NULL,
  `legal_entity_id` int unsigned NOT NULL,
  `payroll_period_id` int unsigned DEFAULT NULL,
  `transition_id` bigint unsigned DEFAULT NULL,
  `recovery_action` varchar(64) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `recovery_sha256` char(64) NOT NULL,
  `reviewer_id` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`recovery_id`),
  UNIQUE KEY `uq_pc10_recovery_sha` (`recovery_sha256`),
  KEY `ix_pc10_recovery_scope` (`payroll_group_id`,`payroll_period_id`,`recovery_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_core_010_usage_events` (
  `usage_event_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `payroll_group_id` bigint unsigned NOT NULL,
  `legal_entity_id` int unsigned NOT NULL,
  `payroll_period_id` int unsigned DEFAULT NULL,
  `consumer_token` varchar(64) NOT NULL,
  `authority_mode` varchar(24) NOT NULL,
  `source_token` varchar(48) NOT NULL,
  `event_sha256` char(64) NOT NULL,
  `recorded_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`usage_event_id`),
  UNIQUE KEY `uq_pc10_usage_sha` (`event_sha256`),
  KEY `ix_pc10_usage_scope` (`payroll_group_id`,`payroll_period_id`,`consumer_token`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc10_int_u` BEFORE UPDATE ON `0_hrm_pay_core_010_approval_intents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies update on hrm_pay_core_010_approval_intents';
CREATE TRIGGER `0_pc10_int_d` BEFORE DELETE ON `0_hrm_pay_core_010_approval_intents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies delete on hrm_pay_core_010_approval_intents';
CREATE TRIGGER `0_pc10_app_u` BEFORE UPDATE ON `0_hrm_pay_core_010_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies update on hrm_pay_core_010_approvals';
CREATE TRIGGER `0_pc10_app_d` BEFORE DELETE ON `0_hrm_pay_core_010_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies delete on hrm_pay_core_010_approvals';
CREATE TRIGGER `0_pc10_prj_u` BEFORE UPDATE ON `0_hrm_pay_core_010_projections` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies update on hrm_pay_core_010_projections';
CREATE TRIGGER `0_pc10_prj_d` BEFORE DELETE ON `0_hrm_pay_core_010_projections` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies delete on hrm_pay_core_010_projections';
CREATE TRIGGER `0_pc10_par_u` BEFORE UPDATE ON `0_hrm_pay_core_010_parity_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies update on hrm_pay_core_010_parity_evidence';
CREATE TRIGGER `0_pc10_par_d` BEFORE DELETE ON `0_hrm_pay_core_010_parity_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies delete on hrm_pay_core_010_parity_evidence';
CREATE TRIGGER `0_pc10_trs_u` BEFORE UPDATE ON `0_hrm_pay_core_010_cutover_transitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies update on hrm_pay_core_010_cutover_transitions';
CREATE TRIGGER `0_pc10_trs_d` BEFORE DELETE ON `0_hrm_pay_core_010_cutover_transitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies delete on hrm_pay_core_010_cutover_transitions';
CREATE TRIGGER `0_pc10_rcv_u` BEFORE UPDATE ON `0_hrm_pay_core_010_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies update on hrm_pay_core_010_recovery_evidence';
CREATE TRIGGER `0_pc10_rcv_d` BEFORE DELETE ON `0_hrm_pay_core_010_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies delete on hrm_pay_core_010_recovery_evidence';
CREATE TRIGGER `0_pc10_use_u` BEFORE UPDATE ON `0_hrm_pay_core_010_usage_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies update on hrm_pay_core_010_usage_events';
CREATE TRIGGER `0_pc10_use_d` BEFORE DELETE ON `0_hrm_pay_core_010_usage_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-010 immutable custody denies delete on hrm_pay_core_010_usage_events';

-- PAY-CTRY-001 constrained country-pack trust schema (source head 1.0.776)
-- PAY-CTRY-001 GROUP raw
CREATE TABLE IF NOT EXISTS `0_pay_ctry_raw_blobs` (
  `raw_blob_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `raw_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `byte_length` bigint(20) unsigned NOT NULL,
  `media_type` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `content` longblob NOT NULL,
  `received_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`raw_blob_id`),
  UNIQUE KEY `uq_pctry_rb_sha` (`raw_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_rb_u` BEFORE UPDATE ON `0_pay_ctry_raw_blobs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_raw_blobs row cannot be updated';
CREATE TRIGGER `0_ct1_rb_d` BEFORE DELETE ON `0_pay_ctry_raw_blobs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_raw_blobs row cannot be deleted';
-- PAY-CTRY-001 END GROUP raw

-- PAY-CTRY-001 GROUP identity
CREATE TABLE IF NOT EXISTS `0_pay_ctry_packs` (
  `pack_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `pack_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`pack_id`),
  UNIQUE KEY `uq_pctry_pack_code` (`pack_code`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_pk_u` BEFORE UPDATE ON `0_pay_ctry_packs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_packs row cannot be updated';
CREATE TRIGGER `0_ct1_pk_d` BEFORE DELETE ON `0_pay_ctry_packs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_packs row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_pack_versions` (
  `pack_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `pack_id` bigint(20) unsigned NOT NULL,
  `version` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `manifest_schema_version` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `raw_blob_id` bigint(20) unsigned NOT NULL,
  `manifest_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `publisher_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `signer_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `key_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `signed_at` datetime NOT NULL,
  `capability_registry_version` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `capabilities_json` text NOT NULL,
  `host_min_version` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `host_max_version` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `registered_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`pack_version_id`),
  UNIQUE KEY `uq_pctry_pv_identity` (`pack_id`,`version`),
  UNIQUE KEY `uq_pctry_pv_semantic` (`pack_id`,`version`,`semantic_root`),
  KEY `ix_pctry_pv_raw` (`raw_blob_id`),
  CONSTRAINT `fk_pctry_pv_pack` FOREIGN KEY (`pack_id`) REFERENCES `0_pay_ctry_packs` (`pack_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pctry_pv_raw` FOREIGN KEY (`raw_blob_id`) REFERENCES `0_pay_ctry_raw_blobs` (`raw_blob_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_pv_u` BEFORE UPDATE ON `0_pay_ctry_pack_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_pack_versions row cannot be updated';
CREATE TRIGGER `0_ct1_pv_d` BEFORE DELETE ON `0_pay_ctry_pack_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_pack_versions row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_artifacts` (
  `artifact_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `ordinal_no` smallint(5) unsigned NOT NULL,
  `normalized_path` varchar(255) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `artifact_type` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `media_type` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `byte_length` bigint(20) unsigned NOT NULL,
  `sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `is_evidence` tinyint(1) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`artifact_id`),
  UNIQUE KEY `uq_pctry_art_path` (`pack_version_id`,`normalized_path`),
  UNIQUE KEY `uq_pctry_art_ord` (`pack_version_id`,`ordinal_no`),
  KEY `ix_pctry_art_sha` (`sha256`),
  CONSTRAINT `fk_pctry_art_pv` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_ar_u` BEFORE UPDATE ON `0_pay_ctry_artifacts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_artifacts row cannot be updated';
CREATE TRIGGER `0_ct1_ar_d` BEFORE DELETE ON `0_pay_ctry_artifacts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_artifacts row cannot be deleted';
-- PAY-CTRY-001 END GROUP identity

-- PAY-CTRY-001 GROUP publisher
CREATE TABLE IF NOT EXISTS `0_pay_ctry_publishers` (
  `publisher_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `publisher_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `display_name` varchar(160) NOT NULL,
  `valid_from` datetime NOT NULL,
  `valid_to` datetime NULL,
  `identity_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`publisher_id`),
  UNIQUE KEY `uq_pctry_pub_code` (`publisher_code`),
  UNIQUE KEY `uq_pctry_pub_sha` (`identity_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_pu_u` BEFORE UPDATE ON `0_pay_ctry_publishers` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_publishers row cannot be updated';
CREATE TRIGGER `0_ct1_pu_d` BEFORE DELETE ON `0_pay_ctry_publishers` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_publishers row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_publisher_revocations` (
  `publisher_revocation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `publisher_id` bigint(20) unsigned NOT NULL,
  `effective_at` datetime NOT NULL,
  `reason_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revocation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revoked_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`publisher_revocation_id`),
  UNIQUE KEY `uq_pctry_pub_rev_pub` (`publisher_id`),
  UNIQUE KEY `uq_pctry_pub_rev_sha` (`revocation_sha256`),
  CONSTRAINT `fk_pctry_pub_rev_pub` FOREIGN KEY (`publisher_id`) REFERENCES `0_pay_ctry_publishers` (`publisher_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_pr_u` BEFORE UPDATE ON `0_pay_ctry_publisher_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_publisher_revocations row cannot be updated';
CREATE TRIGGER `0_ct1_pr_d` BEFORE DELETE ON `0_pay_ctry_publisher_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_publisher_revocations row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_signers` (
  `signer_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `publisher_id` bigint(20) unsigned NOT NULL,
  `signer_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `display_name` varchar(160) NOT NULL,
  `identity_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`signer_id`),
  UNIQUE KEY `uq_pctry_signer_code` (`signer_code`),
  UNIQUE KEY `uq_pctry_signer_sha` (`identity_sha256`),
  KEY `ix_pctry_signer_pub` (`publisher_id`),
  CONSTRAINT `fk_pctry_signer_pub` FOREIGN KEY (`publisher_id`) REFERENCES `0_pay_ctry_publishers` (`publisher_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_si_u` BEFORE UPDATE ON `0_pay_ctry_signers` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_signers row cannot be updated';
CREATE TRIGGER `0_ct1_si_d` BEFORE DELETE ON `0_pay_ctry_signers` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_signers row cannot be deleted';
-- PAY-CTRY-001 END GROUP publisher

-- PAY-CTRY-001 GROUP trust
CREATE TABLE IF NOT EXISTS `0_pay_ctry_trust_keys` (
  `trust_key_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `signer_id` bigint(20) unsigned NOT NULL,
  `key_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `algorithm` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `public_key_pem` text NOT NULL,
  `public_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `valid_from` datetime NOT NULL,
  `valid_to` datetime NULL,
  `trusted_at` datetime NOT NULL,
  `key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `imported_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`trust_key_id`),
  UNIQUE KEY `uq_pctry_key_id` (`key_id`),
  UNIQUE KEY `uq_pctry_key_material` (`public_key_sha256`),
  UNIQUE KEY `uq_pctry_key_sha` (`key_sha256`),
  KEY `ix_pctry_key_signer` (`signer_id`),
  CONSTRAINT `fk_pctry_key_signer` FOREIGN KEY (`signer_id`) REFERENCES `0_pay_ctry_signers` (`signer_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_tk_u` BEFORE UPDATE ON `0_pay_ctry_trust_keys` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_trust_keys row cannot be updated';
CREATE TRIGGER `0_ct1_tk_d` BEFORE DELETE ON `0_pay_ctry_trust_keys` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_trust_keys row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_trust_key_revocations` (
  `key_revocation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `trust_key_id` bigint(20) unsigned NOT NULL,
  `effective_at` datetime NOT NULL,
  `reason_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `compromised` tinyint(1) unsigned NOT NULL,
  `revocation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revoked_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`key_revocation_id`),
  UNIQUE KEY `uq_pctry_key_rev_key` (`trust_key_id`),
  UNIQUE KEY `uq_pctry_key_rev_sha` (`revocation_sha256`),
  CONSTRAINT `fk_pctry_key_rev_key` FOREIGN KEY (`trust_key_id`) REFERENCES `0_pay_ctry_trust_keys` (`trust_key_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_kr_u` BEFORE UPDATE ON `0_pay_ctry_trust_key_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_trust_key_revocations row cannot be updated';
CREATE TRIGGER `0_ct1_kr_d` BEFORE DELETE ON `0_pay_ctry_trust_key_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_trust_key_revocations row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_trust_key_supersessions` (
  `key_supersession_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `predecessor_key_id` bigint(20) unsigned NOT NULL,
  `successor_key_id` bigint(20) unsigned NOT NULL,
  `effective_at` datetime NOT NULL,
  `supersession_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`key_supersession_id`),
  UNIQUE KEY `uq_pctry_key_sup_pred` (`predecessor_key_id`),
  UNIQUE KEY `uq_pctry_key_sup_sha` (`supersession_sha256`),
  KEY `ix_pctry_key_sup_succ` (`successor_key_id`),
  CONSTRAINT `fk_pctry_key_sup_pred` FOREIGN KEY (`predecessor_key_id`) REFERENCES `0_pay_ctry_trust_keys` (`trust_key_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pctry_key_sup_succ` FOREIGN KEY (`successor_key_id`) REFERENCES `0_pay_ctry_trust_keys` (`trust_key_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_ks_u` BEFORE UPDATE ON `0_pay_ctry_trust_key_supersessions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_trust_key_supersessions row cannot be updated';
CREATE TRIGGER `0_ct1_ks_d` BEFORE DELETE ON `0_pay_ctry_trust_key_supersessions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_trust_key_supersessions row cannot be deleted';
-- PAY-CTRY-001 END GROUP trust

-- PAY-CTRY-001 GROUP report
CREATE TABLE IF NOT EXISTS `0_pay_ctry_verification_reports` (
  `verification_report_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `raw_blob_id` bigint(20) unsigned NOT NULL,
  `pack_version_id` bigint(20) unsigned NULL,
  `candidate_pack_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `candidate_version` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `manifest_schema_version` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `manifest_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `publisher_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `signer_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `key_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `trust_decision` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `trusted_time_decision` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revocation_decision` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `forbidden_content_result` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `capability_result` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `dependency_result` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `final_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `failure_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `verifier_version` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `details_json` text NOT NULL,
  `report_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `verified_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`verification_report_id`),
  UNIQUE KEY `uq_pctry_vr_sha` (`report_sha256`),
  KEY `ix_pctry_vr_raw` (`raw_blob_id`),
  KEY `ix_pctry_vr_pack` (`pack_version_id`),
  KEY `ix_pctry_vr_status` (`final_status`,`created_at`),
  CONSTRAINT `fk_pctry_vr_raw` FOREIGN KEY (`raw_blob_id`) REFERENCES `0_pay_ctry_raw_blobs` (`raw_blob_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pctry_vr_pv` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_vr_u` BEFORE UPDATE ON `0_pay_ctry_verification_reports` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_verification_reports row cannot be updated';
CREATE TRIGGER `0_ct1_vr_d` BEFORE DELETE ON `0_pay_ctry_verification_reports` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_verification_reports row cannot be deleted';
-- PAY-CTRY-001 END GROUP report

-- PAY-CTRY-001 GROUP capability
CREATE TABLE IF NOT EXISTS `0_pay_ctry_capability_registry_versions` (
  `registry_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `registry_version` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `registry_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`registry_version_id`),
  UNIQUE KEY `uq_pctry_cap_ver` (`registry_version`),
  UNIQUE KEY `uq_pctry_cap_ver_sha` (`registry_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_cv_u` BEFORE UPDATE ON `0_pay_ctry_capability_registry_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_capability_registry_versions row cannot be updated';
CREATE TRIGGER `0_ct1_cv_d` BEFORE DELETE ON `0_pay_ctry_capability_registry_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_capability_registry_versions row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_capability_definitions` (
  `capability_definition_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `registry_version_id` bigint(20) unsigned NOT NULL,
  `capability_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `required_constraints_json` text NOT NULL,
  `allowed_constraints_json` text NOT NULL,
  `exclusive_group` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `allowed_artifact_types_json` text NOT NULL,
  `definition_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`capability_definition_id`),
  UNIQUE KEY `uq_pctry_cap_def_code` (`registry_version_id`,`capability_code`),
  UNIQUE KEY `uq_pctry_cap_def_sha` (`definition_sha256`),
  CONSTRAINT `fk_pctry_cap_def_ver` FOREIGN KEY (`registry_version_id`) REFERENCES `0_pay_ctry_capability_registry_versions` (`registry_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_cd_u` BEFORE UPDATE ON `0_pay_ctry_capability_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_capability_definitions row cannot be updated';
CREATE TRIGGER `0_ct1_cd_d` BEFORE DELETE ON `0_pay_ctry_capability_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_capability_definitions row cannot be deleted';
INSERT INTO `0_pay_ctry_capability_registry_versions` (`registry_version`,`registry_sha256`,`created_by`,`created_at`) SELECT 'pay-ctry-capabilities-v1','95d41321a98412df4df289b0ac4df9dcabed417d618bbdb77086ea0fba7237bc',0,'2026-09-23 00:00:00' WHERE NOT EXISTS (SELECT 1 FROM `0_pay_ctry_capability_registry_versions` WHERE `registry_version`='pay-ctry-capabilities-v1');
INSERT INTO `0_pay_ctry_capability_definitions` (`registry_version_id`,`capability_code`,`required_constraints_json`,`allowed_constraints_json`,`exclusive_group`,`allowed_artifact_types_json`,`definition_sha256`,`created_at`) SELECT v.registry_version_id,'core.country_pack.metadata','[]','["schema"]',NULL,'["declarative-json"]','0155864a5ee53ee39a2b33c6242c208ef66857e5dd224d314469d41563fb0305','2026-09-23 00:00:00' FROM `0_pay_ctry_capability_registry_versions` v WHERE v.registry_version='pay-ctry-capabilities-v1' AND NOT EXISTS (SELECT 1 FROM `0_pay_ctry_capability_definitions` d WHERE d.registry_version_id=v.registry_version_id AND d.capability_code='core.country_pack.metadata');
INSERT INTO `0_pay_ctry_capability_definitions` (`registry_version_id`,`capability_code`,`required_constraints_json`,`allowed_constraints_json`,`exclusive_group`,`allowed_artifact_types_json`,`definition_sha256`,`created_at`) SELECT v.registry_version_id,'core.country_pack.evidence','[]','["kind"]',NULL,'["evidence-json","test-fixture-json"]','78965aaf820f59e47d2103be76206968d64efa27f0f4eefd640b1ab08ec6b150','2026-09-23 00:00:00' FROM `0_pay_ctry_capability_registry_versions` v WHERE v.registry_version='pay-ctry-capabilities-v1' AND NOT EXISTS (SELECT 1 FROM `0_pay_ctry_capability_definitions` d WHERE d.registry_version_id=v.registry_version_id AND d.capability_code='core.country_pack.evidence');
-- PAY-CTRY-001 END GROUP capability

-- PAY-CTRY-001 GROUP dependency
CREATE TABLE IF NOT EXISTS `0_pay_ctry_dependency_locks` (
  `dependency_lock_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `lock_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`dependency_lock_id`),
  UNIQUE KEY `uq_pctry_dep_pack` (`pack_version_id`),
  UNIQUE KEY `uq_pctry_dep_sha` (`lock_sha256`),
  CONSTRAINT `fk_pctry_dep_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_dl_u` BEFORE UPDATE ON `0_pay_ctry_dependency_locks` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_dependency_locks row cannot be updated';
CREATE TRIGGER `0_ct1_dl_d` BEFORE DELETE ON `0_pay_ctry_dependency_locks` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_dependency_locks row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_dependency_lock_members` (
  `dependency_lock_member_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `dependency_lock_id` bigint(20) unsigned NOT NULL,
  `ordinal_no` smallint(5) unsigned NOT NULL,
  `dependency_pack_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `required_version` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `resolved_pack_version_id` bigint(20) unsigned NOT NULL,
  `member_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`dependency_lock_member_id`),
  UNIQUE KEY `uq_pctry_dep_member_ord` (`dependency_lock_id`,`ordinal_no`),
  UNIQUE KEY `uq_pctry_dep_member_pack` (`dependency_lock_id`,`dependency_pack_code`),
  UNIQUE KEY `uq_pctry_dep_member_sha` (`member_sha256`),
  KEY `ix_pctry_dep_resolved` (`resolved_pack_version_id`),
  CONSTRAINT `fk_pctry_dep_member_lock` FOREIGN KEY (`dependency_lock_id`) REFERENCES `0_pay_ctry_dependency_locks` (`dependency_lock_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pctry_dep_member_resolved` FOREIGN KEY (`resolved_pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_dm_u` BEFORE UPDATE ON `0_pay_ctry_dependency_lock_members` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_dependency_lock_members row cannot be updated';
CREATE TRIGGER `0_ct1_dm_d` BEFORE DELETE ON `0_pay_ctry_dependency_lock_members` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_dependency_lock_members row cannot be deleted';
-- PAY-CTRY-001 END GROUP dependency

-- PAY-CTRY-001 GROUP integration
CREATE TABLE IF NOT EXISTS `0_pay_ctry_install_receipts` (
  `install_receipt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `idempotency_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `raw_blob_id` bigint(20) unsigned NOT NULL,
  `verification_report_id` bigint(20) unsigned NOT NULL,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `receipt_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `installed_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`install_receipt_id`),
  UNIQUE KEY `uq_pctry_ir_idem` (`idempotency_sha256`),
  UNIQUE KEY `uq_pctry_ir_sha` (`receipt_sha256`),
  KEY `ix_pctry_ir_raw` (`raw_blob_id`),
  KEY `ix_pctry_ir_report` (`verification_report_id`),
  KEY `ix_pctry_ir_pack` (`pack_version_id`),
  CONSTRAINT `fk_pctry_ir_raw` FOREIGN KEY (`raw_blob_id`) REFERENCES `0_pay_ctry_raw_blobs` (`raw_blob_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pctry_ir_report` FOREIGN KEY (`verification_report_id`) REFERENCES `0_pay_ctry_verification_reports` (`verification_report_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pctry_ir_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct1_ir_u` BEFORE UPDATE ON `0_pay_ctry_install_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_install_receipts row cannot be updated';
CREATE TRIGGER `0_ct1_ir_d` BEFORE DELETE ON `0_pay_ctry_install_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-001 immutable pay_ctry_install_receipts row cannot be deleted';
-- PAY-CTRY-001 END GROUP integration

-- PAY-CTRY-002 GROUP site_lifecycle
CREATE TABLE IF NOT EXISTS `0_pay_ctry_site_operation_journal` (
  `operation_event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `operation_key` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `event_no` smallint(5) unsigned NOT NULL,
  `operation_type` varchar(40) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `event_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `predecessor_pack_version_id` bigint(20) unsigned NULL,
  `verification_report_id` bigint(20) unsigned NOT NULL,
  `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `actor_id` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`operation_event_id`),
  UNIQUE KEY `uq_pct2_op_event` (`operation_key`,`event_no`),
  UNIQUE KEY `uq_pct2_op_evidence` (`evidence_sha256`),
  KEY `ix_pct2_op_pack` (`pack_version_id`,`event_type`,`created_at`),
  KEY `ix_pct2_op_pred` (`predecessor_pack_version_id`),
  KEY `ix_pct2_op_report` (`verification_report_id`),
  CONSTRAINT `fk_pct2_op_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_op_pred` FOREIGN KEY (`predecessor_pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_op_report` FOREIGN KEY (`verification_report_id`) REFERENCES `0_pay_ctry_verification_reports` (`verification_report_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_oj_u` BEFORE UPDATE ON `0_pay_ctry_site_operation_journal` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_site_operation_journal row cannot be updated';
CREATE TRIGGER `0_ct2_oj_d` BEFORE DELETE ON `0_pay_ctry_site_operation_journal` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_site_operation_journal row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_ctry_site_installations` (
  `site_installation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `predecessor_site_installation_id` bigint(20) unsigned NULL,
  `operation_event_id` bigint(20) unsigned NOT NULL,
  `installation_kind` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `receipt_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `installed_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`site_installation_id`),
  UNIQUE KEY `uq_pct2_si_event` (`operation_event_id`),
  UNIQUE KEY `uq_pct2_si_receipt` (`receipt_sha256`),
  KEY `ix_pct2_si_pack` (`pack_version_id`,`created_at`),
  KEY `ix_pct2_si_pred` (`predecessor_site_installation_id`),
  CONSTRAINT `fk_pct2_si_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_si_pred` FOREIGN KEY (`predecessor_site_installation_id`) REFERENCES `0_pay_ctry_site_installations` (`site_installation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_si_event` FOREIGN KEY (`operation_event_id`) REFERENCES `0_pay_ctry_site_operation_journal` (`operation_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_si_u` BEFORE UPDATE ON `0_pay_ctry_site_installations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_site_installations row cannot be updated';
CREATE TRIGGER `0_ct2_si_d` BEFORE DELETE ON `0_pay_ctry_site_installations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_site_installations row cannot be deleted';
-- PAY-CTRY-002 END GROUP site_lifecycle
-- PAY-CTRY-002 GROUP impact_simulation
CREATE TABLE IF NOT EXISTS `0_pay_ctry_activation_impact_simulations` (
  `impact_simulation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `impact_key` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `site_installation_id` bigint(20) unsigned NOT NULL,
  `company_id` smallint(5) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `action_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `dependency_lock_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `binding_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `open_run_count` int(10) unsigned NOT NULL,
  `open_approval_count` int(10) unsigned NOT NULL,
  `downstream_intent_count` int(10) unsigned NOT NULL,
  `blocking_finding_count` int(10) unsigned NOT NULL,
  `impact_payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `impact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `simulated_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`impact_simulation_id`),
  UNIQUE KEY `uq_pct2_im_key` (`impact_key`),
  UNIQUE KEY `uq_pct2_im_hash` (`impact_sha256`),
  KEY `ix_pct2_im_install` (`site_installation_id`,`created_at`),
  KEY `ix_pct2_im_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`,`effective_from`),
  CONSTRAINT `fk_pct2_im_install` FOREIGN KEY (`site_installation_id`) REFERENCES `0_pay_ctry_site_installations` (`site_installation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_im_u` BEFORE UPDATE ON `0_pay_ctry_activation_impact_simulations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_impact_simulations row cannot be updated';
CREATE TRIGGER `0_ct2_im_d` BEFORE DELETE ON `0_pay_ctry_activation_impact_simulations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_impact_simulations row cannot be deleted';
-- PAY-CTRY-002 END GROUP impact_simulation

-- PAY-CTRY-002 GROUP activation_proposal
CREATE TABLE IF NOT EXISTS `0_pay_ctry_activation_proposals` (
  `activation_proposal_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `proposal_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `site_installation_id` bigint(20) unsigned NOT NULL,
  `impact_simulation_id` bigint(20) unsigned NOT NULL,
  `company_id` smallint(5) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `action_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `dependency_lock_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `binding_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `impact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `proposal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `maker_id` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`activation_proposal_id`),
  UNIQUE KEY `uq_pct2_ap_key` (`proposal_key`),
  UNIQUE KEY `uq_pct2_ap_hash` (`proposal_sha256`),
  KEY `ix_pct2_ap_install` (`site_installation_id`,`created_at`),
  KEY `ix_pct2_ap_impact` (`impact_simulation_id`),
  KEY `ix_pct2_ap_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`,`effective_from`),
  CONSTRAINT `fk_pct2_ap_install` FOREIGN KEY (`site_installation_id`) REFERENCES `0_pay_ctry_site_installations` (`site_installation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_ap_impact` FOREIGN KEY (`impact_simulation_id`) REFERENCES `0_pay_ctry_activation_impact_simulations` (`impact_simulation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_ap_u` BEFORE UPDATE ON `0_pay_ctry_activation_proposals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_proposals row cannot be updated';
CREATE TRIGGER `0_ct2_ap_d` BEFORE DELETE ON `0_pay_ctry_activation_proposals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_proposals row cannot be deleted';
-- PAY-CTRY-002 END GROUP activation_proposal

-- PAY-CTRY-002 GROUP activation_approval
CREATE TABLE IF NOT EXISTS `0_pay_ctry_activation_approvals` (
  `activation_approval_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `activation_proposal_id` bigint(20) unsigned NOT NULL,
  `proposal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `decision_token` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `checker_id` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`activation_approval_id`),
  UNIQUE KEY `uq_pct2_aa_proposal` (`activation_proposal_id`),
  UNIQUE KEY `uq_pct2_aa_hash` (`approval_sha256`),
  KEY `ix_pct2_aa_checker` (`checker_id`,`created_at`),
  CONSTRAINT `fk_pct2_aa_proposal` FOREIGN KEY (`activation_proposal_id`) REFERENCES `0_pay_ctry_activation_proposals` (`activation_proposal_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_aa_u` BEFORE UPDATE ON `0_pay_ctry_activation_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_approvals row cannot be updated';
CREATE TRIGGER `0_ct2_aa_d` BEFORE DELETE ON `0_pay_ctry_activation_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_approvals row cannot be deleted';
-- PAY-CTRY-002 END GROUP activation_approval

-- PAY-CTRY-002 GROUP activation_execution
CREATE TABLE IF NOT EXISTS `0_pay_ctry_activations` (
  `activation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `activation_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `activation_proposal_id` bigint(20) unsigned NOT NULL,
  `activation_approval_id` bigint(20) unsigned NOT NULL,
  `site_installation_id` bigint(20) unsigned NOT NULL,
  `company_id` smallint(5) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `action_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `dependency_lock_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `binding_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `proposal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `assurance_event_id` bigint(20) unsigned NOT NULL,
  `execution_action_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `activation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `executor_id` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`activation_id`),
  UNIQUE KEY `uq_pct2_ac_key` (`activation_key`),
  UNIQUE KEY `uq_pct2_ac_proposal` (`activation_proposal_id`),
  UNIQUE KEY `uq_pct2_ac_approval` (`activation_approval_id`),
  UNIQUE KEY `uq_pct2_ac_hash` (`activation_sha256`),
  KEY `ix_pct2_ac_install` (`site_installation_id`,`created_at`),
  KEY `ix_pct2_ac_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`,`effective_from`),
  CONSTRAINT `fk_pct2_ac_proposal` FOREIGN KEY (`activation_proposal_id`) REFERENCES `0_pay_ctry_activation_proposals` (`activation_proposal_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_ac_approval` FOREIGN KEY (`activation_approval_id`) REFERENCES `0_pay_ctry_activation_approvals` (`activation_approval_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_ac_install` FOREIGN KEY (`site_installation_id`) REFERENCES `0_pay_ctry_site_installations` (`site_installation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_ac_u` BEFORE UPDATE ON `0_pay_ctry_activations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activations row cannot be updated';
CREATE TRIGGER `0_ct2_ac_d` BEFORE DELETE ON `0_pay_ctry_activations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activations row cannot be deleted';
-- PAY-CTRY-002 END GROUP activation_execution

-- PAY-CTRY-002 GROUP activation_binding
CREATE TABLE IF NOT EXISTS `0_pay_ctry_activation_bindings` (
  `binding_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `activation_id` bigint(20) unsigned NOT NULL,
  `predecessor_binding_id` bigint(20) unsigned NULL,
  `site_installation_id` bigint(20) unsigned NOT NULL,
  `company_id` smallint(5) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `action_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `activation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `binding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `bound_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`binding_id`),
  UNIQUE KEY `uq_pct2_bd_activation` (`activation_id`),
  UNIQUE KEY `uq_pct2_bd_hash` (`binding_sha256`),
  KEY `ix_pct2_bd_pred` (`predecessor_binding_id`),
  KEY `ix_pct2_bd_install` (`site_installation_id`,`created_at`),
  KEY `ix_pct2_bd_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`,`effective_from`),
  CONSTRAINT `fk_pct2_bd_activation` FOREIGN KEY (`activation_id`) REFERENCES `0_pay_ctry_activations` (`activation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_bd_pred` FOREIGN KEY (`predecessor_binding_id`) REFERENCES `0_pay_ctry_activation_bindings` (`binding_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_bd_install` FOREIGN KEY (`site_installation_id`) REFERENCES `0_pay_ctry_site_installations` (`site_installation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_bd_u` BEFORE UPDATE ON `0_pay_ctry_activation_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_bindings row cannot be updated';
CREATE TRIGGER `0_ct2_bd_d` BEFORE DELETE ON `0_pay_ctry_activation_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_bindings row cannot be deleted';
-- PAY-CTRY-002 END GROUP activation_binding
-- PAY-CTRY-002 GROUP activation_suspension
CREATE TABLE IF NOT EXISTS `0_pay_ctry_activation_suspensions` (
  `suspension_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `suspension_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `activation_id` bigint(20) unsigned NOT NULL,
  `binding_id` bigint(20) unsigned NOT NULL,
  `company_id` smallint(5) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `action_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_at` datetime NOT NULL,
  `reason_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `assurance_event_id` bigint(20) unsigned NOT NULL,
  `action_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `suspension_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `acted_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`suspension_id`),
  UNIQUE KEY `uq_pct2_ss_key` (`suspension_key`),
  UNIQUE KEY `uq_pct2_ss_hash` (`suspension_sha256`),
  KEY `ix_pct2_ss_activation` (`activation_id`,`effective_at`),
  KEY `ix_pct2_ss_binding` (`binding_id`,`effective_at`),
  KEY `ix_pct2_ss_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`,`effective_at`),
  CONSTRAINT `fk_pct2_ss_activation` FOREIGN KEY (`activation_id`) REFERENCES `0_pay_ctry_activations` (`activation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_ss_binding` FOREIGN KEY (`binding_id`) REFERENCES `0_pay_ctry_activation_bindings` (`binding_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_ss_u` BEFORE UPDATE ON `0_pay_ctry_activation_suspensions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_suspensions row cannot be updated';
CREATE TRIGGER `0_ct2_ss_d` BEFORE DELETE ON `0_pay_ctry_activation_suspensions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_suspensions row cannot be deleted';
-- PAY-CTRY-002 END GROUP activation_suspension

-- PAY-CTRY-002 GROUP activation_outbox
CREATE TABLE IF NOT EXISTS `0_pay_ctry_activation_outbox` (
  `outbox_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `outbox_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `event_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_id` bigint(20) unsigned NOT NULL,
  `activation_id` bigint(20) unsigned NULL,
  `suspension_id` bigint(20) unsigned NULL,
  `company_id` smallint(5) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `effective_at` datetime NOT NULL,
  `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `outbox_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`outbox_id`),
  UNIQUE KEY `uq_pct2_ob_key` (`outbox_key`),
  UNIQUE KEY `uq_pct2_ob_hash` (`outbox_sha256`),
  KEY `ix_pct2_ob_source` (`source_type`,`source_id`,`created_at`),
  KEY `ix_pct2_ob_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`,`effective_at`),
  CONSTRAINT `fk_pct2_ob_activation` FOREIGN KEY (`activation_id`) REFERENCES `0_pay_ctry_activations` (`activation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_ob_suspension` FOREIGN KEY (`suspension_id`) REFERENCES `0_pay_ctry_activation_suspensions` (`suspension_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_ob_u` BEFORE UPDATE ON `0_pay_ctry_activation_outbox` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_outbox row cannot be updated';
CREATE TRIGGER `0_ct2_ob_d` BEFORE DELETE ON `0_pay_ctry_activation_outbox` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_outbox row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_ctry_activation_delivery_attempts` (
  `delivery_attempt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `outbox_id` bigint(20) unsigned NOT NULL,
  `attempt_no` int(10) unsigned NOT NULL,
  `target_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `delivery_status` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `result_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `error_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `attempted_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`delivery_attempt_id`),
  UNIQUE KEY `uq_pct2_da_attempt` (`outbox_id`,`attempt_no`),
  UNIQUE KEY `uq_pct2_da_evidence` (`evidence_sha256`),
  KEY `ix_pct2_da_status` (`outbox_id`,`delivery_status`,`created_at`),
  CONSTRAINT `fk_pct2_da_outbox` FOREIGN KEY (`outbox_id`) REFERENCES `0_pay_ctry_activation_outbox` (`outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_da_u` BEFORE UPDATE ON `0_pay_ctry_activation_delivery_attempts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_delivery_attempts row cannot be updated';
CREATE TRIGGER `0_ct2_da_d` BEFORE DELETE ON `0_pay_ctry_activation_delivery_attempts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_delivery_attempts row cannot be deleted';
-- PAY-CTRY-002 END GROUP activation_outbox

-- PAY-CTRY-002 GROUP activation_run_guard
CREATE TABLE IF NOT EXISTS `0_pay_ctry_activation_run_bindings` (
  `run_binding_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `run_id` bigint(20) unsigned NOT NULL,
  `binding_id` bigint(20) unsigned NULL,
  `activation_id` bigint(20) unsigned NULL,
  `company_id` smallint(5) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `from_date` date NOT NULL,
  `to_date` date NOT NULL,
  `resolution_state` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `binding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `captured_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`run_binding_id`),
  UNIQUE KEY `uq_pct2_rg_run` (`run_id`),
  UNIQUE KEY `uq_pct2_rg_hash` (`snapshot_sha256`),
  KEY `ix_pct2_rg_binding` (`binding_id`,`created_at`),
  KEY `ix_pct2_rg_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`,`from_date`),
  CONSTRAINT `fk_pct2_rg_run` FOREIGN KEY (`run_id`) REFERENCES `0_hrm_pay_core_009_runs` (`run_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_rg_binding` FOREIGN KEY (`binding_id`) REFERENCES `0_pay_ctry_activation_bindings` (`binding_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_rg_activation` FOREIGN KEY (`activation_id`) REFERENCES `0_pay_ctry_activations` (`activation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_rg_u` BEFORE UPDATE ON `0_pay_ctry_activation_run_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_run_bindings row cannot be updated';
CREATE TRIGGER `0_ct2_rg_d` BEFORE DELETE ON `0_pay_ctry_activation_run_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_run_bindings row cannot be deleted';
-- PAY-CTRY-002 END GROUP activation_run_guard

-- PAY-CTRY-002 GROUP activation_revocation
CREATE TABLE IF NOT EXISTS `0_pay_ctry_activation_revocations` (
  `revocation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `revocation_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `activation_id` bigint(20) unsigned NOT NULL,
  `binding_id` bigint(20) unsigned NOT NULL,
  `company_id` smallint(5) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `action_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_at` datetime NOT NULL,
  `reason_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `assurance_event_id` bigint(20) unsigned NOT NULL,
  `revocation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revoked_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`revocation_id`),
  UNIQUE KEY `uq_pct2_rv_key` (`revocation_key`),
  UNIQUE KEY `uq_pct2_rv_hash` (`revocation_sha256`),
  KEY `ix_pct2_rv_activation` (`activation_id`,`effective_at`),
  KEY `ix_pct2_rv_binding` (`binding_id`,`effective_at`),
  KEY `ix_pct2_rv_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`,`effective_at`),
  CONSTRAINT `fk_pct2_rv_activation` FOREIGN KEY (`activation_id`) REFERENCES `0_pay_ctry_activations` (`activation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct2_rv_binding` FOREIGN KEY (`binding_id`) REFERENCES `0_pay_ctry_activation_bindings` (`binding_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct2_rv_u` BEFORE UPDATE ON `0_pay_ctry_activation_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_revocations row cannot be updated';
CREATE TRIGGER `0_ct2_rv_d` BEFORE DELETE ON `0_pay_ctry_activation_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-002 immutable pay_ctry_activation_revocations row cannot be deleted';
-- PAY-CTRY-002 END GROUP activation_revocation

-- PAY-CTRY-003 GROUP registry
CREATE TABLE IF NOT EXISTS `0_pay_ctry_capability_contract_versions` (
  `registry_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `registry_version` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `registry_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `signature_scheme` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `signed_by` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `signature_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `host_min_version` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `host_max_version` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`registry_version_id`),
  UNIQUE KEY `uq_pct3_cv_version` (`registry_version`),
  UNIQUE KEY `uq_pct3_cv_sha` (`registry_sha256`),
  UNIQUE KEY `uq_pct3_cv_signature` (`signature_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct3_cv_u` BEFORE UPDATE ON `0_pay_ctry_capability_contract_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_capability_contract_versions row cannot be updated';
CREATE TRIGGER `0_ct3_cv_d` BEFORE DELETE ON `0_pay_ctry_capability_contract_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_capability_contract_versions row cannot be deleted';
-- PAY-CTRY-003 END GROUP registry

-- PAY-CTRY-003 GROUP definitions
CREATE TABLE IF NOT EXISTS `0_pay_ctry_capability_contract_definitions` (
  `capability_definition_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `registry_version_id` bigint(20) unsigned NOT NULL,
  `capability_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `namespace` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `semantic` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `cardinality` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `exclusive_group` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `artifact_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `host_adapter` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `host_version` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `definition_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`capability_definition_id`),
  UNIQUE KEY `uq_pct3_cd_code` (`registry_version_id`,`capability_code`),
  UNIQUE KEY `uq_pct3_cd_sha` (`definition_sha256`),
  KEY `ix_pct3_cd_adapter` (`host_adapter`,`host_version`),
  CONSTRAINT `fk_pct3_cd_registry` FOREIGN KEY (`registry_version_id`) REFERENCES `0_pay_ctry_capability_contract_versions` (`registry_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct3_cd_u` BEFORE UPDATE ON `0_pay_ctry_capability_contract_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_capability_contract_definitions row cannot be updated';
CREATE TRIGGER `0_ct3_cd_d` BEFORE DELETE ON `0_pay_ctry_capability_contract_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_capability_contract_definitions row cannot be deleted';
-- PAY-CTRY-003 END GROUP definitions

-- PAY-CTRY-003 GROUP adapters
CREATE TABLE IF NOT EXISTS `0_pay_ctry_host_adapters` (
  `host_adapter_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `adapter_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `adapter_version` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `media_types_json` text NOT NULL,
  `adapter_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`host_adapter_id`),
  UNIQUE KEY `uq_pct3_ha_code` (`adapter_code`,`adapter_version`),
  UNIQUE KEY `uq_pct3_ha_sha` (`adapter_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct3_ha_u` BEFORE UPDATE ON `0_pay_ctry_host_adapters` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_host_adapters row cannot be updated';
CREATE TRIGGER `0_ct3_ha_d` BEFORE DELETE ON `0_pay_ctry_host_adapters` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_host_adapters row cannot be deleted';
-- PAY-CTRY-003 END GROUP adapters

-- PAY-CTRY-003 GROUP artifact
CREATE TABLE IF NOT EXISTS `0_pay_ctry_pack_artifact_contracts` (
  `artifact_contract_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `artifact_id` bigint(20) unsigned NOT NULL,
  `registry_version_id` bigint(20) unsigned NOT NULL,
  `capability_definition_id` bigint(20) unsigned NOT NULL,
  `ordinal_no` int(10) unsigned NOT NULL,
  `artifact_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `media_type` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `host_adapter` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `host_version` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `contract_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `contract_status` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`artifact_contract_id`),
  UNIQUE KEY `uq_pct3_ac_identity` (`pack_version_id`,`artifact_id`,`capability_definition_id`),
  UNIQUE KEY `uq_pct3_ac_sha` (`contract_sha256`),
  KEY `ix_pct3_ac_registry` (`registry_version_id`,`contract_status`),
  KEY `ix_pct3_ac_host` (`host_adapter`,`host_version`),
  KEY `fk_pct3_ac_artifact` (`artifact_id`),
  KEY `fk_pct3_ac_definition` (`capability_definition_id`),
  CONSTRAINT `fk_pct3_ac_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct3_ac_artifact` FOREIGN KEY (`artifact_id`) REFERENCES `0_pay_ctry_artifacts` (`artifact_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct3_ac_registry` FOREIGN KEY (`registry_version_id`) REFERENCES `0_pay_ctry_capability_contract_versions` (`registry_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct3_ac_definition` FOREIGN KEY (`capability_definition_id`) REFERENCES `0_pay_ctry_capability_contract_definitions` (`capability_definition_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct3_ac_u` BEFORE UPDATE ON `0_pay_ctry_pack_artifact_contracts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_pack_artifact_contracts row cannot be updated';
CREATE TRIGGER `0_ct3_ac_d` BEFORE DELETE ON `0_pay_ctry_pack_artifact_contracts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_pack_artifact_contracts row cannot be deleted';
-- PAY-CTRY-003 END GROUP artifact

-- PAY-CTRY-003 GROUP report
CREATE TABLE IF NOT EXISTS `0_pay_ctry_contract_validation_reports` (
  `validation_report_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `artifact_contract_id` bigint(20) unsigned NOT NULL,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `registry_version_id` bigint(20) unsigned NOT NULL,
  `capability_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `validation_status` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `failure_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `details_json` text NOT NULL,
  `report_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `verified_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`validation_report_id`),
  UNIQUE KEY `uq_pct3_vr_sha` (`report_sha256`),
  KEY `ix_pct3_vr_contract` (`artifact_contract_id`,`validation_status`),
  KEY `ix_pct3_vr_pack` (`pack_version_id`,`capability_code`),
  KEY `fk_pct3_vr_registry` (`registry_version_id`),
  CONSTRAINT `fk_pct3_vr_contract` FOREIGN KEY (`artifact_contract_id`) REFERENCES `0_pay_ctry_pack_artifact_contracts` (`artifact_contract_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct3_vr_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct3_vr_registry` FOREIGN KEY (`registry_version_id`) REFERENCES `0_pay_ctry_capability_contract_versions` (`registry_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct3_vr_u` BEFORE UPDATE ON `0_pay_ctry_contract_validation_reports` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_contract_validation_reports row cannot be updated';
CREATE TRIGGER `0_ct3_vr_d` BEFORE DELETE ON `0_pay_ctry_contract_validation_reports` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_contract_validation_reports row cannot be deleted';
-- PAY-CTRY-003 END GROUP report

-- PAY-CTRY-003 GROUP migration
CREATE TABLE IF NOT EXISTS `0_pay_ctry_contract_migration_edges` (
  `migration_edge_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `artifact_contract_id` bigint(20) unsigned NOT NULL,
  `predecessor_version` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `successor_version` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `migration_strategy` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reversible` tinyint(1) unsigned NOT NULL,
  `edge_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`migration_edge_id`),
  UNIQUE KEY `uq_pct3_me_sha` (`edge_sha256`),
  UNIQUE KEY `uq_pct3_me_successor` (`artifact_contract_id`,`successor_version`),
  KEY `ix_pct3_me_predecessor` (`predecessor_version`),
  CONSTRAINT `fk_pct3_me_contract` FOREIGN KEY (`artifact_contract_id`) REFERENCES `0_pay_ctry_pack_artifact_contracts` (`artifact_contract_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct3_me_u` BEFORE UPDATE ON `0_pay_ctry_contract_migration_edges` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_contract_migration_edges row cannot be updated';
CREATE TRIGGER `0_ct3_me_d` BEFORE DELETE ON `0_pay_ctry_contract_migration_edges` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_contract_migration_edges row cannot be deleted';
-- PAY-CTRY-003 END GROUP migration

-- PAY-CTRY-003 REGISTRY SEED
INSERT INTO `0_pay_ctry_capability_contract_versions` (`registry_version`,`registry_sha256`,`signature_scheme`,`signed_by`,`signature_sha256`,`host_min_version`,`host_max_version`,`status`,`created_by`,`created_at`) VALUES ('pay-ctry-capabilities-v2','3a1e4f1d0aa1f24d4b0d501f3fb0d3d0e6a86f76f3b2a8b3c4d5e6f708192a3b','site-trust-ed25519-v1','pay-ctry-003-governed-registry','153179ed5ac0ac0eb6364239e5560316bbd8d1ad38794f6e0db9531f7955d2f2','1.0','1.0','active',0,NOW());
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.metadata','jurisdiction','metadata','one','jurisdiction.metadata','declarative-json','core.metadata.v1','1.0','11fdba31ede27e41a6382dd16fd844e11f78d419cb4f3835ae43ff5b8c400d26',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.variables','jurisdiction','variables','one','jurisdiction.variables','declarative-json','formula.variables.v1','1.0','6cb55c9bd0025d946437552b8e4ac3dce644a01224c9658a2ee1a177bd186226',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.rules','jurisdiction','rules','many',NULL,'declarative-json','rules.declarative.v1','1.0','dfb01d1e0987eb5281e1ee3ff30bdfe0fd04cb9d1b94494edef28998de9991eb',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.decisions_rates','jurisdiction','decisions_rates','many',NULL,'declarative-json','decisions.rates.v1','1.0','9004cbbaa4ce9368f6cb548e640e41a4d249e54cd5d9f5e0c71b7c5f02e80db3',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.balances','jurisdiction','balances','many',NULL,'declarative-json','balances.ledger.v1','1.0','13dc4a6265ca4bca31bab7c144ffd0993165e212d08385d41cd79c357b5002c4',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.validators','jurisdiction','validators','many',NULL,'declarative-json','validators.declarative.v1','1.0','afee5e3e6d1e19d8634013ebc1ad353c3f7769e6d37b8ff45dba2f24608d36bc',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.payslips','jurisdiction','payslips','one','jurisdiction.payslips','declarative-json','payslips.projection.v1','1.0','1db62fd255986a34ab00975e2a784f33b59dba6e1c2b25ced020a2ea667c01e9',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.filings','jurisdiction','filings','many',NULL,'declarative-json','filings.declarative.v1','1.0','8ff9803d9b34a673d5046ce2b8cf11232b4bd189f70b48972a4e1032f4532332',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.bank_files','jurisdiction','bank_files','many',NULL,'declarative-json','bank-files.renderer.v1','1.0','073bce7305b06d309519aa7d66386319e1f19db3b66c1670f4764bc1a83b4317',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.translations','jurisdiction','translations','many',NULL,'translation-xliff','translations.xliff.v1','1.0','638a517e230c41ebcf504e72775159b5f073d6ecf2509bd3d43b7546b7c461a6',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.migrations','jurisdiction','migrations','many',NULL,'declarative-json','migrations.review.v1','1.0','3304726fdb5e22e329d3a0217c132b6caca56ace8fc013197bc1ed4e95a3fc8f',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_capability_contract_definitions` (`registry_version_id`,`capability_code`,`namespace`,`semantic`,`cardinality`,`exclusive_group`,`artifact_type`,`host_adapter`,`host_version`,`definition_sha256`,`created_at`) SELECT `registry_version_id`,'jurisdiction.tests','jurisdiction','tests','many',NULL,'test-fixture-json','tests.conformance.v1','1.0','74aaf06c3c2458c9beddd6db01f7c03846e54b322ba3810516d8dec64efaaa58',NOW() FROM `0_pay_ctry_capability_contract_versions` WHERE `registry_version`='pay-ctry-capabilities-v2';
INSERT INTO `0_pay_ctry_host_adapters` (`adapter_code`,`adapter_version`,`media_types_json`,`adapter_sha256`,`status`,`created_at`) VALUES ('core.metadata.v1','1.0','["declarative-json"]','9b83f2f9e4d93b4788f11f1330bb15570fcdd70d71799eee2b0082ff5e8aec9b','active',NOW()),('formula.variables.v1','1.0','["declarative-json"]','83c4c6dc5392a3cec3d91b1e0105c8a7b0526c721a336a0eaaa2cfc8c1721025','active',NOW()),('rules.declarative.v1','1.0','["declarative-json"]','93e3ef03c1563a811581cae5d0a3e1254b4611c7b513cdad1b22f9a230d7cbc6','active',NOW()),('decisions.rates.v1','1.0','["declarative-json"]','219db4616ec0e955c5fc2ae0e227c903c4aa8a47432c7596fd09c05db3d25eee','active',NOW()),('balances.ledger.v1','1.0','["declarative-json"]','1fbe7da8a06802d7bd5bceaf12640549d910ec78d3f2d9d106eb9d4f462c0eef','active',NOW()),('validators.declarative.v1','1.0','["declarative-json"]','7aeeebc292abc5f3caa83d8d49929e04f193608b36b63d0e5034f1f05a69a888','active',NOW()),('payslips.projection.v1','1.0','["declarative-json"]','0416d7b37251d43dfcc2c3c3f412f577821597465c2d2eb0926833110daf47f8','active',NOW()),('filings.declarative.v1','1.0','["declarative-json"]','861adebd945d285ce09ba6f036125007300fce85e9fed171779b62d0e868bc38','active',NOW()),('bank-files.renderer.v1','1.0','["declarative-json","declarative-csv"]','57afcdde5b667bd35e1a7d6c9ba8a90608912ff8d3e2b03a0b538040c09df6e4','active',NOW()),('translations.xliff.v1','1.0','["translation-xliff"]','9c4df2c1b35f36ea730c62a4fa0e723d0ae56e9726b914efca3c76206f0233ce','active',NOW()),('migrations.review.v1','1.0','["declarative-json"]','f487248eec08bf014988cf34e4f3bf454c5a0d0cfb6475d1c57db14ba2cf8c13','active',NOW()),('tests.conformance.v1','1.0','["test-fixture-json"]','601788eeceaba22ea02f8da559f92db486995f9b4892cff7a22aa0d241b98836','active',NOW());

-- PAY-CTRY-004 GROUP evidence
CREATE TABLE IF NOT EXISTS `0_pay_ctry_evidence_sources` (
  `evidence_source_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `source_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_version` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `issuer` varchar(191) NOT NULL,
  `jurisdiction` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_from` datetime NOT NULL,
  `effective_to` datetime NULL,
  `acquired_at` datetime NOT NULL,
  `recorded_at` datetime NOT NULL,
  `source_locator` varchar(512) NULL,
  `evidence_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_identity_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `trust_status` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`evidence_source_id`),
  UNIQUE KEY `uq_pct4_es_identity` (`source_identity_sha256`),
  UNIQUE KEY `uq_pct4_es_code_version` (`source_code`,`source_version`,`evidence_digest`),
  KEY `ix_pct4_es_scope` (`jurisdiction`,`effective_from`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_es_u` BEFORE UPDATE ON `0_pay_ctry_evidence_sources` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_evidence_sources row cannot be updated';
CREATE TRIGGER `0_ct4_es_d` BEFORE DELETE ON `0_pay_ctry_evidence_sources` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_evidence_sources row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_evidence_items` (
  `evidence_item_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `evidence_source_id` bigint(20) unsigned NOT NULL,
  `evidence_type` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `media_type` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `content_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_identity_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_locator` varchar(512) NULL,
  `recorded_by` bigint(20) unsigned NOT NULL,
  `recorded_at` datetime NOT NULL,
  PRIMARY KEY (`evidence_item_id`),
  UNIQUE KEY `uq_pct4_ei_identity` (`evidence_identity_sha256`),
  UNIQUE KEY `uq_pct4_ei_source_content` (`evidence_source_id`,`content_sha256`),
  CONSTRAINT `fk_pct4_ei_source` FOREIGN KEY (`evidence_source_id`) REFERENCES `0_pay_ctry_evidence_sources` (`evidence_source_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_ei_u` BEFORE UPDATE ON `0_pay_ctry_evidence_items` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_evidence_items row cannot be updated';
CREATE TRIGGER `0_ct4_ei_d` BEFORE DELETE ON `0_pay_ctry_evidence_items` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_evidence_items row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_evidence_inventories` (
  `evidence_inventory_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `inventory_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `algorithm_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `canonical_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `item_count` int(10) unsigned NOT NULL,
  `created_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`evidence_inventory_id`),
  UNIQUE KEY `uq_pct4_ev_key` (`inventory_key`),
  UNIQUE KEY `uq_pct4_ev_root` (`pack_version_id`,`semantic_root`,`evidence_root`),
  KEY `ix_pct4_ev_pack` (`pack_version_id`,`created_at`),
  CONSTRAINT `fk_pct4_ev_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_ev_u` BEFORE UPDATE ON `0_pay_ctry_evidence_inventories` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_evidence_inventories row cannot be updated';
CREATE TRIGGER `0_ct4_ev_d` BEFORE DELETE ON `0_pay_ctry_evidence_inventories` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_evidence_inventories row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_evidence_inventory_members` (
  `inventory_member_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `evidence_inventory_id` bigint(20) unsigned NOT NULL,
  `evidence_item_id` bigint(20) unsigned NOT NULL,
  `canonical_ordinal` int(10) unsigned NOT NULL,
  `member_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`inventory_member_id`),
  UNIQUE KEY `uq_pct4_em_ordinal` (`evidence_inventory_id`,`canonical_ordinal`),
  UNIQUE KEY `uq_pct4_em_item` (`evidence_inventory_id`,`evidence_item_id`),
  UNIQUE KEY `uq_pct4_em_sha` (`member_sha256`),
  KEY `fk_pct4_em_item` (`evidence_item_id`),
  CONSTRAINT `fk_pct4_em_inventory` FOREIGN KEY (`evidence_inventory_id`) REFERENCES `0_pay_ctry_evidence_inventories` (`evidence_inventory_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_em_item` FOREIGN KEY (`evidence_item_id`) REFERENCES `0_pay_ctry_evidence_items` (`evidence_item_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_em_u` BEFORE UPDATE ON `0_pay_ctry_evidence_inventory_members` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_evidence_inventory_members row cannot be updated';
CREATE TRIGGER `0_ct4_em_d` BEFORE DELETE ON `0_pay_ctry_evidence_inventory_members` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_evidence_inventory_members row cannot be deleted';
-- PAY-CTRY-004 END GROUP evidence

-- PAY-CTRY-004 GROUP reviews
CREATE TABLE IF NOT EXISTS `0_pay_ctry_review_decisions` (
  `review_decision_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `evidence_inventory_id` bigint(20) unsigned NOT NULL,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `review_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reviewer_id` bigint(20) unsigned NOT NULL,
  `reviewer_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `independence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `decision` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_item_id` bigint(20) unsigned NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `decision_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `decided_at` datetime NOT NULL,
  PRIMARY KEY (`review_decision_id`),
  UNIQUE KEY `uq_pct4_rd_sha` (`decision_sha256`),
  UNIQUE KEY `uq_pct4_rd_once` (`pack_version_id`,`review_type`,`decision_sha256`),
  KEY `ix_pct4_rd_inventory` (`evidence_inventory_id`,`review_type`),
  KEY `fk_pct4_rd_evidence` (`evidence_item_id`),
  CONSTRAINT `fk_pct4_rd_inventory` FOREIGN KEY (`evidence_inventory_id`) REFERENCES `0_pay_ctry_evidence_inventories` (`evidence_inventory_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_rd_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_rd_evidence` FOREIGN KEY (`evidence_item_id`) REFERENCES `0_pay_ctry_evidence_items` (`evidence_item_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_rd_u` BEFORE UPDATE ON `0_pay_ctry_review_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_review_decisions row cannot be updated';
CREATE TRIGGER `0_ct4_rd_d` BEFORE DELETE ON `0_pay_ctry_review_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_review_decisions row cannot be deleted';
-- PAY-CTRY-004 END GROUP reviews

-- PAY-CTRY-004 GROUP parallel
CREATE TABLE IF NOT EXISTS `0_pay_ctry_parallel_run_evidence` (
  `parallel_evidence_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `evidence_inventory_id` bigint(20) unsigned NOT NULL,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `runner_identity` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `test_identity` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `test_version` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `fixture_identity` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `executed_at` datetime NOT NULL,
  `result_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `expected_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `observed_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `acceptance_criteria_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `accepted` tinyint(1) unsigned NOT NULL,
  `synthetic` tinyint(1) unsigned NOT NULL,
  `engineering_only` tinyint(1) unsigned NOT NULL,
  `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `recorded_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`parallel_evidence_id`),
  UNIQUE KEY `uq_pct4_pr_sha` (`evidence_sha256`),
  KEY `ix_pct4_pr_pack` (`pack_version_id`,`executed_at`),
  KEY `ix_pct4_pr_inventory` (`evidence_inventory_id`,`executed_at`),
  CONSTRAINT `fk_pct4_pr_inventory` FOREIGN KEY (`evidence_inventory_id`) REFERENCES `0_pay_ctry_evidence_inventories` (`evidence_inventory_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_pr_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_pr_u` BEFORE UPDATE ON `0_pay_ctry_parallel_run_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_parallel_run_evidence row cannot be updated';
CREATE TRIGGER `0_ct4_pr_d` BEFORE DELETE ON `0_pay_ctry_parallel_run_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_parallel_run_evidence row cannot be deleted';
-- PAY-CTRY-004 END GROUP parallel

-- PAY-CTRY-004 GROUP certification
CREATE TABLE IF NOT EXISTS `0_pay_ctry_certification_signing_keys` (
  `certification_signing_key_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `key_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `actor_id` bigint(20) unsigned NOT NULL,
  `actor_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `algorithm` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `public_key_pem` text NOT NULL,
  `public_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `valid_from` datetime NOT NULL,
  `valid_to` datetime NULL,
  `key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `imported_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`certification_signing_key_id`),
  UNIQUE KEY `uq_pct4_sk_key_id` (`key_id`),
  UNIQUE KEY `uq_pct4_sk_public` (`public_key_sha256`),
  UNIQUE KEY `uq_pct4_sk_sha` (`key_sha256`),
  KEY `ix_pct4_sk_actor` (`actor_id`,`valid_from`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_sk_u` BEFORE UPDATE ON `0_pay_ctry_certification_signing_keys` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_signing_keys row cannot be updated';
CREATE TRIGGER `0_ct4_sk_d` BEFORE DELETE ON `0_pay_ctry_certification_signing_keys` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_signing_keys row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_certification_key_revocations` (
  `key_revocation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `certification_signing_key_id` bigint(20) unsigned NOT NULL,
  `effective_at` datetime NOT NULL,
  `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revocation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revoked_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`key_revocation_id`),
  UNIQUE KEY `uq_pct4_kr_key` (`certification_signing_key_id`),
  UNIQUE KEY `uq_pct4_kr_sha` (`revocation_sha256`),
  CONSTRAINT `fk_pct4_kr_key` FOREIGN KEY (`certification_signing_key_id`) REFERENCES `0_pay_ctry_certification_signing_keys` (`certification_signing_key_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_kr_u` BEFORE UPDATE ON `0_pay_ctry_certification_key_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_key_revocations row cannot be updated';
CREATE TRIGGER `0_ct4_kr_d` BEFORE DELETE ON `0_pay_ctry_certification_key_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_key_revocations row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_certification_events` (
  `certification_event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `certification_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `event_no` int(10) unsigned NOT NULL,
  `predecessor_event_id` bigint(20) unsigned NULL,
  `predecessor_decision_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `evidence_inventory_id` bigint(20) unsigned NOT NULL,
  `registry_version_id` bigint(20) unsigned NOT NULL,
  `parallel_evidence_id` bigint(20) unsigned NULL,
  `from_status` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `to_status` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `jurisdiction` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `review_chain_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `claim_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `valid_from` datetime NULL,
  `expires_at` datetime NULL,
  `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `decision_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `actor_id` bigint(20) unsigned NOT NULL,
  `actor_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `assurance_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `certification_signing_key_id` bigint(20) unsigned NULL,
  `signature_algorithm` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `signed_at` datetime NULL,
  `signature_base64` text NULL,
  `signature_payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`certification_event_id`),
  UNIQUE KEY `uq_pct4_ce_event` (`certification_key`,`event_no`),
  UNIQUE KEY `uq_pct4_ce_decision` (`decision_sha256`),
  UNIQUE KEY `uq_pct4_ce_predecessor` (`predecessor_event_id`),
  KEY `ix_pct4_ce_pack` (`pack_version_id`,`to_status`),
  KEY `fk_pct4_ce_inventory` (`evidence_inventory_id`),
  KEY `fk_pct4_ce_registry` (`registry_version_id`),
  KEY `fk_pct4_ce_parallel` (`parallel_evidence_id`),
  KEY `fk_pct4_ce_signing` (`certification_signing_key_id`),
  CONSTRAINT `fk_pct4_ce_predecessor` FOREIGN KEY (`predecessor_event_id`) REFERENCES `0_pay_ctry_certification_events` (`certification_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_ce_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_ce_inventory` FOREIGN KEY (`evidence_inventory_id`) REFERENCES `0_pay_ctry_evidence_inventories` (`evidence_inventory_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_ce_registry` FOREIGN KEY (`registry_version_id`) REFERENCES `0_pay_ctry_capability_contract_versions` (`registry_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_ce_parallel` FOREIGN KEY (`parallel_evidence_id`) REFERENCES `0_pay_ctry_parallel_run_evidence` (`parallel_evidence_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_ce_signing` FOREIGN KEY (`certification_signing_key_id`) REFERENCES `0_pay_ctry_certification_signing_keys` (`certification_signing_key_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_ce_u` BEFORE UPDATE ON `0_pay_ctry_certification_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_events row cannot be updated';
CREATE TRIGGER `0_ct4_ce_d` BEFORE DELETE ON `0_pay_ctry_certification_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_events row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_pay_ctry_certification_claims` (
  `certification_claim_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `certification_event_id` bigint(20) unsigned NOT NULL,
  `jurisdiction` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `company_id` bigint(20) unsigned NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `effective_from` datetime NOT NULL,
  `effective_to` datetime NOT NULL,
  `payroll_type` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `employee_category` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `filing_capability` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `payment_capability` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `host_version` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `capability_registry_version` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `limitations` text NOT NULL,
  `claim_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`certification_claim_id`),
  UNIQUE KEY `uq_pct4_cc_sha` (`claim_scope_sha256`),
  KEY `ix_pct4_cc_event` (`certification_event_id`,`effective_to`),
  KEY `ix_pct4_cc_scope` (`jurisdiction`,`scope_type`,`company_id`,`legal_entity_id`),
  CONSTRAINT `fk_pct4_cc_event` FOREIGN KEY (`certification_event_id`) REFERENCES `0_pay_ctry_certification_events` (`certification_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_cc_u` BEFORE UPDATE ON `0_pay_ctry_certification_claims` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_claims row cannot be updated';
CREATE TRIGGER `0_ct4_cc_d` BEFORE DELETE ON `0_pay_ctry_certification_claims` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_claims row cannot be deleted';
-- PAY-CTRY-004 END GROUP certification

-- PAY-CTRY-004 GROUP publication
CREATE TABLE IF NOT EXISTS `0_pay_ctry_publication_records` (
  `publication_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `certification_event_id` bigint(20) unsigned NOT NULL,
  `certification_claim_id` bigint(20) unsigned NOT NULL,
  `publication_event` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `predecessor_publication_id` bigint(20) unsigned NULL,
  `published_at` datetime NOT NULL,
  `support_until` datetime NULL,
  `publication_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `actor_id` bigint(20) unsigned NOT NULL,
  `actor_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `assurance_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`publication_id`),
  UNIQUE KEY `uq_pct4_pb_sha` (`publication_sha256`),
  KEY `ix_pct4_pb_event` (`certification_event_id`,`publication_event`),
  KEY `fk_pct4_pb_claim` (`certification_claim_id`),
  KEY `fk_pct4_pb_pred` (`predecessor_publication_id`),
  CONSTRAINT `fk_pct4_pb_event` FOREIGN KEY (`certification_event_id`) REFERENCES `0_pay_ctry_certification_events` (`certification_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_pb_claim` FOREIGN KEY (`certification_claim_id`) REFERENCES `0_pay_ctry_certification_claims` (`certification_claim_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_pb_pred` FOREIGN KEY (`predecessor_publication_id`) REFERENCES `0_pay_ctry_publication_records` (`publication_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_pb_u` BEFORE UPDATE ON `0_pay_ctry_publication_records` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_publication_records row cannot be updated';
CREATE TRIGGER `0_ct4_pb_d` BEFORE DELETE ON `0_pay_ctry_publication_records` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_publication_records row cannot be deleted';
-- PAY-CTRY-004 END GROUP publication

-- PAY-CTRY-004 GROUP emergency
CREATE TABLE IF NOT EXISTS `0_pay_ctry_certification_emergency_actions` (
  `emergency_action_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `certification_event_id` bigint(20) unsigned NOT NULL,
  `certification_claim_id` bigint(20) unsigned NULL,
  `action_type` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_at` datetime NOT NULL,
  `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `affected_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `follow_up_required` tinyint(1) unsigned NOT NULL,
  `assurance_event_id` bigint(20) unsigned NULL,
  `action_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `acted_by` bigint(20) unsigned NOT NULL,
  `actor_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`emergency_action_id`),
  UNIQUE KEY `uq_pct4_ea_sha` (`action_sha256`),
  KEY `ix_pct4_ea_event` (`certification_event_id`,`effective_at`),
  KEY `fk_pct4_ea_claim` (`certification_claim_id`),
  CONSTRAINT `fk_pct4_ea_event` FOREIGN KEY (`certification_event_id`) REFERENCES `0_pay_ctry_certification_events` (`certification_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_ea_claim` FOREIGN KEY (`certification_claim_id`) REFERENCES `0_pay_ctry_certification_claims` (`certification_claim_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_ea_u` BEFORE UPDATE ON `0_pay_ctry_certification_emergency_actions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_emergency_actions row cannot be updated';
CREATE TRIGGER `0_ct4_ea_d` BEFORE DELETE ON `0_pay_ctry_certification_emergency_actions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_emergency_actions row cannot be deleted';
-- PAY-CTRY-004 END GROUP emergency

-- PAY-CTRY-004 GROUP raci
CREATE TABLE IF NOT EXISTS `0_pay_ctry_certification_raci_assignments` (
  `raci_assignment_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `governance_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `principal_id` bigint(20) unsigned NOT NULL,
  `responsibility` char(1) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `jurisdiction` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `valid_from` datetime NOT NULL,
  `valid_to` datetime NULL,
  `assignment_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `assigned_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`raci_assignment_id`),
  UNIQUE KEY `uq_pct4_ra_sha` (`assignment_sha256`),
  KEY `ix_pct4_ra_role` (`governance_role`,`principal_id`),
  KEY `ix_pct4_ra_scope` (`jurisdiction`,`valid_from`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_ra_u` BEFORE UPDATE ON `0_pay_ctry_certification_raci_assignments` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_raci_assignments row cannot be updated';
CREATE TRIGGER `0_ct4_ra_d` BEFORE DELETE ON `0_pay_ctry_certification_raci_assignments` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_raci_assignments row cannot be deleted';
-- PAY-CTRY-004 END GROUP raci

-- PAY-CTRY-004 GROUP recovery
CREATE TABLE IF NOT EXISTS `0_pay_ctry_certification_recovery_records` (
  `recovery_record_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `certification_event_id` bigint(20) unsigned NOT NULL,
  `predecessor_recovery_id` bigint(20) unsigned NULL,
  `recovery_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `observed_state_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `expected_state_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reconciliation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `decision` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `recovered_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`recovery_record_id`),
  UNIQUE KEY `uq_pct4_rr_sha` (`reconciliation_sha256`),
  KEY `ix_pct4_rr_event` (`certification_event_id`,`created_at`),
  KEY `fk_pct4_rr_pred` (`predecessor_recovery_id`),
  CONSTRAINT `fk_pct4_rr_event` FOREIGN KEY (`certification_event_id`) REFERENCES `0_pay_ctry_certification_events` (`certification_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct4_rr_pred` FOREIGN KEY (`predecessor_recovery_id`) REFERENCES `0_pay_ctry_certification_recovery_records` (`recovery_record_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct4_rr_u` BEFORE UPDATE ON `0_pay_ctry_certification_recovery_records` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_recovery_records row cannot be updated';
CREATE TRIGGER `0_ct4_rr_d` BEFORE DELETE ON `0_pay_ctry_certification_recovery_records` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-004 immutable pay_ctry_certification_recovery_records row cannot be deleted';
-- PAY-CTRY-004 END GROUP recovery

-- PAY-CTRY-007 GROUP catalog_notice
CREATE TABLE IF NOT EXISTS `0_pay_ctry_catalog_releases` (
  `catalog_release_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `catalog_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `release_no` int(10) unsigned NOT NULL,
  `predecessor_catalog_release_id` bigint(20) unsigned NULL,
  `predecessor_release_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `catalog_root_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `released_at` datetime NOT NULL,
  `publisher_id` bigint(20) unsigned NOT NULL,
  `signer_id` bigint(20) unsigned NOT NULL,
  `trust_key_id` bigint(20) unsigned NOT NULL,
  `signature_algorithm` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `signature_payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `signature_base64` text NOT NULL,
  `release_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `received_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`catalog_release_id`),
  UNIQUE KEY `uq_pct7_cr_release` (`catalog_code`,`release_no`),
  UNIQUE KEY `uq_pct7_cr_sha` (`release_sha256`),
  UNIQUE KEY `uq_pct7_cr_pred` (`predecessor_catalog_release_id`),
  KEY `ix_pct7_cr_root` (`catalog_root_sha256`,`released_at`),
  KEY `fk_pct7_cr_publisher` (`publisher_id`),
  KEY `fk_pct7_cr_signer` (`signer_id`),
  KEY `fk_pct7_cr_key` (`trust_key_id`),
  CONSTRAINT `fk_pct7_cr_pred` FOREIGN KEY (`predecessor_catalog_release_id`) REFERENCES `0_pay_ctry_catalog_releases` (`catalog_release_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct7_cr_publisher` FOREIGN KEY (`publisher_id`) REFERENCES `0_pay_ctry_publishers` (`publisher_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct7_cr_signer` FOREIGN KEY (`signer_id`) REFERENCES `0_pay_ctry_signers` (`signer_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct7_cr_key` FOREIGN KEY (`trust_key_id`) REFERENCES `0_pay_ctry_trust_keys` (`trust_key_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_cr_u` BEFORE UPDATE ON `0_pay_ctry_catalog_releases` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_catalog_releases row cannot be updated';
CREATE TRIGGER `0_ct7_cr_d` BEFORE DELETE ON `0_pay_ctry_catalog_releases` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_catalog_releases row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_ctry_catalog_release_admissions` (
  `catalog_admission_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `catalog_release_id` bigint(20) unsigned NOT NULL,
  `decision` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `signature_verified` tinyint(1) unsigned NOT NULL,
  `trust_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `maker_id` bigint(20) unsigned NOT NULL,
  `checker_id` bigint(20) unsigned NOT NULL,
  `decided_at` datetime NOT NULL,
  `admission_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`catalog_admission_id`),
  UNIQUE KEY `uq_pct7_ca_release` (`catalog_release_id`),
  UNIQUE KEY `uq_pct7_ca_sha` (`admission_sha256`),
  KEY `ix_pct7_ca_checker` (`checker_id`,`decided_at`),
  CONSTRAINT `fk_pct7_ca_release` FOREIGN KEY (`catalog_release_id`) REFERENCES `0_pay_ctry_catalog_releases` (`catalog_release_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_ca_u` BEFORE UPDATE ON `0_pay_ctry_catalog_release_admissions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_catalog_release_admissions row cannot be updated';
CREATE TRIGGER `0_ct7_ca_d` BEFORE DELETE ON `0_pay_ctry_catalog_release_admissions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_catalog_release_admissions row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_ctry_update_notices` (
  `update_notice_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `notice_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `catalog_release_id` bigint(20) unsigned NOT NULL,
  `pack_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `current_pack_version` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `current_semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `current_evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `successor_pack_version` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `successor_semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `successor_evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `severity` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `deadline_at` datetime NOT NULL,
  `required_action` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `applicability_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `impact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `dedupe_key` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `notice_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `issued_at` datetime NOT NULL,
  `created_by` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`update_notice_id`),
  UNIQUE KEY `uq_pct7_un_key` (`notice_key`),
  UNIQUE KEY `uq_pct7_un_dedupe` (`dedupe_key`),
  UNIQUE KEY `uq_pct7_un_sha` (`notice_sha256`),
  KEY `ix_pct7_un_pack` (`pack_code`,`current_pack_version`,`successor_pack_version`),
  KEY `ix_pct7_un_deadline` (`severity`,`deadline_at`),
  KEY `fk_pct7_un_release` (`catalog_release_id`),
  CONSTRAINT `fk_pct7_un_release` FOREIGN KEY (`catalog_release_id`) REFERENCES `0_pay_ctry_catalog_releases` (`catalog_release_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_un_u` BEFORE UPDATE ON `0_pay_ctry_update_notices` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notices row cannot be updated';
CREATE TRIGGER `0_ct7_un_d` BEFORE DELETE ON `0_pay_ctry_update_notices` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notices row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_ctry_update_notice_applicability` (
  `notice_applicability_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `update_notice_id` bigint(20) unsigned NOT NULL,
  `company_id` bigint(20) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `current_binding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `run_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `affected_open_run_count` int(10) unsigned NOT NULL,
  `affected_future_run_count` int(10) unsigned NOT NULL,
  `impact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `applicability_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`notice_applicability_id`),
  UNIQUE KEY `uq_pct7_na_sha` (`applicability_sha256`),
  KEY `ix_pct7_na_notice` (`update_notice_id`,`company_id`),
  KEY `ix_pct7_na_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`),
  CONSTRAINT `fk_pct7_na_notice` FOREIGN KEY (`update_notice_id`) REFERENCES `0_pay_ctry_update_notices` (`update_notice_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_na_u` BEFORE UPDATE ON `0_pay_ctry_update_notice_applicability` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_applicability row cannot be updated';
CREATE TRIGGER `0_ct7_na_d` BEFORE DELETE ON `0_pay_ctry_update_notice_applicability` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_applicability row cannot be deleted';
-- PAY-CTRY-007 END GROUP catalog_notice

-- PAY-CTRY-007 GROUP recipient_lifecycle
CREATE TABLE IF NOT EXISTS `0_pay_ctry_update_notice_audiences` (
  `notice_audience_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `update_notice_id` bigint(20) unsigned NOT NULL,
  `notice_applicability_id` bigint(20) unsigned NOT NULL,
  `audience_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `audience_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `audience_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `recipient_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `audience_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `selected_by` bigint(20) unsigned NOT NULL,
  `selected_at` datetime NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`notice_audience_id`),
  UNIQUE KEY `uq_pct7_au_key` (`audience_key`),
  UNIQUE KEY `uq_pct7_au_sha` (`audience_sha256`),
  KEY `ix_pct7_au_notice` (`update_notice_id`,`notice_applicability_id`),
  KEY `ix_pct7_au_type` (`audience_type`,`selected_at`),
  CONSTRAINT `fk_pct7_au_notice` FOREIGN KEY (`update_notice_id`) REFERENCES `0_pay_ctry_update_notices` (`update_notice_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  KEY `fk_pct7_au_app` (`notice_applicability_id`),
  CONSTRAINT `fk_pct7_au_app` FOREIGN KEY (`notice_applicability_id`) REFERENCES `0_pay_ctry_update_notice_applicability` (`notice_applicability_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_au_u` BEFORE UPDATE ON `0_pay_ctry_update_notice_audiences` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_audiences row cannot be updated';
CREATE TRIGGER `0_ct7_au_d` BEFORE DELETE ON `0_pay_ctry_update_notice_audiences` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_audiences row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_ctry_update_notice_recipient_events` (
  `recipient_event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `notice_audience_id` bigint(20) unsigned NOT NULL,
  `update_notice_id` bigint(20) unsigned NOT NULL,
  `notice_applicability_id` bigint(20) unsigned NOT NULL,
  `recipient_user_id` bigint(20) unsigned NOT NULL,
  `recipient_event_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `event_no` int(10) unsigned NOT NULL,
  `predecessor_recipient_event_id` bigint(20) unsigned NULL,
  `predecessor_recipient_event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `event_type` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `recipient_event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `acted_by` bigint(20) unsigned NOT NULL,
  `occurred_at` datetime NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`recipient_event_id`),
  UNIQUE KEY `uq_pct7_re_key` (`recipient_event_key`),
  UNIQUE KEY `uq_pct7_re_stream` (`notice_audience_id`,`recipient_user_id`,`event_no`),
  UNIQUE KEY `uq_pct7_re_pred` (`predecessor_recipient_event_id`),
  UNIQUE KEY `uq_pct7_re_sha` (`recipient_event_sha256`),
  KEY `ix_pct7_re_user` (`recipient_user_id`,`occurred_at`),
  KEY `ix_pct7_re_notice` (`update_notice_id`,`notice_applicability_id`),
  CONSTRAINT `fk_pct7_re_audience` FOREIGN KEY (`notice_audience_id`) REFERENCES `0_pay_ctry_update_notice_audiences` (`notice_audience_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct7_re_notice` FOREIGN KEY (`update_notice_id`) REFERENCES `0_pay_ctry_update_notices` (`update_notice_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  KEY `fk_pct7_re_app` (`notice_applicability_id`),
  CONSTRAINT `fk_pct7_re_app` FOREIGN KEY (`notice_applicability_id`) REFERENCES `0_pay_ctry_update_notice_applicability` (`notice_applicability_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct7_re_pred` FOREIGN KEY (`predecessor_recipient_event_id`) REFERENCES `0_pay_ctry_update_notice_recipient_events` (`recipient_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_re_u` BEFORE UPDATE ON `0_pay_ctry_update_notice_recipient_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_recipient_events row cannot be updated';
CREATE TRIGGER `0_ct7_re_d` BEFORE DELETE ON `0_pay_ctry_update_notice_recipient_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_recipient_events row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_ctry_update_notice_acknowledgements` (
  `notice_acknowledgement_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `recipient_event_id` bigint(20) unsigned NOT NULL,
  `update_notice_id` bigint(20) unsigned NOT NULL,
  `notice_applicability_id` bigint(20) unsigned NOT NULL,
  `recipient_user_id` bigint(20) unsigned NOT NULL,
  `acknowledgement_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `acknowledged_at` datetime NOT NULL,
  `acknowledgement_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `actor_id` bigint(20) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`notice_acknowledgement_id`),
  UNIQUE KEY `uq_pct7_ack_recipient` (`recipient_event_id`),
  UNIQUE KEY `uq_pct7_ack_sha` (`acknowledgement_sha256`),
  KEY `ix_pct7_ack_user` (`recipient_user_id`,`acknowledged_at`),
  KEY `ix_pct7_ack_notice` (`update_notice_id`,`notice_applicability_id`),
  CONSTRAINT `fk_pct7_ack_recipient` FOREIGN KEY (`recipient_event_id`) REFERENCES `0_pay_ctry_update_notice_recipient_events` (`recipient_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct7_ack_notice` FOREIGN KEY (`update_notice_id`) REFERENCES `0_pay_ctry_update_notices` (`update_notice_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  KEY `fk_pct7_ack_app` (`notice_applicability_id`),
  CONSTRAINT `fk_pct7_ack_app` FOREIGN KEY (`notice_applicability_id`) REFERENCES `0_pay_ctry_update_notice_applicability` (`notice_applicability_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_ak_u` BEFORE UPDATE ON `0_pay_ctry_update_notice_acknowledgements` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_acknowledgements row cannot be updated';
CREATE TRIGGER `0_ct7_ak_d` BEFORE DELETE ON `0_pay_ctry_update_notice_acknowledgements` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_acknowledgements row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_ctry_update_notice_lifecycle_events` (
  `notice_lifecycle_event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `update_notice_id` bigint(20) unsigned NOT NULL,
  `notice_applicability_id` bigint(20) unsigned NOT NULL,
  `recipient_event_id` bigint(20) unsigned NULL,
  `lifecycle_event_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `event_type` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `due_at` datetime NULL,
  `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `lifecycle_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `actor_id` bigint(20) unsigned NOT NULL,
  `occurred_at` datetime NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`notice_lifecycle_event_id`),
  UNIQUE KEY `uq_pct7_le_key` (`lifecycle_event_key`),
  UNIQUE KEY `uq_pct7_le_sha` (`lifecycle_sha256`),
  KEY `ix_pct7_le_notice` (`update_notice_id`,`notice_applicability_id`,`occurred_at`),
  KEY `ix_pct7_le_recipient` (`recipient_event_id`,`event_type`,`occurred_at`),
  CONSTRAINT `fk_pct7_le_notice` FOREIGN KEY (`update_notice_id`) REFERENCES `0_pay_ctry_update_notices` (`update_notice_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  KEY `fk_pct7_le_app` (`notice_applicability_id`),
  CONSTRAINT `fk_pct7_le_app` FOREIGN KEY (`notice_applicability_id`) REFERENCES `0_pay_ctry_update_notice_applicability` (`notice_applicability_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct7_le_recipient` FOREIGN KEY (`recipient_event_id`) REFERENCES `0_pay_ctry_update_notice_recipient_events` (`recipient_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_le_u` BEFORE UPDATE ON `0_pay_ctry_update_notice_lifecycle_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_lifecycle_events row cannot be updated';
CREATE TRIGGER `0_ct7_le_d` BEFORE DELETE ON `0_pay_ctry_update_notice_lifecycle_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_lifecycle_events row cannot be deleted';
-- PAY-CTRY-007 END GROUP recipient_lifecycle

-- PAY-CTRY-007 schema edge 1.0.827 -> 1.0.828.
-- PAY-CTRY-007 GROUP delivery_outbox
CREATE TABLE IF NOT EXISTS `0_pay_ctry_update_notice_delivery_outbox` (
  `delivery_outbox_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `recipient_event_id` bigint(20) unsigned NOT NULL,
  `update_notice_id` bigint(20) unsigned NOT NULL,
  `notice_applicability_id` bigint(20) unsigned NOT NULL,
  `recipient_user_id` bigint(20) unsigned NOT NULL,
  `outbox_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `channel` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `outbox_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `queued_by` bigint(20) unsigned NOT NULL,
  `queued_at` datetime NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`delivery_outbox_id`),
  UNIQUE KEY `uq_pct7_ob_key` (`outbox_key`),
  UNIQUE KEY `uq_pct7_ob_recipient_channel` (`recipient_event_id`,`channel`),
  UNIQUE KEY `uq_pct7_ob_sha` (`outbox_sha256`),
  KEY `ix_pct7_ob_user` (`recipient_user_id`,`channel`,`queued_at`),
  KEY `ix_pct7_ob_notice` (`update_notice_id`,`notice_applicability_id`),
  CONSTRAINT `fk_pct7_ob_recipient` FOREIGN KEY (`recipient_event_id`) REFERENCES `0_pay_ctry_update_notice_recipient_events` (`recipient_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pct7_ob_notice` FOREIGN KEY (`update_notice_id`) REFERENCES `0_pay_ctry_update_notices` (`update_notice_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  KEY `fk_pct7_ob_app` (`notice_applicability_id`),
  CONSTRAINT `fk_pct7_ob_app` FOREIGN KEY (`notice_applicability_id`) REFERENCES `0_pay_ctry_update_notice_applicability` (`notice_applicability_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_ob_u` BEFORE UPDATE ON `0_pay_ctry_update_notice_delivery_outbox` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_delivery_outbox row cannot be updated';
CREATE TRIGGER `0_ct7_ob_d` BEFORE DELETE ON `0_pay_ctry_update_notice_delivery_outbox` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_delivery_outbox row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_ctry_update_notice_delivery_attempts` (
  `delivery_attempt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `delivery_outbox_id` bigint(20) unsigned NOT NULL,
  `attempt_no` int(10) unsigned NOT NULL,
  `provider_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `delivery_status` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `result_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `error_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `delivery_attempt_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `attempted_by` bigint(20) unsigned NOT NULL,
  `attempted_at` datetime NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`delivery_attempt_id`),
  UNIQUE KEY `uq_pct7_da_attempt` (`delivery_outbox_id`,`attempt_no`),
  UNIQUE KEY `uq_pct7_da_sha` (`delivery_attempt_sha256`),
  KEY `ix_pct7_da_status` (`delivery_outbox_id`,`delivery_status`,`attempted_at`),
  CONSTRAINT `fk_pct7_da_outbox` FOREIGN KEY (`delivery_outbox_id`) REFERENCES `0_pay_ctry_update_notice_delivery_outbox` (`delivery_outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ct7_da_u` BEFORE UPDATE ON `0_pay_ctry_update_notice_delivery_attempts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_delivery_attempts row cannot be updated';
CREATE TRIGGER `0_ct7_da_d` BEFORE DELETE ON `0_pay_ctry_update_notice_delivery_attempts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-007 immutable pay_ctry_update_notice_delivery_attempts row cannot be deleted';
-- PAY-CTRY-007 END GROUP delivery_outbox

-- PAY-API-001 zero-seed security/authentication/governance foundation through 1.0.865.
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_resources` (
 `api_resource_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `resource_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `contract_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `resource_kind` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `company_scope_required` tinyint(1) unsigned NOT NULL, `object_scope_required` tinyint(1) unsigned NOT NULL, `read_capable` tinyint(1) unsigned NOT NULL, `command_capable` tinyint(1) unsigned NOT NULL, `resource_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `reviewed_by` bigint(20) unsigned NOT NULL, `approved_by` bigint(20) unsigned NOT NULL, `approved_at` datetime NOT NULL, `created_at` datetime NOT NULL, PRIMARY KEY (`api_resource_id`), UNIQUE KEY `uq_papi1_rs_key_ver` (`resource_key`,`contract_version`), UNIQUE KEY `uq_papi1_rs_sha` (`resource_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_rs_u` BEFORE UPDATE ON `0_hrm_pay_api_001_resources` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_resources row cannot be updated';
CREATE TRIGGER `0_papi1_rs_d` BEFORE DELETE ON `0_hrm_pay_api_001_resources` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_resources row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_machine_principals` (
 `api_principal_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `company_id` int(11) unsigned NOT NULL, `principal_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `display_name` varchar(160) NOT NULL, `purpose_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `principal_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `principal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `reviewed_by` bigint(20) unsigned NOT NULL, `approved_by` bigint(20) unsigned NOT NULL, `approved_at` datetime NOT NULL, `created_at` datetime NOT NULL, PRIMARY KEY (`api_principal_id`), UNIQUE KEY `uq_papi1_mp_key` (`company_id`,`principal_key`), UNIQUE KEY `uq_papi1_mp_sha` (`principal_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_principal_scopes` (
 `api_principal_scope_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `api_principal_id` bigint(20) unsigned NOT NULL, `api_resource_id` bigint(20) unsigned NOT NULL, `action_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `object_scope_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL, `object_scope_key` varchar(128) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL, `scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `reviewed_by` bigint(20) unsigned NOT NULL, `approved_by` bigint(20) unsigned NOT NULL, `approved_at` datetime NOT NULL, `created_at` datetime NOT NULL, PRIMARY KEY (`api_principal_scope_id`), UNIQUE KEY `uq_papi1_ps_sha` (`scope_sha256`), UNIQUE KEY `uq_papi1_ps_scope` (`api_principal_id`,`api_resource_id`,`action_code`,`object_scope_type`,`object_scope_key`), KEY `fk_papi1_ps_principal` (`api_principal_id`), KEY `fk_papi1_ps_resource` (`api_resource_id`), CONSTRAINT `fk_papi1_ps_principal` FOREIGN KEY (`api_principal_id`) REFERENCES `0_hrm_pay_api_001_machine_principals` (`api_principal_id`) ON UPDATE RESTRICT ON DELETE RESTRICT, CONSTRAINT `fk_papi1_ps_resource` FOREIGN KEY (`api_resource_id`) REFERENCES `0_hrm_pay_api_001_resources` (`api_resource_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_mp_u` BEFORE UPDATE ON `0_hrm_pay_api_001_machine_principals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_machine_principals row cannot be updated';
CREATE TRIGGER `0_papi1_mp_d` BEFORE DELETE ON `0_hrm_pay_api_001_machine_principals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_machine_principals row cannot be deleted';
CREATE TRIGGER `0_papi1_ps_u` BEFORE UPDATE ON `0_hrm_pay_api_001_principal_scopes` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_principal_scopes row cannot be updated';
CREATE TRIGGER `0_papi1_ps_d` BEFORE DELETE ON `0_hrm_pay_api_001_principal_scopes` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_principal_scopes row cannot be deleted';

-- PAY-API-001 GROUP credential_verifier_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_credentials` (
 `api_credential_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `api_principal_id` bigint(20) unsigned NOT NULL,
 `credential_key` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `verifier_scheme` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `secret_verifier_hash` varchar(255) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `valid_from` datetime NOT NULL, `expires_at` datetime NOT NULL,
 `credential_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL, `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`api_credential_id`), UNIQUE KEY `uq_papi1_cr_key` (`credential_key`), UNIQUE KEY `uq_papi1_cr_sha` (`credential_sha256`),
 KEY `fk_papi1_cr_principal` (`api_principal_id`),
 CONSTRAINT `fk_papi1_cr_principal` FOREIGN KEY (`api_principal_id`) REFERENCES `0_hrm_pay_api_001_machine_principals` (`api_principal_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_credential_revocations` (
 `credential_revocation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `api_credential_id` bigint(20) unsigned NOT NULL,
 `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `revocation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `revoked_by` bigint(20) unsigned NOT NULL, `revoked_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`credential_revocation_id`), UNIQUE KEY `uq_papi1_cv_credential` (`api_credential_id`), UNIQUE KEY `uq_papi1_cv_sha` (`revocation_sha256`),
 KEY `fk_papi1_cv_credential` (`api_credential_id`),
 CONSTRAINT `fk_papi1_cv_credential` FOREIGN KEY (`api_credential_id`) REFERENCES `0_hrm_pay_api_001_credentials` (`api_credential_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_cr_u` BEFORE UPDATE ON `0_hrm_pay_api_001_credentials` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_credentials row cannot be updated';
CREATE TRIGGER `0_papi1_cr_d` BEFORE DELETE ON `0_hrm_pay_api_001_credentials` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_credentials row cannot be deleted';
CREATE TRIGGER `0_papi1_cv_u` BEFORE UPDATE ON `0_hrm_pay_api_001_credential_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_credential_revocations row cannot be updated';
CREATE TRIGGER `0_papi1_cv_d` BEFORE DELETE ON `0_hrm_pay_api_001_credential_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_credential_revocations row cannot be deleted';
-- PAY-API-001 END GROUP credential_verifier_custody

-- PAY-API-001 GROUP authn_decision_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_authn_decisions` (
 `api_authn_decision_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `api_principal_id` bigint(20) unsigned DEFAULT NULL,
 `api_credential_id` bigint(20) unsigned DEFAULT NULL,
 `credential_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `outcome_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `correlation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `decision_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `occurred_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`api_authn_decision_id`), UNIQUE KEY `uq_papi1_ad_sha` (`decision_sha256`),
 UNIQUE KEY `uq_papi1_ad_corr` (`company_id`,`correlation_sha256`),
 KEY `ix_papi1_ad_company_time` (`company_id`,`occurred_at`),
 KEY `fk_papi1_ad_principal` (`api_principal_id`), KEY `fk_papi1_ad_credential` (`api_credential_id`),
 CONSTRAINT `fk_papi1_ad_principal` FOREIGN KEY (`api_principal_id`) REFERENCES `0_hrm_pay_api_001_machine_principals` (`api_principal_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_ad_credential` FOREIGN KEY (`api_credential_id`) REFERENCES `0_hrm_pay_api_001_credentials` (`api_credential_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_ad_u` BEFORE UPDATE ON `0_hrm_pay_api_001_authn_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_authn_decisions row cannot be updated';
CREATE TRIGGER `0_papi1_ad_d` BEFORE DELETE ON `0_hrm_pay_api_001_authn_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_authn_decisions row cannot be deleted';
-- PAY-API-001 END GROUP authn_decision_custody

-- PAY-API-001 GROUP provision_request_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_provision_requests` (
 `provision_request_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `target_kind` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `target_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `target_payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `requested_by` bigint(20) unsigned NOT NULL,
 `requested_at` datetime NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`provision_request_id`),
 UNIQUE KEY `uq_papi1_pr_sha` (`request_sha256`),
 KEY `ix_papi1_pr_company_kind` (`company_id`,`target_kind`,`requested_at`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_pr_u` BEFORE UPDATE ON `0_hrm_pay_api_001_provision_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_provision_requests row cannot be updated';
CREATE TRIGGER `0_papi1_pr_d` BEFORE DELETE ON `0_hrm_pay_api_001_provision_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_provision_requests row cannot be deleted';
-- PAY-API-001 END GROUP provision_request_custody

-- PAY-API-001 GROUP provision_review_approval_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_provision_reviews` (
 `provision_review_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `provision_request_id` bigint(20) unsigned NOT NULL,
 `decision_code` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `reviewed_at` datetime NOT NULL,
 `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`provision_review_id`),
 UNIQUE KEY `uq_papi1_pv_request` (`provision_request_id`),
 UNIQUE KEY `uq_papi1_pv_sha` (`review_sha256`),
 CONSTRAINT `fk_papi1_pv_request` FOREIGN KEY (`provision_request_id`) REFERENCES `0_hrm_pay_api_001_provision_requests` (`provision_request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_provision_approvals` (
 `provision_approval_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `provision_request_id` bigint(20) unsigned NOT NULL,
 `provision_review_id` bigint(20) unsigned NOT NULL,
 `decision_code` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`provision_approval_id`),
 UNIQUE KEY `uq_papi1_pa_request` (`provision_request_id`),
 UNIQUE KEY `uq_papi1_pa_review` (`provision_review_id`),
 UNIQUE KEY `uq_papi1_pa_sha` (`approval_sha256`),
 CONSTRAINT `fk_papi1_pa_request` FOREIGN KEY (`provision_request_id`) REFERENCES `0_hrm_pay_api_001_provision_requests` (`provision_request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_pa_review` FOREIGN KEY (`provision_review_id`) REFERENCES `0_hrm_pay_api_001_provision_reviews` (`provision_review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_pv_u` BEFORE UPDATE ON `0_hrm_pay_api_001_provision_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_provision_reviews row cannot be updated';
CREATE TRIGGER `0_papi1_pv_d` BEFORE DELETE ON `0_hrm_pay_api_001_provision_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_provision_reviews row cannot be deleted';
CREATE TRIGGER `0_papi1_pa_u` BEFORE UPDATE ON `0_hrm_pay_api_001_provision_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_provision_approvals row cannot be updated';
CREATE TRIGGER `0_papi1_pa_d` BEFORE DELETE ON `0_hrm_pay_api_001_provision_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_provision_approvals row cannot be deleted';
-- PAY-API-001 END GROUP provision_review_approval_custody

-- PAY-API-001 GROUP rate_limit_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_rate_limit_policies` (
 `api_rate_limit_policy_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `api_resource_id` bigint(20) unsigned NOT NULL,
 `action_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `window_seconds` int(10) unsigned NOT NULL,
 `max_requests` int(10) unsigned NOT NULL,
 `policy_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`api_rate_limit_policy_id`),
 UNIQUE KEY `uq_papi1_rlp_resource_action` (`api_resource_id`,`action_code`),
 UNIQUE KEY `uq_papi1_rlp_sha` (`policy_sha256`),
 CONSTRAINT `fk_papi1_rlp_resource` FOREIGN KEY (`api_resource_id`) REFERENCES `0_hrm_pay_api_001_resources` (`api_resource_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_rate_limit_decisions` (
 `api_rate_limit_decision_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `api_principal_id` bigint(20) unsigned NOT NULL,
 `api_resource_id` bigint(20) unsigned NOT NULL,
 `api_rate_limit_policy_id` bigint(20) unsigned NOT NULL,
 `window_start` datetime NOT NULL,
 `request_ordinal` int(10) unsigned NOT NULL,
 `outcome_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `correlation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `decision_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `occurred_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`api_rate_limit_decision_id`),
 UNIQUE KEY `uq_papi1_rld_sha` (`decision_sha256`),
 UNIQUE KEY `uq_papi1_rld_ordinal` (`api_rate_limit_policy_id`,`api_principal_id`,`window_start`,`request_ordinal`),
 KEY `ix_papi1_rld_company_time` (`company_id`,`occurred_at`),
 CONSTRAINT `fk_papi1_rld_principal` FOREIGN KEY (`api_principal_id`) REFERENCES `0_hrm_pay_api_001_machine_principals` (`api_principal_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_rld_resource` FOREIGN KEY (`api_resource_id`) REFERENCES `0_hrm_pay_api_001_resources` (`api_resource_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_rld_policy` FOREIGN KEY (`api_rate_limit_policy_id`) REFERENCES `0_hrm_pay_api_001_rate_limit_policies` (`api_rate_limit_policy_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_rlp_u` BEFORE UPDATE ON `0_hrm_pay_api_001_rate_limit_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_rate_limit_policies row cannot be updated';
CREATE TRIGGER `0_papi1_rlp_d` BEFORE DELETE ON `0_hrm_pay_api_001_rate_limit_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_rate_limit_policies row cannot be deleted';
CREATE TRIGGER `0_papi1_rld_u` BEFORE UPDATE ON `0_hrm_pay_api_001_rate_limit_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_rate_limit_decisions row cannot be updated';
CREATE TRIGGER `0_papi1_rld_d` BEFORE DELETE ON `0_hrm_pay_api_001_rate_limit_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_rate_limit_decisions row cannot be deleted';
-- PAY-API-001 END GROUP rate_limit_custody

-- PAY-API-001 GROUP provision_execution_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_provision_executions` (
 `provision_execution_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `provision_request_id` bigint(20) unsigned NOT NULL,
 `provision_approval_id` bigint(20) unsigned NOT NULL,
 `target_kind` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `target_record_id` bigint(20) unsigned NOT NULL,
 `target_payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `executor_id` bigint(20) unsigned NOT NULL,
 `execution_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `executed_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`provision_execution_id`),
 UNIQUE KEY `uq_papi1_pe_request` (`provision_request_id`),
 UNIQUE KEY `uq_papi1_pe_approval` (`provision_approval_id`),
 UNIQUE KEY `uq_papi1_pe_sha` (`execution_sha256`),
 CONSTRAINT `fk_papi1_pe_request` FOREIGN KEY (`provision_request_id`) REFERENCES `0_hrm_pay_api_001_provision_requests` (`provision_request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_pe_approval` FOREIGN KEY (`provision_approval_id`) REFERENCES `0_hrm_pay_api_001_provision_approvals` (`provision_approval_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_pe_u` BEFORE UPDATE ON `0_hrm_pay_api_001_provision_executions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_provision_executions row cannot be updated';
CREATE TRIGGER `0_papi1_pe_d` BEFORE DELETE ON `0_hrm_pay_api_001_provision_executions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_provision_executions row cannot be deleted';
-- PAY-API-001 END GROUP provision_execution_custody

-- PAY-API-001 GROUP read_request_audit_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_read_requests` (
 `api_read_request_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `api_authn_decision_id` bigint(20) unsigned DEFAULT NULL,
 `api_principal_id` bigint(20) unsigned DEFAULT NULL,
 `api_resource_id` bigint(20) unsigned DEFAULT NULL,
 `api_rate_limit_decision_id` bigint(20) unsigned DEFAULT NULL,
 `method` varchar(8) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `resource_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_target_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `outcome_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `correlation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `occurred_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`api_read_request_id`),
 UNIQUE KEY `uq_papi1_rr_corr` (`company_id`,`correlation_sha256`),
 UNIQUE KEY `uq_papi1_rr_sha` (`request_sha256`),
 KEY `fk_papi1_rr_authn` (`api_authn_decision_id`),
 KEY `fk_papi1_rr_principal` (`api_principal_id`),
 KEY `fk_papi1_rr_resource` (`api_resource_id`),
 KEY `fk_papi1_rr_rate` (`api_rate_limit_decision_id`),
 CONSTRAINT `fk_papi1_rr_authn` FOREIGN KEY (`api_authn_decision_id`) REFERENCES `0_hrm_pay_api_001_authn_decisions` (`api_authn_decision_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_rr_principal` FOREIGN KEY (`api_principal_id`) REFERENCES `0_hrm_pay_api_001_machine_principals` (`api_principal_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_rr_resource` FOREIGN KEY (`api_resource_id`) REFERENCES `0_hrm_pay_api_001_resources` (`api_resource_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_rr_rate` FOREIGN KEY (`api_rate_limit_decision_id`) REFERENCES `0_hrm_pay_api_001_rate_limit_decisions` (`api_rate_limit_decision_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_rr_u` BEFORE UPDATE ON `0_hrm_pay_api_001_read_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_read_requests row cannot be updated';
CREATE TRIGGER `0_papi1_rr_d` BEFORE DELETE ON `0_hrm_pay_api_001_read_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_read_requests row cannot be deleted';
-- PAY-API-001 END GROUP read_request_audit_custody

-- PAY-API-001 GROUP read_response_audit_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_read_responses` (
 `api_read_response_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `api_read_request_id` bigint(20) unsigned NOT NULL,
 `company_id` int(11) unsigned NOT NULL,
 `resource_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `object_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `outcome_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `row_count` int(11) unsigned NOT NULL,
 `response_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `occurred_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`api_read_response_id`),
 UNIQUE KEY `uq_papi1_rres_request` (`api_read_request_id`),
 UNIQUE KEY `uq_papi1_rres_sha` (`response_sha256`),
 CONSTRAINT `fk_papi1_rres_request` FOREIGN KEY (`api_read_request_id`) REFERENCES `0_hrm_pay_api_001_read_requests` (`api_read_request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_rres_u` BEFORE UPDATE ON `0_hrm_pay_api_001_read_responses` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_read_responses row cannot be updated';
CREATE TRIGGER `0_papi1_rres_d` BEFORE DELETE ON `0_hrm_pay_api_001_read_responses` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_read_responses row cannot be deleted';
-- PAY-API-001 END GROUP read_response_audit_custody

-- PAY-API-001 GROUP webhook_outbox_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_targets` (
 `webhook_target_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `target_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `event_type` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `contract_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `resource_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `object_scope_type` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `endpoint_config_ref_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `signing_key_ref_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `target_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_target_id`),
 UNIQUE KEY `uq_papi1_wt_key` (`company_id`,`target_key`),
 UNIQUE KEY `uq_papi1_wt_sha` (`target_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wt_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_targets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_targets row cannot be updated';
CREATE TRIGGER `0_papi1_wt_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_targets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_targets row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_events` (
 `webhook_event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `event_type` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `contract_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `resource_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `object_scope_type` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `object_scope_key` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payload_json` mediumtext NOT NULL,
 `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `dedupe_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `occurred_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_event_id`),
 UNIQUE KEY `uq_papi1_we_dedupe` (`company_id`,`dedupe_key_sha256`),
 UNIQUE KEY `uq_papi1_we_sha` (`event_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_we_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_events row cannot be updated';
CREATE TRIGGER `0_papi1_we_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_events row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_outbox` (
 `webhook_outbox_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_event_id` bigint(20) unsigned NOT NULL,
 `webhook_target_id` bigint(20) unsigned NOT NULL,
 `queue_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `outbox_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `queued_by` bigint(20) unsigned NOT NULL,
 `queued_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_outbox_id`),
 UNIQUE KEY `uq_papi1_wo_pair` (`webhook_event_id`,`webhook_target_id`),
 UNIQUE KEY `uq_papi1_wo_queue` (`queue_key_sha256`),
 UNIQUE KEY `uq_papi1_wo_sha` (`outbox_sha256`),
 CONSTRAINT `fk_papi1_wo_event` FOREIGN KEY (`webhook_event_id`) REFERENCES `0_hrm_pay_api_001_webhook_events` (`webhook_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wo_target` FOREIGN KEY (`webhook_target_id`) REFERENCES `0_hrm_pay_api_001_webhook_targets` (`webhook_target_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wo_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_outbox` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_outbox row cannot be updated';
CREATE TRIGGER `0_papi1_wo_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_outbox` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_outbox row cannot be deleted';
-- PAY-API-001 END GROUP webhook_outbox_custody

-- PAY-API-001 GROUP webhook_delivery_audit_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_delivery_attempts` (
 `webhook_delivery_attempt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_outbox_id` bigint(20) unsigned NOT NULL,
 `attempt_no` int(10) unsigned NOT NULL,
 `outcome_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `http_status_code` int(10) unsigned DEFAULT NULL,
 `provider_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `response_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `error_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `attempt_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `attempted_by` bigint(20) unsigned NOT NULL,
 `attempted_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_delivery_attempt_id`),
 UNIQUE KEY `uq_papi1_wa_attempt` (`webhook_outbox_id`,`attempt_no`),
 UNIQUE KEY `uq_papi1_wa_lineage` (`webhook_outbox_id`,`webhook_delivery_attempt_id`),
 UNIQUE KEY `uq_papi1_wa_sha` (`attempt_sha256`),
 CONSTRAINT `fk_papi1_wa_outbox` FOREIGN KEY (`webhook_outbox_id`) REFERENCES `0_hrm_pay_api_001_webhook_outbox` (`webhook_outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wa_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_delivery_attempts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_delivery_attempts row cannot be updated';
CREATE TRIGGER `0_papi1_wa_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_delivery_attempts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_delivery_attempts row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_dead_letters` (
 `webhook_dead_letter_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_outbox_id` bigint(20) unsigned NOT NULL,
 `last_attempt_id` bigint(20) unsigned NOT NULL,
 `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `dead_letter_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_by` bigint(20) unsigned NOT NULL,
 `recorded_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_dead_letter_id`),
 UNIQUE KEY `uq_papi1_wd_outbox` (`webhook_outbox_id`),
 UNIQUE KEY `uq_papi1_wd_lineage` (`webhook_dead_letter_id`,`webhook_outbox_id`,`last_attempt_id`),
 UNIQUE KEY `uq_papi1_wd_sha` (`dead_letter_sha256`),
 CONSTRAINT `fk_papi1_wd_outbox` FOREIGN KEY (`webhook_outbox_id`) REFERENCES `0_hrm_pay_api_001_webhook_outbox` (`webhook_outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wd_attempt` FOREIGN KEY (`webhook_outbox_id`,`last_attempt_id`) REFERENCES `0_hrm_pay_api_001_webhook_delivery_attempts` (`webhook_outbox_id`,`webhook_delivery_attempt_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wd_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_dead_letters` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_dead_letters row cannot be updated';
CREATE TRIGGER `0_papi1_wd_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_dead_letters` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_dead_letters row cannot be deleted';
-- PAY-API-001 END GROUP webhook_delivery_audit_custody

-- PAY-API-001 GROUP webhook_target_lifecycle_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_target_lifecycle` (
 `webhook_target_lifecycle_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `webhook_target_id` bigint(20) unsigned NOT NULL,
 `action_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `successor_target_id` bigint(20) unsigned DEFAULT NULL,
 `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `lifecycle_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `recorded_by` bigint(20) unsigned NOT NULL,
 `effective_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_target_lifecycle_id`),
 UNIQUE KEY `uq_papi1_wtl_event` (`webhook_target_id`,`effective_at`,`action_code`),
 UNIQUE KEY `uq_papi1_wtl_sha` (`lifecycle_sha256`),
 CONSTRAINT `fk_papi1_wtl_target` FOREIGN KEY (`webhook_target_id`) REFERENCES `0_hrm_pay_api_001_webhook_targets` (`webhook_target_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wtl_successor` FOREIGN KEY (`successor_target_id`) REFERENCES `0_hrm_pay_api_001_webhook_targets` (`webhook_target_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wtl_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_target_lifecycle` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_target_lifecycle row cannot be updated';
CREATE TRIGGER `0_papi1_wtl_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_target_lifecycle` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_target_lifecycle row cannot be deleted';
-- PAY-API-001 END GROUP webhook_target_lifecycle_custody

-- PAY-API-001 GROUP webhook_secret_reference_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_secret_refs` (
 `webhook_secret_ref_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `ref_kind` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_key` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `secret_ref_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `valid_from` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_secret_ref_id`),
 UNIQUE KEY `uq_papi1_wsr_ref` (`company_id`,`ref_kind`,`secret_ref_sha256`),
 UNIQUE KEY `uq_papi1_wsr_sha` (`secret_ref_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wsr_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_secret_refs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_secret_refs row cannot be updated';
CREATE TRIGGER `0_papi1_wsr_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_secret_refs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_secret_refs row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_secret_rotations` (
 `webhook_secret_rotation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `ref_kind` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `previous_secret_ref_id` bigint(20) unsigned NOT NULL,
 `successor_secret_ref_id` bigint(20) unsigned NOT NULL,
 `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `rotation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `effective_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_secret_rotation_id`),
 UNIQUE KEY `uq_papi1_wsrn_successor` (`successor_secret_ref_id`),
 UNIQUE KEY `uq_papi1_wsrn_sha` (`rotation_sha256`),
 CONSTRAINT `fk_papi1_wsrn_previous` FOREIGN KEY (`previous_secret_ref_id`) REFERENCES `0_hrm_pay_api_001_webhook_secret_refs` (`webhook_secret_ref_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wsrn_successor` FOREIGN KEY (`successor_secret_ref_id`) REFERENCES `0_hrm_pay_api_001_webhook_secret_refs` (`webhook_secret_ref_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wsrn_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_secret_rotations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_secret_rotations row cannot be updated';
CREATE TRIGGER `0_papi1_wsrn_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_secret_rotations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_secret_rotations row cannot be deleted';
-- PAY-API-001 END GROUP webhook_secret_reference_custody

-- PAY-API-001 GROUP webhook_delivery_policy_lease_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_delivery_policies` (
 `webhook_delivery_policy_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `webhook_target_id` bigint(20) unsigned NOT NULL,
 `policy_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `max_attempts` smallint(5) unsigned NOT NULL,
 `initial_backoff_seconds` int(10) unsigned NOT NULL,
 `max_backoff_seconds` int(10) unsigned NOT NULL,
 `lease_seconds` int(10) unsigned NOT NULL,
 `policy_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_delivery_policy_id`),
 UNIQUE KEY `uq_papi1_wdp_version` (`webhook_target_id`,`policy_version`),
 UNIQUE KEY `uq_papi1_wdp_sha` (`policy_sha256`),
 CONSTRAINT `fk_papi1_wdp_target` FOREIGN KEY (`webhook_target_id`) REFERENCES `0_hrm_pay_api_001_webhook_targets` (`webhook_target_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wdp_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_delivery_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_delivery_policies row cannot be updated';
CREATE TRIGGER `0_papi1_wdp_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_delivery_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_delivery_policies row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_claim_leases` (
 `webhook_claim_lease_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_outbox_id` bigint(20) unsigned NOT NULL,
 `webhook_delivery_policy_id` bigint(20) unsigned NOT NULL,
 `lease_ordinal` int(10) unsigned NOT NULL,
 `claim_token_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `claimed_by` bigint(20) unsigned NOT NULL,
 `claimed_at` datetime NOT NULL,
 `expires_at` datetime NOT NULL,
 `claim_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_claim_lease_id`),
 UNIQUE KEY `uq_papi1_wcl_ordinal` (`webhook_outbox_id`,`lease_ordinal`),
 UNIQUE KEY `uq_papi1_wcl_token` (`claim_token_sha256`),
 UNIQUE KEY `uq_papi1_wcl_sha` (`claim_sha256`),
 CONSTRAINT `fk_papi1_wcl_outbox` FOREIGN KEY (`webhook_outbox_id`) REFERENCES `0_hrm_pay_api_001_webhook_outbox` (`webhook_outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wcl_policy` FOREIGN KEY (`webhook_delivery_policy_id`) REFERENCES `0_hrm_pay_api_001_webhook_delivery_policies` (`webhook_delivery_policy_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wcl_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_claim_leases` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_claim_leases row cannot be updated';
CREATE TRIGGER `0_papi1_wcl_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_claim_leases` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_claim_leases row cannot be deleted';
-- PAY-API-001 END GROUP webhook_delivery_policy_lease_custody

-- PAY-API-001 GROUP webhook_egress_tls_policy_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_egress_tls_policies` (
 `webhook_egress_tls_policy_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `webhook_target_id` bigint(20) unsigned NOT NULL,
 `policy_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `destination_host` varchar(253) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `destination_port` smallint(5) unsigned NOT NULL,
 `scheme_code` varchar(8) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `minimum_tls_version` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `verify_peer_required` tinyint(1) unsigned NOT NULL,
 `verify_hostname_required` tinyint(1) unsigned NOT NULL,
 `policy_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_egress_tls_policy_id`),
 UNIQUE KEY `uq_papi1_wetp_version` (`webhook_target_id`,`policy_version`),
 UNIQUE KEY `uq_papi1_wetp_sha` (`policy_sha256`),
 CONSTRAINT `fk_papi1_wetp_target` FOREIGN KEY (`webhook_target_id`) REFERENCES `0_hrm_pay_api_001_webhook_targets` (`webhook_target_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wetp_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_egress_tls_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_egress_tls_policies row cannot be updated';
CREATE TRIGGER `0_papi1_wetp_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_egress_tls_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_egress_tls_policies row cannot be deleted';
-- PAY-API-001 END GROUP webhook_egress_tls_policy_custody

-- PAY-API-001 GROUP webhook_signing_profile_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_signing_profiles` (
 `webhook_signing_profile_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `webhook_target_id` bigint(20) unsigned NOT NULL,
 `webhook_secret_ref_id` bigint(20) unsigned NOT NULL,
 `profile_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `canonicalization_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `signature_algorithm` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `signature_header_name` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `timestamp_header_name` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_signing_profile_id`),
 UNIQUE KEY `uq_papi1_wsp_version` (`webhook_target_id`,`profile_version`),
 UNIQUE KEY `uq_papi1_wsp_sha` (`profile_sha256`),
 CONSTRAINT `fk_papi1_wsp_target` FOREIGN KEY (`webhook_target_id`) REFERENCES `0_hrm_pay_api_001_webhook_targets` (`webhook_target_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wsp_secret` FOREIGN KEY (`webhook_secret_ref_id`) REFERENCES `0_hrm_pay_api_001_webhook_secret_refs` (`webhook_secret_ref_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wsp_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_signing_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_signing_profiles row cannot be updated';
CREATE TRIGGER `0_papi1_wsp_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_signing_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_signing_profiles row cannot be deleted';
-- PAY-API-001 END GROUP webhook_signing_profile_custody

-- PAY-API-001 GROUP webhook_response_replay_reprocess_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_provider_responses` (
 `webhook_provider_response_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_delivery_attempt_id` bigint(20) unsigned NOT NULL,
 `http_status_code` smallint(5) unsigned NOT NULL,
 `provider_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `response_headers_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `response_body_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `response_body_bytes` int(10) unsigned NOT NULL,
 `response_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_provider_response_id`),
 UNIQUE KEY `uq_papi1_wpr_attempt` (`webhook_delivery_attempt_id`),
 UNIQUE KEY `uq_papi1_wpr_sha` (`response_sha256`),
 CONSTRAINT `fk_papi1_wpr_attempt` FOREIGN KEY (`webhook_delivery_attempt_id`) REFERENCES `0_hrm_pay_api_001_webhook_delivery_attempts` (`webhook_delivery_attempt_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wpr_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_provider_responses` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_provider_responses row cannot be updated';
CREATE TRIGGER `0_papi1_wpr_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_provider_responses` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_provider_responses row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_replay_defenses` (
 `webhook_replay_defense_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_outbox_id` bigint(20) unsigned NOT NULL,
 `replay_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `valid_until` datetime NOT NULL,
 `defense_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_by` bigint(20) unsigned NOT NULL,
 `recorded_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_replay_defense_id`),
 UNIQUE KEY `uq_papi1_wrd_outbox` (`webhook_outbox_id`),
 UNIQUE KEY `uq_papi1_wrd_key` (`replay_key_sha256`),
 UNIQUE KEY `uq_papi1_wrd_sha` (`defense_sha256`),
 CONSTRAINT `fk_papi1_wrd_outbox` FOREIGN KEY (`webhook_outbox_id`) REFERENCES `0_hrm_pay_api_001_webhook_outbox` (`webhook_outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wrd_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_replay_defenses` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_replay_defenses row cannot be updated';
CREATE TRIGGER `0_papi1_wrd_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_replay_defenses` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_replay_defenses row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_reprocess_authorizations` (
 `webhook_reprocess_authorization_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_dead_letter_id` bigint(20) unsigned NOT NULL,
 `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `requested_by` bigint(20) unsigned NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `authorization_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `approved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_reprocess_authorization_id`),
 UNIQUE KEY `uq_papi1_wra_deadletter` (`webhook_dead_letter_id`),
 UNIQUE KEY `uq_papi1_wra_lineage` (`webhook_reprocess_authorization_id`,`webhook_dead_letter_id`),
 UNIQUE KEY `uq_papi1_wra_request` (`request_sha256`),
 UNIQUE KEY `uq_papi1_wra_sha` (`authorization_sha256`),
 CONSTRAINT `fk_papi1_wra_deadletter` FOREIGN KEY (`webhook_dead_letter_id`) REFERENCES `0_hrm_pay_api_001_webhook_dead_letters` (`webhook_dead_letter_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wra_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_reprocess_authorizations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_authorizations row cannot be updated';
CREATE TRIGGER `0_papi1_wra_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_reprocess_authorizations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_authorizations row cannot be deleted';
-- PAY-API-001 END GROUP webhook_response_replay_reprocess_custody

-- PAY-API-001 GROUP webhook_retry_reservation_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_retry_dispatch_reservations` (
 `webhook_retry_dispatch_reservation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_outbox_id` bigint(20) unsigned NOT NULL,
 `previous_attempt_id` bigint(20) unsigned NOT NULL,
 `webhook_claim_lease_id` bigint(20) unsigned NOT NULL,
 `attempt_no` int(10) unsigned NOT NULL,
 `eligible_at` datetime NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `replay_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reservation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reserved_by` bigint(20) unsigned NOT NULL,
 `reserved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_retry_dispatch_reservation_id`),
 UNIQUE KEY `uq_papi1_wrr_attempt` (`webhook_outbox_id`,`attempt_no`),
 UNIQUE KEY `uq_papi1_wrr_claim` (`webhook_claim_lease_id`),
 UNIQUE KEY `uq_papi1_wrr_replay` (`replay_key_sha256`),
 UNIQUE KEY `uq_papi1_wrr_sha` (`reservation_sha256`),
 CONSTRAINT `fk_papi1_wrr_outbox` FOREIGN KEY (`webhook_outbox_id`) REFERENCES `0_hrm_pay_api_001_webhook_outbox` (`webhook_outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wrr_attempt` FOREIGN KEY (`webhook_outbox_id`,`previous_attempt_id`) REFERENCES `0_hrm_pay_api_001_webhook_delivery_attempts` (`webhook_outbox_id`,`webhook_delivery_attempt_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wrr_claim` FOREIGN KEY (`webhook_claim_lease_id`) REFERENCES `0_hrm_pay_api_001_webhook_claim_leases` (`webhook_claim_lease_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wrr_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_retry_dispatch_reservations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_retry_dispatch_reservations row cannot be updated';
CREATE TRIGGER `0_papi1_wrr_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_retry_dispatch_reservations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_retry_dispatch_reservations row cannot be deleted';
-- PAY-API-001 END GROUP webhook_retry_reservation_custody

-- PAY-API-001 GROUP webhook_reprocess_governance_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_reprocess_requests` (
 `webhook_reprocess_request_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_dead_letter_id` bigint(20) unsigned NOT NULL,
 `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `requested_by` bigint(20) unsigned NOT NULL,
 `requested_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_reprocess_request_id`),
 UNIQUE KEY `uq_papi1_wrq_sha` (`request_sha256`),
 KEY `ix_papi1_wrq_deadletter` (`webhook_dead_letter_id`),
 CONSTRAINT `fk_papi1_wrq_deadletter` FOREIGN KEY (`webhook_dead_letter_id`) REFERENCES `0_hrm_pay_api_001_webhook_dead_letters` (`webhook_dead_letter_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wrq_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_reprocess_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_requests row cannot be updated';
CREATE TRIGGER `0_papi1_wrq_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_reprocess_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_requests row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_reprocess_reviews` (
 `webhook_reprocess_review_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_reprocess_request_id` bigint(20) unsigned NOT NULL,
 `decision_code` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `reviewed_at` datetime NOT NULL,
 `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_reprocess_review_id`),
 UNIQUE KEY `uq_papi1_wrv_request` (`webhook_reprocess_request_id`),
 UNIQUE KEY `uq_papi1_wrv_pair` (`webhook_reprocess_request_id`,`webhook_reprocess_review_id`),
 UNIQUE KEY `uq_papi1_wrv_sha` (`review_sha256`),
 CONSTRAINT `fk_papi1_wrv_request` FOREIGN KEY (`webhook_reprocess_request_id`) REFERENCES `0_hrm_pay_api_001_webhook_reprocess_requests` (`webhook_reprocess_request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wrv_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_reprocess_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_reviews row cannot be updated';
CREATE TRIGGER `0_papi1_wrv_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_reprocess_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_reviews row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_reprocess_approvals` (
 `webhook_reprocess_approval_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_reprocess_request_id` bigint(20) unsigned NOT NULL,
 `webhook_reprocess_review_id` bigint(20) unsigned NOT NULL,
 `decision_code` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_reprocess_approval_id`),
 UNIQUE KEY `uq_papi1_wrp_request` (`webhook_reprocess_request_id`),
 UNIQUE KEY `uq_papi1_wrp_review` (`webhook_reprocess_review_id`),
 UNIQUE KEY `uq_papi1_wrp_sha` (`approval_sha256`),
 CONSTRAINT `fk_papi1_wrp_review` FOREIGN KEY (`webhook_reprocess_request_id`,`webhook_reprocess_review_id`) REFERENCES `0_hrm_pay_api_001_webhook_reprocess_reviews` (`webhook_reprocess_request_id`,`webhook_reprocess_review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wrp_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_reprocess_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_approvals row cannot be updated';
CREATE TRIGGER `0_papi1_wrp_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_reprocess_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_approvals row cannot be deleted';
-- PAY-API-001 END GROUP webhook_reprocess_governance_custody

-- PAY-API-001 GROUP webhook_reprocess_dispatch_reservation_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_reprocess_dispatch_reservations` (
 `webhook_reprocess_dispatch_reservation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_reprocess_authorization_id` bigint(20) unsigned NOT NULL,
 `webhook_dead_letter_id` bigint(20) unsigned NOT NULL,
 `webhook_outbox_id` bigint(20) unsigned NOT NULL,
 `previous_attempt_id` bigint(20) unsigned NOT NULL,
 `dispatch_request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `replay_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reservation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reserved_by` bigint(20) unsigned NOT NULL,
 `reserved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_reprocess_dispatch_reservation_id`),
 UNIQUE KEY `uq_papi1_wdr_auth` (`webhook_reprocess_authorization_id`),
 UNIQUE KEY `uq_papi1_wdr_deadletter` (`webhook_dead_letter_id`),
 UNIQUE KEY `uq_papi1_wdr_replay` (`replay_key_sha256`),
 UNIQUE KEY `uq_papi1_wdr_sha` (`reservation_sha256`),
 CONSTRAINT `fk_papi1_wdr_auth` FOREIGN KEY (`webhook_reprocess_authorization_id`,`webhook_dead_letter_id`) REFERENCES `0_hrm_pay_api_001_webhook_reprocess_authorizations` (`webhook_reprocess_authorization_id`,`webhook_dead_letter_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wdr_deadletter` FOREIGN KEY (`webhook_dead_letter_id`,`webhook_outbox_id`,`previous_attempt_id`) REFERENCES `0_hrm_pay_api_001_webhook_dead_letters` (`webhook_dead_letter_id`,`webhook_outbox_id`,`last_attempt_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wdr_outbox` FOREIGN KEY (`webhook_outbox_id`) REFERENCES `0_hrm_pay_api_001_webhook_outbox` (`webhook_outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_papi1_wdr_attempt` FOREIGN KEY (`webhook_outbox_id`,`previous_attempt_id`) REFERENCES `0_hrm_pay_api_001_webhook_delivery_attempts` (`webhook_outbox_id`,`webhook_delivery_attempt_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wdr_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_reprocess_dispatch_reservations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_dispatch_reservations row cannot be updated';
CREATE TRIGGER `0_papi1_wdr_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_reprocess_dispatch_reservations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_reprocess_dispatch_reservations row cannot be deleted';
-- PAY-API-001 END GROUP webhook_reprocess_dispatch_reservation_custody

-- PAY-API-001 GROUP webhook_inbound_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_inbound_sources` (
 `webhook_inbound_source_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `source_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `profile_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `event_type` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `webhook_secret_ref_id` bigint(20) unsigned NOT NULL,
 `canonicalization_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `signature_algorithm` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `signature_header_name` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `timestamp_header_name` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `max_clock_skew_seconds` int(10) unsigned NOT NULL,
 `replay_ttl_seconds` int(10) unsigned NOT NULL,
 `valid_from` datetime NOT NULL,
 `expires_at` datetime NOT NULL,
 `source_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_inbound_source_id`),
 UNIQUE KEY `uq_papi1_wis_keyver` (`company_id`,`source_key`,`profile_version`),
 UNIQUE KEY `uq_papi1_wis_sha` (`source_sha256`),
 CONSTRAINT `fk_papi1_wis_secret` FOREIGN KEY (`webhook_secret_ref_id`) REFERENCES `0_hrm_pay_api_001_webhook_secret_refs` (`webhook_secret_ref_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wis_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_inbound_sources` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_inbound_sources row cannot be updated';
CREATE TRIGGER `0_papi1_wis_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_inbound_sources` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_inbound_sources row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_inbound_receipts` (
 `webhook_inbound_receipt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_inbound_source_id` bigint(20) unsigned NOT NULL,
 `company_id` int(11) NOT NULL,
 `delivery_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_target_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `event_type_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `signature_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `timestamp_value` varchar(20) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `verification_outcome_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `replay_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `correlation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `receipt_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `received_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_inbound_receipt_id`),
 UNIQUE KEY `uq_papi1_wir_lineage` (`webhook_inbound_receipt_id`,`webhook_inbound_source_id`),
 UNIQUE KEY `uq_papi1_wir_corr` (`company_id`,`correlation_sha256`),
 UNIQUE KEY `uq_papi1_wir_sha` (`receipt_sha256`),
 CONSTRAINT `fk_papi1_wir_source` FOREIGN KEY (`webhook_inbound_source_id`) REFERENCES `0_hrm_pay_api_001_webhook_inbound_sources` (`webhook_inbound_source_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wir_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_inbound_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_inbound_receipts row cannot be updated';
CREATE TRIGGER `0_papi1_wir_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_inbound_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_inbound_receipts row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_api_001_webhook_inbound_replay_defenses` (
 `webhook_inbound_replay_defense_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `webhook_inbound_source_id` bigint(20) unsigned NOT NULL,
 `webhook_inbound_receipt_id` bigint(20) unsigned NOT NULL,
 `replay_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `valid_until` datetime NOT NULL,
 `defense_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`webhook_inbound_replay_defense_id`),
 UNIQUE KEY `uq_papi1_wid_receipt` (`webhook_inbound_receipt_id`),
 UNIQUE KEY `uq_papi1_wid_replay` (`webhook_inbound_source_id`,`replay_key_sha256`),
 UNIQUE KEY `uq_papi1_wid_sha` (`defense_sha256`),
 CONSTRAINT `fk_papi1_wid_receipt` FOREIGN KEY (`webhook_inbound_receipt_id`,`webhook_inbound_source_id`) REFERENCES `0_hrm_pay_api_001_webhook_inbound_receipts` (`webhook_inbound_receipt_id`,`webhook_inbound_source_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_papi1_wid_u` BEFORE UPDATE ON `0_hrm_pay_api_001_webhook_inbound_replay_defenses` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_inbound_replay_defenses row cannot be updated';
CREATE TRIGGER `0_papi1_wid_d` BEFORE DELETE ON `0_hrm_pay_api_001_webhook_inbound_replay_defenses` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-API-001 immutable hrm_pay_api_001_webhook_inbound_replay_defenses row cannot be deleted';
-- PAY-API-001 END GROUP webhook_inbound_custody

-- PAY-ECO-001 GROUP foundation
CREATE TABLE IF NOT EXISTS `0_pay_eco_001_publisher_profiles` (
  `publisher_profile_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `publisher_id` bigint(20) unsigned NOT NULL,
  `profile_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `identity_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `support_policy_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `security_contact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `terms_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `requested_by` bigint(20) unsigned NOT NULL,
  `requested_at` datetime NOT NULL,
  `profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`publisher_profile_id`),
  UNIQUE KEY `uq_peco1_pp_code` (`profile_code`),
  UNIQUE KEY `uq_peco1_pp_sha` (`profile_sha256`),
  KEY `ix_peco1_pp_pub` (`publisher_id`,`requested_at`),
  CONSTRAINT `fk_peco1_pp_pub` FOREIGN KEY (`publisher_id`) REFERENCES `0_pay_ctry_publishers` (`publisher_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_pp_u` BEFORE UPDATE ON `0_pay_eco_001_publisher_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_publisher_profiles row cannot be updated';
CREATE TRIGGER `0_peco1_pp_d` BEFORE DELETE ON `0_pay_eco_001_publisher_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_publisher_profiles row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_eco_001_pack_candidates` (
  `catalog_candidate_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `publisher_profile_id` bigint(20) unsigned NOT NULL,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `candidate_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `compatibility_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `certification_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `support_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `vulnerability_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revocation_state_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `sandbox_profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `submitted_by` bigint(20) unsigned NOT NULL,
  `submitted_at` datetime NOT NULL,
  `candidate_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`catalog_candidate_id`),
  UNIQUE KEY `uq_peco1_pc_code` (`candidate_code`),
  UNIQUE KEY `uq_peco1_pc_sha` (`candidate_sha256`),
  UNIQUE KEY `uq_peco1_pc_profile_pack` (`publisher_profile_id`,`pack_version_id`),
  KEY `ix_peco1_pc_pack` (`pack_version_id`,`submitted_at`),
  CONSTRAINT `fk_peco1_pc_profile` FOREIGN KEY (`publisher_profile_id`) REFERENCES `0_pay_eco_001_publisher_profiles` (`publisher_profile_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_pc_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_pc_u` BEFORE UPDATE ON `0_pay_eco_001_pack_candidates` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_pack_candidates row cannot be updated';
CREATE TRIGGER `0_peco1_pc_d` BEFORE DELETE ON `0_pay_eco_001_pack_candidates` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_pack_candidates row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_eco_001_catalog_decisions` (
  `catalog_decision_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `catalog_candidate_id` bigint(20) unsigned NOT NULL,
  `decision` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `trust_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `certification_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `compatibility_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `vulnerability_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `decision_reason_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `maker_id` bigint(20) unsigned NOT NULL,
  `checker_id` bigint(20) unsigned NOT NULL,
  `decided_at` datetime NOT NULL,
  `decision_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`catalog_decision_id`),
  UNIQUE KEY `uq_peco1_cd_candidate` (`catalog_candidate_id`),
  UNIQUE KEY `uq_peco1_cd_sha` (`decision_sha256`),
  KEY `ix_peco1_cd_checker` (`checker_id`,`decided_at`),
  CONSTRAINT `fk_peco1_cd_candidate` FOREIGN KEY (`catalog_candidate_id`) REFERENCES `0_pay_eco_001_pack_candidates` (`catalog_candidate_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_cd_u` BEFORE UPDATE ON `0_pay_eco_001_catalog_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_catalog_decisions row cannot be updated';
CREATE TRIGGER `0_peco1_cd_d` BEFORE DELETE ON `0_pay_eco_001_catalog_decisions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_catalog_decisions row cannot be deleted';
-- PAY-ECO-001 END GROUP foundation

-- PAY-ECO-001 GROUP sandbox_evaluation
CREATE TABLE IF NOT EXISTS `0_pay_eco_001_sandbox_evaluations` (
  `sandbox_evaluation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `catalog_candidate_id` bigint(20) unsigned NOT NULL,
  `sandbox_profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `conformance_suite_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `manifest_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `artifact_inventory_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `result` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `findings_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evaluated_by` bigint(20) unsigned NOT NULL,
  `evaluated_at` datetime NOT NULL,
  `evaluation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`sandbox_evaluation_id`),
  UNIQUE KEY `uq_peco1_se_candidate_profile` (`catalog_candidate_id`,`sandbox_profile_sha256`),
  UNIQUE KEY `uq_peco1_se_sha` (`evaluation_sha256`),
  KEY `ix_peco1_se_result` (`result`,`evaluated_at`),
  CONSTRAINT `fk_peco1_se_candidate` FOREIGN KEY (`catalog_candidate_id`) REFERENCES `0_pay_eco_001_pack_candidates` (`catalog_candidate_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_se_u` BEFORE UPDATE ON `0_pay_eco_001_sandbox_evaluations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_sandbox_evaluations row cannot be updated';
CREATE TRIGGER `0_peco1_se_d` BEFORE DELETE ON `0_pay_eco_001_sandbox_evaluations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_sandbox_evaluations row cannot be deleted';
-- PAY-ECO-001 END GROUP sandbox_evaluation
-- PAY-ECO-001 GROUP dependency_scan
CREATE TABLE IF NOT EXISTS `0_pay_eco_001_dependency_scans` (
  `dependency_scan_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `catalog_candidate_id` bigint(20) unsigned NOT NULL,
  `sandbox_evaluation_id` bigint(20) unsigned NOT NULL,
  `dependency_lock_id` bigint(20) unsigned NOT NULL,
  `scan_profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `scan_suite_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `dependency_lock_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `dependency_inventory_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `dependency_trust_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `publisher_vulnerability_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `dependency_result` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `vulnerability_result` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `result` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `findings_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `scanned_by` smallint(6) unsigned NOT NULL,
  `scanned_at` datetime NOT NULL,
  `scan_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`dependency_scan_id`),
  UNIQUE KEY `uq_peco1_ds_candidate_snapshot` (`catalog_candidate_id`,`scan_profile_sha256`,`dependency_trust_snapshot_sha256`),
  UNIQUE KEY `uq_peco1_ds_sha` (`scan_sha256`),
  KEY `ix_peco1_ds_result` (`result`,`scanned_at`),
  KEY `ix_peco1_ds_sandbox` (`sandbox_evaluation_id`),
  KEY `ix_peco1_ds_lock` (`dependency_lock_id`),
  CONSTRAINT `fk_peco1_ds_candidate` FOREIGN KEY (`catalog_candidate_id`) REFERENCES `0_pay_eco_001_pack_candidates` (`catalog_candidate_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_ds_sandbox` FOREIGN KEY (`sandbox_evaluation_id`) REFERENCES `0_pay_eco_001_sandbox_evaluations` (`sandbox_evaluation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_ds_lock` FOREIGN KEY (`dependency_lock_id`) REFERENCES `0_pay_ctry_dependency_locks` (`dependency_lock_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_ds_u` BEFORE UPDATE ON `0_pay_eco_001_dependency_scans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_dependency_scans row cannot be updated';
CREATE TRIGGER `0_peco1_ds_d` BEFORE DELETE ON `0_pay_eco_001_dependency_scans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_dependency_scans row cannot be deleted';
-- PAY-ECO-001 END GROUP dependency_scan

-- PAY-ECO-001 GROUP vulnerability_intelligence
CREATE TABLE IF NOT EXISTS `0_pay_eco_001_vulnerability_snapshots` (
  `vulnerability_snapshot_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `source_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `snapshot_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_authority_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `issued_at` datetime NOT NULL,
  `expires_at` datetime NOT NULL,
  `advisory_count` smallint(5) unsigned NOT NULL,
  `advisories_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `ingested_by` smallint(6) unsigned NOT NULL,
  `ingested_at` datetime NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`vulnerability_snapshot_id`),
  UNIQUE KEY `uq_peco1_vs_code` (`source_code`,`snapshot_code`),
  UNIQUE KEY `uq_peco1_vs_sha` (`snapshot_sha256`),
  KEY `ix_peco1_vs_effective` (`issued_at`,`expires_at`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_vs_u` BEFORE UPDATE ON `0_pay_eco_001_vulnerability_snapshots` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_vulnerability_snapshots row cannot be updated';
CREATE TRIGGER `0_peco1_vs_d` BEFORE DELETE ON `0_pay_eco_001_vulnerability_snapshots` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_vulnerability_snapshots row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_eco_001_vulnerability_advisories` (
  `vulnerability_advisory_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `vulnerability_snapshot_id` bigint(20) unsigned NOT NULL,
  `ordinal_no` smallint(5) unsigned NOT NULL,
  `advisory_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `package_code` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `affected_version` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `severity` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `advisory_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `advisory_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`vulnerability_advisory_id`),
  UNIQUE KEY `uq_peco1_va_snapshot_ordinal` (`vulnerability_snapshot_id`,`ordinal_no`),
  UNIQUE KEY `uq_peco1_va_snapshot_advisory` (`vulnerability_snapshot_id`,`advisory_code`,`package_code`,`affected_version`),
  UNIQUE KEY `uq_peco1_va_snapshot_sha` (`vulnerability_snapshot_id`,`advisory_sha256`),
  KEY `ix_peco1_va_subject` (`package_code`,`affected_version`),
  CONSTRAINT `fk_peco1_va_snapshot` FOREIGN KEY (`vulnerability_snapshot_id`) REFERENCES `0_pay_eco_001_vulnerability_snapshots` (`vulnerability_snapshot_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_va_u` BEFORE UPDATE ON `0_pay_eco_001_vulnerability_advisories` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_vulnerability_advisories row cannot be updated';
CREATE TRIGGER `0_peco1_va_d` BEFORE DELETE ON `0_pay_eco_001_vulnerability_advisories` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_vulnerability_advisories row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_eco_001_vulnerability_correlations` (
  `vulnerability_correlation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `dependency_scan_id` bigint(20) unsigned NOT NULL,
  `vulnerability_snapshot_id` bigint(20) unsigned NOT NULL,
  `subject_inventory_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `matched_advisories_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `result` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `max_severity` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `findings_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `correlated_by` smallint(6) unsigned NOT NULL,
  `correlated_at` datetime NOT NULL,
  `correlation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`vulnerability_correlation_id`),
  UNIQUE KEY `uq_peco1_vc_scan_snapshot` (`dependency_scan_id`,`vulnerability_snapshot_id`),
  UNIQUE KEY `uq_peco1_vc_sha` (`correlation_sha256`),
  KEY `ix_peco1_vc_result` (`result`,`correlated_at`),
  KEY `fk_peco1_vc_snapshot` (`vulnerability_snapshot_id`),
  CONSTRAINT `fk_peco1_vc_scan` FOREIGN KEY (`dependency_scan_id`) REFERENCES `0_pay_eco_001_dependency_scans` (`dependency_scan_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_vc_snapshot` FOREIGN KEY (`vulnerability_snapshot_id`) REFERENCES `0_pay_eco_001_vulnerability_snapshots` (`vulnerability_snapshot_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_vc_u` BEFORE UPDATE ON `0_pay_eco_001_vulnerability_correlations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_vulnerability_correlations row cannot be updated';
CREATE TRIGGER `0_peco1_vc_d` BEFORE DELETE ON `0_pay_eco_001_vulnerability_correlations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_vulnerability_correlations row cannot be deleted';
-- PAY-ECO-001 END GROUP vulnerability_intelligence
-- PAY-ECO-001 GROUP artifact_admission
CREATE TABLE IF NOT EXISTS `0_pay_eco_001_artifact_admissions` (
  `artifact_admission_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `catalog_candidate_id` bigint(20) unsigned NOT NULL,
  `verification_report_id` bigint(20) unsigned NOT NULL,
  `sandbox_evaluation_id` bigint(20) unsigned NOT NULL,
  `dependency_scan_id` bigint(20) unsigned NOT NULL,
  `vulnerability_correlation_id` bigint(20) unsigned NOT NULL,
  `admission_profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `manifest_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `artifact_inventory_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reproducibility_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `signature_attestation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `trust_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `result` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `admission_findings_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `admitted_by` smallint(6) unsigned NOT NULL,
  `admitted_at` datetime NOT NULL,
  `admission_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`artifact_admission_id`),
  UNIQUE KEY `uq_peco1_aa_candidate_evidence` (`catalog_candidate_id`,`verification_report_id`,`vulnerability_correlation_id`),
  UNIQUE KEY `uq_peco1_aa_sha` (`admission_sha256`),
  KEY `ix_peco1_aa_result` (`result`,`admitted_at`),
  KEY `ix_peco1_aa_report` (`verification_report_id`),
  KEY `ix_peco1_aa_sandbox` (`sandbox_evaluation_id`),
  KEY `ix_peco1_aa_scan` (`dependency_scan_id`),
  KEY `ix_peco1_aa_correlation` (`vulnerability_correlation_id`),
  CONSTRAINT `fk_peco1_aa_candidate` FOREIGN KEY (`catalog_candidate_id`) REFERENCES `0_pay_eco_001_pack_candidates` (`catalog_candidate_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_aa_report` FOREIGN KEY (`verification_report_id`) REFERENCES `0_pay_ctry_verification_reports` (`verification_report_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_aa_sandbox` FOREIGN KEY (`sandbox_evaluation_id`) REFERENCES `0_pay_eco_001_sandbox_evaluations` (`sandbox_evaluation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_aa_scan` FOREIGN KEY (`dependency_scan_id`) REFERENCES `0_pay_eco_001_dependency_scans` (`dependency_scan_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_aa_correlation` FOREIGN KEY (`vulnerability_correlation_id`) REFERENCES `0_pay_eco_001_vulnerability_correlations` (`vulnerability_correlation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_aa_u` BEFORE UPDATE ON `0_pay_eco_001_artifact_admissions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_artifact_admissions row cannot be updated';
CREATE TRIGGER `0_peco1_aa_d` BEFORE DELETE ON `0_pay_eco_001_artifact_admissions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_artifact_admissions row cannot be deleted';
-- PAY-ECO-001 END GROUP artifact_admission
-- PAY-ECO-001 GROUP catalog_publication
CREATE TABLE IF NOT EXISTS `0_pay_eco_001_catalog_publications` (
  `catalog_publication_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `catalog_candidate_id` bigint(20) unsigned NOT NULL,
  `catalog_decision_id` bigint(20) unsigned NOT NULL,
  `artifact_admission_id` bigint(20) unsigned NOT NULL,
  `certification_publication_id` bigint(20) unsigned NOT NULL,
  `catalog_release_id` bigint(20) unsigned NOT NULL,
  `catalog_admission_id` bigint(20) unsigned NOT NULL,
  `publication_profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `catalog_root_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `manifest_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `semantic_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `evidence_root` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `support_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `vulnerability_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `trust_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `published_by` bigint(20) unsigned NOT NULL,
  `published_at` datetime NOT NULL,
  `publication_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`catalog_publication_id`),
  UNIQUE KEY `uq_peco1_cp_candidate` (`catalog_candidate_id`),
  UNIQUE KEY `uq_peco1_cp_sha` (`publication_sha256`),
  KEY `ix_peco1_cp_release` (`catalog_release_id`,`published_at`),
  KEY `ix_peco1_cp_admission` (`catalog_admission_id`),
  KEY `ix_peco1_cp_certpub` (`certification_publication_id`),
  CONSTRAINT `fk_peco1_cp_candidate` FOREIGN KEY (`catalog_candidate_id`) REFERENCES `0_pay_eco_001_pack_candidates` (`catalog_candidate_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_cp_decision` FOREIGN KEY (`catalog_decision_id`) REFERENCES `0_pay_eco_001_catalog_decisions` (`catalog_decision_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_cp_artifact` FOREIGN KEY (`artifact_admission_id`) REFERENCES `0_pay_eco_001_artifact_admissions` (`artifact_admission_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_cp_certpub` FOREIGN KEY (`certification_publication_id`) REFERENCES `0_pay_ctry_publication_records` (`publication_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_cp_release` FOREIGN KEY (`catalog_release_id`) REFERENCES `0_pay_ctry_catalog_releases` (`catalog_release_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_cp_catalog_admission` FOREIGN KEY (`catalog_admission_id`) REFERENCES `0_pay_ctry_catalog_release_admissions` (`catalog_admission_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_cp_u` BEFORE UPDATE ON `0_pay_eco_001_catalog_publications` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_catalog_publications row cannot be updated';
CREATE TRIGGER `0_peco1_cp_d` BEFORE DELETE ON `0_pay_eco_001_catalog_publications` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_catalog_publications row cannot be deleted';
-- PAY-ECO-001 END GROUP catalog_publication
-- PAY-ECO-001 GROUP catalog_lifecycle
CREATE TABLE IF NOT EXISTS `0_pay_eco_001_catalog_lifecycle_events` (
  `catalog_lifecycle_event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `catalog_publication_id` bigint(20) unsigned NOT NULL,
  `source_type` varchar(40) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `certification_emergency_action_id` bigint(20) unsigned NULL,
  `publisher_revocation_id` bigint(20) unsigned NULL,
  `trust_key_revocation_id` bigint(20) unsigned NULL,
  `action_type` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_at` datetime NOT NULL,
  `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reason_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `propagated_by` smallint(6) unsigned NOT NULL,
  `propagated_at` datetime NOT NULL,
  `lifecycle_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`catalog_lifecycle_event_id`),
  UNIQUE KEY `uq_peco1_cl_sha` (`lifecycle_sha256`),
  UNIQUE KEY `uq_peco1_cl_cert_action` (`catalog_publication_id`,`certification_emergency_action_id`),
  UNIQUE KEY `uq_peco1_cl_pub_rev` (`catalog_publication_id`,`publisher_revocation_id`),
  UNIQUE KEY `uq_peco1_cl_key_rev` (`catalog_publication_id`,`trust_key_revocation_id`),
  KEY `ix_peco1_cl_publication` (`catalog_publication_id`,`effective_at`),
  KEY `ix_peco1_cl_cert_action` (`certification_emergency_action_id`),
  KEY `ix_peco1_cl_pub_rev` (`publisher_revocation_id`),
  KEY `ix_peco1_cl_key_rev` (`trust_key_revocation_id`),
  CONSTRAINT `fk_peco1_cl_publication` FOREIGN KEY (`catalog_publication_id`) REFERENCES `0_pay_eco_001_catalog_publications` (`catalog_publication_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_cl_cert_action` FOREIGN KEY (`certification_emergency_action_id`) REFERENCES `0_pay_ctry_certification_emergency_actions` (`emergency_action_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_cl_pub_rev` FOREIGN KEY (`publisher_revocation_id`) REFERENCES `0_pay_ctry_publisher_revocations` (`publisher_revocation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_cl_key_rev` FOREIGN KEY (`trust_key_revocation_id`) REFERENCES `0_pay_ctry_trust_key_revocations` (`key_revocation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_cl_u` BEFORE UPDATE ON `0_pay_eco_001_catalog_lifecycle_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_catalog_lifecycle_events row cannot be updated';
CREATE TRIGGER `0_peco1_cl_d` BEFORE DELETE ON `0_pay_eco_001_catalog_lifecycle_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_catalog_lifecycle_events row cannot be deleted';
-- PAY-ECO-001 END GROUP catalog_lifecycle
-- PAY-ECO-001 GROUP marketplace_activation
CREATE TABLE IF NOT EXISTS `0_pay_eco_001_marketplace_installations` (
  `marketplace_installation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `catalog_publication_id` bigint(20) unsigned NOT NULL,
  `site_installation_id` bigint(20) unsigned NOT NULL,
  `pack_version_id` bigint(20) unsigned NOT NULL,
  `publication_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `receipt_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `recorded_by` smallint(6) unsigned NOT NULL,
  `recorded_at` datetime NOT NULL,
  `marketplace_installation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`marketplace_installation_id`),
  UNIQUE KEY `uq_peco1_mi_pub_install` (`catalog_publication_id`,`site_installation_id`),
  UNIQUE KEY `uq_peco1_mi_sha` (`marketplace_installation_sha256`),
  KEY `ix_peco1_mi_install` (`site_installation_id`,`recorded_at`),
  KEY `ix_peco1_mi_pack` (`pack_version_id`),
  CONSTRAINT `fk_peco1_mi_publication` FOREIGN KEY (`catalog_publication_id`) REFERENCES `0_pay_eco_001_catalog_publications` (`catalog_publication_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_mi_install` FOREIGN KEY (`site_installation_id`) REFERENCES `0_pay_ctry_site_installations` (`site_installation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_mi_pack` FOREIGN KEY (`pack_version_id`) REFERENCES `0_pay_ctry_pack_versions` (`pack_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_mi_u` BEFORE UPDATE ON `0_pay_eco_001_marketplace_installations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_marketplace_installations row cannot be updated';
CREATE TRIGGER `0_peco1_mi_d` BEFORE DELETE ON `0_pay_eco_001_marketplace_installations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_marketplace_installations row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_pay_eco_001_marketplace_activations` (
  `marketplace_activation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `marketplace_installation_id` bigint(20) unsigned NOT NULL,
  `activation_id` bigint(20) unsigned NOT NULL,
  `binding_id` bigint(20) unsigned NOT NULL,
  `company_id` smallint(5) unsigned NOT NULL,
  `scope_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `legal_entity_id` bigint(20) unsigned NULL,
  `payroll_scope_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `action_type` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `activation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `binding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `recorded_by` smallint(6) unsigned NOT NULL,
  `recorded_at` datetime NOT NULL,
  `marketplace_activation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`marketplace_activation_id`),
  UNIQUE KEY `uq_peco1_ma_activation` (`activation_id`),
  UNIQUE KEY `uq_peco1_ma_binding` (`binding_id`),
  UNIQUE KEY `uq_peco1_ma_sha` (`marketplace_activation_sha256`),
  KEY `ix_peco1_ma_install` (`marketplace_installation_id`,`recorded_at`),
  KEY `ix_peco1_ma_scope` (`company_id`,`scope_type`,`legal_entity_id`,`payroll_scope_key`,`effective_from`),
  CONSTRAINT `fk_peco1_ma_market_install` FOREIGN KEY (`marketplace_installation_id`) REFERENCES `0_pay_eco_001_marketplace_installations` (`marketplace_installation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_ma_activation` FOREIGN KEY (`activation_id`) REFERENCES `0_pay_ctry_activations` (`activation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_peco1_ma_binding` FOREIGN KEY (`binding_id`) REFERENCES `0_pay_ctry_activation_bindings` (`binding_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_peco1_ma_u` BEFORE UPDATE ON `0_pay_eco_001_marketplace_activations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_marketplace_activations row cannot be updated';
CREATE TRIGGER `0_peco1_ma_d` BEFORE DELETE ON `0_pay_eco_001_marketplace_activations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-ECO-001 immutable pay_eco_001_marketplace_activations row cannot be deleted';
-- PAY-ECO-001 END GROUP marketplace_activation

-- PAY-FIL-001 GROUP obligation_source_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_obligations` (
 `filing_obligation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` bigint(20) unsigned NOT NULL, `legal_entity_id` bigint(20) unsigned NOT NULL,
 `jurisdiction_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `obligation_type` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `period_start` date NOT NULL, `period_end` date NOT NULL, `due_date` date NOT NULL,
 `filing_frequency` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `country_pack_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `country_pack_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `schema_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `schema_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `connector_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `connector_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `obligation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `prepared_by` bigint(20) unsigned NOT NULL, `prepared_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`filing_obligation_id`), UNIQUE KEY `uq_pfl1_ob_sha` (`obligation_sha256`),
 UNIQUE KEY `uq_pfl1_ob_sem` (`company_id`,`legal_entity_id`,`jurisdiction_code`,`obligation_type`,`period_end`,`country_pack_version`,`schema_version`),
 KEY `ix_pfl1_ob_due` (`company_id`,`legal_entity_id`,`due_date`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_ob_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_obligations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_obligations row cannot be updated';
CREATE TRIGGER `0_pfl1_ob_d` BEFORE DELETE ON `0_hrm_pay_fil_001_obligations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_obligations row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_source_sets` (
 `filing_source_set_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `filing_obligation_id` bigint(20) unsigned NOT NULL,
 `source_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `run_count` int(10) unsigned NOT NULL, `result_count` int(10) unsigned NOT NULL,
 `line_count` int(10) unsigned NOT NULL, `balance_count` int(10) unsigned NOT NULL, `liability_count` int(10) unsigned NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `liability_total_minor` bigint(20) NOT NULL,
 `bound_by` bigint(20) unsigned NOT NULL, `bound_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`filing_source_set_id`), UNIQUE KEY `uq_pfl1_ss_sha` (`source_set_sha256`),
 UNIQUE KEY `uq_pfl1_ss_ob` (`filing_obligation_id`,`source_set_sha256`),
 KEY `fk_pfl1_ss_ob` (`filing_obligation_id`),
 CONSTRAINT `fk_pfl1_ss_ob` FOREIGN KEY (`filing_obligation_id`) REFERENCES `0_hrm_pay_fil_001_obligations` (`filing_obligation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_ss_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_source_sets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_source_sets row cannot be updated';
CREATE TRIGGER `0_pfl1_ss_d` BEFORE DELETE ON `0_hrm_pay_fil_001_source_sets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_source_sets row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_source_links` (
 `filing_source_link_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `filing_source_set_id` bigint(20) unsigned NOT NULL, `link_no` int(10) unsigned NOT NULL,
 `source_kind` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_key` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `predecessor_source_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `run_kind` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `amount_minor` bigint(20) NOT NULL,
 `source_link_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`filing_source_link_id`), UNIQUE KEY `uq_pfl1_sl_no` (`filing_source_set_id`,`link_no`),
 UNIQUE KEY `uq_pfl1_sl_sha` (`source_link_sha256`), KEY `ix_pfl1_sl_src` (`source_kind`,`source_sha256`),
 KEY `fk_pfl1_sl_set` (`filing_source_set_id`),
 CONSTRAINT `fk_pfl1_sl_set` FOREIGN KEY (`filing_source_set_id`) REFERENCES `0_hrm_pay_fil_001_source_sets` (`filing_source_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_sl_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_source_links` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_source_links row cannot be updated';
CREATE TRIGGER `0_pfl1_sl_d` BEFORE DELETE ON `0_hrm_pay_fil_001_source_links` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_source_links row cannot be deleted';
-- PAY-FIL-001 END GROUP obligation_source_custody

-- PAY-FIL-001 GROUP internal_render_artifact
CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_artifacts` (
 `filing_artifact_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `filing_obligation_id` bigint(20) unsigned NOT NULL, `filing_source_set_id` bigint(20) unsigned NOT NULL,
 `obligation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `source_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `renderer_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `renderer_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `schema_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `schema_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `media_type` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `byte_length` bigint(20) unsigned NOT NULL, `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `rendered_by` bigint(20) unsigned NOT NULL, `rendered_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`filing_artifact_id`), UNIQUE KEY `uq_pfl1_ar_sha` (`artifact_sha256`), UNIQUE KEY `uq_pfl1_ar_set` (`filing_source_set_id`,`artifact_sha256`),
 KEY `fk_pfl1_ar_ob` (`filing_obligation_id`), KEY `fk_pfl1_ar_set` (`filing_source_set_id`),
 CONSTRAINT `fk_pfl1_ar_ob` FOREIGN KEY (`filing_obligation_id`) REFERENCES `0_hrm_pay_fil_001_obligations` (`filing_obligation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pfl1_ar_set` FOREIGN KEY (`filing_source_set_id`) REFERENCES `0_hrm_pay_fil_001_source_sets` (`filing_source_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_ar_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_artifacts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_artifacts row cannot be updated';
CREATE TRIGGER `0_pfl1_ar_d` BEFORE DELETE ON `0_hrm_pay_fil_001_artifacts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_artifacts row cannot be deleted';
-- PAY-FIL-001 END GROUP internal_render_artifact


-- PAY-FIL-001 GROUP validation_evidence
CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_validations` (
 `filing_validation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `filing_artifact_id` bigint(20) unsigned NOT NULL,
 `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `validator_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `validator_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `schema_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `schema_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `validation_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `findings_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `validation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `validated_by` bigint(20) unsigned NOT NULL, `validated_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`filing_validation_id`), UNIQUE KEY `uq_pfl1_va_sha` (`validation_sha256`), KEY `ix_pfl1_va_art` (`artifact_sha256`), KEY `fk_pfl1_va_art` (`filing_artifact_id`),
 CONSTRAINT `fk_pfl1_va_art` FOREIGN KEY (`filing_artifact_id`) REFERENCES `0_hrm_pay_fil_001_artifacts` (`filing_artifact_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_va_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_validations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_validations row cannot be updated';
CREATE TRIGGER `0_pfl1_va_d` BEFORE DELETE ON `0_hrm_pay_fil_001_validations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_validations row cannot be deleted';
-- PAY-FIL-001 END GROUP validation_evidence


-- PAY-FIL-001 GROUP official_schema_authority
CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_schema_authorities` (
 `filing_schema_authority_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL, `legal_entity_id` bigint(20) unsigned NOT NULL,
 `jurisdiction_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `obligation_type` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `country_pack_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `country_pack_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `schema_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `schema_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `schema_artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `legal_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `technical_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `certification_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `generation_allowed` tinyint(1) unsigned NOT NULL, `transmission_allowed` tinyint(1) unsigned NOT NULL,
 `connector_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `connector_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `effective_from` date NOT NULL, `effective_to` date NOT NULL, `authority_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL, `approved_by` bigint(20) unsigned NOT NULL, `approved_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`filing_schema_authority_id`), UNIQUE KEY `uq_pfl1_sa_sha` (`authority_sha256`),
 UNIQUE KEY `uq_pfl1_sa_scope` (`company_id`,`legal_entity_id`,`jurisdiction_code`,`obligation_type`,`country_pack_id`,`country_pack_version`,`schema_id`,`schema_version`,`effective_from`),
 KEY `ix_pfl1_sa_effective` (`company_id`,`legal_entity_id`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_sa_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_schema_authorities` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_schema_authorities row cannot be updated';
CREATE TRIGGER `0_pfl1_sa_d` BEFORE DELETE ON `0_hrm_pay_fil_001_schema_authorities` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_schema_authorities row cannot be deleted';
-- PAY-FIL-001 END GROUP official_schema_authority

-- PAY-FIL-001 GROUP authorization_intent
CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_authorization_intents` (
 `filing_authorization_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `filing_obligation_id` bigint(20) unsigned NOT NULL, `filing_artifact_id` bigint(20) unsigned NOT NULL,
 `filing_validation_id` bigint(20) unsigned NOT NULL, `filing_schema_authority_id` bigint(20) unsigned NOT NULL,
 `obligation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `validation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `authority_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `authorization_kind` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `predecessor_authorization_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `authorization_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `prepared_by` bigint(20) unsigned NOT NULL, `reviewed_by` bigint(20) unsigned NOT NULL, `authorized_by` bigint(20) unsigned NOT NULL,
 `authorized_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`filing_authorization_id`), UNIQUE KEY `uq_pfl1_au_sha` (`authorization_sha256`),
 UNIQUE KEY `uq_pfl1_au_art` (`filing_artifact_id`,`authorization_sha256`),
 KEY `fk_pfl1_au_ob` (`filing_obligation_id`), KEY `fk_pfl1_au_art` (`filing_artifact_id`), KEY `fk_pfl1_au_val` (`filing_validation_id`), KEY `fk_pfl1_au_sa` (`filing_schema_authority_id`),
 CONSTRAINT `fk_pfl1_au_ob` FOREIGN KEY (`filing_obligation_id`) REFERENCES `0_hrm_pay_fil_001_obligations` (`filing_obligation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pfl1_au_art` FOREIGN KEY (`filing_artifact_id`) REFERENCES `0_hrm_pay_fil_001_artifacts` (`filing_artifact_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pfl1_au_val` FOREIGN KEY (`filing_validation_id`) REFERENCES `0_hrm_pay_fil_001_validations` (`filing_validation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pfl1_au_sa` FOREIGN KEY (`filing_schema_authority_id`) REFERENCES `0_hrm_pay_fil_001_schema_authorities` (`filing_schema_authority_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_au_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_authorization_intents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_authorization_intents row cannot be updated';
CREATE TRIGGER `0_pfl1_au_d` BEFORE DELETE ON `0_hrm_pay_fil_001_authorization_intents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_authorization_intents row cannot be deleted';
-- PAY-FIL-001 END GROUP authorization_intent

-- PAY-FIL-001 GROUP tt80_semantic_source_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_tt80_taxpayer_profiles` (
 `tt80_taxpayer_profile_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `filing_obligation_id` bigint(20) unsigned NOT NULL,
 `taxpayer_tax_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `taxpayer_name` varchar(255) NOT NULL,
 `taxpayer_address` varchar(512) NOT NULL,
 `taxpayer_ward_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `taxpayer_ward_name` varchar(255) NOT NULL,
 `taxpayer_province_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `taxpayer_province_name` varchar(255) NOT NULL,
 `tax_office_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `tax_office_name` varchar(255) NOT NULL,
 `source_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `captured_by` bigint(20) unsigned NOT NULL,
 `captured_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`tt80_taxpayer_profile_id`),
 UNIQUE KEY `uq_pfl1_tp_sha` (`profile_sha256`),
 UNIQUE KEY `uq_pfl1_tp_ob_sha` (`filing_obligation_id`,`profile_sha256`),
 KEY `fk_pfl1_tp_ob` (`filing_obligation_id`),
 CONSTRAINT `fk_pfl1_tp_ob` FOREIGN KEY (`filing_obligation_id`) REFERENCES `0_hrm_pay_fil_001_obligations` (`filing_obligation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_tp_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_tt80_taxpayer_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_taxpayer_profiles row cannot be updated';
CREATE TRIGGER `0_pfl1_tp_d` BEFORE DELETE ON `0_hrm_pay_fil_001_tt80_taxpayer_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_taxpayer_profiles row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_tt80_person_facts` (
 `tt80_person_fact_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `filing_source_set_id` bigint(20) unsigned NOT NULL,
 `subject_key` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `paid_worker` tinyint(1) unsigned NOT NULL,
 `withheld_person` tinyint(1) unsigned NOT NULL,
 `tax_residency` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `employment_contract_term_class` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `filing_taxable_income_minor` bigint(20) NOT NULL,
 `withholding_subject_taxable_income_minor` bigint(20) NOT NULL,
 `personal_income_tax_withheld_minor` bigint(20) NOT NULL,
 `foreign_insurer_nonmandatory_insurance_taxable_minor` bigint(20) NOT NULL,
 `foreign_insurer_nonmandatory_insurance_withheld_minor` bigint(20) NOT NULL,
 `petroleum_contract_exempt_taxable_minor` bigint(20) NOT NULL,
 `resolution_exempt_income_minor` bigint(20) NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `fact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `captured_by` bigint(20) unsigned NOT NULL,
 `captured_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`tt80_person_fact_id`),
 UNIQUE KEY `uq_pfl1_pf_sha` (`fact_sha256`),
 UNIQUE KEY `uq_pfl1_pf_set_sub_sha` (`filing_source_set_id`,`subject_key`,`fact_sha256`),
 KEY `ix_pfl1_pf_set_sub` (`filing_source_set_id`,`subject_key`),
 KEY `fk_pfl1_pf_set` (`filing_source_set_id`),
 CONSTRAINT `fk_pfl1_pf_set` FOREIGN KEY (`filing_source_set_id`) REFERENCES `0_hrm_pay_fil_001_source_sets` (`filing_source_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_pf_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_tt80_person_facts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_person_facts row cannot be updated';
CREATE TRIGGER `0_pfl1_pf_d` BEFORE DELETE ON `0_hrm_pay_fil_001_tt80_person_facts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_person_facts row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_tt80_person_fact_links` (
 `tt80_person_fact_link_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `tt80_person_fact_id` bigint(20) unsigned NOT NULL,
 `filing_source_link_id` bigint(20) unsigned NOT NULL,
 `source_link_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `binding_role` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `binding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`tt80_person_fact_link_id`),
 UNIQUE KEY `uq_pfl1_pl_sha` (`binding_sha256`),
 UNIQUE KEY `uq_pfl1_pl_fact_link_role` (`tt80_person_fact_id`,`filing_source_link_id`,`binding_role`),
 KEY `fk_pfl1_pl_fact` (`tt80_person_fact_id`),
 KEY `fk_pfl1_pl_link` (`filing_source_link_id`),
 CONSTRAINT `fk_pfl1_pl_fact` FOREIGN KEY (`tt80_person_fact_id`) REFERENCES `0_hrm_pay_fil_001_tt80_person_facts` (`tt80_person_fact_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pfl1_pl_link` FOREIGN KEY (`filing_source_link_id`) REFERENCES `0_hrm_pay_fil_001_source_links` (`filing_source_link_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_pl_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_tt80_person_fact_links` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_person_fact_links row cannot be updated';
CREATE TRIGGER `0_pfl1_pl_d` BEFORE DELETE ON `0_hrm_pay_fil_001_tt80_person_fact_links` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_person_fact_links row cannot be deleted';
-- PAY-FIL-001 END GROUP tt80_semantic_source_custody

-- PAY-FIL-001 GROUP tt80_semantic_source_review
CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_tt80_semantic_reviews` (
 `tt80_semantic_review_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `filing_obligation_id` bigint(20) unsigned NOT NULL,
 `filing_source_set_id` bigint(20) unsigned NOT NULL,
 `tt80_taxpayer_profile_id` bigint(20) unsigned NOT NULL,
 `taxpayer_profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `expected_subject_count` int(10) unsigned NOT NULL,
 `expected_subject_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `subject_roster_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `person_fact_count` int(10) unsigned NOT NULL,
 `person_fact_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `person_fact_link_count` int(10) unsigned NOT NULL,
 `person_fact_link_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_evidence_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `maker_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `completeness_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `findings_json` varchar(1024) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `findings_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `reviewed_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`tt80_semantic_review_id`),
 UNIQUE KEY `uq_pfl1_sr_sha` (`review_sha256`),
 KEY `ix_pfl1_sr_set_status` (`filing_source_set_id`,`completeness_status`),
 KEY `fk_pfl1_sr_ob` (`filing_obligation_id`),
 KEY `fk_pfl1_sr_set` (`filing_source_set_id`),
 KEY `fk_pfl1_sr_tp` (`tt80_taxpayer_profile_id`),
 CONSTRAINT `fk_pfl1_sr_ob` FOREIGN KEY (`filing_obligation_id`) REFERENCES `0_hrm_pay_fil_001_obligations` (`filing_obligation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pfl1_sr_set` FOREIGN KEY (`filing_source_set_id`) REFERENCES `0_hrm_pay_fil_001_source_sets` (`filing_source_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pfl1_sr_tp` FOREIGN KEY (`tt80_taxpayer_profile_id`) REFERENCES `0_hrm_pay_fil_001_tt80_taxpayer_profiles` (`tt80_taxpayer_profile_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_sr_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_tt80_semantic_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_semantic_reviews row cannot be updated';
CREATE TRIGGER `0_pfl1_sr_d` BEFORE DELETE ON `0_hrm_pay_fil_001_tt80_semantic_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_semantic_reviews row cannot be deleted';
-- PAY-FIL-001 END GROUP tt80_semantic_source_review

-- PAY-FIL-001 GROUP tt80_semantic_mapping_publication
CREATE TABLE IF NOT EXISTS `0_hrm_pay_fil_001_tt80_semantic_mappings` (
 `tt80_semantic_mapping_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `tt80_semantic_review_id` bigint(20) unsigned NOT NULL,
 `filing_obligation_id` bigint(20) unsigned NOT NULL,
 `filing_source_set_id` bigint(20) unsigned NOT NULL,
 `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `mapping_contract_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `taxpayer_profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `person_fact_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `indicator_values_json` varchar(2048) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `indicator_values_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `mapping_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `published_by` bigint(20) unsigned NOT NULL,
 `published_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`tt80_semantic_mapping_id`),
 UNIQUE KEY `uq_pfl1_sm_sha` (`mapping_sha256`),
 UNIQUE KEY `uq_pfl1_sm_review` (`tt80_semantic_review_id`),
 KEY `ix_pfl1_sm_set` (`filing_source_set_id`,`tt80_semantic_mapping_id`),
 KEY `fk_pfl1_sm_ob` (`filing_obligation_id`),
 CONSTRAINT `fk_pfl1_sm_review` FOREIGN KEY (`tt80_semantic_review_id`) REFERENCES `0_hrm_pay_fil_001_tt80_semantic_reviews` (`tt80_semantic_review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pfl1_sm_ob` FOREIGN KEY (`filing_obligation_id`) REFERENCES `0_hrm_pay_fil_001_obligations` (`filing_obligation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pfl1_sm_set` FOREIGN KEY (`filing_source_set_id`) REFERENCES `0_hrm_pay_fil_001_source_sets` (`filing_source_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pfl1_sm_u` BEFORE UPDATE ON `0_hrm_pay_fil_001_tt80_semantic_mappings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_semantic_mappings row cannot be updated';
CREATE TRIGGER `0_pfl1_sm_d` BEFORE DELETE ON `0_hrm_pay_fil_001_tt80_semantic_mappings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-FIL-001 immutable hrm_pay_fil_001_tt80_semantic_mappings row cannot be deleted';
-- PAY-FIL-001 END GROUP tt80_semantic_mapping_publication

-- PAY-REC-001 GROUP reconciliation_profile_checklist_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_rec_001_profiles` (
 `reconciliation_profile_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` bigint(20) unsigned NOT NULL,
 `legal_entity_id` bigint(20) unsigned NOT NULL,
 `payroll_period_id` int(10) unsigned NOT NULL,
 `pay_core_run_id` bigint(20) unsigned NOT NULL,
 `filing_obligation_id` bigint(20) unsigned NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `policy_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `tolerance_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `rounding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `filing_completion_policy_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payroll_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `prepared_by` bigint(20) unsigned NOT NULL,
 `prepared_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`reconciliation_profile_id`),
 UNIQUE KEY `uq_pr1_pf_sha` (`profile_sha256`),
 UNIQUE KEY `uq_pr1_pf_scope` (`company_id`,`legal_entity_id`,`payroll_period_id`,`pay_core_run_id`,`filing_obligation_id`,`policy_version`,`tolerance_sha256`,`rounding_sha256`),
 KEY `ix_pr1_pf_scope` (`company_id`,`legal_entity_id`,`payroll_period_id`),
 KEY `fk_pr1_pf_run` (`pay_core_run_id`),
 KEY `fk_pr1_pf_ob` (`filing_obligation_id`),
 CONSTRAINT `fk_pr1_pf_run` FOREIGN KEY (`pay_core_run_id`) REFERENCES `0_hrm_pay_core_009_runs` (`run_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_pf_ob` FOREIGN KEY (`filing_obligation_id`) REFERENCES `0_hrm_pay_fil_001_obligations` (`filing_obligation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pr1_pf_u` BEFORE UPDATE ON `0_hrm_pay_rec_001_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_profiles row cannot be updated';
CREATE TRIGGER `0_pr1_pf_d` BEFORE DELETE ON `0_hrm_pay_rec_001_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_profiles row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_rec_001_evidence_sets` (
 `reconciliation_evidence_set_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `reconciliation_profile_id` bigint(20) unsigned NOT NULL,
 `evidence_kind` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `membership_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `item_count` int(10) unsigned NOT NULL,
 `amount_minor` bigint(20) NOT NULL,
 `status_token` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `current_evidence` tinyint(1) unsigned NOT NULL,
 `source_contract_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recomputed_by` bigint(20) unsigned NOT NULL,
 `recomputed_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`reconciliation_evidence_set_id`),
 UNIQUE KEY `uq_pr1_es_sha` (`evidence_sha256`),
 UNIQUE KEY `uq_pr1_es_scope` (`reconciliation_profile_id`,`evidence_kind`,`membership_sha256`),
 KEY `ix_pr1_es_current` (`reconciliation_profile_id`,`evidence_kind`,`current_evidence`),
 KEY `fk_pr1_es_pf` (`reconciliation_profile_id`),
 CONSTRAINT `fk_pr1_es_pf` FOREIGN KEY (`reconciliation_profile_id`) REFERENCES `0_hrm_pay_rec_001_profiles` (`reconciliation_profile_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pr1_es_u` BEFORE UPDATE ON `0_hrm_pay_rec_001_evidence_sets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_evidence_sets row cannot be updated';
CREATE TRIGGER `0_pr1_es_d` BEFORE DELETE ON `0_hrm_pay_rec_001_evidence_sets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_evidence_sets row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_rec_001_checklists` (
 `close_checklist_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `reconciliation_profile_id` bigint(20) unsigned NOT NULL,
 `payroll_evidence_set_id` bigint(20) unsigned NOT NULL,
 `gl_evidence_set_id` bigint(20) unsigned NOT NULL,
 `payment_evidence_set_id` bigint(20) unsigned NOT NULL,
 `filing_evidence_set_id` bigint(20) unsigned NOT NULL,
 `filing_completion_receipt_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `readiness_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `checklist_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `prepared_by` bigint(20) unsigned NOT NULL,
 `prepared_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`close_checklist_id`),
 UNIQUE KEY `uq_pr1_cl_sha` (`checklist_sha256`),
 UNIQUE KEY `uq_pr1_cl_ready` (`reconciliation_profile_id`,`readiness_sha256`),
 KEY `fk_pr1_cl_pf` (`reconciliation_profile_id`),
 KEY `fk_pr1_cl_pay` (`payroll_evidence_set_id`),
 KEY `fk_pr1_cl_gl` (`gl_evidence_set_id`),
 KEY `fk_pr1_cl_pmt` (`payment_evidence_set_id`),
 KEY `fk_pr1_cl_fil` (`filing_evidence_set_id`),
 CONSTRAINT `fk_pr1_cl_pf` FOREIGN KEY (`reconciliation_profile_id`) REFERENCES `0_hrm_pay_rec_001_profiles` (`reconciliation_profile_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_cl_pay` FOREIGN KEY (`payroll_evidence_set_id`) REFERENCES `0_hrm_pay_rec_001_evidence_sets` (`reconciliation_evidence_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_cl_gl` FOREIGN KEY (`gl_evidence_set_id`) REFERENCES `0_hrm_pay_rec_001_evidence_sets` (`reconciliation_evidence_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_cl_pmt` FOREIGN KEY (`payment_evidence_set_id`) REFERENCES `0_hrm_pay_rec_001_evidence_sets` (`reconciliation_evidence_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_cl_fil` FOREIGN KEY (`filing_evidence_set_id`) REFERENCES `0_hrm_pay_rec_001_evidence_sets` (`reconciliation_evidence_set_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pr1_cl_u` BEFORE UPDATE ON `0_hrm_pay_rec_001_checklists` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_checklists row cannot be updated';
CREATE TRIGGER `0_pr1_cl_d` BEFORE DELETE ON `0_hrm_pay_rec_001_checklists` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_checklists row cannot be deleted';
-- PAY-REC-001 END GROUP reconciliation_profile_checklist_custody

-- PAY-REC-001 GROUP independent_review_approval_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_rec_001_reviews` (
 `reconciliation_review_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `close_checklist_id` bigint(20) unsigned NOT NULL,
 `checklist_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `readiness_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `decision` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `review_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `reviewed_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`reconciliation_review_id`),
 UNIQUE KEY `uq_pr1_rv_checklist` (`close_checklist_id`),
 UNIQUE KEY `uq_pr1_rv_sha` (`review_sha256`),
 KEY `fk_pr1_rv_checklist` (`close_checklist_id`),
 CONSTRAINT `fk_pr1_rv_checklist` FOREIGN KEY (`close_checklist_id`) REFERENCES `0_hrm_pay_rec_001_checklists` (`close_checklist_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pr1_rv_u` BEFORE UPDATE ON `0_hrm_pay_rec_001_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_reviews row cannot be updated';
CREATE TRIGGER `0_pr1_rv_d` BEFORE DELETE ON `0_hrm_pay_rec_001_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_reviews row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_rec_001_approvals` (
 `reconciliation_approval_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `reconciliation_review_id` bigint(20) unsigned NOT NULL,
 `close_checklist_id` bigint(20) unsigned NOT NULL,
 `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `decision` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `assurance_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`reconciliation_approval_id`),
 UNIQUE KEY `uq_pr1_ap_review` (`reconciliation_review_id`),
 UNIQUE KEY `uq_pr1_ap_checklist` (`close_checklist_id`),
 UNIQUE KEY `uq_pr1_ap_sha` (`approval_sha256`),
 KEY `fk_pr1_ap_review` (`reconciliation_review_id`),
 KEY `fk_pr1_ap_checklist` (`close_checklist_id`),
 CONSTRAINT `fk_pr1_ap_review` FOREIGN KEY (`reconciliation_review_id`) REFERENCES `0_hrm_pay_rec_001_reviews` (`reconciliation_review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_ap_checklist` FOREIGN KEY (`close_checklist_id`) REFERENCES `0_hrm_pay_rec_001_checklists` (`close_checklist_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pr1_ap_u` BEFORE UPDATE ON `0_hrm_pay_rec_001_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_approvals row cannot be updated';
CREATE TRIGGER `0_pr1_ap_d` BEFORE DELETE ON `0_hrm_pay_rec_001_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_approvals row cannot be deleted';
-- PAY-REC-001 END GROUP independent_review_approval_custody

-- PAY-REC-001 GROUP development_close_state_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_rec_001_state_events` (
 `reconciliation_state_event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `reconciliation_profile_id` bigint(20) unsigned NOT NULL,
 `close_checklist_id` bigint(20) unsigned NOT NULL,
 `reconciliation_review_id` bigint(20) unsigned NOT NULL,
 `reconciliation_approval_id` bigint(20) unsigned NOT NULL,
 `company_id` int(11) unsigned NOT NULL,
 `legal_entity_id` bigint(20) unsigned NOT NULL,
 `payroll_period_id` bigint(20) unsigned NOT NULL,
 `pay_core_run_id` bigint(20) unsigned NOT NULL,
 `filing_obligation_id` bigint(20) unsigned NOT NULL,
 `event_sequence` int(11) unsigned NOT NULL,
 `prior_event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `event_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `resulting_state` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reason_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `checklist_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `transition_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `acted_by` bigint(20) unsigned NOT NULL,
 `acted_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`reconciliation_state_event_id`),
 UNIQUE KEY `uq_pr1_se_scope_seq` (`company_id`,`pay_core_run_id`,`filing_obligation_id`,`event_sequence`),
 UNIQUE KEY `uq_pr1_se_sha` (`event_sha256`),
 KEY `ix_pr1_se_scope_state` (`company_id`,`pay_core_run_id`,`filing_obligation_id`,`resulting_state`),
 KEY `fk_pr1_se_profile` (`reconciliation_profile_id`),
 KEY `fk_pr1_se_checklist` (`close_checklist_id`),
 KEY `fk_pr1_se_review` (`reconciliation_review_id`),
 KEY `fk_pr1_se_approval` (`reconciliation_approval_id`),
 KEY `fk_pr1_se_run` (`pay_core_run_id`),
 KEY `fk_pr1_se_obligation` (`filing_obligation_id`),
 CONSTRAINT `fk_pr1_se_profile` FOREIGN KEY (`reconciliation_profile_id`) REFERENCES `0_hrm_pay_rec_001_profiles` (`reconciliation_profile_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_se_checklist` FOREIGN KEY (`close_checklist_id`) REFERENCES `0_hrm_pay_rec_001_checklists` (`close_checklist_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_se_review` FOREIGN KEY (`reconciliation_review_id`) REFERENCES `0_hrm_pay_rec_001_reviews` (`reconciliation_review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_se_approval` FOREIGN KEY (`reconciliation_approval_id`) REFERENCES `0_hrm_pay_rec_001_approvals` (`reconciliation_approval_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_se_run` FOREIGN KEY (`pay_core_run_id`) REFERENCES `0_hrm_pay_core_009_runs` (`run_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pr1_se_obligation` FOREIGN KEY (`filing_obligation_id`) REFERENCES `0_hrm_pay_fil_001_obligations` (`filing_obligation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pr1_se_u` BEFORE UPDATE ON `0_hrm_pay_rec_001_state_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_state_events row cannot be updated';
CREATE TRIGGER `0_pr1_se_d` BEFORE DELETE ON `0_hrm_pay_rec_001_state_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-REC-001 immutable hrm_pay_rec_001_state_events row cannot be deleted';
-- PAY-REC-001 END GROUP development_close_state_custody

-- PAY-CON-001 GROUP provider_mapping_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_con_001_provider_profiles` (
 `provider_profile_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `provider_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `delivery_model_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `jurisdiction_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `residency_region_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `adapter_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `due_diligence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `data_residency_review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `security_review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_contract_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `requested_by` bigint(20) unsigned NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `profile_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`provider_profile_id`),
 UNIQUE KEY `uq_pcon1_pp_code` (`company_id`,`provider_code`),
 UNIQUE KEY `uq_pcon1_pp_sha` (`profile_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE IF NOT EXISTS `0_hrm_pay_con_001_mapping_versions` (
 `mapping_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `provider_profile_id` bigint(20) unsigned NOT NULL,
 `mapping_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `exchange_direction` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payload_class` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `mapping_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_schema_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `target_schema_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `mapping_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `effective_from` date NOT NULL,
 `effective_to` date DEFAULT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL,
 `mapping_version_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`mapping_version_id`),
 UNIQUE KEY `uq_pcon1_mv_keyver` (`provider_profile_id`,`mapping_key`,`mapping_version`),
 UNIQUE KEY `uq_pcon1_mv_sha` (`mapping_version_sha256`),
 KEY `fk_pcon1_mv_profile` (`provider_profile_id`),
 CONSTRAINT `fk_pcon1_mv_profile` FOREIGN KEY (`provider_profile_id`) REFERENCES `0_hrm_pay_con_001_provider_profiles` (`provider_profile_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TRIGGER `0_pcon1_pp_u` BEFORE UPDATE ON `0_hrm_pay_con_001_provider_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CON-001 immutable hrm_pay_con_001_provider_profiles row cannot be updated';
CREATE TRIGGER `0_pcon1_pp_d` BEFORE DELETE ON `0_hrm_pay_con_001_provider_profiles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CON-001 immutable hrm_pay_con_001_provider_profiles row cannot be deleted';
CREATE TRIGGER `0_pcon1_mv_u` BEFORE UPDATE ON `0_hrm_pay_con_001_mapping_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CON-001 immutable hrm_pay_con_001_mapping_versions row cannot be updated';
CREATE TRIGGER `0_pcon1_mv_d` BEFORE DELETE ON `0_hrm_pay_con_001_mapping_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CON-001 immutable hrm_pay_con_001_mapping_versions row cannot be deleted';
-- PAY-CON-001 END GROUP provider_mapping_custody

-- PAY-CON-001 GROUP provider_admission_review_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_con_001_provider_admission_reviews` (
 `provider_admission_review_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) unsigned NOT NULL,
 `provider_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `jurisdiction_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `delivery_model_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `residency_region_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `vendor_due_diligence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `legal_review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `security_review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `data_residency_review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `delivery_model_disclosure_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_contract_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_provenance_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `requested_by` bigint(20) unsigned NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `decision_code` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_at` datetime NOT NULL,
 `approved_at` datetime NOT NULL,
 `admission_review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`provider_admission_review_id`),
 UNIQUE KEY `uq_pcon1_par_hash` (`admission_review_sha256`),
 KEY `ix_pcon1_par_provider` (`company_id`,`provider_code`,`approved_at`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TRIGGER `0_pcon1_par_u` BEFORE UPDATE ON `0_hrm_pay_con_001_provider_admission_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CON-001 immutable hrm_pay_con_001_provider_admission_reviews row cannot be updated';
CREATE TRIGGER `0_pcon1_par_d` BEFORE DELETE ON `0_hrm_pay_con_001_provider_admission_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CON-001 immutable hrm_pay_con_001_provider_admission_reviews row cannot be deleted';
-- PAY-CON-001 END GROUP provider_admission_review_custody

-- PAY-GL-001 journal intent/allocation foundation 1.0.831 -> 1.0.832.
-- PAY-GL-001 GROUP journal_intent
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_journal_intents` (
 `journal_intent_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` bigint(20) unsigned NOT NULL, `legal_entity_id` bigint(20) unsigned NOT NULL,
 `payroll_group_id` bigint(20) unsigned NOT NULL, `payroll_period_id` bigint(20) unsigned NOT NULL,
 `result_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `journal_date` date NOT NULL, `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `mapping_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `line_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `allocation_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `debit_minor` bigint(20) unsigned NOT NULL, `credit_minor` bigint(20) unsigned NOT NULL,
 `journal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `prepared_by` bigint(20) unsigned NOT NULL, `prepared_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`journal_intent_id`), UNIQUE KEY `uq_pgl1_ji_sha` (`journal_sha256`),
 UNIQUE KEY `uq_pgl1_ji_result` (`result_set_sha256`,`approval_sha256`),
 KEY `ix_pgl1_ji_scope` (`legal_entity_id`,`payroll_group_id`,`payroll_period_id`), KEY `ix_pgl1_ji_date` (`journal_date`,`currency_code`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_ji_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_journal_intents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_journal_intents row cannot be updated';
CREATE TRIGGER `0_pgl1_ji_d` BEFORE DELETE ON `0_hrm_pay_gl_001_journal_intents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_journal_intents row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_journal_lines` (
 `journal_line_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `journal_intent_id` bigint(20) unsigned NOT NULL,
 `source_result_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_line_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `line_no` int(10) unsigned NOT NULL, `account_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `entry_side` varchar(8) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `amount_minor` bigint(20) unsigned NOT NULL,
 `memo_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `exception_reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
 `exception_approved_by` bigint(20) unsigned NULL,
 `mapping_rule_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `canonical_line_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`journal_line_id`), UNIQUE KEY `uq_pgl1_jl_no` (`journal_intent_id`,`line_no`), UNIQUE KEY `uq_pgl1_jl_sha` (`canonical_line_sha256`),
 KEY `ix_pgl1_jl_account` (`account_code`,`entry_side`), KEY `ix_pgl1_jl_source` (`source_result_sha256`,`source_line_key`),
 KEY `ix_pgl1_jl_mapping` (`mapping_rule_sha256`), KEY `fk_pgl1_jl_intent` (`journal_intent_id`),
 CONSTRAINT `fk_pgl1_jl_intent` FOREIGN KEY (`journal_intent_id`) REFERENCES `0_hrm_pay_gl_001_journal_intents` (`journal_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_jl_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_journal_lines` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_journal_lines row cannot be updated';
CREATE TRIGGER `0_pgl1_jl_d` BEFORE DELETE ON `0_hrm_pay_gl_001_journal_lines` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_journal_lines row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_allocations` (
 `allocation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `journal_line_id` bigint(20) unsigned NOT NULL,
 `allocation_no` int(10) unsigned NOT NULL, `allocated_amount_minor` bigint(20) unsigned NOT NULL,
 `allocation_weight_ppm` int(10) unsigned NOT NULL, `allocation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`allocation_id`), UNIQUE KEY `uq_pgl1_al_no` (`journal_line_id`,`allocation_no`), UNIQUE KEY `uq_pgl1_al_sha` (`allocation_sha256`), KEY `fk_pgl1_al_line` (`journal_line_id`),
 CONSTRAINT `fk_pgl1_al_line` FOREIGN KEY (`journal_line_id`) REFERENCES `0_hrm_pay_gl_001_journal_lines` (`journal_line_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_al_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_allocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_allocations row cannot be updated';
CREATE TRIGGER `0_pgl1_al_d` BEFORE DELETE ON `0_hrm_pay_gl_001_allocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_allocations row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_allocation_axes` (
 `allocation_axis_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `allocation_id` bigint(20) unsigned NOT NULL,
 `axis_no` int(10) unsigned NOT NULL, `axis_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `axis_value_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `axis_value_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `core_slot_hint` tinyint(3) unsigned NULL,
 `axis_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`allocation_axis_id`), UNIQUE KEY `uq_pgl1_ax_no` (`allocation_id`,`axis_no`), UNIQUE KEY `uq_pgl1_ax_code` (`allocation_id`,`axis_code`), UNIQUE KEY `uq_pgl1_ax_sha` (`axis_sha256`), KEY `fk_pgl1_ax_alloc` (`allocation_id`),
 CONSTRAINT `fk_pgl1_ax_alloc` FOREIGN KEY (`allocation_id`) REFERENCES `0_hrm_pay_gl_001_allocations` (`allocation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_ax_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_allocation_axes` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_allocation_axes row cannot be updated';
CREATE TRIGGER `0_pgl1_ax_d` BEFORE DELETE ON `0_hrm_pay_gl_001_allocation_axes` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_allocation_axes row cannot be deleted';
-- PAY-GL-001 END GROUP journal_intent

-- PAY-GL-001 completion 1.0.832 -> 1.0.837.
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_mapping_versions` (
 `mapping_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` bigint(20) unsigned NOT NULL, `legal_entity_id` bigint(20) unsigned NOT NULL,
 `mapping_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `effective_from` date NOT NULL, `effective_to` date NULL,
 `maker_id` bigint(20) unsigned NOT NULL, `checker_id` bigint(20) unsigned NOT NULL,
 `approved_at` datetime NOT NULL, `mapping_snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`mapping_version_id`), UNIQUE KEY `uq_pgl1_mv_scope` (`company_id`,`legal_entity_id`,`mapping_key`,`effective_from`),
 UNIQUE KEY `uq_pgl1_mv_sha` (`mapping_snapshot_sha256`), KEY `ix_pgl1_mv_effective` (`company_id`,`legal_entity_id`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_mv_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_mapping_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_mapping_versions row cannot be updated';
CREATE TRIGGER `0_pgl1_mv_d` BEFORE DELETE ON `0_hrm_pay_gl_001_mapping_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_mapping_versions row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_mapping_rules` (
 `mapping_rule_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `mapping_version_id` bigint(20) unsigned NOT NULL,
 `rule_no` int(10) unsigned NOT NULL, `source_kind` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `entry_side` varchar(8) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `account_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `dimension1_axis_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
 `dimension2_axis_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
 `suspense_allowed` tinyint(1) unsigned NOT NULL DEFAULT 0, `rule_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`mapping_rule_id`), UNIQUE KEY `uq_pgl1_mr_no` (`mapping_version_id`,`rule_no`),
 UNIQUE KEY `uq_pgl1_mr_sha` (`rule_sha256`), KEY `ix_pgl1_mr_source` (`source_kind`,`source_key`,`entry_side`),
 KEY `fk_pgl1_mr_version` (`mapping_version_id`),
 CONSTRAINT `fk_pgl1_mr_version` FOREIGN KEY (`mapping_version_id`) REFERENCES `0_hrm_pay_gl_001_mapping_versions` (`mapping_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_mr_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_mapping_rules` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_mapping_rules row cannot be updated';
CREATE TRIGGER `0_pgl1_mr_d` BEFORE DELETE ON `0_hrm_pay_gl_001_mapping_rules` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_mapping_rules row cannot be deleted';
-- PAY-GL-001 END GROUP mapping_governance

-- PAY-GL-001 GROUP writer_reconciliation
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_reconciliations` (
 `reconciliation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `journal_intent_id` bigint(20) unsigned NOT NULL,
 `journal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `line_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `allocation_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `native_projection_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `debit_minor` bigint(20) unsigned NOT NULL, `credit_minor` bigint(20) unsigned NOT NULL,
 `status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reconciliation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_by` bigint(20) unsigned NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`reconciliation_id`), UNIQUE KEY `uq_pgl1_rc_intent` (`journal_intent_id`),
 UNIQUE KEY `uq_pgl1_rc_sha` (`reconciliation_sha256`), KEY `fk_pgl1_rc_intent` (`journal_intent_id`),
 CONSTRAINT `fk_pgl1_rc_intent` FOREIGN KEY (`journal_intent_id`) REFERENCES `0_hrm_pay_gl_001_journal_intents` (`journal_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_rc_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_reconciliations row cannot be updated';
CREATE TRIGGER `0_pgl1_rc_d` BEFORE DELETE ON `0_hrm_pay_gl_001_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_reconciliations row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_reviews` (
 `review_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `reconciliation_id` bigint(20) unsigned NOT NULL,
 `decision` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `reviewer_id` bigint(20) unsigned NOT NULL,
 `reviewed_at` datetime NOT NULL, `review_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`review_id`), UNIQUE KEY `uq_pgl1_rv_recon` (`reconciliation_id`),
 UNIQUE KEY `uq_pgl1_rv_sha` (`review_sha256`), KEY `fk_pgl1_rv_recon` (`reconciliation_id`),
 CONSTRAINT `fk_pgl1_rv_recon` FOREIGN KEY (`reconciliation_id`) REFERENCES `0_hrm_pay_gl_001_reconciliations` (`reconciliation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_rv_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_reviews row cannot be updated';
CREATE TRIGGER `0_pgl1_rv_d` BEFORE DELETE ON `0_hrm_pay_gl_001_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_reviews row cannot be deleted';
-- PAY-GL-001 END GROUP writer_reconciliation

-- PAY-GL-001 GROUP posting_bridge
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_posting_authorities` (
 `authority_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `journal_intent_id` bigint(20) unsigned NOT NULL,
 `reconciliation_id` bigint(20) unsigned NOT NULL, `review_id` bigint(20) unsigned NOT NULL,
 `command_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `executor_id` bigint(20) unsigned NOT NULL,
 `authorized_at` datetime NOT NULL, `authority_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`authority_id`), UNIQUE KEY `uq_pgl1_pa_cmd` (`command_key_sha256`), UNIQUE KEY `uq_pgl1_pa_sha` (`authority_sha256`),
 UNIQUE KEY `uq_pgl1_pa_intent` (`journal_intent_id`), KEY `fk_pgl1_pa_recon` (`reconciliation_id`), KEY `fk_pgl1_pa_review` (`review_id`),
 CONSTRAINT `fk_pgl1_pa_intent` FOREIGN KEY (`journal_intent_id`) REFERENCES `0_hrm_pay_gl_001_journal_intents` (`journal_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pgl1_pa_recon` FOREIGN KEY (`reconciliation_id`) REFERENCES `0_hrm_pay_gl_001_reconciliations` (`reconciliation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pgl1_pa_review` FOREIGN KEY (`review_id`) REFERENCES `0_hrm_pay_gl_001_reviews` (`review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_pa_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_posting_authorities` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_posting_authorities row cannot be updated';
CREATE TRIGGER `0_pgl1_pa_d` BEFORE DELETE ON `0_hrm_pay_gl_001_posting_authorities` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_posting_authorities row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_gl_postings` (
 `posting_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `journal_intent_id` bigint(20) unsigned NOT NULL,
 `authority_id` bigint(20) unsigned NOT NULL, `posting_kind` varchar(8) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `predecessor_posting_id` bigint(20) unsigned NULL, `effect_key` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `gl_type` int(11) NOT NULL, `gl_trans_no` bigint(20) unsigned NOT NULL, `journal_date` date NOT NULL,
 `posting_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `posted_by` bigint(20) unsigned NOT NULL,
 `posted_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`posting_id`), UNIQUE KEY `uq_pgl1_gp_effect` (`effect_key`), UNIQUE KEY `uq_pgl1_gp_sha` (`posting_sha256`),
 UNIQUE KEY `uq_pgl1_gp_gl` (`gl_type`,`gl_trans_no`), KEY `ix_pgl1_gp_intent` (`journal_intent_id`,`posting_kind`),
 KEY `fk_pgl1_gp_auth` (`authority_id`), KEY `fk_pgl1_gp_pred` (`predecessor_posting_id`),
 CONSTRAINT `fk_pgl1_gp_intent` FOREIGN KEY (`journal_intent_id`) REFERENCES `0_hrm_pay_gl_001_journal_intents` (`journal_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pgl1_gp_auth` FOREIGN KEY (`authority_id`) REFERENCES `0_hrm_pay_gl_001_posting_authorities` (`authority_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pgl1_gp_pred` FOREIGN KEY (`predecessor_posting_id`) REFERENCES `0_hrm_pay_gl_001_gl_postings` (`posting_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_gp_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_gl_postings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_gl_postings row cannot be updated';
CREATE TRIGGER `0_pgl1_gp_d` BEFORE DELETE ON `0_hrm_pay_gl_001_gl_postings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_gl_postings row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_gl_posting_lines` (
 `posting_line_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `posting_id` bigint(20) unsigned NOT NULL,
 `journal_line_id` bigint(20) unsigned NOT NULL, `allocation_id` bigint(20) unsigned NOT NULL,
 `core_dimension_id` bigint(20) unsigned NOT NULL DEFAULT 0, `core_dimension2_id` bigint(20) unsigned NOT NULL DEFAULT 0,
 `gl_counter` bigint(20) unsigned NOT NULL, `source_amount_minor` bigint(20) unsigned NOT NULL,
 `home_amount_minor` bigint(20) NOT NULL, `projection_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`posting_line_id`), UNIQUE KEY `uq_pgl1_gpl_alloc` (`posting_id`,`allocation_id`),
 UNIQUE KEY `uq_pgl1_gpl_counter` (`gl_counter`), UNIQUE KEY `uq_pgl1_gpl_sha` (`projection_sha256`),
 KEY `fk_pgl1_gpl_post` (`posting_id`), KEY `fk_pgl1_gpl_line` (`journal_line_id`), KEY `fk_pgl1_gpl_alloc` (`allocation_id`),
 CONSTRAINT `fk_pgl1_gpl_post` FOREIGN KEY (`posting_id`) REFERENCES `0_hrm_pay_gl_001_gl_postings` (`posting_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pgl1_gpl_line` FOREIGN KEY (`journal_line_id`) REFERENCES `0_hrm_pay_gl_001_journal_lines` (`journal_line_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pgl1_gpl_alloc` FOREIGN KEY (`allocation_id`) REFERENCES `0_hrm_pay_gl_001_allocations` (`allocation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_gpl_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_gl_posting_lines` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_gl_posting_lines row cannot be updated';
CREATE TRIGGER `0_pgl1_gpl_d` BEFORE DELETE ON `0_hrm_pay_gl_001_gl_posting_lines` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_gl_posting_lines row cannot be deleted';
-- PAY-GL-001 END GROUP posting_bridge

-- PAY-GL-001 GROUP reversal_recovery
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_recovery_commands` (
 `recovery_command_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `company_id` bigint(20) unsigned NOT NULL,
 `journal_intent_id` bigint(20) unsigned NOT NULL, `target_posting_id` bigint(20) unsigned NOT NULL,
 `command_kind` varchar(8) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recovery_date` date NOT NULL, `command_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `maker_id` bigint(20) unsigned NOT NULL, `reviewer_id` bigint(20) unsigned NOT NULL, `approved_at` datetime NOT NULL,
 `command_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`recovery_command_id`), UNIQUE KEY `uq_pgl1_gc_cmd` (`command_key_sha256`), UNIQUE KEY `uq_pgl1_gc_sha` (`command_sha256`),
 KEY `ix_pgl1_gc_target` (`target_posting_id`,`command_kind`), KEY `fk_pgl1_gc_intent` (`journal_intent_id`),
 CONSTRAINT `fk_pgl1_gc_intent` FOREIGN KEY (`journal_intent_id`) REFERENCES `0_hrm_pay_gl_001_journal_intents` (`journal_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pgl1_gc_target` FOREIGN KEY (`target_posting_id`) REFERENCES `0_hrm_pay_gl_001_gl_postings` (`posting_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_gc_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_recovery_commands` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_recovery_commands row cannot be updated';
CREATE TRIGGER `0_pgl1_gc_d` BEFORE DELETE ON `0_hrm_pay_gl_001_recovery_commands` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_recovery_commands row cannot be deleted';
CREATE TABLE IF NOT EXISTS `0_hrm_pay_gl_001_reversal_repost_links` (
 `recovery_link_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT, `recovery_command_id` bigint(20) unsigned NOT NULL,
 `predecessor_posting_id` bigint(20) unsigned NOT NULL, `successor_posting_id` bigint(20) unsigned NOT NULL,
 `link_kind` varchar(8) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `effect_key` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`recovery_link_id`), UNIQUE KEY `uq_pgl1_gr_cmd` (`recovery_command_id`),
 UNIQUE KEY `uq_pgl1_gr_effect` (`effect_key`), UNIQUE KEY `uq_pgl1_gr_succ` (`successor_posting_id`),
 KEY `fk_pgl1_gr_pred` (`predecessor_posting_id`), KEY `fk_pgl1_gr_succ` (`successor_posting_id`),
 CONSTRAINT `fk_pgl1_gr_cmd` FOREIGN KEY (`recovery_command_id`) REFERENCES `0_hrm_pay_gl_001_recovery_commands` (`recovery_command_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pgl1_gr_pred` FOREIGN KEY (`predecessor_posting_id`) REFERENCES `0_hrm_pay_gl_001_gl_postings` (`posting_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_pgl1_gr_succ` FOREIGN KEY (`successor_posting_id`) REFERENCES `0_hrm_pay_gl_001_gl_postings` (`posting_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pgl1_gr_u` BEFORE UPDATE ON `0_hrm_pay_gl_001_reversal_repost_links` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_reversal_repost_links row cannot be updated';
CREATE TRIGGER `0_pgl1_gr_d` BEFORE DELETE ON `0_hrm_pay_gl_001_reversal_repost_links` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-GL-001 immutable hrm_pay_gl_001_reversal_repost_links row cannot be deleted';
-- PAY-GL-001 END GROUP reversal_recovery

-- PAY-GLB-001 S39 native immutable custody; 1.0.1066 -> 1.0.1067.
-- Zero seed. No native producer, payroll business approval or financial writer.

CREATE TABLE `0_hrm_pay_glb_001_native_executions` (
  `native_execution_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `company_id` int unsigned NOT NULL,
  `legal_entity_id` int unsigned NOT NULL,
  `payroll_group_id` bigint unsigned NOT NULL,
  `group_version_id` bigint unsigned NOT NULL,
  `payroll_period_id` int unsigned NOT NULL,
  `calendar_period_id` bigint unsigned NOT NULL,
  `source_kind` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `producer_contract_version` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `producer_event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `native_execution_key` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revision_no` bigint unsigned NOT NULL,
  `predecessor_execution_id` bigint unsigned NULL,
  `joint_core009_run_id` bigint unsigned NULL,
  `joint_core009_state_version` bigint unsigned NULL,
  `joint_core009_state_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `joint_producer_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `member_count` int unsigned NOT NULL,
  `member_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `core010_result_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `gross_8` decimal(38,8) NOT NULL,
  `deduction_8` decimal(38,8) NOT NULL,
  `net_8` decimal(38,8) NOT NULL,
  `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `maker_id` int unsigned NOT NULL,
  `produced_at_utc` datetime NOT NULL,
  `execution_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `receipt_json` longtext CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT current_timestamp(),
  PRIMARY KEY (`native_execution_id`),
  UNIQUE KEY `uq_pgn_e_key` (`native_execution_key`),
  UNIQUE KEY `uq_pgn_e_sha` (`execution_sha256`),
  UNIQUE KEY `uq_pgn_e_revision` (`company_id`,`legal_entity_id`,`payroll_group_id`,`payroll_period_id`,`revision_no`),
  UNIQUE KEY `uq_pgn_e_predecessor` (`predecessor_execution_id`),
  UNIQUE KEY `uq_pgn_e_joint` (`joint_core009_run_id`),
  CONSTRAINT `0_fk_pgn_e_predecessor` FOREIGN KEY (`predecessor_execution_id`) REFERENCES `0_hrm_pay_glb_001_native_executions` (`native_execution_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_e_joint` FOREIGN KEY (`joint_core009_run_id`) REFERENCES `0_hrm_pay_core_009_runs` (`run_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_ck_pgn_e_0` CHECK (member_count > 0 AND revision_no > 0 AND maker_id > 0),
  CONSTRAINT `0_ck_pgn_e_1` CHECK (gross_8 - deduction_8 = net_8),
  CONSTRAINT `0_ck_pgn_e_2` CHECK (source_kind = 'GOVERNED_NATIVE_V1' AND joint_core009_run_id IS NULL AND joint_core009_state_version IS NULL AND joint_core009_state_sha256 IS NULL AND joint_producer_sha256 IS NULL OR source_kind = 'JOINT_CORE009_V1' AND joint_core009_run_id IS NOT NULL AND joint_core009_state_version IS NOT NULL AND joint_core009_state_sha256 IS NOT NULL AND joint_producer_sha256 IS NOT NULL),
  CONSTRAINT `0_ck_pgn_e_3` CHECK (JSON_VALID(receipt_json))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_glb_001_native_members` (
  `native_member_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `native_execution_id` bigint unsigned NOT NULL,
  `ordinal_no` int unsigned NOT NULL,
  `payroll_relationship_id` bigint unsigned NOT NULL,
  `assignment_id` bigint unsigned NULL,
  `core004_snapshot_id` bigint unsigned NOT NULL,
  `core004_result_id` bigint unsigned NOT NULL,
  `snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `result_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `line_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `trace_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `joint_core009_run_item_id` bigint unsigned NULL,
  `joint_core009_document_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `cross_domain_parity_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `member_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `receipt_json` longtext CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT current_timestamp(),
  PRIMARY KEY (`native_member_id`),
  UNIQUE KEY `uq_pgn_m_0` (`native_execution_id`,`ordinal_no`),
  UNIQUE KEY `uq_pgn_m_1` (`native_execution_id`,`payroll_relationship_id`),
  UNIQUE KEY `uq_pgn_m_2` (`native_execution_id`,`core004_snapshot_id`),
  UNIQUE KEY `uq_pgn_m_3` (`native_execution_id`,`core004_result_id`),
  UNIQUE KEY `uq_pgn_m_4` (`native_execution_id`,`joint_core009_run_item_id`),
  UNIQUE KEY `uq_pgn_m_sha` (`member_sha256`),
  KEY `ix_pgn_m_snapshot` (`core004_snapshot_id`),
  KEY `ix_pgn_m_result` (`core004_result_id`),
  KEY `ix_pgn_m_item` (`joint_core009_run_item_id`),
  CONSTRAINT `0_fk_pgn_m_execution` FOREIGN KEY (`native_execution_id`) REFERENCES `0_hrm_pay_glb_001_native_executions` (`native_execution_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_m_snapshot` FOREIGN KEY (`core004_snapshot_id`) REFERENCES `0_hrm_pay_core_004_snapshots` (`snapshot_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_m_result` FOREIGN KEY (`core004_result_id`) REFERENCES `0_hrm_pay_core_004_results` (`result_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_m_item` FOREIGN KEY (`joint_core009_run_item_id`) REFERENCES `0_hrm_pay_core_009_items` (`run_item_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_ck_pgn_m_0` CHECK (ordinal_no > 0),
  CONSTRAINT `0_ck_pgn_m_1` CHECK (joint_core009_run_item_id IS NULL AND joint_core009_document_sha256 IS NULL AND cross_domain_parity_sha256 IS NULL OR joint_core009_run_item_id IS NOT NULL AND joint_core009_document_sha256 IS NOT NULL AND cross_domain_parity_sha256 IS NOT NULL),
  CONSTRAINT `0_ck_pgn_m_2` CHECK (JSON_VALID(receipt_json))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_glb_001_native_selection_events` (
  `selection_event_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `company_id` int unsigned NOT NULL,
  `legal_entity_id` int unsigned NOT NULL,
  `payroll_group_id` bigint unsigned NOT NULL,
  `group_version_id` bigint unsigned NOT NULL,
  `payroll_period_id` int unsigned NOT NULL,
  `calendar_period_id` bigint unsigned NOT NULL,
  `sequence_no` bigint unsigned NOT NULL,
  `predecessor_selection_event_id` bigint unsigned NULL,
  `predecessor_selection_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `event_kind` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `native_execution_id` bigint unsigned NULL,
  `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `maker_id` int unsigned NOT NULL,
  `checker_id` int unsigned NOT NULL,
  `command_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `selection_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `occurred_at_utc` datetime NOT NULL,
  `receipt_json` longtext CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT current_timestamp(),
  PRIMARY KEY (`selection_event_id`),
  UNIQUE KEY `uq_pgn_s_seq` (`company_id`,`legal_entity_id`,`payroll_group_id`,`payroll_period_id`,`sequence_no`),
  UNIQUE KEY `uq_pgn_s_sha` (`selection_sha256`),
  UNIQUE KEY `uq_pgn_s_cmd` (`company_id`,`legal_entity_id`,`payroll_group_id`,`payroll_period_id`,`command_key_sha256`),
  UNIQUE KEY `uq_pgn_s_pred` (`predecessor_selection_event_id`),
  KEY `ix_pgn_s_execution` (`native_execution_id`),
  CONSTRAINT `0_fk_pgn_s_pred` FOREIGN KEY (`predecessor_selection_event_id`) REFERENCES `0_hrm_pay_glb_001_native_selection_events` (`selection_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_s_execution` FOREIGN KEY (`native_execution_id`) REFERENCES `0_hrm_pay_glb_001_native_executions` (`native_execution_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_ck_pgn_s_0` CHECK (sequence_no > 0 AND maker_id > 0 AND checker_id > 0 AND maker_id <> checker_id),
  CONSTRAINT `0_ck_pgn_s_1` CHECK (event_kind = 'select' AND native_execution_id IS NOT NULL OR event_kind IN ('suspend','revoke') AND native_execution_id IS NULL),
  CONSTRAINT `0_ck_pgn_s_2` CHECK (sequence_no = 1 AND predecessor_selection_event_id IS NULL AND predecessor_selection_sha256 IS NULL OR sequence_no > 1 AND predecessor_selection_event_id IS NOT NULL AND predecessor_selection_sha256 IS NOT NULL),
  CONSTRAINT `0_ck_pgn_s_3` CHECK (JSON_VALID(receipt_json))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_glb_001_native_approval_bindings` (
  `approval_binding_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `selection_event_id` bigint unsigned NOT NULL,
  `native_execution_id` bigint unsigned NOT NULL,
  `approval_intent_id` bigint unsigned NOT NULL,
  `approval_id` bigint unsigned NOT NULL,
  `intent_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `result_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `projection_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `cutover_transition_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `maker_id` int unsigned NOT NULL,
  `approver_id` int unsigned NOT NULL,
  `binder_id` int unsigned NOT NULL,
  `command_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `binding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `receipt_json` longtext CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT current_timestamp(),
  PRIMARY KEY (`approval_binding_id`),
  UNIQUE KEY `uq_pgn_a_sel` (`selection_event_id`),
  UNIQUE KEY `uq_pgn_a_approval` (`approval_id`),
  UNIQUE KEY `uq_pgn_a_sha` (`binding_sha256`),
  KEY `ix_pgn_a_execution` (`native_execution_id`),
  KEY `ix_pgn_a_intent` (`approval_intent_id`),
  KEY `ix_pgn_a_cmd` (`command_key_sha256`),
  CONSTRAINT `0_fk_pgn_a_sel` FOREIGN KEY (`selection_event_id`) REFERENCES `0_hrm_pay_glb_001_native_selection_events` (`selection_event_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_a_execution` FOREIGN KEY (`native_execution_id`) REFERENCES `0_hrm_pay_glb_001_native_executions` (`native_execution_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_a_intent` FOREIGN KEY (`approval_intent_id`) REFERENCES `0_hrm_pay_core_010_approval_intents` (`approval_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_a_approval` FOREIGN KEY (`approval_id`) REFERENCES `0_hrm_pay_core_010_approvals` (`approval_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_ck_pgn_a_0` CHECK (maker_id > 0 AND approver_id > 0 AND binder_id > 0 AND maker_id <> approver_id),
  CONSTRAINT `0_ck_pgn_a_1` CHECK (JSON_VALID(receipt_json))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_glb_001_native_gl_bindings` (
  `gl_binding_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `approval_binding_id` bigint unsigned NOT NULL,
  `journal_intent_id` bigint unsigned NOT NULL,
  `reconciliation_id` bigint unsigned NOT NULL,
  `review_id` bigint unsigned NOT NULL,
  `posting_authority_id` bigint unsigned NOT NULL,
  `posting_id` bigint unsigned NOT NULL,
  `journal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `posting_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reconciliation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `posting_kind` varchar(8) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `predecessor_posting_id` bigint unsigned NULL,
  `native_gl_effect_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `command_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `gl_binding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `bound_by` int unsigned NOT NULL,
  `receipt_json` longtext CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT current_timestamp(),
  PRIMARY KEY (`gl_binding_id`),
  UNIQUE KEY `uq_pgn_g_posting` (`posting_id`),
  UNIQUE KEY `uq_pgn_g_sha` (`gl_binding_sha256`),
  KEY `ix_pgn_g_approval` (`approval_binding_id`,`posting_id`),
  KEY `ix_pgn_g_0` (`journal_intent_id`),
  KEY `ix_pgn_g_1` (`reconciliation_id`),
  KEY `ix_pgn_g_2` (`review_id`),
  KEY `ix_pgn_g_3` (`posting_authority_id`),
  KEY `ix_pgn_g_4` (`predecessor_posting_id`),
  KEY `ix_pgn_g_5` (`command_key_sha256`),
  CONSTRAINT `0_fk_pgn_g_approval` FOREIGN KEY (`approval_binding_id`) REFERENCES `0_hrm_pay_glb_001_native_approval_bindings` (`approval_binding_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_g_intent` FOREIGN KEY (`journal_intent_id`) REFERENCES `0_hrm_pay_gl_001_journal_intents` (`journal_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_g_recon` FOREIGN KEY (`reconciliation_id`) REFERENCES `0_hrm_pay_gl_001_reconciliations` (`reconciliation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_g_review` FOREIGN KEY (`review_id`) REFERENCES `0_hrm_pay_gl_001_reviews` (`review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_g_authority` FOREIGN KEY (`posting_authority_id`) REFERENCES `0_hrm_pay_gl_001_posting_authorities` (`authority_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_g_posting` FOREIGN KEY (`posting_id`) REFERENCES `0_hrm_pay_gl_001_gl_postings` (`posting_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_fk_pgn_g_pred` FOREIGN KEY (`predecessor_posting_id`) REFERENCES `0_hrm_pay_gl_001_gl_postings` (`posting_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_ck_pgn_g_0` CHECK (bound_by > 0),
  CONSTRAINT `0_ck_pgn_g_1` CHECK (posting_kind = 'post' AND predecessor_posting_id IS NULL OR posting_kind IN ('reverse','repost') AND predecessor_posting_id IS NOT NULL),
  CONSTRAINT `0_ck_pgn_g_2` CHECK (JSON_VALID(receipt_json))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_pay_glb_001_native_command_receipts` (
  `command_receipt_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `company_id` int unsigned NOT NULL,
  `command_domain` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `command_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `expected_predecessor_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NULL,
  `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effect_kind` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effect_id` bigint unsigned NOT NULL,
  `effect_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `actor_id` int unsigned NOT NULL,
  `purpose_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `command_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_context_json` longtext CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `receipt_json` longtext CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT current_timestamp(),
  PRIMARY KEY (`command_receipt_id`),
  UNIQUE KEY `uq_pgn_c_replay` (`company_id`,`command_domain`,`scope_sha256`,`command_key_sha256`),
  UNIQUE KEY `uq_pgn_c_sha` (`command_sha256`),
  KEY `ix_pgn_c_effect` (`effect_kind`,`effect_id`),
  CONSTRAINT `0_ck_pgn_c_0` CHECK (actor_id > 0 AND effect_id > 0),
  CONSTRAINT `0_ck_pgn_c_1` CHECK (JSON_VALID(request_context_json)),
  CONSTRAINT `0_ck_pgn_c_2` CHECK (JSON_VALID(receipt_json))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TRIGGER `0_pgn_e_u` BEFORE UPDATE ON `0_hrm_pay_glb_001_native_executions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_executions UPDATE denied';
CREATE TRIGGER `0_pgn_e_d` BEFORE DELETE ON `0_hrm_pay_glb_001_native_executions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_executions DELETE denied';
CREATE TRIGGER `0_pgn_m_u` BEFORE UPDATE ON `0_hrm_pay_glb_001_native_members` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_members UPDATE denied';
CREATE TRIGGER `0_pgn_m_d` BEFORE DELETE ON `0_hrm_pay_glb_001_native_members` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_members DELETE denied';
CREATE TRIGGER `0_pgn_s_u` BEFORE UPDATE ON `0_hrm_pay_glb_001_native_selection_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_selection_events UPDATE denied';
CREATE TRIGGER `0_pgn_s_d` BEFORE DELETE ON `0_hrm_pay_glb_001_native_selection_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_selection_events DELETE denied';
CREATE TRIGGER `0_pgn_a_u` BEFORE UPDATE ON `0_hrm_pay_glb_001_native_approval_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_approval_bindings UPDATE denied';
CREATE TRIGGER `0_pgn_a_d` BEFORE DELETE ON `0_hrm_pay_glb_001_native_approval_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_approval_bindings DELETE denied';
CREATE TRIGGER `0_pgn_g_u` BEFORE UPDATE ON `0_hrm_pay_glb_001_native_gl_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_gl_bindings UPDATE denied';
CREATE TRIGGER `0_pgn_g_d` BEFORE DELETE ON `0_hrm_pay_glb_001_native_gl_bindings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_gl_bindings DELETE denied';
CREATE TRIGGER `0_pgn_c_u` BEFORE UPDATE ON `0_hrm_pay_glb_001_native_command_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_command_receipts UPDATE denied';
CREATE TRIGGER `0_pgn_c_d` BEFORE DELETE ON `0_hrm_pay_glb_001_native_command_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='S39 immutable hrm_pay_glb_001_native_command_receipts DELETE denied';

-- PAY-PMT-001 foundation 1.0.837 -> 1.0.840.
-- PAY-PMT-001 GROUP payment_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_payment_intents` (
 `payment_intent_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` bigint(20) unsigned NOT NULL, `legal_entity_id` bigint(20) unsigned NOT NULL,
 `payroll_group_id` bigint(20) unsigned NOT NULL, `payroll_period_id` bigint(20) unsigned NOT NULL,
 `result_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `approval_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `pay_gl_journal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `total_minor` bigint(20) unsigned NOT NULL,
 `item_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `allocation_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `intent_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `prepared_by` bigint(20) unsigned NOT NULL, `prepared_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`payment_intent_id`),
 UNIQUE KEY `uq_ppm1_pi_sha` (`intent_sha256`),
 UNIQUE KEY `uq_ppm1_pi_result` (`result_set_sha256`,`approval_sha256`,`currency_code`),
 KEY `ix_ppm1_pi_scope` (`company_id`,`legal_entity_id`,`payroll_group_id`,`payroll_period_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_pi_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_payment_intents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_payment_intents row cannot be updated';
CREATE TRIGGER `0_ppm1_pi_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_payment_intents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_payment_intents row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_payment_items` (
 `payment_item_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `payment_intent_id` bigint(20) unsigned NOT NULL, `item_no` int(10) unsigned NOT NULL,
 `beneficiary_subject_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_result_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_line_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `amount_minor` bigint(20) unsigned NOT NULL,
 `payment_election_id` bigint(20) unsigned NOT NULL,
 `payment_election_row_version` bigint(20) unsigned NOT NULL,
 `bank_allocation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `item_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`payment_item_id`), UNIQUE KEY `uq_ppm1_it_no` (`payment_intent_id`,`item_no`),
 UNIQUE KEY `uq_ppm1_it_sha` (`item_sha256`), KEY `ix_ppm1_it_benef` (`beneficiary_subject_sha256`,`currency_code`),
 KEY `fk_ppm1_it_intent` (`payment_intent_id`),
 CONSTRAINT `fk_ppm1_it_intent` FOREIGN KEY (`payment_intent_id`) REFERENCES `0_hrm_pay_pmt_001_payment_intents` (`payment_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_it_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_payment_items` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_payment_items row cannot be updated';
CREATE TRIGGER `0_ppm1_it_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_payment_items` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_payment_items row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_item_allocations` (
 `payment_allocation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `payment_item_id` bigint(20) unsigned NOT NULL, `allocation_no` int(10) unsigned NOT NULL,
 `person_bank_account_id` bigint(20) unsigned NOT NULL, `bank_account_row_version` bigint(20) unsigned NOT NULL,
 `allocation_weight_ppm` int(10) unsigned NOT NULL, `allocated_amount_minor` bigint(20) unsigned NOT NULL,
 `beneficiary_token_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `allocation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`payment_allocation_id`), UNIQUE KEY `uq_ppm1_al_no` (`payment_item_id`,`allocation_no`),
 UNIQUE KEY `uq_ppm1_al_sha` (`allocation_sha256`), KEY `ix_ppm1_al_bank` (`person_bank_account_id`,`bank_account_row_version`),
 KEY `fk_ppm1_al_item` (`payment_item_id`),
 CONSTRAINT `fk_ppm1_al_item` FOREIGN KEY (`payment_item_id`) REFERENCES `0_hrm_pay_pmt_001_payment_items` (`payment_item_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_al_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_item_allocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_item_allocations row cannot be updated';
CREATE TRIGGER `0_ppm1_al_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_item_allocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_item_allocations row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_batches` (
 `payment_batch_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` bigint(20) unsigned NOT NULL, `legal_entity_id` bigint(20) unsigned NOT NULL,
 `payroll_group_id` bigint(20) unsigned NOT NULL, `payroll_period_id` bigint(20) unsigned NOT NULL,
 `payment_date` date NOT NULL, `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `intent_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `item_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `total_minor` bigint(20) unsigned NOT NULL,
 `batch_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `prepared_by` bigint(20) unsigned NOT NULL, `prepared_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`payment_batch_id`), UNIQUE KEY `uq_ppm1_ba_sha` (`batch_sha256`),
 KEY `ix_ppm1_ba_scope` (`company_id`,`legal_entity_id`,`payroll_group_id`,`payroll_period_id`),
 KEY `ix_ppm1_ba_date` (`payment_date`,`currency_code`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_ba_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_batches` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_batches row cannot be updated';
CREATE TRIGGER `0_ppm1_ba_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_batches` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_batches row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_batch_items` (
 `batch_item_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `payment_batch_id` bigint(20) unsigned NOT NULL, `payment_item_id` bigint(20) unsigned NOT NULL,
 `batch_item_no` int(10) unsigned NOT NULL,
 `payment_item_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `batch_item_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`batch_item_id`), UNIQUE KEY `uq_ppm1_bi_no` (`payment_batch_id`,`batch_item_no`),
 UNIQUE KEY `uq_ppm1_bi_item` (`payment_batch_id`,`payment_item_id`), UNIQUE KEY `uq_ppm1_bi_sha` (`batch_item_sha256`),
 KEY `fk_ppm1_bi_batch` (`payment_batch_id`), KEY `fk_ppm1_bi_item` (`payment_item_id`),
 CONSTRAINT `fk_ppm1_bi_batch` FOREIGN KEY (`payment_batch_id`) REFERENCES `0_hrm_pay_pmt_001_batches` (`payment_batch_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_ppm1_bi_item` FOREIGN KEY (`payment_item_id`) REFERENCES `0_hrm_pay_pmt_001_payment_items` (`payment_item_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_bi_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_batch_items` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_batch_items row cannot be updated';
CREATE TRIGGER `0_ppm1_bi_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_batch_items` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_batch_items row cannot be deleted';
-- PAY-PMT-001 END GROUP payment_custody

-- PAY-PMT-001 completion 1.0.840 -> 1.0.847.
-- PAY-PMT-001 GROUP payment_intent_writer
ALTER TABLE `0_hrm_pay_pmt_001_payment_items`
 ADD UNIQUE KEY `uq_ppm1_it_result` (`source_result_sha256`);
-- PAY-PMT-001 END GROUP payment_intent_writer

-- PAY-PMT-001 GROUP batch_release
CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_batch_releases` (
 `batch_release_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `payment_batch_id` bigint(20) unsigned NOT NULL,
 `batch_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `maker_id` bigint(20) unsigned NOT NULL, `checker_id` bigint(20) unsigned NOT NULL,
 `assurance_event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `decision` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `release_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `released_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`batch_release_id`), UNIQUE KEY `uq_ppm1_br_sha` (`release_sha256`),
 UNIQUE KEY `uq_ppm1_br_batch` (`payment_batch_id`),
 CONSTRAINT `fk_ppm1_br_batch` FOREIGN KEY (`payment_batch_id`) REFERENCES `0_hrm_pay_pmt_001_batches` (`payment_batch_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_br_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_batch_releases` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_batch_releases row cannot be updated';
CREATE TRIGGER `0_ppm1_br_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_batch_releases` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_batch_releases row cannot be deleted';
-- PAY-PMT-001 END GROUP batch_release

-- PAY-PMT-001 GROUP renderer_artifact
CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_artifacts` (
 `payment_artifact_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `batch_release_id` bigint(20) unsigned NOT NULL,
 `release_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_batch_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `country_pack_version_id` bigint(20) unsigned NOT NULL,
 `renderer_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `renderer_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_config_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `media_type` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `external_object_ref_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `total_minor` bigint(20) unsigned NOT NULL, `item_count` int(10) unsigned NOT NULL,
 `rendered_by` bigint(20) unsigned NOT NULL, `rendered_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`payment_artifact_id`), UNIQUE KEY `uq_ppm1_ar_sha` (`artifact_sha256`),
 UNIQUE KEY `uq_ppm1_ar_binding` (`batch_release_id`,`provider_id`,`provider_config_sha256`),
 KEY `ix_ppm1_ar_batch` (`source_batch_sha256`),
 CONSTRAINT `fk_ppm1_ar_release` FOREIGN KEY (`batch_release_id`) REFERENCES `0_hrm_pay_pmt_001_batch_releases` (`batch_release_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_ar_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_artifacts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_artifacts row cannot be updated';
CREATE TRIGGER `0_ppm1_ar_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_artifacts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_artifacts row cannot be deleted';
-- PAY-PMT-001 END GROUP renderer_artifact

-- PAY-PMT-001 GROUP transmission_outbox
CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_outbox` (
 `outbox_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `payment_artifact_id` bigint(20) unsigned NOT NULL,
 `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_id` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_config_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `transmission_kind` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `idempotency_key_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `authorized_by` bigint(20) unsigned NOT NULL,
 `assurance_event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `authorized_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`outbox_id`), UNIQUE KEY `uq_ppm1_ob_idem` (`idempotency_key_sha256`),
 KEY `ix_ppm1_ob_artifact` (`payment_artifact_id`),
 CONSTRAINT `fk_ppm1_ob_artifact` FOREIGN KEY (`payment_artifact_id`) REFERENCES `0_hrm_pay_pmt_001_artifacts` (`payment_artifact_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_ob_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_outbox` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_outbox row cannot be updated';
CREATE TRIGGER `0_ppm1_ob_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_outbox` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_outbox row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_transmission_attempts` (
 `transmission_attempt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `outbox_id` bigint(20) unsigned NOT NULL, `attempt_no` int(10) unsigned NOT NULL,
 `attempt_status` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `result_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `uncertain_result` tinyint(1) unsigned NOT NULL DEFAULT 0,
 `attempt_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `attempted_by` bigint(20) unsigned NOT NULL, `attempted_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`transmission_attempt_id`), UNIQUE KEY `uq_ppm1_ta_no` (`outbox_id`,`attempt_no`),
 UNIQUE KEY `uq_ppm1_ta_sha` (`attempt_sha256`), KEY `ix_ppm1_ta_status` (`outbox_id`,`attempt_status`),
 CONSTRAINT `fk_ppm1_ta_outbox` FOREIGN KEY (`outbox_id`) REFERENCES `0_hrm_pay_pmt_001_outbox` (`outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_ta_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_transmission_attempts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_transmission_attempts row cannot be updated';
CREATE TRIGGER `0_ppm1_ta_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_transmission_attempts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_transmission_attempts row cannot be deleted';
-- PAY-PMT-001 END GROUP transmission_outbox

-- PAY-PMT-001 GROUP return_reissue
CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_failures` (
 `payment_failure_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `outbox_id` bigint(20) unsigned NOT NULL, `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `failure_kind` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `affected_amount_minor` bigint(20) unsigned NOT NULL,
 `affected_item_set_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `failure_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_by` bigint(20) unsigned NOT NULL, `recorded_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`payment_failure_id`), UNIQUE KEY `uq_ppm1_fl_sha` (`failure_sha256`),
 KEY `ix_ppm1_fl_outbox` (`outbox_id`,`failure_kind`),
 CONSTRAINT `fk_ppm1_fl_outbox` FOREIGN KEY (`outbox_id`) REFERENCES `0_hrm_pay_pmt_001_outbox` (`outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_fl_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_failures` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_failures row cannot be updated';
CREATE TRIGGER `0_ppm1_fl_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_failures` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_failures row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_reissues` (
 `payment_reissue_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `payment_failure_id` bigint(20) unsigned NOT NULL,
 `failure_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `predecessor_payment_item_id` bigint(20) unsigned NOT NULL,
 `predecessor_payment_item_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `successor_payment_intent_id` bigint(20) unsigned NOT NULL,
 `successor_payment_intent_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `maker_id` bigint(20) unsigned NOT NULL, `checker_id` bigint(20) unsigned NOT NULL,
 `assurance_event_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reason_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reissue_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`payment_reissue_id`), UNIQUE KEY `uq_ppm1_ri_sha` (`reissue_sha256`),
 UNIQUE KEY `uq_ppm1_ri_pred` (`payment_failure_id`,`predecessor_payment_item_id`),
 KEY `ix_ppm1_ri_succ` (`successor_payment_intent_id`),
 CONSTRAINT `fk_ppm1_ri_failure` FOREIGN KEY (`payment_failure_id`) REFERENCES `0_hrm_pay_pmt_001_failures` (`payment_failure_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_ppm1_ri_pred` FOREIGN KEY (`predecessor_payment_item_id`) REFERENCES `0_hrm_pay_pmt_001_payment_items` (`payment_item_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_ppm1_ri_succ` FOREIGN KEY (`successor_payment_intent_id`) REFERENCES `0_hrm_pay_pmt_001_payment_intents` (`payment_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_ri_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_reissues` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_reissues row cannot be updated';
CREATE TRIGGER `0_ppm1_ri_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_reissues` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_reissues row cannot be deleted';
-- PAY-PMT-001 END GROUP return_reissue

-- PAY-PMT-001 GROUP settlement_reconciliation
CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_settlements` (
 `payment_settlement_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `outbox_id` bigint(20) unsigned NOT NULL,
 `provider_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `settled_minor` bigint(20) unsigned NOT NULL,
 `settlement_status` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `settlement_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_by` bigint(20) unsigned NOT NULL, `settled_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`payment_settlement_id`), UNIQUE KEY `uq_ppm1_st_sha` (`settlement_sha256`),
 KEY `ix_ppm1_st_outbox` (`outbox_id`,`settlement_status`),
 CONSTRAINT `fk_ppm1_st_outbox` FOREIGN KEY (`outbox_id`) REFERENCES `0_hrm_pay_pmt_001_outbox` (`outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_st_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_settlements` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_settlements row cannot be updated';
CREATE TRIGGER `0_ppm1_st_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_settlements` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_settlements row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_pay_pmt_001_reconciliations` (
 `payment_reconciliation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `payment_intent_id` bigint(20) unsigned NOT NULL, `payment_batch_id` bigint(20) unsigned NOT NULL,
 `payment_artifact_id` bigint(20) unsigned NOT NULL, `outbox_id` bigint(20) unsigned NOT NULL,
 `payment_settlement_id` bigint(20) unsigned DEFAULT NULL,
 `payment_intent_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `batch_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `artifact_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `transmission_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `settlement_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `pay_gl_journal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `approved_minor` bigint(20) unsigned NOT NULL, `intent_minor` bigint(20) unsigned NOT NULL,
 `batch_minor` bigint(20) unsigned NOT NULL, `artifact_minor` bigint(20) unsigned NOT NULL,
 `settled_minor` bigint(20) unsigned NOT NULL,
 `status` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `discrepancy_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `reconciliation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewer_id` bigint(20) unsigned NOT NULL, `reviewed_at` datetime NOT NULL, `created_at` datetime NOT NULL,
 PRIMARY KEY (`payment_reconciliation_id`), UNIQUE KEY `uq_ppm1_rc_sha` (`reconciliation_sha256`),
 KEY `ix_ppm1_rc_batch` (`payment_batch_id`,`status`), KEY `ix_ppm1_rc_outbox` (`outbox_id`),
 CONSTRAINT `fk_ppm1_rc_intent` FOREIGN KEY (`payment_intent_id`) REFERENCES `0_hrm_pay_pmt_001_payment_intents` (`payment_intent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_ppm1_rc_batch` FOREIGN KEY (`payment_batch_id`) REFERENCES `0_hrm_pay_pmt_001_batches` (`payment_batch_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_ppm1_rc_artifact` FOREIGN KEY (`payment_artifact_id`) REFERENCES `0_hrm_pay_pmt_001_artifacts` (`payment_artifact_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_ppm1_rc_outbox` FOREIGN KEY (`outbox_id`) REFERENCES `0_hrm_pay_pmt_001_outbox` (`outbox_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_ppm1_rc_settlement` FOREIGN KEY (`payment_settlement_id`) REFERENCES `0_hrm_pay_pmt_001_settlements` (`payment_settlement_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ppm1_rc_u` BEFORE UPDATE ON `0_hrm_pay_pmt_001_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_reconciliations row cannot be updated';
CREATE TRIGGER `0_ppm1_rc_d` BEFORE DELETE ON `0_hrm_pay_pmt_001_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-PMT-001 immutable hrm_pay_pmt_001_reconciliations row cannot be deleted';
-- PAY-PMT-001 END GROUP settlement_reconciliation

-- Native calendar provenance and advanced balance controls. Benefits uses Core definitions and movements.
CREATE TABLE `0_hrm_payroll_seed_proposals` (
  `proposal_id` bigint unsigned NOT NULL AUTO_INCREMENT, `proposal_key` varchar(96) NOT NULL, `legal_entity_id` bigint unsigned NOT NULL, `currency_code` char(3) NOT NULL,
  `calendar_code` varchar(64) NOT NULL, `calendar_name` varchar(160) NOT NULL, `group_code` varchar(64) NOT NULL, `group_name` varchar(160) NOT NULL,
  `frequency_token` varchar(32) NOT NULL, `timezone_name` varchar(64) NOT NULL, `effective_from` date NOT NULL, `period_plan_json` text NOT NULL, `period_plan_sha256` char(64) NOT NULL, `proposal_sha256` char(64) NOT NULL,
  `maker_id` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`proposal_id`), UNIQUE KEY `uq_pc2_seed_prop_key` (`proposal_key`), UNIQUE KEY `uq_pc2_seed_prop_sha` (`proposal_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_payroll_seed_approvals` (
  `approval_id` bigint unsigned NOT NULL AUTO_INCREMENT, `proposal_id` bigint unsigned NOT NULL, `proposal_sha256` char(64) NOT NULL, `decision_token` varchar(24) NOT NULL,
  `evidence_sha256` char(64) NOT NULL, `approval_sha256` char(64) NOT NULL, `checker_id` int unsigned NOT NULL, `approved_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`approval_id`), UNIQUE KEY `uq_pc2_seed_approval_prop` (`proposal_id`), UNIQUE KEY `uq_pc2_seed_approval_sha` (`approval_sha256`),
  CONSTRAINT `fk_pc2_seed_approval_prop` FOREIGN KEY (`proposal_id`) REFERENCES `0_hrm_payroll_seed_proposals` (`proposal_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_payroll_seed_executions` (
  `execution_id` bigint unsigned NOT NULL AUTO_INCREMENT, `proposal_id` bigint unsigned NOT NULL, `approval_id` bigint unsigned NOT NULL, `calendar_id` bigint unsigned NOT NULL,
  `calendar_version_id` bigint unsigned NOT NULL, `payroll_group_id` bigint unsigned NOT NULL, `group_version_id` bigint unsigned NOT NULL, `currency_code` char(3) NOT NULL, `period_count` int unsigned NOT NULL, `period_set_sha256` char(64) NOT NULL, `execution_sha256` char(64) NOT NULL,
  `executor_id` int unsigned NOT NULL, `executed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`execution_id`), UNIQUE KEY `uq_pc2_seed_execution_prop` (`proposal_id`), UNIQUE KEY `uq_pc2_seed_execution_sha` (`execution_sha256`),
  CONSTRAINT `fk_pc2_seed_exec_prop` FOREIGN KEY (`proposal_id`) REFERENCES `0_hrm_payroll_seed_proposals` (`proposal_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc2_seed_exec_approval` FOREIGN KEY (`approval_id`) REFERENCES `0_hrm_payroll_seed_approvals` (`approval_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_balance_opening_inventory` (
  `opening_inventory_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `balance_definition_id` bigint unsigned NOT NULL,
  `legal_entity_id` bigint unsigned NOT NULL,
  `payroll_relationship_id` bigint unsigned NOT NULL,
  `person_id` bigint unsigned DEFAULT NULL,
  `worker_id` bigint unsigned DEFAULT NULL,
  `assignment_id` bigint unsigned DEFAULT NULL,
  `calendar_period_id` bigint unsigned DEFAULT NULL,
  `jurisdiction_code` varchar(64) DEFAULT NULL,
  `leave_type_id` bigint unsigned DEFAULT NULL,
  `loan_id` bigint unsigned DEFAULT NULL,
  `legacy_source_type` varchar(32) NOT NULL,
  `legacy_source_id` varchar(128) NOT NULL,
  `legacy_source_sha256` char(64) NOT NULL,
  `as_of_date` date NOT NULL,
  `currency_code` char(3) DEFAULT NULL,
  `unit_code` varchar(16) NOT NULL,
  `amount` decimal(30,8) NOT NULL,
  `provenance_state` varchar(24) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `inventory_sha256` char(64) NOT NULL,
  `inventoried_by` int unsigned NOT NULL,
  `reviewed_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`opening_inventory_id`),
  UNIQUE KEY `uq_pc6_opening_sha` (`inventory_sha256`),
  UNIQUE KEY `uq_pc6_opening_source` (`balance_definition_id`,`payroll_relationship_id`,`legacy_source_type`,`legacy_source_id`,`legacy_source_sha256`),
  CONSTRAINT `fk_pc6_opening_definition` FOREIGN KEY (`balance_definition_id`) REFERENCES `0_hrm_pay_balance_definitions` (`balance_definition_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc6_opening_relationship` FOREIGN KEY (`payroll_relationship_id`) REFERENCES `0_hrm_payroll_relationships` (`payroll_relationship_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_balance_snapshots` (
  `balance_snapshot_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `balance_definition_id` bigint unsigned NOT NULL,
  `legal_entity_id` bigint unsigned NOT NULL,
  `payroll_relationship_id` bigint unsigned NOT NULL,
  `person_id` bigint unsigned DEFAULT NULL,
  `worker_id` bigint unsigned DEFAULT NULL,
  `assignment_id` bigint unsigned DEFAULT NULL,
  `calendar_period_id` bigint unsigned DEFAULT NULL,
  `jurisdiction_code` varchar(64) DEFAULT NULL,
  `leave_type_id` bigint unsigned DEFAULT NULL,
  `loan_id` bigint unsigned DEFAULT NULL,
  `as_of_date` date NOT NULL,
  `period_start` date NOT NULL,
  `period_end` date NOT NULL,
  `ptd_amount` decimal(30,8) NOT NULL,
  `mtd_amount` decimal(30,8) NOT NULL,
  `qtd_amount` decimal(30,8) NOT NULL,
  `ytd_amount` decimal(30,8) NOT NULL,
  `lifetime_amount` decimal(30,8) NOT NULL,
  `movement_set_sha256` char(64) NOT NULL,
  `scope_sha256` char(64) NOT NULL,
  `definition_sha256` char(64) NOT NULL,
  `snapshot_sha256` char(64) NOT NULL,
  `built_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`balance_snapshot_id`),
  UNIQUE KEY `uq_pc6_snapshot_sha` (`snapshot_sha256`),
  UNIQUE KEY `uq_pc6_snapshot_scope` (`balance_definition_id`,`scope_sha256`,`as_of_date`,`movement_set_sha256`),
  CONSTRAINT `fk_pc6_snapshot_definition` FOREIGN KEY (`balance_definition_id`) REFERENCES `0_hrm_pay_balance_definitions` (`balance_definition_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_pc6_snapshot_relationship` FOREIGN KEY (`payroll_relationship_id`) REFERENCES `0_hrm_payroll_relationships` (`payroll_relationship_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_balance_reconciliations` (
  `reconciliation_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `balance_snapshot_id` bigint unsigned NOT NULL,
  `accumulator_kind` varchar(16) NOT NULL,
  `source_type` varchar(32) NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `expected_amount` decimal(30,8) NOT NULL,
  `actual_amount` decimal(30,8) NOT NULL,
  `difference_amount` decimal(30,8) NOT NULL,
  `reconciliation_state` varchar(24) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `reconciliation_sha256` char(64) NOT NULL,
  `reviewed_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`reconciliation_id`),
  UNIQUE KEY `uq_pc6_reconciliation_sha` (`reconciliation_sha256`),
  CONSTRAINT `fk_pc6_recon_snapshot` FOREIGN KEY (`balance_snapshot_id`) REFERENCES `0_hrm_pay_balance_snapshots` (`balance_snapshot_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_pay_balance_recovery_evidence` (
  `recovery_evidence_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `reconciliation_id` bigint unsigned NOT NULL,
  `action_token` varchar(64) NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `recovery_sha256` char(64) NOT NULL,
  `executed_by` int unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`recovery_evidence_id`),
  UNIQUE KEY `uq_pc6_recovery_sha` (`recovery_sha256`),
  CONSTRAINT `fk_pc6_recovery_recon` FOREIGN KEY (`reconciliation_id`) REFERENCES `0_hrm_pay_balance_reconciliations` (`reconciliation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_pc2_sdp_u` BEFORE UPDATE ON `0_hrm_payroll_seed_proposals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-002 immutable custody denies update on hrm_payroll_seed_proposals';
CREATE TRIGGER `0_pc2_sdp_d` BEFORE DELETE ON `0_hrm_payroll_seed_proposals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-002 immutable custody denies delete on hrm_payroll_seed_proposals';
CREATE TRIGGER `0_pc2_sda_u` BEFORE UPDATE ON `0_hrm_payroll_seed_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-002 immutable custody denies update on hrm_payroll_seed_approvals';
CREATE TRIGGER `0_pc2_sda_d` BEFORE DELETE ON `0_hrm_payroll_seed_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-002 immutable custody denies delete on hrm_payroll_seed_approvals';
CREATE TRIGGER `0_pc2_sdx_u` BEFORE UPDATE ON `0_hrm_payroll_seed_executions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-002 immutable custody denies update on hrm_payroll_seed_executions';
CREATE TRIGGER `0_pc2_sdx_d` BEFORE DELETE ON `0_hrm_payroll_seed_executions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-002 immutable custody denies delete on hrm_payroll_seed_executions';
CREATE TRIGGER `0_pc6_open_u` BEFORE UPDATE ON `0_hrm_pay_balance_opening_inventory` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-006 immutable custody denies update on hrm_pay_balance_opening_inventory';
CREATE TRIGGER `0_pc6_open_d` BEFORE DELETE ON `0_hrm_pay_balance_opening_inventory` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-006 immutable custody denies delete on hrm_pay_balance_opening_inventory';
CREATE TRIGGER `0_pc6_snap_u` BEFORE UPDATE ON `0_hrm_pay_balance_snapshots` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-006 immutable custody denies update on hrm_pay_balance_snapshots';
CREATE TRIGGER `0_pc6_snap_d` BEFORE DELETE ON `0_hrm_pay_balance_snapshots` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-006 immutable custody denies delete on hrm_pay_balance_snapshots';
CREATE TRIGGER `0_pc6_recon_u` BEFORE UPDATE ON `0_hrm_pay_balance_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-006 immutable custody denies update on hrm_pay_balance_reconciliations';
CREATE TRIGGER `0_pc6_recon_d` BEFORE DELETE ON `0_hrm_pay_balance_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-006 immutable custody denies delete on hrm_pay_balance_reconciliations';
CREATE TRIGGER `0_pc6_recv_u` BEFORE UPDATE ON `0_hrm_pay_balance_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-006 immutable custody denies update on hrm_pay_balance_recovery_evidence';
CREATE TRIGGER `0_pc6_recv_d` BEFORE DELETE ON `0_hrm_pay_balance_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CORE-006 immutable custody denies delete on hrm_pay_balance_recovery_evidence';
