#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 3ed8df2a9ae0f3c405ddcf6f24e4203a73c3848ac64660acd85c56299210872d
// Verify: https://atcoder.jp/contests/abc010/tasks/abc010_4
// Submission: https://atcoder.jp/contests/abc010/submissions/81725359

// Library: Graph/Gomory_Hu_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（Gusfield法）: https://doi.org/10.1137/0219009
// 参考（同梱の点二重連結成分）: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Graph/Low_Link.cpp
// 参考（同梱の最大流）: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Graph/Max_Flow.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/gomory_hu_tree.md
//
// API一覧
// GomoryHuEdge{from,to,weight=1}: 無向辺。頂点番号は[0,n)、容量は非負のstd::int64_t。多重辺・自己辺可。
// GomoryHuTree(n,edges): 全点対の最小カットを表す木を作る。非連結なら成分を重み0の辺で結ぶ。
// n頂点m辺。最大流を高々max(0,n-1)回解く。最大流以外はO(1+n(n+m))時間、領域はO(1+n log(n+1)+m)。
// 木・閉路・平行辺だけの成分は直接解く。大きな成分は関節点で分けて次数2の鎖を縮約する。
// 最小カット値がstd::int64_tの上限を超えたらoverflow_error。
// size()/edges(): 頂点数/木の辺のconst span。各辺は子から親へ向く。O(1)。
// min_cut(u,v): optional<GomoryHuCut{value,edge_id}>。最小値と切る木の辺番号。同値なら最小番号。u==vならnullopt。O(log(n+1))。
// cut_side(edge_id): その辺を切ったときのfrom側の頂点のconst span。O(1)。列挙は返した頂点数に比例。
// spanの有効期間は所有者の破棄・代入・移動まで。コピーは独立でO(1+n log(n+1))。移動構築はO(1)、移動元は0頂点。
// SKIP_RUNTIME_CHECKSで端点、辺番号、負容量の検査を除く。
//
// [同梱の点二重連結成分]
// UndirectedLowLink(n=0): n頂点、空の無向多重グラフ。頂点番号[0,n)。準備O(1)。
// add_edge(u,v): 無向辺を追加しsize_tの辺番号を返す。自己辺可。償却O(1)。reserve_edges(m): m辺予約。
// build(collect_blocks=false): 連結成分数を返す。反復DFSでO(n+m)時間・領域。追加後は再build。
// collect_blocks=trueなら点二重連結ブロックも求める。既定ではその領域確保・辺スタック処理を省く。
// size()/edge_count()/edge(id): 頂点数/辺数/端点pair。O(1)。component_count(): 連結成分数。build後O(1)。
// bridges()/articulation_points(): 橋の辺番号/関節点番号の昇順配列へのconst参照。build後O(1)。
// is_bridge(id)/is_articulation(v): 橋/関節点か。build後O(1)。平行辺は異なるIDとして扱う。
// two_edge_component_count(): 2辺連結成分数。build後O(1)。
// two_edge_component(v)/two_edge_components(): 橋を除いた成分番号/頂点群コピー。O(1)/O(n+m)。
// bridge_forest(): 2辺連結成分を頂点とした橋の森Graph。O(n+m)時間・領域。
// biconnected_edge_components(): 点二重連結ブロックの辺ID群へのconst参照。build(true)後O(1)。
// 自己辺は1辺だけの独立ブロックとする。孤立頂点は辺ブロックに含めない。
// biconnected_vertex_components(include_isolated=true): build(true)後、辺ブロックの頂点群と孤立点のコピー。O(n+m)。
// 成分番号・成分群やブロックの順序は規定しない。
// reset(n=0)/swap(other): 空のn頂点へ戻す/O(1)交換。コピーは独立所有、ムーブ元は空の未分解状態。
// 入力検査と結果有効性だけの状態はSKIP_RUNTIME_CHECKSで除く。結果参照は再build等で無効になる。
//
// [同梱の最大流]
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
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_UNWEIGHTED_GRAPH_DEFINED
#define SIRKIT_UNWEIGHTED_GRAPH_DEFINED
using Graph = std::vector<std::vector<int>>;
#endif

