<?php
use Notrinos\Core\Audit\ArchivedBusinessRow;
use Notrinos\Payroll\RunHistory;
use Notrinos\Security\AreaCode;
/**
 * Official NotrinosERP 1.1.0 to 1.2.0 release upgrade, one company per run from the Software Upgrade screen.
 *
 * It carries every database change made after the 1.1.0 release, so an upgraded company has the schema and seed rows
 * of a fresh 1.2.0 install with Payroll-Pro active (tests/php/test_release_1_2_0_upgrade_mariadb.php compares the two):
 *  - every text table and column moves to utf8mb4 with the company collation (includes/db/database_charset.inc);
 *  - upgrade_1_2_0.sql adds the 23 new tables, three columns and one index and changes ten column definitions;
 *  - the payroll host-adapter digest that the 1.1.0 fresh install stored with two characters missing is corrected;
 *  - the foreign keys of sql/install_constraints.php that the company lacks are added, the core ledger keys (decision
 *    D-16) among them, after a check that no row lacks its parent;
 *  - roles that can edit security roles get the areas and sections a fresh install gives the System Administrator;
 *  - CRM contracts of existing customers are copied into Sales Agreements of type Contract (decision D-17).
 *  - existing companies keep their Payroll-Pro schema and enter the release with the package active (decision D-07).
 *  - historical Talent receipts and retired stock material and overtime budget records move to the signed audit chain.
 *
 * Release packaging: ship this file and upgrade_1_2_0.sql in sql/ with no other upgrade_*.php there, and set
 * $db_version and $src_version in version.php and version_id in sql/en_US-new.sql and sql/en_US-demo.sql to 1.2.0.
 * A company still on 1.0 upgrades to 1.1.0 with the 1.1.0 release first.
 */
class fa_patch_release_1_2_0 extends fa_patch
{
    private const TALENT_RECEIPT_FIELDS = array('export_audit_id', 'company_id', 'actor_user_id', 'scope_code',
        'subject_reference_sha256', 'format_code', 'row_count', 'export_sha256', 'created_at');
    private const RUN_HISTORY = [
        'hrm_pay_core_009_lease_events' => 'lease',
        'hrm_pay_core_009_attempts' => 'attempt',
        'hrm_pay_core_009_checkpoints' => 'checkpoint',
        'hrm_pay_core_009_transitions' => 'transition',
        'hrm_pay_core_009_quarantine' => 'quarantine',
        'hrm_pay_core_009_recovery_evidence' => 'recovery',
    ];
    private const RETIRED_BUSINESS_TABLES = [
        'hrm_pay_core_009_lease_events' => [
            'lease_event_id', 'run_id', 'event_kind', 'worker_sha256',
            'lease_token_sha256', 'acquired_at', 'expires_at', 'lease_event_sha256',
            'created_by', 'created_at',
        ],
        'hrm_pay_core_009_attempts' => [
            'attempt_id', 'run_id', 'run_item_id', 'attempt_no',
            'command_key', 'worker_sha256', 'predecessor_state_sha256', 'outcome',
            'result_sha256', 'error_code', 'evidence_sha256', 'attempt_sha256',
            'executed_by', 'created_at',
        ],
        'hrm_pay_core_009_checkpoints' => [
            'checkpoint_id', 'run_id', 'checkpoint_no', 'completed_items',
            'failed_items', 'quarantined_items', 'item_set_sha256', 'state_sha256',
            'evidence_sha256', 'checkpoint_sha256', 'created_by', 'created_at',
        ],
        'hrm_pay_core_009_transitions' => [
            'transition_id', 'run_id', 'from_state', 'to_state',
            'expected_version', 'resulting_version', 'command_key', 'predecessor_state_sha256',
            'resulting_state_sha256', 'transition_sha256', 'actor_id', 'created_at',
        ],
        'hrm_pay_core_009_quarantine' => [
            'quarantine_id', 'run_id', 'run_item_id', 'attempt_sha256',
            'reason_code', 'evidence_sha256', 'quarantine_sha256', 'quarantined_by',
            'created_at',
        ],
        'hrm_pay_core_009_recovery_evidence' => [
            'recovery_evidence_id', 'run_id', 'action_token', 'predecessor_state_sha256',
            'evidence_sha256', 'recovery_sha256', 'executed_by', 'created_at',
        ],
        'hrm_pay_ai_001_reviews' => ['ai_review_id', 'company_id', 'ai_output_id', 'reviewer_user_id',
            'disposition_code', 'reason_sha256', 'false_positive', 'appeal_requested', 'review_sha256',
            'reviewed_at', 'created_at'],
        'hrm_comp_legacy_projection_receipts' => ['projection_receipt_id', 'award_receipt_id', 'employee_id',
            'basic_element_id', 'employee_salary_id', 'effective_date', 'amount', 'source_sha256',
            'projection_sha256', 'created_by', 'created_at'],
        'hrm_anl_001_drilldown_authorizations' => ['drilldown_authorization_id', 'company_id',
            'query_audit_id', 'metric_definition_id', 'purpose_code', 'field_scope_sha256',
            'object_scope_sha256', 'reviewer_user_id', 'approver_user_id', 'decision_code', 'expires_at',
            'authorization_sha256', 'authorized_at', 'created_at'],
        'hrm_payroll_legacy_period_mapping_reviews' => ['mapping_review_id', 'legacy_period_id',
            'source_period_sha256', 'review_status', 'ambiguity_codes', 'calendar_resolution',
            'group_resolution', 'legal_entity_resolution', 'currency_resolution', 'reviewed_by',
            'reviewed_at', 'review_sha256', 'created_at'],
        // Children precede parents to keep the source relationships intact until the archive is verified.
        'hrm_payroll_relationship_migration_receipts' => ['relationship_receipt_id', 'relationship_plan_id',
            'relationship_approval_id', 'payroll_relationship_id', 'relationship_member_id', 'enrollment_id',
            'receipt_sha256', 'executor_id', 'executed_at'],
        'hrm_payroll_relationship_migration_approvals' => ['relationship_approval_id', 'relationship_plan_id',
            'relationship_plan_sha256', 'evidence_sha256', 'approval_sha256', 'checker_id', 'approved_at'],
        'hrm_payroll_relationship_migration_plans' => ['relationship_plan_id', 'worker_id', 'employment_id',
            'assignment_id', 'legal_entity_id', 'group_version_id', 'effective_from', 'effective_to',
            'source_identity_sha256', 'relationship_plan_sha256', 'maker_id', 'created_at'],
        'hrm_time_overtime_payroll_mappings' => ['mapping_id', 'legal_entity_id', 'qualification_category',
            'effective_from', 'effective_to', 'element_version_id', 'input_definition_id', 'unit_token',
            'predecessor_mapping_id', 'mapping_sha256', 'created_by', 'created_at'],
        'hrm_time_overtime_payroll_receipts' => ['receipt_id', 'qualification_id', 'mapping_id',
            'payroll_period_id', 'calendar_period_id', 'payroll_relationship_id', 'assignment_id',
            'approved_input_id', 'approved_input_sha256', 'adapter_version', 'command_key',
            'receipt_sha256', 'executed_by', 'created_at'],
        'hrm_time_overtime_qualifications' => ['qualification_id', 'policy_id', 'policy_sha256',
            'approval_id', 'reviewed_entry_id', 'worker_id', 'employment_id', 'assignment_id',
            'legal_entity_id', 'payroll_relationship_id', 'request_receipt_id', 'work_date',
            'source_minutes', 'daily_approved_minutes', 'weekly_approved_minutes', 'scheduled_minutes',
            'is_weekend', 'is_holiday', 'is_rest_day', 'day_context_sha256', 'qualified_minutes',
            'qualification_status', 'qualification_category', 'reason_token', 'input_sha256',
            'predecessor_qualification_id', 'qualification_sha256', 'qualified_by', 'created_at'],
        'hrm_time_payroll_input_mappings' => ['mapping_id', 'legal_entity_id', 'allocation_category',
            'effective_from', 'effective_to', 'element_version_id', 'input_definition_id', 'unit_token',
            'predecessor_mapping_id', 'mapping_sha256', 'created_by', 'created_at'],
        'hrm_time_payroll_input_receipts' => ['receipt_id', 'approval_id', 'allocation_id', 'mapping_id',
            'payroll_period_id', 'calendar_period_id', 'payroll_relationship_id', 'assignment_id',
            'approved_input_id', 'approved_input_sha256', 'adapter_version', 'command_key',
            'receipt_sha256', 'executed_by', 'created_at'],
        'overtime_budget' => ['budget_id', 'fiscal_year', 'month', 'budget_hours', 'budget_amount'],
        'stock_material' => ['id', 'name', 'description', 'inactive'],
    ];
    private const LEGACY_SCOPE_MAPPING = [
        'hrm_pay_core_009_lease_events' => [['hrm_pay_core_009_runs', 'run_id']],
        'hrm_pay_core_009_attempts' => [['hrm_pay_core_009_runs', 'run_id']],
        'hrm_pay_core_009_checkpoints' => [['hrm_pay_core_009_runs', 'run_id']],
        'hrm_pay_core_009_transitions' => [['hrm_pay_core_009_runs', 'run_id']],
        'hrm_pay_core_009_quarantine' => [['hrm_pay_core_009_runs', 'run_id']],
        'hrm_pay_core_009_recovery_evidence' => [['hrm_pay_core_009_runs', 'run_id']],
        'hrm_comp_legacy_projection_receipts' => [['hrm_comp_award_receipts', 'award_receipt_id'],
            ['hrm_comp_award_commands', 'award_command_id']],
        'hrm_payroll_relationship_migration_receipts' => [['hrm_payroll_relationship_migration_plans', 'relationship_plan_id']],
        'hrm_payroll_relationship_migration_approvals' => [['hrm_payroll_relationship_migration_plans', 'relationship_plan_id']],
        'hrm_time_payroll_input_receipts' => [['hrm_time_payroll_input_mappings', 'mapping_id']],
        'hrm_time_overtime_payroll_receipts' => [['hrm_time_overtime_payroll_mappings', 'mapping_id']],
    ];
    public $previous = '1.1.0';
    public $version = '1.2.0';
    public $description = 'Upgrade official NotrinosERP 1.1.0 to 1.2.0.';
    public $sql = 'upgrade_1_2_0.sql';
    public $max_upgrade_time = 1800;
    private $upgrade_lock = null;
    private $schema_started = false;
    private $missing_constraints = array();
    private $new_tables = array();
    private $renamed_payroll_tables = array();

