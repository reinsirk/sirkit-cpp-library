// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Near_Tree_Simple_Paths.cpp
// 参考（余分な辺が少ないグラフの単純パス）: https://atcoder.jp/contests/abc419/editorial/13636
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/near_tree_simple_paths.md
//
// API一覧
// near_tree_simple_path_counts(n,edges,source,target): 長さiの単純パスの個数を添字iに格納した長さnのuint64_t列。個数が収まらなければoverflow_error。
// for_each_near_tree_simple_path(n,edges,source,target,visit): 各パスでvisit(辺数,区間列)を呼ぶ。voidなら継続、boolならfalseで終了。列挙順は未規定。
// NearTreePathSegment{from,to,edge_ids}: 区間を進行方向にたどる元の辺番号列。区間列と辺番号列は各visitの実行中のみ有効。
// n頂点m辺の無向グラフ。頂点と入力順の辺番号は0始まり。多重辺を区別し、自己ループは使わない。同じ端点なら空のパスだけ。
// 始点の連結成分で全域木に含まれない辺数をkとして各O(n+m+(k+1)2^k)時間、O(n+m)領域。visitの処理時間を別途加える。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_NEAR_TREE_SIMPLE_PATHS_DEFINED
#define SIRKIT_NEAR_TREE_SIMPLE_PATHS_DEFINED

struct NearTreePathSegment
{
    int from, to;
    std::span<const std::size_t> edge_ids;
};

namespace detail
{
struct NearTreePathGraph
{
    using Mask = std::uint64_t;
    static constexpr int kBits = std::numeric_limits<Mask>::digits;

    struct Node
    {
        std::size_t degree, edge;
    };
    struct Arc
    {
        int to, length;
        std::size_t next, offset;
    };

    // 縮約後の頂点番号0が終点。startが負なら終点に行けない。
    // 各無向辺の両向きの弧を添字2i+1, 2i+2に置く。添字0はリストの末尾。
    int start = -1;
    bool serial = false;
    std::vector<Arc> arcs{Arc{}};
    std::vector<std::size_t> ids, head;
    std::vector<int> vertex;

#ifndef SKIP_RUNTIME_CHECKS
    static void check(int n, int u, int v)
    {
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("near tree paths: invalid vertex");
        }
    }
#endif

    NearTreePathGraph(int n, std::span<const std::pair<int, int>> edges, int source, int target, bool record)
    {
#ifndef SKIP_RUNTIME_CHECKS
        check(n, source, target);
#endif
        // 両端点の次数を2増やし、葉の削除と鎖の縮約から守る。
        std::vector<Node> nodes(n);
        nodes[source].degree = nodes[target].degree = 2;
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            const auto [u, v] = edges[i];
#ifndef SKIP_RUNTIME_CHECKS
            check(n, u, v);
#endif
            if (u != v)
            {
                ++nodes[u].degree;
                ++nodes[v].degree;
                nodes[u].edge ^= i;
                nodes[v].edge ^= i;
            }
        }
        if (source == target)
        {
            start = 0;
            return;
        }

        // 葉では辺番号のXORが唯一の辺を指す。削除で新たにできた葉を続けて取り除く。
        const auto other = [&](int u, std::size_t i)
        {
            return edges[i].first ^ edges[i].second ^ u;
        };
        for (int u = 0; u < n; ++u)
        {
            int v = u;
            while (nodes[v].degree == 1)
            {
                nodes[v].degree = 0;
                const auto id = nodes[v].edge;
                v = other(v, id);
                --nodes[v].degree;
                nodes[v].edge ^= id;
            }
        }

