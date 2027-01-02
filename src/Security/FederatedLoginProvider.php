<?php

namespace Notrinos\Security;

use RuntimeException;

/** Reads the public OpenID Connect addresses and signing keys of an identity provider over verified HTTPS. */
final class FederatedLoginProvider
{
    public const GOOGLE_ISSUER = 'https://accounts.google.com';
    private const MAX_RESPONSE_BYTES = 262144;
    private const MAX_KEYS = 32;
    /** A 2048-bit modulus takes 342 characters. */
    private const SHORTEST_MODULUS = 342;

    /** @param callable|null $fetch Returns the body for an address; tests replace the network with it. */
    public function __construct(private $fetch = null)
    {
        require_once __DIR__.'/../../includes/identity/federation_oidc_token_material.inc';
        $this->fetch ??= self::get(...);
    }

    /**
     * Return issuer, authorization_endpoint, token_endpoint and jwks_uri as the provider publishes them.
     *
     * @throws RuntimeException With a message for the administrator.
     */
    public function addresses(string $issuer): array
    {
        if (!federation_oidc_token_valid_https_uri($issuer)) {
            throw new RuntimeException(_('Enter the issuer as a full https:// address.'));
        }
        $published = $this->json(rtrim($issuer, '/').'/.well-known/openid-configuration');
        if (!is_string($published['issuer'] ?? null) || rtrim($published['issuer'], '/') !== rtrim($issuer, '/')) {
            throw new RuntimeException(_('The provider answers for another issuer. Check the issuer address.'));
        }
        $addresses = [];
        foreach (['issuer', 'authorization_endpoint', 'token_endpoint', 'jwks_uri'] as $field) {
            if (!federation_oidc_token_valid_https_uri($published[$field] ?? null)) {
                throw new RuntimeException(_('The provider does not publish complete https:// addresses for OpenID Connect.'));
            }
            $addresses[$field] = $published[$field];
        }
        if (!in_array('client_secret_basic', $published['token_endpoint_auth_methods_supported'] ?? ['client_secret_basic'], true)
            || !in_array('RS256', $published['id_token_signing_alg_values_supported'] ?? ['RS256'], true)) {
            throw new RuntimeException(_('This provider does not offer the sign-in method that NotrinosERP uses (client_secret_basic with RS256).'));
        }

        return $addresses;
    }

    /** Return the RS256 signing keys in the exact form that the sign-in accepts. */
    public function signingKeys(string $address): string
    {
        $keys = [];
        $published = $this->json($address)['keys'] ?? null;
        foreach (is_array($published) ? $published : [] as $key) {
            if (is_array($key) && ($key['kty'] ?? null) === 'RSA' && ($key['use'] ?? 'sig') === 'sig' && ($key['alg'] ?? 'RS256') === 'RS256'
                && is_string($key['kid'] ?? null) && is_string($key['n'] ?? null) && is_string($key['e'] ?? null)
                && strlen($key['n']) >= self::SHORTEST_MODULUS) {
                $keys[$key['kid']] = ['kty' => 'RSA', 'kid' => $key['kid'], 'use' => 'sig', 'alg' => 'RS256', 'n' => $key['n'], 'e' => $key['e']];
            }
        }
        $json = json_encode(['keys' => array_values(array_slice($keys, 0, self::MAX_KEYS, true))], JSON_UNESCAPED_SLASHES);
        if (!is_string($json) || federation_oidc_token_private_jwks($json) === false) {
            throw new RuntimeException(_('The provider publishes no usable signing key (RSA, RS256, at least 2048 bits).'));
        }

        return $json;
    }

    private function json(string $address): array
    {
        $record = json_decode(($this->fetch)($address), true);
        if (!is_array($record)) {
            throw new RuntimeException(sprintf(_('The answer of %s is not valid.'), parse_url($address, PHP_URL_HOST)));
        }

        return $record;
    }

    /** Fetch one public address with certificate check, size and time limits and no redirect. */
    private static function get(string $address): string
    {
        $host = parse_url($address, PHP_URL_HOST);
        $body = '';
        $request = curl_init($address);
        curl_setopt_array($request, [
            CURLOPT_HTTPHEADER => ['Accept: application/json'], CURLOPT_PROTOCOLS => CURLPROTO_HTTPS, CURLOPT_FOLLOWLOCATION => false,
            CURLOPT_SSL_VERIFYPEER => true, CURLOPT_SSL_VERIFYHOST => 2, CURLOPT_CONNECTTIMEOUT => 5, CURLOPT_TIMEOUT => 10,
            CURLOPT_WRITEFUNCTION => static function ($handle, string $part) use (&$body): int {
                if (strlen($body) + strlen($part) > self::MAX_RESPONSE_BYTES) {
                    return 0;
                }
                $body .= $part;
                return strlen($part);
            },
        ]);
        $complete = curl_exec($request);
        $problem = curl_errno($request);
        if (in_array($problem, [CURLE_SSL_CACERT, CURLE_SSL_CACERT_BADFILE], true)) {
            throw new RuntimeException(sprintf(_('The certificate of %s was refused. If this happens with every provider, ask your server administrator to set openssl.cafile and curl.cainfo in php.ini.'), $host));
        }
        if ($complete === false) {
            throw new RuntimeException(sprintf(_('%s cannot be reached from this server (network error %d).'), $host, $problem));
        }
        $status = curl_getinfo($request, CURLINFO_RESPONSE_CODE);
        if ($status !== 200) {
            throw new RuntimeException(sprintf(_('%s answered with HTTP status %d.'), $host, $status));
        }

        return $body;
    }
}
