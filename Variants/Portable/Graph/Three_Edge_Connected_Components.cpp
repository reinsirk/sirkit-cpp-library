// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Three_Edge_Connected_Components.cpp
// 参考（DFS木辺・後退辺と2辺カット）: https://doi.org/10.4230/LIPIcs.SEA.2021.20
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/three_edge_connected_components.md
//
// API一覧
// three_edge_connected_component_ids(n,edges): countと、頂点ごとの成分番号idsを返す。
// three_edge_connected_components(n,edges): 各成分の頂点列を返す。
// 元の無向グラフで任意の2辺を除いても互いに到達できる頂点をまとめる（除く辺は0～2本）。
// 頂点・成分番号は0始まり。多重辺を1本ずつ扱い、自己辺は無視する。空グラフの成分数は0。
// どちらも決定的なO((n+m) α(n+1))時間・O(n+m)領域。再帰を使わない。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_THREE_EDGE_CONNECTED_COMPONENTS_DEFINED
#define SIRKIT_THREE_EDGE_CONNECTED_COMPONENTS_DEFINED

struct ThreeEdgeComponentIds
{
    int count;
    std::vector<int> ids;
};

namespace detail
{
struct ThreeEdgeDfs
{
    std::vector<int> parent;
    std::vector<int> depth;
    std::vector<int> order;
    std::vector<std::ptrdiff_t> crossing;
    std::vector<int> highest;
};

// 処理済みの木辺を飛び越え、最初の未割り当ての祖先を求める。
class ThreeEdgeAncestors
{
    std::vector<int> links_;
    std::vector<int> top_;

    int root(int v)
    {
        while (links_[v] >= 0)
        {
            const int p = links_[v];
            if (links_[p] >= 0)
            {
                links_[v] = links_[p];
            }
            v = links_[v];
        }
        return v;
    }

public:
    explicit ThreeEdgeAncestors(int n) : links_(n, -1), top_(n)
    {
        std::iota(top_.begin(), top_.end(), 0);
    }

    int first(int v)
    {
        return top_[root(v)];
    }

    void erase(int v, int above)
    {
        int from = root(v), to = root(above);
        const int top = top_[to];
        if (links_[from] > links_[to])
        {
            std::swap(from, to);
        }
        links_[from] += links_[to];
        links_[to] = from;
        top_[from] = top;
    }
};

inline ThreeEdgeDfs three_edge_dfs(int n, std::span<const std::pair<int, int>> edges)
{
    // 入力順を保った隣接配列。再帰から戻る代わりに親と次の読取位置を使う。
    std::vector<std::size_t> begin(static_cast<std::size_t>(n) + 1);
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("three_edge_connected_components: edge endpoint out of range");
        }
#endif
        if (u != v)
        {
            ++begin[u + 1];
            ++begin[v + 1];
        }
    }
    std::partial_sum(begin.begin(), begin.end(), begin.begin());
    std::vector<int> adjacent(begin.back());
    auto cursor = begin;
    for (const auto &[u, v] : edges)
    {
        if (u != v)
        {
            adjacent[cursor[u]++] = v;
            adjacent[cursor[v]++] = u;
        }
    }
    cursor = begin;

    constexpr int kUnseen = -2;
    ThreeEdgeDfs dfs{
        std::vector<int>(n, kUnseen), std::vector<int>(n), {}, std::vector<std::ptrdiff_t>(n), std::vector<int>(n, -1)};
    dfs.order.reserve(n);
    ThreeEdgeAncestors unassigned(n);
    for (int root = 0; root < n; ++root)
    {
        if (dfs.parent[root] != kUnseen)
        {
            continue;
        }
        dfs.parent[root] = -1;
        dfs.order.push_back(root);
        int v = root;
        while (v >= 0)
        {
            if (cursor[v] == begin[v + 1])
            {
                v = dfs.parent[v];
                continue;
            }
            const int to = adjacent[cursor[v]++];
            if (dfs.parent[to] == kUnseen)
            {
                dfs.parent[to] = v;
                dfs.depth[to] = dfs.depth[v] + 1;
                dfs.order.push_back(to);
                v = to;
            }
            else if (dfs.depth[to] > dfs.depth[v])
            {
                // 探索済みの子孫への辺だけが後退辺の上端。親子間の平行辺もここで数える。
                ++dfs.crossing[to];
                --dfs.crossing[v];
                // 子孫の探索が済んでいるので、深い上端から順に木辺を確定できる。
                for (int w = unassigned.first(to); dfs.depth[w] > dfs.depth[v]; w = unassigned.first(w))
                {
                    dfs.highest[w] = dfs.depth[v];
                    unassigned.erase(w, dfs.parent[w]);
                }
            }
        }
    }
    for (auto it = dfs.order.rbegin(); it != dfs.order.rend(); ++it)
    {
        const int v = *it;
        if (dfs.parent[v] >= 0)
        {
            dfs.crossing[dfs.parent[v]] += dfs.crossing[v];
        }
    }
    return dfs;
}

inline ThreeEdgeComponentIds three_edge_components_from_dfs(const ThreeEdgeDfs &dfs, std::size_t edge_count)
{
    const auto n = dfs.order.size();
    // 木辺をまたぐ後退辺の集合が等しいものを、根からの経路上でまとめる。
    // 2本以上の場合、群の最後の辺の下端だけが最初の辺の上端と同じ成分に戻る。
    std::vector<int> previous(n), last(edge_count + 1, -1), path;
    path.reserve(n);
    ThreeEdgeComponentIds result{0, std::vector<int>(n, -1)};
    auto &join = result.ids;
    for (const int v : dfs.order)
    {
        while (!path.empty() && path.back() != dfs.parent[v])
        {
            const int u = path.back();
            path.pop_back();
            if (dfs.crossing[u] >= 2)
            {
                last[dfs.crossing[u]] = previous[u];
            }
        }
        const auto size = dfs.crossing[v];
        if (size >= 2)
        {
            const int nearest = last[size];
            previous[v] = nearest;
            last[size] = v;
            if (nearest >= 0 && dfs.highest[v] < dfs.depth[nearest])
            {
                // 同じ群の途中では2辺カットを越えられない。接続先を末尾へ移す。
                join[v] = join[nearest];
                join[nearest] = -1;
            }
            else
            {
                join[v] = dfs.parent[v];
            }
        }
        path.push_back(v);
    }
    // 接続先は必ず祖先なので、DFSの行きがけ順にその場で成分番号へ置換できる。
    for (const int v : dfs.order)
    {
        join[v] = join[v] < 0 ? result.count++ : join[join[v]];
    }
    return result;
}
} // namespace detail

inline ThreeEdgeComponentIds three_edge_connected_component_ids(
    int n, std::span<const std::pair<int, int>> edges)
{
    if (n < 0)
    {
        throw std::length_error("three_edge_connected_components: negative vertex count");
    }
    const auto dfs = detail::three_edge_dfs(n, edges);
    return detail::three_edge_components_from_dfs(dfs, edges.size());
}

inline std::vector<std::vector<int>> three_edge_connected_components(
    int n, std::span<const std::pair<int, int>> edges)
{
    const auto [count, ids] = three_edge_connected_component_ids(n, edges);
    std::vector<std::vector<int>> result(count);
    for (int v = 0; v < n; ++v)
    {
        result[ids[v]].push_back(v);
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
