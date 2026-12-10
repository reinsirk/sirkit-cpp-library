#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 8ea2811c122e96cd1799540f75b9e96f70a431018a27c684595e30b36a5d8fd9
// Verify: https://judge.yosupo.jp/problem/bipartitematching
// Submission: https://judge.yosupo.jp/submission/422828

// Library: Graph/Max_Flow.cpp
// SPDX-License-Identifier: CC0-1.0
// 数学的参考（push-relabel）: https://doi.org/10.1145/48014.61051
// 参考（最大流の理論・ACLのAPI）: https://atcoder.github.io/ac-library/production/document_ja/maxflow.html
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/max_flow.md
//
// API一覧
// MaxFlowGraph<Cap=std::int64_t>()/MaxFlowGraph(n): 空/n頂点の有向グラフ。Capはbool以外の整数型。O(1)/O(n)。
// ACLと同じ呼び出し形式。自己辺・多重辺・逆向きの元辺を追加できる。
// add_edge(from,to,cap): 非負容量の元辺を追加し、追加順のint番号を返す。償却O(1)。
// edgeは{int from,to;Cap cap,flow;}。get_edge(int id)/edges(): 元辺のコピー/追加順の一覧。O(1)/O(m)。
// flow(s,t)/flow(s,t,flow_limit): 型の最大値/非負の指定上限まで追加で流し、追加量を返す。O(n+n²m)、作業領域O(n)。
// 同じ始点・終点で継続可能。総量がCap上限を越す場合は分けて呼び、累積値を十分広い型で保持する。
// min_cut(s): 残余グラフでsから到達可能な頂点のbool配列。O(n+m)時間・O(n)領域。最後まで流した後は最小カット。
// get_edge/edges/min_cutはACL形式の非const版に加えて、constオブジェクトからも同名で呼べる。
// change_edge(int id,new_cap,new_flow): 指定辺を0<=new_flow<=new_capへ変更。O(1)。流量保存は利用側で保証する。
// 追加機能: size()/edge_count()は頂点数int/元辺数size_tをO(1)で返す。reserve_edges(m)は位置表を予約。
// コピー構築/代入: 残余を独立所有しO(n+m)。移動構築はO(1)、移動元は空。代入は自身への参照を返す。
// reset(n=0): O(n+旧領域の破棄)で空のn頂点へ戻す。swap(other)はO(1)。代入にも旧領域の破棄費用が加わる。
// ACLのs!=tという制約外では、s==tを追加仕様として0にする。flow_limit==0も0。
// 反復Dinic法から必要に応じてpush-relabelへ切り替える。上限1は経路1本をBFSで探し、O(n+m)。
// 深い経路も再帰しない。入力検査はSKIP_RUNTIME_CHECKSで除くが、内部添字上限は維持。
// get/changeのidは[0,edge_count())。辺数はINT_MAX以下。継続flowで異なる端点を使う場合も流量保存が前提。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MAX_FLOW_CAPACITY_DEFINED
#define SIRKIT_MAX_FLOW_CAPACITY_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline void CheckMaxFlowAppendCapacity(std::size_t edges, std::size_t from_degree,
                                       std::size_t to_degree, bool loop) {
    constexpr auto maximum = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (edges >= maximum) throw std::length_error("MaxFlowGraph: too many edges");
    if (from_degree >= maximum || to_degree >= maximum || (loop && from_degree >= maximum - 1))
        throw std::length_error("MaxFlowGraph: too many incident edges");
}

constexpr bool MaxFlowCanUsePreflow(std::size_t vertices) noexcept {
    return vertices < static_cast<std::size_t>(std::numeric_limits<int>::max());
}
}
#endif
#ifndef SIRKIT_MAX_FLOW_DEFINED
#define SIRKIT_MAX_FLOW_DEFINED

