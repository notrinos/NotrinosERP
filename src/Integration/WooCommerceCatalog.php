<?php

namespace Notrinos\Integration;

use RuntimeException;

/** One-way synchronization of selected product names and prices via both services' native APIs. */
final class WooCommerceCatalog
{
    private const SOURCE_FIELD = '_notrinos_catalog_source';

    /** Validate connection settings before using either credential. */
    public function __construct(
        private string $erpUrl,
        private string $erpToken,
        private string $storeUrl,
        private string $storeKey,
        private string $storeSecret,
        private string $source,
        private string $priceList,
        private string $currency
    ) {
        $this->erpUrl = self::endpoint($erpUrl).'/api/v1';
        $this->storeUrl = self::endpoint($storeUrl).'/wp-json/wc/v3';
        if (!preg_match('/\A[a-f0-9]{64}\z/D', $erpToken)
            || !preg_match('/\Ack_[a-f0-9]{40}\z/D', $storeKey)
            || !preg_match('/\Acs_[a-f0-9]{40}\z/D', $storeSecret)
            || !preg_match('/\A[A-Za-z0-9_-]{1,60}\z/D', $source)
            || !preg_match('/\A[1-9][0-9]{0,8}\z/D', $priceList)
            || !preg_match('/\A[A-Z]{3}\z/D', $currency)) {
            throw new RuntimeException('Invalid WooCommerce connector configuration.');
        }
    }

    /** Prepare every product before writing. A rerun reconciles any partially applied batch by SKU. */
    public function sync(mixed $skus, bool $apply): array
    {
        if (!is_array($skus) || !array_is_list($skus) || !$skus || count($skus) > 100) {
            throw new RuntimeException('Select 1 to 100 SKUs as a JSON array.');
        }
        $selected = [];
        foreach ($skus as $sku) {
            if (!is_string($sku) || !preg_match('/\A[^\s,\x00-\x1f\x7f]{1,20}\z/uD', $sku)
                || isset($selected[$sku])) {
                throw new RuntimeException('The SKU list has an invalid or repeated value.');
            }
            $selected[$sku] = true;
        }
        $products = $this->catalog($selected);
        $currency = $this->store('GET', '/settings/general/woocommerce_currency');
        if (($currency['value'] ?? null) !== $this->currency) {
            throw new RuntimeException('The WooCommerce currency differs from the ERP price-list currency.');
        }
        $counts = ['create' => 0, 'update' => 0, 'current' => 0];
        $changes = [];
        foreach ($skus as $sku) {
            $product = $products[$sku];
            $found = $this->store('GET', '/products?'.http_build_query(['sku' => $sku, 'per_page' => 2]));
            if (!array_is_list($found) || count($found) > 1) {
                throw new RuntimeException('WooCommerce returned an ambiguous SKU.');
            }
            if ($found === []) {
                ++$counts['create'];
                $changes[] = ['POST', '/products', $product + [
                    'sku' => $sku, 'type' => 'simple', 'status' => 'draft',
                    'meta_data' => [['key' => self::SOURCE_FIELD, 'value' => $this->source]],
                ]];
                continue;
            }
            $existing = $found[0];
            $id = $existing['id'] ?? null;
            if (!is_int($id) || $id < 1 || ($existing['sku'] ?? null) !== $sku
                || ($existing['type'] ?? null) !== 'simple' || !$this->owns($existing)) {
                throw new RuntimeException('A selected SKU belongs to a different WooCommerce product.');
            }
            if (($existing['name'] ?? null) === $product['name']
                && self::decimal($existing['regular_price'] ?? null) === $product['regular_price']) {
                ++$counts['current'];
                continue;
            }
            ++$counts['update'];
            $changes[] = ['PUT', '/products/'.$id, $product];
        }
        if ($apply) {
            foreach ($changes as [$method, $path, $product]) {
                $this->store($method, $path, $product);
            }
        }
        return $counts;
    }

    /** Read active, explicitly selected items with one unambiguous price in the chosen currency. */
    private function catalog(array $selected): array
    {
        $items = [];
        foreach ($this->erpRows('items') as $item) {
            $code = $item['code'] ?? '';
            if (isset($selected[$code]) && ($item['inactive'] ?? null) === false
                && is_string($item['description'] ?? null) && trim($item['description']) !== '') {
                $items[$code] = ['name' => trim($item['description'])];
            }
        }
        $prices = [];
        foreach ($this->erpRows('prices') as $price) {
            $code = $price['item_code'] ?? '';
            if (isset($items[$code]) && ($price['sales_type_id'] ?? null) === (int) $this->priceList
                && ($price['currency'] ?? null) === $this->currency) {
                $amount = self::decimal($price['price'] ?? null);
                if (isset($prices[$code]) || $amount === null) {
                    throw new RuntimeException('A selected item has an invalid or ambiguous ERP price.');
                }
                $prices[$code] = $amount;
            }
        }
        foreach (array_keys($selected) as $code) {
            if (!isset($items[$code], $prices[$code])) {
                throw new RuntimeException('Every selected SKU must be active and priced in the selected ERP price list.');
            }
            $items[$code]['regular_price'] = $prices[$code];
        }
        return $items;
    }

