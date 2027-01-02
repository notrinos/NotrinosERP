<?php

namespace Notrinos\Security;

use RuntimeException;

/**
 * Setup of Federated login for one company: save the provider, switch the login on and off, test it and keep the
 * provider's signing keys current.
 *
 * The database holds only hashes and the status. Everything else is in FederatedLoginStore. The client secret goes in
 * and never comes out again. Every method that changes something needs user administration access and writes an
 * audit event without secret values.
 */
final class FederatedLoginSettings
{
    public const GOOGLE = 'google';
    public const OTHER = 'other';
    /** Signing keys older than this are fetched again at the next sign-in. */
    private const KEYS_CURRENT_SECONDS = 3600;
    /** After a failed attempt the next sign-ins use the saved keys for this long. */
    private const KEYS_RETRY_SECONDS = 60;
    private const CALLBACK = '/access/oidc_callback.php';
    private const PROFILE = 'oidc_code_pkce_v1';

    private FederatedLoginStore $store;
    private FederatedLoginProvider $provider;

    /** @param callable|null $exchange Sends the token request of the connection test; tests replace the network with it. */
    public function __construct(private int $company, ?FederatedLoginProvider $provider = null, private $exchange = null)
    {
        require_once(__DIR__.'/../../includes/value_helpers.inc');
        $identity = __DIR__.'/../../includes/identity/';
        foreach (['federation_control_material', 'federation_oidc_token_material', 'federation_oidc_transaction', 'federation_oidc_token_verifier',
            'federation_oidc_token_exchange', 'federation_oidc_existing_link_callback_route', 'federation_session_revocation',
            'federation_verifier_dependencies'] as $file) {
            require_once $identity.$file.'.inc';
        }
        $this->store = new FederatedLoginStore($company);
        $this->provider = $provider ?? new FederatedLoginProvider();
    }

    /**
     * Return the companies whose users can sign in with a provider, for the login page.
     *
     * Reads one small private file per company and no database, because nobody is signed in yet. The database still
     * decides when the sign-in starts.
     *
     * @param array $companies Company numbers.
     * @return array Company number => GOOGLE or OTHER.
     */
    public static function offers(array $companies): array
    {
        $offers = [];
        foreach ($companies as $company) {
            try {
                $settings = (new FederatedLoginStore((int) $company))->settings();
            } catch (RuntimeException) {
                continue;
            }
            if ($settings !== null && $settings['on']) {
                $offers[(int) $company] = $settings['provider'];
            }
        }

        return $offers;
    }

    /** Return the callback address of the site as it was opened, or '' when the browser sent no usable host name. */
    public static function callbackAddress(string $host, string $basePath): string
    {
        return preg_match('/\A(?:[A-Za-z0-9.-]+|\[[0-9A-Fa-f:]+\])(?::[0-9]{1,5})?\z/D', $host) === 1
            ? 'https://'.strtolower($host).$basePath.self::CALLBACK : '';
    }

    /**
     * Return what the setup page shows.
     *
     * @return array on (bool), complete (bool), settings (array|null), keys (int), provider (array|null database row)
     */
    public function state(): array
    {
        $settings = $this->store->settings();
        $materials = $this->store->materials();
        $enabled = $this->enabledProvider();
        $row = $enabled ?? ($settings === null ? null : $this->providerRow($settings['issuer']));

        return [
            'on' => $enabled !== null,
            'complete' => $materials !== null && $this->configuration($row, $settings) !== null
                && federation_oidc_token_verifier_material_contract($materials) !== false,
            'settings' => $settings,
            'keys' => $materials === null ? 0 : count(json_decode($materials['oidc_jwks'], true)['keys']),
            'provider' => $row,
        ];
    }

