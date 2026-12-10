// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Dynamic_Wavelet_Matrix.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

void CheckBlocks()
{
    constexpr int kBlock = 4096, kInitial = 3 * kBlock / 4, kMinimum = kBlock / 4;
    // 先頭を分割し、末尾が下限を割ったら直前のブロックと結合する。
    for (const int trailing : {kMinimum, 2 * kMinimum})
    {
        std::vector<std::uint32_t> values(kInitial + trailing);
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            values[i] = (i * 79U % 7U) < 3U;
        }
        sirkit::DynamicWaveletMatrix<std::uint32_t, 1> matrix(values, 0);
        for (int i = 0; i <= kBlock - kInitial; ++i)
        {
            const auto value = static_cast<std::uint32_t>(i % 2);
            matrix.insert(0, value);
            values.insert(values.begin(), value);
        }
        while (values.size() > kBlock + kMinimum)
        {
            assert(matrix.erase(values.size() - 1) == values.back());
            values.pop_back();
        }
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            assert(matrix.access(i) == values[i]);
        }
    }
    // 先頭と直後のブロックを、結合だけでは収まらない状態から配り直す。
    std::vector<std::uint32_t> left(2 * kInitial, 0);
    sirkit::DynamicWaveletMatrix<std::uint32_t, 1> matrix(left, 0);
    for (int i = 0; i < kBlock - kInitial; ++i)
    {
        matrix.insert(matrix.size(), 1);
        left.push_back(1);
    }
    for (int i = 0; i <= kInitial - kMinimum; ++i)
    {
        assert(matrix.erase(0) == left.front());
        left.erase(left.begin());
    }
    for (std::size_t i = 0; i < left.size(); ++i)
    {
        assert(matrix.access(i) == left[i]);
    }
    while (left.size())
    {
        assert(matrix.erase(0) == left.front());
        left.erase(left.begin());
    }
    assert(matrix.empty());
    matrix.insert(0, 1);
    assert(matrix.erase(0) == 1);

    // 末尾が縮み、直前の満杯のブロックと配り直す。語の末端をまたぐ読み取りも起こる。
    std::vector<std::uint32_t> tail(2 * kInitial, 1);
    sirkit::DynamicWaveletMatrix<std::uint32_t, 1> from_tail(tail, 3);
    for (int i = 0; i < kBlock - kInitial; ++i)
    {
        from_tail.insert(13, 0);
        tail.insert(tail.begin() + 13, 0);
    }
    while (tail.size() >= kBlock + kMinimum)
    {
        assert(from_tail.erase(tail.size() - 1) == tail.back());
        tail.pop_back();
    }
    for (std::size_t i = 0; i < tail.size(); ++i)
    {
        assert(from_tail.access(i) == tail[i]);
    }
}

void CheckWordBoundaries()
{
    constexpr std::array<std::size_t, 8> positions{0, 63, 64, 65, 2047, 2048, 4095, 4096};
    std::vector<std::uint32_t> values(6301);
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        values[i] = (i * 7) % 13;
    }
    sirkit::DynamicWaveletMatrix<std::uint32_t, 4> matrix(values, 2);
    for (const auto i : positions)
    {
        matrix.insert(i, 11);
        values.insert(values.begin() + i, 11);
        matrix.set(i + 1, 7);
        values[i + 1] = 7;
        assert(matrix.erase(i + 2) == values[i + 2]);
        values.erase(values.begin() + i + 2);
    }
    for (const auto left : positions)
    {
        for (const auto right : positions)
        {
            if (left >= right)
            {
                continue;
            }
            const auto begin = values.begin() + left;
            const auto end = values.begin() + right;
            assert(matrix.count(left, right, 11) == static_cast<std::size_t>(std::count(begin, end, 11U)));
            assert(matrix.count_less(left, right, 7) == static_cast<std::size_t>(
                std::count_if(begin, end, [](auto v) { return v < 7; })));
            assert(matrix.kth_smallest(left, right, 0) == *std::min_element(begin, end));
        }
    }
}

