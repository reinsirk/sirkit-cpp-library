#define SKIP_RUNTIME_CHECKS
// Verify: https://judge.yosupo.jp/problem/discrete_logarithm_fixed_mod
// Submission: https://judge.yosupo.jp/submission/421775

// Library: Math/Prime_Discrete_Logarithm.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（小さい素数の対数の関係式）: L. Adleman, FOCS 1979, §II, https://doi.org/10.1109/SFCS.1979.2
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/prime_discrete_logarithm.md
//
// API一覧
// [PrimeDiscreteLogarithm]
// PrimeDiscreteLogarithm(prime, generator, expected_queries=1): uint32_tの素数とその原始根を固定する。
// log(value): generator^x=value mod prime となる0<=x<prime-1を返す。1<=value<prime。
// 通常はB個の累乗を前計算。期待O(B+sqrt(prime))時間で構築、1問あたり期待O(prime/B+1)時間、O(B)領域。
// prime>=2^22かつexpected_queries>=256では小さい剰余の対数を前計算し、1問O(log(prime))時間。
// この経路の構築は期待O(prime)時間、領域は構築中・構築後ともO(sqrt(prime))。
// 2^22<=prime<=2^30かつexpected_queries>=200000では分数と奇数の表を追加して照会O(1)。
// 奇数の表をM要素とし、追加の構築時間・領域はO(M)（法によらない分数表の構築は初回のみ）。
// log_batch(values): uint32_tの列を離散対数で上書きする。要素ごとの計算量と制約はlogと同じ。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <span>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define SIRKIT_PRIME_DISCRETE_LOG_SIMD
#endif

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#if !defined(SKIP_RUNTIME_CHECKS) && !defined(SIRKIT_PRIMALITY32_DEFINED)
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline bool is_prime_u32(std::uint32_t n) noexcept;
}
#endif

#ifndef SIRKIT_PRIME_DISCRETE_LOGARITHM_DEFINED
#define SIRKIT_PRIME_DISCRETE_LOGARITHM_DEFINED
class PrimeDiscreteLogarithm
{
    using u32 = std::uint32_t;
    using u64 = std::uint64_t;

    struct Multiplier
    {
        u32 value;
        u32 reciprocal;
    };

    u32 prime_;
    u32 steps_ = 0;
    Multiplier jump_{};
    int hash_shift_ = 0;
    std::vector<u64> sparse_;
    std::vector<u64> present_;
    std::vector<u32> ranks_;
    std::vector<u32> exponents_;
    std::vector<u32> odd_exponents_;
    std::array<u32,32> powers_of_two_{};
    u64 reciprocal_ = 0;

    u32 multiply(u32 left, u32 right) const noexcept
    {
        return static_cast<u32>(static_cast<u64>(left) * right % prime_);
    }

    Multiplier multiplier(u32 value) const noexcept
    {
        return {value, static_cast<u32>((static_cast<u64>(value) << 32) / prime_)};
    }

    // 固定乗数に対するShoup乗算。商の近似は真値より高々1小さい。
    u32 multiply(u32 left, Multiplier right) const noexcept
    {
        const u64 quotient = (static_cast<u64>(left) * right.reciprocal) >> 32;
        const u64 residue = static_cast<u64>(left) * right.value - quotient * prime_;
        return static_cast<u32>(residue >= prime_ ? residue - prime_ : residue);
    }

    u32 power(u32 base, u32 exponent) const noexcept
    {
        u32 result = 1;
        for (; exponent != 0; exponent >>= 1)
        {
            if ((exponent & 1u) != 0)
            {
                result = multiply(result, base);
            }
            base = multiply(base, base);
        }
        return result;
    }

#ifndef SKIP_RUNTIME_CHECKS
    bool is_generator(u32 base) const noexcept
    {
        const u32 order = prime_ - 1;
        u32 rest = order;
        for (u32 divisor = 2; static_cast<u64>(divisor) * divisor <= rest; ++divisor)
        {
            if (rest % divisor != 0)
            {
                continue;
            }
            if (power(base, order / divisor) == 1)
            {
                return false;
            }
            do
            {
                rest /= divisor;
            } while (rest % divisor == 0);
        }
        return rest == 1 || power(base, order / rest) != 1;
    }
#endif

    std::size_t hash(u32 key) const noexcept
    {
        constexpr u64 kHashMultiplier = 0x9e3779b97f4a7c15ULL;
        return static_cast<std::size_t>((kHashMultiplier * key) >> hash_shift_);
    }

    void build_sparse(Multiplier generator, std::size_t capacity)
    {
        sparse_.resize(capacity);
        const auto mask = capacity - 1;
        hash_shift_ = 64 - static_cast<int>(std::bit_width(mask));
        u32 residue = 1;
        for (u32 exponent = 0; exponent < steps_; ++exponent)
        {
            auto position = hash(residue);
            while (sparse_[position] != 0)
            {
                position = (position + 1) & mask;
            }
            sparse_[position] = (static_cast<u64>(residue) << 32) | exponent;
            residue = multiply(residue, generator);
        }
    }

    u32 rank(u32 value, u64 word) const noexcept
    {
        const u64 mask = (u64{1} << (value & 63u)) - 1;
        return ranks_[value >> 6] + static_cast<u32>(std::popcount(word & mask));
    }

