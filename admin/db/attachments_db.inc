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

/**
 * Change the record of a general attachment: its document type, entity or transaction, description and date.
 * The stored file is replaced only through replace_attachment_file() in includes/attachment_service.inc.
 *
 * @param int    $selected_id  Attachment id.
 * @param int    $type_no      Document type (ST_* constant) the attachment belongs to.
 * @param int    $trans_no     Transaction or entity number the attachment belongs to.
 * @param string $description  Document title.
 * @param string $tran_date    Document date in SQL format; empty means today.
 * @return mixed False when the shared-record fence refuses the target record.
 */
function update_attachment($selected_id, $type_no, $trans_no, $description, $tran_date = '') {
	require_once dirname(dirname(__DIR__)).'/tracking/includes/tracking_shared_record_authority.inc';
	if ($tran_date === '')
		$tran_date = date2sql(Today());
	return dimension_shared_record_bound_write($type_no, $trans_no, function() use ($selected_id, $type_no, $trans_no, $description, $tran_date) {
	$sql = "UPDATE ".TB_PREF."attachments SET
		type_no=".db_escape($type_no).",
		trans_no=".db_escape($trans_no).",
		description=".db_escape($description).",
		tran_date=".db_escape($tran_date)." WHERE id=".db_escape($selected_id);
	return db_query($sql, 'Attachment could not be updated');
	});
}

/**
 * Delete the record of one attachment. Callers remove the stored file first through
 * delete_attachment_with_file() in includes/attachment_service.inc, which decides retained evidence.
 *
 * @param int $id Attachment id.
 */
function delete_attachment($id) {
	$sql = "DELETE FROM ".TB_PREF."attachments WHERE id = ".db_escape($id);
	db_query($sql, 'Could not delete attachment');
}

function get_attachment_string($type, $id) {
	global $path_to_root;

	$str = '';    
	$sql = "SELECT * FROM ".TB_PREF."attachments WHERE type_no=".db_escape($type)." AND trans_no=".db_escape($id)." ORDER BY trans_no";

	$return = db_query($sql, 'Could not retrieve attachments');

	while ($attachment = db_fetch($return)) {
		if (strlen($str))
			$str = $str . " \n";    
			$str .= _('Attached File:')." <a target='_blank' href='$path_to_root/admin/attachments.php?vw=".$attachment['id']."' onclick='javascript:openWindow(this.href, this.target);return false;'> ".$attachment['id']." ".$attachment['description'].' - '.$attachment['filename'].'</a><br>';
	}
	return $str."<br>";
}

function get_attached_documents($type, $trans_no=false) {
	$sql = "SELECT * FROM ".TB_PREF."attachments WHERE type_no=".db_escape($type);
	if ($trans_no)
		$sql .= " AND trans_no=".db_escape($trans_no);
	$sql .= " ORDER BY trans_no";
	return db_query($sql, 'Could not retrieve attachments');
}

function get_attachment($id) {
	$sql = "SELECT * FROM ".TB_PREF."attachments WHERE id=".db_escape($id);
	$result = db_query($sql, 'Could not retrieve attachments');
	return db_fetch($result);
}

function has_attachment($type, $id) {
	$sql = "SELECT DISTINCT * FROM ".TB_PREF."attachments WHERE type_no=".db_escape($type)." AND trans_no=".db_escape($id);
	$result = db_query($sql, 'Could not retrieve attachments');
	$myrow = db_fetch($result);

	return $myrow === false ? 0 : $myrow['id'];
}

function get_sql_for_attached_documents($type, $id_no) {
	// $_POST['trans_no'] will be used to store the customer_id or supplier_id for them
	$sql = "SELECT trans_no, description, filename, filesize, filetype, tran_date, id, type_no FROM ".TB_PREF."attachments WHERE type_no=".db_escape($type);

	if(($type == ST_CUSTOMER || $type == ST_SUPPLIER || $type == ST_ITEM || $type == ST_FIXEDASSET || $type == ST_BANKACCOUNT || $type == ST_EMPLOYEE) && $id_no != null)
		$sql .=" AND trans_no = ".db_escape($id_no);

	$sql .= " ORDER BY trans_no DESC";

	return $sql;
}

function move_trans_attachments($type, $trans_from, $trans_to) {
	require_once dirname(dirname(__DIR__)).'/tracking/includes/tracking_shared_record_authority.inc';
	return dimension_shared_record_bound_write($type, $trans_to, function() use ($type, $trans_from, $trans_to) {
	$sql = "UPDATE ".TB_PREF."attachments SET trans_no=".db_escape($trans_to)." WHERE type_no=".db_escape($type)." AND trans_no=".db_escape($trans_from);
	db_query($sql, 'cannot move atachments');
	});
}
