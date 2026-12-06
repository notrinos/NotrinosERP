<?php
/**
 * Shared browser-route steps of the HRM pages that need an identity step-up or a one-time intent.
 *
 * The identifier pages (request, evidence, promotion, supersession), the Person bank-account pages
 * (request, evidence, promotion, supersession) and the bank payment election page each keep their own
 * route file with their own limits, session keys, action classes and flash messages. Those files call
 * the steps here, so the callback parser, the attempt limit, the step-up proof kept in the session,
 * the confirm token, the one-time intents and the local redirects exist once.
 *
 * Nothing here stores target identifier or bank material: the session keeps only ids, row versions,
 * the action class and hash, and expiry times.
 */
require_once(__DIR__.'/../../includes/value_helpers.inc');

/**
 * Is a user signed in, and does the route's permission check allow them?
 *
 * @param string $permission_function Name of the module permission check, such as
 *        `hrm_identifier_verification_request_permission`
 * @return bool False when no user is signed in or the check is not loaded
 */
function hrm_step_up_route_signed_in_with($permission_function)
{
    return isset($_SESSION['wa_current_user']) && is_object($_SESSION['wa_current_user'])
        && method_exists($_SESSION['wa_current_user'],'logged_in') && $_SESSION['wa_current_user']->logged_in()
        && function_exists($permission_function)
        && call_user_func($permission_function);
}

/**
 * Parse an identity-provider callback query exactly.
 *
 * Only `state` with `code`, or `state` with `error` and an optional `error_description`, is accepted.
 * Employee, action and return parameters are refused, so the browser cannot choose what the
 * callback acts on or where it goes next.
 *
 * @param string $method HTTP method; only GET is accepted
 * @param string $raw_query Raw query string
 * @param int $max_query_bytes Longest accepted query string
 * @param int $max_code_bytes Longest accepted authorization code
 * @return array|false array('kind'=>'code','state','code') or array('kind'=>'error','state','error')
 */
function hrm_step_up_route_parse_callback($method,$raw_query,$max_query_bytes,$max_code_bytes)
{
    if ($method!=='GET'||!is_string($raw_query)||$raw_query===''||strlen($raw_query)>$max_query_bytes) return false;
    $values=array();
    foreach(explode('&',$raw_query) as $pair){
        if($pair==='') return false; $parts=explode('=',$pair,2); if(count($parts)!==2)return false;
        $key=decode_url_component($parts[0],false);
        $value=decode_url_component($parts[1],false);
        if($key===false||$value===false||!in_array($key,array('state','code','error','error_description'),true)||isset($values[$key]))return false;
        $values[$key]=$value;
    }
    if(!isset($values['state'])||preg_match('/^[A-Za-z0-9_-]{43}$/D',(string)$values['state'])!==1)return false;
    $has_code=isset($values['code']);$has_error=isset($values['error']);if($has_code===$has_error)return false;
    if($has_code){
        if(count($values)!==2||strlen((string)$values['code'])<1||strlen((string)$values['code'])>$max_code_bytes
            ||preg_match('/[\x00-\x20\x7f]/',(string)$values['code']))return false;
        return array('kind'=>'code','state'=>(string)$values['state'],'code'=>(string)$values['code']);
    }
    if(count($values)>3||strlen((string)$values['error'])<1||strlen((string)$values['error'])>64
        ||preg_match('/^[A-Za-z0-9_.-]+$/D',(string)$values['error'])!==1)return false;
    if(isset($values['error_description'])&&(strlen((string)$values['error_description'])>256
        ||preg_match('/[\x00-\x1f\x7f]/',(string)$values['error_description'])))return false;
    return array('kind'=>'error','state'=>(string)$values['state'],'error'=>(string)$values['error']);
}

/**
 * Count one callback attempt in the session and say whether it is still within the limit.
 *
 * @param string $attempt_key Session key of the route's attempt counter
 * @param int $max_attempts Attempts allowed in one window
 * @param int $window_seconds Window length in seconds
 * @param int|null $now Unix time, or null for the current time
 * @return bool
 */
function hrm_step_up_route_consume_attempt($attempt_key,$max_attempts,$window_seconds,$now=null)
{
    $now=$now===null?time():(int)$now;if($now<=0)return false;
    $entry=isset($_SESSION[$attempt_key])&&is_array($_SESSION[$attempt_key])
        ?$_SESSION[$attempt_key]:array('window_start'=>$now,'count'=>0);
    if(!isset($entry['window_start'],$entry['count'])||(int)$entry['window_start']<=0
        ||$now-(int)$entry['window_start']>=$window_seconds)$entry=array('window_start'=>$now,'count'=>0);
    $entry['count']=(int)$entry['count']+1;$_SESSION[$attempt_key]=$entry;
    return $entry['count']<=$max_attempts;
}

