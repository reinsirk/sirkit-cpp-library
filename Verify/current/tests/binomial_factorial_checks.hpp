// SPDX-License-Identifier: CC0-1.0
#pragma once

#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace binomial_factorial_checks {

using Index = std::int64_t;
using Mod = std::uint32_t;
using Wide = std::uint64_t;

template<class Number>
Wide value(Number x) {
    if constexpr (requires { x.val(); }) return x.val();
    else return x;
}

template<class Error, class Operation>
void rejects(Operation op) {
    try {
        op();
    } catch (const Error&) {
        return;
    }
    assert(false);
}

// 除算や因数分解を使わず末尾から1項ずつ掛ける。逆元の存在は最大公約数で調べる。
template<class Calculator>
void check_values(Calculator& comb, Mod mod) {
    assert(value(comb.factorial(-1)) == 0);
    assert(!comb.has_inverse_factorial(-1));
    rejects<std::domain_error>([&] { (void)comb.inverse_factorial(-1); });
    assert(value(comb.P(-1, 0)) == 0);
    assert(value(comb.P(1, -1)) == 0);
    for (Index n = 0; n <= 64; ++n) {
        Wide product = 1 % mod;
        assert(value(comb.P(n, 0)) == product);
        for (Index k = 1; k <= n; ++k) {
            product = product * (n - k + 1) % mod;
            assert(value(comb.P(n, k)) == product);
        }
        assert(value(comb.P(n, n + 1)) == 0);
        assert(value(comb.factorial(n)) == product);
        const bool invertible = std::gcd(product, mod) == 1;
        assert(comb.has_inverse_factorial(n) == invertible);
        if (invertible)
            assert(value(comb.inverse_factorial(n)) * product % mod == 1 % mod);
        else
            rejects<std::domain_error>([&] { (void)comb.inverse_factorial(n); });
    }
    constexpr Index top = std::numeric_limits<Index>::max();
    for (Index n : {Index{mod} + 7, top}) {
        Wide product = 1 % mod;
        for (Index k = 1; k <= 8; ++k) {
            product = product * ((n - k + 1) % mod) % mod;
            assert(value(comb.P(n, k)) == product);
        }
        assert(value(comb.factorial(n)) == 0);
        assert(comb.has_inverse_factorial(n) == (mod == 1));
    }
    if (mod == 1) assert(value(comb.inverse_factorial(top)) == 0);
}

template<class Make>
void check_prime(Make make) {
    for (Mod mod : {2u, 3u, 17u, 257u, 998244353u}) {
        for (Mod limit : {0u, 16u, 64u}) {
            auto comb = make(mod, limit, 256);
            check_values(comb, mod);
        }
    }
    auto limited = make(101u, 0u, 3);
    assert(value(limited.factorial(3)) == 6);
    assert(value(limited.P(104, 3)) == 6);
    rejects<std::length_error>([&] { (void)limited.P(9, 4); });
    rejects<std::length_error>([&] { (void)limited.factorial(4); });
    rejects<std::length_error>([&] { (void)limited.inverse_factorial(4); });
    // 積が0の場合と逆元のない場合は計算予算によらず確定する。
    assert(value(limited.P(104, 4)) == 0);
    rejects<std::domain_error>([&] { (void)limited.inverse_factorial(101); });
}

template<class Make>
void check_arbitrary(Make make) {
    check_prime(make);
    for (Mod mod : {1u, 4u, 8u, 12u, 25u, 27u, 35u, 72u, 225u, 343u, 2'000'000'014u}) {
        for (Mod limit : {0u, 16u, 64u}) {
            auto comb = make(mod, limit, 512);
            check_values(comb, mod);
        }
    }
    auto limited = make(35u, 0u, 5);
    // 素因子5と7で各3項の直接積が必要。合計6項は1照会の予算を超える。
    rejects<std::length_error>([&] { (void)limited.P(4, 3); });
    assert(value(limited.P(4, 2)) == 12);
    auto power = make(1u << 30, 0u, 0);
    assert(value(power.factorial(32)) == 0);
}

template<class Calculator>
void check_changed_modulus(Calculator& comb) {
#ifndef SKIP_RUNTIME_CHECKS
    rejects<std::logic_error>([&] { (void)comb.P(4, 2); });
    rejects<std::logic_error>([&] { (void)comb.factorial(3); });
    rejects<std::logic_error>([&] { (void)comb.has_inverse_factorial(3); });
    rejects<std::logic_error>([&] { (void)comb.inverse_factorial(3); });
#else
    (void)comb;
#endif
}

} // namespace binomial_factorial_checks
