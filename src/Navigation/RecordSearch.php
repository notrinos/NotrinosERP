<?php

namespace Notrinos\Navigation;

/** Find company records for the top-bar search, limited to the destinations the user may open. */
final class RecordSearch
{
    private const LIMIT = 4;

    /**
     * Return a small set of company-local matches for each allowed destination, exact codes and references first.
     *
     * @param string $term Literal text the user typed (not HTML-encoded).
     * @return array<int,array{l:string,a:string,m:string,u:string}> Label, record type, detail line and root-relative URL.
     */
    public static function search(string $term): array
    {
        // db_escape() HTML-encodes the term the way stored names are kept, so "A & B" matches "A &amp; B".
        $fragment = str_replace(['!', '%', '_'], ['!!', '!%', '!_'], $term);
        $query = [
            'exact' => db_escape($term),
            'prefix' => db_escape($fragment.'%'),
            'contains' => db_escape('%'.$fragment.'%'),
        ];
        $matches = array_merge(self::masters($query), self::documents($query), self::sourcing($query), self::employees($term));

        usort($matches, static fn ($left, $right) => $right['exact'] <=> $left['exact']);
        foreach ($matches as &$match) {
            $match['l'] = html_entity_decode($match['l'], ENT_QUOTES, 'UTF-8');
            $match['m'] = html_entity_decode($match['m'], ENT_QUOTES, 'UTF-8');
            unset($match['exact']);
        }
        unset($match);
        return $matches;
    }

    /** Customers, suppliers and items by the start of their code or any part of their name. */
    private static function masters(array $query): array
    {
        $masters = [
            ['SA_CUSTOMER', 'debtors_master', 'debtor_no', 'debtor_ref', 'name',
                'sales/manage/customers.php?debtor_no=', _('Customer'), 'inactive=0'],
            ['SA_SUPPLIER', 'suppliers', 'supplier_id', 'supp_ref', 'supp_name',
                'purchasing/manage/suppliers.php?supplier_id=', _('Supplier'), 'inactive=0'],
            ['SA_ITEM', 'stock_master', 'stock_id', 'stock_id', 'description',
                'inventory/manage/items.php?stock_id=', _('Item'), "inactive=0 AND mb_flag<>'F'"],
        ];
        $matches = [];
        foreach ($masters as [$area, $table, $key, $code, $name, $url, $label, $eligibility]) {
            if (!report_access_check($area, 'artifact')['allowed']) {
                continue;
            }
            $rows = self::rows('SELECT '.$key.' AS record_id, '.$code.' AS code, '.$name.' AS name, ('.$code.'='.$query['exact'].') AS exact_match'
                .' FROM '.TB_PREF.$table.' WHERE '.$eligibility
                .' AND ('.$code.' LIKE '.$query['prefix'].' ESCAPE \'!\' OR '.$name.' LIKE '.$query['contains'].' ESCAPE \'!\')'
                .' ORDER BY exact_match DESC, '.$name.', '.$key.' LIMIT '.self::LIMIT);
            foreach ($rows as $row) {
                $matches[] = ['l' => $row['name'], 'a' => $label, 'm' => $row['code'],
                    'u' => $url.rawurlencode($row['record_id']), 'exact' => (int) $row['exact_match']];
            }
        }
        return $matches;
    }