/**
 * Return the running script path when it is the route's own page.
 *
 * @param string $script_name Running script path, such as $_SERVER['SCRIPT_NAME']
 * @param string $page_suffix The page's path from the web root, such as `/hrm/manage/identifier_supersession.php`
 * @return string|false
 */
function hrm_step_up_route_page_path($script_name,$page_suffix)
{
    return is_string($script_name)&&substr($script_name,-strlen($page_suffix))===$page_suffix?$script_name:false;
}

/**
 * Build the local address the route returns to after a step.
 *
 * @param string|false $page_path Result of hrm_step_up_route_page_path()
 * @param mixed $employee_ref Employee reference
 * @param string $parameter Query parameter that carries the outcome, such as `step_up` or `promotion`
 * @param string $result Outcome
 * @param array $outcomes Allowed outcomes; anything else becomes `failed`
 * @return string|false
 */
function hrm_step_up_route_local_path($page_path,$employee_ref,$parameter,$result,$outcomes)
{
    $employee_ref=parse_employee_reference($employee_ref);
    if($page_path===false||$employee_ref===false)return false;
    $status=in_array($result,$outcomes,true)?$result:'failed';
    return $page_path.'?employee_id='.rawurlencode($employee_ref).'&'.$parameter.'='.$status;
}

/**
 * Send a 303 redirect to a local address.
 *
 * @param string|false $location Local address
 * @return bool False when there is no address or headers were already sent
 */
function hrm_step_up_route_redirect($location)
{
    if($location===false||headers_sent())return false;
    header('HTTP/1.1 303 See Other');header('Location: '.$location);return true;
}

/**
 * Keep the proof of a finished step-up in the session, without any target material.
 *
 * @param string $session_key Session key of the route's proof
 * @param array $result Step-up result with status `assured`
 * @param array $action_classes Action classes this route accepts
 * @param array $object_fields Integer fields that name the target, such as `identifier_id` and `identifier_row_version`
 * @param int $ttl Seconds the proof stays valid
 * @param int|null $now Unix time, or null for the current time
 * @return bool
 */
function hrm_step_up_route_bind_assured($session_key,$result,$action_classes,$object_fields,$ttl,$now=null)
{
    $now=$now===null?time():(int)$now;
    if(!is_array($result)||($result['status']??'')!=='assured'||$now<=0)return false;
    foreach(array_merge(array('session_id','employee_ref'),$object_fields,array('action_class','action_hash','assurance_event_id')) as $field)
        if(!isset($result[$field]))return false;
    if(!in_array((string)$result['action_class'],$action_classes,true)
        ||preg_match('/^[a-f0-9]{64}$/D',(string)$result['action_hash'])!==1)return false;
    $proof=array('session_id'=>(int)$result['session_id'],'employee_ref'=>(string)$result['employee_ref']);
    foreach($object_fields as $field)
        $proof[$field]=(int)$result[$field];
    $proof['action_class']=(string)$result['action_class'];
    $proof['action_hash']=(string)$result['action_hash'];
    $proof['assurance_event_id']=(int)$result['assurance_event_id'];
    $proof['expires_at_epoch']=$now+$ttl;
    $_SESSION[$session_key]=$proof;
    return true;
}

/**
 * Return the step-up proof for this employee, signed-in session and action, while it is valid.
 *
 * @param string $session_key Session key of the route's proof
 * @param array $action_classes Action classes this route accepts
 * @param mixed $employee_ref Employee reference
 * @param int|null $now Unix time, or null for the current time
 * @return array|false
 */
function hrm_step_up_route_assured($session_key,$action_classes,$employee_ref,$now=null)
{
    $now=$now===null?time():(int)$now;$employee_ref=parse_employee_reference($employee_ref);
    $row=isset($_SESSION[$session_key])?$_SESSION[$session_key]:false;
    if(!is_array($row)||$employee_ref===false||$now<=0||(int)($row['expires_at_epoch']??0)<=$now
        ||(string)($row['employee_ref']??'')!==$employee_ref
        ||(int)($row['session_id']??0)!==current_security_session_id_or_zero()
        ||!in_array((string)($row['action_class']??''),$action_classes,true))return false;
    return $row;
}

/**
 * Issue the one-time token of the confirm form shown after a step-up; only its hash is kept.
 *
 * @param string $session_key Session key of the route's confirm token
 * @param array $assured Step-up proof from hrm_step_up_route_assured()
 * @param int $ttl Seconds the token stays valid
 * @param int|null $now Unix time, or null for the current time
 * @return string|false 43-character token
 */
function hrm_step_up_route_issue_confirm_csrf($session_key,$assured,$ttl,$now=null)
{
    $now=$now===null?time():(int)$now;if(!is_array($assured)||$now<=0)return false;
    try{$bytes=random_bytes(32);}catch(Exception $e){return false;}$token=rtrim(strtr(base64_encode($bytes),'+/','-_'),'=');
    if(preg_match('/^[A-Za-z0-9_-]{43}$/D',$token)!==1)return false;
    $_SESSION[$session_key]=array('hash'=>hash('sha256',$token),'action_hash'=>(string)$assured['action_hash'],
        'session_id'=>(int)$assured['session_id'],'expires_at_epoch'=>$now+$ttl);return $token;
}