void CheckBitTreeEdits()
{
    constexpr auto kInitial = 3072;
    constexpr auto kBlocks = 16;
    for (const auto seed : {7, 19, 51})
    {
        std::vector<unsigned char> values(kInitial * kBlocks);
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            values[i] = (i * 11) % 17 < 7;
        }
        sirkit::detail::WaveletDynamicBits bits;
        bits.Build(values.size(), [&](auto i) { return values[i]; });
        for (int block = kBlocks - 1; block >= 0; --block)
        {
            const auto position = block * kInitial + (block % 2 == 0 ? 29 : kInitial - 29);
            for (int i = 0; i <= 1024; ++i)
            {
                const bool value = (i + seed) % 5 < 2;
                bits.PrepareInsert();
                const auto rank = bits.insert(position, value);
                if (i % 251 == 0)
                {
                    assert(rank == static_cast<std::size_t>(
                        std::count(values.begin(), values.begin() + position, 1)));
                }
                values.insert(values.begin() + position, value);
            }
        }
        for (std::size_t i = 0; i < values.size(); i += 103)
        {
            const auto [rank, old] = bits.replace_bit(i, !values[i]);
            assert(old == bool(values[i]));
            assert(rank == static_cast<std::size_t>(std::count(values.begin(), values.begin() + i, 1)));
            values[i] = !old;
            const auto [first, last] = bits.RankPair(i, i + 1);
            assert(first == rank && last == rank + values[i]);
        }
        while (values.size() > 400)
        {
            const auto position = values.size() % 11 == 0 ? values.size() - 1 : values.size() / 3;
            assert(bits.erase(position).second == bool(values[position]));
            values.erase(values.begin() + position);
        }
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            assert(bits.Locate(i).bit == bool(values[i]));
        }
    }
}

void CheckBranchEdits()
{
    constexpr std::size_t initial = 40 * 3072;
    std::deque<unsigned char> values(initial);
    for (std::size_t i = 0; i < initial; ++i)
    {
        values[i] = (i % 11) < 4;
    }
    sirkit::detail::WaveletDynamicBits bits, empty;
    empty.Build(0, [](std::size_t) { return false; });
    assert(empty.size() == 0 && empty.zeroes() == 0);
    empty.PrepareInsert();
    assert(empty.insert(0, true) == 0);
    for (std::size_t i = 1; i <= 4096; ++i)
    {
        empty.PrepareInsert();
        assert(empty.insert(i, true) == i);
    }
    assert(empty.zeroes() == 0);
    using sirkit::detail::NextWaveletBitTreeCapacity;
    assert(NextWaveletBitTreeCapacity(50, 5, 64) == 64);
    try
    {
        static_cast<void>(NextWaveletBitTreeCapacity(50, 15, 64));
        assert(false);
    }
    catch (const std::length_error &)
    {
    }

    bits.Build(values.size(), [&](auto i) { return values[i]; });
    for (int pass = 0; pass < 2; ++pass)
    {
        const int limit = pass == 0 ? 30000 : 47000;
        for (int i = 0; i < limit; ++i)
        {
            const bool value = i % 13 == 3;
            bits.PrepareInsert();
            bits.insert(0, value);
            values.push_front(value);
        }
        while (values.size() > initial / (pass + 2))
        {
            assert(bits.erase(0).second == bool(values.front()));
            values.pop_front();
        }
        for (std::size_t i = 0; i < values.size(); i += 1499)
        {
            const auto count = [&](std::size_t end)
            {
                return static_cast<std::size_t>(std::count(values.begin(), values.begin() + end, 1));
            };
            assert(bits.RankPair(i, values.size()) == std::pair(count(i), count(values.size())));
            const auto [rank, old] = bits.replace_bit(i, values[i]);
            assert(rank == count(i) && old == bool(values[i]));
        }
    }
}

