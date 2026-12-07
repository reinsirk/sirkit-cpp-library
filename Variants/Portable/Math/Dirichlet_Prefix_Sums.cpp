// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Dirichlet_Prefix_Sums.cpp
// 参考（積xyz<=Nの分割）: https://codeforces.com/blog/entry/117635?#comment-1041002
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dirichlet_prefix_sums.md
//
// API一覧
// [DirichletPrefixSums<T>]
// DirichletPrefixSums(n): 正整数nについて、相異なるfloor(n/i)を昇順に並べた座標を準備する。O(log log(n+2))時間・O(1)領域。
// size(): 座標数。quotient(index): 0始まりの指定座標。どちらもO(1)時間。
// convolution(left,right): 座標順の2つの累積和から、Dirichlet積の累積和を返す。
// divide(product,divisor,inverse_at_one): divisorとのDirichlet積がproductとなる数列の累積和を返す。
// inverse(divisor,inverse_at_one): Dirichlet積の逆元の累積和。inverse_at_oneはdivisorの第1項の乗法逆元。
// 累積和の入出力はsize()要素。T{}は0、T{1}は1。Tに可換環の加減乗算と等値比較が必要。
// 積・商・逆元はO(n^(2/3))回のT演算・O(sqrt(n))追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DIRICHLET_PREFIX_SUMS_DEFINED
#define SIRKIT_DIRICHLET_PREFIX_SUMS_DEFINED
template <class T>
class DirichletPrefixSums
{
    using u64 = std::uint64_t;

    static constexpr bool kSignedWord = std::is_integral_v<T> && std::is_signed_v<T>;

    template <class Integer>
    using UnsignedWord = std::conditional_t<(sizeof(Integer) < sizeof(std::uint32_t)), std::uint32_t,
                                            std::make_unsigned_t<Integer>>;

    template <class Word>
    static std::vector<T> signed_values(const std::vector<Word> &source)
    {
        std::vector<T> values;
        values.reserve(source.size());
        for (const auto value : source)
        {
            values.push_back(std::bit_cast<T>(static_cast<std::make_unsigned_t<T>>(value)));
        }
        return values;
    }

    static void check_signed_unit([[maybe_unused]] T value, [[maybe_unused]] T inverse)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if ((value != T{1} && value != T{-1}) || value != inverse)
        {
            throw std::invalid_argument("DirichletPrefixSums: invalid inverse_at_one");
        }
#endif
    }

    u64 n_;
    u64 small_;
    u64 large_;

    static u64 square_root(u64 value) noexcept
    {
        u64 upper = u64{1} << ((std::bit_width(value) + 1) / 2);
        for (u64 next = (upper + value / upper) / 2; next < upper; next = (upper + value / upper) / 2)
        {
            upper = next;
        }
        return upper;
    }

    std::size_t table_size() const
    {
        if constexpr (sizeof(std::size_t) < sizeof(u64))
        {
            if (size() >= std::numeric_limits<std::size_t>::max())
            {
                throw std::length_error("DirichletPrefixSums: table size");
            }
        }
        return static_cast<std::size_t>(size());
    }

    void check_shape([[maybe_unused]] std::span<const T> values) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (values.size() != size())
        {
            throw std::invalid_argument("DirichletPrefixSums: prefix table size");
        }
