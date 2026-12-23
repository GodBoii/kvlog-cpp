#include "kvlog.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>

namespace kvlog {
namespace {

constexpr std::uint8_t kMagic = 0x4B;       // 'K'
constexpr std::uint8_t kFlagPut = 0x00;
constexpr std::uint8_t kFlagTombstone = 0x01;
constexpr std::size_t kHeaderSize = 14;     // magic(1)+crc(4)+klen(4)+vlen(4)+flag(1)

void write_u32_le(std::uint8_t* dst, std::uint32_t v) {
    dst[0] = static_cast<std::uint8_t>(v & 0xFF);
    dst[1] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
    dst[2] = static_cast<std::uint8_t>((v >> 16) & 0xFF);
    dst[3] = static_cast<std::uint8_t>((v >> 24) & 0xFF);
}

std::uint32_t read_u32_le(const std::uint8_t* src) {
    return static_cast<std::uint32_t>(src[0]) |
           (static_cast<std::uint32_t>(src[1]) << 8) |
           (static_cast<std::uint32_t>(src[2]) << 16) |
           (static_cast<std::uint32_t>(src[3]) << 24);
}

std::uint32_t crc32_update(std::uint32_t crc, const std::uint8_t* data, std::size_t len) {
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            const std::uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc;
}

}  // namespace

std::uint32_t Store::crc32(const std::uint8_t* data, std::size_t len) {
    return ~crc32_update(0xFFFFFFFFu, data, len);
}

Store::Store(std::filesystem::path path) : path_(std::move(path)) {
    if (path_.has_parent_path()) {
        std::filesystem::create_directories(path_.parent_path());
    }
    if (!std::filesystem::exists(path_)) {
        std::ofstream create(path_, std::ios::binary | std::ios::app);
        if (!create) {
            throw std::runtime_error("Failed to create log file: " + path_.string());
        }
    }
    recover();
}

Store::~Store() = default;

void Store::recover() {
    index_.clear();
    total_records_ = 0;
    corrupted_tail_bytes_ = 0;
    write_offset_ = 0;

    std::ifstream in(path_, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Failed to open log file for recovery: " + path_.string());
    }

    const std::uint64_t file_size = std::filesystem::file_size(path_);
    std::uint64_t offset = 0;
    std::array<std::uint8_t, kHeaderSize> header{};

    while (offset + kHeaderSize <= file_size) {
        in.seekg(static_cast<std::streamoff>(offset));
        if (!in.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(kHeaderSize))) {
            break;
        }
        if (header[0] != kMagic) {
            corrupted_tail_bytes_ = static_cast<std::size_t>(file_size - offset);
            break;
        }
        const std::uint32_t stored_crc = read_u32_le(header.data() + 1);
        const std::uint32_t klen = read_u32_le(header.data() + 5);
        const std::uint32_t vlen = read_u32_le(header.data() + 9);
        const std::uint8_t flag = header[13];

        const std::uint64_t record_size = static_cast<std::uint64_t>(kHeaderSize) + klen + vlen;
        if (klen == 0 || (flag != kFlagPut && flag != kFlagTombstone) || offset + record_size > file_size) {
            corrupted_tail_bytes_ = static_cast<std::size_t>(file_size - offset);
            break;
        }

        std::string key(klen, '\0');
        std::string val(vlen, '\0');
        if (!in.read(key.data(), static_cast<std::streamsize>(klen)) ||
            (vlen > 0 && !in.read(val.data(), static_cast<std::streamsize>(vlen)))) {
            corrupted_tail_bytes_ = static_cast<std::size_t>(file_size - offset);
            break;
        }

        std::uint32_t crc = 0xFFFFFFFFu;
        crc = crc32_update(crc, header.data() + 5, 9);  // klen + vlen + flag
        crc = crc32_update(crc, reinterpret_cast<const std::uint8_t*>(key.data()), key.size());
        if (vlen > 0) {
            crc = crc32_update(crc, reinterpret_cast<const std::uint8_t*>(val.data()), val.size());
        }
        crc = ~crc;

        if (crc != stored_crc) {
            corrupted_tail_bytes_ = static_cast<std::size_t>(file_size - offset);
            break;
        }

        if (flag == kFlagPut) {
            index_[key] = IndexEntry{offset + kHeaderSize + klen, vlen};
        } else {
            index_.erase(key);
        }
        ++total_records_;
        offset += record_size;
    }

