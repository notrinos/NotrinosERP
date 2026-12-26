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
define('VARLIB_PATH', $path_to_root.'/tmp');
define('VARLOG_PATH', $path_to_root.'/tmp');
include_once($path_to_root.'/includes/session_security.inc');

class SessionManager {
	function sessionStart($name, $limit=0, $path='/', $domain=null, $secure=null) {
		if (!session_https_transport_allowed($secure)) {
			if (!headers_sent())
				header('HTTP/1.1 426 Upgrade Required');
			echo 'HTTPS is required for this deployment.';
			exit;
		}

		// Set the cookie name
		session_name($name);

		// Set SSL level
		$https = session_transport_is_https($secure);

		// Set the browser cookie and HTTPS transport policy before session output.
		session_configure_cookie_policy($limit, $path, $domain, $https);
		session_send_transport_security_header($https);

		session_start();

		// Make sure the session hasn't expired, and destroy it if it has
		if ($this->validateSession()) {
			// Check to see if the session is new or a hijacking attempt
			if(!$this->preventHijacking()) {
				// Reset session data and regenerate id
				$_SESSION = array();
				$_SESSION['IPaddress'] = $_SERVER['REMOTE_ADDR'];
				$_SESSION['userAgent'] = @$_SERVER['HTTP_USER_AGENT'];
				$this->regenerateSession();
			}
			elseif (!$this->acceptSessionKey())
				$this->startSeparateSession();
			// Offer a new session key on 5% of the requests
			elseif (rand(1, 100) <= 5)
				$this->offerSessionKey();
		}
		else {
			$_SESSION = array();
			session_destroy();
			session_start();
		}
	}

	function preventHijacking() {
		if (!isset($_SESSION['IPaddress']) || !isset($_SESSION['userAgent']))
			return false;
		if ($_SESSION['IPaddress'] != $_SERVER['REMOTE_ADDR'])
			return false;
		if ( $_SESSION['userAgent'] != @$_SERVER['HTTP_USER_AGENT'])
			return false;

		return true;
	}

	/**
	 * Offer the browser a new session key. Once a key is in use, a copied session ID opens nothing without it.
	 *
	 * The key used so far stays good until the browser sends the new one: a browser that has left the page never gets
	 * this reply. The session data stays under one ID, so requests that overlap the renewal lose nothing.
	 *
	 * @return void
	 */
	function offerSessionKey() {
		$keys = isset($_SESSION['security_session_key']) ? $_SESSION['security_session_key'] : array();
		// Requests with the previous key may still be under way.
		if (isset($keys['previous_until']) && time() <= $keys['previous_until'])
			return;
		if (!isset($keys['offered']))
			$keys['offered'] = bin2hex(random_bytes(32));
		$_SESSION['security_session_key'] = $keys;
		session_send_browser_cookie(session_key_cookie_name(), $keys['offered'], 0);
	}

	/**
	 * Check the session key of this request. The first use of an offered key retires the previous key after 10 seconds.
	 *
	 * @return bool False when the browser sent a retired or wrong key
	 */
	function acceptSessionKey() {
		if (!isset($_SESSION['security_session_key']))
			return true;
		$keys = $_SESSION['security_session_key'];
		$name = session_key_cookie_name();
		$sent = isset($_COOKIE[$name]) && is_string($_COOKIE[$name]) ? $_COOKIE[$name] : '';

		if (isset($keys['offered']) && hash_equals($keys['offered'], $sent)) {
			$_SESSION['security_session_key'] = array(
				'current' => $keys['offered'],
				'previous' => isset($keys['current']) ? $keys['current'] : '',
				'previous_until' => time() + 10,
			);
			return true;
		}
		// A session has no key until the browser has used its first one.
		if (!isset($keys['current']) || hash_equals($keys['current'], $sent))
			return true;
		// The arrival time counts: a request can wait longer than 10 seconds for a slow report to release the session.
		return $_SERVER['REQUEST_TIME'] <= $keys['previous_until']
			&& ($keys['previous'] === '' || hash_equals($keys['previous'], $sent));
	}

