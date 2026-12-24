// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Top_K_Cartesian_Sums.cpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

using Groups = std::vector<std::vector<std::int64_t>>;
using Order = sirkit::CartesianSumOrder;

static void enumerate(const Groups &groups, std::size_t row, std::int64_t prefix,
                      std::vector<std::int64_t> &all)
{
    if (row == groups.size())
    {
        all.push_back(prefix);
        return;
    }
    for (const auto weight : groups[row])
    {
        enumerate(groups, row + 1, prefix + weight, all);
    }
}

static void check(const Groups &groups, std::size_t k)
{
    std::vector<std::int64_t> all;
    enumerate(groups, 0, 0, all);
    const auto count = std::min(k, all.size());
    std::sort(all.begin(), all.end());
    auto min = std::vector<std::int64_t>(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(count));
    auto max = std::vector<std::int64_t>(all.rbegin(), all.rbegin() + static_cast<std::ptrdiff_t>(count));
    assert(sirkit::top_k_cartesian_sums(groups, k, Order::smallest) == min);
    assert(sirkit::top_k_cartesian_sums(groups, k) == max);
}

static void check_overflow(const Groups &groups, Order order)
{
    bool caught = false;
    try
    {
        (void)sirkit::top_k_cartesian_sums(groups, 1, order);
    }
    catch (const std::overflow_error &)
    {
        caught = true;
    }
    assert(caught);
}

using Values = std::vector<std::int64_t>;

static void subsets(const Values &a, std::size_t k)
{
    Values all;
    for (std::size_t mask = 0; mask < (std::size_t(1) << a.size()); ++mask)
    {
        std::int64_t sum = 0;
        for (std::size_t j = 0; j < a.size(); ++j)
        {
            if ((mask >> j) & 1)
            {
                sum += a[j];
            }
        }
        all.push_back(sum);
    }
    std::sort(all.begin(), all.end());
    const auto r = static_cast<std::ptrdiff_t>(std::min(k, all.size()));
    assert(sirkit::top_k_subset_sums(a, k, Order::smallest) == Values(all.begin(), all.begin() + r));
    assert(sirkit::top_k_subset_sums(a, k) == Values(all.rbegin(), all.rbegin() + r));
}

