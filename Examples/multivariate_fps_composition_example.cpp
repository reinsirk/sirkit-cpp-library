// SPDX-License-Identifier: CC0-1.0
#include "../Math/Multivariate_FPS_Composition.cpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    // F(t)=1+t^2, G=1+x+2y. Keep 1, x, y, xy, y^2, xy^2.
    const std::vector<std::size_t> dimensions{2, 3};
    const std::vector<std::uint32_t> outer{1, 0, 1};
    const std::vector<std::uint32_t> inner{1, 1, 2, 0, 0, 0};
    const auto answer = sirkit::multivariate_fps_compose(dimensions, outer, inner);
    const std::vector<std::uint32_t> expected{2, 2, 4, 4, 4, 0};
    assert(answer == expected);
}
