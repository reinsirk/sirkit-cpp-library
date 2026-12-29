#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 77359f963ed45fbb5fd46e64eaa124582a3f9cff7687838686c4848d4ab1c517
// Verify: https://atcoder.jp/contests/past202104-open/tasks/past202104_o
// Submission: https://atcoder.jp/contests/past202104-open/submissions/81752571

// Library: Graph/Near_Tree_Distances.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/near_tree_distances.md
//
// API一覧
// NearTreeDistances(n, edges): 無向・非重み付きグラフを前処理。多重辺・自己辺も可。
//   成分iの頂点数をn_i、辺数をm_i、余分な辺数をk_i=m_i-n_i+1とする。
//   時間O(sum_i((k_i+1)(n_i+m_i)))、領域O(m+sum_i((k_i+1)n_i))。
// size(): 頂点数。O(1)。
// distance(u,v): 最短路の辺数。非連結なら-1。同じ成分iならO(k_i+1)、k_i<=17または非連結ならO(1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_NEAR_TREE_DISTANCES_DEFINED
#define SIRKIT_NEAR_TREE_DISTANCES_DEFINED

namespace detail
{
inline std::size_t near_tree_table_size(std::size_t rows, std::size_t columns)
{
    if (rows != 0 && columns > std::vector<int>().max_size() / rows)
    {
        throw std::length_error("NearTreeDistances: distance table too large");
    }
    return rows * columns;
}
} // namespace detail

class NearTreeDistances
{
    static constexpr int kJunctionLimit = 32;

    // Equal (path,offset) pairs identify a single attachment tree. Negative
    // path IDs distinguish trees and isolated cycles without a table lookup.
    struct Location
    {
        int path = -1;
        int offset = 0;
        int depth = 0;
        unsigned label = 0;
        unsigned levels = 0;
    };

    // base indexes the first junction row or a complete hub matrix.
    // A negative first marks a hub table of width length. A negative base marks a cycle.
    struct Path
    {
        int base;
        int first;
        int last;
        int length;
    };

public:
    NearTreeDistances(int n, std::span<const std::pair<int, int>> edges)
        : vertices_(checked_size(n)), head_depth_(n)
    {
        std::vector<Node> nodes(n);
        Adjacency graph(edges, nodes, *this);
        std::vector<int> order;
        order.reserve(n);
        peel(nodes, order);
        // Removing a leaf consumes one edge. If none remain, the whole
        // graph is a forest and we already have the order needed for LCA.
        if (order.size() != graph.offsets.back() / 2)
        {
            prepare_components(graph, nodes, order);
        }
        label_trees(nodes, order);
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(vertices_.size());
    }

    [[nodiscard]] int distance(int from, int to) const
    {
        check_vertex(from);
        check_vertex(to);
        const auto &a = vertices_[from];
        const auto &b = vertices_[to];
        if (a.path == b.path)
        {
            if (a.offset == b.offset)
            {
                return tree_distance(a, b);
            }
            const int direct = std::abs(a.offset - b.offset);
            if (a.path < 0)
            {
                const int length = paths_[-1 - a.path].length;
                return a.depth + b.depth + std::min(direct, length - direct);
            }
            const auto &p = paths_[a.path];
            if (p.first < 0)
            {
                return distance_via_hubs(a, b, p);
            }
            const int shortcut = rows_[p.base + p.first][p.last];
            const auto around = static_cast<std::int64_t>(p.length - direct) + shortcut;
            return static_cast<int>(std::min<std::int64_t>(direct, around)) + a.depth + b.depth;
        }
        if (a.path < 0 || b.path < 0)
        {
            return -1;
        }
        const auto &p = paths_[a.path];
        const auto &q = paths_[b.path];
        if (p.base != q.base)
        {
            return -1;
        }
        const auto via = [&](int junction)
        {
            const auto &row = rows_[p.base + junction];
            const auto left = static_cast<std::int64_t>(row[q.first]) + b.offset;
            const auto right = static_cast<std::int64_t>(row[q.last]) + q.length - b.offset;
            return std::min(left, right);
        };
        const auto best = std::min(a.offset + via(p.first), p.length - a.offset + via(p.last));
        return static_cast<int>(best) + a.depth + b.depth;
    }

private:
    static int checked_size(int n)
    {
        if (n < 0)
        {
            throw std::length_error("NearTreeDistances: negative size");
        }
        return n;
    }

    void check_vertex(int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (v < 0 || v >= size())
        {
            throw std::out_of_range("NearTreeDistances: invalid vertex");
        }
#else
        static_cast<void>(v);
#endif
    }

