<?php

namespace Notrinos\Payroll;

/** Company-level installation and availability of the optional payroll package. */
final class PayrollPro
{
    private const SCHEMA = __DIR__.'/../../sql/payroll_pro.sql';
    private const PREFERENCE = 'payroll_pro';

    /** Schema used by the package installer and the official release upgrade. */
    public static function schemaFile(): string
    {
        return self::SCHEMA;
    }

    /** Detect any result-governance or TT80 table created under the old prefix substitution. */
    public static function hasLegacyPrefixTables(string $prefix): ?bool
    {
        if ($prefix === '0_') {
            return false;
        }
        $schema = is_readable(self::SCHEMA) ? file_get_contents(self::SCHEMA) : false;
        if (!$schema || !preg_match_all('/^CREATE TABLE(?: IF NOT EXISTS)? `0_(\w+)`/m', $schema, $tables)) {
            return null;
        }
        $names = [];
        foreach ($tables[1] as $table) {
            if (str_contains($table, '0_')) {
                $names[] = db_escape($prefix.str_replace('0_', $prefix, $table));
            }
        }
        if (!$names) {
            return false;
        }
        $found = db_query('SELECT 1 FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()'
            .' AND TABLE_NAME IN ('.implode(', ', $names).') LIMIT 1');
        return $found ? db_num_rows($found) > 0 : null;
    }

    /** Whether this deployment includes the package and its HRM host. */
    public static function available(): bool
    {
        return module_installed('hrm') && is_readable(self::SCHEMA);
    }

    /** Mode of the selected company. A missing preference identifies a pre-edition company. */
    public static function mode(): string
    {
        return (string)get_company_pref(self::PREFERENCE);
    }

    /** Whether the selected company can use its signed country-pack administration. */
    public static function countryPacksEnabled(): bool
    {
        return self::featuresEnabled() && db_table_exists('pay_ctry_raw_blobs');
    }

    /** Whether the company can open the staged native payroll tools. */
    public static function nativePayrollEnabled(): bool
    {
        return self::featuresEnabled() && db_table_exists('hrm_pay_glb_001_native_executions');
    }

    /** Whether the selected company can reach the existing machine payroll routes. */
    public static function apiEnabled(): bool
    {
        return self::available() && self::connectionAllowsFeatures() && db_table_exists('hrm_pay_api_001_machine_principals');
    }

    /** Read the edition on the active connection, including for standalone native payroll commands. */
    public static function connectionAllowsFeatures(): bool
    {
        if (!is_readable(self::SCHEMA)) {
            return false;
        }
        // A missing preference identifies a company from before the edition split.
        $result = db_query("SELECT value FROM ".TB_PREF."sys_prefs WHERE name='payroll_pro'");
        if (!$result) {
            return false;
        }
        $row = db_fetch_assoc($result);
        return !$row || $row['value'] === 'active';
    }

    /**
     * Allow Core payroll without optional tables only for a company installed as Core.
     * A company that ever enabled Pro continues to resolve its retained bindings.
     */
    public static function coreWithoutCountryBindings(): bool
    {
        $result = db_query('SELECT 1 FROM '.TB_PREF."sys_prefs WHERE name='payroll_pro' AND value='core'"
            ." AND NOT EXISTS (SELECT 1 FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()"
            ." AND TABLE_NAME='".TB_PREF."pay_ctry_activation_bindings')");
        return $result && db_num_rows($result) === 1;
    }

    /** Only an explicitly fresh Core schema can operate without result projection controls. */
    public static function coreWithoutResultGovernance(): bool
    {
        $family = "'".TB_PREF."hrm_pay_core_010_'";
        $result = db_query("SELECT 1 FROM ".TB_PREF."sys_prefs WHERE name='payroll_pro' AND value='core'"
            ." AND NOT EXISTS (SELECT 1 FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()"
            ." AND LEFT(TABLE_NAME, CHAR_LENGTH(".$family."))=".$family.")");
        return $result && db_num_rows($result) === 1;
    }

    /**
     * Enable the package for the selected company or deactivate its entry points while retaining every row.
     * Only a Core company can import the schema. Retained and pre-edition companies must already have it.
     */
    public static function change(bool $enable, array $connection): bool
    {
        if (!self::available() || !db_schema_name_is_plain($connection['tbpref'])) {
            return false;
        }
        $lockName = 'payroll_pro_'.substr(hash('sha256', $connection['dbname'].':'.$connection['tbpref']), 0, 48);
        $lockResult = db_query('SELECT GET_LOCK('.db_escape($lockName).', 0)');
        if (!$lockResult || (string)db_fetch_row($lockResult)[0] !== '1') {
            return false;
        }
        try {
            global $SysPrefs;
            $SysPrefs->refresh();
            $mode = self::mode();
            if (!in_array($mode, ['', 'core', 'active', 'retained'], true)) {
                return false;
            }
            if ($mode === ($enable ? 'active' : 'retained') || (!$enable && $mode === 'core')) {
                return true;
            }
            // The official upgrade repairs historical names under its security backup.
            if ($enable && self::hasLegacyPrefixTables($connection['tbpref']) !== false) {
                return false;
            }
            if ($enable && !self::schemaReady($connection['tbpref'])) {
                if ($mode !== 'core' || db_import(self::SCHEMA, $connection, true, true, false, true, true) !== true
                    || !self::schemaReady($connection['tbpref'])) {
                    return false;
                }
            }
            return self::recordMode($mode, $enable ? 'active' : 'retained');
        } finally {
            db_query('SELECT RELEASE_LOCK('.db_escape($lockName).')');
        }
    }

