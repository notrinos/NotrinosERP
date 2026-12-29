<?php
/**********************************************************************
    Copyright (C) NotrinosERP.
    Released under the terms of the GNU General Public License, GPL,
    as published by the Free Software Foundation, either version 3
    of the License, or (at your option) any later version.
    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
    See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/

/**********************************************************************
	NotrinosERP-1.0 Approval Workflow System
	Core ApprovalWorkflow Service Class

	Provides centralized approval management for all transaction types.
	Modules register their transaction types and provide executor callbacks.

	PHP 5.6+ compatible.

	Usage:
		$approval = get_approval_workflow_service();
		if ($approval->isApprovalRequired(ST_SALESINVOICE, $amount)) {
			$result = $approval->submit(ST_SALESINVOICE, $data, $amount, $context);
		}
***********************************************************************/

include_once(dirname(__FILE__) . '/db/approval_db.inc');
include_once(dirname(__FILE__) . '/db/approval_rules_db.inc');
include_once(dirname(__FILE__) . '/db/approval_history_db.inc');
include_once(dirname(__FILE__) . '/approval_number.inc');
include_once(dirname(__FILE__) . '/approval_notify.inc');
include_once(dirname(__FILE__) . '/approval_conditions.inc');
include_once(dirname(__FILE__) . '/approval_tracking_snapshot.inc');

class ApprovalWorkflow {

	/** @var array Registered transaction type configurations (static registry) */
	private static $registered_types = array();

	/** @var int Current user's security role ID */
	private $role_id;

	/** @var int Current user's ID */
	private $user_id;

	/** @var array Cached approval rules by trans_type */
	private $rules_cache = array();

	/** @var array Cached user approval levels by trans_type */
	private $user_levels_cache = array();

	/** @var string Classification state observed by the last submission/decision/execution */
	private $last_classification_state = 'not_governed';

	/** @var string Execution error of the last attempted approved execution */
	private $last_execution_error = '';

	/** @var string Reason that the running executor gave for its refusal */
	private static $execution_refusal = '';

	/** @var string Verified/legacy notice of the last approved execution */
	private $last_execution_notice = '';

	// =====================================================
	// REGISTRATION API (Static)
	// =====================================================

	/**
	 * Register a transaction type for approval workflow.
	 *
	 * Called by each module to register its transaction types.
	 * Must be called before any approval checks are made.
	 *
	 * @param int   $trans_type Transaction type constant (ST_*)
	 * @param array $config     Configuration array with keys:
	 *   'label'          => string   Human-readable name
	 *   'application'    => string   Application code (orders, AP, GL, etc.)
	 *   'executor'       => callable Function to execute approved draft
	 *   'rejector'       => callable Function to sync business state on rejection
	 *   'canceler'       => callable Function to sync business state on cancellation
	 *   'amount_getter'  => callable Function to calculate draft amount from data
	 *   'draft_renderer' => callable Function to render draft for review UI
	 *   'edit_url'       => string   URL for editing the draft
	 *   'number_context' => array    Context for reference number generation (optional)
	 *   'action_validator' => callable Optional source validation before actions/automatic approval
	 *   'action_locker' => callable Optional family locks before the selected draft lock; grants no authority
	 *   'action_completion_validator' => callable Optional final approve/reject/cancel verification
	 *   'submitted'      => callable Optional atomic business custody after draft submission
	 *   'independent_approval' => bool Require a checker; disallow direct/self/automatic approval
	 *   'date_fields'    => array    Dates as the user typed them, see WaitingDocument::storeTypedDates()
	 *   'approver_areas' => array    Rights that the action_validator requires of an approver; used for messages only
	 * @return void
	 */
	public static function registerTransactionType($trans_type, $config)
	{
		$defaults = array(
			'label'          => '',
			'application'    => '',
			'executor'       => null,
			'rejector'       => null,
			'canceler'       => null,
			'amount_getter'  => null,
			'draft_renderer' => null,
			'edit_url'       => '',
			'number_context' => array(),
			'action_validator' => null,
			'action_locker' => null,
			'action_completion_validator' => null,
			'independent_approval' => false,
			'approver_areas' => array(),
			'date_fields'    => array(),
			'submitted'      => null,
		);

		self::$registered_types[$trans_type] = array_merge($defaults, $config);
	}

	/**
	 * Loads the approval registrations the bootstrap defers to first use (includes/approval/approval_registrations.inc).
	 *
	 * Does nothing where that file is not loaded, such as a script that includes its registrations itself.
	 *
	 * @return void
	 */
	private static function loadDeferredRegistrations()
	{
		if (function_exists('approval_registrations_load'))
			approval_registrations_load();
	}

	/**
	 * Check if a transaction type is registered for approval.
	 *
	 * @param int $trans_type Transaction type constant
	 * @return bool
	 */
	public static function isRegistered($trans_type)
	{
		self::loadDeferredRegistrations();
		return isset(self::$registered_types[$trans_type]);
	}

	/**
	 * Get all registered transaction types and their configurations.
	 *
	 * @return array Keyed by trans_type constant
	 */
	public static function getRegisteredTypes()
	{
		self::loadDeferredRegistrations();
		return self::$registered_types;
	}

	/**
	 * Get configuration for a specific registered type.
	 *
	 * @param int $trans_type Transaction type constant
	 * @return array|null     Configuration array or null if not registered
	 */
	public static function getTypeConfig($trans_type)
	{
		self::loadDeferredRegistrations();
		return isset(self::$registered_types[$trans_type])
			? self::$registered_types[$trans_type]
			: null;
	}

	// =====================================================
	// CONSTRUCTOR
	// =====================================================

	/**
	 * Constructor — initializes service for the current user.
	 *
	 * @param int $role_id Security role ID of the current user
	 * @param int $user_id User ID (optional, defaults to session user)
	 */
	public function __construct($role_id, $user_id = null)
	{
		self::loadDeferredRegistrations();
		$this->role_id = (int)$role_id;
		$this->user_id = $user_id !== null ? (int)$user_id : (int)$_SESSION['wa_current_user']->user;
	}

