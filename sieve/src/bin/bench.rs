use sieve::Cache;
use sieve::lru::Lru;
use sieve::sieve::Sieve;
use sieve::workload::Zipf;

const KEYS: usize = 100_000;
const REQUESTS: usize = 1_000_000;
const SKEW: f64 = 1.0;
const SEED: u64 = 42;
const CACHE_SIZES: [usize; 3] = [KEYS / 1000, KEYS / 100, KEYS / 10];

fn miss_ratio(mut cache: impl Cache<u64, ()>, requests: &[u64]) -> f64 {
    let mut misses = 0;
    for &key in requests {
        if cache.get(&key).is_none() {
            misses += 1;
            cache.insert(key, ());
        }
    }
    misses as f64 / requests.len() as f64
}

fn main() {
    let requests: Vec<u64> = Zipf::new(KEYS, SKEW, SEED).take(REQUESTS).collect();

    println!("algorithm,cache_size,cache_percent,miss_ratio");
    for size in CACHE_SIZES {
        let percent = size as f64 * 100.0 / KEYS as f64;
        let sieve = miss_ratio(Sieve::new(size), &requests);
        let lru = miss_ratio(Lru::new(size), &requests);
        println!("SIEVE,{size},{percent},{sieve:.6}");
        println!("LRU,{size},{percent},{lru:.6}");
    }
}
