#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 4dcf7f77097aee861047ec643ae0b1768f25e1219e2422c3282d51efd8881c29
// Verify: https://atcoder.jp/contests/abc375/tasks/abc375_f
// Submission: https://atcoder.jp/contests/abc375/submissions/81725540

// Library: Graph/Incremental_APSP.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（最軽出辺による距離の上界）: https://arxiv.org/html/2612.38045v1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/incremental_apsp.md
//
// API一覧
// IncrementalAPSPEdge{from,to,weight}: 0始まりの端点とuint32_tの非負重み。
// IncrementalAPSP(n,edges={},undirected=false): 初期の全点対最短距離を構築する。
//   最軽出辺（無向なら入力順で広げた全域森）だけで距離が決まればO(n²+m)時間、最悪O(n³+m)時間。
//   mは初期辺数。保持領域O(n²)。同じ端点の追加候補は最も軽い1本にまとめる。
// add_edge(from,to,weight): 辺を追加し、距離が縮み得る行と列を絞って更新する。最悪O(n²)。
//   無向なら両方向の候補を一度に求める。まとまった列は対応CPUでAVX2を使う。
//   既存の最短距離以上の重みならO(1)で無視する。辺の削除や重みの増加は扱わない。
// distance(from,to): int64_tの最短距離。到達不能ならnullopt。size(): 頂点数。ともにO(1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_INF_DEFINED
#define SIRKIT_INF_DEFINED
inline constexpr std::int64_t kInf = std::int64_t{1} << 60;
#endif

#ifndef SIRKIT_FLOYD_WARSHALL_DEFINED
#define SIRKIT_FLOYD_WARSHALL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {

// boolは既存の実行経路、専用の列挙型は有限範囲のSIMD最適化を選ぶ。
enum class FloydWarshallSimdMode { Finite = 1 };

#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__))
using FloydWarshallWide = __int128_t;
#else
// 必要なのは最大約92ビット。符号付き上位語と符号なし下位語で標準C++でも扱う。
struct FloydWarshallWide
{
    std::int64_t high = 0;
    std::uint64_t low = 0;
    constexpr FloydWarshallWide() = default;
    constexpr FloydWarshallWide(std::int64_t value)
        : high(value < 0 ? -1 : 0), low(static_cast<std::uint64_t>(value)) {}
    constexpr FloydWarshallWide(std::int64_t upper, std::uint64_t lower)
        : high(upper), low(lower) {}
    friend constexpr FloydWarshallWide operator+(FloydWarshallWide a,
                                                        FloydWarshallWide b)
    {
        const auto lower = a.low + b.low;
        return {a.high + b.high + (lower < a.low), lower};
    }
    friend constexpr FloydWarshallWide operator-(FloydWarshallWide value)
    {
        const auto lower = std::uint64_t{0} - value.low;
        return {~value.high + (lower == 0), lower};
    }
    friend constexpr bool operator<(FloydWarshallWide a, FloydWarshallWide b)
    {
        return a.high < b.high || (a.high == b.high && a.low < b.low);
    }
    friend constexpr bool operator==(FloydWarshallWide, FloydWarshallWide) = default;
    explicit constexpr operator std::int64_t() const { return std::bit_cast<std::int64_t>(low); }
};
#endif

// 広幅実装でも下限の絶対値は単純路の最大絶対値より大きい。
inline FloydWarshallWide FloydWarshallLimit(std::size_t n)
{
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__))
    return static_cast<FloydWarshallWide>(n) * kInf;
#else
    return {static_cast<std::int64_t>(n >> 4), static_cast<std::uint64_t>(n) << 60};
#endif
}

// n<=INT_MAX、inf<=INT64_MAXなので積は94bit以内。標準経路も積を分割する。
inline FloydWarshallWide FloydWarshallCustomLimit(std::size_t n, std::int64_t inf)
{
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__))
    return static_cast<FloydWarshallWide>(n) * inf;
#else
    const auto value = static_cast<std::uint64_t>(inf);
    const auto first = static_cast<std::uint64_t>(n) * (value & 0xffffffffu);
    const auto second = static_cast<std::uint64_t>(n) * (value >> 32);
    const auto low = first + (second << 32);
    return {static_cast<std::int64_t>((second >> 32) + (low < first)), low};
#endif
}

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
template <bool RestorePath, bool HasNegative,
#if !defined(__clang__)
          bool EncodeEligible,
#endif
          bool Dense>
