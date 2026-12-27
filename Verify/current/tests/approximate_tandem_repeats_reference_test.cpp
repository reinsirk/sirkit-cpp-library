// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_APPROXIMATE_TANDEM_REPEATS_DEFINED
#include "../../../String/Approximate_Tandem_Repeats.cpp"
#endif

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using sirkit::adjacent_repeat_counts_by_period;
using Counts = std::vector<int>;

template <class Sequence>
auto all_distances(const Sequence &sequence)
{
    const int n = static_cast<int>(sequence.size());
    std::vector<Counts> answer(n / 2 + 2, Counts(n / 2 + 1));
    for (int d = 1; d <= n / 2; ++d)
    {
        for (int start = 0; start + 2 * d <= n; ++start)
        {
            int different = 0;
            for (int i = start; i < start + d; ++i)
            {
                different += sequence[i] != sequence[i + d];
            }
            ++answer[different][d];
        }
    }
    return answer;
}

template <class Sequence>
void check_small(const Sequence &sequence)
{
    const auto expected = all_distances(sequence);
    for (int k = 0; k < static_cast<int>(expected.size()); ++k)
    {
        assert(adjacent_repeat_counts_by_period(sequence, k) == expected[k]);
    }
    assert(adjacent_repeat_counts_by_period(sequence) == expected[0]);
}

void exhaustive()
{
    for (int n = 0; n <= 11; ++n)
    {
        std::string text(n, '\0');
        for (int mask = 0; mask < (1 << n); ++mask)
        {
            for (int i = 0; i < n; ++i)
            {
                text[i] = ((mask >> i) & 1) ? 'a' : '\0';
            }
            check_small(text);
        }
    }
    std::mt19937 rng(485);
    for (int n = 2; n <= 54; ++n)
    {
        for (const unsigned alphabet : {1U, 2U, 3U, 5U, 31U})
        {
            std::vector<int> values(n);
            for (int &v : values)
            {
                v = int(rng() % alphabet) - 12;
            }
            check_small(values);
        }
    }
}

void inputs()
{
    check_small(std::vector<int>{});
    check_small(std::vector<int>{1});
    const auto max = std::numeric_limits<std::uint64_t>::max();
    const std::array<std::uint64_t, 6> values{max, 0, 1, max, 0, 2};
    check_small(values);
    check_small(std::span(values));
    check_small(std::vector<bool>{true, false, false, true, true, true});
    check_small(std::vector<int>{std::numeric_limits<int>::min(), std::numeric_limits<int>::max(), -1, 0});
    std::string text;
    for (int i = 0; i < 256; ++i)
    {
        text.push_back(static_cast<char>(i));
    }
    text += text;
    assert(adjacent_repeat_counts_by_period(std::string_view(text))[256] == 1);
    assert(adjacent_repeat_counts_by_period("aaaa") == Counts({0, 3, 1}));
    assert(adjacent_repeat_counts_by_period("abcabd", 1) == Counts({0, 5, 0, 1}));
    assert(adjacent_repeat_counts_by_period("abcabd", std::numeric_limits<int>::max()) == Counts(4));

    // 同値類は<だけで決まる。等値比較もコピーも不要。
    struct Item
    {
        int key;
        explicit Item(int value) : key(value) {}
        Item(const Item &) = delete;
        bool operator<(const Item &other) const { return key / 10 < other.key / 10; }
    };
    const std::array<Item, 4> items{Item(12), Item(22), Item(15), Item(21)};
    assert(adjacent_repeat_counts_by_period(items) == Counts({0, 0, 1}));
    assert(adjacent_repeat_counts_by_period(items, 1) == Counts({0, 3, 0}));
}

