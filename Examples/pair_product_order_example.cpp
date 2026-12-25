// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Pair_Product_Order.cpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    const std::array<std::int64_t, 4> values{3, 3, -4, -2};
    const sirkit::PairProductOrder products(values);
    assert(products.kth_smallest(3) == -6);
    assert(products.kth_largest(1) == 9);
    assert(products.count_at_most(-6) == 4);
    assert(!products.kth_smallest_fast(0));

    const std::vector<std::int64_t> a{-2, 0, 5}, b{-3, 4};
    const sirkit::PairProductOrder pairs(a, b);
    assert(!pairs.empty() && pairs.size() == 6);
    assert(pairs.count_below(0) == 2);
    assert(pairs.count_equal(0) == 2);
    assert(pairs.kth_smallest_fast(4) == 0);
    assert(pairs.kth_largest_fast(2) == 6);
}
