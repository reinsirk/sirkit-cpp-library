// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Diameter_Two_Three_Coloring.cpp
// 参考（直径2での3彩色、予測と多数決）: https://arxiv.org/abs/2612.30951
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/diameter_two_three_coloring.md
//
// API一覧
// three_coloring_diameter_two(n,edges,allowed={}): 直径2以下の無向グラフで隣り合う頂点を別の色にする。
// 頂点は0始まり。edgesは端点の組の列。allowed[v]の下位3ビットで色0,1,2を許可。省略時は全色。
// 彩色できれば各頂点の色の列、できなければnullopt。空グラフは空の列。平行辺可、自己辺は彩色不可。
// 決定的。L=log(n+2)として(n+m+1)*2^O(L^3)時間、O(n*L^2+m+1)領域。直径は事前条件。
//
// [同梱の2-SAT]
// TwoSat() / TwoSat(n): 空／n個のbool変数。変数番号[0,n)。O(1)準備。n<=INT_MAX/2。
// add_clause(i,a,j,b): (x_i==a)または(x_j==b)という節を追加。償却O(1)。解を無効化する。
// imply(i,a,j,b): (x_i==a)なら(x_j==b)。force(i,a): x_i==aを強制。償却O(1)。
// add_xor(i,j,different=true): 2変数の値が異なる/等しいという制約。償却O(1)。
// reserve_clauses(m): m節分の領域を確保。size()/clause_count(): 変数数/内部2リテラル節数。O(1)。
// satisfiable(): 充足可能ならtrue。反復SCCでO(n+m)時間・追加領域。複数回実行できる。
// answer(): 最後の判定の解をvector<bool>の値で返す。O(n)時間・領域。未実行/UNSATでも長さn、内容は未規定。
// value(i): 最後のsatisfiable()成功時の変数iのbool値。O(1)。制約追加後は再判定する。
// reset(n=0): 制約を捨てn変数へ。swap(other): O(1)。コピーは独立所有、ムーブ元は空の未解決状態。
// 入力検査はSKIP_RUNTIME_CHECKSで除く。answer()の返り値は独立したコピー。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>
#include <array>
#include <bit>
#include <optional>
#include <span>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TWO_SAT_SCC_DETAIL_DEFINED
#define SIRKIT_TWO_SAT_SCC_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
// nは偶数、相補リテラルはvと(v^1)。Indexは総辺数を表現できる符号なし型。
// 矛盾を検出したら{-1,{}}、成功時はトポロジカル順の成分番号を返す。
template<class Index>
inline std::pair<int, std::vector<int>> two_sat_component_ids_index(
        int n, const std::vector<std::pair<int, int>>& edges) {
    std::vector<Index> begin(static_cast<std::size_t>(n) + 1);
    for (auto [u, v] : edges) { (void)v; ++begin[static_cast<std::size_t>(u) + 1]; }
    for (int v = 0; v < n; ++v) begin[v + 1] += begin[v];
    std::vector<Index> next(begin.begin() + 1, begin.end());
    // CSRの全要素へ書き込んでから参照するため、先行初期化は不要。
    auto destination = std::make_unique_for_overwrite<int[]>(edges.size());
    // 辺順を保って逆向きに埋め、走査位置の再初期化を省く。
    for (auto it = edges.rbegin(); it != edges.rend(); ++it)
        destination[--next[it->first]] = it->second;
    // idsは中断中のlow-linkの退避先を兼ね、確定時に成分番号を書く。
    std::vector<int> entered(n, -1), ids(n), dfs, pending;
    dfs.reserve(n); pending.reserve(n);
    int clock = 0, count = 0;
    for (int root = 0; root < n; ++root) {
        if (entered[root] != -1) continue;
        int v = root;
        Index cursor = next[v], end = begin[v + 1];
        // 出辺0の頂点は即確定し、DFS番号の割当ても省く。
        if (cursor == end) {
            entered[v] = n; ids[v] = count++;
            continue;
        }
        int low = entered[v] = clock++;
        pending.push_back(v);
        for (;;) {
            if (cursor != end) {
                const int u = destination[cursor++];
                if (entered[u] == -1) {
                    const Index child_cursor = next[u], child_end = begin[u + 1];
                    if (child_cursor == child_end) {
                        entered[u] = n; ids[u] = count++;
                        continue;
                    }
                    // 子へ降りるときだけ、親の走査位置とlow-linkを退避する。
                    next[v] = cursor;
                    ids[v] = low;
                    dfs.push_back(v);
                    v = u;
                    low = entered[v] = clock++;
                    cursor = child_cursor; end = child_end;
                    pending.push_back(v);
                } else low = std::min(low, entered[u]);
                continue;
            }
            // 成分番号への上書き後も親へ渡せるよう、low-linkを退避する。
            const int child_low = low;
            if (child_low == entered[v]) {
                // 1頂点の成分には相補的な2頂点が同居しない。
                if (pending.back() == v) {
                    pending.pop_back();
                    entered[v] = n; ids[v] = count;
                } else {
                    for (;;) {
                        const int u = pending.back(); pending.pop_back();
                        entered[u] = n; ids[u] = count;
                        // 確定済みかつ今回の成分番号なら、同じ成分内の矛盾。
                        if (entered[u ^ 1] == n && ids[u ^ 1] == count)
                            return {-1, {}};
                        if (u == v) break;
                    }
                }
                ++count;
            }
            if (dfs.empty()) break;
            v = dfs.back(); dfs.pop_back();
            low = std::min(ids[v], child_low);
            cursor = next[v]; end = begin[v + 1];
        }
    }
    for (auto& id : ids) id = count - 1 - id;
    return {count, std::move(ids)};
}
template<std::uint32_t kCompactEdgeLimit = std::numeric_limits<std::uint32_t>::max()>
inline std::pair<int, std::vector<int>> two_sat_component_ids(
        int n, const std::vector<std::pair<int, int>>& edges) {
    // 無辺では各頂点が1成分。従来と同じ逆番号で返す。
    if (edges.empty()) {
        std::vector<int> ids(n);
        for (int v = 0; v < n; ++v) ids[v] = n - 1 - v;
        return {n, std::move(ids)};
    }
    // 辺数が収まる場合だけCSRの添字を32bitにする。
    if (edges.size() <= kCompactEdgeLimit)
        return two_sat_component_ids_index<std::uint32_t>(n, edges);
    return two_sat_component_ids_index<std::size_t>(n, edges);
}

