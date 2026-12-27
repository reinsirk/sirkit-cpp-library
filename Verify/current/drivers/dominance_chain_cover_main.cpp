// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <utility>
#include <vector>

int main()
{
    int n = 0;
    verify_in >> n;
    std::vector<std::pair<int, int>> points(n);
    for (auto &[u, v] : points)
    {
        int t = 0, x = 0;
        verify_in >> t >> x;
        u = t + x;
        v = t - x;
    }
    verify_out << sirkit::minimum_dominance_chain_count(points) << '\n';
}