template<class Cap = std::int64_t>
class MaxFlowGraph {
    static_assert(std::is_integral_v<Cap> && !std::is_same_v<Cap, bool>, "capacity must be a non-bool integer");
public:
    struct edge { int from; int to; Cap cap; Cap flow; };
private:
    struct Arc { int to; int reverse; Cap residual; };
    struct Frame { int vertex; Cap limit; Cap sent; };
    std::vector<std::vector<Arc>> graph_;
    std::vector<std::pair<int, int>> positions_;
    std::vector<int> level_, next_, queue_;
    std::vector<Frame> frames_;
    static std::size_t checked_size(int n) {
        if (n < 0) throw std::length_error("MaxFlowGraph: negative vertex count");
        return static_cast<std::size_t>(n);
    }
#ifndef SKIP_RUNTIME_CHECKS
    void vertex(int v) const {
        if (v < 0 || v >= size()) throw std::out_of_range("MaxFlowGraph: vertex out of range");
    }
    void edge_id(int id) const {
        if (id < 0 || static_cast<std::size_t>(id) >= positions_.size()) throw std::out_of_range("MaxFlowGraph: edge out of range");
    }
    static void nonnegative(Cap value) {
        if constexpr (std::is_signed_v<Cap>) if (value < 0) throw std::invalid_argument("MaxFlowGraph: negative capacity");
    }
#endif
    bool levels(int source, int sink) {
        std::fill(level_.begin(), level_.end(), -1);
        int front = 0, end = 0; queue_[end++] = source; level_[source] = 0;
        while (front != end) {
            const int v = queue_[front++];
            for (const auto& edge : graph_[v]) if (edge.residual != 0 && level_[edge.to] == -1) {
                level_[edge.to] = level_[v] + 1;
                // sinkの直前層までは発見済みなので、最短路の辺はDFSで列挙できる。
                if (edge.to == sink) return true;
                queue_[end++] = edge.to;
            }
        }
        return false;
    }
    enum class ReverseLevels { found, unreachable, budget_exhausted };
    ReverseLevels reverse_levels(int source, int sink, std::uint64_t scans_left) {
        std::fill(level_.begin(), level_.end(), -1);
        int front = 0, end = 0;
        queue_[end++] = sink;
        // 終点からの距離を反転させ、従来のレベル増加方向へ流せるようにする。
        level_[sink] = size() - 1;
        while (front != end) {
            const int v = queue_[front++];
            if (graph_[v].size() > scans_left) return ReverseLevels::budget_exhausted;
            scans_left -= graph_[v].size();
            for (const auto& edge : graph_[v]) {
                const int u = edge.to;
                if (level_[u] != -1 || graph_[u][edge.reverse].residual == 0) continue;
                level_[u] = level_[v] - 1;
                if (u == source) return ReverseLevels::found;
                queue_[end++] = u;
            }
        }
        return ReverseLevels::unreachable;
    }
    Cap blocking_flow(int source, int sink, Cap limit) {
        frames_.clear(); frames_.push_back({source, limit, 0});
        for (;;) {
            auto& frame = frames_.back(); const int v = frame.vertex;
            if (v != sink && frame.sent != frame.limit) {
                auto& cursor = next_[v];
                while (cursor != static_cast<int>(graph_[v].size())) {
                    const auto& edge = graph_[v][cursor];
                    if (edge.residual != 0 && level_[edge.to] == level_[v] + 1) break;
                    ++cursor;
                }
                if (cursor != static_cast<int>(graph_[v].size())) {
                    const auto& edge = graph_[v][cursor];
                    frames_.push_back({edge.to, std::min(static_cast<Cap>(frame.limit - frame.sent), edge.residual), 0});
                    continue;
                }
                level_[v] = -1;
            }
            const Cap sent = v == sink ? frame.limit : frame.sent;
            frames_.pop_back();
            if (frames_.empty()) return sent;
            auto& parent = frames_.back(); auto& edge = graph_[parent.vertex][next_[parent.vertex]];
            edge.residual -= sent; graph_[edge.to][edge.reverse].residual += sent;
            parent.sent += sent;
            if (edge.residual == 0 || level_[edge.to] == -1) ++next_[parent.vertex];
        }
    }
    template<bool Sparse>
    int unit_flow(int source, int sink) {
        if constexpr (!Sparse) std::fill(level_.begin(), level_.end(), -1);
        std::size_t scans_left = 128;
        int front = 0, tail = 0;
        queue_[tail++] = source;
        level_[source] = Sparse ? 0 : source;
        while (front != tail) {
            const int v = queue_[front++];
            if constexpr (Sparse) {
                // 残余を書き換える前に打ち切り、通常のBFSで探し直す。
                if (graph_[v].size() > scans_left) return -1;
                scans_left -= graph_[v].size();
            }
            for (int index = 0; index != static_cast<int>(graph_[v].size()); ++index) {
                const auto& edge = graph_[v][index];
                const int u = edge.to;
                if (edge.residual == 0) continue;
                if constexpr (Sparse) {
                    // 古い添字は現在のキューの頂点と一致したときだけ訪問印になる。
                    const int slot = level_[u];
                    if (static_cast<unsigned>(slot) < static_cast<unsigned>(tail) && queue_[slot] == u) continue;
                    level_[u] = tail;
                    next_[u] = edge.reverse;
                } else {
                    if (level_[u] != -1) continue;
                    level_[u] = v;
                    next_[u] = index;
                }
                if (u == sink) {
                    for (int to = sink; to != source;) {
                        const int predecessor = Sparse ? graph_[to][next_[to]].to : level_[to];
                        const int forward = Sparse ? graph_[to][next_[to]].reverse : next_[to];
                        auto& arc = graph_[predecessor][forward];
                        --arc.residual;
                        ++graph_[to][arc.reverse].residual;
                        to = predecessor;
                    }
                    return 1;
                }
                queue_[tail++] = u;
            }
        }
        return 0;
    }
    template<bool Highest>
    Cap preflow(int source, int sink, Cap limit) {
        const std::size_t n = graph_.size();
        const std::uint32_t virtual_height = static_cast<std::uint32_t>(n + 1);
        constexpr std::uint32_t unseen = std::numeric_limits<std::uint32_t>::max();
        // 確保失敗時は、残余を変更する前に退出する。
        std::vector<std::uint32_t> height(n);
        std::vector<Cap> excess(n, Cap{0});
        std::vector<int> cursor(n, 0), pending(n);
        std::vector<unsigned char> active(n, 0);
        std::vector<int> heads(Highest ? 2 * n + 2 : 0, -1);
        std::uint32_t highest = 0;
        std::size_t front = 0, back = 0, count = 0;
        auto enqueue = [&](int v) {
            if (v == sink || active[v] || excess[v] == 0) return;
            active[v] = 1;
            if constexpr (Highest) {
                const auto h = height[v];
                pending[v] = heads[h];
                heads[h] = v;
                highest = std::max(highest, h);
            } else {
                pending[back] = v;
                if (++back == n) back = 0;
            }
            ++count;
        };
        auto relabel_all = [&] {
            // 0と1はキューの状態。BFS中は訪問済みの頂点だけを2にする。
            auto assign_height = [&](int v, std::uint32_t value) {
                if (height[v] != value) cursor[v] = 0;
                height[v] = value;
                active[v] = 2;
            };
            int head = 0, tail = 0;
            queue_[tail++] = sink;
            assign_height(sink, 0);
            while (head != tail) {
                const int v = queue_[head++];
                for (const auto& edge : graph_[v]) {
                    const int u = edge.to;
                    if (active[u] != 2 && graph_[u][edge.reverse].residual != 0) {
                        assign_height(u, height[v] + 1);
                        queue_[tail++] = u;
                    }
                }
            }
            // tへ届かない余剰も、s経由で仮想始点へ戻して流量保存を回復する。
            if (active[source] != 2) {
                head = tail = 0;
                assign_height(source, virtual_height + 1);
                queue_[tail++] = source;
                while (head != tail) {
                    const int v = queue_[head++];
                    for (const auto& edge : graph_[v]) {
                        const int u = edge.to;
                        if (active[u] != 2 && graph_[u][edge.reverse].residual != 0) {
                            assign_height(u, height[v] + 1);
                            queue_[tail++] = u;
                        }
                    }
                }
            }
            if constexpr (Highest) {
                std::fill(heads.begin(), heads.end(), -1);
                highest = 0;
            }
            front = count = 0;
            for (int v = 0; v < static_cast<int>(n); ++v) {
                if (active[v] != 2 && height[v] != unseen) {
                    height[v] = unseen;
                    cursor[v] = 0;
                }
                if constexpr (Highest) {
                    active[v] = 0;
                    enqueue(v);
                } else {
                    const bool queued = v != sink && excess[v] != 0;
                    active[v] = queued;
                    if (queued) pending[count++] = v;
                }
            }
            back = count;
        };
        excess[source] = limit;
        relabel_all();
        std::uint64_t work = 0;
        const std::uint64_t budget =
            (Highest ? 8 : 1) * (static_cast<std::uint64_t>(positions_.size()) + n);
        while (count != 0) {
            int v;
            if constexpr (Highest) {
                while (heads[highest] == -1) --highest;
                v = heads[highest];
                heads[highest] = pending[v];
            } else {
                v = pending[front];
                if (++front == n) front = 0;
            }
            --count;
            active[v] = 0;
            for (;;) {
                if (v == source && height[v] >= virtual_height + 1) {
                    // 容量limitの暗黙の逆辺で、未使用予算を返す。
                    excess[v] = 0;
                    break;
                }
                const int degree = static_cast<int>(graph_[v].size());
                int& index = cursor[v];
                while (index != degree) {
                    auto& edge = graph_[v][index];
                    ++work;
                    if (edge.residual != 0 && height[edge.to] != unseen &&
                        height[v] == height[edge.to] + 1) {
                        const Cap amount = std::min(excess[v], edge.residual);
                        edge.residual -= amount;
                        graph_[edge.to][edge.reverse].residual += amount;
                        excess[v] -= amount;
                        excess[edge.to] += amount;
                        enqueue(edge.to);
                        if (excess[v] == 0) break;
                    }
                    ++index;
                }
                if (excess[v] == 0) break;
                std::uint32_t best = v == source ? virtual_height : unseen;
                for (const auto& edge : graph_[v]) {
                    if (edge.residual != 0) best = std::min(best, height[edge.to]);
                }
                work += graph_[v].size();
                // 正の余剰には、流した経路の逆辺で仮想始点へ戻る経路が必ずある。
                height[v] = best + 1;
                index = 0;
                if (work >= budget) break;
            }
            if (work >= budget) {
                relabel_all();
                work = 0;
            }
        }
        return excess[sink];
    }
public:
    MaxFlowGraph() = default;
    explicit MaxFlowGraph(int n) : graph_(checked_size(n)), level_(graph_.size()), next_(graph_.size()), queue_(graph_.size()) {}
    MaxFlowGraph(const MaxFlowGraph&) = default;
    MaxFlowGraph(MaxFlowGraph&& other) noexcept { swap(other); }
    MaxFlowGraph& operator=(MaxFlowGraph other) noexcept { swap(other); return *this; }
    void swap(MaxFlowGraph& other) noexcept {
        graph_.swap(other.graph_); positions_.swap(other.positions_); level_.swap(other.level_);
        next_.swap(other.next_); queue_.swap(other.queue_); frames_.swap(other.frames_);
    }
    void reset(int n = 0) { MaxFlowGraph replacement(n); swap(replacement); }
    int size() const noexcept { return static_cast<int>(graph_.size()); }
    std::size_t edge_count() const noexcept { return positions_.size(); }
    void reserve_edges(std::size_t count) {
        if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw std::length_error("MaxFlowGraph: too many edges");
        positions_.reserve(count);
    }
    int add_edge(int from, int to, Cap capacity) {
#ifndef SKIP_RUNTIME_CHECKS
        vertex(from); vertex(to); nonnegative(capacity);
#endif
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckMaxFlowAppendCapacity(
            positions_.size(), graph_[from].size(), graph_[to].size(), from == to);
        const int forward = static_cast<int>(graph_[from].size());
        const int backward = static_cast<int>(graph_[to].size()) + static_cast<int>(from == to);
        graph_[from].push_back({to, backward, capacity});
        try { graph_[to].push_back({from, forward, 0}); }
        catch (...) { graph_[from].pop_back(); throw; }
        try { positions_.emplace_back(from, forward); }
        catch (...) { graph_[to].pop_back(); graph_[from].pop_back(); throw; }
        return static_cast<int>(positions_.size()) - 1;
    }
    edge get_edge(int id) { return std::as_const(*this).get_edge(id); }
    edge get_edge(int id) const {
#ifndef SKIP_RUNTIME_CHECKS
        edge_id(id);
#endif
        const auto [from, position] = positions_[id]; const auto& edge = graph_[from][position];
        const Cap sent = graph_[edge.to][edge.reverse].residual;
        return {from, edge.to, static_cast<Cap>(edge.residual + sent), sent};
    }
    std::vector<edge> edges() { return std::as_const(*this).edges(); }
    std::vector<edge> edges() const {
        std::vector<edge> result; result.reserve(positions_.size());
        for (int id = 0; id < static_cast<int>(positions_.size()); ++id) result.push_back(get_edge(id));
        return result;
    }
    void change_edge(int id, Cap capacity, Cap sent) {
#ifndef SKIP_RUNTIME_CHECKS
        edge_id(id); nonnegative(capacity); nonnegative(sent);
        if (sent > capacity) throw std::invalid_argument("MaxFlowGraph: flow exceeds capacity");
#endif
        const auto [from, position] = positions_[id]; auto& edge = graph_[from][position];
        edge.residual = capacity - sent; graph_[edge.to][edge.reverse].residual = sent;
    }
    Cap flow(int source, int sink) { return flow(source, sink, std::numeric_limits<Cap>::max()); }
    Cap flow(int source, int sink, Cap limit) {
#ifndef SKIP_RUNTIME_CHECKS
        vertex(source); vertex(sink); nonnegative(limit);
#endif
        if (source == sink || limit == 0) return 0;
        if (limit == Cap{1}) {
            if (graph_.size() >= 1024 && graph_[source].size() <= 8) {
                const int sent = unit_flow<true>(source, sink);
                if (sent >= 0) return static_cast<Cap>(sent);
            }
            return static_cast<Cap>(unit_flow<false>(source, sink));
        }
        frames_.reserve(graph_.size());
        Cap result = 0;
        int phases = 0;
        // 最大頂点数では高さの上限と未発見印が同じ値になるため、Dinicを続ける。
        bool allow_preflow = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::MaxFlowCanUsePreflow(graph_.size());
        const auto source_degree = graph_[source].size();
        const auto reverse_budget = 4 * static_cast<std::uint64_t>(source_degree);
        const auto& sink_arcs = graph_[sink];
        bool search_from_sink = source_degree >= 128 && source_degree / 8 >= sink_arcs.size();
        // 終点の唯一の隣接頂点を調べるだけで予算を使い切る場合は、始点から探す。
        if (search_from_sink && sink_arcs.size() == 1)
            search_from_sink = graph_[sink_arcs.front().to].size() < reverse_budget;
        while (result != limit) {
            if (search_from_sink) {
                const auto status = reverse_levels(source, sink, reverse_budget);
                if (status == ReverseLevels::unreachable) break;
                search_from_sink = status == ReverseLevels::found;
            }
            if (!search_from_sink && !levels(source, sink)) break;
            if (allow_preflow && phases >= 4) {
                try {
                    const auto remaining = static_cast<Cap>(limit - result);
                    const auto n = graph_.size();
                    // 端点の次数が小さく、辺がハブに集中する場合は、高さの大きい頂点から処理する。
                    if (n >= 2048 && n <= 8192 && source_degree <= 2 && sink_arcs.size() <= 2 &&
                        std::any_of(graph_.begin(), graph_.end(), [n](const auto& arcs) { return arcs.size() >= (n + 7) / 8; }))
                        return result + preflow<true>(source, sink, remaining);
                    return result + preflow<false>(source, sink, remaining);
                } catch (const std::bad_alloc&) { allow_preflow = false; }
            }
            std::fill(next_.begin(), next_.end(), 0);
            result += blocking_flow(source, sink, static_cast<Cap>(limit - result));
            ++phases;
        }
        return result;
    }
    std::vector<bool> min_cut(int source) { return std::as_const(*this).min_cut(source); }
    std::vector<bool> min_cut(int source) const {
#ifndef SKIP_RUNTIME_CHECKS
        vertex(source);
#endif
        std::vector<bool> reachable(graph_.size()); std::vector<int> queue;
        queue.reserve(graph_.size()); queue.push_back(source); reachable[source] = true;
        for (std::size_t front = 0; front < queue.size(); ++front) {
            const int v = queue[front];
            for (const auto& edge : graph_[v]) if (edge.residual != 0 && !reachable[edge.to]) {
                reachable[edge.to] = true; queue.push_back(edge.to);
            }
        }
        return reachable;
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

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

int main() {
    int left{}, right{}, m{};
    if (!(verify_in >> left >> right >> m)) return 0;
    const int vertices = left + right;
    // 頂点数に対して辺が極端に少なければ、登場した頂点だけをソートする。
    const bool use_sort = vertices > 8 * m;
    // 左右の頂点数が近い疎な入力では、頂点番号を添字として使える。
    const bool buffered = use_sort || (vertices >= 4096 && m <= vertices &&
                                      std::min(left, right) >= std::max(left, right) / 2);
    bool compress = buffered;
    bool omit_isolated = false;
    std::vector<std::pair<int, int>> input;
    std::vector<int> left_ids, right_ids;
    std::vector<int> left_index, right_index;
    if (use_sort) {
        input.resize(m);
        left_ids.reserve(m);
        right_ids.reserve(m);
        for (auto& [from, to] : input) {
            verify_in >> from >> to;
            left_ids.push_back(from);
            right_ids.push_back(to);
        }
        std::sort(left_ids.begin(), left_ids.end());
        left_ids.erase(std::unique(left_ids.begin(), left_ids.end()), left_ids.end());
        std::sort(right_ids.begin(), right_ids.end());
        right_ids.erase(std::unique(right_ids.begin(), right_ids.end()), right_ids.end());
        for (auto& [from, to] : input) {
            from = static_cast<int>(std::lower_bound(left_ids.begin(), left_ids.end(), from) - left_ids.begin());
            to = static_cast<int>(std::lower_bound(right_ids.begin(), right_ids.end(), to) - right_ids.begin());
        }
    } else if (buffered) {
        left_index.resize(left);
        right_index.resize(right);
        input.resize(m);
        for (auto& [from, to] : input) {
            verify_in >> from >> to;
            ++left_index[from];
            right_index[to] = 1;
        }
        const auto isolated_left = std::count(left_index.begin(), left_index.end(), 0);
        const auto isolated = isolated_left + std::count(right_index.begin(), right_index.end(), 0);
        const auto low_degree = std::count_if(left_index.begin(), left_index.end(),
                                              [](int degree) { return degree == 1 || degree == 2; });
        // 次数の低い左頂点が多ければ、番号を詰めずに孤立点につながる辺だけを省く。
        const bool too_many_low_degree = low_degree > (left - isolated_left) / 2;
        const bool worthwhile = isolated >= vertices / 16;
        compress = worthwhile && !too_many_low_degree;
        omit_isolated = worthwhile && !compress;
        if (compress) {
            for (int v = 0; v < left; ++v) {
                if (left_index[v] == 0) continue;
                left_index[v] = static_cast<int>(left_ids.size());
                left_ids.push_back(v);
            }
            for (int v = 0; v < right; ++v) {
                if (right_index[v] == 0) continue;
                right_index[v] = static_cast<int>(right_ids.size());
                right_ids.push_back(v);
            }
            for (auto& [from, to] : input) {
                from = left_index[from];
                to = right_index[to];
            }
        }
    }
    if (compress) {
        left = static_cast<int>(left_ids.size());
        right = static_cast<int>(right_ids.size());
    }
    const int source = left + right, sink = source + 1;
    MaxFlowGraph<int> network(sink + 1);
    network.reserve_edges(static_cast<std::size_t>(left) + right + m);
    for (int i = 0; i < left; ++i)
        if (!omit_isolated || left_index[i] != 0) network.add_edge(source, i, 1);
    for (int i = 0; i < right; ++i)
        if (!omit_isolated || right_index[i] != 0) network.add_edge(left + i, sink, 1);
    const int first = static_cast<int>(network.edge_count());
    for (int i = 0; i < m; ++i) {
        int from{}, to{};
        if (buffered) {
            from = input[i].first;
            to = input[i].second;
        } else verify_in >> from >> to;
        network.add_edge(from, left + to, 1);
    }
    verify_out << network.flow(source, sink, std::min(left, right)) << '\n';
    for (int i = 0; i < m; ++i) {
        const auto edge = network.get_edge(first + i);
        if (edge.flow) {
            if (compress) verify_out << left_ids[edge.from] << ' ' << right_ids[edge.to - left] << '\n';
            else verify_out << edge.from << ' ' << edge.to - left << '\n';
        }
    }
}
