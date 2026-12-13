-- NotrinosERP CRM Module -- Database Schema
-- Version: 1.0
-- ================================================================

-- ================================================================
-- CONFIGURATION TABLES
-- ================================================================

-- Lead Sources (where leads come from)
CREATE TABLE `0_crm_lead_sources` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `name` varchar(100) NOT NULL,
  `description` varchar(255) DEFAULT NULL,
  `active` tinyint(1) NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`),
  UNIQUE KEY `name` (`name`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- Pipeline Stages (configurable opportunity stages)
CREATE TABLE `0_crm_sales_stages` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `name` varchar(100) NOT NULL,
  `sequence` int(11) NOT NULL DEFAULT 0,
  `probability` int(3) NOT NULL DEFAULT 0,
  `description` varchar(255) DEFAULT NULL,
  `active` tinyint(1) NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`),
  UNIQUE KEY `name` (`name`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- Lost Reasons
CREATE TABLE `0_crm_lost_reasons` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `description` varchar(255) NOT NULL,
  `active` tinyint(1) NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- Activity Types
CREATE TABLE `0_crm_activity_types` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `name` varchar(100) NOT NULL,
  `category` varchar(20) NOT NULL DEFAULT 'todo' COMMENT 'call, email, meeting, todo, upload',
  `icon` varchar(50) DEFAULT NULL,
  `default_user_id` int(11) DEFAULT NULL,
  `default_summary` varchar(255) DEFAULT NULL,
  `chaining_type` varchar(10) NOT NULL DEFAULT 'none' COMMENT 'none, suggest, trigger',
  `chained_activity_type_id` int(11) DEFAULT NULL,
  `schedule_days` int(11) DEFAULT 0,
  `schedule_type` varchar(20) DEFAULT 'completion' COMMENT 'completion, deadline',
  `active` tinyint(1) NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- Update Phone Call to suggest Follow-up

-- Appointment Types
CREATE TABLE `0_crm_appointment_types` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `name` varchar(100) NOT NULL,
  `default_duration` int(11) NOT NULL DEFAULT 60 COMMENT 'minutes',
  `location` varchar(255) DEFAULT NULL,
  `video_link` varchar(255) DEFAULT NULL,
  `active` tinyint(1) NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- CRM tags use the shared 0_tags table (type=3, TAG_CRM).
-- Seed data is inserted above in the 0_tags section.

-- ================================================================
-- SALES TEAM TABLES
-- ================================================================

CREATE TABLE `0_crm_sales_teams` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `name` varchar(100) NOT NULL,
  `team_leader_id` int(11) DEFAULT NULL COMMENT 'FK to 0_users',
  `email_alias` varchar(100) DEFAULT NULL,
  `invoicing_target` decimal(14,2) DEFAULT 0.00,
  `use_leads` tinyint(1) NOT NULL DEFAULT 1,
  `active` tinyint(1) NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`),
  UNIQUE KEY `name` (`name`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_crm_sales_team_members` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `team_id` int(11) NOT NULL,
  `user_id` int(11) NOT NULL,
  `max_leads_30days` int(11) DEFAULT 30,
  `skip_auto_assign` tinyint(1) NOT NULL DEFAULT 0,
  `domain_filter` text DEFAULT NULL COMMENT 'JSON assignment rule filter',
  PRIMARY KEY (`id`),
  UNIQUE KEY `team_member` (`team_id`, `user_id`),
  KEY `team_id` (`team_id`),
  KEY `user_id` (`user_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- ================================================================
-- CORE ENTITY TABLES
-- ================================================================

-- Unified Lead/Opportunity table (Odoo pattern: is_opportunity flag)
CREATE TABLE `0_crm_leads` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `lead_ref` varchar(30) DEFAULT NULL,
  `title` varchar(255) NOT NULL,
  `company_name` varchar(200) DEFAULT NULL,
  `contact_name` varchar(200) DEFAULT NULL,
  `email` varchar(200) DEFAULT NULL,
  `phone` varchar(50) DEFAULT NULL,
  `mobile` varchar(50) DEFAULT NULL,
  `website` varchar(255) DEFAULT NULL,
  `address` text DEFAULT NULL,
  `city` varchar(100) DEFAULT NULL,
  `state` varchar(100) DEFAULT NULL,
  `country` varchar(100) DEFAULT NULL,
  `postal_code` varchar(20) DEFAULT NULL,
  `lead_source_id` int(11) DEFAULT NULL,
  `lead_status` varchar(20) NOT NULL DEFAULT 'new' COMMENT 'new, contacted, qualified, converted, lost',
  `priority` tinyint(1) NOT NULL DEFAULT 0 COMMENT '0=Normal, 1=Low, 2=Medium, 3=High',
  `is_opportunity` tinyint(1) NOT NULL DEFAULT 0,
  `stage_id` int(11) DEFAULT NULL COMMENT 'FK to crm_sales_stages',
  `assigned_to` int(11) DEFAULT NULL COMMENT 'FK to 0_users',
  `sales_team_id` int(11) DEFAULT NULL,
  `expected_revenue` decimal(14,2) DEFAULT 0.00,
  `probability` int(3) DEFAULT 10 COMMENT '0-100 percent',
  `expected_close_date` date DEFAULT NULL,
  `date_created` datetime NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `date_qualified` datetime DEFAULT NULL,
  `date_converted` datetime DEFAULT NULL,
  `date_won` datetime DEFAULT NULL,
  `date_lost` datetime DEFAULT NULL,
  `lost_reason_id` int(11) DEFAULT NULL,
  `lost_notes` text DEFAULT NULL,
  `linked_customer_id` int(11) DEFAULT NULL COMMENT 'FK to 0_debtors_master',
  `linked_person_id` int(11) DEFAULT NULL COMMENT 'FK to 0_crm_persons',
  `created_by` int(11) DEFAULT NULL,
  `notes` text DEFAULT NULL,
  `inactive` tinyint(1) NOT NULL DEFAULT 0,
  PRIMARY KEY (`id`),
  KEY `lead_ref` (`lead_ref`),
  KEY `lead_status` (`lead_status`),
  KEY `is_opportunity` (`is_opportunity`),
  KEY `stage_id` (`stage_id`),
  KEY `assigned_to` (`assigned_to`),
  KEY `sales_team_id` (`sales_team_id`),
  KEY `lead_source_id` (`lead_source_id`),
  KEY `expected_close_date` (`expected_close_date`),
  KEY `linked_customer_id` (`linked_customer_id`),
  KEY `date_created` (`date_created`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- CRM entity-tag associations use the shared 0_tag_associations table.
-- record_id format: "entity_type:entity_id" (e.g. "lead:42").

-- ================================================================
-- ACTIVITY TABLES
-- ================================================================

CREATE TABLE `0_crm_activities` (	`priority` tinyint(1) NOT NULL DEFAULT 0,
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `entity_type` varchar(20) NOT NULL DEFAULT 'lead' COMMENT 'lead, contact, customer',
  `entity_id` int(11) NOT NULL,
  `activity_type_id` int(11) NOT NULL,
  `summary` varchar(255) DEFAULT NULL,
  `description` text DEFAULT NULL,
  `date_scheduled` datetime NOT NULL,
  `date_completed` datetime DEFAULT NULL,
  `assigned_to` int(11) DEFAULT NULL COMMENT 'FK to 0_users',
  `created_by` int(11) DEFAULT NULL,
  `created_date` datetime NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `status` varchar(20) NOT NULL DEFAULT 'planned' COMMENT 'planned, done, cancelled, overdue',
  `outcome` varchar(100) DEFAULT NULL COMMENT 'positive, neutral, negative',
  `duration_minutes` int(11) DEFAULT NULL,
  `next_activity_id` int(11) DEFAULT NULL COMMENT 'FK to self, chained activity',
  PRIMARY KEY (`id`),
  KEY `entity` (`entity_type`, `entity_id`),
  KEY `assigned_to` (`assigned_to`),
  KEY `status` (`status`),
  KEY `date_scheduled` (`date_scheduled`),
  KEY `activity_type_id` (`activity_type_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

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

-- Activity Plans (pre-configured sequences)
CREATE TABLE `0_crm_activity_plans` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `plan_name` varchar(100) NOT NULL,
  `description` varchar(255) DEFAULT NULL,
  `active` tinyint(1) NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE `0_crm_activity_plan_lines` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `plan_id` int(11) NOT NULL,
  `activity_type_id` int(11) NOT NULL,
  `summary` varchar(255) DEFAULT NULL,
  `assignment` varchar(20) NOT NULL DEFAULT 'ask_at_launch' COMMENT 'ask_at_launch, default_user',
  `assigned_to` int(11) DEFAULT NULL,
  `interval_value` int(11) NOT NULL DEFAULT 0,
  `interval_unit` varchar(10) NOT NULL DEFAULT 'days' COMMENT 'days, weeks, months',
  `trigger_timing` varchar(10) NOT NULL DEFAULT 'after' COMMENT 'before, after',
  `sequence` int(11) NOT NULL DEFAULT 0,
  PRIMARY KEY (`id`),
  KEY `plan_id` (`plan_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- ================================================================
-- COMMUNICATION LOG
-- ================================================================

CREATE TABLE `0_crm_communication_log` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `entity_type` varchar(20) NOT NULL DEFAULT 'lead' COMMENT 'lead, contact, customer',
  `entity_id` int(11) NOT NULL,
  `comm_type` varchar(20) NOT NULL COMMENT 'email, call, meeting, note, sms',
  `subject` varchar(255) DEFAULT NULL,
  `body` text DEFAULT NULL,
  `direction` varchar(10) DEFAULT NULL COMMENT 'inbound, outbound',
  `from_address` varchar(200) DEFAULT NULL,
  `to_address` varchar(200) DEFAULT NULL,
  `date_time` datetime NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` int(11) DEFAULT NULL,
  `duration_minutes` int(11) DEFAULT NULL,
  PRIMARY KEY (`id`),
  KEY `entity` (`entity_type`, `entity_id`),
  KEY `date_time` (`date_time`),
  KEY `comm_type` (`comm_type`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- ================================================================
-- CAMPAIGN TABLES
-- ================================================================

CREATE TABLE `0_crm_campaigns` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `name` varchar(200) NOT NULL,
  `campaign_type` varchar(50) DEFAULT NULL COMMENT 'email, event, social, referral, other',
  `start_date` date DEFAULT NULL,
  `end_date` date DEFAULT NULL,
  `status` varchar(20) NOT NULL DEFAULT 'draft' COMMENT 'draft, active, completed, cancelled',
  `budget` decimal(14,2) DEFAULT 0.00,
  `assigned_to` int(11) DEFAULT NULL,
  `lead_source_id` int(11) DEFAULT NULL COMMENT 'auto-tag leads from this source',
  `description` text DEFAULT NULL,
  `created_by` int(11) DEFAULT NULL,
  `created_date` datetime NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `status` (`status`),
  KEY `start_date` (`start_date`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- Email Templates
CREATE TABLE `0_crm_email_templates` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `name` varchar(100) NOT NULL,
  `subject` varchar(255) NOT NULL,
  `body_html` text NOT NULL,
  `category` varchar(50) DEFAULT NULL,
  `variables_json` text DEFAULT NULL COMMENT 'JSON list of available variables',
  `active` tinyint(1) NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- Campaign Email Schedule
CREATE TABLE `0_crm_campaign_emails` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `campaign_id` int(11) NOT NULL,
  `email_template_id` int(11) DEFAULT NULL,
  `day_offset` int(11) NOT NULL DEFAULT 0 COMMENT 'days from campaign start',
  `subject` varchar(255) DEFAULT NULL,
  `body` text DEFAULT NULL,
  `sequence` int(11) NOT NULL DEFAULT 0,
  PRIMARY KEY (`id`),
  KEY `campaign_id` (`campaign_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- Campaign-Lead tracking (which leads are enrolled in which campaigns)
CREATE TABLE `0_crm_campaign_leads` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `campaign_id` int(11) NOT NULL,
  `lead_id` int(11) NOT NULL,
  `enrolled_date` datetime NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `status` varchar(20) NOT NULL DEFAULT 'active' COMMENT 'active, unsubscribed, completed',
  `last_email_sent` int(11) DEFAULT NULL COMMENT 'sequence number of last email sent',
  PRIMARY KEY (`id`),
  UNIQUE KEY `campaign_lead` (`campaign_id`, `lead_id`),
  KEY `lead_id` (`lead_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- ================================================================
-- CONTRACT TABLE
-- ================================================================

CREATE TABLE `0_crm_contracts` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `contract_ref` varchar(30) DEFAULT NULL,
  `customer_id` int(11) DEFAULT NULL COMMENT 'FK to 0_debtors_master',
  `lead_id` int(11) DEFAULT NULL COMMENT 'FK to 0_crm_leads',
  `title` varchar(255) NOT NULL,
  `description` text DEFAULT NULL,
  `contract_value` decimal(14,2) DEFAULT 0.00,
  `start_date` date DEFAULT NULL,
  `end_date` date DEFAULT NULL,
  `renewal_alert_days` int(11) DEFAULT 30,
  `status` varchar(20) NOT NULL DEFAULT 'draft' COMMENT 'draft, active, expired, cancelled, renewed',
  `signed_by` varchar(200) DEFAULT NULL,
  `signed_date` date DEFAULT NULL,
  `created_by` int(11) DEFAULT NULL,
  `created_date` datetime NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `contract_ref` (`contract_ref`),
  KEY `customer_id` (`customer_id`),
  KEY `status` (`status`),
  KEY `end_date` (`end_date`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- ================================================================
-- APPOINTMENT TABLE
-- ================================================================

CREATE TABLE `0_crm_appointments` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `title` varchar(255) NOT NULL,
  `appointment_type_id` int(11) DEFAULT NULL,
  `lead_id` int(11) DEFAULT NULL,
  `customer_id` int(11) DEFAULT NULL,
  `contact_person_id` int(11) DEFAULT NULL COMMENT 'FK to 0_crm_persons',
  `date_time` datetime NOT NULL,
  `duration_minutes` int(11) NOT NULL DEFAULT 60,
  `location` varchar(255) DEFAULT NULL,
  `video_link` varchar(255) DEFAULT NULL,
  `attendees_json` text DEFAULT NULL COMMENT 'JSON list of internal user IDs',
  `notes` text DEFAULT NULL,
  `status` varchar(20) NOT NULL DEFAULT 'scheduled' COMMENT 'scheduled, confirmed, completed, cancelled, no_show',
  `reminder_sent` tinyint(1) NOT NULL DEFAULT 0,
  `created_by` int(11) DEFAULT NULL,
  `created_date` datetime NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `lead_id` (`lead_id`),
  KEY `customer_id` (`customer_id`),
  KEY `date_time` (`date_time`),
  KEY `status` (`status`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- ================================================================
-- LEAD SCORING CONFIG
-- ================================================================

CREATE TABLE `0_crm_scoring_config` (
  `id` int(11) NOT NULL AUTO_INCREMENT,
  `variable_name` varchar(50) NOT NULL COMMENT 'source, country, email_quality, phone_quality, tags',
  `weight` decimal(5,2) NOT NULL DEFAULT 1.00,
  `active` tinyint(1) NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`),
  UNIQUE KEY `variable_name` (`variable_name`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

-- ================================================================
-- CRM MODULE SETTINGS
-- ================================================================

CREATE TABLE `0_crm_module_settings` (
  `setting_key` varchar(50) NOT NULL,
  `setting_value` text DEFAULT NULL,
  `description` varchar(255) DEFAULT NULL,
  PRIMARY KEY (`setting_key`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
