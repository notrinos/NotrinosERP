<?php

namespace Notrinos\Payroll;

/** Company-level installation and availability of the optional payroll package. */
final class PayrollPro
{
    private const SCHEMA = __DIR__.'/../../sql/payroll_pro.sql';
    private const PREFERENCE = 'payroll_pro';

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

    /** Whether the selected company can reach the existing machine payroll routes. */
    public static function apiEnabled(): bool
    {
        if (!self::available()) {
            return false;
        }
        // Machine requests choose their own connection. Read the preference on that connection,
        // where a missing row identifies a company from before the edition split.
        $result = db_query("SELECT value FROM ".TB_PREF."sys_prefs WHERE name='payroll_pro'");
        if (!$result) {
            return false;
        }
        $row = db_fetch_assoc($result);
        return (!$row || $row['value'] === 'active') && db_table_exists('hrm_pay_api_001_machine_principals');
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
            if ($enable && !self::schemaReady($connection['tbpref'])) {
                if ($mode !== 'core' || db_import(self::SCHEMA, $connection, true, true, false, true) !== true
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
        preg_match_all('/^CREATE TABLE IF NOT EXISTS `0_(\w+)`/m', $schema, $tables);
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
        $foundTriggers = db_query('SELECT COUNT(*) FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA=DATABASE()'
            .' AND TRIGGER_NAME IN ('.$names($triggers[1]).')');
        // Check the constraint on this company's table, even when other companies share the schema.
        $constraintNames = implode(', ', array_map('db_escape', $foreignKeys[1]));
        $foundForeignKeys = db_query('SELECT COUNT(*) FROM information_schema.REFERENTIAL_CONSTRAINTS'
            .' WHERE CONSTRAINT_SCHEMA=DATABASE() AND TABLE_NAME IN ('.$names($tables[1]).')'
            .' AND CONSTRAINT_NAME IN ('.$constraintNames.')');
        return $foundTables && $foundTriggers && $foundForeignKeys
            && (int)db_fetch_row($foundTables)[0] === count($tables[1])
            && (int)db_fetch_row($foundTriggers)[0] === count($triggers[1])
            && (int)db_fetch_row($foundForeignKeys)[0] === count($foreignKeys[1]);
    }
}
