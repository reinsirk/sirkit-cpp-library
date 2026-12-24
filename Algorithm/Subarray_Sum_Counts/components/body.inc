#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#ifndef SIRKIT_SUBARRAY_SUM_COUNTS_DEFINED
#define SIRKIT_SUBARRAY_SUM_COUNTS_DEFINED

struct SubarraySumBounds
{
    std::optional<std::int64_t> minimum_sum = std::nullopt;
    std::optional<std::int64_t> maximum_sum = std::nullopt;
    std::size_t minimum_length = 1;
    std::size_t maximum_length = std::numeric_limits<std::size_t>::max();
};

namespace reinsirk::detail
{
inline void CheckSubarraySumCountSize(std::size_t size)
{
    // 累積和には空接頭辞も入るため、座標数に1個分を追加する。
    if (size >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("count_subarrays_by_sum: too many values");
    }
}

inline std::int64_t AddSubarraySumPrefix(std::int64_t prefix, std::int64_t delta)
{
#ifndef SKIP_RUNTIME_CHECKS
    if ((delta > 0 && prefix > std::numeric_limits<std::int64_t>::max() - delta) ||
        (delta < 0 && prefix < std::numeric_limits<std::int64_t>::min() - delta))
    {
        throw std::overflow_error("count_subarrays_by_sum: prefix sum overflow");
    }
#endif
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(prefix) + static_cast<std::uint64_t>(delta));
}

inline std::uint64_t CountFixedLengthSubarraySums(std::span<const std::int64_t> values, SubarraySumBounds bounds)
{
    using Limits = std::numeric_limits<std::int64_t>;
    const auto length = bounds.minimum_length;
    std::uint64_t answer = 0;
    std::int64_t x = 0, y = 0;
    for (std::size_t r = 0; r < length - 1; ++r) x = AddSubarraySumPrefix(x, values[r]);
    for (std::size_t r = length; r <= values.size(); ++r)
    {
        x = AddSubarraySumPrefix(x, values[r - 1]);
        // Both prefix sums fit, but their difference need not.
        if (y > 0 && x < Limits::min() + y) answer += !bounds.minimum_sum;
        else if (y < 0 && x > Limits::max() + y) answer += !bounds.maximum_sum;
        else answer += x - y >= bounds.minimum_sum.value_or(Limits::min())
                    && x - y <= bounds.maximum_sum.value_or(Limits::max());
        y += values[r - length];
    }
    return answer;
}

inline std::uint64_t CountNonnegativeSubarraySums(std::span<const std::int64_t> values, SubarraySumBounds bounds)
{
    std::uint64_t answer = 0;
    std::size_t first = 0, stop = 0;
    std::int64_t sum = 0, first_sum = 0, stop_sum = 0;
    for (std::size_t right = 1; right <= values.size(); ++right)
    {
        sum = AddSubarraySumPrefix(sum, values[right - 1]);
        if (right < bounds.minimum_length) continue;
        // 左端を右に動かすほど区間和が減るため、上下限で許される左端は連続する。
        if (bounds.maximum_sum)
        {
            while (first < right && sum - first_sum > *bounds.maximum_sum)
            {
                first_sum += values[first++];
            }
        }
        if (bounds.minimum_sum)
        {
            while (stop < right && sum - stop_sum >= *bounds.minimum_sum)
            {
                stop_sum += values[stop++];
            }
        }
        else
        {
            stop = right;
        }
        const std::size_t first_by_length = right > bounds.maximum_length ? right - bounds.maximum_length : 0;
        const std::size_t begin = std::max(first, first_by_length);
        const std::size_t end = std::min(stop, right - bounds.minimum_length + 1);
        if (begin < end)
        {
            answer += end - begin;
        }
    }
    return answer;
}

