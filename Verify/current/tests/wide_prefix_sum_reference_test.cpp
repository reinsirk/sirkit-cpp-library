// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Wide_Prefix_Sum.cpp"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <type_traits>
#include <utility>

template<class T>
void check()
{
    using U = std::make_unsigned_t<T>;
    std::mt19937_64 rng(15);
    for (int n : {0, 1, 7, 8, 9, 15, 16, 17, 63, 64, 255, 256, 257, 4096})
    {
        std::vector<T> a(n);
        sirkit::WidePrefixSum<T> b(n);
        for (int i = 0; i < n; ++i) b.add(i, a[i] = static_cast<T>(rng()));
        sirkit::WidePrefixSum c(a);
        assert(c.size() == a.size());
        for (int j = 0; j < 500; ++j)
        {
            if (n && j % 3 == 0)
            {
                const auto i = rng() % n;
                const T x = static_cast<T>(rng());
                a[i] = static_cast<T>(static_cast<U>(a[i]) + static_cast<U>(x));
                b.add(i, x);
                c.add(i, x);
            }
            auto l = rng() % (n + 1), r = rng() % (n + 1);
            if (l > r) std::swap(l, r);
            U prefix = 0, sum = 0;
            for (std::size_t i = 0; i < r; ++i)
            {
                prefix += static_cast<U>(a[i]);
                if (i >= l) sum += static_cast<U>(a[i]);
            }
            assert(c.prefix(r) == static_cast<T>(prefix));
            assert(c.sum(l, r) == static_cast<T>(sum));
            assert(b.sum(l, r) == c.sum(l, r));
        }
    }
}
template<class T>
void check_levels()
{
    using U = std::make_unsigned_t<T>;
    constexpr std::size_t width = 64 / sizeof(T);
    for (std::size_t boundary = width; boundary <= 262144; boundary *= width)
    {
        for (const std::size_t n : {boundary - 1, boundary, boundary + 1})
        {
            std::vector<T> values(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                values[i] = i % width ? std::numeric_limits<T>::max() : std::numeric_limits<T>::min();
            }
            const auto original = values;
            sirkit::WidePrefixSum sums(values);
            assert(values == original);
            std::fill(values.begin(), values.end(), 0);

            // 繰り上がりと最終ブロックの端数を全端点で確認する。
            U prefix = 0;
            for (std::size_t i = 0; i < n; ++i)
            {
                assert(sums.prefix(i) == static_cast<T>(prefix));
                prefix += static_cast<U>(original[i]);
            }
            assert(sums.prefix(n) == static_cast<T>(prefix));
            // 右端が最上段に届かないときも、上の段の先頭0を読んだ和と等しい。
            const auto mid = n / 2;
            const auto expected = static_cast<U>(sums.prefix(mid)) - static_cast<U>(original[0]);
            assert(sums.sum(1, mid) == static_cast<T>(expected));
            auto restored = std::move(sums);
            assert(sums.prefix(0) == 0 && sums.sum(0, 0) == 0);
            sums = std::move(restored);
            sums.add(n - 1, T{1});
            assert(sums.sum(0, n) == static_cast<T>(prefix + U{1}));
            assert(sums.sum(n - 1, n) == static_cast<T>(static_cast<U>(original.back()) + U{1}));
        }
    }
}
template<class T, class V>
void check_widening()
{
    std::vector<V> initial(529);
    for (std::size_t i = 0; i < initial.size(); ++i)
    {
        initial[i] = (i % 3) ? std::numeric_limits<V>::max() : std::numeric_limits<V>::min();
    }
    const auto expected = initial;
    sirkit::WidePrefixSum<T> tree(initial);
    std::fill(initial.begin(), initial.end(), 0);
    for (std::size_t l = 0; l <= expected.size(); ++l)
    {
        T sum = 0;
        for (std::size_t r = l; r <= expected.size(); ++r)
        {
            assert(tree.sum(l, r) == sum);
            if (r < expected.size())
            {
                sum += static_cast<T>(expected[r]);
            }
        }
    }
    auto moved = std::move(tree);
    assert(tree.size() == 0);
    assert(tree.prefix(0) == 0 && tree.sum(0, 0) == 0);
    tree = std::move(moved);
    assert(moved.size() == 0);
    assert(moved.prefix(0) == 0 && moved.sum(0, 0) == 0);
    tree.add(512, 1);
    assert(tree.sum(512, 513) == static_cast<T>(expected[512]) + 1);
}

