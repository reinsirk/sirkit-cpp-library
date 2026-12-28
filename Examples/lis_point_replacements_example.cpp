// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/LIS_Point_Replacements.cpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <utility>
#include <vector>

int main()
{
    const std::array a{1, 3, 2, 5};
    using Edit = std::pair<int, int>;
    const std::array edits{Edit{2, 4}, Edit{0, 6}, Edit{2, 2}, Edit{1, 2}};

    const auto strict = sirkit::lis_point_replacement_lengths(a, edits);
    assert((strict == std::vector<std::size_t>{4, 2, 3, 3}));

    const auto weak = sirkit::lis_point_replacement_lengths<false>(a, edits);
    assert((weak == std::vector<std::size_t>{4, 2, 3, 4}));
}