// Stable byte passes give the order of the prefix indices without comparison sorting.
inline std::vector<int> OrderedSubarrayPrefixes(const std::vector<std::int64_t> &prefix,
                                                std::int64_t minimum, std::uint64_t width)
{
    // Only sort the first index of each run. Ignore constant zero bytes
    // (including common trailing factors of two in the input).
    std::vector<int> order;
    order.reserve(prefix.size());
    order.push_back(0);
    std::uint64_t mask = std::uint64_t(prefix[0]) - std::uint64_t(minimum);
    for (int i = 1; i < int(prefix.size()); ++i)
    {
        if (prefix[i] == prefix[i - 1]) continue;
        order.push_back(i);
        mask |= std::uint64_t(prefix[i]) - std::uint64_t(minimum);
    }
    std::vector<int> tmp(order.size());
    for (int shift = std::countr_zero(mask); shift < std::bit_width(width); shift += 8)
    {
        if (((mask >> shift) & 255) == 0) continue;
        const auto digit = [&](int i) {
            return ((std::uint64_t(prefix[i]) - std::uint64_t(minimum)) >> shift) & 255;
        };
        std::array<int, 256> pos{};
        for (int i : order) ++pos[digit(i)];
        int total = 0;
        for (auto &x : pos)
        {
            total += x;
            x = total - x;
        }
        for (int i : order) tmp[pos[digit(i)]++] = i;
        order.swap(tmp);
    }
    return order;
}

// All thresholds move in sorted order. Clip before subtraction, including INT64_MIN.
inline std::vector<int> SubarrayPrefixLimits(const std::vector<std::int64_t> &keys,
                                             std::int64_t offset, bool upper)
{
    int j = 0;
    const auto size = static_cast<int>(keys.size());
    std::vector<int> result;
    result.reserve(size);
    for (auto value : keys)
    {
        if (offset > 0 && value < std::numeric_limits<std::int64_t>::min() + offset)
        {
            result.push_back(0);
            continue;
        }
        if (offset < 0 && value > std::numeric_limits<std::int64_t>::max() + offset)
        {
            result.push_back(size);
            continue;
        }
        const auto limit = value - offset;
        while (j < size && keys[j] < limit) ++j;
        result.push_back(j + (upper && j < size && keys[j] == limit));
    }
    return result;
}

// Wide gaps can separate just a handful of distinct sums, e.g. alternating
// large positive and negative terms. Bound the trial cost by a constant per key.
inline bool TrySmallSubarrayRanks(const std::vector<std::int64_t> &prefix,
                                  std::vector<std::int64_t> &keys, std::vector<int> &ranks)
{
    constexpr int capacity = 64;
    std::array<int, 256> slot{};
    std::array<int, capacity> remap{};
    for (std::size_t i = 0; i < prefix.size(); ++i)
    {
        const auto x = prefix[i];
        auto h = (std::uint64_t(x) * 0x9e3779b97f4a7c15ULL) >> 56;
        const auto home = h;
        while (slot[h] && keys[slot[h] - 1] != x)
        {
            h = (h + 1) & 255;
            if (((h - home) & 255) == 4) return false;
        }
        if (slot[h] == 0)
        {
            if (keys.size() == capacity) return false;
            keys.push_back(x);
            slot[h] = int(keys.size());
        }
        ranks[i] = slot[h] - 1;
    }
    const auto original = keys;
    std::sort(keys.begin(), keys.end());
    for (std::size_t i = 0; i < keys.size(); ++i)
        remap[i] = int(std::lower_bound(keys.begin(), keys.end(), original[i]) - keys.begin());
    for (int &rank : ranks) rank = remap[rank];
    return true;
}

