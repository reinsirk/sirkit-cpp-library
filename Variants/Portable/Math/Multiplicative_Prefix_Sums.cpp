// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Multiplicative_Prefix_Sums.cpp
// 参考（Lucy DPと簡略化したMin_25篩）: https://atcoder.jp/contests/abc370/editorial/10906
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/multiplicative_prefix_sums.md
//
// API一覧
// [MultiplicativePrefixSums]
// MultiplicativePrefixSums(n): n>=1を固定し、sqrt(n)以下の素数を準備する。O(sqrt(n) log log(n+2))時間。
// size(), quotient(index): 相異なるfloor(n/i)の個数、昇順0始まりの座標。各O(1)時間。
// prime_prefix_sums(weight, prefix): 完全乗法的weightの素数に限った累積和。prefix(x)は1..xのweightの総和。
// prefix_sums(prime_sums, prime_power): 素数での累積和とf(p^e)を受け取り、f(1)=1の乗法的関数の累積和を返す。
// prefix_sum(prime_sums, prime_power): n以下の総和1個だけを、最小素因数の列挙で求める。
// 各コールバックとTの演算をO(1)とする。prime_prefix_sumsとprefix_sumsは各O(n^(3/4)/log(n+2))時間。
// prefix_sumは探索する素因数列の個数に比例し、最悪O(n)時間。すべてO(sqrt(n))作業領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MULTIPLICATIVE_PREFIX_SUMS_DEFINED
#define SIRKIT_MULTIPLICATIVE_PREFIX_SUMS_DEFINED
class MultiplicativePrefixSums
{
    using u32 = std::uint32_t;
    using u64 = std::uint64_t;

    u64 n_;
    u64 small_;
    u64 large_;
    std::vector<u32> primes_;

    static u64 square_root(u64 value) noexcept
    {
        u64 upper = u64{1} << ((std::bit_width(value) + 1) / 2);
        for (u64 next = (upper + value / upper) / 2; next < upper; next = (upper + value / upper) / 2)
        {
            upper = next;
        }
        return upper;
    }

    [[nodiscard]] u64 coordinate(u64 index) const noexcept
    {
        return index < small_ ? index + 1 : n_ / (size() - index);
    }

    [[nodiscard]] u64 rank(u64 value) const noexcept
    {
        return value <= small_ ? value - 1 : size() - n_ / value;
    }

    // v>=p^2を降順に処理する。v/pも必ず同じ商の座標に含まれる。
    template <class Update>
    void process(u64 p, const Update &update) const
    {
        const auto square = p * p;
        const auto end = std::min(large_, n_ / square);
        const auto large_end = std::min(end, large_ / p);
        for (u64 d = 1; d <= large_end; ++d)
        {
            const auto product = d * p;
            update(size() - d, size() - product, n_ / product);
        }
        for (u64 d = large_end + 1; d <= end; ++d)
        {
            const auto divided = n_ / (d * p);
            update(size() - d, divided - 1, divided);
        }
        for (u64 value = small_; value >= square; --value)
        {
            const auto divided = static_cast<u32>(value) / static_cast<u32>(p);
            update(value - 1, divided - 1, divided);
        }
    }

    static u64 compact_quotient(u64 dividend, u64 divisor) noexcept
    {
        // 呼び出し時は0<divisor<=dividend。被除数が32ビットなら除数も32ビットに収まる。
        if (dividend <= std::numeric_limits<u32>::max())
        {
            return static_cast<u32>(dividend) / static_cast<u32>(divisor);
        }
        return dividend / divisor;
    }

