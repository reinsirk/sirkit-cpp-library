// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Vertex_Deletion_Components.cpp
// 参考（頂点を除いた後の連結成分数）: https://atcoder.jp/contests/abc334/editorial/8980
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/vertex_deletion_components.md
//
// API一覧
// vertex_deletion_component_counts(n, edges) は各頂点を一つずつ除いた後の連結成分数を返す。
// VertexDeletionComponentCounts{original_count, after_deleting} の original_count は削除前の成分数。
// after_deleting[v] は v とその接続辺だけを除いた後のグラフ全体の成分数。
// vertex_deletion_components(n, edges) は分断される頂点対も含む VertexDeletionComponentsResult を返す。
// separated_pairs[v] は v 以外で削除前に連結、削除後に非連結となる頂点対の数（順序なし）。
// 頂点番号は [0,n)。無向辺を端点の組で渡す。自己辺・多重辺・孤立頂点も扱える。
// 頂点数 0 なら元の成分数は 0 で、結果の配列は空。辺数 m として O(n+m+1) 時間・領域。
// SKIP_RUNTIME_CHECKS の有無によらず、頂点数と端点の範囲を検査する。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_VERTEX_DELETION_COMPONENTS_DEFINED
#define SIRKIT_VERTEX_DELETION_COMPONENTS_DEFINED

struct VertexDeletionComponentCounts
{
    int original_count;
    std::vector<int> after_deleting;
};

struct VertexDeletionComponentsResult
{
    int original_count;
    std::vector<int> after_deleting;
    std::vector<std::uint64_t> separated_pairs;
};

namespace detail
{
inline void vertex_deletion_add_others(VertexDeletionComponentsResult &result)
{
    if (result.original_count > 1)
    {
        for (auto &pieces : result.after_deleting)
        {
            pieces += result.original_count - 1;
        }
    }
}

// 最大次数 2 の各成分は道か閉路。自己辺は長さ 1、平行な 2 辺は長さ 2 の閉路とみなす。
template <bool CountPairs>
VertexDeletionComponentsResult vertex_deletion_paths(int n, std::span<const std::pair<int, int>> edges,
                                                     std::vector<std::size_t> &degree)
{
    std::vector<std::array<int, 2>> to(n, {-1, -1});
    for (const auto &[u, v] : edges)
    {
        to[u][--degree[u]] = v;
        to[v][--degree[v]] = u;
    }

    VertexDeletionComponentsResult result{0, std::vector<int>(n, -1), std::vector<std::uint64_t>(CountPairs ? n : 0)};
    // 端点と孤立点から道をたどる。2 周目に残るのは閉路だけ。
    for (int pass = 0; pass < 2; ++pass)
    {
        const bool cycle = pass == 1;
        for (int start = 0; start < n; ++start)
        {
            if (result.after_deleting[start] != -1 || (!cycle && to[start][1] != -1))
            {
                continue;
            }
            ++result.original_count;
            int vertex = start, last = -1, length = 0;
            do
            {
                const auto [a, b] = to[vertex];
                result.after_deleting[vertex] = cycle ? 1 : (a != -1) + (b != -1);
                if constexpr (CountPairs)
                {
                    degree[length++] = vertex; // 次数の配列を訪問順の記録に使う。
                }
                const int next = a == last ? b : a;
                last = vertex;
                vertex = next;
            } while (vertex != -1 && vertex != start);

            if (cycle)
            {
                result.after_deleting[start] = last != start; // 自己辺だけの成分は消える。
            }
            else if constexpr (CountPairs)
            {
                for (int i = 1; i + 1 < length; ++i)
                {
                    result.separated_pairs[degree[i]] = static_cast<std::uint64_t>(i) * (length - i - 1);
                }
            }
        }
    }
    vertex_deletion_add_others(result);
    return result;
}

template <bool CountPairs>
VertexDeletionComponentsResult vertex_deletion_report(int n, std::span<const std::pair<int, int>> edges)
{
    if (n < 0)
    {
        throw std::length_error("vertex_deletion_components: negative vertex count");
    }
    const int pair_slots = CountPairs ? n : 0;
    if (edges.empty())
    {
        return {n, std::vector<int>(n, n - 1), std::vector<std::uint64_t>(pair_slots)};
    }
    std::vector<std::size_t> offsets(static_cast<std::size_t>(n) + 1);
    std::size_t maximum_degree = 0;
    for (const auto &[u, v] : edges)
    {
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("vertex_deletion_components: edge endpoint");
        }
        const auto a = ++offsets[u];
        const auto b = ++offsets[v];
        maximum_degree = std::max(maximum_degree, std::max(a, b));
    }
    // 各辺が 2 頂点の成分を作り、残りは孤立点。
    if (maximum_degree == 1)
    {
        const int original = n - static_cast<int>(edges.size());
        std::vector<int> after(n);
        for (int v = 0; v < n; ++v)
        {
            after[v] = original - 1 + static_cast<int>(offsets[v]);
        }
        return {original, std::move(after), std::vector<std::uint64_t>(pair_slots)};
    }
    if (maximum_degree == 2)
    {
        return vertex_deletion_paths<CountPairs>(n, edges, offsets);
    }

