// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Tree_Nearest_Marked.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_nearest_marked.md
//
// API一覧
// TreeNearestMarked(graph): 頂点0..n-1の単純無向木。最初はマークなし。O(1+n)時間・領域。
// set_marked(v,marked=true): マークの有無を設定。toggle(v): 反転して新しい状態を返す。各最悪O(log(n+1))。
// nearest(v): 距離が最小のマーク済み頂点と辺数距離を返す。距離が等しければ最小の頂点番号。
// 戻り値はoptional<Result>、Result{vertex,distance}。マークがなければnullopt。最悪O(log(n+1))。
// marked(v)/size(): マークの有無/頂点数。各O(1)。
// コピーした木のマークは独立。コピーはO(1+n)、ムーブ構築はO(1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_UNWEIGHTED_GRAPH_DEFINED
#define SIRKIT_UNWEIGHTED_GRAPH_DEFINED
using Graph = std::vector<std::vector<int>>;
#endif

#ifndef SIRKIT_TREE_NEAREST_MARKED_DEFINED
#define SIRKIT_TREE_NEAREST_MARKED_DEFINED

namespace detail
{
inline void check_tree_nearest_marked_size(std::size_t n)
{
    // 頂点番号と距離は 31 ビット、葉と内部節点を合わせた番号は 32 ビット。
    if (n > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
    {
        throw std::length_error("TreeNearestMarked: vertex count");
    }
}
} // namespace detail

class TreeNearestMarked
{
    using Key = std::int64_t;
    using Id = std::uint32_t;
    static constexpr auto kUnmarked = std::numeric_limits<Key>::max();
    static constexpr auto kRoot = std::numeric_limits<Id>::max();

    // マーク頂点の深さを d、その重鎖への合流点の深さを h とする。
    // 上位 32 ビットで top は d、bottom は d-2h を比較。下位は同距離の頂点番号。
    struct Minima
    {
        Key top = kUnmarked;
        Key bottom = kUnmarked;
        bool operator==(const Minima &) const = default;
    };

    enum class Position : std::uint8_t
    {
        head,
        interior,
        tail
    };

    struct Leaf
    {
        Id link = kRoot;
        int depth = 0;
        // link は更新の開始位置、point は鎖内の現在位置、chain は鎖全体。
        Id point = kRoot;
        Id chain = kRoot;
        int up = -1; // 重鎖の先頭の親
        int batch = -1;
        Position position = Position::interior;
        std::uint8_t bit = 0;
        bool marked = false;
        bool siblings = false;
    };

    struct Join
    {
        Id link = kRoot;
        // 同じ位置にぶら下がる部分木同士ならその位置の深さ。重鎖方向の結合なら -1。
        int depth;
        Minima child[2];
    };

    struct Vertex
    {
        int parent = -2, size = 1, heavy = -1;
        Id cluster = 0;
        int next = -1;
    };

    struct Batch
    {
        std::uint64_t mask;
        Id start;
    };
    std::vector<Batch> batches_;
    std::vector<int> ids_;
    std::vector<Leaf> leaves_;
    std::vector<Join> joins_;
    Minima root_;

    static constexpr Key pack(int d) noexcept
    {
        return static_cast<Key>(d) << 32;
    }

    static std::vector<int> traversal(const Graph &graph, std::vector<Vertex> &tree, std::vector<Leaf> &leaves)
    {
        std::vector<int> order;
        order.reserve(graph.size());
        // 分岐数の多い頂点を根にすると、近傍の照会が少ない鎖で済む。
        const auto start = static_cast<int>(std::max_element(graph.begin(), graph.end(), [](const auto &a, const auto &b)
                                                             {
                                                                 return a.size() < b.size();
                                                             }) -
                                            graph.begin());
        order.push_back(start);
        tree[start].parent = -1;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            const auto v = order[i];
#ifndef SKIP_RUNTIME_CHECKS
            bool parent_seen = v == start;
#endif
            for (auto u : graph[v])
            {
#ifndef SKIP_RUNTIME_CHECKS
                if (static_cast<std::size_t>(u) >= graph.size())
                {
                    throw std::invalid_argument("TreeNearestMarked: invalid endpoint");
                }
#endif
                if (u == tree[v].parent)
                {
#ifndef SKIP_RUNTIME_CHECKS
                    if (parent_seen)
                    {
                        throw std::invalid_argument("TreeNearestMarked: parallel edges");
                    }
                    parent_seen = true;
#endif
                    continue;
                }
#ifndef SKIP_RUNTIME_CHECKS
                if (tree[u].parent != -2)
                {
                    throw std::invalid_argument("TreeNearestMarked: not a tree");
                }
#endif
                tree[u].parent = v;
                leaves[u].depth = leaves[v].depth + 1;
                order.push_back(u);
            }
#ifndef SKIP_RUNTIME_CHECKS
            if (!parent_seen)
            {
                throw std::invalid_argument("TreeNearestMarked: missing reverse edge");
            }
#endif
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (order.size() != graph.size())
        {
            throw std::invalid_argument("TreeNearestMarked: disconnected");
        }
#endif
        return order;
    }

