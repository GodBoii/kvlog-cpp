# Contributing to kvlog-cpp

Thank you for your interest in contributing! This project is **open to collaborators and contributors** — whether you want to fix a bug, add a benchmark or algorithm, sharpen documentation, or improve the interactive visualizer.

## How to Join

1. Browse open issues or pick an idea from the list below.
2. Comment on an issue (or open a new one with the **Feature or Research Idea** template) so we can coordinate and avoid duplicate work.
3. Fork the repository, create a focused branch (`feat/short-name` or `fix/short-name`), and open a Pull Request.

## Local Setup

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

## Verify Before Opening a PR

```bash
ctest --test-dir build --output-on-failure
./build/kvlog_bench
python3 scripts/generate_charts.py
```

## Open Ideas & Good First Issues

- Keep a persistent buffered `std::ofstream` inside `MiniLsmStore::append_wal` and re-benchmark PUT throughput vs. Bitcask.
- Add multi-level compaction (L0 -> L1 -> L2) instead of full SSTable merge.
- Add prefix-scan / range-iterator support in `kvlog_cli`.
- Add CRC32 checksum verification inside SSTable blocks and extend `tests/test_kvlog.cpp` with corrupted-SSTable recovery tests.
- Add a Bitcask hint-file generator to speed up cold-start index recovery on large logs.

## PR Guidelines

- Keep changes focused and small; one feature or fix per PR.
- Include deterministic tests and verify CI passes.
- Never fabricate metrics or benchmark results — include the exact command and environment used for any reported numbers.
- Do not commit secrets, API keys, `.env` files, or build artifacts.
- By contributing, you agree that your contributions will be licensed under the repository's MIT License.
