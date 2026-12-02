#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 49ec795e797f43f0bdbd9f09986669b4c84b1d1da2d0cccf70d2709c41274c96
// Verify: https://atcoder.jp/contests/arc116/tasks/arc116_c
// Submission: https://atcoder.jp/contests/arc116/submissions/81191274

// Library: Math/Divisibility_Chains.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（数列の条件とVerify問題）: https://atcoder.jp/contests/arc116/tasks/arc116_c
// https://yukicoder.me/problems/no/2798
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/divisibility_chains.md
//
// API一覧
// divisibility_chain_end_counts(length, max_value): a[i]がa[i+1]を割り、最後がxの正整数列の個数をresult[x]に返す。
// max_valueは非負のint。IntegerSieveを渡すとその範囲の最小素因数表を再利用する。result[0]=0、法998244353。
// lengthは正のuint64_t。時間・追加領域O(1+max_value)。
// divisibility_chain_product_count(value): 初項2以上、各項が次を割り、全項の積がvalueの数列数を正確なuint64_tで返す。
// 長さは任意の正整数。valueは正のuint64_t、value=1では0。素因数分解の期待時間に加え素因数の種類数に比例。
//
// [同梱の最小素因数表]
// [IntegerSieve]
// IntegerSieve(maxn): maxn>=0の最小素因数表・昇順素数列をO(maxn)時間・領域で作る。0,1の最小素因数は0。
// least_prime_factor[x]は最小素因数、prime_listは昇順素数列。表は書き換えず利用する。
// コピーは独立、コピー代入は強保証。ムーブ元は空となりmax_value()=-1。
// swap(other): 表と素数列をO(1)で交換する。
// max_value(): 表の上限を返す。is_prime(x): 0<=x<=max_value()の素数判定をO(1)で返す。
// prime_factorization(x): 1<=x<=max_value()^2の素因数と指数のmapを返す。x=1は空の表でも許す。
// enumerate_divisors(x), sorted_divisors(x): prime_factorizationと同じ前提で全約数を返す。後者だけ昇順。
// divisor_totients(x): prime_factorizationと同じ前提で各約数dからphi(d)へのmapを返す。
// mobius_table(): O(maxn)でmu表を返す。mu[0]=0,mu[1]=1。
// totient_table(): O(maxn)でphi表を返す。phi[0]=0,phi[1]=1。
// power_table<Mint>(k,nmax): 0<=nmax<=max_value(),k>=0でn^kの表。0^0=1。
// べき乗表はO(nmax+pi(nmax)log(k+1))時間・O(nmax)領域。公開配列を変更せず使う。
//
// [同梱の64ビット素因数分解]
// PollardRho64([seed]): 乱数状態だけを持つ64bit因数分解器。seed省略時は時刻から生成する。
// コピーは独立、各操作は入力整数を変更しない。
// is_prime(n): uint64_t全域の素数判定。底7個の決定的Miller-Rabin、O(log n)回の剰余乗算。
// prime_factors(n): 素因数を重複込みの昇順で返す。factorize(n): {素数,指数}を昇順で返す。
// divisors(n,sorted=true): 正の約数。sorted=falseは列挙順、trueは昇順。divisor_count(n): 約数の個数。
// totient(n)/mobius(n): Eulerのφ/メビウス関数を返す。n=1では因数{}・約数{1}・φ=1・μ=1。
// 因数分解・約数・φ・μはn>=1が必要。n=0は検査省略時もdomain_error。
// 因数分解は乱択Brent法で、素因数pを分離する期待O(sqrt(p))回の剰余乗算。確定的時間上界は保証しない。
// 分解後、約数列挙はD個にO(D)、整列ありはO(D log D)。他は素因数の個数に比例。
// PrimeFactors64/Factorize64/Divisors64/DivisorCount64/EulerPhi64/Mobius64(n): 一時分解器を使う同名操作。
// 128bit拡張を使えるGCC/Clangでは高速演算、それ以外は標準C++の32bit limb演算。
// SIRKIT_FORCE_STANDARD_ARITHMETICで拡張側を除外できる。既存is_prime/MillerRabinとは部品・guardが独立。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_INTEGER_SIEVE_DEFINED
#define SIRKIT_INTEGER_SIEVE_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline std::size_t sieve_divisor_capacity(std::size_t count, std::size_t multiplier,
                                         std::size_t limit) {
    if (multiplier > limit / count)
        throw std::length_error("IntegerSieve: divisor table too large");
    return count * multiplier;
}
}
struct IntegerSieve {
    std::vector<int> least_prime_factor;
    std::vector<int> prime_list;

