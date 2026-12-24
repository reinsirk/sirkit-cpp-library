// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Subset_Sum_Table.cpp"
#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <vector>

namespace
{
using Table = sirkit::SubsetSumTable;
using List = std::vector<std::size_t>;
constexpr auto kMax = std::numeric_limits<std::size_t>::max();

void CheckSmall(const List &a)
{
    const auto total = std::accumulate(a.begin(), a.end(), std::size_t{});
    const Table table(a);
    assert(table.total() == total);

    // Enumerate subsets independently of the order in which the table
    // processes sums. The highest set bit gives the required prefix.
    std::vector<std::optional<std::size_t>> first(total + 2);
    for (std::size_t mask = 0; mask < (std::size_t{1} << a.size()); ++mask)
    {
        std::size_t sum = 0;
        for (auto bits = mask; bits != 0; bits &= bits - 1)
        {
            sum += a[std::countr_zero(bits)];
        }
        if (!first[sum])
        {
            first[sum] = std::bit_width(mask);
        }
    }
    std::size_t count = 0;
    for (std::size_t sum = 0; sum < first.size(); ++sum)
    {
        const bool found = first[sum].has_value();
        count += found;
        assert(table.first_prefix(sum) == first[sum]);
        assert(table.reachable(sum) == found);
        const auto indices = table.restore(sum);
        assert(indices.has_value() == found);
        if (found)
        {
            std::size_t actual = 0, prefix = 0;
            for (const auto i : *indices)
            {
                assert(prefix <= i && i < a.size());
                actual += a[i];
                prefix = i + 1;
            }
            assert(actual == sum && prefix == *first[sum]);
        }
    }
    assert(table.count() == count);
    assert(!table.first_prefix(kMax));
    assert(!table.restore(kMax));
}

void Exhaust(List &a)
{
    CheckSmall(a);
    if (a.size() == 6)
    {
        return;
    }
    for (const std::size_t x : {0, 1, 2, 5})
    {
        a.push_back(x);
        Exhaust(a);
        a.pop_back();
    }
}

void CheckLong(std::size_t n)
{
    List sparse(n);
    sparse[1] = 4;
    sparse[n - 2] = 6;
    sparse[n - 1] = 4;
    const Table table(sparse);
    assert(table.total() == 14 && table.count() == 6);
    assert(table.first_prefix(4) == 2 && table.first_prefix(8) == n);
    assert(table.first_prefix(10) == n - 1 && !table.first_prefix(12));
    assert((table.restore(14) == List{1, n - 2, n - 1}));
    assert(!table.restore(13));

    List dense(n, 1);
    dense.back() = 2;
    const Table all(dense);
    assert(all.count() == n + 2 && all.first_prefix(n + 1) == n);
    const auto indices = all.restore(n + 1);
    assert(indices && indices->size() == n);
    for (std::size_t i = 0; i < n; ++i)
    {
        assert((*indices)[i] == i);
    }

    dense.back() = 0;
    dense.front() = 0;
    const Table uniform(dense);
    assert(uniform.first_prefix(n - 2) == n - 1);
    assert(!uniform.reachable(n - 1));
}

void CheckPacked()
{
    // Sums just below, at and above the packed threshold. A mix of
    // aligned and unaligned shifts exercises the switch mid-build.
    List a{8, 9, 10, 12, 16, 24, 36, 54, 81, 121, 128, 192, 256, 384, 0};
    for (const std::size_t last : {716, 717, 718})
    {
        a.back() = last;
        CheckSmall(a);
    }
    // At sum 250 the next shift can use either a four-word group
    // followed by one word, or only the scalar tail. Include offset 0.
    List block{8, 9, 10, 12, 16, 24, 36, 54, 81, 0, 0};
    for (const std::size_t shift : {8, 63, 64, 65, 127, 128, 129, 255, 256, 257})
    {
        block[9] = shift;
        block[10] = 2048 - 250 - shift;
        CheckSmall(block);
    }
    CheckSmall({7, 2041});
    CheckSmall({16, 2034, 2046});
    // Skip a long run of zeroes without changing original indices.
    CheckSmall({0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0});
    // The interval from the first item has no explicit frontier yet.
    CheckSmall({1024, 1024, 9});
    // Repeating the previous value can discard some frontier entries.
    // Include a late break and a break inside the lookahead.
    CheckSmall({73, 96, 55, 146, 119, 36, 136, 294, 294, 294, 294, 294, 294});
    CheckSmall({20, 137, 90, 27, 150, 71, 125, 300, 300, 300, 300, 301});
    CheckSmall({20, 137, 90, 27, 150, 71, 125, 300, 300, 301, 300, 301});
    // Break a long run at the last item, on either side of the 64 KiB
    // threshold. Counts were obtained independently by shift-and-OR.
    const auto check_run = [](std::size_t same, std::size_t last, std::size_t total, std::size_t count)
    {
        List large{7288, 4443, 4823, 6501, 4390, 6802, 4808, 8164, 4694, 7826, 6939, 4299, 7641, 8163};
        large.resize(96, same);
        large.back() = last;
        const Table runs(large);
        assert(runs.total() == total && runs.count() == count);
        assert(runs.first_prefix(same) == 15 && runs.first_prefix(last) == 96);
        assert(runs.first_prefix(total - 4299) == 96);
        assert(runs.restore(last) == List{95});
    };
    check_run(5330, 5776, 524287, 461604);
    check_run(5330, 5777, 524288, 464737);
    check_run(5330, 5778, 524289, 465210);
    check_run(5530, 5531, 540242, 481135);
    // A large frontier arrives too late, or before enough sums exist.
    CheckSmall({128, 145, 162, 179, 196, 213, 230, 137, 154, 171, 188, 205});
    CheckSmall({64, 111, 158, 108, 155, 105, 152, 102, 149, 99, 146, 96, 1167});
}

void CheckOwnership()
{
    List source{0, 3, 5, 3, 6};
    const Table table(source);
    const Table copy = table;
    Table assigned(List{1});
    assigned = copy;
    std::ranges::fill(source, 0);
    assert(assigned.total() == 17 && assigned.count() == 10);
    assert((assigned.restore(6) == List{1, 3}));
    assert(copy.first_prefix(6) == 4);
    assert(table.first_prefix(0) == 0 && table.restore(0) == List{});
}

void CheckLimits()
{
    const Table one(List{0, kMax, 0});
    assert(one.total() == kMax && one.count() == 2);
    assert(one.first_prefix(kMax) == 2 && one.restore(kMax) == List{1});
    assert(!one.reachable(kMax - 1));
    const auto a = kMax / 3;
    const Table common(List{a, 2 * a});
    assert(common.total() == 3 * a && common.count() == 4);
    assert((common.restore(3 * a) == List{0, 1}));
    try
    {
        const Table invalid(List{kMax, 1});
        assert(false);
    }
    catch (const std::overflow_error &)
    {
    }
    try
    {
        const Table invalid(List{kMax - 1, 1});
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
}
}

int main()
{
    List a;
    Exhaust(a);
    CheckSmall({0, 9, 0, 6, 12, 21, 3});
    CheckSmall({16, 8, 4, 2, 1, 0, 0});
    CheckSmall({1, 2, 4, 8, 16});
    CheckSmall({2, 2, 2, 2, 1});
    CheckSmall({1, 2, 3, 7, 14, 27, 10});
    for (const std::size_t n : {65534, 65535, 65536})
    {
        CheckLong(n);
    }
    CheckPacked();
    CheckOwnership();
    CheckLimits();
}
