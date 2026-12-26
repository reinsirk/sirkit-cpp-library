// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Three_Sum.cpp"
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

int main()
{
    const std::array<std::int64_t, 5> a{4, -2, 7, 4, 9};
    const auto indices = sirkit::three_sum_indices(a, 6);
    assert((indices && *indices == std::array<std::size_t, 3>{0, 1, 3}));
    assert(!sirkit::has_three_sum(a));
}