template<class T, class V>
void check_generate()
{
    using U = std::make_unsigned_t<T>;
    const auto value = [](std::size_t i)
    {
        return i % 3 == 0 ? std::numeric_limits<V>::min() :
               i % 3 == 1 ? std::numeric_limits<V>::max() : static_cast<V>(i);
    };
    for (const std::size_t n : {0, 1, 7, 8, 9, 15, 16, 17, 63, 64, 65, 255, 256, 257, 262144, 500000})
    {
        std::size_t called = 0;
        auto generate = [&](std::size_t i)
        {
            assert(i == called);
            ++called;
            return value(i);
        };
        sirkit::WidePrefixSum<T> tree(n, generate);
        assert(called == n && tree.size() == n);
        tree.prefetch(0);
        tree.prefetch(n);
        tree.prefetch(n + 1);
        tree.prefetch(std::numeric_limits<std::size_t>::max());
        U sum = 0;
        for (std::size_t i = 0; i < n; ++i)
        {
            sum += static_cast<U>(value(i));
            assert(tree.prefix(i + 1) == static_cast<T>(sum));
        }
        auto copy = tree;
        if (n)
        {
            copy.add(n - 1, T{1});
            assert(copy.sum(0, n) == static_cast<T>(sum + 1));
        }
        auto moved = std::move(tree);
        tree.prefetch(0);
        tree.prefetch(n);
        assert(tree.size() == 0 && tree.sum(0, 0) == 0);
        assert(moved.sum(0, n) == static_cast<T>(sum));
        assert(called == n);
    }
}

struct Counter
{
    Counter() = default;
    Counter(const Counter &) = delete;
    std::uint32_t next = 1;
    std::uint32_t operator()(std::size_t i)
    {
        if (i == 17)
        {
            throw std::runtime_error("end of sequence");
        }
        return next++;
    }
};

void check_callback()
{
    Counter counter;
    const sirkit::WidePrefixSum<std::int64_t> sums(17, counter);
    assert(counter.next == 18 && sums.prefix(17) == 153);
    try
    {
        const sirkit::WidePrefixSum<std::int64_t> incomplete(18, Counter{});
    }
    catch (const std::runtime_error &)
    {
        return;
    }
    assert(false);
}

int main()
{
    using Signed = sirkit::WidePrefixSum<std::int64_t>;
    using Unsigned = sirkit::WidePrefixSum<std::uint64_t>;
    static_assert(!std::is_constructible_v<Unsigned, const std::vector<std::int32_t> &>);
    static_assert(!std::is_constructible_v<Signed, const std::vector<double> &>);
    static_assert(std::is_same_v<decltype(sirkit::WidePrefixSum(std::vector<std::int32_t>{})), sirkit::WidePrefixSum<std::int32_t>>);
    static_assert(!std::is_constructible_v<Unsigned, std::size_t, std::int32_t (*)(std::size_t)>);
    static_assert(!std::is_constructible_v<Signed, std::size_t, double (*)(std::size_t)>);
    static_assert(!std::is_constructible_v<Signed, std::size_t, void (*)(std::size_t)>);
    check_generate<std::int32_t, std::int32_t>();
    check_generate<std::uint32_t, std::uint32_t>();
    check_generate<std::int64_t, std::int64_t>();
    check_generate<std::uint64_t, std::uint64_t>();
    check_generate<std::int64_t, std::int32_t>();
    check_generate<std::int64_t, std::uint32_t>();
    check_generate<std::uint64_t, std::uint32_t>();
    check_callback();
    check_widening<std::int64_t, std::int32_t>();
    check_widening<std::int64_t, std::uint32_t>();
    check_widening<std::uint64_t, std::uint32_t>();
    check_levels<std::int32_t>();
    check_levels<std::uint32_t>();
    check_levels<std::int64_t>();
    check_levels<std::uint64_t>();
    check<std::int64_t>();
    check<std::uint32_t>();
#ifndef SKIP_RUNTIME_CHECKS
    sirkit::WidePrefixSum<int> a(1);
    auto copy = std::move(a);
    assert(a.size() == 0 && copy.size() == 1);
    a = std::move(copy);
    auto reject = [](auto call) {
        try { call(); } catch (const std::out_of_range &) { return; }
        assert(false);
    };
    reject([&] { a.add(1, 2); });
    reject([&] { a.prefix(2); });
    reject([&] { a.sum(1, 0); });
    reject([&] { a.sum(0, 2); });
#endif
}
