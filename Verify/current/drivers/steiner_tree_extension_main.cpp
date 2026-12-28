// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <numeric>
#include <vector>

int main()
{
    int n{}, m{}, k{};
    verify_in >> n >> m >> k;
    std::vector<sirkit::SteinerTreeEdge> edges(m);
    for (auto &[from, to, weight] : edges)
    {
        verify_in >> from >> to >> weight;
        --from;
        --to;
    }
    std::vector<int> fixed(k - 1);
    std::iota(fixed.begin(), fixed.end(), 0);
    const sirkit::SteinerTreeExtension extension(n, edges, fixed);
    for (int v = k - 1; v < n; ++v)
    {
        verify_out << extension.cost(v).value() << '\n';
    }
}
