// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Euclidean_MST_3D.cpp
// 参考（Borůvka法と同一成分の部分木の除外）: Prokopenko, Sao, Lebrun-Grandié,
// A single-tree algorithm to compute the Euclidean minimum spanning tree on GPUs
// https://doi.org/10.1145/3545008.3546185 。整数点を扱う逐次版として独自実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/euclidean_mst_3d.md
//
// API一覧
// EuclideanMstPoint3D{x,y,z}: 各座標の絶対値が10^9以下の3次元整数点。
// euclidean_mst_3d(points): ユークリッド距離の総和が最小の全域木を返す。0点・1点なら空。
// EuclideanMst3DEdge{from,to,distance_squared}: 元の点の0始まり添字と距離の二乗。
// 重複点も別の頂点とする。from < toとし、(distance_squared,from,to)の辞書順で辺を選んで返す。
// 範囲外の座標はstd::out_of_range。SKIP_RUNTIME_CHECKSを定義した場合も座標の制約を守る。
// 点数をnとして最悪O(1+n^2 log(n+1))時間・O(n+1)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_EUCLIDEAN_MST_POINT_3D_DEFINED
#define SIRKIT_EUCLIDEAN_MST_POINT_3D_DEFINED
struct EuclideanMstPoint3D
{
    std::int64_t x, y, z;
};
#endif

#ifndef SIRKIT_EUCLIDEAN_MST_3D_EDGE_DEFINED
#define SIRKIT_EUCLIDEAN_MST_3D_EDGE_DEFINED
struct EuclideanMst3DEdge
{
    std::size_t from, to;
    std::uint64_t distance_squared;
};
#endif

#ifndef SIRKIT_EUCLIDEAN_MST_3D_SEARCH_DEFINED
#define SIRKIT_EUCLIDEAN_MST_3D_SEARCH_DEFINED
namespace detail
{
class EuclideanMst3DSearch
{
    using Coordinates = std::array<std::int32_t, 3>;
    using Edge = EuclideanMst3DEdge;
    static constexpr std::size_t kMixed = std::numeric_limits<std::size_t>::max();

    struct Site
    {
        Coordinates p;
        std::size_t id, component;
    };
    struct Node
    {
        Coordinates low, high;
        std::size_t first, last, right, component;
    };

    std::vector<Site> sites_;
    std::vector<Node> nodes_;
    std::vector<Edge> best_;
    std::vector<std::size_t> next_;

    template <std::integral T>
    static std::int32_t coordinate(T value)
    {
        static_assert(sizeof(T) <= sizeof(std::int64_t));
#ifndef SKIP_RUNTIME_CHECKS
        constexpr std::int64_t kLimit = 1'000'000'000;
        if (value > kLimit || static_cast<std::int64_t>(value) < -kLimit)
        {
            throw std::out_of_range("euclidean_mst_3d: coordinate out of range");
        }
#endif
        return static_cast<std::int32_t>(value);
    }

    static bool less(const Edge &a, const Edge &b)
    {
        return std::tie(a.distance_squared, a.from, a.to) < std::tie(b.distance_squared, b.from, b.to);
    }

    static std::uint64_t square(std::int64_t x)
    {
        return static_cast<std::uint64_t>(x * x);
    }

    static std::uint64_t distance(const Site &a, const Site &b)
    {
        return square(a.p[0] - b.p[0]) + square(a.p[1] - b.p[1]) + square(a.p[2] - b.p[2]);
    }

    static Edge edge(const Site &a, const Site &b, std::uint64_t dist)
    {
        return {std::min(a.id, b.id), std::max(a.id, b.id), dist};
    }

    bool monotone() const
    {
        // xはソート済み。yとzもそれぞれ単調なら、隣り合う点だけを結べばよい。
        for (int d = 1; d < 3; ++d)
        {
            const bool increasing = sites_.front().p[d] <= sites_.back().p[d];
            for (std::size_t i = 1; i < sites_.size(); ++i)
            {
                const auto a = sites_[i - 1].p[d], b = sites_[i].p[d];
                if (increasing ? a > b : a < b)
                {
                    return false;
                }
            }
        }
        return true;
    }

