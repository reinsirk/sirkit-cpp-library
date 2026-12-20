#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_L1_ORIGIN_LINE_FIT_DEFINED
#define SIRKIT_L1_ORIGIN_LINE_FIT_DEFINED

struct L1OriginLineFit
{
    Fraction cost, slope;
    bool swapped;
};

namespace detail
{
using OriginFitPoint = std::pair<std::int32_t, std::int32_t>;

struct OriginFitDirection
{
    std::int32_t numerator;
    std::uint32_t denominator;
};

struct OriginFitCandidate
{
    OriginFitDirection slope;
    FractionWide numerator;
    std::uint64_t quotient, remainder;
};

inline void CheckOriginFitSize([[maybe_unused]] std::size_t size)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (size > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("l1_origin_line_fit: too many points");
    }
#endif
}

inline bool OriginFitLess(OriginFitDirection a, OriginFitDirection b)
{
    return std::int64_t{a.numerator} * b.denominator < std::int64_t{b.numerator} * a.denominator;
}

// rank は 1 始まり。Weighted なら分母を重みとし、代表値の選択では個数を数える。
// budget は等間隔の標本から分割点を選ぶ間に、処理できる要素数の残り。
template <bool Weighted>
inline OriginFitDirection SelectOriginFit(std::span<OriginFitDirection> a, std::int64_t rank,
                                          std::size_t budget)
{
    const auto weight = [](OriginFitDirection ratio)
    {
        return Weighted ? ratio.denominator : 1;
    };
    while (a.size() > 24)
    {
        const auto n = a.size();
        OriginFitDirection pivot;
        const auto median = [](OriginFitDirection x, OriginFitDirection y, OriginFitDirection z)
        {
            if (OriginFitLess(y, x))
            {
                std::swap(x, y);
            }
            return std::clamp(z, x, y, OriginFitLess);
        };
        if (budget >= n)
        {
            budget -= n;
            const auto d = n / 8;
            const auto first = median(a[0], a[d], a[2 * d]);
            const auto last = median(a[6 * d], a[7 * d], a[n - 1]);
            // 単調な列では小さい方の中央要素を使う。
            const auto mid = OriginFitLess(first, last) ? (n - 1) / 2 : n / 2;
            pivot = median(first, median(a[3 * d], a[mid], a[5 * d]), last);
        }
        else
        {
            // 9 個のうち、代表値以下と代表値以上の要素がそれぞれ 4 個以上ある。
            // 再帰先は配列を上書きして絞るので、代表値は別に持つ。
            budget = 0;
            const auto groups = n / 9;
            std::vector<OriginFitDirection> medians;
            medians.reserve(groups);
            for (std::size_t i = 0; i < groups; ++i)
            {
                const auto g = a.subspan(9 * i, 9);
                medians.push_back(median(median(g[0], g[1], g[2]), median(g[3], g[4], g[5]),
                                         median(g[6], g[7], g[8])));
            }
            pivot = SelectOriginFit<false>(medians, static_cast<std::int64_t>(groups / 2 + 1), 0);
        }

        std::int64_t less = 0, equal = 0;
        for (const auto ratio : a)
        {
            const auto x = std::int64_t{ratio.numerator} * pivot.denominator;
            const auto y = std::int64_t{pivot.numerator} * ratio.denominator;
            less += weight(ratio) * (x < y);
            equal += weight(ratio) * (x == y);
        }
        const bool left = rank <= less;
        if (!left)
        {
            rank -= less + equal;
            if (rank <= 0)
            {
                return pivot;
            }
        }
        // 必要な側だけを先頭に詰める。書き込み位置は読み取り位置を越えない。
        std::size_t keep = 0;
        for (const auto ratio : a)
        {
            a[keep] = ratio;
            keep += left ? OriginFitLess(ratio, pivot) : OriginFitLess(pivot, ratio);
        }
        // ほとんど絞れなかったときは、標本を使う回数をさらに制限する。
        if (keep > n - n / 8)
        {
            budget /= 2;
        }
        a = a.first(keep);
    }
    std::sort(a.begin(), a.end(), OriginFitLess);
    std::size_t i = 0;
    while (rank > weight(a[i]))
    {
        rank -= weight(a[i++]);
    }
    return a[i];
}

// [-1,1] に収めたときに両端に集まる重みを数え、内側の比だけで選択する。
struct OriginFitWeights
{
    std::int64_t total = 0, left = 0, right = 0;

