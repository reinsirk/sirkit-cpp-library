// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Windowed_Topological_Order.cpp
// 参考（辺に沿った順位制約の伝播）: https://atcoder.jp/contests/abc304/editorial/6500
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/windowed_topological_order.md
//
// API一覧
// Graph: 0始まりの無重み有向グラフ。graph[u]はuからの行先の列。
// windowed_topological_order(graph,windows): 各頂点vの順位をwindows[v]=[l,r)内に収める。
// n頂点、m辺、0<=l<=r<=n。閉路や空区間を含め、順序を作れなければnullopt。
// WindowedTopologicalOrder{order,position}: order[i]は順位iの頂点、position[v]は頂点vの順位。
// 空グラフの解は空の2列。償却O(1+m+n α(n+1))時間、O(n+1)追加領域。再帰なし。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_UNWEIGHTED_GRAPH_DEFINED
#define SIRKIT_UNWEIGHTED_GRAPH_DEFINED
using Graph = std::vector<std::vector<int>>;
#endif

#ifndef SIRKIT_WINDOWED_TOPOLOGICAL_ORDER_DEFINED
#define SIRKIT_WINDOWED_TOPOLOGICAL_ORDER_DEFINED

struct WindowedTopologicalOrder
{
    std::vector<int> order;
    std::vector<int> position;
};

namespace detail
{
inline int CheckedWindowedOrderSize(std::size_t n)
{
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("windowed_topological_order: too many vertices");
    }
    return static_cast<int>(n);
}
} // namespace detail

