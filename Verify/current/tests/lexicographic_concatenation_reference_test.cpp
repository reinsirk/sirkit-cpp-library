// SPDX-License-Identifier: CC0-1.0
#include "String/Lexicographic_Concatenation.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <limits>
#include <numeric>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
std::string concatenate(std::span<const std::string_view> words, std::span<const std::size_t> order)
{
    std::string result;
    for (const auto i : order)
    {
        result.append(words[i]);
    }
    return result;
}

void check(std::span<const std::string_view> words)
{
    std::vector<std::string> expected;
    std::vector<std::size_t> order(words.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    do
    {
        expected.push_back(concatenate(words, order));
    } while (std::next_permutation(order.begin(), order.end()));
    std::sort(expected.begin(), expected.end());
    const auto actual_order = sirkit::lexicographic_concatenation_order(words);
    assert(std::is_permutation(actual_order.begin(), actual_order.end(), order.begin(), order.end()));
    assert(concatenate(words, actual_order) == expected.front());
    const auto second = sirkit::second_lexicographic_concatenation(words);
    if (expected.size() >= 2)
    {
        assert(second && *second == expected[1]);
    }
    else
    {
        assert(!second);
    }
}

// 比較のたびに両方の連結を作り、最小順列の全ての隣接交換を試す。
void check_many(const std::vector<std::string> &storage)
{
    const std::vector<std::string_view> words(storage.begin(), storage.end());
    std::vector<std::size_t> expected(words.size());
    std::iota(expected.begin(), expected.end(), std::size_t{0});
    std::stable_sort(expected.begin(), expected.end(), [&](std::size_t i, std::size_t j)
                     {
                         const auto &a = storage[i], &b = storage[j];
                         if (a.empty() || b.empty())
                         {
                             return a.empty() && !b.empty();
                         }
                         return a + b < b + a;
                     });
    const auto actual = sirkit::lexicographic_concatenation_order(words);
    assert(std::is_permutation(actual.begin(), actual.end(), expected.begin(), expected.end()));
    assert(concatenate(words, actual) == concatenate(words, expected));

    std::optional<std::string> second;
    for (std::size_t i = 1; i < expected.size(); ++i)
    {
        std::swap(expected[i - 1], expected[i]);
        const auto candidate = concatenate(words, expected);
        if (!second || candidate < *second)
        {
            second = candidate;
        }
        std::swap(expected[i - 1], expected[i]);
    }
    assert(sirkit::second_lexicographic_concatenation(words) == second);
}

void check_periodic_groups()
{
    std::vector<std::string> words;
    for (unsigned int i = 0; i < 256; ++i)
    {
        words.emplace_back(1, static_cast<char>(i * 73));
    }
    check_many(words);
    words.push_back(words.front());
    check_many(words);

    // 全ての語が最初の4バイトを共有する。周期2の語と周期7の語は
    // 7バイト目まで一致するが、8バイト目で初めて異なる。
    words.clear();
    for (int i = 0; i < 32; ++i)
    {
        words.emplace_back("ab");
        words.emplace_back("abababa");
        words.emplace_back("abababab");
        words.emplace_back("abababac");
    }
    check_many(words);
    words.emplace_back();
    check_many(words);

    words.assign(80, "");
    words[7] = "z";
    check_many(words);
    words[32] = "a";
    check_many(words);

    // 同じ先頭バイトからさらに分割し、長い共通部分と短い同値類を混ぜる。
    words.clear();
    for (int i = 0; i < 90; ++i)
    {
        const auto prefix = std::string(137, 'q');
        words.push_back(prefix + static_cast<char>((31 * i) % 97));
    }
    check_many(words);
    words.push_back(std::string(137, 'q'));
    words.push_back("q");
    check_many(words);
    std::reverse(words.begin(), words.end());
    check_many(words);

    words.clear();
    for (int i = 0; i < 64; ++i)
    {
        words.emplace_back(i % 2 == 0 ? "aba" : "abc");
        words.emplace_back(i % 3 == 0 ? "ab" : "ac");
    }
    check_many(words);
    words.clear();
    for (int i = 0; i < 64; ++i)
    {
        words.push_back("x" + std::to_string((23 * i) % 64));
    }
    check_many(words);
}
}

int main()
{
    check_periodic_groups();
    check({});
    check(std::array<std::string_view, 3>{"a", "ac", "c"});
    check(std::array<std::string_view, 3>{"z", "b", "a"});
    check(std::array<std::string_view, 3>{std::string_view{}, "a", "b"});
    check(std::array<std::string_view, 1>{"k"});
    check(std::array<std::string_view, 2>{"ab", "a"});
    check(std::array<std::string_view, 2>{"a", "ab"});
    check(std::array<std::string_view, 3>{"", "", ""});
    check(std::array<std::string_view, 3>{"abc", "ac", "ahc"});
    check(std::array<std::string_view, 3>{"a", "aab", "b"});
    check(std::array<std::string_view, 4>{"c", "b", "a", "d"});
    check(std::array<std::string_view, 4>{"", "b", "a", "a"});
    check(std::array<std::string_view, 3>{"xxy", "xxyxxy", "z"});
    const std::string high{static_cast<char>(255), '\0'};
    check(std::array<std::string_view, 3>{high, "x", std::string_view(high).substr(1)});
    const std::array<std::string_view, 9> choices{"", "a", "b", "aa", "ab", "ba", "bb", "aba", "aaa"};
    for (const auto a : choices)
    {
        for (const auto b : choices)
        {
            for (const auto c : choices)
            {
                for (const auto d : choices)
                {
                    check(std::array{a, b, c, d});
                }
            }
        }
    }

    std::mt19937 random(434);
    for (int test = 0; test < 500; ++test)
    {
        std::vector<std::string> words(random() % 7);
        std::vector<std::string_view> view;
        for (auto &word : words)
        {
            for (std::size_t i = 0, length = random() % 6; i < length; ++i)
            {
                word.push_back(static_cast<char>('a' + random() % 3));
            }
            view.push_back(word);
        }
        check(view);
    }

    constexpr auto limit = static_cast<std::size_t>(std::numeric_limits<int>::max()) - 2;
    assert(sirkit::detail::ExtendConcatenationLength(limit - 1, 1) == limit);
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        (void)sirkit::detail::ExtendConcatenationLength(limit, 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
#endif
}