    /** Sales and purchasing documents by the start of their reference or the counterparty's reference. */
    private static function documents(array $query): array
    {
        global $systypes_array;

        $documents = [
            'SA_SALESTRANSVIEW' => [
                ['sales_orders', 'order_no', 'trans_type', [ST_SALESQUOTE, ST_SALESORDER], 'customer_ref'],
                ['debtor_trans', 'trans_no', 'type', [ST_CUSTDELIVERY, ST_SALESINVOICE, ST_CUSTCREDIT, ST_CUSTPAYMENT], null],
            ],
            'SA_SUPPTRANSVIEW' => [
                ['purch_orders', 'order_no', (string) ST_PURCHORDER, [], 'supp_reference'],
                ['grn_batch', 'id', (string) ST_SUPPRECEIVE, [], null],
                ['supp_trans', 'trans_no', 'type', [ST_SUPPINVOICE, ST_SUPPCREDIT, ST_SUPPAYMENT], 'supp_reference'],
            ],
        ];
        $matches = [];
        foreach ($documents as $area => $sources) {
            if (!report_access_check($area, 'artifact')['allowed']) {
                continue;
            }
            foreach ($sources as [$table, $number, $type, $types, $external]) {
                $search = 'reference LIKE '.$query['prefix'].' ESCAPE \'!\'';
                $exact = 'reference='.$query['exact'];
                if ($external !== null) {
                    $search .= ' OR '.$external.' LIKE '.$query['prefix'].' ESCAPE \'!\'';
                    $exact .= ' OR '.$external.'='.$query['exact'];
                }
                $rows = self::rows('SELECT '.$number.' AS record_id, '.$type.' AS record_type, reference, '
                    .($external ?? "''").' AS external_reference, ('.$exact.') AS exact_match FROM '.TB_PREF.$table
                    .' WHERE ('.$search.')'.($types ? ' AND '.$type.' IN ('.implode(',', array_map('intval', $types)).')' : '')
                    .' ORDER BY exact_match DESC, '.$number.' DESC, record_type LIMIT '.self::LIMIT);
                foreach ($rows as $row) {
                    $transaction_type = (int) $row['record_type'];
                    $matches[] = ['l' => $row['reference'], 'a' => $systypes_array[$transaction_type],
                        'm' => '#'.$row['record_id'].($row['external_reference'] ? ' · '.$row['external_reference'] : ''),
                        'u' => commercial_document_url($transaction_type, $row['record_id']), 'exact' => (int) $row['exact_match']];
                }
            }
        }
        return $matches;
    }

    /** Purchase requisitions and requests for quotation by the start of their reference. */
    private static function sourcing(array $query): array
    {
        global $systypes_array;

        $sourcing = [
            ['SA_PURCHREQUISITION', 'purch_requisitions', 'purchasing/purch_requisition_entry.php?requisition_id=', ST_PURCHREQUISITION],
            ['SA_PURCHRFQ', 'purch_rfq', 'purchasing/purch_rfq_entry.php?rfq_id=', ST_PURCHRFQ],
        ];
        $matches = [];
        foreach ($sourcing as [$area, $table, $url, $type]) {
            if (!report_access_check($area, 'artifact')['allowed']) {
                continue;
            }
            $rows = self::rows('SELECT id, reference, (reference='.$query['exact'].') AS exact_match FROM '.TB_PREF.$table
                .' WHERE reference LIKE '.$query['prefix'].' ESCAPE \'!\' ORDER BY exact_match DESC, id DESC LIMIT '.self::LIMIT);
            foreach ($rows as $row) {
                $matches[] = ['l' => $row['reference'], 'a' => $systypes_array[$type],
                    'm' => '#'.$row['id'], 'u' => $url.(int) $row['id'], 'exact' => (int) $row['exact_match']];
            }
        }
        return $matches;
    }

    /** Employees come from the HRM module when it is installed, enabled and the user may maintain employees. */
    private static function employees(string $term): array
    {
        // module_enabled() is false when the hrm/ folder is removed, so the class is then never named.
        if (!report_access_check('SA_EMPLOYEE', 'artifact')['allowed'] || !module_enabled('hrm')) {
            return [];
        }
        return \Notrinos\Hrm\HrmRecordSearch::employees($term, self::LIMIT);
    }

    /** Read every row of a bounded lookup; a failed lookup contributes no results. */
    private static function rows(string $sql): array
    {
        $result = db_query($sql);
        if (!$result) {
            return [];
        }
        $rows = [];
        while ($row = db_fetch_assoc($result)) {
            $rows[] = $row;
        }
        db_free_result($result);
        return $rows;
    }
}
