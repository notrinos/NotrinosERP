INSERT INTO `0_crm_lead_sources` (`name`, `description`, `active`) VALUES
('Website', 'Company website contact form', 1),
('Cold Call', 'Outbound cold calling', 1),
('Email', 'Inbound email inquiry', 1),
('Referral', 'Customer or partner referral', 1),
('Advertisement', 'Paid advertising', 1),
('Trade Show', 'Trade shows and exhibitions', 1),
('Social Media', 'Social media channels', 1),
('Employee Referral', 'Internal employee referral', 1),
('Walk-in', 'Walk-in customer', 1),
('Other', 'Other sources', 1);

INSERT INTO `0_crm_sales_stages` (`name`, `sequence`, `probability`, `description`, `active`) VALUES
('New', 1, 10, 'Newly identified opportunity', 1),
('Qualification', 2, 20, 'Evaluating fit and interest', 1),
('Needs Analysis', 3, 40, 'Understanding customer requirements', 1),
('Value Proposition', 4, 60, 'Presenting solution and value', 1),
('Decision Makers', 5, 70, 'Engaging decision makers', 1),
('Proposal', 6, 80, 'Formal proposal submitted', 1),
('Negotiation', 7, 90, 'Negotiating terms and pricing', 1),
('Won', 8, 100, 'Deal closed successfully', 1),
('Lost', 9, 0, 'Deal lost', 1);

INSERT INTO `0_crm_lost_reasons` (`description`, `active`) VALUES
('Too expensive', 1),
('Chose competitor', 1),
('No budget', 1),
('No response', 1),
('Bad timing', 1),
('Requirements not met', 1),
('Contact lost', 1),
('Other', 1);

INSERT INTO `0_crm_activity_types` (`name`, `category`, `icon`, `chaining_type`, `active`) VALUES
('Email', 'email', 'fa-envelope', 'none', 1),
('Phone Call', 'call', 'fa-phone', 'suggest', 1),
('Meeting', 'meeting', 'fa-calendar', 'none', 1),
('To-Do', 'todo', 'fa-check', 'none', 1),
('Upload Document', 'upload', 'fa-upload', 'none', 1),
('Follow-up', 'todo', 'fa-redo', 'none', 1),
('Demo/Presentation', 'meeting', 'fa-desktop', 'none', 1),
('Site Visit', 'meeting', 'fa-building', 'none', 1);

UPDATE `0_crm_activity_types` SET
  `chained_activity_type_id` = (SELECT `id` FROM (SELECT `id` FROM `0_crm_activity_types` WHERE `name` = 'Follow-up') t),
  `schedule_days` = 3
WHERE `name` = 'Phone Call';

INSERT INTO `0_crm_appointment_types` (`name`, `default_duration`, `active`) VALUES
('General Meeting', 60, 1),
('Product Demo', 45, 1),
('Discovery Call', 30, 1),
('Follow-up Meeting', 30, 1),
('Contract Review', 60, 1);

INSERT INTO `0_crm_scoring_config` (`variable_name`, `weight`, `active`) VALUES
('source', 1.00, 1),
('country', 0.50, 1),
('email_quality', 1.50, 1),
('phone_quality', 1.00, 1),
('tags', 0.75, 0);

INSERT INTO `0_crm_module_settings` (`setting_key`, `setting_value`, `description`) VALUES
('auto_create_contact', '1', 'Automatically create contact record for each new lead'),
('carry_forward_communication', '1', 'Copy communication history when lead converts to customer'),
('auto_close_days', '90', 'Auto-close stale opportunities after N days (0=disabled)'),
('lead_ref_prefix', 'LD', 'Prefix for auto-generated lead reference numbers'),
('opportunity_ref_prefix', 'OP', 'Prefix for auto-generated opportunity reference numbers'),
('contract_ref_prefix', 'CT', 'Prefix for auto-generated contract reference numbers'),
('default_probability', '10', 'Default probability for new leads (percent)'),
('enable_lead_scoring', '0', 'Enable predictive lead scoring'),
('scoring_start_date', '', 'Consider leads created after this date for scoring'),
('assignment_mode', 'manual', 'Lead assignment mode: manual or auto');
