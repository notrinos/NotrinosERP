<?php
namespace Notrinos\Core;

/**
 * Words for an approval step that the setup of the company does not allow: the right or the rule that is missing.
 *
 * Some documents may only be decided by a person who may also enter them. The registration of the document names these
 * rights in approver_areas.
 */
final class ApprovalGuidance
{
	/**
	 * Why the signed-in user cannot send a document for approval.
	 *
	 * @param int $trans_type Document type
	 * @param array $areas Rights that the page needs besides its own
	 * @return string Reason, or an empty string when rights and rule are in place
	 */
	public static function submissionRefusal($trans_type, array $areas = array())
	{
		$missing = self::labels(array_filter($areas, function ($area) { return !$_SESSION['wa_current_user']->can_access($area); }));
		if ($missing)
			return sprintf(_('Your role also needs access to: %s.'), implode(', ', $missing));
		$workflow = get_approval_workflow_by_type($trans_type);
		if (!$workflow)
			return sprintf(_('There is no active approval rule for %s. Add one in Approval Rules first.'), self::documentName($trans_type));
		if (!workflow_has_active_levels($workflow['id']))
			return sprintf(_('The approval rule for %s has no active level. Add one in Approval Rules first.'), self::documentName($trans_type));
		return '';
	}

	/**
	 * Words for a document that was not sent for approval.
	 *
	 * @param string $status Result of the submission
	 * @param int $trans_type Document type
	 * @return string
	 */
	public static function submissionFailure($status, $trans_type)
	{
		if ($status === 'no_approvers')
			return sprintf(_('Nothing was saved or sent. No active user can approve it, and the person who sends it cannot do that. Check the levels and roles for %s in Approval Rules, and that another user with this role is active.'),
				self::documentName($trans_type));
		return sprintf(_('Nothing was saved or sent for approval. Check the entry and the approval rule for %s, and try again.'), self::documentName($trans_type));
	}

	/**
	 * Why the signed-in user cannot decide about a document, when a right is the cause.
	 *
	 * @param array|false $draft Approval draft
	 * @return string Reason, or an empty string
	 */
	public static function decisionRefusal($draft)
	{
		if (!is_array($draft) || !isset($draft['trans_type']))
			return '';
		$missing = self::labels(array_filter(self::areas((int)$draft['trans_type']),
			function ($area) { return !$_SESSION['wa_current_user']->can_access($area); }));
		return $missing ? sprintf(_('To decide about this %s, your role also needs access to: %s.'),
			self::documentName((int)$draft['trans_type']), implode(', ', $missing)) : '';
	}

	/**
	 * What a role lacks to decide about a document, for the person who sets up the approval rule.
	 *
	 * @param int $trans_type Document type
	 * @param int $role_id Role of the approval level
	 * @return string Warning, or an empty string
	 */
	public static function roleWarning($trans_type, $role_id)
	{
		global $path_to_root, $security_areas;
		require_once $path_to_root.'/admin/db/security_db.inc';
		$role = get_security_role($role_id);
		if (!$role)
			return '';
		$granted = array_map('strval', $role['areas']);
		$missing = self::labels(array_filter(self::areas((int)$trans_type), function ($area) use ($granted, $security_areas) {
			return !in_array((string)$security_areas[$area][0], $granted, true);
		}));
		return $missing ? sprintf(_('The role %s cannot decide about %s yet. It also needs access to: %s. Add it in Access Setup.'),
			$role['role'], self::documentName((int)$trans_type), implode(', ', $missing)) : '';
	}

	/** Rights that an approver of a document needs. */
	private static function areas($trans_type)
	{
		$config = \ApprovalWorkflow::getTypeConfig($trans_type);
		return $config && !empty($config['approver_areas']) ? $config['approver_areas'] : array();
	}

	/** Name of a document type in the language of the user. */
	private static function documentName($trans_type)
	{
		$config = \ApprovalWorkflow::getTypeConfig($trans_type);
		return $config && $config['label'] !== '' ? $config['label'] : sprintf(_('document type %d'), $trans_type);
	}

	/** Names of rights as Access Setup shows them. */
	private static function labels(array $areas)
	{
		global $security_areas;
		return array_values(array_map(function ($area) use ($security_areas) {
			return isset($security_areas[$area][1]) ? $security_areas[$area][1] : $area;
		}, $areas));
	}
}
