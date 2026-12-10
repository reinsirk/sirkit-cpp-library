#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: f25959df5166ab4105355ddc7acb1db72d44aa18ff179a6596ab96c30fe7659b
// Verify: https://judge.yosupo.jp/problem/vertex_add_path_sum
// Submission: https://judge.yosupo.jp/submission/422073

// Library: Graph/Dynamic_Tree_Distances.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_tree_distances.md
//
// API一覧
// DynamicTreeDistances: std::vectorを渡して要素型を推論できる。
// DynamicTreeDistanceEdge<T>{from,to,weight}: 0始まりの無向辺。入力順が辺ID。
// DynamicTreeDistances<T=int64_t>(n,edges,root=0): 辺重み付き無向森を作る。形は固定。
//   構築・領域O(n+B log(B+1))、B=ceil(n/32)。別成分は最小番号の頂点を根とする。
// size()/edge_count()/weight(id): 頂点数、辺数、辺重み。O(1)。
// set_weight(id,w): 辺の重みを上書き。O(log(n+1))。
// root_distance(v): 成分の根からvへの重みの総和。O(log(n+1))。
// distance(u,v): uとvを結ぶパスの重みの総和。別成分ならnullopt。O(log(n+1))。
//   Tはboolを除く64ビット以下の整数型。計算は型幅で周回する。
// DynamicTreeVertexSums<T=int64_t>(weights,edges,root=0): 頂点重み付き無向森。edgesは端点の組の列。
//   構築時間・領域はDynamicTreeDistancesと同じ。std::vectorからTを推論できる。
// size()/weight(v): 頂点数/頂点の重み。O(1)。add_weight(v,delta): 頂点の重みに加算。O(log(n+1))。
// path_sum(u,v): 両端を含む頂点重みの和。別成分ならnullopt。O(log(n+1))。計算はTの幅で周回する。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_LCA_SIZE_HELPERS_DEFINED
#define SIRKIT_LCA_SIZE_HELPERS_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline constexpr auto kLcaMaximumVertices = std::min<std::size_t>(
    std::numeric_limits<int>::max(), std::numeric_limits<std::uint32_t>::max() / 2);

inline void CheckLcaVertexCount(std::size_t count) {
    if (count > kLcaMaximumVertices) throw std::length_error("LCA: too many vertices");
}

inline void CheckLcaCsrCapacity(std::size_t vertices, std::size_t arcs,
                               std::size_t row_capacity) {
    if (row_capacity < 2 || vertices > row_capacity - 2 ||
        arcs > static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / (2 * sizeof(int)))
        throw std::length_error("LCA: CSR capacity exceeded");
}

inline std::size_t LcaBlockTableSize(std::size_t vertices, std::size_t blocks, unsigned int levels) {
    constexpr std::size_t maximum_count =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(std::uint32_t);
    if (vertices > maximum_count / 3 || blocks > (maximum_count - 3 * vertices) / levels)
        throw std::length_error("LCA: block table too large");
    return 3 * vertices + blocks * levels;
}

inline std::size_t LcaAncestorTableSize(std::size_t vertices, unsigned int levels) {
    constexpr std::size_t maximum_count =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(int);
    if (vertices > maximum_count / levels) throw std::length_error("LCA: ancestor table too large");
    return vertices * levels;
}
}
#endif
#ifndef SIRKIT_LCA_CSR_GRAPH_DEFINED
#define SIRKIT_LCA_CSR_GRAPH_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
class LcaCsrGraph {
    std::unique_ptr<int[]> arcs_;
    std::vector<std::size_t> begin_;
public:
    LcaCsrGraph(int n, std::span<const std::pair<int,int>> edges) {
        if (n < 0) throw std::length_error("LCA: negative vertex count");
        const auto count = static_cast<std::size_t>(n);
        CheckLcaCsrCapacity(count, edges.size(), begin_.max_size());
        // 散布cursorを1要素ずらし、散布後の値をそのまま行のoffsetへ使う。
        begin_.assign(count + 2, 0);
        for (const auto& [u,v] : edges) {
#ifndef SKIP_RUNTIME_CHECKS
            if (static_cast<unsigned>(u) >= static_cast<unsigned>(n)
                || static_cast<unsigned>(v) >= static_cast<unsigned>(n))
                throw std::out_of_range("LCA: endpoint out of range");
#endif
            ++begin_[static_cast<std::size_t>(u) + 2];
            ++begin_[static_cast<std::size_t>(v) + 2];
        }
        for (std::size_t i = 2; i <= count + 1; ++i) begin_[i] += begin_[i-1];
        arcs_ = std::make_unique_for_overwrite<int[]>(std::max(std::size_t{1}, 2 * edges.size()));
        for (const auto& [u,v] : edges) {
            arcs_[begin_[static_cast<std::size_t>(u) + 1]++] = v;
            arcs_[begin_[static_cast<std::size_t>(v) + 1]++] = u;
        }
    }
    LcaCsrGraph(const LcaCsrGraph&) = delete;
    LcaCsrGraph& operator=(const LcaCsrGraph&) = delete;
    std::size_t size() const noexcept { return begin_.size() - 2; }
    std::span<const int> operator[](int v) const noexcept {
        const auto index = static_cast<std::size_t>(v);
        return {arcs_.get() + begin_[index], begin_[index+1] - begin_[index]};
    }
};
}
#endif

#ifndef SIRKIT_LCA_LADDER_DEFINED
#define SIRKIT_LCA_LADDER_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
class AncestorLadder {
    struct Position { std::uint32_t begin; std::uint32_t index; };
    std::vector<Position> positions_;
    std::vector<int> entries_;
public:
    // parentとDFS順、深さから構築。頂点数はintの範囲、根の親は-1。O(N)。
    template<class DepthAt>
    void build(std::size_t n, const int* parent, const int* order, DepthAt depth_at,
               int* height, int* heavy) {
        if (n > kLcaMaximumVertices ||
            n > static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / (2 * sizeof(int))) {
            throw std::length_error("LCA: ancestor ladders too large");
        }
        AncestorLadder replacement;
        replacement.positions_.resize(n);
        replacement.entries_.reserve(2 * n);
        std::fill_n(height, n, 1);
        std::fill_n(heavy, n, -1);
        for (std::size_t i = n; i != 0;) {
            const int v = order[--i];
            const int p = parent[v];
            if (p != -1 && height[p] < height[v] + 1) {
                height[p] = height[v] + 1;
                heavy[p] = v;
            }
        }
        for (std::size_t i = 0; i < n; ++i) {
            const int head = static_cast<int>(i);
            if (parent[head] != -1 && heavy[parent[head]] == head) continue;
            const auto begin = static_cast<std::uint32_t>(replacement.entries_.size());
            const int extension = std::min(height[head], depth_at(head));
            int ancestor = head;
            for (int j = 0; j < extension; ++j) {
                ancestor = parent[ancestor];
                replacement.entries_.push_back(ancestor);
            }
            std::reverse(replacement.entries_.begin() + begin, replacement.entries_.end());
            for (int v = head; v != -1; v = heavy[v]) {
                replacement.positions_[v] = {begin, static_cast<std::uint32_t>(replacement.entries_.size())};
                replacement.entries_.push_back(v);
            }
        }
        swap(replacement);
    }
    // kはvの深さ以下。祖先を返す。O(log(H+2))。
    int climb(int v, std::uint64_t k, const int* parent) const noexcept {
        for (;;) {
            const std::uint32_t begin = positions_[v].begin;
            const std::uint32_t position = positions_[v].index;
            const std::uint32_t available = position - begin;
            if (k <= available) return entries_[position - static_cast<std::uint32_t>(k)];
            k -= static_cast<std::uint64_t>(available) + 1;
            v = parent[entries_[begin]];
        }
    }
    void swap(AncestorLadder& other) noexcept {
        positions_.swap(other.positions_);
        entries_.swap(other.entries_);
    }
    friend void swap(AncestorLadder& a, AncestorLadder& b) noexcept { a.swap(b); }
};
}
#endif

