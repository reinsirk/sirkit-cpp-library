// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Capped_Range_LIS.cpp"
#include "../../../Algorithm/Static_Range_LIS.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <climits>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
template <class E>
void check_throw(auto run)
{
    try
    {
        run();
    }
    catch (const E &)
    {
        return;
    }
    assert(false);
}

template <class T, bool Strict>
void all_windows(const sirkit::CappedRangeLIS<T, Strict> &seq, const std::vector<T> &a, int cap)
{
    const int n = static_cast<int>(a.size());
    assert(seq.size() == n && seq.empty() == a.empty() && seq.limit() == cap);
    assert(std::ranges::equal(seq.values(), a));
    std::vector<int> end(n);
    for (int l = 0; l <= n; ++l)
    {
        assert(seq.length(l, l) == 0);
        int best = 0;
        for (int i = l; i < n; ++i)
        {
            // iで終わる最長の部分列。先に上限なしで解いてから比較する。
            end[i] = 1;
            for (int j = l; j < i; ++j)
            {
                if (Strict ? a[j] < a[i] : a[j] <= a[i])
                {
                    end[i] = std::max(end[i], end[j] + 1);
                }
            }
            best = std::max(best, end[i]);
            assert(seq.length(l, i + 1) == std::min(best, cap));
        }
        if (!l)
        {
            assert(seq.length() == std::min(best, cap));
        }
    }
}

template <bool Strict>
void small()
{
    using T = std::int64_t;
    using Index = sirkit::CappedRangeLIS<T, Strict>;
    constexpr std::array<T, 3> alphabet{INT64_MIN, 0, INT64_MAX};
    for (int n = 0, count = 1; n <= 5; ++n, count *= 3)
    {
        for (int code = 0; code < count; ++code)
        {
            int word = code;
            std::vector<T> a(n);
            for (auto &x : a)
            {
                x = alphabet[word % 3];
                word /= 3;
            }
            for (int cap = 1; cap <= n + 1; ++cap)
            {
                Index seq(a, cap);
                const auto view = seq.values();
                all_windows(seq, a, cap);
                for (int i = 0; i < n; ++i)
                {
                    T old = a[i];
                    for (auto x : alphabet)
                    {
                        seq.set(i, x);
                        a[i] = x;
                        assert(view[i] == x && seq.get(i) == x);
                        all_windows(seq, a, cap);
                    }
                    seq.set(i, old);
                    a[i] = old;
                }
            }
        }
    }
}

template <bool Strict>
void changes()
{
    std::mt19937 g(298395);
    for (int n : {33, 70, 99})
    {
        for (int cap : {1, 3, 15, 32, INT_MAX})
        {
            std::vector<int> a(n);
            std::iota(a.begin(), a.end(), -n);
            sirkit::CappedRangeLIS<int, Strict> seq(a, cap);
            auto check = [&](int i, int x)
            {
                seq.set(i, x);
                a[i] = x;
                if (n == 33 || g() % 19 == 0)
                {
                    all_windows(seq, a, cap);
                }
            };
            // 複数の葉をまたいで要素を移し、左右どちらにも再構築を起こす。
            for (int i = 0; i < n; ++i)
            {
                check(i, INT_MAX);
            }
            for (int i = n - 1; i >= 0; --i)
            {
                check(i, INT_MIN + i);
            }
            for (int i = 0; i < 220; ++i)
            {
                int x = i % 3 == 0 ? int(g() % 4) : int(g());
                check(i % 2 == 0 ? n / 2 : int(g() % n), x);
            }
            all_windows(seq, a, cap);
        }
    }
}

