// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    std::size_t n{};
    std::int64_t radius{};
    verify_in >> n >> radius;
    std::vector<std::pair<std::int64_t, std::int64_t>> points(n);
    for (auto &[x, y] : points)
    {
        verify_in >> x >> y;
    }
    const auto pairs = sirkit::geo::radius_pairs(points, radius);
    verify_out << pairs.size() << '\n';
    for (const auto &[i, j] : pairs)
    {
        verify_out << i + 1 << ' ' << j + 1 << '\n';
    }
}
