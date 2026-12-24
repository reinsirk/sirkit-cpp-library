// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Dirichlet_Prefix_Sums.cpp"
#include "../common/dirichlet_residue.hpp"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
std::vector<int> Quotients(int n)
{
    std::vector<int> values;
    for (int i = n; i >= 1; --i)
    {
        const auto quotient = n / i;
        if (values.empty() || values.back() != quotient)
        {
            values.push_back(quotient);
        }
    }
    return values;
}

std::vector<std::int64_t> PrefixTable(const std::vector<int> &quotients,
                                      const std::vector<std::int64_t> &values)
{
    std::vector<std::int64_t> out;
    std::size_t i = 1;
    std::int64_t sum = 0;
    for (int quotient : quotients)
    {
        while (i <= static_cast<std::size_t>(quotient))
        {
            sum += values[i++];
        }
        out.push_back(sum);
    }
    return out;
}

std::vector<std::int64_t> DirectProduct(const std::vector<std::int64_t> &f,
                                        const std::vector<std::int64_t> &g)
{
    std::vector<std::int64_t> out(f.size());
    for (std::size_t i = 1; i < f.size(); ++i)
    {
        for (std::size_t j = 1; i * j < f.size(); ++j)
        {
            out[i * j] += f[i] * g[j];
        }
    }
    return out;
}

void CheckRandom(int n, std::mt19937 &random)
{
    const auto quotients = Quotients(n);
    const sirkit::DirichletPrefixSums<std::int64_t> layout(n);
    assert(layout.size() == quotients.size());
    for (std::size_t index = 0; index < quotients.size(); ++index)
    {
        assert(layout.quotient(index) == static_cast<std::uint64_t>(quotients[index]));
    }
    std::vector<std::int64_t> f(n + 1), g(n + 1);
    for (int i = 1; i <= n; ++i)
    {
        f[i] = static_cast<int>(random() % 7) - 3;
        g[i] = static_cast<int>(random() % 7) - 3;
    }
    f[1] = n % 2 == 0 ? 1 : -1;
    const auto f_table = PrefixTable(quotients, f);
    const auto g_table = PrefixTable(quotients, g);
    const auto product = PrefixTable(quotients, DirectProduct(f, g));
    assert(layout.convolution(f_table, g_table) == product);
    assert(layout.divide(product, f_table, f[1]) == g_table);
    const auto inverse = layout.inverse(f_table, f[1]);
    assert(layout.convolution(f_table, inverse) == std::vector<std::int64_t>(layout.size(), 1));
}

