// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Pair_Sum_Order.cpp"

#define SIRKIT_TEST_EMBEDDED_MATRIX
#include "sorted_matrix_selection_reference_test.cpp"
#include <array>
#include <bit>
#include <cassert>
#include <random>

using Value = std::int64_t;
using Sum = std::pair<int, Value>;
using Values = std::vector<Value>;

static Sum brute_sum(Value a, Value b)
{
    const auto bits = static_cast<std::uint64_t>(a) + static_cast<std::uint64_t>(b);
    const auto wrapped = std::bit_cast<Value>(bits);
    if (a < 0 && b < 0 && wrapped >= 0)
    {
        return {-1, wrapped};
    }
    if (a >= 0 && b >= 0 && wrapped < 0)
    {
        return {1, wrapped};
    }
    return {0, wrapped};
}

static void expect_rank(const sirkit::PairSumOrder &order, std::uint64_t rank, Sum expected)
{
    if (expected.first == 0)
    {
        assert(order.kth_smallest(rank) == expected.second);
        assert(order.kth_largest(order.size() - rank + 1) == expected.second);
        assert(order.kth_smallest_fast(rank) == expected.second);
        assert(order.kth_largest_fast(order.size() - rank + 1) == expected.second);
        return;
    }
    for (bool reverse : {false, true})
    {
        try
        {
            if (reverse) (void)order.kth_largest_fast(order.size() - rank + 1);
            else (void)order.kth_smallest_fast(rank);
            assert(false);
        }
        catch (const std::overflow_error &) {}
    }
    bool small_failed = false;
    try
    {
        (void)order.kth_smallest(rank);
    }
    catch (const std::overflow_error &)
    {
        small_failed = true;
    }
    assert(small_failed);
    bool large_failed = false;
    try
    {
        (void)order.kth_largest(order.size() - rank + 1);
    }
    catch (const std::overflow_error &)
    {
        large_failed = true;
    }
    assert(large_failed);
}

// Use the signed carry count and the low word independently from PairSumWide.
// Only the small brute-force cases materialize all pairs.
static void expect_totals(const sirkit::PairSumOrder &order, const std::vector<Sum> &sums, bool largest)
{
    std::int64_t high = 0;
    std::uint64_t low = 0;
    for (std::size_t i = 0; i < sums.size(); ++i)
    {
        const auto [sign, value] = sums[largest ? sums.size() - 1 - i : i];
        const auto prev = low;
        low += std::uint64_t(value);
        high += sign - (value < 0) + (low < prev);
        const auto total = std::bit_cast<Value>(low);
        const bool fits = high == -(total < 0);
        try
        {
            const auto result = largest ? order.sum_largest(i + 1) : order.sum_smallest(i + 1);
            assert(fits && result == total);
        }
        catch (const std::overflow_error &)
        {
            assert(!fits);
        }
    }
}

static void check_queries(const sirkit::PairSumOrder &order)
{
    const auto a = order.sorted_left(), b = order.sorted_right();
    const bool single = order.size() != a.size() * b.size();
    // Count strictly smaller sums by an independent binary search per row.
    std::vector<Value> prefix(b.size() + 1);
    std::partial_sum(b.begin(), b.end(), prefix.begin() + 1);
    for (Value target : {-2000000, -1, 0, 1, 2, 5, 13, 14, 15, 99999, 100001, 100002, 2000000, 4000000, 7000000})
    {
        std::uint64_t count = 0;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            const auto first = single ? i + 1 : 0;
            const auto [lo, hi] = std::equal_range(b.begin() + first, b.end(), target - a[i]);
            count += hi - lo;
        }
        assert(order.count_equal(target) == count);
    }
    for (const auto k : std::array<std::uint64_t, 8>{
            1, 31, 32, 33, 4 * a.size(), 4 * a.size() + 1, order.size() / 2, order.size()})
    {
        const auto x = *order.kth_smallest(k);
        const auto y = *order.kth_largest(k);
        assert(order.kth_smallest_fast(k) == x);
        assert(order.kth_largest_fast(k) == y);
        Value small = Value(k) * x, large = Value(k) * y;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            const auto first = single ? i + 1 : 0;
            const auto start = b.begin() + first;
            auto p = std::lower_bound(start, b.end(), x - a[i]) - b.begin();
            auto q = std::upper_bound(start, b.end(), y - a[i]) - b.begin();
            small += (a[i] - x) * (Value(p) - Value(first)) + prefix[p] - prefix[first];
            large += (a[i] - y) * (Value(b.size()) - Value(q)) + prefix.back() - prefix[q];
        }
        assert(order.sum_smallest(k) == small && order.sum_largest(k) == large);
    }
}