    void build_dense(Multiplier generator, std::size_t word_count)
    {
        present_.resize(word_count);
        ranks_.resize(word_count);
        exponents_.resize(steps_);
        u32 residue = 1;
        for (u32 exponent = 0; exponent < steps_; ++exponent)
        {
            present_[residue >> 6] |= u64{1} << (residue & 63u);
            residue = multiply(residue, generator);
        }
        u32 offset = 0;
        for (std::size_t index = 0; index < word_count; ++index)
        {
            ranks_[index] = offset;
            offset += static_cast<u32>(std::popcount(present_[index]));
        }
        residue = 1;
        for (u32 exponent = 0; exponent < steps_; ++exponent)
        {
            exponents_[rank(residue, present_[residue >> 6])] = exponent;
            residue = multiply(residue, generator);
        }
    }

    u32 lookup(u32 value) const noexcept
    {
        if (!present_.empty())
        {
            const auto word = present_[value >> 6];
            if (((word >> (value & 63u)) & 1u) != 0)
            {
                return exponents_[rank(value, word)];
            }
            return steps_;
        }
        const auto mask = sparse_.size() - 1;
        auto position = hash(value);
        for (auto slot = sparse_[position]; slot != 0; slot = sparse_[position])
        {
            if (slot >> 32 == value)
            {
                return static_cast<u32>(slot);
            }
            position = (position + 1) & mask;
        }
        return steps_;
    }

    struct Reduced
    {
        u32 numerator;
        int denominator;
    };

    // 入力値に掛かる係数を追跡する。停止時は余りも係数の絶対値も bound 以下。
    [[nodiscard]] Reduced reduce(u32 value, u32 bound) const noexcept
    {
        u32 larger = prime_;
        int previous = 0, coefficient = 1;
        while (value > bound)
        {
            const auto quotient = larger / value;
            const auto remainder = larger - quotient * value;
            const auto next = previous - static_cast<int>(quotient) * coefficient;
            larger = value;
            value = remainder;
            previous = coefficient;
            coefficient = next;
        }
        return {value, coefficient};
    }

    [[nodiscard]] u32 normalize(std::int64_t exponent) const noexcept
    {
        const auto order = static_cast<std::int64_t>(prime_ - 1);
        if (exponent < 0)
        {
            exponent += order;
        }
        if (exponent >= order)
        {
            exponent -= order;
        }
        return static_cast<u32>(exponent);
    }

    [[nodiscard]] u32 log_fraction(u32 log_numerator, u32 log_denominator, bool negative) const noexcept
    {
        return normalize(static_cast<std::int64_t>(log_numerator) - log_denominator
                         + (negative ? (prime_ - 1) / 2 : 0));
    }

    [[nodiscard]] u32 search(u32 value) const noexcept
    {
        for (u32 offset = 0;; offset += steps_)
        {
            const auto exponent = lookup(value);
            if (exponent != steps_)
            {
                return offset + exponent;
            }
            value = multiply(value, jump_);
        }
    }

    static constexpr std::array<u32, 21> seed_primes_ = {
        2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73,
    };
    using SeedEquation = std::array<u32, seed_primes_.size() + 1>;

    // 行の係数を mod (p-1) で扱い、逆元を持つ係数だけをピボットにする。
    [[nodiscard]] u32 inverse_exponent(u32 coefficient) const noexcept
    {
        u32 a = prime_ - 1, b = coefficient;
        std::int64_t left = 0, right = 1;
        while (b != 0)
        {
            const auto q = a / b;
            const auto r = a % b;
            const auto next = left - q * right;
            a = b;
            b = r;
            left = right;
            right = next;
        }
        return a == 1 ? normalize(left) : 0;
    }