	/**
	 * Observe retained ordinary GL/Purchasing/Sales/Inventory/WO/WMS intent without exposing payloads.
	 * Uses the workflow's own historical decoder and fixed source-owned shapes.
	 * Every unsupported domain remains unknown and its
	 * payload is excluded by SQL CASE before it reaches PHP. All statuses, actors
	 * and action snapshots are retained in scope. This is never delete authority
	 * or a concurrent owner-writer fence (DIM-LFC-001B3a).
	 *
	 * @param int|string $id Exact positive Dimension identity in the active company
	 * @return array Owner names and used/unused/unknown states only
	 */
	public function observeDimensionReferences($id, $locked = false)
	{
		require_once dirname(dirname(__DIR__)).'/includes/tracking/tracking_lifecycle_db.inc';
		require_once dirname(dirname(__DIR__)).'/includes/tracking/tracking_reference_registry.inc';
		$result = array('approval_drafts'=>'unknown', 'approval_actions'=>'unknown');
		if (!dimension_lifecycle_authorized() || !dimension_lifecycle_valid_id($id)
			|| !defined('ST_JOURNAL') || !defined('ST_BANKPAYMENT') || !defined('ST_BANKDEPOSIT')) return $result;
		require_once dirname(dirname(__DIR__)).'/purchasing/includes/db/purch_tracking_references_db.inc';
		$types = implode(',', self::dimensionOrdinaryTypes());
		// B03: locked mode reads the latest committed rows and keeps shared locks to the
		// caller's transaction end, so no draft/snapshot can appear after "unused".
		$suffix = '';
		if ($locked) {
			if (empty($GLOBALS['transaction_level'])) return $result;
			$suffix = ' LOCK IN SHARE MODE';
		}
		// B04: HRM approval families are decoded by the HRM-owned minimized authority.
		$hrm_authority = dirname(dirname(__DIR__)).'/hrm/includes/db/hrm_tracking_retained_evidence_db.inc';
		$hrm_types = array();
		if (is_file($hrm_authority)) {
			require_once $hrm_authority;
			$hrm_types = hrm_dimension_approval_family_types();
		}
		$hrm = $hrm_types ? implode(',', $hrm_types) : 'NULL';
		// B05: the payroll family is decoded by the payroll-owned minimized authority.
		$payroll_authority = dirname(dirname(__DIR__)).'/hrm/includes/db/pay_tracking_reference_authority_db.inc';
		$pay_types = array();
		if (is_file($payroll_authority)) {
			require_once $payroll_authority;
			$pay_types = pay_dimension_approval_family_types();
		}
		$pay = $pay_types ? implode(',', $pay_types) : 'NULL';
		$queries = array(
			'approval_drafts'=>'SELECT CASE WHEN trans_type IN ('.$types.') THEN 1 WHEN trans_type IN ('.$hrm.') THEN 2 WHEN trans_type IN ('.$pay.') THEN 3 ELSE 0 END AS supported,'
				.' CASE WHEN trans_type IN ('.$types.') THEN trans_type ELSE NULL END AS source_type,'
				.' CASE WHEN trans_type IN ('.$types.','.$hrm.','.$pay.') THEN draft_data ELSE NULL END AS payload'
				.' FROM '.TB_PREF.'approval_drafts'.$suffix,
			'approval_actions'=>'SELECT CASE WHEN d.trans_type IN ('.$types.') THEN 1 WHEN d.trans_type IN ('.$hrm.') THEN 2 WHEN d.trans_type IN ('.$pay.') THEN 3 ELSE 0 END AS supported,'
				.' CASE WHEN d.trans_type IN ('.$types.') THEN d.trans_type ELSE NULL END AS source_type,'
				.' CASE WHEN d.trans_type IN ('.$types.','.$hrm.','.$pay.') THEN a.draft_data_snapshot ELSE NULL END AS payload'
				.' FROM '.TB_PREF.'approval_actions a LEFT JOIN '.TB_PREF.'approval_drafts d ON d.id=a.draft_id'
				.' WHERE a.draft_data_snapshot IS NOT NULL'.$suffix);
		foreach ($queries as $owner=>$sql) {
			$status = 'unused';
			try {
				if (!purchasing_dimension_reference_schema_available($owner)
					|| ($owner === 'approval_actions' && !purchasing_dimension_reference_schema_available('approval_drafts'))) {
					$result[$owner] = 'unknown';
					continue;
				}
				$rows = db_query($sql);
				if (!$rows) $status = 'unknown';
				else while ($row = db_fetch($rows)) {
					if (!in_array((int)$row['supported'], array(1, 2, 3), true)) { $status = 'unknown'; continue; }
					$ok = false;
					$payload = $this->decodeDraftData($row['payload'], $ok);
					if ((int)$row['supported'] === 3) {
						$observed = $ok ? pay_dimension_approval_payload_status($payload) : 'unknown';
						if ($observed !== 'unused') $status = 'unknown';
						continue;
					}
					if ((int)$row['supported'] === 2) {
						$observed = $ok ? hrm_dimension_approval_payload_status($payload) : 'unknown';
						if ($observed !== 'unused') $status = 'unknown';
						continue;
					}
					$observed = $ok ? dimension_reference_payload_status($payload, (int)$id) : 'unknown';
					if ($ok && ((defined('ST_SUPPINVOICE') && (int)$row['source_type'] === (int)ST_SUPPINVOICE)
						|| (defined('ST_SUPPCREDIT') && (int)$row['source_type'] === (int)ST_SUPPCREDIT)))
						$observed = purchasing_invoice_approval_dimension_status($payload, (int)$id);
					if ($observed === 'used') { $status = 'used'; break; }
					if ($observed !== 'unused') $status = 'unknown';
				}
			} catch (Exception $exception) { $status = 'unknown'; }
			$result[$owner] = $status;
		}
		return $result;
	}

	/**
	 * Ordinary families whose draft payloads use the native Dimension shapes.
	 * HRM families are decoded by the HRM authority (B04), the payroll family by
	 * the payroll authority (B05); every other family stays unknown here.
	 *
	 * @return int[] Transaction type identities
	 */
	public static function dimensionOrdinaryTypes()
	{
		$types = array();
		foreach (array('ST_JOURNAL','ST_BANKPAYMENT','ST_BANKDEPOSIT','ST_PURCHORDER','ST_SUPPINVOICE','ST_PURCHREQUISITION','ST_PURCHAGREEMENT',
			'ST_SALESINVOICE','ST_SALESORDER','ST_CUSTDELIVERY','ST_INVADJUST','ST_LOCTRANSFER','ST_WORKORDER',
			'ST_WH_MATERIAL_REQUEST','ST_WH_TRANSFER_ORDER','ST_WH_SCRAP','ST_WH_CYCLE_COUNT','ST_RECALL_OUTCOME',
			'ST_SALESQUOTE','ST_CUSTCREDIT','ST_CUSTPAYMENT','ST_SUPPAYMENT','ST_SUPPCREDIT','ST_SUPPRECEIVE','ST_MANUISSUE','ST_MANURECEIVE') as $type)
			if (defined($type)) $types[] = (int)constant($type);
		return $types;
	}

	/**
	 * B03 submit fence: inside the submission transaction, lock every Dimension
	 * master an ordinary draft references (ascending identity, the writer-fence
	 * order), so a concurrent close/delete cannot interleave with the new hidden
	 * draft. Closed or missing masters are legitimate historical references and
	 * stay the source executor's concern (as in the owner writer fence). Other
	 * families are not fenced here.
	 *
	 * @param int   $trans_type Draft transaction type
	 * @param mixed $data       Decoded draft payload
	 * @return bool False on a lock/SQL failure
	 */
	private function lockDraftDimensionMasters($trans_type, $data)
	{
		if (!in_array((int)$trans_type, self::dimensionOrdinaryTypes(), true) || !is_array($data)) return true;
		$ids = array();
		$walk = function ($node, $depth) use (&$walk, &$ids) {
			if ($depth > 64 || !is_array($node)) return;
			foreach ($node as $key => $value) {
				if (is_array($value)) { $walk($value, $depth + 1); continue; }
				if (in_array($key, array('dimension_id','dimension2_id','dimension','dimension2','gl_dim','gl_dim2'), true)
					&& (is_int($value) || (is_string($value) && preg_match('/^[1-9][0-9]*$/D', $value)))
					&& (int)$value > 0) $ids[(int)$value] = (int)$value;
			}
		};
		$walk($data, 0);
		sort($ids, SORT_NUMERIC);
		foreach ($ids as $id) {
			if (!db_query('SELECT id FROM '.TB_PREF.'dimensions WHERE id='.$id.' FOR UPDATE')) return false;
		}
		return true;
	}

	// =====================================================
	// WORKFLOW API — Submit / Approve / Reject
	// =====================================================

