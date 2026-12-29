#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 0442e1814f553be487ef1ec76d856253bad4c1af1e056762e3c0c32894348cc6
// Verify: https://atcoder.jp/contests/abc414/tasks/abc414_g
// Submission: https://atcoder.jp/contests/abc414/submissions/81752602

// Library: Graph/Range_Edge_Graph.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（セグメント木での区間辺の圧縮）: https://atcoder.jp/contests/abc414/editorial/13415
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_edge_graph.md
//
// API一覧
// RangeEdgeGraph(n): 頂点0..n-1の有向グラフを作る。層0の出発・到着費用はすべて0。時間・領域はO(n+1)。
// add_layer(departure,arrival): 頂点ごとの出発・到着費用を持つ層を追加し、層番号を返す。償却O(n+1)。
// add_range_edge(l,r,L,R,w,layer=0): [l,r)のuから[L,R)のvへ w+departure[u]+arrival[v] の辺を追加。
// どちらかが空なら辺を追加しない。補助頂点の追加は高々2個。償却O(1+log(n+1))。
// add_edge(u,v,w): 元の頂点間の有向辺を1本追加。償却O(1)。重みの型はstd::int64_t。
// size()/vertex_count(): 元の頂点数/補助頂点込みの頂点数。edges(): (始点,終点,重み)の辺列へのconst参照。各O(1)。
// graph(): WGraph形式に変換して返す。拡張後の頂点数Vと辺数Eに対しO(V+E)時間・領域。
// shortest_distances(start): 元の頂点startから各元頂点までの最短距離。到達できない頂点は-1。
// 拡張後に負の辺があればdomain_error、最短距離がint64_tに収まらなければoverflow_error。
// 64ビット整数でO(V+E)時間・追加領域。空でないグラフで使う。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_GRAPH_TYPES_DEFINED
#define SIRKIT_GRAPH_TYPES_DEFINED
struct Edge
{
    int to;
    std::int64_t w;
    Edge(int destination, std::int64_t weight) : to(destination), w(weight) {}
};
using WGraph = std::vector<std::vector<Edge>>;
#endif

#ifndef SIRKIT_RANGE_EDGE_GRAPH_DEFINED
#define SIRKIT_RANGE_EDGE_GRAPH_DEFINED

namespace detail
{
inline void check_range_edge_vertex_count(int current, std::size_t extra)
{
    if (extra > static_cast<std::size_t>(std::numeric_limits<int>::max() - current))
    {
        throw std::length_error("RangeEdgeGraph: too many vertices");
    }
}

inline std::size_t range_edge_capacity(std::size_t size, std::size_t count, std::size_t limit)
{
    const auto available = limit - size;
    if (count > available)
    {
        throw std::length_error("RangeEdgeGraph: too many edges");
    }
    return size + std::min(available, std::max(size, count));
}
}

class RangeEdgeGraph
{
public:
    using WeightedEdge = std::tuple<int, int, std::int64_t>;

    explicit RangeEdgeGraph(int n) : n_(n), vertex_count_(n)
    {
        if (n < 0)
        {
            throw std::length_error("RangeEdgeGraph: negative vertex count");
        }
        append_layer<false>({}, {});
    }

    [[nodiscard]] int size() const noexcept
    {
        return n_;
    }

    [[nodiscard]] int vertex_count() const noexcept
    {
        return vertex_count_;
    }

    [[nodiscard]] const std::vector<WeightedEdge> &edges() const noexcept
    {
        return edges_;
    }

    std::size_t add_layer(std::span<const std::int64_t> departure, std::span<const std::int64_t> arrival)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (departure.size() != static_cast<std::size_t>(n_) || arrival.size() != static_cast<std::size_t>(n_))
        {
            throw std::invalid_argument("RangeEdgeGraph: cost layer size");
        }
#endif
        return append_layer<true>(departure, arrival);
    }

    void add_edge(int u, int v, std::int64_t w)
    {
#ifndef SKIP_RUNTIME_CHECKS
        require_vertex(u);
        require_vertex(v);
#endif
        edges_.emplace_back(u, v, w);
    }

    void add_range_edge(int l, int r, int left, int right, std::int64_t w, std::size_t layer = 0)
    {
#ifndef SKIP_RUNTIME_CHECKS
        require_interval(l, r);
        require_interval(left, right);
        if (layer >= layers_.size())
        {
            throw_out_of_range("RangeEdgeGraph: layer index");
        }
#endif
        if (l == r || left == right)
        {
            return;
        }
        connect(l, r, left, right, w, layer);
    }

    [[nodiscard]] std::vector<std::int64_t> shortest_distances(int start) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        require_vertex(start);
