// SPDX-License-Identifier: CC0-1.0
#include "../../../String/Balanced_Pivot_Subsequence.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace
{
int allocations_before_failure = -1;
}

void *operator new(std::size_t size)
{
    if (allocations_before_failure >= 0 && allocations_before_failure-- == 0)
    {
        throw std::bad_alloc();
    }
    if (auto *const buffer = std::malloc(size == 0 ? 1 : size))
    {
        return buffer;
    }
    throw std::bad_alloc();
}

[[gnu::noinline]] void operator delete(void *pointer) noexcept
{
    std::free(pointer);
}

[[gnu::noinline]] void operator delete(void *pointer, std::size_t) noexcept
{
    std::free(pointer);
}

using Result = sirkit::BalancedPivotSubsequenceResult;
using Index = sirkit::BalancedPivotSubsequenceIndex;

std::optional<Result> brute(std::string_view text, std::size_t left, std::size_t right,
                            std::array<char, 3> pattern)
{
    std::optional<Result> result;
    for (std::size_t pivot = left; pivot < right; ++pivot)
    {
        if (text[pivot] != pattern[1])
        {
            continue;
        }
        const auto first = text.substr(left, pivot - left);
        const auto last = text.substr(pivot + 1, right - pivot - 1);
        const auto before = std::ranges::count(first, pattern[0]);
        const auto after = std::ranges::count(last, pattern[2]);
        const auto pairs = static_cast<std::size_t>(std::min(before, after));
        if (!result || pairs > result->pairs)
        {
            result = Result{pivot, pairs};
        }
    }
    return result;
}

void expect_result(const std::optional<Result> &result, std::size_t pivot, std::size_t pairs)
{
    assert(result && result->pivot == pivot && result->pairs == pairs && result->length() == 2 * pairs + 1);
}

#ifndef SKIP_RUNTIME_CHECKS
void expect_bad_range(const Index &index, std::size_t left, std::size_t right)
{
    bool caught = false;
    try
    {
        static_cast<void>(index.query(left, right));
    }
    catch (const std::out_of_range &)
    {
        caught = true;
    }
    assert(caught);
}
#endif

void boundary_cases()
{
    Index empty("", 'a', '/', 'b');
    assert(empty.size() == 0 && !empty.query(0, 0));
    const Index no_pivot("aaaabbb", 'a', '/', 'b');
    assert(!no_pivot.query(0, 7));
    const Index only_left("aaa///", 'a', '/', 'b');
    expect_result(only_left.query(0, 6), 3, 0);
    const Index only_right("///bbb", 'a', '/', 'b');
    expect_result(only_right.query(0, 6), 0, 0);
    const Index tie("aa////bb", 'a', '/', 'b');
    expect_result(tie.query(0, 8), 2, 2);
    expect_result(tie.query(3, 4), 3, 0);
    assert(!tie.query(3, 3));

    const Index common("aaaaa", 'a', 'a', 'a');
    expect_result(common.query(0, 5), 2, 2);
    expect_result(common.query(0, 4), 1, 1);
    const std::string binary{'\0', 'x', '\0', static_cast<char>(255)};
    const Index bytes(binary, '\0', 'x', static_cast<char>(255));
    expect_result(bytes.query(0, 4), 1, 1);

    Index movable = tie;
    const Index moved(std::move(movable));
    assert(moved.size() == tie.size());
    expect_result(moved.query(0, 8), 2, 2);
    assert(movable.size() == 0 && !movable.query(0, 0));
    movable = moved;
    expect_result(movable.query(0, 8), 2, 2);

#ifndef SKIP_RUNTIME_CHECKS
    expect_bad_range(empty, 0, 1);
    expect_bad_range(tie, 5, 4);
    expect_bad_range(tie, 0, 9);
#endif
}

void failed_copy_assignment()
{
    Index original("a/a/bb", 'a', '/', 'b');
    const Index other(std::string(1200, '/'), 'a', '/', 'b');
    allocations_before_failure = 1;
    bool rejected = false;
    try
    {
        original = other;
    }
    catch (const std::bad_alloc &)
    {
        rejected = true;
    }
    allocations_before_failure = -1;

    assert(rejected && original.size() == 6);
    expect_result(original.query(0, 6), 3, 2);
}

