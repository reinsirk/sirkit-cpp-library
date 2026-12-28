// SPDX-License-Identifier: CC0-1.0
// 参考（色ごとの圧縮木）: https://atcoder.jp/contests/abc340/editorial/9249
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::vector<int> color(n), offset(n + 1);
    for (auto &c : color)
    {
        verify_in >> c;
        ++offset[--c];
    }
    std::vector<std::pair<int, int>> edges(n - 1);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }

    // 各色の終端から逆に詰め、同色の頂点を連続して並べる。
    std::partial_sum(offset.begin(), offset.end(), offset.begin());
    std::vector<int> members(n);
    for (int v = n - 1; v >= 0; --v)
    {
        members[--offset[color[v]]] = v;
    }
    constexpr std::int32_t kMod = 998244353;
    const sirkit::VirtualTree tree(n, edges);
    std::int64_t answer = 0;
    for (int c = 0; c < n; ++c)
    {
        const int count = offset[c + 1] - offset[c];
        if (count)
        {
            const auto group = std::span(members).subspan(offset[c], count);
            answer += sirkit::count_terminal_subtrees(tree.build(group), kMod);
        }
    }
    verify_out << answer % kMod << '\n';
}