    template <class Fallback>
    void build_seeds(u32 bound, Multiplier walker, u32 shift, Fallback &&fallback)
    {
        constexpr std::size_t count = seed_primes_.size();
        const auto order = prime_ - 1;
        std::vector<unsigned char> factors(static_cast<std::size_t>(bound) + 1);
        factors[1] = static_cast<unsigned char>(count + 1);
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto prime = seed_primes_[i];
            for (u32 k = 1; k <= bound / prime; ++k)
            {
                if (factors[k] != 0)
                {
                    factors[k * prime] = static_cast<unsigned char>(i + 1);
                }
            }
        }
        std::array<SeedEquation, count> basis;
        std::array<std::size_t, count> pivots;
        std::array<bool, count> resolved{};
        std::size_t size = 0;
        u32 value = 1, exponent = 0;
        // a ≡ g^exponent * b。両辺が表の素数だけで因数分解できるときに式を1本作る。
        for (u32 attempt = 0; attempt < 4096 && size != count; ++attempt)
        {
            value = multiply(value, walker);
            exponent = normalize(static_cast<std::int64_t>(exponent) + shift);
            auto [a, b] = reduce(value, bound);
            auto abs_b = static_cast<u32>(b < 0 ? -b : b);
            if (factors[a] == 0 || factors[abs_b] == 0)
            {
                continue;
            }
            SeedEquation row{};
            row.back() = normalize(static_cast<std::int64_t>(exponent) + (b < 0 ? order / 2 : 0));
            while (a > 1)
            {
                const auto index = factors[a] - 1;
                ++row[index];
                a /= seed_primes_[index];
            }
            while (abs_b > 1)
            {
                const auto index = factors[abs_b] - 1;
                row[index] = normalize(static_cast<std::int64_t>(row[index]) - 1);
                abs_b /= seed_primes_[index];
            }
            for (std::size_t j = 0; j < size; ++j)
            {
                if (const auto multiplier = row[pivots[j]]; multiplier != 0)
                {
                    for (std::size_t k = 0; k <= count; ++k)
                    {
                        row[k] = normalize(static_cast<std::int64_t>(row[k])
                                           - static_cast<std::int64_t>(u64{multiplier} * basis[j][k] % order));
                    }
                }
            }
            for (std::size_t i = 0; i < count; ++i)
            {
                if (const auto inverse = inverse_exponent(row[i]); inverse != 0)
                {
                    for (auto &coefficient : row)
                    {
                        coefficient = static_cast<u32>(u64{coefficient} * inverse % order);
                    }
                    resolved[i] = true;
                    pivots[size] = i;
                    basis[size++] = row;
                    break;
                }
            }
        }
        // 非ピボット列を先に解いてから、係数が確定した式を逆順に解く。
        std::array<u32, count> logs{};
        for (std::size_t i = 0; i < count; ++i)
        {
            if (!resolved[i])
            {
                logs[i] = fallback(seed_primes_[i]);
            }
        }
        while (size != 0)
        {
            const auto &row = basis[--size];
            const auto pivot = pivots[size];
            auto log = row.back();
            for (std::size_t j = 0; j < count; ++j)
            {
                if (j != pivot && row[j] != 0)
                {
                    log = normalize(static_cast<std::int64_t>(log)
                                    - static_cast<std::int64_t>(u64{row[j]} * logs[j] % order));
                }
            }
            logs[pivot] = log;
        }
        for (std::size_t i = 0; i < count; ++i)
        {
            exponents_[seed_primes_[i]] = logs[i];
        }
    }

    // 小さい素数を順に解き、それまでの素因数だけで表せる値の対数を埋める。
    void build_reduced(u32 generator, u32 bound)
    {
        constexpr u32 unknown = UINT32_MAX;
        exponents_.assign(static_cast<std::size_t>(bound) + 1, unknown);
        exponents_[1] = 0;
        std::vector<bool> composite(static_cast<std::size_t>(bound) + 1);
        const auto generator_multiplier = multiplier(generator);

        constexpr u32 shift = 24641;
        const auto walker = multiplier(power(generator, shift));
        const auto fallback = [&](u32 value)
        {
            if (sparse_.empty())
            {
                steps_ = bound * 2;
                jump_ = multiplier(power(generator, (prime_ - 1) - steps_));
                build_sparse(generator_multiplier, std::bit_ceil(std::size_t{2} * steps_));
            }
            return search(value);
        };
        if (prime_ >= (1u << 26))
        {
            build_seeds(bound, walker, shift, fallback);
        }
        for (u32 prime = 2; prime <= bound; ++prime)
        {
            if (composite[prime])
            {
                continue;
            }
            if (prime == generator)
            {
                exponents_[prime] = 1;
            }

            // q * prime * k ≡ -remainder。右辺と q, k が分かる場合は素数の対数が求まる。
            const auto first = (bound + prime - 1) / prime;
            for (u32 k = first; k <= first + 4 && exponents_[prime] == unknown; ++k)
            {
                const auto product = prime * k;
                const auto quotient = static_cast<u32>((static_cast<u64>(prime_) + product / 2) / product);
                const auto remainder = static_cast<std::int64_t>(prime_) - static_cast<std::int64_t>(product) * quotient;
                const auto absolute = static_cast<u32>(remainder < 0 ? -remainder : remainder);
                if (quotient <= bound && absolute <= bound
                    && exponents_[k] != unknown && exponents_[quotient] != unknown && exponents_[absolute] != unknown)
                {
                    const auto base = log_fraction(exponents_[absolute], exponents_[quotient], remainder > 0);
                    exponents_[prime] = log_fraction(base, exponents_[k], false);
                }
            }

            u32 cursor = prime, offset = 0;
            for (unsigned attempt = 0; attempt < 96 && exponents_[prime] == unknown; ++attempt)
            {
                cursor = multiply(cursor, walker);
                offset = normalize(static_cast<std::int64_t>(offset) + shift);
                const auto [a, b] = reduce(cursor, bound);
                const auto absolute = static_cast<u32>(b < 0 ? -b : b);
                if (exponents_[a] != unknown && exponents_[absolute] != unknown)
                {
                    const auto known = log_fraction(exponents_[a], exponents_[absolute], b < 0);
                    exponents_[prime] = log_fraction(known, offset, false);
                }
            }
            if (exponents_[prime] == unknown)
            {
                // 試行回数を制限し、見つからなければ BSGS で必ず求める。
                exponents_[prime] = fallback(prime);
            }
            for (u32 factor = 2; factor <= bound / prime; ++factor)
            {
                composite[factor * prime] = true;
                if (exponents_[factor] != unknown)
                {
                    exponents_[factor * prime] = normalize(static_cast<std::int64_t>(exponents_[factor])
                                                           + exponents_[prime]);
                }
            }
        }
        std::vector<u64>{}.swap(sparse_);
    }

    static constexpr u32 bucket_count = 1u << 18;
    static constexpr u32 denominator_limit = 512;
    static constexpr unsigned reciprocal_shift = 40;
    static constexpr u32 fraction_error_denominator = 512;
    // バケット番号のずれには、丸めと逆数の切り下げの両方を見込む。
    static constexpr u32 bucket_margin = fraction_error_denominator / 2 + 1;

    // Farey列でバケット中心を挟む二つの分数のうち、残差の上界が小さい方を採る。
    struct FractionBuckets
    {
        std::vector<u32> entries;
        u32 error = 0;

        FractionBuckets() : entries(bucket_count / 2 + 1)
        {
            u32 a = 0, b = 1, c = 1, d = denominator_limit;
            for (u32 i = 0; i < entries.size(); ++i)
            {
                while (c * bucket_count < i * d)
                {
                    const auto k = (denominator_limit + b) / d;
                    const auto next_c = k * c - a, next_d = k * d - b;
                    a = c;
                    b = d;
                    c = next_c;
                    d = next_d;
                }
                const auto left = fraction_error_denominator * (i * b - a * bucket_count) + bucket_margin * b;
                const auto right = fraction_error_denominator * (c * bucket_count - i * d) + bucket_margin * d;
                entries[i] = left <= right ? (a << 16) | b : (c << 16) | d;
                error = std::max(error, std::min(left, right));
            }
        }
    };

    [[nodiscard]] static const FractionBuckets &fractions()
    {
        static const FractionBuckets table;
        return table;
    }

    [[nodiscard]] u32 reduced_log(u32 value) const noexcept
    {
        const auto [a, b] = reduce(value, static_cast<u32>(exponents_.size() - 1));
        const auto absolute = static_cast<u32>(b < 0 ? -b : b);
        return log_fraction(exponents_[a], exponents_[absolute], b < 0);
    }

    void build_fraction_logs(u32 bound)
    {
        const auto &geometry = fractions();
        const auto scale = u64{fraction_error_denominator} * bucket_count;
        const auto limit = static_cast<u32>((u64{geometry.error} * prime_ + scale - 1) / scale);
        odd_exponents_.resize((limit + 1) / 2);
        for (unsigned i = 1; i < powers_of_two_.size(); ++i)
        {
            powers_of_two_[i] = normalize(static_cast<std::int64_t>(powers_of_two_[i - 1]) + exponents_[2]);
        }
        for (u32 i = 1; i <= std::min(bound, limit); i += 2)
        {
            odd_exponents_[i >> 1] = exponents_[i];
        }
#ifdef SIRKIT_PRIME_DISCRETE_LOG_SIMD
        const bool use_avx2 = __builtin_cpu_supports("avx2");
#endif
        // 最も近い偶数qを選ぶと、奇数iに対して r=q*i-p も奇数で |r|<i。
        for (u32 i = (bound + 1) | 1u; i <= limit;)
        {
            const auto quotient = 2u * static_cast<u32>((u64{prime_} + i) / (2u * i));
            auto residue = static_cast<std::int64_t>(quotient) * i - prime_;
            const auto end = std::min(limit, prime_ / (quotient - 1));
            const auto subtract = reduced_log(quotient);
#ifdef SIRKIT_PRIME_DISCRETE_LOG_SIMD
            if (use_avx2 && i + 14 <= end)
            {
                const auto consumed = extend_eight(i, end, residue, quotient, subtract) - i;
                residue += static_cast<std::int64_t>(consumed) * quotient;
                i += consumed;
            }
#endif
            for (; i <= end; i += 2, residue += 2u * quotient)
            {
                const auto absolute = static_cast<u32>(residue < 0 ? -residue : residue);
                odd_exponents_[i >> 1] = log_fraction(odd_exponents_[absolute >> 1], subtract, residue < 0);
            }
        }
        reciprocal_ = (u64{bucket_count} << reciprocal_shift) / prime_;
    }

    [[nodiscard]] u32 fraction_log(u32 value) const noexcept
    {
        const bool negative = value > prime_ / 2;
        const auto x = negative ? prime_ - value : value;
        const auto index = (x * reciprocal_ + (u64{1} << (reciprocal_shift - 1))) >> reciprocal_shift;
        const auto code = fractions().entries[index];
        const auto denominator = code & 65535;
        const auto residue = std::bit_cast<std::int32_t>(x * denominator - prime_ * (code >> 16));
        const auto absolute = static_cast<u32>(residue < 0 ? -residue : residue);
        const auto twos = std::countr_zero(absolute);
        const auto log_odd = odd_exponents_[absolute >> (twos + 1)];
        const auto numerator_log = normalize(static_cast<std::int64_t>(log_odd) + powers_of_two_[twos]);
        return log_fraction(numerator_log, exponents_[denominator], negative != (residue < 0));
    }

