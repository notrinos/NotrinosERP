<?php

namespace Notrinos\Navigation;

/** Request and display helpers for forms that can keep an unfinished entry in the sign-in session. */
final class SessionEntryDraft
{
    /** Create an empty draft on a fresh visit and retain its identity on native form submissions. */
    public static function open(?array $draft, bool $resume): array
    {
        if ($draft && ($resume || self::isCurrent($draft))) {
            return $draft;
        }
        return ['key' => bin2hex(random_bytes(16)), 'revision' => 0, 'record' => '', 'values' => []];
    }

    /** Match the hidden form identity to the active draft. */
    public static function isCurrent(?array $draft): bool
    {
        return $draft && ($_POST['_entry_draft_key'] ?? null) === $draft['key'];
    }

    /** Match the reload address to the active draft without changing it. */
    public static function isResume(?array $draft): bool
    {
        return $draft && ($_SERVER['REQUEST_METHOD'] ?? '') === 'GET' && ($_GET['ResumeEntry'] ?? null) === $draft['key'];
    }

    /** Check the session, request and revision before accepting any draft values. */
    public static function requireSave(?array $draft, string $area, string $record): void
    {
        if (($_SERVER['REQUEST_METHOD'] ?? '') !== 'POST' || ($_SERVER['HTTP_HX_REQUEST'] ?? '') !== 'true'
            || $_SERVER['HTTP_X_ENTRY_DRAFT'] !== 'save'
            || $_FILES || array_diff(array_keys($_GET), ['sel_app'])) {
            self::finish(400);
        }
        if (!csrf_token_is_valid() || page_security_request_is_refused($area)) {
            self::finish(403);
        }
        if (!self::isCurrent($draft) || $draft['record'] !== $record
            || ($_SERVER['HTTP_X_ENTRY_DRAFT_REVISION'] ?? '') !== (string) $draft['revision']) {
            self::finish(409);
        }
    }

    /** Copy only owner-specified scalar fields. Tracking identities must be classifiable in the session. */
    public static function capture(array $fields): array
    {
        $values = array_intersect_key($_POST, array_fill_keys($fields, true));
        foreach ($values as $name => $value) {
            if (!is_string($value) || strlen($value) > 4096) {
                self::finish(422);
            }
            if (in_array($name, ['dimension_id', 'dimension2_id'], true)) {
                $identity = dimension_session_draft_reference_id($value);
                if ($identity === false) {
                    self::finish(422);
                }
                $values[$name] = (string)$identity;
            }
        }
        return $values;
    }

    /** Finish a session-only request before any native save handler can run. */
    public static function finish(int $status, ?int $revision = null): never
    {
        header('Cache-Control: no-store');
        if ($revision !== null) {
            header('X-Entry-Draft-Revision: '.$revision);
        }
        http_response_code($status);
        exit;
    }

    /** Load the local progressive enhancement dependencies after the native form helpers. */
    public static function loadAssets(string $root): void
    {
        add_js_ufile($root.'/sales/assets/htmx-2.0.11.min.js');
        add_js_ufile($root.'/libraries/session_entry_draft.js');
        add_js_ufile($root.'/sales/assets/alpine-csp-3.17.5.min.js');
    }

    /** Render draft status and the reload address before the native form. */
    public static function start(array $draft, array $fields, array $enterFields): void
    {
        echo "<div data-entry-draft x-data='sessionEntryDraft' data-draft-key='".html_attribute_escape($draft['key'])."'"
            ." data-draft-revision='".(int)$draft['revision']."'"
            ." data-draft-fields='".html_attribute_escape(implode(' ', $fields))."'"
            ." data-enter-fields='".html_attribute_escape(implode(' ', $enterFields))."'"
            ." data-draft-saving='".html_attribute_escape(_('Saving this session draft…'))."'"
            ." data-draft-saved='".html_attribute_escape(_('Saved in this session.'))."'"
            ." data-draft-invalid='".html_attribute_escape(_('Review the draft values.'))."'"
            ." data-draft-stale='".html_attribute_escape(_('This draft changed. Reload the page to continue saving.'))."'"
            ." data-draft-failed='".html_attribute_escape(_('The draft could not be saved.'))."'>";
        echo "<p role='status' aria-live='polite' x-show='status' x-text='status' style='display:none'></p>";
    }
}
