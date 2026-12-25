use sieve::workload::Zipf;

#[test]
fn same_seed_gives_same_requests() {
    let a: Vec<u64> = Zipf::new(1000, 1.0, 42).take(1000).collect();
    let b: Vec<u64> = Zipf::new(1000, 1.0, 42).take(1000).collect();
    let c: Vec<u64> = Zipf::new(1000, 1.0, 43).take(1000).collect();
    assert_eq!(a, b);
    assert_ne!(a, c);
}

#[test]
fn keys_stay_in_range() {
    assert!(Zipf::new(10, 1.0, 42).take(10_000).all(|key| key < 10));
}

#[test]
fn frequency_follows_rank() {
    let mut counts = [0u32; 100];
    for key in Zipf::new(100, 1.0, 42).take(1_000_000) {
        counts[key as usize] += 1;
    }
    for rank in [2, 5, 10] {
        let ratio = counts[0] as f64 / counts[rank - 1] as f64;
        assert!((ratio / rank as f64 - 1.0).abs() < 0.05);
    }
}