#endif
        // 区間をつなぐ前の木には、元の頂点から別の元の頂点へ抜ける道がない。
        // 点と点を直接結んだ辺は木の外に残る。木が連続している先頭部分だけを飛ばす。
        std::size_t skip = 0;
        int vertices = vertex_count_;
        if (n_ > 1)
        {
            const auto block = 4 * static_cast<std::size_t>(n_ - 1);
            for (const auto &layer : layers_)
            {
                if (layer.source.l != layer.source.r || std::get<1>(edges_[skip]) != layer.base)
                {
                    break;
                }
                skip += block;
            }
            if (skip == layers_.size() * block)
            {
                vertices = n_;
            }
        }
        const auto active = std::span(edges_).subspan(skip);
        const auto count = static_cast<std::size_t>(vertices);
        std::vector<Cost> distance(count, kUnreachable);
        distance[start] = 0;
        // 平行辺が多ければ、同じ始点と終点を持つ辺を最小の重みにまとめる。
        if (active.size() / count / 8 >= count)
        {
            dense_distances(active, distance);
        }
        else
        {
            sparse_distances(start, active, distance);
        }
        std::vector<std::int64_t> result(n_);
        for (int i = 0; i < n_; ++i)
        {
            if (distance[i] == kOverflow)
            {
                throw std::overflow_error("RangeEdgeGraph: shortest distance exceeds int64");
            }
            result[i] = distance[i] == kUnreachable ? -1 : static_cast<std::int64_t>(distance[i]);
        }
        return result;
    }

    [[nodiscard]] WGraph graph() const
    {
        if (n_ == 0)
        {
            return {};
        }
        WGraph result(vertex_count_);
        if (vertex_count_ == 1)
        {
            auto &out = result.front();
            out.reserve(edges_.size());
            for (const auto &edge : edges_)
            {
                out.emplace_back(0, std::get<2>(edge));
            }
            return result;
        }
        // 各層の最初の辺は上向きの木の根に入る。先に追加した辺からはこの根を指せない。
        // この終点を目印に、辺列の先頭に何層分の木が続くかを求める。
        const auto edges_per_layer = 4 * static_cast<std::size_t>(n_ - 1);
        std::size_t initial_layers = 1;
        while (initial_layers < layers_.size() &&
               std::get<1>(edges_[initial_layers * edges_per_layer]) == layers_[initial_layers].base)
        {
            ++initial_layers;
        }
        // 各葉の出次数は層ごとに1。上向きの木は根が0、残りが1、下向きの木の内部頂点はすべて2。
        std::vector<unsigned int> degrees;
        degrees.reserve(vertex_count_);
        degrees.resize(n_, static_cast<unsigned int>(initial_layers));
        for (std::size_t i = 0; i < initial_layers; ++i)
        {
            degrees.push_back(0);
            degrees.resize(degrees.size() + n_ - 2, 1);
            degrees.resize(degrees.size() + n_ - 1, 2);
        }
        degrees.resize(vertex_count_);
        // 予約に使う出次数は unsigned int で数え切れる本数まで求め、残りは追加時に領域を広げる。
        const auto first_update = initial_layers * edges_per_layer;
        const auto limit = std::min<std::size_t>(edges_.size(), std::numeric_limits<unsigned int>::max());
        for (std::size_t i = first_update; i < limit; ++i)
        {
            ++degrees[std::get<0>(edges_[i])];
        }
        for (int v = 0; v < vertex_count_; ++v)
        {
            result[v].reserve(degrees[v]);
        }
        for (const auto &[from, to, cost] : edges_)
        {
            result[from].emplace_back(to, cost);
        }
        return result;
    }

