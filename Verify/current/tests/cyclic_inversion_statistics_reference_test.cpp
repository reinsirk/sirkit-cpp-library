// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Cyclic_Inversion_Statistics.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numeric>
#include <random>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
template <class Range, class Compare>
void check(const sirkit::CyclicInversionStatistics &counts, const Range &values, Compare less)
{
    const auto n = values.size();
    std::vector<std::int64_t> expected(n);
    for (std::size_t start = 0; start < n; ++start)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            for (std::size_t j = i + 1; j < n; ++j)
            {
                expected[start] += less(values[(start + j) % n], values[(start + i) % n]);
            }
        }
    }
    assert(counts.size() == n && counts.empty() == values.empty());
    assert(counts.inversion_count() == (n == 0 ? 0 : expected[0]));
    assert(counts.left_rotation_counts() == expected);
    assert(counts.rotation_inversion_sum() == std::accumulate(expected.begin(), expected.end(), std::int64_t{0}));
}
}

int main()
{
    sirkit::CyclicInversionStatistics empty;
    check(empty, std::array<int, 0>{}, std::less<>{});
    check(sirkit::CyclicInversionStatistics(std::array<int, 0>{}), std::array<int, 0>{}, std::less<>{});
    check(sirkit::CyclicInversionStatistics(std::array{7}), std::array{7}, std::less<>{});
    const std::vector<int> descending{4, 3, 2, 1};
    check(sirkit::CyclicInversionStatistics(descending), descending, std::less<>{});
    const std::array ordered{10, 0, -6, -6, 4};
    sirkit::CyclicInversionStatistics reverse(ordered, std::greater<>{});
    check(reverse, ordered, std::greater<>{});
    const std::vector<bool> bits{true, false, true, false};
    check(sirkit::CyclicInversionStatistics(bits), bits, std::less<>{});

    const auto bucket_less = [](int a, int b)
    {
        return a / 3 < b / 3;
    };
    std::mt19937 gen(928331);
    for (int trial = 0; trial < 160; ++trial)
    {
        std::vector<int> numbers(gen() % 15 + 2);
        for (auto &value : numbers)
        {
            value = static_cast<int>(gen() % 17) - 8;
        }
        sirkit::CyclicInversionStatistics ordinary(numbers);
        sirkit::CyclicInversionStatistics buckets(numbers, bucket_less);
        for (int step = 0; step < 70; ++step)
        {
            const auto position = gen() % (numbers.size() - 1);
            ordinary.swap_adjacent(position);
            buckets.swap_adjacent(position);
            std::swap(numbers[position], numbers[position + 1]);
            check(ordinary, numbers, std::less<>{});
            check(buckets, numbers, bucket_less);
        }
    }

    // 短い区間の延長、奇数本の併合、同値を挟んだ降順を調べる。
    for (const int n : {23, 24, 25, 47, 48, 49, 71, 72, 73, 95, 96, 97})
    {
        std::vector<int> values(n);
        for (auto &v : values)
        {
            v = static_cast<int>(gen() % 19);
        }
        check(sirkit::CyclicInversionStatistics(values), values, std::less<>{});
        check(sirkit::CyclicInversionStatistics(values, std::greater<>{}), values, std::greater<>{});
    }
    // 同値の判定は比較関数に従う。最後の要素で代表数の上限を超える場合も含める。
    for (const int n : {255, 256, 384})
    {
        std::vector<int> values(n);
        for (auto &v : values)
        {
            v = static_cast<int>(gen() % (3 * (n / 128)));
        }
        check(sirkit::CyclicInversionStatistics(values, bucket_less), values, bucket_less);
        values.back() = 15;
        check(sirkit::CyclicInversionStatistics(values, bucket_less), values, bucket_less);
    }
    std::vector<int> groups(256);
    for (int i = 0; i < 256; ++i)
    {
        groups[i] = i % 2;
    }
    groups.back() = 2;
    check(sirkit::CyclicInversionStatistics(groups), groups, std::less<>{});
    std::vector<int> repeated(512 * 128);
    for (int i = 0; i < 512 * 128; ++i)
    {
        repeated[i] = 511 - i % 512;
    }
    const auto within = 512LL * 511 / 2;
    assert(sirkit::CyclicInversionStatistics(repeated).inversion_count() == within * 128 * 129 / 2);

    std::vector<int> halves(200'000);
    std::iota(halves.begin(), halves.end(), 0);
    std::rotate(halves.begin(), halves.begin() + 100'000, halves.end());
    const sirkit::CyclicInversionStatistics shifted(halves);
    assert(shifted.inversion_count() == 10'000'000'000LL);
    assert(shifted.left_rotation_counts()[100'000] == 0);

    auto copied = reverse;
    auto changed = ordered;
    std::swap(changed[0], changed[1]);
    copied.swap_adjacent(0);
    check(reverse, ordered, std::greater<>{});
    check(copied, changed, std::greater<>{});
    auto moved = std::move(copied);
    check(copied, std::array<int, 0>{}, std::less<>{});
    check(moved, changed, std::greater<>{});
    copied = moved;
    check(copied, changed, std::greater<>{});

    bool limit_rejected = false;
    try
    {
        const auto huge = std::views::iota(0LL, 4'294'967'297LL);
        (void)sirkit::CyclicInversionStatistics(huge);
    }
    catch (const std::length_error &)
    {
        limit_rejected = true;
    }
    assert(limit_rejected);
    sirkit::detail::check_cyclic_inversion_length(2'642'246);

#ifndef SKIP_RUNTIME_CHECKS
    for (const auto position : {std::size_t{4}, std::size_t{5}})
    {
        bool index_rejected = false;
        try
        {
            reverse.swap_adjacent(position);
        }
        catch (const std::out_of_range &)
        {
            index_rejected = true;
        }
        assert(index_rejected);
    }
    check(reverse, ordered, std::greater<>{});
#endif
}
