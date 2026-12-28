// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Min_Cost_Flow.cpp
// 参考（最小費用流の分類）: https://ei1333.github.io/library/graph/flow/primal-dual.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/min_cost_flow.md
//
// API一覧
// MinCostFlow<Capacity=std::int64_t,Cost=std::int64_t>(n=0): n頂点。整数型、Costは符号付き、各型64bit以下。
// add_edge(u,v,capacity,cost): 有向辺追加、size_tのIDを返す。自己辺・多重辺・負費用可。償却O(1)。
// 容量は非負、辺費用は[-Cost::max,Cost::max]。逆費用を作れないCost::minは常にoverflow_error。
// flow(s,t,limit=max): 追加流量と追加費用のpair。s==t/limit==0は{0,0}。残余を更新して継続可能。
// slope(s,t,limit=max): {0,0}からの追加流量・費用の折れ線。限界費用が同じ区間は統合する。
// 初期化は残余グラフに負費用辺がないか、有向閉路がなければO(n+m)。一般にO(n(m+1))。
// 探索を行うとき、始点から到達できない負閉路もdomain_errorで拒否。ただし先に費用範囲を越えればoverflow_error。
// 増流はポテンシャル付きDijkstraと換算費用0の経路の一括処理。A回の増流でO(nm+(A+1)(n+m)log(n+m+1))、領域O(n+m)。再帰なし。
// 全残余辺のポテンシャルを保ち、同じ始点・終点への追加呼び出しを許す。流量保存の保証は利用側の責任。
// 換算費用・距離候補・ポテンシャル・限界費用・追加費用の各段階はCostに収まること。範囲外はSKIPでもoverflow_error。
// get_edge(id)/edges(): Edge{from,to,capacity,flow,cost}のコピー/一覧。O(1)/O(m)。
// change_edge(id,capacity,flow)/change_cost(id,cost): 元辺の状態/費用を変更しポテンシャルを無効化。O(1)。
// reset_flow(): 全元辺の流量を0へ戻す。O(m)。min_cut(s): 残余で到達可能なbool配列。O(n+m)。
// size()/edge_count(): 頂点数/元辺数。O(1)。reserve_edges(m): 元辺の位置表を予約。
// reset(n=0)/swap(other): 空のn頂点へ/O(1)交換。コピーは残余を独立所有、ムーブ元は空。
// 例外時にも完了した増流は残る場合があるが、途中の増流を片方向だけ更新しない。
// SKIP_RUNTIME_CHECKSは端点・負容量等の入力検査だけを除く。負閉路・費用範囲判定は維持する。
// SIRKIT_FORCE_STANDARD_ARITHMETIC: 128bit整数拡張・算術組込み関数を除き、標準C++23の演算を使う。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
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

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
