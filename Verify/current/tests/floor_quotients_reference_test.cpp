// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_FLOOR_QUOTIENTS_TEST_SOURCE
#define SIRKIT_FLOOR_QUOTIENTS_TEST_SOURCE "../../../Math/Floor_Quotients.cpp"
#endif
#include SIRKIT_FLOOR_QUOTIENTS_TEST_SOURCE
#include <algorithm>
#include <cassert>
#include <cfenv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <set>
#include <utility>
#include <vector>

static void check_divisors(std::uint64_t n, std::uint64_t top, std::uint64_t count)
{
    const sirkit::FloorQuotients values(n);
    const auto first = values.size() - top;
    std::uint64_t calls = 0;
    values.for_each(first, first + count, [&](std::uint64_t q)
                    {
                        assert(calls < count && q == n / (top - calls));
                        ++calls;
                    });
    assert(calls == count);
}

int main()
{
    for (std::uint64_t n = 0; n <= 600; ++n)
    {
        std::set<std::uint64_t> reference;
        for (std::uint64_t i = 1; i <= n; ++i)
        {
            reference.insert(n / i);
        }
        const auto result = sirkit::enumerate_quotients(n);
        assert(std::ranges::equal(result, reference));

        const sirkit::FloorQuotients quotients(n);
        assert(quotients.size() == reference.size());
        const auto k = quotients.consecutive_count();
        assert(k * k <= n && (k + 1) * (k + 1) > n);
        if (n <= 40)
        {
            for (std::size_t first = 0; first <= result.size(); ++first)
                for (auto last = first; last <= result.size(); ++last)
                {
                    auto rank = first;
                    quotients.for_each(first, last, [&](auto q)
                                       {
                                           assert(rank < last && q == result[rank]);
                                           ++rank;
                                       });
                    assert(rank == last);
                }
        }
        for (int pass = 0; pass < 2; ++pass)
        {
            auto expected = reference.begin();
            quotients.for_each([&](std::uint64_t q)
                               {
                                   assert(expected != reference.end() && q == *expected);
                                   ++expected;
                               });
            assert(expected == reference.end());
        }

        std::uint64_t current = 1;
        std::size_t blocks = 0;
        sirkit::for_each_floor_quotient(n, [&](auto first, auto last, auto quotient)
                                        {
                                            assert(first == current && first <= last && last <= n);
                                            for (auto i = first; i <= last; ++i)
                                            {
                                                assert(n / i == quotient);
                                            }
                                            assert(last == n || n / (last + 1) < quotient);
                                            current = last + 1;
                                            ++blocks;
                                        });
        assert(current == n + 1);
        assert(blocks == reference.size());
    }

    constexpr std::uint64_t kRoot = 100000;
    for (const auto boundary : {kRoot * kRoot, kRoot * (kRoot + 1)})
    {
        for (const auto n : {boundary - 1, boundary, boundary + 1})
        {
            std::vector<std::uint64_t> descending;
            sirkit::for_each_floor_quotient(n, [&](auto, auto, auto quotient)
                                            { descending.push_back(quotient); });
            const auto result = sirkit::enumerate_quotients(n);
            assert(std::equal(result.begin(), result.end(), descending.rbegin(), descending.rend()));
        }
    }
    constexpr auto kMax = std::numeric_limits<std::uint64_t>::max();
    constexpr std::uint64_t kLargestRoot = (std::uint64_t{1} << 32) - 1;
    constexpr auto kSquare = kLargestRoot * kLargestRoot;
    constexpr auto kRectangle = kLargestRoot * (kLargestRoot + 1);
    assert(sirkit::FloorQuotients(kSquare - 1).size() == 2 * kLargestRoot - 2);
    assert(sirkit::FloorQuotients(kSquare).size() == 2 * kLargestRoot - 1);
    assert(sirkit::FloorQuotients(kRectangle - 1).size() == 2 * kLargestRoot - 1);
    assert(sirkit::FloorQuotients(kRectangle).size() == 2 * kLargestRoot);
    assert(sirkit::FloorQuotients(kMax).size() == 2 * kLargestRoot);
    check_divisors(kMax, kLargestRoot, 65);
    check_divisors(kMax, 65, 65);
    // Exercise both sides of the binary64 cutoff and the int32 quotient limit.
    constexpr std::uint64_t kDoubleLimit = std::uint64_t{1} << 52;
    for (auto n : {kDoubleLimit - 1, kDoubleLimit, kDoubleLimit + 1})
    {
        check_divisors(n, n >> 31, 64);
        check_divisors(n, (n >> 31) + 64, 96);
    }
    // Many divisors of this highly composite integer simultaneously have
    // remainder 0, 1 or d-1 on three adjacent inputs.
    const int previous_rounding = std::fegetround();
    const int modes[] = {previous_rounding,
#ifdef FE_UPWARD
                         FE_UPWARD,
#endif
#ifdef FE_DOWNWARD
                         FE_DOWNWARD,
#endif
#ifdef FE_TOWARDZERO
                         FE_TOWARDZERO,
#endif
    };
    for (int mode : modes)
    {
        if (previous_rounding < 0 || std::fesetround(mode) != 0) continue;
        for (std::uint64_t n : {963761198399ULL, 963761198400ULL, 963761198401ULL})
        {
            for (auto count : {31, 32, 33, 64})
                check_divisors(n, 5040, count);
        }
        // 2^52-1 divided by d is very close to an integer at powers of two.
        check_divisors(kDoubleLimit - 1, (std::uint64_t{1} << 25) + 16, 32);
    }
    if (previous_rounding >= 0) std::fesetround(previous_rounding);
#ifndef SKIP_RUNTIME_CHECKS
    const sirkit::FloorQuotients ten(10);
    for (const auto &[first, last] : {std::pair{3, 2}, std::pair{0, 6}})
    {
        try
        {
            ten.for_each(first, last, [](auto) { assert(false); });
            assert(false);
        }
        catch (const std::out_of_range &) {}
    }
#endif
    struct Stop
    {
    };
    try
    {
        std::uint64_t calls = 0;
        sirkit::for_each_floor_quotient(kMax, [&](auto first, auto last, auto q)
                                        {
                                            ++calls;
                                            assert(first == calls && last == calls && q == kMax / first);
                                            if (calls == 10)
                                            {
                                                throw Stop{};
                                            }
                                        });
        assert(false);
    }
    catch (const Stop &)
    {
    }
}
