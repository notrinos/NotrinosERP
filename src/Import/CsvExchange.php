<?php

namespace Notrinos\Import;

use RuntimeException;

/** Shared stream and schema handling for customer and stock CSV exchanges. */
final class CsvExchange
{
    /** Validate a newly uploaded file before reading its contents. */
    public static function validateUpload(array $file): void
    {
        if (($file['error'] ?? UPLOAD_ERR_OK) !== UPLOAD_ERR_OK || empty($file['tmp_name'])
            || !is_uploaded_file($file['tmp_name'])) {
            throw new RuntimeException(_('The CSV upload did not complete.'));
        }
        if (!in_array(strtolower(pathinfo($file['name'], PATHINFO_EXTENSION)), ['csv', 'txt'], true)) {
            throw new RuntimeException(_('Choose a .csv or .txt file.'));
        }
        if (filesize($file['tmp_name']) > 10 * 1024 * 1024) {
            throw new RuntimeException(_('The maximum CSV file size is 10 MB.'));
        }
        $mime = (new \finfo(FILEINFO_MIME_TYPE))->file($file['tmp_name']);
        if (!in_array($mime, ['text/plain', 'text/csv', 'text/x-csv', 'application/csv',
            'application/x-csv', 'text/comma-separated-values', 'application/vnd.ms-excel',
            'application/octet-stream'], true)) {
            throw new RuntimeException(_('Choose a CSV text file.'));
        }
    }

    /** Read a possibly quoted header, removing an Excel UTF-8 BOM ahead of the CSV parser. */
    public static function header($stream, string $separator, string $escape = '\\'): array
    {
        if (strlen($separator) !== 1) {
            throw new RuntimeException(_('Choose a single-character CSV separator.'));
        }
        if (fread($stream, 3) !== "\xEF\xBB\xBF") {
            rewind($stream);
        }
        return self::row($stream, $separator, $escape) ?: [];
    }

    /** Native UTF-8 exports use doubled quotes. Preserve legacy backslash handling on unmarked imports. */
    public static function importEscape($stream): string
    {
        $marked = fread($stream, 3) === "\xEF\xBB\xBF";
        rewind($stream);
        return $marked ? '' : '\\';
    }

    /** Read one record using the quoting convention of the originating importer. */
    public static function row($stream, string $separator = ',', string $escape = '\\'): array|false
    {
        return fgetcsv($stream, 0, $separator, '"', $escape);
    }

    /** Resolve a record family from a legacy header or the first nonblank TYPE row. */
    public static function detectType(array $headers, $stream, string $separator, array $types): int
    {
        $first = strtoupper(trim(preg_replace('/^\xEF\xBB\xBF/', '', $headers[0] ?? '')));
        if ($first !== 'TYPE') {
            return $types[$first] ?? 0;
        }
        $position = ftell($stream);
        if ($position === false) {
            return 0;
        }
        $type = 0;
        while (($row = fgetcsv($stream, 0, $separator, '"', '\\')) !== false) {
            if (count($row) > 1 || trim((string)$row[0]) !== '') {
                $type = $types[strtoupper(trim((string)$row[0]))] ?? 0;
                break;
            }
        }
        return fseek($stream, $position) === 0 ? $type : 0;
    }

    /** Match named columns, preserving the legacy record-family header for TYPE. */
    public static function columnMap(array $headers, array $schema, ?string $family = null): array
    {
        $labels = [];
        foreach ($schema as $key => $definition) {
            $labels[strtoupper($definition[0])] = $key;
        }
        $map = [];
        foreach ($headers as $index => $label) {
            $label = strtoupper(trim((string)$label));
            if ($index === 0 && $label === $family) {
                $label = 'TYPE';
            }
            if (isset($labels[$label])) {
                $map[$index] = $labels[$label];
            }
        }
        return $map;
    }

    /** Read supplied fields separately from defaults so an omitted tracking axis retains its meaning. */
    public static function fields(array $row, array $map): array
    {
        $values = [];
        foreach ($map as $index => $key) {
            $values[$key] = trim((string)($row[$index] ?? ''));
        }
        return $values;
    }

    /** Fill missing fields from the importer's declared schema. */
    public static function defaults(array $values, array $schema, array $row = [], array $map = []): array
    {
        $keys = array_keys($schema);
        foreach ($row as $index => $value) {
            if (!isset($map[$index]) && isset($keys[$index]) && !array_key_exists($keys[$index], $values)) {
                $values[$keys[$index]] = trim((string)$value);
            }
        }
        foreach ($schema as $key => $definition) {
            $values[$key] ??= $definition[2];
        }
        return $values;
    }

    /** Return the first prohibited field in a row before the module validator or writer sees it. */
    public static function prohibitedField(array $fields): ?string
    {
        $injection_patterns = array(
            '/<\?php/i',
            '/\b(eval|exec|system|passthru|shell_exec|popen|proc_open|pcntl_exec)\s*\(/i',
            '/\b(file_get_contents|file_put_contents|unlink|rmdir|mkdir|chmod|chown)\s*\(/i',
            '/<\?(?:=|php\s)/i',
            '/\b(mysql_query|mysqli_query|pg_query|sqlite_query|db_query)\s*\([^)]*\$_(GET|POST|REQUEST)/i',
        );
        foreach ($fields as $name => $value) {
            if (is_string($value)) {
                foreach ($injection_patterns as $pattern) {
                    if (preg_match($pattern, $value)) {
                        return $name;
                    }
                }
            }
        }
        return null;
    }

    /** Stream database result rows with quoted separators, quotes and line breaks preserved. */
    public static function download($result, string $filename): void
    {
        header('Content-Type: text/csv; charset=utf-8');
        header('Content-Disposition: attachment; filename="'.basename($filename).'"');
        $out = fopen('php://output', 'wb');
        fwrite($out, "\xEF\xBB\xBF");
        $first = true;
        while ($row = db_fetch_assoc($result)) {
            if ($first) {
                fputcsv($out, array_keys($row), ',', '"', '');
                $first = false;
            }
            fputcsv($out, array_map([self::class, 'cell'], $row), ',', '"', '');
        }
        fclose($out);
    }

    /** Send named columns and prepared rows as a CSV file. Call it before the page prints anything, and end the request after it. */
    public static function downloadRows(array $columns, iterable $rows, string $filename): void
    {
        while (ob_get_level() > 0) {
            ob_end_clean();
        }
        header('Content-Type: text/csv; charset=utf-8');
        header('Content-Disposition: attachment; filename="'.basename($filename).'"');
        header('Cache-Control: no-store, private');
        $out = fopen('php://output', 'wb');
        fwrite($out, "\xEF\xBB\xBF");
        fputcsv($out, $columns, ',', '"', '');
        foreach ($rows as $row) {
            fputcsv($out, array_map([self::class, 'cell'], $row), ',', '"', '');
        }
        fclose($out);
    }

    /** Stored text as a cell: without HTML codes, and with an apostrophe where a spreadsheet would run it as a formula. */
    public static function cell($field): string
    {
        $value = htmlspecialchars_decode((string)$field, ENT_QUOTES);

        return !is_numeric($value) && preg_match('/^\s*[=+@-]|^[\t\r\n]/u', $value) ? "'".$value : $value;
    }
}