	/**
	 * Submit a transaction for approval.
	 *
	 * Checks if approval is required, reserves a transaction number,
	 * stores the draft as JSON, and notifies level-1 approvers.
	 *
	 * @param int    $trans_type Transaction type constant (ST_*)
	 * @param mixed  $data       Transaction data (will be JSON-encoded)
	 * @param float  $amount     Transaction amount for threshold checks
	 * @param array  $context    Additional context:
	 *   'person_type' => int    Person type (PT_CUSTOMER, PT_SUPPLIER, etc.)
	 *   'person_id'   => string Person identifier
	 *   'summary'     => string Human-readable summary
	 *   'currency'    => string Currency code
	 *   'loc_code'    => string Location code
	 * @param bool $lock_policy Use current policy under an owning source transaction
	 * @return array ['draft_id' => int, 'trans_no' => int, 'reference' => string,
	 *   'status' => string] Status is no_workflow, reservation_failed,
	 *   serialization_failed, storage_failed, audit_failed, no_approvers,
	 *   notification_failed, execution_failed, auto_approved, or pending.
	 */
	public function submit($trans_type, $data, $amount = 0, $context = array(), $lock_policy = false)
	{
		if ($lock_policy && empty($GLOBALS['transaction_level']))
			throw new RuntimeException('Current approval submission requires an owning transaction.');
		$workflow = $lock_policy ? get_approval_workflow_by_type($trans_type, true)
			: $this->getWorkflowForType($trans_type);
		if ($lock_policy && $workflow && (!$workflow['is_active'] || !workflow_has_active_levels($workflow['id'], true)))
			$workflow = false;

		if (!$workflow)
			return array('draft_id' => 0, 'trans_no' => 0, 'reference' => '', 'status' => 'no_workflow');

		begin_transaction();

		// DIM-APR-001: bind or verify the versioned classification envelope before the draft is
		// serialized. A legacy payload stays admissible and reports its compatibility outcome.
		$snapshot = approval_dimension_snapshot_attach_submission($trans_type, $data,
			isset($context['dimension_snapshot']) ? $context['dimension_snapshot'] : null);
		if (!$snapshot['ok']) {
			cancel_transaction();
			return array('draft_id'=>0, 'trans_no'=>0, 'reference'=>'', 'status'=>'snapshot_invalid',
				'message'=>approval_dimension_snapshot_refusal_text($snapshot, 'submit'),
				'classification'=>array('state'=>$snapshot['state'], 'version'=>0),
				'errors'=>$snapshot['errors'], 'codes'=>$snapshot['codes']);
		}
		$data = $snapshot['data'];
		$this->last_classification_state = $snapshot['state'];

		// Reserve transaction number
		if (!$this->validateRegisteredAction('submit', $trans_type, $data)) {
			cancel_transaction();
			$failed = array('draft_id'=>0, 'trans_no'=>0, 'reference'=>'', 'status'=>'validation_failed');
			if ($snapshot['state'] !== 'not_governed')
				$failed['message'] = _('The business approval source could not be verified.');
			return $this->decorateSubmitResult($failed, $snapshot);
		}
		$number_context = isset(self::$registered_types[$trans_type]['number_context'])
			? self::$registered_types[$trans_type]['number_context']
			: array();
		$reserved = reserve_approval_trans_number($trans_type, array_merge($number_context, $context));
		if (!is_array($reserved)
			|| !isset($reserved['trans_no'], $reserved['reference'])
			|| (int)$reserved['trans_no'] <= 0
		) {
			cancel_transaction();
			return array(
				'draft_id'  => 0,
				'trans_no'  => 0,
				'reference' => '',
				'status'    => 'reservation_failed',
			);
		}

		// JSON-encode the transaction data. The approver can use another date format than the submitter.
		$type_config = self::getTypeConfig($trans_type);
		$stored_data = $data;
		if ($type_config && $type_config['date_fields'] && is_array($data)) {
			require_once __DIR__.'/../../src/Core/WaitingDocument.php';
			$stored_data = \Notrinos\Core\WaitingDocument::storeTypedDates($data, $type_config['date_fields']);
		}
		$draft_data = json_encode($stored_data);
		if (!is_string($draft_data) || json_last_error() !== JSON_ERROR_NONE) {
			cancel_transaction();
			return array(
				'draft_id'  => 0,
				'trans_no'  => 0,
				'reference' => '',
				'status'    => 'serialization_failed',
			);
		}

		if (!$this->lockDraftDimensionMasters($trans_type, $data)) {
			cancel_transaction();
			return array('draft_id'=>0, 'trans_no'=>0, 'reference'=>'', 'status'=>'dimension_unavailable');
		}

		// Store the draft
		$draft_id = add_approval_draft(
			$workflow['id'],
			$trans_type,
			$reserved['trans_no'],
			$draft_data,
			$amount,
			isset($context['currency']) ? $context['currency'] : null,
			isset($context['person_type']) ? $context['person_type'] : null,
			isset($context['person_id']) ? $context['person_id'] : null,
			$this->user_id,
			(int)$workflow['version'],
			$reserved['reference'],
			isset($context['summary']) ? $context['summary'] : null,
			isset($context['loc_code']) ? $context['loc_code'] : null
		);
		if ((int)$draft_id <= 0) {
			cancel_transaction();
			return array(
				'draft_id'  => 0,
				'trans_no'  => 0,
				'reference' => '',
				'status'    => 'storage_failed',
			);
		}

		// Record the submit action in audit trail
		$action_id = add_approval_action($draft_id, 'submit', $this->user_id, 0, '');
		if ((int)$action_id <= 0) {
			cancel_transaction();
			return array(
				'draft_id'  => 0,
				'trans_no'  => 0,
				'reference' => '',
				'status'    => 'audit_failed',
			);
		}

		// Check auto-approval: if amount is within threshold of level 1
		$config = self::getTypeConfig($trans_type);
		if ($config && !empty($config['submitted'])
			&& (!is_callable($config['submitted'])
				|| call_user_func($config['submitted'], $data, $draft_id) === false)) {
			cancel_transaction();
			return array('draft_id'=>0, 'trans_no'=>0, 'reference'=>'', 'status'=>'business_custody_failed');
		}
		$auto_approved = $this->checkAutoApproval($draft_id, $workflow, $amount, $data, $context, $lock_policy);

		if ($auto_approved) {
			// Execute immediately
			$exec_result = $this->executeApprovedDraft($draft_id);
			if (!$exec_result) {
				cancel_transaction();
				$failed = array(
					'draft_id'  => $draft_id,
					'trans_no'  => 0,
					'reference' => $reserved['reference'],
					'status'    => 'execution_failed',
				);
				if ($snapshot['state'] !== 'not_governed') {
					$failed['message'] = $this->last_execution_error !== ''
						? $this->last_execution_error
						: _('The approved transaction could not be posted. No changes were committed.');
					$failed['classification'] = array('state'=>$this->last_classification_state,
						'version'=>$snapshot['version']);
				}
				return $failed;
			}
			commit_transaction();

			// Reload draft to get actual posted trans_no (executor may use different number)
			$posted_draft = get_approval_draft($draft_id);
			$actual_trans_no = ($posted_draft && (int)$posted_draft['approved_trans_no'] > 0)
				? (int)$posted_draft['approved_trans_no']
				: $reserved['trans_no'];

			$approved = array(
				'draft_id'  => $draft_id,
				'trans_no'  => $actual_trans_no,
				'reference' => $reserved['reference'],
				'status'    => 'auto_approved',
			);
			if ($snapshot['state'] !== 'not_governed') {
				$approved['message'] = _('Draft has been approved and posted.')
					. ($this->last_execution_notice !== '' ? ' '.$this->last_execution_notice : '');
				$approved['classification'] = array('state'=>$this->last_classification_state,
					'version'=>$snapshot['version']);
			}
			return $approved;
		}

		// Wait at the first level whose conditions match.
		$first_level = get_first_approval_level(get_approval_draft($draft_id), $lock_policy);
		if ($first_level !== 1)
			update_approval_draft_level($draft_id, $first_level);

		// Persist the notifications of that level inside the submission transaction.
		$notification_result = create_approval_level_notifications(
			$draft_id,
			$workflow['id'],
			$first_level,
			'pending',
			isset($context['loc_code']) ? $context['loc_code'] : null,
			$lock_policy
		);
		if (!is_array($notification_result)
			|| !isset($notification_result['status'], $notification_result['count'])
			|| $notification_result['status'] !== 'created'
			|| (int)$notification_result['count'] <= 0
		) {
			$status = is_array($notification_result)
				&& isset($notification_result['status'])
				&& $notification_result['status'] === 'no_recipients'
				? 'no_approvers'
				: 'notification_failed';
			cancel_transaction();
			return array(
				'draft_id'  => 0,
				'trans_no'  => 0,
				'reference' => '',
				'status'    => $status,
			);
		}

		commit_transaction();

		$pending = array(
			'draft_id'  => $draft_id,
			'trans_no'  => $reserved['trans_no'],
			'reference' => $reserved['reference'],
			'status'    => 'pending',
		);
		if ($snapshot['state'] !== 'not_governed') {
			$pending['message'] = $this->last_classification_state === 'legacy'
				? approval_dimension_snapshot_notice('legacy') : '';
			$pending['classification'] = array('state'=>$this->last_classification_state,
				'version'=>$snapshot['version']);
		}
		return $pending;
	}

