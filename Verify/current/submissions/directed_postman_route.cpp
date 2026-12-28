#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 53acf42bcf52e7de6b67b574d2c4fb230d65a62bb4ab08d724a199183d026d06
// Verify: https://atcoder.jp/contests/abc486/tasks/abc486_g
// Submission: https://atcoder.jp/contests/abc486/submissions/81725530

// Library: Graph/Directed_Postman_Route.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（有向グラフの次数補正と終点の自由選択）: https://atcoder.jp/contests/abc486/editorial/29661
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/directed_postman_route.md
//
// API一覧
// DirectedPostmanEdge{from,to,weight}: 0始まりの有向辺。非負のint64_t重み。自己辺・多重辺可。
// minimum_directed_postman_plan(n,edges,start=0,finish=-1): 全辺を1回以上通る最小費用の歩道を求める。
//   finish=-1なら終点自由、始点と同じ値なら閉路。歩道がなければnullopt。
//   DirectedPostmanPlan{cost,finish,traversals} のtraversalsは各入力辺の通過回数。
// minimum_directed_postman_route(n,edges,start=0,finish=-1): 同じ条件で歩道も復元する。
//   DirectedPostmanRoute{cost,vertices,edge_ids} は総費用、頂点列、通った順の入力辺番号列。
//   n>=1。頂点数nと辺数mはそれぞれINT_MAX-2以下。費用計算がint64_tを超えるとoverflow_error。
//   供給点または需要点が一つなら最短路探索1回。一般に増流A回でO((A+1)(n+m)log(n+m+1))時間、O(n+m)領域。復元には歩道長に比例する時間と領域を加える。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MIN_COST_FLOW_CAPACITY_DEFINED
#define SIRKIT_MIN_COST_FLOW_CAPACITY_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline void CheckMinCostFlowIncidentCounts(std::size_t from, std::size_t to, bool loop) {
    constexpr auto maximum = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (from >= maximum || to >= maximum || (loop && from >= maximum - 1))
        throw std::length_error("MinCostFlow: too many incident edges");
}
}
#endif
#ifndef SIRKIT_MIN_COST_FLOW_DEFINED
#define SIRKIT_MIN_COST_FLOW_DEFINED
template<class Capacity = std::int64_t, class Cost = std::int64_t>
class MinCostFlow {
    static_assert(std::is_integral_v<Capacity> && !std::is_same_v<Capacity, bool> && sizeof(Capacity) <= 8,
                  "capacity must be a non-bool integer of at most 64 bits");
    static_assert(std::is_integral_v<Cost> && std::is_signed_v<Cost> && sizeof(Cost) <= 8,
                  "cost must be a signed integer of at most 64 bits");
public:
    struct Edge { int from; int to; Capacity capacity; Capacity flow; Cost cost; };
private:
    struct Arc { int to; int reverse; Capacity residual; Cost cost; };
    using HeapEntry = std::pair<Cost, int>;
    std::vector<std::vector<Arc>> graph_;
    std::vector<std::pair<int, int>> positions_;
    std::vector<Cost> potential_, distance_;
    std::vector<int> previous_vertex_, previous_edge_, settled_;
    std::vector<unsigned char> known_;
    std::vector<HeapEntry> heap_;
    bool potential_valid_ = false;
    static std::size_t checked_size(int n) {
        if (n < 0) throw std::length_error("MinCostFlow: negative vertex count");
        return static_cast<std::size_t>(n);
    }
    [[noreturn]] static void cost_overflow() { throw std::overflow_error("MinCostFlow: cost arithmetic out of range"); }
    static Cost add(Cost a, Cost b) {
#if (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        Cost result;
        if (__builtin_add_overflow(a, b, &result)) cost_overflow();
        return result;
#else
        if ((b > 0 && a > std::numeric_limits<Cost>::max() - b) ||
            (b < 0 && a < std::numeric_limits<Cost>::min() - b)) cost_overflow();
        return static_cast<Cost>(a + b);
#endif
    }
    Cost path_cost(int source, int sink) const {
        // 距離は非負、補正値は非正。最初の和は必ず収まり、引き算では上限だけを調べればよい。
        const Cost adjusted = static_cast<Cost>(distance_[sink] + potential_[sink]);
        if (adjusted > std::numeric_limits<Cost>::max() + potential_[source]) cost_overflow();
        return static_cast<Cost>(adjusted - potential_[source]);
    }
    static Cost add_product(Cost total, Cost unit, Capacity amount) {
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const __int128_t value = static_cast<__int128_t>(total) + static_cast<__int128_t>(unit) * static_cast<__int128_t>(amount);
        if (value < std::numeric_limits<Cost>::min() || value > std::numeric_limits<Cost>::max()) cost_overflow();
        return static_cast<Cost>(value);
#else
        if (unit == 0) return total;
        using U = std::make_unsigned_t<Cost>;
        const U magnitude = unit < 0 ? static_cast<U>(U{0} - static_cast<U>(unit)) : static_cast<U>(unit);
        const U allowance = unit > 0 ? static_cast<U>(static_cast<U>(std::numeric_limits<Cost>::max()) - static_cast<U>(total))
                                     : static_cast<U>(static_cast<U>(total) - static_cast<U>(std::numeric_limits<Cost>::min()));
        const auto count = static_cast<std::uint64_t>(amount);
        if (count > static_cast<std::uint64_t>(allowance) / static_cast<std::uint64_t>(magnitude)) cost_overflow();
        const U product = static_cast<U>(static_cast<std::uint64_t>(magnitude) * count);
        const U bits = unit > 0 ? static_cast<U>(static_cast<U>(total) + product) : static_cast<U>(static_cast<U>(total) - product);
        return static_cast<Cost>(bits);
#endif
    }
    static void representable_reverse(Cost cost) {
        if (cost == std::numeric_limits<Cost>::min()) cost_overflow();
    }
#ifndef SKIP_RUNTIME_CHECKS
    void vertex(int v) const { if (v < 0 || v >= size()) throw std::out_of_range("MinCostFlow: vertex out of range"); }
    void edge_id(std::size_t id) const { if (id >= positions_.size()) throw std::out_of_range("MinCostFlow: edge out of range"); }
    static void nonnegative(Capacity value) {
        if constexpr (std::is_signed_v<Capacity>) if (value < 0) throw std::invalid_argument("MinCostFlow: negative capacity");
    }
#endif
    void finish_potential() {
        // 増加路の記録に使う配列はまだ空いている。まず入次数0の頂点から順に距離を確定する。
        auto& degree = previous_edge_;
        auto& order = previous_vertex_;
        std::fill(degree.begin(), degree.end(), 0);
        for (const auto& outgoing : graph_)
            for (const auto& edge : outgoing)
                if (edge.residual != 0) ++degree[edge.to];
        int count = 0;
        for (int u = 0; u < size(); ++u)
            if (degree[u] == 0) order[count++] = u;
        for (int i = 0; i < count; ++i) {
            const int u = order[i];
            for (const auto& edge : graph_[u]) if (edge.residual != 0) {
                potential_[edge.to] = std::min(potential_[edge.to], add(potential_[u], edge.cost));
                if (--degree[edge.to] == 0) order[count++] = edge.to;
            }
        }
        if (count == size()) return;

        // 閉路とその先だけが残る。各回の走査後に距離が下がった頂点だけを次回もう一度調べる。
        const int remaining = size() - count;
        count = 0;
        for (int u = 0; u < size(); ++u) {
            known_[u] = degree[u] != 0;
            if (known_[u]) order[count++] = u;
        }
        for (int pass = 0;; ++pass) {
            int pending = 0;
            for (int i = 0; i < count; ++i) {
                const int u = order[i];
                known_[u] = 0;
                for (const auto& edge : graph_[u]) if (edge.residual != 0) {
                    const Cost next = add(potential_[u], edge.cost);
                    if (next >= potential_[edge.to]) continue;
                    potential_[edge.to] = next;
                    if (!known_[edge.to]) {
                        known_[edge.to] = 1;
                        previous_edge_[pending++] = edge.to;
                    }
                }
            }
            if (pending == 0) return;
            if (pass == remaining - 1) throw std::domain_error("MinCostFlow: negative residual cycle");
            order.swap(previous_edge_);
            count = pending;
        }
    }
    void initialize_potential() {
        std::fill(potential_.begin(), potential_.end(), Cost{});
        // 頂点番号順の1回の走査で補正が終われば、入次数を数えずに済む。
        for (int u = 0; u < size(); ++u) {
            for (const auto& edge : graph_[u]) if (edge.residual != 0) {
                const Cost next = add(potential_[u], edge.cost);
                if (next < potential_[edge.to]) {
                    potential_[edge.to] = next;
                    if (edge.to <= u) {
                        finish_potential();
                        return;
                    }
                }
            }
        }
    }
    void queue(Cost distance, int vertex) {
        heap_.emplace_back(distance, vertex); std::push_heap(heap_.begin(), heap_.end(), std::greater<HeapEntry>{});
    }
    bool shortest_path(int source, int sink) {
        std::fill(known_.begin(), known_.end(), 0); settled_.clear(); heap_.clear();
        // 換算費用0の辺で距離が縮めば、到達先の距離もその場で確定する。
        // settled_ の未処理の末尾を、同じ距離の頂点を取り出すキューに使う。
        known_[source] = 1; distance_[source] = 0; settled_.push_back(source);
        std::size_t head = 0;
        for (;;) {
            if (head == settled_.size()) {
                // 終点までの暫定距離以上の候補では経路を改善できない。
                if (known_[sink] && (heap_.empty() || heap_.front().first >= distance_[sink])) return true;
                if (heap_.empty()) return false;
                std::pop_heap(heap_.begin(), heap_.end(), std::greater<HeapEntry>{});
                const auto [key, next] = heap_.back(); heap_.pop_back();
                if (key != distance_[next]) continue;
                settled_.push_back(next);
            }
            const int v = settled_[head++];
            const Cost distance = distance_[v];
            const auto& outgoing = graph_[v];
            const auto degree = outgoing.size();
            const Cost from_potential = potential_[v];
            for (std::size_t i = 0; i < degree; ++i) {
                const auto& edge = outgoing[i]; if (edge.residual == 0) continue;
                // p は常に非正で、残余辺の換算費用は非負。従って 0 <= c+p(v)-p(w) <= U::max。
                using U = std::make_unsigned_t<decltype(+Cost{})>;
                const U raw = static_cast<U>(edge.cost) + static_cast<U>(from_potential)
                            - static_cast<U>(potential_[edge.to]);
                if (raw > static_cast<U>(std::numeric_limits<Cost>::max())) cost_overflow();
                const Cost reduced = static_cast<Cost>(raw);
                const Cost next = add(distance, reduced);
                if (!known_[edge.to] || next < distance_[edge.to]) {
                    known_[edge.to] = 1; distance_[edge.to] = next;
                    previous_vertex_[edge.to] = v; previous_edge_[edge.to] = static_cast<int>(i);
                    // 最後の辺で、ほかに候補がなければ正の換算費用でも確定できる。
                    if (reduced == 0 || (i + 1 == degree && head == settled_.size() && heap_.empty() &&
                                         (!known_[sink] || next < distance_[sink]))) {
                        if (edge.to == sink) return true;
                        settled_.push_back(edge.to);
                    } else if (!known_[sink] || next < distance_[sink]) queue(next, edge.to);
                }
            }
        }
    }
    // 非正のポテンシャルと非負の換算費用から、符号なし型で等しければ換算費用はちょうど0。
    bool tight(int u, const Arc& edge) const {
        using U = std::make_unsigned_t<decltype(+Cost{})>;
        return static_cast<U>(edge.cost) + static_cast<U>(potential_[u]) == static_cast<U>(potential_[edge.to]);
    }
    template<class Progress>
    std::size_t send_tight_paths(int source, int sink, Capacity limit, Cost unit,
                                 Capacity& result, Cost& total, Progress& progress) {
        // 同じ費用で流せる経路だけを幅優先で層に分ける。直前の最短路探索の配列を再利用する。
        auto& level = previous_vertex_;
        auto& cursor = previous_edge_;
        auto& path = settled_;
        std::fill(known_.begin(), known_.end(), 0);
        known_[source] = 1;
        cursor[source] = 0;
        path.clear();
        path.push_back(source);
        level[source] = 0;
        for (std::size_t head = 0; head < path.size() && !known_[sink]; ++head) {
            const int u = path[head];
            for (const auto& edge : graph_[u]) {
                if (edge.residual == 0 || known_[edge.to] || !tight(u, edge)) continue;
                known_[edge.to] = 1;
                cursor[edge.to] = 0;
                level[edge.to] = level[u] + 1;
                if (edge.to == sink) break;
                path.push_back(edge.to);
            }
        }
        if (!known_[sink]) return 0;
        // 層が一つ増える辺だけを非再帰でたどる。増流の逆辺は層を戻るので、走査済みの辺は再調査しない。
        path.resize(1);
        std::size_t extra = 0;
        while (!path.empty()) {
            const int u = path.back();
            const auto& row = graph_[u];
            int& i = cursor[u];
            for (; i < static_cast<int>(row.size()); ++i) {
                const auto& edge = row[i];
                if (edge.residual != 0 && known_[edge.to] && level[edge.to] == level[u] + 1 && tight(u, edge)) break;
            }
            if (i == static_cast<int>(row.size())) {
                level[u] = -1;
                path.pop_back();
                continue;
            }
            if (row[i].to != sink) {
                path.push_back(row[i].to);
                continue;
            }
            Capacity amount = limit - result;
            for (int v : path) amount = std::min(amount, graph_[v][cursor[v]].residual);
            const Cost next_total = add_product(total, unit, amount);
            for (int v : path) {
                auto& edge = graph_[v][cursor[v]];
                edge.residual -= amount;
                graph_[edge.to][edge.reverse].residual += amount;
            }
            result += amount;
            total = next_total;
            progress(result, total, unit);
            ++extra;
            if (result == limit) break;
            path.resize(1);
        }
        return extra;
    }
    template<class Progress>
    std::pair<Capacity, Cost> run(int source, int sink, Capacity limit, Progress&& progress) {
#ifndef SKIP_RUNTIME_CHECKS
        vertex(source); vertex(sink); nonnegative(limit);
#endif
        if (source == sink || limit == 0) return {0, 0};
        settled_.reserve(graph_.size());
        if (!potential_valid_) {
            initialize_potential();
            potential_valid_ = true;
        }
        Capacity result = 0; Cost total = 0;
        std::size_t streak = 0, threshold = 2;
        while (result != limit && shortest_path(source, sink)) {
            Capacity amount = limit - result;
            for (int v = sink; v != source; v = previous_vertex_[v])
                amount = std::min(amount, graph_[previous_vertex_[v]][previous_edge_[v]].residual);
            const Cost unit = path_cost(source, sink);
            const Cost next_total = add_product(total, unit, amount);
            potential_valid_ = false;
            // 確定頂点間ではDijkstraの三角不等式、未確定側への辺では距離の確定順により
            // 換算費用が非負に保たれる。増加路の新しい逆辺は換算費用0。
            if (distance_[sink] != 0) {
                for (int v : settled_) {
                    const auto delta = static_cast<Cost>(distance_[v] - distance_[sink]);
                    potential_[v] = add(potential_[v], delta);
                }
            }
            potential_valid_ = true;
            for (int v = sink; v != source; v = previous_vertex_[v]) {
                auto& edge = graph_[previous_vertex_[v]][previous_edge_[v]];
                edge.residual -= amount; graph_[edge.to][edge.reverse].residual += amount;
            }
            result += amount; total = next_total; progress(result, total, unit);
            // 同じ単価が続く場合に限り、換算費用0の経路をまとめて流す。
            // 追加できた経路が少なければ、次の試行までの間隔を倍にする。
            if (distance_[sink] != 0) streak = 0;
            else if (++streak == threshold && result != limit) {
                const auto extra = send_tight_paths(source, sink, limit, unit, result, total, progress);
                threshold = extra < 4 ? std::min<std::size_t>(64, 2 * threshold) : 2;
                streak = 0;
            }
        }
        return {result, total};
    }
public:
    explicit MinCostFlow(int n = 0) : graph_(checked_size(n)), potential_(graph_.size()), distance_(graph_.size()),
        previous_vertex_(graph_.size()), previous_edge_(graph_.size()), known_(graph_.size()) {}
    MinCostFlow(const MinCostFlow&) = default;
    MinCostFlow(MinCostFlow&& other) noexcept { swap(other); }
    MinCostFlow& operator=(MinCostFlow other) noexcept { swap(other); return *this; }
    void swap(MinCostFlow& other) noexcept {
        graph_.swap(other.graph_); positions_.swap(other.positions_); potential_.swap(other.potential_); distance_.swap(other.distance_);
        previous_vertex_.swap(other.previous_vertex_); previous_edge_.swap(other.previous_edge_); settled_.swap(other.settled_);
        known_.swap(other.known_); heap_.swap(other.heap_); std::swap(potential_valid_, other.potential_valid_);
    }
    void reset(int n = 0) { MinCostFlow replacement(n); swap(replacement); }
    int size() const noexcept { return static_cast<int>(graph_.size()); }
    std::size_t edge_count() const noexcept { return positions_.size(); }
    void reserve_edges(std::size_t count) { positions_.reserve(count); }
    std::size_t add_edge(int from, int to, Capacity capacity, Cost cost) {
#ifndef SKIP_RUNTIME_CHECKS
        vertex(from); vertex(to); nonnegative(capacity);
#endif
        representable_reverse(cost);
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckMinCostFlowIncidentCounts(
            graph_[from].size(), graph_[to].size(), from == to);
        const int forward = static_cast<int>(graph_[from].size()), reverse = static_cast<int>(graph_[to].size()) + static_cast<int>(from == to);
        graph_[from].push_back({to, reverse, capacity, cost});
        try { graph_[to].push_back({from, forward, 0, static_cast<Cost>(-cost)}); }
        catch (...) { graph_[from].pop_back(); throw; }
        try { positions_.emplace_back(from, forward); }
        catch (...) { graph_[to].pop_back(); graph_[from].pop_back(); throw; }
        potential_valid_ = false; return positions_.size() - 1;
    }
    Edge get_edge(std::size_t id) const {
#ifndef SKIP_RUNTIME_CHECKS
        edge_id(id);
#endif
        const auto [from, position] = positions_[id]; const auto& edge = graph_[from][position];
        const Capacity sent = graph_[edge.to][edge.reverse].residual;
        return {from, edge.to, static_cast<Capacity>(edge.residual + sent), sent, edge.cost};
    }
    std::vector<Edge> edges() const {
        std::vector<Edge> result; result.reserve(positions_.size());
        for (std::size_t id = 0; id < positions_.size(); ++id) result.push_back(get_edge(id));
        return result;
    }
    void change_edge(std::size_t id, Capacity capacity, Capacity sent) {
#ifndef SKIP_RUNTIME_CHECKS
        edge_id(id); nonnegative(capacity); nonnegative(sent);
        if (sent > capacity) throw std::invalid_argument("MinCostFlow: flow exceeds capacity");
#endif
        const auto [from, position] = positions_[id]; auto& edge = graph_[from][position];
        edge.residual = capacity - sent; graph_[edge.to][edge.reverse].residual = sent; potential_valid_ = false;
    }
    void change_cost(std::size_t id, Cost cost) {
#ifndef SKIP_RUNTIME_CHECKS
        edge_id(id);
#endif
        representable_reverse(cost);
        const auto [from, position] = positions_[id]; auto& edge = graph_[from][position];
        edge.cost = cost; graph_[edge.to][edge.reverse].cost = static_cast<Cost>(-cost); potential_valid_ = false;
    }
    void reset_flow() noexcept {
        for (const auto [from, position] : positions_) {
            auto& edge = graph_[from][position]; auto& reverse = graph_[edge.to][edge.reverse];
            edge.residual += reverse.residual; reverse.residual = 0;
        }
        potential_valid_ = false;
    }
    std::pair<Capacity, Cost> flow(int source, int sink, Capacity limit = std::numeric_limits<Capacity>::max()) {
        return run(source, sink, limit, [](Capacity, Cost, Cost) {});
    }
    std::vector<std::pair<Capacity, Cost>> slope(int source, int sink, Capacity limit = std::numeric_limits<Capacity>::max()) {
        std::vector<std::pair<Capacity, Cost>> result{{0, 0}};
        bool previous = false; Cost last = 0;
        run(source, sink, limit, [&](Capacity flow, Cost cost, Cost unit) {
            if (previous && last == unit) result.back() = {flow, cost}; else result.emplace_back(flow, cost);
            previous = true; last = unit;
        });
        return result;
    }
    std::vector<bool> min_cut(int source) const {
#ifndef SKIP_RUNTIME_CHECKS
        vertex(source);
#endif
        std::vector<bool> reached(graph_.size()); std::vector<int> queue;
        queue.reserve(graph_.size()); queue.push_back(source); reached[source] = true;
        for (std::size_t i = 0; i < queue.size(); ++i) for (const auto& edge : graph_[queue[i]])
            if (edge.residual != 0 && !reached[edge.to]) { reached[edge.to] = true; queue.push_back(edge.to); }
        return reached;
    }
};
#endif

