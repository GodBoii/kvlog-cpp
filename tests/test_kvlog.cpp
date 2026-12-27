#include "bloom.hpp"
#include "kvlog.hpp"
#include "lsm.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

static void require(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "TEST FAILURE: " << msg << "\n";
        std::exit(1);
    }
}

static void test_bitcask_and_compaction() {
    const std::filesystem::path db = std::filesystem::temp_directory_path() / "kvlog_v2_test.kvlog";
    if (std::filesystem::exists(db)) std::filesystem::remove(db);

    const std::string vec = "123456789";
    require(kvlog::Store::crc32(reinterpret_cast<const std::uint8_t*>(vec.data()), vec.size()) == 0xCBF43926u, "CRC32 vector mismatch");

    {
        kvlog::Store store(db);
        store.put("alpha", "one");
        store.put("beta", "two");
        store.put("alpha", "ONE_UPDATED");
        require(store.get("alpha") == "ONE_UPDATED", "overwrite failed");
        require(store.get("beta") == "two", "beta get failed");
        require(!store.get("missing").has_value(), "missing should be nullopt");
        require(store.remove("beta"), "remove beta failed");
        require(!store.remove("beta"), "double remove should return false");
        require(!store.get("beta").has_value(), "deleted key still visible");
        auto s = store.stats();
        require(s.live_keys == 1 && s.total_records == 4 && s.stale_records == 3, "stats mismatch");
    }

    {
        kvlog::Store store(db);
        const auto bytes_before = store.stats().file_bytes;
        store.compact();
        auto s = store.stats();
        require(s.live_keys == 1 && s.total_records == 1 && s.file_bytes < bytes_before && s.compactions == 1, "compaction failed");
        require(store.get("alpha") == "ONE_UPDATED", "post-compact value mismatch");
        store.put("k1", "v1");
        store.put("k2", "v2");
        store.put("k3", "v3");
        auto scanned = store.scan("k1", "k2");
        require(scanned.size() == 2 && scanned[0].first == "k1" && scanned[1].first == "k2", "scan mismatch");
    }
    std::filesystem::remove(db);
}

static void test_crash_injection_fuzz() {
    const std::filesystem::path db = std::filesystem::temp_directory_path() / "kvlog_crash_fuzz.kvlog";
    if (std::filesystem::exists(db)) std::filesystem::remove(db);

    std::uint64_t valid_len = 0;
    {
        kvlog::Store store(db);
        store.put("k:1", "committed_one");
        store.put("k:2", "committed_two");
        valid_len = store.stats().file_bytes;
        store.put("k:3", "uncommitted_tail_write");
    }
    const std::uint64_t full_len = std::filesystem::file_size(db);
    // Truncate at multiple partial byte offsets inside record 3 -> k:1 & k:2 MUST always survive!
    for (std::uint64_t cut = valid_len + 1; cut < full_len; cut += 5) {
        const std::filesystem::path copy = std::filesystem::temp_directory_path() / "kvlog_crash_copy.kvlog";
        if (std::filesystem::exists(copy)) std::filesystem::remove(copy);
        std::filesystem::copy_file(db, copy);
        std::filesystem::resize_file(copy, cut);
        {
            kvlog::Store reopened(copy);
            require(reopened.get("k:1") == "committed_one", "k:1 lost during tail truncation");
            require(reopened.get("k:2") == "committed_two", "k:2 lost during tail truncation");
            require(!reopened.get("k:3").has_value(), "partial k:3 should have been discarded");
            require(reopened.stats().corrupted_tail_bytes > 0, "expected corrupted tail bytes reported");
        }
        std::filesystem::remove(copy);
    }
    std::filesystem::remove(db);
}

static void test_bloom_filter() {
    kvlog::BloomFilter bf(1000, 10);
    for (int i = 0; i < 1000; ++i) bf.add("key_" + std::to_string(i));
    for (int i = 0; i < 1000; ++i) {
        require(bf.may_contain("key_" + std::to_string(i)), "Bloom filter had false negative!");
    }
    int fp = 0;
    for (int i = 1000; i < 3000; ++i) {
        if (bf.may_contain("key_" + std::to_string(i))) ++fp;
    }
    double fpr = static_cast<double>(fp) / 2000.0;
    require(fpr < 0.04, "Bloom filter FPR unexpectedly high for 10 bpk");
}

static void test_mini_lsm_full() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "kvlog_lsm_test";
    if (std::filesystem::exists(dir)) std::filesystem::remove_all(dir);

    kvlog::MiniLsmStore::Config cfg;
    cfg.memtable_flush_bytes = 256;
    cfg.compact_trigger_tables = 3;
    cfg.use_bloom = true;
    cfg.bloom_bits_per_key = 10;

    {
        kvlog::MiniLsmStore lsm(dir, cfg);
        for (int i = 0; i < 40; ++i) {
            lsm.put("user:" + std::to_string(100 + i), "val_" + std::to_string(i));
        }
        lsm.put("user:105", "UPDATED_105");
        lsm.remove("user:110");
        lsm.flush();
        lsm.compact();

        require(lsm.get("user:105") == "UPDATED_105", "LSM overwrite mismatch");
        require(!lsm.get("user:110").has_value(), "LSM tombstone failed");
        require(lsm.get("user:120") == "val_20", "LSM read failed");
        auto scanned = lsm.scan("user:104", "user:106");
        require(scanned.size() == 3 && scanned[1].second == "UPDATED_105", "LSM range scan mismatch");

        const auto skips_before = lsm.stats().bloom_skips;
        for (int i = 500; i < 550; ++i) {
            require(!lsm.get("user:" + std::to_string(i)).has_value(), "missing LSM key found");
        }
        (void)skips_before;
    }

    // Reopen from disk SSTables + WAL durability
    {
        kvlog::MiniLsmStore lsm(dir, cfg);
        require(lsm.get("user:105") == "UPDATED_105", "LSM persist failed");
        require(!lsm.get("user:110").has_value(), "LSM tombstone persist failed");
        lsm.put("wal_only", "survived_reopen");
    }
    {
        kvlog::MiniLsmStore lsm(dir, cfg);
        require(lsm.get("wal_only") == "survived_reopen", "LSM WAL replay failed");
    }

    std::filesystem::remove_all(dir);
}

int main() {
    test_bitcask_and_compaction();
    test_crash_injection_fuzz();
    test_bloom_filter();
    test_mini_lsm_full();
    std::cout << "ALL 4 KVLOG V2 TEST SUITES PASSED (Bitcask, Crash Fuzz, Bloom, Mini-LSM).\n";
    return 0;
}
