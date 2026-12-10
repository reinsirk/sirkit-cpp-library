// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Dynamic_Affine_Sequence.cpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

template <std::uint32_t Mod>
void compare_with_vector(std::size_t length)
{
    using U = std::uint32_t;
    std::mt19937 random(163571 + Mod);
    std::vector<U> values(length);
    std::ranges::generate(values, [&] { return static_cast<U>(random()); });
    sirkit::DynamicAffineSequence<Mod> sequence(values);
    for (auto &value : values)
    {
        value %= Mod;
    }
    for (int step = 0; step < 18000; ++step)
    {
        const auto left = static_cast<int>(random() % (values.size() + 1));
        const auto right = static_cast<int>(random() % (values.size() + 1));
        const auto [l, r] = std::minmax(left, right);
        if (values.empty() || step % 7 == 0)
        {
            const auto value = static_cast<U>(random());
            sequence.insert(left, value);
            values.insert(values.begin() + left, value % Mod);
        }
        else if (step % 7 == 1)
        {
            const int position = std::min(left, static_cast<int>(values.size()) - 1);
            sequence.erase(position);
            values.erase(values.begin() + position);
        }
        else if (step % 7 < 4)
        {
            sequence.reverse(l, r);
            std::reverse(values.begin() + l, values.begin() + r);
        }
        else if (step % 7 < 6)
        {
            const auto a = static_cast<U>(random()), b = static_cast<U>(random());
            sequence.apply(l, r, a, b);
            for (auto i = l; i < r; ++i)
            {
                values[i] = static_cast<U>((std::uint64_t{a} * values[i] + b) % Mod);
            }
        }
        const auto expected = std::accumulate(values.begin(), values.end(), std::uint64_t{}) % Mod;
        assert(sequence.sum(0, sequence.size()) == expected);
        const auto safe_l = std::min(l, sequence.size()), safe_r = std::min(r, sequence.size());
        const auto interval = std::accumulate(values.begin() + safe_l, values.begin() + safe_r, std::uint64_t{}) % Mod;
        assert(sequence.sum(safe_l, safe_r) == interval);
        if (step % 127 == 0)
        {
            auto copied = sequence;
            sirkit::DynamicAffineSequence<Mod> moved(std::move(copied));
            assert(copied.empty());
            copied.insert(0, 29);
            assert(copied.sum(0, 1) == 29 % Mod);
            sequence = std::move(moved);
            assert(moved.empty());
            assert(sequence.sum(0, sequence.size()) == expected);
        }
    }
}

void insert_near_ends()
{
    std::vector<std::uint32_t> values(192, 1);
    sirkit::DynamicAffineSequence<> sequence(values);
    for (int i = 0; i < 620; ++i)
    {
        const auto position = i % 4 == 3 ? sequence.size() : i % 2;
        const auto value = static_cast<std::uint32_t>(i + 2);
        sequence.insert(position, value);
        values.insert(values.begin() + position, value);
        if (i % 43 == 14)
        {
            const int end = sequence.size() - 2;
            sequence.reverse(1, end);
            std::reverse(values.begin() + 1, values.begin() + end);
        }
    }
    for (int i = 0; i < sequence.size(); ++i)
    {
        assert(sequence.sum(i, i + 1) == values[i]);
    }
}

int main()
{
    compare_with_vector<998244353>(1728);
    compare_with_vector<780>(51);
    compare_with_vector<2>(0);
    insert_near_ends();

    sirkit::DynamicAffineSequence<> sequence;
    sequence.reserve(100);
    sequence.insert(0, 3);
    sequence.insert(1, 10);
    sequence.apply(0, 2, 0, 1);
    sequence.reverse(0, 2);
    assert(sequence.sum(0, 0) == 0);
    assert(sequence.sum(0, 2) == 2);
    sequence.erase(1);
    sequence.erase(0);
    assert(sequence.empty());
    sequence.insert(0, 8);
    assert(sequence.sum(0, 1) == 8);

    try
    {
        sequence.reserve(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &operation : {std::pair{-1, 0}, std::pair{0, 2}, std::pair{1, 0}})
    {
        try
        {
            sequence.reverse(operation.first, operation.second);
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
    for (int position : {-1, 1, 2})
    {
        try
        {
            sequence.erase(position);
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
}
