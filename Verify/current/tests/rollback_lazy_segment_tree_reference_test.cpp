// SPDX-License-Identifier: CC0-1.0
#include "DataStructure/Rollback_Lazy_Segment_Tree.cpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
void Expect(bool value)
{
    if (!value)
    {
        std::abort();
    }
}

template <class Error, class F>
void ExpectThrow(F method)
{
    try
    {
        method();
    }
    catch (const Error &)
    {
        return;
    }
    std::abort();
}

struct Affine
{
    long long scale;
    long long shift;
    bool fail = false;
};

long long Add(long long a, long long b)
{
    return a + b;
}

long long Zero()
{
    return 0;
}

long long Transform(const Affine &f, long long sum, std::size_t length)
{
    if (f.fail && length == 1)
    {
        throw std::runtime_error("action fails on a leaf");
    }
    return f.scale * sum + f.shift * static_cast<long long>(length);
}

Affine Compose(const Affine &f, const Affine &g)
{
    return {f.scale * g.scale, f.scale * g.shift + f.shift, f.fail || g.fail};
}

bool Identity(const Affine &f, long long, std::size_t)
{
    return f.scale == 1 && f.shift == 0 && !f.fail;
}

using Tree = sirkit::RollbackLazySegmentTree<long long, Affine, Add, Zero, Transform, Compose, Identity>;

void Check(const Tree &tree, const std::vector<long long> &values)
{
    const auto mark = tree.snapshot();
    Expect(tree.size() == values.size());
    Expect(tree.all_prod() == std::accumulate(values.begin(), values.end(), 0LL));
    Expect(tree.prod(0, tree.size()) == tree.all_prod());
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        Expect(tree.get(i) == values[i]);
    }
    Expect(tree.snapshot() == mark);
}

void Random()
{
    std::mt19937 rng(60051123);
    for (int trial = 0; trial < 90; ++trial)
    {
        const std::size_t n = 1 + rng() % 37;
        std::vector<long long> values(n);
        for (auto &value : values)
        {
            value = static_cast<int>(rng() % 71) - 35;
        }
        Tree tree(values);
        std::vector<std::pair<Tree::Snapshot, std::vector<long long>>> saved;
        for (int i = 0; i < 150; ++i)
        {
            std::size_t left = rng() % (n + 1), right = rng() % (n + 1);
            if (left > right)
            {
                std::swap(left, right);
            }
            switch (rng() % 6)
            {
            case 0:
            {
                const Affine f{static_cast<int>(rng() % 3) - 1, static_cast<int>(rng() % 19) - 9};
                tree.apply(left, right, f);
                for (std::size_t j = left; j < right; ++j)
                {
                    values[j] = f.scale * values[j] + f.shift;
                }
                break;
            }
            case 1:
            {
                const auto at = rng() % n;
                values[at] = static_cast<int>(rng() % 300) - 150;
                tree.set(at, values[at]);
                break;
            }
            case 2:
                saved.emplace_back(tree.snapshot(), values);
                break;
            case 3:
                if (!saved.empty())
                {
                    const std::size_t chosen = rng() % saved.size();
                    const auto &[mark, old] = saved[chosen];
                    tree.rollback(mark);
                    values = old;
                    saved.resize(chosen + 1);
                }
                break;
            case 4:
                Expect(tree.prod(left, right) ==
                       std::accumulate(values.begin() + left, values.begin() + right, 0LL));
                break;
            case 5:
                tree.clear_history();
                saved.clear();
                break;
            }
            Check(tree, values);
        }
    }
}

std::string Concat(const std::string &a, const std::string &b)
{
    return a + b;
}

std::string Empty()
{
    return {};
}

std::string Shift(int shift, std::string current, std::size_t)
{
    for (auto &c : current)
    {
        c = 'a' + (c - 'a' + shift) % 26;
    }
    return current;
}

int Sum(int a, int b)
{
    return (a + b) % 26;
}

void Noncommutative()
{
    const std::array<std::string, 6> vertices{"a", "b", "c", "d", "e", "f"};
    sirkit::RollbackLazySegmentTree<std::string, int, Concat, Empty, Shift, Sum> tree(vertices);
    const auto mark = tree.snapshot();
    tree.apply(0, 6, 1);
    tree.apply(1, 4, 2);
    Expect(tree.prod(0, 4) == "befg");
    tree.set(2, "q");
    Expect(tree.prod(0, 6) == "beqgfg");
    Expect(tree.get(2) == "q");
    tree.rollback(mark);
    Expect(tree.prod(1, 5) == "bcde");
}