	/**
	 * Give a browser with a retired session key an empty session of its own and leave the live session untouched.
	 *
	 * @return void
	 */
	function startSeparateSession() {
		session_log_security_event('denied_session_key_retired');
		session_abort();
		session_id(session_create_id());
		session_start();
		$_SESSION['IPaddress'] = $_SERVER['REMOTE_ADDR'];
		$_SESSION['userAgent'] = @$_SERVER['HTTP_USER_AGENT'];
	}

	function regenerateSession($invalidate_old_session = false) {
		if ($invalidate_old_session) {
			unset($_SESSION['OBSOLETE']);
			unset($_SESSION['EXPIRES']);
			if (!session_regenerate_id(true))
				return false;

			$_SESSION['IPaddress'] = isset($_SERVER['REMOTE_ADDR']) ? $_SERVER['REMOTE_ADDR'] : '';
			$_SESSION['userAgent'] = isset($_SERVER['HTTP_USER_AGENT']) ? $_SERVER['HTTP_USER_AGENT'] : '';
			return true;
		}

		// If this session is obsolete it means there already is a new id
		if (isset($_SESSION['OBSOLETE']) && ($_SESSION['OBSOLETE'] == true))
			return true;

		// Set current session to expire in 10 seconds
		$_SESSION['OBSOLETE'] = true;
		$_SESSION['EXPIRES'] = time() + 10;

		// Create new session without destroying the old one
		session_regenerate_id();
		// Grab current session ID and close both sessions to allow other scripts to use them
		$newSession = session_id();
		session_write_close();
		// Set session ID to the new one, and start it back up again

		session_id($newSession);
		session_start();
		
		// Now we unset the obsolete and expiration values for the session we want to keep
		unset($_SESSION['OBSOLETE']);
		unset($_SESSION['EXPIRES']);
		return true;
	}

	function validateSession() {
		if (isset($_SESSION['OBSOLETE']) && !isset($_SESSION['EXPIRES']) )
			return false;
		if (isset($_SESSION['EXPIRES']) && $_SESSION['EXPIRES'] < time())
			return false;

		return true;
	}
}

function output_html($text) {
	global $before_box, $Ajax, $messages;
	// Fatal errors are not send to error_handler,
	// so we must check the output
	if ($text && preg_match('/\bFatal error(<.*?>)?:(.*)/i', $text, $m)) {
		$Ajax->aCommands = array();  // Don't update page via ajax on errors
		$text = preg_replace('/\bFatal error(<.*?>)?:(.*)/i','', $text);
		$messages[] = array(E_ERROR, $m[2], null, null);
	}
	$Ajax->run();
	return  in_ajax() ? fmt_errors() : ($before_box.fmt_errors().$text);
}

//----------------------------------------------------------------------------------------

function kill_login() {
	session_unset();
	session_destroy();
	session_expire_browser_cookie();
}

//----------------------------------------------------------------------------------------

function login_fail() {
	global $path_to_root;

	header('HTTP/1.1 401 Authorization Required');
	echo "<center><br><br><font size='5' color='red'><b>"._('Incorrect Password').'<b></font><br><br>';
	echo '<b>' . _('The user and password combination is not valid for the system.') . '<b><br><br>';
	echo _('If you are not an authorized user, please contact your system administrator to obtain an account to enable you to use the system.');
	echo "<br><a href='".$path_to_root."/index.php'>"._('Try again').'</a>';
	echo '</center>';
	kill_login();
	die();
}

//----------------------------------------------------------------------------------------

/**
 * Fail closed when an authenticated session cannot be rotated.
 *
 * @return void
 */
function login_session_rotation_fail() {
	global $path_to_root;

	header('HTTP/1.1 500 Internal Server Error');
	echo '<center><br><br><b>'._('The secure login session could not be created.').'</b><br><br>';
	echo _('Please try again. If the problem continues, contact your system administrator.');
	echo "<br><a href='".$path_to_root."/index.php'>"._('Try again').'</a></center>';
	kill_login();
	die();
}

