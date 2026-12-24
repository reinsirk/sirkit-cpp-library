#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 2be385697f9dc07dbca8a9f2d638752e21904b852032b4359909731b3b461334
// Verify: https://atcoder.jp/contests/arc037/tasks/arc037_c
// Submission: https://atcoder.jp/contests/arc037/submissions/81617436

// Library: Algorithm/Sorted_Matrix_Selection.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（Mirzaian–Arjomandi の選択法）: https://doi.org/10.1016/0020-0190(85)90123-1
// 参考（間引きによる順位の評価）: https://chaoxu.prof/posts/2014-04-02-selection-in-a-sorted-matrix.html
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/sorted_matrix_selection.md
//
// API一覧
// sorted_matrix_select(h,w,rank,at,less={}): 全マスを重複込みで並べたときの0始まりのrank番目を返す。範囲外はnullopt。
// sorted_matrix_equal_range(h,w,value,at,less={}): valueと同値のマスが占める半開区間を返す。
// at(i,j)は0始まり。各行と各列はlessの順に整列済みとする。各辺長はUINT32_MAX以下。
// 参照・比較・コピーが定数時間なら最悪O(h+w+1)時間。追加領域は選択がO(h+w+1)、順位区間がO(1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SORTED_MATRIX_SELECTION_DEFINED
#define SIRKIT_SORTED_MATRIX_SELECTION_DEFINED
namespace detail {
inline std::uint64_t sorted_matrix_size(std::size_t h, std::size_t w)
{
#ifndef SKIP_RUNTIME_CHECKS
    constexpr auto limit = std::numeric_limits<std::uint32_t>::max();
    if (h > limit || w > limit) throw std::length_error("sorted matrix too large");
#endif
    return std::uint64_t(h) * w;
}

template<class It, class Less>
void matrix_nth(It first, It last, It nth, std::size_t budget, Less &less)
{
    using T = std::iter_value_t<It>;
    while (last - first > 24)
    {
        const auto n = static_cast<std::size_t>(last - first);
        It out = first;
        if (budget >= n)
        {
            budget -= n;
            It mid = first + n / 2;
            if (less(*mid, *first)) std::iter_swap(mid, first);
            if (less(last[-1], *mid)) std::iter_swap(last - 1, mid);
            if (less(*mid, *first)) std::iter_swap(mid, first);
            out = mid;
        }
        else
        {
            // A bad series of cheap pivots cannot spend more than the initial budget.
            for (auto group = first; last - group >= 5; group += 5)
            {
                std::sort(group, group + 5, std::ref(less));
                std::iter_swap(out++, group + 2);
            }
            auto mid = first + (out - first) / 2;
            matrix_nth(first, out, mid, 0, less);
            out = mid;
        }
        const T pivot = *out;
        auto lo = std::partition(first, last, [&](const T &x) { return less(x, pivot); });
        if (nth < lo)
        {
            last = lo;
            continue;
        }
        auto hi = std::partition(lo, last, [&](const T &x) { return !less(pivot, x); });
        if (nth < hi) return;
        first = hi;
    }
    std::sort(first, last, std::ref(less));
}
} // namespace detail