// 大きな列は区間ごとに末尾の最小値を作り直して検査する。
template <bool Strict>
void long_sequences()
{
    using T = std::uint64_t;
    std::mt19937_64 g(337807996);
    for (int n : {512, 2049, 4103})
    {
        for (int pattern = 0; pattern < 5; ++pattern)
        {
            std::vector<T> a(n);
            for (int i = 0; i < n; ++i)
            {
                if (pattern == 0)
                {
                    a[i] = i;
                }
                if (pattern == 1)
                {
                    a[i] = (i % 2) * n + i;
                }
                if (pattern == 2)
                {
                    a[i] = i % 257;
                }
                if (pattern == 3)
                {
                    a[i] = g() % 9;
                }
                if (pattern == 4)
                {
                    a[i] = g();
                }
            }
            const int cap = std::array{n, 193, 129, 8, 51}[pattern];
            sirkit::CappedRangeLIS<T, Strict> seq(a, cap);
            auto query = [&](int l, int r)
            {
                std::vector<T> tails;
                for (int i = l; i < r; ++i)
                {
                    auto it = Strict ? std::lower_bound(tails.begin(), tails.end(), a[i])
                                     : std::upper_bound(tails.begin(), tails.end(), a[i]);
                    if (it == tails.end())
                    {
                        tails.push_back(a[i]);
                    }
                    else
                    {
                        *it = a[i];
                    }
                }
                assert(seq.length(l, r) == std::min(cap, static_cast<int>(tails.size())));
            };
            for (int step = 0; step < 48; ++step)
            {
                const int i = std::array{0, n - 1, n / 2, int(g() % n), n / 4, 31, 32, 33}[step % 8];
                a[i] = std::array<T, 4>{UINT64_MAX, 0, g(), T(i)}[step % 4];
                seq.set(i, a[i]);
                assert(seq.get(i) == a[i]);
                query(0, n);
                query(0, i);
                query(i + 1, n);
                query(g() % (i + 1), i + 1 + int(g() % (n - i)));
                query(n / 2 - 1, n / 2 + 1);
                assert(seq.length() == seq.length(0, n));
            }
            if constexpr (Strict)
            {
                // 現在の列の参照をそのまま静的版に渡し、上限の適用前と照らし合わせる。
                const sirkit::StaticRangeLIS saved(seq.values());
                for (int i = 0; i < 100; ++i)
                {
                    const int l = g() % n;
                    const int r = l + g() % (n - l + 1);
                    assert(seq.length(l, r) == std::min(cap, static_cast<int>(saved.length(l, r))));
                }
            }
        }
    }
}

void ownership()
{
    std::vector<int> a(75);
    std::iota(a.begin(), a.end(), 0);
    const auto input = std::span<const int>(a);
    sirkit::CappedRangeLIS first(input, 75);
    auto copy = first;
    first.set(2, -20);
    assert(first.length() == 74 && copy.length() == 75);
    copy = first;
    auto &alias = first;
    first = alias;
    copy.set(2, 2);
    all_windows(copy, a, 75);
    assert(first.get(2) == -20);
    auto moved = std::move(first);
    all_windows(first, {}, 0);
    auto blank = first;
    all_windows(blank, {}, 0);
    blank = std::move(moved);
    all_windows(moved, {}, 0);
    a[2] = -20;
    all_windows(blank, a, 75);
    blank = first;
    all_windows(blank, {}, 0);
}

void invalid()
{
    sirkit::detail::CheckCappedLisSize(INT_MAX / 4);
    check_throw<std::length_error>([]
                                   {
                                       sirkit::detail::CheckCappedLisSize(INT_MAX / 4 + 1);
                                   });
#ifndef SKIP_RUNTIME_CHECKS
    for (int n : {0, 8})
    {
        std::vector<int> a(n, 2);
        check_throw<std::invalid_argument>([&]
                                           {
                                               sirkit::CappedRangeLIS seq(a, 0);
                                           });
        sirkit::CappedRangeLIS seq(a, 35);
        for (int i : {INT_MIN, -1, n, INT_MAX})
        {
            check_throw<std::out_of_range>([&]
                                           {
                                               seq.set(i, 1);
                                           });
            check_throw<std::out_of_range>([&]
                                           {
                                               (void)seq.get(i);
                                           });
        }
        check_throw<std::out_of_range>([&]
                                       {
                                           (void)seq.length(-1, 0);
                                       });
        check_throw<std::out_of_range>([&]
                                       {
                                           (void)seq.length(1, 0);
                                       });
        check_throw<std::out_of_range>([&]
                                       {
                                           (void)seq.length(0, n + 1);
                                       });
        all_windows(seq, a, 35);
    }
#endif
}
} // namespace

int main()
{
    small<true>();
    small<false>();
    changes<true>();
    changes<false>();
    long_sequences<true>();
    long_sequences<false>();
    ownership();
    invalid();
}
