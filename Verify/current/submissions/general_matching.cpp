#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 0a597ae9433da5497e43922129a3e326e863528aacb92b85879a9c85752fdf6c
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// Verify: https://judge.yosupo.jp/problem/general_matching
// Submission: https://judge.yosupo.jp/submission/425839

// Library: Graph/General_Matching.cpp
// SPDX-License-Identifier: CC0-1.0
// 数学的参考: https://doi.org/10.4153/CJM-1965-045-4
// 参考: https://ei1333.github.io/library/graph/flow/gabow-edmonds.hpp.html
// 奇数閉路の縮約という数学的構成を参考に、単純な反復Edmonds探索を独立実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/general_matching.md
// API一覧
// GeneralMatching(n=0): 頂点0..n-1の無向グラフ。n>=0、構築O(n)。empty()は頂点数0の判定。
// add_edge(u,v): 無向辺を追加、自己loopは無視、多重辺可。償却O(1)。対応は保ち最大性を無効化。
// reserve_edges(cap): 辺容量を予約、再確保時O(m)。edge_count()は自己loopを除いた追加件数。
// edges(): 追加順のconst span<pair<int32_t,int32_t>>。重複・端点の入力順も保持する。
// solve(): 現在の対応を最大マッチングへ拡張して総本数を返す。再帰なし。最大性既知ならO(1)。
//   n頂点m辺としてO(n+m min(n,m))時間・追加O(n+m)領域。
// solve_b(limits): 頂点ごとの非負の次数上限を守る最大本数の辺集合。edges()の添字を昇順で返す。
//   各辺は高々1回。通常の対応は変えない。補助頂点数は2m+Σmin(次数,上限)でINT32_MAX以下。
//   O(n+m^2)時間、O(n+m)領域。完全二部の接続は一覧を共有する。
// size()/empty()/matching_size()/is_maximum()/is_perfect(): O(1)。空グラフはperfect。
// mate(v): 対応先のint32_t、未対応は-1。partners(): 全対応のconst span。各O(1)。
// pairs(): u<vの対応辺をuの昇順で返す。O(n)時間・O(matching_size())領域。
// solve前/辺追加後の対応も有効だが、is_maximum()==falseなら最大とは限らない。
// clear_matching(): 辺を保ち対応を消す、O(n)。clear_edges(): 頂点数を保ち辺/対応を消す、O(n+m)。
// reset(n=0)/clear(): 指定頂点数/0頂点に初期化。copyはO(n+m)で独立、move元は0頂点、swapはO(1)。
// copyはO(n+m)。reset/clearは旧データ破棄と新頂点初期化に比例。
// add_edge/reset/copy代入は内容に強い例外保証。solveは全作業領域確保後のみ対応を変更する。
// partners viewはreset/clear/代入/所有権移動まで有効。edges viewは追加/reserve/clear_edgesでも無効化し得る。
// 頂点番号/負数の検査はSKIP_RUNTIME_CHECKSで除外。容量・n+1/2mの添字保護は常に維持する。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_GENERAL_MATCHING_WORKSPACE_DEFINED
#define SIRKIT_GENERAL_MATCHING_WORKSPACE_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline std::size_t GeneralMatchingArcCount(std::size_t edges) {
    if (edges > std::vector<std::int32_t>{}.max_size() / 2)
        throw std::length_error("GeneralMatching workspace capacity");
    return edges * 2;
}

