<?php

namespace Notrinos\Api;

use Notrinos\Hrm\EmployeeApiDirectory;
use PDO;

/** Company-local projections for the v1 collections and their public field types. */
final class ReadCatalog
{
    /** Map routes to their page permission, projection fields and unique pagination keys. */
    public static function collections(): array
    {
        $party = ['id' => 'integer', 'reference' => 'text', 'name' => 'text',
            'currency' => 'string', 'inactive' => 'boolean'];
        $customerDocument = ['number' => 'integer', 'type' => 'integer', 'customer_id' => 'integer',
            'reference' => 'text', 'date' => 'date'];
        $supplierDocument = ['number' => 'integer', 'type' => 'integer', 'supplier_id' => 'integer',
            'reference' => 'text', 'date' => 'date'];
        return [
            'customers' => ['SA_CUSTOMER', $party, ['id']],
            'suppliers' => ['SA_SUPPLIER', $party, ['id']],
            'items' => ['SA_ITEM', ['code' => 'string', 'description' => 'text', 'unit' => 'text',
                'category_id' => 'integer', 'inactive' => 'boolean'], ['code']],
            'prices' => ['SA_SALESPRICE', ['id' => 'integer', 'item_code' => 'string',
                'sales_type_id' => 'integer', 'currency' => 'string', 'price' => 'decimal'], ['id']],
            'stock-levels' => ['SA_ITEMSSTATVIEW', ['item_code' => 'string', 'location_code' => 'string',
                'on_hand' => 'decimal'], ['item_code', 'location_code']],
            'sales-orders' => ['SA_SALESTRANSVIEW', $customerDocument + ['total' => 'decimal'], ['type', 'number']],
            'sales-documents' => ['SA_SALESTRANSVIEW', $customerDocument + ['total' => 'decimal'], ['type', 'number', 'customer_id']],
            'purchase-orders' => ['SA_SUPPTRANSVIEW', $supplierDocument + ['total' => 'decimal'], ['number']],
            'purchase-receipts' => ['SA_SUPPTRANSVIEW', $supplierDocument + ['order_number' => 'integer'], ['number']],
            'purchase-documents' => ['SA_SUPPTRANSVIEW', $supplierDocument + ['total' => 'decimal'], ['type', 'number', 'supplier_id']],
            'customer-payments' => ['SA_SALESTRANSVIEW', $customerDocument + ['amount' => 'decimal', 'discount' => 'decimal'], ['number', 'customer_id']],
            'supplier-payments' => ['SA_SUPPTRANSVIEW', $supplierDocument + ['amount' => 'decimal', 'discount' => 'decimal'], ['number', 'supplier_id']],
            'gl-journals' => ['SA_GLTRANSVIEW', ['line_id' => 'integer', 'number' => 'integer',
                'date' => 'date', 'account_code' => 'string', 'amount' => 'decimal'], ['line_id']],
            'employees' => ['SA_EMPLOYEE', ['id' => 'integer', 'code' => 'string', 'name' => 'text',
                'inactive' => 'boolean'], ['id']],
        ];
    }

    /** Read a page using exclusive, parameterized comparisons on the collection's unique keys. */
    public static function page(PDO $db, string $prefix, string $collection, int $limit, array $after): array
    {
        [, $fields, $keys] = self::collections()[$collection];
        $columns = implode(', ', $keys);
        $parameters = [];
        $conditions = [];
        foreach ($after as $position => $value) {
            $condition = [];
            for ($earlier = 0; $earlier < $position; $earlier++) {
                $condition[] = $keys[$earlier].' = ?';
                $parameters[] = $after[$earlier];
            }
            $condition[] = $keys[$position].' > ?';
            $parameters[] = $value;
            $conditions[] = '('.implode(' AND ', $condition).')';
        }
        $filter = $conditions ? ' WHERE '.implode(' OR ', $conditions) : '';
        $sql = 'SELECT * FROM ('.self::projection($collection).') api_rows'
            .$filter.' ORDER BY '.$columns.' LIMIT '.($limit + 1);
        $result = $db->prepare(self::tableNames($sql, $prefix));
        $result->execute($parameters);
        $rows = $result->fetchAll(PDO::FETCH_ASSOC);
        $hasMore = count($rows) > $limit;
        if ($hasMore) {
            array_pop($rows);
        }
        $records = [];
        foreach ($rows as $row) {
            $record = [];
            foreach ($fields as $field => $kind) {
                $record[$field] = self::fieldValue($row[$field], $kind);
            }
            $records[] = $record;
        }
        $last = end($records);
        $cursor = $hasMore ? array_map(static fn ($key) => $last[$key], $keys) : null;
        return ['data' => $records, 'next_cursor' => $cursor === null ? null : self::cursor($collection, $cursor)];
    }

    /** Decode a collection-specific continuation token into its typed key values. */
    public static function decodeCursor(string $collection, string $token): ?array
    {
        if (!preg_match('/\A[A-Za-z0-9_-]{1,512}\z/D', $token)) {
            return null;
        }
        $decoded = base64_decode(strtr($token, '-_', '+/'), true);
        $parts = $decoded === false ? null : json_decode($decoded, true, 4);
        [, $fields, $keys] = self::collections()[$collection];
        if (!is_array($parts) || !array_is_list($parts) || count($parts) !== count($keys) + 1
            || array_shift($parts) !== $collection) {
            return null;
        }
        foreach ($keys as $index => $key) {
            $value = $parts[$index];
            $valid = $fields[$key] === 'integer' ? is_int($value)
                : is_string($value) && strlen($value) <= 80 && !str_contains($value, "\0");
            if (!$valid) {
                return null;
            }
        }
        return $parts;
    }