#ifndef SIRKIT_LCA_DEFINED
#define SIRKIT_LCA_DEFINED

class LCA {
    int size_ = 0;
    int root_ = -1;
    unsigned int levels_ = 0;
    bool shallow_ = true;
#if defined(__GNUC__) && !defined(__clang__)
    int root_cut_ = 0;
    struct NestedCut { int boundary = 0; int ancestor = 0; };
    NestedCut nested_cuts_[2]{};
    bool nested_enabled_ = false;
#endif
    struct Vertex {
        int depth;
        int component;
        int entry;
        int end;
        Vertex() noexcept : depth(-1) {}
    };
    std::vector<Vertex> vertices_;
    std::vector<int> roots_;
    std::unique_ptr<int[]> up_;
    struct DeepQueryData {
        std::vector<std::uint32_t> rmq_storage;
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::AncestorLadder ladder;
    };
    std::shared_ptr<const DeepQueryData> deep_;
    std::size_t block_count_ = 0;

    void check_vertex([[maybe_unused]] int v) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<unsigned int>(v) >= static_cast<unsigned int>(size_)) {
            throw std::out_of_range("LCA: vertex out of range");
        }
#endif
    }

    std::size_t ancestor_index(unsigned int bit, int v) const noexcept {
#if defined(__clang__)
        return static_cast<std::size_t>(v) * static_cast<std::size_t>(levels_) + bit;
#else
        return static_cast<std::size_t>(bit) * static_cast<std::size_t>(size_) + static_cast<std::size_t>(v);
#endif
    }

    int climb(int v, std::uint64_t k) const noexcept {
        if (k == 0) return v;
        if (block_count_ != 0) return deep_->ladder.climb(v, k, up_.get());
        while (k != 0) {
#if defined(__GNUC__) && !defined(__clang__)
            const unsigned int bit = static_cast<unsigned int>(std::bit_width(k) - 1);
            v = up_[ancestor_index(bit, v)];
            k ^= std::uint64_t{1} << bit;
#else
            const unsigned int bit = static_cast<unsigned int>(std::countr_zero(k));
            v = up_[ancestor_index(bit, v)];
            k &= k - 1;
#endif
        }
        return v;
    }

#if defined(__GNUC__) && !defined(__clang__)
    void choose_nested_cuts(const int* order) noexcept {
        for (unsigned int side = 0; side < 2; ++side) {
            const int child = order[side == 0 ? 1 : root_cut_];
            const int begin = vertices_[child].entry;
            const int end = vertices_[child].end;
            const int subtree_size = end - begin;
            if (subtree_size < 128) continue;
            const int middle = order[static_cast<std::size_t>(begin) + static_cast<unsigned int>(subtree_size) / 2];
            const int grandchild = climb(middle, static_cast<unsigned int>(vertices_[middle].depth - vertices_[child].depth - 1));
            const int candidates[2] = {vertices_[grandchild].entry, vertices_[grandchild].end};
            std::int64_t best_distance = std::numeric_limits<std::int64_t>::max();
            int best = 0;
            for (const int cut : candidates) {
                if (cut <= begin + 1 || cut >= end) continue;
                std::int64_t distance = std::int64_t{2} * cut - begin - end - 1;
                if (distance < 0) distance = -distance;
                if (distance < best_distance) { best_distance = distance; best = cut; }
            }
            if (best != 0 && std::min(best - begin - 1, end - best) >= subtree_size / 8) {
                nested_cuts_[side] = {best, child};
                nested_enabled_ = true;
            }
        }
    }

    void choose_root_cut(const int* order, std::size_t root_degree) noexcept {
        if (size_ < 128 || roots_.size() != 1 || root_degree <= 1) return;
        const int middle = order[static_cast<std::size_t>(size_) / 2];
        const int child = climb(middle, static_cast<unsigned int>(vertices_[middle].depth - 1));
        const int candidates[2] = {vertices_[child].entry, vertices_[child].end};
        std::int64_t best_distance = std::numeric_limits<std::int64_t>::max();
        int best = 0;
        for (const int cut : candidates) {
            if (cut <= 1 || cut >= size_) continue;
            std::int64_t distance = std::int64_t{2} * cut - size_ - 1;
            if (distance < 0) distance = -distance;
            if (distance < best_distance) { best_distance = distance; best = cut; }
        }
        if (best != 0 && std::min(best - 1, size_ - best) >= size_ / 8) root_cut_ = best;
        if (root_cut_ != 0 && root_degree == 2) choose_nested_cuts(order);
    }
#endif

    std::uint32_t block_minimum(std::size_t left, std::size_t right) const noexcept {
        const auto* keys = deep_->rmq_storage.data() + size_;
        const auto* masks = keys + size_;
        const std::uint32_t candidates = masks[right] & (~std::uint32_t{0} << (left & 31U));
        return keys[(left & ~std::size_t{31}) + std::countr_zero(candidates)];
    }

#if defined(__GNUC__) || defined(__clang__)
    [[gnu::noinline]]
#endif
    std::uint32_t range_minimum(std::size_t left, std::size_t right,
                                std::uint32_t root_entry) const noexcept {
        const std::size_t lb = left / 32;
        const std::size_t rb = right / 32;
        if (lb == rb) return block_minimum(left, right);
        std::uint32_t result = std::numeric_limits<std::uint32_t>::max();
        const std::size_t middle_count = rb - lb - 1;
        if (middle_count != 0) {
            const unsigned int level = static_cast<unsigned int>(std::bit_width(middle_count) - 1);
            const auto* table = deep_->rmq_storage.data() + 3 * static_cast<std::size_t>(size_);
            const std::size_t offset = static_cast<std::size_t>(level) * block_count_;
            result = std::min(table[offset + lb + 1],
                              table[offset + rb - (std::size_t{1} << level)]);
            // 同成分の親のDFS添字は成分根より小さくならない。
            if (result == root_entry) return result;
        }
        return std::min(result, std::min(block_minimum(left, (lb + 1) * 32 - 1),
                                         block_minimum(rb * 32, right)));
    }

#if defined(__GNUC__) || defined(__clang__)
    [[gnu::always_inline]]