    void check_prime_table_size(std::size_t length) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (length != size())
        {
            throw std::invalid_argument("MultiplicativePrefixSums: prime prefix table size");
        }
#else
        (void)length;
#endif
    }

    template <class T>
    static void subtract_equal_correction(T *end, std::size_t count, const T &correction)
    {
        // Apply equal corrections to adjacent quotient coordinates in fixed
        // groups so simple arithmetic types can use compiler vectorization.
        constexpr std::size_t width = 16;
        for (; count >= width; count -= width)
        {
            auto *block = end - width;
            for (std::size_t offset = width; offset > 0; --offset)
            {
                block[offset - 1] -= correction;
            }
            end = block;
        }
        for (; count > 0; --count)
        {
            *--end -= correction;
        }
    }

    template <class T>
    struct CachedPrime
    {
        u64 prime;
        u64 square;
        T prefix;
        T first_power;
        T second_power;
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        u64 reciprocal;
#endif
    };

    [[nodiscard]] u64 divisor_rank(u64 value, u64 denominator) const noexcept
    {
        return denominator <= large_ ? size() - denominator : value - 1;
    }

    template <class T, class PrimePower>
    [[nodiscard]] T sum_without_one(u64 value, u64 denominator, std::size_t first,
                                    const std::vector<CachedPrime<T>> &rows, const std::vector<T> &prime_sums,
                                    const PrimePower &prime_power, const std::vector<T> &semiprime_terms,
                                    const std::vector<T> &large_terms) const
    {
        const auto below = first == 0 ? T{} : rows[first - 1].prefix;
        T answer = prime_sums[divisor_rank(value, denominator)] - below;
        if (denominator < large_terms.size())
        {
            answer += large_terms[denominator];
        }
        auto i = first;
        for (; i < rows.size(); ++i)
        {
            const auto &row = rows[i];
            const auto prime = row.prime;
            const auto divided = compact_quotient(value, prime);
            if (row.square > divided)
            {
                break;
            }
            const auto next_denominator = denominator * prime;
            answer += row.first_power * sum_without_one(divided, next_denominator, i + 1, rows, prime_sums, prime_power, semiprime_terms, large_terms) + row.second_power;
            auto current = compact_quotient(divided, prime);
            auto divisor = next_denominator * prime;
            auto power = row.second_power;
            for (unsigned exponent = 3; current >= prime; ++exponent)
            {
                const auto next_power = prime_power(prime, exponent);
                if (current < row.square)
                {
                    answer += power * (prime_sums[divisor_rank(current, divisor)] - row.prefix) + next_power;
                }
                else
                {
                    answer += power * sum_without_one(current, divisor, i + 1, rows, prime_sums, prime_power, semiprime_terms, large_terms) + next_power;
                }
                current = compact_quotient(current, prime);
                divisor *= prime;
                power = next_power;
            }
        }
        // Once p^3 exceeds value, only p^2 and p*q with q>p remain.
        // The p^2 term and the lower-prime correction are prefix sums.
        const auto start = i;
        const auto direct = large_ / denominator;
        for (; i < rows.size() && rows[i].square <= value && rows[i].prime <= direct; ++i)
        {
            const auto &row = rows[i];
            answer += row.first_power * prime_sums[size() - denominator * row.prime];
        }
        for (; i < rows.size() && rows[i].square <= value; ++i)
        {
            const auto &row = rows[i];
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
            // The rounded-down reciprocal underestimates the quotient by at most one.
            const auto estimate = static_cast<u64>((static_cast<__uint128_t>(value) * row.reciprocal) >> 64);
            const auto divided = estimate + static_cast<u64>(value - estimate * row.prime >= row.prime);
#else
            const auto divided = compact_quotient(value, row.prime);
#endif
            answer += row.first_power * prime_sums[divided - 1];
        }
        answer += semiprime_terms[i] - semiprime_terms[start];
        return answer;
    }

    template <class T>
    static void add_weight(T &target, const T &amount)
    {
        if constexpr (requires { target += amount; })
        {
            target += amount;
        }
        else
        {
            target -= T{} - amount;
        }
    }

    [[nodiscard]] u64 batched_prime_floor() const noexcept
    {
        if (small_ < 4096)
        {
            return small_;
        }
        // At most three prime factors larger than sqrt(small_) fit.
        const auto power = (3 * std::bit_width(n_)) / 10;
        return std::max(square_root(small_), (u64{1} << power) / 4);
    }

    template <class T, class Weight, class Power, class Collect>
    void calculate_large_prime_products(const std::vector<T> &sums, u64 cutoff, const Weight &weight,
                                        const Power &power, const Collect &collect) const
    {
        struct Row
        {
            u64 p;
            u64 square;
            T first;
            T second;
        };
        const auto first = std::upper_bound(primes_.begin(), primes_.end(), cutoff);
        if (first == primes_.end())
        {
            return;
        }
        std::vector<Row> rows;
        rows.reserve(static_cast<std::size_t>(primes_.end() - first));
        for (auto it = first; it != primes_.end(); ++it)
        {
            const u64 p = *it;
            const auto first_weight = weight(p);
            rows.push_back({p, p * p, first_weight, power(p, 2, first_weight, first_weight)});
        }

        // Build a suffix difference table for products of two primes in
        // the stored low prefix. Outside it, only the second prime can lie.
        const auto extent = n_ / rows.front().square;
        const auto total = size();
        std::vector<T> pairs(extent + 1), tail(extent + 1);
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto &row = rows[i];
            const auto numerator = n_ / row.p;
            const auto split = std::max(row.p, 3 * square_root(numerator));
            auto j = i + 1;
            for (; j < rows.size() && rows[j].p <= split; ++j)
            {
                const auto &other = rows[j];
                add_weight(pairs[compact_quotient(numerator, other.p)], row.first * other.first);
            }
            add_weight(pairs[compact_quotient(numerator, row.p)], row.second);
            if (j == rows.size())
            {
                continue;
            }
            const auto threshold = rows[j].p;
            const auto full = compact_quotient(numerator, small_);
            const auto lower = sums[threshold - 2];
            add_weight(pairs[full], row.first * (sums[small_ - 1] - lower));
            const auto end = compact_quotient(numerator, threshold);
            for (auto d = full + 1; d <= end; ++d)
            {
                const auto upper = compact_quotient(numerator, d);
                add_weight(tail[d], row.first * (sums[upper - 1] - lower));
            }
        }
        T suffix{};
        for (auto d = extent; d != 0; --d)
        {
            add_weight(suffix, pairs[d]);
            pairs[d] = suffix;
            add_weight(pairs[d], tail[d]);
        }

        // Every cofactor of a triple's smallest prime fits in the
        // pair table. Evaluate the shorter side of the prime index split.
        const auto triples_extent = extent / rows.front().p;
        std::vector<T> triples(triples_extent + 1);
        const auto triple_end = static_cast<std::size_t>(std::partition_point(rows.begin(), rows.end(), [this](const Row &row) {
            return row.square <= n_ / row.p;
        }) - rows.begin());
        for (std::size_t i = 0; i < triple_end; ++i)
        {
            const auto &row = rows[i];
            const auto numerator = n_ / row.p;
            const auto end = numerator / row.square;
            const auto cube = power(row.p, 3, row.first, row.second);
            auto j = static_cast<std::size_t>(std::partition_point(rows.begin(), rows.end(), [numerator](const auto &x) {
                return x.square <= numerator;
            }) - rows.begin());
            for (u64 d = 1; d <= end; ++d)
            {
                const auto v = compact_quotient(numerator, d);
                while (rows[j - 1].square > v)
                {
                    --j;
                }
                const auto pair_start = i + 1;
                const auto excluded = pair_start < j - pair_start;
                const auto lo = excluded ? 0 : pair_start;
                const auto hi = excluded ? pair_start : j;
                T selected{};
                for (auto k = lo; k < hi; ++k)
                {
                    const auto &q = rows[k];
                    const auto last = compact_quotient(v, q.p);
                    add_weight(selected, q.first * (sums[last - 1] - sums[q.p - 1]));
                    add_weight(selected, q.second);
                }
                if (excluded)
                {
                    selected = pairs[d * row.p] - selected;
                }
                const auto upper = compact_quotient(v, row.p);
                add_weight(triples[d], row.first * selected);
                add_weight(triples[d], row.second * (sums[upper - 1] - sums[row.p - 1]));
                add_weight(triples[d], cube);
            }
        }

        const auto low = sums[small_ - 1];
        // Sweep from small quotients toward large ones. The sieve can
        // subtract the contribution in place before a larger quotient uses it.
        for (auto d = extent; d != 0; --d)
        {
            auto value = pairs[d];
            if (d <= triples_extent)
            {
                add_weight(value, triples[d]);
            }
            const auto max_p = large_ / d;
            for (const auto &row : rows)
            {
                if (row.p > max_p)
                {
                    break;
                }
                add_weight(value, row.first * (sums[total - d * row.p] - low));
            }
            collect(d, value);
        }
    }