    /** Expand source-owned table markers with the validated company prefix. */
    public static function tableNames(string $sql, string $prefix): string
    {
        if (!preg_match('/\A[A-Za-z0-9_]{0,24}\z/D', $prefix)) {
            throw new \RuntimeException('Invalid company table prefix');
        }
        return preg_replace_callback('/#([a-z_]+)/', static fn ($match) => '`'.$prefix.$match[1].'`', $sql);
    }

    /** Serialize a continuation from the last returned row. */
    private static function cursor(string $collection, array $values): string
    {
        return rtrim(strtr(base64_encode(json_encode([$collection, ...$values], JSON_THROW_ON_ERROR)), '+/', '-_'), '=');
    }

    /** Preserve decimal strings and expose stored display text as plain text. */
    private static function fieldValue(mixed $value, string $kind): mixed
    {
        if ($value === null || ($kind === 'date' && $value === '0000-00-00')) {
            return null;
        }
        return match ($kind) {
            'integer' => (int) $value,
            'boolean' => (bool) $value,
            'text' => html_entity_decode($value, ENT_QUOTES | ENT_HTML5, 'UTF-8'),
            default => (string) $value,
        };
    }

    /** Use explicit public columns and mirror the native posting and stock eligibility rules. */
    private static function projection(string $collection): string
    {
        $sale = 'SELECT d.trans_no number, d.type, d.debtor_no customer_id, d.reference, d.tran_date date';
        $purchase = 'SELECT d.trans_no number, d.type, d.supplier_id, d.reference, d.tran_date date';
        $notVoided = ' AND NOT EXISTS (SELECT 1 FROM #voided v WHERE v.type=d.type AND v.id=d.trans_no)';
        return match ($collection) {
            'customers' => 'SELECT debtor_no id, debtor_ref reference, name, curr_code currency, inactive FROM #debtors_master',
            'suppliers' => 'SELECT supplier_id id, supp_ref reference, supp_name name, curr_code currency, inactive FROM #suppliers',
            'items' => "SELECT stock_id code, description, units unit, category_id, inactive FROM #stock_master WHERE mb_flag<>'F'",
            'prices' => "SELECT p.id, p.stock_id item_code, p.sales_type_id, p.curr_abrev currency, p.price
                FROM #prices p JOIN #stock_master s ON s.stock_id=p.stock_id WHERE s.mb_flag<>'F'",
            'stock-levels' => "SELECT s.stock_id item_code, l.loc_code location_code,
                COALESCE((SELECT SUM(m.qty) FROM #stock_moves m WHERE m.stock_id=s.stock_id
                    AND m.loc_code=l.loc_code AND m.tran_date<=CURRENT_DATE()
                    AND NOT EXISTS (SELECT 1 FROM #voided v WHERE v.type=m.type AND v.id=m.trans_no)), 0) on_hand
                FROM #stock_master s CROSS JOIN #locations l WHERE s.mb_flag IN ('B','M')",
            'sales-orders' => 'SELECT order_no number, trans_type type, debtor_no customer_id, reference, ord_date date, total
                FROM #sales_orders WHERE trans_type IN ('.ST_SALESORDER.', '.ST_SALESQUOTE.')',
            'sales-documents' => $sale.', (d.ov_amount+d.ov_gst+d.ov_freight+d.ov_freight_tax+d.ov_discount) total
                FROM #debtor_trans d WHERE d.type IN ('
                .ST_SALESINVOICE.', '.ST_CUSTCREDIT.', '.ST_CUSTDELIVERY.')'.$notVoided,
            'purchase-orders' => 'SELECT order_no number, '.ST_PURCHORDER.' type, supplier_id, reference, ord_date date,
                total FROM #purch_orders',
            'purchase-receipts' => 'SELECT id number, '.ST_SUPPRECEIVE.' type, supplier_id, reference, delivery_date date,
                purch_order_no order_number FROM #grn_batch g WHERE NOT EXISTS
                (SELECT 1 FROM #voided v WHERE v.type='.ST_SUPPRECEIVE.' AND v.id=g.id)',
            'purchase-documents' => $purchase.', (d.ov_amount+d.ov_gst+d.ov_discount) total FROM #supp_trans d WHERE d.type IN ('
                .ST_SUPPINVOICE.', '.ST_SUPPCREDIT.')'.$notVoided,
            'customer-payments' => $sale.', d.ov_amount amount, d.ov_discount discount FROM #debtor_trans d WHERE d.type='
                .ST_CUSTPAYMENT.$notVoided,
            'supplier-payments' => $purchase.', -d.ov_amount amount, -d.ov_discount discount FROM #supp_trans d WHERE d.type='
                .ST_SUPPAYMENT.$notVoided,
            'gl-journals' => 'SELECT counter line_id, type_no number, tran_date date, account account_code, amount
                FROM #gl_trans g WHERE type='.ST_JOURNAL
                .' AND NOT EXISTS (SELECT 1 FROM #voided v WHERE v.type=g.type AND v.id=g.type_no)',
            'employees' => EmployeeApiDirectory::projection(),
        };
    }
}
