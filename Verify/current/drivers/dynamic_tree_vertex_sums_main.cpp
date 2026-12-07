// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n{}, q{};
    if (!(verify_in >> n >> q))
    {
        return 0;
    }
    std::vector<std::int64_t> weights(n);
    for (auto &weight : weights)
    {
        verify_in >> weight;
    }
    std::vector<std::pair<int, int>> edges(n - 1);
    for (auto &[from, to] : edges)
    {
        verify_in >> from >> to;
    }
    sirkit::DynamicTreeVertexSums sums(weights, edges);
    for (int i = 0; i < q; ++i)
    {
        int type{}, u{};
        verify_in >> type >> u;
        if (type == 0)
        {
            std::int64_t amount{};
            verify_in >> amount;
            sums.add_weight(u, amount);
        }
        else
        {
            int v{};
            verify_in >> v;
            verify_out << *sums.path_sum(u, v) << '\n';
        }
    }
}
