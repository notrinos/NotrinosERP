<?php
/**
 * Entity class for crm_campaigns and related tables.
 *
 * Covers: crm_campaigns, crm_campaign_leads, crm_email_templates, crm_campaign_emails.
 *
 * Static API: ::find(), ::all(), ::all_db_resource(), ::create(), ::modify(), ::remove().
 *
 * ::remove() overrides the base to also delete campaign leads and emails (multi-table transaction).
 * ::create() returns the inserted ID (int|false), not just bool.
 * ::all() returns a plain PHP array (foreach-ready).
 * ::all_db_resource() returns a DB resource for streaming/backward-compat with while(db_fetch()).
 */
include_once($path_to_root . '/includes/db/class.entity.inc');

class crm_campaigns_entity extends Entity {
	function __construct() {
		parent::__construct(
			'crm_campaigns',
			array('name', 'campaign_type', 'start_date', 'end_date', 'status', 'budget',
				'assigned_to', 'lead_source_id', 'description', 'created_by', 'created_at', 'id'),
			'id'
		);
	}

	// ================================================================
	// CAMPAIGNS
	// ================================================================

	/**
	 * Insert a campaign and return the new ID.
	 *
	 * @param array $data
	 * @return int|false
	 */
	public static function create($data) {
		$e = new static();
		$result = $e->insert($data);
		return $result ? db_insert_id() : false;
	}

	/**
	 * Update a campaign.
	 *
	 * @param int   $id
	 * @param array $data
	 * @return bool
	 */
	public static function modify($id, $data, $revision = null) {
		// The caller holds the campaign transaction until it can confirm the save.
		$existing = db_query('SELECT * FROM '.TB_PREF.'crm_campaigns WHERE id='.db_escape($id).' FOR UPDATE');
		if (!$existing || !($row = db_fetch_assoc($existing)) || hash('sha256', serialize($row)) !== $revision)
			return false;
		$e = new static();
		return $e->update($id, $data);
	}

	/** Override remove to also delete campaign leads and emails. */
	public static function remove($key) {
		if (!begin_transaction() || !self::lock_campaign($key)) {
			cancel_transaction();
			return false;
		}
		$e = new static();
		// Delete campaign leads
		db_query("DELETE FROM " . TB_PREF . "crm_campaign_leads WHERE campaign_id = " . db_escape($key),
			"Could not delete campaign leads");
		// Delete campaign emails
		db_query("DELETE FROM " . TB_PREF . "crm_campaign_emails WHERE campaign_id = " . db_escape($key),
			"Could not delete campaign emails");
		$result = $e->delete($key);
		if ($result) return commit_transaction();
		cancel_transaction();
		return $result;
	}

	/** Serialize new children with campaign deletion and other submissions. */
	private static function lock_campaign($id) {
		$result = db_query('SELECT id FROM '.TB_PREF.'crm_campaigns WHERE id='.db_escape($id).' FOR UPDATE');
		return $result && db_num_rows($result) == 1;
	}

	/**
	 * Get campaign statistics (leads enrolled, converted, revenue).
	 *
	 * @param int $campaign_id
	 * @return array
	 */
	public static function stats($campaign_id) {
		$stats = array(
			'total_leads' => 0,
			'converted' => 0,
			'total_revenue' => 0,
		);
		$sql = "SELECT COUNT(*) as total,
					   SUM(CASE WHEN l.lead_status = 'converted' THEN 1 ELSE 0 END) as converted,
					   SUM(CASE WHEN l.lead_status = 'converted' THEN l.expected_revenue ELSE 0 END) as revenue
				FROM " . TB_PREF . "crm_campaign_leads cl
				INNER JOIN " . TB_PREF . "crm_leads l ON cl.lead_id = l.id
				WHERE cl.campaign_id = " . db_escape($campaign_id);
		$result = db_query($sql, "Could not get campaign stats");
		$row = db_fetch($result);
		if ($row) {
			$stats['total_leads'] = (int)$row['total'];
			$stats['converted'] = (int)$row['converted'];
			$stats['total_revenue'] = (float)$row['revenue'];
		}
		return $stats;
	}

	// ================================================================
	// CAMPAIGN LEADS
	// ================================================================