template <class Exception, class F>
void Expect(F f)
{
    try
    {
        f();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

void CheckIndex()
{
    using Layout = sirkit::DirichletPrefixSumsMod<>;
    for (std::uint64_t n = 1; n <= 256; ++n)
    {
        const Layout layout(n);
        assert(layout.n() == n);
        std::vector<std::optional<std::uint64_t>> index(n + 2);
        for (std::uint64_t j = 0; j < layout.size(); ++j)
        {
            index[layout.quotient(j)] = j;
        }
        for (std::uint64_t x = 0; x <= n + 1; ++x)
        {
            assert(layout.index_of(x) == index[x]);
        }
    }
    const Layout largest(std::numeric_limits<std::uint64_t>::max());
    for (auto i : {0ULL, 4294967294ULL, 4294967295ULL, 8589934589ULL})
    {
        assert(largest.index_of(largest.quotient(i)) == i);
    }
    assert(!largest.index_of(4294967296ULL));
    for (const auto root : {1ULL << 24, 1ULL << 31, 4294967295ULL})
    {
        const auto square = root * root;
        for (auto n : {square - 1, square, square + 1, square + root - 1, square + root})
        {
            const Layout layout(n);
            const auto s = root - (n < square);
            assert(layout.size() == s + n / (s + 1));
            assert(layout.quotient(s - 1) == s);
            assert(layout.quotient(s) == n / (n / (s + 1)));
        }
    }
}

void CheckNarrow()
{
    using U = std::uint16_t;
    const sirkit::DirichletPrefixSums<U> layout(150);
    const std::vector<U> neg(layout.size(), 65535);
    std::vector<U> input(layout.size());
    std::vector<U> expected(layout.size());
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        input[i] = static_cast<U>(65535 - 1000 * i);
        expected[i] = static_cast<U>(0u - input[i]);
    }
    assert(layout.convolution(neg, input) == expected);
    assert(layout.divide(expected, neg, 65535) == input);
    assert(layout.inverse(neg, 65535) == neg);
    const sirkit::DirichletPrefixSums<std::int16_t> signs(150);
    const std::vector<std::int16_t> step(layout.size(), -1);
    const std::vector<std::int16_t> limit(layout.size(), INT16_MIN);
    assert(signs.convolution(step, limit) == limit);
}

template <std::uint32_t Mod>
void CheckMod(std::uint64_t n)
{
    using U = std::uint32_t;
    using W = std::uint64_t;
    const sirkit::DirichletPrefixSumsMod<Mod> layout(n);
    // f(i)=g(i)=-1。積の累積和は約数個数の累積和。
    std::vector<U> negative(layout.size());
    for (std::size_t j = 0; j < negative.size(); ++j)
    {
        negative[j] = (Mod - layout.quotient(j) % Mod) % Mod;
    }
    const auto h = layout.convolution(negative, negative);
    assert(layout.divide(h, negative) == negative);
    assert(layout.divide(h, negative, Mod - 1) == negative);
    const auto inverse = layout.inverse(negative);
    assert(layout.inverse(negative, Mod - 1) == inverse);
    assert(layout.convolution(negative, inverse) == std::vector<U>(negative.size(), 1));
    for (std::size_t j = 0; j < h.size(); ++j)
    {
        const W x = layout.quotient(j);
        W answer = 0;
        for (W a = 1; a <= x / a; ++a)
        {
            answer += 2 * (x / a - a) + 1;
        }
        assert(h[j] == answer % Mod);
    }
}

// 積和型がコピーできない環でも、積をまとめてから値型に戻せる。
struct Ring
{
    std::uint32_t v{};
    friend Ring operator+(Ring a, Ring b)
    {
        return {a.v + b.v};
    }
    friend Ring operator-(Ring a, Ring b)
    {
        return {a.v - b.v};
    }
    friend Ring operator*(Ring a, Ring b)
    {
        return {a.v * b.v};
    }
    Ring &operator+=(Ring other)
    {
        return *this = *this + other;
    }
    friend bool operator==(Ring, Ring) = default;
    struct DirichletProductSum
    {
        std::uint32_t sum;
        DirichletProductSum &operator=(const DirichletProductSum &) = delete;
        void add(Ring a, Ring b, Ring c, Ring d)
        {
            sum += a.v * b.v + c.v * d.v;
        }
        Ring finish() const
        {
            return {sum};
        }
    };
};

void CheckNonAssignable()
{
    const sirkit::DirichletPrefixSums<Ring> layout(777);
    std::vector<Ring> ones(layout.size()), expected(layout.size());
    for (std::size_t i = 0; i < ones.size(); ++i)
    {
        const auto q = static_cast<std::uint32_t>(layout.quotient(i));
        ones[i] = Ring{q};
        for (std::uint32_t a = 1; a <= q; ++a)
        {
            expected[i].v += q / a;
        }
    }
    assert(layout.convolution(ones, ones) == expected);
    assert(layout.divide(expected, ones, Ring{1}) == ones);
}

void CheckScalar()
{
    using U = std::uint32_t;
    const sirkit::DirichletPrefixSumsMod<12> layout(25);
    std::vector<U> single(layout.size(), 5), table(layout.size(), 7);
    table[table.size() / 2] = 6;
    std::vector<U> expected = table;
    for (auto &x : expected)
    {
        x = 5 * x % 12;
    }
    assert(layout.convolution(single, table) == expected);
    assert(layout.convolution(table, single) == expected);
    assert(layout.divide(expected, single) == table);
    assert(layout.inverse(single) == single);
    assert(layout.convolution(table, layout.inverse(table)) == std::vector<U>(table.size(), 1));
    assert(layout.convolution(table, std::vector<U>(layout.size(), 0)) == std::vector<U>(layout.size(), 0));
    const sirkit::DirichletPrefixSumsMod<10> one(1);
    const std::vector<U> f{3}, g{7};
    assert(one.inverse(f) == g);
    assert(one.divide(f, g) == std::vector<U>{9});
}

void CheckBands()
{
    using U = std::uint32_t;
    constexpr U mod = 998244353;
    // floor(sqrt(n))=2^18。最後の添字は逆数表の外に出る。
    const sirkit::DirichletPrefixSumsMod<> layout(std::uint64_t{1} << 36);
    std::vector<U> f(layout.size()), ones(f.size()), expected(f.size());
    f[0] = 1;
    for (std::size_t j = 0; j < f.size(); ++j)
    {
        const auto x = layout.quotient(j);
        ones[j] = x % mod;
        expected[j] = (x - x / 2) % mod;
    }
    assert(layout.convolution(f, ones) == expected);
}

void CheckCustom(std::mt19937 &random)
{
    constexpr std::uint32_t mod = 998244353;
    using U = std::uint32_t;
    using V = VerifyDirichletResidue;
    for (auto n : {10, 24, 25, 26, 4095, 4096, 4097, 65123, 1073807360, 1073807361})
    {
        const sirkit::DirichletPrefixSumsMod<> layout(n);
        const sirkit::DirichletPrefixSums<V> custom(n);
        std::vector<U> a(layout.size()), b(a.size());
        for (auto &x : a)
        {
            x = random() % mod;
        }
        for (auto &x : b)
        {
            x = random() % mod;
        }
        a.front() = 7;
        const std::vector<V> f(a.begin(), a.end()), g(b.begin(), b.end());
        const auto h = custom.convolution(f, g);
        const auto expected = layout.convolution(a, b);
        for (std::size_t j = 0; j < h.size(); ++j)
        {
            assert(h[j].get() == expected[j]);
        }
        assert(custom.divide(h, f, V(1) / f[0]) == g);
        assert(layout.divide(expected, a) == b);
        const auto inverse = custom.inverse(f, V(1) / f[0]);
        const auto unit = layout.inverse(a);
        for (std::size_t j = 0; j < h.size(); ++j)
        {
            assert(inverse[j].get() == unit[j]);
        }
    }
}

void CheckInvalidMod()
{
    using U = std::uint32_t;
    const sirkit::DirichletPrefixSumsMod<12> layout(3);
    const std::vector<U> nonunit{8, 9}, unit{5, 10};
    assert(layout.inverse(unit) == layout.inverse(unit, 5));
    Expect<std::domain_error>(
        [&]
        {
            static_cast<void>(layout.inverse(nonunit));
        });
    Expect<std::domain_error>(
        [&]
        {
            static_cast<void>(layout.divide(unit, nonunit));
        });
#ifndef SKIP_RUNTIME_CHECKS
    const std::vector<U> invalid{12, 3};
    Expect<std::invalid_argument>(
        [&]
        {
            static_cast<void>(layout.inverse({}));
        });
    Expect<std::invalid_argument>(
        [&]
        {
            static_cast<void>(layout.inverse(invalid));
        });
    Expect<std::invalid_argument>(
        [&]
        {
            static_cast<void>(layout.convolution(invalid, unit));
        });
    Expect<std::invalid_argument>(
        [&]
        {
            static_cast<void>(layout.divide({}, unit));
        });
    Expect<std::invalid_argument>(
        [&]
        {
            static_cast<void>(layout.divide(nonunit, unit, 17));
        });
    Expect<std::invalid_argument>(
        [&]
        {
            static_cast<void>(layout.inverse(unit, 7));
        });
#endif
}
}