    // 部分木を結合した二分木。葉は元の頂点番号、内部節点の番号は n から開始。
    // 親へのリンクは 2 × 親の配列添字 + 左右の別。
    Id &link(Id id)
    {
        return id < leaves_.size() ? leaves_[id].link : joins_[id - leaves_.size()].link;
    }

    Id join(Id left, Id right, int depth)
    {
        const Id id = static_cast<Id>(joins_.size());
        link(left) = id * 2;
        link(right) = id * 2 + 1;
        joins_.push_back({kRoot, depth, {}});
        return static_cast<Id>(leaves_.size()) + id;
    }

    // 幅の累積値から各区間の中点を 2 倍した座標を作る。
    // 隣の座標との XOR のビット長が小さい境界から先に結合する。
    struct Builder
    {
        TreeNearestMarked &owner;
        std::vector<std::pair<int, Id>> stack;
        Id last = 0, previous = 0, width = 0;

        void merge(int depth)
        {
            last = owner.join(stack.back().second, last, depth);
            stack.pop_back();
        }

        void append(Id id, int size, int depth)
        {
            const Id point = width * 2 + static_cast<Id>(size);
            if (width != 0)
            {
                int rank = std::bit_width(point ^ previous);
                while (!stack.empty() && stack.back().first < rank)
                {
                    merge(depth);
                }
                stack.emplace_back(rank, last);
            }
            width += size;
            previous = point;
            last = id;
        }

        Id finish(int depth)
        {
            while (!stack.empty())
            {
                merge(depth);
            }
            width = 0;
            return last;
        }
    };

    void collect_leaves(int v, const std::vector<Vertex> &tree, Builder &builder)
    {
        for (int i = tree[v].next; i >= 0;)
        {
            const Id first = i;
            const Id start = static_cast<Id>(ids_.size());
            int count = 0;
            do
            {
                auto &leaf = leaves_[i];
                leaf.batch = static_cast<int>(batches_.size());
                leaf.up = v;
                leaf.bit = static_cast<std::uint8_t>(count++);
                ids_.push_back(i);
                i = tree[i].next;
            } while (i >= 0 && count < 64);
            builder.append(first, count, leaves_[v].depth);
            batches_.push_back({0, start});
        }
    }

    void collect_chain(int v, std::vector<Vertex> &tree, Builder &builder)
    {
        // 位置を表す節点が自分自身なら軽い子はいない。連続する部分をまとめる。
        auto straight = [&](int u)
        {
            return tree[u].cluster == static_cast<Id>(u);
        };
        for (int u = v; u >= 0;)
        {
            const auto &piece = tree[u];
            // 残りが 2 頂点なら通常の結合も 1 回で済む。
            if (piece.size >= 3 && straight(u) && straight(piece.heavy))
            {
                const Id start = static_cast<Id>(ids_.size());
                int count = 0;
                do
                {
                    auto &leaf = leaves_[u];
                    leaf.batch = static_cast<int>(batches_.size());
                    leaf.bit = static_cast<std::uint8_t>(count++);
                    leaf.point = piece.cluster;
                    ids_.push_back(u);
                    u = tree[u].heavy;
                } while (u >= 0 && straight(u) && count < 64);
                builder.append(piece.cluster, count, -1);
                batches_.push_back({0, start});
            }
            else
            {
                const int below = piece.heavy < 0 ? 0 : tree[piece.heavy].size;
                builder.append(piece.cluster, piece.size - below, -1);
                u = piece.heavy;
            }
        }
        tree[v].cluster = builder.finish(-1);
        for (int u = v; u >= 0; u = tree[u].heavy)
        {
            auto &leaf = leaves_[u];
            leaf.up = tree[v].parent;
            leaf.chain = tree[v].cluster;
            leaf.position = (u == v ? Position::head : tree[u].heavy < 0 ? Position::tail
                                                                         : Position::interior);
        }
    }

