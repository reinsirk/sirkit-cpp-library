// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Subset_Xor_Square_Range.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <vector>

namespace
{
std::uint32_t brute(std::span<const std::uint32_t> values, std::uint32_t mod)
{
    std::vector<std::uint32_t> xors{0};
    for (auto value : values)
    {
        const auto count = xors.size();
        for (std::size_t mask = 0; mask < count; ++mask)
        {
            xors.push_back(xors[mask] ^ value);
        }
    }
    std::uint64_t answer = 0;
    for (auto value : xors)
    {
        answer += std::uint64_t{value} * value % mod;
        answer %= mod;
    }
    return static_cast<std::uint32_t>(answer);
}

template <class Error, class Operation>
void expect_error(Operation operation)
{
    try
    {
        operation();
    }
    catch (const Error &)
    {
        return;
    }
    assert(false);
}

// 2 桁に限定した XOR の出現回数を数え、2 乗の展開式に代入する。
// 同じ桁を 2 回選んだ対は対角項で、それ以外は順序の違う 2 項をまとめる。
std::uint32_t bit_dp(std::span<const std::uint32_t> values, int bits, std::uint32_t mod)
{
    std::uint64_t total = 0;
    for (int j = 0; j < bits; ++j)
    {
        for (int i = 0; i <= j; ++i)
        {
            std::array<std::uint64_t, 4> ways{1, 0, 0, 0};
            for (auto v : values)
            {
                const auto state = ((v >> j) & 1U) * 2 + ((v >> i) & 1U);
                const auto prev = ways;
                for (unsigned k = 0; k < 4; ++k)
                {
                    ways[k] = (prev[k] + prev[k ^ state]) % mod;
                }
            }
            const auto weight = (std::uint64_t{1} << (i + j + (i != j))) % mod;
            total = (total + ways[3] * weight) % mod;
        }
    }
    return static_cast<std::uint32_t>(total);
}

template <int Bits, std::uint32_t Mod>
void check_updates(std::mt19937 &rng)
{
    using Sums = sirkit::SubsetXorSquareRange<Bits, Mod>;
    constexpr auto mask = std::numeric_limits<std::uint32_t>::max() >> (32 - Bits);
    for (std::size_t n : {0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 17, 28, 32, 33, 49, 65, 113, 129})
    {
        std::vector<std::uint32_t> values(n);
        Sums sums(values);
        assert(sums.size() == n && sums.empty() == (n == 0));
#ifndef SKIP_RUNTIME_CHECKS
        expect_error<std::out_of_range>([&]
                                        {
                                            (void)sums.get(n);
                                        });
#endif
        assert(sums.sum_squares(0, n) == 0);
        if (n == 0)
        {
            continue;
        }
        auto check = [&](std::size_t l, std::size_t r)
        {
            auto part = std::span(values).subspan(l, r - l);
            auto answer = sums.sum_squares(l, r);
            if (part.size() <= 10)
            {
                assert(answer == brute(part, Mod));
            }
            else
            {
                assert(answer == bit_dp(part, Bits, Mod));
            }
        };
        if constexpr (Bits > 16)
        {
            // 完全なブロックがすべて 0 でも、その外の要素は答えを変える。
            if (n >= 8 && n % 4 != 0)
            {
                values.back() = mask;
                sums.set(n - 1, mask);
                check(0, n);
                check(0, n - 1);
                check(n - 7, n);
                values.back() = 0;
                sums.set(n - 1, 0);
            }
        }
        const auto initial = sums;
        std::fill(values.begin(), values.end(), mask);
        for (std::size_t i = 0; i < n; ++i)
        {
            sums.set(i, mask);
            assert(sums.get(i) == mask && initial.get(i) == 0);
        }
        check(0, n);
        for (std::size_t length = 0; length <= std::min(n, std::size_t{7}); ++length)
        {
            check(n - length, n);
        }
        for (int j = 0; j < 45; ++j)
        {
            const auto index = rng() % n;
            const auto value = j % 4 ? static_cast<std::uint32_t>(rng()) & mask : 0U;
            values[index] = value;
            sums.set(index, value);
            sums.set(index, value);
            assert(sums.get(index) == value);
            const auto left = rng() % (n + 1), right = rng() % (n + 1);
            check(std::min(left, right), std::max(left, right));
        }
        for (std::size_t l = 0; l < n; ++l)
        {
            check(l, std::min(l + 7, n));
            for (std::size_t k = 4; k <= 6; ++k)
            {
                check(l, std::min(l + k, n));
            }
        }
        check(0, n);
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (Bits < 32)
        {
            expect_error<std::invalid_argument>([&]
                                                {
                                                    sums.set(n - 1, mask + 1);
                                                });
            assert(sums.get(n - 1) == values.back());
            check(0, n);
        }
#endif
    }
}
} // namespace

int main()
{
    constexpr std::uint32_t kMod = 998244353;
    std::mt19937 rng(0x06113792U);
    check_updates<1, 1>(rng);
    check_updates<7, 31>(rng);
    check_updates<8, 16>(rng);
    check_updates<9, 1000000007>(rng);
    check_updates<16, 4294967295U>(rng);
    check_updates<17, 998244353>(rng);
    check_updates<25, 1000000006>(rng);
    check_updates<31, 4294967291U>(rng);
    check_updates<32, 4294967294U>(rng);
    for (std::size_t n = 0; n <= 12; ++n)
    {
        std::vector<std::uint32_t> values(n);
        for (int trial = 0; trial < 32; ++trial)
        {
            for (auto &value : values)
            {
                value = static_cast<std::uint32_t>(rng()) & ((1U << (trial % 31)) - 1U);
            }
            sirkit::SubsetXorSquareRange<> query(values);
            for (int update = 0; update < 4; ++update)
            {
                if (n != 0)
                {
                    const auto index = rng() % n;
                    const auto value = static_cast<std::uint32_t>(rng()) & ((1U << (trial % 31)) - 1U);
                    query.set(index, value);
                    values[index] = value;
                }
                for (std::size_t left = 0; left <= n; ++left)
                {
                    for (std::size_t right = left; right <= n; ++right)
                    {
                        assert(query.sum_squares(left, right) == brute(std::span(values).subspan(left, right - left), kMod));
                    }
                }
            }
        }
    }
    const std::array<std::uint32_t, 5> high{0xFFFFFFFF, 0x80000000, 0x80000000, 0xAAAAAAAA, 0x7FFFFFFF};
    constexpr std::uint32_t kWideEvenMod = 4294967294U;
    sirkit::SubsetXorSquareRange<32, kWideEvenMod> large(high);
    for (std::size_t length = 0; length <= high.size(); ++length)
    {
        assert(large.sum_squares(0, length) == brute(std::span(high).first(length), kWideEvenMod));
    }
    const std::array<std::uint32_t, 2> same{1, 1};
    const sirkit::SubsetXorSquareRange<1, 1> mod_one(same);
    assert(mod_one.sum_squares(0, 2) == 0);
#ifndef SKIP_RUNTIME_CHECKS
    sirkit::SubsetXorSquareRange<> query(same);
    expect_error<std::invalid_argument>([&]
                                        {
                                            query.set(0, 1U << 30);
                                        });
    assert(query.sum_squares(0, 2) == 2);
    expect_error<std::invalid_argument>([&]
                                        {
                                            (void)sirkit::SubsetXorSquareRange<>(high);
                                        });
    expect_error<std::out_of_range>([&]
                                    {
                                        query.set(2, 0);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        (void)query.sum_squares(3, 2);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        (void)query.sum_squares(0, 3);
                                    });
#endif
}