    struct Node
    {
        int degree = 0;
        int work = 0; // Neighbor XOR, then non-tree degree or preorder cursor.
        int parent = -1;
        int total = 1;
    };

    // Drop loops and repeated neighbors before computing degrees.
    struct Adjacency
    {
        std::vector<std::size_t> offsets;
        std::vector<int> ends;

        Adjacency(std::span<const std::pair<int, int>> edges, std::vector<Node> &nodes, const NearTreeDistances &owner)
            : offsets(nodes.size() + 1)
        {
            for (const auto &[u, v] : edges)
            {
                owner.check_vertex(u);
                owner.check_vertex(v);
                if (u != v)
                {
                    ++offsets[u];
                    ++offsets[v];
                }
            }
            for (std::size_t i = 1; i < offsets.size(); ++i)
            {
                offsets[i] += offsets[i - 1];
            }
            ends.resize(offsets.back());
            for (auto it = edges.rbegin(); it != edges.rend(); ++it)
            {
                const auto &[u, v] = *it;
                if (u != v)
                {
                    ends[--offsets[u]] = v;
                    ends[--offsets[v]] = u;
                }
            }
            std::size_t write = 0;
            for (int u = 0; u < owner.size(); ++u)
            {
                const auto start = offsets[u];
                offsets[u] = write;
                for (auto j = start; j < offsets[u + 1]; ++j)
                {
                    const int v = ends[j];
                    if (nodes[v].parent != u)
                    {
                        nodes[v].parent = u;
                        ends[write++] = v;
                        ++nodes[u].degree;
                        nodes[u].work ^= v;
                    }
                }
            }
            offsets.back() = write;
            for (auto &node : nodes)
            {
                node.parent = -1;
            }
        }

        std::span<const int> operator[](int u) const
        {
            return std::span<const int>(ends).subspan(offsets[u], offsets[u + 1] - offsets[u]);
        }
    };

    // The XOR of the neighbors left in the core reveals the sole neighbor of a leaf.
    static void peel(std::vector<Node> &nodes, std::vector<int> &order)
    {
        for (int start = 0; start < static_cast<int>(nodes.size()); ++start)
        {
            int u = start;
            while (nodes[u].degree == 1)
            {
                int p = nodes[u].work;
                if (nodes[p].degree == 1 && nodes[p].total < nodes[u].total)
                {
                    std::swap(u, p);
                }
                nodes[u].degree = 0;
                nodes[u].parent = p;
                order.push_back(u);
                --nodes[p].degree;
                nodes[p].work ^= u;
                nodes[p].total += nodes[u].total;
                u = p;
            }
        }
    }

