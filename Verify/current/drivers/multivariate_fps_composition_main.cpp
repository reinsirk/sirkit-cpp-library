// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t m, k;
    verify_in >> m;
    std::vector<std::uint32_t> outer(m);
    for (auto &value : outer)
    {
        verify_in >> value;
    }
    verify_in >> k;
    std::vector<std::size_t> dimensions(k);
    std::size_t n = 1;
    for (auto &width : dimensions)
    {
        verify_in >> width;
        n *= width;
    }
    std::vector<std::uint32_t> inner(n);
    for (auto &value : inner)
    {
        verify_in >> value;
    }
    const auto c = sirkit::multivariate_fps_compose(dimensions, outer, inner);
    for (std::size_t i = 0; i < n; ++i)
    {
        verify_out << c[i] << (i + 1 == n ? '\n' : ' ');
    }
}
