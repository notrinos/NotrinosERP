<?php

namespace Notrinos\Crm;

use Notrinos\Security\AreaCode;

/** Store customer service tickets and their chronological updates for the active company. */
final class ServiceTickets
{
    /** Return the statuses that can be used by the service desk. */
    public static function statuses(): array
    {
        return ['open' => _('Open'), 'working' => _('In Progress'), 'closed' => _('Closed')];
    }

    /** Return valid transitions, allowing a note or reassignment without a status change. */
    public static function availableStatuses(string $status): array
    {
        $allowed = match ($status) {
            'open' => ['open', 'working', 'closed'],
            'working' => ['working', 'open', 'closed'],
            'closed' => ['closed', 'open'],
            default => [],
        };
        return array_intersect_key(self::statuses(), array_flip($allowed));
    }

    /** List the next page of tickets, newest ticket first. */
    public static function queue(string $status, int $before): array
    {
        if (!self::actor()) {
            return [];
        }
        $sql = 'SELECT id, subject, customer_name, status, updated_at FROM '.TB_PREF.'crm_service_tickets';
        $conditions = [];
        $parameters = [];
        if (array_key_exists($status, self::statuses())) {
            $conditions[] = 'status = ?';
            $parameters[] = $status;
        }
        if ($before > 0) {
            $conditions[] = 'id < ?';
            $parameters[] = $before;
        }
        if ($conditions) {
            $sql .= ' WHERE '.implode(' AND ', $conditions);
        }

        return db_fetch_all(db_query_params($sql.' ORDER BY id DESC LIMIT 51', $parameters));
    }

    /** Find one ticket by its number in the active company. */
    public static function find(int $ticket): array|false
    {
        if (!self::actor()) {
            return false;
        }
        $sql = 'SELECT t.*, u.real_name AS assignee_name FROM '.TB_PREF.'crm_service_tickets t'
            .' LEFT JOIN '.TB_PREF.'users u ON u.id = t.assigned_to WHERE t.id = ?';
        return db_fetch_assoc(db_query_params($sql, [$ticket]));
    }

    /** Read the recorded opening description, status changes and notes in order. */
    public static function updates(int $ticket): array
    {
        if (!self::actor()) {
            return [];
        }
        $sql = 'SELECT e.*, actor.real_name AS actor_name, agent.real_name AS assignee_name'
            .' FROM '.TB_PREF.'crm_service_ticket_updates e'
            .' LEFT JOIN '.TB_PREF.'users actor ON actor.id = e.actor_id'
            .' LEFT JOIN '.TB_PREF.'users agent ON agent.id = e.assigned_to'
            .' WHERE e.ticket_id = ? ORDER BY e.revision DESC';
        return db_fetch_all(db_query_params($sql, [$ticket]));
    }

    /** List the active company users who can be named as the ticket's assignee. */
    public static function agents(): array
    {
        if (!self::actor()) {
            return [];
        }
        return [0 => _('Unassigned')] + array_column(self::eligibleUsers(), 'real_name', 'id');
    }

    /** Open a ticket once for each new form, recording the original customer name and description. */
    public static function open(int $customer, string $subject, string $description, int $assigned, string $formKey): int
    {
        $actor = self::actor();
        if ($customer < 1 || $actor < 1 || preg_match('/\A[a-f0-9]{32}\z/', $formKey) !== 1
            || trim($subject) === '' || preg_match('/\A.{1,160}\z/u', $subject) !== 1
            || !self::validNote($description) || !self::assignable($assigned)
            || db_transaction_is_open() || !begin_transaction()) {
            return 0;
        }

        try {
            $replay = db_fetch_assoc(db_query_params('SELECT id FROM '.TB_PREF.'crm_service_tickets WHERE created_by = ? AND form_key = ?',
                [$actor, $formKey]));
            if ($replay) {
                return commit_transaction() ? (int)$replay['id'] : 0;
            }
            $sql = 'INSERT INTO '.TB_PREF.'crm_service_tickets'
                .' (customer_id, customer_name, subject, assigned_to, created_by, form_key, status, revision, created_at, updated_at)'
                .' SELECT debtor_no, name, ?, ?, ?, ?, ?, 1, CURRENT_TIMESTAMP, CURRENT_TIMESTAMP'
                .' FROM '.TB_PREF.'debtors_master WHERE debtor_no = ? AND inactive = 0';
            if (!db_execute($sql, [$subject, $assigned, $actor, $formKey, 'open', $customer])
                || db_num_affected_rows() !== 1) {
                return 0;
            }
            $id = db_insert_id_or_zero();
            return $id > 0 && self::recordUpdate($id, 1, 'open', $assigned, $actor, $description) && commit_transaction() ? $id : 0;
        } finally {
            if (db_transaction_is_open()) {
                cancel_transaction();
            }
        }
    }