[[gnu::target("avx2")]]
inline void FloydWarshallRelaxAvx2(std::vector<std::vector<std::int64_t>> &distance,
                                 std::int64_t unreachable, std::int64_t lower,
                                 std::vector<std::vector<int>> *next)
{
    const std::size_t n = distance.size();
#if !defined(__clang__)
    if constexpr (EncodeEligible && !RestorePath && !HasNegative) {
        if (n >= 64) {
            constexpr std::int64_t bias = INT64_C(0x3ff0000000000000);
            const __m256i v_bias = _mm256_set1_epi64x(bias);
            // kInfに当たれば変換済みの先頭だけ戻して通常経路へ渡す。
            const auto v_missing = _mm256_set1_epi64x(unreachable);
            std::size_t encoded_rows = 0, encoded_columns = 0;
            bool all_finite = true;
            for (; encoded_rows < n; ++encoded_rows) {
                auto* row = distance[encoded_rows].data();
                encoded_columns = 0;
                for (; encoded_columns + 4 <= n; encoded_columns += 4) {
                    const auto v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(row + encoded_columns));
                    const auto missing = _mm256_cmpeq_epi64(v,v_missing);
                    if (!_mm256_testz_si256(missing,missing)) { all_finite = false; break; }
                    _mm256_storeu_si256(reinterpret_cast<__m256i*>(row + encoded_columns), _mm256_add_epi64(v,v_bias));
                }
                if (!all_finite) break;
                for (; encoded_columns < n; ++encoded_columns) {
                    if (row[encoded_columns] == unreachable) { all_finite = false; break; }
                    row[encoded_columns] += bias;
                }
                if (!all_finite) break;
            }
            if (all_finite) {
                encoded_columns = 0;
                for (std::size_t via = 0; via < n; ++via) {
                    const auto* through = distance[via].data();
                    for (std::size_t from = 0; from < n; ++from) {
                        auto* row = distance[from].data();
                        const auto prefix = row[via] - bias;
                        if (prefix == unreachable) continue;
                        const auto v_prefix = _mm256_set1_epi64x(prefix);
                        std::size_t to = 0;
                        for (; to + 4 <= n; to += 4) {
                            const auto values = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(through + to));
                            const auto previous = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(row + to));
                            const auto candidate = _mm256_add_epi64(v_prefix, values);
                            const auto best = _mm256_min_pd(_mm256_castsi256_pd(previous), _mm256_castsi256_pd(candidate));
                            _mm256_storeu_si256(reinterpret_cast<__m256i*>(row + to), _mm256_castpd_si256(best));
                        }
                        for (; to < n; ++to) row[to] = std::min(row[to], prefix + through[to]);
                    }
                }
            }
            const auto converted = encoded_rows + static_cast<std::size_t>(encoded_columns != 0);
            for (std::size_t from = 0; from < converted; ++from) {
                auto* row = distance[from].data();
                const auto count = from < encoded_rows ? n : encoded_columns;
                std::size_t to = 0;
                for (; to + 4 <= count; to += 4) {
                    const auto v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(row + to));
                    _mm256_storeu_si256(reinterpret_cast<__m256i*>(row + to), _mm256_sub_epi64(v,v_bias));
                }
                for (; to < count; ++to) row[to] -= bias;
            }
            if (all_finite) return;
        }
    }
#endif
    const __m256i v_unreachable = _mm256_set1_epi64x(unreachable);
    const __m256i v_lower = _mm256_set1_epi64x(lower);
    for (std::size_t via = 0; via < n; ++via)
    {
        const auto *through = distance[via].data();
        for (std::size_t from = 0; from < n; ++from)
        {
            auto *row = distance[from].data();
            const auto prefix = row[via];
            if (prefix == unreachable)
                continue;
            const __m256i v_prefix = _mm256_set1_epi64x(prefix);
            int *path = nullptr;
            int following = 0;
            if constexpr (RestorePath)
            {
                path = (*next)[from].data();
                following = path[via];
            }
            std::size_t to = 0;
            for (; to + 4 <= n; to += 4)
            {
                const __m256i values = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(through + to));
                const __m256i old = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(row + to));
                __m256i candidate = _mm256_add_epi64(v_prefix, values);
                if constexpr (HasNegative)
                    candidate = _mm256_blendv_epi8(candidate, v_lower, _mm256_cmpgt_epi64(v_lower, candidate));
                __m256i improve = _mm256_cmpgt_epi64(old, candidate);
                // 未到達laneの加算結果は捨て、到達済みのlaneだけ更新する。
                if constexpr (!Dense)
                    improve = _mm256_andnot_si256(_mm256_cmpeq_epi64(values, v_unreachable), improve);
                _mm256_storeu_si256(reinterpret_cast<__m256i *>(row + to), _mm256_blendv_epi8(old, candidate, improve));
                if constexpr (RestorePath)
                {
                    const __m128 lo = _mm_castsi128_ps(_mm256_castsi256_si128(improve));
                    const __m128 hi = _mm_castsi128_ps(_mm256_extracti128_si256(improve, 1));
                    const __m128i mask = _mm_castps_si128(_mm_shuffle_ps(lo, hi, _MM_SHUFFLE(2, 0, 2, 0)));
                    const __m128i previous = _mm_loadu_si128(reinterpret_cast<const __m128i *>(path + to));
                    _mm_storeu_si128(reinterpret_cast<__m128i *>(path + to),
                                     _mm_blendv_epi8(previous, _mm_set1_epi32(following), mask));
                }
            }
            for (; to < n; ++to)
            {
                if constexpr (!Dense)
                    if (through[to] == unreachable)
                        continue;
                auto candidate = prefix + through[to];
                if constexpr (HasNegative)
                    candidate = std::max(candidate, lower);
                if (candidate < row[to])
                {
                    row[to] = candidate;
                    if constexpr (RestorePath)
                        path[to] = following;
                }
            }
        }
    }
}
#endif
template <bool RestorePath, bool HasNegative, bool FiniteRange = false, bool Dense = false, class Distance, auto UseSimd = false, bool CustomInf = false>
inline bool FloydWarshallRun(std::vector<std::vector<Distance>> &distance,
                                    Distance unreachable, Distance lower,
                                    std::vector<std::vector<int>> *next, std::int64_t requested_inf = kInf)
{
    const std::int64_t inf = CustomInf ? requested_inf : kInf;
    const std::size_t n = distance.size();
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
    if constexpr (static_cast<bool>(UseSimd) && std::is_same_v<Distance, std::int64_t>)
        FloydWarshallRelaxAvx2<RestorePath, HasNegative,
#if !defined(__clang__)
                               FiniteRange && std::is_same_v<decltype(UseSimd), FloydWarshallSimdMode>,
#endif
                               Dense || (FiniteRange && std::is_same_v<decltype(UseSimd), FloydWarshallSimdMode>)>(distance, unreachable, lower, next);
    else
#endif
    {
        for (std::size_t via = 0; via < n; ++via)
        {
            const auto *through = distance[via].data();
            for (std::size_t from = 0; from < n; ++from)
            {
                auto *row = distance[from].data();
                const Distance prefix = row[via];
                if (prefix == unreachable)
                    continue;
                for (std::size_t to = 0; to < n; ++to)
                {
                    if constexpr (!Dense) if (through[to] == unreachable)
                        continue;
                    Distance candidate = prefix + through[to];
                    if constexpr (HasNegative)
                        candidate = std::max(candidate, lower);
                    if constexpr (RestorePath)
                    {
                        if (candidate < row[to])
                        {
                            row[to] = candidate;
                            (*next)[from][to] = (*next)[from][via];
                        }
                    }
                    else
                        row[to] = std::min(row[to], candidate);
                }
            }
        }
    }
    if constexpr (FiniteRange) return false;
    std::vector<std::size_t> negative;
    for (std::size_t vertex = 0; vertex < n; ++vertex)
        if (distance[vertex][vertex] < Distance{0})
            negative.push_back(vertex);
    const Distance affected = lower + Distance{-1};
    for (const std::size_t via : negative)
    {
        // 同じ強連結成分の負閉路は一度の伝播で足りる。
        if (distance[via][via] == affected)
            continue;
        for (std::size_t from = 0; from < n; ++from)
        {
            if (distance[from][via] == unreachable)
                continue;
            for (std::size_t to = 0; to < n; ++to)
                if (!(distance[via][to] == unreachable))
                {
                    distance[from][to] = affected;
                    if constexpr (RestorePath)
                        (*next)[from][to] = -1;
                }
        }
    }
    for (auto &row : distance)
        for (auto &value : row)
        {
            if (value == unreachable)
                value = Distance{inf};
            else if (value == affected)
                value = Distance{-inf};
            else if (!(Distance{-inf} < value) || !(value < Distance{inf}))
                throw std::overflow_error("FloydWarshall: finite distance collides with INF/-INF");
        }
    return !negative.empty();
}