    void build(const Graph &graph)
    {
        std::vector<Vertex> tree(size());
        auto order = traversal(graph, tree, leaves_);
        Builder builder{*this, {}};
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int v = *it;
            auto &node = tree[v];
            if (node.parent >= 0)
            {
                auto &parent = tree[node.parent];
                parent.size += node.size;
                if (parent.heavy < 0 || tree[parent.heavy].size < node.size)
                {
                    parent.heavy = v;
                }
            }
        }
        // 同じ親を持つ軽い葉を頂点番号順につなぐ。マーク済みの最小番号だけが外部に必要。
        for (int i = static_cast<int>(size()) - 1; i >= 0; --i)
        {
            int p = tree[i].parent;
            if (tree[i].size == 1 && p >= 0 && tree[p].heavy != i)
            {
                tree[i].next = std::exchange(tree[p].next, i);
                leaves_[i].siblings = true;
            }
        }
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int v = *it;
            auto &node = tree[v];
            if (leaves_[v].siblings)
            {
                continue;
            }
            const int depth = leaves_[v].depth;
            builder.append(v, 1, depth);
            for (int u : graph[v])
            {
                if (u != node.parent && u != node.heavy && tree[u].size > 1)
                {
                    builder.append(tree[u].cluster, tree[u].size, depth);
                }
            }
            collect_leaves(v, tree, builder);
            node.cluster = builder.finish(depth);
            leaves_[v].point = node.cluster;
            if (node.parent < 0 || tree[node.parent].heavy != v)
            {
                collect_chain(v, tree, builder);
            }
        }
        for (auto &leaf : leaves_)
        {
            if (leaf.siblings)
            {
                continue;
            }
            leaf.point = link(leaf.point);
            leaf.chain = link(leaf.chain);
        }
    }

    void check_vertex(int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(v) >= size())
        {
            throw std::out_of_range("TreeNearestMarked: vertex");
        }
#else
        static_cast<void>(v);
#endif
    }

    Key first(const Batch &batch, std::uint64_t bits) const noexcept
    {
        const int v = ids_[batch.start + std::countr_zero(bits)];
        return pack(leaves_[v].depth) + v;
    }

    Key last(const Batch &batch, std::uint64_t bits) const noexcept
    {
        const int v = ids_[batch.start + (63 - std::countl_zero(bits))];
        return v - pack(leaves_[v].depth);
    }

    void write_marked(int v, bool marked) noexcept
    {
        if (leaves_[v].marked == marked)
        {
            return;
        }
        leaves_[v].marked = marked;
        Minima value;
        auto id = v;
        if (leaves_[v].batch >= 0)
        {
            auto &batch = batches_[leaves_[v].batch];
            const auto bit = std::uint64_t{1} << leaves_[v].bit;
            batch.mask ^= bit;
            // 兄弟なら最初の 1、鎖なら最初と最後の 1 だけが外部から見える。
            const auto earlier = batch.mask & (bit - 1);
            const auto later = batch.mask & ~(bit | (bit - 1));
            if (earlier != 0 && (leaves_[v].siblings || later != 0))
            {
                return;
            }
            id = ids_[batch.start];
            if (batch.mask != 0)
            {
                value.top = first(batch, batch.mask);
                const auto d = pack(leaves_[v].depth);
                value.bottom = leaves_[v].siblings ? value.top - d - d : last(batch, batch.mask);
            }
        }
        else if (marked)
        {
            const auto d = pack(leaves_[v].depth);
            value = {d + v, v - d};
        }
        for (auto link = leaves_[id].link; link != kRoot;)
        {
            auto &node = joins_[link / 2];
            auto &cur = node.child[link % 2];
            if (cur == value)
            {
                return;
            }
            cur = value;
            const auto &other = node.child[1 - link % 2];
            value.top = std::min(value.top, other.top);
            if (node.depth < 0)
            {
                value.bottom = std::min(value.bottom, other.bottom);
            }
            else if (value.top != kUnmarked)
            {
                const auto height = pack(node.depth);
                value.bottom = value.top - height - height;
            }
            link = node.link;
        }
        root_ = value;
    }

