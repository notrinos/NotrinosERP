<?php

namespace Notrinos\Inventory;

/** Which compliance rules a company uses: the main switch and the switch of each rule. */
final class ComplianceRules
{
    public const MAIN_SWITCH = 'regulatory_compliance_enabled';

    /** Switch of each rule that records or checks something. */
    private const SWITCHES = array('dscsa' => 'dscsa_enabled', 'fsma204' => 'fsma204_enabled', 'udi' => 'udi_enabled');

    /**
     * Whether a rule records and checks new goods. It needs its own switch and the main switch.
     *
     * Corrections of goods that were recorded before do not ask this.
     *
     * @param string $framework dscsa, fsma204 or udi
     * @return bool
     */
    public static function apply($framework): bool
    {
        return isset(self::SWITCHES[$framework]) && get_company_pref(self::MAIN_SWITCH) && get_company_pref(self::SWITCHES[$framework]);
    }

    /**
     * Tabs of the compliance page that hold records. They stay visible while the main switch is off.
     *
     * @return array Tab name => true
     */
    public static function tabsWithRecords(): array
    {
        $tabs = array();
        foreach (array('profiles' => 'regulatory_profiles', 'dscsa' => 'dscsa_transactions', 'fsma' => 'fsma_tracking_events', 'udi' => 'udi_registrations') as $tab => $table)
            if (db_num_rows(db_query("SELECT id FROM ".TB_PREF.$table." LIMIT 1", 'could not look for compliance records')))
                $tabs[$tab] = true;

        return $tabs;
    }

    /**
     * Explain when a rule is switched on but the main switch keeps it from working.
     *
     * @param array $preferences Values by switch name
     * @return string Text for the user, or ''
     */
    public static function sleepingNote(array $preferences): string
    {
        if (!empty($preferences[self::MAIN_SWITCH]))
            return '';
        $names = array('dscsa' => _('DSCSA'), 'fsma204' => _('FSMA 204'), 'udi' => _('UDI'));
        foreach (self::SWITCHES as $framework => $switch)
            if (empty($preferences[$switch]))
                unset($names[$framework]);

        return $names ? sprintf(_('Enable Regulatory Compliance Module is off. Nothing is recorded or checked for: %s.'), implode(', ', $names)) : '';
    }
}
