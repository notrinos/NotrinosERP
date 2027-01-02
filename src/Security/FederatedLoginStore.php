<?php

namespace Notrinos\Security;

use RuntimeException;

/**
 * Private files of Federated login for one company: the client secret, the client settings and the signing keys.
 *
 * They are kept outside the web folder in the bundle format that federation_control_load_bundle() reads at sign-in.
 * Nothing is ever changed in place. Every write makes new files and then replaces the manifest in one step, so a
 * sign-in that runs at the same moment sees either the old or the new bundle.
 */
final class FederatedLoginStore
{
    private const SETTINGS_FILE = 'federated-login-v1.json';
    private const SETTINGS_SCHEMA = 'notrinoserp.federated-login.v1';
    private const MANIFEST_FILE = 'federation-control-v1.json';
    private const PROFILE = 'oidc_code_pkce_v1';
    private const SETTINGS_FIELDS = ['provider', 'issuer', 'authorization_endpoint', 'token_endpoint', 'jwks_uri',
        'client_id', 'callback', 'reference'];
    /** Replaced files stay this long for a sign-in that still reads them. */
    private const KEEP_REPLACED_SECONDS = 86400;

    private string $folder;

    public function __construct(private int $company)
    {
        require_once __DIR__.'/../../includes/identity/federation_control_material.inc';
        $folder = federation_control_private_root($company);
        if ($folder === false) {
            throw new RuntimeException(_('The private folder for Federated login must be outside the web folder. Ask your server administrator.'));
        }
        $this->folder = $folder;
    }

    /** Return the saved settings without any secret, or null when nothing complete is saved. */
    public function settings(): ?array
    {
        $record = $this->readJson(self::SETTINGS_FILE);
        if (!is_array($record) || ($record['schema_version'] ?? null) !== self::SETTINGS_SCHEMA
            || !is_int($record['keys_checked_at'] ?? null) || !is_int($record['keys_tried_at'] ?? null)
            || !is_bool($record['on'] ?? null)) {
            return null;
        }
        foreach (self::SETTINGS_FIELDS as $field) {
            if (!is_string($record[$field] ?? null) || $record[$field] === '') {
                return null;
            }
        }

        return $record;
    }

    /** Return the private files of the saved settings as kind => content, or null when they are missing or damaged. */
    public function materials(): ?array
    {
        $settings = $this->settings();
        $bundle = $settings === null ? false
            : federation_control_load_bundle($this->company, hash('sha256', $settings['reference']), 'oidc', self::PROFILE);

        return is_array($bundle) ? $bundle['materials'] : null;
    }

    /** Create the private folder when it is missing, and confirm that PHP can write there. */
    public function prepare(): void
    {
        if (!is_dir($this->folder) && !@mkdir($this->folder, 0700, true) && !is_dir($this->folder)) {
            throw new RuntimeException(sprintf(_('The private folder %s cannot be created. Give the web server account write access to it.'),
                $this->folder));
        }
        @chmod($this->folder, 0700);
        clearstatcache(true, $this->folder);
        if (is_link($this->folder) || !federation_control_private_permissions($this->folder, true) || !is_writable($this->folder)) {
            throw new RuntimeException(sprintf(_('The private folder %s must be writable, and only for the web server account.'), $this->folder));
        }
        require_once __DIR__.'/../../includes/attachment_service.inc';
        write_private_directory_htaccess($this->folder);
    }

    /** Run one change at a time for this company. */
    public function exclusively(callable $change): mixed
    {
        $this->prepare();
        $handle = @fopen($this->path('federated-login.lock'), 'c');
        if ($handle === false || !flock($handle, LOCK_EX)) {
            throw new RuntimeException(_('The Federated login settings are being changed. Try again.'));
        }
        try {
            return $change();
        } finally {
            flock($handle, LOCK_UN);
            fclose($handle);
        }
    }