	/**
	 * Approve a draft at the current user's level.
	 *
	 * Records the approval action. If all required approvals at the current
	 * level have been collected, advances to the next level or executes
	 * the draft if it was the final level.
	 *
	 * @param int    $draft_id Draft ID
	 * @param string $comments Approval comments
	 * @param bool   $edited   Whether the draft data was edited before approval
	 * @return array ['status' => string, 'trans_no' => int|null, 'message' => string]
	 */
	public function approve($draft_id, $comments = '', $edited = false)
	{
		// Probe before opening a transaction: type discovery must not start an
		// earlier repeatable-read snapshot while waiting for the selected draft.
		$probe = get_approval_draft($draft_id);
		begin_transaction();
		// Two documents of one kind approved at the same time are posted one after the other.
		if ($probe && class_exists('Notrinos\\Core\\WaitingDocument'))
			\Notrinos\Core\WaitingDocument::lockNumbering($probe['trans_type']);
		$draft = $this->lockRegisteredActionFamily($probe) ? get_approval_draft_for_update($draft_id) : false;
		if ($draft && (int)$draft['trans_type'] !== (int)$probe['trans_type']) $draft = false;

		if (!$draft) {
			cancel_transaction();
			return array('status' => 'error', 'trans_no' => null, 'message' => $this->missingRight($probe) ?: _('Draft not found.'));
		}

		if ((int)$draft['status'] !== APPROVAL_STATUS_PENDING) {
			cancel_transaction();
			return array('status' => 'error', 'trans_no' => null, 'message' => _('Draft is not pending approval.'));
		}

		// Verify user can approve at this level
		if (!$this->validateRegisteredAction('approve', $draft['trans_type'], null, $draft, $comments)) {
			cancel_transaction();
			return array('status'=>'error', 'trans_no'=>null, 'message'=>$this->missingRight($draft)
				?: _('The business approval source could not be verified.'));
		}
		if (!$this->canActOnDraft($draft_id)) {
			cancel_transaction();
			return array('status' => 'error', 'trans_no' => null, 'message' => _('You do not have permission to approve this draft.'));
		}

		// Registration may require an independent checker even if legacy setup
		// permits self approval. Keep the policy default for other families.
		if (!$this->meetsMakerCheckerPolicy($draft)) {
			cancel_transaction();
			return array('status' => 'error', 'trans_no' => null, 'message' => _('You cannot approve your own submission.'));
		}

		// Check if user already approved at this level
		$current_level = (int)$draft['current_level'];
		if (has_user_approved_draft($draft_id, $this->user_id, $current_level)) {
			cancel_transaction();
			return array('status' => 'error', 'trans_no' => null, 'message' => _('You have already approved this draft at this level.'));
		}

		// Require comments if configured
		if ($draft['require_comments_on_approve'] && empty(trim($comments))) {
			cancel_transaction();
			return array('status' => 'error', 'trans_no' => null, 'message' => _('Comments are required for approval.'));
		}

		// DIM-APR-001: a delayed approval may not decide a changed, closed, stale or tampered
		// classification. Reject/cancel deliberately keep their original authorities and are not
		// gated here, so a stale draft can still be refused by its owner.
		$decode_ok = false;
		$draft_payload = $this->decodeDraftData($draft['draft_data'], $decode_ok);
		$classification = approval_dimension_snapshot_preflight($draft, $draft_payload);
		if (!$classification['ok']) {
			cancel_transaction();
			return array('status'=>'error', 'trans_no'=>null,
				'message'=>approval_dimension_snapshot_refusal_text($classification, 'decision'),
				'classification'=>array('state'=>$classification['state'],
					'version'=>approval_dimension_snapshot_schema_version()),
				'errors'=>$classification['errors']);
		}
		$this->last_classification_state = $classification['state'];

		// Record the approval action
		add_approval_action($draft_id, 'approve', $this->user_id, $current_level, $comments);

		// Check if minimum approvers threshold is met at this level
		$approvals_at_level = count_approval_actions_at_level($draft_id, $current_level);
		$min_required = get_min_approvers_for_level($draft['workflow_id'], $current_level);

		if ($approvals_at_level >= $min_required) {
			// Current level is complete
			$next_level = get_next_approval_level($draft, $current_level);
			if ($next_level === 0
				|| $this->levelFinishesDraft($draft)) {
				// No further level applies, or this level may finish the amount on its own — execute the draft
				if (!update_approval_draft_status(
					$draft_id,
					APPROVAL_STATUS_APPROVED,
					APPROVAL_STATUS_PENDING
				)) {
					cancel_transaction();
					return array(
						'status'   => 'error',
						'trans_no' => null,
						'message'  => _('Draft state changed before approval. No approval changes were committed.'),
					);
				}
				$exec_result = $this->executeApprovedDraft($draft_id);
				if (!$exec_result) {
					cancel_transaction();
					return $this->decorateDecisionResult(array(
						'status'   => 'error',
						'trans_no' => null,
						'message'  => $this->last_execution_error !== ''
							? $this->last_execution_error
							: _('The approved transaction could not be posted. No approval changes were committed.'),
					));
				}

				// Notify submitter
				$posted_draft = get_approval_draft($draft_id);
				notify_approval_submitter($draft_id, $draft['submitted_by'], 'approved');

				// Mark all notifications as read
				mark_all_draft_notifications_read($draft_id);

				if (!$this->validateRegisteredCompletion('approved', $draft, $comments)) {
					cancel_transaction();
					return array('status'=>'error', 'trans_no'=>null, 'message'=>_('The completed business action could not be verified. No changes were committed.'));
				}

				commit_transaction();

				return $this->decorateDecisionResult(array(
					'status'   => 'approved',
					'trans_no' => (int)$posted_draft['approved_trans_no'],
					'message'  => _('Draft has been approved and posted.')
						. ($this->last_execution_notice !== '' ? ' '.$this->last_execution_notice : ''),
				));
			} else {
				// Advance to next level
				update_approval_draft_level($draft_id, $next_level);

				// Check auto-approval at next level
				$workflow = get_approval_workflow($draft['workflow_id']);
				$auto_approved = $this->checkAutoApprovalAtLevel(
					$draft_id, $workflow, $draft['amount'], $next_level
				);

				if ($auto_approved) {
					if (!update_approval_draft_status(
						$draft_id,
						APPROVAL_STATUS_APPROVED,
						APPROVAL_STATUS_PENDING
					)) {
						cancel_transaction();
						return array(
							'status'   => 'error',
							'trans_no' => null,
							'message'  => _('Draft state changed before approval. No approval changes were committed.'),
						);
					}
					$exec_result = $this->executeApprovedDraft($draft_id);
					if (!$exec_result) {
						cancel_transaction();
						return $this->decorateDecisionResult(array(
							'status'   => 'error',
							'trans_no' => null,
							'message'  => $this->last_execution_error !== ''
								? $this->last_execution_error
								: _('The approved transaction could not be posted. No approval changes were committed.'),
						));
					}
					notify_approval_submitter($draft_id, $draft['submitted_by'], 'approved');
					$posted_draft = get_approval_draft($draft_id);
					mark_all_draft_notifications_read($draft_id);

					if (!$this->validateRegisteredCompletion('approved', $draft, $comments)) {
						cancel_transaction();
						return array('status'=>'error', 'trans_no'=>null, 'message'=>_('The completed business action could not be verified. No changes were committed.'));
					}

					commit_transaction();

					return $this->decorateDecisionResult(array(
						'status'   => 'approved',
						'trans_no' => (int)$posted_draft['approved_trans_no'],
						'message'  => _('Draft has been approved and posted (auto-approved at next level).')
							. ($this->last_execution_notice !== '' ? ' '.$this->last_execution_notice : ''),
					));
				}

				// Notify next level approvers
				$next_approvers = notify_approval_level_approvers(
					$draft_id,
					$draft['workflow_id'],
					$next_level,
					'pending',
					$draft['loc_code']
				);

				if (!$this->validateRegisteredCompletion('pending_next_level', $draft, $comments)) {
					cancel_transaction();
					return array('status'=>'error', 'trans_no'=>null, 'message'=>_('The completed business action could not be verified. No changes were committed.'));
				}

				commit_transaction();

				return $this->decorateDecisionResult(array(
					'status'   => 'pending_next_level',
					'trans_no' => null,
					'message'  => sprintf(_('Approved at level %d. Pending approval at level %d.'), $current_level, $next_level)
						.($next_approvers === 0 ? ' '._('No active user can approve it there yet, and the person who sent it cannot do that. Check the roles of this level in Approval Rules.') : ''),
				));
			}
		}

		// Not enough approvals at this level yet (parallel approval scenario)
		if (!$this->validateRegisteredCompletion('pending_more_approvers', $draft, $comments)) {
			cancel_transaction();
			return array('status'=>'error', 'trans_no'=>null, 'message'=>_('The completed business action could not be verified. No changes were committed.'));
		}

		commit_transaction();

		return $this->decorateDecisionResult(array(
			'status'   => 'pending_more_approvers',
			'trans_no' => null,
			'message'  => sprintf(
				_('Approved. Waiting for %d more approval(s) at level %d.'),
				$min_required - $approvals_at_level,
				$current_level
			),
		));
	}

