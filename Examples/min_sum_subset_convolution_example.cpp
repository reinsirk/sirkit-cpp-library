// SPDX-License-Identifier: CC0-1.0
#include "../Math/Min_Sum_Subset_Convolution.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    // 仕事を一つも引き受けない、Aだけ、Bだけ、両方の順に料金を並べる。
    const std::array<std::int64_t, 4> f{0, 2, 5, 7}, g{0, 2, 3, 8};
    const auto cost = sirkit::min_sum_subset_convolution(f, g);
    assert((cost == std::vector<std::int64_t>{0, 2, 3, 5}));

    const auto plan = sirkit::min_sum_subset_convolution_with_argmin(f, g);
    assert(plan.values == cost);
    assert(plan.argmin[3] == 1); // Aを左、Bを右に任せる。
    assert(plan.argmin[1] == 0); // Aだけなら同額。左のマスクは小さい方の0。

    // 全員が同じ料金表を使う。空集合は無料なので仕事を任せない人がいてもよい。
    const auto two = sirkit::min_sum_subset_convolution(f, f);
    const auto four = sirkit::min_sum_subset_convolution(two, two);
    assert(two[3] == 7 && four[3] == 7);

    // AとBを合わせて3、Cだけで2。組の順序は決まっていない。
    const std::array<std::int64_t, 8> fee{0, 4, 4, 3, 2, 7, 7, 10};
    auto result = sirkit::min_sum_set_partition(fee);
    assert(result.cost == 5);
    std::sort(result.groups.begin(), result.groups.end());
    assert((result.groups == std::vector<std::size_t>{0b011, 0b100}));
}
