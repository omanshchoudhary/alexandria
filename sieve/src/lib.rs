pub mod lru;
pub mod sieve;
pub mod workload;

pub trait Cache<K, V> {
    fn get(&mut self, key: &K) -> Option<&V>;
    fn insert(&mut self, key: K, value: V) -> Option<(K, V)>;
}
