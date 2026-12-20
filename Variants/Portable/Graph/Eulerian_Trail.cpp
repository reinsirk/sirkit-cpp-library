// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Eulerian_Trail.cpp
// 参考（オイラー路の条件）: https://ei1333.github.io/library/graph/others/eulerian-trail.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/eulerian_trail.md
//
// API一覧
// EulerianTrail<Directed=false>(n=0): n頂点。有向/無向を型で選ぶ。自己辺・多重辺可。準備O(1)。
// DirectedEulerianTrail/UndirectedEulerianTrail: 上記の有向/無向の別名。
// add_edge(u,v): 辺を追加しsize_tのIDを返す。償却O(1)。reserve_edges(m): m辺予約。
// size()/edge_count()/edge(id): 頂点数/辺数/追加時の端点pair。O(1)。
// find(start=-1,circuit_only=false): 全辺を一度ずつ通るTrailのoptional。存在しなければnullopt。O(n+m)時間・領域。
// Trail.verticesは通過頂点列、Trail.edgesは対応する辺ID列。circuit()は閉路か。無向辺の向きは頂点列で分かる。
// start=-1は自動選択。指定開始点が次数条件に合わない場合もnullopt。circuit_only=trueは閉路だけを許す。
// 0辺なら指定開始点（省略時0）だけを返す。0頂点0辺なら空列のTrailを返す。
// 辺を持つ成分が複数ならnullopt。孤立頂点は路に含めない。findはグラフを変更せず繰り返し呼べる。
// reset(n=0)/swap(other): 空のn頂点へ/O(1)交換。コピーは独立所有、ムーブ元は空。
// 頂点・辺IDの入力検査はSKIP_RUNTIME_CHECKSで除く。次数条件と全辺の消費判定は維持する。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_EULERIAN_TRAIL_DEFINED
#define SIRKIT_EULERIAN_TRAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
template<bool Directed>
inline std::size_t EulerianArcCount(std::size_t edges) {
    constexpr std::size_t copies = Directed ? 1 : 2;
    if (edges > std::vector<std::size_t>{}.max_size() / copies)
        throw std::length_error("EulerianTrail: too many edges");
    return edges * copies;
}

template<class SmallIndex, class Find>
auto EulerianDispatch(std::size_t arcs, Find find) {
    if (arcs <= std::numeric_limits<SmallIndex>::max()) return find.template operator()<SmallIndex>();
    return find.template operator()<std::size_t>();
}
}
template<bool Directed = false>
class EulerianTrail {
public:
    struct Trail {
        std::vector<int> vertices;
        std::vector<std::size_t> edges;
        bool circuit() const noexcept { return vertices.empty() || vertices.front() == vertices.back(); }
    };
private:
    int n_ = 0;
    std::vector<std::pair<int, int>> edges_;
#ifndef SKIP_RUNTIME_CHECKS
    void vertex(int v) const { if (v < 0 || v >= n_) throw std::out_of_range("EulerianTrail: vertex out of range"); }
#endif
public:
    explicit EulerianTrail(int n = 0) : n_(n) {
        if (n < 0) throw std::length_error("EulerianTrail: negative vertex count");
    }
    EulerianTrail(const EulerianTrail&) = default;
    EulerianTrail(EulerianTrail&& other) noexcept { swap(other); }
    EulerianTrail& operator=(EulerianTrail other) noexcept { swap(other); return *this; }
    void swap(EulerianTrail& other) noexcept { std::swap(n_, other.n_); edges_.swap(other.edges_); }
    void reset(int n = 0) { EulerianTrail replacement(n); swap(replacement); }
    int size() const noexcept { return n_; }
    std::size_t edge_count() const noexcept { return edges_.size(); }
    void reserve_edges(std::size_t count) { edges_.reserve(count); }
    std::size_t add_edge(int u, int v) {
#ifndef SKIP_RUNTIME_CHECKS
        vertex(u); vertex(v);
#endif
        edges_.emplace_back(u, v); return edges_.size() - 1;
    }
    std::pair<int, int> edge(std::size_t id) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= edges_.size()) throw std::out_of_range("EulerianTrail: edge out of range");
