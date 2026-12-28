// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Terminal_Subtree_Counts.cpp
// 参考（色ごとの圧縮木）: https://atcoder.jp/contests/abc340/editorial/9249
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/terminal_subtree_counts.md
//
// API一覧
// TerminalSubtreeNode{parent,terminal}: 親の添字と、葉にできるかどうか。根は添字0で親は-1。
// count_terminal_subtrees(nodes,mod=998244353): 葉がすべて許可された頂点である非空の連結部分木を数える。
// 1頂点だけの部分木も、その頂点を葉とみなす。空列は0。戻り値は正のmodで割った余り。
// 親が子より先のランダムアクセス列を渡す。各要素に符号付き整数parentと真偽値に変換できるterminalが必要。
// VirtualTree::build の結果も使える。頂点数nはINT32_MAX以下。O(n+1)時間・追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <span>
#include <concepts>
#include <cstdint>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TERMINAL_SUBTREE_NODE_DEFINED
#define SIRKIT_TERMINAL_SUBTREE_NODE_DEFINED
struct TerminalSubtreeNode
{
    int parent;
    bool terminal;
};
#endif

#ifndef SIRKIT_TERMINAL_SUBTREE_COUNTS_DEFINED
#define SIRKIT_TERMINAL_SUBTREE_COUNTS_DEFINED

template <class Nodes>
    requires std::ranges::random_access_range<const Nodes> && std::ranges::sized_range<const Nodes>
[[nodiscard]] std::int32_t count_terminal_subtrees(const Nodes &nodes, std::int32_t mod = 998244353)
{
    if (mod <= 0)
    {
        throw std::invalid_argument("count_terminal_subtrees: nonpositive modulus");
    }
    const auto size = std::ranges::size(nodes);
    if (size > std::numeric_limits<std::int32_t>::max())
    {
        throw std::length_error("count_terminal_subtrees: too many nodes");
    }
    auto n = static_cast<std::int32_t>(size);
    if (!n)
    {
        return 0;
    }
    const auto a = std::ranges::begin(nodes);
    static_assert(std::signed_integral<decltype(a[0].parent)>);
#ifndef SKIP_RUNTIME_CHECKS
    if (a[0].parent != -1)
    {
        throw std::invalid_argument("count_terminal_subtrees: invalid root");
    }
#endif

    const auto parent_of = [&](std::int32_t i)
    {
        const auto p = a[i].parent;
#ifndef SKIP_RUNTIME_CHECKS
        if (p < 0 || p >= i)
        {
            throw std::invalid_argument("count_terminal_subtrees: invalid parent");
        }
#endif
        return static_cast<std::int32_t>(p);
    };
    const auto allowed = [&](std::int32_t i)
    {
        return static_cast<bool>(a[i].terminal);
    };

    // 3 頂点以下なら必ず道になる。選ぶ両端は同じ頂点でもよい。
    if (n <= 3)
    {
        int count = allowed(0);
        for (int i = 1; i < n; ++i)
        {
#ifndef SKIP_RUNTIME_CHECKS
            (void)parent_of(i);
#endif
            count += allowed(i);
        }
        return count * (count + 1) / 2 % mod;
    }

    // 末尾で同じ親を持つ頂点は、どれも子を持たない。葉にできるものだけ数える。
    const auto parent = parent_of(n - 1);
    std::int32_t leaves = allowed(--n);
    while (n > parent + 1 && a[n - 1].parent == parent)
    {
        leaves += allowed(--n);
    }

    // product[i] は各子について「使わない」か「その子から延ばす」かの選び方の積。
    constexpr std::int32_t kInline = 32;
    std::array<std::uint32_t, kInline> small;
    std::vector<std::uint32_t> large;
    std::span<std::uint32_t> product;
    if (n <= kInline)
    {
        product = std::span(small).first(n);
        std::ranges::fill(product, 1u);
    }
    else
    {
        large.assign(n, 1u);
        product = large;
    }

    // 末尾の各頂点は 1 頂点の部分木を作れるときだけ、親の積を 2 倍にする。
    std::int64_t answer = allowed(parent) * leaves;
    if (leaves < std::numeric_limits<std::uint32_t>::digits)
    {
        product[parent] = std::uint32_t{1} << leaves;
    }
    else
    {
        const auto m = static_cast<std::uint32_t>(mod);
        std::uint64_t base = 2;
        while (leaves)
        {
            if (leaves & 1)
            {
                product[parent] = static_cast<std::uint32_t>((product[parent] * base) % m);
            }
            base = (base * base) % m;
            leaves >>= 1;
        }
    }

    for (auto i = n - 1; i > 0; --i)
    {
        const auto p = parent_of(i);
        // i を使う選び方は、葉にできない場合だけ子を一つも使わない選択を除く。
        const auto factor = std::uint64_t{product[i]} + allowed(i);
        // 親が葉になれない場合は、親が子を一つだけ選ぶ項と相殺する。
        answer += static_cast<std::int64_t>(allowed(p)) * (static_cast<std::int64_t>(factor) - 1);
        // 32 ビットに収まる間は剰余を取らない。積は (2^32-1) * 2^32 以下。
        const auto value = std::uint64_t{product[p]} * factor;
        product[p] = static_cast<std::uint32_t>(value > std::numeric_limits<std::uint32_t>::max()
                                                    ? value % static_cast<std::uint32_t>(mod)
                                                    : value);
    }
    // 根には相殺する親がない。加える値は各頂点で -1 以上 2^32-1 以下。
    answer += static_cast<std::int64_t>(product[0]) + allowed(0) - 1;
    answer %= mod;
    return static_cast<std::int32_t>(answer < 0 ? answer + mod : answer);
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
