// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Small_Sort.cpp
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
