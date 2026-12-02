<?php
/**
 * Lock only family draft identities in the owning company transaction.
 * Existing native commands already serialize each complete review family.
 * Material precedes Transfer wherever their custody meets. No payload is read,
 * decoded or endorsed here; native validators retain permission and source checks.
 */
function lock_warehouse_review_family($trans_type)
{
    if (empty($GLOBALS['transaction_level'])) return false;
    return db_query('SELECT id FROM '.TB_PREF.'approval_drafts WHERE trans_type='.(int)$trans_type
        .' ORDER BY id FOR UPDATE') !== false;
}

/**
 * Fingerprint a Material request or Transfer order source (header and lines) for custody comparison.
 * Database values are compared as text, so the fingerprint does not depend on the driver's PHP-version-specific
 * numeric types; null stays null.
 *
 * @param array $source Array with 'header' (field => value) and 'lines' (list of field => value).
 * @return string SHA-256 hex digest of the serialized text form.
 */
function warehouse_core_source_fingerprint($source)
{
    $canonical = $source;
    foreach ($canonical['header'] as $field=>$value)
        if ($value !== null) $canonical['header'][$field] = (string)$value;
    foreach ($canonical['lines'] as $index=>$line)
        foreach ($line as $field=>$value)
            if ($value !== null) $canonical['lines'][$index][$field] = (string)$value;
    return hash('sha256', serialize($canonical));
}
