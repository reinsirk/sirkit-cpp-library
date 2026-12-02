// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t size{}, queries{};
    verify_in >> size >> queries;
    const sirkit::ZobristHash hash;
    const auto read_prefixes = [&]
    {
        std::vector<sirkit::ZobristHash::Value> prefix(size + 1);
        for (std::size_t i = 0; i < size; ++i)
        {
            std::uint64_t key{};
            verify_in >> key;
            prefix[i + 1] = prefix[i] + hash(key);
        }
        return prefix;
    };
    const auto left = read_prefixes();
    const auto right = read_prefixes();
    for (std::size_t i = 0; i < queries; ++i)
    {
        std::size_t l1{}, r1{}, l2{}, r2{};
        verify_in >> l1 >> r1 >> l2 >> r2;
        const bool same = r1 - l1 == r2 - l2 && left[r1] - left[l1 - 1] == right[r2] - right[l2 - 1];
        verify_out << (same ? "Yes\n" : "No\n");
    }
}