    explicit IntegerSieve(int maxn) : least_prime_factor(table_size(maxn), 2) {
        const std::size_t limit = least_prime_factor.size();
        least_prime_factor[0] = 0;
        if (limit > 1) least_prime_factor[1] = 0;
        if (limit > 2) prime_list.push_back(2);
        std::size_t i = 3;
        for (; i <= (limit - 1) / 3; i += 2) {
            if (least_prime_factor[i] == 2) {
                least_prime_factor[i] = static_cast<int>(i);
                prime_list.push_back(static_cast<int>(i));
            }
            const int first = least_prime_factor[i];
            // iの最小素因数firstは列に入り、必ずそこまでに打ち切る。
            for (std::size_t j = 1; ; ++j) {
                const int prime = prime_list[j];
                const std::uint64_t next = static_cast<std::uint64_t>(i) * static_cast<std::uint64_t>(prime);
                if (next >= limit) break;
                least_prime_factor[static_cast<std::size_t>(next)] = prime;
                if (prime == first) break;
            }
        }
        for (; i < limit; i += 2) {
            if (least_prime_factor[i] == 2) {
                least_prime_factor[i] = static_cast<int>(i);
                prime_list.push_back(static_cast<int>(i));
            }
        }
    }

    IntegerSieve(const IntegerSieve&) = default;
    IntegerSieve& operator=(const IntegerSieve& other) {
        if (this != &other) {
            IntegerSieve copy(other);
            swap(copy);
        }
        return *this;
    }
    IntegerSieve(IntegerSieve&& other) noexcept
        : least_prime_factor(std::move(other.least_prime_factor)), prime_list(std::move(other.prime_list)) {
        other.least_prime_factor.clear();
        other.prime_list.clear();
    }
    IntegerSieve& operator=(IntegerSieve&& other) noexcept {
        if (this != &other) {
            least_prime_factor = std::move(other.least_prime_factor);
            prime_list = std::move(other.prime_list);
            other.least_prime_factor.clear();
            other.prime_list.clear();
        }
        return *this;
    }

    void swap(IntegerSieve& other) noexcept {
        least_prime_factor.swap(other.least_prime_factor);
        prime_list.swap(other.prime_list);
    }

    int max_value() const noexcept {
        return least_prime_factor.empty() ? -1 : static_cast<int>(least_prime_factor.size() - 1);
    }

    template <std::integral Int>
    bool is_prime(Int x) const {
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (std::signed_integral<Int>) {
            if (x < 0) throw std::out_of_range("IntegerSieve::is_prime: negative input");
        }
        if (static_cast<std::uint64_t>(x) >= least_prime_factor.size()) {
            throw std::out_of_range("IntegerSieve::is_prime: input outside table");
        }
#endif
        const std::uint64_t value = static_cast<std::uint64_t>(x);
        return value >= 2 && static_cast<std::uint64_t>(least_prime_factor[static_cast<std::size_t>(value)]) == value;
    }

