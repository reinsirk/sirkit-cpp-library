#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: f0f608eca66a6c56ba2b3b2b06a324d634faa457b2404ac31719636508bb831b
// Verify: https://atcoder.jp/contests/abc395/tasks/abc395_g
// Submission: https://atcoder.jp/contests/abc395/submissions/81752624

// Library: Graph/Steiner_Tree_Extension.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（部分集合DP）: https://doi.org/10.1002/net.3230010302
// 参考（端点の追加）: https://atcoder.jp/contests/abc364/editorial/10547
//                    https://atcoder.jp/contests/abc395/editorial/12307
// 参考（木の鎖と共通祖先）: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Graph/Near_Tree_Distances.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/steiner_tree_extension.md
//
// API一覧
// SteinerTreeEdge{from,to,weight}: 端点は[0,n)。非負のint64_t重みを持つ無向辺。自己辺・多重辺可。
// SteinerTreeExtension(n,edges,terminals): 固定した端点と追加の頂点を結ぶ木の最小費用を前計算する。
//   n頂点、m辺、固定端点は入力T個、重複を除きk個。入力配列は構築後に破棄できる。
//   F=3^k*n+2^k*(n+m)*log(n+m+1) として O(1+T+F)時間、O(1+2^k*n+m)領域。
//   森でk>=1なら構築はO(n+T)時間、O(n)領域。端点数と表のサイズの上限は共通。
// size(): 頂点数。O(1)。cost(v): 頂点vを追加した最小費用。O(1)。
// costs(): 各頂点を1個ずつ追加した最小費用を頂点番号順に返す。O(n+1)時間・領域。
// pair_costs(pairs): 各組の2頂点を追加した最小費用を入力順に返す。q組をr個の始点にまとめて処理。
//   O(1+n+q+r*F)時間、O(1+2^k*n+m+q)追加領域。端点は重複可。
//   森でk>=1ならO(1+q)時間、O(1+q)追加領域。
// 費用はoptional<int64_t>。結べないときはnullopt、要求した解が上限を超えるとoverflow_error。
// SIRKIT_DISABLE_SIMDを定義するとAVX2向けの処理とCPU判定を除外できる。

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

    struct TreeLabel
    {
        unsigned value, levels;
    };

    struct Workspace
    {
        std::span<const Cost> distances;
        std::vector<Cost> original;
        std::vector<std::uint64_t> pending;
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
    std::vector<TreeLabel> labels_;
    std::vector<Cost> above_; // 鎖の先頭の親までの費用。添字はラベルから1を引いた値。
    std::vector<int> position_;
    Cost lightest_ = kUnreachable;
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

    void fill_arcs(std::span<const SteinerTreeEdge> edges)
    {
        // 隣接辺の格納区間の右端を求め、後ろから埋めると左端が残る。
        std::partial_sum(offsets_.begin(), offsets_.end(), offsets_.begin());
        arcs_.resize(offsets_.back());
        for (const auto &[a, b, weight] : edges)
        {
            const int u = position(a), v = position(b);
            arcs_[--offsets_[u]] = {v, static_cast<Cost>(weight)};
            arcs_[--offsets_[v]] = {u, static_cast<Cost>(weight)};
        }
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
            lightest_ = std::min(lightest_, static_cast<Cost>(weight));
            ++offsets_[u];
            ++offsets_[v];
        }
        fill_arcs(edges);
    }

    // 調査済みの頂点とスタック上の頂点で全頂点を覆えば、残る辺は調べなくてよい。
    void complete_component(int root, std::vector<int> &stack, std::size_t visited = 0)
    {
        while (!stack.empty() && visited + stack.size() != fixed_.size())
        {
            ++visited;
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

    // 連結成分を調べる。固定端点があれば最初の1点の成分だけでよい。
    // その成分が木の場合と、端点が複数の成分に分かれる場合は、ここで答えが決まる。
    bool prepare_components(std::span<const int> terminals)
    {
        component_.assign(fixed_.size(), -1);
        std::vector<int> stack;
        if (terminals.empty())
        {
            for (int v = 0; v < size(); ++v)
            {
                if (component_[v] == -1)
                {
                    component_[v] = v;
                    stack.push_back(v);
                    complete_component(v, stack);
                }
            }
            return false;
        }

        // 木をたどる間はcomponent_に親を保存する。自己辺を無視し、多重辺では最も軽いものを選ぶ。
        const int root = terminals.front();
        fixed_component_ = root;
        component_[root] = root;
        std::vector<Cost> weight(fixed_.size());
        std::vector<int> order;
        stack.push_back(root);
        bool tree = true;
        while (tree && !stack.empty())
        {
            const int v = stack.back();
            stack.pop_back();
            order.push_back(v);
            for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
            {
                const auto [to, cost] = arcs_[i];
                if (to == v || to == component_[v])
                {
                    continue;
                }
                if (component_[to] == -1)
                {
                    component_[to] = v;
                    weight[to] = cost;
                    stack.push_back(to);
                }
                else if (component_[to] == v)
                {
                    weight[to] = std::min(weight[to], cost);
                }
                else
                {
                    tree = false;
                    order.pop_back();
                    stack.push_back(v);
                    break;
                }
            }
        }
        if (!tree)
        {
            // 閉路が見つかったら、訪問済みの頂点を同じ成分にまとめて探索を続ける。
            for (int v : order)
            {
                component_[v] = root;
            }
            for (int v : stack)
            {
                component_[v] = root;
            }
            complete_component(root, stack, order.size());
        }
        for (int v : terminals)
        {
            if (component_[v] == -1)
            {
                fixed_component_ = -2;
                return true;
            }
        }
        if (tree)
        {
            build_tree(order, weight);
        }
        return tree;
    }

    void build_tree(std::span<const int> order, std::span<Cost> weight)
    {
        std::vector<Arc>().swap(arcs_);
        std::vector<std::size_t>().swap(offsets_);
        const int root = order.front();
        // どの解でも使う辺を先に数え、以後は重みを0とする。
        Cost total = 0;
        std::vector<unsigned> subtree(fixed_.size(), 1);
        for (auto j = order.size(); j > 1; --j)
        {
            const int v = order[j - 1];
            const int p = component_[v];
            subtree[p] += subtree[v];
            if (fixed_[v])
            {
                total = std::min(kUnreachable, total + weight[v]);
                weight[v] = 0;
                fixed_[p] = 1;
            }
        }

        // Schieber-Vishkin法。部分木の行きがけ順の番号のうち、末尾の0が最も多いものを選ぶ。
        subsets_ = 1;
        base_.resize(fixed_.size());
        base_[root] = total;
        labels_.resize(fixed_.size());
        above_.resize(order.size());
        for (unsigned i = 0; i < order.size(); ++i)
        {
            const int v = order[i];
            const int p = component_[v];
            component_[v] = root;
            base_[v] = std::min(kUnreachable, base_[p] + weight[v]);
            const unsigned end = i + subtree[v];
            const unsigned high = std::bit_floor(i ^ end);
            const unsigned value = end & (0U - high);
            labels_[v] = {value, labels_[p].levels | (value & (0U - value))};
            if (value != labels_[p].value)
            {
                above_[value - 1] = base_[p];
            }
        }
    }

    // 両方の道が通る最も深い鎖で、共通部分の費用を求める。
    Cost tree_cost(int u, int v) const
    {
        if (base_[u] == kUnreachable || base_[v] == kUnreachable)
        {
            return kUnreachable;
        }
        const auto a = labels_[u], b = labels_[v];
        if (a.value == b.value)
        {
            return std::max(base_[u], base_[v]);
        }
        const unsigned fork = std::bit_floor(a.value ^ b.value);
        const unsigned levels = a.levels & b.levels & (0U - fork);
        const unsigned level = levels & (0U - levels);
        const auto entry = [&](int x)
        {
            const auto [value, path] = labels_[x];
            const unsigned next = std::bit_floor(path & (level - 1));
            return next ? above_[((value & (0U - next)) | next) - 1] : base_[x];
        };
        return std::min(kUnreachable, base_[u] + base_[v] - std::min(entry(u), entry(v)));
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
        const auto rows = runs * subsets_;
        if (width <= rows)
        {
            return width * width / 8 <= arcs_.size() / 2;
        }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        // 行数が少ないときは、辺が多く距離表をAVX2で作れる場合に限る。
        return use_avx2_ && 2 * width <= 5 * rows && 3 * width * width / 8 <= arcs_.size() / 2;
#else
        return false;
#endif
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
        // どの頂点間も最軽辺の重みの2倍以下なら、辺を2本以上使う道では改善しない。
        const auto settled = [two_edges = 2 * lightest_](Cost distance)
        {
            return distance <= two_edges;
        };
        for (std::size_t k = 0; k < n; ++k)
        {
            if (std::has_single_bit(k + 1) && std::all_of(distances.begin(), distances.end(), settled))
            {
                break;
            }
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

    [[noreturn]] static void throw_overflow()
    {
        throw std::overflow_error("SteinerTreeExtension: minimum cost does not fit int64_t");
    }

    static Answer decode(Cost cost)
    {
        if (cost == kUnreachable)
        {
            throw_overflow();
        }
        return static_cast<std::int64_t>(cost);
    }

    void dijkstra(Cost *row, Workspace &workspace, std::vector<int> *order = nullptr) const
    {
        auto &heap = workspace.heap;
        constexpr auto greater = [](const auto &left, const auto &right)
        {
            return left.first > right.first;
        };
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
            if (order)
            {
                order->push_back(v);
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

    int position(int v) const
    {
        return position_.empty() ? v : position_[v];
    }

    // 固定端点までの距離順に並べると、端点から離れる向きに一度で緩和が進みやすい。
    // 1点からの距離を使ったときは、端点が1個の行も確定する。
    bool prepare_order(std::span<const SteinerTreeEdge> edges, std::vector<int> &terminals, Workspace &workspace)
    {
        std::uint64_t span_sum = 0;
        for (const auto &edge : edges)
        {
            const int u = edge.from, v = edge.to;
            span_sum += std::bit_width(static_cast<unsigned>(std::max(u, v) - std::min(u, v)));
        }
        // 辺の両端の番号の差が平均2ビット以内なら、元の順序でも長い道をたどりやすい。
        const bool local = span_sum <= 2 * edges.size();
        if (local && terminals.size() <= 3)
        {
            return false;
        }
        const bool single_source = terminals.size() <= 4 || local;
        std::vector<int> order;
        order.reserve(fixed_.size());
        // 空集合の行を距離の一時保存に使う。
        auto *distance = base_.data();
        if (single_source)
        {
            const auto degree = [&](int v)
            {
                return offsets_[v + 1] - offsets_[v];
            };
            // 近傍が一部の頂点に集中している場合に備え、次数の小さい端点を選ぶ。
            std::iter_swap(terminals.begin(), std::ranges::min_element(terminals, {}, degree));
        }
        for (int v : terminals)
        {
            distance[v] = 0;
            workspace.heap.emplace_back(0, v);
            if (single_source)
            {
                break;
            }
        }
        dijkstra(distance, workspace, &order);
        position_.resize(fixed_.size());
        for (int v = 0; v < size(); ++v)
        {
            if (distance[v] == kUnreachable)
            {
                order.push_back(v);
            }
        }
        for (int v = 0; v < size(); ++v)
        {
            position_[order[v]] = v;
        }
        std::vector<std::size_t> counts(offsets_.size());
        for (int v = 0; v < size(); ++v)
        {
            counts[position_[v]] = offsets_[v + 1] - offsets_[v];
        }
        counts.swap(offsets_);
        fill_arcs(edges);
        if (single_source)
        {
            for (int i = 0; i < size(); ++i)
            {
                base_[fixed_.size() + i] = distance[order[i]];
            }
        }
        for (int &v : terminals)
        {
            v = position_[v];
        }
        return single_source;
    }

    // 最初は全頂点を調べ、以後は費用が下がった頂点だけを順方向と逆方向で交互に調べる。
    void relax_sparse(Cost *row, Workspace &workspace) const
    {
        constexpr int kPassLimit = 8;
        constexpr int kWidth = std::numeric_limits<std::uint64_t>::digits;
        auto &pending = workspace.pending;
        pending.assign((fixed_.size() + kWidth - 1) / kWidth, 0);
        bool again = false;
        const auto visit = [&](int v, bool first)
        {
            const Cost distance = row[v];
            if (distance == kUnreachable)
            {
                return;
            }
            for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
            {
                const auto [to, weight] = arcs_[i];
                const Cost next = distance + weight;
                if (next < row[to])
                {
                    row[to] = next;
                    if (!first || to < v)
                    {
                        pending[to / kWidth] |= (std::uint64_t{1} << (to % kWidth));
                        again = true;
                    }
                }
            }
        };
        for (int v = 0; v < size(); ++v)
        {
            visit(v, true);
        }
        const auto scan = [&]<bool Ascending>()
        {
            const int n = static_cast<int>(pending.size());
            for (int step = 0; step < n; ++step)
            {
                const int i = Ascending ? step : n - 1 - step;
                auto bits = pending[i];
                while (bits)
                {
                    const int bit = Ascending ? std::countr_zero(bits) : kWidth - 1 - std::countl_zero(bits);
                    const auto mask = std::uint64_t{1} << bit;
                    pending[i] ^= mask;
                    visit(i * kWidth + bit, false);
                    // 現在位置より先で更新された頂点は、同じ周に処理できる。
                    const auto below = mask - 1;
                    bits = pending[i] & (Ascending ? ~(below | mask) : below);
                }
            }
        };
        for (int pass = 0; pass < kPassLimit && again; ++pass)
        {
            again = false;
            if (pass % 2)
            {
                scan.template operator()<true>();
            }
            else
            {
                scan.template operator()<false>();
            }
        }
        if (!again)
        {
            return;
        }
        // 再検査が残る場合は、該当する頂点だけを始点にして最短路を確定させる。
        for (int v = 0; v < size(); ++v)
        {
            if ((pending[v / kWidth] >> (v % kWidth)) & 1U)
            {
                workspace.heap.emplace_back(row[v], v);
            }
        }
        dijkstra(row, workspace);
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
            // 別の頂点に移るには少なくとも最軽辺の重みが必要。
            const auto highest = *std::max_element(row, row + n);
            const auto upper = highest - std::min(highest, lightest_);
            // 先に調べた始点で費用が下がった頂点は、三角不等式により緩和を省ける。
            workspace.original.assign(row, row + n);
            for (std::size_t v = 0; v < n; ++v)
            {
                const Cost distance = row[v];
                if (distance < upper && distance == workspace.original[v])
                {
                    const auto *from = workspace.distances.data() + v * n;
                    apply<false>(row, from, nullptr, distance);
                }
            }
            return;
        }
        if (source != -1)
        {
            workspace.heap.emplace_back(0, source);
            dijkstra(row, workspace);
        }
        else
        {
            relax_sparse(row, workspace);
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

    // 既存の始点を再利用し、左右を合わせた出現回数に偏りがあれば分類をやり直す。
    std::vector<Answer> grouped_costs(std::span<const std::pair<int, int>> pairs, bool reverse,
                                      std::size_t max_roots) const
    {
        const auto q = pairs.size(), n = fixed_.size();
        std::vector<Answer> result(q);
        const bool cache = q / n >= max_roots; // 全始点の最終行を合計q要素以内で保持。
        std::vector<std::size_t> head(n);
        std::vector<std::size_t> next; // 保存した行の添字、または同じ始点を使う次の組の番号。qは該当なし。
        std::vector<int> roots;
        const auto group = [&](const auto &prefer_second, std::size_t limit)
        {
            roots.clear();
            std::fill(head.begin(), head.end(), q);
            for (std::size_t i = 0; i < q; ++i)
            {
                auto [u, v] = pairs[i];
                if (!connected(u) || component_[u] != component_[v])
                {
                    continue;
                }
                if (u == v || fixed_[u] || fixed_[v])
                {
                    result[i] = decode(base_[fixed_[u] ? v : u]);
                    continue;
                }
                if (prefer_second(u, v))
                {
                    std::swap(u, v);
                }
                if (head[v] != q)
                {
                    std::swap(u, v);
                }
                if (head[u] == q)
                {
                    if (roots.size() == limit)
                    {
                        return false;
                    }
                    if (next.empty())
                    {
                        next.assign(q, q);
                    }
                    if (cache)
                    {
                        head[u] = roots.size() * n;
                    }
                    roots.push_back(u);
                }
                if (cache)
                {
                    next[i] = head[u] + position(v);
                }
                else
                {
                    next[i] = head[u];
                    head[u] = i;
                }
            }
            return true;
        };
        const auto same_side = [reverse](int, int)
        {
            return reverse;
        };
        group(same_side, n);
        if (roots.size() > 1 && q / (roots.size() * subsets_) <= fixed_.size())
        {
            std::vector<std::size_t> degree(fixed_.size());
            for (const auto &[u, v] : pairs)
            {
                ++degree[u];
                ++degree[v];
            }
            const auto initial = roots.size();
            if (*std::max_element(degree.begin(), degree.end()) > 4 * (q / initial))
            {
                const auto more_frequent = [&](int u, int v)
                {
                    return degree[u] < degree[v];
                };
                if (!group(more_frequent, initial))
                {
                    group(same_side, n);
                }
            }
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
            std::vector<Cost> rows(cache ? roots.size() * n : 0);
            for (int u : roots)
            {
                extend(position(u), work, workspace);
                const auto *row = work.data() + (subsets_ - 1) * fixed_.size();
                if (cache)
                {
                    std::copy_n(row, n, rows.data() + head[u]);
                    continue;
                }
                for (auto i = head[u]; i != q; i = next[i])
                {
                    const auto [a, b] = pairs[i];
                    result[i] = decode(row[position(a == u ? b : a)]);
                }
            }
            if (cache)
            {
                for (std::size_t i = 0; i < q; ++i)
                {
                    if (next[i] != q)
                    {
                        result[i] = decode(rows[next[i]]);
                    }
                }
            }
        }
        return result;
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
        if (prepare_components(distinct))
        {
            return;
        }
        // 重みがすべて0なら、同じ成分の頂点はいくつ追加しても費用は0。
        if (std::all_of(edges.begin(), edges.end(), [](const SteinerTreeEdge &e)
                        {
                            return e.weight == 0;
                        }))
        {
            std::fill(fixed_.begin(), fixed_.end(), 1);
            subsets_ = 1;
            base_.resize(n);
            return;
        }

        Workspace workspace;
        base_.assign(subsets_ * fixed_.size(), kUnreachable);
        bool first_ready = false;
        if (use_distances(1))
        {
            distances_ = build_distances();
            workspace.distances = distances_;
        }
        else if (subsets_ >= 4 && n >= 96 && edges.size() <= subsets_ * fixed_.size())
        {
            first_ready = prepare_order(edges, distinct, workspace);
        }
        for (Mask mask = first_ready ? 2 : 1; mask < subsets_; ++mask)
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

        // 2点追加の計算で使わない空集合の行へ、1点追加の答えを元の頂点番号順に置く。
        if (subsets_ == 1)
        {
            std::fill(base_.begin(), base_.end(), Cost{0});
        }
        else
        {
            const auto *last = base_.data() + (subsets_ - 1) * fixed_.size();
            for (int v = 0; v < size(); ++v)
            {
                base_[v] = last[position(v)];
            }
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
        return decode(base_[v]);
    }

    [[nodiscard]] std::vector<std::optional<std::int64_t>> costs() const
    {
        std::vector<Answer> result(fixed_.size());
        for (int v = 0; v < size(); ++v)
        {
            if (connected(v))
            {
                result[v] = decode(base_[v]);
            }
        }
        return result;
    }

    // 頂点の種類が少ない側を始点にする。同数なら左側から選ぶ。
    [[nodiscard]] std::vector<std::optional<std::int64_t>> pair_costs(
        std::span<const std::pair<int, int>> pairs) const
    {
        const auto q = pairs.size();
        if (q == 0)
        {
            return {};
        }
        if (fixed_component_ == -2 || !labels_.empty())
        {
            std::vector<Answer> result(q);
            bool overflow = false; // すべての頂点番号を検査してから上限超過を報告する。
            for (std::size_t i = 0; i < q; ++i)
            {
                const auto [u, v] = pairs[i];
                check_vertex(u);
                check_vertex(v);
                if (connected(u) && connected(v))
                {
                    const auto value = tree_cost(u, v);
                    if (value == kUnreachable)
                    {
                        overflow = true;
                    }
                    else
                    {
                        result[i] = static_cast<std::int64_t>(value);
                    }
                }
            }
            if (overflow)
            {
                throw_overflow();
            }
            return result;
        }
        std::vector<unsigned char> sides(fixed_.size());
        for (const auto &[u, v] : pairs)
        {
            check_vertex(u);
            check_vertex(v);
            sides[u] |= 1;
            sides[v] |= 2;
        }
        std::size_t first = 0, second = 0;
        for (auto side : sides)
        {
            first += side & 1U;
            second += side >> 1;
        }
        const bool reverse = first > second;
        const auto n = fixed_.size();
        if (q / n >= 4 && std::min(first, second) == 1)
        {
            const auto root = reverse ? pairs.front().second : pairs.front().first;
            const unsigned other = reverse ? 1 : 2;
            std::vector<std::pair<int, int>> unique; // もう一方の頂点ごとに1組だけ残す。
            unique.reserve(std::max(first, second));
            std::vector<int> index(n);
            for (int v = 0; v < size(); ++v)
            {
                if ((sides[v] & other) != 0)
                {
                    index[v] = static_cast<int>(unique.size());
                    unique.emplace_back(root, v);
                }
            }
            const auto answers = grouped_costs(unique, false, 1);
            std::vector<Answer> result(q);
            for (std::size_t i = 0; i < q; ++i)
            {
                result[i] = answers[index[reverse ? pairs[i].first : pairs[i].second]];
            }
            return result;
        }
        return grouped_costs(pairs, reverse, std::min(first, second));
    }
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


#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

int main()
{
    int n{}, k{};
    verify_in >> n >> k;
    std::vector<sirkit::SteinerTreeEdge> edges;
    for (int u = 0; u < n; ++u)
    {
        for (int v = 0; v < n; ++v)
        {
            std::int64_t weight{};
            verify_in >> weight;
            if (u < v)
            {
                edges.push_back({u, v, weight});
            }
        }
    }
    int q{};
    verify_in >> q;
    std::vector<std::pair<int, int>> pairs(q);
    for (auto &[u, v] : pairs)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    std::vector<int> fixed(k);
    std::iota(fixed.begin(), fixed.end(), 0);
    const sirkit::SteinerTreeExtension extension(n, edges, fixed);
    for (const auto cost : extension.pair_costs(pairs))
    {
        verify_out << cost.value() << '\n';
    }
}
