// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Combination/Binomial_Prefix_Sum.cpp"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

namespace
{
template <std::uint32_t Mod>
void CheckPascal(std::uint32_t limit)
{
    std::vector<std::vector<std::uint32_t>> sums;
    auto row = std::vector<std::uint32_t>(limit + 1);
    row[0] = 1;
    for (std::uint32_t n = 0; n <= limit; ++n)
    {
        for (std::uint32_t k = n; k > 0; --k)
        {
            row[k] = (std::uint64_t{row[k]} + row[k - 1]) % Mod;
        }
        auto &prefix = sums.emplace_back(n + 1);
        prefix[0] = 1;
        for (std::uint32_t k = 1; k <= n; ++k)
        {
            prefix[k] = (std::uint64_t{prefix[k - 1]} + row[k]) % Mod;
        }
    }
    std::vector<std::pair<std::uint32_t, std::uint32_t>> queries;
    for (std::uint32_t n = 0; n <= limit; ++n)
    {
        for (std::uint32_t k = 0; k <= n + 2; ++k)
        {
            queries.emplace_back(n, k);
        }
    }
    // 同じ行で一括加算の境界をまたぎ、対称な位置にも戻る。
    if (limit >= 140)
    {
        for (const unsigned step : {15u, 16u, 17u, 32u})
        {
            const std::vector<std::pair<std::uint32_t, std::uint32_t>> jumps{
                {140, step}, {140, 2 * step}, {140, 139 - step}, {140, 139 - 2 * step}};
            const auto values = sirkit::binomial_prefix_sums<Mod>(jumps);
            for (std::size_t i = 0; i < jumps.size(); ++i)
            {
                assert(values[i] == sums[140][jumps[i].second]);
            }
        }
    }
    if (limit == 180)
    {
        // 複数の行を往復し、二つ前の結果を使う場合と直前の方が近い場合を混ぜる。
        const std::vector<std::pair<std::uint32_t, std::uint32_t>> zigzag{
            {180, 1}, {130, 2}, {145, 3}, {130, 4}, {145, 5}, {130, 48}, {145, 49}, {130, 50}};
        const auto values = sirkit::binomial_prefix_sums<Mod>(zigzag);
        for (std::size_t i = 0; i < zigzag.size(); ++i)
        {
            assert(values[i] == sums[zigzag[i].first][zigzag[i].second]);
        }
    }
    std::mt19937 random(82373);
    std::shuffle(queries.begin(), queries.end(), random);
    const auto answers = sirkit::binomial_prefix_sums<Mod>(queries);
    assert(answers.size() == queries.size());
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        const auto [n, k] = queries[i];
        assert(answers[i] == sums[n][std::min(n, k)]);
    }
}
}

int main()
{
    // 切り替え、8項の端数、64項ずつの上位・下位集計を両方向で確認する。
    using Arithmetic = sirkit::detail::BinomialPrefixArithmetic<998244353>;
    const std::vector<std::uint32_t> large(1025, 998244352);
    for (unsigned len : {1u, 15u, 16u, 31u, 32u, 33u, 39u, 40u, 63u, 64u, 65u, 127u, 128u, 1025u})
    {
        assert(Arithmetic::sum_products<false>(large.data(), large.data(), len) == len);
        assert(Arithmetic::sum_products<true>(large.data(), large.data() + len - 1, len) == len);
    }
    assert(sirkit::binomial_prefix_sums({}).empty());
    CheckPascal<3>(2);
    CheckPascal<101>(70);
    CheckPascal<101>(100);
    CheckPascal<998244353>(180);
    CheckPascal<4294967291u>(180);
    const std::vector<std::pair<std::uint32_t, std::uint32_t>> odd_half{{8, 2}, {7, 1}};
    assert((sirkit::binomial_prefix_sums<11>(odd_half) == std::vector<std::uint32_t>{4, 8}));
    // 少数の問い合わせで幅の広いブロックに入り、nが前後に動く。
    const std::vector<std::pair<std::uint32_t, std::uint32_t>> sparse{{50, 1}, {49, 2}, {132, 0}, {120, 2}, {111, 1}, {120, 119}};
    const auto result = sirkit::binomial_prefix_sums(sparse);
    assert(result[0] == 51);
    assert(result[1] == 1226);
    assert(result[2] == 1);
    assert(result[3] == 7261);
    assert(result[4] == 112);
    std::uint64_t power = 1;
    for (int i = 0; i < 120; ++i)
    {
        power = (2 * power) % 998244353;
    }
    assert(result[5] == (power + 998244352) % 998244353);
#ifndef SKIP_RUNTIME_CHECKS
    const std::vector<std::pair<std::uint32_t, std::uint32_t>> invalid{{7, 0}};
    try
    {
        static_cast<void>(sirkit::binomial_prefix_sums<7>(invalid));
        assert(false);
    }
    catch (const std::out_of_range &)
    {
    }
#endif
}
