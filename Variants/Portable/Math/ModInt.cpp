// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/ModInt.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/modint.md
// API一覧
// StaticModInt<M> は固定法 M > 0。ModInt998244353 と ModInt1000000007 はその別名。
// DynamicModInt<Id> は Id ごとに法を共有する。ModInt は DynamicModInt<-1>。
// set_mod(m) は動的な法を設定する。初期値は 998244353。変更前の値は再利用しない。
// mod() は法、val() は標準剰余を返す。raw(v) は 0 <= v < mod() の値から作る。
// 整数からの変換、単項 +/-、加減乗算、++、--、等値比較は O(1)。
// pow(n) は非負整数乗で O(log(n+2))。inv() と除算は法と互いに素な値に対し O(log(m+1))。
// PrimeField との互換用に固定法では modulus と value() も使える。
// SKIP_RUNTIME_CHECKS で法・raw・指数・逆元の実行時検査を省略する。
#include <concepts>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace sirkit
{
#ifndef SIRKIT_MOD_INT_BASE_DEFINED
#define SIRKIT_MOD_INT_BASE_DEFINED
namespace detail
{
template <std::uint32_t M>
struct ModIntModulus
{
    static constexpr std::uint32_t modulus = M;
};

template <>
struct ModIntModulus<0>
{
};

// M == 0 は実行時に法を指定する型にだけ使う。
template <std::uint32_t M, int Id>
class ModIntBase : public ModIntModulus<M>
{
    inline static int current_modulus_ = 998244353;
    using Value = std::conditional_t<(M > std::numeric_limits<int>::max()), std::uint32_t, int>;
    std::uint32_t value_ = 0;

public:
    static constexpr Value mod()
    {
        if constexpr (M == 0)
            return current_modulus_;
        else
            return M;
    }

    static void set_mod(int m) requires(M == 0)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (m <= 0)
            throw std::invalid_argument("ModInt: nonpositive modulus");
#endif
        current_modulus_ = m;
    }

    constexpr ModIntBase() = default;

    template <std::integral I>
    constexpr ModIntBase(I x)
    {
        if constexpr (std::signed_integral<I>)
        {
            const auto r = x % static_cast<std::int64_t>(mod());
            value_ = static_cast<std::uint32_t>(r < 0 ? r + mod() : r);
        }
        else
            value_ = static_cast<std::uint32_t>(x % static_cast<std::uint32_t>(mod()));
    }

    static constexpr ModIntBase raw(Value v)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::uint32_t>(v) >= static_cast<std::uint32_t>(mod()))
            throw std::out_of_range("ModInt: raw value outside [0, mod())");
#endif
        ModIntBase result;
        result.value_ = static_cast<std::uint32_t>(v);
        return result;
    }

    constexpr Value val() const { return static_cast<Value>(value_); }
    constexpr std::uint32_t value() const requires(M != 0) { return value_; }

    constexpr ModIntBase &operator+=(ModIntBase rhs)
    {
        const auto sum = std::uint64_t{value_} + rhs.value_;
        const auto m = static_cast<std::uint32_t>(mod());
        value_ = static_cast<std::uint32_t>(sum < m ? sum : sum - m);
        return *this;
    }

    constexpr ModIntBase &operator-=(ModIntBase rhs)
    {
        if (value_ < rhs.value_)
            value_ = static_cast<std::uint32_t>(mod()) - (rhs.value_ - value_);
        else
            value_ -= rhs.value_;
        return *this;
    }

    constexpr ModIntBase &operator*=(ModIntBase rhs)
    {
        value_ = static_cast<std::uint32_t>(std::uint64_t{value_} * rhs.value_ % mod());
        return *this;
    }

    constexpr ModIntBase &operator/=(ModIntBase rhs) { return *this *= rhs.inv(); }
    constexpr ModIntBase operator+() const { return *this; }
    constexpr ModIntBase operator-() const { return ModIntBase{} - *this; }
    constexpr ModIntBase &operator++() { return *this += 1; }
    constexpr ModIntBase &operator--() { return *this -= 1; }
    constexpr ModIntBase operator++(int)
    {
        const auto old = *this;
        ++*this;
        return old;
    }
    constexpr ModIntBase operator--(int)
    {
        const auto old = *this;
        --*this;
        return old;
    }

    template <std::integral I>
    constexpr ModIntBase pow(I n) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (std::signed_integral<I>)
            if (n < 0)
                throw std::invalid_argument("ModInt: negative exponent");
#endif
        auto exponent = n;
        ModIntBase result = 1, base = *this;
        while (exponent != 0)
        {
            if (exponent & 1)
                result *= base;
            base *= base;
            exponent >>= 1;
        }
        return result;
    }

    constexpr ModIntBase inv() const
    {
        // a, b と元の値に掛ける係数 x, y を並行して更新する。
        std::int64_t a = mod(), b = value_, x = 0, y = 1;
        while (b != 0)
        {
            const auto q = a / b;
            const auto r = a - q * b;
            const auto next = x - q * y;
            a = b;
            b = r;
            x = y;
            y = next;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (a != 1)
            throw std::domain_error("ModInt: inverse does not exist");
#endif
        return ModIntBase(x);
    }

    friend constexpr ModIntBase operator+(ModIntBase a, ModIntBase b) { return a += b; }
    friend constexpr ModIntBase operator-(ModIntBase a, ModIntBase b) { return a -= b; }
    friend constexpr ModIntBase operator*(ModIntBase a, ModIntBase b) { return a *= b; }
    friend constexpr ModIntBase operator/(ModIntBase a, ModIntBase b) { return a /= b; }
    friend constexpr bool operator==(ModIntBase a, ModIntBase b) { return a.value_ == b.value_; }
};
} // namespace detail
#endif

#ifndef SIRKIT_MOD_INT_DEFINED
#define SIRKIT_MOD_INT_DEFINED
template <std::uint32_t M>
    requires(M > 0)
using StaticModInt = detail::ModIntBase<M, 0>;

template <int Id = -1>
using DynamicModInt = detail::ModIntBase<0, Id>;

using ModInt998244353 = StaticModInt<998244353>;
using ModInt1000000007 = StaticModInt<1000000007>;
using ModInt = DynamicModInt<>;
#endif
} // namespace sirkit
