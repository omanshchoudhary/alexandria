# alexandria

CS papers, implemented from scratch. One folder per paper, each its own project.

| Paper | Topic | Language | Result |
|---|---|---|---|
| [SIEVE is Simpler than LRU](https://junchengyang.com/publication/nsdi24-SIEVE.pdf) (NSDI 2024) | cache eviction | Rust | [15–19% fewer misses than LRU](sieve#results) on a synthetic Zipf workload |
| [Bitcask](https://riak.com/assets/bitcask-intro.pdf) (Basho Technologies) | key/value storage | C++ | [8 times smaller on disk after merge](bitcask#results), 1M writes over 100k keys |