function check_faillog() {
	global $SysPrefs, $login_faillog;

	$user = $_SESSION['wa_current_user']->user;

	$_SESSION['wa_current_user']->login_attempt++;
	if (@$SysPrefs->login_delay && (@$login_faillog[$user][$_SERVER['REMOTE_ADDR']] >= @$SysPrefs->login_max_attempts) && (time() < $login_faillog[$user]['last'] + $SysPrefs->login_delay))
		return true;

	return false;
}

/*
	Ensure file is re-read on next request if php caching is active
*/
function cache_invalidate($filename) {
	if (function_exists('opcache_invalidate'))	// OpCode extension
		opcache_invalidate($filename);
}

/*
	Simple brute force attack detection is performed before connection to company database is open. Therefore access counters have to be stored in file.
	Login attempts counter is created for every new user IP, which partialy prevent DOS attacks.
*/
function write_login_filelog($login, $result) {
	global $login_faillog, $SysPrefs, $path_to_root;

	$user = $_SESSION['wa_current_user']->user;

	$ip = $_SERVER['REMOTE_ADDR'];

	if (!isset($login_faillog[$user][$ip]) || $result) // init or reset on successfull login
		$login_faillog[$user] = array($ip => 0, 'last' => '');

	if (!$result) {
		if ($login_faillog[$user][$ip] < @$SysPrefs->login_max_attempts) {

			$login_faillog[$user][$ip]++;
		} else {
			$login_faillog[$user][$ip] = 0; // comment out to restart counter only after successfull login.
			error_log(sprintf(_("Brute force attack on account '%s' detected. Access for non-logged users temporarily blocked."	), $login));
		}
		$login_faillog[$user]['last'] = time();
	}

	$msg = "<?php\n";
	$msg .= "/*\n";
	$msg .= "Login attempts info.\n";
	$msg .= "*/\n";
	$msg .= "\$login_faillog = " .var_export($login_faillog, true). ";\n";

	$filename = VARLIB_PATH.'/faillog.php';

	if ((!file_exists($filename) && is_writable(VARLIB_PATH)) || is_writable($filename)) {
		file_put_contents($filename, $msg);
		cache_invalidate($filename);
	}
}

//----------------------------------------------------------------------------------------

function check_page_security($page_security) {
	global $SysPrefs;
	
	$msg = '';
	
	if (!$_SESSION['wa_current_user']->check_user_access()) {
		// notification after upgrade from pre-2.2 version
		$msg = $_SESSION['wa_current_user']->old_db ? _('Security settings have not been defined for your user account.').'<br>'._('Please contact your system administrator.')	: _("Please remove \$security_groups and \$security_headings arrays from config.php file!");
	}
	elseif (!$SysPrefs->db_ok && !$_SESSION['wa_current_user']->can_access('SA_SOFTWAREUPGRADE')) 
		$msg = _('Access to application has been blocked until database upgrade is completed by system administrator.');
	
	if ($msg){
		display_error($msg);
		end_page(@$_REQUEST['popup']);
		kill_login();
		exit;
	}

	if (!$_SESSION['wa_current_user']->can_access_page($page_security)) {

		if (!in_ajax() && !headers_sent())
			http_response_code(403);
		echo '<center><br><br><br><b>';
		echo _('The security settings on your account do not permit you to access this function');
		echo '</b>';
		echo '<br><br><br><br></center>';
		end_page(@$_REQUEST['popup']);
		exit;
	}
	if (!$SysPrefs->db_ok && !in_array($page_security, array('SA_SOFTWAREUPGRADE', 'SA_OPEN', 'SA_BACKUP'))) {
		display_error(_('System is blocked after source upgrade until database is updated on System/Software Upgrade page'));
		end_page();
		exit;
	}

}

/**
 * Entry scripts that the bootstrap must not check against the area they declare before including session.inc.
 *
 * Each one either picks its final area only after the session has started (from the cart in the session or a
 * GET switch), or authorizes the request itself and answers in JSON. page() still checks the first group.
 * None of them outputs data before its own check. Paths are relative to the application root.
 *
 * @return array List of script paths with forward slashes
 */
