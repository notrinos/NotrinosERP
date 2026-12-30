<?php

namespace Notrinos\Hrm;

/** Private, single-use confirmation for the Email Payslip report. */
final class PayslipDelivery
{
    /** Begin a private report response, discarding the Report Center page wrapper. */
    public static function request()
    {
        while (ob_get_level() > 0)
            ob_end_clean();
        header('Cache-Control: private, no-store');
        header('X-Frame-Options: DENY');
        header('Referrer-Policy: no-referrer');
        header("Content-Security-Policy: default-src 'none'; object-src data:; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
        header('Content-Type: text/html; charset='.$_SESSION['language']->encoding);
        echo '<!doctype html><title>' . html_specials_encode(_('Email Payslip')) . '</title>';
        if ($_SERVER['REQUEST_METHOD'] !== 'POST' || !csrf_token_is_valid())
            self::result(_('Open Email Payslip from the Report Center.'));

        $pending = $_SESSION['payslip_delivery'] ?? null;
        if (!isset($_POST['delivery_action'])) {
            unset($_SESSION['payslip_delivery']);
            return null;
        }
        if (!$pending || !is_string($_POST['delivery_key'] ?? null)
            || !hash_equals($pending['key'], $_POST['delivery_key']))
            self::result(_('This preview is no longer available. Open a new preview.'));

        // Consume under the session lock before handing anything to the transport.
        unset($_SESSION['payslip_delivery']);
        if ($_POST['delivery_action'] !== 'send')
            self::result(_('Delivery cancelled.'));
        if ($pending['expires'] < time())
            self::result(_('This preview expired. Open a new preview.'));
        return $pending;
    }

    /** End the private response without invoking the normal report download. */
    public static function result($message)
    {
        echo '<p>'.html_specials_encode($message).'</p>';
        exit;
    }

    /** Send the exact preview bytes to one business address without the general company BCC. */
    private static function send($recipient, $pdf)
    {
        $from = trim((string)get_company_pref('email'));
        if (!filter_var($from, FILTER_VALIDATE_EMAIL))
            return false;
        $mail = new \email(_('Payroll'), $from);
        $mail->bcc = array();
        $mail->to($recipient);
        $mail->subject(_('Payslip'));
        $mail->charset = $_SESSION['language']->encoding;
        $mail->text(_('Your payslip is attached.'));
        // Keep payroll data out of the filesystem and public report directories.
        $mail->body .= "--".$mail->boundary."\nContent-Type: application/pdf; name=\"payslip.pdf\"\n"
            ."Content-Transfer-Encoding: base64\nContent-Disposition: attachment; filename=\"payslip.pdf\"\n\n"
            .chunk_split(base64_encode($pdf), 72, "\n");
        // Transport warnings can include the private address.
        set_error_handler(static function () { return true; }, E_WARNING);
        try {
            return $mail->send() === 1;
        } catch (\Throwable $exception) {
            return false;
        } finally {
            restore_error_handler();
        }
    }

    /** Recheck the employee and payroll inputs on confirmation, including detail-only changes. */
    public static function previewOrSend($report, $row, $lines, $pending)
    {
        global $path_to_root;
        require_once($path_to_root.'/hrm/includes/db/employee_db.inc');
        require_once($path_to_root.'/hrm/includes/hrm_security.inc');
        $employee = get_employee_profile_projection($row['employee_code']);
        $recipient = trim((string)($employee['email'] ?? ''));
        if (!filter_var($recipient, FILTER_VALIDATE_EMAIL) || strpbrk($recipient, ",;\r\n") !== false)
            self::result(_('A valid employee business email is required.'));

        $fields = array('REP_ID' => '893', '_token' => ensure_csrf_token());
        for ($i = 0; $i <= 6; $i++)
            $fields['PARAM_'.$i] = $_POST['PARAM_'.$i] ?? '';
        $basis = hash('sha256', serialize(array(user_company(), $_SESSION['wa_current_user']->user,
            $fields, $recipient, $row, $lines)));
        if ($pending !== null) {
            if (!hash_equals($pending['basis'], $basis))
                self::result(_('The payslip or recipient changed. Open a new preview.'));
            $sent = self::send($recipient, $pending['pdf']);
            hrm_log_sensitive_field_access(HRM_FIELD_RESTRICTED_COMPENSATION, HRM_FIELD_ACTION_VIEW,
                $sent ? 'payslip_email_sent' : 'payslip_email_failed');
            self::result($sent ? _('Payslip submitted for delivery.')
                : _('Delivery failed. Open a new preview to retry.'));
        }

        $pdf = $report->Output('', 'S');
        if (!is_string($pdf) || !str_starts_with($pdf, '%PDF-'))
            self::result(_('Unable to prepare the payslip.'));
        $fields['delivery_key'] = bin2hex(random_bytes(32));
        $_SESSION['payslip_delivery'] = array('basis' => $basis, 'pdf' => $pdf,
            'expires' => time() + 600, 'key' => $fields['delivery_key']);

        echo '<h1>'.html_specials_encode(_('Email Payslip')).'</h1><p>'
            .html_specials_encode(_('Recipient')).' <strong>'.html_specials_encode($recipient).'</strong></p>';
        echo '<form method="post" action="prn_redirect.php">';
        foreach ($fields as $name => $value)
            echo '<input type="hidden" name="'.$name.'" value="'.html_specials_encode($value).'">';
        echo '<button name="delivery_action" value="cancel">'.html_specials_encode(_('Cancel')).'</button> '
            .'<button name="delivery_action" value="send">'.html_specials_encode(_('Confirm and send')).'</button></form>';
        $url = 'data:application/pdf;base64,'.base64_encode($pdf);
        echo '<p><a download="payslip.pdf" href="'.$url.'">'.html_specials_encode(_('Download preview')).'</a></p>'
            .'<object type="application/pdf" width="100%" height="800" data="'.$url.'"></object>';
        exit;
    }
}