void Limits()
{
    const std::vector<long long> start{1, 2, 3, 4};
    Tree tree(start);
    const auto mark = tree.snapshot();
    ExpectThrow<std::runtime_error>(
        [&]
        {
            tree.apply(0, 3, {1, 5, true});
        });
    Expect(tree.snapshot() == mark);
    Check(tree, start);
    tree.apply(0, 4, {1, 5, true});
    const auto pending = tree.snapshot();
    ExpectThrow<std::runtime_error>(
        [&]
        {
            tree.set(0, 0);
        });
    Expect(tree.snapshot() == pending && tree.all_prod() == 30);
    tree.rollback(mark);
    Check(tree, start);
    tree.apply(0, 4, {1, 0});
    Expect(tree.snapshot() == mark);
    tree.apply(0, 4, {2, 1});
    tree.apply(0, 4, {-1, 2});
    auto independent = tree;
    tree.rollback(mark);
    Check(tree, start);
    Check(independent, {-1, -3, -5, -7});
    tree = independent;
    Tree moved(std::move(tree));
    Check(tree, {});
    Check(moved, {-1, -3, -5, -7});
    tree = std::move(moved);
    Check(moved, {});
    Check(tree, {-1, -3, -5, -7});

    const std::span<const long long> no_values;
    const Tree empty(no_values);
    Check(empty, {});
    Tree zeros(3);
    Check(zeros, {0, 0, 0});
    ExpectThrow<std::out_of_range>(
        [&]
        {
            tree.rollback(tree.snapshot() + 1);
        });
    ExpectThrow<std::length_error>(
        []
        {
            Tree large(std::numeric_limits<std::size_t>::max());
        });
#ifndef SKIP_RUNTIME_CHECKS
    ExpectThrow<std::out_of_range>(
        [&]
        {
            tree.set(4, 0);
        });
    ExpectThrow<std::out_of_range>(
        [&]
        {
            (void)tree.get(4);
        });
    ExpectThrow<std::out_of_range>(
        [&]
        {
            tree.apply(3, 2, {1, 5});
        });
    ExpectThrow<std::out_of_range>(
        [&]
        {
            (void)tree.prod(3, 5);
        });
#endif
}

bool AtMostTwelve(long long a)
{
    return a <= 12;
}

void PrefixSuffixSums()
{
    std::mt19937 gen(4547731);
    for (std::size_t n :
         {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 23, 31, 32, 33, 63, 64, 65, 127, 128, 129, 255, 256, 257})
    {
        std::vector<long long> values(n);
        for (auto &x : values)
        {
            x = gen() % 7;
        }
        Tree tree(values);
        auto verify = [&](const Tree &t)
        {
            Expect(t.empty() == values.empty());
            const auto mark = t.snapshot();
            Check(t, values);
            std::vector<long long> prefix(n + 1, 0);
            for (std::size_t i = 0; i < n; ++i)
            {
                prefix[i + 1] = prefix[i] + values[i];
            }
            for (std::size_t i = 0; i <= n; ++i)
            {
                for (std::size_t j = i; j <= n; ++j)
                {
                    Expect(t.prod(i, j) == prefix[j] - prefix[i]);
                }
                for (long long limit : {0LL, 12LL, static_cast<long long>(gen() % 254), prefix.back()})
                {
                    auto r = i;
                    auto l = i;
                    while (r < n && prefix[r + 1] - prefix[i] <= limit)
                    {
                        ++r;
                    }
                    while (l && prefix[i] - prefix[l - 1] <= limit)
                    {
                        --l;
                    }
                    auto ok = [limit](long long value)
                    {
                        return value <= limit;
                    };
                    Expect(t.max_right(i, ok) == r);
                    Expect(t.min_left(i, ok) == l);
                    if (limit == 12)
                    {
                        Expect(t.max_right<AtMostTwelve>(i) == r);
                        Expect(t.min_left<AtMostTwelve>(i) == l);
                    }
                }
            }
            Expect(t.snapshot() == mark);
        };
        tree.clear_history();
        verify(tree);
        if (!n)
        {
            continue;
        }
        tree.apply(0, n, {1, 1});
        for (auto &value : values)
        {
            ++value;
        }
        verify(tree);
        const auto mark = tree.snapshot();
        const auto initial = values;
        for (std::size_t trial = 0; trial < 3; ++trial)
        {
            for (int t = 0; t < 32; ++t)
            {
                auto l = gen() % n, r = gen() % n;
                if (l > r)
                {
                    std::swap(l, r);
                }
                const auto d = static_cast<long long>(gen() % 9);
                if (t % 5 == 1)
                {
                    tree.apply(l, {1, d});
                    values[l] += d;
                }
                else if (t % 5 == 3)
                {
                    tree.set(l, d);
                    values[l] = d;
                }
                else
                {
                    const long long scale = (t % 5 == 0);
                    tree.apply(l, r + 1, {scale, d});
                    for (auto i = l; i <= r; ++i)
                    {
                        values[i] = values[i] * scale + d;
                    }
                }
            }
            verify(tree);
            if (trial == 0)
            {
                tree.rollback(mark);
                values = initial;
            }
            else
            {
                tree.clear_history();
                Expect(tree.snapshot() == 0);
            }
            verify(tree);
        }
        tree.apply(0, n, {2, 1});
        for (auto &v : values)
        {
            v = 2 * v + 1;
        }
        Tree copy(tree);
        tree.clear_history();
        verify(tree);
        verify(copy);
        Tree moved(std::move(copy));
        Expect(copy.empty() && copy.snapshot() == 0);
        verify(moved);
    }
}

