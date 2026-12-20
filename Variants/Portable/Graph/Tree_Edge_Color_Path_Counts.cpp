// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Tree_Edge_Color_Path_Counts.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_edge_color_path_counts.md
//
// API一覧
// tree_edge_color_path_counts(n,edges): 木のパスに現れる辺色が1種類、2種類の頂点対数をそれぞれ返す。
//   TreeColorEdge{from,to,color}。頂点は0始まり、色は任意のint64_t。
// TreeEdgeColorPathCounts{one_color,two_colors}: 異なる2頂点を順序なしで数える。
//   同色でつながる辺をまとめ、成分ごとに集計。O(n+1)時間、O(n+1)領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_EDGE_COLOR_PATH_COUNTS_DEFINED
#define SIRKIT_TREE_EDGE_COLOR_PATH_COUNTS_DEFINED

struct TreeColorEdge
{
    int from;
    int to;
    std::int64_t color;
};

struct TreeEdgeColorPathCounts
{
    std::uint64_t one_color{};
    std::uint64_t two_colors{};
};

namespace detail
{
struct TwoColorComponent
{
    int color, parent, top; // 根に最も近い頂点 top で親成分につながる。
    int first = 0, next = 0; // 子成分のリスト
    int weight = 0, reach = 0;
    int pending = 0, link = 0; // 同じ top を持つ他の成分から届いた集計待ちの枝
};

inline std::vector<int> tree_edge_color_ids(std::span<const TreeColorEdge> edges)
{
    // ID 0 は仮想の親用。色域が狭ければ最小値を引くだけで 1..m に収まる。
    const auto [lo, hi] = std::ranges::minmax_element(edges, {}, &TreeColorEdge::color);
    if (static_cast<std::uint64_t>(hi->color) - static_cast<std::uint64_t>(lo->color) < edges.size())
    {
        std::vector<int> label;
        label.reserve(edges.size());
        for (const auto &e : edges)
        {
            label.push_back(1 + static_cast<int>(e.color - lo->color));
        }
        return label;
    }

    // 色の一致だけが必要なので、負の色も符号なしのビット列として基数整列する。
    const int m = static_cast<int>(edges.size());
    std::vector<int> order(m), scratch(m);
    int count[8][256]{};
    for (int i = 0; i < m; ++i)
    {
        order[i] = i;
        auto key = static_cast<std::uint64_t>(edges[i].color);
        for (auto &row : count)
        {
            ++row[key & 255];
            key >>= 8;
        }
    }
    for (unsigned shift = 0; shift < 64; shift += 8)
    {
        auto &row = count[shift / 8];
        const auto digit = [&](int i)
        {
            return (static_cast<std::uint64_t>(edges[i].color) >> shift) & 255;
        };
        if (row[digit(0)] == m)
        {
            continue;
        }
        int cursor = 0;
        for (auto &x : row)
        {
            const int old = x;
            x = cursor;
            cursor += old;
        }
        for (const int i : order)
        {
            scratch[row[digit(i)]++] = i;
        }
        order.swap(scratch);
    }
    int classes = 0;
    for (int i = 0; i < m; ++i)
    {
        if (i == 0 || edges[order[i]].color != edges[order[i - 1]].color)
        {
            ++classes;
        }
        scratch[order[i]] = classes;
    }
    return scratch;
}

inline std::vector<TwoColorComponent> tree_color_components(int n, std::span<const TreeColorEdge> edges)
{
    std::vector<unsigned> start(n + 1u);
    for (const auto &[u, v, color] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<unsigned>(u) >= static_cast<unsigned>(n) || static_cast<unsigned>(v) >= static_cast<unsigned>(n))
        {
            throw std::out_of_range("tree_edge_color_path_counts: invalid vertex");
        }
#endif
        ++start[u];
        ++start[v];
    }
    for (int i = 1; i < n; ++i)
    {
        start[i] += start[i - 1];
    }
    start[n] = start[n - 1];
    std::vector<int> adjacency(2 * edges.size());
    for (int i = 0; i < n - 1; ++i)
    {
        adjacency[--start[edges[i].from]] = i;
        adjacency[--start[edges[i].to]] = i;
    }
    const auto label = tree_edge_color_ids(edges);

