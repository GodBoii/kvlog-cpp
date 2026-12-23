# kvlog-cpp

An append-only log-structured key-value storage engine written in **C++20** (Bitcask-inspired), featuring **IEEE CRC32 integrity verification**, **crash-safe tail recovery**, **tombstone deletes**, and **log compaction**.

## Problem

In-place B-tree updates turn random writes into random disk I/O and complicate crash recovery. `kvlog-cpp` demonstrates the classic log-structured storage pattern: every mutation appends a CRC32-framed binary record while an in-memory hash index maps live keys directly to byte offsets for O(1) reads.

## Architecture

```mermaid
flowchart LR
    CLI["kvlog_cli / C++ API"] --> Index["In-Memory Hash Index<br/>key → (offset, value_len)"]
    CLI --> Log["Append-Only Binary Log<br/>[magic][crc32][klen][vlen][flag][key][val]"]
    Log --> Recover["Startup Recovery<br/>CRC32 verify + truncate bad tail"]
    Index --> Compact["Compaction<br/>rewrite live records → swap file"]
```

## Record Format

| Field | Size | Description |
| --- | --- | --- |
| `magic` | 1 byte | `0x4B` (`'K'`) frame marker |
| `crc32` | 4 bytes (LE) | IEEE 802.3 checksum over header metadata + key + value |
| `klen` | 4 bytes (LE) | Key byte length |
| `vlen` | 4 bytes (LE) | Value byte length |
| `flag` | 1 byte | `0x00` PUT, `0x01` TOMBSTONE DELETE |
| `key` / `value` | `klen` / `vlen` | Raw payload bytes |

## Build & Test

Requires CMake 3.16+ and a C++20 compiler (GCC, Clang, or MSVC).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## CLI Example

```bash
./build/kvlog_cli demo.kvlog put user:1 alice
./build/kvlog_cli demo.kvlog get user:1
./build/kvlog_cli demo.kvlog stats
./build/kvlog_cli demo.kvlog compact
```

## Deployment Note

Local C++ library and CLI — no hosted deployment needed.

## License

MIT License — see [LICENSE](LICENSE).
