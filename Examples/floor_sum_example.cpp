// SPDX-License-Identifier: CC0-1.0
#include "../Math/Floor_Sum.cpp"
#include <cassert>

int main()
{
    assert(sirkit::sum_floor_linear(4, 3, 2, 1) == 4);
    const auto result = sirkit::floor_sum_moments(4, 3, 2, 1); // q = {0, 1, 1, 2}
    assert(result.sum == 4);
    assert(result.index_weighted == 9);
    assert(result.pairs == 1);
    assert(result.sum_of_squares() == 6);

    assert(sirkit::sum_floor_linear(2, 3, -1, 0) == -1);
    assert(sirkit::min_of_mod_of_linear(4, 7, 2, 3) == 0);
}
