<?php

namespace Notrinos\Inventory;

/** Resolve the current printable page of serial numbers or batches. */
final class LabelSelection
{
    /** Use the same eligible page of labels for display and print authorization. */
    public static function candidates($source)
    {
        if ($source === 'serial')
            return get_serial_numbers(get_post('serial_filter_item', ''), 'available', '', '', false, '', '', 50);
        return get_stock_batches(get_post('batch_filter_item', ''), 'active', '', false, '', 0, 50);
    }
}