    void add(std::int64_t weight, std::int64_t other, bool negative)
    {
        total += weight;
        const auto endpoint = weight * (weight <= other);
        left += endpoint * negative;
        right += endpoint * !negative;
    }

    OriginFitDirection median(std::span<OriginFitDirection> ratios) const
    {
        if (total == 0)
        {
            return {0, 1};
        }
        const auto rank = (total + 1) / 2;
        if (rank <= left)
        {
            return {-1, 1};
        }
        if (rank > total - right)
        {
            return {1, 1};
        }
        return SelectOriginFit<true>(ratios, rank - left, 4 * ratios.size());
    }
};

template <bool Swapped>
OriginFitCandidate FitOriginLineChart(std::span<const OriginFitPoint> points, OriginFitDirection median,
                                     std::uint64_t zero_cost)
{
    if (median.numerator == 0)
    {
        return {{0, 1}, FractionWide(zero_cost), zero_cost, 0};
    }
    FractionWide numerator;
    for (const auto &[x, y] : points)
    {
        const auto a = (Swapped ? y : x) * std::int64_t{median.numerator};
        const auto b = (Swapped ? x : y) * std::int64_t{median.denominator};
        const auto difference = static_cast<std::uint64_t>(std::max(a, b)) -
                                static_cast<std::uint64_t>(std::min(a, b));
        numerator = numerator + FractionWide(difference);
    }
    const auto [whole, remainder] = numerator.divmod(median.denominator);
    // 1点の距離は |x|+|y| 以下。長さが INT_MAX 以下なら商は uint64_t に収まる。
    return {median, numerator, whole.low(), remainder};
}
}

[[nodiscard]] inline L1OriginLineFit l1_origin_line_fit(std::span<const std::pair<std::int32_t, std::int32_t>> points)
{
    detail::CheckOriginFitSize(points.size());
    // |y/x|<1 と |x/y|<1 は同時に起きないので、一つの配列の両端から格納する。
    auto storage = std::make_unique_for_overwrite<detail::OriginFitDirection[]>(points.size());
    std::span<detail::OriginFitDirection> ratios(storage.get(), points.size());
    std::size_t lo = 0, hi = points.size();
    detail::OriginFitWeights x_weights, y_weights;
    for (const auto &[x, y] : points)
    {
        const std::int64_t a = x < 0 ? -std::int64_t{x} : x;
        const std::int64_t b = y < 0 ? -std::int64_t{y} : y;
        if (a + b == 0)
        {
            continue;
        }
        const bool negative = (x < 0) != (y < 0);
        x_weights.add(a, b, negative);
        y_weights.add(b, a, negative);
        if (a == b)
        {
            continue;
        }
        // m < max(a,b) <= 2^31。分母を符号なしにすれば INT32_MIN も扱える。
        const auto m = std::min(a, b);
        ratios[a > b ? lo : hi - 1] = {static_cast<std::int32_t>(negative ? -m : m),
                                        static_cast<std::uint32_t>(std::max(a, b))};
        lo += a > b;
        hi -= a < b;
    }
    const auto horizontal = detail::FitOriginLineChart<false>(
        points, x_weights.median(ratios.first(lo)), static_cast<std::uint64_t>(y_weights.total));
    const auto vertical = detail::FitOriginLineChart<true>(
        points, y_weights.median(ratios.subspan(hi)), static_cast<std::uint64_t>(x_weights.total));
    const bool use_vertical = vertical.quotient == horizontal.quotient
                                  ? vertical.remainder * horizontal.slope.denominator < horizontal.remainder * vertical.slope.denominator
                                  : vertical.quotient < horizontal.quotient;
    const auto &best = use_vertical ? vertical : horizontal;
    const auto divisor = std::gcd(best.remainder, static_cast<std::uint64_t>(best.slope.denominator));
    const auto reduced = best.numerator.divmod(divisor).first;
    if (!reduced.fits(std::numeric_limits<std::int64_t>::max()))
    {
        throw std::overflow_error("l1_origin_line_fit: reduced cost numerator out of range");
    }
    return {Fraction(static_cast<std::int64_t>(reduced.low()), best.slope.denominator / static_cast<std::int64_t>(divisor)),
            Fraction(best.slope.numerator, best.slope.denominator), use_vertical};
}

#endif