    /**
     * Areas a fresh install has given the System Administrator since 1.1.0. None is marked "no automatic role grant"
     * in includes/access_levels.inc.
     *
     * @return string[] Security area names.
     */
    function administrator_area_names()
    {
        return array(
            'SA_APPROVALRULES', 'SA_APPROVALBATCH', 'SA_APPROVALDASHBOARD', 'SA_APPROVALINQUIRY', 'SA_SALESPRICELIST', 'SA_SALESQUOTETPL',
            'SA_SALESAGREEMENT', 'SA_SALESDISCOUNT', 'SA_SALESCOMMISSION', 'SA_SALESRETURN', 'SA_SALESDASHBOARD', 'SA_SALESREPORT',
            'SA_MULTIFISCALYEARS', 'SA_GLCLOSE', 'SA_ACCRUALS', 'SA_EMPLOYEE', 'SA_DEPARTMENT', 'SA_LEAVETYPE',
            'SA_POSITION', 'SA_PAYGRADE', 'SA_OVERTIME', 'SA_JOBCLASS', 'SA_PAYELEMENT', 'SA_PAYELEMENTALLOC',
            'SA_SALARYSTRUCTURE', 'SA_LEAVEPOLICY', 'SA_HOLIDAY', 'SA_WORKSHIFT', 'SA_WORKINGDAYS', 'SA_LOANTYPE',
            'SA_TAXBRACKET', 'SA_STATUTORY', 'SA_DEDUCTIONCODE', 'SA_DOCTYPE', 'SA_HRSETTINGS', 'SA_ATTDEDUCTRULE',
            'SA_EOSCALC', 'SA_IMPORTEMP', 'SA_IMPORTATT', 'SA_WORKLOCATION', 'SA_ESTABLISHMENT', 'SA_JOB',
            'SA_ATTENDANCE', 'SA_PAYSLIP', 'SA_EMPLOYEEPAYMENT', 'SA_LEAVEREQUEST', 'SA_LEAVEAPPROVE', 'SA_OVERTIMEREQUEST',
            'SA_OVERTIMEAPPROVE', 'SA_PAYROLL', 'SA_PAYROLLAPPROVE', 'SA_PAYMENTBATCH', 'SA_LOAN', 'SA_EMPTRANSFER',
            'SA_SALARYREVISION', 'SA_EMPSEPARATION', 'SA_VOIDPAYSLIP', 'SA_EMPLOYEETRANSVIEW', 'SA_EMPLOYEEREP', 'SA_ATTINQUIRY',
            'SA_LEAVEINQUIRY', 'SA_PAYSLIPINQUIRY', 'SA_PAYROLLSUMMARY', 'SA_EMPHISTORY', 'SA_LOANREPORT', 'SA_DEPTCOST',
            'SA_HRMREPORTS', 'SA_CRM_SETTINGS', 'SA_CRM_TEAM', 'SA_CRM_LEAD', 'SA_CRM_OPPORTUNITY', 'SA_CRM_ACTIVITY',
            'SA_CRM_CAMPAIGN', 'SA_CRM_CONTRACT', 'SA_CRM_APPOINTMENT', 'SA_CRM_PIPELINE', 'SA_CRM_REPORT'
        );
    }

