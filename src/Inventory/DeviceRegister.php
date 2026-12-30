<?php

namespace Notrinos\Inventory;

/** Medical devices under the UDI rule: missing registrations, labels and the search by a scanned code. */
final class DeviceRegister
{
    /** Units and lots that one search shows at most. */
    public const LIMIT = 50;

    /**
     * Whether an item needs a registration and has none.
     *
     * @param string $stock_id Item code
     * @return bool
     */
    public static function isMissing($stock_id): bool
    {
        self::load();

        return ComplianceRules::apply(REG_UDI) && is_item_regulated($stock_id, REG_UDI)
            && !self::rows("SELECT id FROM ".TB_PREF."udi_registrations WHERE stock_id=".db_escape($stock_id)." LIMIT 1");
    }

    /**
     * Table row that warns about a device without registration. The delivery can still be saved.
     *
     * @param string $stock_id Item code
     * @param int    $columns  Columns of the document's table
     * @return string
     */
    public static function row($stock_id, $columns): string
    {
        return self::isMissing($stock_id) ? "<tr><td colspan='".(int)$columns."' style='padding:4px 8px 8px 24px; border-left:3px solid #e6a23c; background:#fdf6ec;'>"
            .sprintf(_('%s is not registered as a medical device (UDI). You can still deliver it. Add the registration under Regulatory Compliance.'),
                htmlspecialchars($stock_id, ENT_QUOTES, 'UTF-8', false)).'</td></tr>' : '';
    }

