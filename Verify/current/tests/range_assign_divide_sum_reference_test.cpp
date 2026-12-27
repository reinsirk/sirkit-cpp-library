// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_RANGE_ASSIGN_DIVIDE_SUM_DEFINED
#include "../../../DataStructure/Range_Assign_Divide_Sum.cpp"
#endif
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
using Tree = sirkit::RangeAssignDivideSum;
using Array = std::vector<std::int64_t>;
constexpr auto kMax = std::numeric_limits<std::int64_t>::max();

template <class Error, class F>
void expect_error(F f)
{
    try
    {
        f();
    }
    catch (const Error &)
    {
        return;
    }
    assert(false);
}

// 和が上限を超える場合も、足す前に残りの余裕と比較すれば符号付き整数で検査できる。
void check_sum(const Tree &tree, const Array &a, std::size_t l, std::size_t r)
{
    std::int64_t sum = 0;
    for (auto i = l; i < r; ++i)
    {
        if (a[i] > kMax - sum)
        {
            expect_error<std::overflow_error>([&]
                                              {
                                                  tree.sum(l, r);
                                              });
            return;
        }
        sum += a[i];
    }
    assert(tree.sum(l, r) == sum);
}

void check_all(const Tree &tree, const Array &a)
{
    assert(tree.size() == a.size() && tree.empty() == a.empty());
    assert(tree.values() == a);
    for (std::size_t l = 0; l <= a.size(); ++l)
    {
        if (l < a.size())
        {
            assert(tree.get(l) == a[l]);
        }
        for (auto r = l; r <= a.size(); ++r)
        {
            check_sum(tree, a, l, r);
        }
    }
}

void basics()
{
    Tree empty;
    empty.assign(0, 0, 4);
    empty.divide(0, 0, 2);
    check_all(empty, {});
    check_all(Tree(0), {});
    check_all(Tree(Array{}), {});
    check_all(Tree(5), Array(5, 0));
    Tree tree(5, 14);
    tree.divide(0, 5, 3);
    tree.assign(1, 4, 9);
    tree.divide(0, 3, 2);
    check_all(tree, {2, 4, 4, 9, 4});
    tree.divide(0, 5, 1);
    tree.divide(2, 2, 2);
    tree.assign(5, 5, kMax);
    check_all(tree, {2, 4, 4, 9, 4});

    Tree copied(tree);
    Tree assigned(2, 100);
    assigned = copied;
    tree.assign(0, 5, 0);
    copied.divide(0, 5, 10);
    check_all(tree, Array(5, 0));
    check_all(copied, Array(5, 0));
    check_all(assigned, {2, 4, 4, 9, 4});
    Tree moved(std::move(assigned));
    check_all(assigned, {});
    copied = std::move(moved);
    check_all(moved, {});
    auto &same = copied;
    copied = same;
    copied = std::move(same);
    check_all(copied, {2, 4, 4, 9, 4});
}

void invalid_input()
{
    const auto too_many = std::numeric_limits<std::size_t>::max();
    expect_error<std::length_error>([&]
                                    {
                                        Tree tree(too_many);
                                    });
    Tree tree(3, 5);
    expect_error<std::invalid_argument>([&]
                                        {
                                            tree.divide(0, 3, 0);
                                        });
    expect_error<std::invalid_argument>([&]
                                        {
                                            tree.divide(1, 1, -2);
                                        });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::invalid_argument>([]
                                        {
                                            Tree tree(Array{1, 2, -1});
                                        });
    expect_error<std::invalid_argument>([]
                                        {
                                            Tree tree(0, -1);
                                        });
    expect_error<std::invalid_argument>([&]
                                        {
                                            tree.assign(1, 2, -1);
                                        });
    expect_error<std::invalid_argument>([&]
                                        {
                                            tree.assign(3, 3, -1);
                                        });
    expect_error<std::out_of_range>([&]
                                    {
                                        tree.assign(2, 1, 5);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        tree.divide(0, 4, 9);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        tree.sum(4, 4);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        tree.get(3);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        tree.get(too_many);
                                    });
#endif
    check_all(tree, {5, 5, 5});
}