function page_security_bootstrap_exempt_scripts() {
	return array(
		// Area refined after the session starts; page() checks the final area.
		'sales/sales_order_entry.php',
		'purchasing/po_entry_items.php',
		'inventory/adjustments.php',
		'inventory/transfers.php',
		'inventory/inquiry/stock_movements.php',
		'inventory/manage/items.php',
		'inventory/manage/item_categories.php',
		'modules/trade_finance/manage/sales_quotation_entry.php',
		// Declare SA_DENIED and enforce their own authorization with a JSON answer.
		'formula_designer_api.php',
		'hrm/employee_selector_search.php',
	);
}

/**
 * Return the requested entry script relative to the application root, or '' when it lies outside the root.
 *
 * @return string Script path with forward slashes, for example 'admin/backups.php'
 */
function page_security_requested_script() {
	if (empty($_SERVER['SCRIPT_FILENAME']))
		return '';
	$root = realpath(dirname(__FILE__).'/..');
	$script = realpath($_SERVER['SCRIPT_FILENAME']);
	if ($root === false || $script === false)
		return '';
	$root = str_replace('\\', '/', $root).'/';
	$script = str_replace('\\', '/', $script);
	if (strncasecmp($script, $root, strlen($root)) !== 0)
		return '';
	return substr($script, strlen($root));
}

/**
 * Tell whether check_page_security() would refuse the current user for the given area.
 *
 * Mirrors the four refusals of check_page_security(): account security not defined, database upgrade pending,
 * area not granted, and area blocked until the database upgrade.
 *
 * @param string $page_security Security area declared by the page
 * @return bool True when the request must be refused
 */
function page_security_request_is_refused($page_security) {
	global $SysPrefs;

	$user = $_SESSION['wa_current_user'];
	if (!$user->check_user_access())
		return true;
	if (!$SysPrefs->db_ok && !$user->can_access('SA_SOFTWAREUPGRADE'))
		return true;
	if (!$user->can_access_page($page_security))
		return true;
	return !$SysPrefs->db_ok && !in_array($page_security, array('SA_SOFTWAREUPGRADE', 'SA_OPEN', 'SA_BACKUP'), true);
}

/**
 * Enforce the security area a page declares, right after the session bootstrap.
 *
 * Code that runs before page() (downloads, exports, redirects, ajax actions) is then covered by the same check
 * as the page body. page() repeats the check as defence in depth. Pages without a declared area, SA_OPEN pages
 * and page_security_bootstrap_exempt_scripts() keep relying on page() and their own checks. A page that refines its
 * area after the session started calls this again with the final area, before it reads or prepares a document.
 *
 * @param mixed $page_security Security area the page declared before including session.inc
 * @param bool  $final         True when the page has refined its area, also on an exempt script
 * @return void Returns when access is allowed; otherwise renders the standard refusal and exits
 */
function enforce_declared_page_security($page_security, $final = false) {
	global $security_areas;

	if (!is_string($page_security) || $page_security === '' || $page_security === 'SA_OPEN')
		return;
	if (!$final && in_array(page_security_requested_script(), page_security_bootstrap_exempt_scripts(), true))
		return;
	// Extension pages declare areas that exist only once the extensions have registered them.
	if (!isset($security_areas[$page_security]))
		add_access_extensions();
	if (!page_security_request_is_refused($page_security))
		return;

	if (!in_ajax() && !headers_sent())
		http_response_code(403);
	// page() runs check_page_security(), which renders the refusal inside the normal page frame and exits.
	page(_('Access denied'), !empty($_REQUEST['popup']));
	end_page(!empty($_REQUEST['popup']));
	exit;
}
/*
	Helper function for setting page security level depeding on
	GET start variable and/or some value stored in session variable.
	Before the call $page_security should be set to default page_security value.
*/
function set_page_security($value=null, $trans = array(), $gtrans = array()) {
	global $page_security;

	// first check is this is not start page call
	foreach($gtrans as $key => $area)
		if (isset($_GET[$key])) {
			$page_security = $area;
			return;
		}

	// Preserve the empty-string key used by PHP for an absent session value.
	$value = $value ?? '';
	if (isset($trans[$value])) {
		$page_security = $trans[$value];
		return;
	}
}

