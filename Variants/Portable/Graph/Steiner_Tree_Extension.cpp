// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Steiner_Tree_Extension.cpp
// 参考（部分集合DP）: https://doi.org/10.1002/net.3230010302
// 参考（端点の追加）: https://atcoder.jp/contests/abc364/editorial/10547
//                    https://atcoder.jp/contests/abc395/editorial/12307
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/steiner_tree_extension.md
//
// API一覧
// SteinerTreeEdge{from,to,weight}: 端点は[0,n)。非負のint64_t重みを持つ無向辺。自己辺・多重辺可。
// SteinerTreeExtension(n,edges,terminals): 固定した端点と追加の頂点を結ぶ木の最小費用を前計算する。
//   n頂点、m辺、固定端点は入力T個、重複を除きk個。入力配列は構築後に破棄できる。
//   F=3^k*n+2^k*(n+m)*log(n+m+1) として O(1+T+F)時間、O(1+2^k*n+m)領域。
// size(): 頂点数。O(1)。cost(v): 頂点vを追加した最小費用。O(1)。
// costs(): 各頂点を1個ずつ追加した最小費用を頂点番号順に返す。O(n+1)時間・領域。
// pair_costs(pairs): 各組の2頂点を追加した最小費用を入力順に返す。q組をr個の始点にまとめて処理。
//   O(1+n+q+r*F)時間、O(1+2^k*n+m+q)追加領域。端点は重複可。
// 費用はoptional<int64_t>。結べないときはnullopt、要求した解が上限を超えるとoverflow_error。
// SIRKIT_DISABLE_SIMDを定義するとAVX2向けの処理とCPU判定を除外できる。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_STEINER_TREE_EDGE_DEFINED
#define SIRKIT_STEINER_TREE_EDGE_DEFINED
struct SteinerTreeEdge
{
    int from;
    int to;
    std::int64_t weight;
};
#endif

#ifndef SIRKIT_STEINER_TREE_EXTENSION_DEFINED
#define SIRKIT_STEINER_TREE_EXTENSION_DEFINED
class SteinerTreeExtension
{
    using Cost = std::uint64_t;
    using Mask = std::size_t;
    using Answer = std::optional<std::int64_t>;
    static constexpr Cost kUnreachable = Cost{1} << std::numeric_limits<std::int64_t>::digits;

    struct Arc
    {
        int to;
        Cost weight;
    };

    struct Workspace
    {
        std::span<const Cost> distances;
        std::vector<int> queue, next;
        std::vector<unsigned char> pending;
        std::vector<std::pair<Cost, int>> heap;
    };

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    bool use_avx2_ = false;
#endif
    std::vector<unsigned char> fixed_;
    std::vector<int> component_;
    int fixed_component_ = -1; // -1は固定端点なし、-2は複数成分に分かれる場合。
    std::vector<std::size_t> offsets_;
    std::vector<Arc> arcs_;
    Mask subsets_ = 1;
    std::vector<Cost> base_, distances_;

    void check_vertex([[maybe_unused]] int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (v < 0 || v >= size())
        {
            throw std::out_of_range("SteinerTreeExtension: vertex out of range");
        }
#endif
    }

    void build_graph(std::span<const SteinerTreeEdge> edges)
    {
        offsets_.resize(fixed_.size() + 1);
        for (const auto &[u, v, weight] : edges)
        {
            check_vertex(u);
            check_vertex(v);
#ifndef SKIP_RUNTIME_CHECKS
            if (weight < 0)
            {
                throw std::invalid_argument("SteinerTreeExtension: negative edge weight");
            }
#endif
            ++offsets_[u];
            ++offsets_[v];
        }
        // 隣接辺の格納区間の右端を求め、後ろから埋めると左端が残る。
        std::partial_sum(offsets_.begin(), offsets_.end(), offsets_.begin());
        arcs_.resize(offsets_.back());
        for (const auto &[u, v, weight] : edges)
        {
            arcs_[--offsets_[u]] = {v, static_cast<Cost>(weight)};
            arcs_[--offsets_[v]] = {u, static_cast<Cost>(weight)};
        }

        // 費用が上限を超えても、連結成分は辺の重みと独立に求められる。
        component_.assign(fixed_.size(), -1);
        std::vector<int> stack;
        for (int root = 0; root < size(); ++root)
        {
            if (component_[root] != -1)
            {
                continue;
            }
            component_[root] = root;
            stack.push_back(root);
            while (!stack.empty())
            {
                const int v = stack.back();
                stack.pop_back();
                for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
                {
                    const int u = arcs_[i].to;
                    if (component_[u] == -1)
                    {
                        component_[u] = root;
                        stack.push_back(u);
                    }
                }
            }
        }
    }