void invalid()
{
    struct Huge
    {
        std::size_t size() const { return std::numeric_limits<int>::max() - 1; }
        int operator[](std::size_t) const
        {
            assert(false);
            return 0;
        }
    };
    try
    {
        (void)adjacent_repeat_counts_by_period(Huge{});
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        (void)adjacent_repeat_counts_by_period(std::vector<int>{1, 2, 3}, -1);
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
#endif
}

// 比較結果の累積和を周期ごとに構築し、重なる全区間を調べる。
Counts by_prefix(const std::vector<int> &a, int k)
{
    const int n = static_cast<int>(a.size());
    Counts counts(n / 2 + 1);
    std::vector<int> prefix(n + 1);
    for (int d = 1; d <= n / 2; ++d)
    {
        for (int i = 0; i < n - d; ++i)
        {
            prefix[i + 1] = prefix[i] + (a[i] != a[i + d]);
        }
        for (int i = 0; i <= n - 2 * d; ++i)
        {
            counts[d] += (prefix[i + d] - prefix[i] == k);
        }
    }
    return counts;
}

void near_periodic()
{
    std::mt19937 rng(485);
    for (const int n : {31, 32, 33, 63, 64, 65, 127, 128, 129, 255, 256, 257, 1023, 1024, 1025})
    {
        for (const int period : {1, 3, 41, 256})
        {
            std::vector<int> a(n);
            for (int i = 0; i < n; ++i)
            {
                a[i] = i % period;
            }
            for (int changes = 0; changes < 5; ++changes)
            {
                a[rng() % n] = -changes - 1;
            }
            for (int k : {0, 1, 2, 3, 7, 16, n / 3, n / 2})
            {
                assert(adjacent_repeat_counts_by_period(a, k) == by_prefix(a, k));
            }
        }
    }
}

void thresholds()
{
    std::mt19937 rng(177);
    for (const int k : {0, 1, 2})
    {
        const std::vector<int> constant(257, -1);
        assert(adjacent_repeat_counts_by_period(constant, k) == by_prefix(constant, k));
    }
    for (const int p : {1, 2, 3, 4, 7, 8, 9})
    {
        std::vector<int> periodic(1025);
        for (int i = 0; i < 1025; ++i)
        {
            periodic[i] = i % p;
        }
        for (int x : {1, 7, 17, 105, 393, 395, 904, 1015, 1017, 1024})
        {
            periodic[x] = -1;
        }
        for (const int k : {0, 1, 2, 7, 16, 32})
        {
            assert(adjacent_repeat_counts_by_period(periodic, k) == by_prefix(periodic, k));
        }
    }
    // 隣り合う要素が異なる箇所が列長の1/16となる境界の前後。
    for (int changes : {63, 64, 65})
    {
        std::vector<int> a(1024);
        for (int i = 0; i < changes; ++i)
        {
            a[i] = changes - i;
        }
        assert(adjacent_repeat_counts_by_period(a, 1) == by_prefix(a, 1));
    }
    for (const int size : {65, 128, 513, 1024, 1153, 2048})
    {
        for (const int width : {15, 16, 17, 32})
        {
            std::vector<int> a(size);
            for (int i = 0; i < size; ++i)
            {
                a[i] = (i / width) & 1;
            }
            for (int k : {0, 1, 3})
            {
                assert(adjacent_repeat_counts_by_period(a, k) == by_prefix(a, k));
            }
        }
    }
    for (int size : {255, 256, 257, 511, 512, 513, 1025})
    {
        std::vector<int> a(size);
        for (int &v : a)
        {
            v = int(rng() % 13);
        }
        for (const int k : {0, 1, 2, 7, 15, 16, 17, size / 32 - 1, size / 32, size / 32 + 1, size / 2})
        {
            assert(adjacent_repeat_counts_by_period(a, k) == by_prefix(a, k));
        }
    }
}

void ordered_classes()
{
    struct Label
    {
        int value;
        explicit Label(int id) : value(id) {}
        Label(const Label &) = delete;
        bool operator<(const Label &other) const { return value / 10 < other.value / 10; }
    };
    struct Series
    {
        const std::vector<int> &classes;
        std::size_t size() const { return classes.size(); }
        Label operator[](std::size_t i) const { return Label(classes[i] * 10 + int(i % 10)); }
    };
    std::vector<int> classes(2048);
    for (int i = 0; i < 2048; ++i)
    {
        classes[i] = i % 37;
    }
    classes[55] = 50;
    classes[1017] = 50;
    for (const int k : {0, 1, 8})
    {
        assert(adjacent_repeat_counts_by_period(Series{classes}, k) == by_prefix(classes, k));
    }
}

void large()
{
    constexpr int n = 200000;
    constexpr int mark = n / 2;
    std::vector<int> a(n);
    a[mark] = 1;
    const auto counts = adjacent_repeat_counts_by_period(a, 1);
    assert(counts[0] == 0);
    // 1個だけある1を含む区間の始点数を、周期別に閉じた式で数える。
    for (int d = 1; d <= n / 2; ++d)
    {
        const int low = std::max(0, mark - 2 * d + 1);
        const int high = std::min(mark, n - 2 * d);
        assert(counts[d] == high - low + 1);
    }
    assert(std::accumulate(counts.begin(), counts.end(), std::int64_t{0}) > std::numeric_limits<int>::max());
}
} // namespace

int main()
{
    exhaustive();
    inputs();
    invalid();
    near_periodic();
    thresholds();
    ordered_classes();
    large();
}