#ifndef SIRKIT_UNDIRECTED_LOW_LINK_DEFINED
#define SIRKIT_UNDIRECTED_LOW_LINK_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
#ifdef SIRKIT_LOW_LINK_COMPACT_INDEX_LIMIT
static_assert(std::in_range<std::uint32_t>(SIRKIT_LOW_LINK_COMPACT_INDEX_LIMIT));
inline constexpr std::uint32_t kLowLinkCompactLimit = SIRKIT_LOW_LINK_COMPACT_INDEX_LIMIT;
#else
inline constexpr std::uint32_t kLowLinkCompactLimit = std::numeric_limits<std::uint32_t>::max();
#endif

inline std::size_t LowLinkArcCount(std::size_t edges, std::size_t limit) {
    if (edges > limit / 2) throw std::length_error("LowLink: too many edges");
    return edges * 2;
}
}
class UndirectedLowLink {
    int n_ = 0, components_ = 0;
    std::vector<std::pair<int, int>> edges_;
    std::vector<std::size_t> bridges_;
    std::vector<int> articulation_, two_edge_id_;
    std::vector<unsigned char> bridge_flag_, cut_flag_;
    std::vector<std::vector<std::size_t>> blocks_;
    int two_components_ = 0;
#ifndef SKIP_RUNTIME_CHECKS
    bool built_ = false, blocks_built_ = false;
    void vertex(int v) const { if (v < 0 || v >= n_) throw std::out_of_range("LowLink: vertex out of range"); }
    void edge_id(std::size_t e) const { if (e >= edges_.size()) throw std::out_of_range("LowLink: edge out of range"); }
    void require_build() const { if (!built_) throw std::logic_error("LowLink: call build first"); }
#endif
public:
    explicit UndirectedLowLink(int n = 0) : n_(n) {
        if (n < 0) throw std::length_error("LowLink: negative vertex count");
    }
    UndirectedLowLink(const UndirectedLowLink&) = default;
    UndirectedLowLink(UndirectedLowLink&& other) noexcept { swap(other); }
    UndirectedLowLink& operator=(UndirectedLowLink other) noexcept { swap(other); return *this; }
    void swap(UndirectedLowLink& other) noexcept {
        std::swap(n_, other.n_); std::swap(components_, other.components_); std::swap(two_components_, other.two_components_); edges_.swap(other.edges_);
        bridges_.swap(other.bridges_); articulation_.swap(other.articulation_); two_edge_id_.swap(other.two_edge_id_);
        bridge_flag_.swap(other.bridge_flag_); cut_flag_.swap(other.cut_flag_); blocks_.swap(other.blocks_);
#ifndef SKIP_RUNTIME_CHECKS
        std::swap(built_, other.built_); std::swap(blocks_built_, other.blocks_built_);
#endif
    }
    void reset(int n = 0) { UndirectedLowLink replacement(n); swap(replacement); }
    int size() const noexcept { return n_; }
    std::size_t edge_count() const noexcept { return edges_.size(); }
    void reserve_edges(std::size_t m) { edges_.reserve(m); }
    std::size_t add_edge(int u, int v) {
#ifndef SKIP_RUNTIME_CHECKS
        vertex(u); vertex(v);
#endif
        edges_.emplace_back(u, v);
#ifndef SKIP_RUNTIME_CHECKS
        built_ = blocks_built_ = false;
#endif
        return edges_.size() - 1;
    }
    std::pair<int, int> edge(std::size_t id) const {
#ifndef SKIP_RUNTIME_CHECKS
        edge_id(id);
#endif
        return edges_[id];
    }
private:
    template<class Id> struct Adjacent { int to; Id id; };
    template<bool Blocks, class Id>
    int build_impl() {
        const auto m = edges_.size();
        const auto arcs = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::LowLinkArcCount(
            m, std::vector<Adjacent<Id>>{}.max_size());
        // 接続数2mを表現できる型をCSRの位置にも共有する。
        std::vector<Id> begin(static_cast<std::size_t>(n_) + 1);
        for (auto [u, v] : edges_) { ++begin[u + 1]; ++begin[v + 1]; }
        for (int v = 0; v < n_; ++v) begin[v + 1] += begin[v];
        std::vector<Id> next(begin.begin(), begin.end() - 1);
        std::vector<Adjacent<Id>> incident(arcs);
        for (std::size_t e = 0; e < m; ++e) { auto [u, v] = edges_[e]; incident[next[u]++] = {v, static_cast<Id>(e)}; incident[next[v]++] = {u, static_cast<Id>(e)}; }
        std::copy_n(begin.begin(), n_, next.begin());
        const auto no_edge = m;
        std::vector<int> entered(n_, -1), low(n_), parent(n_, -1);
        std::vector<Id> parent_edge(n_, static_cast<Id>(no_edge)), pending;
        std::vector<unsigned char> bridge(m), cut(n_);
        std::vector<std::vector<std::size_t>> blocks;
        if constexpr (Blocks) pending.reserve(m);
        int clock = 0, count = 0, two_count = 0;
        for (int root = 0; root < n_; ++root) {
            if (entered[root] != -1) continue;
            int root_children = 0;
            ++count; entered[root] = low[root] = clock++;
            // 親配列を探索中の戻り先にも使う。
            int v = root;
            for (;;) {
                if (next[v] != begin[v + 1]) {
                    const auto [u, edge_id] = incident[next[v]++];
                    if (edge_id == parent_edge[v]) continue;
                    if (u == v) {
                        // 自己辺の2つの接続を、先に現れた側だけで処理する。
                        if constexpr (Blocks) if (next[v] == begin[v] + 1 || incident[next[v] - 2].id != edge_id) blocks.push_back({edge_id});
                        continue;
                    }
                    if (entered[u] == -1) {
                        parent[u] = v; parent_edge[u] = edge_id; root_children += (v == root); if constexpr (Blocks) pending.push_back(edge_id);
                        entered[u] = low[u] = clock++; v = u;
                    } else if (entered[u] < entered[v]) { low[v] = std::min(low[v], entered[u]); if constexpr (Blocks) pending.push_back(edge_id); }
                    continue;
                }
                const int p = parent[v];
                if (p == -1) { cut[v] = root_children > 1; break; }
                low[p] = std::min(low[p], low[v]);
                if (low[v] > entered[p]) bridge[parent_edge[v]] = 1;
                if (low[v] >= entered[p]) {
                    if (parent[p] != -1) cut[p] = 1;
                    if constexpr (Blocks) {
                        if (pending.back() == parent_edge[v]) {
                            blocks.push_back({pending.back()}); pending.pop_back();
                        } else {
                            // 親辺までの接尾辞を、従来と同じ逆順で一度に確保する。
                            auto stop = pending.rbegin();
                            while (*stop != parent_edge[v]) ++stop;
                            ++stop;
                            blocks.emplace_back(pending.rbegin(), stop);
                            pending.resize(pending.size() - static_cast<std::size_t>(stop - pending.rbegin()));
                        }
                    }
                }
                v = p;
            }
        }
        // 探索後は親配列を成分の参照鎖として再利用する。
        auto& component = parent;
        // 橋で区切られる根は負の印、その他は同じ成分の親への参照を置く。
        for (int v = 0; v < n_; ++v)
            component[v] = low[v] == entered[v] ? -(++two_count) : component[v];
        // 全頂点の終了後、親参照を負の印へ圧縮する。ここでは正のIDへ変換しない。
        if (two_count != n_) {
            for (int v = 0; v < n_; ++v) {
                if (component[v] < 0) continue;
                int root = v;
                while (component[root] >= 0) root = component[root];
                const int mark = component[root];
                int u = v;
                while (component[u] >= 0) {
                    const int next_vertex = component[u];
                    component[u] = mark;
                    u = next_vertex;
                }
            }
        }
        for (auto& id : component) id = -1 - id;
        std::vector<std::size_t> bridges; std::vector<int> points;
        for (std::size_t e = 0; e < m; ++e) if (bridge[e]) bridges.push_back(e);
        for (int v = 0; v < n_; ++v) if (cut[v]) points.push_back(v);
        bridges_.swap(bridges); articulation_.swap(points); two_edge_id_.swap(component);
        bridge_flag_.swap(bridge); cut_flag_.swap(cut); blocks_.swap(blocks); components_ = count; two_components_ = two_count;
#ifndef SKIP_RUNTIME_CHECKS
        built_ = true; blocks_built_ = Blocks;
#endif
        return count;
    }
public:
    int build(bool collect_blocks = false) {
        if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t)) {
            if (edges_.size() <= /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::kLowLinkCompactLimit / 2)
                return collect_blocks ? build_impl<true, std::uint32_t>() : build_impl<false, std::uint32_t>();
        }
        return collect_blocks ? build_impl<true, std::size_t>() : build_impl<false, std::size_t>();
    }
    int component_count() const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build();