#endif
    int lca(int u, int v) const noexcept {
        if (u == v) return u;
        if (vertices_[u].component != vertices_[v].component) return -1;
        if (vertices_[u].entry > vertices_[v].entry) std::swap(u, v);
        const int target = vertices_[v].entry;
        if (target < vertices_[u].end) return u;
#if defined(__GNUC__) && !defined(__clang__)
        // 根の子部分木を分けるDFS境界をまたぐとき、LCAは根。
        if ((vertices_[u].entry < root_cut_) & (target >= root_cut_)) return root_;
        if (nested_enabled_) {
            const auto& nested = nested_cuts_[static_cast<unsigned int>(vertices_[u].entry >= root_cut_)];
            if ((vertices_[u].entry < nested.boundary) & (target >= nested.boundary)) return nested.ancestor;
        }
#endif
        if (block_count_ == 0) {
            for (unsigned int remaining = std::bit_width(static_cast<unsigned int>(vertices_[u].depth - 1)); remaining != 0;) {
                const unsigned int bit = --remaining;
                const int ancestor = up_[ancestor_index(bit, u)];
                if (vertices_[ancestor].end <= target) u = ancestor;
            }
            return up_[ancestor_index(0, u)];
        }
        const std::uint32_t lowest = range_minimum(static_cast<std::size_t>(vertices_[u].entry) + 1,
            static_cast<std::size_t>(target),
            static_cast<std::uint32_t>(vertices_[roots_[vertices_[u].component]].entry));
        return static_cast<int>(deep_->rmq_storage[lowest]);
    }

    template<class GraphLike, bool endpoints_validated = false>
    void build_impl(const GraphLike& graph, int root) {
        const std::size_t n = graph.size();
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckLcaVertexCount(n);
#ifndef SKIP_RUNTIME_CHECKS
        if ((n == 0 && root != 0) ||
            (n != 0 && (root < 0 || static_cast<std::size_t>(root) >= n))) {
            throw std::out_of_range("LCA: root out of range");
        }
#endif
        if (n == 0) return;
        size_ = static_cast<int>(n);
        root_ = root;
        vertices_.resize(n);
        auto temporary = std::make_unique_for_overwrite<int[]>(3 * n);
        int* const parent = temporary.get();
        int* const stack = parent + n;
        int* const order = stack + n;
        std::size_t stack_size = 0;
        std::size_t order_size = 0;
        int maximum_depth = 0;
        for (int candidate = -1; candidate < size_ && order_size != n; ++candidate) {
            const int start = candidate == -1 ? root : candidate;
            if (vertices_[start].depth != -1) continue;
            const int component = static_cast<int>(roots_.size());
            roots_.push_back(start);
            parent[start] = -1;
            vertices_[start].depth = 0;
            vertices_[start].component = component;
            stack[stack_size++] = start;
            while (stack_size != 0) {
                const int v = stack[--stack_size];
                vertices_[v].entry = static_cast<int>(order_size);
                vertices_[v].end = 1;
                order[order_size++] = v;
#ifndef SKIP_RUNTIME_CHECKS
                bool parent_seen = false;
#endif
                for (const int to : graph[v]) {
#ifndef SKIP_RUNTIME_CHECKS
                    if constexpr (!endpoints_validated) {
                        if (static_cast<unsigned int>(to) >= static_cast<unsigned int>(size_))
                            throw std::out_of_range("LCA: endpoint out of range");
                    }
#endif
                    if (to == parent[v]) {
#ifndef SKIP_RUNTIME_CHECKS
                        if (parent_seen) {
                            throw std::invalid_argument("LCA: parallel edges");
                        }
                        parent_seen = true;
#endif
                        continue;
                    }
                    if (vertices_[to].depth != -1) {
#ifndef SKIP_RUNTIME_CHECKS
                        throw std::invalid_argument("LCA: cycle or parallel edges");
#else
                        continue;
#endif
                    }
                    parent[to] = v;
                    vertices_[to].depth = vertices_[v].depth + 1;
                    vertices_[to].component = component;
                    if (maximum_depth < vertices_[to].depth) maximum_depth = vertices_[to].depth;
                    stack[stack_size++] = to;
                }
            }
        }
        for (std::size_t i = n; i != 0;) {
            const int v = order[--i];
            if (parent[v] != -1) vertices_[parent[v]].end += vertices_[v].end;
            vertices_[v].end += vertices_[v].entry;
        }
        shallow_ = maximum_depth <= 1;
        std::shared_ptr<DeepQueryData> construction;
        if (maximum_depth > 256) {
            construction = std::make_shared<DeepQueryData>();
            block_count_ = n / 32 + (n % 32 != 0);
            const unsigned int block_levels = static_cast<unsigned int>(std::bit_width(block_count_));
            const auto table_size = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::LcaBlockTableSize(n, block_count_, block_levels);
            construction->rmq_storage.resize(table_size);
            auto* dfs = construction->rmq_storage.data();
            auto* keys = dfs + n;
            auto* masks = keys + n;
            auto* table = masks + n;
            for (std::size_t i = 0; i < n; ++i) {
                const int v = order[i];
                dfs[i] = static_cast<std::uint32_t>(v);
                // 元の頂点番号でなく、自前のDFS順で親を比較する。
                keys[i] = static_cast<std::uint32_t>(vertices_[parent[v] == -1 ? v : parent[v]].entry);
            }
            for (std::size_t block = 0; block < block_count_; ++block) {
                const std::size_t begin = block * 32;
                const std::size_t end = std::min(n, begin + 32);
                std::uint32_t mask = 0;
                for (std::size_t i = begin; i < end; ++i) {
                    while (mask != 0) {
                        const unsigned int top = 31U - static_cast<unsigned int>(std::countl_zero(mask));
                        if (keys[begin + top] < keys[i]) break;
                        mask &= ~(std::uint32_t{1} << top);
                    }
                    mask |= std::uint32_t{1} << (i - begin);
                    masks[i] = mask;
                }
                table[block] = keys[begin + std::countr_zero(mask)];
            }
            for (unsigned int level = 1; level < block_levels; ++level) {
                const std::size_t previous = static_cast<std::size_t>(level - 1) * block_count_;
                const std::size_t current = static_cast<std::size_t>(level) * block_count_;
                const std::size_t distance = std::size_t{1} << (level - 1);
                for (std::size_t block = 0; block + (std::size_t{1} << level) <= block_count_; ++block) {
                    table[current + block] = std::min(table[previous + block],
                                                      table[previous + block + distance]);
                }
            }
        }
        if (maximum_depth > 256) {
            levels_ = 1;
            up_ = std::make_unique_for_overwrite<int[]>(n);
            std::copy_n(parent, n, up_.get());
            // 親を保存した後のDFS作業領域を高さ・長い子の計算に再利用する。
            construction->ladder.build(n, up_.get(), order,
                [this](int v) { return vertices_[v].depth; }, parent, stack);
            deep_ = std::move(construction);
#if defined(__GNUC__) && !defined(__clang__)
            choose_root_cut(order, graph[root].size());
#endif
            return;
        }
        levels_ = static_cast<unsigned int>(std::bit_width(static_cast<unsigned int>(maximum_depth)));
        if (levels_ == 0) levels_ = 1;
        const auto table_size = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::LcaAncestorTableSize(n, levels_);
        up_ = std::make_unique_for_overwrite<int[]>(table_size);
        if (levels_ == 1) {
            // 深さ1以下なら親配列だけで祖先表が完成する。
            std::copy_n(parent, n, up_.get());
            return;
        }
        // 照会・構築の実測に合わせ、Clangは頂点順、その他は段ごとの配置。
#if defined(__clang__)
        for (std::size_t i = 0; i < n; ++i) {
            const int v = order[i];
            const std::size_t base = ancestor_index(0, v);
            up_[base] = parent[v];
            const unsigned int useful_levels = std::max(1U, static_cast<unsigned int>(
                std::bit_width(static_cast<unsigned int>(vertices_[v].depth))));
            for (unsigned int bit = 1; bit < useful_levels; ++bit) {
                const int middle = up_[base + static_cast<std::size_t>(bit - 1)];
                up_[base + static_cast<std::size_t>(bit)] =
                    up_[ancestor_index(bit - 1, middle)];
            }
            // 根の0段目は-1のまま。深さを超える高段は成分根を指す。
            std::fill_n(up_.get() + base + static_cast<std::size_t>(useful_levels),
                        levels_ - useful_levels, roots_[vertices_[v].component]);
        }
#else
        std::copy_n(parent, n, up_.get());
        // 0段目の根は-1を保ち、1段目以降は根で止める。
        for (std::size_t v = 0; v < n; ++v) {
            const int par = parent[v];
            up_[n + v] = par == -1 ? static_cast<int>(v) : (parent[par] == -1 ? par : parent[par]);
        }
        // 前段の添字は非負なので、以後は深さ判定を省ける。
        for (unsigned int bit = 2; bit < levels_; ++bit) {
            const std::size_t previous = static_cast<std::size_t>(bit - 1) * n;
            const std::size_t destination = static_cast<std::size_t>(bit) * n;
            for (std::size_t v = 0; v < n; ++v) {
                const int middle = up_[previous + v];
                up_[destination + v] = up_[previous + static_cast<std::size_t>(middle)];
            }
        }
#endif
#if defined(__GNUC__) && !defined(__clang__)
        choose_root_cut(order, graph[root].size());
#endif
    }