inline void CheckFloydVertexCount(std::size_t vertices) {
    if (vertices > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::length_error("FloydWarshall: too many vertices");
}

template <bool RestorePath, auto UseSimd = false, bool CustomInf = false>
inline bool FloydWarshallImpl(std::vector<std::vector<std::int64_t>> &distance,
                                     std::vector<std::vector<int>> *next, std::int64_t requested_inf = kInf)
{
    const std::int64_t inf = CustomInf ? requested_inf : kInf;
    const std::size_t n = distance.size();
    CheckFloydVertexCount(n);
    if constexpr (RestorePath)
        next->assign(n, std::vector<int>(n, -1));
    if (n == 0)
        return false;
    if (n == 1)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (distance[0].size() != 1)
            throw std::invalid_argument("FloydWarshall: matrix must be square");
        if (distance[0][0] != inf && (distance[0][0] <= -inf || distance[0][0] >= inf))
            throw std::out_of_range("FloydWarshall: weight must be in (-INF, INF)");
#endif
        const bool negative = distance[0][0] < 0;
        distance[0][0] = negative ? -inf : 0;
        if constexpr (RestorePath)
            (*next)[0][0] = negative ? -1 : 0;
        return negative;
    }
    std::int64_t maximum = 0;
    bool has_negative = false;
    bool dense = true;
    constexpr auto unreachable = std::numeric_limits<std::int64_t>::max();
    for (std::size_t from = 0; from < n; ++from)
    {
        auto &row = distance[from];
#ifndef SKIP_RUNTIME_CHECKS
        if (row.size() != n)
            throw std::invalid_argument("FloydWarshall: matrix must be square");
#endif
        for (std::size_t to = 0; to < n; ++to)
        {
            auto &value = row[to];
#ifndef SKIP_RUNTIME_CHECKS
            if (value != inf && (value <= -inf || value >= inf))
                throw std::out_of_range("FloydWarshall: weight must be in (-INF, INF)");
#endif
            if (from == to)
                value = std::min(value, std::int64_t{0});
            if (value == inf) {
                dense = false;
                continue;
            }
            maximum = std::max(maximum, value < 0 ? -value : value);
            has_negative = has_negative || value < 0;
            if constexpr (RestorePath)
                (*next)[from][to] = static_cast<int>(to);
        }
    }
    // 非負で最長単純路もinf未満なら、未接続値と出力の変換が要らない。
    const auto finite_limit = CustomInf ? std::min(inf - 1, unreachable / 2) : kInf - 1;
    if (!has_negative && maximum <= finite_limit / static_cast<std::int64_t>(n)) {
        if (dense) return FloydWarshallRun<RestorePath, false, true, true, std::int64_t, UseSimd, CustomInf>(distance, inf, std::int64_t{0}, next, inf);
        return FloydWarshallRun<RestorePath, false, true, false, std::int64_t, UseSimd, CustomInf>(distance, inf, std::int64_t{0}, next, inf);
    }
    for (auto& row : distance)
        for (auto& value : row)
            if (value == inf) value = unreachable;
    // 単純路はn-1辺以下。下限は-n*maximumで、負閉路での際限ない減少を抑える。
    if (maximum <= unreachable / (2 * static_cast<std::int64_t>(n)))
    {
        const auto lower = -static_cast<std::int64_t>(n) * maximum;
        if (has_negative)
            return FloydWarshallRun<RestorePath, true, false, false, std::int64_t, UseSimd, CustomInf>(distance, unreachable, lower, next, inf);
        return FloydWarshallRun<RestorePath, false, false, false, std::int64_t, UseSimd, CustomInf>(distance, unreachable, lower, next, inf);
    }

    using Wide = FloydWarshallWide;
    const Wide wide_unreachable = (CustomInf ? FloydWarshallCustomLimit(n, inf) : FloydWarshallLimit(n)) + Wide{1};
    std::vector<std::vector<Wide>> wide(n, std::vector<Wide>(n));
    for (std::size_t from = 0; from < n; ++from)
        for (std::size_t to = 0; to < n; ++to)
            wide[from][to] = distance[from][to] == unreachable ? wide_unreachable : Wide{distance[from][to]};
    const bool negative = has_negative
        ? FloydWarshallRun<RestorePath, true, false, false, Wide, false, CustomInf>(wide, wide_unreachable, -(CustomInf ? FloydWarshallCustomLimit(n, inf) : FloydWarshallLimit(n)), next, inf)
        : FloydWarshallRun<RestorePath, false, false, false, Wide, false, CustomInf>(wide, wide_unreachable, -(CustomInf ? FloydWarshallCustomLimit(n, inf) : FloydWarshallLimit(n)), next, inf);
    for (std::size_t from = 0; from < n; ++from)
        for (std::size_t to = 0; to < n; ++to)
            distance[from][to] = static_cast<std::int64_t>(wide[from][to]);
    return negative;
}

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
#if !defined(__clang__)
template <bool RestorePath>
[[gnu::noinline]] inline bool FloydWarshallFiniteVectorized(
    std::vector<std::vector<std::int64_t>> &distance, std::vector<std::vector<int>> *next)
{
    return FloydWarshallImpl<RestorePath, FloydWarshallSimdMode::Finite>(distance, next);
}
#endif
template <bool RestorePath>
[[gnu::noinline]] inline bool FloydWarshallVectorized(
    std::vector<std::vector<std::int64_t>> &distance, std::vector<std::vector<int>> *next)
{
#if !defined(__clang__)
    if (distance.size() >= 64)
        return FloydWarshallFiniteVectorized<RestorePath>(distance, next);
#endif
    return FloydWarshallImpl<RestorePath, true>(distance, next);
}
#endif

