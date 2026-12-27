// SPDX-License-Identifier: CC0-1.0
#include "../../../String/End_Edit_Dictionary.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
using Dictionary = sirkit::EndEditDictionary;
using Match = sirkit::EndEditMatch;
using Words = std::vector<std::string>;
using Cost = std::uint32_t;
constexpr Cost kMax = std::numeric_limits<Cost>::max();

std::optional<Match> reference(const Words &words, std::string_view query, Cost erase, Cost append)
{
    std::optional<Match> answer;
    for (std::size_t i = 0; i < words.size(); ++i)
    {
        const auto &word = words[i];
        std::size_t common = 0;
        while (common < query.size() && common < word.size() && query[common] == word[common])
        {
            ++common;
        }
        const auto distance = std::uint64_t(query.size() - common) * erase +
                              std::uint64_t(word.size() - common) * append;
        if (!answer || distance < answer->distance)
        {
            answer = Match{i, common, distance};
        }
    }
    return answer;
}

void check_small()
{
    // 2種類のバイトで長さ3以下の語を全列挙し、任意の3語を順に登録する。
    Words pool{""};
    for (int n = 1; n <= 3; ++n)
    {
        for (int mask = 0; mask < (1 << n); ++mask)
        {
            std::string word;
            for (int j = 0; j < n; ++j)
            {
                word += ((mask >> j) & 1) ? static_cast<char>(255) : '\0';
            }
            pool.push_back(word);
        }
    }
    for (const auto &a : pool)
    {
        for (const auto &b : pool)
        {
            for (const auto &c : pool)
            {
                Dictionary dict;
                Words words;
                for (const auto *w : {&a, &b, &c})
                {
                    assert(dict.nearest_then_insert(*w) == reference(words, *w, 1, 1));
                    words.push_back(*w);
                }
                for (const auto &q : pool)
                {
                    for (const auto &[e, p] : {std::pair<Cost, Cost>{1, 1}, std::pair<Cost, Cost>{kMax, 1}, std::pair<Cost, Cost>{1, kMax}})
                    {
                        assert(dict.nearest(q, e, p) == reference(words, q, e, p));
                    }
                }
            }
        }
    }
}

void check_branches()
{
    Dictionary dict;
    Words words;
    const auto add = [&](const std::string &word)
    {
        assert(dict.nearest(word) == reference(words, word, 1, 1));
        assert(dict.insert(word) == words.size());
        words.push_back(word);
        assert(dict.size() == words.size());
        assert(dict.nearest(word) == reference(words, word, 1, 1));
    };
    // 直接保持した子と、2段階の表で保持した子の両方で辺の途中を分割する。
    for (const auto *word : {"abcd", "xyz", "ab", "xzf", "efg", "ef", "efab", "efac", "efd", "efaa"})
    {
        add(word);
    }
    for (int i = 0; i < 256; ++i)
    {
        add(std::string(1, static_cast<char>(i)) + "abcd");
    }
    for (int i = 0; i < 256; ++i)
    {
        const auto first = std::string(1, static_cast<char>(i));
        add(first + "abx");
        add(first);
        add(first);
    }
    add("");
    add("");
    for (const auto &word : words)
    {
        assert(dict.nearest(word, kMax, kMax) == reference(words, word, kMax, kMax));
    }
}

void check_random()
{
    std::mt19937 rng(37711244);
    for (int trial = 0; trial < 120; ++trial)
    {
        const unsigned alphabet = 1U << (rng() % 9);
        Dictionary dict;
        Words words;
        for (int step = 0; step < 120; ++step)
        {
            std::string q;
            if (!words.empty() && rng() % 2)
            {
                q = words[rng() % words.size()];
                q.resize(rng() % (q.size() + 1));
            }
            const auto len = rng() % 25;
            for (unsigned i = 0; i < len; ++i)
            {
                q += static_cast<char>(rng() % alphabet);
            }
            const Cost e = step % 2 ? (rng() | 1U) : 1U;
            const Cost p = step % 2 ? (rng() | 1U) : 1U;
            const auto expected = reference(words, q, e, p);
            assert(dict.nearest(q, e, p) == expected);
            if (rng() % 2)
            {
                assert(dict.insert(q) == words.size());
            }
            else
            {
                assert(dict.nearest_then_insert(q, e, p) == expected);
            }
            words.push_back(q);
        }
    }
}

void check_ownership()
{
    Dictionary original;
    assert(original.empty() && !original.nearest(""));
    std::string word = "abcd";
    assert(original.insert(word) == 0);
    word[0] = 'z';
    assert(original.insert("") == 1);
    assert((original.nearest("abx") == Match{0, 2, 3}));
    assert(original.insert("abcd") == 2);
    assert((original.nearest("abcd") == Match{0, 4, 0}));
    original.insert("ef");
    original.insert("gh");
    auto copy = original;
    assert(copy.insert("abx") == 5);
    assert(original.size() == 5);
    assert((original.nearest("abx") == Match{0, 2, 3}));
    Dictionary assigned;
    assigned = copy;
    copy.clear();
    assert(copy.empty() && !copy.nearest("abx"));
    assert(copy.insert("") == 0 && copy.insert("abcd") == 1);
    assert((copy.nearest("abx") == Match{0, 0, 3}));
    Dictionary moved(std::move(assigned));
    assert(assigned.empty() && assigned.insert("x") == 0);
    assert((moved.nearest("abx") == Match{5, 3, 0}));
    original = std::move(moved);
    assert(moved.empty() && moved.insert("y") == 0);
    assert((original.nearest("abx") == Match{5, 3, 0}));
    assert((original.nearest("ef") == Match{3, 2, 0}));
    original.clear();
    assert(!original.nearest_then_insert("kitten"));
    assert(original.insert("k") == 1);
    assert((original.nearest("kite") == Match{1, 1, 3}));
    assert((original.nearest_then_insert("kite", 2, 1) == Match{0, 3, 5}));
}

void check_limits()
{
    constexpr auto limit = std::numeric_limits<std::int32_t>::max();
    assert(sirkit::detail::end_edit_size(limit - 1, 1) == limit);
    try
    {
        (void)sirkit::detail::end_edit_size(limit, 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
    Dictionary dict;
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        (void)dict.nearest("query", 0, 1);
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        (void)dict.nearest_then_insert("query", 1, 0);
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    assert(dict.empty());
#endif
    constexpr int n = 200000;
    std::string a(n, 'x'), b(n, 'y');
    assert(dict.insert(a) == 0);
    assert((dict.nearest(b, kMax, kMax) == Match{0, 0, std::uint64_t(2 * n) * kMax}));
    a.back() = 'y';
    assert((dict.nearest_then_insert(a, kMax, kMax) == Match{0, n - 1, std::uint64_t(2) * kMax}));
    assert((dict.nearest(a) == Match{1, n, 0}));
    dict.clear();
    for (int j = 0; j < 1200; ++j)
    {
        const auto prefix = std::string_view(a).substr(0, j);
        assert(dict.insert(prefix) == static_cast<std::size_t>(j));
    }
    assert((dict.nearest(a) == Match{1199, 1199, n - 1199}));
}
} // namespace

int main()
{
    check_small();
    check_branches();
    check_random();
    check_ownership();
    check_limits();
}