        // 分岐点のedgeを隣接リストの先頭に転用する。初めて弧を付けた点の次数欄を1にする。
        auto add = [&](int u, int v, int length, std::size_t offset)
        {
            auto &node = nodes[u];
            if (node.degree > 2)
            {
                node.degree = 1;
                node.edge = 0;
            }
            arcs.push_back({v, length, node.edge, offset});
            node.edge = arcs.size() - 1;
        };
        if (record)
        {
            ids.reserve(edges.size() * 2);
        }
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            auto [u, v] = edges[i];
            if (nodes[u].degree == 0 || nodes[v].degree == 0)
            {
                continue;
            }
            if (nodes[u].degree == 2)
            {
                if (nodes[v].degree == 2)
                {
                    continue;
                }
                std::swap(u, v);
            }
            const auto offset = ids.size();
            std::size_t id = i;
            int length = 1;
            // 次数2の点では入ってきた辺をXORで除き、反対側の辺へ進む。
            while (nodes[v].degree == 2)
            {
                if (record)
                {
                    ids.push_back(id);
                }
                nodes[v].degree = 0;
                id ^= nodes[v].edge;
                v = other(v, id);
                ++length;
            }
            if (u == v)
            {
                continue;
            }
            if (record)
            {
                ids.push_back(id);
                for (auto j = ids.size(); j > offset; --j)
                {
                    ids.push_back(ids[j - 1]);
                }
            }
            add(u, v, length, offset);
            add(v, u, length, offset + length);
        }
        // 端点に戻る閉路しかない場合は、隣接リストがない。
        if (nodes[source].degree == 1 && nodes[target].degree == 1)
        {
            renumber_and_prune(nodes, source, target);
        }
    }

    void renumber_and_prune(std::vector<Node> &nodes, int source, int target)
    {
        // 終点を根に深さ優先探索する。次数欄は未訪問なら1、訪問後は発見順+2。
        struct Entry
        {
            int parent, low;
            std::size_t next;
        };
        std::vector<Entry> tree;
        auto enter = [&](int v, int parent)
        {
            const int order = static_cast<int>(vertex.size());
            nodes[v].degree = vertex.size() + 2;
            vertex.push_back(v);
            head.push_back(nodes[v].edge);
            tree.push_back({parent, order, nodes[v].edge});
            return order;
        };
        int top = enter(target, -1);
        while (top >= 0)
        {
            auto &item = tree[top];
            if (item.next != 0)
            {
                const int v = arcs[item.next].to;
                item.next = arcs[item.next].next;
                if (nodes[v].degree == 1)
                {
                    top = enter(v, top);
                }
                else
                {
                    item.low = std::min(item.low, static_cast<int>(nodes[v].degree - 2));
                }
            }
            else
            {
                top = item.parent;
                if (top >= 0)
                {
                    tree[top].low = std::min(tree[top].low, item.low);
                }
            }
        }
        if (nodes[source].degree == 1)
        {
            return;
        }
        start = static_cast<int>(nodes[source].degree - 2);

        // lowを、終点に戻る際に必ず通る最も近い祖先に置き換える。
        for (int v = 1; v < static_cast<int>(tree.size()); ++v)
        {
            const int p = tree[v].parent;
            tree[v].low = tree[v].low >= p ? p : tree[p].low;
        }
        for (int u = 0; u < static_cast<int>(tree.size()); ++u)
        {
            auto *link = &head[u];
            while (*link != 0)
            {
                auto &arc = arcs[*link];
                arc.to = static_cast<int>(nodes[arc.to].degree - 2);
                if (tree[arc.to].low == u)
                {
                    // ここへ進むとuへの再訪が必要になる。
                    *link = arc.next;
                }
                else
                {
                    link = &arc.next;
                }
            }
        }

        // 親へ戻る弧は残る。行き先が一つなら親へ進むので、いつか根に着く。
        for (int u = start; u != 0; u = arcs[head[u]].to)
        {
            for (auto j = arcs[head[u]].next; j != 0; j = arcs[j].next)
            {
                if (arcs[j].to != arcs[head[u]].to)
                {
                    return;
                }
            }
        }
        serial = true;
    }

    static void add_count(std::uint64_t &value, std::uint64_t delta)
    {
        if (delta > std::numeric_limits<std::uint64_t>::max() - value)
        {
            throw std::overflow_error("near tree paths: too many paths");
        }
        value += delta;
    }

    void count_serial(std::span<std::uint64_t> counts) const
    {
        std::vector<int> lengths{0};
        std::vector<std::pair<int, std::uint64_t>> saved;
        int lo = 0, hi = 0;
        counts[0] = 1;
        for (int u = start; u != 0; u = arcs[head[u]].to)
        {
            int left = std::numeric_limits<int>::max(), right = 0;
            const auto advance = [&](int length, std::uint64_t ways)
            {
                for (auto j = head[u]; j != 0; j = arcs[j].next)
                {
                    const int next = length + arcs[j].length;
                    if (counts[next] == 0)
                    {
                        lengths.push_back(next);
                        left = std::min(left, next);
                        right = std::max(right, next);
                    }
                    add_count(counts[next], ways);
                }
            };
            // 長さが密なら、長い順に更新して同じ配列を使える。
            if (static_cast<std::size_t>(hi - lo) / 2 < lengths.size())
            {
                lengths.clear();
                for (int i = hi; i >= lo; --i)
                {
                    const auto ways = std::exchange(counts[i], 0);
                    if (ways != 0)
                    {
                        advance(i, ways);
                    }
                }
            }
            else
            {
                // 大きな空白があるときは、実現できる長さだけを退避する。
                saved.clear();
                for (int i : lengths)
                {
                    saved.emplace_back(i, std::exchange(counts[i], 0));
                }
                lengths.clear();
                for (const auto &[length, ways] : saved)
                {
                    advance(length, ways);
                }
            }
            lo = left;
            hi = right;
        }
    }

    template <class Extend>
    void walk_masks(Extend &extend) const
    {
        struct Choice
        {
            int ends, length;
        };
        // allowedは進める辺、incidentは向きによらず接する辺。終点から先へは進まない。
        std::array<Choice, kBits> choices;
        std::array<Mask, kBits> incident{}, allowed{};
        for (int u = 1; u < static_cast<int>(vertex.size()); ++u)
        {
            for (auto j = head[u]; j != 0; j = arcs[j].next)
            {
                const auto &arc = arcs[j];
                const auto id = (j - 1) / 2;
                const auto mask = Mask{1} << id;
                choices[id] = {u ^ arc.to, arc.length};
                allowed[u] |= mask;
                incident[u] |= mask;
                incident[arc.to] |= mask;
            }
        }
        struct Frame
        {
            int u, length;
            Mask remaining, free;
        };
        std::array<Frame, kBits> stack;
        int depth = 0;
        stack[0] = {start, 0, allowed[start], ~incident[start]};
        while (depth >= 0)
        {
            auto &frame = stack[depth];
            if (!frame.remaining)
            {
                --depth;
                continue;
            }
            const int id = std::countr_zero(frame.remaining);
            frame.remaining &= frame.remaining - 1;
            const int v = choices[id].ends ^ frame.u;
            const int length = frame.length + choices[id].length;
            // 両向きのうち行き先がvの弧を選ぶ。
            const int j = 2 * id + 1;
            if (!extend(depth, frame.u, v, length, j + (arcs[j].to != v)))
            {
                return;
            }
            // 既に通った頂点に接する辺はまとめて除く。
            const Mask options = frame.free & allowed[v];
            if (options)
            {
                stack[++depth] = {v, length, options, frame.free & ~incident[v]};
            }
        }
    }

    template <class Extend>
    void walk_lists(Extend &extend) const
    {
        struct Frame
        {
            int u, length;
            std::size_t next;
        };
        std::vector<Frame> stack(vertex.size());
        std::vector<unsigned char> active(vertex.size());
        int depth = 0;
        stack[0] = {start, 0, head[start]};
        active[start] = 1;
        while (depth >= 0)
        {
            auto &frame = stack[depth];
            if (frame.next == 0)
            {
                active[frame.u] = 0;
                --depth;
                continue;
            }
            const auto id = frame.next;
            const auto &arc = arcs[frame.next];
            frame.next = arc.next;
            if (active[arc.to])
            {
                continue;
            }
            const int length = frame.length + arc.length;
            if (!extend(depth, frame.u, arc.to, length, id))
            {
                return;
            }
            if (arc.to != 0)
            {
                active[arc.to] = 1;
                stack[++depth] = {arc.to, length, head[arc.to]};
            }
        }
    }

    template <class Extend>
    void walk(Extend extend) const
    {
        if (start < 0)
        {
            return;
        }
        if (!serial && vertex.size() <= kBits && arcs.size() <= 2 * kBits + 1)
        {
            walk_masks(extend);
        }
        else
        {
            walk_lists(extend);
        }
    }
};
} // namespace detail

