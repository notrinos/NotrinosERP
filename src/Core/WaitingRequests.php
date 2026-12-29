<?php
namespace Notrinos\Core;

/** Approval requests that carry a part named by its owner, for example a consumption of supplier-owned stock. */
final class WaitingRequests
{
	/**
	 * Read the named part of every request of a type.
	 *
	 * @param int $trans_type Document type
	 * @param string $part Name of the part in the saved document
	 * @param array $statuses APPROVAL_STATUS_ values
	 * @return array Request number => part
	 */
	public static function parts($trans_type, $part, array $statuses)
	{
		$parts = array();
		$result = db_query('SELECT id, draft_data FROM '.TB_PREF.'approval_drafts WHERE trans_type='.(int)$trans_type
			.' AND status IN ('.implode(',', array_map('intval', $statuses)).') AND draft_data LIKE '.db_escape('%'.$part.'%').' ORDER BY id', 'could not read the waiting requests');
		while ($draft = db_fetch_assoc($result)) {
			$data = get_approval_workflow_service()->decodeStoredDraftData($draft['draft_data']);
			if (isset($data[$part]) && is_array($data[$part]))
				$parts[(int)$draft['id']] = $data[$part];
		}
		return $parts;
	}
}
