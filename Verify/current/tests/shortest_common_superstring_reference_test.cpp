// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_SHORTEST_COMMON_SUPERSTRING_DEFINED
#include "../../../String/Shortest_Common_Superstring.cpp"
#endif
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
bool covers(std::string_view text, std::span<const std::string_view> words)
{
    return std::ranges::all_of(words, [&](std::string_view word)
                               {
                                   return text.contains(word);
                               });
}

void check(std::span<const std::string_view> words, std::size_t expected_length)
{
    const auto answer = sirkit::shortest_common_superstring(words);
    assert(answer.size() == expected_length);
    assert(sirkit::shortest_common_superstring_length(words) == expected_length);
    assert(covers(answer, words));
}

std::size_t brute_length(std::span<const std::string_view> words)
{
    std::size_t lower = 0, upper = 0;
    for (const auto word : words)
    {
        lower = std::max(lower, word.size());
        upper += word.size();
    }
    for (auto length = lower; length < upper; ++length)
    {
        std::string candidate(length, 'a');
        for (std::size_t mask = 0; mask < (std::size_t{1} << length); ++mask)
        {
            for (std::size_t i = 0; i < length; ++i)
            {
                candidate[i] = (mask >> i) & 1U ? 'b' : 'a';
            }
            if (covers(candidate, words))
            {
                return length;
            }
        }
    }
    return upper;
}

std::size_t permutation_length(std::vector<std::string_view> words)
{
    std::ranges::sort(words);
    auto best = std::numeric_limits<std::size_t>::max();
    do
    {
        std::string joined;
        for (const auto word : words)
        {
            if (joined.contains(word))
            {
                continue;
            }
            auto common = std::min(joined.size(), word.size());
            while (!joined.ends_with(word.substr(0, common)))
            {
                --common;
            }
            joined += word.substr(common);
        }
        best = std::min(best, joined.size());
    } while (std::next_permutation(words.begin(), words.end()));
    return best;
}

void check_chain(std::initializer_list<std::size_t> overlaps)
{
    // 隣接する2語だけが指定した長さで重なる。全ての重なりを使う順序は一通り。
    std::vector<std::string> runs{"a"};
    for (const auto length : overlaps)
    {
        runs.emplace_back(length, static_cast<char>('a' + runs.size()));
    }
    runs.emplace_back("z");
    std::vector<std::string> input;
    std::string expected = runs.front();
    for (std::size_t i = 1; i < runs.size(); ++i)
    {
        input.push_back(runs[i - 1] + runs[i]);
        expected += runs[i];
    }
    const std::vector<std::string_view> words(input.rbegin(), input.rend());
    assert(sirkit::shortest_common_superstring(words) == expected);
    assert(sirkit::shortest_common_superstring_length(words) == expected.size());
}

template <class Function>
void check_length_error(Function run)
{
    bool thrown = false;
    try
    {
        run();
    }
    catch (const std::length_error &)
    {
        thrown = true;
    }
    assert(thrown);
}
} // namespace