inline std::int32_t GeneralMatchingCheckedNodes(std::size_t count)
{
    if (count > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        throw std::length_error("GeneralMatching::solve_b nodes");
    return static_cast<std::int32_t>(count);
}

struct GeneralMatchingWorkspace {
    std::vector<std::size_t> offsets;
    std::unique_ptr<std::int32_t[]> storage;
    std::span<std::int32_t> neighbors;
    std::vector<std::int32_t> parent, base, queue;
    std::vector<std::uint32_t> outer;
    std::unique_ptr<std::int32_t[]> ancestor;
    std::unique_ptr<std::int32_t[]> bridge;
    // 探索木の偶数段だけを保持し、親から先にブロックへ詰める。
    // 1ブロック内では path と live の共通ビットのうち最上位が、残っている直近の祖先。
    struct Block {
        std::size_t start;
        std::uint32_t live;
        std::int32_t up, count, top, leader;
    };
    std::vector<Block> blocks;
    std::vector<std::int32_t> vertices;
    std::unique_ptr<std::uint32_t[]> path;
    std::int32_t width;

    void prepare(std::size_t n) {
        ancestor = std::make_unique_for_overwrite<std::int32_t[]>(n);
        bridge = std::make_unique_for_overwrite<std::int32_t[]>(n);
        path = std::make_unique_for_overwrite<std::uint32_t[]>(n);
        width = std::bit_width(static_cast<std::uint32_t>(n));
        // 根1点に、対応済みの辺ごとに1点ずつ。拡張前の領域も含めて各点4枠以下。
        const auto count = n / 2 + 1;
        blocks.reserve(count);
        vertices.reserve(4 * count);
    }
    void add(std::int32_t x, std::int32_t p) noexcept {
        if (p < 0 || blocks[base[p]].count == width) {
            base[x] = static_cast<std::int32_t>(blocks.size());
            path[x] = 1;
            blocks.push_back({vertices.size(), 1, p, 1, base[x], -1});
            vertices.push_back(x);
            return;
        }
        base[x] = base[p];
        auto &block = blocks[base[x]];
        const auto k = block.count++;
        // 格納場所の容量は2倍ずつ増やす。追加中に確保が起きないよう prepare で予約する。
        if (std::has_single_bit(static_cast<std::uint32_t>(k))) {
            const auto start = vertices.size();
            vertices.resize(start + 2 * k);
            std::copy_n(vertices.begin() + block.start, k, vertices.begin() + start);
            block.start = start;
        }
        vertices[block.start + k] = x;
        path[x] = path[p] | (std::uint32_t{1} << k);
        block.live |= path[x] & ~path[p];
    }
    void contract(std::int32_t v, std::int32_t mate, std::int32_t common) noexcept {
        // v と対応相手は同じ花に入る。以後どちらからでも最寄りの祖先を引ける。
        ancestor[mate] = ancestor[v] = ~common;
        blocks[base[v]].live &= ~std::bit_floor(path[v]);
    }
    std::int32_t leader(std::int32_t a) noexcept {
        auto r = a;
        while (blocks[r].leader >= 0) r = blocks[r].leader;
        while (a != r) a = std::exchange(blocks[a].leader, r);
        return r;
    }
    std::int32_t representative(std::int32_t vertex) noexcept {
        if (ancestor[vertex] >= 0) return vertex;
        auto v = ~ancestor[vertex];
        if (ancestor[v] >= 0) return v;
        std::int32_t lower = -1;
        for (;;) {
            auto a = base[v];
            const auto bits = path[v] & blocks[a].live;
            if (bits) {
                const auto r = vertices[blocks[a].start + std::bit_width(bits) - 1];
                ancestor[vertex] = ~r;
                return r;
            }
            // 同一ブロックの最高点もなくなった。通過した満杯のブロック同士を併合する。
            if (blocks[a].count == width) {
                auto r = leader(a);
                a = blocks[r].top;
                if (lower >= 0) {
                    if (blocks[r].leader > blocks[lower].leader) std::swap(r, lower);
                    blocks[r].leader += blocks[lower].leader;
                    blocks[lower].leader = r;
                    blocks[r].top = a;
                }
                lower = r;
            }
            v = blocks[a].up;
        }
    }
    GeneralMatchingWorkspace(std::size_t n, std::size_t arcs)
        : storage(std::make_unique_for_overwrite<std::int32_t[]>(arcs)),
          neighbors(storage.get(), arcs), parent(n) {}
};
}
#endif

#ifndef SIRKIT_GENERAL_MATCHING_DEFINED
#define SIRKIT_GENERAL_MATCHING_DEFINED
class GeneralMatching {
    std::vector<std::pair<std::int32_t, std::int32_t>> edges_;
    std::vector<std::int32_t> partners_;
    std::int32_t cardinality_ = 0;
    bool maximum_ = true;
    void check_vertex(std::int32_t vertex) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || static_cast<std::size_t>(vertex) >= partners_.size())
            throw std::out_of_range("GeneralMatching vertex");
#else
        (void)vertex;
