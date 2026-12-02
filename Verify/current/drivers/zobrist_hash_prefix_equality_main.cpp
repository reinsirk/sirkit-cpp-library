// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <unordered_set>
#include <vector>

int main()
{
    std::size_t size{};
    verify_in >> size;
    const sirkit::ZobristHash hash;
    const auto read_prefixes = [&]
    {
        std::unordered_set<std::uint64_t> seen;
        seen.reserve(size);
        std::vector<sirkit::ZobristHash::Value> prefix(size + 1);
        for (std::size_t i = 0; i < size; ++i)
        {
            std::uint64_t key{};
            verify_in >> key;
            prefix[i + 1] = prefix[i];
            if (seen.insert(key).second)
            {
                prefix[i + 1] ^= hash(key);
            }
        }
        return prefix;
    };
    const auto left = read_prefixes();
    const auto right = read_prefixes();
    std::size_t queries{};
    verify_in >> queries;
    for (std::size_t i = 0; i < queries; ++i)
    {
        std::size_t x{}, y{};
        verify_in >> x >> y;
        verify_out << (left[x] == right[y] ? "Yes\n" : "No\n");
    }
}