#ifdef SIRKIT_PRIME_DISCRETE_LOG_SIMD
    [[gnu::target("avx2")]] static __m256i mod_once(__m256i value, __m256i modulus)
    {
        return _mm256_min_epu32(value, _mm256_sub_epi32(value, modulus));
    }

    [[gnu::target("avx2")]] void fraction_batch(std::span<u32> values) const
    {
        const auto prime = _mm256_set1_epi32(prime_);
        const auto order = _mm256_set1_epi32(prime_ - 1);
        const auto half = _mm256_set1_epi32(prime_ / 2);
        const auto scale = _mm256_set1_pd(static_cast<double>(bucket_count) / prime_);
        const auto mask = _mm256_set1_epi32(65535);
        const auto one = _mm256_set1_epi32(1);
        const auto exponent_bias = _mm256_set1_epi32(127);
        const auto *descriptors = reinterpret_cast<const int *>(fractions().entries.data());
        const auto *odd = reinterpret_cast<const int *>(odd_exponents_.data());
        const auto *exponents = reinterpret_cast<const int *>(exponents_.data());
        const auto *powers = reinterpret_cast<const int *>(powers_of_two_.data());
        const auto finish = values.size() - values.size() % 8;
        std::size_t i = 0;
        for (; i < finish; i += 8)
        {
            const auto encoded = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(values.data() + i));
            const auto reflected = _mm256_sub_epi32(prime, encoded);
            const auto x = _mm256_min_epu32(encoded, reflected);
            const auto first = _mm256_mul_pd(_mm256_cvtepi32_pd(_mm256_castsi256_si128(x)), scale);
            const auto last = _mm256_mul_pd(_mm256_cvtepi32_pd(_mm256_extracti128_si256(x, 1)), scale);
            constexpr auto rounding = _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC;
            const auto first_index = _mm256_cvttpd_epi32(_mm256_round_pd(first, rounding));
            const auto last_index = _mm256_cvttpd_epi32(_mm256_round_pd(last, rounding));
            const auto index = _mm256_set_m128i(last_index, first_index);
            const auto code = _mm256_i32gather_epi32(descriptors, index, 4);
            const auto denominator = _mm256_and_si256(code, mask);
            const auto residual = _mm256_sub_epi32(_mm256_mullo_epi32(x, denominator),
                                                   _mm256_mullo_epi32(prime, _mm256_srli_epi32(code, 16)));
            const auto magnitude = _mm256_abs_epi32(residual);
            // 最下位の1だけをfloatへ変換し、指数部からそのビット位置を得る。
            const auto low_bit = _mm256_and_si256(magnitude, _mm256_sub_epi32(_mm256_setzero_si256(), magnitude));
            const auto twos = _mm256_sub_epi32(_mm256_srli_epi32(_mm256_castps_si256(_mm256_cvtepi32_ps(low_bit)), 23),
                                               exponent_bias);
            const auto odd_index = _mm256_srlv_epi32(magnitude, _mm256_add_epi32(twos, one));
            auto result = _mm256_add_epi32(_mm256_i32gather_epi32(odd, odd_index, 4),
                                           _mm256_i32gather_epi32(powers, twos, 4));
            const auto sign = _mm256_xor_si256(_mm256_srai_epi32(residual, 31), _mm256_cmpgt_epi32(encoded, half));
            result = _mm256_add_epi32(result, _mm256_and_si256(sign, half));
            result = _mm256_add_epi32(result, _mm256_sub_epi32(order, _mm256_i32gather_epi32(exponents, denominator, 4)));
            result = mod_once(mod_once(mod_once(result, order), order), order);
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(values.data() + i), result);
        }
        for (; i < values.size(); ++i)
        {
            values[i] = fraction_log(values[i]);
        }
    }

    [[gnu::target("avx2")]] u32 extend_eight(u32 i, u32 end, std::int64_t residue, u32 quotient, u32 subtract)
    {
        const auto order = _mm256_set1_epi32(prime_ - 1);
        const auto half = _mm256_set1_epi32(prime_ / 2);
        const auto bias = _mm256_set1_epi32(prime_ - 1 - subtract);
        const auto deltas = _mm256_mullo_epi32(_mm256_setr_epi32(0, 2, 4, 6, 8, 10, 12, 14), _mm256_set1_epi32(quotient));
        auto *data = reinterpret_cast<int *>(odd_exponents_.data());
        // 最初の残差は -i より大きい。終端の残差も i 未満なら、8個とも処理済みの位置だけを参照する。
        for (; i + 14 <= end && residue + 14 * static_cast<std::int64_t>(quotient) < i;
             i += 16, residue += 16u * quotient)
        {
            const auto residuals = _mm256_add_epi32(_mm256_set1_epi32(static_cast<int>(residue)), deltas);
            const auto indices = _mm256_srli_epi32(_mm256_abs_epi32(residuals), 1);
            const auto sign = _mm256_srai_epi32(residuals, 31);
            auto logs = _mm256_add_epi32(_mm256_i32gather_epi32(data, indices, 4), bias);
            logs = _mm256_add_epi32(logs, _mm256_and_si256(sign, half));
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(data + (i >> 1)), mod_once(mod_once(logs, order), order));
        }
        return i;
    }