[[nodiscard]] inline std::optional<WindowedTopologicalOrder> windowed_topological_order(
    const Graph &graph, std::span<const std::pair<int, int>> windows)
{
    const int n = detail::CheckedWindowedOrderSize(graph.size());
#ifndef SKIP_RUNTIME_CHECKS
    if (windows.size() != graph.size())
    {
        throw std::invalid_argument("windowed_topological_order: wrong number of windows");
    }
#endif
    std::vector<std::pair<int, int>> bounds(windows.begin(), windows.end());
    std::vector<int> order;
    order.reserve(graph.size());
    const auto is_empty_window = [&](const std::pair<int, int> &window)
    {
        const auto [left, right] = window;
#ifndef SKIP_RUNTIME_CHECKS
        if (left < 0 || left > right || right > n)
        {
            throw std::out_of_range("windowed_topological_order: invalid window");
        }
#endif
        return left == right;
    };
    // 出辺のない先頭の頂点は、入次数が0なら下限を伝える処理も不要。
    int first_outgoing = 0;
    bool empty_prefix_window = false;
    while (first_outgoing < n && graph[first_outgoing].empty())
    {
        empty_prefix_window |= is_empty_window(bounds[first_outgoing]);
        ++first_outgoing;
    }
    if (first_outgoing == n)
    {
        if (empty_prefix_window)
        {
            return std::nullopt;
        }
        order.resize(graph.size());
        std::iota(order.begin(), order.end(), 0);
    }
    else
    {
        std::vector<std::size_t> indegree(n);
        for (int u = first_outgoing; u < n; ++u)
        {
            // 下限を伝える過程でも空区間を検出するので、ここでは引数だけを検査する。
            (void)is_empty_window(bounds[u]);
            for (const int v : graph[u])
            {
#ifndef SKIP_RUNTIME_CHECKS
                if (v < 0 || v >= n)
                {
                    throw std::out_of_range("windowed_topological_order: invalid vertex");
                }
#endif
                ++indegree[v];
            }
        }
        if (empty_prefix_window)
        {
            return std::nullopt;
        }
        for (int u = 0; u < first_outgoing; ++u)
        {
            if (indegree[u] == 0)
            {
                order.push_back(u);
            }
        }
        const auto isolated = order.size();
        for (int u = first_outgoing; u < n; ++u)
        {
            if (indegree[u] == 0)
            {
                order.push_back(u);
            }
        }
        // 下限をトポロジカル順に伝える。+1する前に下限がn未満であることを確かめる。
        for (std::size_t i = isolated; i < order.size(); ++i)
        {
            const int u = order[i];
            if (bounds[u].first >= bounds[u].second)
            {
                return std::nullopt;
            }
            const int next = bounds[u].first + 1;
            for (const int v : graph[u])
            {
                bounds[v].first = std::max(bounds[v].first, next);
                if (--indegree[v] == 0)
                {
                    order.push_back(v);
                }
            }
        }
        if (order.size() != graph.size())
        {
            return std::nullopt;
        }
    }

    // 既に得たトポロジカル順がそのまま使える場合は、順位を復元して終える。
    std::vector<int> position(n);
    int prefix = 0;
    for (; prefix < n; ++prefix)
    {
        const auto [left, right] = bounds[order[prefix]];
        if (left > prefix || right <= prefix)
        {
            break;
        }
    }
    if (prefix == n)
    {
        for (int i = 0; i < n; ++i)
        {
            position[order[i]] = i;
        }
        return WindowedTopologicalOrder{std::move(order), std::move(position)};
    }

    // 下限の同じ頂点が続く箇所はまとめて数え、同じ場所への書き込みを減らす。
    for (int v = 0; v < n;)
    {
        const int begin = v++;
        const int left = bounds[begin].first;
        while (v < n && bounds[v].first == left)
        {
            ++v;
        }
        position[left] += v - begin;
    }
    // 先頭i個の順位に割り当てられる頂点がi個より少なければ解はない。
    int spare = 0;
    bool distinct = true;
    for (const int count : position)
    {
        spare += count - 1;
        if (spare < 0)
        {
            return std::nullopt;
        }
        distinct &= count == 1;
    }
    if (distinct)
    {
        // 下限がすべて異なるなら、下限自体が条件を満たす順列になる。
        for (int v = 0; v < n; ++v)
        {
            position[v] = bounds[v].first;
            order[position[v]] = v;
        }
        return WindowedTopologicalOrder{std::move(order), std::move(position)};
    }

    // 各辺で下限が狭義単調増加なので、上限を逆順に狭めても区間は空にならない。
    if (first_outgoing < n)
    {
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int u = *it;
            for (const int v : graph[u])
            {
                bounds[u].second = std::min(bounds[u].second, bounds[v].second - 1);
            }
        }
    }

    // 上限の小さい順に処理し、同じ上限では頂点番号の小さいものを先に置く。
    // orderは各順位を最後の候補とする頂点のリストの先頭、positionは次の頂点を表す。
    std::fill(order.begin(), order.end(), -1);
    for (int v = n; v-- > 0;)
    {
        position[v] = std::exchange(order[bounds[v].second - 1], v);
    }

    using Word = std::uint64_t;
    struct Block
    {
        Word free = ~Word{0};
        int parent = -1;
        int right = 0;
    };
    // 順位nは常に空きの番兵。空きのなくなったブロックを右隣とまとめる。
    // 根のrightは、同じ成分の中で唯一空きが残る最も右のブロック。
    const int count = n / 64 + 1;
    std::vector<Block> blocks(count);
    for (int i = 0; i < count; ++i)
    {
        blocks[i].right = i;
    }
    const auto root = [&](int x)
    {
        while (blocks[x].parent >= 0)
        {
            const int parent = blocks[x].parent;
            if (blocks[parent].parent < 0)
            {
                return parent;
            }
            blocks[x].parent = blocks[parent].parent;
            x = blocks[x].parent;
        }
        return x;
    };
    for (int last = 0; last < n; ++last)
    {
        for (int v = order[last]; v != -1;)
        {
            const int first = bounds[v].first;
            int block = first / 64;
            Word bits = blocks[block].free & (~Word{0} << (first % 64));
            if (bits == 0)
            {
                block = blocks[root(block + 1)].right;
                bits = blocks[block].free;
            }
            const int bit = std::countr_zero(bits);
            const int rank = block * 64 + bit;
            if (rank > last)
            {
                return std::nullopt;
            }
            blocks[block].free ^= Word{1} << bit;
            if (blocks[block].free == 0)
            {
                int a = root(block), b = root(block + 1);
                const int right = blocks[b].right;
                if (blocks[a].parent > blocks[b].parent)
                {
                    std::swap(a, b);
                }
                blocks[a].parent += blocks[b].parent;
                blocks[b].parent = a;
                blocks[a].right = right;
            }
            // rank<=lastなので、まだ読んでいないリストの先頭は上書きしない。
            order[rank] = v;
            v = std::exchange(position[v], rank);
        }
    }
    return WindowedTopologicalOrder{std::move(order), std::move(position)};
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