template<class At, class Less = std::less<>>
auto sorted_matrix_select(std::size_t h, std::size_t w, std::uint64_t rank, At &&at, Less less = {})
    -> std::optional<std::decay_t<decltype(at(h, w))>>
{
    using T = std::decay_t<decltype(at(h, w))>;
    using Size = std::uint64_t;
    const Size count = detail::sorted_matrix_size(h, w);
    if (rank >= count) return std::nullopt;

    // The nearest corner contains a rectangle with the same rank from that end.
    const Size back = count - 1 - rank;
    const auto side = std::min(rank, back) + 1;
    const auto rows = std::min<Size>(h, side), cols = std::min<Size>(w, side);
    const auto top = rank > back ? h - rows : 0;
    const auto left = rank > back ? w - cols : 0;
    if (rank > back) rank = rows * cols - 1 - back;
    // A constant row (or column) certifies the entire corresponding rank block.
    const auto row = top + rank / cols, col = left + rank / rows;
    if (!less(at(row, left), at(row, left + cols - 1))) return at(row, left);
    if (!less(at(top, col), at(top + rows - 1, col))) return at(top, col);
    const bool flip = rows > cols;

    std::vector<T> candidates;
    auto solve = [&](auto &self, Size m, Size n, Size a, Size b, Size di, Size dj) -> std::pair<T, T> {
        auto cell = [&](Size i, Size j) -> T {
            return flip ? at(top + j * dj, left + i * di) : at(top + i * di, left + j * dj);
        };
        if (m == 1) return {cell(0, a), cell(0, b)};
        const bool wide = n >= 2 * m;
        const auto p = wide ? m : (m + 1) / 2, q = (n + 1) / 2;
        // For any threshold, area*s - loss <= t <= area*s (sample count s, full count t).
        const auto loss = wide ? m : 2 * (p + q) - 1;
        const Size area = wide ? 2 : 4;
        const auto upper = (b + loss) / area;
        auto [lo, hi] = self(self, p, q, a / area, std::min(upper, p * q - 1), wide ? di : 2 * di, 2 * dj);
        if (upper >= p * q) hi = cell(m - 1, n - 1);
        if (!less(lo, hi)) return {lo, lo};

        candidates.clear();
        // Reuse one buffer on the way up. Avoid a full-size allocation if
        // many values coincide or the implicit matrix is extremely large.
        if (!candidates.capacity()) candidates.reserve(std::min<Size>(3 * std::min(rows, cols), 1 << 20));
        Size before = 0, l = n, r = n;
        const Size block = n / m;
        if (block >= 8)
        {
            for (Size i = 0; i < m; ++i)
            {
                auto boundary = [&](Size end, auto before_cut) {
                    while (end > block && !before_cut(cell(i, end - block - 1))) end -= block;
                    Size start = end > block ? end - block : 0;
                    while (start < end)
                    {
                        const Size mid = (start + end) / 2;
                        if (before_cut(cell(i, mid))) start = mid + 1;
                        else end = mid;
                    }
                    return end;
                };
                l = boundary(l, [&](const T &v) { return !less(lo, v); });
                r = boundary(r, [&](const T &v) { return less(v, hi); });
                before += l;
                for (Size j = l; j < r; ++j) candidates.push_back(cell(i, j));
            }
        }
        else
        {
            for (Size i = 0; i < m; ++i)
            {
                while (r && !less(cell(i, r - 1), hi)) --r;
                l = r;
                while (l)
                {
                    T v = cell(i, l - 1);
                    if (!less(lo, v)) break;
                    candidates.push_back(std::move(v));
                    --l;
                }
                before += l;
            }
        }
        auto finish = [&](auto select) {
            auto pick = [&](Size k) -> T {
                if (k < before) return lo;
                if (k - before >= candidates.size()) return hi;
                return select(static_cast<std::size_t>(k - before));
            };
            const T first = pick(a);
            return std::pair<T, T>{first, a == b ? first : pick(b)};
        };

        if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool> && std::is_same_v<Less, std::less<>>)
        {
            if (candidates.size() >= 768)
            {
                // One radix pass narrows both selections. Subtraction in U also
                // measures the distance correctly across the signed zero.
                using U = std::make_unsigned_t<T>;
                const int shift = std::max(0, int(std::bit_width(U(U(hi) - U(lo)))) - 9);
                auto key = [&](T value) -> std::size_t { return U(U(value) - U(lo)) >> shift; };
                std::array<std::size_t, 512> frequency{};
                for (T v : candidates) ++frequency[key(v)];
                return finish([&](std::size_t k) {
                    std::size_t digit = 0;
                    while (frequency[digit] <= k) k -= frequency[digit++];
                    if (!shift) return T(U(U(lo) + digit));
                    auto first = candidates.begin();
                    auto last = std::partition(first, candidates.end(), [&](T v) { return key(v) == digit; });
                    detail::matrix_nth(first, last, first + k, 3 * frequency[digit], less);
                    return candidates[k];
                });
            }
        }
        auto first = candidates.begin();
        return finish([&](std::size_t k) -> T {
            const auto nth = candidates.begin() + k;
            detail::matrix_nth(first, candidates.end(), nth, 3 * (candidates.end() - first), less);
            first = nth + 1;
            return *nth;
        });
    };
    return solve(solve, std::min(rows, cols), std::max(rows, cols), rank, rank, 1, 1).first;
}

