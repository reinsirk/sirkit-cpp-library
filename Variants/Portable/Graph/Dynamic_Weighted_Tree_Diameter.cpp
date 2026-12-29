// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Dynamic_Weighted_Tree_Diameter.cpp
// 参考（辺の重みを更新した後の直径）: https://hsin.hr/ceoi2019/zadaci/day1/diameter.pdf
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_weighted_tree_diameter.md
//
// API一覧
// DynamicDiameterEdge{from,to,weight}: 0始まりの無向辺。重みは非負のstd::int64_t。
// DynamicWeightedTreeDiameter(n,edges): n>=1 の木を構築。時間・領域ともにO(n)。
// size(): 頂点数。edge_weight(id): 入力順で0始まりの辺の重み。ともにO(1)。
// set_edge_weight(id,w): 辺の重みを非負のwに変更。O(log(n+1))。
// diameter(): DynamicDiameterResult{length,from,to}をO(1)で返す。直径0では両端が同じでもよい。
// 直径がint64_tを超えると取得時にoverflow_error。更新は続行できる。
// コピーは独立。ムーブ元は頂点数0となり、diameter()はlogic_error。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_WEIGHTED_TREE_DIAMETER_DEFINED
#define SIRKIT_DYNAMIC_WEIGHTED_TREE_DIAMETER_DEFINED

struct DynamicDiameterEdge
{
    int from, to;
    std::int64_t weight;
};
struct DynamicDiameterResult
{
    std::int64_t length;
    int from, to;
};

class DynamicWeightedTreeDiameter
{
    using Distance = std::uint64_t;
    static constexpr Distance kLimit = std::numeric_limits<std::int64_t>::max();
    // 区間の最小の高さを0とする。leftとrightは両端の高さ。
    // far_left,far_rightは各端から区間内の最遠点までの距離。
    struct Node
    {
        Distance left, right, high, far_left, far_right, best;
        int peak, from_left, from_right, from, to;
    };
    struct Edge
    {
        std::size_t down, up;
        int parent, child;
        std::int64_t weight;
    };
    int n_;
    std::vector<Edge> edges_;
    std::vector<std::vector<Node>> levels_;
    static Node Step(int from, int to, Distance left, Distance right, int peak) noexcept
    {
        const auto w = left + right;
        return {left, right, w, w, w, w, peak, to, from, from, to};
    }
    static Node Merge(const Node &a, const Node &b) noexcept
    {
        // 子区間の直径も親の下界。範囲を超えた区間ではbestだけを使う。
        if ((a.best | b.best) > kLimit)
        {
            Node large{};
            large.best = kLimit + 1;
            return large;
        }
        Node c = a.best >= b.best ? a : b;
        // 最低点が左区間にある場合と右区間にある場合。
        const auto rise_a = a.high - a.right;
        const auto rise_b = b.high - b.left;
        auto consider = [&](Distance value, int from, int to)
        {
            if (value > c.best)
            {
                c.best = value;
                c.from = from;
                c.to = to;
            }
        };
        consider(a.far_right + rise_b, a.from_right, b.peak);
        consider(b.far_left + rise_a, a.peak, b.from_left);
        if (c.best > kLimit)
        {
            return c;
        }

        const auto boundary = std::max(a.right, b.left);
        const auto shift_a = boundary - a.right;
        const auto shift_b = boundary - b.left;
        c.left = a.left + shift_a;
        c.right = b.right + shift_b;
        c.high = boundary + std::max(rise_a, rise_b);
        c.peak = rise_a >= rise_b ? a.peak : b.peak;
        // 反対側の最遠点への道が境界を通る場合と、手前で分かれる場合を比べる。
        c.far_left = a.far_left;
        c.from_left = a.from_left;
        c.far_right = b.far_right;
        c.from_right = b.from_right;
        auto extend = [](Distance &best, int &vertex, Distance span, Distance rise, int peak, Distance other, Distance added, Distance removed, int endpoint)
        {
            if (span + rise > best)
            {
                best = span + rise;
                vertex = peak;
            }
            // 引き算を比較の後に回す。比較の両辺は最大でも2*INT64_MAX。
            if (other + added > best + removed)
            {
                best = other + added - removed;
                vertex = endpoint;
            }
        };
        extend(c.far_left, c.from_left, a.left + a.right, rise_b, b.peak, b.far_left, a.left, a.right, b.from_left);
        extend(c.far_right, c.from_right, b.left + b.right, rise_a, a.peak, a.far_right, b.right, b.left, a.from_right);
        return c;
    }
    void WriteSteps(const Edge &e) noexcept
    {
        const auto w = static_cast<Distance>(e.weight);
        levels_[0][e.down] = Step(e.parent, e.child, 0, w, e.child);
        levels_[0][e.up] = Step(e.child, e.parent, w, 0, e.child);
    }
    void Pull(std::size_t level, std::size_t i) noexcept
    {
        const auto &row = levels_[level - 1];
        levels_[level][i] = 2 * i + 1 < row.size() ? Merge(row[2 * i], row[2 * i + 1]) : row[2 * i];
    }
    void CheckEdge(int id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(id) >= edges_.size())
        {
            throw std::out_of_range("DynamicWeightedTreeDiameter: edge");
        }
#else
        (void)id;
#endif
    }
    static void CheckWeight(std::int64_t w)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (w < 0)
        {
            throw std::invalid_argument("DynamicWeightedTreeDiameter: negative weight");
        }
