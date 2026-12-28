// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_ORDERED_LABEL_CUT_DEFINED
#include "../../../Graph/Ordered_Label_Cut.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Cost = std::int64_t;
using Cut = sirkit::OrderedLabelCut;
using Table = std::vector<std::vector<Cost>>;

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

void check(const Cut &cut, Cost cost, const std::vector<int> &labels)
{
    auto result = cut.solve();
    assert(result.cost == cost && result.labels == labels);
}

struct Pair
{
    int i, j;
    Table cost;
};

struct Rule
{
    int i, a, j, b;
};

struct Distance
{
    int i, j;
    Cost weight;
};

// 費用関数と制約をラベル列に直接適用し、最適値と全ての最適解の座標別の最小値を求める。
struct Instance
{
    std::vector<int> counts, fixed;
    Table unary;
    std::vector<Pair> pairs;
    std::vector<Rule> rules;
    std::vector<Distance> distances;

    void verify() const
    {
        const auto n = counts.size();
        int states = 1;
        for (int k : counts)
        {
            states *= k;
        }
        Cost best = std::numeric_limits<Cost>::max();
        std::vector<int> labels(n), smallest = counts;
        for (int state = 0; state < states; ++state)
        {
            Cost value = 0;
            bool feasible = true;
            int digits = state;
            for (std::size_t i = 0; i < n; ++i)
            {
                labels[i] = digits % counts[i];
                digits /= counts[i];
                feasible &= fixed[i] < 0 || fixed[i] == labels[i];
                value += unary[i][labels[i]];
            }
            for (auto [i, a, j, b] : rules)
            {
                feasible &= labels[i] < a || labels[j] >= b;
            }
            if (!feasible)
            {
                continue;
            }
            for (const auto &[i, j, table] : pairs)
            {
                value += table[labels[i]][labels[j]];
            }
            for (auto [i, j, w] : distances)
            {
                value += w * std::abs(labels[i] - labels[j]);
            }
            if (value < best)
            {
                best = value;
                smallest = labels;
            }
            else if (value == best)
            {
                for (std::size_t i = 0; i < n; ++i)
                {
                    smallest[i] = std::min(smallest[i], labels[i]);
                }
            }
        }

        for (bool reversed : {false, true})
        {
            Cut cut(counts);
            auto fix = [&]
            {
                for (std::size_t i = 0; i < n; ++i)
                {
                    if (fixed[i] >= 0)
                    {
                        cut.fix(i, fixed[i]);
                    }
                }
            };
            if (!reversed)
            {
                fix();
            }
            for (std::size_t i = 0; i < n; ++i)
            {
                cut.add_unary(i, [&](int a)
                              {
                                  return unary[i][a];
                              });
            }
            for (const auto &[i, j, table] : pairs)
            {
                if (reversed)
                {
                    cut.add_pairwise(j, i, [&](int a, int b)
                                     {
                                         return table[b][a];
                                     });
                }
                else
                {
                    cut.add_pairwise(i, j, [&](int a, int b)
                                     {
                                         return table[a][b];
                                     });
                }
            }
            for (auto [i, j, w] : distances)
            {
                if (reversed)
                {
                    cut.add_pairwise(i, j, [w](int a, int b)
                                     {
                                         return w * std::abs(a - b);
                                     });
                }
                else
                {
                    cut.add_absolute_difference(i, j, w);
                }
            }
            for (auto [i, a, j, b] : rules)
            {
                cut.add_implication(i, a, j, b);
            }
            if (reversed)
            {
                fix();
            }
            if (best == std::numeric_limits<Cost>::max())
            {
                expect_error<std::domain_error>([&]
                                                {
                                                    cut.solve();
                                                });
            }
            else
            {
                check(cut, best, smallest);
            }
        }
    }
};

void randomized()
{
    std::mt19937 rng(347326);
    auto draw = [&](int n)
    {
        return static_cast<int>(rng() % n);
    };
    for (int trial = 0; trial < 2400; ++trial)
    {
        const int n = 1 + draw(5);
        Instance t;
        for (int i = 0; i < n; ++i)
        {
            const int k = 1 + draw(5);
            t.counts.push_back(k);
            t.fixed.push_back(draw(4) ? -1 : draw(k));
            auto &row = t.unary.emplace_back(k);
            for (auto &v : row)
            {
                v = draw(13) - 6;
            }
        }
        for (int r = draw(10); r > 0; --r)
        {
            const int i = draw(n), j = draw(n), p = t.counts[i], q = t.counts[j];
            Table mat(p, std::vector<Cost>(q));
            for (int a = 0; a < p; ++a)
            {
                for (int b = 0; b < q; ++b)
                {
                    // 隣り合う4要素のMonge不等式に、0以上の任意の余裕を持たせる。
                    if (a == 0 || b == 0 || i == j)
                    {
                        mat[a][b] = draw(19) - 9;
                    }
                    else
                    {
                        mat[a][b] = mat[a - 1][b] + mat[a][b - 1] - mat[a - 1][b - 1] - draw(6);
                    }
                }
            }
            t.pairs.push_back({i, j, std::move(mat)});
        }
        for (int r = draw(6); r > 0; --r)
        {
            const int i = draw(n), j = draw(n);
            if (t.counts[i] > 1 && t.counts[j] > 1)
            {
                t.rules.push_back({i, 1 + draw(t.counts[i] - 1), j, 1 + draw(t.counts[j] - 1)});
            }
            t.distances.push_back({i, j, draw(6)});
        }
        t.verify();
    }
}