    /**
     * Sections a fresh install has given the System Administrator since 1.1.0.
     *
     * @return int[] Security section codes.
     */
    function administrator_section_codes()
    {
        return array(SS_ASSETS_C, SS_HRM_C, SS_HRM, SS_HRM_A, SS_CRM_C, SS_CRM, SS_CRM_A);
    }

    /**
     * Agreement status for each CRM contract status.
     *
     * @return array CRM contract status => sales agreement status.
     */
    function contract_status_map()
    {
        return array('draft' => 'draft', 'active' => 'active', 'signed' => 'confirmed', 'expired' => 'expired',
            'cancelled' => 'cancelled', 'renewed' => 'expired');
    }

    /**
     * Physical name of a company table, quoted.
     *
     * @param string $name Table name without prefix.
     * @return string
     */
    function physical_name($name)
    {
        return '`'.str_replace('`', '``', $this->companies[$this->cur_company]['tbpref'].$name).'`';
    }

    /**
     * One scalar result; a failed query is never read as an empty result.
     *
     * @param string $sql Statement.
     * @return mixed|false
     */
    function scalar($sql)
    {
        $result = db_query($sql);
        if (!$result || !($row = db_fetch_row($result)))
            return false;
        return $row[0];
    }

    /**
     * Text of the release SQL, next to this file.
     *
     * @return string|false
     */
    function release_sql()
    {
        $sql = @file_get_contents(__DIR__.'/'.$this->sql);
        return is_string($sql) ? str_replace("\r\n", "\n", $sql) : false;
    }

    /**
     * Columns of one company table.
     *
     * @param string $table Table name without prefix.
     * @return array|false Column name => SHOW COLUMNS row, or false when the table is missing.
     */
    function table_columns($table)
    {
        $result = db_query('SHOW COLUMNS FROM '.$this->physical_name($table));
        if (!$result)
            return false;
        $columns = array();
        while ($row = db_fetch_assoc($result))
            $columns[$row['Field']] = $row;
        return $columns;
    }

    /**
     * Check that the company has the 1.1.0 shape this release changes: none of the new tables, columns or keys, and
     * every table and column it alters.
     *
     * @param string $sql Release SQL.
     * @return bool
     */
    function verify_starting_schema($sql)
    {
        $receipt_columns = $this->table_columns('hrm_tal_001_export_audit');
        if ($receipt_columns === false || count($receipt_columns) !== count(self::TALENT_RECEIPT_FIELDS)
            || array_diff(self::TALENT_RECEIPT_FIELDS, array_keys($receipt_columns)))
            return $this->log_error('The legacy Talent export receipt table does not have its 1.1.0 fields.');
        $earlier_retirements = [];
        foreach (self::RETIRED_BUSINESS_TABLES as $table => $fields) {
            $columns = $this->table_columns($table);
            if ($columns === false || array_keys($columns) !== $fields || $columns[$fields[0]]['Key'] !== 'PRI')
                return $this->log_error('The retired company table '.$table.' does not have its 1.1.0 fields.');
            $physical = $this->companies[$this->cur_company]['tbpref'].$table;
            $earlier = !$earlier_retirements ? '' : ' AND NOT (TABLE_SCHEMA=DATABASE() AND TABLE_NAME IN ('
                .implode(', ', $earlier_retirements).'))';
            $foreignKeys = $this->scalar('SELECT COUNT(*) FROM information_schema.KEY_COLUMN_USAGE'
                .' WHERE REFERENCED_TABLE_SCHEMA=DATABASE() AND REFERENCED_TABLE_NAME='.db_escape($physical).$earlier);
            $viewPattern = '(^|[^a-zA-Z0-9_])'.preg_quote($physical).'([^a-zA-Z0-9_]|$)';
            $views = $this->scalar('SELECT COUNT(*) FROM information_schema.VIEWS'
                .' WHERE TABLE_SCHEMA=DATABASE() AND VIEW_DEFINITION REGEXP '.db_escape($viewPattern));
            if ($foreignKeys === false || (int)$foreignKeys !== 0 || $views === false || (int)$views !== 0)
                return $this->log_error('Dependent foreign keys and views must be reviewed before retiring '.$table.'.');
            $earlier_retirements[] = db_escape($physical);
        }
        preg_match_all('/^CREATE TABLE `0_(\w+)`/m', $sql, $created);
        $this->new_tables = $created[1];
        foreach ($this->new_tables as $table) {
            if ((int)$this->scalar('SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE() AND TABLE_NAME='
                .db_escape($this->companies[$this->cur_company]['tbpref'].$table)) !== 0)
                return $this->log_error('The 1.2.0 table '.$table.' already exists. An interrupted upgrade is recovered from its security backup.');
        }
        preg_match_all('/^ALTER TABLE `0_(\w+)` (.*);$/m', $sql, $alters, PREG_SET_ORDER);
        foreach ($alters as $alter) {
            $columns = $this->table_columns($alter[1]);
            if ($columns === false)
                return $this->log_error('The 1.1.0 table '.$alter[1].' is missing.');
            preg_match_all('/\b(ADD COLUMN|MODIFY COLUMN|DROP KEY|ADD (?:UNIQUE )?KEY) `(\w+)`/', $alter[2], $changes, PREG_SET_ORDER);
            foreach ($changes as $change) {
                if (substr($change[1], -3) === 'KEY') {
                    $present = (int)$this->scalar('SELECT COUNT(*) FROM information_schema.STATISTICS WHERE TABLE_SCHEMA=DATABASE() AND TABLE_NAME='
                        .db_escape($this->companies[$this->cur_company]['tbpref'].$alter[1]).' AND INDEX_NAME='.db_escape($change[2])) !== 0;
                    if ($change[1] === 'DROP KEY' && !$present)
                        return $this->log_error('The 1.1.0 index '.$alter[1].'.'.$change[2].' is missing.');
                    if ($change[1] !== 'DROP KEY' && $present)
                        return $this->log_error('The 1.2.0 index '.$alter[1].'.'.$change[2].' already exists.');
                }
                elseif (($change[1] === 'ADD COLUMN') === isset($columns[$change[2]]))
                    return $this->log_error('The column '.$alter[1].'.'.$change[2].' does not have its 1.1.0 state.');
            }
        }
        return true;
    }

    /**
     * Check the rows whose column types change: bank account links must be numbers that fit smallint, customer and
     * supplier links must fit a signed int.
     *
     * @return bool
     */
    function verify_converted_values()
    {
        $checks = array(
            'bank_trans' => "`bank_act` NOT REGEXP '^[0-9]{1,5}$' OR CAST(`bank_act` AS UNSIGNED) > 32767",
            'debtor_trans' => '`debtor_no` > 2147483647',
            'supp_trans' => '`supplier_id` > 2147483647',
        );
        foreach ($checks as $table => $condition) {
            $count = $this->scalar('SELECT COUNT(*) FROM '.$this->physical_name($table).' WHERE '.$condition);
            if ($count === false)
                return $this->log_error('Cannot check the rows of '.$table.'.');
            if ((int)$count > 0)
                return $this->log_error(sprintf('%d rows of %s have a value that the 1.2.0 column type cannot hold. Correct them, then upgrade again.', $count, $table));
        }
        return true;
    }

