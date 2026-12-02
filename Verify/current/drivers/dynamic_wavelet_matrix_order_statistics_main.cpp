// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

struct Query
{
    int type;
    std::uint64_t value;
    std::size_t k = 0;
};

int main()
{
    std::size_t query_count;
    verify_in >> query_count;
    std::vector<Query> queries(query_count);
    std::vector<std::uint64_t> keys;
    keys.reserve(query_count);
    for (auto &query : queries)
    {
        verify_in >> query.type >> query.value;
        if (query.type != 1)
        {
            verify_in >> query.k;
        }
        keys.push_back(query.value);
    }

    const sirkit::CoordinateCompression coordinates(std::move(keys));
    constexpr int bits = std::bit_width(200'000u);
    sirkit::DynamicWaveletMatrix<std::uint32_t, bits> values;
    for (const auto &[type, value, k] : queries)
    {
        const auto index = static_cast<std::uint32_t>(coordinates.lower_bound(value));
        if (type == 1)
        {
            values.insert(values.size(), index);
        }
        else
        {
            const std::size_t n = values.size();
            const std::size_t rank = values.count_less(0, n, index + (type == 2));
            if ((type == 2 ? rank : n - rank) < k)
            {
                verify_out << -1 << '\n';
            }
            else
            {
                const auto found = values.kth_smallest(0, n, type == 2 ? rank - k : rank + k - 1);
                verify_out << coordinates.value(found) << '\n';
            }
        }
    }
}