static void test_sum_queries()
{
    using Order = sirkit::PairSumOrder;
    const Values extremes{INT64_MAX, INT64_MIN};
    const Order extremes_twice(extremes, extremes);
    assert(extremes_twice.sum_smallest(4) == -4);
    assert(extremes_twice.sum_largest(4) == -4);
    assert(Order(extremes).sum_largest(1) == -1);
    {
        // The tied block crosses 2^32. Its negative value also forces
        // a carry into the upper word in the portable multiplication.
        constexpr std::uint64_t n = 65538;
        const Values lo(n, INT64_MIN), hi(n, INT64_MAX);
        const Order all_tied(lo, hi);
        assert(all_tied.count_equal(-1) == n * n);
        assert(all_tied.sum_largest(n * n) == -Value(n * n));
        assert(all_tied.sum_smallest(n * n - 1) == 1 - Value(n * n));
        Values balanced = lo;
        std::fill_n(balanced.begin(), n / 2, INT64_MAX);
        const Order square(balanced, balanced);
        assert(square.sum_smallest(n * n) == -Value(n * n));
        assert(square.sum_largest(n * n) == -Value(n * n));
    }
    const Values coins{1, 2, 2, 3};
    assert(Order(coins).sum_smallest(3) == 10);
    assert(Order(coins, coins).sum_largest(3) == 16);

    const Values high(128, INT64_MAX), low(128, INT64_MIN);
    assert(Order(high).count_equal(-1) == 0);
    assert(Order(low, low).count_equal(0) == 0);
    assert(Order(high, high).count_equal(1) == 0);
    const auto repeated = [](int n) {
        Values a(n);
        for (int i = 0; i < n; ++i) a[i] = (i % 5) * 1000000;
        return a;
    };
    for (auto n : {127, 128, 129, 2048})
    {
        const auto a = repeated(n);
        check_queries(Order(a));
        check_queries(Order(a, a));
        check_queries(Order(a, repeated(n + 1)));
    }
    Values mostly(2048, 7);
    mostly[0] = -1000000;
    mostly.back() = 1000000;
    check_queries(Order(mostly));
    check_queries(Order(mostly, mostly));
    Values progression(2048);
    std::iota(progression.begin(), progression.end(), -1024);
    check_queries(Order(progression));
    check_queries(Order(progression, mostly));
    check_queries(Order(mostly, progression));
    // A long constant middle need not mean long runs at both ends.
    Values mixed(2048, 0);
    for (int i = 0; i < 128; ++i)
    {
        mixed[i] = -10000 + i;
        mixed[mixed.size() - i - 1] = -mixed[i];
    }
    check_queries(Order(mixed));
    check_queries(Order(mixed, mixed));
    // Four equal endpoints pass the first check but the distinct
    // values that follow force the run search to give up.
    std::fill_n(mixed.begin(), 4, mixed.front());
    std::fill_n(mixed.rbegin(), 4, mixed.back());
    check_queries(Order(mixed));
    check_queries(Order(mixed, mixed));
    // Test both edges of the min+max rank interval. The diagonal
    // belongs to the Cartesian product but not the triangle.
    Values peaks(2048, 90000);
    std::fill_n(peaks.begin(), 1024, -80000);
    for (bool single : {true, false})
    {
        const auto order = single ? Order(peaks) : Order(peaks, peaks);
        const std::uint64_t tail = single ? 1024 * 1023 / 2 : 1024 * 1024;
        expect_rank(order, tail, {0, -160000});
        expect_rank(order, tail + 1, {0, 10000});
        expect_rank(order, order.size() - tail, {0, 10000});
        expect_rank(order, order.size() - tail + 1, {0, 180000});
        check_queries(order);
    }
    std::mt19937 generate(122102);
    for (int n : {127, 128, 129, 2048})
    {
        Values random(n);
        for (auto &v : random) v = Value(generate() % 10001) - 5000;
        check_queries(Order(random));
        check_queries(Order(random, random));
    }
    const Values independent = mostly;
    check_queries(Order(mostly, independent));
    for (auto n : {1024, 1025, 2049})
    {
        Values a(n), b(n - 1);
        std::iota(a.begin(), a.end(), -700);
        std::iota(b.begin(), b.end(), -300);
        ++a.back();
        check_queries(Order(a));
        check_queries(Order(a, a));
        check_queries(Order(a, b));
        check_queries(Order(b, a));
        const Values few(n, 6);
        check_queries(Order(few, a));
        check_queries(Order(a, few));
        check_queries(Order(a, std::span(b).first(32)));
        for (auto &x : a) x *= 3;
        check_queries(Order(a));
        check_queries(Order(b, a));
        for (auto &x : a) x *= 12347;
        for (auto &x : b) x *= 5173;
        check_queries(Order(a));
        check_queries(Order(a, b));
        check_queries(Order(a, a));
        for (int i = 0; i < n; ++i) a[i] = i < n / 2 ? 0 : 10 * i;
        check_queries(Order(a));
        for (int i = 0; i < n; ++i) a[i] = i / 16 * 64;
        check_queries(Order(a, a));
        for (int i = 0; i < n; ++i) a[i] = i < n / 2 ? i % 5 : 100000 - i % 5;
        check_queries(Order(a, a));
    }
}

