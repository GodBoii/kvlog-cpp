#include "kvlog.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

int main() {
    const std::filesystem::path db = std::filesystem::temp_directory_path() / "kvlog_unit_test.kvlog";
    if (std::filesystem::exists(db)) {
        std::filesystem::remove(db);
    }

    // 1. CRC32 standard test vector "123456789" -> 0xCBF43926
    const std::string vec = "123456789";
    assert(kvlog::Store::crc32(reinterpret_cast<const std::uint8_t*>(vec.data()), vec.size()) == 0xCBF43926u);

    // 2. Put, overwrite, delete, stats
    {
        kvlog::Store store(db);
        store.put("alpha", "one");
        store.put("beta", "two");
        store.put("alpha", "ONE_UPDATED");
        assert(store.get("alpha") == "ONE_UPDATED");
        assert(store.get("beta") == "two");
        assert(!store.get("missing").has_value());
        assert(store.remove("beta"));
        assert(!store.remove("beta"));
        assert(!store.get("beta").has_value());

        const auto s = store.stats();
        assert(s.live_keys == 1);
        assert(s.total_records == 4);
        assert(s.stale_records == 3);
    }

    // 3. Reopen and verify persistence
    {
        kvlog::Store store(db);
        assert(store.get("alpha") == "ONE_UPDATED");
        assert(!store.get("beta").has_value());
        const auto bytes_before = store.stats().file_bytes;

        // 4. Compact and verify space reclaimed
        store.compact();
        const auto s = store.stats();
        assert(s.live_keys == 1);
        assert(s.total_records == 1);
        assert(s.stale_records == 0);
        assert(s.file_bytes < bytes_before);
        assert(store.get("alpha") == "ONE_UPDATED");
    }

    // 5. Simulate partial/corrupted tail write and verify recovery truncates cleanly
    {
        std::ofstream corrupt(db, std::ios::binary | std::ios::app);
        corrupt << "GARBAGE_PARTIAL_FRAME";
    }
    {
        kvlog::Store store(db);
        const auto s = store.stats();
        assert(s.corrupted_tail_bytes > 0);
        assert(store.get("alpha") == "ONE_UPDATED");
        store.put("gamma", "three");
        assert(store.get("gamma") == "three");
    }
    {
        kvlog::Store store(db);
        assert(store.stats().corrupted_tail_bytes == 0);
        assert(store.get("alpha") == "ONE_UPDATED");
        assert(store.get("gamma") == "three");
    }

    std::filesystem::remove(db);
    std::cout << "All kvlog-cpp tests passed.\n";
    return 0;
}
