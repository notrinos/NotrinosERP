<?php

namespace Notrinos\Manufacturing;

use DateTimeImmutable;
use DomainException;

/** Lot-for-lot material requirements and rough-cut work centre loading. */
final class MaterialPlan
{
    private const TOLERANCE = 0.00000001;

    /** Plan each item after its parents so all demand for a shared component is netted together. */
    public static function calculate(
        string $today,
        string $horizon,
        array $items,
        array $bom,
        array $stock,
        array $orders,
        array $capacity
    ): array {
        $demand = [];
        $supply = [];
        $load = [];
        $warnings = [];
        foreach ($orders as $order) {
            $date = max($today, $order['date']);
            if ($date > $horizon || !isset($items[$order['item']])) {
                continue;
            }
            if ($order['kind'] === 'demand') {
                self::addQuantity($demand, $order['item'], $order['location'], $date, $order['quantity']);
            } else {
                self::addQuantity($supply, $order['item'], $order['location'], $date, $order['quantity']);
            }
            if ($order['kind'] === 'work') {
                $item = $items[$order['item']];
                if ($item['routing'] === []) {
                    $warnings[$order['item']] = true;
                }
                self::addLoad($load, $item['routing'], self::releaseDate($date, $item['lead'], $today),
                    $order['quantity'], $order['setup']);
            }
        }

        $visited = [];
        $order = [];
        foreach (array_keys($demand) as $itemCode) {
            self::visit($itemCode, $items, $bom, $visited, $order);
        }
        $suggestions = [];
        foreach (array_reverse($order) as $code) {
            $item = $items[$code];
            foreach ($demand[$code] ?? [] as $location => $requirements) {
                $receipts = $supply[$code][$location] ?? [];
                $dates = array_keys($requirements + $receipts);
                sort($dates, SORT_STRING);
                $balance = $stock[$code][$location] ?? 0.0;
                foreach ($dates as $date) {
                    $gross = $requirements[$date] ?? 0.0;
                    $balance += ($receipts[$date] ?? 0.0) - $gross;
                    if ($gross <= 0 || $balance >= -self::TOLERANCE) {
                        continue;
                    }
                    $quantity = -$balance;
                    $release = self::releaseDate($date, $item['lead'], $today);
                    $manufacture = $item['type'] === 'M';
                    $action = $item['inactive'] || ($manufacture && empty($bom[$code])) ? 'review'
                        : ($manufacture ? 'make' : 'buy');
                    $suggestions[] = compact('code', 'location', 'date', 'release', 'quantity', 'action');
                    $balance = 0.0;
                    if ($action !== 'make') {
                        continue;
                    }
                    if ($item['routing'] === []) {
                        $warnings[$code] = true;
                    }
                    self::addLoad($load, $item['routing'], $release, $quantity, true);
                    foreach ($bom[$code] as $component) {
                        if (isset($items[$component['item']])) {
                            self::addQuantity($demand, $component['item'], $component['location'], $release,
                                $quantity * $component['quantity']);
                        }
                    }
                }
            }
        }
        usort($suggestions, static fn ($left, $right) => [$left['date'], $left['location'], $left['code']]
            <=> [$right['date'], $right['location'], $right['code']]);

        ksort($load, SORT_STRING);
        $centreLoad = [];
        foreach ($load as $week => $centres) {
            $days = self::weekdays(max($week, $today), min($horizon, (new DateTimeImmutable($week))->modify('+6 days')->format('Y-m-d')));
            foreach ($centres as $centre => $minutes) {
                $available = isset($capacity[$centre]) ? $days * $capacity[$centre] : null;
                $centreLoad[] = compact('week', 'centre', 'minutes', 'available');
            }
        }
        return ['suggestions' => $suggestions, 'load' => $centreLoad, 'unrouted' => array_keys($warnings)];
    }

    /** Visit the manufacture dependency graph and reject cycles before returning a plan. */
    private static function visit(int|string $code, array $items, array $bom, array &$visited, array &$order): void
    {
        if (($visited[$code] ?? 0) === 1) {
            throw new DomainException('The bill of materials contains a circular dependency.');
        }
        if (($visited[$code] ?? 0) === 2) {
            return;
        }
        $visited[$code] = 1;
        if ($items[$code]['type'] === 'M' && !$items[$code]['inactive']) {
            foreach ($bom[$code] ?? [] as $component) {
                if (isset($items[$component['item']])) {
                    self::visit($component['item'], $items, $bom, $visited, $order);
                }
            }
        }
        $visited[$code] = 2;
        $order[] = $code;
    }

    /** Add a dated demand or receipt without losing another order in the same bucket. */
    private static function addQuantity(array &$buckets, int|string $code, string $location, string $date, float $quantity): void
    {
        $buckets[$code][$location][$date] = ($buckets[$code][$location][$date] ?? 0.0) + $quantity;
    }

    /** Pull a release forward by its lead time, with overdue releases due today. */
    private static function releaseDate(string $due, int $lead, string $today): string
    {
        return max($today, (new DateTimeImmutable($due))->modify('-'.$lead.' days')->format('Y-m-d'));
    }

    /** Bucket route setup and per-unit run time by work centre and release week. */
    private static function addLoad(array &$load, array $routing, string $release, float $quantity, bool $setup): void
    {
        $week = (new DateTimeImmutable($release))->modify('monday this week')->format('Y-m-d');
        foreach ($routing as $operation) {
            $centre = $operation['centre'];
            $minutes = ($setup ? $operation['setup'] : 0) + $quantity * $operation['run'];
            $load[$week][$centre] = ($load[$week][$centre] ?? 0.0) + $minutes;
        }
    }

    /** Count working days within the part of the week the plan covers. */
    private static function weekdays(string $from, string $through): int
    {
        $days = 0;
        for ($date = new DateTimeImmutable($from); $date->format('Y-m-d') <= $through; $date = $date->modify('+1 day')) {
            $days += (int) $date->format('N') <= 5 ? 1 : 0;
        }
        return $days;
    }
}