#endif
    }

    static const T &prefix(std::span<const T> values, u64 one_based)
    {
        return values[static_cast<std::size_t>(one_based - 1)];
    }

    std::vector<T> coefficients(std::span<const T> values) const
    {
        std::vector<T> result(static_cast<std::size_t>(small_) + 1);
        result[1] = values[0];
        for (u64 i = 2; i <= small_; ++i)
        {
            result[i] = prefix(values, i) - prefix(values, i - 1);
        }
        return result;
    }

    class ReciprocalQuotients
    {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        std::vector<u64> inverse_;
#endif

    public:
        explicit ReciprocalQuotients([[maybe_unused]] u64 size)
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
            : inverse_(size + 1)
#endif
        {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
            for (u64 divisor = 1; divisor <= size; ++divisor)
            {
                inverse_[divisor] = std::numeric_limits<u64>::max() / divisor;
            }
#endif
        }

        [[nodiscard]] u64 divide(u64 dividend, u64 divisor) const noexcept
        {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
            // The high half rounds down at most one quotient below exact.
            const auto estimate = static_cast<u64>((static_cast<__uint128_t>(dividend) * inverse_[divisor]) >> 64);
            return estimate + (dividend - estimate * divisor >= divisor);
#else
            return dividend / divisor;
#endif
        }
    };

    struct ScalarProductSum
    {
        T sum{};

        void add(const T &a, const T &b, const T &c, const T &d)
        {
            sum += a * b + c * d;
        }

        [[nodiscard]] T finish() const
        {
            return sum;
        }
    };

    [[nodiscard]] static auto product_sum()
    {
        if constexpr (requires { typename T::DirichletProductSum; })
        {
            return typename T::DirichletProductSum{};
        }
        else
        {
            return ScalarProductSum{};
        }
    }

    [[nodiscard]] static T product_pair(const T &a, const T &b, const T &c, const T &d)
    {
        auto sum = product_sum();
        sum.add(a, b, c, d);
        return sum.finish();
    }

    static T block_row(u64 b, u64 limit, std::span<const T> left, std::span<const T> right,
                       const std::vector<T> &f, const std::vector<T> &g)
    {
        return product_pair(f[b], prefix(right, limit), g[b], prefix(left, limit)) -
               (b == limit ? f[b] * g[b] : T{});
    }

    std::vector<T> small_pairs(std::span<const T> left, std::span<const T> right,
                               const std::vector<T> &f, const std::vector<T> &g,
                               const ReciprocalQuotients &quotients) const
    {
        std::vector<T> differences(static_cast<std::size_t>(large_) + 1);
        // Contributions with ab <= floor(sqrt(n)) are already present
        // at the first large coordinate. Each row ends when z crosses b.
        T initial{};
        for (u64 b = 1; b <= large_; ++b)
        {
            const auto limit = std::min(b, n_ / b / b);
            const auto dense_limit = std::min(limit, small_ / b);
            initial += block_row(b, dense_limit, left, right, f, g);
            differences[large_ - b + 1] -= block_row(b, limit, left, right, f, g);
        }
        differences[0] = initial;
        // Scatter the remaining products in increasing order of the
        // larger factor. Each starts at z = floor(n / (ab)).
        for (u64 a = 1; a <= large_; ++a)
        {
            const auto numerator = n_ / a;
            const auto end = std::min(large_, square_root(numerator));
            if (a > end)
            {
                break;
            }
            const auto begin = small_ / a + 1;
            const auto f_a = f[a];
            const auto g_a = g[a];
            if (a >= begin)
            {
                differences[large_ - quotients.divide(numerator, a)] += f_a * g_a;
            }
            for (u64 b = std::max(begin, a + 1); b <= end; ++b)
            {
                const auto d = quotients.divide(numerator, b);
                differences[large_ - d] += product_pair(f_a, g[b], g_a, f[b]);
            }
        }
        return differences;
    }

    T large_pairs(u64 z, u64 x, u64 root, u64 first, std::span<const T> left, std::span<const T> right,
                  const std::vector<T> &f, const std::vector<T> &g,
                  const ReciprocalQuotients &quotients) const
    {
        const u64 limit = std::min(root, x / (z + 1));
        const u64 direct = std::min(limit, large_ / z);
        // Subtract the shared lower endpoints in bulk. If z<root, the
        // two prefix rectangles overlap, leaving two square corrections.
        const auto excluded = root > z
                                  ? product_pair(prefix(left, root), prefix(right, root), prefix(left, z), prefix(right, z))
                                  : product_pair(prefix(left, limit), prefix(right, z), prefix(right, limit), prefix(left, z));
        auto positive = product_sum();
        const auto accumulate = [&](u64 a, u64 high)
        {
            positive.add(f[a], prefix(right, high), g[a], prefix(left, high));
        };
        const auto top = size() + 1;
        for (u64 a = first, high = top - first * z; a <= direct; ++a, high -= z)
        {
            accumulate(a, high);
        }
        for (u64 a = std::max(first, direct + 1); a <= limit; ++a)
        {
            accumulate(a, quotients.divide(x, a));
        }
        return positive.finish() - excluded;
    }

    template <class Product>
    std::vector<T> solve(std::span<const T> divisor, T inverse_at_one, const Product &product) const
    {
        const auto count = table_size();
        check_shape(divisor);
#ifndef SKIP_RUNTIME_CHECKS
        if (!(divisor[0] * inverse_at_one == T{1}))
        {
            throw std::invalid_argument("DirichletPrefixSums: invalid inverse_at_one");
        }
#endif
        const auto divisor_coefficients = coefficients(divisor);
        const auto dense_size = static_cast<std::size_t>(small_) + 1;
        std::vector<T> answer(count), solved(dense_size), pending(dense_size);
        T previous_product{}, total{};
        for (u64 i = 1; i <= small_; ++i)
        {
            const T next_product = product(i);
            solved[i] = (next_product - previous_product - pending[i]) * inverse_at_one;
            previous_product = next_product;
            total += solved[i];
            answer[i - 1] = total;
            for (u64 j = 2; j <= small_ / i; ++j)
            {
                pending[i * j] += solved[i] * divisor_coefficients[j];
            }
        }
        const ReciprocalQuotients quotients(small_);
        const auto differences = small_pairs(divisor, answer, divisor_coefficients, solved, quotients);
        T fixed{};
        u64 root = 0;
        for (u64 offset = 0; offset < large_; ++offset)
        {
            const auto z = large_ - offset;
            const auto rank = small_ + offset + 1;
            fixed += differences[offset];
            const auto x = n_ / z;
            while (root < small_ && (root + 1) * (root + 1) <= x)
            {
                ++root;
            }
            const auto tail = large_pairs(z, x, root, 2, divisor, answer, divisor_coefficients, solved, quotients);
            // 大きい累積和で未知なのは、divisor(1)と掛かるanswer(rank)だけ。
            const auto cross = solved[1] * prefix(divisor, rank);
            answer[rank - 1] = (product(rank) - fixed - tail - cross) * inverse_at_one;
        }
        return answer;
    }