#ifndef SIRKIT_DIRECTED_POSTMAN_ROUTE_DEFINED
#define SIRKIT_DIRECTED_POSTMAN_ROUTE_DEFINED

struct DirectedPostmanEdge
{
    int from, to;
    std::int64_t weight;
};

struct DirectedPostmanPlan
{
    std::int64_t cost;
    int finish;
    std::vector<int> traversals;
};

struct DirectedPostmanRoute
{
    std::int64_t cost;
    std::vector<int> vertices, edge_ids;
};

namespace detail
{
inline void check_directed_postman_size(int n, std::size_t m)
{
    constexpr int limit = std::numeric_limits<int>::max() - 2;
    if (n < 1)
    {
        throw std::invalid_argument("directed postman: no starting vertex");
    }
    if (n > limit || m > static_cast<std::size_t>(limit))
    {
        throw std::length_error("directed postman: graph too large");
    }
}

inline std::int64_t add_directed_postman_cost(std::int64_t cost, std::int64_t extra)
{
    if (extra > std::numeric_limits<std::int64_t>::max() - cost)
    {
        throw std::overflow_error("directed postman: cost overflow");
    }
    return cost + extra;
}

struct DirectedPostmanGraph
{
    std::vector<int> head, next;

    // 供給点か需要点が一つなら、全ての追加分が同じ頂点から出るか、そこへ向かう。
    // 需要点が一つのときは逆向きに探索し、元の辺 ID はそのまま使う。
    bool route_via_hub(std::span<const DirectedPostmanEdge> edges, int hub, bool reverse,
                     std::vector<int> &balance, int &finish, std::vector<int> &counts, std::int64_t &cost) const
    {
        std::vector<int> incoming, prev;
        if (reverse)
        {
            incoming.assign(head.size(), -1);
            prev.resize(edges.size());
            for (int i = 0; i < static_cast<int>(edges.size()); ++i)
            {
                prev[i] = std::exchange(incoming[edges[i].to], i);
            }
        }
        const auto &first = reverse ? incoming : head;
        const auto &link = reverse ? prev : next;
        using Distance = std::uint64_t;
        using Entry = std::pair<Distance, int>;
        // 最短距離は全辺の重みの合計以下。そこに1辺を足しても符号なし64ビットに収まる。
        std::vector<Distance> distance(head.size(), std::numeric_limits<Distance>::max());
        std::vector<int> parent(head.size()), order;
        std::vector<Entry> heap{{0, hub}};
        distance[hub] = 0;
        while (!heap.empty())
        {
            std::pop_heap(heap.begin(), heap.end(), std::greater<Entry>{});
            const auto [d, u] = heap.back();
            heap.pop_back();
            if (d != distance[u])
            {
                continue;
            }
            order.push_back(u);
            for (int i = first[u]; i != -1; i = link[i])
            {
                const auto &e = edges[i];
                const int v = reverse ? e.from : e.to;
                const Distance candidate = d + static_cast<Distance>(e.weight);
                if (candidate < distance[v])
                {
                    distance[v] = candidate;
                    parent[v] = i;
                    heap.emplace_back(candidate, v);
                    std::push_heap(heap.begin(), heap.end(), std::greater<Entry>{});
                }
            }
        }
        if (finish == -1)
        {
            // 一番遠い供給点の1単位を余らせる。到達不能の供給点があればそちらを優先する。
            for (int v = 0; v < static_cast<int>(head.size()); ++v)
            {
                if (balance[v] > 0 && (finish == -1 || distance[v] > distance[finish]))
                {
                    finish = v;
                }
            }
            --balance[finish];
        }
        // 距離が等しい辺でも親は子より先に確定する。逆順にたどれば部分木の量を一度で集計できる。
        while (order.size() > 1)
        {
            const int v = order.back();
            order.pop_back();
            const int i = parent[v];
            const int amount = reverse ? balance[v] : -balance[v];
            const auto &e = edges[i];
            balance[reverse ? e.to : e.from] += balance[v];
            counts[i] += amount;
            if (amount > 0)
            {
                if (e.weight > (std::numeric_limits<std::int64_t>::max() - cost) / amount)
                {
                    throw std::overflow_error("directed postman: cost overflow");
                }
                cost += e.weight * amount;
            }
        }
        return balance[hub] == 0;
    }