int main()
{
    std::mt19937 random(21181);
    CheckIndex();
    CheckNarrow();
    CheckInvalidMod();
    CheckCustom(random);
    CheckMod<2>(31);
    CheckMod<6>(255);
    CheckMod<998244353>(99999);
    CheckMod<(1u << 30)>(2000000);
    CheckScalar();
    CheckNonAssignable();
    CheckBands();
    for (int n = 1; n <= 300; ++n)
    {
        CheckRandom(n, random);
    }
    for (int n : {1023, 1024, 1025, 4095, 4096, 4097, 100003})
    {
        CheckRandom(n, random);
    }
    using Layout = sirkit::DirichletPrefixSums<std::int64_t>;
    const Layout largest(std::numeric_limits<std::uint64_t>::max());
    assert(largest.size() == 8589934590ULL);
    assert(largest.quotient(largest.size() - 1) == std::numeric_limits<std::uint64_t>::max());
    assert(largest.quotient(4294967294ULL) == 4294967295ULL);
    assert(largest.quotient(4294967295ULL) == 4294967297ULL);
    const sirkit::DirichletPrefixSums<std::uint64_t> wrapping(10);
    const std::vector<std::uint64_t> unit(wrapping.size(), 1);
    const std::vector<std::uint64_t> arbitrary{1, 2, 4, 8, 16};
    assert(wrapping.divide(arbitrary, unit, 1) == arbitrary);
#ifndef SKIP_RUNTIME_CHECKS
    const Layout layout(5);
    try
    {
        static_cast<void>(Layout(0));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        static_cast<void>(layout.quotient(layout.size()));
        assert(false);
    }
    catch (const std::out_of_range &)
    {
    }
    try
    {
        static_cast<void>(layout.convolution({}, {}));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        const std::vector<std::int64_t> wrong_inverse(layout.size(), 2);
        static_cast<void>(layout.inverse(wrong_inverse, 1));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        const std::vector<std::int64_t> signed_unit(layout.size(), -1);
        static_cast<void>(layout.inverse(signed_unit, 1));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        static_cast<void>(wrapping.inverse(unit, 2));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
#endif
}