void operations()
{
    check(Cut(std::vector<int>{}), 0, {});
    Cut wide({std::numeric_limits<int>::max() - 1, 1});
    wide.fix(0, 100);
    check(wide, 0, {100, 0});
    Cut cut({1, 3, 5, 2});
    check(cut, 0, {0, 0, 0, 0});
    cut.add_absolute_difference(1, 2);
    cut.add_unary(2, [](int a)
                  {
                      return -2 * a;
                  });
    check(cut, -6, {0, 2, 4, 0});
    auto copy = cut;
    copy.fix(1, 1);
    copy.fix(1, 1);
    copy.add_implication(2, 4, 3, 1);
    check(copy, -5, {0, 1, 4, 1});
    check(cut, -6, {0, 2, 4, 0});
    cut = copy;
    check(cut, -5, {0, 1, 4, 1});
    Cut moved(std::move(copy));
    check(copy, 0, {});
    copy = std::move(moved);
    check(moved, 0, {});
    check(copy, -5, {0, 1, 4, 1});

    Cut cycle({4, 3});
    cycle.add_implication(0, 2, 1, 1);
    cycle.add_implication(1, 1, 0, 2);
    cycle.add_implication(0, 2, 0, 2);
    cycle.fix(1, 2);
    check(cycle, 0, {2, 2});
    auto moved_cycle = std::move(cycle);
    check(cycle, 0, {});
    cycle = std::move(moved_cycle);
    check(cycle, 0, {2, 2});
    cycle.fix(0, 0);
    expect_error<std::domain_error>([&]
                                    {
                                        cycle.solve();
                                    });

    Cut same({3});
    same.add_pairwise(0, 0, [](int x, int y)
                      {
                          assert(x == y);
                          return x == 1 ? -1 : 10;
                      });
    check(same, -1, {1});

    // 対角上の最小値が0に限らず、上下の費用が異なる場合も全点を照合する。
    for (int i = 0; i < 6; ++i)
    {
        for (int j = 0; j < 6; ++j)
        {
            auto price = [](int x, int y)
            {
                const int d = x - y;
                return (d > 0 ? 3 : 5) * d * d - 8;
            };
            Cut asymmetric({6, 6});
            asymmetric.add_pairwise(0, 1, price);
            asymmetric.fix(0, i);
            asymmetric.fix(1, j);
            check(asymmetric, price(i, j), {i, j});
        }
    }
}