void compare_interval(const Index &index, std::string_view text, std::array<char, 3> pattern,
                      std::size_t left, std::size_t right)
{
    const auto expected = brute(text, left, right, pattern);
    const auto result = index.query(left, right);
    if (expected)
    {
        expect_result(result, expected->pivot, expected->pairs);
    }
    else
    {
        assert(!result);
    }
}

void word_boundaries()
{
    // 同じ中央に対応する左文字がちょうど 64 個。しきい値を記す語もまたぐ。
    const std::string runs = std::string(64, 'a') + "b/" + std::string(64, 'b');
    const Index index(runs, 'a', '/', 'b');
    expect_result(index.query(0, runs.size()), 65, 64);
    expect_result(index.query(63, runs.size()), 65, 1);
    expect_result(index.query(64, runs.size()), 65, 0);
    assert(!index.query(0, 65));
    assert(!index.query(66, runs.size()));

    // 語末の中央を同じ位置の左文字や右文字として再利用してはいけない。
    for (const std::size_t n : {63, 64, 65, 127, 128, 129, 192})
    {
        const std::string repeated(n, 'x');
        const Index same(repeated, 'x', 'x', 'x');
        for (std::size_t l = 0; l <= n; ++l)
        {
            assert(!same.query(l, l));
            for (std::size_t r = l + 1; r <= n; ++r)
            {
                const auto pairs = (r - l - 1) / 2;
                expect_result(same.query(l, r), l + pairs, pairs);
            }
        }
    }
}

void byte_patterns()
{
    std::string bytes;
    for (int value = 0; value < 256; ++value)
    {
        bytes += static_cast<char>(value);
    }
    for (std::size_t i = 1; i + 1 < bytes.size(); ++i)
    {
        const Index index(bytes, bytes[i - 1], bytes[i], bytes[i + 1]);
        expect_result(index.query(0, bytes.size()), i, 1);
        assert(!index.query(0, i));
        assert(!index.query(i + 1, bytes.size()));
    }

    std::mt19937 random(1381299);
    for (int trial = 0; trial < 200; ++trial)
    {
        std::array<char, 3> pattern{};
        for (auto &c : pattern)
        {
            c = static_cast<char>(random() % 256);
        }
        if (trial % 3 == 0)
        {
            pattern[trial % 2 ? 0 : 2] = pattern[1];
        }
        if (trial % 5 == 0)
        {
            pattern[0] = pattern[2];
        }
        std::string text(65 + random() % 190, '\0');
        for (auto &c : text)
        {
            c = pattern[random() % 3];
        }
        const Index index(text, pattern[0], pattern[1], pattern[2]);
        for (int q = 0; q < 24; ++q)
        {
            const auto i = random() % (text.size() + 1);
            const auto j = random() % (text.size() + 1);
            compare_interval(index, text, pattern, std::min(i, j), std::max(i, j));
        }
    }
}

void randomized_cases()
{
    constexpr std::array<char, 4> alphabet{'a', 'b', '/', '\0'};
    std::mt19937 random(0xd123a9);
    for (int test = 0; test < 600; ++test)
    {
        std::string text(random() % 23, '\0');
        for (auto &byte : text)
        {
            byte = alphabet[random() % alphabet.size()];
        }
        std::array<char, 3> pattern{};
        for (auto &byte : pattern)
        {
            byte = alphabet[random() % alphabet.size()];
        }
        const Index index(text, pattern[0], pattern[1], pattern[2]);
        assert(index.size() == text.size());
        for (std::size_t l = 0; l <= text.size(); ++l)
        {
            for (std::size_t r = l; r <= text.size(); ++r)
            {
                compare_interval(index, text, pattern, l, r);
            }
        }
    }
}

int main()
{
    boundary_cases();
    word_boundaries();
    byte_patterns();
    randomized_cases();
    failed_copy_assignment();
}
