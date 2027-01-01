<?php
/** HRM-LVE-001 governed leave policy, immutable movement ledger and integration commands. */
require_once(__DIR__.'/../../../includes/value_helpers.inc');
include_once(dirname(__FILE__).'/../leave/hrm_leave_contract.inc');
include_once(dirname(__FILE__).'/hrm_time_governance_db.inc');
include_once(dirname(__FILE__).'/payroll_element_governance_db.inc');

/**
 * Check fresh leave metadata; an unproven positive retains the legacy LIKE path.
 *
 * Exact, byte-confirmed names imply the three LIKE matches only for prefixes
 * without SQL quoting/escape characters. Views retain the original presence-only
 * meaning. Nothing here certifies schema integrity or survives this invocation.
 * The optional probe must not invoke the driver's debug error/rollback handler;
 * restore debug before running the original checks, including on probe failure.
 *
 * @return bool
 */
function hrm_lve_001_tables_ready() {
    global $db_connections, $SysPrefs;

    if (!function_exists('db_table_exists'))
        return false;

    $company = isset($_SESSION['wa_current_user']->cur_con) ? $_SESSION['wa_current_user']->cur_con : 0;
    $prefix = isset($db_connections[$company]['tbpref']) ? $db_connections[$company]['tbpref'] : null;
    if (is_string($prefix) && preg_match('/^[a-zA-Z0-9_%]*$/D', $prefix)
        && is_object($SysPrefs) && isset($SysPrefs->go_debug)) {
        $checks = array();
        foreach (array('hrm_leave_policy_versions', 'hrm_leave_movements', 'hrm_leave_request_receipts') as $table) {
            $name = db_escape($prefix.$table);
            $checks[] = 'EXISTS (SELECT 1 FROM information_schema.TABLES'
                .' WHERE TABLE_SCHEMA=DATABASE() AND BINARY TABLE_SCHEMA=BINARY DATABASE()'
                .' AND TABLE_NAME='.$name.' AND BINARY TABLE_NAME=BINARY '.$name.')';
        }
        $result = false;
        $debug = $SysPrefs->go_debug;
        try {
            $SysPrefs->go_debug = 0;
            $result = @db_query('SELECT '.implode(' AND ', $checks).' AS leave_tables_ready');
        } catch (Exception $exception) {
            // An optional metadata failure is not a readiness decision.
        } finally {
            $SysPrefs->go_debug = $debug;
        }
        if ($result && db_num_rows($result) === 1) {
            $row = db_fetch_row($result);
            if (is_array($row) && isset($row[0]) && ($row[0] === 1 || $row[0] === '1'))
                return true;
        }
    }

    return db_table_exists('hrm_leave_policy_versions')
        && db_table_exists('hrm_leave_movements')
        && db_table_exists('hrm_leave_request_receipts');
}
function hrm_lve_001_insert_idempotent($table,$id_col,$hash_col,$hash,$sql,&$error){
	$q=db_query('SELECT '.$id_col.','.$hash_col.' FROM '.TB_PREF.$table.' WHERE '.$hash_col.'='.db_escape($hash).' LIMIT 2 FOR UPDATE');
	if(!$q||db_num_rows($q)>1){
		$error='idempotency_state_invalid';
		return false;
	}
	if(db_num_rows($q)===1){
		$r=db_fetch_assoc($q);
		return (int)$r[$id_col];
	}
	if(!db_query($sql,'could not append HRM-LVE-001 custody')){
		$error='insert_failed';
		return false;
	}
	return (int)db_insert_id();
}
function hrm_lve_001_direct_balance_write_allowed(){return !hrm_lve_001_tables_ready()||!empty($GLOBALS['hrm_lve_001_projection_write']);}
function hrm_lve_001_with_projection_write($callable){$old=!empty($GLOBALS['hrm_lve_001_projection_write']);$GLOBALS['hrm_lve_001_projection_write']=true;try{return $callable();}finally{$GLOBALS['hrm_lve_001_projection_write']=$old;}}
function hrm_lve_001_terminal_status_write_allowed(){return !hrm_lve_001_tables_ready()||!empty($GLOBALS['hrm_lve_001_terminal_status_authorized']);}
function hrm_lve_001_with_terminal_status_write($callable){$old=!empty($GLOBALS['hrm_lve_001_terminal_status_authorized']);$GLOBALS['hrm_lve_001_terminal_status_authorized']=true;try{return $callable();}finally{$GLOBALS['hrm_lve_001_terminal_status_authorized']=$old;}}

/** Server-derived Worker/Employment/Assignment/Legal Entity scope; caller scope is never trusted. */
function hrm_lve_001_resolve_employee_scope($employee_id,$as_of,$for_update=false,&$error=null){
 $error=null;$d=hrm_tim_001_date($as_of);if(trim((string)$employee_id)===''||$d===false){$error='employee_scope_invalid';return false;}$de=db_escape($d);
 $sql='SELECT m.worker_id,m.employee_id,h.employment_id,h.legal_entity_id,h.start_date,a.assignment_id,a.grade_id,a.legacy_grade_id,a.work_location_id,c.legacy_employment_type '
  .'FROM '.TB_PREF.'hrm_employee_worker_map m INNER JOIN '.TB_PREF.'hrm_employments h ON h.worker_id=m.worker_id INNER JOIN '.TB_PREF.'hrm_assignments a ON a.employment_id=h.employment_id '
  .'LEFT JOIN '.TB_PREF.'hrm_contracts c ON c.employment_id=h.employment_id AND (c.effective_from IS NULL OR c.effective_from<='.$de.') AND (c.effective_to IS NULL OR c.effective_to>='.$de.') '
  .'WHERE m.employee_id='.db_escape((string)$employee_id).' AND m.retired_at IS NULL AND (h.start_date IS NULL OR h.start_date<='.$de.') AND (h.end_date IS NULL OR h.end_date>='.$de.') '
  .'AND (a.effective_from IS NULL OR a.effective_from<='.$de.') AND (a.effective_to IS NULL OR a.effective_to>='.$de.') LIMIT 2'.($for_update?' FOR UPDATE':'');
 $q=db_query($sql,'could not resolve HRM-LVE-001 employee scope');if(!$q||db_num_rows($q)!==1){$error='employee_scope_ambiguous_or_missing';return false;}$r=db_fetch_assoc($q);
 foreach(array('worker_id','employment_id','legal_entity_id','assignment_id') as $k)if((int)$r[$k]<=0){$error='employee_scope_incomplete';return false;}
 return array('employee_id'=>(string)$r['employee_id'],'worker_id'=>(int)$r['worker_id'],'employment_id'=>(int)$r['employment_id'],
   'assignment_id'=>(int)$r['assignment_id'],'legal_entity_id'=>(int)$r['legal_entity_id'],'employment_start'=>(string)$r['start_date'],
   'grade_id'=>empty($r['grade_id'])?null:(int)$r['grade_id'],'legacy_grade_id'=>empty($r['legacy_grade_id'])?null:(int)$r['legacy_grade_id'],
   'work_location_id'=>empty($r['work_location_id'])?null:(int)$r['work_location_id'],'employment_type'=>$r['legacy_employment_type']===null?null:(int)$r['legacy_employment_type']);
}
function hrm_lve_001_resolve_assignment_scope($assignment_id,$as_of,$for_update=false,&$error=null){
 $error=null;$d=hrm_tim_001_date($as_of);if((int)$assignment_id<=0||$d===false){$error='assignment_scope_invalid';return false;}$de=db_escape($d);
 $sql='SELECT a.assignment_id,a.employment_id,a.legacy_grade_id,a.grade_id,a.work_location_id,h.worker_id,h.legal_entity_id,h.start_date,c.legacy_employment_type FROM '
   .TB_PREF.'hrm_assignments a INNER JOIN '.TB_PREF.'hrm_employments h ON h.employment_id=a.employment_id LEFT JOIN '.TB_PREF
   .'hrm_contracts c ON c.employment_id=h.employment_id AND (c.effective_from IS NULL OR c.effective_from<='.$de.') AND (c.effective_to IS NULL OR c.effective_to>='
   .$de.') WHERE a.assignment_id='.(int)$assignment_id.' AND (h.start_date IS NULL OR h.start_date<='.$de.') AND (h.end_date IS NULL OR h.end_date>='
   .$de.') AND (a.effective_from IS NULL OR a.effective_from<='.$de.') AND (a.effective_to IS NULL OR a.effective_to>='.$de
   .') LIMIT 2'.($for_update?' FOR UPDATE':'');
 $q=db_query($sql,'could not resolve leave assignment scope');if(!$q||db_num_rows($q)!==1){$error='assignment_scope_ambiguous_or_missing';return false;}$r=db_fetch_assoc($q);foreach(array('assignment_id','employment_id','worker_id','legal_entity_id') as $k)if((int)$r[$k]<=0){$error='assignment_scope_incomplete';return false;}
 return array('assignment_id'=>(int)$r['assignment_id'],'employment_id'=>(int)$r['employment_id'],'worker_id'=>(int)$r['worker_id'],
   'legal_entity_id'=>(int)$r['legal_entity_id'],'grade_id'=>empty($r['grade_id'])?null:(int)$r['grade_id'],'legacy_grade_id'=>empty($r['legacy_grade_id'])?null:(int)$r['legacy_grade_id'],
   'work_location_id'=>empty($r['work_location_id'])?null:(int)$r['work_location_id'],'employment_type'=>$r['legacy_employment_type']===null?null:(int)$r['legacy_employment_type'],
   'employment_start'=>(string)$r['start_date']);
}

/**
 * HRM-TIM-001 is authoritative for schedule-aware leave quantity: the scheduled minutes of every day between two dates.
 * The work patterns and their shifts are read once for the whole range.
 */
