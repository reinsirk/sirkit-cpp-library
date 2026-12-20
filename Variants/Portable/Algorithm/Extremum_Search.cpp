// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Extremum_Search.cpp
// 参考（極値探索）: https://info.atcoder.jp/entry/algorithm_lectures/extremum_search
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/extremum_search.md
//
// API一覧
// binary_local_minimum / interval_halving_local_minimum / fibonacci_local_minimum(n,f,less={}):
//   [0,n) で隣より悪くない添字を1つ返す。単峰なら最小点。
// ternary_unimodal_minimum(n,f,less={}): 単峰列の最小点。一般の列には使えない。
// cyclic_binary_local_minimum / cyclic_interval_halving_local_minimum /
// cyclic_fibonacci_local_minimum(n,f,less={}): 周期nの極小点を1つ返す。
// cyclic_local_extrema(n,f,less={}): 周期列の極小点・極大点。比較は2ceil(log2 n)回以下。
//   n>=1。添字はint64_t。各探索はO(log(n+1))回評価、補助領域O(1)。
// ternary_search / golden_section_search(l,r,f,iterations=80,less={}): 実数単峰関数の最小点を挟む。
//   有限なl<=r。最大で反復数の2倍 / 反復数+1回評価。lessを逆順にすると最大化。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>
#include <stdexcept>
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_EXTREMUM_SEARCH_DEFINED
#define SIRKIT_EXTREMUM_SEARCH_DEFINED

template<class F, class Less = std::less<>>
std::int64_t fibonacci_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty sequence");
#endif
    // Positions are one-based. Beyond n every probe loses without a call to f.
    std::uint64_t left = 1, right = 1;
    const auto size = static_cast<std::uint64_t>(n);
    while (left + right <= size)
    {
        right += left;
        left = right - left;
    }
    auto pos = left;
    auto best = f(static_cast<std::int64_t>(pos - 1));
    while (left != right)
    {
        const bool forward = right > left;
        const auto step = forward ? right - left : left - right;
        const auto probe = forward ? pos + step : pos - step;
        if (forward) right = step;
        else left = step;
        if (probe > size) continue;
        auto value = f(static_cast<std::int64_t>(probe - 1));
        if (less(value, best))
        {
            best = std::move(value);
            pos = probe;
            std::swap(left, right);
        }
    }
    return static_cast<std::int64_t>(pos - 1);
}

namespace detail {
template<class F, class Less>
std::int64_t extremum_binary(std::int64_t l, std::int64_t r, F &f, Less &less)
{
    while (l < r)
    {
        const auto m = l + (r - l) / 2;
        if (less(f(m + 1), f(m))) l = m + 1;
        else r = m;
    }
    return l;
}

template<class F, class Less>
std::uint64_t extremum_halve(std::uint64_t l, std::uint64_t p, std::uint64_t r, F &f, Less &less)
{
    auto best = f(p);
    while (p - l > 1 || r - p > 1)
    {
        const auto x = l + (p - l) / 2, y = r - (r - p) / 2;
        auto improve = [&](auto q, auto &opposite) {
            auto value = f(q);
            if (!less(value, best)) return false;
            best = std::move(value);
            opposite = p;
            p = q;
            return true;
        };
        if (x != l && improve(x, r)) continue;
        if (y != r && improve(y, l)) continue;
        l = x;
        r = y;
    }
    return p;
}

// Orient the first edge upward. The two halves of the final bracket
// contain opposite changes of slope, even when consecutive values tie.
template<bool Both, class F, class Less>
auto extremum_cycle(std::int64_t n, F &f, Less &less)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty cycle");
#endif
    using Index = std::int64_t;
    std::pair<Index, Index> result{};
    if (n > 1)
    {
        auto at = [&](Index i) { return f(i == n ? Index{0} : i); };
        const bool reverse = less(at(1), at(0));
        auto before = [&](const auto &a, const auto &b) {
            return reverse ? less(b, a) : less(a, b);
        };
        Index l = 0, r = n, m;
        // At both ends i the edge i -> i+1 is nondecreasing,
        // and at(l+1) >= at(r). Thus r-l cannot shrink below 2.
        while (true)
        {
            m = l + (r - l) / 2;
            const auto mid = at(m);
            if (!before(mid, at(m + 1))) break;
            if (before(mid, at(l + 1))) r = m;
            else l = m;
        }
        auto after = [&](const auto &a, const auto &b) { return before(b, a); };
        if (Both || !reverse) result.first = extremum_binary(m + 1, r, at, before);
        if (Both || reverse) result.second = extremum_binary(l + 1, m, at, after);
        if (result.first == n) result.first = 0;
        if (reverse) std::swap(result.first, result.second);
    }
    if constexpr (Both) return result;
    else return result.first;
}
} // namespace detail

