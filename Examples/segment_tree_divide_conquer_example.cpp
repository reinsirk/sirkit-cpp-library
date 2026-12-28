// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Segment_Tree_Divide_Conquer.cpp"

#include <algorithm>
#include <cassert>
#include <vector>

int main()
{
    sirkit::SegmentTreeDivideConquer<int> timeline(5);
    timeline.reserve(3);
    timeline.add(0, 3, 4);
    timeline.add(2, 5, 7);
    timeline.add(3, 4, -2);
    assert(timeline.size() == 3);

    int sum = 0;
    std::vector<int> sums(timeline.time_count());
    timeline.run([&](int x) { sum += x; },
                 [&](int x) { sum -= x; },
                 [&](int t) { sums[t] = sum; });
    assert((sums == std::vector{4, 4, 11, 5, 7}));
    assert(sum == 0);

    int maximum = 0;
    std::vector<int> maxima;
    timeline.run_with_rollback([&] { return maximum; },
                               [&](int x) { maximum = std::max(maximum, x); },
                               [&](int saved) { maximum = saved; },
                               [&](int) { maxima.push_back(maximum); });
    assert((maxima == std::vector{4, 4, 7, 7, 7}));
    assert(maximum == 0);

    timeline.clear();
    assert(timeline.size() == 0 && timeline.time_count() == 5);
}
