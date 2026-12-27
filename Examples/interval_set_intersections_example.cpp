// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Interval_Set_Intersections.cpp"
#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    using Index = sirkit::IntervalSetIntersections;
    // 3 台の機械の稼働時間。組 2 は未稼働。組 0 の [1,5) と [4,7) は重なる。
    const std::vector<Index::Interval> runs{{0, 4, 7}, {1, 3, 9}, {0, 1, 5}, {0, 8, 10}};
    const Index index(3, runs);
    assert(index.size() == 3 && !index.empty());
    assert(index.length(0) == 8);
    assert(index.length(0, 6, 9) == 2);
    assert(index.length(2) == 0);
    // 同時稼働は [3,7) と [8,9)。
    assert(index.intersection(0, 1) == 5);
    const std::vector<Index::Query> queries{{1, 0}, {0, 2}, {0, 0}, {0, 1}};
    assert(index.intersections(queries) == (std::vector<std::uint64_t>{5, 0, 8, 5}));
}