#endif

    [[nodiscard]] u32 find_log(u32 value) const noexcept
    {
        if (reciprocal_ != 0)
        {
            return fraction_log(value);
        }
        if (present_.empty() && !exponents_.empty())
        {
            return reduced_log(value);
        }
        return search(value);
    }

public:
    PrimeDiscreteLogarithm(u32 prime, u32 generator, u64 expected_queries = 1) : prime_(prime)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (generator == 0 || generator >= prime || !detail::is_prime_u32(prime))
        {
            throw std::invalid_argument("PrimeDiscreteLogarithm: prime or generator");
        }
        if (!is_generator(generator))
        {
            throw std::invalid_argument("PrimeDiscreteLogarithm: primitive root required");
        }
#endif
        if (prime >= (1u << 22) && expected_queries >= 256)
        {
            const auto bound = static_cast<u32>(std::sqrt(static_cast<double>(prime)));
            build_reduced(generator, bound);
            if (prime <= (1u << 30) && expected_queries >= 200000)
            {
                build_fraction_logs(bound);
            }
            return;
        }
        const auto order = static_cast<u64>(prime - 1);
        const auto effort = std::clamp(expected_queries, u64{1}, order);
        steps_ = static_cast<u32>(std::min(order, static_cast<u64>(std::sqrt(static_cast<double>(order * effort)))));
        jump_ = multiplier(power(generator, static_cast<u32>(order) - steps_));
        const auto generator_multiplier = multiplier(generator);
        const auto capacity = std::bit_ceil(2 * static_cast<u64>(steps_));
        const auto words = (static_cast<u64>(prime) + 63) / 64;
        // 保持バイト数が小さくなる方を選ぶ。疎な表の負荷率は最大1/2。
        if (words * (sizeof(u64) + sizeof(u32)) + steps_ * sizeof(u32) < capacity * sizeof(u64))
        {
            build_dense(generator_multiplier, static_cast<std::size_t>(words));
        }
        else
        {
            build_sparse(generator_multiplier, static_cast<std::size_t>(capacity));
        }
    }

    void log_batch(std::span<u32> values) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (std::ranges::any_of(values, [&](u32 value) { return value == 0 || value >= prime_; }))
        {
            throw std::out_of_range("PrimeDiscreteLogarithm: nonzero residue required");
        }
