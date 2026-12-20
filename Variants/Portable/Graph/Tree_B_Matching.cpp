// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Tree_B_Matching.cpp
// 参考（親辺を残す木DP）: https://atcoder.jp/contests/abc259/editorial/4296
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_b_matching.md
//
// API一覧
// maximum_weight_tree_b_matching(max_degree,edges): 各頂点の選択次数をmax_degree以下にして、辺重みの和を最大化。
// TreeBMatchingEdge{from,to,weight}: 頂点は0始まり、辺の重みは符号付き64ビット。
// TreeBMatchingResult{weight,edge_ids}: 最大値と、選んだ辺の入力添字。辺を選ばない解も許す。
// 非負の次数上限と無向木を渡す。空木・1頂点では重み0と空の辺列。最適値のint64_t超過はoverflow_error。
// 根を頂点0とし、利得の同点は辺番号の小さい順。返す列の順序は未規定。
// 親辺を使う場合の損失を葉から計算。非再帰。固定幅整数で最悪O(n+1)時間・領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_B_MATCHING_DEFINED
#define SIRKIT_TREE_B_MATCHING_DEFINED

struct TreeBMatchingEdge
{
    int from;
    int to;
    std::int64_t weight;
};

struct TreeBMatchingResult
{
    std::int64_t weight;
    std::vector<std::size_t> edge_ids;
};

namespace detail
{
inline void check_tree_b_matching_size(std::size_t n, std::size_t m)
{
    // 非空の木は m = n-1 が最大の頂点番号。辺番号と次数は unsigned に収まる。
    if (m != n - static_cast<std::size_t>(n != 0) || !std::in_range<int>(m))
    {
        throw std::invalid_argument("maximum_weight_tree_b_matching: invalid tree size");
    }
}

struct TreeBMatchingGain
{
    std::int64_t value;
    unsigned edge;
};

// 先頭 count 個が上位、count 番目がその中で最後の候補になるように分ける。
inline void tree_b_matching_select(std::span<TreeBMatchingGain> group, std::size_t count)
{
    const auto before = [](const auto &a, const auto &b)
    {
        return a.value != b.value ? a.value > b.value : a.edge < b.edge;
    };
    if (count == 1)
    {
        std::iter_swap(group.begin(), std::min_element(group.begin(), group.end(), before));
        return;
    }
    if (count == group.size())
    {
        std::iter_swap(group.end() - 1, std::max_element(group.begin(), group.end(), before));
        return;
    }

    // 共通の上位ビットを飛ばし、次の最大8ビットで境界を含む組だけを残す。
    // キーが同じなら次のキーへ。小さい組は最後にまとめて整列する。
    const auto narrow = [&](auto key)
    {
        while (group.size() > 16)
        {
            auto low = key(group.front()), high = low;
            for (const auto &item : group)
            {
                low = std::min(low, key(item));
                high = std::max(high, key(item));
            }
            if (low == high)
            {
                break;
            }
            const auto shift = std::max(0, static_cast<int>(std::bit_width(low ^ high)) - 8);
            const auto digit = [&](const auto &item) { return (key(item) >> shift) & 255u; };
            std::array<unsigned, 256> freq{};
            for (const auto &item : group)
            {
                ++freq[digit(item)];
            }
            unsigned d = 255;
            while (freq[d] < count)
            {
                count -= freq[d--];
            }
            const auto split = std::partition(group.begin(), group.end(), [&](const auto &item)
                                              { return digit(item) > d; });
            std::partition(split, group.end(), [&](const auto &item)
                           { return digit(item) == d; });
            group = group.subspan(static_cast<std::size_t>(split - group.begin()), freq[d]);
        }
    };
    narrow([](const auto &item) { return static_cast<std::uint64_t>(item.value); });
    narrow([](const auto &item) { return ~item.edge; });
    std::sort(group.begin(), group.end(), before);
}

struct TreeBMatchingNode
{
    // 残る辺の重み・番号・隣接点の XOR。葉なら親辺1本の情報が得られる。
    std::int64_t weight = 0;
    unsigned degree = 0;
    unsigned edge = 0;
    int neighbor = 0;
    // 正の利得を持つ子のリスト。葉を外した後は weight に利得、head に次の子を置く。
    int head = -1;
};
} // namespace detail