function hrm_lve_001_schedule_range($assignment_id,$from,$to,&$error=null){
	$error=null;
	$a=hrm_tim_001_date($from);
	$b=hrm_tim_001_date($to);
	if((int)$assignment_id<=0||$a===false||$b===false||$b<$a){
		$error='schedule_range_invalid';
		return false;
	}
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_time_work_patterns WHERE assignment_id='.(int)$assignment_id.' AND effective_from<='
		.db_escape($b).' AND (effective_to IS NULL OR effective_to>='.db_escape($a).')');
	$patterns=array();
	while($q&&$r=db_fetch_assoc($q))$patterns[(int)$r['work_pattern_id']]=$r;
	$shifts=array();
	if($patterns){
		$q=db_query('SELECT work_pattern_id,cycle_day,paid_minutes,segment_sha256 FROM '.TB_PREF.'hrm_time_work_pattern_segments WHERE work_pattern_id IN ('
			.implode(',',array_keys($patterns)).')');
		if(!$q){
			$error='work_pattern_segments_unreadable';
			return false;
		}
		while($r=db_fetch_assoc($q))$shifts[(int)$r['work_pattern_id']][(int)$r['cycle_day']][]=$r;
	}
	$out=array();
	$hashes=array();
	$d=new DateTimeImmutable($a,new DateTimeZone('UTC'));
	$end=new DateTimeImmutable($b,new DateTimeZone('UTC'));
	for(;$d<=$end;$d=$d->modify('+1 day')){
		$x=hrm_lve_001_schedule_day($patterns,$shifts,$d->format('Y-m-d'),$error);
		if($x===false)return false;
		$out[]=$x;
		$hashes[]=$x['schedule_day_sha256'];
	}
	return array('days'=>$out,'schedule_sha256'=>hrm_tim_001_hash($hashes));
}
/** One day of a schedule from the work patterns by ID and their shifts by pattern and cycle day. */
function hrm_lve_001_schedule_day(array $patterns,array $shifts,$date,&$error=null){
	$valid=array();
	foreach($patterns as $r)if($r['effective_from']<=$date&&($r['effective_to']===null||$r['effective_to']>=$date))$valid[]=$r;
	if(count($valid)!==1){
		$error='work_pattern_ambiguous_or_missing';
		return false;
	}
	$p=$valid[0];
	$cycle=(int)$p['cycle_days'];
	if($cycle<=0||!is_sha256_hex($p['pattern_sha256'])){
		$error='work_pattern_invalid';
		return false;
	}
	$cycle_day=((int)floor((strtotime($date.' UTC')-strtotime($p['effective_from'].' UTC'))/86400)%$cycle)+1;
	$minutes=0;
	$segs=array();
	foreach($shifts[(int)$p['work_pattern_id']][$cycle_day]??array() as $r){
		$minutes+=(int)$r['paid_minutes'];
		$segs[]=$r['segment_sha256'];
	}
	sort($segs,SORT_STRING);
	return array('date'=>$date,'work_pattern_id'=>(int)$p['work_pattern_id'],'pattern_sha256'=>$p['pattern_sha256'],'cycle_day'=>$cycle_day,
		'scheduled_minutes'=>$minutes,'schedule_day_sha256'=>hrm_tim_001_hash(array('pattern_sha256'=>$p['pattern_sha256'],'date'=>$date,
			'cycle_day'=>$cycle_day,'segments'=>$segs,'scheduled_minutes'=>$minutes)));
}
function hrm_lve_001_scheduled_minutes_between($assignment_id,$from,$to,&$error=null){$r=hrm_lve_001_schedule_range($assignment_id,$from,$to,$error);if($r===false)return false;$n=0;foreach($r['days'] as $d)$n+=(int)$d['scheduled_minutes'];return array('minutes'=>$n,'schedule_sha256'=>$r['schedule_sha256']);}

/** Apply the company calendar to new leave quantities and reservations, never to entitlement accrual. */
function leave_chargeable_schedule($assignment_id, $from, $to, &$error) {
	$schedule = hrm_lve_001_schedule_range($assignment_id, $from, $to, $error);
	if ($schedule === false || !get_company_pref('leave_exclude_holidays'))
		return $schedule;

	global $path_to_root;
	require_once $path_to_root.'/hrm/includes/db/attendance_db.inc';
	$holidays = get_holiday_dates($from, $to);
	foreach ($schedule['days'] as $index => $day)
		if (isset($holidays[$day['date']]))
			unset($schedule['days'][$index]);

	return $schedule;
}

/**
 * Days of a leave request: the days between two dates on which the employee is scheduled to work, half for a half day.
 *
 * @param array $scope Scope of the employee on the first day
 * @param string $from SQL date
 * @param string $to SQL date
 * @param bool $half_day
 * @param string|null $error
 * @return float|false False when the schedule cannot be read
 */
function hrm_lve_001_scheduled_days(array $scope,$from,$to,$half_day=false,&$error=null){
	$schedule=leave_chargeable_schedule($scope['assignment_id'],$from,$to,$error);
	if($schedule===false)return false;
	$days=0;
	foreach($schedule['days'] as $day)if((int)$day['scheduled_minutes']>0)$days++;
	return $half_day?$days*0.5:(float)$days;
}
function hrm_lve_001_policy_for_scope(array $s,$leave_id,$date,&$error=null){
 $error=null;$employment_type=$s['employment_type']===null?-999999:(int)$s['employment_type'];$grade_id=empty($s['grade_id'])?0:(int)$s['grade_id'];$work_location_id=empty($s['work_location_id'])?0:(int)$s['work_location_id'];
 $where=array('legal_entity_id='.(int)$s['legal_entity_id'],'leave_id='.(int)$leave_id,'effective_from<='.db_escape($date),
   '(effective_to IS NULL OR effective_to>='.db_escape($date).')','(employment_type IS NULL OR employment_type='.$employment_type
   .')','(grade_id IS NULL OR grade_id='.$grade_id.')','(assignment_id IS NULL OR assignment_id='.(int)$s['assignment_id']
   .')','(work_location_id IS NULL OR work_location_id='.$work_location_id.')');
 $q=db_query('SELECT * FROM '.TB_PREF.'hrm_leave_policy_versions WHERE '.implode(' AND ',$where).' ORDER BY priority_rank DESC,effective_from DESC,policy_version_id DESC');$rows=array();while($q&&$r=db_fetch_assoc($q))$rows[]=$r;return hrm_lve_001_resolve_policy_candidates($rows,$error);
}
function hrm_lve_001_fiscal_bounds($date,&$error=null){
	$error=null;
	if(!function_exists('get_leave_balance_fiscal_year_for_date')||!function_exists('get_leave_balance_fiscal_year_bounds')){
		$error='fiscal_calendar_unavailable';
		return false;
	}
	$fy=get_leave_balance_fiscal_year_for_date($date);
	if($fy<=0){
		$error='fiscal_calendar_unresolved';
		return false;
	}
	$b=get_leave_balance_fiscal_year_bounds($fy);
	if(!is_array($b)||count($b)!==2||hrm_tim_001_date($b[0])===false||hrm_tim_001_date($b[1])===false||$date<$b[0]||$date>$b[1]){
		$error='fiscal_calendar_invalid';
		return false;
	}
	return array('fiscal_year'=>$fy,'start'=>$b[0],'end'=>$b[1]);
}
function hrm_lve_001_policy_cycle(array $policy,array $scope,$date,&$error=null){$f=hrm_lve_001_fiscal_bounds($date,$error);if($f===false)return false;$b=hrm_lve_001_cycle_bounds($policy['cycle_basis'],$date,$scope['employment_start'],$f['start'],$f['end'],$error);if($b===false)return false;return array('start'=>$b[0],'end'=>$b[1],'fiscal_year'=>$f['fiscal_year']);}
function hrm_lve_001_get_or_create_entitlement(array $scope,array $policy,$date,&$error=null){
 $error=null;
 $cycle=hrm_lve_001_policy_cycle($policy,$scope,$date,$error);
 if($cycle===false)return false;
 $q=db_query('SELECT * FROM '.TB_PREF.'hrm_leave_entitlements WHERE policy_version_id='.(int)$policy['policy_version_id']
   .' AND worker_id='.(int)$scope['worker_id'].' AND assignment_id='.(int)$scope['assignment_id'].' AND cycle_start='.db_escape($cycle['start'])
   .' LIMIT 2 FOR UPDATE');
 if(!$q||db_num_rows($q)>1){
   $error='entitlement_state_invalid';
   return false;
 }
 if(db_num_rows($q)===1)return db_fetch_assoc($q);
 $sched=hrm_lve_001_scheduled_minutes_between($scope['assignment_id'],$cycle['start'],$cycle['end'],$error);
 if($sched===false)return false;
 $cycle_days=(int)((strtotime($cycle['end'].' UTC')-strtotime($cycle['start'].' UTC'))/86400)+1;
 $eligible_start=max($cycle['start'],$scope['employment_start']);
 $eligible_days=max(0,(int)((strtotime($cycle['end'].' UTC')-strtotime($eligible_start.' UTC'))/86400)+1);
 $service=max(0,(int)((strtotime($cycle['end'].' UTC')-strtotime($scope['employment_start'].' UTC'))/86400)+1);
 $ctx=array('service_days'=>$service,'eligible_days'=>$eligible_days,'cycle_days'=>$cycle_days,'scheduled_minutes'=>$sched['minutes'],'reference_minutes'=>(int)$policy['reference_cycle_minutes'],'elapsed_periods'=>0);$units=hrm_lve_001_entitlement_units($policy,$ctx,$error);if($units===false)return false;
 $cmd='entitlement:'.(int)$policy['policy_version_id'].':'.(int)$scope['worker_id'].':'.(int)$scope['assignment_id'].':'.$cycle['start'];
 $payload=array('policy_version_id'=>(int)$policy['policy_version_id'],'worker_id'=>(int)$scope['worker_id'],'employment_id'=>(int)$scope['employment_id'],
   'assignment_id'=>(int)$scope['assignment_id'],'legal_entity_id'=>(int)$scope['legal_entity_id'],'leave_id'=>(int)$policy['leave_id'],
   'cycle_start'=>$cycle['start'],'cycle_end'=>$cycle['end'],'unit_code'=>$policy['unit_code'],'entitlement_units'=>$units,
   'policy_sha256'=>$policy['policy_sha256'],'schedule_sha256'=>$sched['schedule_sha256'],'command_key'=>$cmd);
 $sha=hrm_tim_001_hash($payload);
 $actor=current_user_id_or_zero();
 $sql='INSERT INTO '.TB_PREF.'hrm_leave_entitlements (policy_version_id,worker_id,employment_id,assignment_id,legal_entity_id,leave_id,cycle_start,cycle_end,unit_code,entitlement_units,policy_sha256,schedule_sha256,command_key,entitlement_sha256,created_by) VALUES ('
   .(int)$policy['policy_version_id'].','.(int)$scope['worker_id'].','.(int)$scope['employment_id'].','.(int)$scope['assignment_id']
   .','.(int)$scope['legal_entity_id'].','.(int)$policy['leave_id'].','.db_escape($cycle['start']).','.db_escape($cycle['end'])
   .','.db_escape($policy['unit_code']).','.db_escape($units).','.db_escape($policy['policy_sha256']).','.db_escape($sched['schedule_sha256'])
   .','.db_escape($cmd).','.db_escape($sha).','.$actor.')';
 $id=hrm_lve_001_insert_idempotent('hrm_leave_entitlements','entitlement_id','entitlement_sha256',$sha,$sql,$error);
 if($id===false)return false;
 $q=db_query('SELECT * FROM '.TB_PREF.'hrm_leave_entitlements WHERE entitlement_id='.$id.' LIMIT 1');
 return $q?db_fetch_assoc($q):false;
}

