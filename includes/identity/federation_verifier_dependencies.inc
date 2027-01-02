<?php
/**********************************************************************
	The library (phpseclib) that checks the identity tokens of
	Federated login.

	The library is part of the release: composer.json requires it and
	vendor/ holds it. Nothing has to be installed or configured on the
	server. This file only confirms that it is there, so that a damaged
	or incomplete copy of the application refuses the sign-in instead of
	skipping the signature check.
***********************************************************************/
require_once(__DIR__.'/federation_verifier_runtime.inc');

/**
 * Report whether the token check library of this installation can be used.
 *
 * @param string $root Application root, the folder that holds vendor/.
 * @return array available (bool) and reason; installed_version when the library is there.
 */
function federation_verifier_dependency_configured_status($root)
{
	foreach (array('curl', 'json') as $extension)
		if (!extension_loaded($extension))
			return array('available'=>false, 'reason'=>'required_extension_missing');
	$autoload = is_string($root) && $root !== '' ? realpath($root.DIRECTORY_SEPARATOR.'vendor'.DIRECTORY_SEPARATOR.'autoload.php') : false;
	if ($autoload === false)
		return array('available'=>false, 'reason'=>'autoload_unavailable');
	require_once($autoload);
	$status = federation_verifier_runtime_status('oidc_code_pkce_v1');
	return array(
		'available'=>$status['available'],
		'reason'=>$status['available'] ? 'ok' : $status['reason'],
		'installed_version'=>$status['installed_version']
	);
}
