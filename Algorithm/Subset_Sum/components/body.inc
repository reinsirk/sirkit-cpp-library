#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>
#ifndef SIRKIT_SUBSET_SUM_DEFINED
#define SIRKIT_SUBSET_SUM_DEFINED

inline std::optional<std::vector<std::size_t>> subset_sum(std::span<const std::size_t> values, std::size_t target)
{
    std::vector<std::size_t> result;
    if (target == 0)
    {
        return result;
    }
    std::size_t possible = 0;
    for (auto value : values)
    {
        if (value <= target)
        {
            possible += std::min(value, target - possible);
        }
    }
    if (possible < target)
    {
        return std::nullopt;
    }
    if (target >= result.max_size())
    {
        throw std::length_error("subset_sum: target too large");
    }

    // 初めて到達した和だけ書き、復元時も到達済みの和だけを読む。
    auto choice = std::make_unique_for_overwrite<std::size_t[]>(target + 1);
    constexpr unsigned kBits = 64;
    constexpr auto kOnes = std::numeric_limits<std::uint64_t>::max();
    const auto high = target / kBits;
    const auto last_mask = kOnes >> (kBits - 1 - target % kBits);
    std::vector<std::uint64_t> reachable(high + 1);
    reachable[0] = 1;
    std::size_t limit = 0, first = 0;
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const auto value = values[i];
        if (value == 0 || value > target)
        {
            continue;
        }
        const auto whole = value / kBits;
        const auto bits = value % kBits;
        // 既に全ビットが立った接頭部と、処理済みの値の総和を超える部分は変化しない。
        limit += std::min(value, target - limit);
        const auto low = std::max(whole, first);
        // 上位から移すことで、同じ要素を2回使わない。
        for (auto word = limit / kBits + 1; word-- > low;)
        {
            auto added = reachable[word - whole] << bits;
            if (bits != 0 && word > whole)
            {
                added |= reachable[word - whole - 1] >> (kBits - bits);
            }
            if (word == high)
            {
                added &= last_mask;
            }
            auto fresh = added & ~reachable[word];
            reachable[word] |= added;
            while (fresh != 0)
            {
                const auto sum = word * kBits + std::countr_zero(fresh);
                choice[sum] = i;
                fresh &= fresh - 1;
            }
        }
        if ((reachable[high] >> (target % kBits)) != 0)
        {
            for (auto sum = target; sum != 0;)
            {
                const auto index = choice[sum];
                result.push_back(index);
                sum -= values[index];
            }
            std::ranges::reverse(result);
            return result;
        }
        // 目標ビットが未到達なので、最後のワードまでには必ず止まる。
        while (reachable[first] == kOnes) ++first;
    }
    return std::nullopt;
}

#endif