/** Append-only movement writer with deterministic command replay and one-successor lineage. */
function hrm_lve_001_append_movement(array $entitlement,array $policy,$date,$kind,$units,$source_type,$source_key,$source_sha,$request_id,$predecessor_id,$command_key,&$error=null){
 $error=null;
 $kind=hrm_lve_001_allowed_movement($kind);
 $date=hrm_tim_001_date($date);
 $units=hrm_lve_001_decimal($units,(int)$policy['rounding_scale']);
 $source_type=hrm_tim_001_token($source_type,48);
 $source_key=hrm_tim_001_token($source_key,128);
 $command_key=hrm_tim_001_token($command_key,160);
 if($kind===false||$date===false||$units===false||$source_type===false||$source_key===false||$command_key===false||!is_sha256_hex($source_sha)||((float)$units<0&&!in_array($kind,
   array('opening','correction','reversal'),true))){
   $error='movement_descriptor_invalid';
   return false;
 }
 $actor=current_user_id_or_zero();
 if($actor<=0){
   $error='actor_missing';
   return false;
 }
 $pred=$predecessor_id===null?null:(int)$predecessor_id;
 $lineage=hrm_tim_001_hash(array('entitlement_id'=>(int)$entitlement['entitlement_id'],'kind'=>$kind,'predecessor_movement_id'=>$pred,
   'source_sha256'=>$source_sha,'command_key'=>$command_key));
 $payload=array('entitlement_id'=>(int)$entitlement['entitlement_id'],'policy_version_id'=>(int)$policy['policy_version_id'],
   'worker_id'=>(int)$entitlement['worker_id'],'employment_id'=>(int)$entitlement['employment_id'],'assignment_id'=>(int)$entitlement['assignment_id'],
   'legal_entity_id'=>(int)$entitlement['legal_entity_id'],'leave_id'=>(int)$entitlement['leave_id'],'effective_date'=>$date,
   'unit_code'=>$entitlement['unit_code'],'movement_kind'=>$kind,'units'=>$units,'source_type'=>$source_type,'source_key'=>$source_key,
   'source_sha256'=>$source_sha,'request_id'=>$request_id===null?null:(int)$request_id,'predecessor_movement_id'=>$pred,'command_key'=>$command_key,
   'lineage_sha256'=>$lineage,'created_by'=>$actor);
 $sha=hrm_tim_001_hash($payload);
 $q=db_query('SELECT movement_id,movement_sha256 FROM '.TB_PREF.'hrm_leave_movements WHERE command_key='.db_escape($command_key)
   .' LIMIT 2 FOR UPDATE');
 if(!$q||db_num_rows($q)>1){
   $error='movement_command_state_invalid';
   return false;
 }
 if(db_num_rows($q)===1){
   $old=db_fetch_assoc($q);
   if(!hash_equals((string)$old['movement_sha256'],$sha)){
     $error='movement_command_replay_mismatch';
     return false;
   }
   return array('movement_id'=>(int)$old['movement_id'],'movement_sha256'=>$sha,'replay'=>true);
 }
 if($pred!==null){
   $q=db_query('SELECT movement_id,entitlement_id FROM '.TB_PREF.'hrm_leave_movements WHERE movement_id='.$pred.' LIMIT 2 FOR UPDATE');
   if(!$q||db_num_rows($q)!==1){
     $error='movement_predecessor_missing';
     return false;
   }
   $pr=db_fetch_assoc($q);
   if((int)$pr['entitlement_id']!==(int)$entitlement['entitlement_id']){
     $error='movement_predecessor_scope_mismatch';
     return false;
   }
   $q=db_query('SELECT movement_id FROM '.TB_PREF.'hrm_leave_movements WHERE predecessor_movement_id='.$pred.' LIMIT 2 FOR UPDATE');
   if(!$q||db_num_rows($q)>0){
     $error='movement_predecessor_already_superseded';
     return false;
   }
 }
 $sql='INSERT INTO '.TB_PREF.'hrm_leave_movements (entitlement_id,policy_version_id,worker_id,employment_id,assignment_id,legal_entity_id,leave_id,effective_date,unit_code,movement_kind,units,source_type,source_key,source_sha256,request_id,predecessor_movement_id,command_key,lineage_sha256,movement_sha256,created_by) VALUES ('
   .(int)$entitlement['entitlement_id'].','.(int)$policy['policy_version_id'].','.(int)$entitlement['worker_id'].','.(int)$entitlement['employment_id']
   .','.(int)$entitlement['assignment_id'].','.(int)$entitlement['legal_entity_id'].','.(int)$entitlement['leave_id'].','
   .db_escape($date).','.db_escape($entitlement['unit_code']).','.db_escape($kind).','.db_escape($units).','.db_escape($source_type)
   .','.db_escape($source_key).','.db_escape($source_sha).','.($request_id===null?'NULL':(int)$request_id).','.($pred===null?'NULL':$pred)
   .','.db_escape($command_key).','.db_escape($lineage).','.db_escape($sha).','.$actor.')';
 if(!db_query($sql,'could not append leave movement')){
   $error='movement_insert_failed';
   return false;
 }
 return array('movement_id'=>(int)db_insert_id(),'movement_sha256'=>$sha,'replay'=>false);
}
function hrm_lve_001_projection($entitlement_id,$as_of,&$error=null){
	$error=null;
	$q=db_query('SELECT movement_kind,units,movement_sha256 FROM '.TB_PREF.'hrm_leave_movements WHERE entitlement_id='.(int)$entitlement_id
		.' AND effective_date<='.db_escape($as_of).' ORDER BY effective_date,movement_id');
	if(!$q){
		$error='movement_projection_unreadable';
		return false;
	}
	$m=array();
	while($r=db_fetch_assoc($q))$m[]=$r;
	return hrm_lve_001_project_movements($m,6,$error);
}
/**
 * What the other versions of the same policy used in the same leave cycle, up to a date.
 *
 * Every version has its own entitlement with a full grant, but an employee has one allowance per cycle.
 *
 * @param int $entitlement_id Entitlement of the version that applies
 * @param string $as_of SQL date
 * @param string|null $error Reason of a failure
 * @return array|false reserved, consumed and net: the units that reduce what this entitlement still allows
 */
function hrm_lve_001_other_version_use($entitlement_id,$as_of,&$error=null){
	$error=null;
	$q=db_query('SELECT o.entitlement_id FROM '.TB_PREF.'hrm_leave_entitlements e INNER JOIN '.TB_PREF.'hrm_leave_policy_versions p ON p.policy_version_id=e.policy_version_id INNER JOIN '
		.TB_PREF.'hrm_leave_entitlements o ON o.worker_id=e.worker_id AND o.assignment_id=e.assignment_id AND o.leave_id=e.leave_id AND o.cycle_start=e.cycle_start AND o.unit_code=e.unit_code AND o.entitlement_id<>e.entitlement_id INNER JOIN '
		.TB_PREF.'hrm_leave_policy_versions v ON v.policy_version_id=o.policy_version_id AND v.legal_entity_id=p.legal_entity_id AND v.policy_code=p.policy_code WHERE e.entitlement_id='.(int)$entitlement_id);
	if(!$q){
		$error='other_version_use_unreadable';
		return false;
	}
	$use=array('reserved'=>0.0,'consumed'=>0.0,'net'=>0.0);
	while($r=db_fetch_assoc($q)){
		$p=hrm_lve_001_projection((int)$r['entitlement_id'],$as_of,$error);
		if($p===false)return false;
		$g=db_query('SELECT COALESCE(SUM(units),0) granted FROM '.TB_PREF.'hrm_leave_movements WHERE entitlement_id='.(int)$r['entitlement_id']
			.' AND effective_date<='.db_escape($as_of).' AND movement_kind IN (\'grant\',\'accrual\')');
		$granted=$g?db_fetch_assoc($g):false;
		if(!$granted){
			$error='other_version_use_unreadable';
			return false;
		}
		$use['reserved']+=(float)$p['reserved_units'];
		$use['consumed']+=(float)$p['consumed_units'];
		$use['net']+=(float)$granted['granted']-(float)$p['available_units'];
	}
	$use['net']=max(0.0,$use['net']);
	return $use;
}
/**
 * Units that an entitlement still allows on a date: the balance on that date, or a lower one on a later date when days
 * are already taken or requested there.
 */