template<class T, class At, class Less = std::less<>>
std::pair<std::uint64_t, std::uint64_t> sorted_matrix_equal_range(
    std::size_t h, std::size_t w, const T &value, At &&at, Less less = {})
{
    if (!detail::sorted_matrix_size(h, w)) return {};
    std::size_t l = w, r = w;
    std::uint64_t first = 0, last = 0;
    for (std::size_t i = 0; i < h; ++i)
    {
        while (l && !less(at(i, l - 1), value)) --l;
        while (r > l && less(value, at(i, r - 1))) --r;
        first += l;
        last += r;
    }
    return {first, last};
}
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


// Library: Algorithm/Small_Sort.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（ビトニックマージ）: https://doi.org/10.1145/1468075.1468121
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/small_sort.md
//
// API一覧
// sort_int32(values): int32_t の可変 span を昇順に整列する。空でもよい。
// 256要素までは small_sort、長い列は上位桁で分割する。O(n+1) 時間・追加領域。
// small_sort(values): int32_t の可変 span を昇順に整列する。空でもよい。
// 8〜256要素は対応環境で AVX2 を使い、それ以外は標準C++で整列する。時間 O(n log(n+1)+1)、追加領域 O(log(n+1)+1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <memory>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>

#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#endif

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SMALL_SORT_DEFINED
#define SIRKIT_SMALL_SORT_DEFINED
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
namespace detail::small_sort_avx2 {
using V = __m256i;

[[gnu::target("avx2")]] inline void split(V& x, V& y) {
    V lo = _mm256_min_epi32(x, y);
    y = _mm256_max_epi32(x, y);
    x = lo;
}

template<int Mask>
[[gnu::target("avx2")]] inline V select(V x, V y) {
    split(x, y);
    return _mm256_blend_epi32(x, y, Mask);
}

[[gnu::target("avx2")]] inline V reverse(V x) {
    return _mm256_permutevar8x32_epi32(x, _mm256_setr_epi32(7, 6, 5, 4, 3, 2, 1, 0));
}

// レジスタ内に残った山形の列を距離4、2、1の順に分割する。
[[gnu::target("avx2")]] inline V finish(V x) {
    x = select<0xf0>(x, _mm256_permute2x128_si256(x, x, 1));
    x = select<0xcc>(x, _mm256_shuffle_epi32(x, 0x4e));
    return select<0xaa>(x, _mm256_shuffle_epi32(x, 0xb1));
}

[[gnu::target("avx2")]] inline V sort_eight(V x) {
    x = select<0xaa>(x, _mm256_shuffle_epi32(x, 0xb1));
    x = select<0xcc>(x, _mm256_shuffle_epi32(x, 0x1b));
    x = select<0xaa>(x, _mm256_shuffle_epi32(x, 0xb1));
    x = select<0xf0>(x, reverse(x));
    x = select<0xcc>(x, _mm256_shuffle_epi32(x, 0x4e));
    return select<0xaa>(x, _mm256_shuffle_epi32(x, 0xb1));
}

[[gnu::target("avx2")]] inline void transpose(V* a) {
    V b[8], c[8];
    for (int i = 0; i < 8; i += 2) {
        b[i] = _mm256_unpacklo_epi32(a[i], a[i+1]);
        b[i+1] = _mm256_unpackhi_epi32(a[i], a[i+1]);
    }
    for (int i : {0, 4}) {
        for (int j = 0; j < 2; ++j) {
            c[i+2*j] = _mm256_unpacklo_epi64(b[i+j], b[i+j+2]);
            c[i+2*j+1] = _mm256_unpackhi_epi64(b[i+j], b[i+j+2]);
        }
    }
    for (int i = 0; i < 4; ++i) {
        a[i] = _mm256_permute2x128_si256(c[i], c[i+4], 0x20);
        a[i+4] = _mm256_permute2x128_si256(c[i], c[i+4], 0x31);
    }
}

// 8列に同じ19個の比較器を適用し、各列を連続した8要素に戻す。
[[gnu::target("avx2")]] inline void columns(V* a) {
    split(a[0], a[2]); split(a[1], a[3]); split(a[4], a[6]); split(a[5], a[7]);
    split(a[0], a[4]); split(a[1], a[5]); split(a[2], a[6]); split(a[3], a[7]);
    split(a[0], a[1]); split(a[2], a[3]); split(a[4], a[5]); split(a[6], a[7]);
    split(a[2], a[4]); split(a[3], a[5]);
    split(a[1], a[4]); split(a[3], a[6]);
    split(a[1], a[2]); split(a[3], a[4]); split(a[5], a[6]);
    transpose(a);
}

// 後半を反転し、対応する要素を比較するたびに比較距離を半分にする。
template<int Half>
[[gnu::target("avx2")]] inline void merge(V* a) {
    V back[Half];
    for (int i = 0; i < Half; ++i) back[i] = reverse(a[2*Half-1-i]);
    for (int i = 0; i < Half; ++i) {
        split(a[i], back[i]);
        a[i+Half] = back[i];
    }
    for (int d=Half/2; d; d /= 2)
        for (int base = 0; base<2*Half; base+=2*d)
            for (int j = 0; j < d; ++j) split(a[base+j], a[base+j+d]);
    for (int i = 0; i < 2*Half; ++i) a[i] = finish(a[i]);
}

// 8本そろうブロックは列を並列に整列し、転置後に隣接する昇順列を併合する。
template<int Count>
[[gnu::target("avx2")]] inline void sort_vectors(V* a) {
    if constexpr (Count > 8) {
        sort_vectors<Count/2>(a);
        sort_vectors<Count/2>(a+Count/2);
        merge<Count/2>(a);
    } else {
        if constexpr (Count == 8) columns(a);
        else for (int i = 0; i < Count; ++i) a[i] = sort_eight(a[i]);
        if constexpr (Count >= 2)
            for (int i = 0; i < Count; i += 2) merge<1>(a+i);
        if constexpr (Count >= 4)
            for (int i = 0; i < Count; i += 4) merge<2>(a+i);
        if constexpr (Count == 8) merge<4>(a);
    }
}

// n は (N/2, N]。末尾の有効なレーンだけを読み書きする。
template<int N>
[[gnu::target("avx2")]] inline void padded(std::span<std::int32_t> values) {
    auto* p = values.data();
    const int n = static_cast<int>(values.size());
    V a[N/8];
    const V mask = _mm256_cmpgt_epi32(_mm256_set1_epi32(n%8),
                                      _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7));
    const V high = _mm256_set1_epi32(std::numeric_limits<std::int32_t>::max());
    for (int i = 0; i < N/8; ++i) {
        if (i < N/16 || n >= 8*i+8)
            a[i] = _mm256_loadu_si256(reinterpret_cast<const V*>(p+8*i));
        else if (n > 8*i)
            a[i] = _mm256_blendv_epi8(high, _mm256_maskload_epi32(values.data()+8*i, mask), mask);
        else
            a[i] = high;
    }
    sort_vectors<N/8>(a);
    for (int i = 0; i < N/8; ++i) {
        if (i < N/16 || n >= 8*i+8)
            _mm256_storeu_si256(reinterpret_cast<V*>(p+8*i), a[i]);
        else if (n > 8*i)
            _mm256_maskstore_epi32(values.data()+8*i, mask, a[i]);
    }
}

