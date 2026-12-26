#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#ifndef SIRKIT_THREE_SUM_DEFINED
#define SIRKIT_THREE_SUM_DEFINED

namespace detail
{
// 符号付きの順を保って 2^63 を加える。3要素の和の目標にはさらに 2^64 を加える。
inline constexpr std::uint64_t three_sum_key(std::int64_t x) noexcept
{
    return static_cast<std::uint64_t>(x) ^ (std::uint64_t{1} << 63);
}

inline constexpr auto three_sum_pair(std::uint64_t y, std::uint64_t z) noexcept
{
    return std::pair{y + z < y, y + z};
}

inline constexpr auto three_sum_need(std::uint64_t goal, std::uint64_t x) noexcept
{
    return std::pair{goal >= x, goal - x};
}

struct ThreeSumTable
{
    std::vector<std::uint32_t> frequency, pairs;

    void build(std::span<const std::uint64_t> keys, std::uint64_t step)
    {
        frequency.resize(1 + (keys.back() - keys.front()) / step);
        for (const auto x : keys)
        {
            ++frequency[(x - keys.front()) / step];
        }
        // 各値の出現数は3以下。係数は 9 * 2^22 以下なので法をまたがない。
        pairs = NTT<>{}.square(frequency);
    }

    bool possible(std::size_t x, std::size_t sum) const
    {
        // 同じ添字の対と、固定した添字をちょうど1回使う対を除く。
        auto invalid = sum % 2 == 0 ? frequency[sum / 2] : 0;
        const auto other = sum - x;
        if (other < frequency.size())
        {
            invalid += 2 * (frequency[other] - (other == x));
        }
        return pairs[sum] > invalid;
    }
};

inline std::optional<std::array<std::uint64_t, 3>> three_sum_sorted(std::span<const std::uint64_t> a, std::uint64_t goal)
{
    // 残り2個を最大・最小にしても解に使えない端を取り除く。
    while (a.size() >= 3)
    {
        const auto n = a.size();
        if (three_sum_pair(a[n - 2], a.back()) < three_sum_need(goal, a.front()))
        {
            a = a.subspan(1);
        }
        else if (three_sum_pair(a.front(), a[1]) > three_sum_need(goal, a.back()))
        {
            a = a.first(n - 1);
        }
        else
        {
            break;
        }
    }
    if (a.size() < 3)
    {
        return std::nullopt;
    }

    const auto base = a.front();
    const auto width = a.back() - base;
    const bool wide = width > std::numeric_limits<std::uint64_t>::max() / 3;
    std::uint64_t step = 1;
    if (!wide)
    {
        // 端の除去後、目標との差は数学的にも [0,3*width] に収まる。
        step = width;
        for (std::size_t j = 1; step > 1 && j < a.size(); ++j)
        {
            step = std::gcd(step, a[j] - base);
        }
        step = std::max<std::uint64_t>(step, 1);
        if ((goal - 3 * base) % step != 0)
        {
            return std::nullopt;
        }
    }
    const auto span = width / step;
    constexpr auto kLimit = NTT<>::max_length() / 2;
    // 値がまばらなら、最後まで直接調べる方が表を作るより安い。
    const auto work = span < kLimit ? (span + 1) * std::bit_width(span + 1) : 0;
    const bool can_transform = work != 0 && a.size() >= 64 && a.size() > 4 * work / a.size();
    // すぐに解が出る場合は表を作らず、探索量が値幅に応じた上限を超えたら切り替える。
    auto budget = work / 8;
    ThreeSumTable table;
    auto lower = a.size() - 1;
    auto upper = lower;
    for (std::size_t i = 0; i + 2 < a.size(); ++i)
    {
        if (i != 0 && a[i] == a[i - 1])
        {
            continue;
        }
        const auto need = three_sum_need(goal, a[i]);
        // 固定する値が増えると、両端の候補はどちらも左へ移る。
        while (i + 1 < upper && three_sum_pair(a[i + 1], a[upper]) > need)
        {
            --upper;
        }
        if (i + 1 >= upper)
        {
            break;
        }
        while (i + 1 < lower && three_sum_pair(a[lower - 1], a.back()) >= need)
        {
            --lower;
        }
        auto l = std::max(i + 1, lower);
        auto r = upper;
        // 目標が a[i+1]+a.back() 以下なら l=i+1、それ以上なら r は末尾。
        // 前処理で先頭と末尾を絞ったので、どちらの場合も l<r。
        if (span >= kLimit && upper - i + 1 >= 64 && a[upper] - a[i] < kLimit)
        {
            // 外れ値が両端から消えたら、残る候補だけで再開する。値幅が縮むので高々1回。
            return three_sum_sorted(a.subspan(i, upper - i + 1), goal);
        }
        if (can_transform && table.pairs.empty())
        {
            if (r - l > budget)
            {
                table.build(a, step);
            }
            else
            {
                budget -= r - l;
            }
        }
        if (!table.pairs.empty() && !table.possible((a[i] - base) / step, (need.second - 2 * base) / step))
        {
            continue;
        }
        // 端を絞ったので、数学的な need - a[l] は必ず uint64_t に収まる。
        while (l < r)
        {
            const auto want = need.second - a[l];
            if (a[r] == want)
            {
                return std::array{a[i], a[l], a[r]};
            }
            if (wide)
            {
                // 値域が広く、長い探索を繰り返す場合は分岐を減らす。
                const bool smaller = a[r] < want;
                l += smaller;
                r -= !smaller;
            }
            else if (a[r] < want)
            {
                ++l;
            }
            else
            {
                --r;
            }
        }
    }
    return std::nullopt;
}

inline std::optional<std::array<std::uint64_t, 3>> three_sum_keys(std::span<const std::int64_t> values, std::int64_t target)
{
    if (values.size() < 3)
    {
        return std::nullopt;
    }
    const auto goal = three_sum_key(target);
    if (values.size() < 16)
    {
        std::array<std::uint64_t, 16> buffer;
        auto keys = std::span(buffer).first(values.size());
        std::transform(values.begin(), values.end(), keys.begin(), three_sum_key);
        std::sort(keys.begin(), keys.end());
        return three_sum_sorted(keys, goal);
    }
    if (values.size() >= 256)
    {
        const auto lo = three_sum_key(*std::min_element(values.begin(), values.end()));
        const auto hi = three_sum_key(*std::max_element(values.begin(), values.end()));
        if (three_sum_pair(lo, lo) > three_sum_need(goal, lo) || three_sum_pair(hi, hi) < three_sum_need(goal, hi))
        {
            return std::nullopt;
        }
        const auto span = hi - lo;
        if (span == 0)
        {
            return std::array{lo, lo, lo};
        }
        if (span < NTT<>::max_length() / 2 && span <= 4 * values.size())
        {
            // 値域が要素数に比べて狭ければ、度数から整列済みの列を作る。
            std::vector<std::uint8_t> count(span + 1);
            for (const auto value : values)
            {
                auto &copies = count[three_sum_key(value) - lo];
                copies = static_cast<std::uint8_t>(std::min(3, copies + 1));
            }
            // 最小値を使う組は度数表だけで確かめ、その分の整列を省ける。
            const auto sum = goal - 3 * lo;
            for (auto y = sum > span ? sum - span : 0; y <= sum / 2; ++y)
            {
                const auto z = sum - y;
                if (count[y] > (y == 0) && count[z] > ((z == 0) + (z == y)))
                {
                    return std::array{lo, lo + y, lo + z};
                }
            }
            std::vector<std::uint64_t> ordered;
            ordered.reserve(std::min(values.size(), 3 * count.size()));
            for (std::size_t j = 1; j < count.size(); ++j)
            {
                for (unsigned k = 0; k < count[j]; ++k)
                {
                    ordered.push_back(lo + j);
                }
            }
            return three_sum_sorted(ordered, goal);
        }
    }

    std::vector<std::uint64_t> sorted(values.size());
    std::transform(values.begin(), values.end(), sorted.begin(), three_sum_key);
    RadixSort(sorted);
    // 同じ値を4個以上使うことはない。
    std::size_t used = 0;
    for (const auto key : sorted)
    {
        if (used < 3 || sorted[used - 3] != key)
        {
            sorted[used++] = key;
        }
    }
    return three_sum_sorted(std::span(sorted).first(used), goal);
}
} // namespace detail

inline std::optional<std::array<std::size_t, 3>> three_sum_indices(std::span<const std::int64_t> values, std::int64_t target = 0)
{
    const auto keys = detail::three_sum_keys(values, target);
    if (!keys)
    {
        return std::nullopt;
    }
    std::array<std::size_t, 3> indices{};
    for (std::size_t i = 0; i < 3; ++i)
    {
        const auto key = (*keys)[i];
        const auto from = i != 0 && key == (*keys)[i - 1] ? indices[i - 1] + 1 : 0;
        const auto value = static_cast<std::int64_t>(key ^ (std::uint64_t{1} << 63));
        const auto tail = values.subspan(from);
        indices[i] = from + static_cast<std::size_t>(std::find(tail.begin(), tail.end(), value) - tail.begin());
    }
    std::sort(indices.begin(), indices.end());
    return indices;
}

inline bool has_three_sum(std::span<const std::int64_t> values, std::int64_t target = 0)
{
    return detail::three_sum_keys(values, target).has_value();
}

#endif