    /**
     * Find the installer foreign keys the company lacks and check that each can be added: every non-null child value
     * has its parent row. Nothing changes here; the keys are added after the security backup.
     *
     * @return bool
     */
    function plan_missing_constraints()
    {
        global $path_to_root;
        $this->missing_constraints = array();
        $connection = $this->companies[$this->cur_company];
        $queries = db_get_import_constraint_queries($path_to_root.'/sql/en_US-new.sql', $connection, true);
        if (!$queries)
            return $this->log_error('sql/install_constraints.php is missing or lists no foreign key.');
        $orphans = array();
        foreach ($queries as $query) {
            if (!preg_match('/^ALTER TABLE `(\w+)` ADD CONSTRAINT `(\w+)` FOREIGN KEY \(`(\w+)`\) REFERENCES `(\w+)` \(`(\w+)`\)/',
                $query[0], $key))
                return $this->log_error('An installer foreign key cannot be read: '.$query[0]);
            list(, $child, $name, $column, $parent, $parent_column) = $key;
            $owner = $this->scalar('SELECT COALESCE(MAX(TABLE_NAME), \'\') FROM information_schema.TABLE_CONSTRAINTS WHERE TABLE_SCHEMA=DATABASE()'
                ." AND CONSTRAINT_TYPE='FOREIGN KEY' AND CONSTRAINT_NAME=".db_escape($name));
            if ($owner === false)
                return $this->log_error('Cannot read the foreign keys of the company database.');
            if ($owner === $child)
                continue;
            if ($owner !== '') {
                // Like the installer: another company of this database holds the name.
                $this->log_error('The foreign key name '.$name.' is used by '.$owner.'; '.$child.' keeps no such key.', 'Notice');
                continue;
            }
            $count = $this->scalar('SELECT COUNT(*) FROM `'.$child.'` c WHERE c.`'.$column.'` IS NOT NULL AND NOT EXISTS'
                .' (SELECT 1 FROM `'.$parent.'` p WHERE p.`'.$parent_column.'` = c.`'.$column.'`)');
            if ($count === false)
                return $this->log_error('Cannot check '.$child.'.'.$column.' against '.$parent.'.');
            if ((int)$count > 0)
                $orphans[] = sprintf('%s.%s: %d rows without a %s row', $child, $column, $count, $parent);
            $this->missing_constraints[] = $query[0];
        }
        if ($orphans)
            return $this->log_error('Rows point to records that do not exist, so their foreign keys cannot be added: '
                .implode('; ', $orphans).'. Correct or remove these rows, then upgrade again.');
        return true;
    }

    /**
     * Verify the package and the starting database before any change; take the company upgrade lock.
     *
     * @return bool
     */
    function prepare()
    {
        global $db_version;
        if ($db_version !== $this->version)
            return $this->log_error('Install the complete 1.2.0 source package before upgrading.');
        foreach (glob(__DIR__.'/upgrade_*.php') as $candidate) {
            if (basename($candidate) !== 'upgrade_1_2_0.php')
                return $this->log_error('This release cannot run beside another upgrade installer: '.basename($candidate));
        }
        $sql = $this->release_sql();
        if ($sql === false)
            return $this->log_error('The release SQL upgrade_1_2_0.sql is missing.');
        $database = $this->scalar('SELECT DATABASE()');
        if ($database === false)
            return $this->log_error('Cannot determine the company database.');
        $this->upgrade_lock = 'nerp-release-'.substr(hash('sha256', $database.'|'.$this->companies[$this->cur_company]['tbpref']), 0, 40);
        if ((string)$this->scalar('SELECT GET_LOCK('.db_escape($this->upgrade_lock).',0)') !== '1') {
            $this->upgrade_lock = null;
            return $this->log_error('Another upgrade owns this company database.');
        }
        if (!$this->verify_starting_schema($sql) || !$this->verify_converted_values() || !$this->plan_missing_constraints())
            return false;
        $this->log_error(sprintf('Verified the 1.1.0 schema; %d foreign keys to add.', count($this->missing_constraints)), 'Info');
        return true;
    }

    /**
     * Restore domain identifiers that the 1.1.0 installer expanded inside PAY-CORE-010 and TT80 names.
     * Every rename operates on existing rows in place under the release lock and its security backup.
     * Reject mixed source/destination tables before changing any name.
     */
    function repair_payroll_identifiers()
    {
        $prefix = $this->companies[$this->cur_company]['tbpref'];
        $legacy = \Notrinos\Payroll\PayrollPro::hasLegacyPrefixTables($prefix);
        if ($legacy === null) return $this->log_error('Cannot inspect the historical payroll table names.');
        if (!$legacy) return true;
        $legacyName = static fn($name) => str_replace('0_', $prefix, $name);
        $canonicalName = static fn($name) => db_import_company_prefix($name, $prefix);
        $quote = static fn($name) => '`'.str_replace('`', '``', $name).'`';
        $physical = db_query('SELECT TABLE_NAME FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()');
        if (!$physical) return $this->log_error('Cannot inspect the installed payroll table names.');
        $tables = array();
        while ($row = db_fetch_row($physical)) $tables[$row[0]] = true;

        // Read definitions from the full runtime distribution, also when the upgrade runs from a private backup root.
        $package = \Notrinos\Payroll\PayrollPro::schemaFile();
        $schema = is_readable($package) ? file_get_contents($package) : false;
        if (!$schema) return $this->log_error('The Payroll-Pro schema is required to repair the earlier company prefix.');
        preg_match_all('/^CREATE TABLE(?: IF NOT EXISTS)? `(0_hrm_pay_(?:core_010_\w+|fil_001_tt80_\w+|glb_001_native_executions))` \((.*?)^\) ENGINE/ms',
            $schema, $definitions, PREG_SET_ORDER);
        if (count($definitions) !== 13) return $this->log_error('Cannot verify the payroll identifier repair definitions.');
        $renames = $changes = $triggers = $protected = array();
        foreach ($definitions as $definition) {
            list(, $name, $body) = $definition;
            $old = $legacyName($name);
            $new = $canonicalName($name);
            if (!isset($tables[$old]) || ($old !== $new && isset($tables[$new])))
                return $this->log_error('Payroll identifier repair requires a single complete source for '.$new.'.');
            if ($old !== $new) $renames[$old] = $new;
            preg_match_all('/^\s*`(\w+)`/m', $body, $columns);
            preg_match_all('/^\s*(?:UNIQUE )?KEY `(\w+)`/m', $body, $indexes);
            $alter = array();
            foreach (array('COLUMN'=>$columns[1], 'INDEX'=>$indexes[1]) as $kind=>$names) {
                foreach ($names as $identifier) {
                    $previous = $legacyName($identifier);
                    if ($previous !== $identifier)
                        $alter[] = 'RENAME '.$kind.' '.$quote($previous).' TO '.$quote($identifier);
                }
            }
            if ($alter) $changes[] = 'ALTER TABLE '.$quote($new).' '.implode(', ', $alter);
        }
        preg_match_all('/^CREATE TRIGGER `(0_\w+)` BEFORE (UPDATE|DELETE) ON `(0_\w+)` FOR EACH ROW (SIGNAL [^;\r\n]+);$/m',
            str_replace("\r\n", "\n", $schema), $definitions, PREG_SET_ORDER);
        foreach ($definitions as $definition) {
            list($sql, $name, $event, $table, $body) = $definition;
            if (!isset($renames[$legacyName($table)])) continue;
            $protected[$legacyName($table)][$event] = true;
            $old = $legacyName($name);
            $new = $canonicalName($name);
            $guard = $old === $new ? $prefix.'payroll_guard_'.substr(hash('sha256', $new), 0, 16) : $new;
            // Install the immutable guard before removing the old one, including when only its message changed.
            $triggers[] = 'CREATE TRIGGER '.$quote($guard).' BEFORE '.$event.' ON '.$quote($canonicalName($table)).' FOR EACH ROW '.$body;
            $triggers[] = 'DROP TRIGGER '.$quote($old);
            if ($guard !== $new) {
                $triggers[] = rtrim($canonicalName($sql), ';');
                $triggers[] = 'DROP TRIGGER '.$quote($guard);
            }
        }
        foreach ($renames as $old => $new) {
            if (!isset($protected[$old]['UPDATE'], $protected[$old]['DELETE']))
                return $this->log_error('Both immutable payroll history guards are required for '.$new.'.');
        }
        $names = array();
        foreach ($renames as $old=>$new) $names[] = $quote($old).' TO '.$quote($new);
        if (!db_query('RENAME TABLE '.implode(', ', $names))) return $this->log_error('Could not rename the payroll history tables.');
        $this->renamed_payroll_tables = $renames;
        foreach (array_merge($changes, $triggers) as $statement) {
            if (!db_query($statement)) return $this->log_error('Could not restore a payroll schema identifier. The security backup is required.');
        }
        return true;
    }

