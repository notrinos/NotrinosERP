<?php

namespace Notrinos\Core;

/** Read-only expiry lists on the existing authorized agreement inquiries. */
final class AgreementReminders
{
    /** Show this company's active agreements expiring from today through the configured date. */
    public static function show(int $type): void
    {
        if ($type === ST_SALESAGREEMENT) {
            $days = (int)get_company_pref('sales_agreement_expiry_alert_days');
            $table = 'sales_agreements';
            $url = '../sales_agreement_entry.php';
        } elseif ($type === ST_PURCHAGREEMENT) {
            $days = (int)get_company_pref('purchase_agreement_expiry_alert_days');
            $table = 'purch_agreements';
            $url = '../purch_agreement_entry.php';
        } else
            return;
        if ($days <= 0)
            return;

        // The inquiry filters apply to start dates. They must not hide an approaching expiry.
        $today = Today();
        $through = add_days($today, $days);
        $rows = db_query('SELECT id, reference, date_end FROM '.TB_PREF.$table
            ." WHERE status='active' AND inactive=0 AND date_start<=".db_escape(date2sql($today))
            .' AND date_end BETWEEN '.db_escape(date2sql($today)).' AND '.db_escape(date2sql($through))
            .' ORDER BY date_end, id', 'Could not read agreement reminders');
        if (!$rows)
            return;
        display_heading(sprintf(_('Agreements expiring from %s through %s'), $today, $through));
        if (!db_num_rows($rows)) {
            display_note(_('No agreements are due to expire in this period.'));
            return;
        }
        start_table(TABLESTYLE_DATA);
        table_header(array(_('Reference'), _('End Date')));
        $k = 0;
        while ($row = db_fetch($rows)) {
            alt_table_row_color($k);
            hyperlink_params_td($url, htmlspecialchars($row['reference'], ENT_QUOTES, 'UTF-8', false), 'agreement_id='.(int)$row['id']);
            label_cell(sql2date($row['date_end']));
            end_row();
        }
        end_table(1);
    }
}