    /** Follow ERP continuation tokens without passing credentials to server-supplied URLs. */
    private function erpRows(string $collection): iterable
    {
        $cursor = null;
        $visited = [];
        do {
            $page = self::request('GET', $this->erpUrl.'/'.$collection.'?limit=100'
                .($cursor === null ? '' : '&cursor='.$cursor), ['Authorization: Bearer '.$this->erpToken], 'ERP');
            if (!is_array($page['data'] ?? null) || !array_is_list($page['data']) || !array_key_exists('next_cursor', $page)) {
                throw new RuntimeException('ERP returned an invalid catalog page.');
            }
            yield from $page['data'];
            $cursor = $page['next_cursor'];
            if ($cursor !== null) {
                if (!is_string($cursor) || !preg_match('/\A[A-Za-z0-9_-]{1,512}\z/D', $cursor) || isset($visited[$cursor])) {
                    throw new RuntimeException('ERP returned an invalid catalog continuation.');
                }
                $visited[$cursor] = true;
            }
        } while ($cursor !== null);
    }

    /** Restrict updates to products created by this ERP company connector. */
    private function owns(array $product): bool
    {
        $sources = array_column(array_filter($product['meta_data'] ?? [],
            static fn ($entry) => ($entry['key'] ?? null) === self::SOURCE_FIELD), 'value');
        return $sources === [$this->source];
    }

    /** Send WooCommerce credentials only to the configured store. */
    private function store(string $method, string $path, ?array $data = null): array
    {
        return self::request($method, $this->storeUrl.$path,
            ['Authorization: Basic '.base64_encode($this->storeKey.':'.$this->storeSecret)], 'WooCommerce', $data);
    }

    /** Return a canonical nonnegative decimal without converting currency through floats. */
    private static function decimal(mixed $price): ?string
    {
        if (!is_string($price) || !preg_match('/\A[0-9]+(?:\.[0-9]+)?\z/D', $price)) {
            return null;
        }
        $parts = explode('.', $price, 2);
        $whole = ltrim($parts[0], '0');
        $fraction = rtrim($parts[1] ?? '', '0');
        return ($whole === '' ? '0' : $whole).($fraction === '' ? '' : '.'.$fraction);
    }

    /** Require a fixed HTTPS base URL with no embedded credentials, query or fragment. */
    private static function endpoint(string $url): string
    {
        $parts = parse_url($url);
        if (!filter_var($url, FILTER_VALIDATE_URL) || ($parts['scheme'] ?? '') !== 'https'
            || array_intersect(['user', 'pass', 'query', 'fragment'], array_keys($parts))) {
            throw new RuntimeException('Configure HTTPS base URLs for ERP and WooCommerce.');
        }
        return rtrim($url, '/');
    }

    /** Require verified HTTPS, reject redirects and avoid surfacing remote data or secrets in errors. */
    private static function request(string $method, string $url, array $headers, string $service, ?array $data = null): array
    {
        $request = curl_init($url);
        $options = [
            CURLOPT_CUSTOMREQUEST => $method,
            CURLOPT_HTTPHEADER => ['Accept: application/json', 'Content-Type: application/json', ...$headers],
            CURLOPT_PROTOCOLS => CURLPROTO_HTTPS,
            CURLOPT_FOLLOWLOCATION => false,
            CURLOPT_SSL_VERIFYPEER => true,
            CURLOPT_SSL_VERIFYHOST => 2,
            CURLOPT_RETURNTRANSFER => true,
            CURLOPT_CONNECTTIMEOUT => 10,
            CURLOPT_TIMEOUT => 45,
        ];
        if ($data !== null) {
            $options[CURLOPT_POSTFIELDS] = json_encode($data, JSON_THROW_ON_ERROR);
        }
        curl_setopt_array($request, $options);
        $json = curl_exec($request);
        $status = curl_getinfo($request, CURLINFO_RESPONSE_CODE);
        if (!is_string($json) || $status < 200 || $status >= 300) {
            throw new RuntimeException($service.' catalog request failed (HTTP '.$status.').');
        }
        $result = json_decode($json, true, 32);
        if (!is_array($result)) {
            throw new RuntimeException($service.' returned an invalid JSON response.');
        }
        return $result;
    }
}
