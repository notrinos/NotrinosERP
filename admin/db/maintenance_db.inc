<?php
/**********************************************************************
	Copyright (C) NotrinosERP.
	Released under the terms of the GNU General Public License,
	GPL, as published by the Free Software Foundation, either version 
	3 of the License, or (at your option) any later version.
	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  
	See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/

/**
 * @return Returns the array sorted as required
 * @param $aryData Array containing data to sort
 * @param $strIndex name of column to use as an index
 * @param $strSortBy Column to sort the array by
 * @param $strSortType String containing either asc or desc [default to asc]
 * @desc Naturally sorts an array using by the column $strSortBy
 */
define('EXPORT_MAX_INSERT', 50000);

function array_natsort($aryData, $strIndex, $strSortBy, $strSortType=false) {
	// if the parameters are invalid
	if (!is_array($aryData) || !$strSortBy)
		// return the array
		return $aryData;
	// create our temporary arrays
	$arySort = $aryResult = array();

	// loop through the array
	foreach ($aryData as $key => $aryRow)
		// set up the value in the array
		$arySort[$strIndex ? $aryRow[$strIndex] : $key] = $aryRow[$strSortBy];

	// apply the natural sort
	natsort($arySort);
	// if the sort type is descending
	if ($strSortType=='desc')
		// reverse the array
		arsort($arySort);

		// loop through the sorted and original data
		foreach ($arySort as $arySortKey => $arySorted)
			if($strIndex) {
				foreach ($aryData as $aryOriginal)
					// if the key matches
					if ($aryOriginal[$strIndex]==$arySortKey)
						// add it to the output array
						array_push($aryResult, $aryOriginal);
			}
			else
				$aryResult[$arySortKey] = $aryData[$arySortKey];
	// return the return
	return $aryResult;
}

/** Initialize an unused database or table prefix without changing the signed-in company. */
function initialize_new_company($company, $connection, $chart, $password) {
	global $db, $path_to_root;
	$original_db = $db;
	$operator = $_SESSION['wa_current_user'];
	$original_connection = $operator->cur_con;
	try {
		if (!db_create_db($connection)) {
			display_error(_('Could not connect to the new company database.'));
			return false;
		}
		$operator->cur_con = $company;
		$prefix = db_escape($connection['tbpref']);
		$existing = db_query('SELECT 1 FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()'
			.' AND LEFT(TABLE_NAME, CHAR_LENGTH('.$prefix.'))='.$prefix.' LIMIT 1');
		if (!$existing || db_num_rows($existing)) {
			display_error(_('Choose an empty database or an unused company prefix.'));
			return false;
		}
		if (!db_clear_sql_mode()
			|| db_import($path_to_root.'/sql/'.$chart, $connection, false, true, false, true) !== true
			|| !initialize_company_administrator($password)
			|| !db_query("UPDATE ".TB_PREF."sys_prefs SET value=".db_escape($connection['name'])." WHERE name='coy_name'")) {
			display_error(_('Could not initialize the company or its administrator.'));
			return false;
		}
		if (module_installed('hrm')) {
			include_once($path_to_root.'/hrm/includes/db/employee_person_sensitive_db.inc');
			include_once($path_to_root.'/hrm/includes/db/legal_entity_db.inc');
			include_once($path_to_root.'/hrm/includes/db/employee_projection_control_db.inc');
			if (!initialize_hrm_fresh_default_legal_entity() || !initialize_hrm_fresh_employee_projection($company)) {
				display_error(_('Cannot initialize the company legal entity and employee records.'));
				return false;
			}
			hrm_person_sensitive_clear_created_key_marker($company);
			if (hrm_person_sensitive_active_key($company, true) === false) {
				display_error(_('Cannot create the protected HRM person key for the new company.'));
				if (!remove_hrm_person_sensitive_request_created_keyring($company))
					display_error(_('The failed company key requires manual private-storage cleanup.'));
				return false;
			}
			error_log('[HRM_SECURITY] person_sensitive_key_provisioned company='.(int)$company);
		}
		if (domain_audit_signing_key($company, true) === false) {
			display_error(_('Cannot initialize protected audit signing for this new company.'));
			return false;
		}
		return true;
	} finally {
		$operator->cur_con = $original_connection;
		$db = $original_db;
	}
}

/** Only complete, locally installed charts may initialize a company. */
function company_chart_available($filename) {
	global $path_to_root;
	return is_string($filename) && preg_match('/^[a-zA-Z]{2}_[a-zA-Z0-9_.-]+\.sql$/D', $filename)
		&& is_file($path_to_root.'/sql/'.$filename) && is_readable($path_to_root.'/sql/'.$filename);
}

/** Set the initial credentials on the single seeded administrator before publishing a new company. */
function initialize_company_administrator($password, $login = 'admin', $language = null) {
	if (!is_string($password) || trim($password) === '' || !is_string($login) || trim($login) === '')
		return false;
	$admin = get_user_by_login('admin');
	if (empty($admin['id']))
		return false;
	$prefs = ['password' => password_hash($password, PASSWORD_DEFAULT), 'login_id' => $login];
	if ($language !== null)
		$prefs['language'] = $language;
	return update_user_prefs($admin['id'], $prefs) && db_num_affected_rows() === 1;
}

/**
 * The HTTPS-only setting write_config_db() writes to config_db.php.
 *
 * A SECURE_ONLY define that config_db.php already holds is kept, true or false; includes/session.inc defines null when
 * the file holds none, and null writes no define. The installer runs before any define and turns the setting on when
 * PHP sees its own request as HTTPS (proxy headers are not trusted, as in session_transport_is_https()).
 *
 * @return bool|null
 */
function config_db_secure_only_setting() {
	if (defined('SECURE_ONLY'))
		return SECURE_ONLY === null ? null : (bool)SECURE_ONLY;
	include_once(dirname(__DIR__, 2).'/includes/session_security.inc');
	return session_transport_is_https(null) ? true : null;
}