	/**
	 * Enroll a lead in a campaign.
	 *
	 * @param int $campaign_id
	 * @param int $lead_id
	 * @return bool
	 */
	public static function enroll_lead($campaign_id, $lead_id) {
		if (!self::lock_campaign($campaign_id))
			return false;
		$lead = db_query('SELECT id FROM '.TB_PREF.'crm_leads WHERE inactive=0 AND is_opportunity=0 AND id='
			.db_escape($lead_id).' FOR UPDATE');
		$exists = db_query('SELECT lead_id FROM '.TB_PREF.'crm_campaign_leads WHERE campaign_id='
			.db_escape($campaign_id).' AND lead_id='.db_escape($lead_id).' FOR UPDATE');
		if (!$lead || !db_num_rows($lead) || !$exists || db_num_rows($exists))
			return false;
		$sql = "INSERT INTO " . TB_PREF . "crm_campaign_leads
				(campaign_id, lead_id) VALUES ("
			. db_escape($campaign_id) . ", "
			. db_escape($lead_id) . ")";
		return db_query($sql, "Could not enroll lead in campaign");
	}

	/**
	 * Remove a lead from a campaign.
	 *
	 * @param int $campaign_id
	 * @param int $lead_id
	 * @return bool
	 */
	public static function unenroll_lead($campaign_id, $lead_id) {
		$sql = "DELETE FROM " . TB_PREF . "crm_campaign_leads
				WHERE campaign_id = " . db_escape($campaign_id)
			. " AND lead_id = " . db_escape($lead_id);
		return db_query($sql, "Could not unenroll lead from campaign");
	}

	/**
	 * Get leads enrolled in a campaign (DB resource).
	 *
	 * @param int $campaign_id
	 * @return resource
	 */
	public static function enrolled_leads($campaign_id) {
		$sql = "SELECT cl.*, l.title, l.company_name, l.contact_name, l.email,
					   l.lead_status, l.is_opportunity
				FROM " . TB_PREF . "crm_campaign_leads cl
				INNER JOIN " . TB_PREF . "crm_leads l ON cl.lead_id = l.id
				WHERE cl.campaign_id = " . db_escape($campaign_id)
			. " ORDER BY cl.enrolled_date DESC";
		return db_query($sql, "Could not get campaign leads");
	}

	// ================================================================
	// EMAIL TEMPLATES
	// ================================================================

	/**
	 * Get all email templates (DB resource).
	 *
	 * @param bool $include_inactive
	 * @return resource
	 */
	public static function email_templates($include_inactive = false) {
		$sql = "SELECT * FROM " . TB_PREF . "crm_email_templates";
		if (!$include_inactive) {
			$sql .= " WHERE active = 1";
		}
		$sql .= " ORDER BY name";
		return db_query($sql, "Could not get email templates");
	}

	/**
	 * Get a single email template.
	 *
	 * @param int $id
	 * @return array|false
	 */
	public static function email_template($id) {
		$sql = "SELECT * FROM " . TB_PREF . "crm_email_templates WHERE id = " . db_escape($id);
		return db_fetch(db_query($sql, "Could not get email template"));
	}

	/** Accept an empty field or valid JSON, including the literal null. */
	public static function valid_template_variables($text) {
		if (!is_string($text))
			return false;
		if (trim($text, " \t\r\n") === '')
			return true;
		json_decode($text);
		return json_last_error() === JSON_ERROR_NONE;
	}

	/** Store the original JSON text without HTML encoding or reformatting. */
	private static function quote_template_variables($text) {
		return trim($text) === '' ? "''" : db_escape_json($text);
	}

	/**
	 * Add an email template.
	 *
	 * @param array $data Keys: name, subject, body_html, category, variables_json
	 * @return int|false
	 */
	public static function create_email_template($data) {
		$variables = $data['variables_json'] ?? '';
		if (!self::valid_template_variables($variables))
			return false;
		$sql = "INSERT INTO " . TB_PREF . "crm_email_templates
				(name, subject, body_html, category, variables_json) VALUES ("
			. db_escape($data['name']) . ", "
			. db_escape($data['subject']) . ", "
			. db_escape($data['body_html']) . ", "
			. db_escape(@$data['category']) . ", "
			. self::quote_template_variables($variables) . ")";
		return db_query($sql, "Could not add email template") ? db_insert_id() : false;
	}

	/** Compare the complete stored template, including retirement and campaign copy. */
	public static function template_revision($row) {
		return hash('sha256', serialize(array_filter($row, 'is_string', ARRAY_FILTER_USE_KEY)));
	}

	/** Hold the revision through update or through the linked-step check and removal. */
	private static function lock_template($id, $revision) {
		$result = db_query('SELECT * FROM '.TB_PREF.'crm_email_templates WHERE id='.db_escape($id).' FOR UPDATE');
		$row = $result ? db_fetch_assoc($result) : null;
		return $row && self::template_revision($row) === $revision;
	}

	/**
	 * Update an email template.
	 *
	 * @param int   $id
	 * @param array $data Keys: name, subject, body_html, category, variables_json, active
	 * @return bool
	 */
	public static function modify_email_template($id, $data, $revision) {
		if (!self::valid_template_variables($data['variables_json'] ?? null))
			return false;
		if (!begin_transaction() || !self::lock_template($id, $revision)) {
			cancel_transaction();
			return false;
		}
		$sql = "UPDATE " . TB_PREF . "crm_email_templates SET "
			. "name = " . db_escape($data['name']) . ", "
			. "subject = " . db_escape($data['subject']) . ", "
			. "body_html = " . db_escape($data['body_html']) . ", "
			. "category = " . db_escape($data['category']) . ", "
			. "variables_json = " . self::quote_template_variables($data['variables_json']) . ", "
			. "active = " . db_escape($data['active'])
			. " WHERE id = " . db_escape($id);
		if (db_query($sql, "Could not update email template") && commit_transaction())
			return true;
		cancel_transaction();
		return false;
	}

	/**
	 * Delete an email template.
	 *
	 * @param int $id
	 * @return bool
	 */
	public static function remove_email_template($id, $revision) {
		if (!begin_transaction())
			return false;
		$template = self::lock_template($id, $revision);
		$linked = db_query('SELECT id FROM '.TB_PREF.'crm_campaign_emails WHERE email_template_id='.db_escape($id).' LIMIT 1 FOR UPDATE');
		if ($template && $linked && !db_num_rows($linked)
			&& db_query('DELETE FROM '.TB_PREF.'crm_email_templates WHERE id='.db_escape($id)) && commit_transaction())
			return true;
		cancel_transaction();
		return false;
	}

	// ================================================================
	// CAMPAIGN EMAILS (schedule)
	// ================================================================

	/**
	 * Get email schedule for a campaign (DB resource).
	 *
	 * @param int $campaign_id
	 * @return resource
	 */
	public static function campaign_emails($campaign_id) {
		$sql = "SELECT ce.*, et.name AS template_name
				FROM " . TB_PREF . "crm_campaign_emails ce
				LEFT JOIN " . TB_PREF . "crm_email_templates et ON ce.email_template_id = et.id
				WHERE ce.campaign_id = " . db_escape($campaign_id)
			. " ORDER BY ce.sequence";
		return db_query($sql, "Could not get campaign emails");
	}

	/** Take the content from the current active template and prevent duplicate schedule steps. */
	public static function create_campaign_email($campaign_id, $email_template_id, $day_offset) {
		if (!self::lock_campaign($campaign_id))
			return false;
		$result = db_query('SELECT subject, body_html FROM '.TB_PREF.'crm_email_templates WHERE active=1 AND id='
			.db_escape($email_template_id).' FOR UPDATE');
		$template = $result ? db_fetch_assoc($result) : null;
		$duplicate = db_query('SELECT id FROM '.TB_PREF.'crm_campaign_emails WHERE campaign_id='.db_escape($campaign_id)
			.' AND email_template_id='.db_escape($email_template_id).' AND day_offset='.db_escape($day_offset).' FOR UPDATE');
		if (!$template || !$duplicate || db_num_rows($duplicate))
			return false;
		$subject = $template['subject'];
		$body = $template['body_html'];
		$sequence = $day_offset;
		$sql = "INSERT INTO " . TB_PREF . "crm_campaign_emails
				(campaign_id, email_template_id, day_offset, subject, body, sequence) VALUES ("
			. db_escape($campaign_id) . ", "
			. ($email_template_id ? db_escape($email_template_id) : "NULL") . ", "
			. db_escape($day_offset) . ", "
			. db_escape($subject) . ", "
			. db_escape($body) . ", "
			. db_escape($sequence) . ")";
		return db_query($sql, "Could not add campaign email") ? db_insert_id() : false;
	}

	/**
	 * Delete one campaign email step by id.
	 *
	 * @param int $id
	 * @param int $campaign_id
	 * @return bool
	 */
	public static function remove_campaign_email($id, $campaign_id) {
		$sql = "DELETE FROM " . TB_PREF . "crm_campaign_emails
				WHERE id = " . db_escape($id)
			. " AND campaign_id = " . db_escape($campaign_id);
		return db_query($sql, "Could not delete campaign email");
	}
}