    template <bool Merge>
    static void update(Cost *row, const Cost *left, const Cost *right, Cost value, std::size_t n)
    {
        for (std::size_t v = 0; v < n; ++v)
        {
            Cost sum;
            if constexpr (Merge)
            {
                const Cost a = left[v], b = right[v];
                // 上位ビットは無限大の印。無限大同士の和が0に周回しても印を残す。
                sum = (a + b) | ((a | b) & kUnreachable);
            }
            else
            {
                // valueは有限なので、left[v]が無限大でもuint64_tに収まる。
                sum = value + left[v];
            }
            row[v] = std::min(row[v], sum);
        }
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    template <bool Merge>
    [[gnu::target("avx2")]]
    static void update_avx2(Cost *row, const Cost *left, const Cost *right, Cost value, std::size_t n)
    {
        update<Merge>(row, left, right, value, n);
    }
#endif

    template <bool Merge>
    void apply(Cost *row, const Cost *left, const Cost *right, Cost value = 0) const
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if (use_avx2_)
        {
            update_avx2<Merge>(row, left, right, value, fixed_.size());
            return;
        }
#endif
        update<Merge>(row, left, right, value, fixed_.size());
    }

    // 構築時に距離表を用意しなかった場合も、始点が多ければ1回の照会で共有できる。
    bool use_distances(std::size_t runs) const
    {
        const auto width = static_cast<std::uint64_t>(fixed_.size());
        return width <= runs * subsets_ && width * width / 8 <= arcs_.size() / 2;
    }

    std::vector<Cost> build_distances() const
    {
        const auto n = fixed_.size();
        std::vector<Cost> distances(n * n, kUnreachable);
        for (std::size_t v = 0; v < n; ++v)
        {
            auto *row = distances.data() + v * n;
            row[v] = 0;
            for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
            {
                const auto [to, weight] = arcs_[i];
                row[to] = std::min(row[to], weight);
            }
        }
        for (std::size_t k = 0; k < n; ++k)
        {
            const auto *via = distances.data() + k * n;
            for (std::size_t v = 0; v < n; ++v)
            {
                auto *row = distances.data() + v * n;
                const Cost distance = row[k];
                if (distance != kUnreachable)
                {
                    apply<false>(row, via, nullptr, distance);
                }
            }
        }
        return distances;
    }

    bool connected(int v) const
    {
        return fixed_component_ == -1 || fixed_component_ == component_[v];
    }

    static Answer decode(Cost cost)
    {
        if (cost == kUnreachable)
        {
            throw std::overflow_error("SteinerTreeExtension: minimum cost does not fit int64_t");
        }
        return static_cast<std::int64_t>(cost);
    }