inline TreeBMatchingResult maximum_weight_tree_b_matching(
    std::span<const int> max_degree, std::span<const TreeBMatchingEdge> edges)
{
    const auto n = max_degree.size();
    detail::check_tree_b_matching_size(n, edges.size());
    if (n == 0)
    {
        return {0, {}};
    }
    std::vector<detail::TreeBMatchingNode> nodes(n);
    unsigned largest_degree = 0;
    for (unsigned i = 0; i < edges.size(); ++i)
    {
        const auto &[u, v, w] = edges[i];
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || static_cast<std::size_t>(u) >= n || v < 0 || static_cast<std::size_t>(v) >= n)
        {
            throw std::out_of_range("maximum_weight_tree_b_matching: vertex out of range");
        }
#endif
        largest_degree = std::max(largest_degree, ++nodes[u].degree);
        largest_degree = std::max(largest_degree, ++nodes[v].degree);
        nodes[u].edge ^= i;
        nodes[v].edge ^= i;
        nodes[u].neighbor ^= v;
        nodes[v].neighbor ^= u;
        nodes[u].weight ^= w;
        nodes[v].weight ^= w;
    }

    // blocked_by[e] は e を外す条件になる親辺。always は決して選ばれない番兵。
    constexpr unsigned kSkip = std::numeric_limits<unsigned>::max();
    const auto always = static_cast<unsigned>(edges.size());
    std::vector<unsigned> blocked_by(n, kSkip);
    std::vector<detail::TreeBMatchingGain> gains;
    gains.reserve(largest_degree);
    const auto solve = [&](const detail::TreeBMatchingNode &node, int cap) -> std::int64_t
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (cap < 0)
        {
            throw std::invalid_argument("maximum_weight_tree_b_matching: negative degree limit");
        }
#endif
        if (cap == 0 || node.head == -1)
        {
            return 0;
        }
        const auto &first = nodes[node.head];
        if (first.head == -1)
        {
            blocked_by[first.edge] = cap == 1 ? node.edge : always;
            return cap == 1 ? first.weight : 0;
        }

        gains.clear();
        for (auto i = node.head; i != -1; i = nodes[i].head)
        {
            gains.push_back({nodes[i].weight, nodes[i].edge});
        }
        const auto limit = static_cast<std::size_t>(cap);
        auto unconditional = gains.size();
        std::int64_t penalty = 0;
        if (gains.size() >= limit)
        {
            detail::tree_b_matching_select(gains, limit);
            // 親辺を使うと、採用候補のうち最後の1本だけを諦める。
            unconditional = limit - 1;
            blocked_by[gains[unconditional].edge] = node.edge;
            penalty = gains[unconditional].value;
        }
        for (std::size_t i = 0; i < unconditional; ++i)
        {
            blocked_by[gains[i].edge] = always;
        }
        return penalty;
    };

    std::vector<unsigned> order;
    order.reserve(edges.size());
    for (std::size_t start = 1; start < n; ++start)
    {
        auto v = static_cast<int>(start);
        while (v != 0 && nodes[v].degree == 1)
        {
            auto &leaf = nodes[v];
            const auto u = leaf.neighbor;
            auto &parent = nodes[u];
            leaf.degree = 0;
            order.push_back(leaf.edge);
            --parent.degree;
            parent.edge ^= leaf.edge;
            parent.neighbor ^= v;
            parent.weight ^= leaf.weight;

            const auto penalty = solve(leaf, max_degree[v]);
            if (max_degree[v] != 0 && leaf.weight > penalty)
            {
                leaf.weight -= penalty;
                leaf.head = parent.head;
                parent.head = v;
            }
            v = u;
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (order.size() != edges.size())
    {
        throw std::invalid_argument("maximum_weight_tree_b_matching: graph is not a tree");
    }
#endif
    nodes[0].edge = always;
    solve(nodes[0], max_degree[0]);

    // 葉を外した順の逆に見れば、親辺の採否は確定している。
    TreeBMatchingResult result{0, {}};
    result.edge_ids.reserve(edges.size());
    for (auto it = order.rbegin(); it != order.rend(); ++it)
    {
        const auto id = *it;
        if (blocked_by[id] == kSkip)
        {
            continue;
        }
        if (blocked_by[blocked_by[id]] != kSkip)
        {
            blocked_by[id] = kSkip;
            continue;
        }
        // 正の利得を持つ辺だけを選ぶため、和は単調に増える。
        const auto w = edges[id].weight;
        if (w > std::numeric_limits<std::int64_t>::max() - result.weight)
        {
            throw std::overflow_error("maximum_weight_tree_b_matching: optimal weight does not fit int64_t");
        }
        result.weight += w;
        result.edge_ids.push_back(id);
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