#endif
#ifdef SIRKIT_PRIME_DISCRETE_LOG_SIMD
        if (reciprocal_ != 0 && __builtin_cpu_supports("avx2"))
        {
            fraction_batch(values);
            return;
        }
#endif
        for (auto &value : values)
        {
            value = find_log(value);
        }
    }

    [[nodiscard]] u32 log(u32 value) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (value == 0 || value >= prime_)
        {
            throw std::out_of_range("PrimeDiscreteLogarithm: nonzero residue required");
        }
#endif
        return find_log(value);
    }
};
#endif
#if !defined(SKIP_RUNTIME_CHECKS) && !defined(SIRKIT_PRIMALITY32_DEFINED)
#define SIRKIT_PRIMALITY32_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
// uint32_t全域の素数判定。Miller-Rabinの底2,7,61を使う。
inline bool is_prime_u32(std::uint32_t n) noexcept
{
    // 競技プログラミングでよく使う素数は、累乗計算を省く。
    switch (n)
    {
    case 167772161u:
    case 469762049u:
    case 754974721u:
    case 998244353u:
    case 1000000007u:
    case 1000000009u:
    case 1004535809u:
    case 1224736769u:
    case 2013265921u:
    case 61u: // Miller–Rabinの底のため先に処理する。
        return true;
    default:
        break;
    }
    if (n < 2)
        return false;
    if (n % 2u == 0) return n == 2u;
    if (n % 3u == 0) return n == 3u;
    if (n % 5u == 0) return n == 5u;
    if (n % 7u == 0) return n == 7u;
    if (n % 11u == 0) return n == 11u;
    std::uint32_t odd = n - 1;
    unsigned shifts = 0;
    while ((odd & 1u) == 0)
    {
        odd >>= 1;
        ++shifts;
    }
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    // R=2^64。両引数がn以下なら積はR未満で、還元結果はn以下。
    // nも0の表現として保持でき、1や-1の判定に影響しない。
    using u64 = std::uint64_t;
    using u128 = __uint128_t; // GCC/Clangの128ビット整数拡張。
    u64 inverse = n;
    for (int i = 0; i < 5; ++i) inverse *= 2u - u64(n) * inverse;
    const u64 negative_inverse = u64{0} - inverse;
    const auto multiply = [n, negative_inverse](u64 a, u64 b) {
        const u128 product = static_cast<u128>(a) * b;
        const u128 correction = static_cast<u128>(static_cast<u64>(product) * negative_inverse) * n;
        return static_cast<u64>((product + correction) >> 64);
    };
    const u64 one = (u64{0} - n) % n;
    const u64 r_squared = one * one % n;
    for (std::uint32_t base : {2u, 7u, 61u}) {
        u64 value = one, power = multiply(base % n, r_squared);
        for (std::uint32_t exponent = odd; exponent; exponent >>= 1) {
            if (exponent & 1u) value = multiply(value, power);
            power = multiply(power, power);
        }
        if (value == one || value == n - one) continue;
        unsigned step = 1;
        for (; step < shifts; ++step) {
            value = multiply(value, value);
            if (value == n - one) break;
        }
        if (step == shifts) return false;
    }
#else
    // R=2^32のMontgomery乗算。33ビットの還元結果もuint64_tで扱う。
    std::uint32_t inverse = n;
    for (int i = 0; i < 5; ++i)
        inverse *= 2u - n * inverse;
    const std::uint32_t negative_inverse = 0u - inverse;
    const auto multiply = [n, negative_inverse](std::uint32_t a, std::uint32_t b)
    {
        const std::uint64_t product = static_cast<std::uint64_t>(a) * b;
        const std::uint32_t factor = static_cast<std::uint32_t>(product) * negative_inverse;
        const std::uint64_t correction = static_cast<std::uint64_t>(factor) * n;
        std::uint64_t result = (product >> 32) + (correction >> 32) +
                               (static_cast<std::uint32_t>(product) != 0);
        if (result >= n)
            result -= n;
        return static_cast<std::uint32_t>(result);
    };
    const auto one = static_cast<std::uint32_t>((std::uint64_t{1} << 32) % n);
    const auto r_squared = static_cast<std::uint32_t>(static_cast<std::uint64_t>(one) * one % n);
    for (std::uint32_t base : {2u, 7u, 61u})
    {
        std::uint32_t value = one, power = multiply(base % n, r_squared);
        for (std::uint32_t exponent = odd; ;)
        {
            if (exponent & 1u)
                value = multiply(value, power);
            exponent >>= 1;
            if (exponent == 0) break;
            power = multiply(power, power);
        }
        if (value == one || value == n - one)
            continue;
        unsigned step = 1;
        for (; step < shifts; ++step)
        {
            value = multiply(value, value);
            if (value == n - one)
                break;
        }
        if (step == shifts)
            return false;
    }
#endif
    return true;
}
} // namespace reinsirk::detail
#endif

#ifdef SIRKIT_PRIME_DISCRETE_LOG_SIMD
#undef SIRKIT_PRIME_DISCRETE_LOG_SIMD
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// 参考（固定法での一括入出力）: https://judge.yosupo.jp/submission/421424
#include <array>
#include <bit>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define DISCRETE_LOG_VERIFY_IO_SIMD
#endif

