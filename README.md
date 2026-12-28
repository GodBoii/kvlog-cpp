# kvlog-cpp v2.0

A **C++20 Storage Engine Internals Lab** comparing a **Bitcask-inspired append-only log store** against a **LevelDB/RocksDB-inspired Mini-LSM-Tree** (`WAL` + sorted `Memtable` + immutable `SSTables` + sparse index + **Kirsch-Mitzenmacher Bloom filters** + K-way compaction), backed by **crash-injection fuzz tests**, real disk I/O benchmarks, SVG charts, and an interactive browser lab.

**Interactive Dual-Engine Storage Lab:** https://ihariprasanth.github.io/kvlog-cpp/

## Architecture

```mermaid
flowchart LR
    API["C++20 API / CLI / Bench"] --> BC["Bitcask Store<br/>Persistent Log + O(1) Hash Index + CRC32"]
    API --> LSM["Mini-LSM Store<br/>CRC32 WAL + Sorted Memtable"]
    LSM --> SST["Immutable SSTables<br/>Sparse Index (1/16) + Bloom Filter (10 bpk)"]
    BC --> Crash["Tail-Truncation Recovery<br/>+ Atomic Compaction"]
    SST --> Compact["K-Way Sorted Compaction<br/>Drops Stale + Tombstones"]
```

## Measured Disk I/O Benchmarks (`GCC 16.2.0 Release`)

Workload: `1,200` unique keys + `2,400` random overwrites (`120B` values), `800` GET hits, `800` missing-key GETs, range scan `[key:000200, key:000400]`. Raw CSVs: [`data/results/engine_bench.csv`](data/results/engine_bench.csv) · [`data/results/bloom_fpr.csv`](data/results/bloom_fpr.csv).

![Bitcask vs Mini-LSM Throughput](docs/charts/engine_throughput.svg)

![On-Disk Space Reclamation & Write Amplification](docs/charts/compaction_reclaim.svg)

![Bloom Filter Measured vs Theoretical FPR](docs/charts/bloom_fpr_curve.svg)

### Summary Table

| Engine | PUT (ops/s) | GET Hit (ops/s) | GET Miss (ops/s) | Before Compact | After Compact | Write Amp |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| **Bitcask** | **`73,943`** | **`188,266`** | **`19.66M`** | `506.3 KB` | `168.8 KB` (`-66.7%`) | **`1.48×`** |
| Mini-LSM (No Bloom) | `1,851` | `1,823` | `7.17M` | **`233.3 KB`** | `162.9 KB` | `3.53×` |
| **Mini-LSM (Bloom 10 bpk)** | `1,781` | **`5,559`** (`3.05×` vs NoBloom) | **`13.36M`** (`1.86×` vs NoBloom) | **`233.3 KB`** | `162.9 KB` | `3.53×` |

## Key Findings (Including Honest Limitations)

1. **Bloom filters triple LSM point-lookup speed:** Adding a `10 bits/key` Bloom filter raised `Mini-LSM` GET-hit throughput **`3.05×`** (`1,823 → 5,559 ops/s`) and missing-key throughput **`1.86×`** (`7.17M → 13.36M ops/s`), matching theory across `2–16 bpk` (`0.90%` measured vs `0.82%` theoretical at `10 bpk`, **`0` false negatives**).
2. **Classic Bitcask vs. LSM trade-off:** `Bitcask` delivers **`188k ops/s`** single-seek reads and lower write amplification (`1.48×` vs `3.53×`), while `Mini-LSM` keeps pre-compaction disk footprint **`53.9%` smaller** (`233 KB` vs `506 KB`) by deduplicating hot overwrites inside the sorted memtable before flushing.
3. **Crash safety verified:** `test_crash_injection_fuzz` truncates an active binary log at partial byte offsets inside an uncommitted write and confirms **100% survival of committed keys** and exact discarding of partial frames.
4. **Honest limitations:** `Mini-LSM`'s WAL currently opens/flushes/closes `std::ofstream` per write (explaining its `1.8k ops/s` PUT speed vs. `Bitcask`'s persistent stream `73.9k ops/s`); and because the benchmark's missing keys started above `max_key`, SSTable `[min_key, max_key]` fence pointers pruned them prior to Bloom consultation.

## Build, Test & Reproduce

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/kvlog_bench
python3 scripts/generate_charts.py
```

## Read an ordered slice of a Bitcask log

On an existing log, `scan` includes both ends of a lexicographic key range.
`prefix` matches whole key prefixes, including a key equal to the prefix. Pass
an empty prefix (`""`) to read every live key. Both commands print one
tab-separated key/value pair per line in key order; no matches print nothing.
Overwritten keys show only their latest value and deleted keys are not listed.

```sh
./build/kvlog_cli example.kvlog put user:1 Ada
./build/kvlog_cli example.kvlog put user:2 Lin
./build/kvlog_cli example.kvlog scan user:1 user:2
./build/kvlog_cli example.kvlog prefix user:
```

## Open to Contributors

[![PRs Welcome](https://img.shields.io/badge/PRs-welcome-brightgreen.svg)](https://github.com/ihariprasanth/kvlog-cpp/pulls) [![Good First Issues](https://img.shields.io/github/issues/ihariprasanth/kvlog-cpp/good%20first%20issue)](https://github.com/ihariprasanth/kvlog-cpp/issues) [![Open Issues](https://img.shields.io/github/issues/ihariprasanth/kvlog-cpp)](https://github.com/ihariprasanth/kvlog-cpp/issues)

Collaborators and open-source contributors are welcome! Check [CONTRIBUTING.md](CONTRIBUTING.md) for local setup, test commands, and open ideas — or [open a feature idea issue](https://github.com/ihariprasanth/kvlog-cpp/issues/new/choose) to claim a task or request collaborator access.

## License

MIT License — see [LICENSE](LICENSE).
