<?php

namespace Notrinos\Inventory;

/** Printed serial and lot numbers that a user typed, checked against the item they belong to. */
final class TrackedNumbers
{
    /**
     * Find the serial number and lot of an item by their printed numbers.
     *
     * @param string $stock_id  Item code
     * @param string $serial_no Printed serial number, or ''
     * @param string $batch_no  Printed lot number, or ''
     * @return array serial and batch rows, null when none was given, and error with the reason to refuse or ''
     */
    public static function find($stock_id, $serial_no, $batch_no): array
    {
        $serial_no = trim((string)$serial_no);
        $batch_no = trim((string)$batch_no);
        $found = array('serial' => null, 'batch' => null, 'error' => '');
        if ($serial_no !== '') {
            $found['serial'] = db_fetch(db_query("SELECT * FROM ".TB_PREF."serial_numbers WHERE stock_id=".db_escape($stock_id)
                ." AND serial_no=".db_escape($serial_no), 'could not find serial number')) ?: null;
            if (!$found['serial'])
                $found['error'] = sprintf(_('Item %s has no serial number %s.'), $stock_id, $serial_no);
        }
        if ($found['error'] === '' && $batch_no !== '') {
            $found['batch'] = db_fetch(db_query("SELECT * FROM ".TB_PREF."stock_batches WHERE stock_id=".db_escape($stock_id)
                ." AND batch_no=".db_escape($batch_no), 'could not find lot number')) ?: null;
            if (!$found['batch'])
                $found['error'] = sprintf(_('Item %s has no lot number %s.'), $stock_id, $batch_no);
            elseif ($found['serial'] && (int)$found['serial']['batch_id'] !== (int)$found['batch']['id'])
                $found['error'] = sprintf(_('Serial number %s does not belong to lot %s.'), $serial_no, $batch_no);
        } elseif ($found['serial'] && $found['serial']['batch_id'])
            $found['batch'] = db_fetch(db_query("SELECT * FROM ".TB_PREF."stock_batches WHERE id=".(int)$found['serial']['batch_id'],
                'could not find the lot of the serial number')) ?: null;
        return $found;
    }

    /**
     * Read the printed number of a stored link.
     *
     * @param string   $table serial_numbers or stock_batches
     * @param int|null $id    Record id
     * @return string Printed number, or ''
     */
    public static function printed($table, $id): string
    {
        if (!(int)$id)
            return '';
        $field = $table === 'serial_numbers' ? 'serial_no' : 'batch_no';
        $row = db_fetch(db_query("SELECT ".$field." FROM ".TB_PREF.($field === 'serial_no' ? 'serial_numbers' : 'stock_batches')
            ." WHERE id=".(int)$id, 'could not read tracked number'));
        return $row ? (string)$row[$field] : '';
    }
}