    /**
     * After the security backup: text collation, release SQL, then the missing foreign keys with checks on.
     *
     * @param int $company Company index.
     * @param bool $force Ignored; the import is always strict.
     * @return bool
     */
    function sql_install($company, $force = false)
    {
        global $path_to_root;
        if (!$this->backup_created || !$this->backup)
            return $this->log_error('The 1.2.0 schema changes need a completed security backup.');
        $this->schema_started = true;
        if (!$this->repair_payroll_identifiers()) return false;
        if (!function_exists('db_convert_tables_to_utf8mb4'))
            require_once($path_to_root.'/includes/db/database_charset.inc');
        list($converted, $failed) = db_convert_tables_to_utf8mb4($this->companies[$company]['tbpref']);
        if ($failed)
            return $this->log_error('Text conversion to utf8mb4 failed for: '.implode(', ', array_keys($failed)));
        $this->log_error(sprintf('Converted %d tables to utf8mb4.', $converted), 'Info');

        $result = db_import(__DIR__.'/'.$this->sql, $this->companies[$company], false, true, false, true);
        if ($result !== true) {
            foreach ((array)$result as $error)
                $this->log_error(is_array($error) ? $error[1].':'.$error[0] : (string)$error);
            return false;
        }
        if (!$this->correct_host_adapter_digest())
            return false;
        $mariadb = stripos((string)$this->scalar('SELECT VERSION()'), 'MariaDB') !== false;
        if (!db_query('SET foreign_key_checks=1'))
            return $this->log_error('Cannot turn on foreign key checks.');
        foreach ($this->missing_constraints as $statement) {
            // With checks on, the server verifies the rows again; COPY keeps the RESTRICT rules on MariaDB.
            if (!db_query($statement.($mariadb ? ', ALGORITHM=COPY' : '')))
                return $this->log_error('A foreign key could not be added: '.$statement);
        }
        // Stop an older worker from adding a legacy receipt between the copy and table retirement.
        if (!db_query('CREATE TRIGGER '.$this->physical_name('talent_export_receipts_frozen')
            .' BEFORE INSERT ON '.$this->physical_name('hrm_tal_001_export_audit')
            ." FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Talent export receipts are being archived'"))
            return $this->log_error('The legacy Talent export receipts could not be frozen for archiving.');
        foreach (array_keys(self::RETIRED_BUSINESS_TABLES) as $table) {
            foreach (['INSERT', 'UPDATE', 'DELETE'] as $operation) {
                $trigger = 'archive_'.substr(hash('sha256', $table), 0, 16).'_'.strtolower($operation);
                if (!db_query('CREATE TRIGGER '.$this->physical_name($trigger)
                    .' BEFORE '.$operation.' ON '.$this->physical_name($table)
                    ." FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Legacy business rows are being archived'"))
                    return $this->log_error('The retired company table '.$table.' could not be frozen.');
            }
        }
        return true;
    }

    /**
     * Correct the payroll host-adapter digest that the 1.1.0 fresh install stored with two characters missing (the
     * 1.1.0 upgrade stored the full one). The row is protected by its update trigger, so the trigger is dropped for
     * this one statement and created again with the same body, as sql/payroll_pro.sql defines it.
     *
     * @return bool
     */
    function correct_host_adapter_digest()
    {
        $table = $this->physical_name('pay_ctry_host_adapters');
        $where = " WHERE adapter_code='balances.ledger.v1' AND adapter_version='1.0'"
            ." AND adapter_sha256='1fbe7da8a06802d7bd5bceaf12640549d910ec78d3d9d106eb9d4f462c0eef'";
        $count = $this->scalar('SELECT COUNT(*) FROM '.$table.$where);
        if ($count === false)
            return $this->log_error('Cannot read the payroll host adapters.');
        if ((int)$count === 0)
            return true;
        $trigger = '`'.$this->companies[$this->cur_company]['tbpref'].'ct3_ha_u`';
        $body = "SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='PAY-CTRY-003 immutable pay_ctry_host_adapters row cannot be updated'";
        if ($this->scalar('SELECT ACTION_STATEMENT FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA=DATABASE() AND TRIGGER_NAME='
            .db_escape($this->companies[$this->cur_company]['tbpref'].'ct3_ha_u')) !== $body)
            return $this->log_error('The update trigger of the payroll host adapters differs from the release.');
        $ok = db_query('DROP TRIGGER '.$trigger)
            && db_query('UPDATE '.$table." SET adapter_sha256='1fbe7da8a06802d7bd5bceaf12640549d910ec78d3f2d9d106eb9d4f462c0eef'".$where);
        // The trigger comes back even when the update failed.
        $ok = db_query('CREATE TRIGGER '.$trigger.' BEFORE UPDATE ON '.$table.' FOR EACH ROW '.$body) && $ok;
        return $ok || $this->log_error('The payroll host-adapter digest could not be corrected.');
    }