    /** Items with a registration, as item code => name. */
    public static function items(): array
    {
        return array_column(self::rows("SELECT i.stock_id, CONCAT(i.stock_id, ' - ', i.description) AS name FROM ".TB_PREF."stock_master i
            WHERE EXISTS (SELECT 1 FROM ".TB_PREF."udi_registrations u WHERE u.stock_id=i.stock_id) ORDER BY i.stock_id"), 'name', 'stock_id');
    }

    /**
     * Units in stock, or lots of an item without serial numbers, that can get a label.
     *
     * @param string $stock_id Item code
     * @param string $search   Part of the serial or lot number, or ''
     * @return array kind, id, serial_no, batch_no and expiry
     */
    public static function units($stock_id, $search = ''): array
    {
        $item = db_escape($stock_id);
        $part = db_escape(trim((string)$search));

        return self::rows("SELECT 'serial' AS kind, s.id, s.serial_no, b.batch_no, COALESCE(s.expiry_date, b.expiry_date) AS expiry
                FROM ".TB_PREF."serial_numbers s LEFT JOIN ".TB_PREF."stock_batches b ON b.id=s.batch_id
                WHERE s.stock_id=".$item." AND s.status='available' AND s.inactive=0 AND (LOCATE(".$part.", s.serial_no)>0 OR LOCATE(".$part.", COALESCE(b.batch_no, ''))>0)
            UNION ALL SELECT 'batch', b.id, '', b.batch_no, b.expiry_date FROM ".TB_PREF."stock_batches b JOIN ".TB_PREF."stock_master i ON i.stock_id=b.stock_id
                WHERE b.stock_id=".$item." AND i.track_by='batch' AND b.status='active' AND b.inactive=0 AND LOCATE(".$part.", b.batch_no)>0
            ORDER BY id DESC LIMIT ".self::LIMIT);
    }

    /**
     * Data of the UDI label of one serial number or lot.
     *
     * @param string $kind serial or batch
     * @param int    $id   Record id
     * @return array code, title and subtitle, or error with the reason
     */
    public static function label($kind, $id): array
    {
        self::load();
        $unit = self::rows($kind === 'serial'
            ? "SELECT s.stock_id, s.id AS serial_id, s.serial_no, s.batch_id, b.batch_no, COALESCE(s.manufacturing_date, b.manufacturing_date) AS made,
                COALESCE(s.expiry_date, b.expiry_date) AS expiry FROM ".TB_PREF."serial_numbers s LEFT JOIN ".TB_PREF."stock_batches b ON b.id=s.batch_id WHERE s.id=".(int)$id
            : "SELECT stock_id, NULL AS serial_id, '' AS serial_no, id AS batch_id, batch_no, manufacturing_date AS made, expiry_date AS expiry
                FROM ".TB_PREF."stock_batches WHERE id=".(int)$id);
        if (!$unit)
            return array('error' => _('The serial number or lot was not found.'));
        $unit = $unit[0];
        // A registration for this very unit or lot comes before the general one of the item.
        $device = self::rows("SELECT u.*, i.description AS item_name FROM ".TB_PREF."udi_registrations u LEFT JOIN ".TB_PREF."stock_master i ON i.stock_id=u.stock_id
            WHERE u.stock_id=".db_escape($unit['stock_id'])." AND (u.serial_id IS NULL OR u.serial_id=0 OR u.serial_id=".(int)$unit['serial_id'].")
            AND (u.batch_id IS NULL OR u.batch_id=0 OR u.batch_id=".(int)$unit['batch_id'].") ORDER BY u.serial_id DESC, u.batch_id DESC, u.id DESC LIMIT 1");
        if (!$device)
            return array('error' => sprintf(_('Item %s has no UDI registration.'), $unit['stock_id']));
        $device = $device[0];
        if ($device['issuing_agency'] !== 'GS1')
            return array('error' => sprintf(_('The label of item %s cannot be printed here. Only GS1 device identifiers have a label, not those of %s.'), $unit['stock_id'], $device['issuing_agency']));
        if (!preg_match('/^\d{8}$|^\d{12,14}$/', $device['udi_di']) || !validate_gtin_check_digit($device['udi_di']))
            return array('error' => sprintf(_('The Device Identifier %s of item %s is not a valid GS1 number. Correct the registration first.'), $device['udi_di'], $unit['stock_id']));
        foreach (array($unit['serial_no'], $unit['batch_no']) as $number)
            if (!preg_match('/^[A-Za-z0-9!"%&\'*+,\-.\/:;<=>?_]{0,20}$/', html_entity_decode((string)$number, ENT_QUOTES, 'UTF-8')))
                return array('error' => sprintf(_('"%s" cannot be part of a GS1 label. It needs at most 20 letters, digits or signs, without spaces and brackets.'), $number));

        $text = array(_('UDI-DI').': '.$device['udi_di']);
        foreach (array('LOT' => $unit['batch_no'], 'SN' => $unit['serial_no'], 'MFG' => self::day($unit['made']), 'EXP' => self::day($unit['expiry'])) as $mark => $value)
            if ((string)$value !== '')
                $text[] = $mark.': '.$value;
        if ($device['device_sterile'])
            $text[] = _('Sterile');
        if ($device['single_use'])
            $text[] = _('Single Use');
        if ($device['rx_only'])
            $text[] = _('Rx only');

        // Values of variable length come last, so a scanner without separators still gives readable text.
        $identifier = generate_udi_barcode($device['udi_di'], 'GS1', null, null, self::sqlDay($unit['made']), self::sqlDay($unit['expiry']));
        if ($identifier === false)
            return array('error' => _('Check the device identifier and production dates.'));
        return array('code' => $identifier.generate_udi_pi(null, $unit['batch_no']).generate_udi_pi($unit['serial_no']),
            'title' => $device['brand_name'] !== '' && $device['brand_name'] !== null ? $device['brand_name'] : $device['item_name'], 'subtitle' => implode(' | ', $text));
    }

    /**
     * Find a device by a scanned UDI, a device identifier, a serial number or a lot number.
     *
     * @param string $code Scanned or typed text
     * @return array devices, serials and lots with their receipt and customer, and more when there are further units
     */
    public static function find($code): array
    {
        self::load();
        $code = trim((string)$code);
        $found = array('devices' => array(), 'serials' => array(), 'lots' => array(), 'more' => false);
        if ($code === '')
            return $found;
        $gs1 = preg_match('/^(\(01\)|\][A-Za-z]\d|\x1d|01\d{14})/', $code) ? parse_gs1_barcode($code) : array();
        $serial = $gs1['21'] ?? '';
        $lot = $gs1['10'] ?? '';
        if (!empty($gs1['01'])) {
            $numbers = array();
            foreach (array(14, 13, 12, 8) as $length)
                if (trim(substr($gs1['01'], 0, 14 - $length), '0') === '')
                    $numbers[] = db_escape(substr($gs1['01'], 14 - $length));
            $list = implode(',', $numbers);
            $where = "(u.udi_di IN (".$list.") OR u.gtin IN (".$list."))";
        } else
            $where = "(u.udi_di=".db_escape($code)." OR u.gtin=".db_escape($code)." OR (CHAR_LENGTH(u.udi_di)>=6 AND u.issuing_agency<>'GS1'
                AND LOCATE(u.udi_di, ".db_escape(ltrim($code, '+=')).")=1))";
        $found['devices'] = self::rows("SELECT u.*, i.description AS item_name FROM ".TB_PREF."udi_registrations u LEFT JOIN ".TB_PREF."stock_master i ON i.stock_id=u.stock_id
            WHERE ".$where." ORDER BY u.id LIMIT ".self::LIMIT);

        if ($found['devices']) {
            $items = " IN (".implode(',', array_map('db_escape', array_unique(array_column($found['devices'], 'stock_id')))).")";
            $serials = $serial !== '' ? " AND s.serial_no=".db_escape($serial) : ($lot !== '' ? " AND b.batch_no=".db_escape($lot) : '');
            // Many scanners leave out the separator between the lot and the serial number.
            if ($lot !== '' && $serial === '' && strpos($code, '(') === false) {
                $both = "CONCAT('10', b.batch_no, '21', s.serial_no)";
                $serials = " AND (b.batch_no=".db_escape($lot)." OR RIGHT(".db_escape($code).", CHAR_LENGTH(".$both."))=".$both.")";
            }
            $lots = $lot !== '' ? " AND b.batch_no=".db_escape($lot) : '';
        } else { // The number of a unit or lot, for items that are devices.
            $items = " IN (SELECT stock_id FROM ".TB_PREF."udi_registrations)";
            $serials = " AND s.serial_no=".db_escape($code);
            $lots = " AND b.batch_no=".db_escape($code);
        }
        $found['serials'] = self::rows("SELECT s.stock_id, s.serial_no, b.batch_no, COALESCE(s.expiry_date, b.expiry_date) AS expiry_date, s.status, s.grn_id, s.delivery_id, 1 AS quantity, d.name AS customer_name, COALESCE(sup.supp_name, own.supp_name) AS supplier_name, g.delivery_date AS received
            FROM ".TB_PREF."serial_numbers s LEFT JOIN ".TB_PREF."stock_batches b ON b.id=s.batch_id LEFT JOIN ".TB_PREF."debtors_master d ON d.debtor_no=s.customer_id
            LEFT JOIN ".TB_PREF."grn_batch g ON g.id=s.grn_id LEFT JOIN ".TB_PREF."suppliers sup ON sup.supplier_id=g.supplier_id
            LEFT JOIN ".TB_PREF."suppliers own ON own.supplier_id=s.supplier_id
            WHERE s.stock_id".$items.$serials." ORDER BY s.id DESC LIMIT ".(self::LIMIT + 1));
        // A unit tells everything about itself. Lots are shown for items without serial numbers.
        if ($serial === '')
            foreach (self::rows("SELECT b.*, (SELECT SUM(m.quantity) FROM ".TB_PREF."batch_movements m WHERE m.batch_id=b.id) AS in_stock FROM ".TB_PREF."stock_batches b
                JOIN ".TB_PREF."stock_master i ON i.stock_id=b.stock_id WHERE i.track_by='batch' AND b.stock_id".$items.$lots." ORDER BY b.id DESC LIMIT ".(self::LIMIT + 1)) as $row)
                $found['lots'][] = $row + array('receipts' => self::receiptsOfLot($row['id']), 'customers' => self::customersOfLot($row['id']));
        foreach (array('serials', 'lots') as $kind)
            if (count($found[$kind]) > self::LIMIT) {
                array_pop($found[$kind]);
                $found['more'] = true;
            }

        return $found;
    }

    /**
     * One line per customer of each lot, and one for what is not with a customer.
     *
     * @param array $lots Lots as find() returns them
     * @return array Lines with the same fields as the units
     */
    public static function linesOfLots(array $lots): array
    {
        $lines = array();
        foreach ($lots as $lot) {
            $receipt = $lot['receipts'] ? $lot['receipts'][0] : array('grn_id' => $lot['grn_id'], 'received' => null, 'supplier_name' => null);
            $holders = $lot['customers'];
            if (!$holders || $lot['in_stock'] > 0.000001)
                $holders[] = array('customer_name' => null, 'quantity' => max(0, (float)$lot['in_stock']), 'delivery_id' => null);
            foreach ($holders as $holder)
                $lines[] = $holder + $receipt + array('stock_id' => $lot['stock_id'], 'serial_no' => '', 'batch_no' => $lot['batch_no'],
                    'expiry_date' => $lot['expiry_date'], 'status' => $lot['status']);
        }

        return $lines;
    }

    /** Receipts that brought in a lot and were not voided. */
    private static function receiptsOfLot($batch_id): array
    {
        return self::rows("SELECT g.id AS grn_id, g.delivery_date AS received, s.supp_name AS supplier_name, SUM(m.quantity) AS quantity
            FROM ".TB_PREF."batch_movements m JOIN ".TB_PREF."grn_batch g ON g.id=m.trans_no LEFT JOIN ".TB_PREF."suppliers s ON s.supplier_id=g.supplier_id
            WHERE m.batch_id=".(int)$batch_id." AND m.trans_type=".ST_SUPPRECEIVE." GROUP BY g.id, g.delivery_date, s.supp_name
            HAVING SUM(m.quantity)>0.000001 ORDER BY g.id");
    }

    /** Customers who got a lot, less what they gave back on a credit note, with their last delivery. */
    private static function customersOfLot($batch_id): array
    {
        return self::rows("SELECT t.debtor_no, d.name AS customer_name, -SUM(m.quantity) AS quantity, MAX(CASE WHEN t.type=".ST_CUSTDELIVERY." THEN t.trans_no END) AS delivery_id
            FROM ".TB_PREF."batch_movements m JOIN ".TB_PREF."debtor_trans t ON t.type=m.trans_type AND t.trans_no=m.trans_no JOIN ".TB_PREF."debtors_master d ON d.debtor_no=t.debtor_no
            WHERE m.batch_id=".(int)$batch_id." AND m.trans_type IN (".ST_CUSTDELIVERY.",".ST_CUSTCREDIT.") GROUP BY t.debtor_no, d.name
            HAVING -SUM(m.quantity)>0.000001 ORDER BY d.name");
    }

    /** Date for a label, or '' when there is none. */
    private static function day($date): string
    {
        return self::sqlDay($date) === null ? '' : sql2date($date);
    }

    /** Stored date, or null for the empty dates of older records. */
    private static function sqlDay($date)
    {
        return $date && $date !== '0000-00-00' ? $date : null;
    }

    /** All rows of a query. */
    private static function rows($sql): array
    {
        $rows = array();
        $result = db_query($sql, 'could not read the device register');
        while ($row = db_fetch_assoc($result))
            $rows[] = $row;

        return $rows;
    }

    /** Load the readers of the rules, registrations and GS1 codes. */
    private static function load(): void
    {
        $inventory = dirname(__DIR__, 2).'/inventory/includes/';
        foreach (array('db/regulatory_compliance_db', 'gs1_standards', 'regulatory_udi') as $file)
            include_once $inventory.$file.'.inc';
    }
}