void OrderedBoundaries()
{
    std::mt19937 gen(493012);
    using Words = sirkit::RollbackLazySegmentTree<std::string, int, Concat, Empty, Shift, Sum>;
    for (std::size_t n : {1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 61, 64, 65})
    {
        std::string text;
        std::vector<std::string> pieces;
        for (std::size_t i = 0; i < n; ++i)
        {
            text += 'a' + gen() % 26;
            pieces.emplace_back(1, text.back());
        }
        Words tree(pieces);
        for (int step = 0; step < 7; ++step)
        {
            if (step && step % 3 == 0)
            {
                tree.clear_history();
            }
            else if (step)
            {
                const auto a = gen() % n;
                const int delta = 1 + gen() % 25;
                tree.apply(a, n, delta);
                for (auto j = a; j < n; ++j)
                {
                    text[j] = 'a' + (text[j] - 'a' + delta) % 26;
                }
                tree.apply(0, n, 1);
                for (auto &c : text)
                {
                    c = 'a' + (c - 'a' + 1) % 26;
                }
            }
            auto mark = tree.snapshot();
            for (std::size_t i = 0; i <= n; ++i)
            {
                for (std::size_t j = i; j <= n; ++j)
                {
                    auto wanted = text.substr(i, j - i);
                    Expect(tree.prod(i, j) == wanted);
                    Expect(tree.max_right(i,
                                          [&](const std::string &s)
                                          {
                                              return wanted.starts_with(s);
                                          }) == j);
                    Expect(tree.min_left(j,
                                         [&](const std::string &s)
                                         {
                                             return wanted.ends_with(s);
                                         }) == i);
                }
            }
            Expect(tree.all_prod() == text && tree.snapshot() == mark);
        }
    }
}

struct NoDefault
{
    long long data;
    explicit NoDefault(long long x) : data(x)
    {
    }
    NoDefault(const NoDefault &) = default;
    NoDefault(NoDefault &&) noexcept = default;
    NoDefault &operator=(const NoDefault &) = delete;
    NoDefault &operator=(NoDefault &&) noexcept = default;
};
NoDefault Plus(const NoDefault &a, const NoDefault &b)
{
    return NoDefault(a.data + b.data);
}
NoDefault Nothing()
{
    return NoDefault(0);
}
NoDefault Increment(const NoDefault &f, const NoDefault &s, std::size_t n)
{
    return NoDefault(f.data * static_cast<long long>(n) + s.data);
}
void NonDefaultTypes()
{
    using Sparse = sirkit::RollbackLazySegmentTree<NoDefault, NoDefault, Plus, Nothing, Increment, Plus>;
    Sparse t(7);
    t.apply(1, 7, NoDefault(2));
    t.apply(0, 7, NoDefault(1));
    t.clear_history();
    t.set(5, NoDefault(0));
    Sparse copied;
    copied = t;
    const auto match = [](const NoDefault &x)
    {
        return x.data < 5;
    };
    Expect(copied.max_right(0, match) == 2 && copied.min_left(7, match) == 5);
    Expect(copied.prod(1, 5).data == 12 && copied.get(5).data == 0);
    t.rollback(0);
    Expect(t.get(5).data == 3 && copied.get(5).data == 0);
}