// 先頭と末尾から8要素ずつ読み、重なる入力は片側でだけ数える。
// 出力も同じ位置へ2回書く。重なる部分には両方から同じ値を書く。
[[gnu::target("avx2")]] inline void two_vectors(std::span<std::int32_t> a) {
    const int offset = static_cast<int>(a.size()) - 8;
    auto* first = reinterpret_cast<V*>(a.data());
    auto* last = reinterpret_cast<V*>(a.data() + offset);
    const V lanes = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
    const V shift = _mm256_set1_epi32(offset);
    const V high = _mm256_set1_epi32(std::numeric_limits<std::int32_t>::max());
    V x[2] = {_mm256_blendv_epi8(high, _mm256_loadu_si256(first), _mm256_cmpgt_epi32(shift, lanes)),
              _mm256_loadu_si256(last)};
    sort_vectors<2>(x);
    const V positions = _mm256_add_epi32(lanes, shift);
    const V suffix = _mm256_blendv_epi8(_mm256_permutevar8x32_epi32(x[0], positions),
                                       _mm256_permutevar8x32_epi32(x[1], positions),
                                       _mm256_cmpgt_epi32(positions, _mm256_set1_epi32(7)));
    _mm256_storeu_si256(first, x[0]);
    _mm256_storeu_si256(last, suffix);
}