void failures()
{
    constexpr auto lowest = std::numeric_limits<Cost>::min();
    constexpr auto highest = std::numeric_limits<Cost>::max();
    expect_error<std::length_error>([]
                                    {
                                        Cut invalid({0});
                                    });
    expect_error<std::length_error>([]
                                    {
                                        Cut invalid({2, std::numeric_limits<int>::max() - 1});
                                    });
    Cut cut({3, 3});
    cut.fix(0, 2);
    expect_error<std::domain_error>([&]
                                    {
                                        cut.fix(0, 0);
                                    });
    expect_error<std::runtime_error>([&]
                                     {
                                         cut.add_unary(0, [](int a)
                                                       {
                                                           if (a == 2)
                                                           {
                                                               throw std::runtime_error("unary callback");
                                                           }
                                                           return a - 1;
                                                       });
                                     });
    expect_error<std::runtime_error>([&]
                                     {
                                         cut.add_pairwise(0, 1, [](int a, int b)
                                                          {
                                                              if (a == 2 && b == 2)
                                                              {
                                                                  throw std::runtime_error("pairwise callback");
                                                              }
                                                              return 4 - a * b;
                                                          });
                                     });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::out_of_range>([&] { cut.fix(2, 0); });
    expect_error<std::out_of_range>([&] { cut.fix(0, -1); });
    expect_error<std::out_of_range>([&] { cut.fix(0, 3); });
    expect_error<std::out_of_range>([&] { cut.add_implication(0, 0, 1, 1); });
    expect_error<std::out_of_range>([&] { cut.add_implication(0, 3, 1, 1); });
    expect_error<std::out_of_range>([&] { cut.add_implication(0, 2, 1, 0); });
    expect_error<std::out_of_range>([&] { cut.add_implication(0, 1, 1, 3); });
    expect_error<std::invalid_argument>([&] { cut.add_absolute_difference(0, 1, -1); });
    expect_error<std::invalid_argument>([&]
                                        {
                                            cut.add_pairwise(0, 1, [](int a, int b)
                                                             {
                                                                 return a == 2 && b == 2 ? 9 : 8 - a * b;
                                                             });
                                        });
    // 対角線の近傍に問題がなくても、遠い位置のMonge違反を検出する。
    expect_error<std::invalid_argument>([&]
                                        {
                                            cut.add_pairwise(0, 1, [](int a, int b)
                                                             {
                                                                 return std::abs(a - b) == 1 ? 1 : 0;
                                                             });
                                        });
#endif
    expect_error<std::overflow_error>([&]
                                      {
                                          cut.add_unary(0, [=](int a)
                                                        {
                                                            return a == 1 ? lowest : highest;
                                                        });
                                      });
    expect_error<std::overflow_error>([&]
                                      {
                                          cut.add_unary(0, [=](int a)
                                                        {
                                                            return a == 1 ? highest : lowest;
                                                        });
                                      });
    check(cut, 0, {2, 0});
    Cut constants({1});
    constants.add_unary(0, [=](int) { return highest; });
    check(constants, highest, {0});
    constants.add_unary(0, [](int) { return 1; });
    expect_error<std::overflow_error>([&] { constants.solve(); });
    Cut extreme({2});
    extreme.add_unary(0, [=](int a) { return a ? lowest : Cost{0}; });
    check(extreme, lowest, {1});
    extreme.fix(0, 0);
    check(extreme, 0, {0});

    Cut same_threshold({2});
    same_threshold.add_unary(0, [=](int x) { return x ? highest : Cost{0}; });
    same_threshold.add_unary(0, [](int x) { return x; });
    check(same_threshold, 0, {0});
    same_threshold.fix(0, 0);
    check(same_threshold, 0, {0});
    Cut capacities({2, 2});
    capacities.add_absolute_difference(0, 1, highest);
    check(capacities, 0, {0, 0});
    capacities.add_absolute_difference(0, 1);
    expect_error<std::overflow_error>([&] { capacities.solve(); });
    capacities.fix(1, 0);
    capacities.fix(0, 0);
    check(capacities, 0, {0, 0});
}

// 差分そのものは64ビットに収まるが、定数項や累積和が一時的に範囲外に出る。
void wide_sums()
{
    constexpr auto low = std::numeric_limits<Cost>::min();
    constexpr auto high = std::numeric_limits<Cost>::max();
    for (const auto &row : {std::vector<Cost>{-2, high - 2, high}, std::vector<Cost>{2, low + 2, low}})
    {
        Cut cut({3});
        cut.add_unary(0, [&](int a)
                      {
                          return row[a];
                      });
        const int label = row[0] < row[2] ? 0 : 2;
        check(cut, row[label], {label});
        cut.add_implication(0, 2, 0, 1); // 元から成立する制約を足しても答えは同じ。
        check(cut, row[label], {label});
    }
    Cut fixed({2, 2});
    fixed.add_pairwise(0, 1, [=](int x, int y)
                       {
                           return high - 10 * x * y;
                       });
    fixed.fix(0, 1);
    fixed.fix(1, 0);
    check(fixed, high, {1, 0});

    // 同一しきい値の合計が符号付き64ビットを超えても、有限容量の範囲内なら扱える。
    for (Cost sign : {Cost{1}, Cost{-1}})
    {
        Cut cut({2, 2});
        cut.add_implication(0, 1, 1, 1);
        cut.add_unary(0, [=](int a) { return a ? sign * high : Cost{0}; });
        cut.add_unary(0, [=](int a) { return sign * (2 * a - 1); });
        if (sign > 0)
        {
            check(cut, -1, {0, 0});
        }
        else
        {
            check(cut, low, {1, 1});
        }
        cut.add_unary(0, [=](int a) { return a ? sign * high : Cost{0}; });
        expect_error<std::overflow_error>([&] { cut.solve(); });
    }

    Cut below({1});
    below.add_unary(0, [=](int) { return low; });
    below.add_unary(0, [](int) { return -1; });
    expect_error<std::overflow_error>([&] { below.solve(); });
    below.add_unary(0, [](int) { return 1; });
    check(below, low, {0});
}

void deep()
{
    constexpr int n = 70000;
    Cut cut(std::vector<int>(n, 2));
    for (int i = 0; i + 1 < n; ++i)
    {
        cut.add_implication(i, 1, i + 1, 1);
    }
    cut.add_unary(0, [](int a) { return -a; });
    cut.add_unary(n - 1, [](int a) { return 2 * a; });
    check(cut, 0, std::vector<int>(n, 0));
    cut.fix(0, 1);
    check(cut, 1, std::vector<int>(n, 1));
    cut.fix(n - 1, 0);
    expect_error<std::domain_error>([&] { cut.solve(); });
}
} // namespace

int main()
{
    operations();
    failures();
    wide_sums();
    randomized();
    deep();
}
