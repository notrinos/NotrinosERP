<?php
namespace Notrinos\Core;

/**
 * An entry form whose document was sent for approval.
 *
 * The open document leaves the session, so an old window or a second press cannot send it again. Its type stays, because
 * the page needs it for the right of the user.
 */
final class SentDocument
{
	/**
	 * Take a document that waits for approval out of its form.
	 *
	 * @param string $name Session name of the open document
	 * @param int $draft_id Approval request
	 */
	public static function close($name, $draft_id)
	{
		$document = $_SESSION[$name] ?? null;
		$_SESSION['sent_documents'][$name] = array('type' => $document->trans_type ?? null, 'fixed_asset' => !empty($document->fixed_asset), 'draft_id' => (int)$draft_id);
		unset($_SESSION[$name]);
	}

	/** Type of the open document, or of the one that was sent last from this form. */
	public static function type($name)
	{
		return isset($_SESSION[$name]) ? $_SESSION[$name]->trans_type ?? null : $_SESSION['sent_documents'][$name]['type'] ?? null;
	}

	/** Whether the open document, or the one that was sent last from this form, is for fixed assets. */
	public static function isFixedAsset($name)
	{
		return isset($_SESSION[$name]) ? !empty($_SESSION[$name]->fixed_asset) : !empty($_SESSION['sent_documents'][$name]['fixed_asset']);
	}

	/**
	 * End the page when its document is not open any more. Nothing of the old form is used. An open document replaces the
	 * one that was sent last, so an old window does not name the request of an earlier document.
	 *
	 * @param string $name Session name of the open document
	 * @param array $links Text of a link => parameters of this page that start a new document
	 */
	public static function stopWithoutDocument($name, array $links)
	{
		global $Ajax;
		if (isset($_SESSION[$name])) {
			$_SESSION['sent_documents'][$name] = array('type' => self::type($name), 'fixed_asset' => self::isFixedAsset($name), 'draft_id' => 0);
			return;
		}
		$draft_id = $_SESSION['sent_documents'][$name]['draft_id'] ?? 0;
		display_error($draft_id ? sprintf(_('This document was already sent for approval as draft #%d. Nothing was sent again.'), $draft_id)
			: _('This document is no longer open. Nothing was saved. Start a new one.'));
		foreach ($links as $text => $parameters)
			hyperlink_params($_SERVER['PHP_SELF'], $text, $parameters);
		$Ajax->activate('_page_body');
		display_footer_exit();
	}
}