    /** Append a note and update the ticket if its displayed revision is still current. */
    public static function record(int $ticket, int $revision, string $status, int $assigned, string $note): bool
    {
        $actor = self::actor();
        if ($ticket < 1 || $revision < 1 || $actor < 1 || !self::validNote($note)
            || !self::assignable($assigned) || db_transaction_is_open() || !begin_transaction()) {
            return false;
        }

        try {
            $lock = 'SELECT status, revision FROM '.TB_PREF.'crm_service_tickets WHERE id = ? FOR UPDATE';
            $current = db_fetch_assoc(db_query_params($lock, [$ticket]));
            if (!$current || (int)$current['revision'] !== $revision || !isset(self::availableStatuses($current['status'])[$status])) {
                return false;
            }
            $sql = 'UPDATE '.TB_PREF.'crm_service_tickets'
                .' SET status = ?, assigned_to = ?, revision = revision + 1, updated_at = CURRENT_TIMESTAMP WHERE id = ?';
            return db_execute($sql, [$status, $assigned, $ticket]) !== false
                && self::recordUpdate($ticket, $revision + 1, $status, $assigned, $actor, $note)
                && commit_transaction();
        } finally {
            if (db_transaction_is_open()) {
                cancel_transaction();
            }
        }
    }

    /** Use the signed-in company user rather than an actor supplied by the caller. */
    private static function actor(): int
    {
        require_once __DIR__.'/../../includes/db/query_rows.inc';
        $user = $_SESSION['wa_current_user'] ?? null;
        return $user && $user->can_access('SA_CRM_SERVICETICKETS') ? (int)$user->user : 0;
    }

    /** Store the new entry with the status and assignment at the time of the update. */
    private static function recordUpdate(int $ticket, int $revision, string $status, int $assigned, int $actor, string $note): bool
    {
        $sql = 'INSERT INTO '.TB_PREF.'crm_service_ticket_updates'
            .' (ticket_id, revision, status, assigned_to, actor_id, note, created_at) VALUES (?, ?, ?, ?, ?, ?, CURRENT_TIMESTAMP)';
        return db_execute($sql, [$ticket, $revision, $status, $assigned, $actor, $note]) !== false;
    }

    /** Allow an unassigned ticket or an active user who can open their queue. */
    private static function assignable(int $user): bool
    {
        return $user === 0 || ($user > 0 && self::eligibleUsers($user) !== []);
    }

    /** Resolve current ticket access using the same area and section rules as sign-in. */
    private static function eligibleUsers(?int $user = null): array
    {
        $area = (string)$GLOBALS['security_areas']['SA_CRM_SERVICETICKETS'][0];
        $sql = 'SELECT u.id, u.real_name, r.areas, r.sections FROM '.TB_PREF.'users u'
            .' JOIN '.TB_PREF.'security_roles r ON r.id = u.role_id WHERE u.inactive = 0';
        $parameters = [];
        if ($user !== null) {
            $sql .= ' AND u.id = ?';
            $parameters[] = $user;
        }
        $rows = db_fetch_all(db_query_params($sql.' ORDER BY u.real_name, u.id', $parameters));
        return array_filter($rows, static fn($row) =>
            in_array($area, AreaCode::enabled(explode(';', $row['areas']), explode(';', $row['sections'])), true));
    }

    /** Require a nonempty note that can be stored without truncation. */
    private static function validNote(string $note): bool
    {
        return preg_match('/\A.{1,4000}\z/su', $note) === 1 && trim($note) !== '';
    }
}