const NoDefault &Maximum(const NoDefault &a, const NoDefault &b)
{
    return b.data > a.data ? b : a;
}

const NoDefault &RaiseByReference(const NoDefault &f, const NoDefault &s, std::size_t)
{
    return Maximum(f, s);
}

void ReferenceOperations()
{
    // The result may refer to one of the inputs. NoDefault has no copy assignment.
    using Raised = sirkit::RollbackLazySegmentTree<NoDefault, NoDefault, Maximum, Nothing, RaiseByReference, Maximum>;
    Raised t(11);
    t.set(4, NoDefault(8));
    t.clear_history();
    Expect(t.prod(1, 9).data == 8);
    t.apply(0, 6, NoDefault(5));
    t.apply(0, t.size(), NoDefault(2));
    Expect(t.get(1).data == 5);
    Expect(t.prod(1, 4).data == 5);
    Expect(t.prod(2, 10).data == 8);
    Expect(t.prod(6, 11).data == 2);
    t.rollback(0);
    Expect(t.prod(1, 3).data == 0);
    Expect(t.get(4).data == 8);
}

void InvalidSavedPosition()
{
    Tree tree(12);
    tree.apply(1, {1, 2});
    ExpectThrow<std::out_of_range>(
        [&]
        {
            tree.rollback(tree.snapshot() - 1);
        });
    const auto mark = tree.snapshot();
    auto broken = [](long long x)
    {
        if (x > 0)
        {
            throw std::runtime_error("broken");
        }
        return true;
    };
    ExpectThrow<std::runtime_error>(
        [&]
        {
            (void)tree.max_right(0, broken);
        });
    ExpectThrow<std::runtime_error>(
        [&]
        {
            (void)tree.min_left(9, broken);
        });
#ifndef SKIP_RUNTIME_CHECKS
    ExpectThrow<std::out_of_range>(
        [&]
        {
            tree.apply(12, {1, 3});
        });
    ExpectThrow<std::out_of_range>(
        [&]
        {
            (void)tree.max_right<AtMostTwelve>(13);
        });
    ExpectThrow<std::out_of_range>(
        [&]
        {
            (void)tree.min_left<AtMostTwelve>(13);
        });
    ExpectThrow<std::invalid_argument>(
        [&]
        {
            (void)tree.max_right(0,
                                 [](long long x)
                                 {
                                     return x > 0;
                                 });
        });
    ExpectThrow<std::invalid_argument>(
        [&]
        {
            (void)tree.min_left(12,
                                [](long long x)
                                {
                                    return x > 0;
                                });
        });
#endif
    Expect(mark == tree.snapshot() && tree.all_prod() == 2);
    tree.clear_history();
    ExpectThrow<std::out_of_range>(
        [&]
        {
            tree.rollback(mark);
        });
    Expect(tree.all_prod() == 2);
}

bool Same(const Affine &f, long long sum, std::size_t n)
{
    if (f.scale == 1 && f.shift == 0)
    {
        return true;
    }
    return n == 1 && f.scale * sum + f.shift == sum;
}

void SkipOnChildren()
{
    using Skippable = sirkit::RollbackLazySegmentTree<long long, Affine, Add, Zero, Transform, Compose, Same>;
    Skippable t(5);
    t.apply(2, {1, 0});
    t.apply(2, {0, 0});
    Expect(t.snapshot() == 0);
    t.apply(0, 5, {1, 7});
    t.apply(0, 4, {1, -7});
    Expect(t.all_prod() == 7 && t.prod(0, 4) == 0);
    t.clear_history();
    t.apply(4, {0, 7});
    Expect(t.snapshot() == 0);
    t.apply(0, 5, {0, 0});
    t.apply(0, 1, {0, 1});
    Expect(t.get(0) == 1 && t.all_prod() == 1);
}