#endif
        return edges_[id];
    }
    std::optional<Trail> find(int start = -1, bool circuit_only = false) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (start != -1) vertex(start);
#endif
        const auto m = edges_.size();
        if (m == 0) {
            Trail result;
            if (n_ != 0) result.vertices.push_back(start == -1 ? 0 : start);
            return result;
        }
        const auto arcs = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::EulerianArcCount<Directed>(m);
        return detail::EulerianDispatch<std::uint32_t>(arcs, [&]<class Index> {
            return find_indexed<Index>(start, circuit_only, arcs);
        });
    }
private:
    template<class Index>
    std::optional<Trail> find_indexed(int start, bool circuit_only, std::size_t arcs) const {
        const auto m = edges_.size();
        auto degree = std::make_unique<Index[]>(n_);
        std::unique_ptr<Index[]> incoming;
        if constexpr (Directed) incoming = std::make_unique<Index[]>(n_);
        for (auto [u, v] : edges_) {
            ++degree[u];
            if constexpr (Directed) ++incoming[v]; else ++degree[v];
        }
        int preferred = -1, second = -1, any = -1;
        for (int v = 0; v < n_; ++v) {
            if (degree[v] != 0 && any == -1) any = v;
            if constexpr (Directed) {
                if (degree[v] == incoming[v]) continue;
                if (circuit_only) return std::nullopt;
                if (degree[v] > incoming[v] && degree[v] - incoming[v] == 1) {
                    if (preferred != -1) return std::nullopt;
                    preferred = v;
                } else if (incoming[v] > degree[v] && incoming[v] - degree[v] == 1) {
                    if (second != -1) return std::nullopt;
                    second = v;
                } else return std::nullopt;
            } else if ((degree[v] & 1) != 0) {
                if (circuit_only) return std::nullopt;
                if (preferred == -1) preferred = v;
                else if (second == -1) second = v;
                else return std::nullopt;
            }
        }
        // 次数差の総和は0で、無向の奇数次数も偶数個。端点は必ず対になる。
        if (start == -1) start = preferred == -1 ? any : preferred;
        else if constexpr (Directed) {
            if ((preferred != -1 && start != preferred) || degree[start] == 0) return std::nullopt;
        } else if ((preferred != -1 && start != preferred && start != second) || degree[start] == 0) return std::nullopt;
        // 次数を隣接区間の末尾に変換し、後ろから埋めて先頭位置にする。
        auto &cursor = degree;
        auto &end = incoming;
        if constexpr (!Directed) end = std::make_unique_for_overwrite<Index[]>(n_);
        Index total = 0;
        for (int v = 0; v < n_; ++v) {
            total += cursor[v];
            end[v] = cursor[v] = total;
        }
        auto incident = std::make_unique_for_overwrite<Index[]>(arcs);
        for (Index id = static_cast<Index>(m); id != 0;) {
            const auto [u, v] = edges_[--id];
            incident[--cursor[u]] = id;
            if constexpr (!Directed) incident[--cursor[v]] = id;
        }
        std::vector<unsigned char> used(Directed ? 0 : m);
        Trail result;
        result.vertices.resize(m + 1);
        result.edges.resize(m);
        // 前方に探索中の路、後方に確定済みの路を保持する。
        std::size_t top = 0, tail = m;
        result.vertices[0] = start;
        for (;;) {
            const int v = result.vertices[top];
            auto &pos = cursor[v];
            if constexpr (!Directed) while (pos != end[v] && used[incident[pos]]) ++pos;
            if (pos == end[v]) {
                result.vertices[tail] = v;
                if (top == 0) break;
                result.edges[--tail] = result.edges[--top];
                continue;
            }
            const auto id = incident[pos++];
            const auto [a, b] = edges_[id];
            if constexpr (!Directed) used[id] = 1;
            result.edges[top] = id;
            result.vertices[++top] = Directed ? b : (a == v ? b : a);
        }
        if (tail != 0) return std::nullopt;
        return result;
    }
};
using DirectedEulerianTrail = EulerianTrail<true>;
using UndirectedEulerianTrail = EulerianTrail<false>;
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
