// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <cstdint>
#include <vector>

int main()
{
    using Index = OrthogonalRangeIndex;
    int n{}, q{};
    verify_in >> n;
    std::vector<Index::Point> points(n);
    for (int i = 0; i < n; ++i)
    {
        points[i].first = i + 1;
        verify_in >> points[i].second;
    }
    const Index index(points);
    verify_in >> q;
    std::vector<Index::Box> groups(q + 1);
    groups[0] = {1, static_cast<std::int64_t>(index.size()), 1, n};
    for (int i = 1; i <= q; ++i)
    {
        int type{}, s{};
        std::int64_t x{};
        verify_in >> type >> s >> x;
        auto &left = groups[s], &right = groups[i];
        right = left;
        if (type == 1)
        {
            // 最初の x 個を残す。添字は点の番号より 1 大きい。
            const auto cut = index.kth_x(left, x);
            if (cut)
            {
                left.x_max = *cut;
                right.x_min = *cut + 1;
            }
            else
            {
                right.x_min = n + 1;
            }
        }
        else
        {
            left.y_max = std::min(left.y_max, x);
            right.y_min = std::max(right.y_min, x + 1);
        }
        verify_out << index.count(right) << '\n';
    }
}