#if defined(__linux__)
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{
class DiscreteLogInput
{
    static constexpr std::size_t capacity = 1u << 17;
    std::array<char, capacity> bytes_;
    const char *next_ = bytes_.data();
    const char *end_ = next_;

#if defined(__linux__)
    const char *mapped_ = nullptr;
    std::size_t mapped_size_ = 0;
#endif
#ifdef DISCRETE_LOG_VERIFY_IO_SIMD
    bool use_avx2_ = __builtin_cpu_supports("avx2");

    static std::uint64_t right_aligned(const char *start, unsigned width)
    {
        std::uint64_t word;
        std::memcpy(&word, start + (width == 9), sizeof(word));
        if (width < 8)
        {
            word <<= (8 - width) * 8;
        }
        return word;
    }

    // 1行に1個の正整数が並ぶ区間を4件ずつ読む。区切りが異なる場合は1件ずつ読む。
    [[gnu::target("avx2")]] bool read_four(std::uint32_t *output)
    {
        const auto newline = _mm256_set1_epi8('\n');
        const auto a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(next_));
        const auto b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(next_ + 32));
        const auto a_end = _mm256_cmpeq_epi8(a, newline);
        const auto b_end = _mm256_cmpeq_epi8(b, newline);
        auto ends = static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm256_movemask_epi8(a_end)))
            | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm256_movemask_epi8(b_end))) << 32);
        const auto second = ends & (ends - 1);
        const auto third = second & (second - 1);
        const auto fourth = third & (third - 1);
        if (fourth == 0)
        {
            return false;
        }
        const auto e0 = static_cast<unsigned>(std::countr_zero(ends));
        const auto e1 = static_cast<unsigned>(std::countr_zero(second));
        const auto e2 = static_cast<unsigned>(std::countr_zero(third));
        const auto e3 = static_cast<unsigned>(std::countr_zero(fourth));
        const auto n0 = e0;
        const auto n1 = e1 - e0 - 1;
        const auto n2 = e2 - e1 - 1;
        const auto n3 = e3 - e2 - 1;
        if (n0 - 1 >= 9 || n1 - 1 >= 9 || n2 - 1 >= 9 || n3 - 1 >= 9)
        {
            return false;
        }

        const auto low = _mm256_set1_epi8('0' - 1);
        const auto high = _mm256_set1_epi8('9' + 1);
        const auto a_ok = _mm256_or_si256(a_end, _mm256_and_si256(_mm256_cmpgt_epi8(a, low), _mm256_cmpgt_epi8(high, a)));
        const auto b_ok = _mm256_or_si256(b_end, _mm256_and_si256(_mm256_cmpgt_epi8(b, low), _mm256_cmpgt_epi8(high, b)));
        const auto valid = static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm256_movemask_epi8(a_ok)))
            | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm256_movemask_epi8(b_ok))) << 32);
        const auto used = (std::uint64_t{2} << e3) - 1;
        if ((valid & used) != used)
        {
            return false;
        }

        const auto *s1 = next_ + e0 + 1;
        const auto *s2 = next_ + e1 + 1;
        const auto *s3 = next_ + e2 + 1;
        const auto digits = _mm256_setr_epi64x(right_aligned(next_, n0), right_aligned(s1, n1),
                                              right_aligned(s2, n2), right_aligned(s3, n3));
        const auto pairs = _mm256_maddubs_epi16(_mm256_and_si256(digits, _mm256_set1_epi8(15)), _mm256_set1_epi16(0x010a));
        const auto quads = _mm256_madd_epi16(pairs, _mm256_set1_epi32(0x00010064));
        const auto octets = _mm256_madd_epi16(_mm256_packus_epi32(quads, quads), _mm256_set1_epi32(0x00012710));
        const auto decoded = _mm256_castsi256_si128(_mm256_permute4x64_epi64(octets, 0xd8));
        const auto leading = _mm_setr_epi32(n0 == 9 ? next_[0] - '0' : 0, n1 == 9 ? *s1 - '0' : 0,
                                             n2 == 9 ? *s2 - '0' : 0, n3 == 9 ? *s3 - '0' : 0);
        const auto values = _mm_add_epi32(decoded, _mm_mullo_epi32(leading, _mm_set1_epi32(100000000)));
        _mm_storeu_si128(reinterpret_cast<__m128i *>(output), values);
        next_ += e3 + 1;
        return true;
    }
#endif

    void refill()
    {
#if defined(__linux__)
        if (mapped_)
        {
            return;
        }
#endif
        const auto left = static_cast<std::size_t>(end_ - next_);
        std::memmove(bytes_.data(), next_, left);
        next_ = bytes_.data();
        end_ = next_ + left + std::fread(bytes_.data() + left, 1, capacity - left, stdin);
    }

public:
    DiscreteLogInput(const DiscreteLogInput &) = delete;
    DiscreteLogInput &operator=(const DiscreteLogInput &) = delete;

    DiscreteLogInput()
    {
#if defined(__linux__)
        struct stat input{};
        if (fstat(STDIN_FILENO, &input) == 0 && S_ISREG(input.st_mode)
            && input.st_size > 0 && input.st_size <= 10000100 && lseek(STDIN_FILENO, 0, SEEK_CUR) == 0)
        {
            const auto size = static_cast<std::size_t>(input.st_size);
            void *const address = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, STDIN_FILENO, 0);
            if (address != MAP_FAILED)
            {
                mapped_ = static_cast<const char *>(address);
                mapped_size_ = size;
                next_ = mapped_;
                end_ = next_ + size;
            }
        }
