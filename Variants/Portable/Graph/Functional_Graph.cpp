// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Functional_Graph.cpp
// 参考: https://nyaannyaan.github.io/library/graph/functional-graph.hpp
// https://atcoder.jp/contests/abc367/tasks/abc367_e
// 入次数除去、木の区間番号、鎖の添字とダブリングを用いて独立実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/functional_graph.md
// 行先・頂点・周期IDの検査はSKIP_RUNTIME_CHECKSで除外。配列容量の上限保護は維持。
// API一覧
// FunctionalGraph() / FunctionalGraph(span<const int> successors): 空/各頂点の行先で構築。
// build(successors): 再構築。頂点0..n-1、各頂点に行先1つ。ラベル順に制約なし。自己辺可。
//   最悪O(1+n log(n+1))時間・領域。行先が範囲外なら例外。失敗時は旧状態とviewを維持。
// size()/empty(), successor(v), successors(): 頂点数/空判定/行先/const span。O(1)。
// kth_successor(v,uint64_t k): k回進んだ頂点。全uint64_t範囲可。O(log(n+1))。
// kth_successors(uint64_t k): 全頂点のk回先を頂点番号順のvector<int>で返す。O(n+1)時間・領域。
// distance(from,to): 初めて到達する辺数。到達不能は-1。O(1)。
// reachable(from,to): distance>=0。O(1)。
// info(v): CycleInfo {id,entry,depth,position,length}。O(1)。entryは最初の周期頂点、
//   depthは到達辺数、positionはそのentryの周期内添字、lengthは周期長。
// on_cycle(v), cycle_count(), component_size(v): 周期上か/周期数/同じ弱連結成分の頂点数。O(1)。
// cycle(id): successor方向に並ぶ周期頂点のconst span。O(1)。周期ID/始点は構築時の内部順。
// clear(): 空へ。copyは独立所有、copy代入は失敗時旧状態維持。move元は空で再利用可。swapはO(1)。
// viewは成功したbuild/clear/代入/所有権移動まで有効。buildの入力に自身のviewを渡してよい。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_FUNCTIONAL_GRAPH_DEFINED
#define SIRKIT_FUNCTIONAL_GRAPH_DEFINED

namespace detail
{
inline void CheckFunctionalVertexCount(std::size_t vertices)
{
    if (vertices > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("FunctionalGraph size");
    }
}
} // namespace detail

class FunctionalGraph
{
public:
    struct CycleInfo
    {
        int id, entry, depth, position, length;
    };

private:
    static constexpr unsigned kIntervalThreshold = 32;

    struct Vertex
    {
        int depth = 0, position = 1;
    };
    struct Cycle
    {
        int first, length;
    };
    struct Subtree
    {
        int first, size;
    };

    std::vector<int> next_, cycle_vertices_, sizes_;
    // 構築後の上位ビットは周期ID、下位1ビットは周期の外なら1。
    std::vector<unsigned> tag_;
    std::vector<Vertex> data_;
    std::vector<Cycle> cycles_;
    std::vector<Subtree> subtree_;
    // 周期に入る前なら、この歩数からは入口と到着時の深さだけで行先が決まる。
    unsigned cutoff_ = 4;
    std::vector<int> chains_, chain_start_;
    std::vector<std::vector<int>> jump_;

    int cycle_id(int v) const
    {
        return static_cast<int>(tag_[v] >> 1);
    }

    bool same_cycle(int a, int b) const
    {
        return (tag_[a] ^ tag_[b]) < 2U;
    }