function hrm_lve_001_lowest_balance($entitlement_id,$as_of,&$error=null){
	$p=hrm_lve_001_projection($entitlement_id,$as_of,$error);
	if($p===false)return false;
	$q=db_query('SELECT effective_date,movement_kind,units FROM '.TB_PREF.'hrm_leave_movements WHERE entitlement_id='.(int)$entitlement_id
		.' AND effective_date>'.db_escape($as_of).' ORDER BY effective_date,movement_id');
	if(!$q){
		$error='movement_projection_unreadable';
		return false;
	}
	$balance=(float)$p['available_units'];
	$by_date=array();
	while($r=db_fetch_assoc($q)){
		$effect=hrm_lve_001_movement_effect($r['movement_kind'],$r['units'],$error);
		if($effect===false)return false;
		$balance+=$effect['gross']-$effect['reserved'];
		$by_date[$r['effective_date']]=$balance;
	}
	return $by_date?min((float)$p['available_units'],min($by_date)):(float)$p['available_units'];
}
/** Units that an entitlement still allows on a date, less what other versions of its policy used in the whole cycle. */
function hrm_lve_001_available_units($entitlement_id,$as_of,&$error=null){
	$balance=hrm_lve_001_lowest_balance($entitlement_id,$as_of,$error);
	$q=$balance===false?false:db_query('SELECT cycle_end FROM '.TB_PREF.'hrm_leave_entitlements WHERE entitlement_id='.(int)$entitlement_id);
	$e=$q?db_fetch_assoc($q):false;
	$use=$e?hrm_lve_001_other_version_use($entitlement_id,$e['cycle_end'],$error):false;
	if($use===false){
		if($error===null)$error='entitlement_missing';
		return false;
	}
	return hrm_lve_001_decimal($balance-$use['net'],6);
}
function hrm_lve_001_persist_projection($entitlement_id,$as_of,&$error=null){
	$p=hrm_lve_001_projection($entitlement_id,$as_of,$error);
	if($p===false)return false;
	$actor=current_user_id_or_zero();
	$payload=$p+array('entitlement_id'=>(int)$entitlement_id,'as_of_date'=>$as_of,'built_by'=>$actor);
	$sha=hrm_tim_001_hash($payload);
	$sql='INSERT INTO '.TB_PREF.'hrm_leave_projection_snapshots (entitlement_id,as_of_date,available_units,reserved_units,consumed_units,accrued_units,carried_units,expired_units,donated_units,cashed_out_units,movement_set_sha256,projection_sha256,built_by) VALUES ('
		.(int)$entitlement_id.','.db_escape($as_of).','.db_escape($p['available_units']).','.db_escape($p['reserved_units']).','
		.db_escape($p['consumed_units']).','.db_escape($p['accrued_units']).','.db_escape($p['carried_units']).','.db_escape($p['expired_units'])
		.','.db_escape($p['donated_units']).','.db_escape($p['cashed_out_units']).','.db_escape($p['movement_set_sha256']).','.db_escape($sha)
		.','.$actor.')';
	$id=hrm_lve_001_insert_idempotent('hrm_leave_projection_snapshots','projection_id','projection_sha256',$sha,$sql,$error);
	return $id===false?false:($p+array('projection_id'=>$id,'projection_sha256'=>$sha));
}
function hrm_lve_001_elapsed_periods(array $policy,$cycle_start,$through){
	$start=new DateTimeImmutable($cycle_start,new DateTimeZone('UTC'));
	$end=new DateTimeImmutable($through,new DateTimeZone('UTC'));
	if($end<$start)return 0;
	$months=((int)$end->format('Y')-(int)$start->format('Y'))*12+((int)$end->format('n')-(int)$start->format('n'))+1;
	return $policy['accrual_period']==='quarterly'?min(4,(int)ceil($months/3)):min(12,$months);
}
function hrm_lve_001_fund_entitlement_through(array $ent,array $policy,array $scope,$through,&$error=null){
	$error=null;
	$service=max(0,(int)((strtotime($through.' UTC')-strtotime($scope['employment_start'].' UTC'))/86400)+1);
	if($service<(int)$policy['waiting_days'])return true;
	$sched=hrm_lve_001_scheduled_minutes_between($scope['assignment_id'],$ent['cycle_start'],$ent['cycle_end'],$error);
	if($sched===false)return false;
	$cycle_days=(int)((strtotime($ent['cycle_end'].' UTC')-strtotime($ent['cycle_start'].' UTC'))/86400)+1;
	$eligible_start=max($ent['cycle_start'],$scope['employment_start']);
	$eligible_days=max(0,(int)((strtotime($ent['cycle_end'].' UTC')-strtotime($eligible_start.' UTC'))/86400)+1);
	$ctx=array('service_days'=>max(0,(int)((strtotime($ent['cycle_end'].' UTC')-strtotime($scope['employment_start'].' UTC'))/86400)+1),
		'eligible_days'=>$eligible_days,'cycle_days'=>$cycle_days,'scheduled_minutes'=>$sched['minutes'],'reference_minutes'=>(int)$policy['reference_cycle_minutes']);
	$q=db_query('SELECT COALESCE(SUM(units),0) funded FROM '.TB_PREF.'hrm_leave_movements WHERE entitlement_id='.(int)$ent['entitlement_id']
		.' AND movement_kind IN (\'grant\',\'accrual\')');
	$r=$q?db_fetch_assoc($q):false;
	if(!$r){
		$error='funding_state_unreadable';
		return false;
	}
	// Each part counts from the day it is earned, whatever the date of the request that needs it first.
	$accrual=$policy['entitlement_mode']==='accrual';
	$first_day=date('Y-m-d',strtotime($scope['employment_start'].' +'.max(0,(int)$policy['waiting_days']-1).' days UTC'));
	$month=new DateTimeImmutable(substr($ent['cycle_start'],0,7).'-01',new DateTimeZone('UTC'));
	$funded=(float)$r['funded'];
	for($period=1;$period<=($accrual?hrm_lve_001_elapsed_periods($policy,$ent['cycle_start'],$through):1);$period++){
		$target=hrm_lve_001_entitlement_units($policy,array('elapsed_periods'=>$accrual?$period:0)+$ctx,$error);
		if($target===false)return false;
		$delta=(float)$target-$funded;
		if($delta<=0.0000005)continue;
		$start=$month->modify('+'.($period-1)*($policy['accrual_period']==='quarterly'?3:1).' months')->format('Y-m-d');
		$date=max($start,$ent['cycle_start'],$first_day);
		$source=hrm_tim_001_hash(array('policy_sha256'=>$policy['policy_sha256'],'through'=>$date,'target'=>$target));
		if(hrm_lve_001_append_movement($ent,$policy,$date,$accrual?'accrual':'grant',hrm_lve_001_decimal($delta,(int)$policy['rounding_scale']),
			'policy_funding','policy-'.$policy['policy_version_id'],$source,null,null,'fund:'.$ent['entitlement_id'].':'.$period.':'.$target,$error)===false)return false;
		$funded=(float)$target;
	}
	return true;
}
function hrm_lve_001_units_for_day(array $policy,array $day,$half_day=false){
	$minutes=(int)$day['scheduled_minutes'];
	if($minutes<=0)return '0';
	$factor=$half_day?0.5:1.0;
	if($policy['unit_code']==='minutes')return hrm_lve_001_decimal($minutes*$factor,(int)$policy['rounding_scale']);
	if($policy['unit_code']==='hours')return hrm_lve_001_decimal(($minutes/60)*$factor,(int)$policy['rounding_scale']);
	return hrm_lve_001_decimal(1*$factor,(int)$policy['rounding_scale']);
}
function hrm_lve_001_request_segments(array $request,array $scope,&$error=null){
	$error=null;
	$from=hrm_tim_001_date($request['from_date']);
	$to=hrm_tim_001_date($request['to_date']);
	if($from===false||$to===false||$to<$from){
		$error='request_dates_invalid';
		return false;
	}
	if((int)$request['half_day']>0&&$from!==$to){
		$error='half_day_multi_day_invalid';
		return false;
	}
	$schedule=leave_chargeable_schedule($scope['assignment_id'],$from,$to,$error);
	if($schedule===false)return false;
	$segments=array();
	$policies=array();
	$total=0.0;
	$unit=null;
	foreach($schedule['days'] as $day){
		if($day['scheduled_minutes']<=0)continue;
		$policy=hrm_lve_001_policy_for_scope($scope,(int)$request['leave_id'],$day['date'],$error);
		if($policy===false)return false;
		if($unit===null)$unit=$policy['unit_code'];
		if($unit!==$policy['unit_code']){
			$error='cross_policy_unit_mismatch';
			return false;
		}
		$ent=hrm_lve_001_get_or_create_entitlement($scope,$policy,$day['date'],$error);
		if($ent===false||!hrm_lve_001_fund_entitlement_through($ent,$policy,$scope,$day['date'],$error))return false;
		$u=hrm_lve_001_units_for_day($policy,$day,(int)$request['half_day']>0);
		if((float)$u<=0)continue;
		$segments[]=array('date'=>$day['date'],'units'=>$u,'policy'=>$policy,'entitlement'=>$ent,'schedule'=>$day);
		$policies[]=$policy['policy_sha256'];
		$total+=(float)$u;
	}
	if(!$segments){
		$error='request_has_no_scheduled_leave_units';
		return false;
	}
	$legacy=(float)$request['days'];
	if($unit==='days'&&abs($legacy-$total)>0.000001){
		$error='legacy_request_units_do_not_match_governed_schedule';
		return false;
	}
	sort($policies,SORT_STRING);
	return array('segments'=>$segments,'unit_code'=>$unit,'requested_units'=>hrm_lve_001_decimal($total,6),'policy_set_sha256'=>hrm_tim_001_hash($policies),
		'schedule_sha256'=>$schedule['schedule_sha256']);
}

/**
 * Find leave of an employee that shares a day with a period. Rejected and cancelled requests do not count, and the two
 * halves of one day do not share it.
 *
 * Call it inside a transaction. The employee stays locked until its end, so that two users who enter leave of the same
 * employee in the same moment come one after the other.
 *
 * @param string $employee_id
 * @param string $from Year-month-day
 * @param string $to Year-month-day
 * @param int $half_day 0 = full days, 1 = first half, 2 = second half
 * @param int $except_request_id Request that is entered or approved now
 * @param array $statuses Status of the leave that counts
 * @return array|false
 */
