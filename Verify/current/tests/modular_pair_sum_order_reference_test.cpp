// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Modular_Pair_Sum_Order.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
void check(std::span<const std::uint64_t> left, std::span<const std::uint64_t> right, std::uint64_t modulus)
{
    const sirkit::ModularPairSumOrder actual(left, right, modulus);
    std::vector<std::uint64_t> expected;
    for (const auto a : left)
    {
        for (const auto b : right)
        {
            const auto first = a % modulus;
            const auto complement = modulus - b % modulus;
            expected.push_back(first >= complement ? first - complement : first + b % modulus);
        }
    }
    std::sort(expected.begin(), expected.end());
    assert(actual.size() == expected.size());
    assert(!actual.kth_smallest(0));
    assert(!actual.kth_smallest(actual.size() + 1));
    for (std::size_t index = 0; index < expected.size(); ++index)
    {
        assert(actual.kth_smallest(index + 1) == expected[index]);
    }
    for (const auto bound : expected)
    {
        const auto position = std::upper_bound(expected.begin(), expected.end(), bound);
        assert(actual.count_at_most(bound) == static_cast<std::uint64_t>(position - expected.begin()));
    }
    assert(actual.count_at_most(modulus) == expected.size());
}
} // namespace

static void check_large(std::vector<std::uint64_t> a, std::vector<std::uint64_t> b, std::uint64_t p)
{
    using U = std::uint64_t;
    const sirkit::ModularPairSumOrder order(a, b, p);
    std::vector<U> result;
    for (auto x : a)
        for (auto y : b)
        {
            U s = (x % p) + (y % p);
            if (s < x % p || s >= p) s -= p;
            result.push_back(s);
        }
    std::sort(result.begin(), result.end());
    for (U k : {U(1), U(2), U(result.size() / 3), U(result.size() - 1), U(result.size())})
    {
        const auto expected = result[k - 1];
        assert(order.kth_smallest(k) == expected);
        const U count = std::upper_bound(result.begin(), result.end(), expected) - result.begin();
        assert(order.count_at_most(expected) == count);
    }
}

int main()
{
    std::mt19937_64 rng(51301);
    for (std::size_t trial = 0; trial < 240; ++trial)
    {
        std::vector<std::uint64_t> left(trial % 13), right(trial % 17);
        for (auto &value : left)
        {
            value = rng() % 80;
        }
        for (auto &value : right)
        {
            value = rng() % 80;
        }
        check(left, right, 1 + rng() % 50);
    }
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    const std::array<std::uint64_t, 5> extremes{0, 1, maximum - 1, maximum - 2, maximum};
    check(extremes, extremes, maximum);
    check(extremes, extremes, 1);

    {
        using V = std::vector<std::uint64_t>;
        for (std::uint64_t p : {maximum, std::uint64_t{151}, std::uint64_t{1000000007}})
        {
            V x(130), y(192);
            for (auto &v : x) v = rng();
            for (auto &v : y) v = rng();
            check_large(x, y, p);
            check_large({1, 2, 3, 25, 60, p - 1}, y, p);
            check_large(y, {1, 60, p - 1}, p);
            std::iota(x.begin(), x.end(), 0);
            std::iota(y.begin(), y.end(), 0);
            check_large(x, y, p);
            check_large({1, 2, 3, 4}, y, p);
            std::fill(y.begin() + 5, y.end(), p - 1);
            std::fill(x.begin(), x.end() - 5, 0);
            check_large(x, y, p);
        }
        V a(162), b(171);
        for (std::size_t i = 0; i < a.size(); ++i) a[i] = i + (i == 81);
        for (std::size_t i = 0; i < b.size(); ++i) b[i] = (i / 4) * 4;
        check_large(a, b, 173);
        check_large(a, b, maximum);
        for (auto &x : b) x += 32;
        const sirkit::ModularPairSumOrder shifted(a, b, maximum);
        assert(shifted.count_at_most(32) == 4);
        for (auto &x : b) x = rng();
        check_large(a, b, 401);
        std::fill(b.begin(), b.end(), 97);
        check_large(a, b, 177);
        V v(2048, maximum);
        for (int i = 0; i < 256; ++i) v[i * 8] = rng();
        check_large(v, {0, 1, maximum - 3}, maximum);
        for (auto &x : v) x = rng();
        check_large(v, {0, maximum - 1}, maximum);
        check_large(v, {1, 2, 3}, 500);
        check_large(v, {1, 2, 3}, 7);
    }

    const std::array<std::uint64_t, 1> left{7}, right{8};
    sirkit::ModularPairSumOrder original(left, right, 11);
    auto moved = std::move(original);
    assert(original.size() == 0 && !original.kth_smallest(1));
    assert(original.count_at_most(maximum) == 0);
    original = moved;
    assert(original.kth_smallest(1) == 4);
    moved = std::move(original);
    assert(moved.kth_smallest(1) == 4 && original.size() == 0);

    assert(sirkit::ModularPairSumOrder(left, {}, 11).count_at_most(0) == 0);
    check(std::span(extremes).first(2), extremes, 11);
    check_large({0, 1, 2, 3}, {2, 3, 4, 5, 6}, 17);
    {
        using U = std::uint64_t;
        std::vector<U> keys;
        for (U x = 0; keys.size() < 12; ++x)
            if ((x * 0x9e3779b97f4a7c15ULL >> 54) == 0) keys.push_back(x);
        std::vector<U> v(2049);
        for (std::size_t i = 0; i < v.size(); ++i) v[i] = keys[i % keys.size()];
        v[1] = v[v.size() / 2 + 1];
        v[v.size() - 2] = maximum - 1;
        check_large(v, {3, 9}, maximum);
        for (auto &x : v) x = rng() % 100000;
        check_large(v, {7, 11}, maximum);
    }

    bool invalid_modulus = false;
    try
    {
        const sirkit::ModularPairSumOrder invalid(extremes, extremes, 0);
    }
    catch (const std::invalid_argument &)
    {
        invalid_modulus = true;
    }
    assert(invalid_modulus);
    bool too_many = false;
    try
    {
        sirkit::detail::check_modular_pair_sum_length(std::uint64_t{1} << 32);
    }
    catch (const std::length_error &)
    {
        too_many = true;
    }
    assert(too_many);
}
