<?php

use Notrinos\Accounting\GroupTrialBalance;
use Notrinos\Accounting\GroupTrialBalanceSource;
use Notrinos\Import\CsvExchange;

$page_security = 'SA_GL_CONSOLIDATION';
$path_to_root = '../..';
$help_context = 'General Ledger'; // Help on access denial, before the page selects its own topic.
include_once($path_to_root.'/includes/session.inc');
include_once($path_to_root.'/includes/ui.inc');
include_once($path_to_root.'/includes/date_functions.inc');
include_once($path_to_root.'/admin/db/fiscalyears_db.inc');
include_once($path_to_root.'/gl/includes/gl_db.inc');
include_once($path_to_root.'/gl/includes/db/chart_master_entity.inc');

/** Open an uploaded CSV only after verifying it came from this request. */
$openUpload = static function (array $file)
{
    if (!is_string($file['name'] ?? null) || !is_string($file['tmp_name'] ?? null) || !is_int($file['error'] ?? null)) {
        throw new RuntimeException(_('The CSV upload did not complete.'));
    }
    CsvExchange::validateUpload($file);
    $stream = fopen($file['tmp_name'], 'rb');
    if ($stream === false) {
        throw new RuntimeException(_('The CSV file could not be read.'));
    }
    return $stream;
};

/** Accept the browser's multiple-file fields and reconcile the company and elimination inputs. */
$readUploads = static function (array $companies, array $eliminations) use ($openUpload): array
{
    $sources = [];
    $names = $companies['name'] ?? [];
    if (!is_array($names)) {
        throw new RuntimeException(_('The CSV upload did not complete.'));
    }
    foreach ($names as $index => $name) {
        $stream = $openUpload([
            'name'=>$name, 'tmp_name'=>$companies['tmp_name'][$index] ?? null, 'error'=>$companies['error'][$index] ?? null,
        ]);
        try {
            $sources[] = GroupTrialBalance::readCompany($stream);
        } finally {
            fclose($stream);
        }
    }
    $entries = [];
    if (($eliminations['error'] ?? UPLOAD_ERR_NO_FILE) !== UPLOAD_ERR_NO_FILE) {
        $stream = $openUpload($eliminations);
        try {
            $entries = GroupTrialBalance::readEliminations($stream);
        } finally {
            fclose($stream);
        }
    }
    return GroupTrialBalance::compile($sources, $entries);
};

if (($_GET['template'] ?? null) === 'eliminations') {
    header('Content-Type: text/csv; charset=utf-8');
    header('Content-Disposition: attachment; filename="intercompany-eliminations.csv"');
    header('Cache-Control: no-store');
    echo implode(',', GroupTrialBalance::ELIMINATION_COLUMNS)."\r\n";
    exit;
}

$worksheet = null;
$error = null;
$export = user_check_access('SA_GLANALYTIC');
if (isset($_POST['export_company']) && $export) {
    try {
        $stream = GroupTrialBalanceSource::stream(
            is_string($_POST['company_code'] ?? null) ? trim($_POST['company_code']) : '',
            is_string($_POST['period_from'] ?? null) ? $_POST['period_from'] : '',
            is_string($_POST['period_to'] ?? null) ? $_POST['period_to'] : ''
        );
        header('Content-Type: text/csv; charset=utf-8');
        header('Content-Disposition: attachment; filename="company-trial-balance.csv"');
        header('Cache-Control: no-store');
        fpassthru($stream);
        fclose($stream);
        exit;
    } catch (RuntimeException|InvalidArgumentException $exception) {
        $error = $exception->getMessage();
    }
} elseif (isset($_POST['preview_group']) || isset($_POST['download_group'])) {
    try {
        $worksheet = $readUploads($_FILES['companies'] ?? [], $_FILES['eliminations'] ?? []);
        if (isset($_POST['download_group'])) {
            header('Content-Type: text/csv; charset=utf-8');
            header('Content-Disposition: attachment; filename="group-trial-balance.csv"');
            header('Cache-Control: no-store');
            $output = fopen('php://output', 'wb');
            GroupTrialBalance::writeWorksheet($output, $worksheet);
            fclose($output);
            exit;
        }
    } catch (RuntimeException|InvalidArgumentException $exception) {
        $error = $exception->getMessage();
    }
}

page(_($help_context = 'Group Trial Balance'));
if ($error !== null) {
    display_error($error);
}

if ($export) {
    display_heading2(_('Export this company'));
    start_form();
    start_table(TABLESTYLE2);
    text_row_ex(_('Group company code'), 'company_code', 30, 50);
    date_row(_('From'), 'period_from', '', true, 0, 0, 0);
    date_row(_('To'), 'period_to', '', true, 0, 0, 0);
    end_table(1);
    submit_center('export_company', _('Download Company Trial Balance'));
    end_form();
}

display_heading2(_('Review group trial balance'));
display_note(_('Upload trial balances from companies using the same reporting currency, period and account codes. Add a balanced elimination file to reflect reviewed intercompany adjustments.'));
hyperlink_params($path_to_root.'/gl/inquiry/group_trial_balance.php', _('Download Intercompany Elimination Template'), 'template=eliminations');
start_form(true);
start_table(TABLESTYLE2);
label_row(form_field_label(_('Company trial balances'), 'companies'), "<input type='file' id='companies' name='companies[]' accept='.csv,text/csv' multiple required>");
file_row(_('Intercompany eliminations'), 'eliminations');
end_table(1);
submit_center_first('preview_group', _('Build Trial Balance'));
submit_center_last('download_group', _('Download Group Trial Balance'));
end_form();

if ($worksheet !== null) {
    display_note(html_specials_encode($worksheet['currency'].' · '.$worksheet['from'].' – '.$worksheet['to']
        .' · '.implode(', ', $worksheet['companies'])));
    if ($worksheet['eliminations']) {
        display_note(html_specials_encode(sprintf(_('Elimination references: %s'), implode(', ', $worksheet['eliminations']))));
    }
    start_table(TABLESTYLE);
    table_header([_('Account'), _('Account Name'), _('Opening'), _('Period Movement'), _('Opening Eliminations'),
        _('Period Eliminations'), _('Adjusted Closing')]);
    foreach ($worksheet['accounts'] as $account => $row) {
        start_row();
        label_cell(html_specials_encode((string)$account));
        label_cell(html_specials_encode($row['name']));
        foreach (['opening','movement','eliminate_opening','eliminate_movement','closing'] as $column) {
            label_cell(GroupTrialBalance::decimal($row[$column]), "class='align-right'");
        }
        end_row();
    }
    end_table();
}

end_page();