public:
    explicit DirichletPrefixSums(u64 n) : n_(n)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (n == 0)
        {
            throw std::invalid_argument("DirichletPrefixSums: positive n required");
        }
#endif
        small_ = square_root(n);
        large_ = n / (small_ + 1);
    }

    [[nodiscard]] u64 size() const noexcept
    {
        return small_ + large_;
    }

    [[nodiscard]] u64 quotient(u64 index) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (index >= size())
        {
            throw std::out_of_range("DirichletPrefixSums: quotient index");
        }
#endif
        return index < small_ ? index + 1 : n_ / (size() - index);
    }

    [[nodiscard]] std::vector<T> convolution(std::span<const T> left, std::span<const T> right) const
    {
        check_shape(left);
        check_shape(right);
        if constexpr (kSignedWord)
        {
            using Word = UnsignedWord<T>;
            const DirichletPrefixSums<Word> arithmetic(n_);
            const std::vector<Word> a(left.begin(), left.end()), b(right.begin(), right.end());
            return signed_values(arithmetic.convolution(a, b));
        }
        const auto count = table_size();
        const auto left_coefficients = coefficients(left);
        const auto right_coefficients = coefficients(right);
        std::vector<T> answer(count);
        for (u64 a = 1; a <= small_; ++a)
        {
            for (u64 b = 1; b <= small_ / a; ++b)
            {
                answer[a * b - 1] += left_coefficients[a] * right_coefficients[b];
            }
        }
        for (u64 i = 1; i < small_; ++i)
        {
            answer[i] += answer[i - 1];
        }
        const ReciprocalQuotients quotients(small_);
        const auto differences = small_pairs(left, right, left_coefficients, right_coefficients, quotients);
        T fixed{};
        u64 root = 0;
        for (u64 offset = 0; offset < large_; ++offset)
        {
            const auto z = large_ - offset;
            fixed += differences[offset];
            const auto x = n_ / z;
            while (root < small_ && (root + 1) * (root + 1) <= x)
            {
                ++root;
            }
            answer[small_ + offset] = fixed + large_pairs(z, x, root, 1, left, right, left_coefficients,
                                                          right_coefficients, quotients);
        }
        return answer;
    }

    [[nodiscard]] std::vector<T> divide(std::span<const T> product, std::span<const T> divisor, T inverse_at_one) const
    {
        check_shape(product);
        if constexpr (kSignedWord)
        {
            check_shape(divisor);
            check_signed_unit(divisor.front(), inverse_at_one);
            using Word = UnsignedWord<T>;
            const DirichletPrefixSums<Word> arithmetic(n_);
            const std::vector<Word> a(product.begin(), product.end()), b(divisor.begin(), divisor.end());
            return signed_values(arithmetic.divide(a, b, static_cast<Word>(inverse_at_one)));
        }
        else
        {
            const auto get_product_prefix = [product](u64 rank)
            {
                return prefix(product, rank);
            };
            return solve(divisor, inverse_at_one, get_product_prefix);
        }
    }

    [[nodiscard]] std::vector<T> inverse(std::span<const T> divisor, T inverse_at_one) const
    {
        if constexpr (kSignedWord)
        {
            check_shape(divisor);
            check_signed_unit(divisor.front(), inverse_at_one);
            using Word = UnsignedWord<T>;
            const DirichletPrefixSums<Word> arithmetic(n_);
            const std::vector<Word> values(divisor.begin(), divisor.end());
            return signed_values(arithmetic.inverse(values, static_cast<Word>(inverse_at_one)));
        }
        return solve(divisor, inverse_at_one, [](u64)
                     {
                         return T{1};
                     });
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
