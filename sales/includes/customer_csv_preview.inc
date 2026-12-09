<?php
use Notrinos\Import\CsvPreview;
require_once dirname(__DIR__, 2).'/src/Import/CsvPreview.php';

/** Bind a preview to the authenticated actor and actual selected connection. */
function customer_csv_preview_scope()
{
    return CsvPreview::scope();
}

/** Retain the customer preview in its existing private session slot. */
function customer_csv_preview_save($bytes, $separator, $type)
{
    $_SESSION['customer_csv_preview'] = CsvPreview::create($bytes, $separator, (int)$type, [1, 2, 3]);
    return $_SESSION['customer_csv_preview']['nonce'];
}

/** Reopen a current customer preview after checking actor, company and nonce. */
function customer_csv_preview_load($nonce)
{
    return CsvPreview::load($_SESSION['customer_csv_preview'] ?? null, $nonce, [1, 2, 3]);
}
