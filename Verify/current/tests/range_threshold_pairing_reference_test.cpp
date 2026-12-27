// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Range_Threshold_Pairing.cpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <random>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using sirkit::RangeThresholdPairing;

template <class Exception, class Operation>
void must_throw(Operation operation)
{
    bool caught = false;
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        caught = true;
    }
    assert(caught);
}

void check(const RangeThresholdPairing &index, const std::vector<int> &first, int l, int r, int expected)
{
    assert(index.size() == static_cast<int>(first.size()));
    assert(index.max_pairs(l, r) == expected);
    const auto pairs = index.pairs(l, r);
    assert(static_cast<int>(pairs.size()) == expected);
    assert(expected * 2 <= r - l);
    for (int i = 0; i < expected; ++i)
    {
        const auto [x, y] = pairs[i];
        assert(x == l + i && y == r - expected + i);
        assert(l <= x && x < y && y < r);
        assert(first[x] <= y);
    }
}

// 小さな列では、使える添字の集合ごとに最小の添字を捨てる場合と全候補と組む場合を試す。
void check_small(const std::vector<int> &first)
{
    const int n = static_cast<int>(first.size());
    const RangeThresholdPairing direct(first);
    const auto positions = std::views::iota(0, n);
    const RangeThresholdPairing by_rule(positions, [&](int i, int j)
                                        {
                                            assert(i < j);
                                            return first[i] <= j;
                                        });
    std::vector<int> dp(1u << n);
    for (unsigned mask = 1; mask < dp.size(); ++mask)
    {
        const int i = std::countr_zero(mask);
        const unsigned rest = mask & (mask - 1);
        int best = dp[rest];
        for (unsigned bits = rest; bits; bits &= bits - 1)
        {
            const int j = std::countr_zero(bits);
            if (first[i] <= j)
            {
                best = std::max(best, 1 + dp[rest ^ (1u << j)]);
            }
        }
        dp[mask] = best;
    }
    for (int l = 0; l <= n; ++l)
    {
        for (int r = l; r <= n; ++r)
        {
            const unsigned interval = (1u << r) - (1u << l);
            check(direct, first, l, r, dp[interval]);
            check(by_rule, first, l, r, dp[interval]);
        }
    }
}

void enumerate(std::vector<int> &first, int i)
{
    const int n = static_cast<int>(first.size());
    if (i == n)
    {
        check_small(first);
        return;
    }
    for (int j = i ? std::max(i + 1, first[i - 1]) : 1; j <= n; ++j)
    {
        first[i] = j;
        enumerate(first, i + 1);
    }
}

// 長い区間では前半と後半を並べ、左端から利用できる相手を一つずつ取る。
int greedy(const std::vector<int> &first, int l, int r)
{
    int i = l;
    for (int j = r - (r - l) / 2; j < r; ++j)
    {
        if (first[i] <= j)
        {
            ++i;
        }
    }
    return i - l;
}

void check_blocks()
{
    std::mt19937 rng(3882026);
    constexpr int block = std::numeric_limits<unsigned>::digits;
    for (const int n : {block - 1, block, block + 1, 2 * block - 1, 2 * block, 2 * block + 1,
                        3 * block, 3 * block + 1, 4 * block, 8 * block + 7, 64 * block + 1})
    {
        for (int kind = 0; kind < 5; ++kind)
        {
            std::vector<int> first(n);
            int next = 0;
            for (int i = 0; i < n; ++i)
            {
                if (kind == 0)
                {
                    next = i + 1;
                }
                else if (kind == 1)
                {
                    next = n;
                }
                else if (kind == 2)
                {
                    next = i < n / 2 ? n / 2 : n;
                }
                else if (kind == 3)
                {
                    next = i + block + 1;
                }
                else
                {
                    next = std::max(i + 1, next + static_cast<int>(rng() % 3));
                }
                first[i] = std::min(n, next);
            }
            const RangeThresholdPairing index(first);
            for (int q = 0; q < 500; ++q)
            {
                int l = rng() % (n + 1), r = rng() % (n + 1);
                if (l > r)
                {
                    std::swap(l, r);
                }
                check(index, first, l, r, greedy(first, l, r));
            }
            for (int l = 0; l < std::min(block, n); ++l)
            {
                check(index, first, l, n, greedy(first, l, n));
                for (int width : {block - 1, block, block + 1, 2 * block - 1, 2 * block, 2 * block + 1})
                {
                    const int r = std::min(n, l + width);
                    check(index, first, l, r, greedy(first, l, r));
                }
            }
        }
    }
}

