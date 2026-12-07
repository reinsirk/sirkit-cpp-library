// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Range_Inversions.cpp"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <utility>
#include <vector>

int main()
{
    try
    {
        sirkit::detail::check_range_inversion_size(std::uint64_t{1} << 32);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
    std::mt19937 random(481);
    for (std::size_t n = 0; n < 110; ++n)
    {
        std::vector<int> values(n);
        for (auto &x : values)
        {
            x = static_cast<int>(random() % 19) - 9;
        }
        std::vector<std::pair<std::size_t, std::size_t>> queries;
        for (int q = 0; q < 500; ++q)
        {
            auto l = random() % (n + 1), r = random() % (n + 1);
            if (l > r)
            {
                std::swap(l, r);
            }
            queries.emplace_back(l, r);
        }
        queries.emplace_back(0, n);
        const auto result = sirkit::range_inversion_counts(values, queries);
        for (std::size_t q = 0; q < result.size(); ++q)
        {
            const auto [l, r] = queries[q];
            std::uint64_t count = 0;
            for (auto i = l; i < r; ++i)
            {
                for (auto j = i + 1; j < r; ++j)
                {
                    count += values[i] > values[j];
                }
            }
            assert(result[q] == count);
        }
        assert(sirkit::inversion_count(values) == result.back());
        assert(sirkit::range_inversion_counts(values, {}).empty());
    }

    constexpr std::size_t n = 5000;
    std::vector<int> repeated(n);
    for (auto &value : repeated)
    {
        constexpr auto lo = std::numeric_limits<int>::min();
        constexpr auto hi = std::numeric_limits<int>::max();
        constexpr int alphabet[]{lo, -42, -1, 0, 42, hi};
        value = alphabet[random() % 6];
    }
    std::vector<std::pair<std::size_t, std::size_t>> many_ranges;
    for (std::size_t i = 0; i < 2400; ++i)
    {
        auto left = random() % (n + 1), right = random() % (n + 1);
        if (left > right)
        {
            std::swap(left, right);
        }
        many_ranges.emplace_back(left, right);
    }
    many_ranges.emplace_back(n, n);
    many_ranges.emplace_back(0, n);
    const auto many_results = sirkit::range_inversion_counts(repeated, many_ranges);
    for (std::size_t i = 0; i < many_ranges.size(); ++i)
    {
        const auto [left, right] = many_ranges[i];
        std::uint64_t expected = 0;
        // A fixed alphabet lets the reference extend right in constant time.
        std::uint32_t seen[6]{};
        constexpr int alphabet[]{std::numeric_limits<int>::min(), -42, -1, 0, 42, std::numeric_limits<int>::max()};
        for (auto j = left; j < right; ++j)
        {
            const auto rank = std::find(std::begin(alphabet), std::end(alphabet), repeated[j]) - std::begin(alphabet);
            for (auto k = rank + 1; k < 6; ++k)
            {
                expected += seen[k];
            }
            ++seen[rank];
        }
        assert(many_results[i] == expected);
    }

    std::vector<std::uint64_t> descending(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        descending[i] = std::numeric_limits<std::uint64_t>::max() - i;
    }
    const auto descending_results = sirkit::range_inversion_counts(descending, many_ranges);
    for (std::size_t i = 0; i < descending_results.size(); ++i)
    {
        const auto [left, right] = many_ranges[i];
        const auto length = static_cast<std::uint64_t>(right - left);
        assert(descending_results[i] == (length < 2 ? 0 : length * (length - 1) / 2));
    }
    const std::pair<std::size_t, std::size_t> sparse_ranges[]{
        {5, n - 1}, {0, 100}, {10, 12}, {4750, 4751}, {4800, 4900}, {4880, 4960},
    };
    const auto sparse_results = sirkit::range_inversion_counts(descending, sparse_ranges);
    for (std::size_t i = 0; i < sparse_results.size(); ++i)
    {
        const auto [left, right] = sparse_ranges[i];
        assert(sparse_results[i] == (right - left) * (right - left - 1) / 2);
    }
    // Repeated requests select the Fenwick path even with many queries.
    const std::vector<std::pair<std::size_t, std::size_t>> repeated_ranges(1500, {n - 2, n});
    for (auto count : sirkit::range_inversion_counts(descending, repeated_ranges))
    {
        assert(count == 1);
    }
    const std::pair<std::size_t, std::size_t> trivial_ranges[]{{0, 0}, {2, 3}, {n, n}};
    for (auto count : sirkit::range_inversion_counts(descending, trivial_ranges))
    {
        assert(count == 0);
    }
    for (auto &value : descending)
    {
        value = 1;
    }
    assert(sirkit::inversion_count(descending) == 0);
#ifndef SKIP_RUNTIME_CHECKS
    const std::vector<int> values{4};
    for (const auto &query : {std::pair<std::size_t, std::size_t>{1, 0}, {0, 2}})
    {
        try
        {
            sirkit::range_inversion_counts(values, {&query, 1});
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
}
