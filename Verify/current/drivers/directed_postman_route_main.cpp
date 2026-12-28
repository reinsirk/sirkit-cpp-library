// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <vector>

int main()
{
    int tests{};
    verify_in >> tests;
    while (tests-- > 0)
    {
        int n{};
        verify_in >> n;
        std::vector<sirkit::DirectedPostmanEdge> edges;
        edges.reserve(2 * n);
        for (int u = 0; u < n; ++u)
        {
            int a{}, b{};
            verify_in >> a >> b;
            edges.push_back({u, a - 1, 1});
            edges.push_back({u, b - 1, 1});
        }
        const auto plan = sirkit::minimum_directed_postman_plan(n, edges);
        verify_out << (plan ? plan->cost : -1) << '\n';
    }
}
