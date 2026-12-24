// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Dynamic_LIS.cpp"
#include "../../../Algorithm/Static_Range_LIS.cpp"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
template <class Error, class F>
void check_throw(F run)
{
    bool thrown = false;
    try
    {
        run();
    }
    catch (const Error &)
    {
        thrown = true;
    }
    assert(thrown);
}

// 最後の位置を決める二乗DP。末尾の最小値もブロックの分割も使わない。
template <class T>
std::size_t slow_length(const std::vector<T> &a)
{
    std::size_t len = 0;
    std::vector<std::size_t> best(a.size(), 1);
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        for (std::size_t j = 0; j < i; ++j)
        {
            if (a[j] < a[i])
            {
                best[i] = std::max(best[i], best[j] + 1);
            }
        }
        len = std::max(len, best[i]);
    }
    return len;
}

template <class T>
void check(const sirkit::DynamicLIS<T> &seq, const std::vector<T> &a)
{
    assert(seq.size() == a.size());
    assert(seq.empty() == a.empty());
    assert(seq.values() == a);
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        assert(seq.get(i) == a[i]);
    }
    assert(seq.length() == slow_length(a));
}

void boundaries()
{
    using Seq = sirkit::DynamicLIS<int>;
    Seq zero(0);
    check(zero, {});
    check_throw<std::length_error>(
        [&]
        {
            zero.insert(0, 9);
        });
    check_throw<std::length_error>(
        []
        {
            Seq s(std::vector{2, 1, 2}, 2);
        });
    check_throw<std::length_error>(
        []
        {
            Seq s(std::numeric_limits<std::size_t>::max());
        });
    // 巨大な実割り当てをせず、領域の末尾で節点番号が折り返さないことを確認する。
    sirkit::detail::DynamicLisState<int>::Frontiers front(16);
    assert(!front.successor(0, std::numeric_limits<int>::min()));
    front.next = front.kArea - 1;
    check_throw<std::length_error>(
        [&]
        {
            (void)front.push({});
        });
    sirkit::DynamicLIS a(std::vector{1, 3, 2});
    check_throw<std::length_error>(
        [&]
        {
            a.insert(a.size(), 4);
        });
#ifndef SKIP_RUNTIME_CHECKS
    check_throw<std::out_of_range>(
        [&]
        {
            (void)zero.get(0);
        });
    check_throw<std::out_of_range>(
        [&]
        {
            a.erase(a.size());
        });
    check_throw<std::out_of_range>(
        [&]
        {
            a.set(a.size(), 0);
        });
    check_throw<std::out_of_range>(
        [&]
        {
            a.insert(a.size() + 1, 0);
        });
#endif
    auto copy = a;
    a.set(1, 1);
    check(a, {1, 1, 2});
    check(copy, {1, 3, 2});
    zero = copy;
    auto &alias = zero;
    zero = alias;
    zero.erase(0);
    check(zero, {3, 2});
    auto moved = std::move(copy);
    check(moved, {1, 3, 2});
    check(copy, {});
    assert(copy.capacity() == 0);
    copy = std::move(zero);
    check(zero, {});
    check(copy, {3, 2});
    auto moved_copy = zero;
    check(moved_copy, {});
}

void tiny_edits()
{
    for (int n = 0, ways = 1; n <= 6; ++n, ways *= 3)
    {
        for (int mask = 0; mask < ways; ++mask)
        {
            std::vector<int> a;
            int t = mask;
            for (int i = 0; i < n; ++i)
            {
                a.push_back(t % 3 - 1);
                t /= 3;
            }
            sirkit::DynamicLIS seq(a, n + 1);
            check(seq, a);
            for (int i = 0; i <= n; ++i)
            {
                for (int x = -1; x <= 1; ++x)
                {
                    seq.insert(i, x);
                    std::vector<int> b;
                    for (int j = 0; j <= n; ++j)
                    {
                        b.push_back(j == i ? x : a[j - (j > i)]);
                    }
                    check(seq, b);
                    seq.erase(i);
                    if (i < n)
                    {
                        seq.set(i, x);
                        b.erase(b.begin() + i + 1);
                        check(seq, b);
                        seq.set(i, a[i]);
                    }
                    check(seq, a);
                }
            }
        }
    }
}