function get_overlapping_leave_request($employee_id, $from, $to, $half_day=0, $except_request_id=0, $statuses=array(0, 1)) {
    db_query("SELECT employee_number FROM ".TB_PREF."employees WHERE employee_id = ".db_escape($employee_id)." FOR UPDATE", 'could not lock employee for leave');
    $result = db_query("SELECT request_id, from_date, to_date, half_day, status FROM ".TB_PREF."leave_requests
        WHERE employee_id = ".db_escape($employee_id)."
            AND from_date <= ".db_escape($to)." AND to_date >= ".db_escape($from)."
            AND status IN (".implode(',', array_map('intval', $statuses)).")
            AND request_id <> ".(int)$except_request_id
        .((int)$half_day > 0 ? " AND half_day IN (0, ".(int)$half_day.")" : '')."
        ORDER BY from_date, request_id LIMIT 1 LOCK IN SHARE MODE", 'could not check other leave requests');

    return db_fetch($result);
}

/**
 * Say which other leave takes the same days.
 *
 * @param array $request Row of get_overlapping_leave_request()
 * @return string
 */
function leave_overlap_message($request) {
    $period = $request['from_date'] === $request['to_date'] ? sql2date($request['from_date'])
        : sprintf(_('%s to %s'), sql2date($request['from_date']), sql2date($request['to_date']));

    return sprintf((int)$request['status'] === 1
        ? _('The employee already has approved leave on these days: request #%d, %s. Choose other days.')
        : _('The employee already has leave on these days that waits for approval: request #%d, %s. Choose other days, or cancel that request first.'),
        $request['request_id'], $period);
}

/** Reserve the days of a pending request: HR for every employee, and an employee with self-service for the own request. */
function hrm_lve_001_reserve_request($request_id,&$error=null){
 $error=null;
 $actor=current_user_id_or_zero();
 $every=current_user_has_access('SA_LEAVEREQUEST')||current_user_has_access('SA_HRM_EXECUTE_LEAVE_LEDGER');
 if($actor<=0||(!$every&&(!current_user_has_access('SA_HRM_ESS_REQUEST_LEAVE')||!function_exists('get_hrm_ess_current_self_scope')))){
   $error='access_denied';
   return false;
 }
 begin_transaction();
 $q=db_query('SELECT * FROM '.TB_PREF.'leave_requests WHERE request_id='.(int)$request_id.' LIMIT 2 FOR UPDATE');
 $req=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
 if(!$req||(int)$req['status']!==0){
   cancel_transaction();
   $error='request_not_pending';
   return false;
 }
 $self=$every?false:get_hrm_ess_current_self_scope();
 if(!$every&&(!$self||(string)$self['employee_id']!==(string)$req['employee_id'])){
   cancel_transaction();
   $error='access_denied';
   return false;
 }
 $q=db_query('SELECT * FROM '.TB_PREF.'hrm_leave_request_receipts WHERE request_id='.(int)$request_id.' LIMIT 2 FOR UPDATE');
 if(!$q||db_num_rows($q)>1){
   cancel_transaction();
   $error='request_receipt_state_invalid';
   return false;
 }
 if(db_num_rows($q)===1){
   $old=db_fetch_assoc($q);
   commit_transaction();
   return $old;
 }
 $overlap=get_overlapping_leave_request($req['employee_id'],$req['from_date'],$req['to_date'],(int)$req['half_day'],(int)$request_id);
 if($overlap){
   cancel_transaction();
   $error=leave_overlap_message($overlap);
   return false;
 }
 $scope=hrm_lve_001_resolve_employee_scope($req['employee_id'],$req['from_date'],true,$error);if($scope===false){cancel_transaction();return false;}$parts=hrm_lve_001_request_segments($req,$scope,$error);if($parts===false){cancel_transaction();return false;}
 /* Aggregate every segment by entitlement before any reservation to prevent multi-day aggregate over-reservation. */
 $required=array();
 $last=array();
 foreach($parts['segments'] as $seg){
   $eid=(int)$seg['entitlement']['entitlement_id'];
   if(!isset($required[$eid]))$required[$eid]=0.0;
   $required[$eid]+=(float)$seg['units'];
   $last[$eid]=$seg;
 }
 foreach($required as $eid=>$need){
   $seg=$last[$eid];
   $available=hrm_lve_001_available_units($eid,$seg['date'],$error);
   if($available===false||!hrm_lve_001_can_consume($available,$seg['policy']['negative_balance_limit_units'],$need,
     $error)){
     cancel_transaction();
     if($error===null)$error='insufficient_governed_leave_balance';
     return false;
   }
 }
 $snap=hrm_lve_001_request_snapshot(array('request_id'=>(int)$request_id,'worker_id'=>$scope['worker_id'],'employment_id'=>$scope['employment_id'],
   'assignment_id'=>$scope['assignment_id'],'legal_entity_id'=>$scope['legal_entity_id'],'leave_id'=>(int)$req['leave_id'],
   'requested_from'=>$req['from_date'],'requested_to'=>$req['to_date'],'requested_units'=>$parts['requested_units'],'unit_code'=>$parts['unit_code'],
   'policy_set_sha256'=>$parts['policy_set_sha256'],'schedule_sha256'=>$parts['schedule_sha256']),$error);
 if($snap===false){
   cancel_transaction();
   return false;
 }
 $cmd='reserve-request:'.(int)$request_id.':'.$snap['request_snapshot_sha256'];
 $receipt_sha=hrm_tim_001_hash(array('request_snapshot_sha256'=>$snap['request_snapshot_sha256'],'reservation_command_key'=>$cmd,
   'created_by'=>$actor));
 $sql='INSERT INTO '.TB_PREF.'hrm_leave_request_receipts (request_id,worker_id,employment_id,assignment_id,legal_entity_id,leave_id,requested_from,requested_to,requested_units,unit_code,policy_set_sha256,schedule_sha256,request_snapshot_sha256,reservation_command_key,receipt_sha256,created_by) VALUES ('
   .(int)$request_id.','.$scope['worker_id'].','.$scope['employment_id'].','.$scope['assignment_id'].','.$scope['legal_entity_id']
   .','.(int)$req['leave_id'].','.db_escape($req['from_date']).','.db_escape($req['to_date']).','.db_escape($parts['requested_units'])
   .','.db_escape($parts['unit_code']).','.db_escape($parts['policy_set_sha256']).','.db_escape($parts['schedule_sha256'])
   .','.db_escape($snap['request_snapshot_sha256']).','.db_escape($cmd).','.db_escape($receipt_sha).','.$actor.')';
 if(!db_query($sql)){
   cancel_transaction();
   $error='request_receipt_insert_failed';
   return false;
 }
 $rid=(int)db_insert_id();
 foreach($parts['segments'] as $i=>$seg){
   $src=hrm_tim_001_hash(array('request_snapshot_sha256'=>$snap['request_snapshot_sha256'],'segment_date'=>$seg['date'],'units'=>$seg['units'],
     'policy_sha256'=>$seg['policy']['policy_sha256'],'schedule_day_sha256'=>$seg['schedule']['schedule_day_sha256']));
   if(hrm_lve_001_append_movement($seg['entitlement'],$seg['policy'],$seg['date'],'reservation',$seg['units'],'leave_request',
     'request-'.$request_id,$src,$request_id,null,'request:'.$request_id.':reserve:'.$i,$error)===false){
     cancel_transaction();
     return false;
   }
 }
 commit_transaction();return array('request_receipt_id'=>$rid,'receipt_sha256'=>$receipt_sha,'request_snapshot_sha256'=>$snap['request_snapshot_sha256'],'worker_id'=>$scope['worker_id'],'employment_id'=>$scope['employment_id'],'assignment_id'=>$scope['assignment_id'],'legal_entity_id'=>$scope['legal_entity_id'],'replay'=>false);
}
function hrm_lve_001_request_receipt($request_id){$q=db_query('SELECT * FROM '.TB_PREF.'hrm_leave_request_receipts WHERE request_id='.(int)$request_id.' LIMIT 2');return $q&&db_num_rows($q)===1?db_fetch_assoc($q):false;}
function hrm_lve_001_assert_request_unchanged(array $receipt,&$error=null){
	$q=db_query('SELECT * FROM '.TB_PREF.'leave_requests WHERE request_id='.(int)$receipt['request_id'].' LIMIT 2 FOR UPDATE');
	$r=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$r||(int)$r['status']!==0||(int)$r['leave_id']!==(int)$receipt['leave_id']||(string)$r['from_date']!==(string)$receipt['requested_from']||(string)$r['to_date']!==(string)$receipt['requested_to']){
		$error='request_state_stale_or_mutated';
		return false;
	}
	return $r;
}
function hrm_lve_001_release_request_if_reserved($request_id,$reason='terminal_release',&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	if($actor<=0){
		$error='actor_missing';
		return false;
	}
	$receipt=hrm_lve_001_request_receipt($request_id);
	if(!$receipt)return true;
	$q=db_query('SELECT m.*,e.entitlement_units,e.cycle_start,e.cycle_end,e.schedule_sha256,e.command_key,e.entitlement_sha256,p.* FROM '
		.TB_PREF.'hrm_leave_movements m INNER JOIN '.TB_PREF.'hrm_leave_entitlements e ON e.entitlement_id=m.entitlement_id INNER JOIN '
		.TB_PREF.'hrm_leave_policy_versions p ON p.policy_version_id=m.policy_version_id WHERE m.request_id='.(int)$request_id.' AND m.movement_kind=\'reservation\' ORDER BY m.movement_id');
	if(!$q){
		$error='reservation_read_failed';
		return false;
	}
	$i=0;
	while($r=db_fetch_assoc($q)){
		$ent=$r;
		$policy=$r;
		$src=hrm_tim_001_hash(array('reservation_movement_sha256'=>$r['movement_sha256'],'reason'=>$reason));
		if(hrm_lve_001_append_movement($ent,$policy,$r['effective_date'],'release',$r['units'],'leave_request_terminal',$reason,
			$src,$request_id,(int)$r['movement_id'],'request:'.$request_id.':release:'.$i,$error)===false)return false;
		$i++;
	}
	return true;
}
function hrm_lve_001_approve_request($request_id,$draft_id,$approved_by,&$error=null){
 $error=null;$actor=current_user_id_or_zero();if($actor<=0||!current_user_has_access('SA_HRM_EXECUTE_LEAVE_LEDGER')){$error='access_denied';return false;}$receipt=hrm_lve_001_request_receipt($request_id);if(!$receipt){$error='request_receipt_missing';return false;}$req=hrm_lve_001_assert_request_unchanged($receipt,$error);if($req===false)return false;
 // Two requests for the same day can still wait from before they were refused on entry.
 $overlap=get_overlapping_leave_request($req['employee_id'],$req['from_date'],$req['to_date'],(int)$req['half_day'],(int)$request_id,array(1));
 if($overlap){
   $error=leave_overlap_message($overlap);
   return false;
 }
 $actor_worker=function_exists('hrm_tim_001_actor_worker_id')?hrm_tim_001_actor_worker_id():false;if($actor_worker!==false&&(int)$actor_worker===(int)$receipt['worker_id']){$error='self_approval_denied';return false;}
 $q=db_query('SELECT m.*,e.entitlement_units,e.cycle_start,e.cycle_end,e.schedule_sha256,e.command_key,e.entitlement_sha256,p.* FROM '
   .TB_PREF.'hrm_leave_movements m INNER JOIN '.TB_PREF.'hrm_leave_entitlements e ON e.entitlement_id=m.entitlement_id INNER JOIN '
   .TB_PREF.'hrm_leave_policy_versions p ON p.policy_version_id=m.policy_version_id WHERE m.request_id='.(int)$request_id
   .' AND m.movement_kind=\'reservation\' ORDER BY m.movement_id');
 if(!$q){
   $error='reservation_read_failed';
   return false;
 }
 $i=0;
 while($r=db_fetch_assoc($q)){
   $ent=$r;
   $policy=$r;
   $release_src=hrm_tim_001_hash(array('reservation'=>$r['movement_sha256'],'approval_draft_id'=>(int)$draft_id,'terminal'=>'approved'));
   $release=hrm_lve_001_append_movement($ent,$policy,$r['effective_date'],'release',$r['units'],'leave_approval','release-'
     .$draft_id,$release_src,$request_id,(int)$r['movement_id'],'request:'.$request_id.':approve-release:'.$i,$error);
   if($release===false)return false;
   $consume_src=hrm_tim_001_hash(array('reservation'=>$r['movement_sha256'],'release'=>$release['movement_sha256'],'request_receipt'=>$receipt['receipt_sha256'],
     'approval_draft_id'=>(int)$draft_id,'approved_by'=>(string)$approved_by));
   if(hrm_lve_001_append_movement($ent,$policy,$r['effective_date'],'consumption',$r['units'],'leave_approval','approval-'
     .$draft_id,$consume_src,$request_id,(int)$release['movement_id'],'request:'.$request_id.':consume:'.$i,$error)===false)return false;
   $i++;
 }
 return true;
}