//-----------------------------------------------------------------------------
//	Removing magic quotes from nested arrays/variables
//
function strip_quotes($data) {
	if(version_compare(phpversion(), '5.4', '<') && get_magic_quotes_gpc()) {
		if(is_array($data)) {
			foreach($data as $k => $v) {
				$data[$k] = strip_quotes($data[$k]);
			}
		}
		else
			return stripslashes($data);
	}
	return $data;
}

/*
	htmlspecialchars does not support certain encodings.
	ISO-8859-2 fortunately has the same special characters positions as 
	ISO-8859-1, so fix is easy. If any other unsupported encoding is used,
	add workaround here.
*/
function html_specials_encode($str) {
	return htmlspecialchars($str, ENT_QUOTES, $_SESSION['language']->encoding=='iso-8859-2' ? 'ISO-8859-1' : $_SESSION['language']->encoding);
}

function html_cleanup(&$parms) {
	foreach($parms as $name => $value) {
		if (is_array($value))
			html_cleanup($parms[$name]);
		else
			$parms[$name] = html_specials_encode($value);
	}
	reset($parms); // needed for direct key() usage later throughout the sources
}

//============================================================================
//
//
function login_timeout() {
	// skip timeout on logout page
	if ($_SESSION['wa_current_user']->logged) {
		$tout = $_SESSION['wa_current_user']->timeout;
		if ($tout && (time() > $_SESSION['wa_current_user']->last_act + $tout))
			$_SESSION['wa_current_user']->logged = false;
		$_SESSION['wa_current_user']->last_act = time();
	}
}

//============================================================================
if (!isset($path_to_root))
	$path_to_root = '.';

// Prevent register_globals vulnerability
if (isset($_GET['path_to_root']) || isset($_POST['path_to_root']))
	die('Restricted access');

// Direct page links bypass index.php. Start the wizard before loading company or login state.
if (PHP_SAPI !== 'cli' && !file_exists($path_to_root.'/config_db.php')) {
	header('Location: '.$path_to_root.'/install/index.php', true, 303);
	exit;
}

include_once($path_to_root.'/includes/errors.inc');
// colect all error msgs
set_error_handler('error_handler' /*, errtypes */);
set_exception_handler('exception_handler');

include_once($path_to_root.'/includes/current_user.inc');
include_once($path_to_root.'/NotrinosERP.php');
include_once($path_to_root.'/admin/db/security_db.inc');
include_once($path_to_root.'/includes/lang/language.inc');
include_once($path_to_root.'/config_db.php');
if (!defined('SECURE_ONLY'))
	define('SECURE_ONLY', null);
include_once($path_to_root.'/includes/ajax.inc');
include_once($path_to_root.'/includes/ui/ui_msgs.inc');
include_once($path_to_root.'/includes/prefs/sysprefs.inc');

include_once($path_to_root.'/includes/hooks.inc');
//
// include all extensions hook files. A hooks.php that would redeclare a name already taken is not loaded, so the
// clash cannot stop every page; Install/Activate Extensions shows why (src/Core/Extension/ExtensionIsolation.php).
//
foreach ($installed_extensions as $ext) {
	$extension_hooks_file = \Notrinos\Core\Extension\ExtensionIsolation::admit($ext, $path_to_root);
	if ($extension_hooks_file !== null)
		include_once($extension_hooks_file);
}
unset($extension_hooks_file);

ini_set('session.gc_maxlifetime', 36000); // moved from below.

$Session_manager = new SessionManager();
$Session_manager->sessionStart('Notrinos'.md5(dirname(__FILE__)), 0, '/', null, SECURE_ONLY);

$_SESSION['SysPrefs'] = new sys_prefs();

$SysPrefs = &$_SESSION['SysPrefs'];