inline std::uint64_t CountSignedSubarraySums(const std::vector<std::int64_t> &prefix, SubarraySumBounds bounds)
{
    using U = std::uint64_t;
    const auto first = bounds.minimum_length, last = bounds.maximum_length;
    U answer = 0;
    const auto minimum = *std::min_element(prefix.begin(), prefix.end());
    const auto maximum = *std::max_element(prefix.begin(), prefix.end());
    const U width = U(maximum) - U(minimum);
    std::vector<int> ranks(prefix.size());
    std::vector<std::int64_t> keys;
    if (width < prefix.size())
    {
        keys.resize(width + 1);
        for (U i = 0; i <= width; ++i) keys[i] = minimum + std::int64_t(i);
        for (std::size_t i = 0; i < prefix.size(); ++i) ranks[i] = int(prefix[i] - minimum);
    }
    else if (!TrySmallSubarrayRanks(prefix, keys, ranks))
    {
        keys.clear();
        keys.reserve(prefix.size());
        const auto order = OrderedSubarrayPrefixes(prefix, minimum, width);
        for (int i : order)
        {
            if (keys.empty() || keys.back() != prefix[i]) keys.push_back(prefix[i]);
            ranks[i] = static_cast<int>(keys.size()) - 1;
        }
        if (order.size() < prefix.size())
            for (std::size_t i = 1; i < prefix.size(); ++i)
                if (prefix[i] == prefix[i - 1]) ranks[i] = ranks[i - 1];
    }
    const auto size = static_cast<int>(keys.size());
    if (bounds.minimum_sum && bounds.minimum_sum == bounds.maximum_sum)
    {
        // Map each left prefix to the required right prefix. A missing key
        // maps to a sentinel just past the last queried rank.
        const auto target = *bounds.minimum_sum;
        std::vector<int> match;
        if (target != 0)
        {
            match.assign(size, size);
            const auto lower = SubarrayPrefixLimits(keys, target, false);
            for (int i = 0; i < size; ++i)
            {
                const int j = lower[i];
                if (j < size && U(keys[i]) - U(keys[j]) == U(target)) match[j] = i;
            }
        }
        std::vector<int> freq(keys.size() + 1);
        const auto index = [&](std::size_t i) { return target ? match[ranks[i]] : ranks[i]; };
        for (std::size_t r = first; r < prefix.size(); ++r)
        {
            ++freq[index(r - first)];
            if (r > last) --freq[index(r - last - 1)];
            answer += freq[ranks[r]];
        }
        return answer;
    }
    const auto lower = bounds.maximum_sum ? SubarrayPrefixLimits(keys, *bounds.maximum_sum, false)
                                          : std::vector<int>();
    const auto upper = bounds.minimum_sum ? SubarrayPrefixLimits(keys, *bounds.minimum_sum, true)
                                          : std::vector<int>();
    FenwickTree<int> active(size);
    for (std::size_t r = first; r < prefix.size(); ++r)
    {
        active.add(ranks[r - first], 1);
        if (r > last) active.add(ranks[r - last - 1], -1);
        const int begin = lower.empty() ? 0 : lower[ranks[r]];
        const int end = upper.empty() ? size : upper[ranks[r]];
        answer += static_cast<std::uint64_t>(active.sum(begin, end));
    }
    return answer;
}
} // namespace reinsirk::detail

[[nodiscard]] inline std::uint64_t count_subarrays_by_sum(std::span<const std::int64_t> values, SubarraySumBounds bounds = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (bounds.minimum_length == 0 || bounds.minimum_length > bounds.maximum_length)
    {
        throw std::invalid_argument("count_subarrays_by_sum: invalid lengths");
    }
    if (bounds.minimum_sum && bounds.maximum_sum && *bounds.minimum_sum > *bounds.maximum_sum)
    {
        throw std::invalid_argument("count_subarrays_by_sum: invalid sums");
    }
#endif
    if (values.size() < bounds.minimum_length)
    {
        return 0;
    }
    reinsirk::detail::CheckSubarraySumCountSize(values.size());
    if (!bounds.minimum_sum && !bounds.maximum_sum)
    {
#ifndef SKIP_RUNTIME_CHECKS
        std::int64_t prefix = 0;
        for (auto x : values) prefix = reinsirk::detail::AddSubarraySumPrefix(prefix, x);
#endif
        const std::uint64_t longest = values.size() - bounds.minimum_length + 1;
        const auto lengths = std::min(values.size(), bounds.maximum_length) - bounds.minimum_length + 1;
        return lengths * (2 * longest - lengths + 1) / 2;
    }
    if (bounds.minimum_length == bounds.maximum_length)
        return reinsirk::detail::CountFixedLengthSubarraySums(values, bounds);
    if (std::ranges::all_of(values, [](auto x) { return x >= 0; }))
    {
        return reinsirk::detail::CountNonnegativeSubarraySums(values, bounds);
    }
    std::vector<std::int64_t> prefix(values.size() + 1);
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        prefix[i + 1] = reinsirk::detail::AddSubarraySumPrefix(prefix[i], values[i]);
    }

    return reinsirk::detail::CountSignedSubarraySums(prefix, bounds);
}

#endif