function write_config_db($new = false) {
	global $path_to_root, $def_coy, $db_connections, $tb_pref_counter;

	if ($new)
		$tb_pref_counter++;
	$msg = "<?php\n\n";
	$msg .= "/*Connection Information for the database\n";
	$msg .= "\$def_coy - the default company that is pre-selected on login\n\n";
	$msg .= "'host' - the computer ip address or name where the database is. The default is 'localhost' assuming that the web server is also the sql server.\n\n";
	$msg .= "'port' - the computer port where the database is. The default is '3306'. Set empty for default.\n\n";
	$msg .= "'dbuser' - the user name under which the company database should be accessed.\n";
	$msg .= "  NB it is not secure to use root as the dbuser with no password - a user with appropriate privileges must be set up.\n\n";
	$msg .= "'dbpassword' - the password required for the dbuser to authorise the above database user.\n\n";
	$msg .= "'dbname' - the name of the database as defined in the RDMS being used. Typically RDMS allow many databases to be maintained under the same server.\n";
	$msg .= "'collation' - the character set used for the database.\n";
	$msg .= "'tbpref' - prefix on table names, or '' if not used. Always use non-empty prefixes if multiply company use the same database.\n";
	$msg .= "*/\n\n\n";

	$msg .= "\$def_coy = " . $def_coy . ";\n\n";
	$msg .= "\$tb_pref_counter = " . $tb_pref_counter . ";\n\n";
	$msg .= "\$db_connections = " .var_export($db_connections, true);
	$msg .= ";\n";
	$secure_only = config_db_secure_only_setting();
	if ($secure_only !== null) {
		$msg .= "\n/* SECURE_ONLY true: plain HTTP requests are refused (426) before the session starts and the session cookie is always Secure.\n";
		$msg .= "   The installer sets it when it runs over HTTPS; saving companies keeps the value. */\n";
		$msg .= "define('SECURE_ONLY', ".($secure_only ? 'true' : 'false').");\n";
	}

	$filename = $path_to_root.'/config_db.php';
	// Check if the file exists and is writable first.
	if ((!file_exists($filename) && is_writable($path_to_root)) || is_writable($filename)) {
		if (!$zp = fopen($filename, 'w'))
			return -1;
		else {
			if (!fwrite($zp, $msg)) {
				fclose($zp);
				return -2;
			}
			// Close file
			fclose($zp);
			cache_invalidate($filename);
		}
	}
	else
		return -3;

	return 0;
}

function write_extensions($extensions=null, $company = -1) {
	global $path_to_root, $installed_extensions, $next_extension_id;

	if (!isset($extensions))
		$extensions = $installed_extensions;
	if (!isset($next_extension_id))
		$next_extension_id = 1;

	$msg = "<?php\n\n";
	if ($company == -1)
		$msg .= "/* List of installed additional extensions. If extensions are added to the list manually make sure they have unique and so far never used extension_ids as a keys, and \$next_extension_id is also updated. More about format of this file yo will find in NotrinosERP extension system documentation.*/\n\$next_extension_id = $next_extension_id; // unique id for next installed extension\n\n";
	else 
		$msg .= "/*Do not edit this file manually. This copy of global file is overwritten by extensions editor.*/\n\n";

	$msg .= "\$installed_extensions = ". var_export($extensions, true);
	$msg .= ";\n";
	$filename = $path_to_root . ($company==-1 ? '' : '/company/'.$company).'/installed_extensions.php';

	// Check if the file is writable first.
	$write_registry = function () use ($filename, $msg) {
		if (!$zp = @fopen($filename, 'w')) {
			display_error(sprintf(_("Cannot open the extension setup file '%s' for writing."), $filename));
			return false;
		}
		if (!fwrite($zp, $msg)) {
			display_error(sprintf(_("Cannot write to the extensions setup file '%s'."), $filename));
			fclose($zp);
			return false;
		}
		// Close file
		fclose($zp);
		cache_invalidate($filename);
		return true;
	};
	// DIM-LFC-001 B09: the registry decides which extension code runs, so a company registry write joins the
	// Dimension lifecycle fence (exclusive sys_prefs version row, shared while a Dimension recheck is deciding).
	if ($company >= 0 && !empty($GLOBALS['db'])) {
		require_once($path_to_root.'/includes/tracking/tracking_extension_authority.inc');
		if (!dimension_extension_fence_write($company, $write_registry)) {
			display_error(_('The extension list could not be saved because a tracking value lifecycle operation is in progress or the company database is unavailable. Retry in a moment.'));
			return false;
		}
	}
	elseif (!$write_registry())
		return false;
	return true;
}

/*
*	Update per-company list of installed extensions
*/
function update_extensions($extensions) {
	global $db_connections;
	
	if (!write_extensions($extensions)) {
		display_notification(_('Cannot update system extensions list.'));
		return false;
	}

	// update per company files
	$cnt = max(1, count_array($db_connections));
	for($i = 0; $i < $cnt; $i++) {
		$newexts = $extensions;
		// update 'active' status 
		$exts = get_company_extensions($i);
		foreach ($exts as $key => $ext) {
			if (isset($newexts[$key]))
				$newexts[$key]['active'] = $exts[$key]['active'];
		}
		if(!write_extensions($newexts, $i)) {
			display_notification(sprintf(_("Cannot update extensions list for company '%s'."),
				$db_connections[$i]['name']));
		 return false;
		}
	}
	return true;
}

function write_lang() {
	global $path_to_root, $installed_languages, $dflt_lang;

	$installed_languages = array_natsort($installed_languages, 'code', 'code');
	$msg = "<?php\n\n";

	$msg .= "/* How to make new entries here for non-packaged languages:\n\n";
	$msg .= "-- 'code' should match the name of the directory for the language under \\lang\n.";
	$msg .= "-- 'name' is the name that will be displayed in the language selection list (in Users and Display Setup)\n";
	$msg .= "-- 'rtl' only needs to be set for right-to-left languages like Arabic and Hebrew\n";
	$msg .= "-- 'encoding' used in translation file\n";
	$msg .= "-- 'version' always set to '' for manually installed languages.\n";
	$msg .= "-- 'path' installation path related to NotrinosERP root (e.g. 'lang/en_US').\n";
	$msg .= "*/\n\n\n";

	$msg .= "\$installed_languages = " . var_export($installed_languages, true);
	$msg .= ";\n";
	$msg .= "\n\$dflt_lang = " . var_export((string)$dflt_lang, true) . ";\n";

	$path = $path_to_root."/lang";
	$filename = $path.'/installed_languages.inc';
	// Check if directory exists and is writable first.
	if (file_exists($path) && is_writable($path)) {
		if (!$zp = fopen($filename, 'w')) {
			display_error(_('Cannot open the languages file - ').$filename);
			return false;
		}
		else {
			if (!fwrite($zp, $msg)) {
				display_error(_('Cannot write to the language file - ').$filename);
				fclose($zp);
				return false;
			}
			// Close file
			fclose($zp);
			cache_invalidate($filename);
		}
	}
	else {
		display_error(_('The language files folder ').$path._(' is not writable. Change its permissions so it is, then re-run the operation.'));
		return false;
	}
	return true;
}

/**
 * Expand the install prefix at an identifier boundary, including the fk_0_ ledger constraint convention.
 * Domain names such as hrm_pay_core_010_approvals and tt80_person_fact_id keep their original spelling.
 */
function db_import_company_prefix($sql, $prefix) {
    return $prefix === '0_' ? $sql : preg_replace_callback('/(?<![a-zA-Z0-9])0_/', static function () use ($prefix) {
        return $prefix;
    }, $sql);
}