public:
    LCA() noexcept = default;

    explicit LCA(const std::vector<std::vector<int>>& graph, int root = 0) {
        build_impl(graph, root);
    }

    LCA(int n, std::span<const std::pair<int,int>> edges, int root = 0) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::LcaCsrGraph graph(n, edges);
        build_impl</*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::LcaCsrGraph, true>(graph, root);
    }

    LCA(const LCA& other)
        : size_(other.size_), root_(other.root_), levels_(other.levels_), shallow_(other.shallow_),
#if defined(__GNUC__) && !defined(__clang__)
          root_cut_(other.root_cut_), nested_cuts_{other.nested_cuts_[0], other.nested_cuts_[1]},
          nested_enabled_(other.nested_enabled_),
#endif
          vertices_(other.vertices_), roots_(other.roots_), deep_(other.deep_),
          block_count_(other.block_count_) {
        const std::size_t count = static_cast<std::size_t>(size_) * static_cast<std::size_t>(levels_);
        if (count != 0) {
            up_ = std::make_unique_for_overwrite<int[]>(count);
            std::copy_n(other.up_.get(), count, up_.get());
        }
    }

    LCA(LCA&& other) noexcept {
        swap(other);
    }

    LCA& operator=(const LCA& other) {
        if (this != &other) {
            LCA copy(other);
            swap(copy);
        }
        return *this;
    }

    LCA& operator=(LCA&& other) noexcept {
        if (this != &other) {
            LCA moved(std::move(other));
            swap(moved);
        }
        return *this;
    }

    void swap(LCA& other) noexcept {
        std::swap(size_, other.size_);
        std::swap(root_, other.root_);
        std::swap(levels_, other.levels_);
        std::swap(shallow_, other.shallow_);
#if defined(__GNUC__) && !defined(__clang__)
        std::swap(root_cut_, other.root_cut_);
        std::swap(nested_cuts_, other.nested_cuts_);
        std::swap(nested_enabled_, other.nested_enabled_);
#endif
        vertices_.swap(other.vertices_);
        roots_.swap(other.roots_);
        up_.swap(other.up_);
        deep_.swap(other.deep_);
        std::swap(block_count_, other.block_count_);
    }

    friend void swap(LCA& a, LCA& b) noexcept { a.swap(b); }

    void clear() noexcept {
        LCA empty;
        swap(empty);
    }

    void build(const std::vector<std::vector<int>>& graph, int root = 0) {
        LCA replacement(graph, root);
        swap(replacement);
    }

    void build(int n, std::span<const std::pair<int,int>> edges, int root = 0) {
        LCA replacement(n, edges, root);
        swap(replacement);
    }

    std::size_t size() const noexcept { return static_cast<std::size_t>(size_); }
    bool empty() const noexcept { return size_ == 0; }
    std::size_t component_count() const noexcept { return roots_.size(); }
    int root() const noexcept { return root_; }

    int parent(int v) const {
        check_vertex(v);
        return up_[ancestor_index(0, v)];
    }

    int depth_of(int v) const { check_vertex(v); return vertices_[v].depth; }
    int component_of(int v) const { check_vertex(v); return vertices_[v].component; }
    int root_of(int v) const { check_vertex(v); return roots_[vertices_[v].component]; }

    bool same_component(int u, int v) const {
        check_vertex(u);
        check_vertex(v);
        return vertices_[u].component == vertices_[v].component;
    }

    int order_index(int v) const { check_vertex(v); return vertices_[v].entry; }

    std::pair<int, int> subtree_range(int v) const {
        check_vertex(v);
        return {vertices_[v].entry, vertices_[v].end};
    }

    int subtree_size(int v) const {
        check_vertex(v);
        return vertices_[v].end - vertices_[v].entry;
    }

    bool is_ancestor(int u, int v) const {
        check_vertex(u);
        check_vertex(v);
        return vertices_[u].entry <= vertices_[v].entry && vertices_[v].entry < vertices_[u].end;
    }

#if defined(__GNUC__) || defined(__clang__)
    [[gnu::always_inline]]
#endif
    int get(int u, int v) const {
        check_vertex(u);
        check_vertex(v);
        return lca(u, v);
    }

    int operator()(int u, int v) const { return get(u, v); }

#if defined(__GNUC__) || defined(__clang__)
    [[gnu::always_inline]]
#endif
    int get(int u, int v, int new_root) const {
        check_vertex(u);
        check_vertex(v);
        check_vertex(new_root);
        if (vertices_[u].component != vertices_[v].component ||
            vertices_[u].component != vertices_[new_root].component) return -1;
        // 深さ1以下なら、異なる3頂点の根変更LCAは元の成分根。
        if (shallow_) {
            if (u == v || u == new_root) return u;
            if (v == new_root) return v;
            return roots_[vertices_[u].component];
        }
        const int a = lca(u, v);
        const int b = lca(u, new_root);
        const int c = lca(v, new_root);
        return a == b ? c : (a == c ? b : a);
    }

    int get_distance(int u, int v) const {
        check_vertex(u);
        check_vertex(v);
        const int ancestor = lca(u, v);
        if (ancestor == -1) return -1;
        return (vertices_[u].depth - vertices_[ancestor].depth) + (vertices_[v].depth - vertices_[ancestor].depth);
    }

    int kth_ancestor(int v, std::uint64_t k) const {
        check_vertex(v);
        if (k > static_cast<std::uint64_t>(vertices_[v].depth)) return -1;
        return climb(v, static_cast<unsigned int>(k));
    }

    int kth_on_path(int u, int v, std::uint64_t k) const {
        check_vertex(u);
        check_vertex(v);
        const int ancestor = lca(u, v);
        if (ancestor == -1) return -1;
        const unsigned int first = static_cast<unsigned int>(vertices_[u].depth - vertices_[ancestor].depth);
        const unsigned int second = static_cast<unsigned int>(vertices_[v].depth - vertices_[ancestor].depth);
        const std::uint64_t distance = static_cast<std::uint64_t>(first) + second;
        if (k > distance) return -1;
        if (k <= first) return climb(u, static_cast<unsigned int>(k));
        return climb(v, static_cast<unsigned int>(distance - k));
    }
};

#endif

#ifndef SIRKIT_HLD_FENWICK_ACCESS_FORWARD_DEFINED
#define SIRKIT_HLD_FENWICK_ACCESS_FORWARD_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ { template<class Range> struct HldFenwickAccess; }
#endif

#ifndef SIRKIT_FENWICK_STORAGE_TYPE_DEFINED
#define SIRKIT_FENWICK_STORAGE_TYPE_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
template<class T, bool = std::is_integral_v<T> && !std::is_same_v<T, bool>>
struct FenwickStorage { using type = T; };
template<class T>
struct FenwickStorage<T, true> { using type = std::make_unsigned_t<T>; };
#if defined(__SIZEOF_INT128__)
template<> struct FenwickStorage<__int128> { using type = unsigned __int128; };
template<> struct FenwickStorage<unsigned __int128> { using type = unsigned __int128; };
#endif
}
#endif

#ifndef SIRKIT_FENWICK_TREE_DEFINED
#define SIRKIT_FENWICK_TREE_DEFINED
namespace detail {
inline std::size_t CheckedFenwickStorageSize(std::size_t n, std::size_t limit) {
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()) || n >= limit)
        throw std::length_error("fenwick_tree: size");
    return n == 0 ? 0 : n + 1;
}
}

template<class T>
class fenwick_tree {
    // HLD所有時の読取り専用接続。通常のFenwick操作には使わない。
    using HldFenwickTag = void;
    template<class> friend struct /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::HldFenwickAccess;
    using Storage = typename /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FenwickStorage<T>::type;
    std::vector<Storage> tree_;
    static constexpr bool can_pad = sizeof(Storage) == 8 && std::is_integral_v<T>;
    struct SizeFromStorage {};
    using StoredSize = std::conditional_t<can_pad, int, SizeFromStorage>;
    [[no_unique_address]] StoredSize size_{};
    static constexpr StoredSize stored_size(int n) noexcept {
        if constexpr (can_pad) return n;
        else return {};
    }
    // 大きな64ビット整数木では、512要素ごとに1要素空ける。
    static constexpr bool uses_padding(std::size_t n) noexcept {
        return can_pad && n >= (std::size_t{1} << 20);
    }
    template<bool Padded>
    static constexpr std::size_t offset(std::size_t index) noexcept {
        if constexpr (Padded) return index + (index >> 9);
        else return index;
    }
    static decltype(auto) to_storage(const T& value) {
        if constexpr (std::is_same_v<T, Storage>) return (value);
        else return static_cast<Storage>(value);
    }
    static decltype(auto) from_storage(Storage& value) {
        if constexpr (std::is_same_v<T, Storage>) return (value);
        else return static_cast<T>(value);
    }
    static std::size_t checked_size(int n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("fenwick_tree: negative size");
#endif
        return static_cast<std::size_t>(n);
    }
    static std::size_t storage_size(std::size_t n) {
        const auto limit = std::vector<Storage>{}.max_size();
        const auto ordinary = detail::CheckedFenwickStorageSize(n, limit);
        if (!uses_padding(n)) return ordinary;
        const auto extent = offset<true>(n);
        if (extent >= limit)
            throw std::length_error("fenwick_tree: size");
        return extent + 1;
    }
    static std::size_t lowbit(std::size_t x) noexcept { return x & (~x + 1); }
    void check_index(int i) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (i < 0 || i >= size()) throw std::out_of_range("fenwick_tree: index");
#else
        (void)i;
#endif
    }
    void check_range(int l, int r) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (l < 0 || l > r || r > size()) throw std::out_of_range("fenwick_tree: range");
#else
        (void)l; (void)r;
#endif
    }
    template<bool Padded>
    Storage prefix(std::size_t r) const {
        Storage result{};
        for (; r; r -= lowbit(r)) result += tree_[offset<Padded>(r)];
        return result;
    }
    Storage prefix_unchecked(std::size_t r) const {
        if (uses_padding(static_cast<std::size_t>(size()))) return prefix<true>(r);
        return prefix<false>(r);
    }
    template<bool Padded>
    Storage get_node(std::size_t i) const {
        auto node = i + 1;
        Storage result = tree_[offset<Padded>(node)];
        const auto begin = node - lowbit(node);
        for (--node; node > begin; node -= lowbit(node)) result -= tree_[offset<Padded>(node)];
        return result;
    }
    Storage get_unchecked(std::size_t i) const {
        if (uses_padding(static_cast<std::size_t>(size()))) return get_node<true>(i);
        return get_node<false>(i);
    }
    template<bool Padded>
    void add_node(std::size_t i, std::size_t n, const Storage& delta) {
        for (++i;;) {
            tree_[offset<Padded>(i)] += delta;
            const auto step = lowbit(i);
            if (step > n - i) break;
            i += step;
        }
    }
    void add_unchecked(std::size_t i, const Storage& delta) {
        const auto n = static_cast<std::size_t>(size());
        if (uses_padding(n)) add_node<true>(i, n, delta);
        else add_node<false>(i, n, delta);
    }
    template<bool Padded>
    void build(const std::vector<T>& values) {
        const auto n = values.size();
        for (std::size_t i = 1; i <= n; ++i) {
            tree_[offset<Padded>(i)] += to_storage(values[i - 1]);
            const auto step = lowbit(i);
            if (step <= n - i) tree_[offset<Padded>(i + step)] += tree_[offset<Padded>(i)];
        }
    }
    template<bool Padded, class Skip>
    int find_boundary(std::size_t n, Skip skip) const {
        std::size_t index = 0;
        Storage current{};
        for (auto jump = std::bit_floor(n); jump; jump >>= 1) {
            if (jump <= n - index) {
                const auto next = index + jump;
                Storage candidate = current + tree_[offset<Padded>(next)];
                if (skip(candidate)) { current = std::move(candidate); index = next; }
            }
        }
        return static_cast<int>(index);
    }
    std::vector<T> copy_nodes(std::size_t n) const {
        if constexpr (can_pad) {
            if (uses_padding(n)) {
                std::vector<T> result;
                result.reserve(n);
                for (std::size_t i = 1; i <= n; ++i)
                    result.push_back(static_cast<T>(tree_[offset<true>(i)]));
                return result;
            }
        }
        return std::vector<T>(tree_.begin() + 1, tree_.end());
    }
public:
    fenwick_tree() = default;
    explicit fenwick_tree(int n) : tree_(storage_size(checked_size(n)), Storage{}), size_(stored_size(n)) {}
    template<class Values> requires std::is_same_v<Values, std::vector<T>>
    explicit fenwick_tree(const Values& values) : tree_(storage_size(values.size()), Storage{}), size_(stored_size(static_cast<int>(values.size()))) {
        if (uses_padding(values.size())) build<true>(values);
        else build<false>(values);
    }
    fenwick_tree(const fenwick_tree&) = default;
    fenwick_tree& operator=(const fenwick_tree&) = default;
    fenwick_tree(fenwick_tree&& other) noexcept : tree_(std::move(other.tree_)), size_(std::exchange(other.size_, StoredSize{})) { other.tree_.clear(); }
    fenwick_tree& operator=(fenwick_tree&& other) noexcept {
        if (this != &other) { tree_ = std::move(other.tree_); size_ = std::exchange(other.size_, StoredSize{}); other.tree_.clear(); }
        return *this;
    }
    int size() const noexcept {
        if constexpr (can_pad) return size_;
        else return tree_.empty() ? 0 : static_cast<int>(tree_.size() - 1);
    }
    bool empty() const noexcept { return size() == 0; }
    void add(int i, T delta) {
        check_index(i);
        add_unchecked(static_cast<std::size_t>(i), to_storage(delta));
    }
    T get(int i) const { check_index(i); return static_cast<T>(get_unchecked(static_cast<std::size_t>(i))); }
    void set(int i, T value) {
        check_index(i);
        const Storage delta = to_storage(value) - get_unchecked(static_cast<std::size_t>(i));
        add_unchecked(static_cast<std::size_t>(i), delta);
    }
    T sum(int l, int r) {
        check_range(l, r);
        return static_cast<T>(prefix_unchecked(static_cast<std::size_t>(r)) - prefix_unchecked(static_cast<std::size_t>(l)));
    }
    int lower_bound(const T& target) const {
        if (!(T{} < target)) return 0;
        const auto n = static_cast<std::size_t>(size());
        auto skip = [&](Storage& candidate) { return from_storage(candidate) < target; };
        if (uses_padding(n)) return find_boundary<true>(n, skip);
        return find_boundary<false>(n, skip);
    }
    int upper_bound(const T& target) const {
        if (target < T{}) return 0;
        const auto n = static_cast<std::size_t>(size());
        auto skip = [&](Storage& candidate) { return !(target < from_storage(candidate)); };
        if (uses_padding(n)) return find_boundary<true>(n, skip);
        return find_boundary<false>(n, skip);
    }
    std::vector<T> values() const {
        if (tree_.empty()) return {};
        const auto n = static_cast<std::size_t>(size());
        auto result = copy_nodes(n);
        for (auto i = n; i; --i) {
            const auto step = lowbit(i);
            if (step <= n - i) {
                if constexpr (std::is_same_v<T, Storage>) result[i + step - 1] -= result[i - 1];
                else {
                    const Storage difference = static_cast<Storage>(result[i + step - 1]) - static_cast<Storage>(result[i - 1]);
                    result[i + step - 1] = static_cast<T>(difference);
                }
            }
        }
        return result;
    }
    void reset(int n) {
        std::vector<Storage> replacement(storage_size(checked_size(n)), Storage{});
        tree_.swap(replacement);
        size_ = stored_size(n);
    }
    void reset() { std::fill(tree_.begin(), tree_.end(), Storage{}); }
    void clear() noexcept { tree_.clear(); size_ = StoredSize{}; }
    void swap(fenwick_tree& other) noexcept { tree_.swap(other.tree_); std::swap(size_, other.size_); }
};
#endif

#ifndef SIRKIT_DYNAMIC_TREE_DISTANCES_DEFINED
#define SIRKIT_DYNAMIC_TREE_DISTANCES_DEFINED

template <class T = std::int64_t>
struct DynamicTreeDistanceEdge
{
    int from, to;
    T weight;
};

template <std::integral T = std::int64_t>
    requires(!std::same_as<T, bool> && sizeof(T) <= sizeof(std::uint64_t))
class DynamicTreeDistances
{
public:
    using Edge = DynamicTreeDistanceEdge<T>;

    DynamicTreeDistances(int n, std::span<const Edge> edges, int root = 0)
    {
        std::vector<std::pair<int, int>> endpoints;
        endpoints.reserve(edges.size());
        for (const auto &[u, v, weight] : edges)
        {
            endpoints.emplace_back(u, v);
        }
        lca_.build(n, endpoints, root);
        std::vector<std::uint64_t> initial(n);
        ranges_.reserve(edges.size());
        weights_.reserve(edges.size());
        for (const auto &[u, v, weight] : edges)
        {
            const int child = lca_.parent(u) == v ? u : v;
            const auto [first, last] = lca_.subtree_range(child);
            initial[first] = static_cast<std::uint64_t>(weight);
            ranges_.emplace_back(first, last);
            weights_.push_back(weight);
        }
        // DFS順では親の時刻が先なので、親の累積値から根距離を作れる。
        std::vector<int> parent_position(n, -1);
        for (int v = 0; v < n; ++v)
        {
            if (const int p = lca_.parent(v); p != -1)
            {
                parent_position[lca_.order_index(v)] = lca_.order_index(p);
            }
        }
        for (int i = 0; i < n; ++i)
        {
            if (const int p = parent_position[i]; p != -1)
            {
                initial[i] += initial[p];
            }
        }
        for (int i = n - 1; i > 0; --i)
        {
            initial[i] -= initial[i - 1];
        }
        differences_ = fenwick_tree<std::uint64_t>(initial);
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return lca_.size();
    }

    [[nodiscard]] std::size_t edge_count() const noexcept
    {
        return weights_.size();
    }

    [[nodiscard]] T weight(std::size_t id) const
    {
        check_edge(id);
        return weights_[id];
    }

    void set_weight(std::size_t id, T weight)
    {
        check_edge(id);
        const auto delta = static_cast<std::uint64_t>(weight) - static_cast<std::uint64_t>(weights_[id]);
        const auto [first, last] = ranges_[id];
        differences_.add(first, delta);
        if (last < differences_.size())
        {
            differences_.add(last, std::uint64_t{0} - delta);
        }
        weights_[id] = weight;
    }

    [[nodiscard]] T root_distance(int vertex)
    {
        return static_cast<T>(root_sum(vertex));
    }

    [[nodiscard]] std::optional<T> distance(int u, int v)
    {
        const int common = lca_.get(u, v);
        if (common == -1)
        {
            return std::nullopt;
        }
        return static_cast<T>(root_sum(u) + root_sum(v) - 2 * root_sum(common));
    }

private:
    [[nodiscard]] std::uint64_t root_sum(int vertex)
    {
        return differences_.sum(0, lca_.order_index(vertex) + 1);
    }

    void check_edge([[maybe_unused]] std::size_t edge) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (edge >= edge_count())
        {
            throw std::out_of_range("dynamic tree distances: edge out of range");
        }
#endif
    }

    LCA lca_;
    fenwick_tree<std::uint64_t> differences_;
    std::vector<T> weights_;
    std::vector<std::pair<int, int>> ranges_;
};

template <std::integral T, class Allocator>
DynamicTreeDistances(int, const std::vector<DynamicTreeDistanceEdge<T>, Allocator> &, int = 0)
    -> DynamicTreeDistances<T>;

template <std::integral T = std::int64_t>
    requires(!std::same_as<T, bool> && sizeof(T) <= sizeof(std::uint64_t))
class DynamicTreeVertexSums
{
    static constexpr unsigned int kBlockBits = 5;
    static constexpr std::uint32_t kBlockWidth = 1U << kBlockBits;
    static constexpr std::uint32_t kBlockMask = kBlockWidth - 1;

    struct Location
    {
        int position = -1, root = -1;
    };
    struct Vertex
    {
        int end;
        T weight;
    };
    struct RmqEntry
    {
        std::uint32_t parent, mask = 0, prefix = 0, suffix = 0;
    };

    std::vector<Location> locations_;
    std::vector<Vertex> vertices_;
    std::vector<RmqEntry> rmq_;
    std::vector<std::uint32_t> minimum_;
    std::uint32_t blocks_ = 0;
    fenwick_tree<std::uint64_t> differences_;

    void check_vertex([[maybe_unused]] int vertex) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(vertex) >= size())
        {
            throw std::out_of_range("dynamic tree vertex sums: vertex out of range");
        }
#endif
    }

    void build_rmq()
    {
        const auto size = static_cast<std::uint32_t>(rmq_.size());
        blocks_ = (size + kBlockMask) >> kBlockBits;
        const auto levels = std::bit_width(blocks_);
        minimum_.resize(static_cast<std::size_t>(blocks_) * levels);
        for (std::uint32_t block = 0; block < blocks_; ++block)
        {
            const auto first = block << kBlockBits;
            const auto last = std::min(size, first + kBlockWidth);
            std::uint32_t mask = 0;
            auto prefix = rmq_[first].parent;
            for (auto i = first; i < last; ++i)
            {
                auto &entry = rmq_[i];
                while (mask != 0)
                {
                    const auto top = std::bit_width(mask) - 1;
                    if (rmq_[first + top].parent < entry.parent)
                    {
                        break;
                    }
                    mask ^= 1U << top;
                }
                mask |= 1U << (i - first);
                prefix = std::min(prefix, entry.parent);
                entry.mask = mask;
                entry.prefix = prefix;
            }
            minimum_[block] = prefix;
            auto suffix = rmq_[last - 1].parent;
            for (auto i = last; i != first;)
            {
                auto &entry = rmq_[--i];
                suffix = std::min(suffix, entry.parent);
                entry.suffix = suffix;
            }
        }
        for (unsigned int level = 1; level < levels; ++level)
        {
            const auto *previous = minimum_.data() + static_cast<std::size_t>(level - 1) * blocks_;
            auto *row = minimum_.data() + static_cast<std::size_t>(level) * blocks_;
            const auto half = 1U << (level - 1);
            for (std::uint32_t block = 0; block + 2 * half <= blocks_; ++block)
            {
                row[block] = std::min(previous[block], previous[block + half]);
            }
        }
    }

    // a<b。DFS順で(a,b]の頂点の親のうち、最小のDFS添字が共通祖先。
    [[nodiscard]] int common_ancestor(int a, int b, int root) const noexcept
    {
        if (b < vertices_[a].end)
        {
            return a;
        }
        // 根以外に分岐がなければ、祖先でない二頂点は根から別方向へ進む。
        if (rmq_.empty())
        {
            return root;
        }
        const auto first = static_cast<std::uint32_t>(a) + 1;
        const auto last = static_cast<std::uint32_t>(b);
        const auto left = first >> kBlockBits, right = last >> kBlockBits;
        if (left == right)
        {
            const auto mask = rmq_[last].mask & (~std::uint32_t{0} << (first & kBlockMask));
            return static_cast<int>(rmq_[(left << kBlockBits) + std::countr_zero(mask)].parent);
        }
        auto minimum = std::min(rmq_[first].suffix, rmq_[last].prefix);
        if (left + 1 < right)
        {
            const auto level = std::bit_width(right - left - 1) - 1;
            const auto *row = minimum_.data() + static_cast<std::size_t>(level) * blocks_;
            minimum = std::min({minimum, row[left + 1], row[right - (1U << level)]});
        }
        return static_cast<int>(minimum);
    }

    void swap(DynamicTreeVertexSums &other) noexcept
    {
        locations_.swap(other.locations_);
        vertices_.swap(other.vertices_);
        rmq_.swap(other.rmq_);
        minimum_.swap(other.minimum_);
        std::swap(blocks_, other.blocks_);
        differences_.swap(other.differences_);
    }

public:
    DynamicTreeVertexSums(std::span<const T> weights, std::span<const std::pair<int, int>> edges, int root = 0)
    {
        detail::CheckLcaVertexCount(weights.size());
        const int n = static_cast<int>(weights.size());
#ifndef SKIP_RUNTIME_CHECKS
        if ((n == 0 && root != 0) || (n != 0 && (root < 0 || root >= n)))
        {
            throw std::out_of_range("dynamic tree vertex sums: root out of range");
        }
#endif
        const detail::LcaCsrGraph graph(n, edges);
        locations_.resize(weights.size());
        vertices_.reserve(weights.size());
        rmq_.reserve(weights.size());
        std::vector<std::pair<int, int>> pending;
        pending.reserve(weights.size());
        bool has_internal_fork = false;
        for (int candidate = -1; candidate < n && vertices_.size() < weights.size(); ++candidate)
        {
            const int start = candidate == -1 ? root : candidate;
            if (locations_[start].root != -1)
            {
                continue;
            }
            const auto component = static_cast<int>(vertices_.size());
            locations_[start].root = component;
            pending.emplace_back(start, -1);
            while (!pending.empty())
            {
                const auto [vertex, parent] = pending.back();
                pending.pop_back();
                const auto position = static_cast<int>(vertices_.size());
                locations_[vertex].position = position;
                vertices_.push_back({1, weights[vertex]});
                rmq_.push_back({static_cast<std::uint32_t>(parent == -1 ? position : locations_[parent].position)});
                const auto adjacent = graph[vertex];
                has_internal_fork |= (parent != -1) & (adjacent.size() >= 3);
                for (const int neighbor : adjacent)
                {
                    if (neighbor == parent)
                    {
                        continue;
                    }
                    if (locations_[neighbor].root != -1)
                    {
#ifndef SKIP_RUNTIME_CHECKS
                        throw std::invalid_argument("dynamic tree vertex sums: cycle or parallel edges");
#else
                        continue;
#endif
                    }
                    locations_[neighbor].root = component;
                    pending.emplace_back(neighbor, vertex);
                }
            }
        }

        std::vector<std::uint64_t> initial(weights.size() + 1);
        for (int i = n; i != 0;)
        {
            --i;
            auto &vertex = vertices_[i];
            const auto parent = static_cast<int>(rmq_[i].parent);
            if (parent != i)
            {
                vertices_[parent].end += vertex.end;
            }
            vertex.end += i;
            const auto weight = static_cast<std::uint64_t>(vertex.weight);
            initial[i] += weight;
            initial[vertex.end] -= weight;
        }
        initial.pop_back();
        differences_ = fenwick_tree<std::uint64_t>(initial);

        if (has_internal_fork)
        {
            build_rmq();
        }
        else
        {
            std::vector<RmqEntry>().swap(rmq_);
        }
    }

    DynamicTreeVertexSums(const DynamicTreeVertexSums &) = default;
    DynamicTreeVertexSums(DynamicTreeVertexSums &&other) noexcept { swap(other); }

    DynamicTreeVertexSums &operator=(DynamicTreeVertexSums other) noexcept
    {
        swap(other);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return locations_.size();
    }

    [[nodiscard]] T weight(int vertex) const
    {
        check_vertex(vertex);
        return vertices_[locations_[vertex].position].weight;
    }

    void add_weight(int vertex, T amount)
    {
        check_vertex(vertex);
        const auto position = locations_[vertex].position;
        auto &entry = vertices_[position];
        const auto delta = static_cast<std::uint64_t>(amount);
        differences_.add(position, delta);
        if (entry.end != differences_.size())
        {
            differences_.add(entry.end, std::uint64_t{0} - delta);
        }
        entry.weight = static_cast<T>(static_cast<std::uint64_t>(entry.weight) + delta);
    }

    [[nodiscard]] std::optional<T> path_sum(int u, int v)
    {
        check_vertex(u);
        check_vertex(v);
        auto a = locations_[u];
        auto b = locations_[v];
        if (a.root != b.root)
        {
            return std::nullopt;
        }
        if (a.position == b.position)
        {
            return vertices_[a.position].weight;
        }
        if (a.position > b.position)
        {
            std::swap(a.position, b.position);
        }
        const auto common = common_ancestor(a.position, b.position, a.root);
        const auto weight = static_cast<std::uint64_t>(vertices_[common].weight);
        if (common == a.position)
        {
            return static_cast<T>(differences_.sum(a.position + 1, b.position + 1) + weight);
        }
        return static_cast<T>(differences_.sum(0, a.position + 1) +
                              differences_.sum(0, b.position + 1) -
                              2 * differences_.sum(0, common + 1) + weight);
    }
};

template <std::integral T, class Allocator>
DynamicTreeVertexSums(const std::vector<T, Allocator> &, std::span<const std::pair<int, int>>, int = 0)
    -> DynamicTreeVertexSums<T>;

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

// Verify support: Verify/current/common/unsigned_block_input.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED

// Reads whitespace-delimited unsigned 32-bit decimal fields, up to ten digits each.
class VerifyUnsignedBlockInput
{
    static constexpr std::size_t block = 128 * 1024;
    static constexpr std::size_t lookahead = 10;
    std::FILE *file_;
    std::array<unsigned char, block + lookahead> buffer_;
    std::size_t position_ = 0;
    std::size_t end_ = 0;
    bool eof_ = false;

    void refill()
    {
        const auto remaining = end_ - position_;
        std::memmove(buffer_.data(), buffer_.data() + position_, remaining);
        const auto read = std::fread(buffer_.data() + remaining, 1, block - remaining, file_);
        position_ = 0;
        end_ = remaining + read;
        eof_ = read < block - remaining;
        std::fill_n(buffer_.data() + end_, lookahead, 0);
    }

    static std::uint32_t parse(const unsigned char *&cursor)
    {
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, cursor, sizeof(word));
            constexpr std::uint64_t zero = 0x3030303030303030ULL;
            constexpr std::uint64_t bias = 0x4646464646464646ULL;
            constexpr std::uint64_t high = 0x8080808080808080ULL;
            // 連続する8桁を、2桁・4桁のまとまりに順に変換する。
            if ((((word - zero) | (word + bias)) & high) == 0)
            {
                const auto digits = word & 0x0f0f0f0f0f0f0f0fULL;
                const auto pairs = (digits * 10 + (digits >> 8)) & 0x00ff00ff00ff00ffULL;
                const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
                value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
                cursor += 8;
            }
        }
        while (static_cast<unsigned>(*cursor - '0') < 10)
        {
            value = value * 10 + (*cursor - '0');
            ++cursor;
        }
        return value;
    }

public:
    explicit VerifyUnsignedBlockInput(std::FILE *file = stdin) : file_(file) {}

    bool read(std::span<std::uint32_t> values)
    {
        auto *out = values.data();
        std::size_t written = 0;
        while (written < values.size())
        {
            if (!eof_ && end_ - position_ < lookahead)
            {
                refill();
            }
            const auto *cursor = buffer_.data() + position_;
            const auto *end = buffer_.data() + (eof_ ? end_ : end_ - lookahead + 1);
            while (cursor < end && written < values.size())
            {
                if (*cursor <= ' ')
                {
                    ++cursor;
                    continue;
                }
                const auto *start = cursor;
                out[written] = parse(cursor);
                if (cursor == start)
                {
                    return false;
                }
                ++written;
                if (cursor < buffer_.data() + end_)
                {
                    ++cursor;
                }
            }
            position_ = static_cast<std::size_t>(cursor - buffer_.data());
            if (eof_ && position_ == end_)
            {
                break;
            }
        }
        return written == values.size();
    }
};
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

int main()
{
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> dimensions{};
    if (!input.read(dimensions) || dimensions[0] == 0)
    {
        return 0;
    }
    const auto [n, q] = dimensions;
    const auto edge_values = 2 * (static_cast<std::size_t>(n) - 1);
    std::vector<std::uint32_t> fields(std::max(edge_values, static_cast<std::size_t>(n)));
    if (!input.read(std::span(fields).first(n)))
    {
        return 0;
    }
    const std::vector<std::int64_t> weights(fields.begin(), fields.begin() + n);
    if (!input.read(std::span(fields).first(edge_values)))
    {
        return 0;
    }
    std::vector<std::pair<int, int>> edges;
    edges.reserve(n - 1);
    for (std::size_t i = 0; i < edge_values; i += 2)
    {
        edges.emplace_back(static_cast<int>(fields[i]), static_cast<int>(fields[i + 1]));
    }
    sirkit::DynamicTreeVertexSums sums(weights, edges);
    constexpr std::size_t kBatch = 1024;
    std::array<std::uint32_t, 3 * kBatch> operations;
    for (std::size_t remaining = q; remaining != 0;)
    {
        const auto count = std::min(kBatch, remaining);
        const auto block = std::span(operations).first(3 * count);
        if (!input.read(block))
        {
            return 0;
        }
        for (std::size_t i = 0; i < block.size(); i += 3)
        {
            const auto u = static_cast<int>(block[i + 1]);
            if (block[i] == 0)
            {
                sums.add_weight(u, block[i + 2]);
            }
            else
            {
                verify_out << *sums.path_sum(u, static_cast<int>(block[i + 2])) << '\n';
            }
        }
        remaining -= count;
    }
}