#endif
    }
    // 全未対応点を根にする。base は外点ならその根、内点は -2、未訪問点は -1。
    // 異なる木をつなぐたびに対応を反転し、その2本の木は以降の探索に使わない。
    // 外点間の辺がなければ増加路は存在しない。同じ木で見つけた場合は縮約に任せる。
    template<class Adjacent>
    bool batch(std::int32_t first, std::size_t bound, /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::GeneralMatchingWorkspace& work, const Adjacent& adjacent) noexcept {
        const auto exchange = [&](std::int32_t x, std::int32_t y) {
            while (true) {
                const auto z = std::exchange(partners_[x], y);
                if (z == -1) break;
                x = work.parent[x];
                partners_[z] = x;
                y = z;
            }
        };
        std::fill(work.base.begin(), work.base.end(), -1);
        std::size_t tail = 0;
        for (auto x = first; x < size(); ++x) {
            if (partners_[x] < 0) {
                work.base[x] = x;
                work.queue[tail++] = x;
            }
        }
        bool closed = true;
        for (std::size_t h = 0; h < tail; ++h) {
            const auto x = work.queue[h], r = work.base[x];
            if (partners_[r] >= 0) continue;
            const auto es = adjacent(static_cast<std::size_t>(x));
            for (std::size_t i = 0; i < es.size(); ++i) {
                const auto y = es[i], a = work.base[y];
                if (a == -1) {
                    const auto z = partners_[y];
                    work.base[y] = -2;
                    work.base[z] = r;
                    work.parent[z] = x;
                    work.queue[tail++] = z;
                } else if (a >= 0) {
                    closed = false;
                    if (a == r || partners_[a] >= 0) continue;
                    exchange(x, y);
                    exchange(y, x);
                    ++cardinality_;
                    if (std::size_t(cardinality_) == bound) return true;
                    break;
                }
            }
        }
        return closed;
    }
    template<class Adjacent>
    bool augment(std::int32_t root, /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::GeneralMatchingWorkspace& work, const Adjacent &adjacent) noexcept {
        // 始点は昇順。今回の外点を stamp、内点を stamp+1、確定済みを UINT32_MAX とする。
        // stamp より小さければ、前の探索で訪れた頂点も含めて未訪問。
        const auto stamp = 2u * static_cast<std::uint32_t>(root) + 1;
        std::size_t head = 0, tail = 0;
        work.ancestor[root] = 0;
        std::int32_t generation = 0;
        work.outer[root] = stamp;
        work.queue[tail++] = root;
        work.blocks.clear();
        work.vertices.clear();
        work.add(root, -1);
        auto join = [&](std::int32_t a, std::int32_t b) {
            // 1回の探索で花の縮約は頂点数未満。代表になり得る外点は追加時に印を消す。
            ++generation;
            // 両側から交互に祖先をたどり、共通祖先の上を何度も走査しない。
            for (;;) {
                a = work.representative(a);
                if (work.ancestor[a] == generation) return a;
                work.ancestor[a] = generation;
                a = a == root ? -1 : work.parent[a];
                if (b >= 0) std::swap(a, b);
            }
        };
        // 花の内部には立ち入らず、両側から代表だけを縮約する。
        // 新たに外点になる内点には、花を閉じた辺 (from,to) を記録する。
        const auto absorb = [&](std::int32_t from, std::int32_t to, std::int32_t common)
        {
            auto v = work.representative(from);
            while (v != common)
            {
                const auto mate = partners_[v];
                work.bridge[mate] = from;
                work.parent[mate] = to;
                work.outer[mate] = stamp;
                work.queue[tail++] = mate;
                work.contract(v, mate, common);
                v = work.representative(work.parent[v]);
            }
        };
        // 発見した増加路だけ展開する。queue を未展開区間に、base を反転後の組に再利用する。
        auto flip = [&](std::int32_t x, std::int32_t y)
        {
            std::size_t top = 0, count = 0;
            work.base[count++] = x;
            work.base[count++] = y;
            work.queue[top++] = x;
            work.queue[top++] = root;
            while (top)
            {
                const auto end = work.queue[--top];
                const auto u = work.queue[--top];
                if (u == end) continue;
                const auto a = work.bridge[u], b = work.parent[u];
                work.base[count++] = a;
                work.base[count++] = b;
                work.queue[top++] = a;
                work.queue[top++] = partners_[u];
                work.queue[top++] = b;
                work.queue[top++] = end;
            }
            for (std::size_t i = 0; i < count; i += 2)
            {
                const auto u = work.base[i], v = work.base[i + 1];
                partners_[u] = v;
                partners_[v] = u;
            }
        };
        while (head < tail) {
            const auto u = work.queue[head++]; const auto ui = static_cast<std::size_t>(u);
            const auto neighbors = adjacent(ui);
            auto current = work.representative(u);
            for (std::size_t edge = 0; edge < neighbors.size(); ++edge) {
                const auto v = neighbors[edge]; const auto vi = static_cast<std::size_t>(v);
                if (work.outer[vi] == stamp) {
                    if (current == work.representative(v)) continue;
                    const auto common = join(u, v);
                    absorb(u, v, common);
                    absorb(v, u, common);
                    current = common;
                } else if (work.outer[vi] < stamp) {
                    if (partners_[vi] == -1) {
                        flip(u, v);
                        ++cardinality_;
                        return true;
                    }
                    work.outer[vi] = stamp + 1;
                    const auto mate = partners_[vi];
                    work.add(mate, current);
                    work.parent[mate] = u;
                    work.bridge[mate] = v;
                    work.ancestor[mate] = 0;
                    work.outer[mate] = stamp; work.queue[tail++] = mate;
                }
            }
        }

        // 内点を除くと、各外点の花はそれぞれ孤立した奇数成分になる。
        // 花の内部と内点に接する辺はすでに上界まで使っている。残りの頂点だけで続けてよい。
        work.outer[root] = UINT32_MAX;
        for (std::size_t i = 1; i < tail; ++i) {
            const auto v = work.queue[i];
            work.outer[v] = work.outer[partners_[v]] = UINT32_MAX;
        }
        return false;
    }
