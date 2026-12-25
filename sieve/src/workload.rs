struct SplitMix64(u64);

impl SplitMix64 {
    fn next_u64(&mut self) -> u64 {
        self.0 = self.0.wrapping_add(0x9e3779b97f4a7c15);
        let mut z = self.0;
        z = (z ^ (z >> 30)).wrapping_mul(0xbf58476d1ce4e5b9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94d049bb133111eb);
        z ^ (z >> 31)
    }

    fn next_f64(&mut self) -> f64 {
        (self.next_u64() >> 11) as f64 / (1u64 << 53) as f64
    }
}

pub struct Zipf {
    cumulative: Vec<f64>,
    rng: SplitMix64,
}

impl Zipf {
    pub fn new(keys: usize, skew: f64, seed: u64) -> Self {
        assert!(keys > 0);
        let mut total = 0.0;
        let cumulative = (1..=keys)
            .map(|rank| {
                total += 1.0 / (rank as f64).powf(skew);
                total
            })
            .collect();
        Self {
            cumulative,
            rng: SplitMix64(seed),
        }
    }
}

impl Iterator for Zipf {
    type Item = u64;

    fn next(&mut self) -> Option<u64> {
        let last = self.cumulative.len() - 1;
        let target = self.rng.next_f64() * self.cumulative[last];
        let key = self.cumulative.partition_point(|&c| c <= target);
        Some(key.min(last) as u64)
    }
}