    /**
     * Check and save the provider, the client and the callback address. This does not switch the login on.
     *
     * @param string $secret New client secret; empty keeps the saved one.
     * @throws RuntimeException With a message for the administrator. Nothing is changed then.
     */
    public function save(string $provider, string $issuer, string $callback, string $clientId, #[\SensitiveParameter] string $secret, string $basePath): void
    {
        $this->authorize();
        $clientId = trim($clientId);
        $secret = trim($secret);
        $callback = trim($callback);
        if (!in_array($provider, [self::GOOGLE, self::OTHER], true)) {
            throw new RuntimeException(_('Choose an identity provider.'));
        }
        if (!federation_oidc_callback_route_redirect_matches_entrypoint($callback, $basePath.self::CALLBACK)) {
            throw new RuntimeException(sprintf(_('The callback address must be https:// and end with %s.'), $basePath.self::CALLBACK));
        }
        if (preg_match('/\A[\x21-\x7e]{1,256}\z/D', $clientId) !== 1) {
            throw new RuntimeException(_('Enter the client ID exactly as the provider shows it.'));
        }
        $addresses = $this->provider->addresses($provider === self::GOOGLE ? FederatedLoginProvider::GOOGLE_ISSUER : trim($issuer));
        $keys = $this->provider->signingKeys($addresses['jwks_uri']);
        $this->store->exclusively(function () use ($provider, $addresses, $keys, $callback, $clientId, $secret): void {
            $saved = $this->store->settings();
            $materials = $this->store->materials();
            $sameClient = $saved !== null && $saved['issuer'] === $addresses['issuer'] && $saved['client_id'] === $clientId;
            if ($this->enabledProvider() !== null && (!$sameClient || $materials === null)) {
                throw new RuntimeException(_('Turn Federated login off before you change the provider or the client ID.'));
            }
            if ($secret === '' && $sameClient) {
                $secret = $materials['oidc_client_secret'] ?? '';
            }
            if (preg_match('/\A[\x21-\x7e]{16,4096}\z/D', $secret) !== 1) {
                throw new RuntimeException($secret === '' ? _('Enter the client secret.')
                    : _('Enter the client secret exactly as the provider shows it. It has at least 16 characters and no spaces.'));
            }
            $now = time();
            $settings = ['provider' => $provider] + $addresses + ['client_id' => $clientId, 'callback' => $callback,
                'reference' => $sameClient && $materials !== null ? $saved['reference'] : 'federated-login-'.bin2hex(random_bytes(8)),
                'keys_checked_at' => $now, 'keys_tried_at' => $now, 'on' => $this->enabledProvider() !== null];
            // The subject key turns the account number of the provider into the value that the links store. It never changes.
            $private = $this->materialsFor($settings, $keys, $secret, $materials['federation_subject_hmac_key'] ?? random_bytes(32));
            $this->change('security.federation.provider.configured', 'provider_configured', $settings, $private);
        });
    }

    /** Switch the login on for the saved provider. */
    public function turnOn(string $basePath): void
    {
        $this->authorize();
        $this->store->exclusively(function () use ($basePath): void {
            $state = $this->state();
            if (!$state['complete']) {
                throw new RuntimeException(_('Save complete settings before you turn Federated login on.'));
            }
            if ($state['on']) {
                throw new RuntimeException(_('Federated login is already on.'));
            }
            if (!federation_oidc_callback_route_redirect_matches_entrypoint($state['settings']['callback'], $basePath.self::CALLBACK)) {
                throw new RuntimeException(_('The saved callback address belongs to another installation folder. Save the settings again.'));
            }
            if (empty(federation_verifier_dependency_configured_status($this->root())['available'])) {
                throw new RuntimeException(_('The token check library is missing. Copy the vendor folder of this release to the server again.'));
            }
            $this->transaction(function () use ($state): void {
                $provider = $state['provider'];
                $this->write('UPDATE '.TB_PREF."user_federation_providers SET provider_status='enabled',provider_row_version=provider_row_version+1,"
                    .'updated_at=UTC_TIMESTAMP(),updated_by='.$this->actor().' WHERE provider_id='.(int) $provider['provider_id']
                    ." AND provider_status='disabled' AND provider_row_version=".(int) $provider['provider_row_version'], true);
                $this->audit('security.federation.provider.enabled', 'turned_on_by_administrator', (int) $provider['provider_id'], []);
            });
            $this->store->writeSettings(['on' => true] + $state['settings']);
        });
    }

    /**
     * Switch the login off and end the sessions that were opened with it.
     *
     * @return int Number of sessions ended.
     */
    public function turnOff(): int
    {
        $this->authorize();
        $provider = $this->enabledProvider();
        if ($provider === null) {
            throw new RuntimeException(_('Federated login is already off.'));
        }
        $result = federation_disable_provider($this->company, (int) $provider['provider_id'], (int) $provider['provider_row_version'],
            'turned_off_by_administrator');
        if (!is_array($result)) {
            throw new RuntimeException(_('Federated login could not be turned off. Reload the page and try again.'));
        }

        $this->store->exclusively(function (): void {
            $settings = $this->store->settings();
            if ($settings !== null) {
                $this->store->writeSettings(['on' => false] + $settings);
            }
        });

        return (int) $result['revoked_session_count'];
    }

    /**
     * Check everything that can be checked without a real sign-in.
     *
     * @param bool $https Whether this page was opened over HTTPS.
     * @return array List of ['ok' => true, false or null when it could not be checked, 'text' => result].
     */
    public function test(string $basePath, bool $https): array
    {
        $this->authorize();
        $settings = $this->store->settings();
        $materials = $this->store->materials();
        $results = [
            ['ok' => $https, 'text' => $https ? _('This site is open over HTTPS.')
                : _('This site is open over plain HTTP. Federated login works only when users open it over HTTPS.')],
            !empty(federation_verifier_dependency_configured_status($this->root())['available'])
                ? ['ok' => true, 'text' => _('The token check library is installed.')]
                : ['ok' => false, 'text' => _('The token check library is missing. Copy the vendor folder of this release to the server again.')],
        ];
        $audit = domain_audit_signing_key($this->company) !== false;
        $results[] = ['ok' => $audit, 'text' => $audit ? _('The audit trail of this company can record sign-ins.')
            : _('The audit key of this company is missing, so no sign-in can be recorded or opened. Restore the private folder of this installation.')];
        if ($settings === null || $materials === null || !$this->state()['complete']) {
            $results[] = ['ok' => false, 'text' => _('The settings are not complete. Save them with the client secret.')];
            return $results;
        }
        $matches = federation_oidc_callback_route_redirect_matches_entrypoint($settings['callback'], $basePath.self::CALLBACK);
        $results[] = ['ok' => $matches, 'text' => $matches ? _('The callback address belongs to this installation.')
            : _('The saved callback address belongs to another installation folder. Save the settings again.')];
        try {
            $published = $this->provider->addresses($settings['issuer']);
            $same = array_intersect_key($settings, $published) == $published;
            $results[] = ['ok' => $same, 'text' => $same ? _('The provider answers with the saved addresses.')
                : _('The provider has changed its addresses. Save the settings again.')];
            $keys = $this->provider->signingKeys($settings['jwks_uri']);
            $this->saveKeys($keys);
            $results[] = ['ok' => true, 'text' => sprintf(_('The signing keys were fetched: %d.'), count(json_decode($keys, true)['keys']))];
        } catch (RuntimeException $problem) {
            $results[] = ['ok' => false, 'text' => $problem->getMessage()];
            return $results;
        }
        $results[] = $this->testSecret($settings, $materials);

        return $results;
    }

    /** Fetch the signing keys again at the start of a sign-in when the saved ones are old. A failure keeps the saved keys. */
    public static function refreshOldKeys(int $company): void
    {
        try {
            $login = new self($company);
            $settings = $login->store->settings();
            $now = time();
            if ($settings !== null && $settings['keys_checked_at'] <= $now - self::KEYS_CURRENT_SECONDS
                && $settings['keys_tried_at'] <= $now - self::KEYS_RETRY_SECONDS) {
                $login->refreshKeys();
            }
        } catch (RuntimeException) {
            // The sign-in goes on with the saved keys and still checks every signature with them.
        }
    }

    /**
     * Return the private files for a token that names a key outside the saved set, after fetching the keys once more.
     *
     * @param array $materials Private files in use.
     * @return array The files with current keys, or the given ones when nothing new is there.
     */
    public function materialsForKey(string $kid, string $referenceHash, #[\SensitiveParameter] array $materials): array
    {
        $settings = $this->store->settings();
        $known = array_column(json_decode($materials['oidc_jwks'] ?? '', true)['keys'] ?? [], 'kid');
        if ($settings === null || in_array($kid, $known, true) || !hash_equals(hash('sha256', $settings['reference']), $referenceHash)) {
            return $materials;
        }
        try {
            $this->refreshKeys();
        } catch (RuntimeException) {
            return $materials;
        }

        return $this->store->materials() ?? $materials;
    }

    private function refreshKeys(): void
    {
        $settings = $this->store->settings();
        if ($settings === null) {
            return;
        }
        $this->store->exclusively(function (): void {
            $settings = $this->store->settings();
            if ($settings !== null) {
                $this->store->writeSettings(['keys_tried_at' => time()] + $settings);
            }
        });
        $this->saveKeys($this->provider->signingKeys($settings['jwks_uri']));
    }

    /** Put fetched signing keys into use. */
    private function saveKeys(string $keys): void
    {
        $this->store->exclusively(function () use ($keys): void {
            $settings = $this->store->settings();
            $materials = $this->store->materials();
            if ($settings === null || $materials === null) {
                return;
            }
            $settings = ['keys_checked_at' => time(), 'keys_tried_at' => time()] + $settings;
            if ($keys === $materials['oidc_jwks']) {
                $this->store->writeSettings($settings);
            } else {
                $this->store->write($settings, ['oidc_jwks' => $keys] + $materials);
            }
        });
    }

    /** Ask the provider about a sign-in code that does not exist. Its refusal tells whether it accepts the client and the secret. */
    private function testSecret(array $settings, #[\SensitiveParameter] array $materials): array
    {
        $answer = federation_oidc_exchange_authorization_code('connection-test-'.bin2hex(random_bytes(8)), $settings['callback'],
            federation_oidc_base64url_encode(random_bytes(32)), $materials, $this->exchange);

        return match ($answer['oauth_error'] ?? '') {
            'invalid_grant' => ['ok' => true, 'text' => _('The provider accepts the client ID and the client secret.')],
            'invalid_client', 'unauthorized_client' => ['ok' => false, 'text' => _('The provider refuses the client ID or the client secret.')],
            default => ['ok' => null, 'text' => _('The client secret could not be checked this way. Only a real sign-in can prove it.')],
        };
    }

    /** Write the provider and its configuration, the audit event and the private files as one change. */
    private function change(string $action, string $reason, array $settings, #[\SensitiveParameter] array $materials): void
    {
        $snapshot = $this->store->snapshot();
        try {
            $this->transaction(function () use ($action, $reason, $settings, $materials): void {
                $provider = $this->providerRow($settings['issuer']) ?? $this->addProvider($settings);
                $configured = $this->configuration($provider, $settings) !== null;
                if (!$configured) {
                    $this->addConfiguration((int) $provider['provider_id'], $settings);
                }
                $this->audit($action, $reason, (int) $provider['provider_id'], ['new_configuration' => !$configured]);
                $this->store->write($settings, $materials);
            });
        } catch (\Throwable $problem) {
            $this->store->restore($snapshot);
            throw $problem;
        }
    }

    /** Build the private files in the form that the sign-in code checks and reads. */
    private function materialsFor(array $settings, string $keys, #[\SensitiveParameter] string $secret, #[\SensitiveParameter] string $subjectKey): array
    {
        $client = json_encode(['schema_version' => 'notrinoserp.oidc-client-config.v1', 'issuer' => $settings['issuer'],
            'authorization_endpoint' => $settings['authorization_endpoint'], 'client_id' => $settings['client_id'],
            'redirect_uris' => [$settings['callback']], 'scopes' => ['openid', 'email']], JSON_THROW_ON_ERROR | JSON_UNESCAPED_SLASHES);
        $token = json_encode(['schema_version' => FEDERATION_OIDC_TOKEN_CLIENT_CONFIG_SCHEMA, 'issuer' => $settings['issuer'],
            'token_endpoint' => $settings['token_endpoint'], 'client_id' => $settings['client_id'], 'token_endpoint_auth_method' => 'client_secret_basic',
            'authorization_client_config_sha256' => hash('sha256', $client), 'max_exchange_response_bytes' => 65536,
            'connect_timeout_seconds' => 5, 'total_timeout_seconds' => 15], JSON_THROW_ON_ERROR | JSON_UNESCAPED_SLASHES);
        $materials = ['oidc_jwks' => $keys, 'oidc_client_config' => $client, 'oidc_token_client_config' => $token,
            'oidc_client_secret' => $secret, 'federation_subject_hmac_key' => $subjectKey];
        if (federation_oidc_token_verifier_material_contract($materials) === false || federation_oidc_client_config($client) === false) {
            throw new RuntimeException(_('The sign-in cannot use these settings. Check the client ID and the callback address.'));
        }

        return $materials;
    }

    /** Return the provider that is switched on, if any. */
    private function enabledProvider(): ?array
    {
        return $this->row('SELECT provider_id,provider_status,provider_row_version FROM '.TB_PREF
            ."user_federation_providers WHERE protocol='oidc' AND provider_status='enabled' ORDER BY provider_id LIMIT 1");
    }

    private function providerRow(string $issuer): ?array
    {
        return $this->row('SELECT provider_id,provider_status,provider_row_version FROM '.TB_PREF
            ."user_federation_providers WHERE protocol='oidc' AND issuer_hash=".db_escape(hash('sha256', $issuer)));
    }

    /** Return the switched-on configuration that belongs to exactly these settings. */
    private function configuration(?array $provider, ?array $settings): ?array
    {
        return $provider === null || $settings === null ? null
            : $this->row('SELECT verifier_config_id FROM '.TB_PREF.'user_federation_provider_verifier_configs WHERE provider_id='
                .(int) $provider['provider_id']." AND config_status='enabled' AND verifier_profile='".self::PROFILE."'"
                .' AND audience_hash='.db_escape(hash('sha256', $settings['client_id']))
                .' AND trust_material_ref_hash='.db_escape(hash('sha256', $settings['reference'])));
    }

    private function addProvider(array $settings): array
    {
        $hash = hash('sha256', $settings['issuer']);
        $key = $settings['provider'] === self::GOOGLE ? self::GOOGLE : 'oidc-'.substr($hash, 0, 16);
        $this->write('INSERT INTO '.TB_PREF.'user_federation_providers(provider_key,protocol,issuer_hash,provider_status,provider_row_version,'
            .'created_at,created_by,updated_at,updated_by) VALUES ('.db_escape($key).",'oidc',".db_escape($hash).",'disabled',1,UTC_TIMESTAMP(),"
            .$this->actor().',UTC_TIMESTAMP(),'.$this->actor().')', true);

        return $this->providerRow($settings['issuer']) ?? throw new RuntimeException(_('The settings could not be saved.'));
    }

    /** Add a configuration version and retire the earlier ones. Callers make sure that the provider is off. */
    private function addConfiguration(int $providerId, array $settings): void
    {
        $this->write('UPDATE '.TB_PREF."user_federation_provider_verifier_configs SET config_status='disabled' WHERE provider_id=".$providerId);
        $this->write('INSERT INTO '.TB_PREF.'user_federation_provider_verifier_configs(provider_id,config_version,verifier_profile,audience_hash,'
            .'trust_material_ref_hash,max_clock_skew_seconds,assurance_level_cap,config_status,created_at,created_by) SELECT '.$providerId
            .",COALESCE(MAX(config_version),0)+1,'".self::PROFILE."',".db_escape(hash('sha256', $settings['client_id'])).','
            .db_escape(hash('sha256', $settings['reference'])).",60,1,'enabled',UTC_TIMESTAMP(),".$this->actor().' FROM '.TB_PREF
            .'user_federation_provider_verifier_configs WHERE provider_id='.$providerId, true);
    }

    private function audit(string $action, string $reason, int $providerId, array $details): void
    {
        if (append_domain_audit_event(['company_id' => $this->company, 'legal_entity_id' => 0, 'entity_type' => 'security_federation_governance',
            'entity_key' => ['operation' => $reason, 'target_id' => $providerId], 'action' => $action, 'reason_code' => $reason,
            'before' => null, 'after' => ['provider_id' => $providerId] + $details,
            'restricted_diff' => $details + ['client_secret_stored_in_database' => false]]) === false) {
            throw new RuntimeException(_('The change could not be recorded in the audit trail, so it was not made.'));
        }
    }

    private function transaction(callable $change): void
    {
        begin_transaction();
        try {
            $change();
        } catch (\Throwable $problem) {
            cancel_transaction();
            throw $problem;
        }
        commit_transaction();
    }

    private function write(string $sql, bool $oneRow = false): void
    {
        if (!db_query($sql, 'could not save the Federated login settings') || ($oneRow && (int) db_num_affected_rows() !== 1)) {
            throw new RuntimeException(_('The settings were changed at the same time. Reload the page and try again.'));
        }
    }

    private function row(string $sql): ?array
    {
        $result = db_query($sql, 'could not read the Federated login settings');

        return ($result ? db_fetch_assoc($result) : null) ?: null;
    }

    private function authorize(): void
    {
        if (!federation_revocation_authorized($this->company)) {
            throw new RuntimeException(_('You need user administration access in this company.'));
        }
    }

    private function actor(): int
    {
        return current_user_id_or_zero();
    }

    private function root(): string
    {
        return dirname(__DIR__, 2);
    }
}
