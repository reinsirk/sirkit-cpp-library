// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <vector>

int main()
{
    int n{}, m{};
    verify_in >> n >> m;
    sirkit::PartiallyPersistentUnionFind uf(n);
    std::vector<int> edge_number{0};
    edge_number.reserve(n);
    for (int i = 1; i <= m; ++i)
    {
        int u{}, v{};
        verify_in >> u >> v;
        if (uf.unite(u - 1, v - 1))
        {
            edge_number.push_back(i);
        }
    }
    int q{};
    verify_in >> q;
    while (q--)
    {
        int a{}, b{}, k{};
        verify_in >> a >> b >> k;
        const auto t = uf.first_union_size_at_least(a - 1, b - 1, k);
        verify_out << edge_number[*t] << '\n';
    }
}
