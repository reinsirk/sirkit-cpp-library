// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_FLOOR_QUOTIENTS_TEST_SOURCE
#define SIRKIT_FLOOR_QUOTIENTS_TEST_SOURCE "../../../Math/Floor_Quotients.cpp"
#endif
#include SIRKIT_FLOOR_QUOTIENTS_TEST_SOURCE
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <set>
#include <vector>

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