inline bool FloydWarshallAddEdgeImpl(std::vector<std::vector<std::int64_t>> &distances,
                                     std::vector<std::vector<int>> *next,
                                     int from, int to, std::int64_t weight, std::int64_t inf)
{
    if (inf <= 0)
        throw std::invalid_argument("FloydWarshallAddEdge: inf must be positive");
    const auto n = distances.size();
    CheckFloydVertexCount(n);
    const auto u = static_cast<std::size_t>(from);
    const auto v = static_cast<std::size_t>(to);
#ifndef SKIP_RUNTIME_CHECKS
    if (u >= n || v >= n)
        throw std::out_of_range("FloydWarshallAddEdge: invalid vertex");
    if (weight <= -inf || weight >= inf)
        throw std::out_of_range("FloydWarshallAddEdge: weight must be in (-INF, INF)");
    for (const auto &row : distances)
        if (row.size() != n)
            throw std::invalid_argument("FloydWarshallAddEdge: matrix must be square");
    if (next != nullptr)
    {
        if (next->size() != n)
            throw std::invalid_argument("FloydWarshallAddEdge: next table has wrong size");
        for (const auto &row : *next)
            if (row.size() != n)
                throw std::invalid_argument("FloydWarshallAddEdge: next table must be square");
    }
#endif
    using Wide = FloydWarshallWide;
    const auto suffix = distances[v];
    const auto back = suffix[u];
    const bool repeatable = back != inf && (back == -inf || Wide{back} + Wide{weight} < Wide{0});
    bool negative = false;
    for (std::size_t i = 0; i < n; ++i)
    {
        auto &row = distances[i];
        const auto prefix = row[u];
        if (prefix != inf)
        {
            auto *path = next == nullptr ? nullptr : (*next)[i].data();
            const int following = path != nullptr && i != u ? path[u] : to;
            const auto through = Wide{prefix} + Wide{weight};
            for (std::size_t j = 0; j < n; ++j)
            {
                if (suffix[j] == inf || row[j] == -inf)
                    continue;
                if (repeatable || prefix == -inf || suffix[j] == -inf)
                {
                    row[j] = -inf;
                    if (path != nullptr)
                        path[j] = -1;
                    continue;
                }
                const auto candidate = through + Wide{suffix[j]};
                if (row[j] == inf || candidate < Wide{row[j]})
                {
                    if (!(Wide{-inf} < candidate) || !(candidate < Wide{inf}))
                        throw std::overflow_error("FloydWarshallAddEdge: finite distance collides with INF/-INF");
                    row[j] = static_cast<std::int64_t>(candidate);
                    if (path != nullptr)
                        path[j] = following;
                }
            }
        }
        negative |= row[i] < 0;
    }
    return negative;
}

} // namespace reinsirk::detail

inline bool FloydWarshall(std::vector<std::vector<std::int64_t>> &distances,
                          std::int64_t inf = (std::int64_t{1} << 60))
{
    if (inf <= 0) throw std::invalid_argument("FloydWarshall: inf must be positive");
    if (inf != kInf) return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FloydWarshallImpl<false, false, true>(distances, nullptr, inf);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__)) && !(defined(__clang__) && defined(__AVX2__))
#if defined(__clang__)
    constexpr std::size_t threshold = 32;
#else
    constexpr std::size_t threshold = 8;
#endif
    if (distances.size() >= threshold && __builtin_cpu_supports("avx2")) {
        return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FloydWarshallVectorized<false>(distances, nullptr);
    }
#endif
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FloydWarshallImpl<false>(distances, nullptr);
}

