// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Combination/Binomial_Prefix_Sum.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/binomial_prefix_sum.md
//
// API一覧
// binomial_prefix_sums<Mod>(queries): (n,k)ごとにC(n,0)+…+C(n,k)をModで割った余りを返す。
// Modは奇素数で既定値は998244353。n<Mod。k>=nなら2^n。答えは入力順。
// 最大nをN、問い合わせ数をQとしてO(N+Q log(Q+1)+N sqrt(Q))時間、O(N+Q)領域。

// x86-64のGCC/Clangでは法が2^30以下、移動が32項以上ならAVX2対応CPUで内積を高速化。
// SIRKIT_DISABLE_SIMDで標準C++経路に固定。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#endif

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_BINOMIAL_PREFIX_SUMS_DEFINED
#define SIRKIT_BINOMIAL_PREFIX_SUMS_DEFINED
namespace detail
{
template <std::uint32_t Mod>
struct BinomialPrefixArithmetic
{
    using u32 = std::uint32_t;
    using u64 = std::uint64_t;

    static consteval bool is_odd_prime()
    {
        if (Mod < 3 || Mod % 2 == 0)
        {
            return false;
        }
        for (u32 divisor = 3; static_cast<u64>(divisor) * divisor <= Mod; divisor += 2)
        {
            if (Mod % divisor == 0)
            {
                return false;
            }
        }
        return true;
    }

    static u32 add(u32 left, u32 right) noexcept
    {
        const u64 sum = static_cast<u64>(left) + right;
        return static_cast<u32>(sum >= Mod ? sum - Mod : sum);
    }

    static u32 subtract(u32 left, u32 right) noexcept
    {
        return static_cast<u32>(left >= right ? left - right : static_cast<u64>(left) + Mod - right);
    }

    static u32 multiply(u32 left, u32 right) noexcept
    {
        return static_cast<u32>(static_cast<u64>(left) * right % Mod);
    }

    static u32 invert(u32 base) noexcept
    {
        u32 result = 1;
        for (u32 exponent = Mod - 2; exponent > 0; exponent >>= 1)
        {
            if ((exponent & 1u) != 0)
            {
                result = multiply(result, base);
            }
            base = multiply(base, base);
        }
        return result;
    }

#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    // 1レーンに最大16積。64項ごとに各レーンの上位と下位を別に足す。
    template <bool Reverse>
    [[gnu::target("avx2")]]
    static u32 dot_avx2(const u32 *a, const u32 *b, u32 length) noexcept
    {
        auto low = _mm256_setzero_si256();
        auto high = low;
        for (std::size_t i = 0; i < length; i += 64)
        {
            auto even = _mm256_setzero_si256();
            auto odd = even;
            for (std::size_t j = i; j < std::min<std::size_t>(length, i + 64); j += 8)
            {
                const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(a + j));
                const auto p = Reverse ? b - (j + 7) : b + j;
                auto y = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p));
                if constexpr (Reverse)
                {
                    y = _mm256_permutevar8x32_epi32(y, _mm256_setr_epi32(7, 6, 5, 4, 3, 2, 1, 0));
                }
                even = _mm256_add_epi64(even, _mm256_mul_epu32(x, y));
                odd = _mm256_add_epi64(odd, _mm256_mul_epu32(_mm256_srli_epi64(x, 32), _mm256_srli_epi64(y, 32)));
            }
            const auto block = _mm256_add_epi64(even, odd);
            low = _mm256_add_epi64(low, _mm256_and_si256(block, _mm256_set1_epi64x(0xffffffff)));
            high = _mm256_add_epi64(high, _mm256_srli_epi64(block, 32));
        }
        alignas(32) u64 lo[4], hi[4];
        _mm256_store_si256(reinterpret_cast<__m256i *>(lo), low);
        _mm256_store_si256(reinterpret_cast<__m256i *>(hi), high);
        // length < 2^30。上下それぞれの合計は 2^56 以下で、上位を剰余にしてから戻す。
        const auto upper = (hi[0] + hi[1] + hi[2] + hi[3]) % Mod;
        return static_cast<u32>(((upper << 32) + lo[0] + lo[1] + lo[2] + lo[3]) % Mod);
    }