    /** Record the preference and its audit event in one transaction. */
    private static function recordMode(string $mode, string $nextMode): bool
    {
        global $SysPrefs;
        $company = (int)user_company();
        if (domain_audit_signing_key($company, true) === false || !begin_transaction()) {
            return false;
        }
        try {
            $updated = set_company_pref(self::PREFERENCE, 'setup.company', 'varchar', 8, $nextMode)
                && append_domain_audit_event([
                    'company_id' => $company,
                    'entity_type' => 'payroll_package',
                    'entity_key' => ['package' => 'payroll_pro'],
                    'action' => $nextMode === 'active' ? 'payroll.package.activated' : 'payroll.package.deactivated',
                    'reason_code' => 'package_administration',
                    'before' => ['mode' => $mode],
                    'after' => ['mode' => $nextMode],
                ]) !== false
                && commit_transaction();
            if (!$updated) {
                cancel_transaction();
            }
            $SysPrefs->refresh();
            return (bool)$updated;
        } catch (\Throwable $error) {
            cancel_transaction();
            throw $error;
        }
    }

    /** Runtime mode check shared by the two feature families. */
    private static function featuresEnabled(): bool
    {
        return self::available() && in_array(self::mode(), ['', 'active'], true);
    }

    /** Confirm that the package tables, immutable triggers and foreign keys are present. */
    private static function schemaReady(string $prefix): bool
    {
        $schema = file_get_contents(self::SCHEMA);
        if ($schema === false) {
            return false;
        }
        preg_match_all('/^CREATE TABLE(?: IF NOT EXISTS)? `0_(\w+)`/m', $schema, $tables);
        preg_match_all('/^CREATE TRIGGER `0_(\w+)`/m', $schema, $triggers);
        preg_match_all('/\bCONSTRAINT `(\w+)` FOREIGN KEY\b/', $schema, $foreignKeys);
        if (!$tables[1] || !$triggers[1] || !$foreignKeys[1]) {
            return false;
        }
        $names = static fn (array $names): string => implode(', ', array_map(
            static fn (string $name): string => db_escape($prefix.$name),
            $names
        ));
        $foundTables = db_query('SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()'
            ." AND TABLE_TYPE='BASE TABLE' AND TABLE_NAME IN (".$names($tables[1]).')');
        $foundTriggers = db_query('SELECT TRIGGER_NAME, EVENT_OBJECT_TABLE, ACTION_TIMING, EVENT_MANIPULATION, ACTION_STATEMENT'
            .' FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA=DATABASE() AND TRIGGER_NAME IN ('.$names($triggers[1]).')');
        if (!$foundTriggers || db_num_rows($foundTriggers) !== count($triggers[1])) return false;
        $expected = [];
        preg_match_all('/^CREATE TRIGGER `0_(\w+)` (BEFORE|AFTER) (UPDATE|DELETE|INSERT) ON `0_(\w+)` FOR EACH ROW ([^;\r\n]+);/m',
            $schema, $definitions, PREG_SET_ORDER);
        foreach ($definitions as [, $name, $timing, $event, $table, $body]) {
            $expected[$prefix.$name] = [$prefix.$table, $timing, $event, db_import_company_prefix($body, $prefix)];
        }
        while ($row = db_fetch_assoc($foundTriggers)) {
            if (($expected[$row['TRIGGER_NAME']] ?? null) !== [$row['EVENT_OBJECT_TABLE'], $row['ACTION_TIMING'],
                $row['EVENT_MANIPULATION'], trim($row['ACTION_STATEMENT'])]) return false;
        }
        // Check the constraint on this company's table, even when other companies share the schema.
        $constraintNames = implode(', ', array_map(
            static fn (string $name): string => db_escape(db_import_company_prefix($name, $prefix)),
            $foreignKeys[1]
        ));
        $foundForeignKeys = db_query('SELECT COUNT(*) FROM information_schema.REFERENTIAL_CONSTRAINTS'
            .' WHERE CONSTRAINT_SCHEMA=DATABASE() AND TABLE_NAME IN ('.$names($tables[1]).')'
            .' AND CONSTRAINT_NAME IN ('.$constraintNames.')');
        return $foundTables && $foundForeignKeys
            && (int)db_fetch_row($foundTables)[0] === count($tables[1])
            && (int)db_fetch_row($foundForeignKeys)[0] === count($foreignKeys[1]);
    }
}