static void expect_all(const sirkit::PairSumOrder &order, std::vector<Sum> sums)
{
    std::sort(sums.begin(), sums.end());
    assert(order.size() == sums.size());
    assert(order.empty() == sums.empty());
    assert(!order.kth_smallest_fast(0) && !order.kth_smallest_fast(order.size() + 1));
    assert(!order.kth_largest_fast(0) && !order.kth_largest_fast(order.size() + 1));
    assert(order.sum_largest(0) == 0 && order.sum_smallest(0) == 0);
    assert(!order.sum_largest(order.size() + 1) && !order.sum_smallest(order.size() + 1));
    expect_totals(order, sums, true);
    expect_totals(order, sums, false);
    assert(!order.kth_smallest(0) && !order.kth_smallest(order.size() + 1));
    assert(!order.kth_largest(0) && !order.kth_largest(order.size() + 1));
    for (std::size_t rank = 1; rank <= sums.size(); ++rank)
    {
        expect_rank(order, rank, sums[rank - 1]);
    }

    constexpr auto kMin = std::numeric_limits<Value>::min();
    constexpr auto kMax = std::numeric_limits<Value>::max();
    for (const auto bound : {kMin, kMin + 1, Value{-20}, Value{-1}, Value{0}, Value{1}, Value{20}, kMax - 1, kMax})
    {
        const auto smaller = std::count_if(sums.begin(), sums.end(), [bound](Sum s) { return s < Sum{0, bound}; });
        const auto at_most = std::count_if(sums.begin(), sums.end(), [bound](Sum s) { return s <= Sum{0, bound}; });
        assert(order.count_below(bound) == static_cast<std::uint64_t>(smaller));
        assert(order.count_at_most(bound) == static_cast<std::uint64_t>(at_most));
        assert(order.count_equal(bound) == static_cast<std::uint64_t>(at_most - smaller));
    }
}

static void compare_both(const Values &left, const Values &right)
{
    std::vector<Sum> cross, within;
    for (const auto a : left)
    {
        for (const auto b : right)
        {
            cross.push_back(brute_sum(a, b));
        }
    }
    for (std::size_t i = 0; i < left.size(); ++i)
    {
        for (std::size_t j = i + 1; j < left.size(); ++j)
        {
            within.push_back(brute_sum(left[i], left[j]));
        }
    }
    expect_all(sirkit::PairSumOrder(left, right), cross);
    expect_all(sirkit::PairSumOrder(left), within);
}