inline std::size_t TwoSatImplicationCapacity(std::size_t current, std::size_t capacity,
                                            std::size_t extra, std::size_t maximum) {
    if (extra > maximum - current) throw std::length_error("TwoSat: too many clauses");
    const auto grown = capacity <= maximum / 2 ? capacity * 2 : maximum;
    return std::max(current + extra, std::max(std::min(std::size_t{4}, maximum), grown));
}
}
#endif

#ifndef SIRKIT_TWO_SAT_DEFINED
#define SIRKIT_TWO_SAT_DEFINED
class TwoSat {
    int n_ = 0;
    std::vector<std::pair<int, int>> implications_;
    std::vector<unsigned char> answer_;
#ifndef SKIP_RUNTIME_CHECKS
    bool solved_ = false, satisfiable_ = false;
    void variable(int i) const {
        if (i < 0 || i >= n_) throw std::out_of_range("TwoSat: variable out of range");
    }
    void require_answer() const {
        if (!solved_ || !satisfiable_) throw std::logic_error("TwoSat: no current satisfying assignment");
    }
#endif
    void room(std::size_t extra) {
        const auto current = implications_.size(), capacity = implications_.capacity();
        if (capacity - current >= extra) return;
        const auto target = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::TwoSatImplicationCapacity(
            current, capacity, extra, implications_.max_size());
        implications_.reserve(target);
    }
    void invalidate() noexcept {
#ifndef SKIP_RUNTIME_CHECKS
        solved_ = satisfiable_ = false;
#endif
    }
public:
    TwoSat() = default;
    explicit TwoSat(int n) : n_(n) {
        if (n < 0 || n > std::numeric_limits<int>::max() / 2) throw std::length_error("TwoSat: invalid variable count");
    }
    TwoSat(const TwoSat&) = default;
    TwoSat(TwoSat&& other) noexcept { swap(other); }
    TwoSat& operator=(TwoSat other) noexcept { swap(other); return *this; }
    void swap(TwoSat& other) noexcept {
        std::swap(n_, other.n_); implications_.swap(other.implications_); answer_.swap(other.answer_);
#ifndef SKIP_RUNTIME_CHECKS
        std::swap(solved_, other.solved_); std::swap(satisfiable_, other.satisfiable_);
#endif
    }
    void reset(int n = 0) { TwoSat replacement(n); swap(replacement); }
    int size() const noexcept { return n_; }
    std::size_t clause_count() const noexcept { return implications_.size() / 2; }
    void reserve_clauses(std::size_t count) {
        if (count > implications_.max_size() / 2) throw std::length_error("TwoSat: too many clauses");
        implications_.reserve(count * 2);
    }
    void add_clause(int i, bool a, int j, bool b) {
#ifndef SKIP_RUNTIME_CHECKS
        variable(i); variable(j);
#endif
        room(2);
        implications_.emplace_back(2 * i + !a, 2 * j + b);
        implications_.emplace_back(2 * j + !b, 2 * i + a);
        invalidate();
    }
    void imply(int i, bool a, int j, bool b) { add_clause(i, !a, j, b); }
    void force(int i, bool a) { add_clause(i, a, i, a); }
    void add_xor(int i, int j, bool different = true) {
#ifndef SKIP_RUNTIME_CHECKS
        variable(i); variable(j);
#endif
        room(4);
        add_clause(i, true, j, different);
        add_clause(i, false, j, !different);
    }
    bool satisfiable() {
        if (implications_.empty()) {
            // 制約なしで保持済みの解は全false。再判定ではそのまま使える。
            if (answer_.size() != static_cast<std::size_t>(n_)) {
                std::vector<unsigned char> result(n_, 0);
                answer_.swap(result);
            }
#ifndef SKIP_RUNTIME_CHECKS
            solved_ = satisfiable_ = true;
#endif
            return true;
        }
        const auto components = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::two_sat_component_ids(2 * n_, implications_);
        if (components.first < 0) {
            answer_.clear();
#ifndef SKIP_RUNTIME_CHECKS
            solved_ = true; satisfiable_ = false;
#endif
            return false;
        }
        const auto& ids = components.second;
        std::vector<unsigned char> result(n_);
        for (int i = 0; i < n_; ++i) result[i] = ids[2 * i] < ids[2 * i + 1];
        answer_.swap(result);
#ifndef SKIP_RUNTIME_CHECKS
        solved_ = satisfiable_ = true;
#endif
        return true;
    }
    std::vector<bool> answer() {
#if defined(__GNUC__) && !defined(__clang__)
        if (answer_.size() == static_cast<std::size_t>(n_))
            return std::vector<bool>(answer_.begin(), answer_.end());
        return std::vector<bool>(static_cast<std::size_t>(n_));
#else
        std::vector<bool> result(static_cast<std::size_t>(n_));
        if (answer_.size() == result.size())
            for (int i = 0; i < n_; ++i) result[i] = answer_[i] != 0;
        return result;
#endif
    }
    bool value(int i) const {
#ifndef SKIP_RUNTIME_CHECKS
        require_answer(); variable(i);
#endif
        return answer_[i] != 0;
    }
};
#endif