    /**
     * Give roles that can edit security roles the areas and sections a fresh install gives the System Administrator.
     * Such a role could grant itself these areas, so no role gains access it could not already take.
     *
     * @return string[]|false Names of the roles extended.
     */
    function extend_administrator_roles()
    {
        global $security_areas;
        $areas = array();
        foreach ($this->administrator_area_names() as $name) {
            if (!isset($security_areas[$name]))
                return $this->log_error('Unknown security area '.$name.'.');
            $areas[] = (string)$security_areas[$name][0];
        }
        $sections = array_map('strval', $this->administrator_section_codes());
        foreach ($areas as $area)
            $sections[] = (string)AreaCode::section($area);
        $sections = array_values(array_unique($sections));
        $role_area = (string)$security_areas['SA_SECROLES'][0];
        $role_section = (string)AreaCode::section($security_areas['SA_SECROLES'][0]);

        $result = db_query('SELECT id, role, sections, areas FROM '.TB_PREF.'security_roles ORDER BY id');
        if (!$result)
            return false;
        $extended = array();
        while ($role = db_fetch_assoc($result)) {
            $held_areas = $role['areas'] === '' ? array() : explode(';', $role['areas']);
            $held_sections = $role['sections'] === '' ? array() : explode(';', $role['sections']);
            if (!in_array($role_area, $held_areas, true) || !in_array($role_section, $held_sections, true))
                continue;
            $new_areas = array_values(array_diff($areas, $held_areas));
            $new_sections = array_values(array_diff($sections, $held_sections));
            if (!$new_areas && !$new_sections)
                continue;
            if (!db_query('UPDATE '.TB_PREF.'security_roles SET sections='.db_escape(implode(';', array_merge($held_sections, $new_sections)))
                .', areas='.db_escape(implode(';', array_merge($held_areas, $new_areas))).' WHERE id='.(int)$role['id']))
                return false;
            $extended[] = $role['role'];
        }
        return $extended;
    }

    /**
     * Copy each CRM contract of an existing customer into a Sales Agreement of type Contract (decision D-17). The CRM
     * rows stay, read only. A contract without a customer stays only in CRM.
     *
     * @return array|false array(copied count, list of CRM contract ids kept only in CRM).
     */
    function copy_crm_contracts()
    {
        $statuses = $this->contract_status_map();
        $result = db_query('SELECT c.*, d.debtor_no AS debtor, d.curr_code, d.payment_terms,'
            .' (SELECT MIN(b.branch_code) FROM '.TB_PREF.'cust_branch b WHERE b.debtor_no = d.debtor_no) AS branch'
            .' FROM '.TB_PREF.'crm_contracts c LEFT JOIN '.TB_PREF.'debtors_master d ON d.debtor_no = c.customer_id ORDER BY c.id');
        if (!$result)
            return false;
        $copied = 0;
        $kept = array();
        while ($contract = db_fetch_assoc($result)) {
            if ($contract['debtor'] === null) {
                $kept[] = (int)$contract['id'];
                continue;
            }
            $status = isset($statuses[$contract['status']]) ? $statuses[$contract['status']] : 'draft';
            $start = $contract['start_date'] ? $contract['start_date'] : substr($contract['created_date'], 0, 10);
            $notes = array(sprintf(_('Copied from CRM contract %d: %s'), $contract['id'], $contract['title']),
                sprintf(_('CRM status: %s'), $contract['status']),
                sprintf(_('Contract value: %s'), $contract['contract_value']));
            if ($contract['signed_by'] !== null && $contract['signed_by'] !== '')
                $notes[] = sprintf(_('Signed by %s on %s'), $contract['signed_by'], $contract['signed_date']);
            if ($contract['renewal_alert_days'] !== null)
                $notes[] = sprintf(_('Renewal alert: %d days'), $contract['renewal_alert_days']);
            if ($contract['lead_id'] !== null)
                $notes[] = sprintf(_('CRM lead: %d'), $contract['lead_id']);
            $reference = trim((string)$contract['contract_ref']);
            if ($reference !== '' && (int)$this->scalar('SELECT COUNT(*) FROM '.TB_PREF.'sales_agreements WHERE reference='.db_escape($reference)) !== 0)
                $reference = '';
            if (!db_query('INSERT INTO '.TB_PREF.'sales_agreements (reference, agreement_type, debtor_no, branch_code, salesman_id,'
                .' status, date_start, date_end, currency, payment_terms, auto_renew, renewal_period_months, terms_and_conditions,'
                .' notes, dimension_id, dimension2_id, created_by, created_date) VALUES ('
                .db_escape($reference).", 'contract', ".(int)$contract['debtor'].', '.(int)$contract['branch'].', 0, '
                .db_escape($status).', '.db_escape($start).', '.($contract['end_date'] ? db_escape($contract['end_date']) : 'NULL').', '
                .db_escape($contract['curr_code']).', '.(int)$contract['payment_terms'].', 0, 12, '
                .($contract['description'] === null ? 'NULL' : db_escape($contract['description'])).', '
                .db_escape(implode("\n", $notes)).', 0, 0, '.(int)$contract['created_by'].', '.db_escape($contract['created_date']).')'))
                return false;
            $id = db_insert_id();
            if ($reference === '' && !db_query('UPDATE '.TB_PREF.'sales_agreements SET reference='
                .db_escape('SA-'.str_pad($id, 4, '0', STR_PAD_LEFT)).' WHERE id='.(int)$id))
                return false;
            $copied++;
        }
        return array($copied, $kept);
    }

    /** Copy original receipt fields into the audit chain and reconcile the stored payloads before retirement. */
    function archive_talent_export_receipts($company)
    {
        $source = db_query('SELECT '.implode(', ', self::TALENT_RECEIPT_FIELDS)
            .' FROM '.TB_PREF.'hrm_tal_001_export_audit ORDER BY export_audit_id');
        if (!$source)
            return false;

        $expected = hash_init('sha256');
        $copied = 0;
        while ($row = db_fetch_assoc($source)) {
            // Preserve unsigned identifiers as decimal strings and record the original time separately from migration time.
            $original = array_map('strval', $row);
            $payload = domain_audit_canonical_json($original);
            if ($payload === false || append_domain_audit_event(array(
                'company_id' => (int)$company,
                'entity_type' => 'talent_export_receipt',
                'entity_key' => array('source_receipt_id' => $original['export_audit_id']),
                'action' => 'hrm.talent.export.receipt.imported',
                'reason_code' => 'legacy_talent_export_receipt',
                'legacy_source' => 'hrm_tal_001_export_audit',
                'restricted_diff' => $original,
            )) === false)
                return false;
            hash_update($expected, $payload."\n");
            $copied++;
        }

        $stored = db_query('SELECT restricted_diff FROM '.TB_PREF.'domain_audit_events'
            .' WHERE company_id='.(int)$company." AND legal_entity_id=0 AND entity_type='talent_export_receipt'"
            ." AND action='hrm.talent.export.receipt.imported' AND legacy_source='hrm_tal_001_export_audit'"
            .' ORDER BY chain_sequence');
        if (!$stored)
            return false;
        $actual = hash_init('sha256');
        $verified = 0;
        while ($row = db_fetch_assoc($stored)) {
            hash_update($actual, $row['restricted_diff']."\n");
            $verified++;
        }
        if ($copied !== $verified || !hash_equals(hash_final($expected), hash_final($actual)))
            return false;
        return $copied;
    }