    // 変更された頂点の出辺だけを再検査する。各周で同じ頂点を2回は処理しない。
    bool relax_rounds(Cost *row, Workspace &workspace) const
    {
        auto &queue = workspace.queue;
        auto &next_queue = workspace.next;
        auto &pending = workspace.pending;
        pending.resize(fixed_.size());
        for (int v = 0; v < size(); ++v)
        {
            pending[v] = row[v] != kUnreachable;
            if (pending[v])
            {
                queue.push_back(v);
            }
        }
        constexpr int kPassLimit = 6;
        for (int pass = 0; pass < kPassLimit; ++pass)
        {
            next_queue.clear();
            for (int v : queue)
            {
                pending[v] = 0;
                const Cost distance = row[v];
                for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
                {
                    const auto [to, weight] = arcs_[i];
                    const Cost candidate = distance + weight;
                    if (candidate < row[to])
                    {
                        row[to] = candidate;
                        if (!pending[to])
                        {
                            pending[to] = 1;
                            next_queue.push_back(to);
                        }
                    }
                }
            }
            if (next_queue.empty())
            {
                return true;
            }
            queue.swap(next_queue);
            // 番号の大きい頂点から小さい頂点へ伸びるパスも一度に進みやすくする。
            std::reverse(queue.begin(), queue.end());
        }
        return false;
    }

    void propagate(Cost *row, Workspace &workspace, int source = -1) const
    {
        if (!workspace.distances.empty())
        {
            const auto n = fixed_.size();
            if (source != -1)
            {
                std::copy_n(workspace.distances.data() + source * n, n, row);
                return;
            }
            // 全点間距離を使えば、すべての始点から一度ずつ緩和するだけでよい。
            const auto upper = *std::max_element(row, row + n);
            for (std::size_t v = 0; v < n; ++v)
            {
                const Cost distance = row[v];
                if (distance < upper)
                {
                    const auto *from = workspace.distances.data() + v * n;
                    apply<false>(row, from, nullptr, distance);
                }
            }
            return;
        }
        auto &queue = workspace.queue;
        queue.clear();
        if (source != -1)
        {
            queue.push_back(source);
        }
        else if (relax_rounds(row, workspace))
        {
            return;
        }

        // 出辺を調べた後で費用が下がった頂点を始点にして、残りをDijkstra法で処理する。
        auto &heap = workspace.heap;
        constexpr std::greater<std::pair<Cost, int>> greater{};
        for (int v : queue)
        {
            heap.emplace_back(row[v], v);
        }
        std::make_heap(heap.begin(), heap.end(), greater);
        while (!heap.empty())
        {
            std::pop_heap(heap.begin(), heap.end(), greater);
            const auto [distance, v] = heap.back();
            heap.pop_back();
            if (distance != row[v])
            {
                continue;
            }
            for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
            {
                const auto [to, weight] = arcs_[i];
                const Cost next = distance + weight;
                if (next < row[to])
                {
                    row[to] = next;
                    heap.emplace_back(next, to);
                    std::push_heap(heap.begin(), heap.end(), greater);
                }
            }
        }
    }

    // 分割ではrootを含む側と含まない側を区別する。前者の固定端点は0個でもよい。
    void extend(int root, std::vector<Cost> &work, Workspace &workspace) const
    {
        const auto n = fixed_.size();
        std::fill(work.begin(), work.end(), kUnreachable);
        work[root] = 0;
        propagate(work.data(), workspace, root);
        for (Mask mask = 1; mask < subsets_; ++mask)
        {
            auto *row = work.data() + mask * n;
            for (Mask part = mask; part != 0; part = (part - 1) & mask)
            {
                apply<true>(row, work.data() + (mask ^ part) * n, base_.data() + part * n);
            }
            propagate(row, workspace);
        }
    }

public:
    SteinerTreeExtension(int n, std::span<const SteinerTreeEdge> edges, std::span<const int> terminals)
    {
        if (n < 0)
        {
            throw std::length_error("SteinerTreeExtension: negative vertex count");
        }
        fixed_.resize(n);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        use_avx2_ = n >= 16 ? static_cast<bool>(__builtin_cpu_supports("avx2")) : false;
#endif
        std::vector<int> distinct;
        for (int v : terminals)
        {
            check_vertex(v);
            if (!fixed_[v])
            {
                fixed_[v] = 1;
                distinct.push_back(v);
            }
        }
        if (distinct.size() >= std::numeric_limits<Mask>::digits)
        {
            throw std::length_error("SteinerTreeExtension: too many terminals for a mask");
        }
        subsets_ = Mask{1} << distinct.size();
        if (fixed_.size() > base_.max_size() / subsets_)
        {
            throw std::length_error("SteinerTreeExtension: subset table is too large");
        }

        build_graph(edges);
        for (int v : distinct)
        {
            if (!connected(v))
            {
                fixed_component_ = -2;
                return;
            }
            fixed_component_ = component_[v];
        }

        // 密なグラフで、部分集合の表がn行以上あるときだけ距離表も用意する。
        if (use_distances(1))
        {
            distances_ = build_distances();
        }

        base_.assign(subsets_ * fixed_.size(), kUnreachable);
        std::fill_n(base_.begin(), n, Cost{0});
        Workspace workspace;
        workspace.distances = distances_;
        for (Mask mask = 1; mask < subsets_; ++mask)
        {
            auto *row = base_.data() + mask * n;
            if (std::has_single_bit(mask))
            {
                const int source = distinct[std::countr_zero(mask)];
                row[source] = 0;
                propagate(row, workspace, source);
                continue;
            }
            // 最下位ビットを片側に固定し、空でない2組への分割を一度ずつ試す。
            const Mask rest = mask & (mask - 1);
            for (Mask part = rest; part != 0; part = (part - 1) & rest)
            {
                apply<true>(row, base_.data() + (mask ^ part) * n, base_.data() + part * n);
            }
            propagate(row, workspace);
        }
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(fixed_.size());
    }