#ifndef SIRKIT_DIAMETER_TWO_THREE_COLORING_DEFINED
#define SIRKIT_DIAMETER_TWO_THREE_COLORING_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
struct DiameterTwoThreeColoring
{
    using Masks = std::vector<int>;
    using Sample = std::vector<std::pair<int, int>>;
    using Votes = std::vector<std::array<int, 3>>;
    using Answer = std::optional<std::vector<int>>;

    int n;
    std::span<const std::pair<int, int>> edges;
    int width; // bit_width(n)。VC次元の上界。
    std::vector<std::size_t> offset;
    std::vector<int> adjacent;
    bool loop = false;

    DiameterTwoThreeColoring(int vertices, std::span<const std::pair<int, int>> input)
        : n(vertices), edges(input), width(std::bit_width(static_cast<unsigned>(n))),
          offset(n + 1), adjacent(2 * edges.size())
    {
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || v < 0 || u >= n || v >= n)
                throw std::out_of_range("three_coloring_diameter_two: invalid vertex");
#endif
            loop |= u == v;
            ++offset[u];
            ++offset[v];
        }
        for (int u = 0; u < n; ++u) offset[u + 1] += offset[u];
        for (const auto &[u, v] : edges)
        {
            adjacent[--offset[u]] = v;
            adjacent[--offset[v]] = u;
        }
    }

    std::span<const int> neighbors(int v) const
    {
        return std::span<const int>(adjacent).subspan(offset[v], offset[v + 1] - offset[v]);
    }

    // 確定した色を近傍から除く。各頂点は高々1回キューに入る。
    bool propagate(Masks &mask) const
    {
        std::vector<int> queue;
        for (int v = 0; v < n; ++v)
        {
            if (mask[v] == 0) return false;
            if (std::has_single_bit(static_cast<unsigned>(mask[v]))) queue.push_back(v);
        }
        return spread(mask, queue);
    }

    bool spread(Masks &mask, std::vector<int> &queue) const
    {
        for (std::size_t i = 0; i < queue.size(); ++i)
        {
            const int u = queue[i];
            for (int v : neighbors(u))
            {
                if ((mask[v] & mask[u]) == 0) continue;
                mask[v] ^= mask[u];
                if (mask[v] == 0) return false;
                if (std::has_single_bit(static_cast<unsigned>(mask[v]))) queue.push_back(v);
            }
        }
        return true;
    }

    // 全頂点で最小の色を試す。衝突したら、2色残った頂点の候補が共通かを調べる。
    Answer finish(const Masks &mask) const
    {
        auto answer = mask;
        const auto conflict = [&](const auto &edge)
        {
            const auto [u, v] = edge;
            return (mask[u] & -mask[u]) == (mask[v] & -mask[v]);
        };
        if (std::ranges::any_of(edges, conflict))
        {
            int pair = 0;
            for (int bits : mask)
            {
                if (std::has_single_bit(static_cast<unsigned>(bits))) continue;
                if (pair != 0 && pair != bits) return finish_sat(mask);
                pair = bits;
            }
            std::vector<int> queue;
            for (int v = 0; v < n; ++v)
            {
                if (answer[v] != pair) continue;
                answer[v] = pair & -pair; // 連結成分ごとに一方を選べば残りが決まる。
                queue.assign(1, v);
                if (!spread(answer, queue)) return std::nullopt;
            }
        }
        for (int &bits : answer) bits = std::countr_zero(static_cast<unsigned>(bits));
        return answer;
    }

    // 伝播後、各頂点に残った1色か2色を小さい順にfalseとtrueに割り当てる。
    // 単色の頂点では両方の真偽値が同じ色を表す。隣接頂点との共通色は既にない。
    Answer finish_sat(const Masks &mask) const
    {
        TwoSat sat(n);
        for (const auto &[u, v] : edges)
        {
            for (int common = mask[u] & mask[v]; common; common &= common - 1)
            {
                const int bit = common & -common;
                sat.add_clause(u, bit == (mask[u] & -mask[u]), v, bit == (mask[v] & -mask[v]));
            }
        }
        if (!sat.satisfiable()) return std::nullopt;
        std::vector<int> answer(n);
        for (int v = 0; v < n; ++v)
        {
            const auto colors = static_cast<unsigned>(mask[v]);
            answer[v] = sat.value(v) ? std::bit_width(colors) - 1 : std::countr_zero(colors);
        }
        return answer;
    }

    // 単色伝播を通る部分彩色が頂点。一座標だけ色の違う3通りが揃えば超辺。
    // 各層で次数6*width以下を同時に除く。必要な周辺の生存判定だけ再計算する。
    bool alive(const Masks &base, Sample &labels, int layer) const
    {
        if (layer == 0)
        {
            auto mask = base;
            for (const auto &[v, bit] : labels) mask[v] = bit;
            return propagate(mask);
        }
        if (labels.size() <= static_cast<std::size_t>(6 * width)) return false;
        if (!alive(base, labels, layer - 1)) return false;
        int degree = 0;
        for (auto &[v, bit] : labels)
        {
            const int saved = bit;
            const int others = 7 ^ saved;
            bit = others & -others;
            bool complete = alive(base, labels, layer - 1);
            bit ^= others;
            complete = complete && alive(base, labels, layer - 1);
            bit = saved;
            if (complete && ++degree > 6 * width) return true;
        }
        return false;
    }

    // 最後の座標で、最初に脱落する色を除外候補とする。同時なら小さい色。
    int predict(const Masks &base, Sample &labels) const
    {
        for (int layer = 0;; ++layer)
        {
            for (int c = 0; c < 3; ++c)
            {
                labels.back().second = 1 << c;
                if (!alive(base, labels, layer)) return c;
            }
        }
    }

    // 3色とも残る頂点から高々36*width個を標本に取る。正しい色を推測できた標本を
    // 含むよう、重複を除いたすべての標本とその色を列挙する。
    Answer cover(const Masks &base, const Votes &votes) const
    {
        const auto limit = std::min<std::size_t>(36 * width, std::ranges::count(base, 7));
        Sample labels;
        const auto extend = [&](auto &self, int start) -> Answer
        {
            for (int u = start; u < n; ++u)
            {
                if (base[u] != 7) continue;
                for (int bit = 1; bit <= 4; bit <<= 1)
                {
                    labels.emplace_back(u, bit);
                    auto mask = base;
                    for (const auto &[v, color] : labels) mask[v] = color;
                    if (propagate(mask))
                    {
                        auto next = votes;
                        bool unresolved = false; // 1色を除いても2色残るので再伝播は不要。
                        for (int v = 0; v < n; ++v)
                        {
                            if (mask[v] != 7) continue;
                            labels.emplace_back(v, 0);
                            const int c = predict(base, labels);
                            labels.pop_back();
                            if (++next[v][c] == 4 * width) mask[v] ^= 1 << c;
                            else unresolved = true;
                        }
                        if (auto answer = unresolved ? cover(mask, next) : finish(mask)) return answer;
                        if (labels.size() < limit)
                        {
                            if (auto answer = self(self, u + 1)) return answer;
                        }
                    }
                    labels.pop_back();
                }
            }
            return std::nullopt;
        };
        return extend(extend, 0);
    }

    // 直径を使うのはリスト被覆の段階だけ。通常の分岐で済む入力で全点探索しない。
    void check_diameter() const
    {
        std::vector<int> seen(n, -1), scanned(n, -1);
        for (int u = 0; u < n; ++u)
        {
            seen[u] = u;
            for (int v : neighbors(u))
            {
                if (scanned[v] == u) continue;
                scanned[v] = u;
                seen[v] = u;
                for (int w : neighbors(v)) seen[w] = u;
            }
            if (std::ranges::any_of(seen, [u](int t) { return t != u; }))
                throw std::invalid_argument("three_coloring_diameter_two: diameter exceeds two");
        }
    }

    // 2色に絞れた頂点も分岐候補。完全二部グラフなら最初の頂点と反対側を次に選ぶ。
    Answer search(const Masks &mask, int budget, bool interchangeable) const
    {
        int pivot = -1;
        if (std::ranges::find(mask, 7) == mask.end()) return finish(mask);
        std::ptrdiff_t best = 0;
        for (int v = 0; v < n; ++v)
        {
            if (std::has_single_bit(static_cast<unsigned>(mask[v]))) continue;
            const auto degree = (mask[v] == 7) + std::ranges::count_if(neighbors(v), [&](int u) { return mask[u] == 7; });
            if (degree > best)
            {
                best = degree;
                pivot = v;
            }
        }
        if (budget == 0)
        {
            check_diameter();
            return cover(mask, Votes(n));
        }
        for (int bits = interchangeable ? 1 : mask[pivot]; bits; bits &= bits - 1)
        {
            auto next = mask;
            next[pivot] = bits & -bits;
            if (propagate(next))
            {
                if (auto answer = search(next, budget - 1, false)) return answer;
            }
        }
        return std::nullopt;
    }
};
} // namespace reinsirk::detail

[[nodiscard]] inline std::optional<std::vector<int>> three_coloring_diameter_two(
    int n, std::span<const std::pair<int, int>> edges, std::span<const int> allowed = {})
{
    if (n < 0 || n > std::numeric_limits<int>::max() / 2)
        throw std::length_error("three_coloring_diameter_two: invalid vertex count");
#ifndef SKIP_RUNTIME_CHECKS
    if (!allowed.empty() && allowed.size() != static_cast<std::size_t>(n))
        throw std::invalid_argument("three_coloring_diameter_two: wrong number of masks");
    for (int mask : allowed)
    {
        if (static_cast<unsigned>(mask) > 7)
            throw std::invalid_argument("three_coloring_diameter_two: invalid mask");
    }
#endif
    const /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::DiameterTwoThreeColoring graph(n, edges);
    std::vector<int> mask(n, 7);
    if (!allowed.empty()) std::ranges::copy(allowed, mask.begin());
    if (graph.loop || (!allowed.empty() && !graph.propagate(mask))) return std::nullopt;
    return graph.search(mask, graph.width * graph.width, allowed.empty());
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
