<?php
namespace Notrinos\Hrm;

/** Records that the setup pages for self-service accounts, attendance sources and custom fields list and offer. */
final class SetupRecords
{
	/** All rows of a query. */
	private static function rows($sql, $message)
	{
		$rows = array();
		$result = db_query($sql, $message);
		while ($result && ($row = db_fetch_assoc($result)))
			$rows[] = $row;
		return $rows;
	}

	/** Legal entities as id => code and name. */
	public static function legalEntities()
	{
		$names = array();
		foreach (self::rows('SELECT legal_entity_id, entity_code, registered_name FROM '.TB_PREF."hrm_legal_entities
			WHERE entity_status='active' ORDER BY entity_code", 'could not read legal entities') as $row)
			$names[$row['legal_entity_id']] = $row['entity_code'].' '.$row['registered_name'];
		return $names;
	}

	/** Active user accounts without an employee, except the own one, as id => sign-in name and name. */
	public static function accountsToLink()
	{
		require_once(__DIR__.'/../../includes/value_helpers.inc');
		$names = array();
		foreach (self::rows('SELECT u.id, u.login_id, u.real_name FROM '.TB_PREF.'users u LEFT JOIN '.TB_PREF.'hrm_ess_identity_links l ON l.user_id=u.id AND l.active_link=1
			WHERE u.inactive=0 AND l.link_id IS NULL AND u.id<>'.current_user_id_or_zero().' ORDER BY u.login_id', 'could not read user accounts') as $row)
			$names[$row['id']] = $row['login_id'].' '.$row['real_name'];
		return $names;
	}

	/** Active employees without a user account for self service, as worker id => code and name. */
	public static function employeesToLink()
	{
		$names = array();
		foreach (self::rows('SELECT m.worker_id, m.employee_id FROM '.TB_PREF.'hrm_employee_worker_map m JOIN '.TB_PREF."hrm_workers w ON w.worker_id=m.worker_id AND w.worker_status='active'
			LEFT JOIN ".TB_PREF.'hrm_ess_identity_links l ON l.worker_id=m.worker_id AND l.active_link=1
			WHERE m.retired_at IS NULL AND l.link_id IS NULL ORDER BY m.employee_id', 'could not read employees without self service') as $row)
			$names[$row['worker_id']] = EmployeeNames::withCode($row['employee_id']);
		return $names;
	}

	/**
	 * Requests to link an account and an employee, the newest first.
	 *
	 * A closed request retains its original maker, checker, decision and reason.
	 */
	public static function accountLinkRequests()
	{
		return self::rows("SELECT r.request_id, r.user_id, r.requested_by, r.requested_at, u.login_id account, u.real_name, m.employee_id, maker.login_id maker, l.linked_at, checker.login_id checker,
				r.closed_at, r.close_reason, closer.login_id closer,
				CASE WHEN r.closed_at IS NOT NULL THEN IF(l.link_id IS NULL, 'refused', 'ended')
					WHEN l.link_id IS NOT NULL THEN 'linked'
					WHEN EXISTS (SELECT 1 FROM ".TB_PREF."hrm_ess_identity_links x WHERE x.active_link=1 AND (x.user_id=r.user_id OR x.worker_id=r.worker_id)) THEN 'taken'
					WHEN u.inactive<>0 OR w.worker_status<>'active' OR m.employee_id IS NULL THEN 'inactive' ELSE 'waiting' END state
			FROM ".TB_PREF."hrm_ess_identity_link_requests r JOIN ".TB_PREF."users u ON u.id=r.user_id JOIN ".TB_PREF."hrm_workers w ON w.worker_id=r.worker_id
			LEFT JOIN ".TB_PREF."hrm_employee_worker_map m ON m.worker_id=r.worker_id AND m.retired_at IS NULL
			LEFT JOIN ".TB_PREF."users maker ON maker.id=r.requested_by LEFT JOIN ".TB_PREF."hrm_ess_identity_links l ON l.request_id=r.request_id
			LEFT JOIN ".TB_PREF."users closer ON closer.id=r.closed_by
			LEFT JOIN ".TB_PREF."users checker ON checker.id=l.linked_by ORDER BY r.request_id DESC", 'could not read self-service account requests');
	}

	/** Attendance sources, the newest version of a source first. The column replaced tells that a later version exists. */
	public static function attendanceSources()
	{
		return self::rows('SELECT c.*, e.entity_code, EXISTS (SELECT 1 FROM '.TB_PREF.'hrm_time_import_connectors s WHERE s.predecessor_connector_id=c.connector_id) replaced
			FROM '.TB_PREF.'hrm_time_import_connectors c LEFT JOIN '.TB_PREF.'hrm_legal_entities e ON e.legal_entity_id=c.legal_entity_id
			ORDER BY c.connector_key, c.effective_from DESC, c.connector_id DESC', 'could not read attendance sources');
	}

	/** Names of the attendance sources for files that are in force today, as key => key and system. */
	public static function attendanceSourcesForFiles()
	{
		$names = array();
		foreach (self::rows('SELECT connector_key, source_system FROM '.TB_PREF.'hrm_time_import_connectors c WHERE '.self::sourceInForce('c')." AND c.channel_kind='csv' ORDER BY connector_key",
			'could not read attendance sources in force') as $row)
			$names[$row['connector_key']] = $row['connector_key'].' - '.$row['source_system'];
		return $names;
	}

	/** SQL condition for the version of an attendance source that is in force on a day. */
	public static function sourceInForce($alias, $day = null)
	{
		$day = db_escape($day === null ? date('Y-m-d') : $day);
		return $alias.'.effective_from<='.$day.' AND ('.$alias.'.effective_to IS NULL OR '.$alias.'.effective_to>='.$day.')
			AND NOT EXISTS (SELECT 1 FROM '.TB_PREF.'hrm_time_import_connectors later WHERE later.predecessor_connector_id='.$alias.'.connector_id AND later.effective_from<='.$day.')';
	}

	/** Newest version of each custom field, with the user who saved it. */
	public static function customFields()
	{
		return self::rows('SELECT d.attribute_code, v.*, u.login_id maker FROM '.TB_PREF.'hrm_attribute_definitions d JOIN '.TB_PREF.'hrm_attribute_definition_versions v ON v.definition_id=d.definition_id
			LEFT JOIN '.TB_PREF.'users u ON u.id=v.created_by
			WHERE NOT EXISTS (SELECT 1 FROM '.TB_PREF.'hrm_attribute_definition_versions s WHERE s.predecessor_id=v.definition_version_id) ORDER BY d.attribute_code', 'could not read custom fields');
	}
}