private:
    using Cost = std::uint64_t;
    // 上限を超えても到達可能なら、未到達とは別の値で先へ伝える。
    // 2^63 に最大の辺重みを足しても符号なし64ビットに収まる。
    static constexpr Cost kOverflow = Cost{1} << 63;
    static constexpr Cost kUnreachable = std::numeric_limits<Cost>::max();

    static Cost nonnegative(std::int64_t weight)
    {
        if (weight < 0)
        {
            throw std::domain_error("RangeEdgeGraph: negative edge weight");
        }
        return static_cast<Cost>(weight);
    }

    static void dense_distances(std::span<const WeightedEdge> edges, std::vector<Cost> &distance)
    {
        const auto n = distance.size();
        std::vector<Cost> matrix(n * n, kUnreachable);
        for (const auto &[u, v, w] : edges)
        {
            auto &best = matrix[n * u + v];
            best = std::min(best, nonnegative(w));
        }
        std::vector<unsigned char> fixed(n);
        for (;;)
        {
            std::size_t u = 0;
            Cost d = kUnreachable;
            for (std::size_t v = 0; v < n; ++v)
            {
                if (!fixed[v] && distance[v] < d)
                {
                    u = v;
                    d = distance[v];
                }
            }
            if (d == kUnreachable)
            {
                return;
            }
            fixed[u] = 1;
            for (std::size_t v = 0; v < n; ++v)
            {
                const auto weight = matrix[u * n + v];
                if (weight != kUnreachable)
                {
                    distance[v] = std::min({distance[v], kOverflow, d + weight});
                }
            }
        }
    }

    static void sparse_distances(int start, std::span<const WeightedEdge> edges, std::vector<Cost> &distance)
    {
        const int vertices = static_cast<int>(distance.size());
        std::vector<std::size_t> offsets(distance.size() + 1);
        Cost largest = 0;
        for (const auto &[u, v, w] : edges)
        {
            const auto weight = nonnegative(w);
            // 始点の距離は確定済みなので出辺を先に処理する。
            if (u == start)
            {
                if (weight < distance[v])
                {
                    distance[v] = weight;
                }
                continue;
            }
            largest = std::max(largest, weight);
            ++offsets[u];
        }
        // 各行の終端を求め、後ろから書き込むと先頭の位置が残る。
        for (int u = 0; u < vertices; ++u)
        {
            offsets[u + 1] += offsets[u];
        }
        if (offsets.back() == 0)
        {
            return;
        }
        const int bits = std::bit_width(static_cast<unsigned>(vertices - 1));
        if (largest <= (std::numeric_limits<Cost>::max() >> bits))
        {
            shortest_paths<true>(start, distance, edges, offsets, bits);
        }
        else
        {
            shortest_paths<false>(start, distance, edges, offsets, bits);
        }
    }

    // 距離は頂点ごとに1か所で管理し、各バケットには頂点番号だけを入れる。
    class DistanceBuckets
    {
        std::array<std::vector<int>, 65> buckets_;
        Cost base_ = 0;
        Cost occupied_ = 0;
        void push(int v, int level)
        {
            buckets_[level].push_back(v);
            if (level != 0)
            {
                occupied_ |= Cost{1} << (level - 1);
            }
        }

    public:
        void decrease(int v, Cost next, Cost previous)
        {
            const auto level = std::bit_width(next ^ base_);
            if (previous == kUnreachable || std::bit_width(previous ^ base_) != level)
            {
                push(v, level);
            }
        }

        [[nodiscard]] int pop(const std::vector<Cost> &distance)
        {
            while (buckets_[0].empty())
            {
                if (occupied_ == 0)
                {
                    return -1;
                }
                auto &source = buckets_[std::countr_zero(occupied_) + 1];
                occupied_ &= occupied_ - 1;
                // 下のバケットは処理済み。距離が下限以下なら既に確定した頂点の古い記録。
                Cost lowest = kUnreachable;
                for (int v : source)
                {
                    if (distance[v] > base_)
                    {
                        lowest = std::min(lowest, distance[v]);
                    }
                }
                if (lowest != kUnreachable)
                {
                    for (int v : source)
                    {
                        if (distance[v] > base_)
                        {
                            push(v, std::bit_width(distance[v] ^ lowest));
                        }
                    }
                    base_ = lowest;
                }
                source.clear();
            }
            const int u = buckets_[0].back();
            buckets_[0].pop_back();
            return u;
        }
    };

    template <bool Packed>
    static void shortest_paths(int start, std::vector<Cost> &distance, std::span<const WeightedEdge> edges,
                               std::vector<std::size_t> &offsets, int bits)
    {
        struct WideArc
        {
            int to;
            Cost weight;
        };
        // 終点と重みの合計が64ビット以内なら、1辺を1語に収める。
        using Arc = std::conditional_t<Packed, Cost, WideArc>;
        const Cost mask = (Cost{1} << bits) - 1;
        auto arcs = std::make_unique_for_overwrite<Arc[]>(offsets.back());
        for (const auto &[u, v, w] : edges)
        {
            if (u == start)
            {
                continue;
            }
            auto &arc = arcs[--offsets[u]];
            if constexpr (Packed)
            {
                arc = (static_cast<Cost>(w) << bits) | static_cast<Cost>(v);
            }
            else
            {
                arc = {v, static_cast<Cost>(w)};
            }
        }
        DistanceBuckets queue;
        // 後続の辺がない頂点は、距離を更新するだけでよい。
        const auto vertices = static_cast<int>(distance.size());
        for (int v = 0; v < vertices; ++v)
        {
            if (distance[v] != kUnreachable && offsets[v] != offsets[v + 1])
            {
                queue.decrease(v, distance[v], kUnreachable);
            }
        }
        for (int u = queue.pop(distance); u >= 0; u = queue.pop(distance))
        {
            const auto d = distance[u];
            // 同じ始点から出る辺は追加順に調べる。
            for (auto i = offsets[u + 1]; i > offsets[u];)
            {
                const auto &arc = arcs[--i];
                int v;
                Cost weight;
                if constexpr (Packed)
                {
                    v = static_cast<int>(arc & mask);
                    weight = arc >> bits;
                }
                else
                {
                    v = arc.to;
                    weight = arc.weight;
                }
                const auto next = std::min(kOverflow, d + weight);
                if (next < distance[v])
                {
                    if (offsets[v] != offsets[v + 1])
                    {
                        queue.decrease(v, next, distance[v]);
                    }
                    distance[v] = next;
                }
            }
        }
    }

    // 区間の分解で各高さから選ぶ頂点は高々2個。
    static constexpr std::size_t kCoverCapacity = std::numeric_limits<unsigned int>::digits * 2;
    using Cover = std::array<int, kCoverCapacity>;
    struct Endpoint
    {
        int l, r;
        int node;

        bool matches(int left, int right) const
        {
            return l == left && r == right;
        }
    };

    struct Costs
    {
        std::int64_t departure, arrival;
    };

    struct Layer
    {
        int base;
        Endpoint source{}, target{};
        // 木の頂点は1から始まる。添字0には再利用する両区間の最小費用を置く。層0では配列を持たない。
        std::vector<Costs> minimum;
    };