#endif
        return components_;
    }
    const std::vector<std::size_t>& bridges() const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build();
#endif
        return bridges_;
    }
    const std::vector<int>& articulation_points() const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build();
#endif
        return articulation_;
    }
    bool is_bridge(std::size_t e) const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build(); edge_id(e);
#endif
        return bridge_flag_[e] != 0;
    }
    bool is_articulation(int v) const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build(); vertex(v);
#endif
        return cut_flag_[v] != 0;
    }
    int two_edge_component_count() const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build();
#endif
        return two_components_;
    }
    int two_edge_component(int v) const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build(); vertex(v);
#endif
        return two_edge_id_[v];
    }
    std::vector<std::vector<int>> two_edge_components() const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build();
#endif
        const int count = two_components_;
        std::vector<std::vector<int>> result(count);
        // 全頂点が1成分なら頂点番号を直接並べる。
        if (count == 1) {
            auto& vertices = result.front();
            vertices.resize(n_);
            for (int v = 0; v < n_; ++v) vertices[v] = v;
            return result;
        }
        for (int v = 0; v < n_; ++v) result[two_edge_id_[v]].push_back(v);
        return result;
    }
    Graph bridge_forest() const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build();
#endif
        const int count = two_components_;
        Graph result(count);
        for (auto id : bridges_) { auto [u, v] = edges_[id]; const int a = two_edge_id_[u], b = two_edge_id_[v]; result[a].push_back(b); result[b].push_back(a); }
        return result;
    }
    const std::vector<std::vector<std::size_t>>& biconnected_edge_components() const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build(); if (!blocks_built_) throw std::logic_error("LowLink: call build(true) for biconnected blocks");