inline bool FloydWarshall(std::vector<std::vector<std::int64_t>> &distances,
                          std::vector<std::vector<int>> &next,
                          std::int64_t inf = (std::int64_t{1} << 60))
{
    if (inf <= 0) throw std::invalid_argument("FloydWarshall: inf must be positive");
    if (inf != kInf) return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FloydWarshallImpl<true, false, true>(distances, &next, inf);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
#if defined(__clang__)
    constexpr std::size_t threshold = 16;
#else
    constexpr std::size_t threshold = 8;
#endif
    if (distances.size() >= threshold && __builtin_cpu_supports("avx2")) {
        return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FloydWarshallVectorized<true>(distances, &next);
    }
#endif
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FloydWarshallImpl<true>(distances, &next);
}

inline bool FloydWarshallAddEdge(std::vector<std::vector<std::int64_t>> &distances,
                                 int from, int to, std::int64_t weight, std::int64_t inf = kInf)
{
    return detail::FloydWarshallAddEdgeImpl(distances, nullptr, from, to, weight, inf);
}

inline bool FloydWarshallAddEdge(std::vector<std::vector<std::int64_t>> &distances,
                                 std::vector<std::vector<int>> &next,
                                 int from, int to, std::int64_t weight, std::int64_t inf = kInf)
{
    return detail::FloydWarshallAddEdgeImpl(distances, &next, from, to, weight, inf);
}

inline std::vector<int> FloydWarshallPath(const std::vector<std::vector<int>> &next,
                                        int from, int to)
{
    const std::size_t n = next.size();
#ifndef SKIP_RUNTIME_CHECKS
    if (from < 0 || to < 0 || static_cast<std::size_t>(from) >= n || static_cast<std::size_t>(to) >= n)
        throw std::out_of_range("FloydWarshallPath: invalid vertex");
#endif
    std::vector<int> path;
    const auto target = static_cast<std::size_t>(to);
    for (std::size_t steps = 0; steps <= n; ++steps)
    {
        const auto current = static_cast<std::size_t>(from);
#ifndef SKIP_RUNTIME_CHECKS
        if (next[current].size() != n)
            throw std::invalid_argument("FloydWarshallPath: table must be square");
#endif
        const int following = next[current][target];
        if (following == -1)
            return {};
        path.push_back(from);
        if (from == to)
            return path;
#ifndef SKIP_RUNTIME_CHECKS
        if (following < 0 || static_cast<std::size_t>(following) >= n)
            throw std::out_of_range("FloydWarshallPath: invalid next vertex");
#endif
        from = following;
    }
    throw std::invalid_argument("FloydWarshallPath: cyclic next table");
}
#endif

#ifndef SIRKIT_INCREMENTAL_APSP_DEFINED
#define SIRKIT_INCREMENTAL_APSP_DEFINED

namespace detail
{
inline constexpr std::int64_t IncrementalAPSPUnreachable(int vertices) noexcept
{
    // 非負重みの最短路は単純路を選べるので、辺は高々vertices-1本。
    const auto bound = static_cast<std::uint64_t>(std::max(1, vertices) - 1) *
                       std::numeric_limits<std::uint32_t>::max();
    return bound < static_cast<std::uint64_t>(kInf) ? kInf : std::numeric_limits<std::int64_t>::max();
}
}

struct IncrementalAPSPEdge
{
    int from, to;
    std::uint32_t weight;
};

class IncrementalAPSP
{
public:
    explicit IncrementalAPSP(int n, std::span<const IncrementalAPSPEdge> edges = {}, bool undirected = false)
        : undirected_(undirected)
    {
        if (n < 0)
        {
            throw std::invalid_argument("incremental APSP: negative vertex count");
        }
        absent_ = detail::IncrementalAPSPUnreachable(n);
        distance_.assign(n, std::vector<std::int64_t>(n, absent_));
        columns_.resize(n);
        has_incoming_.resize(n);
        if (edges.empty())
        {
            for (int u = 0; u < n; ++u)
            {
                distance_[u][u] = 0;
            }
            return;
        }
        build_nearest(edges);
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return distance_.size();
    }

    void add_edge(int from, int to, std::uint32_t weight)
    {
        check_vertex(from);
        check_vertex(to);
        if (distance_[from][to] <= weight)
        {
            return;
        }
        if (undirected_)
        {
            add_undirected(from, to, weight);
        }
        else
        {
            add_arc(from, to, weight);
        }
    }

    [[nodiscard]] std::optional<std::int64_t> distance(int from, int to) const
    {
        check_vertex(from);
        check_vertex(to);
        const auto value = distance_[from][to];
        if (value == absent_)
        {
            return std::nullopt;
        }
        return value;
    }

private:
    struct Arc
    {
        int to = -1;
        std::uint32_t weight = 0;
    };
    std::int64_t absent_ = kInf;
    bool undirected_;
    std::vector<std::vector<std::int64_t>> distance_;
    std::vector<int> columns_;
    std::vector<bool> has_incoming_;

    bool prefer_descending(std::span<const IncrementalAPSPEdge> edges)
    {
        const int n = static_cast<int>(size());
        if (undirected_ || edges.size() >= static_cast<std::uint64_t>(n) * n / 4)
        {
            return false;
        }
        // 中継点 k までの距離が有限の行を数える。降順で直通以外の行を調べるのは
        // k より大きい頂点から k に入る辺がある場合だけ。入辺の印は構築後も使える。
        std::uint64_t upper = static_cast<std::uint64_t>(n) + edges.size();
        std::fill(columns_.begin(), columns_.end(), n);
        for (const auto &[u, v, weight] : edges)
        {
            if (u < v)
            {
                columns_[u] = std::min(columns_[u], v);
            }
            if (u > v && !has_incoming_[v])
            {
                has_incoming_[v] = true;
                upper += size();
            }
        }
        // 昇順では番号が増え続ける経路上の全頂点を中継点として調べる。
        // 各始点から1本ずつたどったときの長さを足し、行数の下界を求める。
        std::uint64_t lower = 0;
        for (int u = n - 1; u >= 0; --u)
        {
            const int v = columns_[u];
            columns_[u] = v == n ? 0 : columns_[v] + 1;
            lower += static_cast<std::uint64_t>(columns_[u]);
        }
        return lower > 2 * upper;
    }

