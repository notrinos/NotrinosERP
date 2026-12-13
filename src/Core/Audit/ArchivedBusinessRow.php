<?php

namespace Notrinos\Core\Audit;

/** Authenticated archive chunks tied to the original company and retained audit key generation. */
final class ArchivedBusinessRow
{
    private const FORMAT = 'notrinoserp.legacy-business-row.v1';
    private const NONCE_BYTES = 12;
    private const TAG_BYTES = 16;

    /** Derive a stable correlation for a retired table's unique numeric link without narrowing wide IDs. */
    public static function sourceLink(string $table, string $identifier): string|false
    {
        if (!preg_match('/^[a-z][a-z0-9_]*$/D', $table) || !preg_match('/^[1-9][0-9]*$/D', $identifier)) {
            return false;
        }
        return substr(hash('sha256', self::FORMAT."\n".$table."\n".$identifier), 0, 32);
    }

    /** Encrypt a restricted chunk with a separate key derived from the active audit key. */
    public static function seal(string $bytes, array $identity, string $signingKey): string|false
    {
        $aad = domain_audit_canonical_json($identity);
        $key = domain_audit_derived_key($signingKey, self::FORMAT);
        if ($aad === false || $key === false || !is_callable('openssl_encrypt')) {
            return false;
        }
        $nonce = random_bytes(self::NONCE_BYTES);
        $tag = '';
        $ciphertext = openssl_encrypt($bytes, 'aes-256-gcm', $key, OPENSSL_RAW_DATA, $nonce, $tag, $aad, self::TAG_BYTES);
        return $ciphertext === false ? false : base64_encode($nonce.$tag.$ciphertext);
    }

    /** Read one authenticated chunk using the audit key identified by its verified event. */
    public static function open(string $encoded, array $identity, string $signingKey): string|false
    {
        $aad = domain_audit_canonical_json($identity);
        $key = domain_audit_derived_key($signingKey, self::FORMAT);
        $sealed = base64_decode($encoded, true);
        if ($aad === false || $key === false || $sealed === false
            || strlen($sealed) <= self::NONCE_BYTES + self::TAG_BYTES || !is_callable('openssl_decrypt')) {
            return false;
        }
        $nonce = substr($sealed, 0, self::NONCE_BYTES);
        $tag = substr($sealed, self::NONCE_BYTES, self::TAG_BYTES);
        return openssl_decrypt(substr($sealed, self::NONCE_BYTES + self::TAG_BYTES),
            'aes-256-gcm', $key, OPENSSL_RAW_DATA, $nonce, $tag, $aad);
    }
}
