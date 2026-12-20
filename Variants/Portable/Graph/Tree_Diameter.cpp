// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Tree_Diameter.cpp
// 参考（別解・2回の木の走査）: https://ei1333.github.io/luzhiled/snippets/tree/tree-diameter.html
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_diameter.md
//
// API一覧
// TreeDiameterEdge {from,to,weight}: 0始まりの端点と非負のstd::int64_t重みを持つ無向辺。
// TreeDiameterResult {length,path}: 直径の長さと、直径をなすパスの頂点列。
// tree_diameter(n,edges): n頂点の無向木の直径とパスを返す。O(n)時間・領域。
// n=0では{0,{}}、n=1や全辺の重みが0なら{0,{0}}。同じ長さのパスが複数あれば1つを返す。
// 長さがstd::int64_tの範囲を超えるとstd::overflow_error。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_DIAMETER_DEFINED
#define SIRKIT_TREE_DIAMETER_DEFINED

struct TreeDiameterEdge
{
    int from;
    int to;
    std::int64_t weight;
};

struct TreeDiameterResult
{
    std::int64_t length;
    std::vector<int> path;
};

inline TreeDiameterResult tree_diameter(int n, std::span<const TreeDiameterEdge> edges)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0)
    {
        throw std::invalid_argument("tree_diameter: negative vertex count");
    }
#endif
    const auto vertices = static_cast<std::size_t>(n);
#ifndef SKIP_RUNTIME_CHECKS
    if (edges.size() != (vertices == 0 ? 0 : vertices - 1))
    {
        throw std::invalid_argument("tree_diameter: wrong edge count");
    }
#endif
    if (vertices == 0)
    {
        return {0, {}};
    }
    if (vertices == 1)
    {
        return {0, {0}};
    }

    struct State
    {
        int degree = 0;
        int neighbor = 0;
        std::int64_t weight = 0;
        std::int64_t best = 0;
        int child = -1;
        int depth = 1;
    };
    std::vector<State> states(vertices);
    for (const auto &[from, to, weight] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(from) >= vertices || static_cast<std::size_t>(to) >= vertices)
        {
            throw std::out_of_range("tree_diameter: invalid endpoint");
        }
        if (from == to || weight < 0)
        {
            throw std::invalid_argument("tree_diameter: loop or negative weight");
        }
#endif
        ++states[from].degree;
        ++states[to].degree;
        states[from].neighbor ^= to;
        states[to].neighbor ^= from;
        states[from].weight ^= weight;
        states[to].weight ^= weight;
    }

    TreeDiameterResult result{0, {}};
    int left = -1, center = 0, right = -1, path_size = 1;
    [[maybe_unused]] int removed = 0;
    for (int start = 0; start < n; ++start)
    {
        int u = start;
        while (states[u].degree == 1)
        {
            // 残る辺が1本なら、隣接頂点と重みの XOR はその辺の値そのもの。
            auto &leaf = states[u];
            const int v = leaf.neighbor;
            auto &next = states[v];
            leaf.degree = 0;
            --next.degree;
            next.neighbor ^= u;
            next.weight ^= leaf.weight;
            ++removed;

            if (leaf.weight > std::numeric_limits<std::int64_t>::max() - leaf.best - next.best)
            {
                throw std::overflow_error("tree_diameter: path length overflow");
            }
            const auto branch = leaf.best + leaf.weight;
            if (branch + next.best > result.length)
            {
                // v の child は今後変わる。両側とも削除済みの頂点から復元する。
                result.length = branch + next.best;
                left = u;
                center = v;
                right = next.child;
                path_size = leaf.depth + next.depth;
            }
            if (branch > next.best)
            {
                next.best = branch;
                next.child = u;
                next.depth = leaf.depth + 1;
            }
            u = v;
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (removed != n - 1)
    {
        throw std::invalid_argument("tree_diameter: cycle");
    }
#endif
    result.path.reserve(path_size);
    for (int v = left; v != -1; v = states[v].child)
    {
        result.path.push_back(v);
    }
    std::reverse(result.path.begin(), result.path.end());
    result.path.push_back(center);
    for (int v = right; v != -1; v = states[v].child)
    {
        result.path.push_back(v);
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