int main()
{
    using namespace std::string_view_literals;
    check({}, 0);
    check(std::array{""sv, ""sv}, 0);
    check(std::array{""sv, "abc"sv, "abc"sv, "bc"sv, "b"sv}, 3);
    check(std::array{"ab"sv, "bc"sv}, 3);
    check(std::array{"snuke"sv, "kensho"sv, "uk"sv}, 9);
    check(std::array{"abab"sv, "abba"sv, "abb"sv}, 6);
    check(std::array{"\0b"sv, "b\0"sv, ""sv}, 3);
    check(std::array{"annaaa"sv, "anana"sv, "nnaa"sv}, 10);
    check(std::array{"aca"sv, "aba"sv, "ada"sv}, 7);
    check(std::array{"yy"sv, "ab"sv, "ba"sv, "cd"sv, "bc"sv, "dc"sv, "zz"sv}, 10);
    check(std::array{"a"sv, "b"sv, "c"sv, "d"sv, "e"sv, "f"sv, "g"sv, "h"sv, "i"sv, "j"sv,
                     "k"sv, "l"sv, "m"sv, "n"sv, "o"sv, "p"sv, "q"sv, "r"sv, "st"sv, "tu"sv},
          21);
    std::string bytes;
    for (int i = 0; i < 256; ++i)
    {
        bytes += static_cast<char>(i);
    }
    const auto all = std::string_view(bytes);
    check(std::array{all.substr(0, 150), all.substr(113), all.substr(70, 32), "\xff"sv}, bytes.size());
    const std::string repeated(400, 'a');
    const auto short_head = std::string(31, 'a') + 'b';
    const auto long_head = std::string(40, 'a') + 'b';
    const auto inside = repeated + "bcd";
    check(std::array<std::string_view, 2>{repeated, short_head}, 401);
    check(std::array<std::string_view, 2>{repeated, long_head}, 401);
    check(std::array<std::string_view, 3>{long_head, inside, "bcd"}, inside.size());
    const auto head_b = std::string(80, 'a') + 'b';
    const auto head_c = std::string(80, 'a') + 'c';
    const auto head_d = std::string(80, 'a') + 'd';
    check(std::array<std::string_view, 3>{head_b, head_c, head_d}, 243);
    const auto tail_b = head_b + std::string(80, 'a');
    const auto tail_c = head_c + std::string(80, 'a');
    const auto tail_d = head_d + std::string(80, 'a');
    check(std::array<std::string_view, 3>{tail_b, tail_c, tail_d}, 323);
    const auto rare_b = "xb" + repeated;
    const auto rare_c = "xc" + repeated;
    check(std::array<std::string_view, 2>{rare_b, rare_c}, 804);
    std::mt19937 byte_random(843529);
    constexpr std::array<char, 5> kAlphabet{'a', 'b', '\0', '\x80', '\xff'};
    for (int trial = 0; trial < 96; ++trial)
    {
        std::vector<std::string> input(1 + byte_random() % 7);
        std::vector<std::string_view> words;
        for (auto &word : input)
        {
            word.resize(byte_random() % 9);
            for (auto &byte : word)
            {
                byte = kAlphabet[byte_random() % kAlphabet.size()];
            }
            words.push_back(word);
        }
        check(words, permutation_length(words));
    }

    // 得点幅と成分サイズの切り替えの両側。行内の差を使う場合は複数回の桁送りも確かめる。
    for (std::size_t w : {50, 51, 52, 13106, 13107, 13108})
    {
        check_chain({w, w, w, w, w, 1});
        check_chain({w, w, w, w, w, 1, w});
    }
    check_chain({254, 1});
    check_chain({255, 1});
    check_chain({65534, 1});
    check_chain({65535, 1});
    check_chain({51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 1});
    check_chain({13107, 13107, 13107, 13107, 13107, 13107, 13107, 13107, 13107, 13107, 13107, 1});

    std::mt19937 random(434950);
    for (int trial = 0; trial < 400; ++trial)
    {
        std::vector<std::string> input(random() % 6);
        std::vector<std::string_view> words;
        for (auto &word : input)
        {
            word.resize(random() % 5);
            for (auto &byte : word)
            {
                byte = random() % 2 == 0 ? 'a' : 'b';
            }
            words.push_back(word);
        }
        check(words, brute_length(words));
    }

    constexpr std::size_t kSize = 13, kRun = 500;
    std::array<std::string, kSize> input;
    std::array<std::string_view, kSize> words;
    for (std::size_t i = 0; i < kSize; ++i)
    {
        input[i] = std::string(kRun, static_cast<char>('a' + i)) + std::string(kRun, static_cast<char>('b' + i));
        words[i] = input[i];
    }
    std::ranges::reverse(words);
    check(words, (kSize + 1) * kRun);
    assert((sirkit::find_occurrences("ab", "") == std::vector<std::size_t>{0, 1, 2}));
    assert((sirkit::find_occurrences("abababaca", "ababaca") == std::vector<std::size_t>{2}));
    check_length_error([]
                       {
                           (void)sirkit::shortest_common_superstring(std::array<std::string_view, 21>{});
                       });
    check_length_error([]
                       {
                           (void)sirkit::shortest_common_superstring_length(std::array<std::string_view, 21>{});
                       });
    constexpr auto kMax = std::numeric_limits<std::uint32_t>::max();
    assert(sirkit::detail::superstring_add_length(kMax - 1, 1) == kMax);
    check_length_error([]
                       {
                           (void)sirkit::detail::superstring_add_length(std::numeric_limits<std::uint32_t>::max(), 1);
                       });
}