    template <std::integral Int>
    std::map<Int, int> prime_factorization(Int x) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (x < 1) throw std::invalid_argument("IntegerSieve::prime_factorization: input must be positive");
#endif
        std::uint64_t rest = static_cast<std::uint64_t>(x);
        std::map<Int, int> result;
        if (rest == 1) return result;
        const int maximum = max_value();
#ifndef SKIP_RUNTIME_CHECKS
        if (maximum < 1 || rest > static_cast<std::uint64_t>(maximum) *
                                     static_cast<std::uint64_t>(maximum)) {
            throw std::out_of_range("IntegerSieve::prime_factorization: input exceeds table limit squared");
        }
#endif
        const std::uint64_t bound = static_cast<std::uint64_t>(maximum);
        if (rest > bound) {
            for (const int prime : prime_list) {
                const std::uint64_t p = static_cast<std::uint64_t>(prime);
                if (p * p > rest) break;
                if (rest % p == 0) {
                    int exponent = 0;
                    do {
                        rest /= p;
                        ++exponent;
                    } while (rest % p == 0);
                    result.emplace(static_cast<Int>(prime), exponent);
                    if (rest <= bound) break;
                }
            }
            if (rest > bound) {
                result.emplace(static_cast<Int>(rest), 1);
                return result;
            }
        }
        while (rest > 1) {
            const int prime = least_prime_factor[static_cast<std::size_t>(rest)];
            int exponent = 0;
            do {
                rest /= static_cast<std::uint64_t>(prime);
                ++exponent;
            } while (rest > 1 && least_prime_factor[static_cast<std::size_t>(rest)] == prime);
            result.emplace(static_cast<Int>(prime), exponent);
        }
        return result;
    }

    template <std::integral Int>
    std::vector<Int> enumerate_divisors(Int x) const {
        const auto factors = prime_factorization(x);
        std::vector<Int> result{static_cast<Int>(1)};
        for (const auto& [prime, exponent] : factors) {
            const std::size_t previous = result.size();
            reserve_multiple(result, static_cast<std::size_t>(exponent) + 1);
            std::uint64_t power = 1;
            for (int e = 1; e <= exponent; ++e) {
                power *= static_cast<std::uint64_t>(prime);
                for (std::size_t i = 0; i < previous; ++i) {
                    result.push_back(static_cast<Int>(static_cast<std::uint64_t>(result[i]) * power));
                }
            }
        }
        return result;
    }

    template <std::integral Int>
    std::vector<Int> sorted_divisors(Int x) const {
        auto result = enumerate_divisors(x);
        std::sort(result.begin(), result.end());
        return result;
    }

    template <std::integral Int>
    std::map<Int, Int> divisor_totients(Int x) const {
        const auto factors = prime_factorization(x);
        std::vector<std::pair<Int, Int>> values{{static_cast<Int>(1), static_cast<Int>(1)}};
        for (const auto& [prime, exponent] : factors) {
            const std::size_t previous = values.size();
            reserve_multiple(values, static_cast<std::size_t>(exponent) + 1);
            const std::uint64_t p = static_cast<std::uint64_t>(prime);
            std::uint64_t power = 1;
            std::uint64_t phi_power = p - 1;
            for (int e = 1; e <= exponent; ++e) {
                power *= p;
                for (std::size_t i = 0; i < previous; ++i) {
                    values.emplace_back(
                        static_cast<Int>(static_cast<std::uint64_t>(values[i].first) * power),
                        static_cast<Int>(static_cast<std::uint64_t>(values[i].second) * phi_power));
                }
                if (e < exponent) phi_power *= p;
            }
        }
        return std::map<Int, Int>(values.begin(), values.end());
    }

    std::vector<int> mobius_table() const {
        std::vector<int> result(least_prime_factor.size());
        if (result.size() > 1) result[1] = 1;
        for (std::size_t i = 2; i < result.size(); ++i) {
            const int p = least_prime_factor[i];
            const std::size_t quotient = i / static_cast<std::size_t>(p);
            result[i] = least_prime_factor[quotient] == p ? 0 : -result[quotient];
        }
        return result;
    }

    std::vector<int> totient_table() const {
        std::vector<int> result(least_prime_factor.size());
        if (result.size() > 1) result[1] = 1;
        for (std::size_t i = 2; i < result.size(); ++i) {
            const int p = least_prime_factor[i];
            const std::size_t quotient = i / static_cast<std::size_t>(p);
            result[i] = result[quotient] * (least_prime_factor[quotient] == p ? p : p - 1);
        }
        return result;
    }

    template <class MODINT>
    std::vector<MODINT> power_table(std::int64_t k, int nmax) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (k < 0) throw std::invalid_argument("IntegerSieve::power_table: negative exponent");
        if (nmax < 0 || nmax > max_value()) {
            throw std::out_of_range("IntegerSieve::power_table: input outside table");
        }
#endif
        const std::size_t count = table_size(nmax);
        if (count > std::vector<MODINT>().max_size()) {
            throw std::length_error("IntegerSieve::power_table: table too large");
        }
        if (k == 0) return std::vector<MODINT>(count, MODINT(1));
        std::vector<MODINT> result(count);
#ifdef SKIP_RUNTIME_CHECKS
        if (result.empty()) return result;
#endif
        result[0] = MODINT(0);
        if (count > 1) result[1] = MODINT(1);
        for (std::size_t i = 2; i < count; ++i) {
            const int p = least_prime_factor[i];
            if (static_cast<std::size_t>(p) == i) {
                result[i] = MODINT(p).pow(k);
            } else {
                result[i] = result[static_cast<std::size_t>(p)] *
                            result[i / static_cast<std::size_t>(p)];
            }
        }
        return result;
    }