    void reset_rows()
    {
        for (std::size_t u = 0; u < size(); ++u)
        {
            // 部分グラフで埋めた行だけ、追加候補の印も含めて元に戻す。
            if (distance_[u][u] == 0)
            {
                std::fill(distance_[u].begin(), distance_[u].end(), absent_);
            }
            distance_[u][u] = 0;
        }
    }

    bool try_incoming(std::span<const IncrementalAPSPEdge> edges)
    {
        // 出辺が多くても、逆向きなら行き先が高々1つになる場合がある。
        std::vector<Arc> incoming(size());
        for (const auto &[u, v, weight] : edges)
        {
            if (u == v)
            {
                continue;
            }
            auto &arc = incoming[v];
            if (arc.to >= 0 && arc.to != u)
            {
                return false;
            }
            if (arc.to < 0 || weight < arc.weight)
            {
                arc = {u, weight};
            }
        }
        reset_rows();
        for (int v = 0; v < static_cast<int>(size()); ++v)
        {
            has_incoming_[v] = incoming[v].to >= 0;
            // 終点を固定し、先行頂点をたどって列を埋める。閉路では2度目の訪問で止まる。
            int u = v;
            while (incoming[u].to >= 0 && distance_[incoming[u].to][v] == absent_)
            {
                const auto [p, weight] = incoming[u];
                distance_[p][v] = distance_[u][v] + weight;
                u = p;
            }
        }
        return true;
    }

    void build_floyd(std::span<const Arc> nearest, std::span<const IncrementalAPSPEdge> pending,
                     std::span<const IncrementalAPSPEdge> edges, std::size_t first, bool extended)
    {
        const int n = static_cast<int>(size());
        const bool reverse = prefer_descending(edges);
        // 判定済みの辺が少ないときは完全グラフ用の高速化を保つ。
        // 拡張した森の辺や降順を選ぶ根拠の経路も、元の辺を残せば欠けない。
        if (!reverse && !extended && first >= edges.size() / 2)
        {
            edges = edges.subspan(first);
        }
        reset_rows();
        const auto insert = [&](int u, int v, std::int64_t w)
        {
            has_incoming_[v] = true;
            if (reverse)
            {
                u = n - 1 - u;
                v = n - 1 - v;
            }
            distance_[u][v] = std::min(distance_[u][v], w);
            if (undirected_)
            {
                has_incoming_[u] = true;
                distance_[v][u] = std::min(distance_[v][u], w);
            }
        };
        // すでに最軽辺の経路で置き換えた辺は、ここでも省ける。
        for (int u = 0; u < n; ++u)
        {
            if (nearest[u].to >= 0)
            {
                insert(u, nearest[u].to, nearest[u].weight);
            }
        }
        for (const auto &[u, v, weight] : pending)
        {
            insert(u, v, weight);
        }
        for (const auto &[u, v, weight] : edges)
        {
            insert(u, v, weight);
        }
        FloydWarshall(distance_, absent_);
        if (reverse)
        {
            std::reverse(distance_.begin(), distance_.end());
            for (auto &row : distance_)
            {
                std::reverse(row.begin(), row.end());
            }
        }
    }

    using Forest = std::vector<std::vector<Arc>>;

    bool build_forest(std::span<const Arc> nearest, std::span<const IncrementalAPSPEdge> edges, Forest &forest)
    {
        const int n = static_cast<int>(size());
        forest.resize(n);
        int components = n;
        // columns_ を一時的に連結成分の親配列に使う。
        for (int u = 0; u < n; ++u)
        {
            columns_[u] = u;
        }
        const auto root = [&](int u)
        {
            while (columns_[u] != u)
            {
                columns_[u] = columns_[columns_[u]];
                u = columns_[u];
            }
            return u;
        };
        const auto link = [&](int u, int v, std::uint32_t weight)
        {
            const int a = root(u), b = root(v);
            if (a != b)
            {
                columns_[a] = b;
                forest[u].push_back({v, weight});
                forest[v].push_back({u, weight});
                --components;
            }
        };
        // 同じ重みなら入力順。閉路でこの順序が最大の辺は両端で選ばれず、森になる。
        for (int u = 0; u < n; ++u)
        {
            const auto [v, weight] = nearest[u];
            if (v >= 0)
            {
                link(u, v, weight);
            }
        }
        // その森に別成分を結ぶ辺を加える。木の上では重みを足すだけで距離が決まる。
        const int initial = components;
        for (const auto &[u, v, weight] : edges)
        {
            if (components == 1)
            {
                break;
            }
            link(u, v, weight);
        }
        return initial != components;
    }

    void build_row(int s, std::span<const Arc> nearest, const Forest &forest)
    {
        auto &row = distance_[s];
        row[s] = 0;
        if (!undirected_)
        {
            // 各頂点の行き先は高々1つ。閉路では2度目の訪問を打ち切る。
            int u = s;
            while (nearest[u].to >= 0 && row[nearest[u].to] == absent_)
            {
                const auto [v, weight] = nearest[u];
                row[v] = row[u] + weight;
                u = v;
            }
            return;
        }
        columns_[0] = s;
        int count = 1;
        for (int i = 0; i < count; ++i)
        {
            const int u = columns_[i];
            for (const auto [v, weight] : forest[u])
            {
                if (row[v] == absent_)
                {
                    row[v] = row[u] + weight;
                    columns_[count++] = v;
                }
            }
        }
    }