#ifndef SKIP_RUNTIME_CHECKS
    [[noreturn]] static void throw_out_of_range(const char *message)
    {
        throw std::out_of_range(message);
    }

    void require_vertex(int v) const
    {
        if (v < 0 || v >= n_)
        {
            throw_out_of_range("RangeEdgeGraph: vertex index");
        }
    }

    void require_interval(int l, int r) const
    {
        if (l < 0 || r < l || r > n_)
        {
            throw_out_of_range("RangeEdgeGraph: interval");
        }
    }
#endif

    static std::int64_t safe_add(std::int64_t a, std::int64_t b)
    {
        if ((b > 0 && a > std::numeric_limits<std::int64_t>::max() - b) ||
            (b < 0 && a < std::numeric_limits<std::int64_t>::min() - b))
        {
            throw std::overflow_error("RangeEdgeGraph: range edge cost out of range");
        }
        return a + b;
    }

    static std::int64_t add_three(std::int64_t a, std::int64_t b, std::int64_t c)
    {
        // 異符号の2項を先に足せば、中間結果だけがはみ出すことを避けられる。
        if ((a < 0) == (b < 0))
        {
            return safe_add(safe_add(a, c), b);
        }
        return safe_add(safe_add(a, b), c);
    }

    static void check_span(std::int64_t high, std::int64_t low)
    {
        const auto spread = static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low);
        if (spread > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        {
            throw std::overflow_error("RangeEdgeGraph: cost layer span out of range");
        }
    }

    std::vector<Costs> anchors(std::span<const std::int64_t> departure, std::span<const std::int64_t> arrival) const
    {
        std::vector<Costs> result(static_cast<std::size_t>(n_) * 2);
        if (n_ != 0)
        {
            Costs high{departure.front(), arrival.front()};
            for (int i = 0; i < n_; ++i)
            {
                result[n_ + i] = {departure[i], arrival[i]};
                high.departure = std::max(high.departure, departure[i]);
                high.arrival = std::max(high.arrival, arrival[i]);
            }
            for (int i = n_ - 1; i > 0; --i)
            {
                const auto &left = result[2 * i], &right = result[2 * i + 1];
                result[i] = {std::min(left.departure, right.departure), std::min(left.arrival, right.arrival)};
            }
            check_span(high.departure, result[1].departure);
            check_span(high.arrival, result[1].arrival);
        }
        return result;
    }

    int vertex(const Layer &layer, int node, bool upward) const noexcept
    {
        return node >= n_ ? node - n_ : layer.base + node - 1 + (upward ? 0 : n_ - 1);
    }

    void reserve_edges(std::size_t count)
    {
        if (count > edges_.capacity() - edges_.size())
        {
            edges_.reserve(detail::range_edge_capacity(edges_.size(), count, edges_.max_size()));
        }
    }

    template<bool WithCosts>
    std::size_t append_layer(std::span<const std::int64_t> departure, std::span<const std::int64_t> arrival)
    {
        const auto extra = 2 * static_cast<std::size_t>(std::max(n_ - 1, 0));
        detail::check_range_edge_vertex_count(vertex_count_, extra);
        Layer layer{vertex_count_, {}, {}, {}};
        if constexpr (WithCosts)
        {
            layer.minimum = anchors(departure, arrival);
        }
        const auto needed_layers = layers_.size() + 1;
        if (needed_layers > layers_.capacity())
        {
            // Layerは2バイトより大きく、要素数の2倍はsize_tに収まる。
            const auto capacity = std::min(layers_.max_size(), 2 * (needed_layers - 1) + 1);
            layers_.reserve(std::max(needed_layers, capacity));
        }
        // 層と辺列の両方を確保してから書き込みを始める。
        reserve_edges(2 * extra);
        for (int node = 2; node < 2 * n_; ++node)
        {
            const int parent = node / 2;
            Costs step{};
            if constexpr (WithCosts)
            {
                step.departure = layer.minimum[node].departure - layer.minimum[parent].departure;
                step.arrival = layer.minimum[node].arrival - layer.minimum[parent].arrival;
            }
            edges_.emplace_back(vertex(layer, node, true), vertex(layer, parent, true), step.departure);
            edges_.emplace_back(vertex(layer, parent, false), vertex(layer, node, false), step.arrival);
        }
        layers_.push_back(std::move(layer));
        vertex_count_ += static_cast<int>(extra);
        return layers_.size() - 1;
    }

    std::span<const int> cover(int l, int r, Cover &output) const
    {
        if (l == 0 && r == n_)
        {
            output[0] = 1;
            return {output.data(), 1};
        }
        std::size_t count = 0;
        l += n_;
        r += n_;
        do
        {
            // 奇数の端だけを採用する。偶数なら次の書き込みで同じ位置を上書きする。
            output[count] = l;
            count += l & 1;
            output[count] = r - 1;
            count += r & 1;
            l = (l + 1) >> 1;
            r >>= 1;
        } while (l < r);
        return {output.data(), count};
    }

    template<bool Departure>
    static std::int64_t minimum(const std::vector<Costs> &anchors, std::span<const int> interval_nodes)
    {
        auto result = std::numeric_limits<std::int64_t>::max();
        for (const int node : interval_nodes)
        {
            if constexpr (Departure)
            {
                result = std::min(result, anchors[node].departure);
            }
            else
            {
                result = std::min(result, anchors[node].arrival);
            }
        }
        return result;
    }

    void connect(int l, int r, int left, int right, std::int64_t w, std::size_t layer)
    {
        auto &costs = layers_[layer];
        const bool with_costs = layer != 0;
        if (r - l == 1 && right - left == 1)
        {
            if (with_costs)
            {
                w = add_three(w, costs.minimum[n_ + l].departure, costs.minimum[n_ + left].arrival);
            }
            edges_.emplace_back(l, left, w);
            return;
        }
        const bool reuse_from = costs.source.matches(l, r);
        const bool reuse_to = costs.target.matches(left, right);
        Cover from_buffer, to_buffer;
        const auto from = reuse_from ? std::span<const int>{} : cover(l, r, from_buffer);
        const auto to = reuse_to ? std::span<const int>{} : cover(left, right, to_buffer);
        Costs offsets{};
        if (with_costs)
        {
            offsets.departure = reuse_from ? costs.minimum[0].departure : minimum<true>(costs.minimum, from);
            offsets.arrival = reuse_to ? costs.minimum[0].arrival : minimum<false>(costs.minimum, to);
            w = add_three(w, offsets.departure, offsets.arrival);
        }
        // 1頂点で表せる区間は木の頂点に直接つなぐ。再利用するときは分解も省く。
        const bool join = from.size() > 1;
        const bool branch = to.size() > 1;
        const int hubs = join + branch;
        detail::check_range_edge_vertex_count(vertex_count_, hubs);
        const int board = reuse_from ? costs.source.node : (join ? vertex_count_ : vertex(costs, from.front(), true));
        const int arrive = reuse_to ? costs.target.node : (branch ? vertex_count_ + join : vertex(costs, to.front(), false));
        reserve_edges((join ? from.size() : 0) + 1 + (branch ? to.size() : 0));
        if (join)
        {
            for (const int node : from)
            {
                edges_.emplace_back(vertex(costs, node, true), board, with_costs ? costs.minimum[node].departure - offsets.departure : 0);
            }
        }
        // 区間どうしを結ぶ1辺に費用をまとめると、両端の辺は異なる費用の追加でも共有できる。
        edges_.emplace_back(board, arrive, w);
        if (branch)
        {
            for (const int node : to)
            {
                edges_.emplace_back(arrive, vertex(costs, node, false), with_costs ? costs.minimum[node].arrival - offsets.arrival : 0);
            }
        }
        costs.source = {l, r, board};
        costs.target = {left, right, arrive};
        if (with_costs)
        {
            costs.minimum[0] = offsets;
        }
        vertex_count_ += hubs;
    }

    int n_, vertex_count_;
    std::vector<Layer> layers_;
    std::vector<WeightedEdge> edges_;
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
#include <vector>

int main()
{
    int n{}, m{};
    verify_in >> n >> m;
    std::vector<std::int64_t> coordinate(n), negative(n);
    for (int i = 0; i < n; ++i)
    {
        verify_in >> coordinate[i];
        negative[i] = -coordinate[i];
    }
    const auto distance = [&] {
        sirkit::RangeEdgeGraph network(n);
        const auto east = network.add_layer(negative, coordinate);
        const auto west = network.add_layer(coordinate, negative);
        for (int i = 0; i < m; ++i)
        {
            int board_left{}, board_right{}, arrive_left{}, arrive_right{};
            std::int64_t fare{};
            verify_in >> board_left >> board_right >> arrive_left >> arrive_right >> fare;
            const auto direction = board_right < arrive_left ? east : west;
            network.add_range_edge(board_left - 1, board_right, arrive_left - 1, arrive_right, fare, direction);
        }
        return network.shortest_distances(0);
    }();
    for (int v = 1; v < n; ++v)
    {
        if (v > 1)
        {
            verify_out << ' ';
        }
        verify_out << distance[v];
    }
    verify_out << '\n';
}