template <class T>
void walk(std::mt19937_64 &rng, int mode)
{
    constexpr std::size_t limit = 176;
    std::vector<T> a;
    auto pick = [&]() -> T
    {
        if (mode == 0)
        {
            return static_cast<T>(rng());
        }
        if (mode == 1)
        {
            return static_cast<T>(rng() % 7);
        }
        if (mode == 2)
        {
            return rng() % 2 ? std::numeric_limits<T>::lowest() : std::numeric_limits<T>::max();
        }
        return static_cast<T>(rng() % 512);
    };
    for (std::size_t i = 0; i < 147; ++i)
    {
        a.push_back(mode > 2 ? static_cast<T>(3 * i) : pick());
    }
    sirkit::DynamicLIS seq(a, limit);
    check(seq, a);
    for (int j = 0; j < 1700; ++j)
    {
        int op = int(rng() % 3);
        if (a.empty())
        {
            op = 0;
        }
        if (a.size() == limit)
        {
            op = 1;
        }
        std::size_t pos = rng() % (a.size() + (op == 0));
        if (mode > 2 && a.size() > 112)
        {
            pos = 80 + rng() % 32;
        }
        T x = pick();
        if (op == 0)
        {
            seq.insert(pos, x);
            a.insert(a.begin() + pos, x);
        }
        else if (op == 1)
        {
            seq.erase(pos);
            a.erase(a.begin() + pos);
        }
        else
        {
            seq.set(pos, x);
            a[pos] = x;
        }
        check(seq, a);
        if (j % 131 == 0)
        {
            auto backup = seq;
            if (!a.empty())
            {
                backup.erase(0);
            }
            check(seq, a);
        }
    }
}
void waves()
{
    std::vector<int> a;
    sirkit::DynamicLIS<int> seq(200);
    for (int round = 0; round < 3; ++round)
    {
        while (a.size() < 200)
        {
            int x = int(a.size() * 4);
            std::size_t i = round == 0 ? a.size() : 0;
            seq.insert(i, x);
            a.insert(a.begin() + i, x);
            check(seq, a);
        }
        while (!a.empty())
        {
            std::size_t i = round == 0 ? 0 : a.size() - 1;
            seq.erase(i);
            a.erase(a.begin() + i);
            check(seq, a);
        }
    }
}
// 前半の末尾集合が {1} から {2} に変わる。1を消した直後は一時的に空になり、
// 後半のブロックに残るのは後半単独で求めた末尾だけになる。
void disjoint_blocks()
{
    std::vector<int> a;
    for (int i=16;i>0;--i)a.push_back(i);
    for (int i=0;i<16;++i)a.push_back(32+i);
    sirkit::DynamicLIS seq(a,64);
    seq.erase(15);
    a.erase(a.begin()+15);
    check(seq,a);
    seq.insert(15,1);
    a.insert(a.begin()+15,1);
    check(seq,a);
}
void long_frontiers()
{
    // 大きな末尾集合の途中を編集し、後続の置換が同じ位置で消える場合と伝わる場合を比較。
    constexpr int n = 224;
    std::vector<int> a(n);
    for (int i = 0; i < n; ++i)
    {
        a[i] = i * 10;
    }
    sirkit::DynamicLIS seq(a, 240);
    auto change = [&](int i, int x)
    {
        seq.set(i, x);
        a[i] = x;
        check(seq, a);
    };
    for (int i = 88; i < 180; i += 4)
    {
        change(i, i * 10 - 40);
        change(i + 1, i * 10 - 60);
        change(i + 2, i * 10 - 20);
        change(i + 3, i * 10 - 30);
        change(i + 1, i * 10 - 40);
        change(i + 3, i * 10 + 30);
        for (int j = i; j <= i + 3; ++j)
        {
            change(j, j * 10);
        }
    }
    for (int i = 0; i < 64; ++i)
    {
        int pos = 125 + i;
        int x = 1000 - i;
        seq.insert(pos, x);
        a.insert(a.begin() + pos, x);
        check(seq, a);
        seq.erase(pos);
        a.erase(a.begin() + pos);
        check(seq, a);
    }
}
} // namespace
int main()
{
    boundaries();
    tiny_edits();
    std::mt19937_64 rng(0x1224);
    walk<int>(rng, 0);
    walk<std::int64_t>(rng, 1);
    walk<std::uint64_t>(rng, 2);
    walk<int>(rng, 3);
    walk<std::uint8_t>(rng, 1);
    waves();
    disjoint_blocks();
    long_frontiers();
}
