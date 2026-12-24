// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Range_Edge_Graph.cpp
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

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <tuple>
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
