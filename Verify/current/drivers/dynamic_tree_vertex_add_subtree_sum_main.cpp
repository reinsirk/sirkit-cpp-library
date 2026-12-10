// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n, q;
    verify_in >> n >> q;
    std::vector<std::int64_t> initial(n);
    for (auto &value : initial)
    {
        verify_in >> value;
    }
    std::vector<std::pair<int, int>> edges(n - 1);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
    }
    EulerTourTree<> forest(n, initial, edges);
    for (int i = 0; i < q; ++i)
    {
        int type;
        verify_in >> type;
        if (type == 0)
        {
            int u, v, w, x;
            verify_in >> u >> v >> w >> x;
            static_cast<void>(forest.cut(u, v));
            static_cast<void>(forest.link(w, x));
        }
        else if (type == 1)
        {
            int v;
            std::int64_t delta = 0;
            verify_in >> v >> delta;
            forest.add(v, delta);
        }
        else
        {
            int v, p;
            verify_in >> v >> p;
            verify_out << *forest.subtree_sum(v, p) << '\n';
        }
    }
}