#endif
        return blocks_;
    }
    std::vector<std::vector<int>> biconnected_vertex_components(bool include_isolated = true) const {
#ifndef SKIP_RUNTIME_CHECKS
        require_build(); if (!blocks_built_) throw std::logic_error("LowLink: call build(true) for biconnected blocks");
#endif
        auto collect = [&]<class Stamp>() {
            std::vector<std::vector<int>> result; result.reserve(blocks_.size());
            std::vector<Stamp> last(n_, static_cast<Stamp>(blocks_.size()));
            for (std::size_t i = 0; i < blocks_.size(); ++i) {
                result.emplace_back();
                result.back().reserve(std::min(static_cast<std::size_t>(n_), blocks_[i].size() + 1));
                for (auto e : blocks_[i]) { const auto [u, v] = edges_[e]; for (int vertex : {u, v}) {
                    if (last[vertex] != i) { last[vertex] = static_cast<Stamp>(i); result.back().push_back(vertex); }
                } }
            }
            if (include_isolated) for (int v = 0; v < n_; ++v) if (last[v] == blocks_.size()) result.push_back({v});
            return result;
        };
        if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t)) {
            if (blocks_.size() <= /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::kLowLinkCompactLimit)
                return collect.template operator()<std::uint32_t>();
        }
        return collect.template operator()<std::size_t>();
    }
};
#endif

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

#ifndef SIRKIT_GOMORY_HU_TREE_DEFINED
#define SIRKIT_GOMORY_HU_TREE_DEFINED

struct GomoryHuEdge
{
    int from, to;
    std::int64_t weight = 1;
};

struct GomoryHuCut
{
    std::int64_t value;
    int edge_id;
};

class GomoryHuTree
{
    struct Arc
    {
        int to;
        std::int64_t capacity;
    };
    struct Jump
    {
        int ancestor, edge_id;
    };

    std::vector<GomoryHuEdge> edges_;
    std::vector<int> depth_, order_, first_, count_;
    std::vector<std::vector<Jump>> up_;