    // 各頂点の区間の末尾から隣接先を埋めると、同じ配列に区間の先頭が残る。
    std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
    auto adjacent = std::make_unique_for_overwrite<int[]>(offsets.back());
    for (std::size_t i = edges.size(); i > 0; --i)
    {
        const auto [u, v] = edges[i - 1];
        adjacent[--offsets[u]] = v;
        adjacent[--offsets[v]] = u;
    }

    // 先頭に未完了の親と low、末尾に分断される部分木の親と大きさを置く。
    struct Visit
    {
        int vertex;
        int value;
    };
    // 1 成分の頂点数は辺数 + 1 以下。処理を終えた子だけが末尾に記録を増やせる。
    const int capacity = static_cast<int>(std::min<std::size_t>(n, edges.size() + 1));
    auto stack = std::make_unique_for_overwrite<Visit[]>(capacity);
    auto cursor = std::make_unique_for_overwrite<std::size_t[]>(capacity);
    std::vector<int> entry(n);
    VertexDeletionComponentsResult result{0, std::vector<int>(n, 1), std::vector<std::uint64_t>(pair_slots)};
    int timer = 0;
    for (int root = 0; root < n; ++root)
    {
        if (entry[root] != 0)
        {
            continue;
        }
        ++result.original_count;
        result.after_deleting[root] = 0;
        if (offsets[root] == offsets[root + 1])
        {
            continue;
        }
        entry[root] = ++timer;
        int depth = 0, pending = capacity;
        int vertex = root, low = timer;
        auto next = offsets[root];
        const auto separate = [&](int u, int size)
        {
            ++result.after_deleting[u];
            if constexpr (CountPairs)
            {
                // 同じ親の記録が続く間は、その場で頂点対を数えて記録をまとめる。
                if (pending != capacity && stack[pending].vertex == u)
                {
                    auto &prev = stack[pending].value;
                    result.separated_pairs[u] += static_cast<std::uint64_t>(size) * prev;
                    prev += size;
                }
                else
                {
                    stack[--pending] = {u, size};
                }
            }
        };
        for (;;)
        {
            const auto end = offsets[vertex + 1];
            // 親へ戻る辺も含める。親より前の祖先に届くかだけが必要。
            while (next < end && entry[adjacent[next]] != 0)
            {
                low = std::min(low, entry[adjacent[next++]]);
            }
            if (next != end)
            {
                const int w = adjacent[next++];
                // 次数 1 なら親以外に進めない。
                if (offsets[w + 1] == offsets[w] + 1)
                {
                    entry[w] = ++timer;
                    separate(vertex, 1);
                    continue;
                }
                cursor[depth] = next;
                stack[depth++] = {vertex, low};
                vertex = w;
                low = entry[w] = ++timer;
                next = offsets[w];
                continue;
            }
            if (depth == 0)
            {
                break;
            }
            const auto parent = stack[--depth];
            if (low >= entry[parent.vertex])
            {
                // 部分木の頂点は DFS の訪問順で連続する。
                separate(parent.vertex, timer - entry[vertex] + 1);
            }
            vertex = parent.vertex;
            next = cursor[depth];
            low = std::min(low, parent.value);
        }
        if constexpr (CountPairs)
        {
            const int other = timer - entry[root];
            for (int i = pending; i < capacity; ++i)
            {
                const auto [u, size] = stack[i];
                // 同じ成分はもう探索しない。負の値で集計済みの部分木の合計を表す。
                entry[u] = std::min(0, entry[u]) - size;
                // 今回の部分木と、まだ数えていない側との組だけを足す。
                result.separated_pairs[u] += static_cast<std::uint64_t>(size) * (other + entry[u]);
            }
        }
    }
    vertex_deletion_add_others(result);
    return result;
}
} // namespace detail

[[nodiscard]] inline VertexDeletionComponentCounts vertex_deletion_component_counts(
    int n, std::span<const std::pair<int, int>> edges)
{
    auto report = detail::vertex_deletion_report<false>(n, edges);
    return {report.original_count, std::move(report.after_deleting)};
}

[[nodiscard]] inline VertexDeletionComponentsResult vertex_deletion_components(
    int n, std::span<const std::pair<int, int>> edges)
{
    return detail::vertex_deletion_report<true>(n, edges);
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
