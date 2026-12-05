<?php
/**
 * Value checks shared by the Person bank-account and identifier verification commands (request, evidence, promotion
 * and their browser routes). Pure functions: no database, session or request access.
 */

/**
 * Read a verification time written as a UTC date and time (YYYY-MM-DD HH:MM:SS).
 *
 * @param mixed $value
 * @return int|false the Unix time, or false for any other text or a time that does not exist
 */
function person_verification_utc_epoch($value)
{
    if (!is_string($value) || preg_match('/^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}$/D', $value) !== 1)
        return false;
    $zone = new DateTimeZone('UTC');
    $dt = DateTime::createFromFormat('!Y-m-d H:i:s', $value, $zone);
    $errors = DateTime::getLastErrors();
    if (!$dt || ($errors !== false && ((int)$errors['warning_count'] !== 0 || (int)$errors['error_count'] !== 0))
        || $dt->format('Y-m-d H:i:s') !== $value)
        return false;
    $epoch = $dt->getTimestamp();
    return is_int($epoch) && $epoch > 0 ? $epoch : false;
}

/**
 * Compare two digests in constant time, through the session registry's comparison when it is loaded.
 *
 * @param mixed $known
 * @param mixed $actual
 * @return bool
 */
function person_verification_hash_equals($known, $actual)
{
    if (function_exists('session_registry_hash_equals'))
        return session_registry_hash_equals((string)$known, (string)$actual);
    return is_string($known) && is_string($actual) && hash_equals($known, $actual);
}

/**
 * Tell whether a stored row holds every expected value (compared as text), so a retry with the same input can
 * return the stored result.
 *
 * @param mixed $row
 * @param array $expected column => value
 * @return bool
 */
function person_verification_row_matches($row, $expected)
{
    if (!is_array($row))
        return false;
    foreach ($expected as $key => $value) {
        if (!array_key_exists($key, $row) || (string)$row[$key] !== (string)$value)
            return false;
    }
    return true;
}

/**
 * Check a verification method code: a lowercase letter, then lowercase letters, digits and "_", at most 32 characters.
 *
 * @param mixed $value
 * @return string|false
 */
function person_verification_method($value)
{
    return is_string($value) && strlen($value) >= 1 && strlen($value) <= 32
        && preg_match('/^[a-z][a-z0-9_]{0,31}$/D', $value) === 1 ? $value : false;
}

/**
 * Check a verification evidence source code (trimmed): a lowercase letter, then lowercase letters, digits and "_",
 * at most 32 characters.
 *
 * @param mixed $value
 * @return string|false
 */
function person_verification_source($value)
{
    $value = is_string($value) ? trim($value) : '';
    return preg_match('/^[a-z][a-z0-9_]{0,31}$/D', $value) ? $value : false;
}

/**
 * Check a verification digest (trimmed): 64 lowercase hex characters.
 *
 * @param mixed $value
 * @return string|false
 */
function person_verification_hex64($value)
{
    $value = is_string($value) ? trim($value) : '';
    return preg_match('/^[0-9a-f]{64}$/D', $value) ? $value : false;
}
