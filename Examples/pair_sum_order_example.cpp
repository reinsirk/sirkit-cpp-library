// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Pair_Sum_Order.cpp"

#include <array>
#include <cassert>

int main()
{
    const std::array<std::int64_t, 4> values{3, 1, 2, 2};
    const sirkit::PairSumOrder order(values);
    assert(order.count_equal(4) == 2);
    assert(order.kth_smallest(1) == 3);
    assert(order.kth_largest(2) == 5);
    assert(order.kth_largest_fast(2) == 5);
    assert(order.sum_largest(3) == 14); // 5 + 5 + 4
    assert(order.sum_smallest(3) == 10);
    assert(!order.sum_smallest(7)); // 異なる添字の組は6組

    const std::array<std::int64_t, 2> scores{1, 4};
    const sirkit::PairSumOrder ordered(scores, scores);
    assert(!ordered.empty() && ordered.size() == 4);
    assert(ordered.sum_largest(3) == 18); // (4+4) + (4+1) + (1+4)
}