    void check_vertex(int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<unsigned>(v) >= next_.size())
        {
            throw std::out_of_range("FunctionalGraph vertex");
        }
#else
        (void)v;
#endif
    }

    void peel(std::vector<int> &order)
    {
        const int n = size();
        data_.resize(n);
        tag_.resize(n);
        // 除去中は depth に入次数、position に部分木の大きさ、tag_ に高さを置く。
        int loops = 0;
        for (int i = 0; i < n; ++i)
        {
            const int v = next_[i];
#ifndef SKIP_RUNTIME_CHECKS
            if (static_cast<unsigned>(v) >= next_.size())
            {
                throw std::out_of_range("FunctionalGraph successor");
            }
#endif
            ++data_[v].depth;
            loops += v == i;
        }
        cycles_.reserve(loops);
        sizes_.reserve(loops);
        unsigned max_depth = 0;
        order.reserve(n);
        for (int v = 0; v < n; ++v)
        {
            if (data_[v].depth == 0)
            {
                order.push_back(v);
            }
        }
        // 全ての行先が自己辺を持つ場合、根の入次数がそのまま部分木の大きさになる。
        if (order.size() + loops == next_.size())
        {
            for (auto &node : data_)
            {
                node.position = node.depth;
            }
            return;
        }
        for (std::size_t i = 0; i < order.size();)
        {
            ++max_depth;
            const auto last = order.size();
            while (i < last)
            {
                const int v = order[i++], p = next_[v];
                // 各子を高さの昇順に処理する。更新前の値は2番目に長い枝の長さで、1本目なら0。
                cutoff_ = std::max(cutoff_, tag_[p]);
                tag_[p] = max_depth;
                data_[p].position += data_[v].position;
                if (--data_[p].depth == 0)
                {
                    order.push_back(p);
                }
            }
        }
        if (max_depth > cutoff_)
        {
            chain_start_.resize(next_.size() - order.size());
        }
    }

    void decompose()
    {
        const int n = size();
        std::vector<int> order;
        peel(order);
        if (cutoff_ > kIntervalThreshold)
        {
            subtree_.resize(n);
        }
        cycle_vertices_.reserve(next_.size() - order.size());
        int used = 0, total = 0;
        for (int root = 0; root < n; ++root)
        {
            if (data_[root].depth == 0)
            {
                continue;
            }
            const int id = cycle_count(), first = static_cast<int>(cycle_vertices_.size());
            int v = root, component = 0;
            do
            {
                const int subtree = data_[v].position;
                component += subtree;
                if (!subtree_.empty())
                {
                    used += subtree;
                    subtree_[v] = {used - 1, subtree};
                }
                // 周期外で高さが cutoff_ 以上の頂点は、各根につき高々1本の鎖になる。
                if (tag_[v] > cutoff_)
                {
                    chain_start_[cycle_vertices_.size()] = total;
                    total += static_cast<int>(tag_[v] - cutoff_);
                }
                data_[v] = {0, static_cast<int>(cycle_vertices_.size())};
                tag_[v] = static_cast<unsigned>(id) * 2;
                cycle_vertices_.push_back(v);
                v = next_[v];
            } while (v != root);
            cycles_.push_back({first, static_cast<int>(cycle_vertices_.size()) - first});
            sizes_.push_back(component);
        }

        chains_.resize(total);
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int v = *it, p = next_[v];
            const auto &parent = data_[p];
            if (!subtree_.empty())
            {
                // 親の区間の右端から、子の部分木の大きさだけ取り分ける。
                // 全ての子を処理すると first は親自身の位置になる。
                auto &b = subtree_[p];
                const int subtree = data_[v].position;
                subtree_[v] = {b.first, subtree};
                b.first -= subtree;
            }
            if (tag_[v] >= cutoff_)
            {
                chains_[chain_start_[parent.position] + parent.depth] = v;
            }
            data_[v] = {parent.depth + 1, parent.position};
            tag_[v] = tag_[p] | 1U;
        }
    }

    void initialize(std::span<const int> successors)
    {
        detail::CheckFunctionalVertexCount(successors.size());
        next_.assign(successors.begin(), successors.end());
        decompose();
        // 1歩と2歩は next_ で処理し、4歩から表にする。周期に入る場合も含めて作る。
        const auto n = size();
        const auto *last = next_.data();
        for (unsigned step = 4; step < cutoff_; step *= 2)
        {
            auto &table = jump_.emplace_back(n);
            for (int v = 0; v < n; ++v)
            {
                table[v] = step == 4 ? last[last[last[last[v]]]] : last[last[v]];
            }
            last = table.data();
        }
    }

    int on_cycle_after(int vertex, std::uint64_t steps) const
    {
        const auto &v = data_[vertex];
        const auto &cycle = cycles_[cycle_id(vertex)];
        const auto len = static_cast<std::uint64_t>(cycle.length);
        if (len == 1)
        {
            return cycle_vertices_[v.position];
        }
        auto pos = static_cast<std::uint64_t>(v.position) + steps % len;
        if (pos >= static_cast<std::uint64_t>(cycle.first + cycle.length))
        {
            pos -= len;
        }
        return cycle_vertices_[pos];
    }

    // steps は v から周期までの距離未満。
    int jump_in_tree(int v, unsigned steps) const
    {
        if (steps >= cutoff_)
        {
            const auto &node = data_[v];
            const int depth = node.depth - static_cast<int>(steps);
            return chains_[chain_start_[node.position] + (depth - 1)];
        }
        if (steps & 1)
        {
            v = next_[v];
        }
        if (steps & 2)
        {
            v = next_[next_[v]];
        }
        steps >>= 2;
        while (steps)
        {
            v = jump_[std::countr_zero(steps)][v];
            steps &= steps - 1;
        }
        return v;
    }

    bool tree_reachable(int from, int to) const
    {
        const auto difference = data_[from].depth - data_[to].depth;
        if (difference <= 0)
        {
            return from == to;
        }
        if (subtree_.empty())
        {
            // cutoff_ が小さいときは定数回の参照で判定できる。
            return jump_in_tree(from, static_cast<unsigned>(difference)) == to;
        }
        const auto &b = subtree_[to];
        return static_cast<unsigned>(subtree_[from].first - b.first) < static_cast<unsigned>(b.size);
    }