    /**
     * Replace the settings and their private files.
     *
     * @param array $settings  The SETTINGS_FIELDS, keys_checked_at, keys_tried_at and on.
     * @param array $materials Kind => content.
     */
    public function write(array $settings, #[\SensitiveParameter] array $materials): void
    {
        $files = [];
        foreach ($materials as $kind => $content) {
            $name = str_replace('_', '-', $kind).'-'.bin2hex(random_bytes(8)).'.dat';
            $this->writeFile($name, $content);
            $files[] = ['kind' => $kind, 'file' => $name, 'sha256' => hash('sha256', $content)];
        }
        $manifest = federation_control_manifest($this->company);
        if ($manifest === false && is_file($this->path(self::MANIFEST_FILE))) {
            rename($this->path(self::MANIFEST_FILE), $this->path('damaged-'.time().'-'.bin2hex(random_bytes(4)).'.json'));
        }
        $previous = $this->settings()['reference'] ?? '';
        $bundles = [];
        foreach ($manifest['bundles'] ?? [] as $bundle) {
            if ($bundle['reference'] !== $previous && $bundle['reference'] !== $settings['reference']) {
                $bundles[] = $bundle;
            }
        }
        $bundles[] = ['reference' => $settings['reference'], 'protocol' => 'oidc', 'verifier_profile' => self::PROFILE,
            'status' => 'active', 'materials' => $files];
        $this->writeFile(self::MANIFEST_FILE, $this->json(['schema_version' => FEDERATION_CONTROL_MANIFEST_SCHEMA,
            'company_id' => $this->company, 'generation' => ($manifest['generation'] ?? 0) + 1, 'bundles' => $bundles]));
        $this->writeSettings($settings);
        $this->removeReplacedFiles($bundles);
    }

    /** Save the settings record alone, for example after a check that found the signing keys unchanged. */
    public function writeSettings(array $settings): void
    {
        $record = ['schema_version' => self::SETTINGS_SCHEMA];
        foreach ([...self::SETTINGS_FIELDS, 'keys_checked_at', 'keys_tried_at', 'on'] as $field) {
            $record[$field] = $settings[$field];
        }
        $this->writeFile(self::SETTINGS_FILE, $this->json($record));
    }

    /** Return the content of the two files that decide which bundle is used, to undo a change. */
    public function snapshot(): array
    {
        $files = [];
        foreach ([self::MANIFEST_FILE, self::SETTINGS_FILE] as $name) {
            $files[$name] = is_file($this->path($name)) ? file_get_contents($this->path($name)) : null;
        }

        return $files;
    }

    /** Put a snapshot back. */
    public function restore(array $snapshot): void
    {
        foreach ($snapshot as $name => $content) {
            if (is_string($content)) {
                $this->writeFile($name, $content);
            } elseif (is_file($this->path($name))) {
                unlink($this->path($name));
            }
        }
    }

    /** Delete private files that no bundle names any more, one day after they were written. */
    private function removeReplacedFiles(array $bundles): void
    {
        $used = [];
        foreach ($bundles as $bundle) {
            foreach ($bundle['materials'] as $material) {
                $used[$material['file']] = true;
            }
        }
        foreach (glob($this->path('*-'.str_repeat('[0-9a-f]', 16).'.dat')) ?: [] as $file) {
            if (!isset($used[basename($file)]) && filemtime($file) < time() - self::KEEP_REPLACED_SECONDS) {
                @unlink($file);
            }
        }
    }

    /** Write one owner-only file completely before it takes its final name. */
    private function writeFile(string $name, #[\SensitiveParameter] string $content): void
    {
        $temporary = $this->path('.new-'.bin2hex(random_bytes(8)));
        $handle = @fopen($temporary, 'x+b');
        if ($handle === false) {
            throw new RuntimeException(sprintf(_('A file in the private folder %s cannot be written.'), $this->folder));
        }
        @chmod($temporary, 0600);
        $complete = fwrite($handle, $content) === strlen($content) && fflush($handle);
        fclose($handle);
        clearstatcache(true, $temporary);
        if (!$complete || !federation_control_private_permissions($temporary, false) || !@rename($temporary, $this->path($name))) {
            @unlink($temporary);
            throw new RuntimeException(sprintf(_('A file in the private folder %s cannot be written.'), $this->folder));
        }
    }

    private function readJson(string $name): mixed
    {
        $path = $this->path($name);
        if (is_link($path) || !is_file($path) || filesize($path) > FEDERATION_CONTROL_MAX_MANIFEST_BYTES) {
            return null;
        }

        return json_decode((string) file_get_contents($path), true);
    }

    private function json(array $record): string
    {
        return json_encode($record, JSON_THROW_ON_ERROR | JSON_UNESCAPED_SLASHES);
    }

    private function path(string $name): string
    {
        return $this->folder.DIRECTORY_SEPARATOR.$name;
    }
}