struct Failure
{
};
int remaining = -1;
void Tick()
{
    if (remaining == 0)
    {
        throw Failure{};
    }
    if (remaining > 0)
    {
        --remaining;
    }
}
struct Number
{
    int x;
    explicit Number(int value) : x(value)
    {
    }
    Number(const Number &other) : x(other.x)
    {
        Tick();
    }
    Number(Number &&) noexcept = default;
    Number &operator=(const Number &) = delete;
    Number &operator=(Number &&) noexcept = default;
};
Number AddNumbers(const Number &a, const Number &b)
{
    Tick();
    return Number(a.x + b.x);
}
Number NoNumber()
{
    Tick();
    return Number(0);
}
Number IncrementNumber(const Number &f, const Number &s, std::size_t n)
{
    Tick();
    return Number(f.x * static_cast<int>(n) + s.x);
}
bool SkipIncrement(const Number &f, const Number &, std::size_t)
{
    Tick();
    return !f.x;
}
using Guarded = sirkit::RollbackLazySegmentTree<Number, Number, AddNumbers, NoNumber, IncrementNumber,
                                                AddNumbers, SkipIncrement>;

struct Minimum
{
    int value;
    std::size_t count;
};

Minimum JoinMinimum(Minimum a, Minimum b)
{
    return {std::min(a.value, b.value), a.count + b.count};
}

Minimum NoMinimum()
{
    return {std::numeric_limits<int>::max(), 0};
}

int Raise(int a, int b)
{
    return std::max(a, b);
}

Minimum RaiseMinimum(int floor, Minimum block, std::size_t length)
{
    Expect(block.count == length);
    return {Raise(floor, block.value), block.count};
}

bool SkipInternal(int floor, Minimum block, std::size_t length)
{
    Expect(block.count == length);
    // 葉ではあえて省略しない。祖先の判定を飛ばすと、値が同じでも履歴が増える。
    return length > 1 && floor <= block.value;
}

void SkipOnAncestors()
{
    using Chmax = sirkit::RollbackLazySegmentTree<Minimum, int, JoinMinimum, NoMinimum,
                                                 RaiseMinimum, Raise, SkipInternal>;
    for (std::size_t n = 4; n <= 129; ++n)
    {
        std::vector<Minimum> initial(n, {20, 1});
        initial[0].value = 3;
        Chmax t(initial);
        t.apply(0, 2);
        t.apply(n - 1, 17);
        t.apply(n - 2, n, 17);
        if (n == 16)
        {
            // 根や経路の途中では省略できなくても、左右に分かれた先で両方とも省略できる。
            t.apply(6, 10, 17);
            t.apply(3, 5, 17);
        }
        Expect(t.snapshot() == 0);
        t.apply(n - 1, 29);
        const auto mark = t.snapshot();
        t.apply(n - 1, 20);
        t.apply(1, 3);
        Expect(t.snapshot() == mark);
        t.apply(0, n, 30);
        const auto pending = t.snapshot();
        t.apply(n - 1, 24);
        Expect(t.snapshot() == pending);
        t.rollback(mark);
        for (std::size_t i = 0; i < n; ++i)
        {
            t.apply(i, i + 1, 31);
            Expect(t.get(i).value == 31);
        }
        Expect(t.all_prod().value == 31 && t.all_prod().count == n);
        t.rollback(mark);
        Expect(t.get(0).value == 3 && t.get(n - 1).value == 29);
    }
}

void PointPaths()
{
    using Letters = sirkit::RollbackLazySegmentTree<std::string, int, Concat, Empty, Shift, Sum>;
    for (std::size_t n : {1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 31, 32, 33, 127})
    {
        std::vector<std::string> initial(n);
        std::string expected;
        for (std::size_t i = 0; i < n; ++i)
        {
            initial[i] = static_cast<char>('a' + i % 26);
            expected += initial[i];
        }
        Letters t(initial);
        const auto original = expected;
        auto change = [&](std::size_t i, int delta)
        {
            expected[i] = static_cast<char>('a' + (expected[i] - 'a' + delta) % 26);
        };
        for (std::size_t j = 0; j < n; ++j)
        {
            // 両端から交互に更新し、浅い葉と深い葉をまたいで兄弟の順序を確かめる。
            const auto i = j % 2 ? n - 1 - j / 2 : j / 2;
            t.apply(i, 3);
            change(i, 3);
            Expect(t.all_prod() == expected);
            const auto mark = t.snapshot();
            t.apply(i, i + 1, 5);
            auto branch = expected;
            branch[i] = static_cast<char>('a' + (branch[i] - 'a' + 5) % 26);
            Expect(t.all_prod() == branch);
            t.rollback(mark);
            Expect(t.all_prod() == expected);
            t.set(i, "X");
            branch[i] = 'X';
            Expect(t.all_prod() == branch);
            t.rollback(mark);
            Expect(t.all_prod() == expected);
        }
        const auto points = t.snapshot();
        const auto saved = expected;
        const auto left = n / 2;
        t.apply(left, n, 7);
        for (auto i = left; i < n; ++i)
        {
            change(i, 7);
        }
        const auto tagged = t.snapshot();
        t.set(n - 1, "!");
        auto replaced = expected;
        replaced[n - 1] = '!';
        Expect(t.all_prod() == replaced);
        t.rollback(tagged);
        t.apply(n - 1, 2);
        change(n - 1, 2);
        Expect(t.all_prod() == expected);
        t.rollback(points);
        Expect(t.all_prod() == saved);
        t.rollback(0);
        Expect(t.all_prod() == original);

        t.apply(0, n, 11);
        t.clear_history();
        t.apply(n - 1, 3);
        t.rollback(0);
        Expect(t.all_prod() == Shift(11, original, n));
    }
}