    struct Enter
    {
        int v, incoming;
    };
    std::vector<Enter> order;
    order.reserve(n);
    order.push_back({0, -1});
    std::vector<int> last(n), owner(n, -1);
    owner[0] = 0;
    std::vector<TwoColorComponent> groups;
    groups.reserve(n);
    groups.push_back({0, 0, -1});

    // 親辺の属する成分を owner に記録する。頂点 v で始まる成分は連続して並ぶ。
    for (std::size_t t = 0; t < order.size(); ++t)
    {
        const auto [v, incoming] = order[t];
        const int a = owner[v];
        const int begin = static_cast<int>(groups.size());
        for (unsigned pos = start[v]; pos < start[v + 1]; ++pos)
        {
            const int edge = adjacency[pos];
            if (edge == incoming)
            {
                continue;
            }
            const int u = edges[edge].from ^ edges[edge].to ^ v;
#ifndef SKIP_RUNTIME_CHECKS
            if (owner[u] != -1)
            {
                throw std::invalid_argument("tree_edge_color_path_counts: not a tree");
            }
#endif
            order.push_back({u, edge});
            const int c = label[edge];
            if (c == groups[a].color)
            {
                owner[u] = a;
            }
            else
            {
                if (last[c] < begin)
                {
                    last[c] = static_cast<int>(groups.size());
                    groups.push_back({c, a, v, 0, groups[a].first});
                    groups[a].first = last[c];
                }
                owner[u] = last[c];
            }
            ++groups[owner[u]].weight;
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (order.size() != static_cast<std::size_t>(n))
    {
        throw std::invalid_argument("tree_edge_color_path_counts: disconnected");
    }
#endif
    return groups;
}
} // namespace detail

[[nodiscard]] inline TreeEdgeColorPathCounts tree_edge_color_path_counts(
    int n, std::span<const TreeColorEdge> edges)
{
    if (n < 0 || edges.size() != static_cast<std::size_t>(n == 0 ? 0 : n - 1))
    {
        throw std::length_error("tree_edge_color_path_counts: inconsistent tree size");
    }

    if (n < 2)
    {
        return {};
    }
    auto groups = detail::tree_color_components(n, edges);
    std::vector<int> sibling(n), sum(n);
    TreeEdgeColorPathCounts result;
    // top ごとに子から親へ。sibling は [begin,end) の番号だけが有効。
    for (int end = static_cast<int>(groups.size()); end > 1;)
    {
        int begin = end;
        while (groups[begin - 1].top == groups[end - 1].top)
        {
            --begin;
            sibling[groups[begin].color] = begin;
        }

        std::uint64_t previous = 0;
        for (int i = begin; i < end; ++i)
        {
            auto &a = groups[i];
            const std::uint64_t w = a.weight;
            result.one_color += w * (w + 1) / 2;
            // 同じ top に接する成分どうしは、親成分の辺を通らない。
            result.two_colors += previous * w;
            previous += w;
            for (int j = a.first; j != 0; j = groups[j].next)
            {
                auto &b = groups[j];
                // A に片端がある組と、A の異なる頂点に接する同色の枝どうし。
                result.two_colors += (w + sum[b.color]) * b.reach;
                sum[b.color] += b.reach;

                // A の枝が兄弟 K の色で始まるなら、その届く範囲と K を組にできる。
                const int k = sibling[b.color];
                // B は既に処理済みなので、最後に記録した同色の番号は必ず begin 以上。
                if (k < end)
                {
                    result.two_colors += static_cast<std::uint64_t>(b.reach) * groups[k].weight;
                    if (i < k)
                    {
                        // 両側とも枝に延ばす組は、後で K を処理するときに数える。
                        b.link = groups[k].pending;
                        groups[k].pending = j;
                    }
                }
            }
            // 親から A に入り、親の色と A の色だけで届く辺数。
            a.reach = a.weight + sum[groups[a.parent].color];
            for (int j = a.pending; j != 0; j = groups[j].link)
            {
                const auto &source = groups[groups[j].parent];
                result.two_colors += static_cast<std::uint64_t>(groups[j].reach) * sum[source.color];
            }
            for (int j = a.first; j != 0; j = groups[j].next)
            {
                sum[groups[j].color] = 0;
            }
        }
        end = begin;
    }
    return result;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
