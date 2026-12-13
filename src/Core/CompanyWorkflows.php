<?php

namespace Notrinos\Core;

/** One-time, company-local setup of built-in Core workflows. Older installations already have both schemas. */
final class CompanyWorkflows
{
    private const SCHEMAS = [
        'people' => ['core_people.sql', 76, 121],
        'crm' => ['core_crm.sql', 22, 0],
    ];

    /** A fresh company has an explicit setup marker until the audited setup finishes. */
    public static function pending(string $workflow): bool
    {
        return isset(self::SCHEMAS[$workflow]) && (string)get_company_pref('setup_'.$workflow) !== '';
    }

    /** Apply company switches to direct requests as well as menus, even after setup completes. */
    public static function pageAvailable(string $path): bool
    {
        $path = strtolower($path);
        $module = explode('/', $path, 2)[0];
        if ($module === 'crm') {
            return module_enabled('crm') && !self::pending('crm');
        }
        if ($module !== 'hrm') {
            return true;
        }
        if (!module_enabled('hrm')) {
            return false;
        }
        return !preg_match('~^hrm/(?:ess/|(?:manage|transactions)/(?:benefit_|compensation_|typed_attribute_|talent_|analytics_)'
            .'|inquiry/(?:headcount|governed_.*headcount|pay_ai_assistant)\.php)~', $path) || !self::pending('people');
    }

    /** Run outside a business transaction. DDL commits implicitly, so keep the entry points closed until publication. */
    public static function prepare(string $workflow): bool
    {
        global $db_connections, $SysPrefs;
        if (!isset(self::SCHEMAS[$workflow]) || !empty($GLOBALS['transaction_level'])
            || !module_installed($workflow === 'people' ? 'hrm' : $workflow)) {
            return false;
        }
        $company = (int)user_company();
        $connection = $db_connections[$company];
        $prefix = $connection['tbpref'] ?? null;
        // A dedicated database can explicitly opt out of a prefix in the installer.
        if (!is_string($prefix) || ($prefix !== '' && !db_schema_name_is_plain($prefix))) {
            return false;
        }
        [$filename, $count, $guards] = self::SCHEMAS[$workflow];
        $file = __DIR__.'/../../sql/'.$filename;
        $schema = is_readable($file) ? file_get_contents($file) : false;
        if (!$schema || preg_match('/^(?:DROP|ALTER|INSERT|UPDATE|DELETE|REPLACE|TRUNCATE)\b/im', $schema)
            || preg_match_all('/^CREATE TABLE(?: IF NOT EXISTS)? `0_(\w+)`/m', $schema, $tables) !== $count
            || preg_match_all('/^CREATE TRIGGER /m', $schema) !== $guards) {
            return false;
        }
        $lock = db_escape('core_setup_'.substr(hash('sha256', $connection['dbname'].':'.$prefix), 0, 48));
        $result = db_query('SELECT GET_LOCK('.$lock.', 0)');
        if (!$result || (int)db_fetch_row($result)[0] !== 1) {
            return false;
        }
        try {
            // Another administrator may have finished since this session last loaded its preferences.
            $marker = 'setup_'.$workflow;
            $current = db_query('SELECT value FROM '.TB_PREF.'sys_prefs WHERE name='.db_escape($marker));
            $state = $current ? (db_fetch_row($current)[0] ?? '') : '';
            if (!in_array($state, ['pending', 'building'], true) || !domain_audit_signing_key($company, true)) {
                return false;
            }
            if ($state === 'pending') {
                // Never adopt an existing table or overwrite a company's pre-existing data.
                $names = array_map(static fn ($name) => db_escape($prefix.$name), $tables[1]);
                $existing = db_query('SELECT 1 FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()'
                    .' AND TABLE_NAME IN ('.implode(',', $names).') LIMIT 1');
                if (!$existing || db_num_rows($existing) || !set_company_pref($marker, 'setup.company', 'varchar', 10, 'building')) {
                    return false;
                }
            }
            if (db_import($file, $connection, true, true, false, true, true) !== true
                || !db_install_schema_ready($schema, $prefix, $guards > 0)) {
                return false;
            }
            return self::publish($workflow, $prefix, $company);
        } finally {
            db_query('SELECT RELEASE_LOCK('.$lock.')');
            // refresh() merges rows, so explicitly evict the marker removed on success.
            unset($SysPrefs->prefs['setup_'.$workflow]);
            $SysPrefs->refresh();
        }
    }

    /** Publish defaults, access and the signed event together. A rollback leaves the marker for a safe retry. */
    private static function publish(string $workflow, string $prefix, int $company): bool
    {
        if (!begin_transaction()) {
            return false;
        }
        $committed = false;
        try {
            if ($workflow === 'crm') {
                $defaults = @file_get_contents(__DIR__.'/../../sql/core_crm_defaults.sql');
                $statements = preg_split('/;\s*(?:\r?\n|$)/', trim((string)$defaults), -1, PREG_SPLIT_NO_EMPTY);
                if (count($statements) !== 8) {
                    return false;
                }
                foreach ($statements as $sql) {
                    if (!preg_match('/^(?:INSERT INTO|UPDATE) `0_crm_/', $sql)
                        || !db_query(db_import_company_prefix($sql, $prefix))) {
                        return false;
                    }
                }
                $switch = module_registry()[$workflow]['switch'];
                if ($switch === '' || !set_company_pref($switch, 'setup.company', 'tinyint', 1, 1)) {
                    return false;
                }
            }
            $committed = db_query('DELETE FROM '.TB_PREF.'sys_prefs WHERE name='.db_escape('setup_'.$workflow))
                && append_domain_audit_event([
                    'company_id' => $company,
                    'entity_type' => 'company_workflow',
                    'entity_key' => ['workflow' => $workflow],
                    'action' => 'company.workflow.configured',
                    'reason_code' => 'company_setup',
                    'after' => ['workflow' => $workflow],
                ]) !== false && commit_transaction();
            return $committed;
        } finally {
            if (!$committed) {
                cancel_transaction();
            }
        }
    }
}