    [[nodiscard]] std::optional<DirectedPostmanPlan> solve(int n, std::span<const DirectedPostmanEdge> edges,
                                                           int start, int finish, bool restore)
    {
        check_directed_postman_size(n, edges.size());
#ifndef SKIP_RUNTIME_CHECKS
        const auto check = [n](int v)
        {
            if (v < 0 || v >= n)
            {
                throw std::out_of_range("directed postman: vertex out of range");
            }
        };
        check(start);
        if (finish != -1)
        {
            check(finish);
        }
#endif
        head.assign(n, -1);
        next.resize(edges.size());
        std::vector<int> balance(n);
        std::int64_t cost = 0;
        for (int i = 0; i < static_cast<int>(edges.size()); ++i)
        {
            const auto [u, v, weight] = edges[i];
#ifndef SKIP_RUNTIME_CHECKS
            check(u);
            check(v);
            if (weight < 0)
            {
                throw std::invalid_argument("directed postman: negative weight");
            }
#endif
            cost = add_directed_postman_cost(cost, weight);
            next[i] = std::exchange(head[u], i);
            --balance[u];
            ++balance[v];
        }

        ++balance[start];
        if (finish != -1)
        {
            --balance[finish];
        }
        int supply_vertex = -1, demand_vertex = -1, demand = 0;
        for (int v = 0; v < n; ++v)
        {
            if (balance[v] > 0)
            {
                supply_vertex = supply_vertex == -1 ? v : -2;
            }
            if (balance[v] < 0)
            {
                demand_vertex = demand_vertex == -1 ? v : -2;
                demand -= balance[v];
            }
        }

        // 元の各辺を1回ずつ通れば次数が合う。復元時は歩道の長さで連結性も判定できる。
        if (restore && demand == 0)
        {
            return DirectedPostmanPlan{cost, finish == -1 ? supply_vertex : finish, {}};
        }

        // 入出次数が一致する別成分は、流量だけを調べても検出できない。
        std::vector<unsigned char> reached(n);
        std::vector<int> work;
        work.reserve(std::min(static_cast<std::size_t>(n), edges.size() + 1));
        std::size_t seen = 0;
        work.push_back(start);
        reached[start] = 1;
        for (std::size_t j = 0; j != work.size(); ++j)
        {
            const int u = work[j];
            for (int i = head[u]; i != -1; i = next[i])
            {
                ++seen;
                const int v = edges[i].to;
                if (!reached[v])
                {
                    reached[v] = 1;
                    work.push_back(v);
                }
            }
        }
        if (seen != edges.size() || (finish != -1 && !reached[finish]))
        {
            return std::nullopt;
        }

        // 追加する辺の「出る本数 - 入る本数」を balance に合わせる。
        // 終点自由なら供給が1だけ余る。余った頂点を実際の終点にする。
        std::vector<int> counts(edges.size(), 1);
        if (demand != 0 && (supply_vertex >= 0 || demand_vertex >= 0))
        {
            const bool reverse = supply_vertex < 0;
            const int hub = reverse ? demand_vertex : supply_vertex;
            if (!route_via_hub(edges, hub, reverse, balance, finish, counts, cost))
            {
                return std::nullopt;
            }
        }
        else if (demand != 0)
        {
            MinCostFlow<int> flow(n + 2);
            const int source = n, sink = n + 1;
            flow.reserve_edges(edges.size() + static_cast<std::size_t>(n));
            for (int v = 0; v < n; ++v)
            {
                if (balance[v] > 0)
                {
                    flow.add_edge(source, v, balance[v], 0);
                }
                if (balance[v] < 0)
                {
                    flow.add_edge(v, sink, -balance[v], 0);
                }
            }
            std::size_t id = flow.edge_count();
            for (const auto &[u, v, weight] : edges)
            {
                if (u != v)
                {
                    flow.add_edge(u, v, demand, weight);
                }
            }
            const auto [sent, extra] = flow.flow(source, sink, demand);
            if (sent != demand)
            {
                return std::nullopt;
            }
            cost = add_directed_postman_cost(cost, extra);
            for (std::size_t i = 0; i < edges.size(); ++i)
            {
                const auto &e = edges[i];
                if (e.from != e.to)
                {
                    const int copies = flow.get_edge(id++).flow;
                    counts[i] += copies;
                    balance[e.from] -= copies;
                    balance[e.to] += copies;
                }
            }
        }
        if (finish == -1)
        {
            finish = static_cast<int>(std::find(balance.begin(), balance.end(), 1) - balance.begin());
        }
        return DirectedPostmanPlan{cost, finish, std::move(counts)};
    }
};

inline std::size_t directed_postman_length(std::span<const int> counts, std::size_t limit)
{
    std::size_t length = 0;
    for (int count : counts)
    {
        if (static_cast<std::size_t>(count) > limit - length)
        {
            throw std::length_error("directed postman: route too long");
        }
        length += static_cast<std::size_t>(count);
    }
    return length;
}
} // namespace detail