#endif

    template <bool Reverse>
    static u32 sum_products(const u32 *a, const u32 *b, u32 end) noexcept
    {
        const auto product = [&](u32 i) { return u64{a[i]} * (Reverse ? *(b - i) : b[i]); };
        if (end == 1) return multiply(a[0], b[0]);
        u32 first = 0;
        u64 total = 0;
        if constexpr (Mod <= (1u << 30))
        {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
            if (end >= 32 && __builtin_cpu_supports("avx2"))
            {
                first = end / 8 * 8;
                total = dot_avx2<Reverse>(a, b, first);
            }
#endif
            for (; end - first >= 16; first += 16)
            {
                u64 block = 0;
                for (u32 i = 0; i < 16; i += 4)
                {
                    block += (product(first + i) + product(first + i + 1))
                           + (product(first + i + 2) + product(first + i + 3));
                }
                total += block % Mod;
            }
            u64 tail = 0;
            for (; first < end; ++first)
            {
                tail += product(first);
            }
            total += tail % Mod;
        }
        else
        {
            for (; first < end; ++first)
            {
                total += product(first) % Mod;
            }
        }
        return static_cast<u32>(total % Mod);
    }
};
}

template <std::uint32_t Mod = 998244353>
[[nodiscard]] std::vector<std::uint32_t> binomial_prefix_sums(
    std::span<const std::pair<std::uint32_t, std::uint32_t>> queries)
{
    using u32 = std::uint32_t;
    using Arithmetic = detail::BinomialPrefixArithmetic<Mod>;
    static_assert(Arithmetic::is_odd_prime(), "binomial_prefix_sums: odd prime modulus required");
    if (queries.empty())
    {
        return {};
    }
    u32 max_n = 0;
    for (const auto &[n, k] : queries)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (n >= Mod)
        {
            throw std::out_of_range("binomial_prefix_sums: n must be below Mod");
        }
#endif
        max_n = std::max(max_n, n);
    }
    const auto table_size = static_cast<std::size_t>(max_n) + 1;
    std::vector<u32> powers_of_two(table_size, 1);
    for (std::size_t i = 1; i < table_size; ++i)
    {
        powers_of_two[i] = Arithmetic::add(powers_of_two[i - 1], powers_of_two[i - 1]);
    }

    struct Query
    {
        std::size_t input_index;
        std::uint64_t sort_key;
    };
    const auto block_size = std::max(u32{1}, static_cast<u32>(max_n / std::sqrt(static_cast<double>(queries.size()))));
    std::vector<u32> result(queries.size());
    std::vector<Query> ordered;
    ordered.reserve(queries.size());
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        const auto [n, k] = queries[i];
        if (k >= n)
        {
            result[i] = powers_of_two[n];
            continue;
        }
        const bool reflected = k > n - 1 - k;
        const auto bound = reflected ? n - 1 - k : k;
        if (bound == 0)
        {
            result[i] = reflected ? Arithmetic::subtract(powers_of_two[n], 1) : 1;
            continue;
        }
        const auto block = n / block_size;
        const auto order_k = (block & 1u) == 0 ? bound : max_n - bound;
        const auto key = static_cast<std::uint64_t>(block) * table_size + order_k;
        ordered.push_back({i, key});
    }
    if (ordered.empty())
    {
        return result;
    }
    const auto before = [](const Query &left, const Query &right) { return left.sort_key < right.sort_key; };
    if (!std::is_sorted(ordered.begin(), ordered.end(), before))
    {
        if (ordered.size() < 4096)
        {
            std::sort(ordered.begin(), ordered.end(), before);
        }
        else
        {
            // 大量の問い合わせは11ビットずつ安定に並べる。最後の桁は最上位ビットまで。
            auto remaining = std::max_element(ordered.begin(), ordered.end(), before)->sort_key;
            std::vector<Query> buffer(ordered.size());
            for (unsigned shift = 0; remaining != 0; remaining >>= 11, shift += 11)
            {
                std::size_t offsets[2048]{};
                const auto digit = [shift](const Query &q) { return (q.sort_key >> shift) & 2047; };
                for (const auto &q : ordered)
                {
                    ++offsets[digit(q)];
                }
                std::size_t start = 0;
                for (auto &offset : offsets)
                {
                    const auto count = offset;
                    offset = start;
                    start += count;
                }
                for (const auto &q : ordered)
                {
                    buffer[offsets[digit(q)]++] = q;
                }
                ordered.swap(buffer);
            }
        }
    }

    // scaled[i] = i! / 2^i。通常の階乗は最後の値だけを逆階乗の初期化に使う。
    constexpr u32 half = Mod / 2 + 1;
    std::vector<u32> scaled(table_size, 1), inverse(table_size);
    u32 scale = 1, factorial = 1;
    for (u32 i = 1; i <= max_n; ++i)
    {
        scale = Arithmetic::multiply(scale, half);
        factorial = Arithmetic::multiply(factorial, i);
        scaled[i] = Arithmetic::multiply(factorial, scale);
    }
    inverse[max_n] = Arithmetic::invert(factorial);
    for (u32 i = max_n; i > 0; --i)
    {
        inverse[i - 1] = Arithmetic::multiply(inverse[i], i);
    }

    u32 n = 0, k = 0, sum = 1, value = 1;
    u32 prev_n = 0, prev_k = 0, prev_sum = 1;
    for (const auto &query : ordered)
    {
        const auto [target_n, original_k] = queries[query.input_index];
        const auto target_k = std::min(original_k, target_n - 1 - original_k);
        if (target_n == n && target_k == k)
        {
            result[query.input_index] = original_k != k ? Arithmetic::subtract(powers_of_two[n], value) : value;
            continue;
        }
        // 行を交互に訪れる場合、二つ前の行から横に進む方が短ければ再利用する。
        const bool reuse = prev_n == target_n &&
            std::max(prev_k, target_k) - std::min(prev_k, target_k) < std::max(n, target_n) - std::min(n, target_n);
        const auto last_n = n, last_k = k, last_sum = sum;
        if (reuse)
        {
            n = prev_n;
            k = prev_k;
            sum = prev_sum;
        }
        prev_n = last_n;
        prev_k = last_k;
        prev_sum = last_sum;
        // sum = S(n,k) / 2^n。n を増やしてから k を動かし、最後に n を減らす。
        const auto top = std::max(n, target_n);
        const auto move_n = [&](u32 first, u32 end)
        {
            const auto delta = Arithmetic::template sum_products<false>(
                scaled.data() + first, inverse.data() + (first - k), end - first);
            return Arithmetic::multiply(delta, Arithmetic::multiply(half, inverse[k]));
        };
        if (n < top)
        {
            sum = Arithmetic::subtract(sum, move_n(n, top));
        }
        if (k != target_k)
        {
            const auto [low, high] = std::minmax(k, target_k);
            const auto delta = Arithmetic::template sum_products<true>(
                inverse.data() + (low + 1), inverse.data() + (top - low - 1), high - low);
            const auto change = Arithmetic::multiply(delta, scaled[top]);
            sum = k < target_k ? Arithmetic::add(sum, change) : Arithmetic::subtract(sum, change);
            k = target_k;
        }
        if (target_n < top)
        {
            sum = Arithmetic::add(sum, move_n(target_n, top));
        }
        n = target_n;
        value = Arithmetic::multiply(sum, powers_of_two[n]);
        result[query.input_index] = original_k != target_k ? Arithmetic::subtract(powers_of_two[n], value) : value;
    }
    return result;
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
