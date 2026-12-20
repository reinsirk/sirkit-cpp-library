// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/K_Shortest_Walks.cpp
// 参考（最短路木から外れる辺による列挙）: https://doi.org/10.1137/S0097539795290477
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/k_shortest_walks.md
//
// API一覧
// KShortestWalkEdge: 有向辺{from,to,weight}。頂点番号は0始まり。重みは非負。
// k_shortest_walk_lengths(n,source,target,edges,k): 長さの小さい順に最大k個を返す。
// 自己辺・多重辺・辺の再利用を許す。同じ重さでも辺列が異なるウォークは個別に数える。
// source==targetなら空ウォークも数える。存在数がk未満ならその分だけ返す。
// k番目までに符号付き64ビットの範囲を超える長さがあればoverflow_error。
// O(n+m log(m+1)+k)時間・O(n+m log(m+1)+k)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <initializer_list>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_K_SHORTEST_WALKS_DEFINED
#define SIRKIT_K_SHORTEST_WALKS_DEFINED

struct KShortestWalkEdge
{
    int from;
    int to;
    std::int64_t weight;
};

namespace detail
{
inline constexpr auto kWalkNoNode = std::numeric_limits<std::size_t>::max();
inline constexpr auto kWalkUnreachable = std::numeric_limits<std::uint64_t>::max();
inline constexpr auto kWalkOverflow = std::uint64_t{1} << 63;

inline std::uint64_t add_walk_lengths(std::uint64_t a, std::uint64_t b)
{
    return a <= kWalkOverflow - b ? a + b : kWalkOverflow;
}

// 取り出した長さ以上の候補だけを追加する単調キュー。
class WalkDistanceQueue
{
    using Entry = std::pair<std::uint64_t, std::size_t>;
    std::vector<Entry> buckets_[65];
    std::uint64_t lower_ = 0;
    std::uint64_t occupied_ = 0;

    // 候補が少ない間は、分類も動的確保も不要。
    Entry small_[4];
    std::size_t count_ = 0;

    void push(std::uint64_t length, std::size_t index)
    {
        const auto bucket = std::bit_width(length ^ lower_);
        buckets_[bucket].emplace_back(length, index);
        if (bucket != 0)
        {
            occupied_ |= std::uint64_t{1} << (bucket - 1);
        }
    }

public:
    bool empty() const
    {
        return count_ == 0 && occupied_ == 0 && buckets_[0].empty();
    }

    void emplace(std::uint64_t length, std::size_t index)
    {
        if (occupied_ == 0 && buckets_[0].empty())
        {
            if (count_ < 4)
            {
                small_[count_++] = {length, index};
                return;
            }
            for (const auto &entry : small_)
            {
                push(entry.first, entry.second);
            }
            count_ = 0;
        }
        push(length, index);
    }

    Entry pop()
    {
        if (count_ != 0)
        {
            std::size_t best = 0;
            for (std::size_t i = 1; i < count_; ++i)
            {
                if (small_[i].first < small_[best].first)
                {
                    best = i;
                }
            }
            const auto result = small_[best];
            small_[best] = small_[--count_];
            return result;
        }
        if (buckets_[0].empty())
        {
            auto &entries = buckets_[std::countr_zero(occupied_) + 1];
            occupied_ &= occupied_ - 1;
            lower_ = entries.back().first;
            if (entries.size() == 1)
            {
                const auto result = entries.back();
                entries.clear();
                return result;
            }
            for (const auto &entry : entries)
            {
                lower_ = std::min(lower_, entry.first);
            }
            // 下限と異なる最上位ビットが必ず下がるので、同じ列には戻らない。
            for (const auto &[length, index] : entries)
            {
                push(length, index);
            }
            // 大きな列の容量を再分配のたびに残さない。
            if (entries.size() >= 4096)
            {
                std::vector<Entry>().swap(entries);
            }
            else
            {
                entries.clear();
            }
        }
        const auto result = buckets_[0].back();
        buckets_[0].pop_back();
        return result;
    }
};

struct WalkShortestTree
{
    struct Vertex
    {
        std::uint64_t distance = kWalkUnreachable;
        std::size_t next_edge = kWalkNoNode;
    };
    std::vector<Vertex> vertices;
    std::vector<int> settled;
};

inline WalkShortestTree shortest_tree_to_walk_target(
    int n, int target, std::span<const KShortestWalkEdge> edges)
{
    const auto count = static_cast<std::size_t>(n);
    std::vector<std::size_t> offsets(count + 1);
    for (const auto &edge : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (edge.from < 0 || edge.from >= n || edge.to < 0 || edge.to >= n)
        {
            throw std::out_of_range("k_shortest_walk_lengths: edge endpoint out of range");
        }
        if (edge.weight < 0)
        {
            throw std::invalid_argument("k_shortest_walk_lengths: negative edge weight");
        }
#endif
        ++offsets[edge.to];
    }
    for (std::size_t i = 1; i < offsets.size(); ++i)
    {
        offsets[i] += offsets[i - 1];
    }

    std::vector<std::size_t> incoming(edges.size());
    // 終端から逆順に埋めると、各位置に入辺列の先頭が残る。
    for (auto i = edges.size(); i != 0; --i)
    {
        incoming[--offsets[edges[i - 1].to]] = i - 1;
    }

    WalkShortestTree tree{
        std::vector<WalkShortestTree::Vertex>(count),
        {},
    };
    WalkDistanceQueue queue;
    tree.vertices[target].distance = 0;
    queue.emplace(0, target);
    while (!queue.empty())
    {
        const auto [distance, v] = queue.pop();
        if (distance != tree.vertices[v].distance)
        {
            continue;
        }
        tree.settled.push_back(static_cast<int>(v));
        for (auto p = offsets[v]; p < offsets[v + 1]; ++p)
        {
            const auto index = incoming[p];
            const auto &edge = edges[index];
            const auto next = add_walk_lengths(distance, static_cast<std::uint64_t>(edge.weight));
            if (next < tree.vertices[edge.from].distance)
            {
                tree.vertices[edge.from].distance = next;
                // 確定済み頂点への辺を選ぶので、零重みの閉路でも木は循環しない。
                tree.vertices[edge.from].next_edge = index;
                queue.emplace(next, edge.from);
            }
        }
    }
    return tree;
}

class WalkSidetrackHeap
{
public:
    struct Node
    {
        std::size_t left = kWalkNoNode;
        std::size_t right = kWalkNoNode;
        std::uint64_t extra = 0;
        int to = 0;
        int rank = 1;
    };