void RangePaths()
{
    // 端点が同じ子に入る場合と左右に分かれる場合を、保留した作用の前後で比べる。
    for (std::size_t n : {3, 5, 8, 9, 13, 16, 17, 31, 32, 33})
    {
        std::vector<long long> initial(n);
        std::iota(initial.begin(), initial.end(), 1);
        Tree t(initial);
        for (int round = 0; round < 2; ++round)
        {
            if (round == 1)
            {
                t.apply(1, n, {0, 7});
                std::fill(initial.begin() + 1, initial.end(), 7);
            }
            const auto mark = t.snapshot();
            for (std::size_t l = 0; l < n; ++l)
            {
                for (std::size_t r = l + 1; r <= n; ++r)
                {
                    auto expected = initial;
                    for (auto i = l; i < r; ++i)
                    {
                        expected[i] = 3 - expected[i];
                    }
                    t.apply(l, r, {-1, 3});
                    Check(t, expected);
                    t.rollback(mark);
                }
            }
            Check(t, initial);
        }
    }
}

void WideAggregates()
{
    using Block = std::array<long long, 8>;
    constexpr auto join = [](Block a, const Block &b)
    {
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            a[i] += b[i];
        }
        return a;
    };
    constexpr auto zero = []() { return Block{}; };
    constexpr auto add = [](int x, Block a, std::size_t length)
    {
        for (auto &entry : a)
        {
            entry += x * static_cast<long long>(length);
        }
        return a;
    };
    using Sums = sirkit::RollbackLazySegmentTree<Block, int, join, zero, add, Sum>;
    // 最下段が埋まっていない木でも、端の葉とその兄弟を安全に扱えることを確かめる。
    for (std::size_t n : {1, 2, 3, 7, 8, 9, 16, 17, 30, 31, 32, 33, 65})
    {
        Sums t(n);
        const Block one{1, 2, 3, 4, 5, 6, 7, 8};
        t.set(n - 1, one);
        t.apply(0, n, 1);
        const auto start = t.snapshot();
        if (n >= 4)
        {
            t.apply(1, n - 1, 11);
            Expect(t.all_prod() == add(11, add(1, one, n), n - 2));
            Expect(t.get(n - 1) == add(1, one, 1));
            Expect(t.get(n - 2) == add(12, zero(), 1));
            t.rollback(start);
        }
        for (std::size_t i = 0; i < n; ++i)
        {
            t.apply(i, 4);
            t.apply(0, i + 1, 2);
            t.apply(i, n, 3);
            if (i > 2)
            {
                t.apply(1, i, 5);
            }
            auto expected = add(1, one, n);
            expected = add(4, expected, 1);
            expected = add(2, expected, i + 1);
            expected = add(3, expected, n - i);
            if (i > 2)
            {
                expected = add(5, expected, i - 1);
            }
            Expect(t.all_prod() == expected);
            Expect(t.get(i) == add(10, i + 1 == n ? one : zero(), 1));
            t.rollback(start);
            Expect(t.all_prod() == add(1, one, n));
        }
    }
}

