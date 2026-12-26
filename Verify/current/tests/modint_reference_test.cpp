// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/ModInt.cpp"
#include <atcoder/modint.hpp>

#include <cassert>
#include <concepts>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace
{
// Both sets of names must remain unambiguous in the same program.
using namespace sirkit;
using namespace atcoder;

static_assert(std::same_as<ModInt, DynamicModInt<-1>>);
static_assert(std::same_as<ModInt998244353, StaticModInt<998244353>>);
static_assert(std::same_as<ModInt1000000007, StaticModInt<1000000007>>);
static_assert((ModInt998244353(-2) / 2).val() == 998244352);
static_assert(ModInt1000000007::mod() == 1000000007);

template <class Error, class F>
void rejects(F operation)
{
    try
    {
        operation();
    }
    catch (const Error &)
    {
        return;
    }
    assert(false);
}

template <class Mint>
void exhaustive()
{
    const int m = Mint::mod();
    assert(Mint().val() == 0);
    for (int a = 0; a < m; ++a)
    {
        const Mint x = Mint::raw(a);
        assert(+x == a && a == x && (-x).val() == (m - a) % m);
        Mint y = x;
        assert(y++ == x && y == (a + 1) % m);
        assert(--y == x && y == x);
        assert(y-- == x && y == (a + m - 1) % m);
        assert(++y == x && y == x);
        int power = 1 % m;
        for (int i = 0; i <= 10; ++i)
        {
            assert(x.pow(i).val() == power);
            power = power * a % m;
        }
        int inverse = 0;
        while (inverse < m && inverse * a % m != 1 % m)
        {
            ++inverse;
        }
        if (inverse < m)
        {
            assert(x.inv().val() == inverse);
        }
#ifndef SKIP_RUNTIME_CHECKS
        else
        {
            rejects<std::domain_error>([&] { (void)x.inv(); });
            rejects<std::domain_error>([&] { (void)(1 / x); });
        }
#endif
        for (int b = 0; b < m; ++b)
        {
            assert((x != b) == (a != b));
            assert((b + x).val() == (a + b) % m);
            assert((b - x).val() == (b + m - a) % m);
            assert((x * b).val() == a * b % m);
            if (inverse < m)
            {
                assert((b / x).val() == b * inverse % m);
            }
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    rejects<std::out_of_range>([] { (void)Mint::raw(-1); });
    rejects<std::out_of_range>([] { (void)Mint::raw(Mint::mod()); });
    rejects<std::invalid_argument>([] { (void)Mint(3).pow(-1); });
#endif
}

template <class Mint, class Acl>
void compare_acl()
{
    assert(Mint::mod() == Acl::mod());
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    constexpr auto top = std::numeric_limits<std::uint64_t>::max();
    for (const auto v : {low, low + 1, -high / 2, high - 1, high})
    {
        const Mint x = v;
        const Acl ref = v;
        assert(x.val() == ref.val());
        assert(x.pow(high).val() == ref.pow(high).val());
        for (const auto w : {top, top / 2, top - 1})
        {
            const Mint y = w;
            const Acl other = w;
            assert(y.val() == other.val());
            assert((x + y).val() == (ref + other).val());
            assert((x - y).val() == (ref - other).val());
            assert((x * y).val() == (ref * other).val());
            if (std::gcd(other.val(), Acl::mod()) == 1)
            {
                assert((x / y).val() == (ref / other).val());
            }
        }
    }
}
} // namespace

int main()
{
    exhaustive<StaticModInt<1>>();
    exhaustive<StaticModInt<12>>();
    exhaustive<StaticModInt<17>>();
    compare_acl<ModInt998244353, modint998244353>();
    compare_acl<ModInt1000000007, modint1000000007>();
    assert(ModInt::mod() == 998244353);
    for (int m = 1; m <= 32; ++m)
    {
        ModInt::set_mod(m);
        exhaustive<ModInt>();
    }
    assert(DynamicModInt<42>::mod() == 998244353);
    for (int m : {12, 998244353, 2000000000, 2147483647})
    {
        DynamicModInt<42>::set_mod(m);
        dynamic_modint<42>::set_mod(m);
        compare_acl<DynamicModInt<42>, dynamic_modint<42>>();
        assert(ModInt::mod() == 32);
    }
#ifndef SKIP_RUNTIME_CHECKS
    rejects<std::invalid_argument>([] { ModInt::set_mod(0); });
    rejects<std::invalid_argument>([] { ModInt::set_mod(-1); });
    assert(ModInt::mod() == 32);
#endif
    // PrimeField also supports moduli above INT_MAX and unsigned 64-bit powers.
    using Wide = StaticModInt<4294967291U>;
    const Wide x = -1;
    assert(x.val() == 4294967290U);
    for (std::uint32_t i = 1; i <= 8; ++i)
    {
        assert((x * i).value() == Wide::modulus - i);
    }
    assert((x + x).val() == 4294967289U && x * x == 1);
    assert(x.pow(std::numeric_limits<std::uint64_t>::max()) == x);
    assert(x.inv() == x && Wide(2).inv().val() == 2147483646U);
    assert((Wide(1) - x).val() == 2);
}
