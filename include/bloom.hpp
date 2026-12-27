#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace kvlog {

// Space-efficient Bloom filter using Kirsch-Mitzenmacher double hashing.
class BloomFilter {
public:
    BloomFilter() = default;

    BloomFilter(std::size_t expected_items, std::size_t bits_per_key)
        : bits_per_key_(std::max<std::size_t>(1, bits_per_key)) {
        const std::size_t n = std::max<std::size_t>(1, expected_items);
        num_bits_ = std::max<std::size_t>(64, n * bits_per_key_);
        bits_.assign((num_bits_ + 7) / 8, 0);
        // Optimal hash count k = round((m/n) * ln(2)), clamped to [1, 12].
        const double k = static_cast<double>(bits_per_key_) * 0.69314718056;
        num_hashes_ = std::clamp<std::size_t>(static_cast<std::size_t>(std::lround(k)), 1, 12);
    }

    void add(const std::string& key) {
        if (bits_.empty()) return;
        const auto [h1, h2] = hash_pair(key);
        for (std::size_t i = 0; i < num_hashes_; ++i) {
            const std::size_t idx = (h1 + i * h2) % num_bits_;
            bits_[idx >> 3] |= static_cast<std::uint8_t>(1u << (idx & 7));
        }
    }

    [[nodiscard]] bool may_contain(const std::string& key) const {
        if (bits_.empty()) return true;  // disabled filter behaves conservatively
        const auto [h1, h2] = hash_pair(key);
        for (std::size_t i = 0; i < num_hashes_; ++i) {
            const std::size_t idx = (h1 + i * h2) % num_bits_;
            if ((bits_[idx >> 3] & static_cast<std::uint8_t>(1u << (idx & 7))) == 0) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] std::size_t bit_count() const { return num_bits_; }
    [[nodiscard]] std::size_t hash_count() const { return num_hashes_; }
    [[nodiscard]] std::size_t byte_size() const { return bits_.size(); }

    static double theoretical_fpr(std::size_t bits_per_key, std::size_t num_hashes) {
        if (bits_per_key == 0 || num_hashes == 0) return 1.0;
        const double p = 1.0 - std::exp(-static_cast<double>(num_hashes) / static_cast<double>(bits_per_key));
        return std::pow(p, static_cast<double>(num_hashes));
    }

private:
    static std::uint64_t splitmix64(std::uint64_t x) {
        x += 0x9e3779b97f4a7c15ULL;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }

    static std::pair<std::uint64_t, std::uint64_t> hash_pair(const std::string& key) {
        // FNV-1a 64-bit base + splitmix64 mixing for independent h1, h2.
        std::uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : key) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        const std::uint64_t h1 = splitmix64(h);
        const std::uint64_t h2 = splitmix64(h1 ^ 0x517cc1b727220a95ULL) | 1ULL;
        return {h1, h2};
    }

    std::size_t bits_per_key_ = 0;
    std::size_t num_bits_ = 0;
    std::size_t num_hashes_ = 0;
    std::vector<std::uint8_t> bits_;
};

}  // namespace kvlog
