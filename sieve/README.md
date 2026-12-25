# sieve

The SIEVE cache eviction algorithm from [SIEVE is Simpler than LRU](https://junchengyang.com/publication/nsdi24-SIEVE.pdf) (NSDI 2024), implemented from scratch in Rust and compared with LRU.

## Scope

- **Build:** a SIEVE cache with `get`, `insert` and eviction
- **Skip:** concurrency, TTL, variable item sizes
- **Measure:** miss ratio against LRU on a synthetic Zipf workload

## Results

SIEVE had 15–19% fewer misses than LRU at every cache size tested.

![Miss ratio of SIEVE and LRU at three cache sizes](results/miss_ratio.png)

| Cache size (% of keys) | SIEVE | LRU | Fewer misses |
|---|---|---|---|
| 100 (0.1%) | 58.7% | 71.0% | 17.3% |
| 1,000 (1%) | 40.3% | 49.5% | 18.5% |
| 10,000 (10%) | 22.5% | 26.5% | 15.2% |

Workload: 1M requests over 100k keys, Zipf skew 1.0, fixed seed. Both caches receive the same requests.

This agrees with section 5.3 of the paper, which also finds SIEVE below LRU on a synthetic Zipf workload with skew 1.0.

Limits:

- The paper's main evaluation uses 1559 real traces. This workload is synthetic, so compare the direction of the result, not the exact numbers.
- Key popularity never changes here, unlike in real traffic.
- The paper notes that SIEVE is not scan-resistant and can miss more than LRU on block cache workloads (section 7.2). That is not tested here.
- Speed was not measured.

## Run

Tests and benchmark:

```sh
cargo test
cargo run --release --bin bench > results/miss_ratio.csv
```

Graph (needs Python 3 and matplotlib):

```sh
python3 plot.py results/miss_ratio.csv results/miss_ratio.png
```
