<?php
/*
 * remote_printer class.
 * All needed filters should be set for the printer in printercap file.
 * Based on PrintSendLPR class by Mick Sear, eCreate
 */
 
class remote_printer {

	var $host;
	var $port;
	var $timeout;
	var $queue;
	//
	//	Setting connection parameters
	//
	function __construct($queue, $host='', $port=515, $timeout=20){
		if ($host == '')
			$host = $_SERVER['REMOTE_ADDR']; // default is user's host
		$this->host = $host;
		$this->port = $port;
		$this->timeout = $timeout;
		$this->queue = $queue;
	}

	/** LPD accepts a command with a single NUL byte. A closed connection is not an acknowledgement. */
	private static function read_acknowledgement($stream, $error) {
		$ack = fread($stream, 1);
		if ($ack === "\0")
			return '';
		if ($ack === false || $ack === '')
			return $error;
		return $error.' ('.ord($ack).')';
	}

	//
	//	Send file to remote network printer.
	// 
	function print_file($fname){
		
		$queue = $this->queue;

		//Private static function prints waiting jobs on the queue.
		$ret = $this->flush_queue($queue);
		// if($ret) return $ret;

		//Open a new connection to send the control file and data.
		$stream = @fsockopen("tcp://".$this->host, $this->port, $errNo, $errStr, $this->timeout);
		if(!$stream)
			return _('Cannot open connection to printer').":<br>$errStr";
		
		if (!isset($_SESSION['_print_job']))
			$_SESSION['print_job'] = 0;
		
		$job = $_SESSION['print_job']++;
			//Set printer to receive file
		fwrite($stream, chr(2).$queue."\n");
		$error = self::read_acknowledgement($stream, _('Printer does not acept the job'));
		if ($error !== '') {
			fclose($stream);
			return $error;
		}
			
		// Send Control file.
		$server = $_SERVER['SERVER_NAME'];
		$ctrl = "H".$server."\nP". substr($_SESSION["wa_current_user"]->loginname,0,31) 
			."\nfdfA".$job.$server."\n";
		fwrite($stream, chr(2).strlen($ctrl)." cfA".$job.$server."\n");
		$error = self::read_acknowledgement($stream, _('Error sending print job control file'));
		if ($error !== '') {
			fclose($stream);
			return $error;
		}
		   
		fwrite($stream, $ctrl.chr(0)); //Write null to indicate end of stream
		$error = self::read_acknowledgement($stream, _('Print control file not accepted'));
		if ($error !== '') {
			fclose($stream);
			return $error;
		}
					   
		$data = fopen($fname, "rb");    
		fwrite($stream, chr(3).filesize($fname)." dfA".$job.$server."\n");
		$error = self::read_acknowledgement($stream, _('Cannot send report to printer'));
		if ($error !== '') {
			fclose($data);
			fclose($stream);
			return $error;
		}
				
		while(!feof($data)){
			if (fwrite($stream, fread($data, 8192))<8192)
				break;
		}
		fwrite($stream, chr(0)); //Write null to indicate end of stream
		$error = self::read_acknowledgement($stream, _('No ack after report printout'));
		if ($error !== '') {
			fclose($data);
			fclose($stream);
			return $error;
		}
			 
		fclose($data);                
		fclose($stream);

		return '';
	}
	//
	//	Print all waiting jobs on remote printer queue.
	//
	function flush_queue($queue){
		$stream = @fsockopen("tcp://".$this->host, $this->port,$errNo, $errStr, $this->timeout);
		if (!$stream){
			return _('Cannot flush printing queue').":<br>".$errStr;
			// .':<br>' . $errNo." (".$errStr.")"; return 0 (success) even on failure
		}
		else {
			//Print any waiting jobs
			fwrite($stream, chr(1).$queue."\n");            
			while(!feof($stream)){
			   fread($stream, 1);
			}
		}
		return false;
	}
}