template <class T, int Bits>
void CheckRandom()
{
    using Matrix = sirkit::DynamicWaveletMatrix<T, Bits>;
    std::mt19937_64 random(Bits * 18091U);
    constexpr T kMaximum = std::numeric_limits<T>::max() >> (std::numeric_limits<T>::digits - Bits);
    auto value = [&]()
    {
        return static_cast<T>(random()) & kMaximum;
    };
    for (std::size_t initial : {0, 1, 48, 49, 97, 555})
    {
        std::vector<T> values(initial);
        std::generate(values.begin(), values.end(), value);
        Matrix matrix(values, random());

        for (int step = 0; step < 2400; ++step)
        {
            const auto operation = random() % 20;
            if (matrix.empty() || operation < 6)
            {
                const std::size_t position = random() % (values.size() + 1);
                const T x = value();
                values.insert(values.begin() + position, x);
                matrix.insert(position, x);
            }
            else if (operation < 10)
            {
                const std::size_t position = random() % values.size();
                assert(matrix.erase(position) == values[position]);
                values.erase(values.begin() + position);
            }
            else if (operation < 14)
            {
                const std::size_t position = random() % values.size();
                const T x = value();
                values[position] = x;
                matrix.set(position, x);
            }
            else
            {
                const std::size_t position = random() % values.size();
                assert(matrix.access(position) == values[position]);
            }

            auto first = random() % (values.size() + 1);
            auto last = random() % (values.size() + 1);
            if (first > last)
            {
                std::swap(first, last);
            }
            const T x = value();
            std::vector<T> sorted(values.begin() + first, values.begin() + last);
            std::sort(sorted.begin(), sorted.end());
            assert(matrix.size() == values.size());
            assert(matrix.count(first, last, x) == static_cast<std::size_t>(std::count(sorted.begin(), sorted.end(), x)));
            assert(matrix.count_less(first, last, x) == static_cast<std::size_t>(std::lower_bound(sorted.begin(), sorted.end(), x) - sorted.begin()));
            if (!sorted.empty())
            {
                const auto k = random() % sorted.size();
                assert(matrix.kth_smallest(first, last, k) == sorted[k]);
            }

            if (step % 239 == 0)
            {
                Matrix copy = matrix;
                Matrix moved = std::move(copy);
                assert(copy.empty() && moved.size() == matrix.size());
                copy = moved;
                matrix = std::move(moved);
                assert(moved.empty() && copy.size() == matrix.size());
                for (std::size_t i = 0; i < values.size(); ++i)
                {
                    assert(copy.access(i) == matrix.access(i));
                    assert(matrix.access(i) == values[i]);
                }
            }
        }
        while (!values.empty())
        {
            assert(matrix.erase(0) == values.front());
            values.erase(values.begin());
        }
        assert(matrix.empty() && matrix.count(0, 0, T{0}) == 0);
    }
}

void CheckFixedWidths()
{
    const std::array<std::uint64_t, 5> extremes{0, UINT64_MAX, UINT64_MAX - 1, UINT64_C(1) << 63, 0};
    sirkit::DynamicWaveletMatrix<std::uint64_t> wide(extremes);
    assert(wide.kth_smallest(0, 5, 3) == UINT64_MAX - 1 && wide.kth_smallest(0, 5, 4) == UINT64_MAX);
    assert(wide.count_less(0, 5, UINT64_MAX) == 4 && wide.erase(1) == UINT64_MAX);
    const std::array<std::uint8_t, 4> values{5, 1, 6, 5};
    sirkit::DynamicWaveletMatrix<std::uint8_t, 3> small(values);
    assert(small.count(1, 4, 8) == 0 && small.count_less(1, 4, 8) == 3);
    assert(small.kth_smallest(0, 4, 0) == 1 && small.count_less(0, 4, 0) == 0);

#ifndef SKIP_RUNTIME_CHECKS
    auto fails = [](auto action)
    {
        try
        {
            action();
        }
        catch (const std::out_of_range &)
        {
            return true;
        }
        return false;
    };
    assert(fails([&]
                 {
                     small.insert(5, 0);
                 }));
    assert(fails([&]
                 {
                     small.insert(0, 8);
                 }));
    assert(fails([&]
                 {
                     small.set(0, 8);
                 }));
    assert(fails([&]
                 {
                     small.set(4, 0);
                 }));
    assert(fails([&]
                 {
                     (void)small.access(4);
                 }));
    assert(fails([&]
                 {
                     (void)small.erase(4);
                 }));
    assert(fails([&]
                 {
                     (void)small.kth_smallest(0, 4, 4);
                 }));
    assert(fails([&]
                 {
                     (void)small.count(4, 3, 0);
                 }));
    assert(fails([&]
                 {
                     (void)small.count_less(0, 5, 0);
                 }));
    assert(fails([&]
                 {
                     const std::array<std::uint8_t, 1> bad{8};
                     decltype(small) invalid(bad);
                 }));
    assert(small.size() == 4 && small.access(0) == 5);
#endif
}

int main()
{
    CheckBlocks();
    CheckWordBoundaries();
    CheckBitTreeEdits();
    CheckBranchEdits();
    CheckRandom<std::uint8_t, 1>();
    CheckRandom<std::uint32_t, 9>();
    CheckRandom<std::uint64_t, 64>();
    CheckFixedWidths();
}
