<?php
/**
 * Read a 32-byte encryption key from its key file. Shared by the Person sensitive-data store and the hire payload
 * store, and by their key rotations.
 */

/**
 * Load a base64 key file, refusing links, files readable by group or others (on POSIX), and a key whose SHA-256
 * prefix is not the key id.
 *
 * @param string $path
 * @param string $key_id 16 lowercase hex characters: the first 16 of the key's SHA-256
 * @return string|false the 32 raw key bytes
 */
function hrm_load_private_key_file($path, $key_id)
{
	if (!is_file($path) || is_link($path)
		|| preg_match('/^[a-f0-9]{16}$/D', (string)$key_id) !== 1)
		return false;
	@chmod($path, 0600);
	$permissions = @fileperms($path);
	if (DIRECTORY_SEPARATOR === '/'
		&& ($permissions === false || ($permissions & 0077) !== 0))
		return false;
	$key = base64_decode(trim((string)@file_get_contents($path)), true);
	return is_string($key) && strlen($key) === 32
		&& substr(hash('sha256', $key), 0, 16) === $key_id ? $key : false;
}
