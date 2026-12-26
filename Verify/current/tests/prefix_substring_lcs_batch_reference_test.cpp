// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_PREFIX_SUBSTRING_LCS_BATCH_DEFINED
#include "../../../String/Prefix_Substring_LCS_Batch.cpp"
#endif
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using Query = sirkit::PrefixSubstringLCSQuery;
using Queries = std::vector<Query>;

// 始点ごとに通常のLCSの表を作り、答えを元の照会順に照合する。
void compare(std::string_view s, std::string_view t, const Queries &queries)
{
    const auto result = sirkit::prefix_substring_lcs_batch(s, t, queries);
    assert(result.size() == queries.size());
    std::vector<std::vector<std::size_t>> starts(t.size() + 1);
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        starts[queries[i].b].push_back(i);
    }
    const auto pitch = t.size() + 1;
    std::vector<std::uint32_t> dp((s.size() + 1) * pitch);
    for (std::size_t b = 0; b < t.size() + 1; ++b)
    {
        if (starts[b].empty())
        {
            continue;
        }
        for (std::size_t i = 0; i < s.size(); ++i)
        {
            auto *row = dp.data() + i * pitch;
            for (std::size_t j = 0; j < t.size() - b; ++j)
            {
                row[pitch + j + 1] = s[i] == t[b + j] ? row[j] + 1 : std::max(row[pitch + j], row[j + 1]);
            }
        }
        for (const auto index : starts[b])
        {
            const auto query = queries[index];
            assert(result[index] == dp[query.a * pitch + query.c - b]);
        }
    }
}

std::string word(std::mt19937 &rng, std::size_t n, unsigned alphabet)
{
    std::string text(n, '\0');
    for (auto &byte : text)
    {
        byte = static_cast<char>(rng() % alphabet);
    }
    return text;
}

void boundaries(std::mt19937 &rng, std::uint32_t m, std::uint32_t n)
{
    const auto s = word(rng, m, 5);
    const auto t = word(rng, n + 9, 7);
    // 大きい方の文字列の前後を参照しない。左端がずれてもしきい値を正しく数える。
    constexpr std::uint32_t kLeft = 7;
    Queries queries{{0, 0, n}, {m, 0, 0}, {m, kLeft, kLeft + n}, {m, kLeft, kLeft + n}};
    for (int trial = 0; trial < 250; ++trial)
    {
        const auto a = static_cast<std::uint32_t>(rng() % (m + 1));
        const auto width = static_cast<std::uint32_t>(rng() % (n + 1));
        queries.push_back({a, kLeft, kLeft + width});
    }
    compare(s, t, queries);
    for (std::uint32_t b = 0; b < std::min(n, 40U); ++b)
    {
        queries.push_back({m, kLeft + b, kLeft + n});
    }
    for (const std::uint32_t b : {0, 1, 62, 63, 64, 65, 126, 127, 128, 129, 511, 512, 1023, 1024, 16383, 16384})
    {
        if (b >= n)
        {
            continue;
        }
        for (int trial = 0; trial < 100; ++trial)
        {
            const auto a = static_cast<std::uint32_t>(rng() % (m + 1));
            const auto width = static_cast<std::uint32_t>(rng() % (n - b + 1));
            queries.push_back({a, kLeft + b, kLeft + b + width});
        }
    }
    std::shuffle(queries.begin(), queries.end(), rng);
    compare(s, t, queries);
}
} // namespace