#else
        (void)w;
#endif
    }

public:
    DynamicWeightedTreeDiameter(int n, const std::vector<DynamicDiameterEdge> &edges)
        : n_(n)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 1 || edges.size() != static_cast<std::size_t>(n - 1))
        {
            throw std::invalid_argument("DynamicWeightedTreeDiameter: size");
        }
#endif
        edges_.resize(edges.size());
        levels_.emplace_back(edges.size() * 2 + 1);
        levels_[0][0] = Node{};
        {
            struct Arc
            {
                int to, id;
            };
            std::vector<std::vector<Arc>> adj(n);
            for (int id = 0; id < n - 1; ++id)
            {
                const auto [u, v, w] = edges[id];
#ifndef SKIP_RUNTIME_CHECKS
                if (static_cast<unsigned>(u) >= static_cast<unsigned>(n) || static_cast<unsigned>(v) >= static_cast<unsigned>(n))
                {
                    throw std::out_of_range("DynamicWeightedTreeDiameter: vertex");
                }
#endif
                CheckWeight(w);
                adj[u].push_back({v, id});
                adj[v].push_back({u, id});
            }
            // 親辺だけを飛ばし、往路と復路の位置を辺ごとに保存する。
            std::vector<int> incoming(n, -1);
            std::size_t pos = 1;
            int v = 0;
            for (;;)
            {
                if (!adj[v].empty())
                {
                    const auto [u, id] = adj[v].back();
                    adj[v].pop_back();
                    if (id == incoming[v])
                    {
                        continue;
                    }
#ifndef SKIP_RUNTIME_CHECKS
                    if (u == 0 || incoming[u] != -1)
                    {
                        throw std::invalid_argument("DynamicWeightedTreeDiameter: cycle");
                    }
#endif
                    incoming[u] = id;
                    edges_[id] = {pos++, 0, v, u, edges[id].weight};
                    v = u;
                }
                else
                {
                    if (v == 0)
                    {
                        break;
                    }
                    auto &e = edges_[incoming[v]];
                    e.up = pos++;
                    WriteSteps(e);
                    v = e.parent;
                }
            }
#ifndef SKIP_RUNTIME_CHECKS
            if (pos != levels_[0].size())
            {
                throw std::invalid_argument("DynamicWeightedTreeDiameter: disconnected");
            }
#endif
        }
        while (levels_.back().size() > 1)
        {
            const auto width = (levels_.back().size() + 1) / 2;
            levels_.emplace_back(width);
            for (std::size_t i = 0; i < width; ++i)
            {
                Pull(levels_.size() - 1, i);
            }
        }
    }
    DynamicWeightedTreeDiameter(const DynamicWeightedTreeDiameter &) = default;
    DynamicWeightedTreeDiameter(DynamicWeightedTreeDiameter &&other) noexcept
        : n_(std::exchange(other.n_, 0)), edges_(std::move(other.edges_)), levels_(std::move(other.levels_))
    {
        other.edges_.clear();
    }
    DynamicWeightedTreeDiameter &operator=(DynamicWeightedTreeDiameter other) noexcept
    {
        std::swap(n_, other.n_);
        edges_.swap(other.edges_);
        levels_.swap(other.levels_);
        return *this;
    }
    [[nodiscard]] int size() const noexcept
    {
        return n_;
    }
    [[nodiscard]] std::int64_t edge_weight(int id) const
    {
        CheckEdge(id);
        return edges_[id].weight;
    }
    void set_edge_weight(int id, std::int64_t w)
    {
        CheckEdge(id);
        CheckWeight(w);
        auto &e = edges_[id];
        e.weight = w;
        WriteSteps(e);
        auto a = e.down, b = e.up;
        for (std::size_t level = 1; level < levels_.size(); ++level)
        {
            a /= 2;
            b /= 2;
            Pull(level, a);
            if (a != b)
            {
                Pull(level, b);
            }
        }
    }
    [[nodiscard]] DynamicDiameterResult diameter() const
    {
        if (n_ == 0)
        {
            throw std::logic_error("DynamicWeightedTreeDiameter: empty");
        }
        const auto &root = levels_.back()[0];
        if (root.best > kLimit)
        {
            throw std::overflow_error("DynamicWeightedTreeDiameter: diameter");
        }
        return {static_cast<std::int64_t>(root.best), root.from, root.to};
    }
};
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
