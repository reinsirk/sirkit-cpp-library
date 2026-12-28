// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <utility>
#include <vector>

int main()
{
    int n{};
    std::size_t m{};
    verify_in >> n >> m;
    std::vector<std::pair<int, int>> edges(m);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    // 分数頂点被覆の重みを x とすると、各頂点に 2026(1-x) を割り当てられる。
    const int twice_size = sirkit::fractional_vertex_cover_twice_size(n, edges);
    verify_out << 1013 * (2 * n - twice_size) << '\n';
}