void PointFailure()
{
    Guarded t(13);
    t.apply(1, Number(4));
    t.apply(10, Number(9));
    const auto mark = t.snapshot();
    // 途中の結合が例外を投げた場合も、既存の記録と左右両方の値を保つ。
    for (int pos = 0;; ++pos)
    {
        remaining = pos;
        try
        {
            t.apply(4, Number(7));
            remaining = -1;
            Expect(t.all_prod().x == 20 && t.get(4).x == 7);
            break;
        }
        catch (const Failure &)
        {
            remaining = -1;
            Expect(t.snapshot() == mark && t.all_prod().x == 13);
            Expect(t.get(1).x == 4 && t.get(4).x == 0 && t.get(10).x == 9);
        }
    }
    t.rollback(mark);
    Expect(t.all_prod().x == 13);
    for (int pos = 0;; ++pos)
    {
        remaining = pos;
        try
        {
            t.set(10, Number(11));
            remaining = -1;
            Expect(t.all_prod().x == 15 && t.get(10).x == 11);
            break;
        }
        catch (const Failure &)
        {
            remaining = -1;
            Expect(t.snapshot() == mark && t.all_prod().x == 13);
            Expect(t.get(1).x == 4 && t.get(10).x == 9);
        }
    }
    t.rollback(0);
    Expect(t.all_prod().x == 0);
}

void ExceptionRollback()
{
    Guarded t(15);
    t.apply(0, 8, Number(1));
    t.apply(0, 15, Number(5));
    t.clear_history();
    t.apply(2, 12, Number(3));
    const auto middle = t.snapshot();
    t.apply(0, 15, Number(7));
    const auto start = t.snapshot();
    const Guarded donor(9);
    auto try_at_each_step = [&](auto action)
    {
        for (int pos = 0;; ++pos)
        {
            Guarded copy = t;
            remaining = pos;
            try
            {
                action(copy);
                remaining = -1;
                Expect(pos > 0);
                break;
            }
            catch (const Failure &)
            {
                remaining = -1;
                Expect(copy.snapshot() == start && copy.size() == t.size());
                for (std::size_t i = 0; i <= t.size(); ++i)
                {
                    for (std::size_t j = i; j <= t.size(); ++j)
                    {
                        Expect(copy.prod(i, j).x == t.prod(i, j).x);
                    }
                }
                copy.rollback(middle);
                Expect(copy.all_prod().x == 113);
                copy.rollback(0);
                Expect(copy.all_prod().x == 83);
                copy.apply(0, Number(4));
                Expect(copy.all_prod().x == 87);
            }
        }
    };
    try_at_each_step(
        [](Guarded &a)
        {
            a.apply(1, 14, Number(11));
        });
    try_at_each_step(
        [](Guarded &a)
        {
            a.set(13, Number(2));
        });
    try_at_each_step(
        [](Guarded &a)
        {
            (void)a.prod(1, 14);
        });
    try_at_each_step(
        [](Guarded &a)
        {
            (void)a.max_right(1,
                              [](const Number &v)
                              {
                                  Tick();
                                  return v.x < 100;
                              });
        });
    try_at_each_step(
        [&](Guarded &a)
        {
            a = donor;
        });
    Expect(t.snapshot() == start && t.all_prod().x == 218);
}

void ConvertibleOperations()
{
    // 作用は各値を f の最下位ビットに置き換える。結果はどれも 0 か 1。
    // 演算を呼ばない枝で元の整数を double に丸めてはならない。
    using I = std::int64_t;
    using Tree = sirkit::RollbackLazySegmentTree<
        I, I, [](I a, I b) { return std::max(a, b); }, [] { return 0.0; },
        [](I f, I, std::same_as<std::size_t> auto) { return static_cast<double>(f & 1); },
        [](I f, I) { return static_cast<double>(f & 1); }>;
    constexpr I large = (I{1} << 53) + 1;
    Tree tree(2);
    tree.set(0, large);
    Expect(tree.all_prod() == large && tree.get(0) == large);
    const auto initial = tree.snapshot();
    tree.apply(0, 2, large);
    Expect(tree.all_prod() == 1 && tree.get(0) == 1 && tree.prod(1, 2) == 1);
    tree.apply(0, 2, 2);
    Expect(tree.prod(0, 1) == 0);
    tree.rollback(initial);
    Expect(tree.get(0) == large && tree.prod(0, 1) == large);
}

}

int main()
{
    ConvertibleOperations();
    SkipOnAncestors();
    WideAggregates();
    PointPaths();
    RangePaths();
    PointFailure();
    Random();
    Noncommutative();
    Limits();
    PrefixSuffixSums();
    OrderedBoundaries();
    NonDefaultTypes();
    ReferenceOperations();
    ExceptionRollback();
    InvalidSavedPosition();
    SkipOnChildren();
}