    void build_nearest(std::span<const IncrementalAPSPEdge> edges)
    {
        const int n = static_cast<int>(size());
        std::vector<Arc> nearest(n);
        const auto consider = [&](int from, int to, std::uint32_t weight)
        {
            auto &arc = nearest[from];
            if (arc.to < 0 || weight < arc.weight)
            {
                arc = {to, weight};
            }
        };
        for (const auto &[u, v, weight] : edges)
        {
            check_vertex(u);
            check_vertex(v);
            if (u == v)
            {
                continue;
            }
            consider(u, v, weight);
            if (undirected_)
            {
                consider(v, u, weight);
            }
        }

        Forest forest;
        const bool extended = undirected_ && build_forest(nearest, edges, forest);
        // 必要になった行だけ計算する。追加候補が多ければ全行を埋める前に切り替える。
        const auto limit = std::max<std::size_t>(1, size() / (undirected_ ? 16 : 8));
        // 疎な無向グラフなら全候補を残しても O(n) 本。少数の近道だけで切り替えない。
        const bool sparse_undirected = undirected_ && edges.size() <= size() + size() / 2;
        std::vector<IncrementalAPSPEdge> pending;
        std::vector<std::int64_t> saved;
        pending.reserve(limit);
        saved.reserve(limit);
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            auto [u, v, weight] = edges[i];
            if (undirected_ && u > v)
            {
                std::swap(u, v);
            }
            if (nearest[u].to == v || (undirected_ && nearest[v].to == u))
            {
                continue;
            }
            if (distance_[u][u] == absent_)
            {
                build_row(u, nearest, forest);
            }
            // 計算済みの行に限り、負の値で同じ端点の候補番号を記録する。
            // 符号なしで比較すれば、記録済みの候補は必ず次の重み比較に進む。
            auto &upper = distance_[u][v];
            if (static_cast<std::uint64_t>(upper) <= weight)
            {
                continue;
            }
            if (upper < 0)
            {
                auto &best = pending[static_cast<std::size_t>(-upper - 1)].weight;
                best = std::min(best, weight);
            }
            else
            {
                if (pending.size() == limit && !sparse_undirected)
                {
                    if (!undirected_ && edges.size() <= size() && try_incoming(edges))
                    {
                        return;
                    }
                    build_floyd(nearest, pending, edges, i, extended);
                    return;
                }
                pending.push_back({u, v, weight});
                saved.push_back(upper);
                upper = -static_cast<std::int64_t>(pending.size());
            }
        }
        for (std::size_t i = 0; i < pending.size(); ++i)
        {
            distance_[pending[i].from][pending[i].to] = saved[i];
        }
        for (int u = 0; u < n; ++u)
        {
            if (distance_[u][u] == absent_)
            {
                build_row(u, nearest, forest);
            }
            if (nearest[u].to >= 0)
            {
                // 無向なら辺を持つ各頂点 u が、自分に入る向きの辺も1本選んでいる。
                has_incoming_[undirected_ ? u : nearest[u].to] = true;
            }
        }
        // 短縮幅の大きい辺から追加する。同じ端点の多重辺なら最も軽い辺が先になる。
        std::ranges::sort(pending, {}, [&](const IncrementalAPSPEdge &edge)
        {
            return static_cast<std::int64_t>(edge.weight) - distance_[edge.from][edge.to];
        });
        for (const auto &[u, v, weight] : pending)
        {
            add_edge(u, v, weight);
        }
    }

    void check_vertex([[maybe_unused]] int vertex) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || static_cast<std::size_t>(vertex) >= size())
        {
            throw std::out_of_range("incremental APSP: vertex out of range");
        }
#endif
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
    [[gnu::target("avx2")]]
    static std::size_t relax_avx2(std::span<std::int64_t> row, std::span<const std::int64_t> suffix,
                                  std::size_t first, std::size_t last, std::int64_t prefix) noexcept
    {
        const auto cost = _mm256_set1_epi64x(prefix);
        for (; first + 4 <= last; first += 4)
        {
            auto *out = reinterpret_cast<__m256i *>(row.data() + first);
            const auto old = _mm256_loadu_si256(out);
            const auto tail = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(suffix.data() + first));
            // 和は符号付き64ビットを超え得る。非負の2数の差なら必ず収まる。
            const auto improve = _mm256_cmpgt_epi64(_mm256_sub_epi64(old, cost), tail);
            const auto next = _mm256_blendv_epi8(old, _mm256_add_epi64(cost, tail), improve);
            _mm256_storeu_si256(out, next);
        }
        return first;
    }
