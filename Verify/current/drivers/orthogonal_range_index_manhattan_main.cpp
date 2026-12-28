// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <vector>

int main()
{
    using Index = OrthogonalRangeIndex;
    int n{}, q{};
    verify_in >> n;
    auto read_point = []
    {
        std::int64_t x{}, y{};
        verify_in >> x >> y;
        return Index::Point{x + y, x - y};
    };
    std::vector<Index::Point> points(n);
    for (auto &p : points)
    {
        p = read_point();
    }
    const Index index(points);
    verify_in >> q;
    while (q--)
    {
        const auto center = read_point();
        int k{};
        verify_in >> k;
        verify_out << *index.kth_linf_distance(center, k - 1) << '\n';
    }
}