void overflow_and_recovery()
{
    check_all(Tree(Array{kMax - 1, 1, 0, 1}), {kMax - 1, 1, 0, 1});
    check_all(Tree(Array{kMax, 1, kMax, 1}), {kMax, 1, kMax, 1});
    Tree tree(173, kMax);
    expect_error<std::overflow_error>([&]
                                      {
                                          tree.sum(0, 173);
                                      });
    expect_error<std::overflow_error>([&]
                                      {
                                          tree.sum(1, 4);
                                      });
    assert(tree.get(0) == kMax && tree.get(172) == kMax);
    tree.assign(1, 172, 0);
    expect_error<std::overflow_error>([&]
                                      {
                                          tree.sum(0, 173);
                                      });
    assert(tree.sum(0, 172) == kMax && tree.sum(1, 173) == kMax);
    tree.divide(0, 173, 2);
    assert(tree.sum(0, 173) == kMax - 1);
    tree.assign(85, 86, 1);
    assert(tree.sum(0, 173) == kMax);
    tree.assign(86, 87, 1);
    expect_error<std::overflow_error>([&]
                                      {
                                          tree.sum(0, 173);
                                      });
    tree.assign(1, 172, kMax);
    expect_error<std::overflow_error>([&]
                                      {
                                          tree.sum(0, 173);
                                      });
    expect_error<std::overflow_error>([&]
                                      {
                                          tree.sum(37, 148);
                                      });
    tree.divide(0, 173, kMax);
    assert(tree.sum(0, 173) == 171);
    tree.divide(0, 173, 2);
    assert(tree.values() == Array(173, 0));
}

// 0,1,2からなる長さ4以下の全配列で、すべての区間の代入と除算を順に試す。
void exhaustive()
{
    std::size_t limit = 1;
    for (std::size_t n = 0; n <= 4; ++n, limit *= 3)
    {
        for (std::size_t pattern = 0; pattern < limit; ++pattern)
        {
            Array a(n);
            auto code = pattern;
            for (auto &x : a)
            {
                x = code % 3;
                code /= 3;
            }
            const Tree original(a);
            check_all(original, a);
            for (std::size_t l = 0; l <= n; ++l)
            {
                for (auto r = l; r <= n; ++r)
                {
                    for (std::int64_t x = 0; x <= 3; ++x)
                    {
                        auto tree = original;
                        auto b = a;
                        tree.assign(l, r, x);
                        std::fill(b.begin() + l, b.begin() + r, x);
                        check_all(tree, b);
                        tree.divide(0, n, x + 1);
                        for (auto &v : b)
                        {
                            v /= x + 1;
                        }
                        check_all(tree, b);
                        tree = original;
                        b = a;
                        tree.divide(l, r, x + 1);
                        for (auto i = l; i < r; ++i)
                        {
                            b[i] /= x + 1;
                        }
                        check_all(tree, b);
                    }
                }
            }
        }
    }
}

void random_operations()
{
    std::mt19937_64 rng(256);
    const auto value = [&]() -> std::int64_t
    {
        const auto x = rng() % 20;
        if (x == 0)
        {
            return kMax - static_cast<std::int64_t>(rng() % 3);
        }
        return x % 3 == 0 ? 0 : rng() % 100001;
    };
    for (std::size_t n : {1, 2, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 129, 257, 511, 1003})
    {
        Array a(n);
        std::generate(a.begin(), a.end(), value);
        Tree tree(a);
        assert(tree.values() == a);
        for (int step = 0; step < 2500; ++step)
        {
            auto l = rng() % (n + 1);
            auto r = rng() % (n + 1);
            if (l > r)
            {
                std::swap(l, r);
            }
            if (step % 13 == 0)
            {
                l = 0;
                r = n;
            }
            if (rng() % 3 == 0)
            {
                const auto x = value();
                tree.assign(l, r, x);
                std::fill(a.begin() + l, a.begin() + r, x);
            }
            else
            {
                const std::int64_t d = step % 7 == 0 ? kMax : 1 + (rng() % 4);
                tree.divide(l, r, d);
                for (auto i = l; i < r; ++i)
                {
                    a[i] /= d;
                }
            }
            const auto i = rng() % n;
            const auto j = rng() % n;
            assert(tree.get(i) == a[i]);
            check_sum(tree, a, std::min(i, j), std::max(i, j) + 1);
            check_sum(tree, a, l, r);
            if (step % 17 == 0)
            {
                assert(tree.values() == a);
            }
        }
        assert(tree.values() == a);
    }
}

void alternating()
{
    constexpr std::size_t n = 4097;
    Array a(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        a[i] = i % 2 == 0 ? kMax : 0;
    }
    Tree tree(a);
    for (int step = 0; step < 64; ++step)
    {
        check_sum(tree, a, 0, n);
        tree.divide(0, n, 2);
        for (auto &v : a)
        {
            v /= 2;
        }
        assert(tree.values() == a);
    }
    assert(tree.sum(1, n - 1) == 0);
}
} // namespace

int main()
{
    basics();
    invalid_input();
    overflow_and_recovery();
    exhaustive();
    random_operations();
    alternating();
}