public:
    explicit GeneralMatching(std::int32_t n = 0) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("GeneralMatching size");
#endif
        partners_.assign(static_cast<std::size_t>(n), -1);
    }
    GeneralMatching(const GeneralMatching&) = default;
    GeneralMatching& operator=(const GeneralMatching& other) {
        if (this != &other) { GeneralMatching copy(other); swap(copy); }
        return *this;
    }
    GeneralMatching(GeneralMatching&& other) noexcept { swap(other); }
    GeneralMatching& operator=(GeneralMatching&& other) noexcept {
        if (this != &other) { GeneralMatching moved(std::move(other)); swap(moved); }
        return *this;
    }
    void swap(GeneralMatching& other) noexcept {
        edges_.swap(other.edges_); partners_.swap(other.partners_);
        std::swap(cardinality_, other.cardinality_); std::swap(maximum_, other.maximum_);
    }
    friend void swap(GeneralMatching& a, GeneralMatching& b) noexcept { a.swap(b); }
    std::int32_t size() const noexcept { return static_cast<std::int32_t>(partners_.size()); }
    bool empty() const noexcept { return partners_.empty(); }
    std::size_t edge_count() const noexcept { return edges_.size(); }
    std::int32_t matching_size() const noexcept { return cardinality_; }
    bool is_maximum() const noexcept { return maximum_; }
    bool is_perfect() const noexcept { return static_cast<std::size_t>(cardinality_) * 2 == partners_.size(); }
    std::int32_t mate(std::int32_t vertex) const { check_vertex(vertex); return partners_[static_cast<std::size_t>(vertex)]; }
    std::span<const std::int32_t> partners() const noexcept { return partners_; }
    std::span<const std::pair<std::int32_t, std::int32_t>> edges() const noexcept { return edges_; }
    void reserve_edges(std::size_t capacity) { edges_.reserve(capacity); }
    void add_edge(std::int32_t u, std::int32_t v) {
        check_vertex(u); check_vertex(v); if (u == v) return;
        edges_.emplace_back(u, v); maximum_ = false;
    }
    std::int32_t solve() { return solve_edges(edges_); }