void check_ownership()
{
    std::deque<std::int64_t> a{-8, -5, -4, -4, -1, 0, 8};
    int calls = 0;
    const RangeThresholdPairing saved(a, [delta = std::make_unique<int>(4), &calls](auto x, auto y)
                                      {
                                          ++calls;
                                          return y - x >= *delta;
                                      });
    assert(calls > 0 && calls <= 2 * saved.size());
    const int before = calls;
    std::vector<int> first{2, 4, 5, 5, 6, 6, 7};
    auto temporary = first;
    RangeThresholdPairing original(temporary);
    std::ranges::fill(temporary, 0);
    temporary.clear();
    std::ranges::fill(a, 0);
    a.clear();
    auto moved = std::move(original);
    auto copy = saved;
    for (int l = 0; l <= saved.size(); ++l)
    {
        for (int r = l; r <= saved.size(); ++r)
        {
            const int expected = greedy(first, l, r);
            check(saved, first, l, r, expected);
            check(copy, first, l, r, expected);
            check(moved, first, l, r, expected);
        }
    }
    assert(before == calls);
    constexpr int n = 200000;
    constexpr int distance = 153;
    const RangeThresholdPairing fixed(std::views::iota(0, n), [](int i, int j)
                                      {
                                          return j - i >= distance;
                                      });
    for (int l = 0; l <= n; ++l)
    {
        const int width = n - l;
        assert(fixed.max_pairs(l, n) == std::max(0, std::min(width / 2, width - distance)));
    }
    assert(fixed.pairs(0, n).size() == n / 2);
}

void check_invalid()
{
    must_throw<std::length_error>([]
                                  {
                                      const auto too_many = std::views::iota(std::size_t{0}, std::size_t{std::numeric_limits<int>::max()} + 1);
                                      RangeThresholdPairing index(too_many, [](auto, auto)
                                                                  {
                                                                      return false;
                                                                  });
                                  });
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &bad : {std::vector<int>{0}, std::vector<int>{-1}, std::vector<int>{2},
                            std::vector<int>{4, 2, 3, 4}, std::vector<int>{1, 3, 2}})
    {
        must_throw<std::invalid_argument>([&]
                                          {
                                              RangeThresholdPairing index(bad);
                                          });
    }
    const RangeThresholdPairing index(std::array{1, 2});
    must_throw<std::out_of_range>([&]
                                  {
                                      (void)index.max_pairs(-1, 1);
                                  });
    must_throw<std::out_of_range>([&]
                                  {
                                      (void)index.max_pairs(1, 0);
                                  });
    must_throw<std::out_of_range>([&]
                                  {
                                      (void)index.pairs(0, 3);
                                  });
#endif
}
} // namespace

int main([[maybe_unused]] int argc, [[maybe_unused]] char **argv)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (argc == 2 && std::string_view(argv[1]) == "invalid")
    {
        const RangeThresholdPairing index(std::array{1, 2});
        (void)index.max_pairs(0, 3);
        return 1;
    }
#endif
    for (int n = 0; n <= 8; ++n)
    {
        std::vector<int> first(n);
        enumerate(first, 0);
    }
    check_blocks();
    check_ownership();
    check_invalid();
}
