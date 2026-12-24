// SPDX-License-Identifier: CC0-1.0
// 生成版: MSVC用。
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


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SMALL_SORT_DEFINED
#define SIRKIT_SMALL_SORT_DEFINED

inline void small_sort(std::span<std::int32_t> values) {
    const auto n = values.size();
    if (n < 2) return;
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