    if (offset < file_size && corrupted_tail_bytes_ == 0) {
        corrupted_tail_bytes_ = static_cast<std::size_t>(file_size - offset);
    }
    if (corrupted_tail_bytes_ > 0) {
        in.close();
        std::filesystem::resize_file(path_, offset);
    }
    write_offset_ = offset;
}

void Store::append_record(const std::string& key, const std::string& value, std::uint8_t flag) {
    if (key.empty()) {
        throw std::invalid_argument("Key must not be empty");
    }
    const auto klen = static_cast<std::uint32_t>(key.size());
    const auto vlen = static_cast<std::uint32_t>(value.size());

    std::array<std::uint8_t, kHeaderSize> header{};
    header[0] = kMagic;
    write_u32_le(header.data() + 5, klen);
    write_u32_le(header.data() + 9, vlen);
    header[13] = flag;

    std::uint32_t crc = 0xFFFFFFFFu;
    crc = crc32_update(crc, header.data() + 5, 9);
    crc = crc32_update(crc, reinterpret_cast<const std::uint8_t*>(key.data()), key.size());
    if (vlen > 0) {
        crc = crc32_update(crc, reinterpret_cast<const std::uint8_t*>(value.data()), value.size());
    }
    write_u32_le(header.data() + 1, ~crc);

    std::ofstream out(path_, std::ios::binary | std::ios::app);
    if (!out) {
        throw std::runtime_error("Failed to open log file for append: " + path_.string());
    }
    out.write(reinterpret_cast<const char*>(header.data()), static_cast<std::streamsize>(kHeaderSize));
    out.write(key.data(), static_cast<std::streamsize>(klen));
    if (vlen > 0) {
        out.write(value.data(), static_cast<std::streamsize>(vlen));
    }
    out.flush();
    if (!out) {
        throw std::runtime_error("Failed writing record to log file");
    }

    if (flag == kFlagPut) {
        index_[key] = IndexEntry{write_offset_ + kHeaderSize + klen, vlen};
    } else {
        index_.erase(key);
    }
    write_offset_ += static_cast<std::uint64_t>(kHeaderSize) + klen + vlen;
    ++total_records_;
}

void Store::put(const std::string& key, const std::string& value) {
    append_record(key, value, kFlagPut);
}

std::optional<std::string> Store::get(const std::string& key) const {
    const auto it = index_.find(key);
    if (it == index_.end()) {
        return std::nullopt;
    }
    std::ifstream in(path_, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Failed to open log file for read");
    }
    std::string value(it->second.value_len, '\0');
    in.seekg(static_cast<std::streamoff>(it->second.value_offset));
    if (it->second.value_len > 0 &&
        !in.read(value.data(), static_cast<std::streamsize>(it->second.value_len))) {
        throw std::runtime_error("Failed reading value bytes from log file");
    }
    return value;
}

bool Store::remove(const std::string& key) {
    if (index_.find(key) == index_.end()) {
        return false;
    }
    append_record(key, "", kFlagTombstone);
    return true;
}

void Store::compact() {
    std::filesystem::path tmp_path = path_;
    tmp_path += ".compact.tmp";
    if (std::filesystem::exists(tmp_path)) {
        std::filesystem::remove(tmp_path);
    }

    {
        Store compacted(tmp_path);
        for (const auto& k : keys()) {
            const auto val = get(k);
            if (val.has_value()) {
                compacted.put(k, *val);
            }
        }
    }

    std::filesystem::remove(path_);
    std::filesystem::rename(tmp_path, path_);
    recover();
}

std::vector<std::string> Store::keys() const {
    std::vector<std::string> out;
    out.reserve(index_.size());
    for (const auto& [k, _] : index_) {
        out.push_back(k);
    }
    std::sort(out.begin(), out.end());
    return out;
}

Stats Store::stats() const {
    const std::uint64_t fsize = std::filesystem::exists(path_) ? std::filesystem::file_size(path_) : 0;
    const std::size_t live = index_.size();
    return Stats{
        .live_keys = live,
        .total_records = total_records_,
        .stale_records = total_records_ >= live ? (total_records_ - live) : 0,
        .file_bytes = fsize,
        .corrupted_tail_bytes = corrupted_tail_bytes_,
    };
}

}  // namespace kvlog
