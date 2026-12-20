// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Summatory_Totient.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/summatory_totient.md
//
// API一覧
// summatory_totient(n,mod=998244353): φ(1)+…+φ(n)をmodで割った余り。n=0は0、mod>=1。
// φの線形篩と、同じfloor(n/i)をまとめた漸化式。O(n^(2/3))時間・O(n^(2/3))領域。
// 篩の添字は32ビットまで。必要な配列を確保できない場合は標準の例外。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUMMATORY_TOTIENT_DEFINED
#define SIRKIT_SUMMATORY_TOTIENT_DEFINED
namespace detail
{
inline std::uint64_t summatory_totient_limit(std::uint64_t n)
{
    std::uint64_t low = 0, high = std::uint64_t{1} << 22;
    while (high - low > 1)
    {
        const auto mid = (low + high) / 2;
        if (mid <= n / (mid * mid))
        {
            low = mid;
        }
        else
        {
            high = mid;
        }
    }
    const auto ceil_cube_root = low + (low * low * low != n);
    return std::min(n, ceil_cube_root * ceil_cube_root);
}

inline std::vector<std::uint32_t> summatory_totient_prefix(std::uint64_t limit, std::uint32_t mod)
{
    std::vector<std::uint32_t> prefix;
    const auto max_limit = std::min<std::uint64_t>(std::numeric_limits<std::uint32_t>::max(), prefix.max_size() - 1);
    if (limit > max_limit)
    {
        throw std::length_error("summatory_totient: table too large");
    }
    prefix.resize(static_cast<std::size_t>(limit) + 1);
    prefix[1] = 1;
    std::vector<std::uint32_t> primes;
    for (std::uint64_t i = 2; i <= limit; ++i)
    {
        if (prefix[i] == 0)
        {
            prefix[i] = static_cast<std::uint32_t>(i - 1);
            primes.push_back(static_cast<std::uint32_t>(i));
        }
        // 最小素因数は primes に含まれる。積の上限か最小素因数に到達したら止まる。
        for (std::size_t j = 0;; ++j)
        {
            const auto prime = primes[j];
            const auto next = i * prime;
            if (next > limit)
            {
                break;
            }
            if (i % prime == 0)
            {
                prefix[next] = prefix[i] * prime;
                break;
            }
            prefix[next] = prefix[i] * (prime - 1);
        }
    }
    // limit は32ビットなので、総和は limit*(limit+1)/2 以下で64ビットに収まる。
    std::uint64_t sum = 0;
    if (limit <= mod)
    {
        for (std::uint64_t i = 1; i <= limit; ++i)
        {
            sum += prefix[i];
            if (sum >= mod) sum -= mod;
            prefix[i] = static_cast<std::uint32_t>(sum);
        }
        return prefix;
    }
    for (std::uint64_t i = 1; i <= limit; ++i)
    {
        sum += prefix[i];
        prefix[i] = static_cast<std::uint32_t>(sum % mod);
    }
    return prefix;
}

inline std::uint64_t summatory_totient_triangle(std::uint64_t x, std::uint32_t mod)
{
    // modが偶数でもよいように、偶数側を先に整数として2で割る。
    const auto half = (x / 2 + (x & 1)) % mod;
    const auto odd = (x + ((x & 1) == 0)) % mod;
    return half * odd % mod;
}
} // namespace detail

[[nodiscard]] inline std::uint32_t summatory_totient(std::uint64_t n, std::uint32_t mod = 998244353)
{
    if (mod == 0)
    {
        throw std::invalid_argument("summatory_totient: modulus is zero");
    }
    if (n == 0 || mod == 1)
    {
        return 0;
    }

    const auto bound = detail::summatory_totient_limit(n);
    // k = ceil(cbrt(n)) が9以上なら k²/3 >= √n。従来の表サイズ上限も保つ。
    const auto limit = bound >= 81 && bound <= std::numeric_limits<std::uint32_t>::max()
                     ? bound / 3 : bound;
    const auto prefix = detail::summatory_totient_prefix(limit, mod);
    if (n == limit)
    {
        return prefix[n];
    }
    const auto count = n / (limit + 1);
    std::vector<std::uint32_t> large(static_cast<std::size_t>(count + 1));
    for (auto index = count; index != 0; --index)
    {
        const auto x = n / index;
        const auto triangle = detail::summatory_totient_triangle(x, mod);
        const auto subtract = [&](auto value) {
            using UInt = decltype(value);
            std::uint64_t sum = 0;
            UInt previous = value;
            UInt d = 2;
            for (;; ++d)
            {
                const auto q = value / d;
                if (q < d) break;
                // 小さい除数 d の項と、商が d-1 の区間を同じ除算で求める。
                // floor(floor(n/index)/d) = floor(n/(index*d))。
                sum += q <= limit ? prefix[q] : large[index * d];
                const auto width = previous - q;
                if constexpr (sizeof(UInt) == 4)
                {
                    // 全区間の項数は x-1。各項が32ビットなので最後にまとめて剰余を取れる。
                    sum += std::uint64_t{width} * prefix[d - 1];
                }
                else
                {
                    // x < 2^48 なので反復は 2^24 回未満。積を縮約すれば総和も64ビットに収まる。
                    sum += width % mod * prefix[d - 1] % mod;
                }
                previous = q;
            }
            const auto root = d - 1;
            sum += std::uint64_t{previous - root} * prefix[root];
            return sum % mod;
        };
        const auto terms = x <= std::numeric_limits<std::uint32_t>::max()
                         ? subtract(static_cast<std::uint32_t>(x)) : subtract(x);
        large[index] = static_cast<std::uint32_t>((triangle >= terms ? triangle : triangle + mod) - terms);
    }
    return large[1];
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
