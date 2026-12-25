// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Radix_Select.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/radix_select.md
//
// API一覧
// radix_select(values,rank): 昇順で0始まりのrank番目の値をoptionalで返す。重複を含み、範囲外はnullopt。
// valuesはbool以外の64ビット以下の整数を連続して格納する配列。入力は変更しない。
// 固定幅の整数で最悪O(n+1)時間、O(n+1)追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RADIX_SELECT_DEFINED
#define SIRKIT_RADIX_SELECT_DEFINED
namespace detail {
// Try the rank of the merge of two monotone streams. The streams can be
// adjacent halves or parity classes. Sample checks only reject predictions.
template <class T>
std::optional<T> radix_merge_candidate(std::span<const T> a, std::size_t rank, std::size_t step)
{
    const auto n = a.size(), m = n / 2 + n % 2;
    const auto offset = step == 1 ? m : 1;
    const bool reverse_x = a[0] > a[step * (m - 1)];
    const bool reverse_y = a[offset] > a[offset + step * (n - m - 1)];
    auto x = [&](std::size_t i) { return a[step * (reverse_x ? m - 1 - i : i)]; };
    auto y = [&](std::size_t i) { return a[offset + step * (reverse_y ? n - m - 1 - i : i)]; };
    for (std::size_t i = 0; i < 4; ++i)
    {
        const auto dx = (m - 1) / 4, dy = (n - m - 1) / 4;
        if (x(i * dx) > x((i + 1) * dx) || y(i * dy) > y((i + 1) * dy))
            return std::nullopt;
    }
    // Partition the first rank items between the two streams. Bounds hold
    // even for unsorted data. The caller verifies the candidate in one scan.
    std::size_t lo = rank > n - m ? rank - (n - m) : 0;
    std::size_t hi = std::min(m, rank);
    while (lo < hi)
    {
        const auto mid = lo + (hi - lo) / 2;
        if (x(mid) < y(rank - mid - 1)) lo = mid + 1;
        else hi = mid;
    }
    if (lo == m) return y(rank - lo);
    if (rank - lo == n - m) return x(lo);
    return std::min(x(lo), y(rank - lo));
}

// Keep two candidates per lane, including equal keys. Independent lanes
// allow vectorization without a target-specific instruction set.
template <bool Largest, class T>
T radix_second(std::span<const T> values)
{
    constexpr auto sentinel = Largest ? std::numeric_limits<T>::lowest() : std::numeric_limits<T>::max();
    const auto better = [](T a, T b) { return Largest ? std::max(a, b) : std::min(a, b); };
    const auto worse = [](T a, T b) { return Largest ? std::min(a, b) : std::max(a, b); };
    constexpr std::size_t lanes = 16;
    std::array<T, lanes> first, second;
    first.fill(sentinel);
    second.fill(sentinel);
    std::size_t i = 0;
    for (; i + lanes <= values.size(); i += lanes)
        for (std::size_t j = 0; j < lanes; ++j)
        {
            const T x = values[i + j];
            second[j] = better(second[j], worse(x, first[j]));
            first[j] = better(x, first[j]);
        }
    T a = sentinel, b = sentinel;
    auto take = [&](T x) {
        b = better(b, worse(a, x));
        a = better(a, x);
    };
    for (T x : first) take(x);
    for (T x : second) b = better(b, x);
    for (; i < values.size(); ++i) take(values[i]);
    return b;
}

template <class T>
std::optional<T> radix_verified_candidate(std::span<const T> values, std::size_t rank)
{
    const auto n = values.size();
    if (rank == 0)
    {
        T low = values.front();
        for (T x : values) low = std::min(low, x);
        return low;
    }
    if (rank == n - 1)
    {
        T high = values.front();
        for (T x : values) high = std::max(high, x);
        return high;
    }
    const T a = values.front(), b = values[n / 2], c = values.back();
    if (a == b && b == c && std::ranges::all_of(values, [=](T x) { return x == a; }))
        return a;
    if (rank == 1) return radix_second<false>(values);
    if (rank == n - 2) return radix_second<true>(values);
    T pivot = values[a > c ? n - 1 - rank : rank];
    if (!(pivot == b && b == values[n / 4]))
    {
        auto guess = radix_merge_candidate(values, rank, 1);
        if (!guess) guess = radix_merge_candidate(values, rank, 2);
        if (!guess) return std::nullopt;
        pivot = *guess;
    }
    std::size_t below = 0, above = 0;
    for (T x : values)
    {
        below += x < pivot;
        above += x > pivot;
    }
    if (below <= rank && above < n - rank) return pivot;
    return std::nullopt;
}

template <class T>
T radix_select_value(std::span<const T> values, std::size_t rank)
{
    using U = std::make_unsigned_t<T>;
    constexpr std::size_t cutoff = 64;
    if (values.size() > cutoff)
    {
        if (auto result = radix_verified_candidate(values, rank)) return *result;
    }
    std::unique_ptr<T[]> buffer;
    while (values.size() > cutoff)
    {
        T low = values.front(), high = low;
        for (T x : values)
        {
            low = std::min(low, x);
            high = std::max(high, x);
        }
        if (low == high || rank == 0) return low;
        if (rank == values.size() - 1) return high;

        // Unsigned differences preserve order even across the signed endpoints.
        const U width = U(U(high) - U(low));
        if (width == 1)
        {
            const auto smaller = std::size_t(std::count(values.begin(), values.end(), low));
            return rank < smaller ? low : high;
        }
        const int shift = std::max(0, int(std::bit_width(width)) - 8);
        auto digit = [=](T x) { return unsigned(U(U(x) - U(low)) >> shift); };
        std::array<std::size_t, 256> counts{};
        // Independent counters avoid a single dependency chain on repeated digits.
        std::array<std::size_t, 256> odd{}, even2{}, odd2{};
        std::size_t i = 0;
        for (; i + 3 < values.size(); i += 4)
        {
            ++counts[digit(values[i])];
            ++odd[digit(values[i + 1])];
            ++even2[digit(values[i + 2])];
            ++odd2[digit(values[i + 3])];
        }
        for (; i < values.size(); ++i) ++counts[digit(values[i])];
        for (unsigned j = 0; j < 256; ++j) counts[j] += odd[j] + even2[j] + odd2[j];
        unsigned bucket = 0;
        while (rank >= counts[bucket])
        {
            rank -= counts[bucket];
            ++bucket;
        }
        if (shift == 0) return T(U(U(low) + U(bucket)));

        // Keep only the selected bucket. Later passes compact it in place.
        // One extra slot permits a tentative write after the final match.
        if (!buffer) buffer = std::make_unique_for_overwrite<T[]>(counts[bucket] + 1);
        std::size_t used = 0;
        if (counts[bucket] > values.size() / 32)
        {
            for (T x : values)
            {
                buffer[used] = x;
                used += digit(x) == bucket;
            }
        }
        else
        {
            for (T x : values)
            {
                if (digit(x) == bucket) buffer[used++] = x;
            }
        }
        values = {buffer.get(), used};
    }
    std::array<T, cutoff> tail{};
    std::copy(values.begin(), values.end(), tail.begin());
    std::nth_element(tail.begin(), tail.begin() + rank, tail.begin() + values.size());
    return tail[rank];
}
} // namespace detail

template <class R>
    requires std::ranges::contiguous_range<const R> && std::ranges::sized_range<const R> &&
             std::integral<std::ranges::range_value_t<const R>> &&
             (!std::same_as<std::ranges::range_value_t<const R>, bool>) &&
             (std::numeric_limits<std::make_unsigned_t<std::ranges::range_value_t<const R>>>::digits <= 64)
[[nodiscard]] auto radix_select(const R &values, std::size_t rank)
    -> std::optional<std::ranges::range_value_t<const R>>
{
    using T = std::ranges::range_value_t<const R>;
    if (rank >= std::ranges::size(values)) return std::nullopt;
    return detail::radix_select_value<T>(std::span<const T>(values), rank);
}
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