/** Verify installed tables, trigger bodies and company-specific foreign keys against a trusted setup script. */
function db_install_schema_ready(string $schema, string $prefix, bool $requireTriggers = true): bool
{
    preg_match_all('/^CREATE TABLE(?: IF NOT EXISTS)? `0_(\w+)`/m', $schema, $tables);
    preg_match_all('/^CREATE TRIGGER `0_(\w+)`/m', $schema, $triggers);
    preg_match_all('/\bCONSTRAINT `(\w+)` FOREIGN KEY\b/', $schema, $foreignKeys);
    if (!$tables[1] || ($requireTriggers && !$triggers[1]) || !$foreignKeys[1]) {
        return false;
    }
    $names = static fn (array $names): string => implode(', ', array_map(
        static fn (string $name): string => db_escape($prefix.$name),
        $names
    ));
    $foundTables = db_query('SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()'
        ." AND TABLE_TYPE='BASE TABLE' AND TABLE_NAME IN (".$names($tables[1]).')');
    $foundTriggers = db_query('SELECT TRIGGER_NAME, EVENT_OBJECT_TABLE, ACTION_TIMING, EVENT_MANIPULATION, ACTION_STATEMENT'
        .' FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA=DATABASE() AND TRIGGER_NAME IN ('.($names($triggers[1]) ?: "''").')');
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

/**
 * Returns post-import constraint queries for installation SQL files.
 *
 * A chart of accounts package (sql/chart_<name>/<file>.sql) is built from sql/en_US-new.sql, so it takes the
 * install constraints of en_US-new.sql from the map in its parent folder.
 *
 * @param string $filename Imported SQL file path.
 * @param array $connection Database connection settings.
 * @param bool $init Whether table prefixes should be rewritten.
 * @return array
 */
function db_get_import_constraint_queries($filename, $connection, $init) {
	$constraint_map_file = dirname($filename).'/install_constraints.php';
	$basename = basename($filename);
	if (!is_file($constraint_map_file) && strpos(basename(dirname($filename)), 'chart_') === 0) {
		$constraint_map_file = dirname(dirname($filename)).'/install_constraints.php';
		$basename = 'en_US-new.sql';
	}
	if (!is_file($constraint_map_file))
		return array();

	$constraint_map = include($constraint_map_file);
	if (!is_array($constraint_map))
		return array();

	if (!isset($constraint_map[$basename]) || !is_array($constraint_map[$basename]))
		return array();

	$constraint_queries = array();
	foreach ($constraint_map[$basename] as $constraint_query) {
		if ($init)
			$constraint_query = db_import_company_prefix($constraint_query, $connection['tbpref']);

		$constraint_queries[] = array($constraint_query, 1);
	}

	return $constraint_queries;
}

/**
 * Extracts the constraint name from an ALTER TABLE ... ADD CONSTRAINT query.
 *
 * @param string $constraint_query SQL query.
 * @return string
 */
function db_get_import_constraint_name($constraint_query) {
	if (preg_match('/add\s+constraint\s+`([^`]+)`/i', $constraint_query, $matches))
		return $matches[1];

	return '';
}

/**
 * Returns existing foreign-key constraint names for the target schema.
 *
 * @param string $database_name Schema name.
 * @return array
 */
function db_get_existing_import_constraints($database_name) {
	$sql = "SELECT CONSTRAINT_NAME"
		." FROM information_schema.REFERENTIAL_CONSTRAINTS"
		." WHERE CONSTRAINT_SCHEMA = ".db_escape($database_name);
	$result = db_query($sql);
	$constraints = array();

	if ($result) {
		while ($row = db_fetch($result))
			$constraints[] = $row['CONSTRAINT_NAME'];
	}

	return $constraints;
}

/**
 * Escapes a database value for a lossless SQL backup.
 *
 * Backup data must not pass through the UI HTML decode/encode path used by
 * db_escape(), because that can rewrite historical text and can collapse an
 * invalidly converted value to an empty string. Preserve NULL separately from
 * an empty string and otherwise use the active database driver's quoting.
 *
 * @param mixed $value Database value.
 * @param bool $nullable Whether the column permits SQL NULL.
 * @return string SQL literal.
 */
function db_export_escape_value($value, $nullable = false) {
	if ($value === null)
		return $nullable ? 'NULL' : "''";

	return "'".db_escape_function((string)$value)."'";
}

/**
 * Determines whether a query adds a foreign key constraint after table creation.
 *
 * @param string $query SQL query.
 * @return bool
 */
function db_is_import_constraint_query($query) {
	return preg_match('/^\s*ALTER\s+TABLE\b.*\bADD\b.*\b(CONSTRAINT|FOREIGN\s+KEY)\b/i', $query) == 1;
}

/**
 * Removes inline CREATE TABLE constraints that should not run during the main
 * schema import phase. Foreign keys are converted into deferred ALTER TABLE
 * statements. Original CHECK bodies are retained; named checks are deferred
 * with the other constraints while historical rows are restored.
 *
 * @param string $query CREATE TABLE SQL query.
 * @return array
 */
function db_strip_create_table_constraints($query) {
	if (!preg_match('/^\s*CREATE\s+TABLE\s+`?([^`\s(]+)`?\s*\(/i', $query, $matches))
		return array($query, array());

	$table_name = $matches[1];
	$lines = preg_split('/\r\n|\r|\n/', trim($query));
	$clean_lines = array();
	$constraint_queries = array();

	foreach ($lines as $line) {
		$trimmed_line = trim($line);
		if ($trimmed_line != '' && preg_match('/^(CONSTRAINT|FOREIGN\s+KEY)\b/i', $trimmed_line)) {
			$constraint_queries[] = "ALTER TABLE `".$table_name."` ADD ".rtrim($trimmed_line, ',');
			continue;
		}

		$clean_lines[] = $line;
	}

	if (!count($constraint_queries))
		return array($query, array());

	for ($line_index = count($clean_lines) - 1; $line_index >= 0; $line_index--) {
		if (preg_match('/^\)\s*/', trim($clean_lines[$line_index]))) {
			for ($definition_index = $line_index - 1; $definition_index >= 0; $definition_index--) {
				if (trim($clean_lines[$definition_index]) == '')
					continue;

				$clean_lines[$definition_index] = preg_replace('/,\s*$/', '', $clean_lines[$definition_index]);
				break;
			}
			break;
		}
	}

	return array(implode("\n", $clean_lines), $constraint_queries);
}

/**
 * Executes a best-effort SQL statement without surfacing unsupported feature
 * errors during import setup/teardown.
 *
 * @param string $sql SQL statement.
 * @return void
 */
function db_execute_optional_import_query($sql) {
	global $db;

	if (is_object($db) && method_exists($db, 'query')) {
		try {
			$db->query($sql);
		} catch (Exception $exception) {
		}
		return;
	}

	if (function_exists('mysqli_query'))
		@mysqli_query($db, $sql);
}
/*
	Database import:
		$filename - sql file name
		$connection - database connection
		$force - ignore duplicate errors
		$init - presume $filename is initialization file with '0_' prefix
		$protect - protect users/roles 
		$return_errors - return errors instead of display them
*/
function db_import($filename, $connection, $force=true, $init=true, $protect=false, $return_errors=false, $preserve_existing_triggers=false) {
	global $db, $SysPrefs;

    // Optional packages can overlap an older company's existing payroll history.
    // Keep its immutability triggers in place throughout the installation.
    $existing_triggers = array();
    if ($preserve_existing_triggers) {
        $result = db_query('SELECT TRIGGER_NAME FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA=DATABASE()');
        if (!$result) return $return_errors ? array(array('Cannot read installed triggers', 0)) : false;
        while ($row = db_fetch_assoc($result)) $existing_triggers[$row['TRIGGER_NAME']] = true;
    }

	$trail = $SysPrefs->sql_trail;
	$SysPrefs->sql_trail = false;

	$allowed_commands = array(
		'create'  => 'table_queries', 
		'delimiter' => 'table_queries',
		'alter table' => 'table_queries',
		'alter database' => 'object_queries',
		'insert' => 'data_queries', 
		'update' => 'data_queries', 
		'set names' => 'set_names',
		'set sql_mode' => 'object_queries',
		'set character_set_client' => 'object_queries',
		'set collation_connection' => 'object_queries',
		'drop table if exists' => 'drop_queries',
		'drop function if exists' => 'drop_queries',
		'drop procedure if exists' => 'drop_queries',
		'drop trigger if exists' => 'drop_queries',
		'select' => 'data_queries', 
		'delete' => 'data_queries',
		'drop view if exists' => 'drop_queries',
		'create view as' => 'data_queries'		//we should be able to create views after all tables have been created 
		);

	$protected = array(
		'security_roles',
		'users'
	);

	$ignored_mysql_errors = array( //errors ignored in normal (non forced) mode
		'1022',	// duplicate key
		'1050', // Table %s already exists
		'1060', // duplicate column name
		'1061', // duplicate key name
		'1062', // duplicate key entry
		'1091'  // can't drop key/column check if exists
	);

	$set_names = array();
	$data_queries = array();
	$drop_queries = array();
	$table_queries = array();
	$constraint_queries = array();
	$object_queries = array();
	$existing_constraints = array();
	$sql_errors = array();

	$old_encoding = db_get_charset($db);
	// MySQL 5.7 rejects JSON defaults; import them as insert triggers instead.
	$server_version = db_get_version();
	$mysql57_json_default_compat = stripos($server_version, 'MariaDB') === false
		&& preg_match('/^5\.7\./', $server_version)
		&& version_compare($server_version, '5.7.8', '>=');

	// Zero means unlimited (not a smaller limit); preserve CLI and longer caller limits.
	$import_time_limit = (int)ini_get('max_execution_time');
	if ($import_time_limit > 0 && $import_time_limit < 180)
		ini_set('max_execution_time', 180);
	db_query('SET foreign_key_checks=0');
	db_execute_optional_import_query('SET check_constraint_checks=0');
	db_query("SET sql_mode=''");

	if (isset($connection['collation']))
		db_set_collation($db, $connection['collation']);

	$check_line_len = false;

	// uncompress gziped backup files
	if (strpos($filename, '.gz') || strpos($filename, '.GZ')) {
		$lines = db_ungzip('lines', $filename);
		$check_line_len = true;
	}
	elseif (str_ends_with(strtolower($filename), '.zip')) {
		$lines = db_unzip('lines', $filename);
		if (!$lines || !preg_grep('/^CREATE TABLE\s/i', $lines)) {
			$SysPrefs->sql_trail = $trail;
			db_set_charset($db, $old_encoding);
			if (!$return_errors)
				display_error(_('The ZIP backup is unreadable or contains no table definitions.'));
			return $return_errors ? [['Invalid SQL backup archive', 0]] : false;
		}
	}
	else
		$lines = file(''. $filename);

	$constraint_queries = db_get_import_constraint_queries($filename, $connection, $init);

	// parse input file
	$query_table = '';
	$delimiter = ';';

	foreach($lines as $line_no => $line) {
		$gzfile_bug = $check_line_len && (strlen($line) == 8190); // there is a bug in php (at least 4.1.1-5.5.9) gzfile which limits line length to 8190 bytes!

		$line = rtrim($line, "\r\n");
		if ($query_table == '')
			$line = ltrim($line);
		if ($init)
			$line = db_import_company_prefix($line, $connection['tbpref']);

		if ($query_table == '') {	// check if line begins with one of allowed queries
			foreach($allowed_commands as $cmd => $table) {
				if (strtolower(substr($line, 0, strlen($cmd))) == $cmd) {
					if ($cmd == 'delimiter') {
						$delimiter = trim(substr($line, 10));
						continue 2;
					}
					$query_table = $table;
					$skip = false;
					if ($protect) {
						// Export defers foreign keys. A reference to a retained parent
						// does not modify it. Only the ALTER target owns the constraint.
						$protected_target = $line;
						if (preg_match('/^ALTER TABLE `([^`]+)` ADD CONSTRAINT `[^`]+` FOREIGN KEY\s*\(/i', $line, $foreign_key))
							$protected_target = $foreign_key[1];
						foreach($protected as $protbl)
							if (strpos($protected_target, $connection['tbpref'].$protbl) !== false) {
								$skip = true;
								break;
							}
					}
					if (!$skip)
						${$query_table}[] = array('', $line_no+1);
					break;
				}
			}
		}
		if($query_table != '') {// inside allowed query
			$table = $query_table;
			$query_end = rtrim($line, " \t");
			if (!$gzfile_bug && substr($query_end, -strlen($delimiter)) == $delimiter) {// end of query found
				$line = substr($query_end, 0, strlen($query_end) - strlen($delimiter)); // strip delimiter
				$query_table = '';
			}
			if (!$skip)
				${$table}[count(${$table}) - 1][0] .= $line . "\n";
		}
	}

	if (is_array($table_queries)) {
		$normalized_table_queries = array();
		$json_default_trigger_drops = array();
		$imported_trigger_drops = array();

		foreach ($table_queries as $table_query) {
			if (db_is_import_constraint_query($table_query[0])) {
				$constraint_queries[] = $table_query;
				continue;
			}

			list($normalized_query, $inline_constraint_queries) = db_strip_create_table_constraints($table_query[0]);
			if (preg_match('/^\s*CREATE\s+(?:DEFINER\s*=\s*\S+\s+)?TRIGGER\s+`([^`]+)`/i', $normalized_query, $trigger_match)) {
                if ($preserve_existing_triggers && isset($existing_triggers[$trigger_match[1]]))
                    continue;
				$trigger_name = '`'.str_replace('`', '``', $trigger_match[1]).'`';
				if (!$preserve_existing_triggers)
					$imported_trigger_drops[] = array('DROP TRIGGER IF EXISTS '.$trigger_name, $table_query[1]);
			}
			if (preg_match('/^\s*CREATE\s+(?:DEFINER\s*=\s*\S+\s+)?(?:TRIGGER|PROCEDURE|FUNCTION)\b/i', $normalized_query)) {
				$object_queries[] = array($normalized_query, $table_query[1]);
				continue;
			}
			if (preg_match('/^\s*CREATE\s+(?:(?:ALGORITHM\s*=\s*\S+|DEFINER\s*=\s*\S+|SQL\s+SECURITY\s+(?:DEFINER|INVOKER))\s+)*VIEW\b/i', $normalized_query)) {
				$object_queries[] = array($normalized_query, $table_query[1]);
				continue;
			}

			if ($mysql57_json_default_compat
				&& preg_match('/^\s*CREATE\s+TABLE\b/i', $normalized_query)
				&& preg_match_all("/`([^`]+)`\\s+JSON\\s+NOT\\s+NULL\\s+DEFAULT\\s*\\(\\s*'\\{\\}'\\s*\\)/i", $normalized_query, $json_columns)
				&& preg_match('/^\s*CREATE\s+TABLE\s+(?:IF\s+NOT\s+EXISTS\s+)?(`[^`]+`|[^\s(]+)\s*\(/i', $normalized_query, $table_match)) {
				$table_name = trim($table_match[1], '`');
				$quoted_table = '`'.str_replace('`', '``', $table_name).'`';
				$trigger_name = 'nerp_json_default_'.substr(sha1($table_name), 0, 20);
				$quoted_trigger = '`'.$trigger_name.'`';
				$default_assignments = array();

				foreach ($json_columns[1] as $column_name) {
					$quoted_column = '`'.str_replace('`', '``', $column_name).'`';
					$default_assignments[] = 'IF NEW.'.$quoted_column.' IS NULL THEN SET NEW.'.$quoted_column.' = JSON_OBJECT(); END IF;';
				}

				$normalized_query = preg_replace(
					"/(`[^`]+`\\s+JSON\\s+NOT\\s+NULL)\\s+DEFAULT\\s*\\(\\s*'\\{\\}'\\s*\\)/i",
					'$1',
					$normalized_query
				);
				$normalized_table_queries[] = array($normalized_query, $table_query[1]);
				$normalized_table_queries[] = array(
					'CREATE TRIGGER '.$quoted_trigger.' BEFORE INSERT ON '.$quoted_table.' FOR EACH ROW BEGIN '.implode(' ', $default_assignments).' END',
					$table_query[1]
				);
				$json_default_trigger_drops[] = array('DROP TRIGGER IF EXISTS '.$quoted_trigger, $table_query[1]);
			} else {
				$normalized_table_queries[] = array($normalized_query, $table_query[1]);
			}

			if (count($inline_constraint_queries)) {
				foreach ($inline_constraint_queries as $inline_constraint_query)
					$constraint_queries[] = array($inline_constraint_query, $table_query[1]);
			}
		}

		$table_queries = $normalized_table_queries;
		if (count($json_default_trigger_drops) || count($imported_trigger_drops))
			$drop_queries = array_merge($json_default_trigger_drops, $imported_trigger_drops, $drop_queries);
	}
	
	$encoding = $old_encoding; // UI encoding for default site language is the default
	$new_file = count($set_names);
	
	if ($new_file) {
		if (count($set_names)) {// standard db restore
			if (preg_match('/set\s*names\s*[\']?(\w*)[\']?/i', $set_names[0][0], $match))
				$encoding = $match[1];
		}
		// otherwise use default site ui encoding
	}

	db_set_charset($db, $encoding);

/*/	{ 	// for debugging purposes
	global $path_to_root;
	$f = fopen($path_to_root.'/tmp/dbimport.txt', 'w+');
	fwrite($f, print_r($set_names,true) ."\n");
	fwrite($f, print_r($drop_queries,true) ."\n");
	fwrite($f, print_r($table_queries,true) ."\n");
	fwrite($f, print_r($data_queries,true));
	fclose($f);
	}
/*/
	if ($return_errors) {	// prevent errors display
		$save_debug = $SysPrefs->go_debug;
		$SysPrefs->go_debug = 0;
	}
	// execute drop tables if exists queries
	if (is_array($drop_queries)) {
		foreach($drop_queries as $drop_query) {
			if (!db_query($drop_query[0])) {
				if (!in_array(db_error_no(), $ignored_mysql_errors) || !$force)
					$sql_errors[] = array(db_error_msg($db), $drop_query[1]);
			}
		}
	}

	// execute create tables queries
	if (is_array($table_queries)) {
		foreach($table_queries as $table_query) {
			if (!db_query($table_query[0])) {	
				if (!in_array(db_error_no(), $ignored_mysql_errors) || !$force)
					$sql_errors[] = array(db_error_msg($db), $table_query[1]);
			}
		}
	}

	// execute insert data queries
	if (is_array($data_queries)) {
		foreach($data_queries as $data_query) {
			if (!db_query($data_query[0])) {
				if (!in_array(db_error_no(),$ignored_mysql_errors) || !$force)
					$sql_errors[] = array(db_error_msg($db), $data_query[1]);
			}
		}
	}

	$existing_constraints = db_get_existing_import_constraints($connection['dbname']);

	if (is_array($constraint_queries)) {
		foreach($constraint_queries as $constraint_query) {
			$constraint_name = db_get_import_constraint_name($constraint_query[0]);
			if ($constraint_name != '' && in_array($constraint_name, $existing_constraints))
				continue;

			// MariaDB's in-place ALTER with checks disabled rewrites explicit RESTRICT
			// metadata to NO ACTION. COPY preserves the original rule and legacy rows.
			if (stripos($server_version, 'MariaDB') !== false
				&& preg_match('/\bFOREIGN\s+KEY\b/i', $constraint_query[0])
				&& !preg_match('/\bALGORITHM\s*=/i', $constraint_query[0]))
				$constraint_query[0] = rtrim(trim($constraint_query[0]), ';').', ALGORITHM=COPY';

			if (!db_query($constraint_query[0])) {
				if (!in_array(db_error_no(), $ignored_mysql_errors) || !$force)
					$sql_errors[] = array(db_error_msg($db), $constraint_query[1]);
			}
			elseif ($constraint_name != '')
				$existing_constraints[] = $constraint_name;
		}
	}

	// Restore executable/denial objects only after historical rows and restrictive keys are present.
	usort($object_queries, /** Keep each object's saved SQL/charset context in original file order. */
		function($a, $b) { return $a[1] == $b[1] ? 0 : ($a[1] < $b[1] ? -1 : 1); });
	foreach ($object_queries as $object_query) {
		if (!db_query($object_query[0]))
			$sql_errors[] = array(db_error_msg($db), $object_query[1]);
	}
	// Preserve historical bytes, including pre-existing legacy orphans, without allowing new unchecked writes after restore.
	db_execute_optional_import_query('SET check_constraint_checks=1');
	if (!db_query('SET foreign_key_checks=1'))
		$sql_errors[] = array(db_error_msg($db), 0);

	if ($return_errors)
		$SysPrefs->go_debug = $save_debug;

	$SysPrefs->sql_trail = $trail;
	if ($delimiter != ';') db_query("delimiter ;"); // just for any case

	db_set_charset($db, $old_encoding); // restore connection encoding

	if (count($sql_errors)) {
		if ($return_errors)
			return $sql_errors;

		// display first failure message; the rest are probably derivative 
		$err = $sql_errors[0];
		display_error(sprintf(_('SQL script execution failed in line %d: %s'),
			$err[1], $err[0]));
		return false;
	}
	else
		return true;
}

/*
*	returns the content of the gziped $path backup file. use of $mode see below
*/
function db_ungzip($mode, $path) {
	$file_data = gzfile($path);
	// returns one string or an array of lines
	if ($mode != 'lines')
		return implode('', $file_data);
	else
		return $file_data;
}

/** Read one SQL member without extracting paths. Legacy backups used a checksum suffix in the member name. */
function db_unzip($mode, $path) {
	if (!extension_loaded('zip') || !is_file($path))
		return false;
	$archive = new ZipArchive();
	if ($archive->open($path, ZipArchive::RDONLY) !== true)
		return false;
	try {
		$entry = $archive->numFiles === 1 ? $archive->statIndex(0) : false;
		if (!$entry || !preg_match('/^[^\\\\\/]+\.sql$/iD', $entry['name']) || !$entry['size'])
			return false;
		$data = $archive->getFromIndex(0);
		if ($data === false || strlen($data) !== $entry['size'] || crc32($data) !== $entry['crc'])
			return false;
		return $mode === 'lines' ? explode("\n", $data) : $data;
	} finally {
		$archive->close();
	}
}

/**
 * Check for a legacy ZIP containing only the last SQL chunk. Stream without extracting or executing anything.
 * A matching dump envelope cannot prove that all records are present or that the database can be restored.
 */
function inspect_backup_zip($path) {
	if (!extension_loaded('zip') || !is_file($path) || is_link($path))
		return 'unreadable';
	$archive = new ZipArchive();
	if ($archive->open($path, ZipArchive::RDONLY) !== true)
		return 'unreadable';
	$stream = false;
	try {
		$entry = $archive->numFiles === 1 ? $archive->statIndex(0) : false;
		if (!$entry || !preg_match('/^[^\\\\\/]+\.sql$/iD', $entry['name']))
			return 'unreadable';
		$stream = $archive->getStream($entry['name']);
		if (!$stream)
			return 'unreadable';

		$crc = hash_init('crc32b');
		$bytes = 0;
		$header = $table = false;
		$tail = '';
		while (!feof($stream)) {
			$chunk = fread($stream, 65536);
			if ($chunk === false || ($chunk === '' && !feof($stream)))
				return 'unreadable';
			if (!$bytes)
				$header = str_starts_with($chunk, '# MySQL dump of database ');
			hash_update($crc, $chunk);
			$bytes += strlen($chunk);
			$window = $tail.$chunk;
			$table = $table || stripos($window, "\nCREATE TABLE ") !== false;
			$tail = substr($window, -512);
		}
		if ($bytes !== $entry['size'] || hash_final($crc) !== sprintf('%08x', $entry['crc']))
			return 'unreadable';
		$footer = preg_match('/(?:^|\n)ALTER DATABASE CHARACTER SET \w+(?: COLLATE \w+)?;\s*$/iD', $tail);
		if (!$table || (!$header && $footer))
			return 'incomplete';
		return $header && $footer ? 'markers_found' : 'unrecognized';
	} finally {
		if ($stream)
			fclose($stream);
		$archive->close();
	}
}

/** Package the whole export once, including the final triggers, views and database settings. */
function db_export_zip($conn, $filename, $comment) {
	$destination = $filename.'.zip';
	if (!extension_loaded('zip') || file_exists($destination))
		return false;
	$staging = dirname($filename).'/.export-'.bin2hex(random_bytes(16)).'.tmp';
	try {
		if (db_export($conn, $staging, 'no', $comment) === false)
			return false;
		$archive = new ZipArchive();
		if ($archive->open($destination, ZipArchive::CREATE | ZipArchive::EXCL) !== true)
			return false;
		$added = $archive->addFile($staging, basename($filename));
		return $archive->close() && $added ? $destination : false;
	} finally {
		if (is_file($staging))
			unlink($staging);
	}
}

function db_backup($conn, $ext='no', $comm='', $path='') {
	if ($conn['tbpref'] != '')
		$filename = $conn['dbname'].'_'.$conn['tbpref'].date('Ymd_His').'.sql';
	else
		$filename = $conn['dbname'].'_'.date('Ymd_His').'.sql';

	return db_export($conn, $path.clean_file_name($filename), $ext, $comm);
}

/*
*	Generates a dump of $db database
*/
/** Export one exact server SQL object with its definer, execution mode and creation charset. */
function db_export_sql_object($kind, $name) {
	$fields = array('FUNCTION'=>'Create Function', 'PROCEDURE'=>'Create Procedure',
		'TRIGGER'=>'SQL Original Statement', 'VIEW'=>'Create View');
	if (!isset($fields[$kind]))
		return false;
	$quoted = '`'.str_replace('`', '``', $name).'`';
	$result = db_query('SHOW CREATE '.$kind.' '.$quoted);
	$row = $result ? db_fetch_assoc($result) : false;
	if (!$row || !isset($row[$fields[$kind]]) || $row[$fields[$kind]] === '')
		return false;
	$sql = $row[$fields[$kind]];
	$delimiter = 'NERP_BACKUP_END_'.substr(hash('sha256', $kind.$name.$sql), 0, 24);
	if (strpos($sql, $delimiter) !== false)
		return false;
	$out = "\nDROP ".$kind.' IF EXISTS '.$quoted.";\n";
	if (isset($row['Database Collation'])) {
		if (!preg_match('/^[A-Za-z0-9_]+$/D', $row['Database Collation']))
			return false;
		$out .= 'ALTER DATABASE COLLATE '.$row['Database Collation'].";\n";
	}
	foreach (array('sql_mode','character_set_client','collation_connection') as $setting) {
		if (isset($row[$setting]))
			$out .= 'SET '.$setting.'='.db_export_escape_value($row[$setting]).";\n";
	}
	return $out.'DELIMITER '.$delimiter."\n".$sql."\n".$delimiter."\nDELIMITER ;\n";
}

/** Export company tables, rows, restrictive keys, executable/denial objects and exact views. */
function db_export($conn, $filename, $zip='no', $comment='') {

	global $SysPrefs, $version;

	$error = false;
	$table_constraint_queries = array();
	// set max string size before writing to file
	$max_size = 1048576 * 2; // 2 MB
	// changes max size if value can be retrieved
	if (ini_get('memory_limit'))
		$max_size = 1048576 * (int)ini_get('memory_limit');
	// set backupfile name
	if ($zip == 'gzip')
		$backupfile = $filename.'.gz';
	elseif ($zip == 'zip')
		return db_export_zip($conn, $filename, $comment);
	else
		$backupfile = $filename;
	$company = $conn['name']; // get_company_pref('coy_name');
	$defaults_result = db_query('SELECT @@character_set_database charset_name,@@collation_database collation_name');
	$database_defaults = $defaults_result ? db_fetch_assoc($defaults_result) : false;
	if (!$database_defaults || !preg_match('/^[A-Za-z0-9_]+$/D', $database_defaults['charset_name'])
		|| !preg_match('/^[A-Za-z0-9_]+$/D', $database_defaults['collation_name']))
		return false;

	if (file_exists($backupfile))	// prevent appends
		unlink($backupfile);

	//create comment
	$out="# MySQL dump of database '".$conn["dbname"]."' on host '".$conn["host"]."'\n";
	$out.="# Backup Date and Time: ".date("Y-m-d H:i")."\n";
	$out.="# Built by " . $SysPrefs->app_title . " " . $version ."\n";
	$out.="# ".$SysPrefs->power_url."\n";
	$out.="# Company: ". @html_entity_decode($company, ENT_QUOTES, $_SESSION['language']->encoding)."\n";
	$out.="# User: ".$_SESSION['wa_current_user']->name."\n\n";
	$out.="# Compatibility: ".get_company_pref('version_id')."\n\n";

	// write users comment
	if ($comment) {
		$out .= "# Comment:\n";
		$comment=preg_replace("'\n'","\n# ","# ".$comment);
		//$comment=str_replace("\n", "\n# ", $comment);
		foreach(explode("\n",$comment) as $line)
			$out .= $line."\n";
		$out.="\n";
	}

	db_set_encoding();
	if ($mysql_enc = get_mysql_encoding_name($_SESSION['language']->encoding))
		$out .= "\nSET NAMES $mysql_enc;\n";
	
	// get auto_increment values and names of all tables
	$res = db_query('show table status');
	$all_tables = array();
	while($row = db_fetch($res)) {
		if (($conn['tbpref'] == '' && !preg_match('/^[0-9]+_/', $row['Name'])) ||
			($conn['tbpref'] != '' && strpos($row['Name'], $conn['tbpref']) === 0))
			$all_tables[] = $row;
	}
	// get table structures
	foreach ($all_tables as $table) {
		if (empty($table['Engine'])) {
			continue; // Exact SHOW CREATE VIEW definitions are exported after base tables and routines.
		}
		$res1 = db_query("SHOW CREATE TABLE `" . $table['Name'] . "`");
		$tmp = db_fetch($res1);
		if (!$tmp || !isset($tmp['Create Table'])) {
			$error = true;
			break;
		}
		$normalized_export_table = db_strip_create_table_constraints($tmp['Create Table']);
		$table_sql[$table['Name']] = $normalized_export_table[0];
		$table_constraint_queries[$table['Name']] = $normalized_export_table[1];
	}

	// find foreign keys
	$fks = array();
	if (isset($table_sql)) {
		foreach($table_sql as $tablenme=>$table) {
			$tmp_table=$table;
			// save all tables, needed for creating this table in $fks
			while (($ref_pos = strpos($tmp_table, " REFERENCES ")) > 0) {
				$tmp_table = substr($tmp_table, $ref_pos + 12);
				$ref_pos = strpos($tmp_table, "(");
				$fks[$tablenme][] = substr($tmp_table, 0, $ref_pos);
			}
		}
	}
	// order $all_tables
	$all_tables = order_sql_tables($all_tables, $fks);

	// as long as no error occurred
	if (!$error) {
		foreach ($all_tables as $row) {
			if (!empty($row['Engine'])) {	//don't export views like tables
				$tablename = $row['Name'];
				$auto_incr[$tablename] = $row['Auto_increment'];
				$out.="\n\n";
				// export tables
				$out.="### Structure of table `".$tablename."` ###\n\n";
				$out.="DROP TABLE IF EXISTS `".$tablename."`;\n\n";
				$out.=$table_sql[$tablename];
				$out.=" ;";
				$out.="\n\n";
	
				// export data
				if (!$error) {
					$out.="### Data of table `".$tablename."` ###\n";
	
					// check if field types are NULL or NOT NULL
					$res3 = db_query("SHOW COLUMNS FROM `" . $tablename . "`");
	
					$field_null = array();
					$generated = array();
					for ($j = 0; $j < db_num_rows($res3); $j++) {
						$row3 = db_fetch($res3);
						$field_null[] = $row3[2]=='YES';
						$generated[] = preg_match('/\b(?:VIRTUAL|STORED) GENERATED\b/i', $row3[5]) === 1;
					}
	
					$res2 = db_query("SELECT * FROM `" . $tablename . "`");
					$maxinsert = 0;
					$insert = '';
					for ($j = 0; $j < db_num_rows($res2); $j++) {
						$row2 = db_fetch_row($res2);
						$values = '(';
						for ($k = 0; $k < $nf = db_num_fields($res2); $k++) {
							// Restore derived indexes from the signed source values, including on MySQL.
							$values .= $generated[$k] ? 'DEFAULT' : db_export_escape_value($row2[$k], $field_null[$k]);
							if ($k < ($nf - 1))
								$values .= ', ';
						}
						$values .= ')';
						$len = strlen($values);
						if ($maxinsert < $len+1) {
							$maxinsert = EXPORT_MAX_INSERT;
							if ($insert) {
								$out .= $insert .';'; // flush insert query
								$insert = '';
							}
						}
	
						if ($insert == '') {
							$insert = "\nINSERT INTO `" . $tablename . "` VALUES\n";
							$maxinsert -= strlen($insert);
						}
						else
							$insert .= ",\n";
	
						$maxinsert -= $len;
						$insert .= $values;
	
						// if saving is successful, then empty $out, else set error flag
						if (strlen($out) > $max_size && $zip != "zip") {
							if (save_to_file($backupfile, $zip, $out))
								$out = "";
							else
								$error = true;
						}
					}
					if ($insert)
						$out .= $insert. ';';
				// an error occurred! Try to delete file and return error status
				}
				elseif ($error) {
					@unlink($backupfile);
					return false;
				}
	
				// if saving is successful, then empty $out, else set error flag
				if (strlen($out) > $max_size && $zip != 'zip') {
					if (save_to_file($backupfile, $zip, $out))
						$out= '';
					else
						$error = true;
				}
			}	//end if Engine set (not a view)
		}
		//process views last so all tables have been created before views are created
		if (count($table_constraint_queries)) {
			$out .= "\n\n### Foreign key constraints ###\n\n";
			foreach ($table_constraint_queries as $constraint_group) {
				if (!count($constraint_group))
					continue;

				foreach ($constraint_group as $constraint_query)
					$out .= $constraint_query.";\n";
			}
			$out .= "\n";

			if (strlen($out) > $max_size && $zip != 'zip') {
				if (save_to_file($backupfile, $zip, $out))
					$out = '';
				else
					$error = true;
			}
		}

		// Routines must exist before dependent triggers and views. Never silently emit an incomplete backup.
		$routines = db_query('SELECT ROUTINE_NAME,ROUTINE_TYPE FROM information_schema.ROUTINES WHERE ROUTINE_SCHEMA=DATABASE() ORDER BY ROUTINE_TYPE,ROUTINE_NAME');
		$triggers = db_query('SELECT TRIGGER_NAME,EVENT_OBJECT_TABLE FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA=DATABASE() ORDER BY TRIGGER_NAME');
		if (!$routines || !$triggers) {
			@unlink($backupfile);
			return false;
		}
		$objects = array();
		while ($object = db_fetch_assoc($routines)) {
			if ($conn['tbpref'] == '' || strpos($object['ROUTINE_NAME'], $conn['tbpref']) === 0)
				$objects[] = array($object['ROUTINE_TYPE'], $object['ROUTINE_NAME']);
		}
		while ($object = db_fetch_assoc($triggers)) {
			if ($conn['tbpref'] == '' || strpos($object['EVENT_OBJECT_TABLE'], $conn['tbpref']) === 0)
				$objects[] = array('TRIGGER', $object['TRIGGER_NAME']);
		}
		foreach ($objects as $object) {
			$definition = db_export_sql_object($object[0], $object[1]);
			if ($definition === false || !save_to_file($backupfile, $zip, $out.$definition)) {
				@unlink($backupfile);
				return false;
			}
			$out = '';
		}
		foreach ($all_tables as $row) {
			if (empty($row['Engine'])) {
				$viewname = $row['Name'];
				$out .= "\n\nDROP VIEW IF EXISTS `".$viewname."`;\n";
				if (false !== ($schema = db_export_sql_object('VIEW', $viewname))) {
					$out .= $schema;
					if (!save_to_file($backupfile, $zip, $out)) $error = true;
					else $out = '';
				}
				else $error = true;
				
				if ($error) {
					@unlink($backupfile);
					return false;
				}
			}
		}

	// an error occurred! Try to delete file and return error status
	}
	else {
		@unlink($backupfile);
		return false;
	}

	$out .= 'ALTER DATABASE CHARACTER SET '.$database_defaults['charset_name'].' COLLATE '.$database_defaults['collation_name'].";\n";
	if (save_to_file($backupfile, $zip, $out))
		$out = '';
	else {
		@unlink($backupfile);
		return false;
	}
	return $backupfile;
}

/*
*	orders the tables in $tables according to the constraints in $fks
*	$fks musst be filled like this: $fks[tablename][0]=needed_table1; $fks[tablename][1]=needed_table2; ...
*/
function order_sql_tables($tables, $fks) {
	// do not order if no contraints exist
	if (!count($fks))
		return $tables;

	// order
	$new_tables = array();
	$existing = array();
	$modified = true;
	while (count($tables) && $modified == true) {
		$modified = false;
		foreach ($tables as $key=>$row) {
			// delete from $tables and add to $new_tables
			if (isset($fks[$row['Name']])) {
				foreach($fks[$row['Name']] as $needed) {
					// go to next table if not all needed tables exist in $existing
					if (!in_array($needed,$existing))
						continue 2;
				}
			}
			// delete from $tables and add to $new_tables
			$existing[] = $row['Name'];
			$new_tables[] = $row;
			prev($tables);
			unset($tables[$key]);
			$modified = true;
		}
	}

	if (count($tables)) {
		// probably there are 'circles' in the constraints, bacause of that no proper backups can be created yet
		// TODO: this will be fixed sometime later through using 'alter table' commands to add the constraints after generating the tables
		// until now, just add the lasting tables to $new_tables, return them and print a warning
		foreach($tables as $row)
			$new_tables[] = $row;
		echo "<div class=\"red_left\">THIS DATABASE SEEMS TO CONTAIN 'RING CONSTRAINTS'. WA DOES NOT SUPPORT THEM. PROBABLY THE FOLOWING BACKUP IS DEFECT!</div>";
	}
	return $new_tables;
}

/** Append a complete SQL chunk. ZIP compression runs once after the last chunk. */
function save_to_file($path, $zip, $fileData) {
	if ($zip === 'gzip') {
		$stream = @gzopen($path, 'a9');
		if (!$stream)
			return false;
		$written = gzwrite($stream, $fileData);
		return gzclose($stream) && $written === strlen($fileData);
	}
	return $zip !== 'zip' && file_put_contents($path, $fileData, FILE_APPEND) === strlen($fileData);
}

function create_comp_dirs($comp_path, $comp_subdirs) {
	$index = "<?php\nheader(\"Location: ../index.php\");\n";
	$cdir = $comp_path;
	@mkdir($cdir);
	$f = @fopen("$cdir/index.php", 'wb');
	@fwrite($f, $index);
	@fclose($f);

	foreach($comp_subdirs as $dir) {
		@mkdir($cdir.'/'.$dir);
		$f = @fopen("$cdir/$dir/index.php", 'wb');
		@fwrite($f, $index);
		@fclose($f);
	}
}

/*
*	Checks $field existence in $table with given field $properties
*	$table - table name without prefix
*	$field -  optional field name
*	$properties - optional properties of field defined by MySQL:
*	'Type', 'Null', 'Key', 'Default', 'Extra'
*/
function check_table($pref, $table, $field=null, $properties=null) {
	if (!db_table_exists($table, $pref))
		return 1;		// no such table or error

	$fields = @db_query("SHOW COLUMNS FROM ".$pref.$table);
	if (!isset($field)) 
		return 0;		// table exists

	while( $row = db_fetch_assoc($fields)) {
		if ($row['Field'] == $field) {
			if (!isset($properties)) 
				return 0;
			foreach($properties as $property => $value) {
				if ($row[$property] != $value) 
					return 3;	// failed type/length check
			}
			return 0; // property check ok.
		}
	}
	return 2; // field not found
}

/*
	Update or create setting in simple php config file.
*/
function update_config_var($file, $variable, $value, $comment='') {
	if (!is_file($file) || !is_writeable($file))
		return false;
	$content = file_get_contents($file);
	$strvalue = '$'."$variable = ".var_export($value, true).';';
	$pattern = '/'.preg_quote('$'.$variable).'\s*=\s*[^;]*;/m';
	$content = preg_replace($pattern, $strvalue, $content, -1, $result);
	if (!$result) {
		$strvalue = ($comment ? "// $comment" : '') ."\n$strvalue\n";
		$content = preg_replace('/\?>\s*/m', $strvalue, $content, -1, $result);
		if (!$result)
			$content .= $strvalue;
	}

	return file_put_contents($file, $content)!=false;
}

/**
 * Turn off the SQL mode of the current connection (strict checks, zero dates), as an import of the install SQL needs.
 *
 * @return mixed The db_query() result
 */
function db_clear_sql_mode() {
	return db_query("SET sql_mode = ''");
}
