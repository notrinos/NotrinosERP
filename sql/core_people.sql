-- Structure of HRM-ESS-001 explicit account/Worker identity-link custody --

CREATE TABLE `0_hrm_ess_identity_link_requests` (
  `request_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `user_id` smallint(6) NOT NULL,
  `worker_id` bigint(20) unsigned NOT NULL,
  `evidence_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_nonce_hash` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `requested_at` datetime NOT NULL,
  `requested_by` smallint(6) unsigned NOT NULL,
  `closed_at` datetime DEFAULT NULL,
  `closed_by` smallint(6) unsigned DEFAULT NULL,
  `close_reason` varchar(240) DEFAULT NULL,
  PRIMARY KEY (`request_id`),
  UNIQUE KEY `hrm_ess_identity_request_digest_uq` (`request_digest`),
  KEY `hrm_ess_identity_request_user_idx` (`user_id`,`request_id`),
  KEY `hrm_ess_identity_request_worker_idx` (`worker_id`,`request_id`),
  CONSTRAINT `0_hrm_ess_identity_request_user_fk` FOREIGN KEY (`user_id`) REFERENCES `0_users` (`id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_ess_identity_request_worker_fk` FOREIGN KEY (`worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_ess_identity_links` (
  `link_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `request_id` bigint(20) unsigned NOT NULL,
  `user_id` smallint(6) NOT NULL,
  `worker_id` bigint(20) unsigned NOT NULL,
  `approval_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `link_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `linked_at` datetime NOT NULL,
  `linked_by` smallint(6) unsigned NOT NULL,
  `active_link` tinyint(1) DEFAULT 1,
  PRIMARY KEY (`link_id`),
  UNIQUE KEY `hrm_ess_identity_link_request_uq` (`request_id`),
  UNIQUE KEY `hrm_ess_active_user_uq` (`user_id`,`active_link`),
  UNIQUE KEY `hrm_ess_active_worker_uq` (`worker_id`,`active_link`),
  UNIQUE KEY `hrm_ess_identity_link_digest_uq` (`link_digest`),
  CONSTRAINT `0_hrm_ess_identity_link_request_fk` FOREIGN KEY (`request_id`) REFERENCES `0_hrm_ess_identity_link_requests` (`request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_ess_identity_link_user_fk` FOREIGN KEY (`user_id`) REFERENCES `0_users` (`id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_ess_identity_link_worker_fk` FOREIGN KEY (`worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;


-- Structure of HRM-ESS-001 dated manager delegation custody --

CREATE TABLE `0_hrm_ess_manager_delegations` (
  `delegation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `delegator_worker_id` bigint(20) unsigned NOT NULL,
  `delegate_worker_id` bigint(20) unsigned NOT NULL,
  `scope_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'direct_team',
  `effective_from` date NOT NULL,
  `effective_to` date NOT NULL,
  `evidence_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `approval_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `delegation_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `requested_by` smallint(6) unsigned NOT NULL,
  `approved_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`delegation_id`),
  UNIQUE KEY `hrm_ess_manager_delegation_digest_uq` (`delegation_digest`),
  KEY `hrm_ess_manager_delegator_asof_idx` (`delegator_worker_id`,`effective_from`,`effective_to`,`delegation_id`),
  KEY `hrm_ess_manager_delegate_asof_idx` (`delegate_worker_id`,`effective_from`,`effective_to`,`delegation_id`),
  CONSTRAINT `0_hrm_ess_manager_delegator_worker_fk` FOREIGN KEY (`delegator_worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_ess_manager_delegate_worker_fk` FOREIGN KEY (`delegate_worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;


-- Structure of HRM-ESS-001 pending manager delegation request custody --

CREATE TABLE `0_hrm_ess_manager_delegation_requests` (
  `request_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `delegator_worker_id` bigint(20) unsigned NOT NULL,
  `delegate_worker_id` bigint(20) unsigned NOT NULL,
  `scope_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'direct_team',
  `effective_from` date NOT NULL,
  `effective_to` date NOT NULL,
  `evidence_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_nonce_hash` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'draft',
  `requested_by` smallint(6) unsigned NOT NULL,
  `approved_by` smallint(6) unsigned DEFAULT NULL,
  `approval_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
  `approved_at` datetime DEFAULT NULL,
  `expires_at` datetime NOT NULL,
  `final_delegation_id` bigint(20) unsigned DEFAULT NULL,
  `row_version` int(10) unsigned NOT NULL DEFAULT '1',
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`request_id`),
  UNIQUE KEY `hrm_ess_manager_delegation_request_digest_uq` (`request_digest`),
  UNIQUE KEY `hrm_ess_manager_delegation_request_nonce_uq` (`request_nonce_hash`),
  UNIQUE KEY `hrm_ess_manager_delegation_request_final_uq` (`final_delegation_id`),
  KEY `hrm_ess_manager_delegation_request_status_idx` (`request_status`,`expires_at`,`request_id`),
  KEY `hrm_ess_manager_delegation_request_delegator_idx` (`delegator_worker_id`,`effective_from`,`effective_to`,`request_id`),
  KEY `hrm_ess_manager_delegation_request_delegate_idx` (`delegate_worker_id`,`effective_from`,`effective_to`,`request_id`),
  CONSTRAINT `0_hrm_ess_manager_delegation_request_delegator_fk` FOREIGN KEY (`delegator_worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_ess_manager_delegation_request_delegate_fk` FOREIGN KEY (`delegate_worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_ess_manager_delegation_request_final_fk` FOREIGN KEY (`final_delegation_id`) REFERENCES `0_hrm_ess_manager_delegations` (`delegation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;


-- Structure of HRM-ESS-001 bounded self-profile change request custody --

CREATE TABLE `0_hrm_ess_self_change_requests` (
  `request_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `user_id` smallint(6) NOT NULL,
  `worker_id` bigint(20) unsigned NOT NULL,
  `field_set_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'contact_private_v1',
  `payload_ciphertext` varbinary(4096) NOT NULL,
  `payload_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `payload_key_id` char(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `baseline_auth_tag` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_nonce_hash` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `request_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'draft',
  `requested_by` smallint(6) unsigned NOT NULL,
  `approved_by` smallint(6) unsigned DEFAULT NULL,
  `approval_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
  `approved_at` datetime DEFAULT NULL,
  `expires_at` datetime NOT NULL,
  `row_version` int(10) unsigned NOT NULL DEFAULT '1',
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`request_id`),
  UNIQUE KEY `hrm_ess_self_change_request_digest_uq` (`request_digest`),
  UNIQUE KEY `hrm_ess_self_change_request_nonce_uq` (`request_nonce_hash`),
  KEY `hrm_ess_self_change_request_subject_idx` (`worker_id`,`request_status`,`expires_at`,`request_id`),
  KEY `hrm_ess_self_change_request_user_idx` (`user_id`,`request_status`,`request_id`),
  CONSTRAINT `0_hrm_ess_self_change_request_user_fk` FOREIGN KEY (`user_id`) REFERENCES `0_users` (`id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_ess_self_change_request_worker_fk` FOREIGN KEY (`worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;


CREATE TABLE `0_hrm_ess_self_change_execution_receipts` (
  `receipt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `request_id` bigint(20) unsigned NOT NULL,
  `request_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `approval_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `execution_nonce_hash` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `execution_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `executor_id` smallint(6) NOT NULL,
  `field_names_json` varchar(512) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `executed_at` datetime NOT NULL,
  PRIMARY KEY (`receipt_id`),
  UNIQUE KEY `hrm_ess_self_change_execution_request_uq` (`request_id`),
  UNIQUE KEY `hrm_ess_self_change_execution_nonce_uq` (`execution_nonce_hash`),
  UNIQUE KEY `hrm_ess_self_change_execution_digest_uq` (`execution_digest`),
  CONSTRAINT `0_hrm_ess_self_change_execution_request_fk` FOREIGN KEY (`request_id`) REFERENCES `0_hrm_ess_self_change_requests` (`request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_ess_self_change_execution_executor_fk` FOREIGN KEY (`executor_id`) REFERENCES `0_users` (`id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_attribute_definitions` (
  `definition_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `attribute_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`definition_id`),
  UNIQUE KEY `hrm_attribute_definition_code_uq` (`attribute_code`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_attribute_definition_versions` (
  `definition_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `definition_id` bigint(20) unsigned NOT NULL,
  `version_no` int(10) unsigned NOT NULL,
  `predecessor_id` bigint(20) unsigned DEFAULT NULL,
  `value_type` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `allowed_subject` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `sensitivity` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `owner_scope` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `validation_json` text NOT NULL,
  `definition_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'draft',
  `effective_from` date NOT NULL,
  `effective_to` date DEFAULT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`definition_version_id`),
  UNIQUE KEY `hrm_attribute_definition_version_uq` (`definition_id`,`version_no`),
  UNIQUE KEY `hrm_attribute_definition_predecessor_uq` (`predecessor_id`),
  KEY `hrm_attribute_definition_effective_idx` (`definition_id`,`effective_from`,`effective_to`),
  CONSTRAINT `0_hrm_attribute_definition_version_definition_fk` FOREIGN KEY (`definition_id`) REFERENCES `0_hrm_attribute_definitions` (`definition_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_definition_version_predecessor_fk` FOREIGN KEY (`predecessor_id`) REFERENCES `0_hrm_attribute_definition_versions` (`definition_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_attribute_values` (
  `attribute_value_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `definition_version_id` bigint(20) unsigned NOT NULL,
  `subject_type` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `subject_id` bigint(20) unsigned NOT NULL,
  `value_version_no` int(10) unsigned NOT NULL,
  `predecessor_id` bigint(20) unsigned DEFAULT NULL,
  `effective_from` datetime NOT NULL,
  `effective_to` datetime DEFAULT NULL,
  `key_id` char(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `value_ciphertext` mediumblob NOT NULL,
  `ciphertext_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `source` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`attribute_value_id`),
  UNIQUE KEY `hrm_attribute_value_version_uq` (`definition_version_id`,`subject_type`,`subject_id`,`value_version_no`),
  UNIQUE KEY `hrm_attribute_value_predecessor_uq` (`predecessor_id`),
  KEY `hrm_attribute_value_subject_idx` (`subject_type`,`subject_id`,`definition_version_id`,`effective_from`,`effective_to`),
  CONSTRAINT `0_hrm_attribute_value_definition_version_fk` FOREIGN KEY (`definition_version_id`) REFERENCES `0_hrm_attribute_definition_versions` (`definition_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_value_predecessor_fk` FOREIGN KEY (`predecessor_id`) REFERENCES `0_hrm_attribute_values` (`attribute_value_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_attribute_legacy_mapping_versions` (
  `mapping_version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `legacy_key` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `version_no` int(10) unsigned NOT NULL,
  `predecessor_id` bigint(20) unsigned DEFAULT NULL,
  `attribute_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `subject_type` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'worker',
  `mapping_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'draft',
  `effective_from` date NOT NULL,
  `effective_to` date DEFAULT NULL,
  `qualified_review_ref` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT '',
  `approved_at` datetime DEFAULT NULL,
  `approved_by` smallint(6) unsigned DEFAULT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`mapping_version_id`),
  UNIQUE KEY `hrm_attribute_legacy_mapping_version_uq` (`legacy_key`,`version_no`),
  UNIQUE KEY `hrm_attribute_legacy_mapping_predecessor_uq` (`predecessor_id`),
  KEY `hrm_attribute_legacy_mapping_effective_idx` (`legacy_key`,`mapping_status`,`effective_from`,`effective_to`),
  KEY `hrm_attribute_legacy_mapping_attribute_idx` (`attribute_code`,`mapping_status`,`effective_from`,`effective_to`),
  CONSTRAINT `0_hrm_attribute_legacy_mapping_predecessor_fk` FOREIGN KEY (`predecessor_id`) REFERENCES `0_hrm_attribute_legacy_mapping_versions` (`mapping_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_mapping_attribute_fk` FOREIGN KEY (`attribute_code`) REFERENCES `0_hrm_attribute_definitions` (`attribute_code`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_attribute_legacy_conversion_receipts` (
  `conversion_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `mapping_version_id` bigint(20) unsigned NOT NULL,
  `worker_id` bigint(20) unsigned NOT NULL,
  `profile_version_id` bigint(20) unsigned NOT NULL,
  `definition_version_id` bigint(20) unsigned NOT NULL,
  `attribute_value_id` bigint(20) unsigned NOT NULL,
  `legacy_key` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `execution_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `converted_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `converted_by` smallint(6) unsigned NOT NULL,
  PRIMARY KEY (`conversion_id`),
  UNIQUE KEY `hrm_attribute_legacy_conversion_mapping_worker_uq` (`mapping_version_id`,`worker_id`),
  UNIQUE KEY `hrm_attribute_legacy_conversion_value_uq` (`attribute_value_id`),
  UNIQUE KEY `hrm_attribute_legacy_conversion_digest_uq` (`execution_digest`),
  KEY `hrm_attribute_legacy_conversion_worker_idx` (`worker_id`,`conversion_id`),
  KEY `hrm_attribute_legacy_conversion_profile_idx` (`profile_version_id`),
  KEY `hrm_attribute_legacy_conversion_definition_idx` (`definition_version_id`),
  CONSTRAINT `0_hrm_attribute_legacy_conversion_mapping_fk` FOREIGN KEY (`mapping_version_id`) REFERENCES `0_hrm_attribute_legacy_mapping_versions` (`mapping_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_conversion_worker_fk` FOREIGN KEY (`worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_conversion_profile_fk` FOREIGN KEY (`profile_version_id`) REFERENCES `0_hrm_worker_profile_versions` (`profile_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_conversion_definition_fk` FOREIGN KEY (`definition_version_id`) REFERENCES `0_hrm_attribute_definition_versions` (`definition_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_conversion_value_fk` FOREIGN KEY (`attribute_value_id`) REFERENCES `0_hrm_attribute_values` (`attribute_value_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_attribute_legacy_conversion_batches` (
  `batch_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `mapping_version_id` bigint(20) unsigned NOT NULL,
  `request_nonce_hash` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `candidate_set_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `candidate_as_of` date NOT NULL,
  `candidate_count` smallint(5) unsigned NOT NULL,
  `batch_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'draft',
  `maker_id` smallint(6) unsigned NOT NULL,
  `checker_id` smallint(6) unsigned DEFAULT NULL,
  `approved_at` datetime DEFAULT NULL,
  `expires_at` datetime NOT NULL,
  `row_version` int(10) unsigned NOT NULL DEFAULT '1',
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`batch_id`),
  UNIQUE KEY `hrm_attribute_legacy_batch_nonce_uq` (`request_nonce_hash`),
  UNIQUE KEY `hrm_attribute_legacy_batch_candidate_set_uq` (`mapping_version_id`,`candidate_set_digest`),
  KEY `hrm_attribute_legacy_batch_status_idx` (`batch_status`,`expires_at`,`batch_id`),
  CONSTRAINT `0_hrm_attribute_legacy_batch_mapping_fk` FOREIGN KEY (`mapping_version_id`) REFERENCES `0_hrm_attribute_legacy_mapping_versions` (`mapping_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_attribute_legacy_conversion_batch_items` (
  `batch_item_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `batch_id` bigint(20) unsigned NOT NULL,
  `employee_number` int(11) NOT NULL,
  `worker_id` bigint(20) unsigned NOT NULL,
  `profile_version_id` bigint(20) unsigned NOT NULL,
  `definition_version_id` bigint(20) unsigned NOT NULL,
  `candidate_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `item_state` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'pending',
  `conversion_id` bigint(20) unsigned DEFAULT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`batch_item_id`),
  UNIQUE KEY `hrm_attribute_legacy_batch_item_employee_uq` (`batch_id`,`employee_number`),
  UNIQUE KEY `hrm_attribute_legacy_batch_item_worker_uq` (`batch_id`,`worker_id`),
  UNIQUE KEY `hrm_attribute_legacy_batch_item_digest_uq` (`batch_id`,`candidate_digest`),
  KEY `hrm_attribute_legacy_batch_item_worker_idx` (`worker_id`,`batch_item_id`),
  KEY `hrm_attribute_legacy_batch_item_profile_idx` (`profile_version_id`),
  KEY `hrm_attribute_legacy_batch_item_definition_idx` (`definition_version_id`),
  KEY `hrm_attribute_legacy_batch_item_conversion_idx` (`conversion_id`),
  CONSTRAINT `0_hrm_attribute_legacy_batch_item_batch_fk` FOREIGN KEY (`batch_id`) REFERENCES `0_hrm_attribute_legacy_conversion_batches` (`batch_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_batch_item_worker_fk` FOREIGN KEY (`worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_batch_item_profile_fk` FOREIGN KEY (`profile_version_id`) REFERENCES `0_hrm_worker_profile_versions` (`profile_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_batch_item_definition_fk` FOREIGN KEY (`definition_version_id`) REFERENCES `0_hrm_attribute_definition_versions` (`definition_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_batch_item_conversion_fk` FOREIGN KEY (`conversion_id`) REFERENCES `0_hrm_attribute_legacy_conversion_receipts` (`conversion_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_attribute_legacy_cleanup_requests` (
  `cleanup_request_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `batch_id` bigint(20) unsigned NOT NULL,
  `request_nonce_hash` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `reconciliation_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `recovery_set_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `key_count` smallint(5) unsigned NOT NULL,
  `request_status` varchar(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'draft',
  `maker_id` smallint(6) unsigned NOT NULL,
  `checker_id` smallint(6) unsigned DEFAULT NULL,
  `approved_at` datetime DEFAULT NULL,
  `expires_at` datetime NOT NULL,
  `row_version` int(10) unsigned NOT NULL DEFAULT '1',
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`cleanup_request_id`),
  UNIQUE KEY `hrm_attribute_legacy_cleanup_batch_uq` (`batch_id`),
  UNIQUE KEY `hrm_attribute_legacy_cleanup_nonce_uq` (`request_nonce_hash`),
  KEY `hrm_attribute_legacy_cleanup_status_idx` (`request_status`,`expires_at`,`cleanup_request_id`),
  CONSTRAINT `0_hrm_attribute_legacy_cleanup_batch_fk` FOREIGN KEY (`batch_id`) REFERENCES `0_hrm_attribute_legacy_conversion_batches` (`batch_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

CREATE TABLE `0_hrm_attribute_legacy_cleanup_receipts` (
  `cleanup_receipt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `cleanup_request_id` bigint(20) unsigned NOT NULL,
  `batch_item_id` bigint(20) unsigned NOT NULL,
  `employee_number` int(11) NOT NULL,
  `worker_id` bigint(20) unsigned NOT NULL,
  `mapping_version_id` bigint(20) unsigned NOT NULL,
  `conversion_id` bigint(20) unsigned NOT NULL,
  `pre_cleanup_profile_version_id` bigint(20) unsigned NOT NULL,
  `post_cleanup_profile_version_id` bigint(20) unsigned NOT NULL,
  `execution_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `executed_by` smallint(6) unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`cleanup_receipt_id`),
  UNIQUE KEY `hrm_attribute_legacy_cleanup_receipt_item_uq` (`cleanup_request_id`,`batch_item_id`),
  UNIQUE KEY `hrm_attribute_legacy_cleanup_receipt_batch_item_uq` (`batch_item_id`),
  UNIQUE KEY `hrm_attribute_legacy_cleanup_receipt_post_profile_uq` (`post_cleanup_profile_version_id`),
  UNIQUE KEY `hrm_attribute_legacy_cleanup_receipt_digest_uq` (`execution_digest`),
  KEY `hrm_attribute_legacy_cleanup_receipt_worker_idx` (`worker_id`),
  KEY `hrm_attribute_legacy_cleanup_receipt_mapping_idx` (`mapping_version_id`),
  KEY `hrm_attribute_legacy_cleanup_receipt_conversion_idx` (`conversion_id`),
  KEY `hrm_attribute_legacy_cleanup_receipt_pre_profile_idx` (`pre_cleanup_profile_version_id`),
  CONSTRAINT `0_hrm_attribute_legacy_cleanup_receipt_request_fk` FOREIGN KEY (`cleanup_request_id`) REFERENCES `0_hrm_attribute_legacy_cleanup_requests` (`cleanup_request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_cleanup_receipt_item_fk` FOREIGN KEY (`batch_item_id`) REFERENCES `0_hrm_attribute_legacy_conversion_batch_items` (`batch_item_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_cleanup_receipt_worker_fk` FOREIGN KEY (`worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_cleanup_receipt_mapping_fk` FOREIGN KEY (`mapping_version_id`) REFERENCES `0_hrm_attribute_legacy_mapping_versions` (`mapping_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_cleanup_receipt_conversion_fk` FOREIGN KEY (`conversion_id`) REFERENCES `0_hrm_attribute_legacy_conversion_receipts` (`conversion_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_cleanup_receipt_pre_profile_fk` FOREIGN KEY (`pre_cleanup_profile_version_id`) REFERENCES `0_hrm_worker_profile_versions` (`profile_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `0_hrm_attribute_legacy_cleanup_receipt_post_profile_fk` FOREIGN KEY (`post_cleanup_profile_version_id`) REFERENCES `0_hrm_worker_profile_versions` (`profile_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;

-- HRM-CMP-001 governed base compensation custody
CREATE TABLE `0_hrm_comp_salary_ranges` (
 `range_version_id` bigint unsigned NOT NULL AUTO_INCREMENT, `legal_entity_id` int unsigned NOT NULL, `grade_id` int unsigned NOT NULL, `range_code` varchar(64) NOT NULL, `version_token` varchar(64) NOT NULL, `effective_from` date NOT NULL, `effective_to` date DEFAULT NULL, `currency_code` char(3) NOT NULL, `pay_basis` varchar(24) NOT NULL, `minimum_amount` decimal(24,6) NOT NULL, `midpoint_amount` decimal(24,6) NOT NULL, `maximum_amount` decimal(24,6) NOT NULL, `source_kind` varchar(32) NOT NULL, `source_ref` varchar(160) NOT NULL, `source_evidence_sha256` char(64) NOT NULL, `predecessor_range_version_id` bigint unsigned DEFAULT NULL, `range_sha256` char(64) NOT NULL, `created_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`range_version_id`), UNIQUE KEY `uq_cmp1_rng_sha` (`range_sha256`), UNIQUE KEY `uq_cmp1_rng_ver` (`legal_entity_id`,`range_code`,`version_token`), UNIQUE KEY `uq_cmp1_rng_pred` (`predecessor_range_version_id`), KEY `ix_cmp1_rng_match` (`legal_entity_id`,`grade_id`,`currency_code`,`pay_basis`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_review_cycles` (
 `review_cycle_id` bigint unsigned NOT NULL AUTO_INCREMENT, `legal_entity_id` int unsigned NOT NULL, `cycle_code` varchar(64) NOT NULL, `version_token` varchar(64) NOT NULL, `open_date` date NOT NULL, `close_date` date NOT NULL, `award_effective_from` date NOT NULL, `award_effective_to` date NOT NULL, `status_token` varchar(16) NOT NULL, `purpose_code` varchar(64) NOT NULL, `evidence_sha256` char(64) NOT NULL, `predecessor_review_cycle_id` bigint unsigned DEFAULT NULL, `cycle_sha256` char(64) NOT NULL, `created_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`review_cycle_id`), UNIQUE KEY `uq_cmp1_cyc_sha` (`cycle_sha256`), UNIQUE KEY `uq_cmp1_cyc_ver` (`legal_entity_id`,`cycle_code`,`version_token`), UNIQUE KEY `uq_cmp1_cyc_pred` (`predecessor_review_cycle_id`), KEY `ix_cmp1_cyc_scope` (`legal_entity_id`,`status_token`,`open_date`,`close_date`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_budgets` (
 `budget_version_id` bigint unsigned NOT NULL AUTO_INCREMENT, `review_cycle_id` bigint unsigned NOT NULL, `legal_entity_id` int unsigned NOT NULL, `currency_code` char(3) NOT NULL, `budget_amount` decimal(24,6) NOT NULL, `evidence_sha256` char(64) NOT NULL, `predecessor_budget_version_id` bigint unsigned DEFAULT NULL, `budget_sha256` char(64) NOT NULL, `created_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`budget_version_id`), UNIQUE KEY `uq_cmp1_bud_sha` (`budget_sha256`), UNIQUE KEY `uq_cmp1_bud_pred` (`predecessor_budget_version_id`), KEY `ix_cmp1_bud_scope` (`review_cycle_id`,`legal_entity_id`,`currency_code`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_opening_inventory` (
 `opening_inventory_id` bigint unsigned NOT NULL AUTO_INCREMENT, `worker_id` bigint unsigned NOT NULL, `employment_id` bigint unsigned NOT NULL, `assignment_id` bigint unsigned NOT NULL, `legal_entity_id` int unsigned NOT NULL, `employee_id` varchar(20) NOT NULL, `as_of_date` date NOT NULL, `legacy_source_kind` varchar(32) NOT NULL, `legacy_source_row_id` bigint unsigned NOT NULL, `legacy_source_sha256` char(64) NOT NULL, `base_amount` decimal(24,6) NOT NULL, `currency_code` char(3) NOT NULL, `pay_basis` varchar(24) NOT NULL, `basic_element_id` int unsigned NOT NULL, `evidence_sha256` char(64) NOT NULL, `inventory_sha256` char(64) NOT NULL, `inventoried_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`opening_inventory_id`), UNIQUE KEY `uq_cmp1_opn_sha` (`inventory_sha256`), UNIQUE KEY `uq_cmp1_opn_scope` (`assignment_id`,`as_of_date`), KEY `ix_cmp1_opn_employee` (`employee_id`,`as_of_date`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_opening_reviews` (
 `opening_review_id` bigint unsigned NOT NULL AUTO_INCREMENT, `opening_inventory_id` bigint unsigned NOT NULL, `inventory_sha256` char(64) NOT NULL, `decision_token` varchar(16) NOT NULL, `evidence_sha256` char(64) NOT NULL, `review_sha256` char(64) NOT NULL, `reviewed_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`opening_review_id`), UNIQUE KEY `uq_cmp1_opr_sha` (`review_sha256`), UNIQUE KEY `uq_cmp1_opr_inv` (`opening_inventory_id`), KEY `ix_cmp1_opr_dec` (`decision_token`,`opening_inventory_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_cutover_plans` (
 `cutover_plan_id` bigint unsigned NOT NULL AUTO_INCREMENT, `opening_review_id` bigint unsigned NOT NULL, `opening_inventory_id` bigint unsigned NOT NULL, `assignment_id` bigint unsigned NOT NULL, `employee_id` varchar(20) NOT NULL, `effective_date` date NOT NULL, `request_key` varchar(128) NOT NULL, `opening_review_sha256` char(64) NOT NULL, `plan_sha256` char(64) NOT NULL, `maker_id` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`cutover_plan_id`), UNIQUE KEY `uq_cmp1_cut_plan_sha` (`plan_sha256`), UNIQUE KEY `uq_cmp1_cut_key` (`request_key`), UNIQUE KEY `uq_cmp1_cut_assignment` (`assignment_id`), KEY `ix_cmp1_cut_employee` (`employee_id`,`effective_date`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_cutover_approvals` (
 `cutover_approval_id` bigint unsigned NOT NULL AUTO_INCREMENT, `cutover_plan_id` bigint unsigned NOT NULL, `plan_sha256` char(64) NOT NULL, `decision_token` varchar(16) NOT NULL, `evidence_sha256` char(64) NOT NULL, `approval_sha256` char(64) NOT NULL, `checker_id` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`cutover_approval_id`), UNIQUE KEY `uq_cmp1_cut_app_sha` (`approval_sha256`), UNIQUE KEY `uq_cmp1_cut_app_plan` (`cutover_plan_id`), KEY `ix_cmp1_cut_app_dec` (`decision_token`,`cutover_plan_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_cutover_receipts` (
 `cutover_receipt_id` bigint unsigned NOT NULL AUTO_INCREMENT, `cutover_plan_id` bigint unsigned NOT NULL, `cutover_approval_id` bigint unsigned NOT NULL, `opening_inventory_id` bigint unsigned NOT NULL, `assignment_id` bigint unsigned NOT NULL, `worker_id` bigint unsigned NOT NULL, `employment_id` bigint unsigned NOT NULL, `legal_entity_id` int unsigned NOT NULL, `employee_id` varchar(20) NOT NULL, `effective_date` date NOT NULL, `projection_salary_id` bigint unsigned DEFAULT NULL, `cutover_sha256` char(64) NOT NULL, `executor_id` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`cutover_receipt_id`), UNIQUE KEY `uq_cmp1_cut_rcp_sha` (`cutover_sha256`), UNIQUE KEY `uq_cmp1_cut_rcp_plan` (`cutover_plan_id`), UNIQUE KEY `uq_cmp1_cut_rcp_assignment` (`assignment_id`), KEY `ix_cmp1_cut_rcp_employee` (`employee_id`,`effective_date`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_award_commands` (
 `award_command_id` bigint unsigned NOT NULL AUTO_INCREMENT, `worker_id` bigint unsigned NOT NULL, `employment_id` bigint unsigned NOT NULL, `assignment_id` bigint unsigned NOT NULL, `legal_entity_id` int unsigned NOT NULL, `employee_id` varchar(20) NOT NULL, `review_cycle_id` bigint unsigned NOT NULL, `range_version_id` bigint unsigned NOT NULL, `budget_version_id` bigint unsigned NOT NULL, `award_kind` varchar(24) NOT NULL, `effective_date` date NOT NULL, `old_amount` decimal(24,6) NOT NULL, `new_amount` decimal(24,6) NOT NULL, `currency_code` char(3) NOT NULL, `pay_basis` varchar(24) NOT NULL, `budget_impact` decimal(24,6) NOT NULL, `purpose_code` varchar(64) NOT NULL, `evidence_sha256` char(64) NOT NULL, `idempotency_hash` char(64) NOT NULL, `request_sha256` char(64) NOT NULL, `command_status` varchar(16) NOT NULL, `row_version` int unsigned NOT NULL, `approval_draft_id` bigint unsigned DEFAULT NULL, `requested_by` int unsigned NOT NULL, `approved_by` int unsigned DEFAULT NULL, `approved_at` datetime DEFAULT NULL, `executed_by` int unsigned DEFAULT NULL, `completed_at` datetime DEFAULT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`award_command_id`), UNIQUE KEY `uq_cmp1_cmd_idem` (`idempotency_hash`), UNIQUE KEY `uq_cmp1_cmd_req` (`request_sha256`), KEY `ix_cmp1_cmd_scope` (`assignment_id`,`effective_date`,`command_status`), KEY `ix_cmp1_cmd_draft` (`approval_draft_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_award_receipts` (
 `award_receipt_id` bigint unsigned NOT NULL AUTO_INCREMENT, `award_command_id` bigint unsigned NOT NULL, `assignment_id` bigint unsigned NOT NULL, `review_cycle_id` bigint unsigned NOT NULL, `range_version_id` bigint unsigned NOT NULL, `budget_version_id` bigint unsigned NOT NULL, `award_kind` varchar(24) NOT NULL, `effective_date` date NOT NULL, `old_amount` decimal(24,6) NOT NULL, `new_amount` decimal(24,6) NOT NULL, `currency_code` char(3) NOT NULL, `pay_basis` varchar(24) NOT NULL, `budget_impact` decimal(24,6) NOT NULL, `purpose_code` varchar(64) NOT NULL, `request_sha256` char(64) NOT NULL, `predecessor_award_receipt_id` bigint unsigned DEFAULT NULL, `execution_key_hash` char(64) NOT NULL, `receipt_sha256` char(64) NOT NULL, `executed_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 `projection_salary_id` bigint unsigned DEFAULT NULL, `projection_element_id` int unsigned DEFAULT NULL, `projection_employee_id` varchar(20) DEFAULT NULL,
 PRIMARY KEY (`award_receipt_id`), UNIQUE KEY `uq_cmp1_awd_projection_salary` (`projection_salary_id`), UNIQUE KEY `uq_cmp1_awd_sha` (`receipt_sha256`), UNIQUE KEY `uq_cmp1_awd_cmd` (`award_command_id`), UNIQUE KEY `uq_cmp1_awd_pred` (`predecessor_award_receipt_id`), KEY `ix_cmp1_awd_scope` (`assignment_id`,`effective_date`,`award_receipt_id`), KEY `ix_cmp1_awd_budget` (`budget_version_id`,`currency_code`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_payroll_mappings` (
 `mapping_id` bigint unsigned NOT NULL AUTO_INCREMENT, `legal_entity_id` int unsigned NOT NULL, `currency_code` char(3) NOT NULL, `pay_basis` varchar(24) NOT NULL, `effective_from` date NOT NULL, `effective_to` date DEFAULT NULL, `element_version_id` bigint unsigned NOT NULL, `input_definition_id` bigint unsigned NOT NULL, `predecessor_mapping_id` bigint unsigned DEFAULT NULL, `mapping_sha256` char(64) NOT NULL, `created_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`mapping_id`), UNIQUE KEY `uq_cmp1_map_sha` (`mapping_sha256`), UNIQUE KEY `uq_cmp1_map_pred` (`predecessor_mapping_id`), KEY `ix_cmp1_map_scope` (`legal_entity_id`,`currency_code`,`pay_basis`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_payroll_handoffs` (
 `handoff_id` bigint unsigned NOT NULL AUTO_INCREMENT, `award_receipt_id` bigint unsigned NOT NULL, `payroll_relationship_id` bigint unsigned NOT NULL, `payroll_period_id` int unsigned NOT NULL, `calendar_period_id` bigint unsigned NOT NULL, `assignment_id` bigint unsigned NOT NULL, `approved_input_id` bigint unsigned NOT NULL, `approved_input_sha256` char(64) NOT NULL, `adapter_version` varchar(64) NOT NULL, `command_key` varchar(128) NOT NULL, `handoff_sha256` char(64) NOT NULL, `executed_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`handoff_id`), UNIQUE KEY `uq_cmp1_pay_sha` (`handoff_sha256`), UNIQUE KEY `uq_cmp1_pay_cmd` (`command_key`), UNIQUE KEY `uq_cmp1_pay_award` (`award_receipt_id`), KEY `ix_cmp1_pay_rel` (`payroll_relationship_id`,`payroll_period_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_reconciliations` (
 `reconciliation_id` bigint unsigned NOT NULL AUTO_INCREMENT, `assignment_id` bigint unsigned NOT NULL, `as_of_date` date NOT NULL, `governed_amount` decimal(24,6) NOT NULL, `legacy_amount` decimal(24,6) NOT NULL, `difference_amount` decimal(24,6) NOT NULL, `status_token` varchar(24) NOT NULL, `evidence_sha256` char(64) NOT NULL, `predecessor_reconciliation_id` bigint unsigned DEFAULT NULL, `reconciliation_sha256` char(64) NOT NULL, `reviewed_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`reconciliation_id`), UNIQUE KEY `uq_cmp1_rec_sha` (`reconciliation_sha256`), UNIQUE KEY `uq_cmp1_rec_pred` (`predecessor_reconciliation_id`), KEY `ix_cmp1_rec_scope` (`assignment_id`,`as_of_date`,`status_token`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_hrm_comp_recovery_evidence` (
 `recovery_evidence_id` bigint unsigned NOT NULL AUTO_INCREMENT, `reconciliation_id` bigint unsigned NOT NULL, `action_token` varchar(48) NOT NULL, `source_sha256` char(64) NOT NULL, `evidence_sha256` char(64) NOT NULL, `recovery_sha256` char(64) NOT NULL, `executed_by` int unsigned NOT NULL, `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY (`recovery_evidence_id`), UNIQUE KEY `uq_cmp1_rcv_sha` (`recovery_sha256`), KEY `ix_cmp1_rcv_rec` (`reconciliation_id`,`created_at`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TRIGGER `0_cmp1_rng_u` BEFORE UPDATE ON `0_hrm_comp_salary_ranges` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_rng_d` BEFORE DELETE ON `0_hrm_comp_salary_ranges` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_cyc_u` BEFORE UPDATE ON `0_hrm_comp_review_cycles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_cyc_d` BEFORE DELETE ON `0_hrm_comp_review_cycles` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_bud_u` BEFORE UPDATE ON `0_hrm_comp_budgets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_bud_d` BEFORE DELETE ON `0_hrm_comp_budgets` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_opn_u` BEFORE UPDATE ON `0_hrm_comp_opening_inventory` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_opn_d` BEFORE DELETE ON `0_hrm_comp_opening_inventory` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_opr_u` BEFORE UPDATE ON `0_hrm_comp_opening_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_opr_d` BEFORE DELETE ON `0_hrm_comp_opening_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_cpl_u` BEFORE UPDATE ON `0_hrm_comp_cutover_plans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_cpl_d` BEFORE DELETE ON `0_hrm_comp_cutover_plans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_cap_u` BEFORE UPDATE ON `0_hrm_comp_cutover_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_cap_d` BEFORE DELETE ON `0_hrm_comp_cutover_approvals` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_crc_u` BEFORE UPDATE ON `0_hrm_comp_cutover_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_crc_d` BEFORE DELETE ON `0_hrm_comp_cutover_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_cmd_d` BEFORE DELETE ON `0_hrm_comp_award_commands` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 command custody denies delete';
CREATE TRIGGER `0_cmp1_awd_u` BEFORE UPDATE ON `0_hrm_comp_award_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_awd_d` BEFORE DELETE ON `0_hrm_comp_award_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_map_u` BEFORE UPDATE ON `0_hrm_comp_payroll_mappings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_map_d` BEFORE DELETE ON `0_hrm_comp_payroll_mappings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_pay_u` BEFORE UPDATE ON `0_hrm_comp_payroll_handoffs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_pay_d` BEFORE DELETE ON `0_hrm_comp_payroll_handoffs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_rec_u` BEFORE UPDATE ON `0_hrm_comp_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_rec_d` BEFORE DELETE ON `0_hrm_comp_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';
CREATE TRIGGER `0_cmp1_rcv_u` BEFORE UPDATE ON `0_hrm_comp_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies update';
CREATE TRIGGER `0_cmp1_rcv_d` BEFORE DELETE ON `0_hrm_comp_recovery_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-CMP-001 immutable custody denies delete';

-- HRM-BEN-001 optional benefits core (source 1.0.740)
-- HRM-BEN-001 optional benefits core. Empty, policy-neutral, append-only custody.;
CREATE TABLE `0_hrm_ben_pack_adapter_versions` (
  `pack_adapter_version_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `adapter_code` varchar(64) NOT NULL,
  `version_token` varchar(64) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `capability_json` longtext NOT NULL,
  `data_contract_sha256` char(64) NOT NULL,
  `mapping_sha256` char(64) NOT NULL,
  `predecessor_adapter_version_id` bigint unsigned NULL,
  `adapter_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`pack_adapter_version_id`),
  UNIQUE KEY `uq_ben1_pad_sha` (`adapter_sha256`),
  UNIQUE KEY `uq_ben1_pad_ver` (`adapter_code`,`version_token`),
  UNIQUE KEY `uq_ben1_pad_pred` (`predecessor_adapter_version_id`),
  KEY `ix_ben1_pad_eff` (`adapter_code`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_provider_adapter_versions` (
  `provider_adapter_version_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `adapter_code` varchar(64) NOT NULL,
  `version_token` varchar(64) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `capability_json` longtext NOT NULL,
  `data_contract_sha256` char(64) NOT NULL,
  `mapping_sha256` char(64) NOT NULL,
  `minimization_sha256` char(64) NOT NULL,
  `predecessor_adapter_version_id` bigint unsigned NULL,
  `adapter_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`provider_adapter_version_id`),
  UNIQUE KEY `uq_ben1_prv_sha` (`adapter_sha256`),
  UNIQUE KEY `uq_ben1_prv_ver` (`adapter_code`,`version_token`),
  UNIQUE KEY `uq_ben1_prv_pred` (`predecessor_adapter_version_id`),
  KEY `ix_ben1_prv_eff` (`adapter_code`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_plans` (
  `plan_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `legal_entity_id` bigint unsigned NOT NULL,
  `plan_code` varchar(64) NOT NULL,
  `identity_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`plan_id`),
  UNIQUE KEY `uq_ben1_plan_code` (`legal_entity_id`,`plan_code`),
  UNIQUE KEY `uq_ben1_plan_sha` (`identity_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_plan_versions` (
  `plan_version_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `plan_id` bigint unsigned NOT NULL,
  `version_token` varchar(64) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `status_token` varchar(24) NOT NULL,
  `coverage_basis_code` varchar(64) NOT NULL,
  `contribution_basis_code` varchar(64) NOT NULL,
  `pack_adapter_version_id` bigint unsigned NULL,
  `provider_adapter_version_id` bigint unsigned NULL,
  `source_evidence_sha256` char(64) NOT NULL,
  `predecessor_plan_version_id` bigint unsigned NULL,
  `version_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`plan_version_id`),
  UNIQUE KEY `uq_ben1_pv_sha` (`version_sha256`),
  UNIQUE KEY `uq_ben1_pv_ver` (`plan_id`,`version_token`),
  UNIQUE KEY `uq_ben1_pv_pred` (`predecessor_plan_version_id`),
  KEY `ix_ben1_pv_eff` (`plan_id`,`effective_from`,`effective_to`,`status_token`),
  CONSTRAINT `fk_ben1_pvr_1` FOREIGN KEY (`plan_id`) REFERENCES `0_hrm_ben_plans` (`plan_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_pvr_2` FOREIGN KEY (`pack_adapter_version_id`) REFERENCES `0_hrm_ben_pack_adapter_versions` (`pack_adapter_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_pvr_3` FOREIGN KEY (`provider_adapter_version_id`) REFERENCES `0_hrm_ben_provider_adapter_versions` (`provider_adapter_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_pvr_4` FOREIGN KEY (`predecessor_plan_version_id`) REFERENCES `0_hrm_ben_plan_versions` (`plan_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_eligibility_versions` (
  `eligibility_version_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `plan_version_id` bigint unsigned NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `resolver_code` varchar(32) NOT NULL,
  `rule_payload_json` longtext NOT NULL,
  `rule_artifact_sha256` char(64) NOT NULL,
  `predecessor_eligibility_version_id` bigint unsigned NULL,
  `eligibility_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`eligibility_version_id`),
  UNIQUE KEY `uq_ben1_elig_sha` (`eligibility_sha256`),
  UNIQUE KEY `uq_ben1_elig_pred` (`predecessor_eligibility_version_id`),
  KEY `ix_ben1_elig_eff` (`plan_version_id`,`effective_from`,`effective_to`),
  CONSTRAINT `fk_ben1_eli_1` FOREIGN KEY (`plan_version_id`) REFERENCES `0_hrm_ben_plan_versions` (`plan_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_eli_2` FOREIGN KEY (`predecessor_eligibility_version_id`) REFERENCES `0_hrm_ben_eligibility_versions` (`eligibility_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_enrollment_windows` (
  `window_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `plan_version_id` bigint unsigned NOT NULL,
  `window_code` varchar(64) NOT NULL,
  `window_start` date NOT NULL,
  `window_end` date NOT NULL,
  `qualifying_basis_code` varchar(64) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `predecessor_window_id` bigint unsigned NULL,
  `window_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`window_id`),
  UNIQUE KEY `uq_ben1_win_sha` (`window_sha256`),
  UNIQUE KEY `uq_ben1_win_code` (`plan_version_id`,`window_code`),
  UNIQUE KEY `uq_ben1_win_pred` (`predecessor_window_id`),
  KEY `ix_ben1_win_date` (`plan_version_id`,`window_start`,`window_end`),
  CONSTRAINT `fk_ben1_win_1` FOREIGN KEY (`plan_version_id`) REFERENCES `0_hrm_ben_plan_versions` (`plan_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_win_2` FOREIGN KEY (`predecessor_window_id`) REFERENCES `0_hrm_ben_enrollment_windows` (`window_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_consents` (
  `consent_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `worker_id` bigint unsigned NOT NULL,
  `dependent_id` bigint unsigned NULL,
  `purpose_code` varchar(64) NOT NULL,
  `decision_token` varchar(24) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `evidence_sha256` char(64) NOT NULL,
  `predecessor_consent_id` bigint unsigned NULL,
  `consent_sha256` char(64) NOT NULL,
  `recorded_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`consent_id`),
  UNIQUE KEY `uq_ben1_con_sha` (`consent_sha256`),
  UNIQUE KEY `uq_ben1_con_pred` (`predecessor_consent_id`),
  KEY `ix_ben1_con_scope` (`worker_id`,`dependent_id`,`purpose_code`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_enrollments` (
  `enrollment_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `worker_id` bigint unsigned NOT NULL,
  `employment_id` bigint unsigned NOT NULL,
  `assignment_id` bigint unsigned NOT NULL,
  `legal_entity_id` bigint unsigned NOT NULL,
  `plan_id` bigint unsigned NOT NULL,
  `plan_version_id` bigint unsigned NOT NULL,
  `eligibility_version_id` bigint unsigned NOT NULL,
  `window_id` bigint unsigned NOT NULL,
  `enrollment_state` varchar(24) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `qualifying_basis_code` varchar(64) NOT NULL,
  `election_evidence_sha256` char(64) NOT NULL,
  `predecessor_enrollment_id` bigint unsigned NULL,
  `idempotency_hash` char(64) NOT NULL,
  `enrollment_sha256` char(64) NOT NULL,
  `recorded_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`enrollment_id`),
  UNIQUE KEY `uq_ben1_enr_sha` (`enrollment_sha256`),
  UNIQUE KEY `uq_ben1_enr_idem` (`idempotency_hash`),
  UNIQUE KEY `uq_ben1_enr_pred` (`predecessor_enrollment_id`),
  KEY `ix_ben1_enr_scope` (`worker_id`,`plan_id`,`effective_from`,`effective_to`),
  CONSTRAINT `fk_ben1_enr_1` FOREIGN KEY (`plan_id`) REFERENCES `0_hrm_ben_plans` (`plan_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_enr_2` FOREIGN KEY (`plan_version_id`) REFERENCES `0_hrm_ben_plan_versions` (`plan_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_enr_3` FOREIGN KEY (`eligibility_version_id`) REFERENCES `0_hrm_ben_eligibility_versions` (`eligibility_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_enr_4` FOREIGN KEY (`window_id`) REFERENCES `0_hrm_ben_enrollment_windows` (`window_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_enr_5` FOREIGN KEY (`predecessor_enrollment_id`) REFERENCES `0_hrm_ben_enrollments` (`enrollment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_enrollment_dependants` (
  `enrollment_dependant_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `enrollment_id` bigint unsigned NOT NULL,
  `dependent_id` bigint unsigned NULL,
  `consent_id` bigint unsigned NOT NULL,
  `coverage_relation_code` varchar(64) NOT NULL,
  `privacy_classification` varchar(64) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `relationship_evidence_sha256` char(64) NOT NULL,
  `binding_sha256` char(64) NOT NULL,
  `recorded_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`enrollment_dependant_id`),
  UNIQUE KEY `uq_ben1_dep_sha` (`binding_sha256`),
  UNIQUE KEY `uq_ben1_dep_scope` (`enrollment_id`,`dependent_id`,`effective_from`),
  KEY `ix_ben1_dep_priv` (`dependent_id`,`privacy_classification`),
  CONSTRAINT `fk_ben1_dep_1` FOREIGN KEY (`enrollment_id`) REFERENCES `0_hrm_ben_enrollments` (`enrollment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_dep_2` FOREIGN KEY (`consent_id`) REFERENCES `0_hrm_ben_consents` (`consent_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_life_event_type_versions` (
  `life_event_type_version_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `plan_version_id` bigint unsigned NOT NULL,
  `event_type_code` varchar(64) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `approval_required` tinyint(1) NOT NULL,
  `configuration_sha256` char(64) NOT NULL,
  `predecessor_event_type_version_id` bigint unsigned DEFAULT NULL,
  `event_type_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`life_event_type_version_id`),
  UNIQUE KEY `uq_ben1_let_sha` (`event_type_sha256`),
  UNIQUE KEY `uq_ben1_let_pred` (`predecessor_event_type_version_id`),
  KEY `ix_ben1_let_eff` (`plan_version_id`,`event_type_code`,`effective_from`,`effective_to`),
  CONSTRAINT `fk_ben1_let_1` FOREIGN KEY (`plan_version_id`) REFERENCES `0_hrm_ben_plan_versions` (`plan_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_let_2` FOREIGN KEY (`predecessor_event_type_version_id`) REFERENCES `0_hrm_ben_life_event_type_versions` (`life_event_type_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_life_event_requests` (
  `life_event_request_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `worker_id` bigint unsigned NOT NULL,
  `employment_id` bigint unsigned NOT NULL,
  `assignment_id` bigint unsigned NOT NULL,
  `legal_entity_id` bigint unsigned NOT NULL,
  `life_event_type_version_id` bigint unsigned NOT NULL,
  `enrollment_before_id` bigint unsigned NULL,
  `enrollment_after_id` bigint unsigned NULL,
  `occurrence_date` date NOT NULL,
  `effective_date` date NOT NULL,
  `event_evidence_sha256` char(64) NOT NULL,
  `idempotency_hash` char(64) NOT NULL,
  `request_sha256` char(64) NOT NULL,
  `requested_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`life_event_request_id`),
  UNIQUE KEY `uq_ben1_ler_sha` (`request_sha256`),
  UNIQUE KEY `uq_ben1_ler_idem` (`idempotency_hash`),
  KEY `ix_ben1_ler_scope` (`worker_id`,`effective_date`,`life_event_type_version_id`),
  CONSTRAINT `fk_ben1_ler_1` FOREIGN KEY (`life_event_type_version_id`) REFERENCES `0_hrm_ben_life_event_type_versions` (`life_event_type_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_ler_2` FOREIGN KEY (`enrollment_before_id`) REFERENCES `0_hrm_ben_enrollments` (`enrollment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_ler_3` FOREIGN KEY (`enrollment_after_id`) REFERENCES `0_hrm_ben_enrollments` (`enrollment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_life_event_reviews` (
  `life_event_review_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `life_event_request_id` bigint unsigned NOT NULL,
  `request_sha256` char(64) NOT NULL,
  `decision_token` varchar(24) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `review_sha256` char(64) NULL,
  `reviewed_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`life_event_review_id`),
  UNIQUE KEY `uq_ben1_lrv_sha` (`review_sha256`),
  UNIQUE KEY `uq_ben1_lrv_req` (`life_event_request_id`),
  CONSTRAINT `fk_ben1_lrv_1` FOREIGN KEY (`life_event_request_id`) REFERENCES `0_hrm_ben_life_event_requests` (`life_event_request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_life_events` (
  `life_event_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `life_event_request_id` bigint unsigned NOT NULL,
  `life_event_review_id` bigint unsigned NULL,
  `worker_id` bigint unsigned NOT NULL,
  `employment_id` bigint unsigned NOT NULL,
  `assignment_id` bigint unsigned NOT NULL,
  `legal_entity_id` bigint unsigned NOT NULL,
  `life_event_type_version_id` bigint unsigned NOT NULL,
  `enrollment_before_id` bigint unsigned NULL,
  `enrollment_after_id` bigint unsigned NULL,
  `occurrence_date` date NOT NULL,
  `effective_date` date NOT NULL,
  `event_evidence_sha256` char(64) NOT NULL,
  `request_sha256` char(64) NOT NULL,
  `review_sha256` char(64) NULL,
  `life_event_sha256` char(64) NOT NULL,
  `executed_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`life_event_id`),
  UNIQUE KEY `uq_ben1_evt_sha` (`life_event_sha256`),
  UNIQUE KEY `uq_ben1_evt_req` (`life_event_request_id`),
  KEY `ix_ben1_evt_scope` (`worker_id`,`effective_date`,`life_event_type_version_id`),
  CONSTRAINT `fk_ben1_evt_1` FOREIGN KEY (`life_event_request_id`) REFERENCES `0_hrm_ben_life_event_requests` (`life_event_request_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_evt_2` FOREIGN KEY (`life_event_review_id`) REFERENCES `0_hrm_ben_life_event_reviews` (`life_event_review_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_contribution_versions` (
  `contribution_version_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `plan_version_id` bigint unsigned NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `currency_code` char(3) NOT NULL,
  `unit_code` varchar(32) NOT NULL,
  `calculation_kind` varchar(32) NOT NULL,
  `employee_fixed_amount` decimal(20,6) NOT NULL,
  `employer_fixed_amount` decimal(20,6) NOT NULL,
  `costing_adapter_version_id` bigint unsigned NULL,
  `rounding_contract_sha256` char(64) NOT NULL,
  `source_evidence_sha256` char(64) NOT NULL,
  `predecessor_contribution_version_id` bigint unsigned NULL,
  `contribution_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`contribution_version_id`),
  UNIQUE KEY `uq_ben1_cver_sha` (`contribution_sha256`),
  UNIQUE KEY `uq_ben1_cver_pred` (`predecessor_contribution_version_id`),
  KEY `ix_ben1_cver_eff` (`plan_version_id`,`effective_from`,`effective_to`),
  CONSTRAINT `fk_ben1_cvr_1` FOREIGN KEY (`plan_version_id`) REFERENCES `0_hrm_ben_plan_versions` (`plan_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_cvr_2` FOREIGN KEY (`predecessor_contribution_version_id`) REFERENCES `0_hrm_ben_contribution_versions` (`contribution_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_contribution_receipts` (
  `contribution_receipt_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `enrollment_id` bigint unsigned NOT NULL,
  `contribution_version_id` bigint unsigned NOT NULL,
  `coverage_period_start` date NOT NULL,
  `coverage_period_end` date NOT NULL,
  `effective_date` date NOT NULL,
  `employee_amount` decimal(20,6) NOT NULL,
  `employer_amount` decimal(20,6) NOT NULL,
  `currency_code` char(3) NOT NULL,
  `unit_code` varchar(32) NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `idempotency_hash` char(64) NOT NULL,
  `receipt_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`contribution_receipt_id`),
  UNIQUE KEY `uq_ben1_crc_sha` (`receipt_sha256`),
  UNIQUE KEY `uq_ben1_crc_idem` (`idempotency_hash`),
  KEY `ix_ben1_crc_scope` (`enrollment_id`,`coverage_period_start`,`coverage_period_end`),
  CONSTRAINT `fk_ben1_crc_1` FOREIGN KEY (`enrollment_id`) REFERENCES `0_hrm_ben_enrollments` (`enrollment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_crc_2` FOREIGN KEY (`contribution_version_id`) REFERENCES `0_hrm_ben_contribution_versions` (`contribution_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_arrears` (
  `arrears_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `contribution_receipt_id` bigint unsigned NOT NULL,
  `portion_code` varchar(16) NOT NULL,
  `period_start` varchar(96) NOT NULL,
  `period_end` varchar(96) NOT NULL,
  `amount` decimal(20,6) NOT NULL,
  `currency_code` char(3) NOT NULL,
  `unit_code` varchar(32) NOT NULL,
  `reason_code` varchar(64) NOT NULL,
  `source_obligation_sha256` char(64) NOT NULL,
  `obligation_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`arrears_id`),
  UNIQUE KEY `uq_ben1_arr_sha` (`obligation_sha256`),
  KEY `ix_ben1_arr_receipt` (`contribution_receipt_id`,`portion_code`),
  CONSTRAINT `fk_ben1_arr_1` FOREIGN KEY (`contribution_receipt_id`) REFERENCES `0_hrm_ben_contribution_receipts` (`contribution_receipt_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_arrears_movements` (
  `arrears_movement_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `arrears_id` bigint unsigned NOT NULL,
  `movement_kind` varchar(32) NOT NULL,
  `amount` decimal(20,6) NOT NULL,
  `effective_date` date NOT NULL,
  `source_sha256` char(64) NOT NULL,
  `payroll_handoff_id` bigint unsigned NULL,
  `predecessor_movement_id` bigint unsigned NULL,
  `movement_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`arrears_movement_id`),
  UNIQUE KEY `uq_ben1_amv_sha` (`movement_sha256`),
  UNIQUE KEY `uq_ben1_amv_pred` (`predecessor_movement_id`),
  KEY `ix_ben1_amv_scope` (`arrears_id`,`effective_date`),
  CONSTRAINT `fk_ben1_amv_1` FOREIGN KEY (`arrears_id`) REFERENCES `0_hrm_ben_arrears` (`arrears_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_amv_2` FOREIGN KEY (`predecessor_movement_id`) REFERENCES `0_hrm_ben_arrears_movements` (`arrears_movement_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_continuations` (
  `continuation_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `enrollment_id` bigint unsigned NOT NULL,
  `pack_adapter_version_id` bigint unsigned NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `status_change_evidence_sha256` char(64) NOT NULL,
  `entitlement_evidence_sha256` char(64) NOT NULL,
  `predecessor_continuation_id` bigint unsigned NULL,
  `continuation_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`continuation_id`),
  UNIQUE KEY `uq_ben1_cnt_sha` (`continuation_sha256`),
  UNIQUE KEY `uq_ben1_cnt_pred` (`predecessor_continuation_id`),
  KEY `ix_ben1_cnt_scope` (`enrollment_id`,`effective_from`,`effective_to`),
  CONSTRAINT `fk_ben1_cnt_1` FOREIGN KEY (`enrollment_id`) REFERENCES `0_hrm_ben_enrollments` (`enrollment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_cnt_2` FOREIGN KEY (`pack_adapter_version_id`) REFERENCES `0_hrm_ben_pack_adapter_versions` (`pack_adapter_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_cnt_3` FOREIGN KEY (`predecessor_continuation_id`) REFERENCES `0_hrm_ben_continuations` (`continuation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_payroll_mappings` (
  `mapping_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `legal_entity_id` bigint unsigned NOT NULL,
  `plan_version_id` bigint unsigned NOT NULL,
  `portion_code` varchar(16) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `element_version_id` bigint unsigned NOT NULL,
  `input_definition_id` bigint unsigned NOT NULL,
  `unit_code` varchar(32) NOT NULL,
  `predecessor_mapping_id` bigint unsigned NULL,
  `mapping_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`mapping_id`),
  UNIQUE KEY `uq_ben1_pmap_sha` (`mapping_sha256`),
  UNIQUE KEY `uq_ben1_pmap_pred` (`predecessor_mapping_id`),
  KEY `ix_ben1_pmap_eff` (`legal_entity_id`,`plan_version_id`,`portion_code`,`effective_from`,`effective_to`),
  CONSTRAINT `fk_ben1_pmp_1` FOREIGN KEY (`plan_version_id`) REFERENCES `0_hrm_ben_plan_versions` (`plan_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_pmp_2` FOREIGN KEY (`predecessor_mapping_id`) REFERENCES `0_hrm_ben_payroll_mappings` (`mapping_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_payroll_handoffs` (
  `handoff_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `contribution_receipt_id` bigint unsigned NOT NULL,
  `mapping_id` bigint unsigned NOT NULL,
  `portion_code` varchar(16) NOT NULL,
  `payroll_relationship_id` bigint unsigned NOT NULL,
  `payroll_period_id` bigint unsigned NOT NULL,
  `calendar_period_id` bigint unsigned NOT NULL,
  `assignment_id` bigint unsigned NOT NULL,
  `amount` decimal(20,6) NOT NULL,
  `approved_input_id` bigint unsigned NOT NULL,
  `approved_input_sha256` char(64) NOT NULL,
  `adapter_version` varchar(64) NOT NULL,
  `command_key` varchar(160) NOT NULL,
  `handoff_sha256` char(64) NOT NULL,
  `executed_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`handoff_id`),
  UNIQUE KEY `uq_ben1_pho_sha` (`handoff_sha256`),
  UNIQUE KEY `uq_ben1_pho_cmd` (`command_key`),
  UNIQUE KEY `uq_ben1_pho_receipt_portion` (`contribution_receipt_id`,`portion_code`),
  CONSTRAINT `fk_ben1_pho_1` FOREIGN KEY (`contribution_receipt_id`) REFERENCES `0_hrm_ben_contribution_receipts` (`contribution_receipt_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_pho_2` FOREIGN KEY (`mapping_id`) REFERENCES `0_hrm_ben_payroll_mappings` (`mapping_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_balance_mappings` (
  `balance_mapping_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `legal_entity_id` bigint unsigned NOT NULL,
  `plan_version_id` bigint unsigned NOT NULL,
  `portion_code` varchar(16) NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NULL,
  `balance_definition_id` bigint unsigned NOT NULL,
  `predecessor_balance_mapping_id` bigint unsigned NULL,
  `mapping_sha256` char(64) NOT NULL,
  `created_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`balance_mapping_id`),
  UNIQUE KEY `uq_ben1_bmap_sha` (`mapping_sha256`),
  UNIQUE KEY `uq_ben1_bmap_pred` (`predecessor_balance_mapping_id`),
  KEY `ix_ben1_bmap_eff` (`legal_entity_id`,`plan_version_id`,`portion_code`,`effective_from`,`effective_to`),
  CONSTRAINT `fk_ben1_bmp_1` FOREIGN KEY (`plan_version_id`) REFERENCES `0_hrm_ben_plan_versions` (`plan_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_bmp_2` FOREIGN KEY (`predecessor_balance_mapping_id`) REFERENCES `0_hrm_ben_balance_mappings` (`balance_mapping_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_balance_handoffs` (
  `balance_handoff_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `arrears_id` bigint unsigned NOT NULL,
  `balance_mapping_id` bigint unsigned NOT NULL,
  `pay_core_movement_id` bigint unsigned NOT NULL,
  `pay_core_movement_sha256` char(64) NOT NULL,
  `boundary_version` varchar(64) NOT NULL,
  `command_key` varchar(160) NOT NULL,
  `handoff_sha256` char(64) NOT NULL,
  `recorded_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`balance_handoff_id`),
  UNIQUE KEY `uq_ben1_bho_sha` (`handoff_sha256`),
  UNIQUE KEY `uq_ben1_bho_cmd` (`command_key`),
  UNIQUE KEY `uq_ben1_bho_arrears` (`arrears_id`),
  CONSTRAINT `fk_ben1_bho_1` FOREIGN KEY (`arrears_id`) REFERENCES `0_hrm_ben_arrears` (`arrears_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_bho_2` FOREIGN KEY (`balance_mapping_id`) REFERENCES `0_hrm_ben_balance_mappings` (`balance_mapping_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_provider_operations` (
  `provider_operation_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `enrollment_id` bigint unsigned NOT NULL,
  `provider_adapter_version_id` bigint unsigned NULL,
  `operation_code` varchar(64) NOT NULL,
  `participant_reference_sha256` char(64) NOT NULL,
  `dependant_scope_sha256` char(64) NOT NULL,
  `request_payload_json` longtext NOT NULL,
  `request_sha256` char(64) NOT NULL,
  `idempotency_hash` char(64) NOT NULL,
  `attempt_no` int unsigned NOT NULL,
  `response_status` varchar(24) NOT NULL,
  `response_sha256` char(64) NULL,
  `acknowledgement_ref_sha256` char(64) NULL,
  `reconciliation_state` varchar(24) NOT NULL,
  `retry_state` varchar(24) NOT NULL,
  `recovery_state` varchar(24) NOT NULL,
  `operation_sha256` char(64) NOT NULL,
  `recorded_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`provider_operation_id`),
  UNIQUE KEY `uq_ben1_pop_sha` (`operation_sha256`),
  UNIQUE KEY `uq_ben1_pop_attempt` (`idempotency_hash`,`attempt_no`),
  KEY `ix_ben1_pop_state` (`provider_adapter_version_id`,`reconciliation_state`,`retry_state`,`recovery_state`),
  CONSTRAINT `fk_ben1_pop_1` FOREIGN KEY (`enrollment_id`) REFERENCES `0_hrm_ben_enrollments` (`enrollment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_pop_2` FOREIGN KEY (`provider_adapter_version_id`) REFERENCES `0_hrm_ben_provider_adapter_versions` (`provider_adapter_version_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TABLE `0_hrm_ben_provider_reconciliations` (
  `provider_reconciliation_id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `provider_operation_id` bigint unsigned NOT NULL,
  `expected_sha256` char(64) NOT NULL,
  `observed_sha256` char(64) NULL,
  `status_token` varchar(24) NOT NULL,
  `evidence_sha256` char(64) NOT NULL,
  `predecessor_reconciliation_id` bigint unsigned NULL,
  `reconciliation_sha256` char(64) NOT NULL,
  `reviewed_by` bigint unsigned NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`provider_reconciliation_id`),
  UNIQUE KEY `uq_ben1_prec_sha` (`reconciliation_sha256`),
  UNIQUE KEY `uq_ben1_prec_pred` (`predecessor_reconciliation_id`),
  KEY `ix_ben1_prec_op` (`provider_operation_id`,`status_token`),
  CONSTRAINT `fk_ben1_prc_1` FOREIGN KEY (`provider_operation_id`) REFERENCES `0_hrm_ben_provider_operations` (`provider_operation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ben1_prc_2` FOREIGN KEY (`predecessor_reconciliation_id`) REFERENCES `0_hrm_ben_provider_reconciliations` (`provider_reconciliation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
CREATE TRIGGER `0_ben1_pad_u` BEFORE UPDATE ON `0_hrm_ben_pack_adapter_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_pad_d` BEFORE DELETE ON `0_hrm_ben_pack_adapter_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_prv_u` BEFORE UPDATE ON `0_hrm_ben_provider_adapter_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_prv_d` BEFORE DELETE ON `0_hrm_ben_provider_adapter_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_pln_u` BEFORE UPDATE ON `0_hrm_ben_plans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_pln_d` BEFORE DELETE ON `0_hrm_ben_plans` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_pvr_u` BEFORE UPDATE ON `0_hrm_ben_plan_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_pvr_d` BEFORE DELETE ON `0_hrm_ben_plan_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_eli_u` BEFORE UPDATE ON `0_hrm_ben_eligibility_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_eli_d` BEFORE DELETE ON `0_hrm_ben_eligibility_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_win_u` BEFORE UPDATE ON `0_hrm_ben_enrollment_windows` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_win_d` BEFORE DELETE ON `0_hrm_ben_enrollment_windows` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_con_u` BEFORE UPDATE ON `0_hrm_ben_consents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_con_d` BEFORE DELETE ON `0_hrm_ben_consents` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_enr_u` BEFORE UPDATE ON `0_hrm_ben_enrollments` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_enr_d` BEFORE DELETE ON `0_hrm_ben_enrollments` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_dep_u` BEFORE UPDATE ON `0_hrm_ben_enrollment_dependants` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_dep_d` BEFORE DELETE ON `0_hrm_ben_enrollment_dependants` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_let_u` BEFORE UPDATE ON `0_hrm_ben_life_event_type_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_let_d` BEFORE DELETE ON `0_hrm_ben_life_event_type_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_ler_u` BEFORE UPDATE ON `0_hrm_ben_life_event_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_ler_d` BEFORE DELETE ON `0_hrm_ben_life_event_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_lrv_u` BEFORE UPDATE ON `0_hrm_ben_life_event_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_lrv_d` BEFORE DELETE ON `0_hrm_ben_life_event_reviews` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_evt_u` BEFORE UPDATE ON `0_hrm_ben_life_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_evt_d` BEFORE DELETE ON `0_hrm_ben_life_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_cvr_u` BEFORE UPDATE ON `0_hrm_ben_contribution_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_cvr_d` BEFORE DELETE ON `0_hrm_ben_contribution_versions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_crc_u` BEFORE UPDATE ON `0_hrm_ben_contribution_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_crc_d` BEFORE DELETE ON `0_hrm_ben_contribution_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_arr_u` BEFORE UPDATE ON `0_hrm_ben_arrears` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_arr_d` BEFORE DELETE ON `0_hrm_ben_arrears` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_amv_u` BEFORE UPDATE ON `0_hrm_ben_arrears_movements` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_amv_d` BEFORE DELETE ON `0_hrm_ben_arrears_movements` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_cnt_u` BEFORE UPDATE ON `0_hrm_ben_continuations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_cnt_d` BEFORE DELETE ON `0_hrm_ben_continuations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_pmp_u` BEFORE UPDATE ON `0_hrm_ben_payroll_mappings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_pmp_d` BEFORE DELETE ON `0_hrm_ben_payroll_mappings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_pho_u` BEFORE UPDATE ON `0_hrm_ben_payroll_handoffs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_pho_d` BEFORE DELETE ON `0_hrm_ben_payroll_handoffs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_bmp_u` BEFORE UPDATE ON `0_hrm_ben_balance_mappings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_bmp_d` BEFORE DELETE ON `0_hrm_ben_balance_mappings` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_bho_u` BEFORE UPDATE ON `0_hrm_ben_balance_handoffs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_bho_d` BEFORE DELETE ON `0_hrm_ben_balance_handoffs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_pop_u` BEFORE UPDATE ON `0_hrm_ben_provider_operations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_pop_d` BEFORE DELETE ON `0_hrm_ben_provider_operations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';
CREATE TRIGGER `0_ben1_prc_u` BEFORE UPDATE ON `0_hrm_ben_provider_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be updated';
CREATE TRIGGER `0_ben1_prc_d` BEFORE DELETE ON `0_hrm_ben_provider_reconciliations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-BEN-001 immutable evidence cannot be deleted';

-- HRM-ESS-002 full ESS/MSS workforce experience (source 1.0.758)
CREATE TABLE `0_hrm_ess_002_delegation_capabilities` (
  `capability_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `delegation_id` bigint(20) unsigned NOT NULL,
  `legal_entity_id` bigint(20) unsigned NOT NULL,
  `capability_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `effective_from` date NOT NULL,
  `effective_to` date NOT NULL,
  `grant_reason_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `capability_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `granted_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`capability_id`),
  UNIQUE KEY `uq_ess2_cap_sha` (`capability_sha256`),
  UNIQUE KEY `uq_ess2_cap_scope` (`delegation_id`,`legal_entity_id`,`capability_code`,`effective_from`),
  KEY `ix_ess2_cap_asof` (`delegation_id`,`capability_code`,`effective_from`,`effective_to`),
  CONSTRAINT `fk_ess2_cap_delegation` FOREIGN KEY (`delegation_id`) REFERENCES `0_hrm_ess_manager_delegations` (`delegation_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE `0_hrm_ess_002_delegation_revocations` (
  `revocation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `capability_id` bigint(20) unsigned NOT NULL,
  `revoked_at` datetime NOT NULL,
  `reason_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revocation_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `revoked_by` smallint(6) unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`revocation_id`),
  UNIQUE KEY `uq_ess2_rev_sha` (`revocation_sha256`),
  UNIQUE KEY `uq_ess2_rev_cap` (`capability_id`),
  KEY `ix_ess2_rev_time` (`capability_id`,`revoked_at`),
  CONSTRAINT `fk_ess2_rev_capability` FOREIGN KEY (`capability_id`) REFERENCES `0_hrm_ess_002_delegation_capabilities` (`capability_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TABLE `0_hrm_ess_002_command_receipts` (
  `receipt_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `actor_user_id` smallint(6) unsigned NOT NULL,
  `worker_id` bigint(20) unsigned NOT NULL,
  `assignment_id` bigint(20) unsigned NOT NULL,
  `legal_entity_id` bigint(20) unsigned NOT NULL,
  `command_type` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `idempotency_hash` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `result_json` text NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`receipt_id`),
  UNIQUE KEY `uq_ess2_cmd_idem` (`idempotency_hash`),
  KEY `ix_ess2_cmd_worker` (`worker_id`,`command_type`,`created_at`),
  KEY `ix_ess2_cmd_assignment` (`assignment_id`),
  KEY `ix_ess2_cmd_legal_entity` (`legal_entity_id`),
  CONSTRAINT `fk_ess2_cmd_worker` FOREIGN KEY (`worker_id`) REFERENCES `0_hrm_workers` (`worker_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ess2_cmd_assignment` FOREIGN KEY (`assignment_id`) REFERENCES `0_hrm_assignments` (`assignment_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT `fk_ess2_cmd_legal_entity` FOREIGN KEY (`legal_entity_id`) REFERENCES `0_hrm_legal_entities` (`legal_entity_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_ess2_cap_u` BEFORE UPDATE ON `0_hrm_ess_002_delegation_capabilities` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ESS-002 immutable delegation capability cannot be updated';
CREATE TRIGGER `0_ess2_cap_d` BEFORE DELETE ON `0_hrm_ess_002_delegation_capabilities` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ESS-002 immutable delegation capability cannot be deleted';
CREATE TRIGGER `0_ess2_rev_u` BEFORE UPDATE ON `0_hrm_ess_002_delegation_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ESS-002 immutable delegation revocation cannot be updated';
CREATE TRIGGER `0_ess2_rev_d` BEFORE DELETE ON `0_hrm_ess_002_delegation_revocations` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ESS-002 immutable delegation revocation cannot be deleted';
CREATE TRIGGER `0_ess2_cmd_u` BEFORE UPDATE ON `0_hrm_ess_002_command_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ESS-002 immutable command receipt cannot be updated';
CREATE TRIGGER `0_ess2_cmd_d` BEFORE DELETE ON `0_hrm_ess_002_command_receipts` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ESS-002 immutable command receipt cannot be deleted';

-- HRM-ANL-001 GROUP metric_catalog
CREATE TABLE IF NOT EXISTS `0_hrm_anl_001_metric_definitions` (
 `metric_definition_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `metric_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `definition_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_model_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `value_type_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `unit_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `currency_semantics_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `as_of_semantics_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `aggregation_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_contract_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `field_policy_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `object_policy_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `definition_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `valid_from` datetime NOT NULL,
 `expires_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`metric_definition_id`),
 UNIQUE KEY `uq_hanl1_md_lineage` (`metric_definition_id`,`company_id`),
 UNIQUE KEY `uq_hanl1_md_keyver` (`company_id`,`metric_key`,`definition_version`),
 UNIQUE KEY `uq_hanl1_md_sha` (`definition_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_hanl1_md_u` BEFORE UPDATE ON `0_hrm_anl_001_metric_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_metric_definitions row cannot be updated';
CREATE TRIGGER `0_hanl1_md_d` BEFORE DELETE ON `0_hrm_anl_001_metric_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_metric_definitions row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_anl_001_suppression_policies` (
 `suppression_policy_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `policy_key` varchar(96) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `policy_version` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `minimum_cohort_size` int(10) unsigned NOT NULL,
 `suppress_exact_counts` tinyint(1) NOT NULL,
 `export_allowed` tinyint(1) NOT NULL,
 `policy_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `reviewed_by` bigint(20) unsigned NOT NULL,
 `approved_by` bigint(20) unsigned NOT NULL,
 `valid_from` datetime NOT NULL,
 `expires_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`suppression_policy_id`),
 UNIQUE KEY `uq_hanl1_sp_lineage` (`suppression_policy_id`,`company_id`),
 UNIQUE KEY `uq_hanl1_sp_keyver` (`company_id`,`policy_key`,`policy_version`),
 UNIQUE KEY `uq_hanl1_sp_sha` (`policy_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_hanl1_sp_u` BEFORE UPDATE ON `0_hrm_anl_001_suppression_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_suppression_policies row cannot be updated';
CREATE TRIGGER `0_hanl1_sp_d` BEFORE DELETE ON `0_hrm_anl_001_suppression_policies` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_suppression_policies row cannot be deleted';
-- HRM-ANL-001 END GROUP metric_catalog

-- HRM-ANL-001 GROUP snapshot_custody
CREATE TABLE IF NOT EXISTS `0_hrm_anl_001_snapshot_requests` (
 `snapshot_request_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `metric_definition_id` bigint(20) unsigned NOT NULL,
 `suppression_policy_id` bigint(20) unsigned NOT NULL,
 `as_of_utc` datetime NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `filter_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `object_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `field_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_watermark_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `requested_by` bigint(20) unsigned NOT NULL,
 `purpose_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `requested_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`snapshot_request_id`),
 UNIQUE KEY `uq_hanl1_sr_lineage` (`snapshot_request_id`,`company_id`),
 UNIQUE KEY `uq_hanl1_sr_sha` (`request_sha256`),
 KEY `ix_hanl1_sr_metric_asof` (`company_id`,`metric_definition_id`,`as_of_utc`),
 CONSTRAINT `fk_hanl1_sr_metric` FOREIGN KEY (`metric_definition_id`,`company_id`) REFERENCES `0_hrm_anl_001_metric_definitions` (`metric_definition_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_hanl1_sr_policy` FOREIGN KEY (`suppression_policy_id`,`company_id`) REFERENCES `0_hrm_anl_001_suppression_policies` (`suppression_policy_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_hanl1_sr_u` BEFORE UPDATE ON `0_hrm_anl_001_snapshot_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_snapshot_requests row cannot be updated';
CREATE TRIGGER `0_hanl1_sr_d` BEFORE DELETE ON `0_hrm_anl_001_snapshot_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_snapshot_requests row cannot be deleted';

CREATE TABLE IF NOT EXISTS `0_hrm_anl_001_snapshots` (
 `snapshot_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `snapshot_request_id` bigint(20) unsigned NOT NULL,
 `row_count` bigint(20) unsigned NOT NULL,
 `suppressed_row_count` bigint(20) unsigned NOT NULL,
 `source_total_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `result_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `snapshot_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `status_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `captured_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`snapshot_id`),
 UNIQUE KEY `uq_hanl1_ss_lineage` (`snapshot_id`,`company_id`),
 UNIQUE KEY `uq_hanl1_ss_request` (`snapshot_request_id`),
 UNIQUE KEY `uq_hanl1_ss_sha` (`snapshot_sha256`),
 CONSTRAINT `fk_hanl1_ss_request` FOREIGN KEY (`snapshot_request_id`,`company_id`) REFERENCES `0_hrm_anl_001_snapshot_requests` (`snapshot_request_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_hanl1_ss_u` BEFORE UPDATE ON `0_hrm_anl_001_snapshots` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_snapshots row cannot be updated';
CREATE TRIGGER `0_hanl1_ss_d` BEFORE DELETE ON `0_hrm_anl_001_snapshots` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_snapshots row cannot be deleted';
-- HRM-ANL-001 END GROUP snapshot_custody

-- HRM-ANL-001 GROUP query_governance
CREATE TABLE IF NOT EXISTS `0_hrm_anl_001_query_audits` (
 `query_audit_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `metric_definition_id` bigint(20) unsigned NOT NULL,
 `snapshot_id` bigint(20) unsigned NOT NULL,
 `actor_user_id` bigint(20) unsigned NOT NULL,
 `query_purpose_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `filter_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `object_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `field_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `as_of_utc` datetime NOT NULL,
 `currency_code` char(3) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `decision_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `suppression_applied` tinyint(1) NOT NULL,
 `cohort_size_band_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `export_requested` tinyint(1) NOT NULL,
 `export_allowed` tinyint(1) NOT NULL,
 `drilldown_requested` tinyint(1) NOT NULL,
 `query_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `occurred_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`query_audit_id`),
 UNIQUE KEY `uq_hanl1_qa_lineage` (`query_audit_id`,`company_id`),
 UNIQUE KEY `uq_hanl1_qa_sha` (`query_sha256`),
 KEY `ix_hanl1_qa_actor_time` (`company_id`,`actor_user_id`,`occurred_at`),
 CONSTRAINT `fk_hanl1_qa_metric` FOREIGN KEY (`metric_definition_id`,`company_id`) REFERENCES `0_hrm_anl_001_metric_definitions` (`metric_definition_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT,
 CONSTRAINT `fk_hanl1_qa_snapshot` FOREIGN KEY (`snapshot_id`,`company_id`) REFERENCES `0_hrm_anl_001_snapshots` (`snapshot_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_hanl1_qa_u` BEFORE UPDATE ON `0_hrm_anl_001_query_audits` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_query_audits row cannot be updated';
CREATE TRIGGER `0_hanl1_qa_d` BEFORE DELETE ON `0_hrm_anl_001_query_audits` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-ANL-001 immutable hrm_anl_001_query_audits row cannot be deleted';

-- HRM-ANL-001 END GROUP query_governance

-- PAY-AI-001 GROUP request_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_ai_001_requests` (
 `ai_request_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `capability_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `purpose_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `actor_user_id` bigint(20) unsigned NOT NULL,
 `authorized_input_refs_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `object_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `field_scope_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `data_minimization_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_policy_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `opt_out_checked` tinyint(1) NOT NULL,
 `request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `requested_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`ai_request_id`),
 UNIQUE KEY `uq_pai1_rq_lineage` (`ai_request_id`,`company_id`),
 UNIQUE KEY `uq_pai1_rq_sha` (`request_sha256`),
 KEY `ix_pai1_rq_actor_time` (`company_id`,`actor_user_id`,`requested_at`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pai1_rq_u` BEFORE UPDATE ON `0_hrm_pay_ai_001_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-AI-001 immutable hrm_pay_ai_001_requests row cannot be updated';
CREATE TRIGGER `0_pai1_rq_d` BEFORE DELETE ON `0_hrm_pay_ai_001_requests` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-AI-001 immutable hrm_pay_ai_001_requests row cannot be deleted';
-- PAY-AI-001 END GROUP request_custody

-- PAY-AI-001 GROUP output_custody
CREATE TABLE IF NOT EXISTS `0_hrm_pay_ai_001_outputs` (
 `ai_output_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `ai_request_id` bigint(20) unsigned NOT NULL,
 `provider_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `model_version` varchar(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `generated_content_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `grounding_refs_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `confidence_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `abstained` tinyint(1) NOT NULL,
 `provider_failure` tinyint(1) NOT NULL,
 `output_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `generated_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`ai_output_id`),
 UNIQUE KEY `uq_pai1_ou_lineage` (`ai_output_id`,`company_id`),
 UNIQUE KEY `uq_pai1_ou_sha` (`output_sha256`),
 KEY `ix_pai1_ou_request` (`company_id`,`ai_request_id`,`generated_at`),
 CONSTRAINT `fk_pai1_ou_request` FOREIGN KEY (`ai_request_id`,`company_id`) REFERENCES `0_hrm_pay_ai_001_requests` (`ai_request_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_pai1_ou_u` BEFORE UPDATE ON `0_hrm_pay_ai_001_outputs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-AI-001 immutable hrm_pay_ai_001_outputs row cannot be updated';
CREATE TRIGGER `0_pai1_ou_d` BEFORE DELETE ON `0_hrm_pay_ai_001_outputs` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-AI-001 immutable hrm_pay_ai_001_outputs row cannot be deleted';
-- PAY-AI-001 END GROUP output_custody

-- HRM-TAL-001 GROUP skill_definition_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_skill_definitions` (
 `skill_definition_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `skill_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `skill_name` varchar(140) NOT NULL,
 `category_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `description` text,
 `proficiency_scale_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `effective_from` date NOT NULL,
 `effective_to` date DEFAULT NULL,
 `definition_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`skill_definition_id`),
 UNIQUE KEY `uq_htal1_sd_lineage` (`skill_definition_id`,`company_id`),
 UNIQUE KEY `uq_htal1_sd_version` (`company_id`,`skill_code`,`effective_from`),
 UNIQUE KEY `uq_htal1_sd_sha` (`definition_sha256`),
 KEY `ix_htal1_sd_effective` (`company_id`,`skill_code`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_sd_u` BEFORE UPDATE ON `0_hrm_tal_001_skill_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_skill_definitions row cannot be updated';
CREATE TRIGGER `0_htal1_sd_d` BEFORE DELETE ON `0_hrm_tal_001_skill_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_skill_definitions row cannot be deleted';
-- HRM-TAL-001 END GROUP skill_definition_custody

-- HRM-TAL-001 GROUP skill_evidence_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_employee_skill_evidence` (
 `employee_skill_evidence_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `skill_definition_id` bigint(20) unsigned NOT NULL,
 `employee_id` varchar(20) NOT NULL,
 `evidence_type_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `proficiency_value` decimal(9,4) DEFAULT NULL,
 `evidence_date` date NOT NULL,
 `valid_from` date NOT NULL,
 `valid_to` date DEFAULT NULL,
 `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`employee_skill_evidence_id`),
 UNIQUE KEY `uq_htal1_se_lineage` (`employee_skill_evidence_id`,`company_id`),
 UNIQUE KEY `uq_htal1_se_sha` (`evidence_sha256`),
 KEY `ix_htal1_se_employee` (`company_id`,`employee_id`,`valid_from`,`valid_to`),
 KEY `ix_htal1_se_skill` (`company_id`,`skill_definition_id`,`evidence_date`),
 CONSTRAINT `fk_htal1_se_skill` FOREIGN KEY (`skill_definition_id`,`company_id`) REFERENCES `0_hrm_tal_001_skill_definitions` (`skill_definition_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_se_u` BEFORE UPDATE ON `0_hrm_tal_001_employee_skill_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_employee_skill_evidence row cannot be updated';
CREATE TRIGGER `0_htal1_se_d` BEFORE DELETE ON `0_hrm_tal_001_employee_skill_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_employee_skill_evidence row cannot be deleted';
-- HRM-TAL-001 END GROUP skill_evidence_custody

-- HRM-TAL-001 GROUP certification_definition_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_certification_definitions` (
 `certification_definition_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `certification_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `certification_name` varchar(180) NOT NULL,
 `issuer_name` varchar(180) NOT NULL,
 `category_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `expiry_policy_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `default_validity_days` int(10) unsigned DEFAULT NULL,
 `effective_from` date NOT NULL,
 `effective_to` date DEFAULT NULL,
 `definition_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`certification_definition_id`),
 UNIQUE KEY `uq_htal1_cd_lineage` (`certification_definition_id`,`company_id`),
 UNIQUE KEY `uq_htal1_cd_version` (`company_id`,`certification_code`,`effective_from`),
 UNIQUE KEY `uq_htal1_cd_sha` (`definition_sha256`),
 KEY `ix_htal1_cd_effective` (`company_id`,`certification_code`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_cd_u` BEFORE UPDATE ON `0_hrm_tal_001_certification_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_certification_definitions row cannot be updated';
CREATE TRIGGER `0_htal1_cd_d` BEFORE DELETE ON `0_hrm_tal_001_certification_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_certification_definitions row cannot be deleted';
-- HRM-TAL-001 END GROUP certification_definition_custody

-- HRM-TAL-001 GROUP certification_evidence_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_employee_certification_evidence` (
 `employee_certification_evidence_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `certification_definition_id` bigint(20) unsigned NOT NULL,
 `employee_id` varchar(20) NOT NULL,
 `credential_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `issued_on` date NOT NULL,
 `expires_on` date DEFAULT NULL,
 `verification_status_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `verification_evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`employee_certification_evidence_id`),
 UNIQUE KEY `uq_htal1_ce_lineage` (`employee_certification_evidence_id`,`company_id`),
 UNIQUE KEY `uq_htal1_ce_sha` (`evidence_sha256`),
 KEY `ix_htal1_ce_employee` (`company_id`,`employee_id`,`issued_on`,`expires_on`),
 KEY `ix_htal1_ce_cert` (`company_id`,`certification_definition_id`,`issued_on`),
 CONSTRAINT `fk_htal1_ce_cert` FOREIGN KEY (`certification_definition_id`,`company_id`) REFERENCES `0_hrm_tal_001_certification_definitions` (`certification_definition_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_ce_u` BEFORE UPDATE ON `0_hrm_tal_001_employee_certification_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_employee_certification_evidence row cannot be updated';
CREATE TRIGGER `0_htal1_ce_d` BEFORE DELETE ON `0_hrm_tal_001_employee_certification_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_employee_certification_evidence row cannot be deleted';
-- HRM-TAL-001 END GROUP certification_evidence_custody

-- HRM-TAL-001 GROUP performance_cycle_definition_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_performance_cycle_definitions` (
 `performance_cycle_definition_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `cycle_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `cycle_name` varchar(140) NOT NULL,
 `purpose_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `period_start` date NOT NULL,
 `period_end` date NOT NULL,
 `rating_scale_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `effective_from` date NOT NULL,
 `effective_to` date DEFAULT NULL,
 `definition_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`performance_cycle_definition_id`),
 UNIQUE KEY `uq_htal1_pc_lineage` (`performance_cycle_definition_id`,`company_id`),
 UNIQUE KEY `uq_htal1_pc_version` (`company_id`,`cycle_code`,`effective_from`),
 UNIQUE KEY `uq_htal1_pc_sha` (`definition_sha256`),
 KEY `ix_htal1_pc_effective` (`company_id`,`cycle_code`,`effective_from`,`effective_to`),
 KEY `ix_htal1_pc_period` (`company_id`,`period_start`,`period_end`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_pc_u` BEFORE UPDATE ON `0_hrm_tal_001_performance_cycle_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_performance_cycle_definitions row cannot be updated';
CREATE TRIGGER `0_htal1_pc_d` BEFORE DELETE ON `0_hrm_tal_001_performance_cycle_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_performance_cycle_definitions row cannot be deleted';
-- HRM-TAL-001 END GROUP performance_cycle_definition_custody

-- HRM-TAL-001 GROUP performance_review_subject_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_performance_review_subjects` (
 `performance_review_subject_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `performance_cycle_definition_id` bigint(20) unsigned NOT NULL,
 `employee_id` varchar(20) NOT NULL,
 `review_type_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `review_window_start` date NOT NULL,
 `review_window_end` date NOT NULL,
 `subject_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `subject_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`performance_review_subject_id`),
 UNIQUE KEY `uq_htal1_pr_lineage` (`performance_review_subject_id`,`company_id`),
 UNIQUE KEY `uq_htal1_pr_subject` (`company_id`,`performance_cycle_definition_id`,`employee_id`,`review_type_code`),
 UNIQUE KEY `uq_htal1_pr_sha` (`subject_sha256`),
 KEY `ix_htal1_pr_employee` (`company_id`,`employee_id`,`review_window_start`,`review_window_end`),
 CONSTRAINT `fk_htal1_pr_cycle` FOREIGN KEY (`performance_cycle_definition_id`,`company_id`) REFERENCES `0_hrm_tal_001_performance_cycle_definitions` (`performance_cycle_definition_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_pr_u` BEFORE UPDATE ON `0_hrm_tal_001_performance_review_subjects` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_performance_review_subjects row cannot be updated';
CREATE TRIGGER `0_htal1_pr_d` BEFORE DELETE ON `0_hrm_tal_001_performance_review_subjects` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_performance_review_subjects row cannot be deleted';
-- HRM-TAL-001 END GROUP performance_review_subject_custody

-- HRM-TAL-001 GROUP performance_assessment_evidence_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_performance_assessment_evidence` (
 `performance_assessment_evidence_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `performance_review_subject_id` bigint(20) unsigned NOT NULL,
 `assessment_role_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `dimension_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `rating_value` decimal(9,4) DEFAULT NULL,
 `comment_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `evidence_date` date NOT NULL,
 `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`performance_assessment_evidence_id`),
 UNIQUE KEY `uq_htal1_pa_lineage` (`performance_assessment_evidence_id`,`company_id`),
 UNIQUE KEY `uq_htal1_pa_sha` (`evidence_sha256`),
 KEY `ix_htal1_pa_subject` (`company_id`,`performance_review_subject_id`,`evidence_date`),
 KEY `ix_htal1_pa_dimension` (`company_id`,`dimension_code`,`evidence_date`),
 CONSTRAINT `fk_htal1_pa_subject` FOREIGN KEY (`performance_review_subject_id`,`company_id`) REFERENCES `0_hrm_tal_001_performance_review_subjects` (`performance_review_subject_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_pa_u` BEFORE UPDATE ON `0_hrm_tal_001_performance_assessment_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_performance_assessment_evidence row cannot be updated';
CREATE TRIGGER `0_htal1_pa_d` BEFORE DELETE ON `0_hrm_tal_001_performance_assessment_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_performance_assessment_evidence row cannot be deleted';
-- HRM-TAL-001 END GROUP performance_assessment_evidence_custody

-- HRM-TAL-001 GROUP performance_workflow_event_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_performance_workflow_events` (
 `performance_workflow_event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `performance_review_subject_id` bigint(20) unsigned NOT NULL,
 `from_state_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `to_state_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `aggregate_rating_value` decimal(9,4) DEFAULT NULL,
 `rating_basis_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
 `reason_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `transition_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `actor_user_id` bigint(20) unsigned NOT NULL,
 `occurred_at` datetime NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`performance_workflow_event_id`),
 UNIQUE KEY `uq_htal1_pw_lineage` (`performance_workflow_event_id`,`company_id`),
 UNIQUE KEY `uq_htal1_pw_sha` (`transition_sha256`),
 KEY `ix_htal1_pw_subject` (`company_id`,`performance_review_subject_id`,`performance_workflow_event_id`),
 CONSTRAINT `fk_htal1_pw_subject` FOREIGN KEY (`performance_review_subject_id`,`company_id`) REFERENCES `0_hrm_tal_001_performance_review_subjects` (`performance_review_subject_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_pw_u` BEFORE UPDATE ON `0_hrm_tal_001_performance_workflow_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_performance_workflow_events row cannot be updated';
CREATE TRIGGER `0_htal1_pw_d` BEFORE DELETE ON `0_hrm_tal_001_performance_workflow_events` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_performance_workflow_events row cannot be deleted';
-- HRM-TAL-001 END GROUP performance_workflow_event_custody

-- HRM-TAL-001 GROUP learning_definition_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_learning_definitions` (
 `learning_definition_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `learning_code` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `learning_name` varchar(140) NOT NULL,
 `delivery_mode_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `provider_name` varchar(140) NOT NULL DEFAULT '',
 `duration_minutes` int(11) unsigned NOT NULL DEFAULT 0,
 `effective_from` date NOT NULL,
 `effective_to` date DEFAULT NULL,
 `definition_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`learning_definition_id`),
 UNIQUE KEY `uq_htal1_ld_lineage` (`learning_definition_id`,`company_id`),
 UNIQUE KEY `uq_htal1_ld_version` (`company_id`,`learning_code`,`effective_from`),
 UNIQUE KEY `uq_htal1_ld_sha` (`definition_sha256`),
 KEY `ix_htal1_ld_effective` (`company_id`,`learning_code`,`effective_from`,`effective_to`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_ld_u` BEFORE UPDATE ON `0_hrm_tal_001_learning_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_learning_definitions row cannot be updated';
CREATE TRIGGER `0_htal1_ld_d` BEFORE DELETE ON `0_hrm_tal_001_learning_definitions` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_learning_definitions row cannot be deleted';
-- HRM-TAL-001 END GROUP learning_definition_custody

-- HRM-TAL-001 GROUP learning_assignment_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_learning_assignments` (
 `learning_assignment_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `learning_definition_id` bigint(20) unsigned NOT NULL,
 `employee_id` varchar(20) NOT NULL,
 `assigned_on` date NOT NULL,
 `due_on` date DEFAULT NULL,
 `assignment_status_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `source_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `assignment_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `assigned_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`learning_assignment_id`),
 UNIQUE KEY `uq_htal1_la_lineage` (`learning_assignment_id`,`company_id`),
 UNIQUE KEY `uq_htal1_la_sha` (`assignment_sha256`),
 KEY `ix_htal1_la_employee` (`company_id`,`employee_id`,`assigned_on`,`due_on`),
 CONSTRAINT `fk_htal1_la_def` FOREIGN KEY (`learning_definition_id`,`company_id`) REFERENCES `0_hrm_tal_001_learning_definitions` (`learning_definition_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_la_u` BEFORE UPDATE ON `0_hrm_tal_001_learning_assignments` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_learning_assignments row cannot be updated';
CREATE TRIGGER `0_htal1_la_d` BEFORE DELETE ON `0_hrm_tal_001_learning_assignments` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_learning_assignments row cannot be deleted';
-- HRM-TAL-001 END GROUP learning_assignment_custody

-- HRM-TAL-001 GROUP learning_completion_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_learning_completion_evidence` (
 `learning_completion_evidence_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `learning_assignment_id` bigint(20) unsigned NOT NULL,
 `completion_status_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `completed_on` date NOT NULL,
 `score_value` decimal(9,4) DEFAULT NULL,
 `evidence_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `evidence_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `recorded_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`learning_completion_evidence_id`),
 UNIQUE KEY `uq_htal1_lc_lineage` (`learning_completion_evidence_id`,`company_id`),
 UNIQUE KEY `uq_htal1_lc_sha` (`evidence_sha256`),
 KEY `ix_htal1_lc_assignment` (`company_id`,`learning_assignment_id`,`completed_on`),
 CONSTRAINT `fk_htal1_lc_assignment` FOREIGN KEY (`learning_assignment_id`,`company_id`) REFERENCES `0_hrm_tal_001_learning_assignments` (`learning_assignment_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_lc_u` BEFORE UPDATE ON `0_hrm_tal_001_learning_completion_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_learning_completion_evidence row cannot be updated';
CREATE TRIGGER `0_htal1_lc_d` BEFORE DELETE ON `0_hrm_tal_001_learning_completion_evidence` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_learning_completion_evidence row cannot be deleted';
-- HRM-TAL-001 END GROUP learning_completion_custody

-- HRM-TAL-001 GROUP confidential_case_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_confidential_cases` (
 `confidential_case_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `subject_employee_id` varchar(20) NOT NULL,
 `case_type_code` varchar(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `purpose_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `opened_on` date NOT NULL,
 `retention_until` date NOT NULL,
 `sensitivity_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `title_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `case_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `created_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`confidential_case_id`),
 UNIQUE KEY `uq_htal1_cc_lineage` (`confidential_case_id`,`company_id`),
 UNIQUE KEY `uq_htal1_cc_ref` (`case_reference_sha256`),
 KEY `ix_htal1_cc_subject` (`company_id`,`subject_employee_id`,`opened_on`),
 KEY `ix_htal1_cc_retention` (`company_id`,`retention_until`,`confidential_case_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_cc_u` BEFORE UPDATE ON `0_hrm_tal_001_confidential_cases` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_confidential_cases row cannot be updated';
CREATE TRIGGER `0_htal1_cc_d` BEFORE DELETE ON `0_hrm_tal_001_confidential_cases` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_confidential_cases row cannot be deleted';
-- HRM-TAL-001 END GROUP confidential_case_custody

-- HRM-TAL-001 GROUP confidential_case_access_custody
CREATE TABLE IF NOT EXISTS `0_hrm_tal_001_confidential_case_access_grants` (
 `confidential_case_access_grant_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
 `company_id` int(11) NOT NULL,
 `confidential_case_id` bigint(20) unsigned NOT NULL,
 `grantee_user_id` bigint(20) unsigned NOT NULL,
 `access_role_code` varchar(24) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `purpose_code` varchar(48) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `valid_from` date NOT NULL,
 `valid_to` date DEFAULT NULL,
 `grant_reference_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
 `granted_by_user_id` bigint(20) unsigned NOT NULL,
 `created_at` datetime NOT NULL,
 PRIMARY KEY (`confidential_case_access_grant_id`),
 UNIQUE KEY `uq_htal1_cg_lineage` (`confidential_case_access_grant_id`,`company_id`),
 UNIQUE KEY `uq_htal1_cg_ref` (`grant_reference_sha256`),
 KEY `ix_htal1_cg_case_user` (`company_id`,`confidential_case_id`,`grantee_user_id`,`valid_from`,`valid_to`),
 CONSTRAINT `fk_htal1_cg_case` FOREIGN KEY (`confidential_case_id`,`company_id`) REFERENCES `0_hrm_tal_001_confidential_cases` (`confidential_case_id`,`company_id`) ON UPDATE RESTRICT ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
CREATE TRIGGER `0_htal1_cg_u` BEFORE UPDATE ON `0_hrm_tal_001_confidential_case_access_grants` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_confidential_case_access_grants row cannot be updated';
CREATE TRIGGER `0_htal1_cg_d` BEFORE DELETE ON `0_hrm_tal_001_confidential_case_access_grants` FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='HRM-TAL-001 immutable hrm_tal_001_confidential_case_access_grants row cannot be deleted';
-- HRM-TAL-001 END GROUP confidential_case_access_custody