#endif
    }

    ~DiscreteLogInput()
    {
#if defined(__linux__)
        if (mapped_)
        {
            munmap(const_cast<char *>(mapped_), mapped_size_);
        }
#endif
    }

    bool read_batch(std::span<std::uint32_t> output)
    {
        std::size_t i = 0;
        while (i < output.size())
        {
#ifdef DISCRETE_LOG_VERIFY_IO_SIMD
            if (use_avx2_ && output.size() - i >= 4)
            {
                if (end_ - next_ < 64)
                {
                    refill();
                }
                if (end_ - next_ >= 64 && read_four(output.data() + i))
                {
                    i += 4;
                    continue;
                }
            }
#endif
            if (!read(output[i++]))
            {
                return false;
            }
        }
        return true;
    }

    bool read(std::uint32_t &value)
    {
        do
        {
            if (end_ - next_ < 12)
            {
                refill();
                if (next_ == end_)
                {
                    return false;
                }
            }
            while (next_ != end_ && static_cast<unsigned char>(*next_) <= ' ')
            {
                ++next_;
            }
        } while (next_ == end_);

        if (end_ - next_ < 12)
        {
            refill();
        }
        if constexpr (std::endian::native == std::endian::little)
        {
            if (end_ - next_ >= 10)
            {
                const auto ninth = static_cast<unsigned>(next_[8] - '0');
                const bool nine_digits = ninth < 10 && next_[9] == '\n';
                if (nine_digits || next_[8] == '\n')
                {
                    std::uint64_t bytes;
                    std::memcpy(&bytes, next_, sizeof(bytes));
                    auto digits = bytes & 0x0f0f0f0f0f0f0f0full;
                    if ((bytes & 0xf0f0f0f0f0f0f0f0ull) == 0x3030303030303030ull
                        && ((digits + 0x7676767676767676ull) & 0x8080808080808080ull) == 0)
                    {
                        digits = (digits * 10 + (digits >> 8)) & 0x00ff00ff00ff00ffull;
                        digits = (digits * 100 + (digits >> 16)) & 0x0000ffff0000ffffull;
                        value = static_cast<std::uint32_t>(digits * 10000 + (digits >> 32));
                        if (nine_digits)
                        {
                            value = value * 10 + ninth;
                        }
                        next_ += nine_digits ? 10 : 9;
                        return true;
                    }
                }
            }
        }
        const auto parsed = std::from_chars(next_, end_, value);
        next_ = parsed.ptr;
        return parsed.ec == std::errc{};
    }
};

class DiscreteLogOutput
{
    static constexpr std::size_t capacity = 1u << 17;
    std::array<char, capacity + 4> bytes_;
    char *next_ = bytes_.data();

    struct Digits
    {
        std::array<std::uint32_t, 1000> groups{};
        std::array<std::uint32_t, 1000> heads{};

        constexpr Digits()
        {
            for (unsigned i = 0; i < 1000; ++i)
            {
                groups[i] = ('0' + i / 100) | (('0' + i / 10 % 10) << 8) | (('0' + i % 10) << 16);
                const auto skip = i >= 100 ? 0 : i >= 10 ? 1 : 2;
                heads[i] = (groups[i] >> (8 * skip)) | ((3u - skip) << 24);
            }
        }
    };

    static const Digits &digits()
    {
        static constexpr Digits table;
        return table;
    }

public:
    ~DiscreteLogOutput() { flush(); }

    void flush()
    {
        std::fwrite(bytes_.data(), 1, static_cast<std::size_t>(next_ - bytes_.data()), stdout);
        next_ = bytes_.data();
    }

    void write_batch(std::span<const std::uint32_t> values)
    {
        if (static_cast<std::size_t>(bytes_.data() + capacity - next_) < 11 * values.size())
        {
            flush();
        }
        auto *out = next_;
        const auto &table = digits();
        for (const auto value : values)
        {
            if constexpr (std::endian::native == std::endian::little)
            {
                if (1000000 <= value && value < 1000000000)
                {
                    const auto q = value / 1000;
                    const auto most = value / 1000000;
                    const auto leading = table.heads[most];
                    const auto length = leading >> 24;
                    const auto tail = std::uint64_t{table.groups[q - 1000 * most]}
                        | (std::uint64_t{table.groups[value - 1000 * q]} << 24)
                        | (std::uint64_t{'\n'} << 48);
                    // 先頭の桁に続けて残り6桁と改行を置く。余分な1バイトは次の出力で上書きする。
                    std::memcpy(out, &leading, sizeof(leading));
                    std::memcpy(out + length, &tail, sizeof(tail));
                    out += length + 7;
                    continue;
                }
            }
            out = std::to_chars(out, out + 10, value).ptr;
            *out++ = '\n';
        }
        next_ = out;
    }
};
}

int main()
{
    DiscreteLogInput input;
    std::uint32_t prime, generator, count;
    if (!input.read(prime) || !input.read(generator) || !input.read(count))
    {
        return 1;
    }
    const sirkit::PrimeDiscreteLogarithm table(prime, generator, count);
    DiscreteLogOutput output;
    std::array<std::uint32_t, 1024> values;
    while (count != 0)
    {
        const auto size = std::min(count, 1024u);
        if (!input.read_batch(std::span{values}.first(size)))
        {
            return 1;
        }
        const auto block = std::span{values}.first(size);
        table.log_batch(block);
        output.write_batch(block);
        count -= size;
    }
}

#ifdef DISCRETE_LOG_VERIFY_IO_SIMD
#undef DISCRETE_LOG_VERIFY_IO_SIMD
#endif
