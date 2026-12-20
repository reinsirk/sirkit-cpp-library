// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Tree_Diameter_Partition.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_diameter_partition.md
//
// API一覧
// minimum_tree_diameter_partition(n,edges,r): 重みなしの森を直径がそれぞれr以下の木に分割。
//   頂点は0始まり、無向辺は1回ずつ。rは非負で距離は辺数。時間・領域O(n+1)。
//   TreeDiameterPartition{components,cut_edges}: 最小成分数と削除する辺の入力添字。空なら0成分。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_DIAMETER_PARTITION_DEFINED
#define SIRKIT_TREE_DIAMETER_PARTITION_DEFINED

struct TreeDiameterPartition
{
    int components;
    std::vector<int> cut_edges;
};

inline TreeDiameterPartition minimum_tree_diameter_partition(
    int n, std::span<const std::pair<int, int>> edges, int r)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0 || r < 0 || edges.size() > static_cast<std::size_t>(n))
        throw std::invalid_argument("expected a forest and a nonnegative diameter");
#endif
    struct State
    {
        int degree = 0, incident_xor = 0, height = 0, deepest_edge = -1;
    };
    std::vector<State> state(n);
    const int m = static_cast<int>(edges.size());
    for (int id = 0; id < m; ++id)
    {
        auto [u, v] = edges[id];
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
            throw std::out_of_range("invalid forest endpoint");
        if (u == v)
            throw std::invalid_argument("self loop");
#endif
        for (int x : {u, v})
        {
            ++state[x].degree;
            state[x].incident_xor ^= id;
        }
    }

    std::vector<int> leaves;
    leaves.reserve(n);
    for (int i = 0; i < n; ++i)
        if (state[i].degree == 1) leaves.push_back(i);

    TreeDiameterPartition result{n - m, {}};
    [[maybe_unused]] int remaining = m;
    for (std::size_t i = 0; i < leaves.size(); ++i)
    {
        const int v = leaves[i];
        const auto &leaf = state[v];
        if (leaf.degree == 0) continue;
        // A leaf has exactly one unprocessed edge.
        const int id = leaf.incident_xor;
        const auto [a, b] = edges[id];
        const int u = a ^ b ^ v;
        auto &parent = state[u];
        --remaining;
        parent.incident_xor ^= id;
        if (--parent.degree == 1) leaves.push_back(u);

        const int height = leaf.height + 1;
        if (height > r - parent.height)
        {
            if (height >= parent.height)
            {
                result.cut_edges.push_back(id);
                continue;
            }
            // All other retained branches are shorter than the new one.
            result.cut_edges.push_back(parent.deepest_edge);
        }
        else if (height <= parent.height) continue;
        parent.height = height;
        parent.deepest_edge = id;
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (remaining != 0) throw std::invalid_argument("cycle in forest");
#endif
    result.components += static_cast<int>(result.cut_edges.size());
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
