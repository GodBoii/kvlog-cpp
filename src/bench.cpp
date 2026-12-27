#include "bloom.hpp"
#include "kvlog.hpp"
#include "lsm.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static std::string make_key(int i) {
    std::ostringstream oss;
    oss << "key:" << std::setw(6) << std::setfill('0') << i;
    return oss.str();
}

int main() {
    const fs::path out_dir = "data/results";
    fs::create_directories(out_dir);
    const fs::path tmp_root = fs::temp_directory_path() / "kvlog_bench_tmp";
    if (fs::exists(tmp_root)) fs::remove_all(tmp_root);
    fs::create_directories(tmp_root);

    const int num_keys = 1200;
    const int num_overwrites = 2400;  // overwrite storm to expose compaction & write amp
    const std::string val_v1(120, 'A');
    const std::string val_v2(120, 'B');
    std::mt19937 rng(42);
    std::uniform_int_distribution<int> key_dist(0, num_keys - 1);
    std::uniform_int_distribution<int> miss_dist(num_keys, num_keys * 10);

    std::vector<int> ow_keys(num_overwrites);
    for (auto& k : ow_keys) k = key_dist(rng);
    std::vector<std::string> hit_keys(800);
    for (auto& k : hit_keys) k = make_key(key_dist(rng));
    std::vector<std::string> miss_keys(800);
    for (auto& k : miss_keys) k = make_key(miss_dist(rng));

    std::ofstream eng_csv(out_dir / "engine_bench.csv");
    eng_csv << "engine,put_ops_s,get_hit_ops_s,get_miss_ops_s,scan_ms,bytes_before_compact,bytes_after_compact,write_amp,bloom_skips,disk_reads_miss\n";

    auto bench_bitcask = [&]() {
        const fs::path p = tmp_root / "bitcask.kvlog";
        kvlog::Store st(p);
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < num_keys; ++i) st.put(make_key(i), val_v1);
        for (int k : ow_keys) st.put(make_key(k), val_v2);
        double put_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        const auto bytes_before = st.stats().file_bytes;
        t0 = std::chrono::steady_clock::now();
        for (const auto& k : hit_keys) { volatile bool ok = st.get(k).has_value(); (void)ok; }
        double hit_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        const auto r0 = st.stats().disk_reads;
        t0 = std::chrono::steady_clock::now();
        for (const auto& k : miss_keys) { volatile bool ok = st.get(k).has_value(); (void)ok; }
        double miss_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const auto miss_reads = st.stats().disk_reads - r0;

        t0 = std::chrono::steady_clock::now();
        auto scanned = st.scan("key:000200", "key:000400");
        double scan_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        (void)scanned;

        st.compact();
        const auto s = st.stats();
        const double wamp = static_cast<double>(s.physical_bytes_written) / static_cast<double>(s.logical_bytes_written);
        eng_csv << "Bitcask," << std::fixed << std::setprecision(1)
                << ((num_keys + num_overwrites) / put_s) << ","
                << (hit_keys.size() / hit_s) << ","
                << (miss_keys.size() / miss_s) << ","
                << std::setprecision(3) << scan_ms << ","
                << bytes_before << "," << s.file_bytes << ","
                << std::setprecision(3) << wamp << ",0," << miss_reads << "\n";
    };

    auto bench_lsm = [&](const std::string& label, bool use_bloom) {
        const fs::path d = tmp_root / label;
        kvlog::MiniLsmStore::Config cfg;
        cfg.memtable_flush_bytes = 24 * 1024;
        cfg.compact_trigger_tables = 6;
        cfg.use_bloom = use_bloom;
        cfg.bloom_bits_per_key = 10;
        kvlog::MiniLsmStore st(d, cfg);

        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < num_keys; ++i) st.put(make_key(i), val_v1);
        for (int k : ow_keys) st.put(make_key(k), val_v2);
        st.flush();
        double put_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        const auto bytes_before = st.stats().disk_bytes;
        t0 = std::chrono::steady_clock::now();
        for (const auto& k : hit_keys) { volatile bool ok = st.get(k).has_value(); (void)ok; }
        double hit_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        const auto r0 = st.stats().sstable_disk_reads;
        const auto b0 = st.stats().bloom_skips;
        t0 = std::chrono::steady_clock::now();
        for (const auto& k : miss_keys) { volatile bool ok = st.get(k).has_value(); (void)ok; }
        double miss_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const auto miss_reads = st.stats().sstable_disk_reads - r0;
        const auto b_skips = st.stats().bloom_skips - b0;

        t0 = std::chrono::steady_clock::now();
        auto scanned = st.scan("key:000200", "key:000400");
        double scan_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        (void)scanned;

        st.compact();
        const auto s = st.stats();
        const double wamp = static_cast<double>(s.physical_bytes_written) / static_cast<double>(s.logical_bytes_written);
        eng_csv << label << "," << std::fixed << std::setprecision(1)
                << ((num_keys + num_overwrites) / put_s) << ","
                << (hit_keys.size() / hit_s) << ","
                << (miss_keys.size() / miss_s) << ","
                << std::setprecision(3) << scan_ms << ","
                << bytes_before << "," << s.disk_bytes << ","
                << std::setprecision(3) << wamp << "," << b_skips << "," << miss_reads << "\n";
    };

    bench_bitcask();
    bench_lsm("LSM_NoBloom", false);
    bench_lsm("LSM_Bloom10", true);

    // Bloom Filter False Positive Rate sweep (measured vs theoretical)
    std::ofstream bf_csv(out_dir / "bloom_fpr.csv");
    bf_csv << "bits_per_key,hash_count,measured_fpr,theoretical_fpr,filter_bytes\n";
    const int n_items = 4000;
    const int n_probes = 10000;
    for (std::size_t bpk : {2UL, 4UL, 6UL, 8UL, 10UL, 12UL, 16UL}) {
        kvlog::BloomFilter bf(n_items, bpk);
        for (int i = 0; i < n_items; ++i) bf.add("in:" + std::to_string(i));
        int fp = 0;
        for (int i = 0; i < n_probes; ++i) {
            if (bf.may_contain("out:" + std::to_string(i))) ++fp;
        }
        double measured = static_cast<double>(fp) / static_cast<double>(n_probes);
        double theory = kvlog::BloomFilter::theoretical_fpr(bpk, bf.hash_count());
        bf_csv << bpk << "," << bf.hash_count() << ","
               << std::fixed << std::setprecision(5) << measured << "," << theory << "," << bf.byte_size() << "\n";
    }

    fs::remove_all(tmp_root);
    std::cout << "Benchmarks written to data/results/engine_bench.csv and bloom_fpr.csv\n";
    return 0;
}
