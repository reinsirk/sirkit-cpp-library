// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Wide_Prefix_Sum.cpp"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <random>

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
int main()
{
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
