// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    using Index = sirkit::IntervalSetIntersections;
    std::size_t n{}, m{};
    verify_in >> n >> m;
    std::vector<std::int64_t> entered(n);
    std::vector<Index::Interval> stays;
    stays.reserve(m / 2);
    while (m-- > 0)
    {
        std::int64_t time{};
        std::size_t group{};
        verify_in >> time >> group;
        auto &start = entered[--group];
        if (start == 0)
        {
            start = time;
        }
        else
        {
            stays.push_back({group, start, time});
            start = 0;
        }
    }
    std::size_t q{};
    verify_in >> q;
    std::vector<Index::Query> pairs(q);
    for (auto &[a, b] : pairs)
    {
        verify_in >> a >> b;
        --a;
        --b;
    }
    for (auto length : Index(n, stays).intersections(pairs))
    {
        verify_out << length << '\n';
    }
}