int main()
{
    assert(sirkit::detail::CompactBatchLCS(1024, UINT32_MAX));
    assert(!sirkit::detail::CompactBatchLCS(1025, 1));
    assert(!sirkit::detail::CompactBatchLCS(1024, std::uint64_t{UINT32_MAX} + 1));
    compare("", "", {});
    compare("", "", {{0, 0, 0}});
    compare("", "b", {{0, 0, 1}});
    compare("abc", "", {{1, 0, 0}, {3, 0, 0}});
    compare(std::string({'\0', static_cast<char>(0xff), 'A'}), std::string({static_cast<char>(0xff), '\0', 'A'}), {{2, 0, 3}, {3, 0, 1}, {3, 1, 3}, {1, 0, 2}});

#ifndef SKIP_RUNTIME_CHECKS
    for (const Query query : Queries{{4, 0, 0}, {0, 2, 1}, {0, 0, 4}, {0, UINT32_MAX, UINT32_MAX}, {UINT32_MAX, 1, 2}})
    {
        bool rejected = false;
        try
        {
            (void)sirkit::prefix_substring_lcs_batch("abc", "xyz", Queries{{2, 0, 3}, query});
        }
        catch (const std::out_of_range &)
        {
            rejected = true;
        }
        assert(rejected);
    }
#endif

    std::vector<std::string> words{""};
    for (std::size_t i = 0; i < words.size(); ++i)
    {
        if (words[i].size() < 4)
        {
            const auto text = words[i];
            words.push_back(text + 'a');
            words.push_back(text + 'b');
        }
    }
    for (const auto &s : words)
    {
        for (const auto &t : words)
        {
            Queries queries;
            for (std::uint32_t a = 0; a <= s.size(); ++a)
            {
                for (std::uint32_t b = 0; b <= t.size(); ++b)
                {
                    for (std::uint32_t c = b; c <= t.size(); ++c)
                    {
                        queries.push_back({a, b, c});
                    }
                }
            }
            compare(s, t, queries);
        }
    }

    // 5 × 15、7件の照会。56語まで全行保存、75語まで1行保存、76語からしきい値を使う。
    for (const std::uint32_t c : {6, 7})
    {
        compare("abcba", "abaaaaaccccdddx", {{5, 0, 15}, {2, 1, 15}, {3, 2, 15}, {5, 3, 15}, {4, 4, c}, {0, 1, 2}, {1, 7, 7}});
        compare("abcba", "abaaaaaccccdddx", {{5, 0, 15}, {2, 1, 15}, {3, 2, 15}, {5, 3, 15}, {4, 4, 15}, {2, 5, 15}, {1, 6, c}});
    }
    std::mt19937 rng(0xab051c5);
    for (const std::uint32_t n : {1, 63, 64, 65, 127, 128, 129, 1023, 1024, 1025})
    {
        boundaries(rng, 71, n);
        boundaries(rng, n, 84);
    }
    boundaries(rng, 9, 16385);
    for (std::uint32_t n : {1024, 1025})
    {
        Queries last_row;
        for (std::uint32_t b = 0; b < 40; ++b)
        {
            last_row.push_back({73, b, n});
        }
        compare(std::string(73, 'k'), std::string(n, 'k'), last_row);
    }
    for (int trial = 0; trial < 100; ++trial)
    {
        const auto m = static_cast<std::uint32_t>(rng() % 210 + 1);
        const auto n = static_cast<std::uint32_t>(rng() % 120 + 1);
        const auto s = word(rng, m, 1 + rng() % 9);
        const auto t = word(rng, n, 1 + rng() % 9);
        Queries queries;
        for (int i = 0; i < 85; ++i)
        {
            const auto a = static_cast<std::uint32_t>(rng() % (m + 1));
            const auto b = static_cast<std::uint32_t>(rng() % (n + 1));
            const auto c = static_cast<std::uint32_t>(b + rng() % (n - b + 1));
            queries.push_back({a, b, c});
        }
        compare(s, t, queries);
    }
    // 非一致文字を含む全行保存と、ワード境界をまたぐ繰り下がり。
    for (const auto c : {'a', 'b'})
    {
        const std::string s(193, 'a'), t(65, c);
        Queries many(300, Query{193, 0, 65});
        for (std::uint32_t a = 0; a <= 193; ++a)
        {
            many[a] = {a, 0, 65};
        }
        compare(s, t, many);
    }
    // 大きな幅の累計値が16ビットに収まる場合と収まらない場合。
    // 1行目は全文字が不一致なので、正のしきい値がちょうどn個残る。
    for (const std::uint32_t n : {65535U, 65536U})
    {
        compare("ab", std::string(n, 'b'), {{1, 0, n}, {2, 1, n}, {2, 2, n}, {1, n - 1, n}});
    }

    // 保存する表が16,384語を超える境界と、16ビットの累計値を使える文字列長の境界。
    for (const std::uint32_t m : {65536U, 65537U})
    {
        for (const std::uint32_t n : {16U, 17U})
        {
            Queries queries(2200, Query{m, 0, n});
            queries[0] = {1, 0, 1};
            queries[1] = {64, 0, n};
            queries[2] = {65, 0, n};
            compare(std::string(m, 'a'), std::string(n, 'a'), queries);
        }
    }

    // 4,096件を超えたら、先頭の1,024件から更新語数の下限を見積もる。
    // 始点を分散・集中させ、切り詰める前の幅と後の幅が異なる例も調べる。
    {
        const std::string s = "abcdadbcabccabda", t(110, 'a');
        Queries many(5000, Query{13, 7, 103});
        for (std::uint32_t b = 0; b < 96; ++b)
        {
            many[b] = {1 + b % 13, 7 + b, 103};
        }
        many[96] = {0, 0, 110};
        many[97] = {16, 110, 110};
        compare(s, t, many);
        compare(std::string(4097, 'a'), t, many);
        std::fill(many.begin(), many.end(), Query{13, 7, 103});
        many[0] = {12, 11, 70};
        compare(s, t, many);
        std::fill_n(many.begin(), 1024, Query{0, 0, 110});
        compare(s, t, many);
        many[0] = {13, 7, 103};
        compare(s, std::string(4097, 'a'), many);
#ifndef SKIP_RUNTIME_CHECKS
        for (const auto index : {0, 4999})
        {
            const auto old = many[index];
            many[index] = {UINT32_MAX, 1, UINT32_MAX};
            try
            {
                (void)sirkit::prefix_substring_lcs_batch(s, t, many);
                assert(false);
            }
            catch (const std::out_of_range &)
            {
            }
            many[index] = old;
        }
#endif
    }
}