    [[nodiscard]] std::optional<std::int64_t> cost(int v) const
    {
        check_vertex(v);
        if (!connected(v))
        {
            return std::nullopt;
        }
        return decode(base_[(subsets_ - 1) * fixed_.size() + v]);
    }

    [[nodiscard]] std::vector<std::optional<std::int64_t>> costs() const
    {
        std::vector<Answer> result;
        result.reserve(fixed_.size());
        for (int v = 0; v < size(); ++v)
        {
            result.push_back(cost(v));
        }
        return result;
    }

    // 両側に現れる頂点を除けば、片側だけの頂点数で始点数の大小が分かる。
    [[nodiscard]] std::vector<std::optional<std::int64_t>> pair_costs(
        std::span<const std::pair<int, int>> pairs) const
    {
        const auto q = pairs.size();
        if (q == 0)
        {
            return {};
        }
        std::vector<Answer> result(q);
        std::vector<unsigned char> sides(fixed_.size());
        for (const auto &[u, v] : pairs)
        {
            check_vertex(u);
            check_vertex(v);
            sides[u] |= 1;
            sides[v] |= 2;
        }
        const bool reverse = std::count(sides.begin(), sides.end(), 1) > std::count(sides.begin(), sides.end(), 2);
        std::vector<std::size_t> head(fixed_.size(), q), next(q);
        std::vector<int> roots;
        for (std::size_t i = 0; i < q; ++i)
        {
            auto [u, v] = pairs[i];
            if (!connected(u) || component_[u] != component_[v])
            {
                continue;
            }
            if (u == v || fixed_[u] || fixed_[v])
            {
                result[i] = cost(fixed_[u] ? v : u);
                continue;
            }
            if (reverse)
            {
                std::swap(u, v);
            }
            if (head[v] != q)
            {
                std::swap(u, v);
            }
            if (head[u] == q)
            {
                roots.push_back(u);
            }
            next[i] = head[u];
            head[u] = i;
        }
        if (!roots.empty())
        {
            std::vector<Cost> local;
            if (distances_.empty() && use_distances(roots.size()))
            {
                local = build_distances();
            }
            Workspace workspace;
            workspace.distances = local.empty() ? distances_ : local;
            std::vector<Cost> work(base_.size());
            for (int u : roots)
            {
                extend(u, work, workspace);
                const auto *row = work.data() + (subsets_ - 1) * fixed_.size();
                for (auto i = head[u]; i != q; i = next[i])
                {
                    const auto [a, b] = pairs[i];
                    result[i] = decode(row[a == u ? b : a]);
                }
            }
        }
        return result;
    }
};
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