	/**
	 * Reject a draft.
	 *
	 * Records the rejection, updates draft status, voids the reserved
	 * transaction number, and notifies the submitter.
	 *
	 * @param int    $draft_id Draft ID
	 * @param string $comments Rejection reason
	 * @return array ['status' => string, 'message' => string]
	 */
	public function reject($draft_id, $comments)
	{
		// Probe before opening a transaction: type discovery must not start an
		// earlier repeatable-read snapshot while waiting for the selected draft.
		$probe = get_approval_draft($draft_id);
		begin_transaction();
		$draft = $this->lockRegisteredActionFamily($probe) ? get_approval_draft_for_update($draft_id) : false;
		if ($draft && (int)$draft['trans_type'] !== (int)$probe['trans_type']) $draft = false;

		if (!$draft) {
			cancel_transaction();
			return array('status' => 'error', 'message' => $this->missingRight($probe) ?: _('Draft not found.'));
		}

		if ((int)$draft['status'] !== APPROVAL_STATUS_PENDING) {
			cancel_transaction();
			return array('status' => 'error', 'message' => _('Draft is not pending approval.'));
		}

		if (!$this->canActOnDraft($draft_id)) {
			cancel_transaction();
			return array('status' => 'error', 'message' => _('You do not have permission to reject this draft.'));
		}

		// Require comments if configured
		if (!$this->validateRegisteredAction('reject', $draft['trans_type'], null, $draft, $comments)) {
			cancel_transaction();
			return array('status'=>'error', 'message'=>$this->missingRight($draft)
				?: _('The business rejection source could not be verified.'));
		}

		if ($draft['require_comments_on_reject'] && empty(trim($comments))) {
			cancel_transaction();
			return array('status' => 'error', 'message' => _('Comments are required for rejection.'));
		}

		$current_level = (int)$draft['current_level'];

		// Record the rejection action
		add_approval_action($draft_id, 'reject', $this->user_id, $current_level, $comments);

		// Update draft status
		if (!update_approval_draft_status(
			$draft_id,
			APPROVAL_STATUS_REJECTED,
			APPROVAL_STATUS_PENDING
		)) {
			cancel_transaction();
			return array(
				'status' => 'error',
				'message' => _('Draft state changed before rejection. No rejection changes were committed.'),
			);
		}

		// The registered business transition is part of this approval transaction.
		$config = self::getTypeConfig((int)$draft['trans_type']);
		if ($config && !empty($config['rejector'])
			&& $this->invokeDraftLifecycleHandler('rejector', $draft, $comments) === false
		) {
			cancel_transaction();
			return array(
				'status' => 'error',
				'message' => _('The business transaction could not be rejected. No rejection changes were committed.'),
			);
		}

		// Void the reserved transaction number permanently
		void_reserved_trans_number($draft['trans_type'], $draft['reserved_trans_no'], 'Rejected');

		// Notify submitter
		notify_approval_submitter($draft_id, $draft['submitted_by'], 'rejected');

		// Mark all notifications read
		mark_all_draft_notifications_read($draft_id);

		if (!$this->validateRegisteredCompletion('rejected', $draft, $comments)) {
			cancel_transaction();
			return array('status'=>'error', 'trans_no'=>null, 'message'=>_('The completed business action could not be verified. No changes were committed.'));
		}

		commit_transaction();

		return array('status' => 'rejected', 'message' => _('Draft has been rejected.'));
	}

	/**
	 * Cancel a draft (by the original submitter).
	 *
	 * @param int    $draft_id Draft ID
	 * @param string $comments Cancellation reason
	 * @return array ['status' => string, 'message' => string]
	 */
	public function cancel($draft_id, $comments = '')
	{
		// Probe before opening a transaction: type discovery must not start an
		// earlier repeatable-read snapshot while waiting for the selected draft.
		$probe = get_approval_draft($draft_id);
		begin_transaction();
		$draft = $this->lockRegisteredActionFamily($probe) ? get_approval_draft_for_update($draft_id) : false;
		if ($draft && (int)$draft['trans_type'] !== (int)$probe['trans_type']) $draft = false;

		if (!$draft) {
			cancel_transaction();
			return array('status' => 'error', 'message' => $this->missingRight($probe) ?: _('Draft not found.'));
		}

		if ((int)$draft['status'] !== APPROVAL_STATUS_PENDING) {
			cancel_transaction();
			return array('status' => 'error', 'message' => _('Draft is not pending.'));
		}

		// Only submitter can cancel
		if ((int)$draft['submitted_by'] !== $this->user_id) {
			cancel_transaction();
			return array('status' => 'error', 'message' => _('Only the submitter can cancel this draft.'));
		}

		// Native and other opted-in types must validate before any business action survives.
		if (!$this->validateRegisteredAction('cancel', $draft['trans_type'], null, $draft, $comments)) {
			cancel_transaction();
			return array('status'=>'error', 'message'=>_('The business cancellation source could not be verified.'));
		}
		add_approval_action($draft_id, 'cancel', $this->user_id, (int)$draft['current_level'], $comments);
		if (!update_approval_draft_status(
			$draft_id,
			APPROVAL_STATUS_CANCELLED,
			APPROVAL_STATUS_PENDING
		)) {
			cancel_transaction();
			return array(
				'status' => 'error',
				'message' => _('Draft state changed before cancellation. No cancellation changes were committed.'),
			);
		}

		// The registered business transition is part of this approval transaction.
		$config = self::getTypeConfig((int)$draft['trans_type']);
		if ($config && !empty($config['canceler'])
			&& $this->invokeDraftLifecycleHandler('canceler', $draft, $comments) === false
		) {
			cancel_transaction();
			return array(
				'status' => 'error',
				'message' => _('The business transaction could not be cancelled. No cancellation changes were committed.'),
			);
		}

		void_reserved_trans_number($draft['trans_type'], $draft['reserved_trans_no'], 'Cancelled');
		mark_all_draft_notifications_read($draft_id);

		if (!$this->validateRegisteredCompletion('cancelled', $draft, $comments)) {
			cancel_transaction();
			return array('status'=>'error', 'trans_no'=>null, 'message'=>_('The completed business action could not be verified. No changes were committed.'));
		}

		commit_transaction();

		return array('status' => 'cancelled', 'message' => _('Draft has been cancelled.'));
	}