    void swap(GomoryHuTree &other) noexcept
    {
        edges_.swap(other.edges_);
        depth_.swap(other.depth_);
        order_.swap(other.order_);
        first_.swap(other.first_);
        count_.swap(other.count_);
        up_.swap(other.up_);
    }

#ifndef SKIP_RUNTIME_CHECKS
    static void check_vertex(int v, int n)
    {
        if (v < 0 || v >= n)
        {
            throw std::out_of_range("GomoryHuTree: vertex out of range");
        }
    }
#endif

    static std::int64_t checked_sum(std::int64_t a, std::int64_t b)
    {
        if (a > std::numeric_limits<std::int64_t>::max() - b)
        {
            throw std::overflow_error("GomoryHuTree: minimum cut exceeds INT64_MAX");
        }
        return a + b;
    }

    void solve_cycle(const std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices)
    {
        // 閉路を一周し、最も軽い辺を除く。
        std::vector<GomoryHuEdge> cycle;
        cycle.reserve(vertices.size());
        int u = vertices.front();
        Arc arc = adjacency[u][0];
        do
        {
            const int v = arc.to;
            cycle.push_back({u, v, arc.capacity});
            arc = adjacency[v][adjacency[v][0].to == u];
            u = v;
        } while (u != vertices.front());
        const auto lightest = std::ranges::min_element(cycle, {}, &GomoryHuEdge::weight);
        for (auto it = cycle.begin(); it != cycle.end(); ++it)
        {
            if (it == lightest)
            {
                continue;
            }
            auto [child, parent, weight] = *it;
            if (it < lightest)
            {
                std::swap(child, parent);
            }
            edges_[child - 1] = {child, parent, checked_sum(weight, lightest->weight)};
        }
    }

    void solve_component(const std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices,
                         const std::vector<int> &local, std::size_t arcs)
    {
        const int k = static_cast<int>(vertices.size());
        MaxFlowGraph<std::uint64_t> network(k);
        const auto m = arcs / 2;
        network.reserve_edges(m);
        std::vector<std::int64_t> capacities;
        capacities.reserve(m);
        // 同じ両端を結ぶ辺は、次数2の鎖を縮約した後でまとめて登録する。
        std::vector<int> last(k, -1);
        for (int i = 0; i < k; ++i)
        {
            const int first = static_cast<int>(capacities.size());
            for (const auto &[v, capacity] : adjacency[vertices[i]])
            {
                if (i < local[v])
                {
                    auto &id = last[local[v]];
                    if (id < first)
                    {
                        id = network.add_edge(i, local[v], 0);
                        capacities.push_back(capacity);
                    }
                    else
                    {
                        capacities[id] = checked_sum(capacities[id], capacity);
                    }
                }
            }
        }

        std::vector<int> parent(k);
        std::vector<std::int64_t> weight(k);
        for (int s = 1; s < k; ++s)
        {
            // 容量cの無向辺を残余容量(c,c)の1組で表す。記録上の流量cを実流量0とする。
            // 両向きの和2cはuint64_tに収まる。各回は初期状態からの増分だけを使う。
            for (int id = 0; id < static_cast<int>(capacities.size()); ++id)
            {
                const auto c = static_cast<std::uint64_t>(capacities[id]);
                network.change_edge(id, 2 * c, c);
            }
            const int t = parent[s];
            constexpr auto kOverflow = std::uint64_t{1} << 63;
            const auto flow = network.flow(s, t, kOverflow);
            if (flow == kOverflow)
            {
                throw std::overflow_error("GomoryHuTree: minimum cut exceeds INT64_MAX");
            }
            const auto side = network.min_cut(s);
            // 処理済みの子も枝ごと移し、木の各辺が表す分割まで最小カットにする。
            for (int v = 1; v < k; ++v)
            {
                if (v != s && parent[v] == t && side[v])
                {
                    parent[v] = s;
                }
            }
            if (side[parent[t]])
            {
                parent[s] = parent[t];
                parent[t] = s;
                weight[s] = weight[t];
                weight[t] = static_cast<std::int64_t>(flow);
            }
            else
            {
                weight[s] = static_cast<std::int64_t>(flow);
            }
        }
        for (int v = 1; v < k; ++v)
        {
            const int child = vertices[v];
            edges_[child - 1] = {child, vertices[parent[v]], weight[v]};
        }
    }