// 1個だけ余る場合は、整列済み8個の隣接値の間に最後の値を挿入する。
[[gnu::target("avx2")]] inline void short_run(std::span<std::int32_t> a) {
    auto* p = reinterpret_cast<V*>(a.data());
    V x = sort_eight(_mm256_loadu_si256(p));
    if (a.size() == 9) {
        const V y = _mm256_set1_epi32(a[8]);
        const V upper = _mm256_max_epi32(x, y);
        a[8] = _mm256_extract_epi32(upper, 7);
        const V prev = _mm256_permutevar8x32_epi32(upper, _mm256_setr_epi32(0, 0, 1, 2, 3, 4, 5, 6));
        x = _mm256_min_epi32(x, _mm256_blend_epi32(prev, y, 1));
    }
    _mm256_storeu_si256(p, x);
}

[[gnu::target("avx2")]] inline bool ordered(std::span<std::int32_t> a) {
    const auto x = _mm256_loadu_si256(reinterpret_cast<const V*>(a.data()));
    const auto y = _mm256_loadu_si256(reinterpret_cast<const V*>(a.data()+1));
    if (!_mm256_movemask_epi8(_mm256_cmpgt_epi32(x, y))) {
        const auto first = std::is_sorted_until(a.begin()+8, a.end());
        if (first == a.end()) return true;
        // 昇順列への1要素の追加なら、挿入位置を探して間をずらせばよい。
        if (first == a.end()-1) {
            const auto key = *first;
            const auto pos = std::upper_bound(a.begin(), first, key);
            std::move_backward(pos, first, a.end());
            *pos = key;
            return true;
        }
        // 末尾1レジスタの中だけで順序が崩れていれば、境界の比較で確定する。
        if (first >= a.end()-8) {
            auto* tail = reinterpret_cast<V*>(a.data() + a.size() - 8);
            const V last = _mm256_loadu_si256(tail);
            const V boundary = _mm256_set1_epi32(a[a.size()-9]);
            if (_mm256_movemask_epi8(_mm256_cmpgt_epi32(boundary, last))) return false;
            _mm256_storeu_si256(tail, sort_eight(last));
            return true;
        }
        // 大きいブロックで先頭が整列していれば、最初と最後の逆転の両端を試す。
        // 交換だけなので、直らなくてもそのままネットワークで整列できる。
        if (a.size() > 128) {
            const auto last = std::is_sorted_until(a.rbegin(), a.rend(), std::greater<>{});
            std::iter_swap(first-1, last.base());
            return std::is_sorted(a.begin(), a.end());
        }
    }
    if (!_mm256_movemask_epi8(_mm256_cmpgt_epi32(y, x)) &&
        std::is_sorted(a.rbegin(), a.rend()-8)) {
        std::reverse(a.begin(), a.end());
        return true;
    }
    return false;
}
} // namespace detail::small_sort_avx2
#endif

