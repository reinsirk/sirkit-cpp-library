// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<std::int64_t> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    const auto result = sirkit::minimum_extrema_partition(values, 2, n, std::identity{}, std::negate<>{});
    verify_out << result->cost << '\n';
}