[[nodiscard]] inline std::optional<DirectedPostmanPlan>
minimum_directed_postman_plan(int n, std::span<const DirectedPostmanEdge> edges, int start = 0, int finish = -1)
{
    return detail::DirectedPostmanGraph{}.solve(n, edges, start, finish, false);
}

[[nodiscard]] inline std::optional<DirectedPostmanRoute>
minimum_directed_postman_route(int n, std::span<const DirectedPostmanEdge> edges, int start = 0, int finish = -1)
{
    detail::DirectedPostmanGraph graph;
    auto plan = graph.solve(n, edges, start, finish, true);
    if (!plan)
    {
        return std::nullopt;
    }
    DirectedPostmanRoute result{plan->cost, {}, {}};
    const bool once = plan->traversals.empty(); // 復元時は空の回数列で全辺1回を表す。
    const auto length = once ? edges.size()
                             : detail::directed_postman_length(plan->traversals, result.vertices.max_size() - 1);
    result.vertices.resize(length + 1);
    result.edge_ids.resize(length);
    std::size_t top = 0, end = length; // Hierholzer法。左端は探索スタック、右端は確定した歩道。
    result.vertices[0] = start;
    for (;;)
    {
        int &id = graph.head[result.vertices[top]];
        if (id != -1)
        {
            result.edge_ids[top] = id;
            result.vertices[++top] = edges[id].to;
            if (once || --plan->traversals[id] == 0)
            {
                id = graph.next[id];
            }
        }
        else
        {
            if (top == 0)
            {
                if (end != 0)
                {
                    return std::nullopt;
                }
                return result;
            }
            result.vertices[end] = result.vertices[top];
            result.edge_ids[--end] = result.edge_ids[--top];
        }
    }
}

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

#include <vector>

int main()
{
    int tests{};
    verify_in >> tests;
    while (tests-- > 0)
    {
        int n{};
        verify_in >> n;
        std::vector<sirkit::DirectedPostmanEdge> edges;
        edges.reserve(2 * n);
        for (int u = 0; u < n; ++u)
        {
            int a{}, b{};
            verify_in >> a >> b;
            edges.push_back({u, a - 1, 1});
            edges.push_back({u, b - 1, 1});
        }
        const auto plan = sirkit::minimum_directed_postman_plan(n, edges);
        verify_out << (plan ? plan->cost : -1) << '\n';
    }
}