    struct Removed
    {
        int vertex;
        Arc left, right;
    };

    void restore(Removed step)
    {
        auto [x, a, b] = step;
        const auto child = [&](int u, int v)
        {
            return u != 0 && edges_[u - 1].to == v;
        };
        if (child(b.to, a.to))
        {
            std::swap(a, b);
        }
        const auto w = std::min(a.capacity, b.capacity);
        if (child(a.to, b.to))
        {
            const auto other = edges_[a.to - 1].weight - w;
            if (other < w)
            {
                // 縮約辺以外を安く切れる場合、木のこの辺を2本に戻す。
                edges_[a.to - 1] = {a.to, x, checked_sum(a.capacity, other)};
                edges_[x - 1] = {x, b.to, checked_sum(b.capacity, other)};
                return;
            }
        }
        // 既存の分割では軽い方の辺を切れるように、重い方の端点に葉を付ける。
        edges_[x - 1] = {x, a.capacity > b.capacity ? a.to : b.to, checked_sum(a.capacity, b.capacity)};
    }

    void solve_block(std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices,
                     std::vector<int> &local, std::size_t arcs)
    {
        // 点二重連結で閉路でなければ、次数2の鎖は異なる2頂点を結ぶ。入口は残す。
        const int root = vertices.front();
        const auto interior = [&](int v)
        {
            return v != root && adjacency[v].size() == 2;
        };
        const auto count = std::ranges::count_if(vertices, interior);
        if (count == 0)
        {
            solve_component(adjacency, vertices, local, arcs);
            return;
        }
        std::vector<int> core;
        core.reserve(vertices.size() - count);
        std::vector<Removed> removed;
        removed.reserve(count);
        for (const int u : vertices)
        {
            if (interior(u))
            {
                continue;
            }
            local[u] = static_cast<int>(core.size());
            core.push_back(u);
            for (auto &arc : adjacency[u])
            {
                int previous = u;
                while (interior(arc.to))
                {
                    const int x = arc.to;
                    const auto next = adjacency[x][adjacency[x][0].to == previous];
                    // 各鎖を両側からたどり、復元手順は片側からだけ記録する。
                    if (local[x] >= 0)
                    {
                        removed.push_back({x, {u, arc.capacity}, next});
                        local[x] = -1;
                    }
                    previous = x;
                    arc = {next.to, std::min(arc.capacity, next.capacity)};
                }
            }
        }
        solve_component(adjacency, core, local, arcs - 2 * removed.size());
        for (auto it = removed.rbegin(); it != removed.rend(); ++it)
        {
            restore(*it);
            local[it->vertex] = 0;
        }
    }

    void solve_pair(const std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices)
    {
        // この2頂点を分けるときは、その間の平行辺をすべて切る。
        const int child = vertices[1];
        std::int64_t weight = 0;
        for (const auto &arc : adjacency[child])
        {
            weight = checked_sum(weight, arc.capacity);
        }
        edges_[child - 1] = {child, vertices[0], weight};
    }

