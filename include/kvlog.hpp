#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace kvlog {

struct Stats {
    std::size_t live_keys = 0;
    std::size_t total_records = 0;
    std::size_t stale_records = 0;
    std::uint64_t file_bytes = 0;
    std::size_t corrupted_tail_bytes = 0;
    std::uint64_t logical_bytes_written = 0;
    std::uint64_t physical_bytes_written = 0;
    std::size_t disk_reads = 0;
    std::size_t compactions = 0;
};

class Store {
public:
    explicit Store(std::filesystem::path path);
    ~Store();

    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;

    void put(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key) const;
    bool remove(const std::string& key);
    void compact();

    std::vector<std::string> keys() const;
    std::vector<std::pair<std::string, std::string>> scan(const std::string& lo, const std::string& hi) const;
    Stats stats() const;

    static std::uint32_t crc32(const std::uint8_t* data, std::size_t len);

private:
    struct IndexEntry {
        std::uint64_t value_offset;
        std::uint32_t value_len;
    };

    void recover();
    void reopen_streams();
    void append_record(const std::string& key, const std::string& value, std::uint8_t flag);

    std::filesystem::path path_;
    std::unordered_map<std::string, IndexEntry> index_;
    std::size_t total_records_ = 0;
    std::size_t corrupted_tail_bytes_ = 0;
    std::uint64_t write_offset_ = 0;
    std::uint64_t logical_bytes_written_ = 0;
    std::uint64_t physical_bytes_written_ = 0;
    mutable std::size_t disk_reads_ = 0;
    std::size_t compactions_ = 0;
    std::ofstream writer_;
    mutable std::ifstream reader_;
};

}  // namespace kvlog