//----------------------------------------------------------------------------------------
// set to reasonable values if not set in config file (pre-2.3.12 installations)

if ((!isset($SysPrefs->login_delay)) || ($SysPrefs->login_delay < 0))
	$SysPrefs->login_delay = 10;

if ((!isset($SysPrefs->login_max_attempts)) || ($SysPrefs->login_max_attempts < 0))
	$SysPrefs->login_max_attempts = 3; 

if ($SysPrefs->go_debug > 0)
	$cur_error_level = -1;
else
	$cur_error_level = E_USER_WARNING|E_USER_ERROR|E_USER_NOTICE;

error_reporting($cur_error_level);
ini_set('display_errors', 'On');

if ($SysPrefs->error_logfile != '') {
	ini_set('error_log', $SysPrefs->error_logfile);
	ini_set('ignore_repeated_errors', 'On');
	ini_set('log_errors', 'On');
}

/*
	Uncomment the setting below when using NotrinosERP on shared hosting
	to avoid unexpeced session timeouts.
	Make sure this directory exists and is writable!
*/
// ini_set('session.save_path', VARLIB_PATH.'/');

// ini_set('session.gc_maxlifetime', 36000); // 10hrs - moved to before session_manager

hook_session_start(@$_POST['company_login_name']);

// this is to fix the 'back-do-you-want-to-refresh' issue - thanx PHPFreaks
header('Cache-control: private');

get_text_init();

if ($SysPrefs->login_delay > 0 && file_exists(VARLIB_PATH.'/faillog.php'))
	include_once(VARLIB_PATH.'/faillog.php');

// Page Initialisation
if (isset($dflt_lang) && isset($installed_languages)) {
	if (!isset($_SESSION['wa_current_user']) || !$_SESSION['wa_current_user']->logged_in()
		|| !isset($_SESSION['language']) || !method_exists($_SESSION['language'], 'set_language'))
	{
		$l = array_search_value($dflt_lang, $installed_languages, 'code');
		$_SESSION['language'] = new language($l['name'], $l['code'], $l['encoding'],
	 	(isset($l['rtl']) && $l['rtl'] === true) ? 'rtl' : 'ltr');
	}

	$_SESSION['language']->set_language($_SESSION['language']->code);
}

include_once($path_to_root.'/includes/access_levels.inc');
include_once($path_to_root.'/version.php');
// Class autoloading: composer.json maps Notrinos\<Area>\<Name> to src/<Area>/<Name>.php (PSR-4)
require_once($path_to_root.'/vendor/autoload.php');
include_once($path_to_root.'/includes/main.inc');
include_once($path_to_root.'/includes/session_registry.inc');
include_once($path_to_root.'/includes/tracking/tracking_session_draft_authority.inc');
include_once($path_to_root.'/includes/app_entries.inc');
include_once($path_to_root.'/includes/approval/approval_workflow.inc');

// Audit trail: the shared domain audit store, used by writers in every module
include_once($path_to_root.'/includes/db/domain_audit_db.inc');

// Approval registrations: the sales registration loads here, the other modules' registrations on first use
include_once($path_to_root.'/includes/approval/approval_registrations.inc');

// Notification system: the core providers load on the first use of the manager (the notification bell)
include_once($path_to_root.'/includes/notification_manager.inc');

// Ajax communication object
$Ajax = new Ajax();

// js/php validation rules container
$Validate = array();
// bindings for editors
$Editors = array();
// page help. Currently help for function keys.
$Pagehelp = array();

$Refs = new references();

/**
 * Get the singleton ApprovalWorkflow service instance.
 *
 * Creates an ApprovalWorkflow bound to the current session user's role and ID.
 * The instance is cached per-request to avoid repeated construction.
 *
 * @return ApprovalWorkflow
 */
function get_approval_workflow_service()
{
	static $instance = null;
	if ($instance === null) {
		$role_id = isset($_SESSION['wa_current_user']) ? (int)$_SESSION['wa_current_user']->access : 0;
		$user_id = isset($_SESSION['wa_current_user']) ? (int)$_SESSION['wa_current_user']->user : 0;
		$instance = new ApprovalWorkflow($role_id, $user_id);
	}
	return $instance;
}