    void prim(std::vector<Edge> &tree)
    {
        const auto n = sites_.size();
        best_.assign(n, Edge{0, 0, std::numeric_limits<std::uint64_t>::max()});
        for (std::size_t i = 1; i < n; ++i)
        {
            const auto &a = sites_[i - 1];
            auto next = i;
            for (auto j = i; j < n; ++j)
            {
                const auto &b = sites_[j];
                const auto candidate = edge(a, b, distance(a, b));
                if (less(candidate, best_[j]))
                {
                    best_[j] = candidate;
                }
                if (less(best_[j], best_[next]))
                {
                    next = j;
                }
            }
            tree.push_back(best_[next]);
            std::swap(sites_[i], sites_[next]);
            std::swap(best_[i], best_[next]);
        }
    }

    static std::uint64_t box_distance(const Coordinates &low, const Coordinates &high, const Node &node)
    {
        std::uint64_t bound = 0;
        for (int d = 0; d < 3; ++d)
        {
            bound += square(std::max(0, std::max(node.low[d] - high[d], low[d] - node.high[d])));
        }
        return bound;
    }

    static std::uint64_t lower_bound_squared(const Coordinates &p, const Node &node)
    {
        return box_distance(p, p, node);
    }

    void partition(std::size_t first, std::size_t mid, std::size_t last, int axis)
    {
        // 分割の偏りが続く場合は、残りをソートして中央値を確定する。
        std::size_t budget = 3 * (last - first);
        auto lo = sites_.begin() + first, hi = sites_.begin() + last, cut = sites_.begin() + mid;
        while (hi - lo > 16 && static_cast<std::size_t>(hi - lo) <= budget)
        {
            budget -= hi - lo;
            const auto a = lo->p[axis], b = (hi - 1)->p[axis];
            const auto p = std::clamp((lo + (hi - lo) / 2)->p[axis], std::min(a, b), std::max(a, b));
            auto split = std::partition(lo, hi, [=](const Site &site) { return site.p[axis] < p; });
            if (cut < split)
            {
                hi = split;
            }
            else
            {
                lo = std::partition(split, hi, [=](const Site &site) { return site.p[axis] == p; });
                if (cut <= lo)
                {
                    return;
                }
            }
        }
        std::sort(lo, hi, [axis](const Site &a, const Site &b) { return a.p[axis] < b.p[axis]; });
    }

    std::size_t build(std::size_t first, std::size_t last, std::size_t leaf_size)
    {
        const std::size_t index = nodes_.size();
        Node box{sites_[first].p, sites_[first].p, first, last, 0, kMixed};
        for (auto i = first + 1; i < last; ++i)
        {
            for (int d = 0; d < 3; ++d)
            {
                box.low[d] = std::min(box.low[d], sites_[i].p[d]);
                box.high[d] = std::max(box.high[d], sites_[i].p[d]);
            }
        }
        nodes_.push_back(box);
        if (last - first > leaf_size)
        {
            int axis = 0;
            for (int d = 1; d < 3; ++d)
            {
                if (box.high[d] - box.low[d] > box.high[axis] - box.low[axis])
                {
                    axis = d;
                }
            }
            const auto mid = first + (last - first) / 2;
            partition(first, mid, last, axis);
            build(first, mid, leaf_size);
            const auto right = build(mid, last, leaf_size);
            nodes_[index].right = right;
        }
        return index;
    }

    void mark_components()
    {
        // 親よりも子の添字が大きいので、末尾から走査すれば子の情報がそろう。
        for (auto i = nodes_.size(); i-- > 0;)
        {
            auto &node = nodes_[i];
            if (node.right)
            {
                const auto left = nodes_[i + 1].component;
                node.component = left == nodes_[node.right].component ? left : kMixed;
            }
            else
            {
                node.component = sites_[node.first].component;
                for (auto j = node.first + 1; j < node.last; ++j)
                {
                    if (sites_[j].component != node.component)
                    {
                        node.component = kMixed;
                        break;
                    }
                }
            }
        }
    }