[[nodiscard]] inline std::vector<std::uint64_t> near_tree_simple_path_counts(int n, std::span<const std::pair<int, int>> edges, int source, int target)
{
    const detail::NearTreePathGraph graph(n, edges, source, target, false);
    std::vector<std::uint64_t> counts(n);
    if (graph.start == 0)
    {
        counts[0] = 1;
    }
    else if (graph.serial)
    {
        graph.count_serial(counts);
    }
    else
    {
        const auto count = [&](int, int, int to, int length, std::size_t)
        {
            if (to == 0)
            {
                detail::NearTreePathGraph::add_count(counts[length], 1);
            }
            return true;
        };
        graph.walk(count);
    }
    return counts;
}

template <class Visit>
void for_each_near_tree_simple_path(int n, std::span<const std::pair<int, int>> edges, int source, int target, Visit &&visit)
{
    const detail::NearTreePathGraph graph(n, edges, source, target, true);
    if (graph.start == 0)
    {
        visit(0, std::span<const NearTreePathSegment>{});
        return;
    }
    std::vector<NearTreePathSegment> path(graph.vertex.size());
    const auto emit = [&](int depth, int u, int v, int length, std::size_t id)
    {
        const auto &arc = graph.arcs[id];
        const auto edges_in_order = std::span<const std::size_t>(graph.ids).subspan(arc.offset, arc.length);
        path[depth] = {graph.vertex[u], graph.vertex[v], edges_in_order};
        if (v != 0)
        {
            return true;
        }
        const auto parts = std::span<const NearTreePathSegment>(path).first(depth + 1);
        using Result = decltype(visit(length, parts));
        if constexpr (std::is_void_v<Result>)
        {
            visit(length, parts);
            return true;
        }
        else
        {
            static_assert(std::is_same_v<Result, bool>);
            return visit(length, parts);
        }
    };
    graph.walk(emit);
}
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