	/**
	 * Delegate one request to another user, who can then decide it at its current level with the authority of the delegator.
	 *
	 * Only a user who may approve the request can pass it on, never its submitter unless the workflow allows self approval.
	 * The audit action keeps the delegate, and the authority ends with the level or with the authority of the delegator.
	 *
	 * @param int    $draft_id   Draft ID
	 * @param int    $to_user_id User to delegate to
	 * @param string $reason     Delegation reason
	 * @return array ['status' => string, 'message' => string]
	 */
	public function delegate($draft_id, $to_user_id, $reason = '')
	{
		include_once(dirname(__FILE__) . '/approval_delegation.inc');
		// Probe before opening a transaction: type discovery must not start an
		// earlier repeatable-read snapshot while waiting for the selected draft.
		$probe = get_approval_draft($draft_id);
		begin_transaction();
		$draft = $this->lockRegisteredActionFamily($probe) ? get_approval_draft_for_update($draft_id) : false;
		if ($draft && (int)$draft['trans_type'] !== (int)$probe['trans_type']) $draft = false;

		$refusal = '';
		if (!$draft)
			$refusal = _('Draft not found.');
		elseif ((int)$draft['status'] !== APPROVAL_STATUS_PENDING)
			$refusal = _('Draft is not pending approval.');
		elseif (!$this->validateRegisteredAction('delegate', $draft['trans_type'], null, $draft, $reason))
			$refusal = _('The business delegation source could not be verified.');
		elseif (!$this->canActOnDraft($draft_id))
			$refusal = _('You do not have permission to delegate this draft.');
		elseif (!$this->meetsMakerCheckerPolicy($draft))
			$refusal = _('You cannot delegate your own submission.');
		else {
			$eligibility = check_delegation_eligibility($draft_id, $to_user_id, $this->user_id);
			if (!$eligibility['eligible'])
				$refusal = $eligibility['reason'];
		}
		if ($refusal !== '') {
			cancel_transaction();
			return array('status' => 'error', 'message' => $refusal);
		}

		$delegate_name = get_approval_user_name($to_user_id);
		$comment = sprintf(_('Delegated to %s.'), $delegate_name);
		if (trim((string)$reason) !== '')
			$comment .= ' ' . _('Reason') . ': ' . $reason;
		add_approval_action(
			$draft_id, 'delegate', $this->user_id,
			(int)$draft['current_level'], $comment, approval_draft_delegate_snapshot($to_user_id)
		);

		// Create notification for delegate
		add_approval_notification($draft_id, $to_user_id, 'delegated');

		commit_transaction();

		return array('status' => 'delegated', 'message' => sprintf(_('Approval has been delegated to %s.'), $delegate_name));
	}

	// =====================================================
	// QUERY API
	// =====================================================

	/**
	 * Check if approval is required for a transaction type and amount.
	 *
	 * Returns false if:
	 * - No workflow is configured for the transaction type
	 * - The workflow is inactive
	 * - No active levels exist
	 * - User has direct post permission
	 *
	 * @param int   $trans_type Transaction type constant
	 * @param float $amount     Transaction amount
	 * @param bool  $lock_policy Current locking reads for an owning direct conversion
	 * @return bool             True if approval is required
	 */
	public function isApprovalRequired($trans_type, $amount = 0, $lock_policy = false)
	{
		if ($lock_policy && empty($GLOBALS['transaction_level']))
			throw new RuntimeException('A locked approval policy requires an owning transaction.');
		// A registered independent-checker contract is a requirement even when
		// setup is unavailable. submit() owns the fail-closed policy validation.
		$config = self::getTypeConfig($trans_type);
		if ($config && !empty($config['independent_approval']))
			return true;
		// Check if user has direct post bypass
		if ($this->canDirectPost($trans_type))
			return false;

		$workflow = $lock_policy ? get_approval_workflow_by_type($trans_type, true)
			: $this->getWorkflowForType($trans_type);

		if (!$workflow || !$workflow['is_active'])
			return false;

		if (!($lock_policy ? workflow_has_active_levels($workflow['id'], true)
			: workflow_has_active_levels($workflow['id'])))
			return false;

		return true;
	}

	/**
	 * Check if current user can directly post (bypass approval).
	 *
	 * @param int $trans_type Transaction type constant
	 * @return bool
	 */
	public function canDirectPost($trans_type)
	{
		$config = self::getTypeConfig($trans_type);
		if ($config && !empty($config['independent_approval']))
			return false;
		return check_security_area('SA_APPROVALDIRECT');
	}

	/**
	 * Get current user's approval level for a specific workflow/trans type.
	 *
	 * @param int $trans_type Transaction type constant
	 * @return int            Level number (0 = no approval authority)
	 */
	public function getUserLevel($trans_type)
	{
		if (isset($this->user_levels_cache[$trans_type]))
			return $this->user_levels_cache[$trans_type];

		$workflow = $this->getWorkflowForType($trans_type);
		if (!$workflow)
			return 0;

		$level_row = get_user_approval_level_for_workflow($workflow['id'], $this->role_id);

		$level = $level_row ? (int)$level_row['level'] : 0;
		$this->user_levels_cache[$trans_type] = $level;

		return $level;
	}

	/**
	 * Check if current user can approve/reject a specific draft.
	 *
	 * @param int $draft_id Draft ID
	 * @param bool $lock_policy Read current checker roles/delegations inside an owning transaction
	 * @return bool
	 */
	public function canActOnDraft($draft_id, $lock_policy = false)
	{
		if ($lock_policy && empty($GLOBALS['transaction_level']))
			throw new RuntimeException('Current checker policy requires an owning transaction.');
		$draft = $lock_policy ? get_approval_draft_for_update($draft_id) : get_approval_draft($draft_id);

		if (!$draft || (int)$draft['status'] !== APPROVAL_STATUS_PENDING)
			return false;

		$current_level = (int)$draft['current_level'];

		// Check if user's role is an approver at the current level
		$approver_roles = get_approver_roles_at_level(
			$draft['workflow_id'],
			$current_level,
			$draft['loc_code'], $lock_policy
		);

		if (in_array($this->role_id, $approver_roles))
			return true;

		// Check standing delegations and the delegations of this request
		return user_holds_delegated_approval($this->user_id, $draft, $approver_roles, $lock_policy);
	}

	/**
	 * Does the amount upper bound of the current level cover the whole request?
	 */
	private function levelFinishesDraft($draft)
	{
		if (approval_draft_needs_every_level($draft))
			return false;
		return approval_level_covers_amount($draft['workflow_id'], $draft['current_level'], $draft['amount']);
	}

	/** Right that the current user lacks to decide about a draft, in words, or an empty string. */
	private function missingRight($draft)
	{
		require_once __DIR__.'/../../src/Core/ApprovalGuidance.php';
		return \Notrinos\Core\ApprovalGuidance::decisionRefusal($draft);
	}

	/** Apply the same independence rule to the approval control and the locked decision. */
	public function meetsMakerCheckerPolicy($draft)
	{
		if ((int)$draft['submitted_by'] !== (int)$this->user_id)
			return true;
		$config = self::getTypeConfig($draft['trans_type']);
		return !empty($draft['allow_self_approve']) && empty($config['independent_approval']);
	}

