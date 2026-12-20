// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_PREFIX_SUM_TEST_SOURCE
#define SIRKIT_PREFIX_SUM_TEST_SOURCE "../../../Algorithm/Prefix_Sum.cpp"
#endif
#include SIRKIT_PREFIX_SUM_TEST_SOURCE
#include <array>
#include <cassert>
#include <cstdint>
#include <numeric>
#include <limits>
#include <utility>

int main()
{
    using Sum = sirkit::PrefixSum<std::int64_t>;
    Sum empty;
    assert(empty.size() == 0 && empty.prefix(0) == 0 && empty.sum(0, 0) == 0);
    const std::array<std::int64_t, 5> values{3'000'000'000LL, -8, 7, 4'000'000'000LL, -4};
    const Sum sums(values);
    std::size_t calls = 0;
    Sum generated(values.size(), [&](std::size_t i)
                  {
                      assert(i == calls);
                      ++calls;
                      return values[i];
                  });
    const Sum moved(std::move(generated));
    assert(calls == values.size() && moved.size() == calls);
    const Sum zero(0, [&](std::size_t) { ++calls; return 1; });
    assert(zero.sum(0, 0) == 0 && calls == values.size());
    assert(sums.size() == values.size());
    for (std::size_t right = 0; right <= values.size(); ++right)
    {
        assert(sums.prefix(right) == std::accumulate(values.begin(), values.begin() + right, std::int64_t{0}));
        for (std::size_t left = 0; left <= right; ++left)
        {
            const auto expected = std::accumulate(values.begin() + left, values.begin() + right, std::int64_t{0});
            assert(moved.sum(left, right) == expected);
            assert(sums.sum(left, right) == expected);
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        Sum too_large(std::numeric_limits<std::size_t>::max(), [](std::size_t) { return 0; });
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
    const auto out_of_range = [](auto operation)
    {
        try
        {
            operation();
        }
        catch (const std::out_of_range &)
        {
            return true;
        }
        return false;
    };
    assert(out_of_range([&]
                        {
                            sums.prefix(6);
                        }));
    assert(out_of_range([&]
                        {
                            sums.sum(2, 1);
                        }));
    assert(out_of_range([&]
                        {
                            sums.sum(0, 6);
                        }));
#endif
}
