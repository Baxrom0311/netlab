#include "netlab/rng/name_key.hpp"

#include "netlab/rng/generator.hpp"

namespace netlab::rng {

std::uint64_t name_key(std::string_view name) noexcept {
    std::uint64_t h = 0x9E3779B97F4A7C15ULL;
    for (std::size_t i = 0; i < name.size(); i += 8) {
        std::uint64_t w = 0;
        for (std::size_t k = 0; k < 8 && i + k < name.size(); ++k)
            w |= static_cast<std::uint64_t>(static_cast<unsigned char>(name[i + k])) << (8 * k);
        h = mix64(h ^ w);
    }
    return mix64(h ^ (static_cast<std::uint64_t>(name.size()) * 0xD6E8FEB86659FD93ULL));
}

std::uint64_t sub_key(std::uint64_t key, std::uint64_t salt) noexcept {
    return mix64(key ^ mix64(salt + 0x9E3779B97F4A7C15ULL));
}

NameKeys::NameKeys(Hash hash) : hash_(std::move(hash)) {}

std::expected<std::uint64_t, std::string> NameKeys::claim(std::string_view name) {
    if (const auto it = by_name_.find(name); it != by_name_.end()) return it->second;
    const std::uint64_t key = hash_ ? hash_(name) : name_key(name);
    if (const auto held = by_key_.find(key); held != by_key_.end())
        return std::unexpected("random stream key collision: '" + std::string(name) + "' and '" + held->second +
                               "' hash to the same 64-bit key and would draw from one stream; rename one of them");
    by_key_.emplace(key, std::string(name));
    by_name_.emplace(std::string(name), key);
    return key;
}

const std::uint64_t* NameKeys::find(std::string_view name) const {
    const auto it = by_name_.find(name);
    return it == by_name_.end() ? nullptr : &it->second;
}

void NameKeys::clear() {
    by_key_.clear();
    by_name_.clear();
}

}  // namespace netlab::rng