function hrm_lve_001_create_policy(array $x,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_MANAGE_LEAVE_POLICY')){
		$error='access_denied';
		return false;
	}
	$x['created_by']=$actor;
	$d=hrm_lve_001_policy_descriptor($x,$error);
	if($d===false)return false;
	begin_transaction();
	$q=db_query('SELECT policy_version_id,effective_from,effective_to FROM '.TB_PREF.'hrm_leave_policy_versions WHERE legal_entity_id='
		.$d['legal_entity_id'].' AND policy_code='.db_escape($d['policy_code']).' ORDER BY effective_from DESC,policy_version_id DESC LIMIT 1 FOR UPDATE');
	$latest=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	$pred=$d['predecessor_policy_version_id'];
	if(($latest===false&&$pred!==null)||($latest!==false&&$pred!==(int)$latest['policy_version_id'])){
		cancel_transaction();
		$error='policy_predecessor_mismatch';
		return false;
	}
	if($latest!==false&&$d['effective_from']<=(string)$latest['effective_from']){
		cancel_transaction();
		$error='policy_effective_order_invalid';
		return false;
	}
	$fields=array('legal_entity_id','policy_code','version_token','leave_id','source_kind','source_ref','source_evidence_sha256',
		'employment_type','grade_id','assignment_id','work_location_id','effective_from','effective_to','priority_rank','unit_code',
		'cycle_basis','entitlement_mode','entitlement_units','accrual_period','waiting_days','proration_mode','reference_cycle_minutes',
		'carryover_enabled','carryover_cap_units','expiry_days','carryover_consumption_order','negative_balance_limit_units','donation_allowed',
		'cashout_allowed','min_request_units','rounding_scale','predecessor_policy_version_id','policy_sha256','created_by');
	$vals=array();
	foreach($fields as $f){
		$v=$d[$f];
		$vals[]=$v===null?'NULL':(is_int($v)?(string)$v:db_escape($v));
	}
	$sql='INSERT INTO '.TB_PREF.'hrm_leave_policy_versions ('.implode(',',$fields).') VALUES ('.implode(',',$vals).')';
	$id=hrm_lve_001_insert_idempotent('hrm_leave_policy_versions','policy_version_id','policy_sha256',$d['policy_sha256'],$sql,
		$error);
	if($id===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('policy_version_id'=>$id,'policy_sha256'=>$d['policy_sha256']);
}

/** Inventory preserves legacy balances as evidence; it does not create authoritative opening movements. */
function hrm_lve_001_inventory_legacy_openings($as_of,$inventoried_by=0,&$error=null){
	$error=null;
	$session_actor=current_user_id_or_zero();
	if($session_actor<=0||!current_user_has_access('SA_HRM_MIGRATE_LEAVE')){
		$error='access_denied';
		return false;
	}
	if((int)$inventoried_by>0&&(int)$inventoried_by!==$session_actor){
		$error='actor_override_denied';
		return false;
	}
	$actor=$session_actor;
	$d=hrm_tim_001_date($as_of);
	if($d===false){
		$error='inventory_date_invalid';
		return false;
	}
	$q=db_query('SELECT * FROM '.TB_PREF.'leave_balances ORDER BY balance_id');
	if(!$q){
		$error='legacy_balance_inventory_unreadable';
		return false;
	}
	$count=0;
	while($b=db_fetch_assoc($q)){
		$scope=hrm_lve_001_resolve_employee_scope($b['employee_id'],$d,false,$error);
		if($scope===false)return false;
		$payload=array('legacy_balance_id'=>(int)$b['balance_id'],'employee_id'=>(string)$b['employee_id'],'leave_id'=>(int)$b['leave_id'],
			'fiscal_year'=>(int)$b['fiscal_year'],'entitled'=>(string)$b['entitled'],'carried_forward'=>(string)$b['carried_forward'],
			'taken'=>(string)$b['taken'],'pending'=>(string)$b['pending'],'adjusted'=>(string)$b['adjusted']);
		$legacy_sha=hrm_tim_001_hash($payload);
		$evidence=hrm_tim_001_hash(array('source'=>'leave_balances','legacy_balance_sha256'=>$legacy_sha,'as_of_date'=>$d));
		$inv=hrm_tim_001_hash(array('scope'=>$scope,'legacy_balance_sha256'=>$legacy_sha,'evidence_sha256'=>$evidence));
		$sql='INSERT INTO '.TB_PREF.'hrm_leave_opening_inventory (worker_id,employment_id,assignment_id,legal_entity_id,leave_id,fiscal_year,legacy_balance_id,legacy_balance_sha256,as_of_date,unit_code,entitled_units,carried_units,taken_units,pending_units,adjusted_units,provenance_state,evidence_sha256,inventory_sha256,inventoried_by) VALUES ('
			.$scope['worker_id'].','.$scope['employment_id'].','.$scope['assignment_id'].','.$scope['legal_entity_id'].','.(int)$b['leave_id']
			.','.(int)$b['fiscal_year'].','.(int)$b['balance_id'].','.db_escape($legacy_sha).','.db_escape($d).',\'days\','.db_escape($b['entitled'])
			.','.db_escape($b['carried_forward']).','.db_escape($b['taken']).','.db_escape($b['pending']).','.db_escape($b['adjusted'])
			.',\'inventoried\','.db_escape($evidence).','.db_escape($inv).','.$actor.')';
		$id=hrm_lve_001_insert_idempotent('hrm_leave_opening_inventory','opening_inventory_id','inventory_sha256',$inv,$sql,$error);
		if($id===false)return false;
		$count++;
	}
	return $count;
}
function hrm_lve_001_review_opening($inventory_id,$evidence_sha256,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_REVIEW_LEAVE_OPENING')||!is_sha256_hex($evidence_sha256)){
		$error='access_or_evidence_invalid';
		return false;
	}
	begin_transaction();
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_leave_opening_inventory WHERE opening_inventory_id='.(int)$inventory_id.' LIMIT 2 FOR UPDATE');
	$r=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$r||$r['provenance_state']!=='inventoried'||(int)$r['inventoried_by']===$actor){
		cancel_transaction();
		$error='independent_reviewer_required';
		return false;
	}
	$sha=hrm_tim_001_hash(array('opening_inventory_id'=>(int)$inventory_id,'inventory_sha256'=>$r['inventory_sha256'],'review_evidence_sha256'=>$evidence_sha256,
		'reviewed_by'=>$actor));
	$sql='INSERT INTO '.TB_PREF.'hrm_leave_reconciliations (projection_id,legacy_balance_id,legacy_balance_sha256,difference_units,reconciliation_state,evidence_sha256,reconciliation_sha256,reviewed_by) VALUES (0,'
		.(int)$r['legacy_balance_id'].','.db_escape($r['legacy_balance_sha256']).',0,\'opening_reviewed\','.db_escape($evidence_sha256)
		.','.db_escape($sha).','.$actor.')';
	$id=hrm_lve_001_insert_idempotent('hrm_leave_reconciliations','reconciliation_id','reconciliation_sha256',$sha,$sql,$error);
	if($id===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('reconciliation_id'=>$id,'reconciliation_sha256'=>$sha);
}
function hrm_lve_001_execute_opening($inventory_id,$reconciliation_id,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_EXECUTE_LEAVE_LEDGER')){
		$error='access_denied';
		return false;
	}
	begin_transaction();
	$q=db_query('SELECT i.*,r.reconciliation_id,r.reconciliation_state,r.reviewed_by,r.reconciliation_sha256 FROM '.TB_PREF.'hrm_leave_opening_inventory i INNER JOIN '
		.TB_PREF.'hrm_leave_reconciliations r ON r.legacy_balance_id=i.legacy_balance_id WHERE i.opening_inventory_id='.(int)$inventory_id
		.' AND r.reconciliation_id='.(int)$reconciliation_id.' LIMIT 2 FOR UPDATE');
	$x=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$x||$x['reconciliation_state']!=='opening_reviewed'||$actor===(int)$x['inventoried_by']||$actor===(int)$x['reviewed_by']||(int)$x['inventoried_by']===(int)$x['reviewed_by']){
		cancel_transaction();
		$error='three_party_opening_separation_required';
		return false;
	}
	$scope=hrm_lve_001_resolve_assignment_scope((int)$x['assignment_id'],$x['as_of_date'],true,$error);
	if($scope===false){
		cancel_transaction();
		return false;
	}
	$policy=hrm_lve_001_policy_for_scope($scope,(int)$x['leave_id'],$x['as_of_date'],$error);
	if($policy===false){
		cancel_transaction();
		return false;
	}
	$ent=hrm_lve_001_get_or_create_entitlement($scope,$policy,$x['as_of_date'],$error);
	if($ent===false){
		cancel_transaction();
		return false;
	}
	$opening=(float)$x['entitled_units']+(float)$x['carried_units']+(float)$x['adjusted_units']-(float)$x['taken_units']-(float)$x['pending_units'];
	$src=hrm_tim_001_hash(array('inventory_sha256'=>$x['inventory_sha256'],'reconciliation_sha256'=>$x['reconciliation_sha256']));
	$m=hrm_lve_001_append_movement($ent,$policy,$x['as_of_date'],'opening',hrm_lve_001_decimal($opening,(int)$policy['rounding_scale']),
		'legacy_migration','opening-'.$inventory_id,$src,null,null,'opening:'.$inventory_id.':'.$reconciliation_id,$error);
	if($m===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return $m;
}