template<class F, class Less = std::less<>>
std::int64_t binary_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty sequence");
#endif
    return detail::extremum_binary(0, n - 1, f, less);
}

template<class F, class Less = std::less<>>
std::int64_t interval_halving_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty sequence");
#endif
    auto at = [&](std::uint64_t i) { return f(static_cast<std::int64_t>(i - 1)); };
    const auto r = static_cast<std::uint64_t>(n) + 1;
    return detail::extremum_halve(0, r / 2, r, at, less) - 1;
}

template<class F, class Less = std::less<>>
std::int64_t ternary_unimodal_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty sequence");
#endif
    std::int64_t l = 0, r = n - 1;
    while (r - l >= 3)
    {
        const auto step = (r - l) / 3;
        if (less(f(r - step), f(l + step))) l += step;
        else r -= step;
    }
    return detail::extremum_binary(l, r, f, less);
}

template<class F, class Less = std::less<>>
std::int64_t cyclic_interval_halving_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty cycle");
#endif
    const auto size = static_cast<std::uint64_t>(n);
    auto at = [&](std::uint64_t i) { return f(static_cast<std::int64_t>(i < size ? i : i - size)); };
    const auto p = detail::extremum_halve(0, size, 2 * size, at, less);
    return p < size ? p : p - size;
}

template<class F, class Less = std::less<>>
std::int64_t cyclic_fibonacci_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty cycle");
#endif
    const auto size = static_cast<std::uint64_t>(n);
    // Store F[k] and F[k-1]. The virtual longer side F[k+1] may not fit.
    std::uint64_t side = 1, step = 0, p = size;
    while (side < size)
    {
        side += step;
        step = side - step;
    }
    auto best = f(std::int64_t{0});
    bool forward = true;
    while (step)
    {
        bool moved = false;
        if (step < (forward ? 2 * size - p : p))
        {
            const auto q = forward ? p + step : p - step;
            auto value = f(static_cast<std::int64_t>(q < size ? q : q - size));
            if (less(value, best))
            {
                best = std::move(value);
                p = q;
                moved = true;
            }
        }
        if (!moved) forward = !forward;
        const auto next = side - step;
        side = step;
        step = next;
    }
    return static_cast<std::int64_t>(p < size ? p : p - size);
}

template<class F, class Less = std::less<>>
std::int64_t cyclic_binary_local_minimum(std::int64_t n, F &&f, Less less = {})
{
    return detail::extremum_cycle<false>(n, f, less);
}

template<class F, class Less = std::less<>>
std::pair<std::int64_t, std::int64_t> cyclic_local_extrema(
    std::int64_t n, F &&f, Less less = {})
{
    return detail::extremum_cycle<true>(n, f, less);
}

template<class Real, class F, class Less = std::less<>>
std::pair<Real, Real> ternary_search(Real l, Real r, F &&f, int iterations = 80, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (!std::isfinite(l) || !std::isfinite(r) || l > r || iterations < 0)
        throw std::invalid_argument("invalid ternary search");
#endif
    for (int i = 0; i < iterations; ++i)
    {
        const Real x = std::lerp(l, r, Real{1} / 3), y = std::lerp(r, l, Real{1} / 3);
        if (!(x < y) || std::min(x - l, r - y) <= 0) break;
        if (less(f(y), f(x))) l = x;
        else r = y;
    }
    return {l, r};
}

template<class Real, class F, class Less = std::less<>>
std::pair<Real, Real> golden_section_search(Real l, Real r, F &&f, int iterations = 80, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (!std::isfinite(l) || !std::isfinite(r) || l > r || iterations < 0)
        throw std::invalid_argument("invalid golden section search");
#endif
    if (iterations == 0 || l == r) return {l, r};
    constexpr Real ratio = std::numbers::phi_v<Real> - 1;
    Real x = std::lerp(r, l, ratio), y = std::lerp(l, r, ratio);
    if (!(x < y)) return {l, r};
    auto a = f(x), b = f(y);
    while (true)
    {
        if (less(b, a))
        {
            l = x;
            x = y;
            if (--iterations == 0) break;
            y = std::lerp(l, r, ratio);
            if (!(x < y)) break;
            a = std::move(b);
            b = f(y);
        }
        else
        {
            r = y;
            y = x;
            if (--iterations == 0) break;
            x = std::lerp(r, l, ratio);
            if (!(x < y)) break;
            b = std::move(a);
            a = f(x);
        }
    }
    return {l, r};
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
