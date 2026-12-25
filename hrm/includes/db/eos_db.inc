<?php
/**********************************************************************
    Copyright (C) NotrinosERP.
    Released under the terms of the GNU General Public License, GPL,
    as published by the Free Software Foundation, either version 3
    of the License, or (at your option) any later version.
    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
    See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/

/**
 * End of Service calculation — high-level business logic.
 *
 * CRUD for eos_calculation tiers is handled by eos_rules_entity
 * via static API: ::find(), ::all(), ::create(), ::modify(), ::remove().
 */

include_once($path_to_root . '/hrm/includes/db/eos_calculation_entity.inc');

/**
 * Whether two service ranges share time. A range ends where the next one can start.
 *
 * @param float $from
 * @param float|null $to Null for a range without an end
 * @param float $other_from
 * @param float|null $other_to
 * @return bool
 */
function eos_ranges_overlap($from, $to, $other_from, $other_to) {
    return ($other_to === null || floatcmp($from, $other_to) < 0)
        && ($to === null || floatcmp($other_from, $to) < 0);
}

/**
 * Read the saved tiers in order.
 *
 * @param bool $for_update Keep them unchanged until the open transaction ends
 * @return array
 */
function get_eos_tiers($for_update=false) {
    $result = db_query("SELECT * FROM ".TB_PREF."eos_calculation ORDER BY from_years, eos_id".($for_update ? " FOR UPDATE" : ""),
        'could not get end of service tiers');
    $tiers = array();
    while ($tier = db_fetch_assoc($result)) {
        $tier['from_years'] = (float)$tier['from_years'];
        $tier['to_years'] = $tier['to_years'] === null || $tier['to_years'] === '' ? null : (float)$tier['to_years'];
        $tiers[] = $tier;
    }

    return $tiers;
}

/**
 * Name two saved tiers that share service time.
 *
 * @return string Empty when no tiers overlap
 */
function get_eos_tier_conflict() {
    $tiers = get_eos_tiers();
    foreach ($tiers as $index => $tier)
        foreach (array_slice($tiers, $index + 1) as $other)
            if (eos_ranges_overlap($tier['from_years'], $tier['to_years'], $other['from_years'], $other['to_years']))
                return sprintf(_('End of service tiers %d and %d overlap, so the same service time would be paid twice. Correct them in End of Service Tiers.'),
                    $tier['eos_id'], $other['eos_id']);

    return '';
}

/**
 * Save a tier when its range does not overlap another one.
 *
 * @param int|string $eos_id Empty for a new tier
 * @param array $data Columns of the tier
 * @return string Empty when it was saved, otherwise the reason
 */
function save_eos_tier($eos_id, $data) {
    if ((float)$data['from_years'] < 0 || ($data['to_years'] !== null && floatcmp($data['to_years'], $data['from_years']) <= 0))
        return _('To years must be greater than from years, and years cannot be negative.');

    begin_transaction();
    foreach (get_eos_tiers(true) as $tier)
        if ((int)$tier['eos_id'] !== (int)$eos_id
            && eos_ranges_overlap((float)$data['from_years'], $data['to_years'], $tier['from_years'], $tier['to_years'])) {
            cancel_transaction();
            return sprintf(_('This range overlaps tier %d. A tier can start where the one before it ends.'), $tier['eos_id']);
        }
    $saved = $eos_id != '' ? eos_calculation_entity::modify($eos_id, $data) : eos_calculation_entity::create($data);
    if (!$saved) {
        cancel_transaction();
        return _('The tier could not be saved.');
    }
    commit_transaction();

    return '';
}

/**
 * Calculate EOS amount from years of service and monthly salary.
 *
 * @param float $monthly_salary
 * @param float $years_of_service
 * @param int $is_resignation
 * @return float|false False when tiers overlap, because the same time would be paid twice
 */
function calculate_eos_amount($monthly_salary, $years_of_service, $is_resignation=0) {
    $monthly_salary = (float)$monthly_salary;
    $years_of_service = max((float)$years_of_service, 0);
    if (floatcmp($monthly_salary, 0) <= 0 || floatcmp($years_of_service, 0) <= 0)
        return 0.0;

    if (get_eos_tier_conflict() !== '')
        return false;

    $rate_field = (int)$is_resignation ? 'resignation_rate' : 'termination_rate';
    $tiers = eos_calculation_entity::all_db_resource(null, array('from_years', 'eos_id'));

    $amount = 0.0;
    while ($tier = db_fetch_assoc($tiers)) {
        $from = (float)$tier['from_years'];
        $to = ($tier['to_years'] === null || $tier['to_years'] === '') ? null : (float)$tier['to_years'];
        if (floatcmp($years_of_service, $from) < 0)
            continue;

        $segment_years = 0.0;
        if ($to === null)
            $segment_years = max($years_of_service - $from, 0);
        else
            $segment_years = max(min($years_of_service, $to) - $from, 0);

        if (floatcmp($segment_years, 0) <= 0)
            continue;

        $rate = (float)$tier[$rate_field] / 100;
        $amount += ($monthly_salary * $segment_years * $rate);
    }

    return round2($amount, user_price_dec());
}

