// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <vector>

int main()
{
    constexpr std::int64_t mod = 998244353;
    int n{}, x{}, q{};
    verify_in >> n >> x >> q;
    sirkit::PartiallyPersistentConnectivity uf(n);
    std::vector<int> weights{0};
    weights.reserve(n);
    std::vector<std::int64_t> totals(n);
    while (q--)
    {
        int type{};
        verify_in >> type;
        if (type == 1)
        {
            int v{}, w{};
            verify_in >> v >> w;
            if (uf.unite(x, v,
                         [&](int a, int b)
                         {
                             const auto extra = std::int64_t{w} * uf.size(a) % mod * uf.size(b) % mod;
                             totals[a] = (totals[a] + totals[b] + extra) % mod;
                         }))
            {
                weights.push_back(w);
            }
        }
        else if (type == 2)
        {
            int u{}, v{};
            verify_in >> u >> v;
            if (const auto t = uf.first_connected(u, v))
            {
                verify_out << weights[*t] << '\n';
                x = (x + weights[*t]) % n;
            }
            else
            {
                verify_out << -1 << '\n';
            }
        }
        else if (type == 3)
        {
            int v{};
            verify_in >> v;
            verify_out << totals[uf.root(v)] << '\n';
        }
        else
        {
            int delta{};
            verify_in >> delta;
            x = (x + delta) % n;
        }
    }
}
