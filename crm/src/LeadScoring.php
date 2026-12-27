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
namespace Notrinos\Crm;

/**
 * Score of an open lead from 0 to 100, for the setting Enable Lead Scoring.
 *
 * Source, country and tags count how many finished leads with the same value were won or converted. E-mail and phone
 * count how well the lead can be reached. The score is the weighted average of the active factors. It is calculated
 * when a page shows it. It is not saved and does not change the probability, so forecasts stay the same.
 */
final class LeadScoring
{
    /** Score of a value without any finished lead. */
    const UNKNOWN = 50;

    /** Domains of private mailboxes. */
    const PRIVATE_MAIL = array('gmail.com', 'googlemail.com', 'yahoo.com', 'hotmail.com', 'outlook.com', 'live.com', 'msn.com',
        'icloud.com', 'me.com', 'aol.com', 'gmx.com', 'gmx.de', 'mail.com', 'proton.me', 'protonmail.com', 'yandex.com', 'qq.com');

    /** @var array Weight of each active factor */
    private $weights = array();

    /** @var array Score of each known value of source, country and tags */
    private $rates = array('source' => array(), 'country' => array(), 'tags' => array());

    /** @var array Tag ids of each lead */
    private $lead_tags = array();

    /**
     * Whether leads get a score.
     *
     * @return bool
     */
    public static function enabled()
    {
        return (bool)get_crm_setting('enable_lead_scoring', '0');
    }

    /**
     * Names of the factors.
     *
     * @return array
     */
    public static function factorNames()
    {
        return array('source' => _('Lead Source'), 'country' => _('Country'), 'email_quality' => _('Email'),
            'phone_quality' => _('Phone'), 'tags' => _('Tags'));
    }

    /**
     * Read the active factors and the results of the finished leads once, for any number of leads.
     */
    public function __construct()
    {
        $known = self::factorNames();
        $result = db_query("SELECT variable_name, weight FROM " . TB_PREF . "crm_scoring_config WHERE active = 1 AND weight > 0", "Could not get scoring factors");
        while ($row = db_fetch($result))
            if (isset($known[$row['variable_name']]))
                $this->weights[$row['variable_name']] = (float)$row['weight'];

        $won = "SUM(CASE WHEN l.lead_status IN ('won', 'converted') THEN 1 ELSE 0 END) AS won, COUNT(*) AS finished";
        $where = " WHERE l.lead_status IN ('won', 'converted', 'lost')";
        $start = get_crm_setting('scoring_start_date', '');
        if ($start)
            $where .= " AND l.date_created >= " . db_escape($start);
        if (isset($this->weights['source']))
            $this->readRates('source', "SELECT l.lead_source_id AS value, " . $won . " FROM " . TB_PREF . "crm_leads l" . $where
                . " AND l.lead_source_id > 0 GROUP BY l.lead_source_id");
        if (isset($this->weights['country']))
            $this->readRates('country', "SELECT LOWER(TRIM(l.country)) AS value, " . $won . " FROM " . TB_PREF . "crm_leads l" . $where
                . " AND TRIM(l.country) <> '' GROUP BY LOWER(TRIM(l.country))");
        if (isset($this->weights['tags'])) {
            $tagged = " INNER JOIN " . TB_PREF . "tag_associations ta ON ta.record_id = CONCAT('lead:', l.id)";
            $this->readRates('tags', "SELECT ta.tag_id AS value, " . $won . " FROM " . TB_PREF . "crm_leads l" . $tagged . $where . " GROUP BY ta.tag_id");
            $result = db_query("SELECT l.id, ta.tag_id FROM " . TB_PREF . "crm_leads l" . $tagged, "Could not get lead tags");
            while ($row = db_fetch($result))
                $this->lead_tags[$row['id']][] = $row['tag_id'];
        }
    }

    /**
     * Score one lead.
     *
     * @param array $lead Row of crm_leads
     * @return array|null score, and parts with the score of each factor; null for a finished lead or without factors
     */
    public function score($lead)
    {
        if (!$this->weights || in_array($lead['lead_status'], array(CRM_LEAD_WON, CRM_LEAD_CONVERTED, CRM_LEAD_LOST), true))
            return null;
        $parts = array();
        $sum = 0;
        foreach ($this->weights as $factor => $weight) {
            $parts[$factor] = $this->factorScore($factor, $lead);
            $sum += $weight * $parts[$factor];
        }

        return array('score' => (int)round($sum / array_sum($this->weights)), 'parts' => $parts);
    }

    /**
     * Score of one factor.
     *
     * @param string $factor
     * @param array  $lead
     * @return int 0 to 100
     */
    private function factorScore($factor, $lead)
    {
        if ($factor === 'email_quality') {
            if (!preg_match('/^[^@\s]+@([^@\s]+\.[^@\s]+)$/', trim((string)$lead['email']), $match))
                return 0;
            return in_array(strtolower($match[1]), self::PRIVATE_MAIL, true) ? 50 : 100;
        }
        if ($factor === 'phone_quality') {
            $digits = max(strlen(preg_replace('/\D/', '', (string)$lead['phone'])), strlen(preg_replace('/\D/', '', (string)$lead['mobile'])));
            return $digits >= 7 ? 100 : 0;
        }
        if ($factor === 'tags')
            $values = isset($this->lead_tags[$lead['id']]) ? $this->lead_tags[$lead['id']] : array();
        else
            $values = array($factor === 'source' ? (int)$lead['lead_source_id'] : mb_strtolower(trim((string)$lead['country']), 'UTF-8'));
        $rates = array();
        foreach ($values as $value)
            if (isset($this->rates[$factor][$value]))
                $rates[] = $this->rates[$factor][$value];

        return $rates ? (int)round(array_sum($rates) / count($rates)) : self::UNKNOWN;
    }

    /**
     * Keep the share of won leads of each value. One imaginary won and one lost lead keep few results from deciding alone.
     *
     * @param string $factor
     * @param string $sql Rows with value, won and finished
     * @return void
     */
    private function readRates($factor, $sql)
    {
        $result = db_query($sql, "Could not get the results of finished leads");
        while ($row = db_fetch($result))
            $this->rates[$factor][$row['value']] = 100 * ($row['won'] + 1) / ($row['finished'] + 2);
    }
}