public:
    FunctionalGraph() = default;
    explicit FunctionalGraph(std::span<const int> successors)
    {
        initialize(successors);
    }
    FunctionalGraph(const FunctionalGraph &) = default;
    FunctionalGraph &operator=(const FunctionalGraph &other)
    {
        if (this != &other)
        {
            FunctionalGraph copy(other);
            swap(copy);
        }
        return *this;
    }
    FunctionalGraph(FunctionalGraph &&other) noexcept
    {
        swap(other);
    }
    FunctionalGraph &operator=(FunctionalGraph &&other) noexcept
    {
        if (this != &other)
        {
            clear();
            swap(other);
        }
        return *this;
    }
    void swap(FunctionalGraph &other) noexcept
    {
        next_.swap(other.next_);
        tag_.swap(other.tag_);
        cycle_vertices_.swap(other.cycle_vertices_);
        sizes_.swap(other.sizes_);
        data_.swap(other.data_);
        cycles_.swap(other.cycles_);
        subtree_.swap(other.subtree_);

        std::swap(cutoff_, other.cutoff_);
        chains_.swap(other.chains_);
        chain_start_.swap(other.chain_start_);
        jump_.swap(other.jump_);
    }
    friend void swap(FunctionalGraph &a, FunctionalGraph &b) noexcept
    {
        a.swap(b);
    }
    void build(std::span<const int> successors)
    {
        FunctionalGraph next(successors);
        swap(next);
    }
    int size() const noexcept
    {
        return static_cast<int>(next_.size());
    }
    bool empty() const noexcept
    {
        return next_.empty();
    }
    int successor(int v) const
    {
        check_vertex(v);
        return next_[v];
    }
    std::span<const int> successors() const noexcept
    {
        return next_;
    }
    int cycle_count() const noexcept
    {
        return static_cast<int>(cycles_.size());
    }
    bool on_cycle(int v) const
    {
        check_vertex(v);
        return (tag_[v] & 1U) == 0;
    }
    int component_size(int v) const
    {
        check_vertex(v);
        return sizes_[cycle_id(v)];
    }
    std::span<const int> cycle(int id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<unsigned>(id) >= cycles_.size())
        {
            throw std::out_of_range("FunctionalGraph cycle");
        }
#endif
        const auto &c = cycles_[id];
        return std::span<const int>(cycle_vertices_).subspan(c.first, c.length);
    }
    CycleInfo info(int v) const
    {
        check_vertex(v);
        const auto &node = data_[v];
        const auto &c = cycles_[cycle_id(v)];
        return {cycle_id(v), cycle_vertices_[node.position], node.depth, node.position - c.first, c.length};
    }
    int kth_successor(int v, std::uint64_t k) const
    {
        check_vertex(v);
        if (k <= 2)
        {
            if (k == 0)
            {
                return v;
            }
            return k == 1 ? next_[v] : next_[next_[v]];
        }
        const auto &node = data_[v];
        const auto depth = static_cast<std::uint64_t>(node.depth);
        return k < depth ? jump_in_tree(v, static_cast<unsigned>(k)) : on_cycle_after(v, k - depth);
    }
    std::vector<int> kth_successors(std::uint64_t k) const
    {
        if (k == 1)
        {
            return next_;
        }
        if (k >= 4 && k < cutoff_ && std::has_single_bit(k))
        {
            return jump_[std::countr_zero(k) - 2];
        }
        std::vector<int> result(next_.size());
        if (k == 0)
        {
            std::iota(result.begin(), result.end(), 0);
            return result;
        }
        // 全頂点で表の参照回数が定数に収まる場合は、頂点番号順に処理する。
        if (k < kIntervalThreshold || k >= cutoff_ || std::popcount(k) <= 3)
        {
            for (int v = 0; v < size(); ++v)
            {
                result[v] = kth_successor(v, k);
            }
            return result;
        }

        std::vector<int> preorder(next_.size());
        for (int v = 0; v < size(); ++v)
        {
            preorder[subtree_[v].first] = v;
        }
        // 深さ d の頂点より先に d 個の祖先を処理している。
        // 読み終わった範囲を使って、根からの経路を深さごとに覚える。
        for (int v : preorder)
        {
            const auto &x = data_[v];
            const auto d = static_cast<std::uint64_t>(x.depth);
            result[v] = k < d ? preorder[d - k] : on_cycle_after(v, k - d);
            preorder[d] = v;
        }
        return result;
    }
    std::int64_t distance(int from, int to) const
    {
        check_vertex(from);
        check_vertex(to);
        const auto &a = data_[from], &b = data_[to];
        if (!same_cycle(from, to))
        {
            return -1;
        }
        if (tag_[to] & 1U)
        {
            if (from == to)
            {
                return 0;
            }
            return tree_reachable(from, to) ? a.depth - b.depth : -1;
        }
        const int difference = b.position - a.position;
        if (difference == 0)
        {
            return a.depth;
        }
        const int offset = difference + (difference < 0) * cycles_[cycle_id(from)].length;
        return static_cast<std::int64_t>(a.depth) + offset;
    }
    bool reachable(int from, int to) const
    {
        check_vertex(from);
        check_vertex(to);
        return same_cycle(from, to) && (!data_[to].depth || tree_reachable(from, to));
    }
    void clear() noexcept
    {
        next_.clear();
        tag_.clear();
        cycle_vertices_.clear();
        sizes_.clear();
        data_.clear();
        cycles_.clear();
        subtree_.clear();
        cutoff_ = 4;
        chains_.clear();
        chain_start_.clear();
        jump_.clear();
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