    void split_component(std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices,
                         std::vector<int> &local, std::size_t arcs)
    {
        if (vertices.size() == 2)
        {
            solve_pair(adjacency, vertices);
            return;
        }
        if (arcs == 2 * vertices.size() && std::ranges::all_of(vertices, [&](int v)
                                                              {
                                                                  return adjacency[v].size() == 2;
                                                              }))
        {
            solve_cycle(adjacency, vertices);
            return;
        }
        // 小さい成分では分解の準備を省く。
        constexpr int kSplitThreshold = 32;
        const int k = static_cast<int>(vertices.size());
        if (k < kSplitThreshold)
        {
            solve_component(adjacency, vertices, local, arcs);
            return;
        }

        UndirectedLowLink low(k);
        low.reserve_edges(arcs / 2);
        std::vector<std::int64_t> capacities;
        capacities.reserve(arcs / 2);
        for (const int u : vertices)
        {
            for (const auto &arc : adjacency[u])
            {
                if (u < arc.to)
                {
                    low.add_edge(local[u], local[arc.to]);
                    capacities.push_back(arc.capacity);
                }
            }
        }
        low.build(true);
        const auto &blocks = low.biconnected_edge_components();
        if (blocks.size() == 1)
        {
            solve_block(adjacency, vertices, local, arcs);
            return;
        }

        // 関節点は複数のブロックに属する。元の隣接列の領域を使い、今解く辺だけを登録する。
        for (const int u : vertices)
        {
            adjacency[u].clear();
        }
        std::vector<int> block;
        for (const auto &ids : blocks)
        {
            if (ids.size() == 1)
            {
                // 橋は幅優先探索で記録した親辺をそのまま使う。
                continue;
            }
            int entry = k;
            block.clear();
            for (const auto id : ids)
            {
                const auto [i, j] = low.edge(id);
                entry = std::min(entry, std::min(i, j));
                const int u = vertices[i], v = vertices[j];
                if (adjacency[u].empty())
                {
                    block.push_back(u);
                }
                if (adjacency[v].empty())
                {
                    block.push_back(v);
                }
                adjacency[u].push_back({v, capacities[id]});
                adjacency[v].push_back({u, capacities[id]});
            }
            // 幅優先順で最初の頂点を根にすれば、親側のブロックが決めた辺を上書きしない。
            std::iter_swap(block.begin(), std::ranges::find(block, vertices[entry]));
            if (block.size() == 2)
            {
                solve_pair(adjacency, block);
            }
            else if (block.size() == ids.size())
            {
                solve_cycle(adjacency, block);
            }
            else
            {
                for (int i = 0; i < static_cast<int>(block.size()); ++i)
                {
                    local[block[i]] = i;
                }
                solve_block(adjacency, block, local, 2 * ids.size());
            }
            for (const int u : block)
            {
                adjacency[u].clear();
            }
        }
    }

    void build_edges(int n, std::span<const GomoryHuEdge> edges)
    {
        std::vector<std::vector<Arc>> adjacency(n);
        for (const auto &[u, v, capacity] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            check_vertex(u, n);
            check_vertex(v, n);
            if (capacity < 0)
            {
                throw std::invalid_argument("GomoryHuTree: negative capacity");
            }
#endif
            if (u != v && capacity != 0)
            {
                adjacency[u].push_back({v, capacity});
                adjacency[v].push_back({u, capacity});
            }
        }

        edges_.resize(n - 1);
        std::vector<int> local(n, -1), vertices;
        for (int root = 0; root < n; ++root)
        {
            if (local[root] >= 0)
            {
                continue;
            }
            if (root != 0)
            {
                edges_[root - 1] = {root, 0, 0};
            }
            vertices.clear();
            vertices.push_back(root);
            local[root] = 0;
            std::size_t arcs = 0;
            for (std::size_t i = 0; i < vertices.size(); ++i)
            {
                const int u = vertices[i];
                arcs += adjacency[u].size();
                for (const auto &[v, capacity] : adjacency[u])
                {
                    if (local[v] == -1)
                    {
                        local[v] = static_cast<int>(vertices.size());
                        vertices.push_back(v);
                        edges_[v - 1] = {v, u, capacity};
                    }
                }
            }
            // 木の成分では入力辺がそのまま最小カットを表す。
            if (arcs != 2 * (vertices.size() - 1))
            {
                split_component(adjacency, vertices, local, arcs);
            }
        }
    }

    int lighter(int a, int b) const noexcept
    {
        if (a < 0)
        {
            return b;
        }
        if (b < 0)
        {
            return a;
        }
        if (edges_[a].weight == edges_[b].weight)
        {
            return std::min(a, b);
        }
        return edges_[a].weight < edges_[b].weight ? a : b;
    }