	/**
	 * Get all pending drafts actionable by current user.
	 *
	 * @param array $filters Optional: trans_type, from_date, to_date
	 * @return resource       DB result set
	 */
	public function getPendingForUser($filters = array())
	{
		return get_pending_approval_drafts_for_user($this->user_id, $this->role_id, $filters);
	}

	/**
	 * Get approval history for a draft.
	 *
	 * @param int  $draft_id Draft ID
	 * @param bool $reverse  If true, oldest first
	 * @return resource       DB result set
	 */
	public function getHistory($draft_id, $reverse = false)
	{
		return get_approval_history($draft_id, $reverse);
	}

	/**
	 * Get a single draft with full details.
	 *
	 * @param int $draft_id Draft ID
	 * @return array|false
	 */
	public function getDraft($draft_id)
	{
		return get_approval_draft($draft_id);
	}

	// =====================================================
	// INTERNAL METHODS
	// =====================================================

	/**
	 * Add the classification state to a governed decision result only.
	 *
	 * @param array $result Workflow decision result
	 * @return array
	 */
	private function decorateDecisionResult($result)
	{
		if ($this->last_classification_state === 'not_governed')
			return $result;
		$result['classification'] = array('state'=>$this->last_classification_state,
			'version'=>approval_dimension_snapshot_schema_version());
		return $result;
	}

	/**
	 * Add the classification state to a governed submission result only.
	 *
	 * Non-governed families keep their exact historical result shape so payroll and every other
	 * untouched caller observes no compatibility change.
	 *
	 * @param array $result Workflow result
	 * @param array $snapshot Submission attachment result
	 * @return array
	 */
	private function decorateSubmitResult($result, $snapshot)
	{
		if (!is_array($snapshot) || !isset($snapshot['state'])
			|| $snapshot['state'] === 'not_governed')
			return $result;
		$result['classification'] = array('state'=>$snapshot['state'],
			'version'=>isset($snapshot['version']) ? (int)$snapshot['version'] : 0);
		return $result;
	}

	/**
	 * Get the active workflow configuration for a transaction type (cached).
	 *
	 * @param int $trans_type Transaction type constant
	 * @return array|false    Workflow row or false
	 */
	private function getWorkflowForType($trans_type)
	{
		if (isset($this->rules_cache[$trans_type]))
			return $this->rules_cache[$trans_type];

		$workflow = get_approval_workflow_by_type($trans_type);
		$this->rules_cache[$trans_type] = $workflow;

		return $workflow;
	}

	/** Reuse canonical stored-byte decoding for an already source-authorized owner, without reads or mutations. */
	public function decodeStoredDraftData($draft_data, &$decode_ok = null)
	{
		return $this->decodeDraftData($draft_data, $decode_ok);
	}

	/**
	 * Decode one current or historical approval draft JSON payload without reading source data.
	 *
	 * Approval draft text is stored through the legacy db_escape() boundary,
	 * which HTML-encodes quote and ampersand characters. Older deployments may
	 * also contain add-slashed payloads. Decode candidates are deliberately
	 * bounded and ordered so new raw JSON is preferred while historical stored
	 * forms remain executable without rewriting committed draft rows.
	 *
	 * @param mixed $draft_data Stored draft payload
	 * @param bool  $decode_ok  Set to true only for syntactically valid JSON
	 * @return mixed Decoded JSON value, or null when no candidate is valid
	 */
	private function decodeDraftData($draft_data, &$decode_ok = null)
	{
		$decode_ok = false;
		if (!is_string($draft_data) && !is_numeric($draft_data))
			return null;

		$source = (string)$draft_data;
		$encoding = 'UTF-8';
		if (isset($_SESSION['language'])
			&& is_object($_SESSION['language'])
			&& !empty($_SESSION['language']->encoding)
		) {
			$encoding = $_SESSION['language']->encoding === 'iso-8859-2'
				? 'ISO-8859-1'
				: $_SESSION['language']->encoding;
		}

		$html_decoded = html_entity_decode($source, ENT_QUOTES, $encoding);
		$candidates = array(
			$source,
			$html_decoded,
			stripslashes($source),
			stripslashes($html_decoded),
		);
		$checked = array();
		foreach ($candidates as $candidate) {
			$fingerprint = strlen($candidate).':'.$candidate;
			if (isset($checked[$fingerprint]))
				continue;
			$checked[$fingerprint] = true;

			$decoded = json_decode($candidate, true);
			if (json_last_error() === JSON_ERROR_NONE) {
				$decode_ok = true;
				if (!is_array($decoded) || !isset($decoded['typed_dates']))
					return $decoded;
				require_once __DIR__.'/../../src/Core/WaitingDocument.php';
				return \Notrinos\Core\WaitingDocument::readTypedDates($decoded);
			}
		}

		return null;
	}

	/**
	 * Check if a draft qualifies for auto-approval based on amount thresholds.
	 *
	 * Checks all levels from 1 to max. If the amount is within the
	 * auto-approve threshold of every level, the draft is auto-approved.
	 * Levels with conditions that don't match the draft data are skipped.
	 *
	 * @param int   $draft_id Draft ID
	 * @param array $workflow Workflow row
	 * @param float $amount   Transaction amount
	 * @param array $draft_data_decoded Optional decoded draft data for condition evaluation
	 * @param array $context  Optional context for condition evaluation
	 * @param bool $lock_policy Read current levels under the submission owner's locks
	 * @return bool           True if auto-approved
	 */
	private function checkAutoApproval($draft_id, $workflow, $amount, $draft_data_decoded = array(), $context = array(), $lock_policy = false)
	{
		$config = self::getTypeConfig($workflow['trans_type']);
		if ($config && !empty($config['independent_approval']))
			return false;
		if (!$this->validateRegisteredAction('auto_approve', $workflow['trans_type'], $draft_data_decoded))
			return false;
		$levels = get_approval_levels($workflow['id'], true, $lock_policy);
		$all_auto = true;

		$condition_context = array_merge(approval_condition_context(get_approval_draft($draft_id)), array('amount' => $amount),
			array_filter($context, function($value) { return $value !== null; }));

		while ($level = db_fetch($levels)) {
			// Check conditions — skip levels whose conditions don't match
			if (!empty($level['conditions'])) {
				if (!evaluate_approval_conditions($level['conditions'], $draft_data_decoded, $condition_context)) {
					// Conditions don't match — this level is not applicable, skip it
					continue;
				}
			}

			$threshold = (float)$level['amount_threshold'];

			if ($threshold > 0 && $amount <= $threshold) {
				// This level auto-approves
				add_approval_action(
					$draft_id, 'approve', 0, (int)$level['level'],
					sprintf(_('Auto-approved: amount %.2f within threshold %.2f'), $amount, $threshold)
				);
			} else {
				$all_auto = false;
				break;
			}
		}

		if ($all_auto) {
			update_approval_draft_status($draft_id, APPROVAL_STATUS_APPROVED);
		}

		return $all_auto;
	}

