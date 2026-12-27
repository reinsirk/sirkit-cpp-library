// SPDX-License-Identifier: CC0-1.0
#include "../../../String/Inverse_Manacher.cpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <limits>
#include <map>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Row = std::vector<int>;
using Profile = std::pair<Row, Row>;
using sirkit::inverse_manacher;

Profile expand(const Row &s, bool use_odd, bool use_even)
{
    const int n = static_cast<int>(s.size());
    Row odd, even;
    for (int i = 0; i < n; ++i)
    {
        if (use_odd)
        {
            int r = 1;
            while (r <= i && i + r < n && s[i - r] == s[i + r])
            {
                ++r;
            }
            odd.push_back(r);
        }
        if (use_even)
        {
            int r = 0;
            while (r < i && i + r < n && s[i - 1 - r] == s[i + r])
            {
                ++r;
            }
            even.push_back(r);
        }
    }
    return {odd, even};
}

void exhaustive(int n, bool use_odd, bool use_even)
{
    // 値を初出順に0,1,...と振り直しても回文は変わらず、辞書順は大きくならない。
    // この形の列を辞書順に全列挙し、各半径列を初めて作った答えを記録する。
    std::map<Profile, Row> first;
    Row word(n);
    const auto enumerate = [&](const auto &self, int i, int unused) -> void
    {
        if (i == n)
        {
            first.try_emplace(expand(word, use_odd, use_even), word);
            return;
        }
        for (int value = 0; value <= unused; ++value)
        {
            word[i] = value;
            self(self, i + 1, std::max(value + 1, unused));
        }
    };
    enumerate(enumerate, 0, 0);

    // 上下限の間にあるすべての半径列を作り、不可能な組合せも調べる。
    Profile radii;
    auto &[odd, even] = radii;
    const auto query = [&](const auto &self, int i) -> void
    {
        if (i == n)
        {
            const auto answer = inverse_manacher(odd, even);
            const auto found = first.find(radii);
            assert(answer.has_value() == (found != first.end()));
            if (answer)
            {
                assert(*answer == found->second);
            }
            return;
        }
        const int max_odd = use_odd ? std::min(i + 1, n - i) : 1;
        const int max_even = use_even ? std::min(i, n - i) : 0;
        for (int x = 1; x <= max_odd; ++x)
        {
            if (use_odd)
            {
                odd.push_back(x);
            }
            for (int y = 0; y <= max_even; ++y)
            {
                if (use_even)
                {
                    even.push_back(y);
                }
                self(self, i + 1);
                if (use_even)
                {
                    even.pop_back();
                }
            }
            if (use_odd)
            {
                odd.pop_back();
            }
        }
    };
    query(query, 0);
}

void check_profiles()
{
    assert(inverse_manacher({}) == Row{});
    assert(inverse_manacher({}, {}) == Row{});
    const Row odd{1, 1, 1}, even{0, 0, 0};
    assert(inverse_manacher(odd) == Row({0, 0, 1}));
    assert(inverse_manacher(odd, {}) == Row({0, 0, 1}));
    assert(inverse_manacher({}, even) == Row({0, 1, 0}));
    assert(inverse_manacher(odd, even) == Row({0, 1, 2}));
    assert(inverse_manacher(Row{1, 1, 3, 1, 3, 1, 1}) == Row({0, 0, 1, 0, 0, 0, 1}));
    assert(inverse_manacher({}, Row{0, 0, 2, 0}) == Row({0, 1, 1, 0}));
    assert(!inverse_manacher(Row{1, 1, 2, 1}, Row{0, 0, 2, 0}));
    assert(!inverse_manacher(odd, Row{0, 1, 1}));
    assert(!inverse_manacher(Row{1, 2, 2, 2, 1}));
    assert(!inverse_manacher({}, Row{0, 1, 1, 1}));
    assert(!inverse_manacher(Row{1, 1, 3, 2, 1}));
    assert(!inverse_manacher(Row{0}));
    assert(!inverse_manacher({}, Row{1}));
    assert(!inverse_manacher(Row{1, 2}));
    assert(!inverse_manacher(Row{1, 1}, Row{0, 2}));
    for (const int r : {std::numeric_limits<int>::min(), -1, std::numeric_limits<int>::max()})
    {
        assert(!inverse_manacher(Row{1, r, 1}));
        assert(!inverse_manacher({}, Row{0, r, 0}));
    }
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        (void)inverse_manacher(odd, Row{0});
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
#endif
    // 巨大な実体のないspanは作らず、サイズだけで判定する部分の境界を直接確認する。
    const int limit = std::numeric_limits<int>::max();
    assert(sirkit::detail::inverse_manacher_length(limit - 1) == limit - 1);
    try
    {
        (void)sirkit::detail::inverse_manacher_length(limit);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
}

void check_random()
{
    std::mt19937 rng(3499782);
    for (int trial = 0; trial < 1000; ++trial)
    {
        Row original(1 + rng() % 150);
        const int alphabet = 1 + static_cast<int>(rng() % 9);
        for (auto &x : original)
        {
            x = static_cast<int>(rng() % alphabet);
        }
        for (int mask : {1, 2, 3})
        {
            const auto input = expand(original, mask & 1, mask & 2);
            const auto answer = inverse_manacher(input.first, input.second);
            assert(answer && answer->size() == original.size() && *answer <= original);
            assert(expand(*answer, mask & 1, mask & 2) == input);
        }
    }
}

void check_large()
{
    const int n = 200000;
    Row odd(n), even(n), expected(n);
    for (int i = 0; i < n; ++i)
    {
        odd[i] = std::min(i + 1, n - i);
        even[i] = std::min(i, n - i);
    }
    assert(inverse_manacher(odd) == expected);
    assert(inverse_manacher({}, even) == expected);
    assert(inverse_manacher(odd, even) == expected);

    // i=2^k では直前までに0,...,kがすべて禁止され、値k+1を初めて使う。
    std::fill(even.begin(), even.end(), 0);
    for (int i = 1; i < n; ++i)
    {
        const auto u = static_cast<unsigned>(i);
        odd[i] = std::min(i & -i, n - i);
        expected[i] = 1 + std::countr_zero(u);
    }
    assert(expected[1 << 17] == 18);
    assert(inverse_manacher(odd, even) == expected);

    // 中央から後ろの全体を一度に反転コピーする。
    std::fill(odd.begin(), odd.end(), 1);
    even[n / 2] = n / 2;
    for (int i = 0; i < n; ++i)
    {
        expected[i] = std::min(i, n - i - 1) % 3;
    }
    assert(inverse_manacher(odd, even) == expected);
}
} // namespace

int main()
{
    check_profiles();
    for (int n = 0; n <= 7; ++n)
    {
        exhaustive(n, true, false);
        exhaustive(n, false, true);
        exhaustive(n, true, true);
    }
    check_random();
    check_large();
}
