// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Tree_Path_Coverage.cpp
// 参考（根からのパスが覆う辺の重み）: https://atcoder.jp/contests/abc369/editorial/10843
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_path_coverage.md
//
// API一覧
// TreePathCoverageEdge{from,to,weight=1}: 0始まりの無向辺。重みは非負のint64_t。
// maximum_tree_path_coverage(n,edges,root=0,rewards={}): 根から選んだ各頂点までのパスの和集合を最適化。
// 辺の重みを1度ずつ数え、選んだ頂点だけの利得を加える。利得は長さnのint64_t列。省略時は全て0。
// TreePathCoverage{scores,order}: scores[k]は異なるk頂点を選ぶ最大値。orderの先頭k頂点がこれを達成。
// 根も選べる。n=0なら根を0とする。最大値がint64_tを超えるか下回るとoverflow_error。
// 64ビット固定でO(n+1)時間・領域。再帰なし。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_PATH_COVERAGE_DEFINED
#define SIRKIT_TREE_PATH_COVERAGE_DEFINED

struct TreePathCoverageEdge
{
    int from, to;
    std::int64_t weight = 1;
};

struct TreePathCoverage
{
    std::vector<std::int64_t> scores;
    std::vector<int> order;
};

[[nodiscard]] inline TreePathCoverage maximum_tree_path_coverage(int n, std::span<const TreePathCoverageEdge> edges,
                                                                 int root = 0, std::span<const std::int64_t> rewards = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0 || edges.size() != static_cast<std::size_t>(n == 0 ? 0 : n - 1) || (!rewards.empty() && rewards.size() != static_cast<std::size_t>(n)))
    {
        throw std::invalid_argument("maximum_tree_path_coverage: inconsistent sizes");
    }
    if (root < 0 || root >= std::max(n, 1))
    {
        throw std::out_of_range("maximum_tree_path_coverage: invalid root");
    }
#endif
    if (n == 0)
    {
        return {{0}, {}};
    }

    using Value = std::int64_t;
    constexpr auto kMin = std::numeric_limits<Value>::min();
    constexpr auto kMax = std::numeric_limits<Value>::max();
    std::vector<Value> gain(n);
    std::copy(rewards.begin(), rewards.end(), gain.begin());
    const auto better = [&](int x, int y)
    {
        return gain[x] == gain[y] ? x < y : gain[x] > gain[y];
    };

    // 葉を処理するキューは、後で答えの順列に使い回す。
    std::vector<int> order(n);
    int leaves;
    {
        // 葉から順に除く。残りの次数が1なら、隣接する頂点番号と辺の重みをXORから取り出せる。
        struct Node
        {
            int degree, neighbor_xor, best;
            Value weight_xor;
        };
        std::vector<Node> nodes(n);
        for (int i = 0; i < n - 1; ++i)
        {
            const auto [u, v, w] = edges[i];
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n)
            {
                throw std::out_of_range("maximum_tree_path_coverage: invalid endpoint");
            }
            if (u == v || w < 0)
            {
                throw std::invalid_argument("maximum_tree_path_coverage: loop or negative weight");
            }
#endif
            ++nodes[u].degree;
            ++nodes[v].degree;
            nodes[u].neighbor_xor ^= v;
            nodes[u].weight_xor ^= w;
            nodes[v].neighbor_xor ^= u;
            nodes[v].weight_xor ^= w;
        }
        int tail = 0;
        for (int v = 0; v < n; ++v)
        {
            nodes[v].best = v;
            if (nodes[v].degree == 1 && v != root)
            {
                order[tail++] = v;
            }
        }
        leaves = tail;
        for (int head = 0; head < tail; ++head)
        {
            const int v = order[head];
            const auto [degree, parent, best, w] = nodes[v];
#ifndef SKIP_RUNTIME_CHECKS
            if (degree != 1)
            {
                throw std::invalid_argument("maximum_tree_path_coverage: disconnected");
            }
#endif
            // 部分木から最初の1個を選ぶときだけ、親辺の分も得られる。
            if (gain[best] > kMax - w)
            {
                throw std::overflow_error("maximum_tree_path_coverage: gain overflow");
            }
            gain[best] += w;
            auto &next = nodes[parent];
            if (better(best, next.best))
            {
                next.best = best;
            }
            next.neighbor_xor ^= v;
            next.weight_xor ^= w;
            if (--next.degree == 1 && parent != root)
            {
                order[tail++] = parent;
            }
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (tail != n - 1)
        {
            throw std::invalid_argument("maximum_tree_path_coverage: cycle");
        }
#endif
    }

    // 同じ利得なら頂点番号の小さい順。部分木で代表を決めた順序と合わせる。
    std::iota(order.begin(), order.end(), 0);
    constexpr int kSmall = 128;
    if (n <= kSmall)
    {
        std::sort(order.begin(), order.end(), better);
    }
    else if (rewards.empty() && leaves <= kSmall)
    {
        // 正の増分を持つ頂点は、互いに異なる葉を1つずつ割り当てられる。
        // 正の分だけを並べ、残りは頂点番号の順に埋める。
        int active = 0;
        for (int v = 0; v < n; ++v)
        {
            if (gain[v] != 0)
            {
                order[active++] = v;
            }
        }
        std::sort(order.begin(), order.begin() + active, better);
        for (int v = 0; v < n; ++v)
        {
            if (gain[v] == 0)
            {
                order[active++] = v;
            }
        }
    }
    else
    {
        // 符号ビット以外の反転で符号付き降順を符号なし昇順に変える。
        const auto key = [&](int v)
        {
            return static_cast<std::uint64_t>(gain[v]) ^ kMax;
        };
        std::uint64_t different = 0;
        for (int v = 1; v < n; ++v)
        {
            different |= key(v) ^ key(0);
        }
        std::vector<int> scratch(n);
        for (unsigned shift = 0; different != 0; shift += 8, different >>= 8)
        {
            if ((different & 255) == 0)
            {
                continue;
            }
            std::array<int, 256> counts{};
            const auto digit = [&](int v)
            {
                return (key(v) >> shift) & 255;
            };
            for (int v = 0; v < n; ++v)
            {
                ++counts[digit(v)];
            }
            int offset = 0;
            for (int &count : counts)
            {
                const int frequency = count;
                count = offset;
                offset += frequency;
            }
            for (int v : order)
            {
                scratch[counts[digit(v)]++] = v;
            }
            order.swap(scratch);
        }
    }
    std::vector<Value> scores;
    scores.reserve(static_cast<std::size_t>(n) + 1);
    scores.push_back(0);
    for (int v : order)
    {
        const auto sum = scores.back(), add = gain[v];
        if (add >= 0 ? sum > kMax - add : sum < kMin - add)
        {
            throw std::overflow_error("maximum_tree_path_coverage: score overflow");
        }
        scores.push_back(sum + add);
    }
    return {std::move(scores), std::move(order)};
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