    void search(const Site &a, std::size_t index, const Edge &best)
    {
        const auto &node = nodes_[index];
        if (!node.right)
        {
            for (auto i = node.first; i < node.last; ++i)
            {
                const auto &b = sites_[i];
                if (a.component == b.component)
                {
                    continue;
                }
                const auto dist = distance(a, b);
                if (dist > best.distance_squared)
                {
                    continue;
                }
                const auto candidate = edge(a, b, dist);
                // 探索方向にかかわらず、両成分の上限と接続先を更新する。
                const auto from = a.component;
                const auto to = b.component;
                if (less(candidate, best_[to]))
                {
                    best_[to] = candidate;
                    next_[to] = from;
                }
                if (less(candidate, best_[from]))
                {
                    best_[from] = candidate;
                    next_[from] = to;
                }
            }
            return;
        }
        auto l = index + 1, r = node.right;
        auto dl = lower_bound_squared(a.p, nodes_[l]), dr = lower_bound_squared(a.p, nodes_[r]);
        if (dr < dl)
        {
            std::swap(l, r);
            std::swap(dl, dr);
        }
        if (dl <= best.distance_squared && nodes_[l].component != a.component)
        {
            search(a, l, best);
        }
        if (dr <= best.distance_squared && nodes_[r].component != a.component)
        {
            search(a, r, best);
        }
    }

    static std::uint64_t box_distance(const Node &a, const Node &b)
    {
        return box_distance(a.low, a.high, b);
    }

    static std::int32_t width(const Node &a)
    {
        return std::max({a.high[0] - a.low[0], a.high[1] - a.low[1], a.high[2] - a.low[2]});
    }

    // 少なくとも一方の部分木が、bestに対応する成分だけを含む。
    // 広い箱を分割して、狭い箱との距離の下限を高める。
    void search_pair(std::size_t i, std::size_t j, const Edge &best)
    {
        if (width(nodes_[i]) < width(nodes_[j]))
        {
            std::swap(i, j);
        }
        const auto &wide = nodes_[i], &other = nodes_[j];
        if (!wide.right)
        {
            for (auto k = wide.first; k < wide.last; ++k)
            {
                const auto &p = sites_[k];
                if (p.component != other.component && lower_bound_squared(p.p, other) <= best.distance_squared)
                {
                    search(p, j, best);
                }
            }
            return;
        }
        auto l = i + 1, r = wide.right;
        auto dl = box_distance(other, nodes_[l]), dr = box_distance(other, nodes_[r]);
        if (dr < dl)
        {
            std::swap(l, r);
            std::swap(dl, dr);
        }
        if (dl <= best.distance_squared && nodes_[l].component != other.component)
        {
            search_pair(l, j, best);
        }
        if (dr <= best.distance_squared && nodes_[r].component != other.component)
        {
            search_pair(r, j, best);
        }
    }

    using Path = std::array<std::size_t, std::numeric_limits<std::size_t>::digits>;

    // 成分が1つにそろった部分木はまとめて調べ、複数の成分が混ざる葉では各点から探す。
    void scan(std::size_t index, Path &siblings, std::size_t depth)
    {
        const auto &node = nodes_[index];
        if (node.right && node.component == kMixed)
        {
            siblings[depth] = node.right;
            scan(index + 1, siblings, depth + 1);
            siblings[depth] = index + 1;
            scan(node.right, siblings, depth + 1);
            return;
        }
        if (node.component != kMixed)
        {
            const auto &best = best_[node.component];
            for (auto d = depth; d-- > 0;)
            {
                const auto other = siblings[d];
                const auto &box = nodes_[other];
                if (box.component != node.component && box_distance(node, box) <= best.distance_squared)
                {
                    search_pair(index, other, best);
                }
            }
            return;
        }
        for (auto j = node.first; j < node.last; ++j)
        {
            const auto &a = sites_[j];
            const auto &best = best_[a.component];
            search(a, index, best);
            for (auto d = depth; d-- > 0;)
            {
                const auto other = siblings[d];
                const auto &box = nodes_[other];
                if (box.component != a.component && lower_bound_squared(a.p, box) <= best.distance_squared)
                {
                    search(a, other, best);
                }
            }
        }
    }