function hrm_lve_001_sync_legacy_projection($employee_id,$leave_id,$fiscal_year,$as_of,&$error=null){
	$error=null;
	$scope=hrm_lve_001_resolve_employee_scope($employee_id,$as_of,false,$error);
	if($scope===false)return false;
	$q=db_query('SELECT e.entitlement_id,e.entitlement_units FROM '.TB_PREF.'hrm_leave_entitlements e WHERE e.worker_id='.$scope['worker_id']
		.' AND e.leave_id='.(int)$leave_id.' AND e.cycle_start<='.db_escape($as_of).' AND e.cycle_end>='.db_escape($as_of).' ORDER BY e.entitlement_id DESC LIMIT 1');
	$e=$q?db_fetch_assoc($q):false;
	if(!$e){
		$error='governed_entitlement_missing';
		return false;
	}
	$p=hrm_lve_001_projection((int)$e['entitlement_id'],$as_of,$error);
	if($p===false)return false;
	$use=hrm_lve_001_other_version_use((int)$e['entitlement_id'],$as_of,$error);
	if($use===false)return false;
	$taken=(float)$p['consumed_units']+$use['consumed'];
	$pending=(float)$p['reserved_units']+$use['reserved'];
	$entitled=(float)$p['available_units']-$use['net']+$pending+$taken;
	$carried=$p['carried_units'];
	$adjusted=0;
	return hrm_lve_001_with_projection_write(function()use($employee_id,$leave_id,$fiscal_year,$entitled,$carried,$taken,$pending,
		$adjusted){return save_leave_balance($employee_id,$leave_id,$fiscal_year,$entitled,$carried,$taken,$pending,$adjusted);});
}
function hrm_lve_001_append_adjustment($entitlement_id,$kind,$units,$reason_sha256,$predecessor_movement_id=null,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	$perm=$kind==='donation_out'||$kind==='donation_in'?'SA_HRM_DONATE_LEAVE':($kind==='cashout'?'SA_HRM_CASHOUT_LEAVE':'SA_HRM_RECOVER_LEAVE');
	if($actor<=0||!current_user_has_access($perm)||!is_sha256_hex($reason_sha256)){
		$error='access_or_evidence_invalid';
		return false;
	}
	if(in_array($kind,array('correction','reversal'),true)&&empty($predecessor_movement_id)){
		$error='adjustment_predecessor_required';
		return false;
	}
	$q=db_query('SELECT e.*,p.* FROM '.TB_PREF.'hrm_leave_entitlements e INNER JOIN '.TB_PREF.'hrm_leave_policy_versions p ON p.policy_version_id=e.policy_version_id WHERE e.entitlement_id='
		.(int)$entitlement_id.' LIMIT 2');
	$r=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$r){
		$error='entitlement_missing';
		return false;
	}
	if(($kind==='donation_out'||$kind==='donation_in')&&!$r['donation_allowed']){
		$error='donation_not_allowed';
		return false;
	}
	if($kind==='cashout'&&!$r['cashout_allowed']){
		$error='cashout_not_allowed';
		return false;
	}
	if(!in_array($kind,array('donation_out','donation_in','cashout','correction','reversal'),true)){
		$error='adjustment_kind_invalid';
		return false;
	}
	$available=hrm_lve_001_available_units($entitlement_id,date('Y-m-d'),$error);
	if($available===false)return false;
	if(in_array($kind,array('donation_out','cashout'),true)&&!hrm_lve_001_can_consume($available,$r['negative_balance_limit_units'],
		$units,$error)){
		$error='insufficient_governed_leave_balance';
		return false;
	}
	$cmd='adjust:'.$kind.':'.$entitlement_id.':'.substr($reason_sha256,0,32);
	return hrm_lve_001_append_movement($r,$r,date('Y-m-d'),$kind,$units,'governed_adjustment',$kind,$reason_sha256,null,$predecessor_movement_id,
		$cmd,$error);
}
function hrm_lve_001_record_recovery_evidence($reconciliation_id,$action_token,$source_sha256,$evidence_sha256,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	$action=hrm_tim_001_token($action_token,64);
	if($actor<=0||!current_user_has_access('SA_HRM_RECOVER_LEAVE')||$action===false||!is_sha256_hex($source_sha256)||!is_sha256_hex($evidence_sha256)){
		$error='recovery_evidence_invalid';
		return false;
	}
	$q=db_query('SELECT reconciliation_sha256 FROM '.TB_PREF.'hrm_leave_reconciliations WHERE reconciliation_id='.(int)$reconciliation_id
		.' LIMIT 2');
	if(!$q||db_num_rows($q)!==1){
		$error='reconciliation_missing';
		return false;
	}
	$r=db_fetch_assoc($q);
	$sha=hrm_tim_001_hash(array('reconciliation_sha256'=>$r['reconciliation_sha256'],'action_token'=>$action,'source_sha256'=>$source_sha256,
		'evidence_sha256'=>$evidence_sha256,'executed_by'=>$actor));
	$sql='INSERT INTO '.TB_PREF.'hrm_leave_recovery_evidence (reconciliation_id,action_token,source_sha256,evidence_sha256,recovery_sha256,executed_by) VALUES ('
		.(int)$reconciliation_id.','.db_escape($action).','.db_escape($source_sha256).','.db_escape($evidence_sha256).','.db_escape($sha)
		.','.$actor.')';
	$id=hrm_lve_001_insert_idempotent('hrm_leave_recovery_evidence','recovery_evidence_id','recovery_sha256',$sha,$sql,$error);
	return $id===false?false:array('recovery_evidence_id'=>$id,'recovery_sha256'=>$sha);
}

function hrm_lve_001_apply_cycle_boundary($entitlement_id,$successor_date,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_EXECUTE_LEAVE_LEDGER')){
		$error='access_denied';
		return false;
	}
	begin_transaction();
	$q=db_query('SELECT e.*,p.* FROM '.TB_PREF.'hrm_leave_entitlements e INNER JOIN '.TB_PREF.'hrm_leave_policy_versions p ON p.policy_version_id=e.policy_version_id WHERE e.entitlement_id='
		.(int)$entitlement_id.' LIMIT 2 FOR UPDATE');
	$x=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$x||$successor_date<=$x['cycle_end']){
		cancel_transaction();
		$error='cycle_boundary_invalid';
		return false;
	}
	$proj=hrm_lve_001_projection($entitlement_id,$x['cycle_end'],$error);
	if($proj===false){
		cancel_transaction();
		return false;
	}
	$scope=hrm_lve_001_resolve_assignment_scope((int)$x['assignment_id'],$successor_date,true,$error);
	if($scope===false){
		cancel_transaction();
		return false;
	}
	$policy=hrm_lve_001_policy_for_scope($scope,(int)$x['leave_id'],$successor_date,$error);
	if($policy===false){
		cancel_transaction();
		return false;
	}
	$next=hrm_lve_001_get_or_create_entitlement($scope,$policy,$successor_date,$error);
	if($next===false){
		cancel_transaction();
		return false;
	}
	$amount=0.0;
	if(!empty($x['carryover_enabled'])){
		$amount=max(0.0,(float)$proj['available_units']);
		if($x['carryover_cap_units']!==null)$amount=min($amount,(float)$x['carryover_cap_units']);
	}
	if($amount>0.0000005){
		$src=hrm_tim_001_hash(array('predecessor_entitlement_sha256'=>$x['entitlement_sha256'],'predecessor_movement_set_sha256'=>$proj['movement_set_sha256'],
			'successor_entitlement_sha256'=>$next['entitlement_sha256'],'carryover_units'=>hrm_lve_001_decimal($amount,(int)$policy['rounding_scale'])));
		$m=hrm_lve_001_append_movement($next,$policy,$successor_date,'carryover',hrm_lve_001_decimal($amount,(int)$policy['rounding_scale']),
			'cycle_boundary','entitlement-'.$entitlement_id,$src,null,null,'carryover:'.$entitlement_id.':'.$next['entitlement_id'],
			$error);
		if($m===false){
			cancel_transaction();
			return false;
		}
	}
	commit_transaction();
	return array('successor_entitlement_id'=>(int)$next['entitlement_id'],'carryover_units'=>hrm_lve_001_decimal($amount,(int)$policy['rounding_scale']));
}
function hrm_lve_001_expire_carryover_through($entitlement_id,$as_of,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_EXECUTE_LEAVE_LEDGER')){
		$error='access_denied';
		return false;
	}
	$q=db_query('SELECT e.*,p.* FROM '.TB_PREF.'hrm_leave_entitlements e INNER JOIN '.TB_PREF.'hrm_leave_policy_versions p ON p.policy_version_id=e.policy_version_id WHERE e.entitlement_id='
		.(int)$entitlement_id.' LIMIT 2');
	$x=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$x){
		$error='entitlement_missing';
		return false;
	}
	if($x['expiry_days']===null)return true;
	$expiry=(new DateTimeImmutable($x['cycle_start'],new DateTimeZone('UTC')))->modify('+'.(int)$x['expiry_days'].' days')->format('Y-m-d');
	if($as_of<$expiry)return true;
 $q=db_query('SELECT COALESCE(SUM(CASE WHEN movement_kind=\'carryover\' THEN units ELSE 0 END),0) carry_units,'
   .'COALESCE(SUM(CASE WHEN movement_kind=\'expiry\' THEN units ELSE 0 END),0) expired_units,'
   .'COALESCE(SUM(CASE WHEN movement_kind IN (\'consumption\',\'donation_out\',\'cashout\') THEN units '
   .'ELSE 0 END),0) debit_units,COALESCE(SUM(CASE WHEN movement_kind IN (\'opening\',\'grant\','
   .'\'accrual\',\'donation_in\',\'correction\',\'reversal\') THEN units ELSE 0 END),0) current_units '
   .'FROM '
   .TB_PREF.'hrm_leave_movements WHERE entitlement_id='.(int)$entitlement_id.' AND effective_date<='.db_escape($as_of));
 $r=$q?db_fetch_assoc($q):false;
 if(!$r){
   $error='expiry_state_unreadable';
   return false;
 }
 $carry=max(0.0,(float)$r['carry_units']-(float)$r['expired_units']);
 $debits=max(0.0,(float)$r['debit_units']);
 $current=max(0.0,(float)$r['current_units']);
 if($x['carryover_consumption_order']==='carryover_first')$remaining=max(0.0,$carry-$debits);
 elseif($x['carryover_consumption_order']==='current_first')$remaining=max(0.0,$carry-max(0.0,$debits-$current));
 else{
   $error='carryover_consumption_order_invalid';
   return false;
 }
 if($remaining<=0.0000005)return true;
 $src=hrm_tim_001_hash(array('entitlement_sha256'=>$x['entitlement_sha256'],'expiry_date'=>$expiry,'carryover_consumption_order'=>$x['carryover_consumption_order'],
   'carryover_remaining'=>hrm_lve_001_decimal($remaining,(int)$x['rounding_scale'])));
 return hrm_lve_001_append_movement($x,$x,$expiry,'expiry',hrm_lve_001_decimal($remaining,(int)$x['rounding_scale']),'policy_expiry',
   'entitlement-'.$entitlement_id,$src,null,null,'expiry:'.$entitlement_id.':'.$expiry,$error)!==false;
 }
function hrm_lve_001_donate($from_entitlement_id,$to_entitlement_id,$units,$evidence_sha256,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_DONATE_LEAVE')||!is_sha256_hex($evidence_sha256)){
		$error='access_or_evidence_invalid';
		return false;
	}
	if((int)$from_entitlement_id===(int)$to_entitlement_id){
		$error='donation_self_target_invalid';
		return false;
	}
	begin_transaction();
	$rows=array();
	foreach(array($from_entitlement_id,$to_entitlement_id) as $id){
		$q=db_query('SELECT e.*,p.* FROM '.TB_PREF.'hrm_leave_entitlements e INNER JOIN '.TB_PREF.'hrm_leave_policy_versions p ON p.policy_version_id=e.policy_version_id WHERE e.entitlement_id='
			.(int)$id.' LIMIT 2 FOR UPDATE');
		$r=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
		if(!$r||empty($r['donation_allowed'])){
			cancel_transaction();
			$error='donation_entitlement_not_allowed';
			return false;
		}
		$rows[]=$r;
	}
	if($rows[0]['unit_code']!==$rows[1]['unit_code']||(int)$rows[0]['leave_id']!==(int)$rows[1]['leave_id']||(int)$rows[0]['legal_entity_id']!==(int)$rows[1]['legal_entity_id']){
		cancel_transaction();
		$error='donation_scope_mismatch';
		return false;
	}
	$available=hrm_lve_001_available_units((int)$from_entitlement_id,date('Y-m-d'),$error);
	if($available===false||!hrm_lve_001_can_consume($available,$rows[0]['negative_balance_limit_units'],$units,$error)){
		cancel_transaction();
		if($error===null)$error='insufficient_governed_leave_balance';
		return false;
	}
	$u=hrm_lve_001_decimal($units,(int)$rows[0]['rounding_scale']);
	$src=hrm_tim_001_hash(array('from'=>$rows[0]['entitlement_sha256'],'to'=>$rows[1]['entitlement_sha256'],'units'=>$u,'evidence_sha256'=>$evidence_sha256));
	$out=hrm_lve_001_append_movement($rows[0],$rows[0],date('Y-m-d'),'donation_out',$u,'leave_donation','to-'.$to_entitlement_id,
		$src,null,null,'donation:'.$from_entitlement_id.':'.$to_entitlement_id.':out:'.substr($evidence_sha256,0,20),$error);
	if($out===false){
		cancel_transaction();
		return false;
	}
	$in=hrm_lve_001_append_movement($rows[1],$rows[1],date('Y-m-d'),'donation_in',$u,'leave_donation','from-'.$from_entitlement_id,
		$src,null,null,'donation:'.$from_entitlement_id.':'.$to_entitlement_id.':in:'.substr($evidence_sha256,0,20),$error);
	if($in===false){
		cancel_transaction();
		return false;
	}
	commit_transaction();
	return array('donation_out_movement_id'=>$out['movement_id'],'donation_in_movement_id'=>$in['movement_id']);
}