public:
    explicit MultiplicativePrefixSums(u64 n) : n_(n)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (n == 0)
        {
            throw std::invalid_argument("MultiplicativePrefixSums: positive n required");
        }
#endif
        small_ = square_root(n);
        large_ = n / (small_ + 1);
        if constexpr (sizeof(std::size_t) < sizeof(u64))
        {
            if (size() >= std::numeric_limits<std::size_t>::max())
            {
                throw std::length_error("MultiplicativePrefixSums: table size");
            }
        }
        std::vector<bool> composite(static_cast<std::size_t>(small_) + 1);
        for (u64 p = 2; p <= small_; ++p)
        {
            if (composite[p])
            {
                continue;
            }
            primes_.push_back(static_cast<u32>(p));
            for (u64 multiple = p * p; multiple <= small_; multiple += p)
            {
                composite[multiple] = true;
            }
        }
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
            throw std::out_of_range("MultiplicativePrefixSums: quotient index");
        }
#endif
        return coordinate(index);
    }

    template <class Weight, class Prefix>
    [[nodiscard]] auto prime_prefix_sums(const Weight &weight, const Prefix &prefix) const
    {
        using T = std::remove_cvref_t<decltype(prefix(u64{1}))>;
        const auto total = size();
        std::vector<T> values(static_cast<std::size_t>(total));
        for (u64 index = 0; index < total; ++index)
        {
            values[index] = prefix(coordinate(index)) - T{1};
        }
        const auto cutoff = batched_prime_floor();
        for (const u64 prime : primes_)
        {
            if (prime > cutoff)
            {
                break;
            }
            const auto lower_primes = values[prime - 2];
            const auto prime_weight = weight(prime);
            const auto end = std::min(large_, compact_quotient(n_, prime * prime));
            const auto direct = std::min(end, large_ / prime);
            for (u64 d = 1, source = prime; d <= direct; ++d, source += prime)
            {
                values[total - d] -= prime_weight * (values[total - source] - lower_primes);
            }

            const auto numerator = compact_quotient(n_, prime);
            const auto split = std::min(end, 2 * square_root(numerator));
            auto d = direct + 1;
            for (; d <= split; ++d)
            {
                const auto source = compact_quotient(numerator, d);
                values[total - d] -= prime_weight * (values[source - 1] - lower_primes);
            }
            while (d <= end)
            {
                const auto source = compact_quotient(numerator, d);
                const auto last = std::min(end, compact_quotient(numerator, source)); // 同じ商になる範囲の右端。
                const auto correction = prime_weight * (values[source - 1] - lower_primes);
                subtract_equal_correction(values.data() + (total - d + 1), static_cast<std::size_t>(last - d + 1), correction);
                d = last + 1;
            }

            auto remaining = small_;
            for (u64 source = small_ / prime; source >= prime; --source)
            {
                const auto first = source * prime;
                const auto correction = prime_weight * (values[source - 1] - lower_primes);
                subtract_equal_correction(values.data() + remaining, static_cast<std::size_t>(remaining - first + 1), correction);
                remaining = first - 1;
            }
        }
        calculate_large_prime_products(values, cutoff, weight,
                                       [](u64, unsigned, const T &first, const T &previous)
                                       { return first * previous; },
                                       [&](u64 denominator, const T &amount)
                                       { values[total - denominator] -= amount; });
        return values;
    }

    template <class T, class PrimePower>
    [[nodiscard]] T prefix_sum(const std::vector<T> &prime_sums, const PrimePower &prime_power) const
    {
        check_prime_table_size(prime_sums.size());
        const auto cutoff = batched_prime_floor();
        const auto first_large = std::upper_bound(primes_.begin(), primes_.end(), cutoff);
        std::vector<T> large_terms;
        if (first_large != primes_.end())
        {
            const u64 first = *first_large;
            large_terms.resize(n_ / (first * first) + 1);
            calculate_large_prime_products(prime_sums, cutoff,
                                           [&](u64 prime) { return prime_power(prime, 1); },
                                           [&](u64 prime, unsigned exponent, const T &, const T &)
                                           { return prime_power(prime, exponent); },
                                           [&](u64 denominator, const T &amount)
                                           { large_terms[denominator] = amount; });
        }
        std::vector<CachedPrime<T>> rows;
        const auto small_count = static_cast<std::size_t>(first_large - primes_.begin());
        rows.reserve(small_count);
        std::vector<T> semiprime_terms(small_count + 1);
        for (auto it = primes_.begin(); it != first_large; ++it)
        {
            const u64 prime = *it;
            const auto prefix = prime_sums[prime - 1];
            const auto first = prime_power(prime, 1);
            const auto second = prime_power(prime, 2);
            semiprime_terms[rows.size() + 1] = semiprime_terms[rows.size()] + (second - first * prefix);
            rows.push_back({prime, prime * prime, prefix, first, second
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
                            , std::numeric_limits<u64>::max() / prime
#endif
            });
        }
        return T{1} + sum_without_one(n_, 1, 0, rows, prime_sums, prime_power, semiprime_terms, large_terms);
    }

    template <class T, class PrimePower>
    [[nodiscard]] std::vector<T> prefix_sums(std::vector<T> prime_sums, const PrimePower &prime_power) const
    {
        check_prime_table_size(prime_sums.size());
        for (auto it = primes_.rbegin(); it != primes_.rend(); ++it)
        {
            const u64 prime = *it;
            const auto prime_square = prime * prime;
            const auto lower_primes = prime_sums[prime - 1];
            std::array<T, 64> powers{};
            for (u64 left = n_, exponent = 1; left >= prime; left /= prime, ++exponent)
            {
                powers[exponent] = prime_power(prime, static_cast<unsigned>(exponent));
            }
            process(prime, [&](u64 target, u64 divided_rank, u64 divided)
                    {
                        // 最小素因数がprimeの合成数を、primeの指数で分けて戻す。
                        T value = powers[1] * (prime_sums[divided_rank] - lower_primes) + powers[2];
                        for (unsigned e = 2; divided >= prime_square; ++e)
                        {
                            divided /= prime;
                            value += powers[e] * (prime_sums[rank(divided)] - lower_primes) + powers[e + 1];
                        }
                        prime_sums[target] += value;
                    });
        }
        for (auto &value : prime_sums)
        {
            value += T{1};
        }
        return prime_sums;
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