    const Node &operator[](std::size_t index) const
    {
        return nodes_[index];
    }

    std::size_t insert(std::size_t root, std::uint64_t extra, int to)
    {
        nodes_.push_back(Node{.extra = extra, .to = to});
        return meld<false>(root, nodes_.size() - 1);
    }

    std::size_t inherit(std::size_t local, std::size_t ancestor)
    {
        return ancestor == kWalkNoNode ? local : meld<true>(local, ancestor);
    }

private:
    std::deque<Node> nodes_;

    int rank(std::size_t node) const
    {
        return node == kWalkNoNode ? 0 : nodes_[node].rank;
    }

    // bは空でない。コピーは祖先のヒープを受け継ぐときだけ行う。
    template <bool Persistent>
    std::size_t meld(std::size_t a, std::size_t b)
    {
        if (a == kWalkNoNode)
        {
            return b;
        }
        if (nodes_[b].extra < nodes_[a].extra)
        {
            std::swap(a, b);
        }
        // 既存の版にあるノードは書き換えず、結合に通った箇所だけ複製する。
        auto node = nodes_[a];
        node.right = meld<Persistent>(node.right, b);
        if (rank(node.left) < rank(node.right))
        {
            std::swap(node.left, node.right);
        }
        node.rank = rank(node.right) + 1;
        if constexpr (Persistent)
        {
            nodes_.push_back(node);
            return nodes_.size() - 1;
        }
        else
        {
            nodes_[a] = node;
            return a;
        }
    }
};

inline std::int64_t checked_walk_length(std::uint64_t length)
{
    if (length == kWalkOverflow)
    {
        throw std::overflow_error("k_shortest_walk_lengths: walk length does not fit int64_t");
    }
    return static_cast<std::int64_t>(length);
}
} // namespace detail

inline std::vector<std::int64_t> k_shortest_walk_lengths(
    int n, int source, int target, std::span<const KShortestWalkEdge> edges, std::size_t k)
{
    if (n <= 0)
    {
        throw std::invalid_argument("k_shortest_walk_lengths: nonpositive vertex count");
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (source < 0 || source >= n || target < 0 || target >= n)
    {
        throw std::out_of_range("k_shortest_walk_lengths: source or target out of range");
    }
#endif
    if (k == 0)
    {
        return {};
    }
    const auto tree = detail::shortest_tree_to_walk_target(n, target, edges);
    const auto shortest = tree.vertices[source].distance;
    if (shortest == detail::kWalkUnreachable)
    {
        return {};
    }
    std::vector<std::int64_t> result{detail::checked_walk_length(shortest)};
    if (k == 1)
    {
        return result;
    }

    constexpr auto kNone = detail::kWalkNoNode;
    detail::WalkSidetrackHeap heap;
    std::vector<std::size_t> alternatives(n, kNone);
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        const auto &edge = edges[i];
        if (tree.vertices[edge.to].distance == detail::kWalkUnreachable || tree.vertices[edge.from].next_edge == i)
        {
            continue;
        }
        // 64ビットに収まらない長さは上限直後へまとめる。そこまで到達した場合だけ例外にする。
        const auto length = detail::add_walk_lengths(static_cast<std::uint64_t>(edge.weight), tree.vertices[edge.to].distance);
        const auto extra = length - tree.vertices[edge.from].distance;
        alternatives[edge.from] = heap.insert(alternatives[edge.from], extra, edge.to);
    }
    for (int v : tree.settled)
    {
        const auto parent = tree.vertices[v].next_edge;
        if (parent != kNone)
        {
            alternatives[v] = heap.inherit(alternatives[v], alternatives[edges[parent].to]);
        }
    }

    detail::WalkDistanceQueue queue;
    if (const auto first = alternatives[source]; first != kNone)
    {
        queue.emplace(detail::add_walk_lengths(shortest, heap[first].extra), first);
    }
    while (!queue.empty())
    {
        const auto [length, selected] = queue.pop();
        result.push_back(detail::checked_walk_length(length));
        if (result.size() == k)
        {
            break;
        }
        const auto &node = heap[selected];
        // 最後の木外辺を置き換えるか、着点から新たな木外辺を加える。
        for (const auto child : {node.left, node.right})
        {
            if (child != kNone)
            {
                queue.emplace(detail::add_walk_lengths(length, heap[child].extra - node.extra), child);
            }
        }
        if (const auto next = alternatives[node.to]; next != kNone)
        {
            queue.emplace(detail::add_walk_lengths(length, heap[next].extra), next);
        }
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