    /** Preserve complete legacy rows as ordered signed chunks and verify the persisted bytes before retirement. */
    private function archive_retired_business_tables($company, &$scopes, $signing_key)
    {
        $counts = [];
        foreach (self::RETIRED_BUSINESS_TABLES as $table => $fields) {
            // The schema is now utf8mb4. Binary results preserve those bytes across client character-set settings.
            $columns = array_map(static fn ($field) => 'CAST(legacy.'.$field.' AS BINARY) AS '.$field, $fields);
            $scope = in_array('legal_entity_id', $fields, true) ? 'legacy.legal_entity_id' : '0';
            $join = '';
            if (isset(self::LEGACY_SCOPE_MAPPING[$table])) {
                $source_alias = 'legacy';
                foreach (self::LEGACY_SCOPE_MAPPING[$table] as $index => [$owner, $key]) {
                    $owner_alias = 'archive_scope_'.$index;
                    $join .= ' LEFT JOIN '.$this->physical_name($owner).' '.$owner_alias
                        .' ON '.$owner_alias.'.'.$key.'='.$source_alias.'.'.$key;
                    $source_alias = $owner_alias;
                }
                $scope = $source_alias.'.legal_entity_id';
            }
            $source = db_query('SELECT '.implode(', ', $columns).', '.$scope.' AS archive_legal_entity'
                .' FROM '.$this->physical_name($table).' legacy'.$join.' ORDER BY legacy.'.$fields[0]);
            if (!$source)
                return false;

            $counts[$table] = 0;
            $chunks_written = 0;
            $expected = hash_init('sha256');
            while ($row = db_fetch_assoc($source)) {
                $scope_value = $row['archive_legal_entity'];
                if ($scope_value === null || !ctype_digit((string)$scope_value))
                    return $this->log_error('A legacy row in '.$table.' has no verifiable legal-entity scope.');
                $legal_entity = (int)$scope_value;
                unset($row['archive_legal_entity']);
                $scopes[$legal_entity] = true;
                $review_link = [];
                if ($table === 'hrm_comp_legacy_projection_receipts') {
                    if ($legal_entity <= 0 || !preg_match('/^[1-9][0-9]*$/D', (string)$row['employee_salary_id']))
                        return $this->log_error('A historical salary projection has no verifiable salary link.');
                    // Reserve the original salary link even if a deleted salary ID is later reused.
                    $correlation = ArchivedBusinessRow::sourceLink($table, (string)$row['employee_salary_id']);
                    if ($correlation === false)
                        return false;
                    $review_link = ['correlation_id'=>$correlation];
                }
                if ($table === 'hrm_pay_ai_001_reviews') {
                    if ((int)$row['company_id'] !== (int)$company || (int)$row['ai_output_id'] <= 0)
                        return $this->log_error('A legacy payroll assistant review has no verifiable output scope.');
                    $correlation = domain_audit_subject_correlation('payroll.assistant.review', [
                        'company_id' => (int)$company, 'ai_output_id' => (int)$row['ai_output_id'],
                    ]);
                    if ($correlation === false)
                        return false;
                    $review_link = ['correlation_id' => $correlation, 'legacy_id' => (int)$row['ai_review_id']];
                }
                $original = domain_audit_canonical_json($row);
                if ($original === false)
                    return false;
                $chunks = str_split($original, 5000);
                $digest = hash('sha256', $original);
                foreach ($chunks as $index => $bytes) {
                    $part = [
                        'source_id' => $row[$fields[0]], 'part' => $index + 1, 'parts' => count($chunks),
                        'company_id' => (int)$company, 'legal_entity_id' => $legal_entity,
                        'source_table' => $table, 'row_sha256' => $digest,
                    ];
                    if (isset(self::RUN_HISTORY[$table]) && $index === 0) {
                        $keys = RunHistory::replayKeys(self::RUN_HISTORY[$table], $row);
                        if ($keys === false)
                            return $this->log_error('Cannot verify the original payroll run keys in '.$table.'.');
                        $part += $keys;
                    }
                    $sealed = ArchivedBusinessRow::seal($bytes, $part, $signing_key);
                    if ($sealed === false)
                        return false;
                    $part['encrypted_chunk'] = $sealed;
                    if (append_domain_audit_event([
                        'company_id' => (int)$company,
                        'legal_entity_id' => $legal_entity,
                        'entity_type' => $table,
                        'entity_key' => ['source_id' => $row[$fields[0]]],
                        'action' => 'legacy.business.row.archived',
                        'reason_code' => 'release_1_2_0',
                        'legacy_source' => $table,
                        'restricted_diff' => $part,
                    ] + $review_link) === false)
                        return false;
                    hash_update($expected, domain_audit_canonical_json($part)."\n");
                    $chunks_written++;
                }
                $counts[$table]++;
            }

            $stored = db_query('SELECT legal_entity_id, key_id, restricted_diff FROM '.TB_PREF.'domain_audit_events'
                .' WHERE company_id='.(int)$company." AND action='legacy.business.row.archived'"
                .' AND legacy_source='.db_escape($table).' ORDER BY event_id');
            if (!$stored)
                return false;
            $actual = hash_init('sha256');
            $chunks_verified = 0;
            while ($row = db_fetch_assoc($stored)) {
                $part = json_decode($row['restricted_diff'], true);
                if (($part['legal_entity_id'] ?? null) !== (int)$row['legal_entity_id']
                    || !isset($part['encrypted_chunk']) || $row['key_id'] !== domain_audit_key_id($signing_key))
                    return false;
                $sealed = $part['encrypted_chunk'];
                unset($part['encrypted_chunk']);
                if (ArchivedBusinessRow::open($sealed, $part, $signing_key) === false)
                    return false;
                hash_update($actual, $row['restricted_diff']."\n");
                $chunks_verified++;
            }
            if ($chunks_written !== $chunks_verified || !hash_equals(hash_final($expected), hash_final($actual)))
                return false;
        }
        return $counts;
    }

