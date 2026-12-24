<?php

namespace Notrinos\Inventory;

/** Readings that a user enters on the Quality Inspections page. */
final class InspectionReadings
{
    /**
     * Save the entered readings of a pending inspection.
     *
     * @param array $insp Inspection
     * @return int|false Number of readings saved, or false after a message when one was refused
     */
    public static function saveEntered($insp)
    {
        $saved = 0;
        $refused = false;
        $may_override = can_override_inspection_result();
        $stored = array();
        $readings = get_inspection_readings($insp['inspection_id']);
        while ($row = db_fetch($readings))
            $stored[$row['parameter_id']] = $row;
        $params = get_quality_parameters_for_item($insp['stock_id']);
        while ($param = db_fetch($params)) {
            $reading_val = trim((string)get_post('reading_' . $param['parameter_id'], ''));
            if ($reading_val === '')
                continue;

            $result = evaluate_inspection_reading($param, $reading_val);
            $override = get_post('override_' . $param['parameter_id'], '');
            $notes = trim((string)get_post('reading_notes_' . $param['parameter_id'], ''));
            $error = '';
            if ($result === false)
                $error = sprintf(_('Enter a number for %s.'), $param['name']);
            elseif (!$may_override && is_overridden_inspection_reading($param, $stored[$param['parameter_id']] ?? false))
                $error = sprintf(_('The result of %s was set by hand. Changing it needs the right to override quality inspection results.'), $param['name']);
            elseif (($override === 'pass' || $override === 'fail') && $override !== $result) {
                $result = $override;
                if (!$may_override)
                    $error = sprintf(_('The result of %s differs from its range. This needs the right to override quality inspection results.'), $param['name']);
                elseif ($notes === '')
                    $error = sprintf(_('The result of %s differs from its range. Enter the reason in the notes.'), $param['name']);
            }
            if ($error === '' && !record_inspection_reading($insp['inspection_id'], $param['parameter_id'], $reading_val, $result, $notes !== '' ? $notes : null))
                $error = _('Could not save the reading. Check that the inspection is still pending.');
            if ($error !== '') {
                display_error($error);
                $refused = true;
            } else
                $saved++;
        }
        return $refused ? false : $saved;
    }
}
