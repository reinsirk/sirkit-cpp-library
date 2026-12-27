// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Subarray_Median_Order.cpp"

#include <array>
#include <cassert>

int main()
{
    using Side = sirkit::SubarrayMedianSide;
    const std::array values{10, 30, 20};
    assert(sirkit::count_subarray_medians_at_least(values, 30) == 3);
    assert(sirkit::kth_subarray_median(values, 4) == 30);
    assert(sirkit::kth_subarray_median(values, 4, Side::lower) == 20);

    // 長さが2か3の区間に限る。上側中央値は30, 30, 20、下側は10, 20, 20。
    assert(sirkit::count_subarray_medians_at_least(values, 30, 2, 3) == 2);
    assert(sirkit::kth_subarray_median(values, 2, 2, 3) == 30);
    assert(sirkit::kth_subarray_median(values, 2, 2, 3, Side::lower) == 20);

    // 同じ下限と上限を指定すると長さが固定される。
    assert(sirkit::count_subarray_medians_at_least(values, 20, 2, 2, Side::lower) == 1);
    assert(!sirkit::kth_subarray_median(values, 3, 2, 2));
}