private:
    // 密なグラフで、隣接表の構築前に長さ1と3の増加路を試す。
    // 全体の上界に届いたときだけ現在の対応に書き戻す。
    bool fill_dense(std::span<const std::pair<std::int32_t, std::int32_t>> input, std::size_t bound) {
        auto paired = partners_;
        auto count = cardinality_;
        std::vector<std::int32_t> offer(paired.size(), -1);
        for (auto [x, y] : input) {
            if (paired[x] >= 0) std::swap(x, y);
            if (paired[x] >= 0) continue;
            const auto t = paired[y];
            if (t >= 0) {
                // x は空き。選択辺 yt を xy と tz に替えられるか。
                const auto z = offer[t];
                if (z < 0 || x == z || paired[z] >= 0) {
                    offer[y] = x;
                    continue;
                }
                paired[t] = z;
                paired[z] = t;
            }
            paired[x] = y;
            paired[y] = x;
            if (static_cast<std::size_t>(++count) == bound) {
                std::copy(paired.begin(), paired.end(), partners_.begin());
                cardinality_ = count;
                maximum_ = true;
                return true;
            }
        }
        return false;
    }
    // 全上限が1の solve_b では辺を複製せず、元の列を読み取る。
    std::int32_t solve_edges(std::span<const std::pair<std::int32_t, std::int32_t>> input) {
        if (maximum_) return cardinality_;
        if (static_cast<std::size_t>(cardinality_) == partners_.size() / 2) { maximum_ = true; return cardinality_; }
        const auto n = partners_.size(), m = input.size();
        // nは既に確保したint32_t配列の要素数なので、n+1はsize_tに収まる。
        const auto arcs = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::GeneralMatchingArcCount(m);
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::GeneralMatchingWorkspace work(n, arcs);
        work.offsets.resize(n + 1);
        for (const auto& [u, v] : input) { ++work.offsets[u + 1]; ++work.offsets[v + 1]; }
        std::size_t active_vertices = 0, leaves = 0, twos = 0, largest = 0;
        for (std::size_t i = 0; i < n; ++i) {
            const auto d = work.offsets[i + 1];
            largest = std::max(largest, d);
            leaves += d == 1;
            twos += d == 2;
            active_vertices += d != 0;
            work.offsets[i + 1] += work.offsets[i];
        }
        if (m / 32 >= n && !leaves && !twos && fill_dense(input.first(m / 64 >= n ? n * 64 : m), active_vertices / 2)) return cardinality_;
        for (const auto& [u, v] : input) {
            work.neighbors[work.offsets[u]++] = v;
            work.neighbors[work.offsets[v]++] = u;
        }
        std::move_backward(work.offsets.begin(), work.offsets.end() - 1, work.offsets.end());
        work.offsets[0] = 0;
        // 親配列を一時的な対応表に使い、必要な確保が終わるまで結果を変更しない。
        std::copy(partners_.begin(), partners_.end(), work.parent.begin());
        auto next_cardinality = cardinality_;
        // 密な部分にわずかな葉が接している場合は、葉を後回しにしない。
        const bool peel = !cardinality_ && leaves > active_vertices / 8 && m / 2 < active_vertices;
        if (!peel && leaves && m / 2 >= active_vertices) {
            for (std::int32_t u = 0; u < size(); ++u) {
                if (work.offsets[u + 1] - work.offsets[u] != 1 || work.parent[u] >= 0) continue;
                const auto v = work.neighbors[work.offsets[u]];
                if (work.parent[v] != -1) continue;
                work.parent[u] = v;
                work.parent[v] = u;
                ++next_cardinality;
            }
        }
        if (!peel) {
            for (std::size_t u = 0; u < n; ++u) {
                if (work.parent[u] != -1) continue;
                for (auto edge = work.offsets[u]; edge < work.offsets[u + 1]; ++edge) {
                    const auto v = work.neighbors[edge];
                    if (work.parent[v] != -1) continue;
                    work.parent[u] = v;
                    work.parent[v] = static_cast<std::int32_t>(u);
                    ++next_cardinality;
                    break;
                }
            }
        }

        auto matching_bound = active_vertices / 2;
        // 貪欲解にまだ多くの不足があれば、次数1の頂点を優先して一度だけ作り直す。
        // 残り次数は減るだけなので、各頂点がスタックに入るのは高々1回。
        if ((leaves || twos > active_vertices / 2) && cardinality_ == 0 && matching_bound - std::size_t(next_cardinality) > active_vertices / 32) {
            if (!peel) std::fill(work.parent.begin(), work.parent.end(), -1);
            next_cardinality = 0;
            work.queue.resize(n);
            std::size_t pending = 0;
            auto degree = std::make_unique_for_overwrite<std::size_t[]>(n);
            for (std::size_t u = 0; u < n; ++u) {
                degree[u] = work.offsets[u + 1] - work.offsets[u];
                work.queue[pending] = static_cast<std::int32_t>(u);
                pending += degree[u] == 1;
            }
            // 葉のない疎なグラフでは、1点を除いて外へ出られない三角形を先に扱う。
            if (!pending) {
                for (std::int32_t u = 0; u < size(); ++u) {
                    if (degree[u] != 2 || work.offsets[u + 1] - work.offsets[u] != 2) continue;
                    for (int j = 0; j < 2; ++j) {
                        const auto v = work.neighbors[work.offsets[u] + j];
                        if (v <= u || degree[v] != 2 || work.offsets[v + 1] - work.offsets[v] != 2) continue;
                        const auto w = work.neighbors[work.offsets[u] + (1 - j)];
                        const auto k = work.offsets[v];
                        if (v == w || work.neighbors[k + (work.neighbors[k] == u)] != w) continue;
                        degree[u] = degree[v] = arcs + 1;
                        work.parent[u] = v;
                        work.parent[v] = u;
                        ++next_cardinality;
                        degree[w] -= 2;
                        if (degree[w] == 1) work.queue[pending++] = w;
                        break;
                    }
                }
            }
            std::int32_t cursor = 0;
            while (pending || cursor < size()) {
                const auto u = pending ? work.queue[--pending] : cursor++;
                // 使用済みの次数は 2m+1 から減らす。各点で高々 m 回減るので実際の次数 0..m と重ならない。
                if (degree[u] - 1 >= m) continue;
                // 残り次数が正なので、未処理の相手が必ず1つ以上ある。
                auto i = work.offsets[u];
                while (degree[work.neighbors[i]] > m) ++i;
                const auto v = work.neighbors[i];
                const bool leaf = degree[u] == 1;
                degree[u] = degree[v] = arcs + 1;
                work.parent[u] = v;
                work.parent[v] = u;
                ++next_cardinality;
                if (std::size_t(next_cardinality) == matching_bound) break;
                const auto erase = [&](std::int32_t x) {
                    for (auto j = work.offsets[x]; j < work.offsets[x + 1]; ++j) {
                        const auto w = work.neighbors[j];
                        if (--degree[w] == 1) work.queue[pending++] = w;
                    }
                };
                if (!leaf) erase(u);
                erase(v);
            }
        }
        // 未対応の頂点が1成分に高々1点なら、その成分ごとの上界に達している。
        // 辺がない成分は訪問しない。未対応点を2点見つけた時点で検査を終える。
        if (matching_bound - std::size_t(next_cardinality) > 1)
        {
            work.queue.resize(n);
            work.outer.resize(n);
            auto complete = [&]
            {
                for (std::size_t root = 0; root < n; ++root)
                {
                    if (work.parent[root] >= 0 || work.offsets[root] == work.offsets[root + 1]) continue;
                    std::size_t pending = 0;
                    work.outer[root] = 1;
                    work.queue[pending++] = static_cast<std::int32_t>(root);
                    while (pending)
                    {
                        const auto u = work.queue[--pending];
                        for (auto i = work.offsets[u]; i < work.offsets[u + 1]; ++i)
                        {
                            const auto v = work.neighbors[i];
                            if (work.outer[v]) continue;
                            if (work.parent[v] < 0) return false;
                            work.outer[v] = 1;
                            work.queue[pending++] = v;
                        }
                    }
                }
                return true;
            };
            if (complete()) matching_bound = std::size_t(next_cardinality);
            else std::fill(work.outer.begin(), work.outer.end(), 0u);
        }
        // 残りの作業領域も、対応を書き換える前に確保する。
        if (static_cast<std::size_t>(next_cardinality) != matching_bound) {
            work.base.resize(n); work.queue.resize(n); work.outer.resize(n);
            work.prepare(n);
        }
        std::copy(work.parent.begin(), work.parent.end(), partners_.begin());
        cardinality_ = next_cardinality;
        if (static_cast<std::size_t>(cardinality_) != matching_bound) {
            const auto adjacent = [&](std::size_t i) {
                return std::span<const std::int32_t>(work.neighbors).subspan(
                    work.offsets[i], work.offsets[i + 1] - work.offsets[i]);
            };
            // 残りが1本、または密な場合は、1点ずつの探索を優先する。
            for (int pass = 0; pass < 24 && matching_bound - std::size_t(cardinality_) > 1 && m / 32 < n; ++pass) {
                const auto prev = cardinality_;
                if (batch(0, matching_bound, work, adjacent)) {
                    maximum_ = true;
                    return cardinality_;
                }
                if (prev == cardinality_ || (largest > 64 && std::size_t(cardinality_ - prev) < active_vertices / 1024)) break;
            }
            for (std::int32_t root = 0; root < size(); ++root) {
                const auto ri = static_cast<std::size_t>(root);
                if (partners_[ri] == -1 && work.offsets[ri] != work.offsets[ri + 1]) {
                    augment(root, work, adjacent);
                    if (static_cast<std::size_t>(cardinality_) == matching_bound) break;
                }
            }
        }
        maximum_ = true; return cardinality_;
    }
