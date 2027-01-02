<?php

namespace Notrinos\Security;

use RuntimeException;

/** The links between local users and their accounts at an identity provider, for the administrator. */
final class FederatedLoginLinks
{
    public function __construct(private int $company)
    {
        require_once __DIR__.'/../../includes/identity/federation_session_revocation.inc';
    }

    /**
     * Return every link, active ones first. The account at the provider is known only as a hash and is not returned.
     *
     * @return array List of id, login_id, real_name, provider, active, linked_at, last_sign_in and removed_at (UTC).
     */
    public function all(): array
    {
        $this->authorize();
        $links = [];
        $result = db_query('SELECT l.external_subject_link_id id,u.login_id,u.real_name,p.provider_key,p.issuer_hash,l.link_status,l.linked_at,'
            .'l.deprovisioned_at,(SELECT MAX(b.bound_at) FROM '.TB_PREF.'user_federation_session_bindings b'
            .' WHERE b.external_subject_link_id=l.external_subject_link_id) last_sign_in FROM '.TB_PREF.'user_federation_external_subject_links l'
            .' INNER JOIN '.TB_PREF.'users u ON u.id=l.user_id INNER JOIN '.TB_PREF.'user_federation_providers p ON p.provider_id=l.provider_id'
            ." ORDER BY l.link_status='active' DESC,u.login_id,l.external_subject_link_id", 'could not read the federated identity links');
        while ($result && ($row = db_fetch_assoc($result))) {
            $links[] = ['id' => (int) $row['id'], 'login_id' => $row['login_id'], 'real_name' => $row['real_name'],
                'provider' => $this->providerName($row['provider_key'], $row['issuer_hash']), 'active' => $row['link_status'] === 'active',
                'linked_at' => $row['linked_at'], 'last_sign_in' => $row['last_sign_in'], 'removed_at' => $row['deprovisioned_at']];
        }

        return $links;
    }

    /**
     * Remove one link and end the sessions that were opened with it.
     *
     * @return int Number of sessions ended.
     */
    public function remove(int $linkId): int
    {
        $this->authorize();
        $result = db_query('SELECT verifier_transaction_id FROM '.TB_PREF.'user_federation_external_subject_links WHERE external_subject_link_id='.$linkId
            ." AND link_status='active'", 'could not read the federated identity link');
        $row = $result ? db_fetch_assoc($result) : false;
        $removed = $row ? federation_deprovision_external_subject_link($this->company, $linkId, (int) $row['verifier_transaction_id'],
            'removed_by_administrator') : false;
        if (!is_array($removed)) {
            throw new RuntimeException(_('The link could not be removed. It may have been removed already. Reload the page.'));
        }

        return (int) $removed['revoked_session_count'];
    }

    /** Name the provider: Google, the host of the saved issuer, or a note that it is not the provider in use. */
    private function providerName(string $key, string $issuerHash): string
    {
        if ($key === FederatedLoginSettings::GOOGLE) {
            return 'Google';
        }
        try {
            $issuer = (new FederatedLoginStore($this->company))->settings()['issuer'] ?? '';
        } catch (RuntimeException) {
            $issuer = '';
        }

        return $issuer !== '' && hash_equals($issuerHash, hash('sha256', $issuer)) ? (string) parse_url($issuer, PHP_URL_HOST) : _('Earlier provider');
    }

    private function authorize(): void
    {
        if (!federation_revocation_authorized($this->company)) {
            throw new RuntimeException(_('You need user administration access in this company.'));
        }
    }
}