static void cutoffs()
{
    subsets({}, 0);
    subsets({}, SIZE_MAX);
    subsets({-5, 3, 7, 0, -3, 4}, SIZE_MAX);
    subsets({-1, 0, 0, 0, 0, 0, 0, 0, 1}, 128);
    for (int n : {8, 9, 10, 11, 12, 13, 14})
    {
        Values a;
        for (int i = 0; i < n; ++i)
        {
            a.push_back((i % 2 ? -1 : 1) * (1 + (i * i) % 17));
        }
        for (auto k : {1, 2, 15, 16, 17, 43, 161})
        {
            subsets(a, k);
        }
    }
    constexpr auto lo = INT64_MIN, hi = INT64_MAX;
    const Values extremes{lo, hi};
    assert((sirkit::top_k_subset_sums(extremes, 5) == Values{hi, 0, -1, lo}));
    assert((sirkit::top_k_subset_sums(extremes, 5, Order::smallest) == Values{lo, -1, 0, hi}));
    assert(sirkit::top_k_subset_sums(Values(400, 0), 333) == Values(333, 0));
    assert(sirkit::top_k_cartesian_sums(Groups{{hi}, {hi}, {}, {lo}}, 9).empty());
    assert((sirkit::top_k_cartesian_sums(Groups{{0, lo}, {0, hi}}, 3) == Values{hi, 0, -1}));
    assert((sirkit::top_k_cartesian_sums(Groups{{hi, lo}, {0}}, 2) == Values{hi, lo}));
    // Changes that cannot be represented must not hide later valid outputs.
    for (std::size_t k : {2, 3, 17, 126, 127, 128, 129, 256, 257, 384, 385, 4096})
    {
        Values a;
        for (int i = 0; i < 4096; ++i)
        {
            a.push_back(i);
        }
        for (int i : {512, 682, 1365})
        {
            std::swap(a[i], a[4095 - i]);
        }
        check({a}, k);
        std::reverse(a.begin(), a.end());
        check({a}, k);
        check({a, {-1, 1, 4}}, k);
    }
    Values a(300), b(300);
    for (int i = 0; i < 300; ++i)
    {
        a[i] = INT64_C(196608) * ((i * 107) % 301);
        b[i] = INT64_C(4096) * ((i * 121) % 307);
    }
    for (std::size_t k : {64, 127, 129, 256, 300, 601, 3500, 11249, 11250, 11251})
    {
        check({a, b}, k);
    }
    check({Values{1, 3, 4}, a, Values{4, 5, 6, 10}, Values{1, 1, 1}, Values{4, 8}}, 209);
    for (int j = 0; j < 300; ++j)
    {
        a[j] = j % 8 == 0 ? 6 : 13;
    }
    check({a, b}, 4800);
    check({a, b}, 11251);
    check({a, Values{3, 7, 15}}, 672);
}
static void limits()
{
    constexpr auto lo = INT64_MIN, hi = INT64_MAX;
    auto high = [](Groups groups, std::size_t k)
    {
        bool caught = false;
        try
        {
            (void)sirkit::top_k_cartesian_sums(groups, k);
        }
        catch (const std::overflow_error &)
        {
            caught = true;
        }
        assert(caught);
    };
    high({{lo, hi}, {-1}}, 2);
    high({{lo, hi, hi - 1, hi - 2}, {-1}}, 4);
    high({{lo, hi}, {-1, 0}}, 4);
    Groups groups(3, Values(160, lo));
    groups[0][0] = hi;
    groups[1].assign(160, 0);
    groups[2].assign(160, -1);
    assert(sirkit::top_k_cartesian_sums(groups, 25600) == Values(25600, hi - 1));
    high(groups, 25601);
    Groups edges(22, Values{0, -1});
    edges.push_back({lo + 2});
    assert((sirkit::top_k_cartesian_sums(edges, 5) == Values{lo + 2, lo + 1, lo + 1, lo + 1, lo + 1}));
    high(edges, 255);
    high({{lo, 0, lo, lo, lo, lo, lo, lo, lo, lo, lo, lo, lo, lo, lo, lo}, {-1}}, 2);
    // Quantile bounds may be proved by the first two rows alone.
    Values ramp(90);
    for (std::size_t j = 0; j < ramp.size(); ++j)
    {
        ramp[j] = static_cast<std::int64_t>(j);
    }
    check({ramp, ramp, ramp}, 180);
    // The sum of the two largest possible losses exceeds UINT64_MAX.
    Values sparse(130, lo);
    sparse[0] = 0;
    const auto clipped = sirkit::top_k_cartesian_sums(Groups{sparse, sparse}, 200);
    assert(clipped.front() == 0 && std::count(clipped.begin(), clipped.end(), lo) == 199);
    high({{lo, hi}, {-1, 0}, {-2}}, 3);
    const std::size_t n = 4096;
    Values v(n, 2);
    v[1] = -2;
    const auto sums = sirkit::top_k_subset_sums(v, n + 1);
    assert(sums.size() == n + 1 && sums.front() == 2 * (n - 1));
    assert(std::count(sums.begin(), sums.end(), 2 * (n - 2)) == static_cast<std::ptrdiff_t>(n));
}

int main()
{
    cutoffs();
    limits();
    check({}, 0);
    check({}, 1);
    check({{1, 2}, {}, {9}}, 7);
    check({{1, 2}, {7, 7, 7}, {9}}, 17);
    check({{2, -6, 0, 1, -100}, {-2, 3, -5, 10}, {-50, 2}}, 3);
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    // 途中の桁あふれは、後続の組で相殺できる。
    assert((sirkit::top_k_cartesian_sums(Groups{{kMax}, {kMax}, {kMin}}, 7) ==
            std::vector<std::int64_t>{kMax - 1}));
    assert((sirkit::top_k_cartesian_sums(Groups{{kMin}, {kMin}, {kMax}, {kMax}}, 7) ==
            std::vector<std::int64_t>{-2}));
    assert((sirkit::top_k_cartesian_sums(Groups{{kMax, kMin}, {1}}, 1, Order::smallest) ==
            std::vector<std::int64_t>{kMin + 1}));
    assert(
        (sirkit::top_k_cartesian_sums(Groups{{kMax, kMin}, {-1}}, 1) == std::vector<std::int64_t>{kMax - 1}));
    check_overflow({{kMax, kMin}, {1}}, Order::largest);
    check_overflow({{kMax, kMin}, {-1}}, Order::smallest);
    std::mt19937 rng(20261128);
    for (int t = 0; t < 500; ++t)
    {
        Groups groups(rng() % 6);
        for (auto &row : groups)
        {
            row.resize(rng() % 6);
            for (auto &entry : row)
            {
                entry = static_cast<int>(rng() % 21) - 10;
            }
        }
        check(groups, rng() % 35);
    }
    const Groups maximum(3, std::vector<std::int64_t>(1000, 10'000'000'000));
    assert(sirkit::top_k_cartesian_sums(maximum, 3000) == std::vector<std::int64_t>(3000, 30'000'000'000));
}