public:
    struct Result
    {
        int vertex;
        int distance;
        friend constexpr bool operator==(const Result &a, const Result &b) noexcept
        {
            return a.vertex == b.vertex && a.distance == b.distance;
        }
    };

    explicit TreeNearestMarked(const Graph &graph)
    {
        const auto n = graph.size();
        detail::check_tree_nearest_marked_size(n);
        if (n == 0)
        {
            return;
        }
        leaves_.resize(n);
        joins_.reserve(n - 1);
        build(graph);
    }

    TreeNearestMarked(const TreeNearestMarked &) = default;
    TreeNearestMarked(TreeNearestMarked &&) noexcept = default;
    TreeNearestMarked &operator=(TreeNearestMarked other) noexcept
    {
        ids_.swap(other.ids_);
        batches_.swap(other.batches_);
        leaves_.swap(other.leaves_);
        joins_.swap(other.joins_);
        std::swap(root_, other.root_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return leaves_.size();
    }
    [[nodiscard]] bool marked(int v) const
    {
        check_vertex(v);
        return leaves_[v].marked;
    }
    void set_marked(int v, bool marked = true)
    {
        check_vertex(v);
        write_marked(v, marked);
    }
    bool toggle(int v)
    {
        check_vertex(v);
        const bool marked = !leaves_[v].marked;
        write_marked(v, marked);
        return marked;
    }

    [[nodiscard]] std::optional<Result> nearest(int v) const
    {
        check_vertex(v);
        if (leaves_[v].marked)
        {
            return Result{v, 0};
        }
        // best は距離から照会頂点の深さを引いた値と頂点番号の組。
        // 自身が未マークの葉なら、まず親まで上がってよい。
        auto best = kUnmarked;
        for (int i = leaves_[v].siblings ? leaves_[v].up : v; i >= 0; i = leaves_[i].up)
        {
            const auto &leaf = leaves_[i];
            const auto h = pack(leaf.depth);
            // ここから外側の頂点への経路はこの位置を通る。等距離なら番号も比較する。
            if (best < -h)
            {
                break;
            }
            const auto &chain = leaf.chain == kRoot ? root_ : joins_[leaf.chain / 2].child[leaf.chain % 2];
            if (chain.top == kUnmarked)
            {
                continue;
            }
            if (leaf.position == Position::head)
            {
                best = std::min(best, chain.top - h - h);
                continue;
            }
            if (leaf.position == Position::tail)
            {
                best = std::min(best, chain.bottom);
                continue;
            }
            // 同じマークが両端で最良なら、中間の全位置でも最良。
            // top - bottom の差は 2 倍した合流点の深さで、符号なし 64 ビットで計算。
            if (static_cast<Id>(chain.top) == static_cast<Id>(chain.bottom))
            {
                const auto j = (static_cast<std::uint64_t>(chain.top) - static_cast<std::uint64_t>(chain.bottom)) / 2;
                const auto depth = std::min(static_cast<Key>(j), h);
                best = std::min(best, chain.top - depth - depth);
                continue;
            }
            auto link = leaf.point;
            auto top = kUnmarked;
            if (leaf.batch >= 0)
            {
                const auto &batch = batches_[leaf.batch];
                const auto before = batch.mask & ((std::uint64_t{1} << leaf.bit) - 1);
                const auto after = batch.mask ^ before;
                if (before != 0)
                {
                    best = std::min(best, last(batch, before));
                }
                if (after != 0)
                {
                    top = first(batch, after);
                }
                if (before != 0 && after != 0)
                {
                    best = std::min(best, top - h - h);
                    break;
                }
            }
            else
            {
                top = joins_[link / 2].child[link % 2].top;
            }
            // 自分より前の位置では bottom、後の位置では top を採用。
            while (link != leaf.chain)
            {
                const auto &node = joins_[link / 2];
                if (link % 2 == 1)
                {
                    best = std::min(best, node.child[0].bottom);
                }
                else
                {
                    top = std::min(top, node.child[1].top);
                }
                link = node.link;
            }
            if (top != kUnmarked)
            {
                best = std::min(best, top - h - h);
            }
        }
        if (best == kUnmarked)
        {
            return std::nullopt;
        }
        best += pack(leaves_[v].depth);
        return Result{static_cast<int>(static_cast<Id>(best)), static_cast<int>(best >> 32)};
    }
};
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
