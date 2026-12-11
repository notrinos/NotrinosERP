<?php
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
 *
 * Release packaging: ship this file and upgrade_1_2_0.sql in sql/ with no other upgrade_*.php there, and set
 * $db_version and $src_version in version.php and version_id in sql/en_US-new.sql and sql/en_US-demo.sql to 1.2.0.
 * A company still on 1.0 upgrades to 1.1.0 with the 1.1.0 release first.
 */
class fa_patch_release_1_2_0 extends fa_patch
{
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
            preg_match_all('/\b(ADD COLUMN|MODIFY COLUMN|ADD KEY) `(\w+)`/', $alter[2], $changes, PREG_SET_ORDER);
            foreach ($changes as $change) {
                if ($change[1] === 'ADD KEY') {
                    if ((int)$this->scalar('SELECT COUNT(*) FROM information_schema.STATISTICS WHERE TABLE_SCHEMA=DATABASE() AND TABLE_NAME='
                        .db_escape($this->companies[$this->cur_company]['tbpref'].$alter[1]).' AND INDEX_NAME='.db_escape($change[2])) !== 0)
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

    /**
     * Role grants and the contract copy in one transaction, recorded in the domain audit trail.
     *
     * @param int $company Company index.
     * @param bool $force Ignored.
     * @return bool
     */
    function install($company, $force = false)
    {
        if (domain_audit_signing_key($company, true) === false)
            return $this->log_error('Cannot open the audit signing key of this company.');
        if (!begin_transaction())
            return $this->log_error('Cannot start the 1.2.0 data transaction.');
        $roles = $this->extend_administrator_roles();
        $contracts = $roles === false ? false : $this->copy_crm_contracts();
        $ok = $contracts !== false && append_domain_audit_event(array(
            'company_id' => (int)$company, 'legal_entity_id' => 0,
            'entity_type' => 'software_release', 'entity_key' => array('version' => '1.2.0'),
            'action' => 'software.release.upgraded', 'reason_code' => 'release_1_2_0',
            'before' => array('version' => '1.1.0'), 'after' => array('version' => '1.2.0'),
            'restricted_diff' => array('role_grants_added' => $roles, 'crm_contracts_copied' => $contracts[0],
                'crm_contracts_without_customer' => $contracts[1], 'foreign_keys_added' => count($this->missing_constraints)))) !== false;
        if (!$ok) {
            cancel_transaction();
            return $this->log_error('The 1.2.0 role and contract changes failed; the security backup is restored.');
        }
        if (!commit_transaction()) {
            cancel_transaction();
            return $this->log_error('The 1.2.0 role and contract changes could not be committed.');
        }
        $this->log_error(sprintf('Extended roles: %s. CRM contracts copied to agreements: %d; kept only in CRM (no customer): %s.',
            $roles ? implode(', ', $roles) : 'none', $contracts[0], $contracts[1] ? implode(', ', $contracts[1]) : 'none'), 'Info');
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