// intercept all output to destroy it in case of ajax call
register_shutdown_function('end_flush');
ob_start('output_html',0);

if (!isset($_SESSION['wa_current_user']))
	$_SESSION['wa_current_user'] = new current_user();

html_cleanup($_GET);
html_cleanup($_POST);
html_cleanup($_REQUEST);
html_cleanup($_SERVER);

// logout.php is the only page we should have always 
// accessable regardless of access level and current login status.
if (!defined('FA_LOGOUT_PHP_FILE')){

	login_timeout();

	if (!$_SESSION['wa_current_user']->old_db && file_exists($path_to_root . '/company/'.user_company().'/installed_extensions.php'))
		include($path_to_root . '/company/'.user_company().'/installed_extensions.php');

	install_hooks();

	if (!$_SESSION['wa_current_user']->logged_in()) {
		if (isset($_GET['reset']) || isset($_POST['email_entry_field']) || isset($_POST['SubmitReset'])) {
			session_log_security_event('denied_legacy_password_reset');
			include($path_to_root.'/access/password_reset.php');
			exit();
		}
		// Show login screen
		if (!isset($_POST['user_name_entry_field']) or $_POST['user_name_entry_field'] == '') {
			// strip ajax marker from uri, to force synchronous page reload
			$_SESSION['timeout'] = array( 'uri'=>preg_replace('/JsHttpRequest=(?:(\d+)-)?([^&]+)/s', '', html_specials_encode($_SERVER['REQUEST_URI'])), 'post' => $_POST);
			if (in_ajax())
				$Ajax->popup($path_to_root.'/access/timeout.php');
			else
				include($path_to_root.'/access/login.php');
			exit;
		}
		elseif (!csrf_token_is_valid()) {
			// A sign-in must come from the login form this session rendered (end_form() adds the session token). A forged
			// or stale post is refused before any credential check, is not a failed attempt and none of its fields are kept.
			session_log_security_event('denied_login_form_token');
			if (!isset($_SESSION['timeout']))
				$_SESSION['timeout'] = array('uri' => preg_replace('/JsHttpRequest=(?:(\d+)-)?([^&]+)/s', '', html_specials_encode($_SERVER['REQUEST_URI'])), 'post' => array());
			$login_form_expired = true;
			include($path_to_root.'/access/login.php');
			exit;
		}
		else {
			if (isset($_POST['company_login_nickname']) && !isset($_POST['company_login_name'])) {
				for ($i = 0; $i < count($db_connections); $i++) {
					if ($db_connections[$i]['name'] == $_POST['company_login_nickname']) {
						$_POST['company_login_name'] = $i;
						unset($_POST['company_login_nickname']);
						break 1; // cannot pass variables to break from PHP v5.4 onwards
					}
				}
			}
			$succeed = isset($db_connections[$_POST['company_login_name']]) && $_SESSION['wa_current_user']->login($_POST['company_login_name'], $_POST['user_name_entry_field'], $_POST['password']);
			if ($succeed) {
				if (!$Session_manager->regenerateSession(true)) {
					session_log_security_event('denied_login_session_rotation_failed');
					login_session_rotation_fail();
				}
				session_log_security_event('login_session_rotated');
				$registry_result = session_registry_register_current_session();
				if ($registry_result === false) {
					session_log_security_event('denied_login_session_registration_failed');
					login_session_rotation_fail();
				}
			}
			// select full vs fallback ui mode on login
			$_SESSION['wa_current_user']->ui_mode = $_POST['ui_mode'];
			if (!$succeed) {
			// Incorrect password
				if (isset($_SESSION['timeout'])) {
					include($path_to_root.'/access/login.php');
					exit;
				}
				else
					login_fail();
			}
			elseif(isset($_SESSION['timeout']) && !$_SESSION['timeout']['post']) {
				// in case of GET request redirect to avoid confirmation dialog 
				// after return from menu option
				header('HTTP/1.1 307 Temporary Redirect');
				header('Location: '.$_SESSION['timeout']['uri']);
				exit();
			}
			$lang = &$_SESSION['language'];
			$lang->set_language($_SESSION['language']->code);
		}
	}
	else {
		set_global_connection();

		db_set_encoding($_SESSION['language']->encoding);

		$SysPrefs->refresh();
		$registry_result = session_registry_validate_current_session();
		if ($registry_result === false) {
			session_log_security_event('denied_session_invalid_or_revoked');
			header('HTTP/1.1 401 Authorization Required');
			kill_login();
			header('Location: '.$path_to_root.'/index.php');
			exit;
		}

		if ($_SERVER['REQUEST_METHOD'] == 'POST' && !check_csrf_token()) {
			$post_keys = array_keys($_POST);
			$_POST = array();
			$_FILES = array();
			foreach ($post_keys as $post_key)
				unset($_REQUEST[$post_key]);
			$Ajax->activate('_page_body');
		}
	}

	// DIM-APR-002: a native report script is a report entry point too, not only
	// a file reached through prn_redirect.php. Enforce its declared area before
	// the report reads any parameter or aggregate. prn_redirect.php/lists keep
	// SA_OPEN and are gated by the central report registry instead.
	if (isset($page_security) && is_string($page_security) && $page_security !== ''
		&& $page_security !== 'SA_OPEN'
		&& isset($_SERVER['SCRIPT_FILENAME'])) {
		include_once($path_to_root.'/reporting/includes/report_access_scope.inc');
		if (report_access_request_is_report_script($_SERVER['SCRIPT_FILENAME']))
			report_access_enforce_report_script($_SERVER['SCRIPT_FILENAME'], $page_security);
	}

	// Check for extension and module changes after SysPrefs are loaded from DB,
	// so init() has access to use_manufacturing, use_fixed_assets and the module switches.
	$installed_extensions_signature = md5(serialize(array($installed_extensions, array_keys(module_registry()),
		get_company_pref('payroll_pro'), \Notrinos\Payroll\PayrollPro::available())));
	if (!isset($_SESSION['installed_extensions_signature'])
		|| $_SESSION['installed_extensions_signature'] !== $installed_extensions_signature) {
		$_SESSION['installed_extensions_signature'] = $installed_extensions_signature;
		if (isset($_SESSION['App'])) {
			$selected_application_id = isset($_SESSION['App']->selected_application)
				? $_SESSION['App']->selected_application
				: '';
			$_SESSION['App']->init();
			if ($selected_application_id != '' && $_SESSION['App']->get_application($selected_application_id))
				$_SESSION['App']->selected_application = $selected_application_id;
			else
				$_SESSION['App']->selected_application = user_startup_tab();
		}
	}

	if (!isset($_SESSION['App'])) {
		$_SESSION['App'] = new NotrinosErp();
		$_SESSION['App']->init();
	}

	// DIM-LFC-001 B08: register this session's live drafts (Dimension references) before the session is written.
	// Registered after end_flush, so an aborted transaction is rolled back first. Failure fails closed.
	if ($_SESSION['wa_current_user']->logged_in() && !defined('FA_LOGOUT_PHP_FILE'))
		register_shutdown_function('dimension_session_draft_shutdown');

	// The core notification providers register on the first use of the manager (notification_manager.inc).
	if ($_SESSION['wa_current_user']->logged_in()) {
		// Check the declared area before any page code runs, not only inside page().
		enforce_declared_page_security(isset($page_security) ? $page_security : null);
		if (!\Notrinos\Core\CompanyWorkflows::pageAvailable(page_security_requested_script())) {
			http_response_code(404);
			header('Cache-Control: no-store');
			header('Content-Type: text/plain');
			echo _('This page is unavailable. Ask an administrator to configure or enable the module in Company Setup.');
			exit;
		}
	}
}

// POST vars cleanup needed for direct reuse.
// We quote all values later with db_escape() before db update.
$_POST = strip_quotes($_POST);