    void prepare_components(Adjacency &graph, std::vector<Node> &nodes, std::vector<int> &order)
    {
        std::vector<int> component, junctions, pending;
        // Start each BFS where the smallest original vertex enters the core.
        // A zero marker means a component without a core.
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int p = nodes[*it].parent;
            vertices_[*it].depth = nodes[p].degree ? p + 1 : vertices_[p].depth;
        }
        for (int start = 0; start < size(); ++start)
        {
            const int root = nodes[start].degree ? start : vertices_[start].depth - 1;
            if (root < 0 || vertices_[root].path != -1)
            {
                continue;
            }
            component.clear();
            junctions.clear();
            component.push_back(root);
            vertices_[root].path = -2;
            for (std::size_t i = 0; i < component.size(); ++i)
            {
                const int u = component[i];
                if (nodes[u].degree > 2)
                {
                    junctions.push_back(u);
                }
                for (const int v : graph[u])
                {
                    if (nodes[v].degree && vertices_[v].path == -1)
                    {
                        vertices_[v].path = -2;
                        vertices_[v].depth = vertices_[u].depth + 1;
                        nodes[v].parent = u;
                        component.push_back(v);
                    }
                }
            }
            const std::uint64_t r = junctions.size();
            if (r > kJunctionLimit && r * r > component.size())
            {
                // A hub can cover at most its degree in non-tree edges.
                // For bounded degree, permit a larger junction table.
                const auto limit = std::uint64_t{96} * component.size() / (r * r);
                if (limit < 3 || std::any_of(junctions.begin(), junctions.end(),
                                             [&](int v)
                                             {
                                                 return static_cast<unsigned>(nodes[v].degree) > limit;
                                             }))
                {
                    prepare_hubs(graph, nodes, component, pending, order);
                    continue;
                }
            }
            for (const int v : component)
            {
                nodes[v].parent = -1;
            }
            if (junctions.empty())
            {
                prepare_cycle(nodes, component);
            }
            else
            {
                prepare_paths(graph, nodes, junctions);
            }
        }
    }

    void prepare_cycle(const std::vector<Node> &nodes, const std::vector<int> &component)
    {
        const int id = static_cast<int>(paths_.size());
        const int length = static_cast<int>(component.size());
        paths_.push_back({-1, 0, 0, length});
        int prev = component[1], u = component[0];
        for (int i = 0; i < length; ++i)
        {
            vertices_[u].path = id;
            vertices_[u].offset = i;
            const int next = nodes[u].work ^ prev;
            prev = u;
            u = next;
        }
    }

    // A junction lies on a path of length zero. Other paths can return to the same junction.
    void prepare_paths(const Adjacency &graph, const std::vector<Node> &nodes, const std::vector<int> &junctions)
    {
        const int base = static_cast<int>(rows_.size());
        const int count = static_cast<int>(junctions.size());
        for (int i = 0; i < count; ++i)
        {
            const int u = junctions[i];
            vertices_[u].path = static_cast<int>(paths_.size());
            paths_.push_back({base, i, i, 0});
            rows_.emplace_back(count, std::numeric_limits<int>::max())[i] = 0;
        }
        for (int i = 0; i < count; ++i)
        {
            const int u = junctions[i];
            for (const int v : graph[u])
            {
                if (!nodes[v].degree || (nodes[v].degree == 2 && vertices_[v].path != -2))
                {
                    continue;
                }
                int prev = u, cur = v, length = 1;
                while (nodes[cur].degree == 2)
                {
                    vertices_[cur].path = static_cast<int>(paths_.size());
                    vertices_[cur].offset = length;
                    const int next = nodes[cur].work ^ prev;
                    prev = cur;
                    cur = next;
                    ++length;
                }
                const int j = paths_[vertices_[cur].path].first;
                if (length > 1)
                {
                    paths_.push_back({base, i, j, length});
                }
                rows_[base + j][i] = rows_[base + i][j] = std::min(rows_[base + i][j], length);
            }
        }
        // Distances are symmetric. Keep only the lower triangle current,
        // restoring the pivot row before using it. Pivot distances cannot
        // improve by going through the pivot itself.
        for (int k = 0; k < count; ++k)
        {
            auto &via = rows_[base + k];
            for (int j = k + 1; j < count; ++j)
            {
                via[j] = rows_[base + j][k];
            }
            for (int i = 0; i < count; ++i)
            {
                auto &row = rows_[base + i];
                const auto d = static_cast<unsigned>(via[i]);
                if (d == static_cast<unsigned>(std::numeric_limits<int>::max()))
                {
                    continue;
                }
                for (int j = 0; j < i; ++j)
                {
                    row[j] = static_cast<int>(std::min(static_cast<unsigned>(row[j]), d + via[j]));
                }
            }
        }
        for (int i = 0; i < count; ++i)
        {
            for (int j = i + 1; j < count; ++j)
            {
                rows_[base + i][j] = rows_[base + j][i];
            }
        }
    }

    // A non-tree edge needs a hub at just one endpoint. Try both the smaller
    // index and the higher non-tree degree, then retain the smaller cover.
    std::vector<int> choose_hubs(Adjacency &graph, std::vector<Node> &nodes, const std::vector<int> &component, std::vector<std::span<const int>> &links)
    {
        const int id = static_cast<int>(paths_.size());
        const int count = static_cast<int>(component.size());
        for (int i = 0; i < count; ++i)
        {
            const int u = component[i];
            vertices_[u].path = id;
            vertices_[u].offset = i;
            int degree = 0;
            for (const int v : graph[u])
            {
                if (nodes[v].degree && nodes[v].parent != u && nodes[u].parent != v)
                {
                    ++degree;
                }
            }
            nodes[u].work = degree;
        }
        std::vector<int> hubs;
        std::vector<bool> lower(count);
        std::size_t budget = 0;
        // Compact each row in place and remap neighbors to core indices.
        for (const int u : component)
        {
            auto neighbors = std::span<int>(graph.ends).subspan(graph.offsets[u], nodes[u].degree);
            int used = 0;
            for (const int v : graph[u])
            {
                if (!nodes[v].degree)
                {
                    continue;
                }
                neighbors[used++] = vertices_[v].offset;
                if (u >= v || nodes[v].parent == u || nodes[u].parent == v)
                {
                    continue;
                }
                if (!lower[vertices_[u].offset] && !lower[vertices_[v].offset])
                {
                    lower[vertices_[u].offset] = true;
                    ++budget;
                }
                if (nodes[u].work >= 0 && nodes[v].work >= 0)
                {
                    const int h = nodes[u].work >= nodes[v].work ? u : v;
                    nodes[h].work = -1;
                    hubs.push_back(vertices_[h].offset);
                }
            }
            links[vertices_[u].offset] = neighbors;
        }
        if (hubs.size() > budget)
        {
            hubs.clear();
            for (int i = 0; i < count; ++i)
            {
                if (lower[i])
                {
                    hubs.push_back(i);
                }
            }
        }
        return hubs;
    }

    struct HubBfs
    {
        using Word = std::uint64_t;
        std::span<const std::span<const int>> links;
        std::vector<int> &pending;
        std::vector<Word> adjacency, unseen;

        HubBfs(std::span<const std::span<const int>> neighbors, std::vector<int> &queue)
            : links(neighbors), pending(queue)
        {
            // Every vertex in the core is reachable and is enqueued once.
            pending.resize(links.size());
            // Scan 64 destinations at once if the matrix costs no more than
            // the corresponding adjacency lists. Thus c * words <= e.
            const auto words = (links.size() + 63) / 64;
            std::size_t degree_sum = 0;
            for (const auto row : links)
            {
                degree_sum += row.size();
            }
            if (words <= degree_sum / 2 / links.size())
            {
                adjacency.resize(words * links.size());
                unseen.resize(words);
                for (int i = 0; i < static_cast<int>(links.size()); ++i)
                {
                    auto *bits = adjacency.data() + i * words;
                    for (const int v : links[i])
                    {
                        bits[v / 64] |= Word{1} << (v % 64);
                    }
                }
            }
        }

        void run(int hub, std::vector<int> &distance)
        {
            const int count = static_cast<int>(links.size());
            pending[0] = hub;
            int next_slot = 1;
            if (!adjacency.empty())
            {
                const std::size_t words = unseen.size();
                std::fill(unseen.begin(), unseen.end(), ~Word{0});
                unseen[hub / 64] ^= Word{1} << (hub % 64);
                distance[hub] = 0;
                for (int i = 0; next_slot < count; ++i)
                {
                    const int a = pending[i];
                    const int next = distance[a] + 1;
                    const auto *neighbors = adjacency.data() + a * words;
                    for (std::size_t w = 0; w < words; ++w)
                    {
                        Word found = unseen[w] & neighbors[w];
                        unseen[w] ^= found;
                        while (found != 0)
                        {
                            const int b = static_cast<int>(w * 64) + std::countr_zero(found);
                            found &= found - 1;
                            distance[b] = next;
                            pending[next_slot++] = b;
                        }
                    }
                }
                return;
            }
            std::fill(distance.begin(), distance.end(), -1);
            distance[hub] = 0;
            // Reaching the last vertex fixes every distance.
            for (int i = 0; next_slot < count; ++i)
            {
                const int a = pending[i];
                const int next = distance[a] + 1;
                for (const int b : links[a])
                {
                    if (distance[b] < 0)
                    {
                        distance[b] = next;
                        pending[next_slot++] = b;
                    }
                }
            }
        }
    };

    // BFS writes columns, while queries read rows. Transpose several columns
    // together, subtracting the core depth to offset the spanning tree depth.
    void prepare_hubs(Adjacency &graph, std::vector<Node> &nodes, const std::vector<int> &component, std::vector<int> &pending, std::vector<int> &order)
    {
        const int base = static_cast<int>(rows_.size());
        const int count = static_cast<int>(component.size());
        std::vector<std::span<const int>> links(count);
        const auto hubs = choose_hubs(graph, nodes, component, links);
        // A component with many junctions uses a single row-major matrix.
        // Its number of rows is positive and the number of hubs is at most count.
        auto &table = rows_.emplace_back(detail::near_tree_table_size(component.size(), hubs.size()));

        HubBfs search(links, pending);
        const std::size_t width = std::min<std::size_t>(hubs.size(), 16);
        std::vector<std::vector<int>> block(width);
        for (auto &row : block)
        {
            row.resize(count);
        }
        for (std::size_t first = 0; first < hubs.size(); first += width)
        {
            const auto active = std::min(width, hubs.size() - first);
            for (std::size_t j = 0; j < active; ++j)
            {
                search.run(hubs[first + j], block[j]);
            }
            for (int i = 0; i < count; ++i)
            {
                auto *row = table.data() + i * hubs.size();
                const int depth = vertices_[component[i]].depth;
                for (std::size_t j = 0; j < active; ++j)
                {
                    row[first + j] = block[j][i] - depth;
                }
            }
        }
        paths_.push_back({base, -1, -1, static_cast<int>(hubs.size())});
        for (int i = count - 1; i > 0; --i)
        {
            const int v = component[i];
            order.push_back(v);
            nodes[nodes[v].parent].total += nodes[v].total;
        }
    }

    [[nodiscard]] int distance_via_hubs(const Location &a, const Location &b, const Path &p) const
    {
        const auto *table = rows_[p.base].data();
        const auto *x = table + static_cast<std::size_t>(a.offset) * p.length;
        const auto *y = table + static_cast<std::size_t>(b.offset) * p.length;
        // Each adjusted distance plus the endpoint depth is in [0,n-1].
        // Their sum fits unsigned even when a row entry is negative.
        const auto depth = static_cast<unsigned>(a.depth) + b.depth;
        auto best = static_cast<unsigned>(tree_distance(a, b));
        for (int i = 0; i < p.length; ++i)
        {
            best = std::min(best, depth + x[i] + y[i]);
        }
        return static_cast<int>(best);
    }

    // All callers supply a positive value.
    static unsigned leading_bit(unsigned value)
    {
        return 1U << (std::numeric_limits<unsigned>::digits - 1 - std::countl_zero(value));
    }

    static unsigned lowbit(unsigned value)
    {
        return value & (0U - value);
    }

    // Schieber-Vishkin labels. Subtrees receive consecutive 1-based preorder intervals.
    void label_trees(std::vector<Node> &nodes, const std::vector<int> &order)
    {
        const auto label = [&](int u, int start)
        {
            auto &x = vertices_[u];
            auto &node = nodes[u];
            node.work = start;
            const unsigned end = static_cast<unsigned>(start) + node.total - 1;
            const unsigned high = leading_bit((static_cast<unsigned>(start) - 1) ^ end);
            x.label = end & (0U - high);
            // At the highest differing bit, end has a one. After
            // clearing all lower bits this is exactly lowbit(x.label).
            x.levels = high;
        };
        int next_tree = -1 - static_cast<int>(paths_.size());
        int cursor = 0;
        for (int u = 0; u < size(); ++u)
        {
            if (nodes[u].parent < 0)
            {
                // A singleton tree is only compared with itself. Its
                // default label already makes that distance zero.
                if (nodes[u].total > 1)
                {
                    label(u, cursor + 1);
                    cursor += nodes[u].total;
                }
                vertices_[u].depth = 0;
                if (!nodes[u].degree)
                {
                    vertices_[u].path = next_tree--;
                }
                else if (paths_[vertices_[u].path].base < 0)
                {
                    vertices_[u].path = -1 - vertices_[u].path;
                }
            }
        }
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int u = *it, p = nodes[u].parent;
            label(u, nodes[p].work + 1);
            nodes[p].work += nodes[u].total;
            auto &x = vertices_[u];
            const auto &parent = vertices_[p];
            x.depth = parent.depth + 1;
            if (!nodes[u].degree)
            {
                x.path = parent.path;
                x.offset = parent.offset;
            }
            x.levels |= parent.levels;
            if (x.label != parent.label)
            {
                head_depth_[x.label - 1] = parent.depth;
            }
        }
    }

    // The highest differing bit bounds the common chain from below.
    // Enter it at each vertex's own depth or at the parent of the next chain.
    int tree_distance(const Location &a, const Location &b) const
    {
        if (a.label == b.label)
        {
            return std::abs(a.depth - b.depth);
        }
        if ((a.depth | b.depth) <= 1)
        {
            return a.depth + b.depth;
        }
        const unsigned fork = leading_bit(a.label ^ b.label);
        const unsigned h = lowbit(a.levels & b.levels & (0U - fork));
        const auto entry = [&](const Location &x)
        {
            const unsigned lower = x.levels & (h - 1);
            if (!lower)
            {
                return x.depth;
            }
            const unsigned w = leading_bit(lower);
            return head_depth_[((x.label & (0U - w)) | w) - 1];
        };
        const int depth = std::min(entry(a), entry(b));
        return (a.depth - depth) + (b.depth - depth);
    }

    std::vector<Location> vertices_;
    std::vector<int> head_depth_;
    std::vector<Path> paths_;
    std::vector<std::vector<int>> rows_;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif


#include <utility>
#include <vector>

int main()
{
    int n{}, m{}, q{};
    verify_in >> n >> m;
    std::vector<std::pair<int, int>> edges(m);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    const sirkit::NearTreeDistances distances(n, edges);
    verify_in >> q;
    while (q-- > 0)
    {
        int u{}, v{};
        verify_in >> u >> v;
        verify_out << distances.distance(u - 1, v - 1) << '\n';
    }
}