#endif

    static void relax_span(std::span<std::int64_t> row, std::span<const std::int64_t> suffix,
                           std::size_t first, std::size_t last, std::uint64_t prefix) noexcept
    {
        for (auto j = first; j < last; ++j)
        {
            const auto candidate = prefix + static_cast<std::uint64_t>(suffix[j]);
            row[j] = static_cast<std::int64_t>(std::min<std::uint64_t>(row[j], candidate));
        }
    }

    // 候補は昇順または降順。全行に共通の走査方法を決めてから、各行を更新する。
    template <class Rows>
    static void relax_columns(std::span<const int> columns, std::span<const std::int64_t> suffix, Rows each_row)
    {
        const auto [lo, hi] = std::minmax(columns.front(), columns.back());
        const auto width = static_cast<std::size_t>(hi - lo + 1);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
        // 4列ずつ2回以上まとめて比較できるなら、候補間の列も含めて連続して読む。
        if (width >= 8 && width <= 2 * columns.size() && __builtin_cpu_supports("avx2"))
        {
            each_row([&](auto &row, std::uint64_t prefix)
            {
                const auto first = relax_avx2(row, suffix, lo, hi + 1, static_cast<std::int64_t>(prefix));
                relax_span(row, suffix, first, hi + 1, prefix);
            });
            return;
        }
#endif
        if (width == columns.size())
        {
            each_row([&](auto &row, std::uint64_t prefix)
            {
                relax_span(row, suffix, lo, hi + 1, prefix);
            });
            return;
        }
        each_row([&](auto &row, std::uint64_t prefix)
        {
            for (const int j : columns)
            {
                const auto candidate = prefix + static_cast<std::uint64_t>(suffix[j]);
                row[j] = static_cast<std::int64_t>(std::min<std::uint64_t>(row[j], candidate));
            }
        });
    }

    void add_undirected(int from, int to, std::int64_t weight)
    {
        if (!has_incoming_[from] || !has_incoming_[to])
        {
            // 孤立点を結ぶときに変わるのは、その点を端点とする距離だけ。
            if (has_incoming_[from])
            {
                std::swap(from, to);
            }
            if (!has_incoming_[to])
            {
                distance_[from][to] = distance_[to][from] = weight;
            }
            else
            {
                const auto &suffix = distance_[to];
                auto &row = distance_[from];
                for (std::size_t j = 0; j < size(); ++j)
                {
                    // suffix[from] を書き換えた後でも対角成分は必ず比較で落ちる。
                    if (suffix[j] < row[j] - weight)
                    {
                        row[j] = distance_[j][from] = suffix[j] + weight;
                    }
                }
            }
            has_incoming_[from] = has_incoming_[to] = true;
            return;
        }
        const auto &a = distance_[from], &b = distance_[to];
        // 両側の候補は重ならない。両端から詰めれば n 要素で収まる。
        std::size_t count = 0, start = size();
        for (std::size_t i = 0; i < size(); ++i)
        {
            if (a[i] < b[i] - weight)
            {
                columns_[count++] = static_cast<int>(i);
            }
            else if (b[i] < a[i] - weight)
            {
                columns_[--start] = static_cast<int>(i);
            }
        }
        // 変化するのは左側と右側を結ぶ距離だけ。a[i] と b[j] は最後まで変わらない。
        const std::span<const int> left(columns_.data(), count), right(columns_.data() + start, size() - start);
        relax_columns(right, b, [&](auto relax)
        {
            for (const int i : left)
            {
                relax(distance_[i], static_cast<std::uint64_t>(a[i] + weight));
            }
        });
        relax_columns(left, a, [&](auto relax)
        {
            for (const int j : right)
            {
                relax(distance_[j], static_cast<std::uint64_t>(b[j] + weight));
            }
        });
    }

    void add_arc(int from, int to, std::int64_t weight)
    {
        has_incoming_[to] = true;
        // 非負重みではtoから出る最短路は変わらない。suffixの行は読み取り専用で使える。
        const auto &suffix = distance_[to];
        if (!has_incoming_[from])
        {
            relax_span(distance_[from], suffix, 0, size(), static_cast<std::uint64_t>(weight));
            return;
        }
        const auto &source = distance_[from];
        // d(from,j)が新しい辺で縮まらない列は、どの始点からも縮まらない。
        std::size_t count = 0;
        for (std::size_t j = 0; j < source.size(); ++j)
        {
            if (suffix[j] < source[j] - weight)
            {
                columns_[count++] = static_cast<int>(j);
            }
        }
        // 新しい辺はd(from,to)を縮めるため、少なくともtoが候補に入る。
        if (count == 1)
        {
            for (auto &row : distance_)
            {
                if (row[from] < row[to] - weight)
                {
                    row[to] = row[from] + weight;
                }
            }
            return;
        }
        relax_columns({columns_.data(), count}, suffix, [&](auto relax)
        {
            for (auto &row : distance_)
            {
                if (row[from] < row[to] - weight)
                {
                    relax(row, static_cast<std::uint64_t>(row[from] + weight));
                }
            }
        });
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
#include <vector>

int main()
{
    struct Query
    {
        int type{}, first{}, second{};
    };
    int n{}, m{}, q{};
    verify_in >> n >> m >> q;
    std::vector<sirkit::IncrementalAPSPEdge> edges(m);
    for (auto &[u, v, w] : edges)
    {
        verify_in >> u >> v >> w;
        --u;
        --v;
    }
    std::vector<Query> queries(q);
    std::vector<bool> closed(m);
    for (auto &[type, first, second] : queries)
    {
        verify_in >> type >> first;
        --first;
        if (type == 1)
        {
            closed[first] = true;
        }
        else
        {
            verify_in >> second;
            --second;
        }
    }
    std::vector<sirkit::IncrementalAPSPEdge> remaining;
    remaining.reserve(m);
    for (int id = 0; id < m; ++id)
    {
        if (!closed[id])
        {
            remaining.push_back(edges[id]);
        }
    }
    sirkit::IncrementalAPSP distances(n, remaining, true);
    std::vector<std::int64_t> answers;
    answers.reserve(q);
    for (auto it = queries.rbegin(); it != queries.rend(); ++it)
    {
        const auto [type, first, second] = *it;
        if (type == 1)
        {
            const auto edge = edges[first];
            distances.add_edge(edge.from, edge.to, edge.weight);
        }
        else
        {
            answers.push_back(distances.distance(first, second).value_or(-1));
        }
    }
    for (auto it = answers.rbegin(); it != answers.rend(); ++it)
    {
        verify_out << *it << '\n';
    }
}