	/**
	 * Check auto-approval starting from a specific level.
	 *
	 * Levels with conditions that don't match the draft data are skipped.
	 *
	 * @param int   $draft_id   Draft ID
	 * @param array $workflow   Workflow row
	 * @param float $amount     Transaction amount
	 * @param int   $from_level Starting level
	 * @return bool             True if all remaining levels auto-approve
	 */
	private function checkAutoApprovalAtLevel($draft_id, $workflow, $amount, $from_level)
	{
		$config = self::getTypeConfig($workflow['trans_type']);
		if ($config && !empty($config['independent_approval']))
			return false;
		$levels = get_approval_levels($workflow['id'], true);
		$all_auto = true;

		// Load draft data for condition evaluation
		$draft = get_approval_draft($draft_id);
		$draft_data_decoded = array();
		if ($draft && !empty($draft['draft_data'])) {
			$decode_ok = false;
			$draft_data_decoded = $this->decodeDraftData(
				$draft['draft_data'],
				$decode_ok
			);
			if (!is_array($draft_data_decoded)) {
				$draft_data_decoded = array();
			}
		}
		$condition_context = $draft ? approval_condition_context($draft) : array('amount' => $amount);
		if (!$this->validateRegisteredAction('auto_approve', $draft['trans_type'], $draft_data_decoded))
			return false;

		while ($level = db_fetch($levels)) {
			if ((int)$level['level'] < $from_level)
				continue;

			// Check conditions
			if (!empty($level['conditions'])) {
				if (!evaluate_approval_conditions($level['conditions'], $draft_data_decoded, $condition_context)) {
					continue;
				}
			}

			$threshold = (float)$level['amount_threshold'];

			if ($threshold > 0 && $amount <= $threshold) {
				add_approval_action(
					$draft_id, 'approve', 0, (int)$level['level'],
					sprintf(_('Auto-approved: amount %.2f within threshold %.2f'), $amount, $threshold)
				);
			} else {
				$all_auto = false;
				break;
			}
		}

		return $all_auto;
	}

	/**
	 * Tell the approver why an executor refuses to post. Call it just before the executor returns false.
	 *
	 * @param string $message Message for the approver
	 */
	public static function explainRefusal($message)
	{
		self::$execution_refusal = $message;
	}

	/**
	 * Reason that the last executor gave for its refusal, also when a page called it directly.
	 *
	 * @return string Empty when none was given
	 */
	public static function refusalReason()
	{
		return self::$execution_refusal;
	}

	/**
	 * Execute an approved draft by calling the registered executor callback.
	 *
	 * @param int $draft_id Draft ID
	 * @return bool         True on success
	 */
	private function executeApprovedDraft($draft_id)
	{
		$this->last_execution_error = '';
		$this->last_execution_notice = '';
		$draft = get_approval_draft($draft_id);

		if (!$draft)
			return false;

		$trans_type = (int)$draft['trans_type'];
		$config = self::getTypeConfig($trans_type);

		if (!$config || !$config['executor'])
			return false;

		$decode_ok = false;
		$draft_data = $this->decodeDraftData($draft['draft_data'], $decode_ok);
		if (!$decode_ok || $draft_data === null)
			return false;

		// DIM-APR-001: restore the verified classification snapshot before any executor writes. A
		// changed, closed, stale or tampered source refuses the whole execution transaction; a legacy
		// payload records its visible compatibility outcome and keeps the existing source behavior.
		$classification = approval_dimension_snapshot_execution($draft, $draft_data);
		if (!$classification['ok']) {
			$this->last_execution_error = approval_dimension_snapshot_refusal_text($classification, 'execution');
			$this->last_classification_state = $classification['state'];
			return false;
		}
		$draft_data = $classification['data'];
		$this->last_classification_state = $classification['state'];
		$this->last_execution_notice = $classification['notice'];

		// Release the reserved number so the executor can use it
		release_reserved_trans_number($trans_type, $draft['reserved_trans_no']);

		// Call the registered executor
		$executor = $config['executor'];
		$result = false;
		self::$execution_refusal = '';

		if (is_callable($executor)) {
			$result = call_user_func(
				$executor,
				$draft_data,
				(int)$draft['reserved_trans_no'],
				$draft_id
			);
		}

		if ($result !== false) {
			// PDO insert identities are canonical numeric strings. Preserve the
			// actual writer identity; true-only legacy executors use the reservation.
			$posted_trans_no = (is_int($result) || (is_string($result)
				&& (string)(int)$result === $result && (int)$result > 0))
				? (int)$result : (int)$draft['reserved_trans_no'];
			update_approval_draft_trans_no($draft_id, $posted_trans_no);

			// A versioned execution retains one immutable audit receipt in the same transaction.
			// Without it the posting and the approval action are rolled back together.
			if ($classification['state'] === 'versioned') {
				$receipt = approval_dimension_snapshot_receipt($classification['validation'], $posted_trans_no);
				if (add_approval_action($draft_id, 'snapshot', null, (int)$draft['current_level'],
					$receipt) === false) {
					$this->last_execution_error = _('The classification snapshot audit receipt could not be recorded. No transaction was posted.');
					return false;
				}
			}
		}

		if ($result === false)
			$this->last_execution_error = self::$execution_refusal;

		return $result !== false;
	}

	/**
	 * Invoke a registered business-state lifecycle handler for one draft.
	 *
	 * @param string $config_key Config key containing the callable name
	 * @param array  $draft      Approval draft row
	 * @param string $comments   Optional comments passed to the handler
	 * @return mixed
	 */
	private function invokeDraftLifecycleHandler($config_key, $draft, $comments = '')
	{
		$trans_type = isset($draft['trans_type']) ? (int)$draft['trans_type'] : 0;
		$config = self::getTypeConfig($trans_type);

		if (!$config || empty($config[$config_key]) || !is_callable($config[$config_key]))
			return false;

		$draft_data = array();
		if (!empty($draft['draft_data'])) {
			$decode_ok = false;
			$draft_data = $this->decodeDraftData(
				$draft['draft_data'],
				$decode_ok
			);
		}

		if (!is_array($draft_data))
			$draft_data = array();

		return call_user_func(
			$config[$config_key],
			$draft_data,
			isset($draft['id']) ? (int)$draft['id'] : 0,
			$comments
		);
	}

    /**
     * Acquire opted-in family locks before a selected draft can invert their order.
     * The caller's unlocked probe selects a registration only. Each action then
     * locks the current draft and rejects type drift; validators own authority.
     * Missing, failed or throwing lockers fail closed in the caller transaction.
     */
    private function lockRegisteredActionFamily($probe)
    {
        if (!$probe) return false;
        $config = self::getTypeConfig((int)$probe['trans_type']);
        if ($config && !empty($config['action_locker'])) {
            if (empty($GLOBALS['transaction_level'])) return false;
            if (!is_callable($config['action_locker'])) return false;
            try {
                if (call_user_func($config['action_locker'], $probe,
                    array('user_id'=>$this->user_id, 'role_id'=>$this->role_id)) !== true) return false;
            } catch (Exception $exception) { return false;
            } catch (Throwable $exception) { return false; }
        }
        return true;
    }

    /** Verify opted-in actions after all core writes, before relinquishing SQL ownership. */
    private function validateRegisteredCompletion($outcome, $draft, $comments)
    {
        $config = self::getTypeConfig((int)$draft['trans_type']);
        if (!$config || empty($config['action_completion_validator'])) return true;
        if (!is_callable($config['action_completion_validator'])) return false;
        try {
            return call_user_func($config['action_completion_validator'], $outcome, $draft,
                array('user_id'=>$this->user_id, 'role_id'=>$this->role_id), $comments) === true;
        } catch (Exception $exception) { return false;
        } catch (Throwable $exception) { return false; }
    }

    /** Validate only opted-in transaction types using the real service identity and decoded data. */
    private function validateRegisteredAction($action, $trans_type, $data, $draft=null, $comments='')
    {
        $config=self::getTypeConfig((int)$trans_type);
        if (!$config || empty($config['action_validator'])) return true;
        if (!is_callable($config['action_validator'])) return false;
        if ($data===null && is_array($draft)) {
            $ok=false;$data=$this->decodeDraftData($draft['draft_data'],$ok);
            if (!$ok) return false;
        }
        return call_user_func($config['action_validator'],$action,$data,$draft,
            array('user_id'=>$this->user_id,'role_id'=>$this->role_id),$comments)===true;
    }
}

/**
 * Check if a security area is granted to the current user.
 *
 * @param string $area_code Security area constant name (e.g., 'SA_APPROVALDIRECT')
 * @return bool
 */
function check_security_area($area_code)
{
	global $security_areas;

	if (!isset($security_areas[$area_code]))
		return false;

	return $_SESSION['wa_current_user']->can_access($area_code);
}