    void build_index(int n)
    {
        std::vector<int> head(n, -1), next(n), stack{0};
        for (const auto &[u, v, weight] : edges_)
        {
            next[u] = head[v];
            head[v] = u;
        }
        // 行きがけ順で各部分木は連続するので、分割の片側をコピーせずに返せる。
        order_.reserve(n);
        first_.resize(n);
        depth_.resize(n);
        count_.assign(n, 1);
        int height = 0;
        while (!stack.empty())
        {
            const int v = stack.back();
            stack.pop_back();
            first_[v] = static_cast<int>(order_.size());
            order_.push_back(v);
            for (int u = head[v]; u >= 0; u = next[u])
            {
                stack.push_back(u);
                depth_[u] = depth_[v] + 1;
                height = std::max(height, depth_[u]);
            }
        }
        for (int i = n - 1; i > 0; --i)
        {
            const int v = order_[i];
            count_[edges_[v - 1].to] += count_[v];
        }

        const int levels = std::bit_width(static_cast<unsigned>(height));
        up_.reserve(levels);
        for (int d = 0; d < levels; ++d)
        {
            auto &row = up_.emplace_back(n);
            row[0] = {0, -1};
            for (int v = 1; v < n; ++v)
            {
                if (d == 0)
                {
                    row[v] = {edges_[v - 1].to, v - 1};
                }
                else
                {
                    const auto first = up_[d - 1][v];
                    const auto second = up_[d - 1][first.ancestor];
                    row[v] = {second.ancestor, lighter(first.edge_id, second.edge_id)};
                }
            }
        }
    }

public:
    GomoryHuTree(int n, std::span<const GomoryHuEdge> edges)
    {
        if (n < 0)
        {
            throw std::length_error("GomoryHuTree: negative vertex count");
        }
        if (n > 0)
        {
            build_edges(n, edges);
            build_index(n);
        }
#ifndef SKIP_RUNTIME_CHECKS
        else if (!edges.empty())
        {
            throw std::out_of_range("GomoryHuTree: edge in empty graph");
        }
#endif
    }

    GomoryHuTree(const GomoryHuTree &) = default;
    GomoryHuTree(GomoryHuTree &&other) noexcept
    {
        swap(other);
    }

    GomoryHuTree &operator=(GomoryHuTree other) noexcept
    {
        swap(other);
        return *this;
    }

    int size() const noexcept
    {
        return static_cast<int>(order_.size());
    }

    std::span<const GomoryHuEdge> edges() const noexcept
    {
        return edges_;
    }

    std::optional<GomoryHuCut> min_cut(int u, int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        check_vertex(u, size());
        check_vertex(v, size());
#endif
        if (u == v)
        {
            return std::nullopt;
        }
        if (depth_[u] < depth_[v])
        {
            std::swap(u, v);
        }
        int id = -1;
        const auto climb = [&](int &vertex, int level)
        {
            const auto step = up_[level][vertex];
            id = lighter(id, step.edge_id);
            vertex = step.ancestor;
        };
        int distance = depth_[u] - depth_[v];
        for (int d = 0; distance != 0; ++d, distance >>= 1)
        {
            if (distance & 1)
            {
                climb(u, d);
            }
        }
        if (u != v)
        {
            for (int d = static_cast<int>(up_.size()) - 1; d >= 0; --d)
            {
                if (up_[d][u].ancestor != up_[d][v].ancestor)
                {
                    climb(u, d);
                    climb(v, d);
                }
            }
            climb(u, 0);
            climb(v, 0);
        }
        return GomoryHuCut{edges_[id].weight, id};
    }

    std::span<const int> cut_side(int edge_id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(edge_id) >= edges_.size())
        {
            throw std::out_of_range("GomoryHuTree: edge out of range");
        }
#endif
        const int v = edges_[edge_id].from;
        return std::span<const int>(order_).subspan(first_[v], count_[v]);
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

#include <vector>

int main()
{
    int n{}, g{}, m{};
    verify_in >> n >> g >> m;
    std::vector<sirkit::GomoryHuEdge> edges;
    edges.reserve(g + m);
    // 対象者1人を除外する操作を、頂点nへの辺1本を切る操作で表す。
    for (int i = 0; i < g; ++i)
    {
        int v{};
        verify_in >> v;
        edges.push_back({v, n});
    }
    for (int i = 0; i < m; ++i)
    {
        int u{}, v{};
        verify_in >> u >> v;
        edges.push_back({u, v});
    }
    const sirkit::GomoryHuTree tree(n + 1, edges);
    verify_out << tree.min_cut(0, n)->value << '\n';
}
