// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_LCS_AUTOMATON_DEFINED
#include "../../../String/LCS_Automaton.cpp"
#endif
#ifndef SIRKIT_MOD_INT_DEFINED
#include "../../../Math/ModInt.cpp"
#endif
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using Machine = sirkit::LCSAutomaton;
using Mask = Machine::Mask;
using Counts = std::vector<std::uint64_t>;

template <class Exception, class Operation>
void check_error(Operation operation)
{
    try
    {
        operation();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

// 整数のDP表を1行ずつ更新し、各接頭辞のLCS長を得る。
using Row = std::array<int, 65>;

Row extend(const Row &row, std::string_view pattern, char c)
{
    Row next{};
    for (std::size_t j = 0; j < pattern.size(); ++j)
    {
        next[j + 1] = std::max({next[j], row[j + 1], row[j] + (pattern[j] == c)});
    }
    return next;
}

Mask encode(const Row &row, std::size_t size)
{
    Mask mask = 0;
    for (std::size_t i = 0; i < size; ++i)
    {
        if (row[i] != row[i + 1])
        {
            mask |= Mask{1} << i;
        }
    }
    return mask;
}

void check_table(std::string_view pattern, std::string_view alphabet)
{
    const Machine machine(pattern);
    const auto table = machine.reachable(alphabet);
    const std::set<char> unique(alphabet.begin(), alphabet.end());
    const auto size = pattern.size();
    std::set<Mask> masks;
    std::vector<bool> seen(table.size());
    std::vector<std::size_t> queue{0};
    seen[0] = true;
    assert(table.mask(0) == machine.start());
    for (std::size_t front = 0; front < queue.size(); ++front)
    {
        const auto id = queue[front];
        const auto mask = table.mask(id);
        assert(masks.insert(mask).second);
        Row row{};
        for (std::size_t j = 0; j < size; ++j)
        {
            row[j + 1] = row[j] + ((mask >> j) & 1);
        }
        assert(row[size] == table.length(id));
        std::map<std::size_t, int> expected, actual;
        for (const char c : unique)
        {
            const auto to = table.step(id, c);
            assert(to < table.size());
            assert(table.mask(to) == encode(extend(row, pattern, c), size));
            assert(table.mask(to) == machine.step(mask, c));
            ++expected[to];
            if (!seen[to])
            {
                queue.push_back(to);
                seen[to] = true;
            }
        }
        for (const auto edge : table.transitions(id))
        {
            assert(actual.emplace(edge.to, edge.multiplicity).second);
        }
        assert(actual == expected);
    }
    assert(queue.size() == table.size());
    assert(machine.reachable(alphabet, table.size()).size() == table.size());
    check_error<std::length_error>([&] { (void)machine.reachable(alphabet, table.size() - 1); });
}

// 小さい固定文字列を全列挙し、各長さで生成できる語を1個ずつ数える。
void enumerate()
{
    for (std::size_t n = 0; n <= 6; ++n)
    {
        for (unsigned bits = 0; bits < (1U << n); ++bits)
        {
            std::string pattern(n, 'a');
            for (std::size_t i = 0; i < n; ++i)
            {
                if (bits >> i & 1U)
                {
                    pattern[i] = 'b';
                }
            }
            check_table(pattern, "cabca");
            const auto table = Machine(pattern).reachable("bcaba");
            std::vector<Row> rows(1);
            for (int m = 0; m <= 5; ++m)
            {
                Counts expected(n + 1);
                std::vector<Row> next;
                for (const auto &row : rows)
                {
                    ++expected[row[n]];
                    for (const char c : std::string_view("abc"))
                    {
                        next.push_back(extend(row, pattern, c));
                    }
                }
                assert(table.distribution<std::uint64_t>(m) == expected);
                const auto remainders = table.distribution<sirkit::StaticModInt<7>>(m);
                for (std::size_t i = 0; i <= n; ++i)
                {
                    assert(remainders[i].val() == static_cast<int>(expected[i] % 7));
                }
                rows.swap(next);
            }
        }
    }
}

void streamed_input()
{
    std::mt19937_64 rng(391);
    for (std::size_t n = 0; n <= 64; ++n)
    {
        for (const int alphabet : {1, 2, 4, 17, 256})
        {
            std::string pattern(n, '\0'), text(83, '\0');
            for (auto &c : pattern)
            {
                c = static_cast<char>(rng() % alphabet);
            }
            for (auto &c : text)
            {
                c = static_cast<char>(rng() % alphabet);
            }
            const Machine machine(pattern);
            assert(machine.size() == n);
            Mask mask = machine.start();
            Row row{};
            for (const char c : text)
            {
                mask = machine.step(mask, c);
                row = extend(row, pattern, c);
                assert(mask == encode(row, n) && machine.length(mask) == row[n]);
                for (std::size_t end = 0; end <= n; ++end)
                {
                    assert(machine.prefix_length(mask, end) == row[end]);
                }
            }
            for (std::size_t k = 0; k <= text.size(); ++k)
            {
                const std::string_view view(text);
                const auto state = machine.advance(machine.start(), view.substr(0, k));
                assert(machine.advance(state, view.substr(k)) == mask);
            }
        }
    }
}

template <class Count>
void empty_counts(const Machine::Table &no_choices, const Machine::Table &moved_from)
{
    assert(no_choices.distribution<Count>(0) == std::vector<Count>{Count{1}});
    assert(no_choices.distribution<Count>(1) == std::vector<Count>{Count{}});
    assert(moved_from.distribution<Count>(3) == std::vector<Count>(5));
}

void boundaries()
{
    check_error<std::length_error>([] { Machine too_long(std::string(65, 'x')); });
    const Machine empty("");
    assert(empty.advance(0, "ab") == 0);
    const auto no_choices = empty.reachable("", 1);
    assert(no_choices.size() == 1 && no_choices.transitions(0).empty());
    assert(no_choices.distribution<std::uint64_t>(0) == Counts{1});
    assert(no_choices.distribution<std::uint64_t>(3) == Counts{0});
    check_table("abracadabra", "");
    check_table("mississippi", "pis");
    check_table("abcdef", "fedcba");
    check_table("abaabbabaabb", "ab");
    check_table("ababababababab", "b");
    check_table("ababababab", "ab");
    check_table("abababababa", "ba");
    check_table("cabbage", "beg");
    check_table("axaxaxaxbybybyby", "ab");
    check_table(std::string(32, 'a') + std::string(2, 'b'), "ab");
    assert(Machine("aa").length(2) == 1);

    std::string bytes;
    for (int i = 0; i < 256; ++i)
    {
        bytes.push_back(static_cast<char>(i));
    }
    const std::string pattern(64, bytes.back());
    const Machine repeated(pattern);
    assert(repeated.advance(0, pattern) == std::numeric_limits<Mask>::max());
    assert(repeated.prefix_length(repeated.advance(0, pattern), 64) == 64);
    check_table(pattern, bytes + bytes);
    const auto unary = repeated.reachable(bytes, 65);
    assert(unary.size() == 65);
    assert(unary.transitions(64).size() == 1 && unary.transitions(64)[0].multiplicity == 256);
    const auto counts = unary.distribution<std::uint64_t>(2);
    assert(counts[0] == 255 * 255 && counts[1] == 2 * 255 && counts[2] == 1);

    const auto distinct = bytes.substr(0, 64);
    check_table(distinct, std::string{distinct.back(), distinct.front(), bytes.back()});
    check_error<std::length_error>([&] { (void)Machine(distinct).reachable(bytes, 64); });
    check_error<std::length_error>([&] { (void)Machine(distinct).reachable(bytes); });
    check_error<std::length_error>([&] { (void)empty.reachable(bytes, 0); });
    check_error<std::length_error>([] { (void)Machine("aaaaaaaabbbbbbbb").reachable("ab", 128); });
    check_error<std::length_error>([] { (void)Machine("aaaaaaaabbbbbbbba").reachable("ab", 128); });
    const Machine machine("abac");
    for (const auto length : {255, 256, 257, 511, 512, 513})
    {
        const std::string filler(length, 'z');
        assert(machine.advance(0, filler) == 0);
        assert(machine.advance(0, filler + "abac") == 15);
        assert(machine.advance(0, "abac" + filler) == 15);
    }
    auto source = machine.reachable("cab");
    const auto dynamic = source.distribution<sirkit::ModInt>(100);
    const auto fixed = source.distribution<sirkit::ModInt998244353>(100);
    sirkit::ModInt998244353 sum = 0;
    for (std::size_t i = 0; i < fixed.size(); ++i)
    {
        assert(dynamic[i].val() == fixed[i].val());
        sum += fixed[i];
    }
    assert(sum == sirkit::ModInt998244353(3).pow(100));
    const auto copy = source;
    const auto moved = std::move(source);
    assert(copy.distribution<std::uint64_t>(13) == moved.distribution<std::uint64_t>(13));
    if (source.size() == 0)
    {
        empty_counts<std::uint64_t>(no_choices, source);
        empty_counts<sirkit::ModInt>(no_choices, source);
        empty_counts<sirkit::ModInt998244353>(no_choices, source);
        empty_counts<sirkit::StaticModInt<7>>(no_choices, source);
    }

#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::out_of_range>([&] { (void)empty.step(1, 'a'); });
    check_error<std::out_of_range>([&] { (void)machine.advance(16, ""); });
    check_error<std::out_of_range>([&] { (void)machine.length(16); });
    check_error<std::out_of_range>([&] { (void)machine.prefix_length(0, 5); });
    check_error<std::out_of_range>([&] { (void)machine.prefix_length(16, 0); });
    check_error<std::out_of_range>([&] { (void)copy.mask(copy.size()); });
    check_error<std::out_of_range>([&] { (void)copy.step(copy.size(), 'a'); });
    check_error<std::out_of_range>([&] { (void)copy.transitions(copy.size()); });
    check_error<std::invalid_argument>([&] { (void)copy.step(0, 'x'); });
#endif
}
} // namespace

int main()
{
    boundaries();
    streamed_input();
    enumerate();
}