/**
 * Use up the confirm token; it is removed whether or not it matches.
 *
 * @param string $session_key Session key of the route's confirm token
 * @param array $assured Step-up proof from hrm_step_up_route_assured()
 * @param string $token Token sent by the form
 * @param int|null $now Unix time, or null for the current time
 * @return bool
 */
function hrm_step_up_route_consume_confirm_csrf($session_key,$assured,$token,$now=null)
{
    $now=$now===null?time():(int)$now;$row=isset($_SESSION[$session_key])?$_SESSION[$session_key]:false;
    unset($_SESSION[$session_key]);
    return is_array($assured)&&is_array($row)&&is_string($token)&&preg_match('/^[A-Za-z0-9_-]{43}$/D',$token)===1
        &&(int)$row['expires_at_epoch']>$now&&(int)$row['session_id']===(int)$assured['session_id']
        &&hash_equals((string)$row['action_hash'],(string)$assured['action_hash'])&&hash_equals((string)$row['hash'],hash('sha256',$token));
}

/**
 * Issue a one-time intent token for a candidate shown on the page; expired intents are dropped first.
 *
 * @param string $session_key Session key of the route's intents
 * @param mixed $employee_ref Employee reference
 * @param array $candidate Candidate with a positive value for each field
 * @param array $candidate_fields Integer fields kept with the intent
 * @param int $max_intents Most open intents at one time
 * @param int $ttl Seconds an intent stays valid
 * @param int|null $now Unix time, or null for the current time
 * @return string|false 43-character token
 */
function hrm_step_up_route_issue_intent($session_key,$employee_ref,$candidate,$candidate_fields,$max_intents,$ttl,$now=null)
{
    $now = $now === null ? time() : (int)$now;
    $employee_ref = parse_employee_reference($employee_ref);
    if ($employee_ref === false || !is_array($candidate) || $now <= 0) return false;
    foreach ($candidate_fields as $key)
        if (!isset($candidate[$key]) || (int)$candidate[$key] <= 0) return false;
    if (!isset($_SESSION[$session_key]) || !is_array($_SESSION[$session_key]))
        $_SESSION[$session_key] = array();
    foreach ($_SESSION[$session_key] as $intent_key => $intent_row) {
        if (!is_array($intent_row) || !isset($intent_row['expires_at_epoch']) || (int)$intent_row['expires_at_epoch'] <= $now)
            unset($_SESSION[$session_key][$intent_key]);
    }
    if (count($_SESSION[$session_key]) >= $max_intents)
        return false;
    try { $bytes = random_bytes(32); } catch (Exception $e) { return false; }
    $token = rtrim(strtr(base64_encode($bytes), '+/', '-_'), '=');
    if (preg_match('/^[A-Za-z0-9_-]{43}$/D', $token) !== 1) return false;
    $intent = array('employee_ref'=>$employee_ref);
    foreach ($candidate_fields as $key)
        $intent[$key] = (int)$candidate[$key];
    $intent['expires_at_epoch'] = $now+$ttl;
    $_SESSION[$session_key][hash('sha256',$token)] = $intent;
    return $token;
}

/**
 * Use up a one-time intent token; it is removed whether or not it matches.
 *
 * @param string $session_key Session key of the route's intents
 * @param mixed $employee_ref Employee reference
 * @param string $token Token sent by the form
 * @param int|null $now Unix time, or null for the current time
 * @return array|false The stored intent
 */
function hrm_step_up_route_consume_intent($session_key,$employee_ref,$token,$now=null)
{
    $now = $now === null ? time() : (int)$now;
    $employee_ref = parse_employee_reference($employee_ref);
    if ($employee_ref === false || !is_string($token) || preg_match('/^[A-Za-z0-9_-]{43}$/D',$token)!==1 || $now <= 0)
        return false;
    $key = hash('sha256',$token);
    $row = isset($_SESSION[$session_key][$key]) ? $_SESSION[$session_key][$key] : false;
    unset($_SESSION[$session_key][$key]);
    if (!is_array($row) || (string)$row['employee_ref'] !== $employee_ref || (int)$row['expires_at_epoch'] <= $now)
        return false;
    return $row;
}

/**
 * Take the route's flash message for this employee; it is removed either way.
 *
 * @param string $session_key Session key of the route's flash message
 * @param mixed $employee_ref Employee reference
 * @return array|false
 */
function hrm_step_up_route_take_flash($session_key,$employee_ref)
{
    $employee_ref=parse_employee_reference($employee_ref);
    $row=isset($_SESSION[$session_key])?$_SESSION[$session_key]:false;
    unset($_SESSION[$session_key]);
    return is_array($row)&&$employee_ref!==false&&(string)$row['employee_ref']===$employee_ref?$row:false;
}
