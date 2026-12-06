<?php
/**
 * Cost & Profit Tracking module bootstrap: what the module adds to the core hooks.
 *
 * Declared in tracking/module.json and loaded by includes/hooks.inc (module_bootstraps_load()) before the extension
 * hooks.php files. It registers the Tracking document guard around the db_prewrite/db_postwrite extension hooks (an
 * extension may not change the Tracking classification the operator and the approval path decided) and the posting
 * parity check that refuses to activate a package whose economic pages copy core pages without accepted parity.
 */
require_once __DIR__.'/tracking_integration_hook_guard.inc';

register_document_hook_guard('tracking', 'dimension_integration_hook_active', 'dimension_integration_hook_seal',
	'dimension_integration_hook_enforce');
register_extension_activation_check('tracking', 'dimension_extension_activation_refusal');

/**
 * Posting parity activation check (read-only). Allows the package when its Tracking posting parity is accepted or
 * the parity authority is not deployed (nothing profiled, behavior unchanged).
 *
 * @param string $ext Package name.
 * @return string '' when the package may be activated, else the message that refuses it.
 */
function dimension_extension_activation_refusal($ext)
{
	$authority = __DIR__.'/tracking_extension_posting_parity.inc';
	if (!is_file($authority))
		return '';
	require_once $authority;
	$gate = dimension_extension_parity_activation_gate($ext);
	if ($gate['allowed'])
		return '';
	return sprintf(_("Package '%s' cannot be activated: its tracking posting parity is not accepted (%s)."), $ext, $gate['code']);
}