int main()
{
    test_sorted_matrix_selection();
    test_sum_queries();
    compare_both({3, 3, 3}, {-900000, 1, 4, 7, 1000000});
    compare_both({-900000, 1, 4, 7, 1000000}, {3, 3, 3});
    {
        const Values dense{3, 2, 2, 2, 1, 3}, sparse{3, 4001, -6, 2};
        compare_both(dense, dense);
        compare_both(sparse, sparse);
        sirkit::PairSumOrder cross(dense, dense);
        auto copy = cross;
        cross = sirkit::PairSumOrder(sparse);
        assert(cross.size() == 6 && copy.size() == 36);
        cross = std::move(copy);
        assert(copy.size() == 0 && cross.count_equal(4) == 13);
        const sirkit::PairSumOrder prefix(dense, std::span(dense).first(2));
        assert(prefix.size() == 12 && prefix.sorted_right().size() == 2);
        Values a(2049, 42);
        for (std::size_t i = 0; i < a.size(); i += 5) a[i] = Value(i) - 1024;
        for (int trial = 0; trial < 3; ++trial)
        {
            a[1] = a[a.size() / 2 + 1] = a[a.size() - 2] = 42;
            if (trial != 0) a[trial == 1 ? a.size() - 2 : a.size() / 2 + 1] = -7;
            const sirkit::PairSumOrder order(a, a);
            assert(order.size() == a.size() * a.size());
            auto sorted = a;
            std::sort(sorted.begin(), sorted.end());
            assert(std::ranges::equal(order.sorted_right(), sorted));
            std::uint64_t count = 0;
            for (auto x : a) count += std::count(a.begin(), a.end(), 84 - x);
            assert(order.count_equal(84) == count);
        }
    }
    // Full words, a constant middle byte, low cardinality and colliding table slots.
    {
        std::mt19937_64 gen(20261221);
        std::vector<std::int64_t> collisions;
        for (std::uint64_t x = 1; collisions.size() < 12; ++x)
            if ((x * 0x9e3779b97f4a7c15ULL >> 54) == 0) collisions.push_back(x);
        for (int mode = 0; mode < 5; ++mode)
        {
            std::vector<std::int64_t> a(4097);
            for (auto &x : a)
            {
                x = static_cast<std::int64_t>(gen() >> 1);
                if (mode == 1) x = 1 + x % 100000;
                if (mode == 2) x = 1 + x % 11;
                if (mode == 3) x = collisions[gen() % collisions.size()];
                if (mode == 4) x = (x % 512) * 65536 + 1;
            }
            const std::array<std::int64_t, 1> b{0};
            const sirkit::PairSumOrder order(a, b);
            std::sort(a.begin(), a.end());
            for (auto rank : {1, 2, 73, 1024, 4096, 4097})
                assert(order.kth_smallest(rank) == a[rank - 1]);
        }
    }

    constexpr auto kMin = std::numeric_limits<Value>::min();
    constexpr auto kMax = std::numeric_limits<Value>::max();
    const Values left{3, kMax, 5, kMin, 3, -1, kMin};
    const Values right{4, 2, -4, kMax, kMin + 1, 0};
    compare_both(left, right);
    compare_both({}, {});
    compare_both(left, {});
    compare_both({kMin}, {kMin, 0, kMax});
    compare_both({kMin, kMin}, {kMin});
    compare_both({kMax, kMax}, {kMax});
    bool exceeds_count_limit = false;
    try
    {
        sirkit::detail::ValidatePairSumLength(std::uint64_t{1} << 32);
    }
    catch (const std::length_error &)
    {
        exceeds_count_limit = true;
    }
    assert(exceeds_count_limit);

    const Values half{5, 1, 3, 1};
    const Values sorted{1, 1, 3, 5};
    const sirkit::PairSumOrder single(half);
    assert(std::ranges::equal(single.sorted_left(), sorted));
    assert(std::ranges::equal(single.sorted_right(), sorted));
    assert(single.count_equal(4) == 2);
    assert(single.kth_largest(1) == 8);
    sirkit::PairSumOrder copy = single;
    const sirkit::PairSumOrder across(half, Values{6, 1});
    copy = across;
    assert(copy.size() == 8 && copy.count_equal(6) == 1);
    assert(std::ranges::equal(copy.sorted_right(), Values{1, 6}));
    auto local = std::move(copy);
    assert(copy.size() == 0 && copy.sorted_left().empty() && copy.sorted_right().empty());
    assert(local.kth_largest(1) == 11);
    copy = std::move(local);
    assert(local.size() == 0 && copy.size() == 8);
    auto &alias = copy;
    copy = std::move(alias);
    assert(copy.size() == 8 && copy.count_equal(6) == 1);

    compare_both({-8, -5, -2, 1, 4}, {-1, 2, 5});
    compare_both({0, 2, 4, 7}, {1, 3, 5});
    compare_both({1, 3, 5}, {0, 2, 4, 7});
    compare_both({kMax - 1, kMax}, {0, 1});
    compare_both({kMin, kMin + 1}, {-1, 0});
    compare_both({0, 4}, Values(33, 11));
    compare_both({0, 1, 4}, Values(48, 0));
    {
        const Values progression{1, 5, 9, 13, 17};
        const sirkit::PairSumOrder shared(progression, std::span(progression).first(2));
        assert(shared.size() == 10 && shared.count_equal(6) == 2);
        sirkit::PairSumOrder source(progression, progression);
        sirkit::PairSumOrder dest(std::move(source));
        assert(source.count_equal(2) == 0);
        assert(dest.count_equal(18) == 5);
        source = dest;
        assert(source.count_at_most(6) == 3);
    }
    const auto check_large = [&](const Values &a, const Values &b, bool within) {
        const auto order = within ? sirkit::PairSumOrder(a) : sirkit::PairSumOrder(a, b);
        std::vector<Sum> expected;
        for (std::size_t i = 0; i < a.size(); ++i)
            for (std::size_t j = within ? i + 1 : 0; j < b.size(); ++j)
                expected.push_back(brute_sum(a[i], b[j]));
        std::sort(expected.begin(), expected.end());
        for (auto t : {kMin, Value{-20}, Value{-1}, Value{0}, Value{5}, Value{20}, kMax})
        {
            auto l = std::lower_bound(expected.begin(), expected.end(), Sum{0, t});
            auto r = std::upper_bound(expected.begin(), expected.end(), Sum{0, t});
            assert(order.count_below(t) == std::uint64_t(l - expected.begin()));
            assert(order.count_at_most(t) == std::uint64_t(r - expected.begin()));
            assert(order.count_equal(t) == std::uint64_t(r - l));
        }
        for (auto r : {std::size_t(1), expected.size() / 2, expected.size()})
            expect_rank(order, r, expected[r - 1]);
    };
    Values runs(260, 3);
    std::fill_n(runs.begin(), 90, -10);
    std::fill_n(runs.end() - 90, 90, 11);
    check_large(runs, runs, true);
    check_large(runs, runs, false);
    check_large(runs, {0, 1, 3, 4}, false);
    runs.front() = -1000;
    runs.back() = 1000;
    check_large(runs, runs, true);
    check_large(runs, runs, false);
    check_large({kMin, 0, kMax}, runs, false);
    Values narrow(200, kMax);
    narrow[0] = kMin;
    check_large(narrow, narrow, true);
    check_large(narrow, runs, false);
    Values wide(180);
    std::iota(wide.begin(), wide.end(), -90);
    wide.back() = 200;
    check_large(wide, wide, true);
    check_large(wide, wide, false);
    check_large(wide, runs, false);
    constexpr std::array<Value, 11> pool{kMin, kMin + 1, -99, -4, -1, 0, 1, 4, 99, kMax - 1, kMax};
    std::mt19937 random(8461);
    for (int trial = 0; trial < 730; ++trial)
    {
        Values a(random() % 9), b(random() % 9);
        for (auto &v : a)
        {
            v = pool[random() % pool.size()];
        }
        for (auto &v : b)
        {
            v = pool[random() % pool.size()];
        }
        compare_both(a, b);
    }
}