private:
    static std::size_t table_size(int maximum) {
#ifndef SKIP_RUNTIME_CHECKS
        if (maximum < 0) throw std::invalid_argument("IntegerSieve: negative table limit");
#endif
        const std::uint64_t count = static_cast<std::uint64_t>(maximum) + 1;
        if (count > std::vector<int>().max_size()) {
            throw std::length_error("IntegerSieve: table too large");
        }
        return static_cast<std::size_t>(count);
    }

    template <class T>
    static void reserve_multiple(std::vector<T>& values, std::size_t multiplier) {
        values.reserve(/*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::sieve_divisor_capacity(values.size(), multiplier, values.max_size()));
    }
};
#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <algorithm>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <array>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <bit>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <chrono>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cmath>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstddef>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstdint>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <limits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <numeric>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

#ifndef SIRKIT_POLLARD_RHO_DETAIL_DEFINED
#define SIRKIT_POLLARD_RHO_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
class FactorizationArithmetic {
    std::uint64_t inverse_, r_squared_;
public:
    std::uint64_t modulus, one;
    explicit FactorizationArithmetic(std::uint64_t n) noexcept : modulus(n) {
        std::uint64_t inverse = n;
        for (int i = 0; i < 6; ++i) inverse *= 2 - n * inverse;
        inverse_ = std::uint64_t{0} - inverse;
        const auto residue = std::numeric_limits<std::uint64_t>::max() % n;
        one = residue == n - 1 ? 0 : residue + 1;
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        using Wide = __uint128_t; // GCC/Clang拡張。標準C++の型ではない。
        r_squared_ = static_cast<std::uint64_t>(static_cast<Wide>(one) * one % n);
#else
        r_squared_ = one;
        for (int i = 0; i < 64; ++i) r_squared_ = add(r_squared_, r_squared_);
#endif
    }
    [[nodiscard]] std::uint64_t add(std::uint64_t a, std::uint64_t b) const noexcept {
        return a >= modulus - b ? a - (modulus - b) : a + b;
    }
    [[nodiscard]] std::uint64_t multiply(std::uint64_t a, std::uint64_t b) const noexcept {
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        using Wide = __uint128_t;
        const Wide product = static_cast<Wide>(a) * b;
        const auto q = static_cast<std::uint64_t>(product) * inverse_;
        const Wide correction = static_cast<Wide>(q) * modulus;
        // 128bit全体を加算せず、65bitの上位和で129bit目の繰上がりを保持する。
        const Wide upper = (product >> 64) + (correction >> 64) + (static_cast<std::uint64_t>(product) != 0);
        return static_cast<std::uint64_t>(upper >= modulus ? upper - modulus : upper);
#else
        constexpr std::uint64_t mask = (std::uint64_t{1} << 32) - 1;
        const std::uint32_t a0 = static_cast<std::uint32_t>(a), a1 = static_cast<std::uint32_t>(a >> 32);
        const std::uint32_t b0 = static_cast<std::uint32_t>(b), b1 = static_cast<std::uint32_t>(b >> 32);
        const auto p00 = std::uint64_t{a0} * b0;
        auto middle = std::uint64_t{a0} * b1 + (p00 >> 32);
        const auto upper_carry = middle >> 32;
        middle = std::uint64_t{a1} * b0 + (middle & mask);
        const auto high = std::uint64_t{a1} * b1 + upper_carry + (middle >> 32);
        std::array<std::uint32_t, 5> words{static_cast<std::uint32_t>(p00),
            static_cast<std::uint32_t>(middle), static_cast<std::uint32_t>(high),
            static_cast<std::uint32_t>(high >> 32), 0};
        const std::uint32_t mod0 = static_cast<std::uint32_t>(modulus), mod1 = static_cast<std::uint32_t>(modulus >> 32);
        for (std::size_t i = 0; i < 2; ++i) {
            const auto q = static_cast<std::uint32_t>(std::uint64_t{words[i]} * static_cast<std::uint32_t>(inverse_));
            auto sum = std::uint64_t{q} * mod0 + words[i];
            words[i] = static_cast<std::uint32_t>(sum);
            sum = std::uint64_t{q} * mod1 + words[i + 1] + (sum >> 32);
            words[i + 1] = static_cast<std::uint32_t>(sum);
            std::uint64_t carry = sum >> 32;
            for (std::size_t at = i + 2; carry != 0; ++at) {
                const auto combined = std::uint64_t{words[at]} + carry;
                words[at] = static_cast<std::uint32_t>(combined); carry = combined >> 32;
            }
        }
        const auto result = (std::uint64_t{words[3]} << 32) | words[2];
        return words[4] != 0 || result >= modulus ? result - modulus : result;
#endif
    }
    [[nodiscard]] std::uint64_t encode(std::uint64_t value) const noexcept {
        return multiply(value % modulus, r_squared_);
    }
    [[nodiscard]] std::uint64_t power(std::uint64_t value, std::uint64_t exponent) const noexcept {
        auto result = one;
        for (; exponent != 0; exponent >>= 1) {
            if (exponent & 1) result = multiply(result, value);
            value = multiply(value, value);
        }
        return result;
    }
    [[nodiscard]] bool prime() const noexcept {
        const int shifts = std::countr_zero(modulus - 1);
        const auto exponent = (modulus - 1) >> shifts;
        for (std::uint64_t base : {2ULL, 325ULL, 9375ULL, 28178ULL, 450775ULL, 9780504ULL, 1795265022ULL}) {
            if (base % modulus == 0) continue;
            auto value = power(encode(base), exponent);
            if (value == one || value == modulus - one) continue;
            int step = 1;
            for (; step < shifts; ++step) {
                value = multiply(value, value);
                if (value == modulus - one) break;
                if (value == one) return false;
            }
            if (step == shifts) return false;
        }
        return true;
    }
};
inline constexpr std::array<std::uint32_t, 12> factor_small_primes{2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
inline std::uint64_t factor_exact_square_root(std::uint64_t value, std::uint64_t root) noexcept {
    while (root != 0 && root > value / root) --root;
    while (root + 1 <= value / (root + 1)) ++root;
    return root;
}
inline std::uint64_t factor_square_root(std::uint64_t value) noexcept {
    return factor_exact_square_root(value, static_cast<std::uint64_t>(std::sqrt(static_cast<long double>(value))));
}
inline std::size_t factor_divisor_capacity(std::size_t count, std::size_t terms, std::size_t limit) {
    if (count > limit / terms) throw std::length_error("PollardRho64: too many divisors");
    return count * terms;
}
}
#endif

#ifndef SIRKIT_POLLARD_RHO64_DEFINED
#define SIRKIT_POLLARD_RHO64_DEFINED
class PollardRho64 {
    std::uint64_t state_;
    std::uint64_t random_below(std::uint64_t upper) noexcept {
        state_ = state_ * std::uint64_t{6364136223846793005} + std::uint64_t{1442695040888963407};
        return state_ % upper;
    }
    std::uint64_t split(const /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FactorizationArithmetic& arithmetic) noexcept {
        const auto n = arithmetic.modulus;
        constexpr std::size_t batch = 128, attempt_budget = std::size_t{1} << 22;
        for (;;) {
            const auto constant = arithmetic.encode(random_below(n - 1) + 1);
            auto moving = arithmetic.encode(random_below(n - 2) + 2);
            const auto advance = [&](std::uint64_t value) { return arithmetic.add(arithmetic.multiply(value, value), constant); };
            std::uint64_t fixed = moving, saved = moving, divisor = 1;
            std::size_t span = 1, spent = 0;
            while (divisor == 1 && span <= (attempt_budget - spent) / 2) {
                fixed = moving;
                for (std::size_t i = 0; i < span; ++i) moving = advance(moving);
                spent += span;
                for (std::size_t offset = 0; offset < span && divisor == 1; offset += batch) {
                    saved = moving;
                    auto product = arithmetic.one;
                    const auto count = std::min(batch, span - offset);
                    for (std::size_t j = 0; j < count; ++j) {
                        moving = advance(moving);
                        const auto difference = fixed >= moving ? fixed - moving : moving - fixed;
                        product = arithmetic.multiply(product, difference);
                    }
                    spent += count;
                    divisor = std::gcd(product, n);
                }
                span <<= 1;
            }
            if (divisor == n) {
                for (std::size_t i = 0; i < batch; ++i) {
                    saved = advance(saved);
                    const auto difference = fixed >= saved ? fixed - saved : saved - fixed;
                    divisor = std::gcd(difference, n);
                    if (divisor > 1) break;
                }
            }
            if (divisor > 1 && divisor < n) return divisor;
        }
    }
    static void require_positive(std::uint64_t n) {
        if (n == 0) throw std::domain_error("PollardRho64: zero has no finite factorization");
    }
public:
    explicit PollardRho64(
        std::uint64_t seed = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count())) noexcept
        : state_(seed) {}
    [[nodiscard]] static bool is_prime(std::uint64_t n) noexcept {
        if (n < 2) return false;
        for (auto prime : /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::factor_small_primes)
            if (n % prime == 0) return n == prime;
        return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FactorizationArithmetic(n).prime();
    }
    std::vector<std::uint64_t> prime_factors(std::uint64_t n) {
        require_positive(n);
        if (n == 1) return {};
        std::vector<std::uint64_t> result; result.reserve(64);
        for (auto prime : /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::factor_small_primes)
            while (n % prime == 0) { result.push_back(prime); n /= prime; }
        if (n == 1) return result;
        std::vector<std::pair<std::uint64_t, int>> pending;
        pending.reserve(64);
        if (n != 1) pending.emplace_back(n, 1);
        while (!pending.empty()) {
            const auto [value, multiplicity] = pending.back(); pending.pop_back();
            const /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FactorizationArithmetic arithmetic(value);
            if (arithmetic.prime()) {
                for (int i = 0; i < multiplicity; ++i) result.push_back(value);
                continue;
            }
            const auto root = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::factor_square_root(value);
            if (root > 1 && root == value / root && value % root == 0) {
                pending.emplace_back(root, multiplicity * 2); continue;
            }
            const auto divisor = split(arithmetic);
            pending.emplace_back(divisor, multiplicity);
            pending.emplace_back(value / divisor, multiplicity);
        }
        std::sort(result.begin(), result.end());
        return result;
    }
    std::vector<std::pair<std::uint64_t, int>> factorize(std::uint64_t n) {
        const auto primes = prime_factors(n);
        std::vector<std::pair<std::uint64_t, int>> result;
        for (auto prime : primes) {
            if (result.empty() || result.back().first != prime) result.emplace_back(prime, 1);
            else ++result.back().second;
        }
        return result;
    }
    std::vector<std::uint64_t> divisors(std::uint64_t n, bool sorted = true) {
        const auto powers = factorize(n);
        std::vector<std::uint64_t> result{1};
        std::size_t count = 1;
        for (const auto& [prime, exponent] : powers) {
            (void)prime;
            count = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::factor_divisor_capacity(
                count, static_cast<std::size_t>(exponent + 1), result.max_size());
        }
        result.reserve(count);
        for (const auto& [prime, exponent] : powers) {
            const auto previous = result.size();
            std::uint64_t power = 1;
            for (int i = 0; i < exponent; ++i) {
                power *= prime;
                for (std::size_t j = 0; j < previous; ++j) result.push_back(result[j] * power);
            }
        }
        if (sorted) std::sort(result.begin(), result.end());
        return result;
    }
    std::uint64_t divisor_count(std::uint64_t n) {
        std::uint64_t result = 1;
        for (const auto& [prime, exponent] : factorize(n)) {
            (void)prime; result *= static_cast<std::uint64_t>(exponent + 1);
        }
        return result;
    }
    std::uint64_t totient(std::uint64_t n) {
        auto result = n;
        for (const auto& [prime, exponent] : factorize(n)) {
            (void)exponent; result = result / prime * (prime - 1);
        }
        return result;
    }
    int mobius(std::uint64_t n) {
        int result = 1;
        for (const auto& [prime, exponent] : factorize(n)) {
            (void)prime;
            if (exponent > 1) return 0;
            result = -result;
        }
        return result;
    }
};
#endif

#ifndef SIRKIT_FACTORIZATION64_FUNCTIONS_DEFINED
#define SIRKIT_FACTORIZATION64_FUNCTIONS_DEFINED
inline std::vector<std::uint64_t> PrimeFactors64(std::uint64_t n) { return PollardRho64{}.prime_factors(n); }
inline std::vector<std::pair<std::uint64_t, int>> Factorize64(std::uint64_t n) { return PollardRho64{}.factorize(n); }
inline std::vector<std::uint64_t> Divisors64(std::uint64_t n, bool sorted = true) { return PollardRho64{}.divisors(n, sorted); }
inline std::uint64_t DivisorCount64(std::uint64_t n) { return PollardRho64{}.divisor_count(n); }
inline std::uint64_t EulerPhi64(std::uint64_t n) { return PollardRho64{}.totient(n); }
inline int Mobius64(std::uint64_t n) { return PollardRho64{}.mobius(n); }
#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <array>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstddef>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstdint>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

#ifndef SIRKIT_DIVISIBILITY_CHAINS
#define SIRKIT_DIVISIBILITY_CHAINS

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
constexpr std::uint32_t kDivisibilityChainMod = 998244353;

[[nodiscard]] constexpr std::uint32_t divisibility_chain_multiply(std::uint32_t a, std::uint32_t b)
{
    return static_cast<std::uint32_t>(std::uint64_t{a} * b % kDivisibilityChainMod);
}

constexpr auto kPrimeExponentPartitions = []
{
    // uint64_tの正整数の素因数の指数は63以下。
    std::array<std::uint64_t, 64> count{};
    count[0] = 1;
    for (std::size_t part = 1; part < count.size(); ++part)
    {
        for (std::size_t sum = part; sum < count.size(); ++sum)
        {
            count[sum] += count[sum - part];
        }
    }
    return count;
}();
} // namespace reinsirk::detail

// p^eで終わる指数の非減少列を数える。e <= 30 なのでe!は法と互いに素。
[[nodiscard]] inline std::vector<std::uint32_t> divisibility_chain_end_counts(std::uint64_t length, const IntegerSieve &sieve)
{
    if (length == 0)
    {
        throw std::invalid_argument("divisibility_chain_end_counts: length must be positive");
    }
    const auto &least_prime_factor = sieve.least_prime_factor;
    const auto size = least_prime_factor.size();
    std::vector<std::uint32_t> result(size);
    if (size <= 1)
    {
        return result;
    }
    constexpr auto kMod = detail::kDivisibilityChainMod;
    const auto multiply = detail::divisibility_chain_multiply;
    std::array<std::uint32_t, 31> inverse{}, prime_power_ways{};
    inverse[1] = 1;
    prime_power_ways[0] = 1;
    prime_power_ways[1] = static_cast<std::uint32_t>(length % kMod);
    for (std::uint32_t exponent = 2; exponent < prime_power_ways.size(); ++exponent)
    {
        inverse[exponent] = kMod - multiply(kMod / exponent, inverse[kMod % exponent]);
        const auto term = (prime_power_ways[1] + exponent - 1) % kMod;
        prime_power_ways[exponent] = multiply(multiply(prime_power_ways[exponent - 1], term), inverse[exponent]);
    }
    result[1] = 1;
    std::vector<std::uint8_t> exponents(size);
    std::vector<std::uint32_t> other_factors(size, 1);
    for (std::size_t value = 2; value < size; ++value)
    {
        const auto prime = least_prime_factor[value];
        const auto previous = value / static_cast<std::size_t>(prime);
        if (least_prime_factor[previous] == prime)
        {
            exponents[value] = static_cast<std::uint8_t>(exponents[previous] + 1);
            other_factors[value] = other_factors[previous];
        }
        else
        {
            exponents[value] = 1;
            other_factors[value] = result[previous];
        }
        result[value] = multiply(other_factors[value], prime_power_ways[exponents[value]]);
    }
    return result;
}

[[nodiscard]] inline std::vector<std::uint32_t> divisibility_chain_end_counts(std::uint64_t length, int max_value)
{
    return divisibility_chain_end_counts(length, IntegerSieve(max_value));
}

// 素数ごとに指数の正の部分を分割し、長さの差は先頭を0で埋める。
[[nodiscard]] inline std::uint64_t divisibility_chain_product_count(std::uint64_t value)
{
    if (value == 1)
    {
        return 0;
    }
    std::uint64_t count = 1;
    for (const auto &[prime, exponent] : Factorize64(value))
    {
        count *= detail::kPrimeExponentPartitions[static_cast<std::size_t>(exponent)];
    }
    return count;
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif


#include <cstdint>

int main()
{
    std::uint64_t length{};
    int bound{};
    verify_in >> length >> bound;
    std::uint64_t sum = 0;
    for (const auto count : sirkit::divisibility_chain_end_counts(length, bound))
    {
        sum += count;
    }
    verify_out << sum % 998244353 << '\n';
}