    /**
     * Apply the release data changes in one transaction and retire the verified legacy tables.
     *
     * @param int $company Company index.
     * @param bool $force Ignored.
     * @return bool
     */
    function install($company, $force = false)
    {
        // Keep the existing key mutex through the outer transaction so another writer cannot take it
        // while waiting for the uncommitted audit cursor between archived receipts.
        if (!domain_audit_acquire_key_lock($company))
            return $this->log_error('Cannot acquire the audit signing lock for this company.');
        try {
            return $this->install_release_data($company);
        } finally {
            domain_audit_release_key_lock($company);
        }
    }

    /** Apply and verify all release data while the company's audit signing lock is held. */
    private function install_release_data($company)
    {
        if (($signing_key = domain_audit_signing_key($company, true)) === false)
            return $this->log_error('Cannot open the audit signing key of this company.');
        if (!begin_transaction())
            return $this->log_error('Cannot start the 1.2.0 data transaction.');
        $roles = $this->extend_administrator_roles();
        $contracts = $roles === false ? false : $this->copy_crm_contracts();
        $receipts = $contracts === false ? false : $this->archive_talent_export_receipts($company);
        $archive_scopes = [0 => true];
        $retired = $receipts === false ? false : $this->archive_retired_business_tables($company, $archive_scopes, $signing_key);
        $ok = $retired !== false && append_domain_audit_event(array(
            'company_id' => (int)$company, 'legal_entity_id' => 0,
            'entity_type' => 'software_release', 'entity_key' => array('version' => '1.2.0'),
            'action' => 'software.release.upgraded', 'reason_code' => 'release_1_2_0',
            'before' => array('version' => '1.1.0'), 'after' => array('version' => '1.2.0'),
            'restricted_diff' => array('role_grants_added' => $roles, 'crm_contracts_copied' => $contracts[0],
                'crm_contracts_without_customer' => $contracts[1], 'foreign_keys_added' => count($this->missing_constraints),
                'talent_export_receipts_archived' => $receipts, 'retired_business_rows_archived' => $retired))) !== false;
        if ($ok && ($receipts > 0 || array_sum($retired) > 0)) {
            foreach (array_keys($archive_scopes) as $scope) {
                if (empty(verify_domain_audit_chain($company, $scope)['ok'])) {
                    $ok = false;
                    break;
                }
            }
        }
        if (!$ok) {
            cancel_transaction();
            return $this->log_error('The 1.2.0 release data could not be migrated and verified. The security backup is restored.');
        }
        if (!commit_transaction()) {
            cancel_transaction();
            return $this->log_error('The 1.2.0 release data could not be committed.');
        }
        $archived_tables = array_merge(['hrm_tal_001_export_audit'], array_keys(self::RETIRED_BUSINESS_TABLES));
        if (!db_query('DROP TABLE '.implode(', ', array_map([$this, 'physical_name'], $archived_tables))))
            return $this->log_error('The verified legacy tables could not be retired.');
        $this->log_error(sprintf('Extended roles: %s. CRM contracts copied to agreements: %d; kept only in CRM (no customer): %s.',
            $roles ? implode(', ', $roles) : 'none', $contracts[0], $contracts[1] ? implode(', ', $contracts[1]) : 'none'), 'Info');
        $this->log_error(sprintf('Talent export receipts archived and verified: %d.', $receipts), 'Info');
        return true;
    }

    /**
     * Keep framework recovery when a step throws.
     *
     * @param int $company Company index.
     * @param bool $force Ignored.
     * @return bool
     */
    function upgrade_company($company, $force = false)
    {
        try {
            return parent::upgrade_company($company, false);
        } catch (Throwable $exception) {
            cancel_transaction();
            // Class and place only: the message can hold row values.
            $this->log_error(sprintf('The 1.2.0 upgrade raised %s at %s:%d; the version was not changed.',
                get_class($exception), basename($exception->getFile()), $exception->getLine()));
            $this->set_recovery_state($this->backup_created ? 'INSTALL_FAILED_AFTER_BACKUP' : 'PREPARE_FAILED_BEFORE_MUTATION');
            $this->post_install(false);
            return false;
        }
    }

    /**
     * Drop the tables this release created, then restore the security backup, which brings back every table it holds
     * with its 1.1.0 definition.
     *
     * @return bool
     */
    function restore_security_backup()
    {
        if (!$this->backup)
            return false;
        if ($this->schema_started) {
            cancel_transaction();
            $ok = db_query('SET FOREIGN_KEY_CHECKS=0');
            if ($this->renamed_payroll_tables) {
                $pairs = array();
                foreach ($this->renamed_payroll_tables as $old => $new)
                    $pairs[] = '`'.str_replace('`','``',$new).'` TO `'.str_replace('`','``',$old).'`';
                if (!db_query('RENAME TABLE '.implode(', ', $pairs))) {
                    db_query('SET FOREIGN_KEY_CHECKS=1');
                    return $this->log_error('Cannot restore the original payroll table names from the security backup.');
                }
                $this->renamed_payroll_tables = array();
            }
            foreach (array_reverse($this->new_tables) as $table)
                $ok = db_query('DROP TABLE IF EXISTS '.$this->physical_name($table)) && $ok;
            $ok = db_query('SET FOREIGN_KEY_CHECKS=1') && $ok;
            if (!$ok)
                return $this->log_error('The 1.2.0 tables could not all be removed; restore the security backup into a clean database.');
        }
        return parent::restore_security_backup();
    }

    /**
     * Record the version (or restore), then release the company lock on the connection that took it. Switching back to
     * the caller's connection does not always close that connection, so the lock is released explicitly.
     *
     * @param bool $result Upgrade result so far.
     * @return bool
     */
    function post_install($result = true)
    {
        $company_connection = isset($GLOBALS['db']) ? $GLOBALS['db'] : null;
        $accepted = parent::post_install($result);
        if ($this->upgrade_lock !== null) {
            $release = 'SELECT RELEASE_LOCK('."'".$this->upgrade_lock."'".')';
            try {
                if ($company_connection instanceof PDO)
                    $company_connection->query($release);
                elseif ($company_connection instanceof mysqli)
                    mysqli_query($company_connection, $release);
            } catch (Throwable $exception) {
                // A closed connection has already released its locks.
            }
            $this->upgrade_lock = null;
        }
        return $accepted;
    }

    /**
     * Explain the upgrade on the Software Upgrade screen.
     *
     * @param int $company Company index.
     * @return void
     */
    function show_params($company)
    {
        display_note(_('Official 1.1.0 to 1.2.0: one Upgrade per company, after installing the full 1.2.0 files. It checks that every ledger row has its account, item, location, customer, supplier and bank account, makes a security backup, converts text to utf8mb4, adds the new tables and keys, gives roles that can edit security roles the new menus, and copies CRM contracts into Sales Agreements.'));
    }
}

$install = new fa_patch_release_1_2_0();