    void connect(std::size_t remaining, std::vector<Edge> &tree)
    {
        const std::size_t leaf_size = remaining <= 256 ? 12 : 24;
        nodes_.reserve(4 * (remaining / leaf_size) + 1);
        build(0, remaining, leaf_size);
        best_.resize(remaining);
        next_.resize(remaining);
        for (std::size_t i = 0; i < remaining; ++i)
        {
            sites_[i].component = i;
        }
        while (remaining > 1)
        {
            mark_components();
            for (const auto &a : sites_)
            {
                best_[a.component].distance_squared = std::numeric_limits<std::uint64_t>::max();
            }
            Path siblings;
            scan(0, siblings, 0);

            // 全順序で最小の辺を指す矢印の閉路は、同じ辺を互いに選ぶ2成分だけ。
            for (std::size_t i = 0; i < sites_.size(); ++i)
            {
                if (sites_[i].component != i)
                {
                    continue;
                }
                if (next_[next_[i]] == i)
                {
                    next_[i] = i;
                }
                else
                {
                    tree.push_back(best_[i]);
                    --remaining;
                }
            }
            for (auto &a : sites_)
            {
                auto root = a.component;
                while (next_[root] != root)
                {
                    root = next_[root];
                }
                while (next_[a.component] != root)
                {
                    const auto parent = next_[a.component];
                    next_[a.component] = root;
                    a.component = parent;
                }
                a.component = root;
            }
        }
    }

  public:
    template <class Points>
    std::vector<Edge> solve(const Points &points)
    {
        const std::size_t n = std::size(points);
        sites_.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto &p = points[i];
            sites_.push_back({{coordinate(p.x), coordinate(p.y), coordinate(p.z)}, i, 0});
        }
        if (n < 2)
        {
            return {};
        }
        std::vector<Edge> tree;
        tree.reserve(n - 1);
        if (n <= 32)
        {
            // 少数の点なら、並べ替えや木の構築をせずPrim法で直接選ぶ。
            prim(tree);
            std::sort(tree.begin(), tree.end(), less);
            return tree;
        }
        const auto before = [](const Site &a, const Site &b) { return std::tie(a.p, a.id) < std::tie(b.p, b.id); };
        if (!std::is_sorted(sites_.begin(), sites_.end(), before))
        {
            std::sort(sites_.begin(), sites_.end(), before);
        }
        std::size_t count = 1;
        for (std::size_t i = 1; i < n; ++i)
        {
            if (sites_[i].p == sites_[count - 1].p)
            {
                tree.push_back({sites_[count - 1].id, sites_[i].id, 0});
            }
            else
            {
                sites_[count++] = sites_[i];
            }
        }
        if (count > 1)
        {
            sites_.resize(count);
            if (monotone())
            {
                for (std::size_t i = 1; i < count; ++i)
                {
                    const auto &a = sites_[i - 1], &b = sites_[i];
                    tree.push_back(edge(a, b, distance(a, b)));
                }
            }
            else
            {
                connect(count, tree);
            }
        }
        if (!std::is_sorted(tree.begin(), tree.end(), less))
        {
            std::sort(tree.begin(), tree.end(), less);
        }
        return tree;
    }
};
} // namespace detail
#endif

#ifndef SIRKIT_EUCLIDEAN_MST_3D_DEFINED
#define SIRKIT_EUCLIDEAN_MST_3D_DEFINED
template <class Points>
[[nodiscard]] std::vector<EuclideanMst3DEdge> euclidean_mst_3d(const Points &points)
{
    return detail::EuclideanMst3DSearch{}.solve(points);
}
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
