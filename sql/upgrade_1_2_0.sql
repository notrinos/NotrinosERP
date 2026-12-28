-- NotrinosERP 1.1.0 to 1.2.0: schema and seed changes for one company, imported by upgrade_1_2_0.php after its
-- checks and the security backup. Every table, column and key here is copied from sql/en_US-new.sql; the test
-- tests/php/test_release_1_2_0_upgrade_mariadb.php fails when a fresh install and an upgraded 1.1.0 company differ.
-- The installer constraints (sql/install_constraints.php), the text collation and the payroll host-adapter digest
-- correction are applied by upgrade_1_2_0.php.

CREATE TABLE `0_crm_service_tickets` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `customer_id` int NOT NULL,
  `customer_name` varchar(100) NOT NULL,
  `subject` varchar(160) NOT NULL,
  `assigned_to` int NOT NULL DEFAULT 0,
  `created_by` int NOT NULL,
  `form_key` char(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `status` varchar(10) NOT NULL,
  `revision` int unsigned NOT NULL,
  `created_at` datetime NOT NULL,
  `updated_at` datetime NOT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `service_ticket_form` (`created_by`, `form_key`),
  KEY `service_ticket_status` (`status`, `id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_crm_service_ticket_updates` (
  `ticket_id` int unsigned NOT NULL,
  `revision` int unsigned NOT NULL,
  `status` varchar(10) NOT NULL,
  `assigned_to` int NOT NULL DEFAULT 0,
  `actor_id` int NOT NULL,
  `note` text NOT NULL,
  `created_at` datetime NOT NULL,
  PRIMARY KEY (`ticket_id`, `revision`),
  CONSTRAINT `0_crm_service_ticket_update` FOREIGN KEY (`ticket_id`) REFERENCES `0_crm_service_tickets` (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_project_timesheets` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `entry_key` char(32) NOT NULL,
  `user_id` int NOT NULL,
  `work_date` date NOT NULL,
  `dimension_id` int NOT NULL,
  `debtor_no` int NOT NULL,
  `branch_code` int NOT NULL,
  `stock_id` varchar(20) NOT NULL,
  `description` varchar(200) NOT NULL,
  `hours` decimal(6,2) NOT NULL,
  `hourly_cost` decimal(16,4) NOT NULL,
  `cost_currency` char(3) NOT NULL,
  `hourly_price` decimal(16,4) NOT NULL,
  `billing_currency` char(3) NOT NULL,
  `order_no` int DEFAULT NULL,
  `draft_id` int DEFAULT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `user_entry` (`user_id`, `entry_key`),
  KEY `project_date` (`dimension_id`, `work_date`),
  UNIQUE KEY `order_source` (`order_no`),
  UNIQUE KEY `draft_source` (`draft_id`),
  CONSTRAINT `0_project_timesheet_project` FOREIGN KEY (`dimension_id`) REFERENCES `0_dimensions` (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_category_policies` (
	`id` int(11) NOT NULL AUTO_INCREMENT,
	`version` int(11) NOT NULL,
	`axis` tinyint(1) NOT NULL,
	`label` varchar(64) NOT NULL DEFAULT '',
	`purpose` varchar(32) NOT NULL DEFAULT '',
	`required` tinyint(1) NOT NULL DEFAULT '0',
	`created_at` datetime NOT NULL,
	`created_by` int(11) NOT NULL DEFAULT '0',
	`digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT '',
	PRIMARY KEY (`id`),
	UNIQUE KEY `version_axis` (`version`,`axis`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_category_policy_rules` (
	`id` int(11) NOT NULL AUTO_INCREMENT,
	`version` int(11) NOT NULL,
	`axis` tinyint(1) NOT NULL DEFAULT '0',
	`kind` varchar(16) NOT NULL DEFAULT '',
	`left_value` varchar(64) NOT NULL DEFAULT '',
	`right_value` varchar(64) NOT NULL DEFAULT '',
	`note` varchar(255) NOT NULL DEFAULT '',
	PRIMARY KEY (`id`),
	KEY `version` (`version`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_source_revisions` (
	`source_revision_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`source_identity_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`source_family` varchar(32) NOT NULL,
	`trans_type` int(11) NOT NULL,
	`document_key` varchar(128) NOT NULL,
	`line_kind` varchar(24) NOT NULL,
	`line_key` varchar(128) NOT NULL,
	`revision_no` int(10) unsigned NOT NULL,
	`predecessor_revision_id` bigint(20) unsigned DEFAULT NULL,
	`draft_binding_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
	`dimension_id` int(11) NOT NULL DEFAULT '0',
	`dimension2_id` int(11) NOT NULL DEFAULT '0',
	`mode1` varchar(24) NOT NULL DEFAULT '',
	`mode2` varchar(24) NOT NULL DEFAULT '',
	`origin1` varchar(64) NOT NULL DEFAULT '',
	`origin2` varchar(64) NOT NULL DEFAULT '',
	`basis1` varchar(40) NOT NULL DEFAULT '',
	`basis2` varchar(40) NOT NULL DEFAULT '',
	`policy1_version` int(11) NOT NULL DEFAULT '0',
	`policy2_version` int(11) NOT NULL DEFAULT '0',
	`effective_date` date NOT NULL,
	`override_reason` varchar(255) NOT NULL DEFAULT '',
	`line_quantity` decimal(24,8) NOT NULL DEFAULT '0.00000000',
	`resolution_payload` longtext NOT NULL,
	`payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`actor_id` int(10) unsigned NOT NULL DEFAULT '0',
	`created_at` datetime NOT NULL,
	PRIMARY KEY (`source_revision_id`),
	UNIQUE KEY `dimension_source_identity_revision` (`source_identity_sha256`,`revision_no`),
	UNIQUE KEY `dimension_source_digest` (`payload_sha256`),
	UNIQUE KEY `dimension_source_draft_binding` (`draft_binding_sha256`),
	KEY `dimension_source_predecessor` (`predecessor_revision_id`),
	KEY `dimension_source_axis1` (`dimension_id`),
	KEY `dimension_source_axis2` (`dimension2_id`),
	KEY `dimension_source_document` (`source_family`,`trans_type`,`document_key`),
	CONSTRAINT `0_dimension_source_revision_parent` FOREIGN KEY (`predecessor_revision_id`) REFERENCES `0_dimension_source_revisions` (`source_revision_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_posting_links` (
	`posting_link_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`source_revision_id` bigint(20) unsigned NOT NULL,
	`source_identity_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`effect_key` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`posting_family` varchar(32) NOT NULL,
	`gl_type` int(11) NOT NULL,
	`gl_number` int(11) NOT NULL,
	`gl_counter` int(11) NOT NULL,
	`account` varchar(15) NOT NULL,
	`contribution_base` decimal(24,8) NOT NULL,
	`quantity_base` decimal(24,8) NOT NULL DEFAULT '0.00000000',
	`base_currency` char(3) NOT NULL,
	`predecessor_link_id` bigint(20) unsigned DEFAULT NULL,
	`revision_payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`payload_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`created_at` datetime NOT NULL,
	PRIMARY KEY (`posting_link_id`),
	UNIQUE KEY `dimension_link_effect_source_row` (`effect_key`,`source_revision_id`,`gl_counter`),
	KEY `dimension_link_gl_row` (`gl_counter`),
	KEY `dimension_link_source` (`source_revision_id`),
	KEY `dimension_link_predecessor` (`predecessor_link_id`),
	CONSTRAINT `0_dimension_posting_link_revision` FOREIGN KEY (`source_revision_id`) REFERENCES `0_dimension_source_revisions` (`source_revision_id`) ON DELETE RESTRICT,
	CONSTRAINT `0_dimension_posting_link_predecessor` FOREIGN KEY (`predecessor_link_id`) REFERENCES `0_dimension_posting_links` (`posting_link_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_allocation_runs` (
	`run_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`run_key` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`active_key` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
	`run_kind` varchar(20) NOT NULL,
	`axis` tinyint(4) NOT NULL DEFAULT '0',
	`rule_mode` varchar(12) NOT NULL DEFAULT '',
	`tran_date` date NOT NULL,
	`status` varchar(16) NOT NULL,
	`approval_draft_id` int(11) DEFAULT NULL,
	`journal_trans_no` int(11) DEFAULT NULL,
	`inverse_of_run_id` bigint(20) unsigned DEFAULT NULL,
	`active_inverse_of` bigint(20) unsigned DEFAULT NULL,
	`source_total` decimal(24,8) NOT NULL DEFAULT '0.00000000',
	`request_payload` longtext NOT NULL,
	`journal_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`failure_reason` varchar(255) NOT NULL DEFAULT '',
	`actor_id` int(10) unsigned NOT NULL DEFAULT '0',
	`created_at` datetime NOT NULL,
	`resolved_at` datetime DEFAULT NULL,
	PRIMARY KEY (`run_id`),
	UNIQUE KEY `dimension_allocation_active_key` (`active_key`),
	UNIQUE KEY `dimension_allocation_active_inverse` (`active_inverse_of`),
	KEY `dimension_allocation_run_key` (`run_key`),
	KEY `dimension_allocation_status` (`status`),
	KEY `dimension_allocation_journal` (`journal_trans_no`),
	KEY `dimension_allocation_inverse_of` (`inverse_of_run_id`),
	CONSTRAINT `0_dimension_allocation_inverse_parent` FOREIGN KEY (`inverse_of_run_id`) REFERENCES `0_dimension_allocation_runs` (`run_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_allocation_sources` (
	`source_link_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`run_id` bigint(20) unsigned NOT NULL,
	`gl_counter` int(11) NOT NULL,
	`active_counter` int(11) DEFAULT NULL,
	`account` varchar(15) NOT NULL,
	`source_amount` decimal(24,8) NOT NULL,
	PRIMARY KEY (`source_link_id`),
	UNIQUE KEY `dimension_allocation_run_source` (`run_id`,`gl_counter`),
	UNIQUE KEY `dimension_allocation_active_source` (`active_counter`),
	KEY `dimension_allocation_source_row` (`gl_counter`),
	CONSTRAINT `0_dimension_allocation_source_run` FOREIGN KEY (`run_id`) REFERENCES `0_dimension_allocation_runs` (`run_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_allocation_drivers` (
	`driver_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`driver_key` varchar(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`version_no` int(10) unsigned NOT NULL,
	`axis` tinyint(4) NOT NULL,
	`source_kind` varchar(24) NOT NULL,
	`unit_label` varchar(40) NOT NULL,
	`period_from` date NOT NULL,
	`period_to` date NOT NULL,
	`population_units` bigint(20) unsigned NOT NULL,
	`units_total` bigint(20) unsigned NOT NULL,
	`aggregate_source_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
	`status` varchar(16) NOT NULL,
	`content_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`note` varchar(200) NOT NULL DEFAULT '',
	`maker_id` int(10) unsigned NOT NULL,
	`checker_id` int(10) unsigned DEFAULT NULL,
	`superseded_by` bigint(20) unsigned DEFAULT NULL,
	`created_at` datetime NOT NULL,
	`decided_at` datetime DEFAULT NULL,
	PRIMARY KEY (`driver_id`),
	UNIQUE KEY `dimension_allocation_driver_version` (`driver_key`,`version_no`),
	KEY `dimension_allocation_driver_status` (`driver_key`,`status`),
	KEY `dimension_allocation_driver_content` (`content_sha256`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_allocation_driver_values` (
	`value_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`driver_id` bigint(20) unsigned NOT NULL,
	`target_id` int(11) NOT NULL,
	`units` bigint(20) unsigned NOT NULL,
	`member_count` int(10) unsigned DEFAULT NULL,
	PRIMARY KEY (`value_id`),
	UNIQUE KEY `dimension_allocation_driver_dimension` (`driver_id`,`target_id`),
	CONSTRAINT `0_dimension_allocation_value_driver` FOREIGN KEY (`driver_id`) REFERENCES `0_dimension_allocation_drivers` (`driver_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_allocation_driver_runs` (
	`run_id` bigint(20) unsigned NOT NULL,
	`driver_id` bigint(20) unsigned NOT NULL,
	`driver_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`residual_policy` varchar(12) NOT NULL,
	`residual_target_id` int(11) DEFAULT NULL,
	`residual_ppm` int(10) unsigned NOT NULL DEFAULT '0',
	`fully_allocated` tinyint(1) NOT NULL DEFAULT '0',
	`weights_payload` text NOT NULL,
	`created_at` datetime NOT NULL,
	PRIMARY KEY (`run_id`),
	KEY `dimension_allocation_driver_run_driver` (`driver_id`),
	CONSTRAINT `0_dimension_allocation_driver_run_run` FOREIGN KEY (`run_id`) REFERENCES `0_dimension_allocation_runs` (`run_id`) ON DELETE RESTRICT,
	CONSTRAINT `0_dimension_allocation_driver_run_driver` FOREIGN KEY (`driver_id`) REFERENCES `0_dimension_allocation_drivers` (`driver_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_budget_versions` (
	`version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`fiscal_year` int(11) NOT NULL,
	`version_no` int(10) unsigned NOT NULL,
	`version_kind` varchar(12) NOT NULL,
	`basis_version_id` bigint(20) unsigned DEFAULT NULL,
	`basis_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
	`status` varchar(12) NOT NULL,
	`period_from` date NOT NULL,
	`period_to` date NOT NULL,
	`line_count` int(10) unsigned NOT NULL,
	`total_amount` decimal(24,6) NOT NULL,
	`content_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`commentary` varchar(500) NOT NULL DEFAULT '',
	`decision_note` varchar(200) NOT NULL DEFAULT '',
	`maker_id` int(10) unsigned NOT NULL,
	`checker_id` int(10) unsigned DEFAULT NULL,
	`created_at` datetime NOT NULL,
	`decided_at` datetime DEFAULT NULL,
	PRIMARY KEY (`version_id`),
	UNIQUE KEY `dimension_budget_version_no` (`fiscal_year`,`version_no`),
	KEY `dimension_budget_version_status` (`fiscal_year`,`status`),
	KEY `dimension_budget_version_content` (`content_sha256`),
	CONSTRAINT `0_dimension_budget_version_basis` FOREIGN KEY (`basis_version_id`) REFERENCES `0_dimension_budget_versions` (`version_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_budget_version_lines` (
	`line_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`version_id` bigint(20) unsigned NOT NULL,
	`account_code` varchar(15) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`coordinate_1` int(11) NOT NULL DEFAULT '0',
	`coordinate_2` int(11) NOT NULL DEFAULT '0',
	`period_start` date NOT NULL,
	`amount` decimal(24,6) NOT NULL,
	`source_rows` int(10) unsigned NOT NULL DEFAULT '1',
	PRIMARY KEY (`line_id`),
	UNIQUE KEY `dimension_budget_version_line` (`version_id`,`account_code`,`coordinate_1`,`coordinate_2`,`period_start`),
	KEY `dimension_budget_version_line_scope` (`version_id`,`account_code`,`period_start`),
	CONSTRAINT `0_dimension_budget_line_version` FOREIGN KEY (`version_id`) REFERENCES `0_dimension_budget_versions` (`version_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_budget_activations` (
	`activation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`fiscal_year` int(11) NOT NULL,
	`version_id` bigint(20) unsigned DEFAULT NULL,
	`reason` varchar(200) NOT NULL,
	`actor_id` int(10) unsigned NOT NULL,
	`created_at` datetime NOT NULL,
	PRIMARY KEY (`activation_id`),
	KEY `dimension_budget_activation_year` (`fiscal_year`,`activation_id`),
	CONSTRAINT `0_dimension_budget_activation_version` FOREIGN KEY (`version_id`) REFERENCES `0_dimension_budget_versions` (`version_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_commitment_lines` (
	`commitment_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`po_detail_item` int(11) NOT NULL,
	`order_no` int(11) NOT NULL,
	`account_code` varchar(15) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`coordinate_1` int(11) NOT NULL DEFAULT '0',
	`coordinate_2` int(11) NOT NULL DEFAULT '0',
	`lineage_state` varchar(12) NOT NULL,
	`commit_date` date NOT NULL,
	`ordered_qty` decimal(20,6) NOT NULL,
	`received_qty` decimal(20,6) NOT NULL,
	`billed_qty` decimal(20,6) NOT NULL,
	`unit_amount` decimal(24,6) NOT NULL,
	`state` varchar(12) NOT NULL,
	`released_amount` decimal(24,6) NOT NULL DEFAULT '0.000000',
	`state_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`observed_at` datetime NOT NULL,
	PRIMARY KEY (`commitment_id`),
	UNIQUE KEY `dimension_commitment_line_source` (`po_detail_item`),
	KEY `dimension_commitment_line_order` (`order_no`),
	KEY `dimension_commitment_line_scope` (`account_code`,`commit_date`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_commitment_events` (
	`event_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`commitment_id` bigint(20) unsigned NOT NULL,
	`event_key` varchar(80) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`event_type` varchar(12) NOT NULL,
	`ordered_amount` decimal(24,6) NOT NULL,
	`open_amount` decimal(24,6) NOT NULL,
	`received_amount` decimal(24,6) NOT NULL,
	`billed_amount` decimal(24,6) NOT NULL,
	`released_amount` decimal(24,6) NOT NULL,
	`remaining_amount` decimal(24,6) NOT NULL,
	`delta_remaining` decimal(24,6) NOT NULL,
	`actor_id` int(10) unsigned NOT NULL,
	`created_at` datetime NOT NULL,
	PRIMARY KEY (`event_id`),
	UNIQUE KEY `dimension_commitment_event_key` (`commitment_id`,`event_key`),
	CONSTRAINT `0_dimension_commitment_event_line` FOREIGN KEY (`commitment_id`) REFERENCES `0_dimension_commitment_lines` (`commitment_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_commitment_reservations` (
	`reservation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`reference` varchar(40) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`request_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`account_code` varchar(15) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`coordinate_1` int(11) NOT NULL DEFAULT '0',
	`coordinate_2` int(11) NOT NULL DEFAULT '0',
	`period_from` date NOT NULL,
	`period_to` date NOT NULL,
	`amount` decimal(24,6) NOT NULL,
	`consumed_amount` decimal(24,6) NOT NULL DEFAULT '0.000000',
	`released_amount` decimal(24,6) NOT NULL DEFAULT '0.000000',
	`state` varchar(12) NOT NULL,
	`reason` varchar(200) NOT NULL,
	`actor_id` int(10) unsigned NOT NULL,
	`created_at` datetime NOT NULL,
	`closed_at` datetime DEFAULT NULL,
	PRIMARY KEY (`reservation_id`),
	UNIQUE KEY `dimension_commitment_reservation_reference` (`reference`),
	KEY `dimension_commitment_reservation_scope` (`account_code`,`state`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_commitment_activations` (
	`activation_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`mode` varchar(12) NOT NULL,
	`reason` varchar(200) NOT NULL,
	`actor_id` int(10) unsigned NOT NULL,
	`created_at` datetime NOT NULL,
	PRIMARY KEY (`activation_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_forecast_versions` (
	`version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`fiscal_year` int(11) NOT NULL,
	`version_no` int(10) unsigned NOT NULL,
	`version_kind` varchar(12) NOT NULL,
	`basis_version_id` bigint(20) unsigned DEFAULT NULL,
	`basis_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
	`status` varchar(12) NOT NULL,
	`as_of_date` date NOT NULL,
	`line_count` int(10) unsigned NOT NULL,
	`total_amount` decimal(24,6) NOT NULL,
	`content_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`commentary` varchar(500) NOT NULL DEFAULT '',
	`decision_note` varchar(200) NOT NULL DEFAULT '',
	`maker_id` int(10) unsigned NOT NULL,
	`checker_id` int(10) unsigned DEFAULT NULL,
	`created_at` datetime NOT NULL,
	`decided_at` datetime DEFAULT NULL,
	PRIMARY KEY (`version_id`),
	UNIQUE KEY `dimension_forecast_version_no` (`fiscal_year`,`version_no`),
	KEY `dimension_forecast_version_status` (`fiscal_year`,`status`),
	CONSTRAINT `0_dimension_forecast_version_basis` FOREIGN KEY (`basis_version_id`) REFERENCES `0_dimension_forecast_versions` (`version_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_forecast_lines` (
	`line_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`version_id` bigint(20) unsigned NOT NULL,
	`account_code` varchar(15) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`coordinate_1` int(11) NOT NULL DEFAULT '0',
	`coordinate_2` int(11) NOT NULL DEFAULT '0',
	`etc_amount` decimal(24,6) NOT NULL,
	PRIMARY KEY (`line_id`),
	UNIQUE KEY `dimension_forecast_line_scope` (`version_id`,`account_code`,`coordinate_1`,`coordinate_2`),
	CONSTRAINT `0_dimension_forecast_line_version` FOREIGN KEY (`version_id`) REFERENCES `0_dimension_forecast_versions` (`version_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_hierarchy_versions` (
	`version_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`axis` tinyint(3) unsigned NOT NULL,
	`version_no` int(10) unsigned NOT NULL,
	`basis_version_id` bigint(20) unsigned DEFAULT NULL,
	`basis_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin DEFAULT NULL,
	`status` varchar(12) NOT NULL,
	`effective_from` date NOT NULL,
	`retroactive` tinyint(1) NOT NULL DEFAULT '0',
	`parent_policy` varchar(12) NOT NULL,
	`member_count` int(10) unsigned NOT NULL,
	`content_sha256` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
	`commentary` varchar(500) NOT NULL DEFAULT '',
	`decision_note` varchar(200) NOT NULL DEFAULT '',
	`maker_id` int(10) unsigned NOT NULL,
	`checker_id` int(10) unsigned DEFAULT NULL,
	`created_at` datetime NOT NULL,
	`decided_at` datetime DEFAULT NULL,
	PRIMARY KEY (`version_id`),
	UNIQUE KEY `dimension_hierarchy_version_no` (`axis`,`version_no`),
	KEY `dimension_hierarchy_version_status` (`axis`,`status`,`effective_from`),
	CONSTRAINT `0_dimension_hierarchy_version_basis` FOREIGN KEY (`basis_version_id`) REFERENCES `0_dimension_hierarchy_versions` (`version_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_dimension_hierarchy_members` (
	`member_link_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`version_id` bigint(20) unsigned NOT NULL,
	`member_id` int(11) NOT NULL,
	`parent_member_id` int(11) NOT NULL DEFAULT '0',
	PRIMARY KEY (`member_link_id`),
	UNIQUE KEY `dimension_hierarchy_member_version` (`version_id`,`member_id`),
	KEY `dimension_hierarchy_member_parent` (`version_id`,`parent_member_id`),
	CONSTRAINT `0_dimension_hierarchy_member_version` FOREIGN KEY (`version_id`) REFERENCES `0_dimension_hierarchy_versions` (`version_id`) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_session_draft_seals` (
	`session_id` bigint(20) unsigned NOT NULL,
	`company_id` int(11) NOT NULL,
	`user_id` smallint(6) NOT NULL,
	`state` varchar(10) NOT NULL,
	`fingerprint` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT '',
	`updated_at` datetime NOT NULL,
	PRIMARY KEY (`session_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_session_draft_references` (
	`id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
	`session_id` bigint(20) unsigned NOT NULL,
	`draft_key` varchar(40) NOT NULL,
	`slot` varchar(40) NOT NULL,
	`dimension_id` int(11) NOT NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `session_reference` (`session_id`,`draft_key`,`slot`,`dimension_id`),
	KEY `dimension_session` (`dimension_id`,`session_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

ALTER TABLE `0_hrm_comp_award_receipts` ADD COLUMN `projection_salary_id` bigint unsigned DEFAULT NULL, ADD COLUMN `projection_element_id` int unsigned DEFAULT NULL, ADD COLUMN `projection_employee_id` varchar(20) DEFAULT NULL, ADD UNIQUE KEY `uq_cmp1_awd_projection_salary` (`projection_salary_id`);
ALTER TABLE `0_crm_activities` ADD COLUMN `priority` tinyint(1) NOT NULL DEFAULT 0 FIRST;
ALTER TABLE `0_sales_agreement_lines` ADD COLUMN `min_qty_per_order` double NOT NULL DEFAULT 0 FIRST;
ALTER TABLE `0_sales_agreement_lines` ADD KEY `idx_stock` (`stock_id`);
ALTER TABLE `0_bank_trans` MODIFY COLUMN `bank_act` smallint(6) NOT NULL;
ALTER TABLE `0_debtor_trans` MODIFY COLUMN `debtor_no` int(11) NOT NULL;
ALTER TABLE `0_supp_trans` MODIFY COLUMN `supplier_id` int(11) NOT NULL;
ALTER TABLE `0_debtors_master` MODIFY COLUMN `credit_insurance_limit` double DEFAULT 0, MODIFY COLUMN `credit_risk_score` enum('low','medium','high','critical') COLLATE utf8mb4_general_ci DEFAULT 'medium', MODIFY COLUMN `payment_behavior_score` double DEFAULT 0, MODIFY COLUMN `customer_tier` enum('standard','silver','gold','platinum','vip') COLLATE utf8mb4_general_ci DEFAULT 'standard', MODIFY COLUMN `preferred_communication` enum('email','phone','whatsapp','portal') COLLATE utf8mb4_general_ci DEFAULT 'email', MODIFY COLUMN `industry` varchar(50) COLLATE utf8mb4_general_ci DEFAULT '', MODIFY COLUMN `company_size` enum('small','medium','large','enterprise') COLLATE utf8mb4_general_ci DEFAULT 'medium';
ALTER TABLE `0_sales_agreements` MODIFY COLUMN `reference` varchar(60) COLLATE utf8mb4_general_ci NOT NULL DEFAULT '', MODIFY COLUMN `date_end` date DEFAULT NULL, MODIFY COLUMN `created_date` datetime NULL DEFAULT CURRENT_TIMESTAMP, MODIFY COLUMN `custom_data` longtext COLLATE utf8mb4_general_ci DEFAULT NULL;
ALTER TABLE `0_sales_agreement_lines` MODIFY COLUMN `custom_data` longtext COLLATE utf8mb4_general_ci DEFAULT NULL;
ALTER TABLE `0_sales_orders` MODIFY COLUMN `template_id` int(11) DEFAULT 0, MODIFY COLUMN `opportunity_id` int(11) DEFAULT 0, MODIFY COLUMN `margin_total` double DEFAULT 0, MODIFY COLUMN `cost_total` double DEFAULT 0;
ALTER TABLE `0_sales_quotation_template_lines` MODIFY COLUMN `line_type` enum('product','section','note','optional') DEFAULT 'product', MODIFY COLUMN `stock_id` varchar(20) DEFAULT '', MODIFY COLUMN `quantity` double DEFAULT 1, MODIFY COLUMN `discount_percent` double DEFAULT 0, MODIFY COLUMN `is_optional` tinyint(1) DEFAULT 0, MODIFY COLUMN `sort_order` int(11) DEFAULT 0;
ALTER TABLE `0_sales_quotation_templates` MODIFY COLUMN `validity_days` int(11) DEFAULT 30, MODIFY COLUMN `sales_type` int(11) DEFAULT 0, MODIFY COLUMN `default_payment_terms` int(11) DEFAULT 0, MODIFY COLUMN `default_ship_via` int(11) DEFAULT 0, MODIFY COLUMN `inactive` tinyint(1) DEFAULT 0;
ALTER TABLE `0_wh_scrap` MODIFY COLUMN `from_loc_id` int(11) DEFAULT NULL;
ALTER TABLE `0_wh_vmi_levels` DROP KEY `uk_item_supplier`, ADD UNIQUE KEY `uk_item_supplier_site` (`stock_id`, `supplier_id`, `loc_code`);
ALTER TABLE `0_hrm_ben_life_event_type_versions` MODIFY COLUMN `predecessor_event_type_version_id` bigint unsigned DEFAULT NULL;

-- A 1.1.0 company ships with the Payroll-Pro schema and keeps its existing installation.
ALTER TABLE `0_hrm_pay_core_009_runs` ADD COLUMN `country_pack_check` enum('snapshot','core') CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'snapshot' AFTER `created_at`;
INSERT INTO `0_sys_prefs` (`name`, `category`, `type`, `length`, `value`) VALUES ('payroll_pro', 'setup.company', 'varchar', 8, 'active');
INSERT INTO `0_sys_prefs` (`name`, `category`, `type`, `length`, `value`) VALUES ('exchange_loss_act', 'glsetup.general', 'varchar', 15, ''), ('stock_shortage_act', 'glsetup.items', 'varchar', 15, ''), ('stock_surplus_act', 'glsetup.items', 'varchar', 15, ''), ('payroll_department_account', 'hrm.payroll', 'tinyint', 1, '0');

-- The main compliance switch had no effect in 1.1.0. It is switched on where a rule is in use, so that recording goes on.
INSERT INTO `0_sys_prefs` (`name`, `category`, `type`, `length`, `value`) SELECT 'regulatory_compliance_enabled', 'tracking', 'tinyint', 1, '1' FROM `0_sys_prefs` WHERE `name` IN ('dscsa_enabled', 'fsma204_enabled', 'udi_enabled', 'fmda_enabled') AND `value` = '1' LIMIT 1 ON DUPLICATE KEY UPDATE `value` = '1';

-- Derive optional replay keys from the signed event. Ordinary audit rows have NULL keys.
ALTER TABLE `0_domain_audit_events` ADD COLUMN `audit_replay_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin GENERATED ALWAYS AS (CASE WHEN JSON_VALID(`restricted_diff`) THEN JSON_UNQUOTE(JSON_EXTRACT(`restricted_diff`, '$.audit_replay_digest')) END) VIRTUAL, ADD COLUMN `audit_replay_position` char(64) CHARACTER SET ascii COLLATE ascii_bin GENERATED ALWAYS AS (CASE WHEN JSON_VALID(`restricted_diff`) THEN JSON_UNQUOTE(JSON_EXTRACT(`restricted_diff`, '$.audit_replay_position')) END) VIRTUAL, ADD UNIQUE KEY `domain_audit_replay_digest_uq` (`audit_replay_digest`), ADD UNIQUE KEY `domain_audit_replay_position_uq` (`audit_replay_position`);
