use sieve::Cache;
use sieve::lru::Lru;
use sieve::sieve::Sieve;

fn evictions(mut cache: impl Cache<char, usize>, accesses: &str) -> String {
    let mut evicted = String::new();
    for (i, key) in accesses.chars().enumerate() {
        if cache.get(&key).is_none()
            && let Some((old, _)) = cache.insert(key, i)
        {
            evicted.push(old);
        }
    }
    evicted
}

#[test]
fn paper_trace() {
    assert_eq!(evictions(Sieve::new(3), "ABCADEF"), "BCD");
}

#[test]
fn lru_evicts_a_on_the_same_trace() {
    assert_eq!(evictions(Lru::new(3), "ABCADEF"), "BCA");
}

#[test]
fn no_eviction_until_full() {
    assert_eq!(evictions(Sieve::new(3), "ABCABC"), "");
}

#[test]
fn unvisited_items_leave_from_the_tail() {
    assert_eq!(evictions(Sieve::new(3), "ABCDEFG"), "ABCD");
}

#[test]
fn all_visited_wraps_around() {
    assert_eq!(evictions(Sieve::new(3), "ABCABCDEFG"), "ABCD");
}

#[test]
fn evicting_the_head_empties_the_hand() {
    assert_eq!(evictions(Sieve::new(3), "ABCABDE"), "CA");
}

#[test]
fn capacity_one() {
    assert_eq!(evictions(Sieve::new(1), "ABBC"), "AB");
}

#[test]
fn get_returns_the_stored_value() {
    let mut cache = Sieve::new(2);
    cache.insert('A', 1);
    assert_eq!(cache.get(&'A'), Some(&1));
    assert_eq!(cache.get(&'B'), None);
}

#[test]
fn evicted_key_is_gone() {
    let mut cache = Sieve::new(1);
    cache.insert('A', 1);
    assert_eq!(cache.insert('B', 2), Some(('A', 1)));
    assert_eq!(cache.get(&'A'), None);
    assert_eq!(cache.get(&'B'), Some(&2));
}

#[test]
fn inserting_an_existing_key_replaces_the_value() {
    let mut cache = Sieve::new(2);
    assert_eq!(cache.insert('A', 1), None);
    assert_eq!(cache.insert('A', 2), None);
    assert_eq!(cache.insert('B', 3), None);
    assert_eq!(cache.get(&'A'), Some(&2));
    assert_eq!(cache.get(&'B'), Some(&3));
}

#[test]
fn updating_a_key_counts_as_a_use() {
    fn evicted_after_update(mut cache: impl Cache<char, usize>) -> Option<(char, usize)> {
        cache.insert('A', 1);
        cache.insert('B', 2);
        cache.insert('C', 3);
        cache.insert('A', 4);
        cache.insert('D', 5)
    }
    assert_eq!(evicted_after_update(Sieve::new(3)), Some(('B', 2)));
    assert_eq!(evicted_after_update(Lru::new(3)), Some(('B', 2)));
}
