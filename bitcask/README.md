# bitcask

The key/value store from [Bitcask: A Log-Structured Hash Table for Fast Key/Value Data](https://riak.com/assets/bitcask-intro.pdf) (Basho Technologies), implemented from scratch in C++.

```cpp
Bitcask db("my_store");

db.put("name", "alexandria");
db.get("name");    // "alexandria"
db.del("name");
db.get("name");    // std::nullopt

db.merge();        // removes old values and deleted keys from disk
```

## Scope

- **Build:** put, get, delete, rebuild on restart, merge with hint files
- **Skip:** networking, multiple threads, range queries
- **Measure:** disk size before and after merge, and writes per second

## How it works

- **Data files:** every put is added to the end of the active file. When that file is full (64 MB by default), it is closed and a new one starts. Nothing is added to a closed file again.
- **Keydir:** a hash map in RAM from each key to the position of its latest value. A get is one lookup in the map and one read from disk.
- **Delete:** adds a tombstone, a record that marks the key as deleted.
- **Merge:** copies the latest value of every key into new files, then deletes the old ones. Each new file gets a hint file, which has the positions but not the values.
- **Restart:** rebuilds the keydir from the files, oldest first. If a file has a hint file, that is read instead.

## Results

Merging made the store 8 times smaller, from 127.9 MB to 16.0 MB.

![Disk size before and after merge](results/disk_size.png)

| | Before merge | After merge |
|---|---|---|
| Data files | 127.9 MB | 12.8 MB |
| Hint files | none | 3.2 MB |
| Total | 127.9 MB | 16.0 MB |

Write speed was about 355,000 writes per second (median of 5 runs, range 348,000–361,000). **These writes were not synced to disk.** They were handed to the operating system, which writes them to disk later.

Workload: 1M puts over 100k keys picked uniformly at random, 100-byte values, fixed seed. After each merge, the benchmark checks every key against its last write, and no value was wrong. The disk sizes were the same in all 5 runs.

Machine: Intel Core i7-10610U, 14 GB RAM, NVMe SSD with ext4, Ubuntu 26.04, GCC 15.2.

Compared with the paper:

- The paper says a merge keeps only the latest version of each key, but gives no sizes. The result agrees: each key was written about 10 times, and the data files became 10 times smaller.
- The paper reports 5,000–6,000 writes per second on a laptop with slow disks. It does not give the record size or say if writes were synced, so the two speeds cannot be compared directly.

Limits:

- A finished put survives a crash of the program, but the most recent puts can be lost in a power cut. The paper has an option to sync on every put, this version does not. Only merge syncs to disk, before it deletes the old files.
- Every key has to fit in RAM. This is part of the design in the paper.
- Old values stay on disk until `merge` is called. It does not run by itself.
- Only one process should open a store at a time. The paper enforces this, this version does not.
- The checksum is verified when a data file is read on restart or in a merge, but not on every get. Hint files have no checksum, as in the paper.
- If the size field of a record is damaged, the record looks like one cut short by a crash. The rest of that file is then ignored on restart without an error, and removed if it is the last file.

## Run

Needs Linux, CMake 3.20 or newer, and a compiler with C++23 `std::expected`.

Tests:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

Benchmark:

```sh
./build/bitcask_bench > results/bench.csv
```

Graph (needs Python 3 and matplotlib):

```sh
python3 plot.py results/bench.csv results/disk_size.png
```