public:
    // 辺の両端に1頂点ずつ置く。各端は相方か、自分の頂点の枠と対応する。
    [[nodiscard]] std::vector<std::size_t> solve_b(std::span<const std::int32_t> limits) const
    {
        const auto n = partners_.size(), m = edges_.size();
#ifndef SKIP_RUNTIME_CHECKS
        if (limits.size() != n || std::ranges::any_of(limits, [](auto b) { return b < 0; }))
            throw std::invalid_argument("GeneralMatching::solve_b limits");
#endif
        const auto ports = detail::GeneralMatchingArcCount(m);
        detail::GeneralMatchingCheckedNodes(ports);
        std::vector<std::size_t> first(n + 1), slot(n + 1), next(n + 1);
        for (const auto &[u, v] : edges_)
        {
            ++first[u + 1];
            ++first[v + 1];
        }
        slot[0] = ports;
        auto bound = m;
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto degree = first[i + 1];
            const auto capacity = std::min(degree, static_cast<std::size_t>(limits[i]));
            slot[i + 1] = slot[i] + capacity;
            next[i] = capacity;
            first[i + 1] += first[i];
            bound = std::min(bound, m - degree + capacity);
        }
        const auto nodes = slot.back();
        const auto node_count = detail::GeneralMatchingCheckedNodes(nodes);
        bound = std::min(bound, (nodes - ports) / 2);
        std::vector<std::size_t> result;
        result.reserve(bound);
        for (std::size_t i = 0; i < m; ++i)
        {
            const auto [u, v] = edges_[i];
            if (next[u] && next[v])
            {
                --next[u];
                --next[v];
                result.push_back(i);
            }
        }
        if (result.size() == bound)
            return result;
        if (n <= ports && std::ranges::all_of(limits, [](auto b) { return b <= 1; })) // 上限が 0, 1 で n が十分小さければ元の頂点を使う。
        {
            GeneralMatching single(size());
            if (std::ranges::all_of(limits, [](auto b) { return b == 1; })) {
                single.maximum_ = false;
                single.solve_edges(edges_);
            } else {
                single.reserve_edges(m);
                for (const auto &[u, v] : edges_)
                    if (limits[u] && limits[v])
                        single.add_edge(u, v);
                single.solve();
            }
            result.clear();
            for (std::size_t i = 0; i < m; ++i)
            {
                const auto [u, v] = edges_[i];
                if (single.partners_[u] == v)
                {
                    result.push_back(i);
                    single.partners_[u] = single.partners_[v] = -1;
                }
            }
            return result;
        }
        GeneralMatching reduced(node_count);
        detail::GeneralMatchingWorkspace work(nodes, ports);
        work.base.resize(nodes);
        work.queue.resize(nodes);
        work.outer.resize(nodes);
        work.prepare(nodes);
        for (std::size_t i = m; i-- > 0;)
        {
            auto [u, v] = edges_[i];
            work.neighbors[--first[u + 1]] = static_cast<std::int32_t>(2 * i);
            work.neighbors[--first[v + 1]] = static_cast<std::int32_t>(2 * i + 1);
            reduced.partners_[2 * i] = static_cast<std::int32_t>(2 * i + 1);
            reduced.partners_[2 * i + 1] = static_cast<std::int32_t>(2 * i);
        }
        std::move(first.begin() + 1, first.end(), first.begin());
        first[n] = ports;
        next = slot;
        if (n <= ports)
        {
            auto &remaining = work.base; // 残りを全て選べる頂点から処理する。
            std::size_t pending = 0; // 枠が足りた時と使い切った時に各 1 回まで積む。
            for (std::int32_t u = 0; u < size(); ++u) // 2 回目は枠のある頂点だけ。n + 枠数 <= nodes。
            {
                remaining[u] = static_cast<std::int32_t>(first[u + 1] - first[u]);
                if (remaining[u] > 0 && remaining[u] <= limits[u])
                    work.queue[pending++] = u;
            }
            if (pending)
            {
                auto &picked = work.outer;
                std::int32_t cursor = 0;
                while (pending || cursor < size())
                {
                    const auto u = pending ? work.queue[--pending] : cursor++;
                    if (!remaining[u]) continue;
                    for (auto k = first[u]; k < first[u + 1]; ++k)
                    {
                        const auto p = work.neighbors[k];
                        const auto v = (p & 1) ? edges_[p / 2].first : edges_[p / 2].second;
                        if (!remaining[v]) continue;
                        if (next[u] < slot[u + 1] && next[v] < slot[v + 1])
                        {
                            ++next[u];
                            ++next[v];
                            picked[p / 2] = 1;
                            if (next[v] == slot[v + 1] && remaining[v] > 1)
                                work.queue[pending++] = v;
                        }
                        else if (next[v] < slot[v + 1] && std::size_t(remaining[v]) == slot[v + 1] - next[v] + 1)
                            work.queue[pending++] = v;
                        --remaining[v];
                    }
                    remaining[u] = 0;
                }
                result.clear();
                for (std::size_t i = 0; i < m; ++i)
                    if (picked[i]) result.push_back(i);
                if (result.size() == bound) return result;
                std::fill_n(work.outer.begin(), m, 0u);
                next = slot;
            }
        }
        auto link = [&](std::int32_t a, std::int32_t b)
        {
            reduced.partners_[a] = b;
            reduced.partners_[b] = a;
        };
        for (auto edge : result)
        {
            const auto [u, v] = edges_[edge];
            link(std::int32_t(2 * edge), std::int32_t(next[u]++));
            link(std::int32_t(2 * edge + 1), std::int32_t(next[v]++));
        }
        reduced.cardinality_ = static_cast<std::int32_t>(m + result.size());
        if (n <= ports)
        {
            const auto endpoint = [&](std::int32_t p)
            {
                const auto &edge = edges_[p / 2];
                return (p & 1) ? edge.second : edge.first;
            };
            std::copy_n(first.begin(), n, work.base.begin()); // 空きが減るたびに候補の続きから探す。
            const auto reach = [&](std::int32_t v)
            {
                auto &cursor = work.base[v];
                while (std::size_t(cursor) != first[v + 1])
                {
                    const auto p = work.neighbors[cursor];
                    const auto u = endpoint(p ^ 1);
                    if (reduced.partners_[p] == (p ^ 1) && next[u] < slot[u + 1])
                        return p;
                    ++cursor;
                }
                return std::int32_t(-1);
            };
            for (auto i : result) // 選んだ辺 uv を xu, vy と交換する。
            {
                const auto [u, v] = edges_[i];
                const auto p = reach(u);
                if (p < 0) continue;
                const auto q = reach(v);
                if (q < 0) continue;
                const auto x = endpoint(p ^ 1), y = endpoint(q ^ 1);
                if (x == y && next[x] + 1 == slot[x + 1]) continue;
                link(p, reduced.partners_[2 * i]);
                link(q, reduced.partners_[2 * i + 1]);
                link(std::int32_t(2 * i), std::int32_t(2 * i + 1));
                link(p ^ 1, std::int32_t(next[x]++));
                link(q ^ 1, std::int32_t(next[y]++));
                if (std::size_t(++reduced.cardinality_) == m + bound) break;
            }
        }
        struct Neighbors
        {
            std::span<const std::int32_t> list;
            std::size_t start, count, opposite;
            std::size_t size() const { return list.empty() ? count : list.size(); }
            std::int32_t operator[](std::size_t i) const
            {
                if (!list.empty())
                    return list[i];
                return static_cast<std::int32_t>(i == 0 ? opposite : start + i - 1);
            }
        };
        std::vector<std::int32_t> owner(nodes - ports);
        for (std::size_t i = 0; i < n; ++i)
            for (auto j = slot[i]; j < slot[i + 1]; ++j)
                owner[j - ports] = static_cast<std::int32_t>(i);
        struct Scan { std::int32_t epoch = -1, port = -1, slot = -1; }; // 各側で最初の外点だけが全接続を調べる。
        std::vector<Scan> scans(n); // 一斉探索の印は負数、個別探索の印は空き枠の番号。
        std::int32_t epoch = 0;
        const auto adjacent = [&](std::size_t node) -> Neighbors
        {
            const std::size_t i = node < ports
                ? std::size_t((node & 1) ? edges_[node / 2].second : edges_[node / 2].first)
                : std::size_t(owner[node - ports]);
            auto& s = scans[i];
            if (s.epoch != epoch) s = {epoch};
            if (node < ports) // 以後の外点は相手側の最初の外点と同じ花に入る。
            {
                if (s.port >= 0) return {{}, std::size_t(s.slot), std::size_t(1 + (s.slot >= 0)), node ^ 1};
                s.port = std::int32_t(node);
                return {{}, slot[i], 1 + slot[i + 1] - slot[i], node ^ 1};
            }
            if (s.slot >= 0) return {{}, 0, std::size_t(s.port >= 0), std::size_t(s.port)};
            s.slot = std::int32_t(node);
            return {std::span<const std::int32_t>(work.neighbors).subspan(first[i], first[i + 1] - first[i]), 0, 0, 0};
        };
        for (int pass = 0; pass < 64 && std::size_t(reduced.cardinality_) < m + bound; ++pass)
        {
            epoch = -2 - pass;
            const auto prev = reduced.cardinality_;
            if (reduced.batch(static_cast<std::int32_t>(ports), m + bound, work, adjacent))
            {
                bound = std::size_t(reduced.cardinality_) - m;
                break;
            }
            if (prev == reduced.cardinality_) break;
        }
        for (std::size_t i = 0; i < n && static_cast<std::size_t>(reduced.cardinality_) < m + bound; ++i)
        {
            for (auto j = next[i]; j < slot[i + 1]; ++j)
            {
                epoch = static_cast<std::int32_t>(j);
                if (reduced.partners_[j] == -1 && !reduced.augment(static_cast<std::int32_t>(j), work, adjacent))
                    break; // 同じ頂点の未使用枠は隣接先が同一。
            }
        }
        result.clear();
        for (std::size_t i = 0; i < m; ++i)
            if (reduced.partners_[2 * i] != static_cast<std::int32_t>(2 * i + 1))
                result.push_back(i);
        return result;
    }
    std::vector<std::pair<std::int32_t, std::int32_t>> pairs() const {
        std::vector<std::pair<std::int32_t, std::int32_t>> result;
        result.reserve(static_cast<std::size_t>(cardinality_));
        for (std::int32_t u = 0; u < size(); ++u) if (u < partners_[static_cast<std::size_t>(u)]) result.emplace_back(u, partners_[static_cast<std::size_t>(u)]);
        return result;
    }
    void clear_matching() noexcept {
        std::fill(partners_.begin(), partners_.end(), -1); cardinality_ = 0; maximum_ = edges_.empty();
    }
    void clear_edges() noexcept { edges_.clear(); clear_matching(); }
    void reset(std::int32_t n = 0) { GeneralMatching next(n); swap(next); }
    void clear() { reset(); }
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

#include <cstddef>
#include <cstdint>
int main() {
    std::int32_t n{},m{}; verify_in >> n >> m;
    GeneralMatching graph(n);
    graph.reserve_edges(static_cast<std::size_t>(m));
    for (std::int32_t i=0; i<m; ++i) {
        std::int32_t u{},v{}; verify_in >> u >> v; graph.add_edge(u,v);
    }
    verify_out << graph.solve() << '\n';
    for (const auto& [u,v] : graph.pairs()) verify_out << u << ' ' << v << '\n';
}