/** Explicit PAY-CORE-003 approved-input boundary. LVE does not calculate pay, GL, tax or payment. */
function hrm_lve_001_send_movement_to_payroll($movement_id,$payroll_period_id,$command_key,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_EXECUTE_LEAVE_PAYROLL')){
		$error='access_denied';
		return false;
	}
	$cmd=hrm_tim_001_token($command_key,160);
	if($cmd===false){
		$error='command_key_invalid';
		return false;
	}
	begin_transaction();
	$q=db_query('SELECT m.*,p.policy_sha256 FROM '.TB_PREF.'hrm_leave_movements m INNER JOIN '.TB_PREF.'hrm_leave_policy_versions p ON p.policy_version_id=m.policy_version_id WHERE m.movement_id='
		.(int)$movement_id.' AND m.movement_kind=\'consumption\' LIMIT 2 FOR UPDATE');
	$m=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$m){
		cancel_transaction();
		$error='approved_leave_movement_missing';
		return false;
	}
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_leave_payroll_handoffs WHERE command_key='.db_escape($cmd).' LIMIT 2 FOR UPDATE');
	if(!$q||db_num_rows($q)>1){
		cancel_transaction();
		$error='handoff_command_state_invalid';
		return false;
	}
	if(db_num_rows($q)===1){
		$old=db_fetch_assoc($q);
		if((int)$old['movement_id']!==(int)$movement_id){
			cancel_transaction();
			$error='handoff_replay_mismatch';
			return false;
		}
		commit_transaction();
		return $old;
	}
	$rel=hrm_tim_001_resolve_payroll_relationship((int)$m['assignment_id'],$m['effective_date'],true,$error);
	if($rel===false){
		cancel_transaction();
		return false;
	}
	$q=db_query('SELECT c.calendar_period_id FROM '.TB_PREF.'payroll_periods lp INNER JOIN '.TB_PREF.'hrm_payroll_legacy_period_conversion_receipts c ON c.legacy_period_id=lp.period_id WHERE lp.period_id='
		.(int)$payroll_period_id.' AND lp.from_date<='.db_escape($m['effective_date']).' AND lp.to_date>='.db_escape($m['effective_date'])
		.' LIMIT 2 FOR UPDATE');
	$period=$q&&db_num_rows($q)===1?db_fetch_assoc($q):false;
	if(!$period){
		cancel_transaction();
		$error='payroll_period_out_of_scope';
		return false;
	}
	$q=db_query('SELECT * FROM '.TB_PREF.'hrm_leave_payroll_mappings WHERE legal_entity_id='.(int)$m['legal_entity_id'].' AND leave_id='
		.(int)$m['leave_id'].' AND effective_from<='.db_escape($m['effective_date']).' AND (effective_to IS NULL OR effective_to>='
		.db_escape($m['effective_date']).') ORDER BY effective_from DESC,mapping_id DESC LIMIT 2 FOR UPDATE');
	if(!$q||db_num_rows($q)!==1){
		cancel_transaction();
		$error='leave_payroll_mapping_ambiguous_or_missing';
		return false;
	}
	$map=db_fetch_assoc($q);
	if($map['unit_code']!==$m['unit_code']){
		cancel_transaction();
		$error='leave_payroll_unit_mismatch';
		return false;
	}
	$source=hrm_tim_001_hash(array('movement_sha256'=>$m['movement_sha256'],'mapping_sha256'=>$map['mapping_sha256'],'adapter_version'=>HRM_LVE_001_PAYROLL_ADAPTER_VERSION));
	$candidate=array('payroll_relationship_id'=>(int)$rel['payroll_relationship_id'],'assignment_id'=>(int)$m['assignment_id'],
		'element_version_id'=>(int)$map['element_version_id'],'input_definition_id'=>(int)$map['input_definition_id'],'effective_date'=>$m['effective_date'],
		'value_type'=>'decimal','value'=>$m['units'],'source_kind'=>'hrm_lve_001_approved_leave','source_event_id'=>(string)$movement_id,
		'source_sha256'=>$source,'approval_evidence_sha256'=>$m['source_sha256']);
	$pc3=hrm_pay_core_003_write_approved_input($candidate,$error);
	if($pc3===false){
		cancel_transaction();
		return false;
	}
	$sha=hrm_tim_001_hash(array('movement_id'=>(int)$movement_id,'payroll_relationship_id'=>(int)$rel['payroll_relationship_id'],
		'payroll_period_id'=>(int)$payroll_period_id,'calendar_period_id'=>(int)$period['calendar_period_id'],'approved_input_id'=>(int)$pc3['approved_input_id'],
		'approved_input_sha256'=>$pc3['input_sha256'],'adapter_version'=>HRM_LVE_001_PAYROLL_ADAPTER_VERSION,'command_key'=>$cmd,
		'executed_by'=>$actor));
	$sql='INSERT INTO '.TB_PREF.'hrm_leave_payroll_handoffs (movement_id,payroll_relationship_id,payroll_period_id,calendar_period_id,assignment_id,unit_code,approved_input_id,approved_input_sha256,adapter_version,command_key,handoff_sha256,executed_by) VALUES ('
		.(int)$movement_id.','.(int)$rel['payroll_relationship_id'].','.(int)$payroll_period_id.','.(int)$period['calendar_period_id']
		.','.(int)$m['assignment_id'].','.db_escape($m['unit_code']).','.(int)$pc3['approved_input_id'].','.db_escape($pc3['input_sha256'])
		.','.db_escape(HRM_LVE_001_PAYROLL_ADAPTER_VERSION).','.db_escape($cmd).','.db_escape($sha).','.$actor.')';
	if(!db_query($sql)){
		cancel_transaction();
		$error='payroll_handoff_insert_failed';
		return false;
	}
	$id=(int)db_insert_id();
	commit_transaction();
	return array('handoff_id'=>$id,'handoff_sha256'=>$sha,'approved_input_id'=>(int)$pc3['approved_input_id'],'approved_input_sha256'=>$pc3['input_sha256']);
}
function hrm_lve_001_create_payroll_mapping(array $x,&$error=null){
	$error=null;
	$actor=current_user_id_or_zero();
	if($actor<=0||!current_user_has_access('SA_HRM_MAP_LEAVE_PAYROLL')){
		$error='access_denied';
		return false;
	}
	foreach(array('legal_entity_id','leave_id','effective_from','element_version_id','input_definition_id','unit_code') as $k)if(!isset($x[$k])){
		$error='mapping_field_missing';
		return false;
	}
	$from=hrm_tim_001_date($x['effective_from']);
	$to=empty($x['effective_to'])?null:hrm_tim_001_date($x['effective_to']);
	$unit=hrm_lve_001_allowed_unit($x['unit_code']);
	if((int)$x['legal_entity_id']<=0||(int)$x['leave_id']<=0||$from===false||($to!==null&&($to===false||$to<$from))||(int)$x['element_version_id']<=0||(int)$x['input_definition_id']<=0||$unit===false){
		$error='mapping_invalid';
		return false;
	}
	$error=payroll_mapping_target_refusal($x['element_version_id'],$x['input_definition_id'],$from,$to);
	if($error!=='')return false;
	$error=null;
	$pred=empty($x['predecessor_mapping_id'])?null:(int)$x['predecessor_mapping_id'];
	$payload=array('legal_entity_id'=>(int)$x['legal_entity_id'],'leave_id'=>(int)$x['leave_id'],'effective_from'=>$from,'effective_to'=>$to,
		'element_version_id'=>(int)$x['element_version_id'],'input_definition_id'=>(int)$x['input_definition_id'],'unit_code'=>$unit,
		'predecessor_mapping_id'=>$pred,'created_by'=>$actor);
	$sha=hrm_tim_001_hash($payload);
	$sql='INSERT INTO '.TB_PREF.'hrm_leave_payroll_mappings (legal_entity_id,leave_id,effective_from,effective_to,element_version_id,input_definition_id,unit_code,predecessor_mapping_id,mapping_sha256,created_by) VALUES ('
		.$payload['legal_entity_id'].','.$payload['leave_id'].','.db_escape($from).','.($to===null?'NULL':db_escape($to)).','.$payload['element_version_id']
		.','.$payload['input_definition_id'].','.db_escape($unit).','.($pred===null?'NULL':$pred).','.db_escape($sha).','.$actor
		.')';
	$id=hrm_lve_001_insert_idempotent('hrm_leave_payroll_mappings','mapping_id','mapping_sha256',$sha,$sql,$error);
	return $id===false?false:array('mapping_id'=>$id,'mapping_sha256'=>$sha);
}

/**
 * The newest leave policy version of a policy code in a legal entity: the predecessor of its next version.
 *
 * @param int $legal_entity_id Legal entity
 * @param string $policy_code Policy code
 * @return int|null The id, or null when there is none yet
 */
function hrm_leave_latest_policy_version_id($legal_entity_id, $policy_code) {
	$q = db_query(
		'SELECT policy_version_id FROM ' . TB_PREF . 'hrm_leave_policy_versions'
		. ' WHERE legal_entity_id=' . (int)$legal_entity_id
		. ' AND policy_code=' . db_escape($policy_code)
		. ' ORDER BY effective_from DESC,policy_version_id DESC LIMIT 1'
	);
	if ($q && db_num_rows($q) === 1) {
		$row = db_fetch_assoc($q);
		return (int)$row['policy_version_id'];
	}
	return null;
}

/**
 * Every leave policy version with its leave type name, by legal entity, policy code and newest version first.
 *
 * @return resource|false Rows of hrm_leave_policy_versions plus leave_name
 */
function get_leave_policy_versions_with_leave_names() {
	return db_query(
		'SELECT p.*,l.leave_name FROM ' . TB_PREF . 'hrm_leave_policy_versions p'
		. ' LEFT JOIN ' . TB_PREF . 'leave_types l ON l.leave_id=p.leave_id'
		. ' ORDER BY p.legal_entity_id,p.policy_code,p.effective_from DESC,p.policy_version_id DESC'
	);
}