inline void small_sort(std::span<std::int32_t> values) {
    const auto n = values.size();
    if (n < 2) return;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    if (n >= 8 && n <= 256 && __builtin_cpu_supports("avx2")) {
        using detail::small_sort_avx2::padded;
        if (n <= 9) return detail::small_sort_avx2::short_run(values);
        if (detail::small_sort_avx2::ordered(values)) return;
        if (n <= 16) return detail::small_sort_avx2::two_vectors(values);
        if (n <= 32) return padded<32>(values);
        if (n <= 64) return padded<64>(values);
        if (n <= 128) return padded<128>(values);
        return padded<256>(values);
    }
#endif
    std::sort(values.begin(), values.end());
}
namespace detail::int32_sort {
using Key = std::int32_t;
using U = std::uint32_t;
using Span = std::span<Key>;

// 分割ごとに値域のビット数が減る。親の入力領域を子の作業領域に使う。
inline void distribute(Span a, Key* tmp) {
    const auto n = a.size();
    if (n <= 256) return small_sort(a);
    Key low = a.front(), high = low;
    for (Key x : a) {
        low = std::min(low, x);
        high = std::max(high, x);
    }
    if (low == high) return;
    // 符号付きの差が表現できない場合でも、非負の差は32ビット符号なしに収まる。
    const U range = U(high) - U(low);
    constexpr int bits = 10;
    if (range < (1u << bits)) {
        std::array<std::size_t, 1 << bits> freq{};
        for (Key x : a) ++freq[U(x) - U(low)];
        auto out = a.begin();
        for (U i = 0; i <= range; ++i)
            out = std::fill_n(out, freq[i], low + Key(i));
        return;
    }

    const int width = std::clamp(int(std::bit_width(n / 128)) - 1, 4, bits);
    const int shift = int(std::bit_width(range)) - width;
    const auto bucket = [&](Key x) { return (U(x) - U(low)) >> shift; };
    const unsigned m = bucket(high) + 1;
    std::array<std::size_t, 1 << bits> ends;
    std::fill_n(ends.begin(), m, 0);
    for (Key x : a) ++ends[bucket(x)];
    std::size_t sum = 0;
    for (unsigned i = 0; i < m; ++i) {
        const auto count = ends[i];
        ends[i] = sum;
        sum += count;
    }
    for (Key x : a) tmp[ends[bucket(x)]++] = x;
    std::size_t begin = 0;
    for (unsigned i = 0; i < m; ++i) {
        const auto length = ends[i] - begin;
        if (length > 1) distribute({tmp + begin, length}, a.data() + begin);
        begin = ends[i];
    }
    std::copy_n(tmp, n, a.begin());
}
} // namespace detail::int32_sort

inline void sort_int32(std::span<std::int32_t> a) {
    const auto n = a.size();
    if (n <= 256) return small_sort(a);
    const auto first = std::is_sorted_until(a.begin(), a.end());
    if (first == a.end()) return;
    if (first == a.end() - 1) {
        const auto x = *first;
        const auto pos = std::upper_bound(a.begin(), first, x);
        std::move_backward(pos, first, a.end());
        *pos = x;
        return;
    }
    if (std::is_sorted(a.rbegin(), a.rend())) {
        std::reverse(a.begin(), a.end());
        return;
    }

    // 3点の一致は候補の絞り込みだけに使う。過半数を確認した値は最後に戻す。
    const auto key = a[n / 2];
    auto end = a.end();
    if (a[n / 4] == key && a[3 * (n / 4)] == key &&
        std::count(a.begin(), a.end(), key) > std::ptrdiff_t(n / 2))
        end = std::remove(a.begin(), a.end(), key);
    const auto size = static_cast<std::size_t>(end - a.begin());
    auto tmp = std::make_unique_for_overwrite<std::int32_t[]>(size);
    detail::int32_sort::distribute(a.first(size), tmp.get());
    if (end != a.end()) {
        const auto pos = std::lower_bound(a.begin(), end, key);
        const auto stop = std::move_backward(pos, end, a.end());
        std::fill(pos, stop, key);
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

#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t size = 0;
    std::uint64_t rank = 0;
    verify_in >> size >> rank;
    std::vector<std::int32_t> left(size), right(size);
    for (auto &value : left)
    {
        verify_in >> value;
    }
    for (auto &value : right)
    {
        verify_in >> value;
    }
    sirkit::sort_int32(left);
    sirkit::sort_int32(right);
    const auto product = [&](std::size_t i, std::size_t j) { return std::int64_t(left[i]) * right[j]; };
    verify_out << *sirkit::sorted_matrix_select(size, size, rank - 1, product) << '\n';
}
